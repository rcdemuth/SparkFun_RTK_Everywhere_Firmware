/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
DIY.ino  (DIY builder fork)

  The RTK_DIY product variant: RTK Everywhere running on a user-chosen ESP32 board with a
  user-chosen GNSS receiver, IMU, display and battery parts.

  How a DIY build is put together
    * Compile time: one board macro (-DBOARD_ESP32_DEVKITC, ...) picks pin defaults from
      Board_Profiles.h (generated from tools/boards.json). tools/build.sh and CI do this.
    * Run time: every pin and the receiver / IMU types are settings (diy*), editable in
      Web Config (DIY Hardware card), in the serial System menu (w) and with $SPSET. They are
      applied at boot by diyApplySettings(), right after the settings file is loaded.
    * The GNSS receiver is found with the Facet FP auto-detect machinery (gnssDetectReceiverType)
      or forced with diyGnssType. LG290P, UM98x, ZED-F9P/X20P (and mosaic-X5 where compiled) use the
      full SparkFun drivers. Other receivers use GNSS_Generic (NMEA + per-vendor setup commands).
    * Tilt: IM19 uses the upstream Tilt.ino path. Low-cost IMUs and the UM981S internal tilt use
      DiyTilt.ino, which feeds the same NMEA splice (nmeaApplyCompensation) as the IM19.

  None of this code runs on SparkFun hardware: every entry point returns when
  productVariant != RTK_DIY.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

//----------------------------------------
// Called from beginBoard(). Settings are not loaded yet: only set what does not depend on them.
//----------------------------------------
void diyBeginBoard()
{
    present.gnss_to_uart = true;
#ifdef DIY_BOARD
    systemPrintf("DIY board: %s\r\n", DIY_BOARD_NAME);
#endif // DIY_BOARD
}

//----------------------------------------
// The receiver UART (COM) number wired to the ESP32
//----------------------------------------
uint8_t diyGnssEspUart()
{
    uint8_t uart = settings.diyGnssUart;
    if (uart < 1 || uart > 3)
        uart = 1;
    return uart;
}

//----------------------------------------
// Report pins that cannot work on this chip, or that are used twice
//----------------------------------------
static bool diyPinIsFlash(int pin)
{
#if CONFIG_IDF_TARGET_ESP32
    return (pin >= 6 && pin <= 11);
#elif CONFIG_IDF_TARGET_ESP32S3
    // 26-32 are SPI flash/PSRAM; 33-37 are used by octal PSRAM on R8 parts
    if (pin >= 26 && pin <= 32)
        return true;
    if (psramFound() && (pin >= 33 && pin <= 37) && (ESP.getPsramSize() > 4 * 1024 * 1024))
        return true;
    return false;
#else
    return false;
#endif
}

static bool diyPinIsInputOnly(int pin)
{
#if CONFIG_IDF_TARGET_ESP32
    return (pin >= 34 && pin <= 39);
#else
    return false;
#endif
}

//----------------------------------------
// Generic access to the diy* settings (tools/diy_settings.py -> DiySettingsMenu.h)
//----------------------------------------
const RTK_Settings_Entry *diyEntry(const char *name)
{
    for (int i = 0; i < numRtkSettingsEntries; i++)
        if (strcmp(rtkSettingsEntries[i].name, name) == 0)
            return &rtkSettingsEntries[i];
    return nullptr;
}

double diyGetValue(const RTK_Settings_Entry *e)
{
    if (!e)
        return 0;
    switch (e->type)
    {
    case _bool:
        return *(bool *)e->var ? 1 : 0;
    case _int8_t:
        return *(int8_t *)e->var;
    case _uint8_t:
        return *(uint8_t *)e->var;
    case _int16_t:
        return *(int16_t *)e->var;
    case _uint16_t:
        return *(uint16_t *)e->var;
    case _uint32_t:
        return *(uint32_t *)e->var;
    case _int:
        return *(int *)e->var;
    case _float:
        return *(float *)e->var;
    case _double:
        return *(double *)e->var;
    default:
        return 0;
    }
}

void diySetValue(const RTK_Settings_Entry *e, double v)
{
    if (!e)
        return;
    switch (e->type)
    {
    case _bool:
        *(bool *)e->var = (v != 0);
        break;
    case _int8_t:
        *(int8_t *)e->var = (int8_t)v;
        break;
    case _uint8_t:
        *(uint8_t *)e->var = (uint8_t)v;
        break;
    case _int16_t:
        *(int16_t *)e->var = (int16_t)v;
        break;
    case _uint16_t:
        *(uint16_t *)e->var = (uint16_t)v;
        break;
    case _uint32_t:
        *(uint32_t *)e->var = (uint32_t)v;
        break;
    case _int:
        *(int *)e->var = (int)v;
        break;
    case _float:
        *(float *)e->var = (float)v;
        break;
    case _double:
        *(double *)e->var = v;
        break;
    default:
        break;
    }
}

// Inputs: everything that only reads a level. Outputs drive the pin (flagged on input-only GPIOs).
static bool diyPinIsInputRole(const char *name)
{
    static const char *const inputs[] = {"Rx", "Miso", "Pps", "Irq", "Busy", "BatteryAdc", "ChargerStat", "Btn", "Button",
                                         "EncA", "EncB", "KeyC", "Dio1"};
    for (const char *k : inputs)
        if (strstr(name, k))
            return true;
    return false;
}

// SPI clock / data lines may be shared by the microSD, display, touch and LoRa radio
static const char *diyPinSharedRole(const char *name)
{
    static const char *const shared[] = {"Sck", "Mosi", "Miso"};
    for (const char *k : shared)
    {
        size_t n = strlen(name), m = strlen(k);
        if (n > m && strcmp(name + n - m, k) == 0)
            return k;
    }
    return nullptr;
}

// A pin only counts when the hardware that uses it is selected
static bool diyPinInUse(const char *name)
{
    if (!strncmp(name, "diyPinDisp", 10) || !strncmp(name, "diyPinLcd", 9))
        return settings.diyDisplayType != DIY_DISPLAY_NONE;
    if (!strncmp(name, "diyPinTouch", 11))
        return settings.diyTouchType != DIY_TOUCH_NONE;
    if (!strncmp(name, "diyPinLora", 10))
        return settings.diyLoraType != DIY_LORA_NONE && settings.diyLoraEnable;
    if (!strncmp(name, "diyPinStrip", 11))
        return settings.diyStripType != DIY_STRIP_NONE;
    if (!strncmp(name, "diyPinImu", 9))
        return settings.diyImuType != DIY_IMU_NONE;
    return true;
}

int diyCheckPins(bool print)
{
    const int maxPins = 96;
    const char *names[maxPins];
    int8_t pins[maxPins];
    int count = 0;
    for (int i = 0; i < diyMenuItemCount && count < maxPins; i++)
    {
        if (diyMenuItems[i].kind != DIY_KIND_PIN || !diyPinInUse(diyMenuItems[i].name))
            continue;
        const RTK_Settings_Entry *e = diyEntry(diyMenuItems[i].name);
        if (!e)
            continue;
        names[count] = diyMenuItems[i].name;
        pins[count] = (int8_t)diyGetValue(e);
        if (pins[count] >= 0)
            count++;
    }

    int problems = 0;
    for (int i = 0; i < count; i++)
    {
        const char *n = names[i] + 6; // after "diyPin"
        int pin = pins[i];
        if (pin >= SOC_GPIO_PIN_COUNT)
        {
            if (print)
                systemPrintf("DIY pin error: %s on GPIO%d does not exist on this chip\r\n", n, pin);
            problems++;
            continue;
        }
        if (diyPinIsFlash(pin))
        {
            if (print)
                systemPrintf("DIY pin error: %s on GPIO%d is used by flash/PSRAM\r\n", n, pin);
            problems++;
        }
        if (!diyPinIsInputRole(n) && diyPinIsInputOnly(pin))
        {
            if (print)
                systemPrintf("DIY pin error: %s on GPIO%d is an input-only pin\r\n", n, pin);
            problems++;
        }
        for (int j = i + 1; j < count; j++)
        {
            if (pins[j] != pin)
                continue;
            const char *a = diyPinSharedRole(n), *b = diyPinSharedRole(names[j] + 6);
            if (a && b && !strcmp(a, b))
                continue; // the same SPI line on a shared bus
            if (print)
                systemPrintf("DIY pin conflict: %s and %s both use GPIO%d\r\n", n, names[j] + 6, pin);
            problems++;
        }
#if CONFIG_IDF_TARGET_ESP32
        if ((pin == 1 || pin == 3) && print)
            systemPrintf("DIY pin warning: %s on GPIO%d shares UART0 with the serial console\r\n", n, pin);
#endif
    }

    // Resources: ESP32 / S3 have one spare UART after the console and the GNSS
    bool uartImu = settings.diyImuType == DIY_IMU_HIPNUC || settings.diyImuType == DIY_IMU_WITMOTION ||
                   settings.diyImuType == DIY_IMU_BNO08X_RVC || settings.diyImuType == DIY_IMU_YESENSE ||
                   settings.diyImuType == DIY_IMU_IM19;
    bool uartLora = settings.diyLoraEnable &&
                    ((settings.diyLoraType == DIY_LORA_REYAX_RYLR) ||
                     ((settings.diyLoraType == DIY_LORA_EBYTE_E22 || settings.diyLoraType == DIY_LORA_EBYTE_E32) &&
                      !settings.diyLoraUartOnGnss));
    if (uartImu && uartLora)
    {
        if (print)
            systemPrintln("DIY conflict: a UART IMU and a UART LoRa module both need UART2. Wire the EBYTE module to the "
                          "receiver's radio UART (diyLoraUartOnGnss) or use an I2C IMU.");
        problems++;
    }
    return problems;
}

//----------------------------------------
// Called right after the settings file is loaded. Applies the DIY pins and hardware choices.
//----------------------------------------
void diyApplySettings()
{
    if (productVariant != RTK_DIY)
        return;

    diyPowerBegin(); // Rails and PMIC first: the display, radio, GNSS and microSD may depend on them
    diyCheckPins(true);
#if defined(COMPILE_GNSS_GENERIC) || defined(COMPILE_DIY_TILT)
    diyTapInit();
#endif

    present.psram_2mb = psramFound();

    // GNSS UART and control pins
    pin_GnssUart_TX = settings.diyPinGnssTx;
    pin_GnssUart_RX = settings.diyPinGnssRx;
    pin_GNSS_Reset = settings.diyPinGnssReset;
    pin_GNSS_TimePulse = settings.diyPinGnssPps;
    if (pin_GNSS_Reset != PIN_UNDEFINED)
    {
        pinMode(pin_GNSS_Reset, OUTPUT);
        gpioGnssBoot(); // Release reset
    }
    if (pin_GNSS_TimePulse != PIN_UNDEFINED)
        pinMode(pin_GNSS_TimePulse, INPUT);

    // I2C (ZED-F9P/X20P configuration, MAX17048, OLED, I2C IMUs)
    pin_I2C0_SDA = settings.diyPinI2cSda;
    pin_I2C0_SCL = settings.diyPinI2cScl;
    bool haveI2c = (pin_I2C0_SDA != PIN_UNDEFINED) && (pin_I2C0_SCL != PIN_UNDEFINED);

    // IMU UART
    pin_IMU_TX = settings.diyPinImuTx;
    pin_IMU_RX = settings.diyPinImuRx;

    // Button: behaves like the EVK mode button (short press cycles rover/base, long press ...)
    pin_modeButton = settings.diyPinButton;
    present.button_mode = (pin_modeButton != PIN_UNDEFINED);
    if (present.button_mode)
        pinMode(pin_modeButton, INPUT_PULLUP);

    // Status LED (Bluetooth / status blink)
    pin_bluetoothStatusLED = settings.diyPinStatusLed;
    if (pin_bluetoothStatusLED != PIN_UNDEFINED)
    {
        pinMode(pin_bluetoothStatusLED, OUTPUT);
        bluetoothLedOn();
    }

    // Beeper (passive buzzer or speaker amplifier): the upstream beeps use tone() on it
    if (settings.diyPinBeeper >= 0)
    {
        pin_beeper = settings.diyPinBeeper;
        present.beeper = true;
        pinMode(pin_beeper, OUTPUT);
        digitalWrite(pin_beeper, LOW);
    }

    // Charger STAT (low = charging), reported like the Facet FP STAT input
    pin_powerAdapterDetect = settings.diyPinChargerStat;
    if (pin_powerAdapterDetect != PIN_UNDEFINED)
        pinMode(pin_powerAdapterDetect, INPUT_PULLUP);

    // microSD on SPI
    if ((settings.diyPinSdCs != PIN_UNDEFINED) && (settings.diyPinSpiSck != PIN_UNDEFINED) &&
        (settings.diyPinSpiMosi != PIN_UNDEFINED) && (settings.diyPinSpiMiso != PIN_UNDEFINED))
    {
        pin_microSD_CS = settings.diyPinSdCs;
        pin_SCK = settings.diyPinSpiSck;
        pin_PICO = settings.diyPinSpiMosi;
        pin_POCI = settings.diyPinSpiMiso;
        present.microSd = true;
        if (settings.diyPinSdCd >= 0)
        {
            // Socket card-detect switch, read by the upstream sdCardPresent()
            pin_microSD_CardDetect = settings.diyPinSdCd;
            pinMode(pin_microSD_CardDetect, INPUT_PULLUP);
            if (settings.diySdCdActiveHigh)
                present.microSdCardDetectHigh = true;
            else
                present.microSdCardDetectLow = true;
        }
        pinMode(pin_microSD_CS, OUTPUT);
        gpioSdDeselectCard();
        beginSPI(true);
    }

    // Display. The SparkFun OLED screens (and SSD1306 / SSD1315 128x64 panels) use the upstream display
    // code and menus; every other display is drawn by DiyUi.ino.
    present.display_type = DISPLAY_MAX_NONE;
    if (settings.diyPinDispRst >= 0 && settings.diyDisplayType != DIY_DISPLAY_NONE)
    {
        // Pulse the display reset (Heltec V3 OLED needs it before the first I2C transaction)
        pinMode(settings.diyPinDispRst, OUTPUT);
        digitalWrite(settings.diyPinDispRst, LOW);
        delay(10);
        digitalWrite(settings.diyPinDispRst, HIGH);
        delay(10);
    }
    if (diyDisplayIsUpstream())
    {
        bool secondBus = (settings.diyDisplayI2cBus == 1) && (settings.diyPinI2c2Sda >= 0) && (settings.diyPinI2c2Scl >= 0);
        if (secondBus)
        {
            present.i2c1 = true;
            present.i2c1BusSpeed_400 = true;
            pin_I2C1_SDA = settings.diyPinI2c2Sda;
            pin_I2C1_SCL = settings.diyPinI2c2Scl;
            present.display_i2c1 = true;
        }
        else if (haveI2c)
        {
            present.display_i2c0 = true;
            present.i2c0BusSpeed_400 = true;
        }
        if (secondBus || haveI2c)
            present.display_type = (settings.diyDisplayType == DIY_DISPLAY_SPARKFUN_OLED_64X48) ? DISPLAY_64x48 : DISPLAY_128x64;
        else
            systemPrintln("DIY: the OLED needs I2C pins");
    }

    // Fuel gauge (MAX17048 at 0x36). Marked offline automatically if not found.
    present.fuelgauge_max17048 = haveI2c && settings.diyFuelGauge;

    // IMU / tilt
    switch (settings.diyImuType)
    {
    case DIY_IMU_IM19:
#ifdef COMPILE_IM19_IMU
        present.imu_im19 = (pin_IMU_RX != PIN_UNDEFINED) && (pin_IMU_TX != PIN_UNDEFINED);
#endif
        break;
    case DIY_IMU_NONE:
        break;
    default:
#ifdef COMPILE_DIY_TILT
        present.imu_diy = true;
#endif
        break;
    }

    // Receiver capabilities that do not depend on the model
    present.minCN0 = false;
    present.minElevation = false;

    // Chips without Bluetooth Classic (ESP32-S3) can only use BLE
#if !defined(CONFIG_BT_CLASSIC_ENABLED)
    if ((settings.bluetoothRadioType == BLUETOOTH_RADIO_SPP) ||
        (settings.bluetoothRadioType == BLUETOOTH_RADIO_SPP_AND_BLE))
    {
        systemPrintln("DIY: this chip has no Bluetooth Classic, using BLE");
        settings.bluetoothRadioType = BLUETOOTH_RADIO_BLE;
    }
#endif
}

//----------------------------------------
// Called by gnssDetectReceiverType() before auto-detection
//----------------------------------------
void diyGnssPrepareDetect()
{
    if (productVariant != RTK_DIY)
        return;

    gnssReceiverType_e forced = GNSS_RECEIVER_UNKNOWN;
    switch (settings.diyGnssType)
    {
    case DIY_GNSS_LG290P:
        forced = GNSS_RECEIVER_LG290P;
        break;
    case DIY_GNSS_UM980:
        forced = GNSS_RECEIVER_UM980;
        break;
    case DIY_GNSS_ZED_F9P:
        forced = GNSS_RECEIVER_F9P;
        break;
    case DIY_GNSS_ZED_X20P:
        forced = GNSS_RECEIVER_X20P;
        break;
    case DIY_GNSS_MOSAIC_X5:
        forced = GNSS_RECEIVER_MOSAIC_X5;
        break;
    case DIY_GNSS_AUTO:
        // The generic class is never auto-detected: re-detect if the user went back to auto
        if (settings.detectedGnssReceiver == GNSS_RECEIVER_GENERIC)
            settings.detectedGnssReceiver = GNSS_RECEIVER_UNKNOWN;
        return;
    default:
        forced = GNSS_RECEIVER_GENERIC;
        break;
    }
    if (settings.detectedGnssReceiver != forced)
    {
        settings.detectedGnssReceiver = forced;
        recordSystemSettings();
    }
}

//----------------------------------------
// ESP32 <-> receiver baud rate
//----------------------------------------
uint32_t diyGnssCommunicationRate()
{
    if (settings.diyGnssBaud)
        return settings.diyGnssBaud;
    switch (settings.detectedGnssReceiver)
    {
    case GNSS_RECEIVER_LG290P:
    case GNSS_RECEIVER_MOSAIC_X5:
        return 115200 * 4; // LG290P factory default 460800
    case GNSS_RECEIVER_F9P:
    case GNSS_RECEIVER_X20P:
        return settings.dataPortBaud; // ZED UART1 is set to this over I2C
    case GNSS_RECEIVER_GENERIC:
#ifdef COMPILE_GNSS_GENERIC
        return genericDefaultBaud(settings.diyGnssType);
#else
        return 115200;
#endif
    default:
        return 115200; // UM98x, ComNav, Bynav, Allystar, SkyTraq factory default
    }
}

//----------------------------------------
// UM98x detection on DIY boards (Facet FP has no UM980)
//----------------------------------------
bool um980IsPresentDiy()
{
#ifdef COMPILE_UM980
    if (productVariant != RTK_DIY)
        return false;

    HardwareSerial serialTestGNSS(2);
    uint32_t rate = settings.diyGnssBaud ? settings.diyGnssBaud : 115200;
    serialTestGNSS.begin(rate, SERIAL_8N1, pin_GnssUart_RX, pin_GnssUart_TX);

    UM980 um980;
    if (settings.debugGnss)
        um980.enableDebugging();
    bool found = um980.begin(serialTestGNSS, "SFE_Unicore_GNSS_Library", output);
    serialTestGNSS.end();
    if (settings.debugGnss)
        systemPrintf("UM98x %sdetected\r\n", found ? "" : "not ");
    return found;
#else
    return false;
#endif
}

void um980NewClassDiy()
{
#ifdef COMPILE_UM980
    gnss = (GNSS *)new GNSS_UM980();
    present.gnss_um980 = true;
    present.pppCapable = true;
    present.multipathMitigation = true;
    present.minCN0 = true;
    present.minElevation = true;
    present.dynamicModel = true;
    present.needsExternalPpl = true;
    present.rtcm1033AntennaDescription = true;
#endif
}

//----------------------------------------
// Settings visibility: return -1 for "not a DIY question", 0 = hide, 1 = show
//----------------------------------------
static int diyColumnForReceiver(int i)
{
    const RTK_Settings_Entry *e = &rtkSettingsEntries[i];
    switch (settings.detectedGnssReceiver)
    {
    case GNSS_RECEIVER_UM980:
        return e->platTorch ? 1 : 0; // The Torch is the UM980 platform
    case GNSS_RECEIVER_LG290P:
    case GNSS_RECEIVER_MOSAIC_X5:
    case GNSS_RECEIVER_F9P:
    case GNSS_RECEIVER_X20P: {
        // Same rules as the Facet FP, which carries all of these receivers
        Facet_FP_Variant v = e->platFacetFP;
        gnssReceiverType_e r = settings.detectedGnssReceiver;
        if (v == ALL)
            return 1;
        if (v == L29 && r == GNSS_RECEIVER_LG290P)
            return 1;
        if (v == MX5 && r == GNSS_RECEIVER_MOSAIC_X5)
            return 1;
        if (v == ZED && (r == GNSS_RECEIVER_F9P || r == GNSS_RECEIVER_X20P))
            return 1;
        if (v == ZF9 && r == GNSS_RECEIVER_F9P)
            return 1;
        if (v == ZX2 && r == GNSS_RECEIVER_X20P)
            return 1;
        if (v == HAS && (r == GNSS_RECEIVER_LG290P || r == GNSS_RECEIVER_X20P))
            return 1;
        if (v == R33 && (r == GNSS_RECEIVER_LG290P || r == GNSS_RECEIVER_MOSAIC_X5))
            return 1;
        return 0;
    }
    default:
        // Generic NMEA receiver or not yet known: only the settings every platform has
        return (e->platFacetFP == ALL) ? 1 : 0;
    }
}

int diySettingAvailable(int i)
{
    bool isDiy = (strncmp(rtkSettingsEntries[i].name, "diy", 3) == 0);
    if (productVariant != RTK_DIY)
        return isDiy ? 0 : -1;
    if (isDiy)
        return 1;
    return diyColumnForReceiver(i);
}

int diySettingPossible(int i)
{
    bool isDiy = (strncmp(rtkSettingsEntries[i].name, "diy", 3) == 0);
    if (productVariant != RTK_DIY)
        return isDiy ? 0 : -1;
    if (isDiy)
        return 1;
    const RTK_Settings_Entry *e = &rtkSettingsEntries[i];
    return (e->platEvk || e->platFacetMosaic || e->platTorch || e->platPostcard || (e->platFacetFP > NON) ||
            e->platTorchX2)
               ? 1
               : 0;
}

//----------------------------------------
// Extra values for Web Config (AP-Config/src/main.js shows the DIY Hardware card when diyBoardId is set)
//----------------------------------------
void diyCreateSettingString(char *newSettings)
{
    if (productVariant != RTK_DIY)
        return;
#ifdef DIY_BOARD
    stringRecord(newSettings, "diyBoardId", DIY_BOARD_ID);
    stringRecord(newSettings, "diyBoardName", DIY_BOARD_NAME);
#endif // DIY_BOARD
#if defined(CONFIG_BT_CLASSIC_ENABLED)
    stringRecord(newSettings, "diyBtClassic", true);
#else
    stringRecord(newSettings, "diyBtClassic", false);
#endif
    stringRecord(newSettings, "diyChip", CONFIG_IDF_TARGET);
    stringRecord(newSettings, "diyPinProblems", diyCheckPins(false));
#ifdef COMPILE_DIY_TILT
    stringRecord(newSettings, "diyTiltStatus", diyTiltStatusText());
#endif
}

//----------------------------------------
// True when the display is drawn by the upstream display code (Display.ino)
//----------------------------------------
bool diyDisplayIsUpstream()
{
    return settings.diyDisplayType == DIY_DISPLAY_SPARKFUN_OLED_128X64 ||
           settings.diyDisplayType == DIY_DISPLAY_SPARKFUN_OLED_64X48 ||
           settings.diyDisplayType == DIY_DISPLAY_SSD1306_128X64 || settings.diyDisplayType == DIY_DISPLAY_SSD1315_128X64;
}

// I2C address for the upstream 128x64 screen (Display.ino)
uint8_t diyDisplayI2cAddress(uint8_t upstreamDefault)
{
    if (productVariant != RTK_DIY)
        return upstreamDefault;
    if (settings.diyDisplayI2cAddr)
        return settings.diyDisplayI2cAddr;
    if (settings.diyDisplayType == DIY_DISPLAY_SSD1306_128X64 || settings.diyDisplayType == DIY_DISPLAY_SSD1315_128X64)
        return 0x3C; // Generic modules
    return upstreamDefault;
}

//----------------------------------------
// Battery: PMIC (M5Stack, T-Beam Supreme), else a resistor divider, when no fuel gauge answered
//----------------------------------------
void diyBatteryUpdate()
{
    if (productVariant != RTK_DIY || online.batteryFuelGauge)
        return;
    static uint32_t lastRead = 0;
    if (lastRead && (millis() - lastRead) < 5000)
        return;
    lastRead = millis();

    if (diyPowerBattery())
        return;
    if (settings.diyPowerType != DIY_POWER_M5_CORE2) // AXP192 already set batteryVoltage
    {
        if (settings.diyPinBatteryAdc < 0)
            return;
        if (settings.diyPinBatteryEnable >= 0)
        {
            digitalWrite(settings.diyPinBatteryEnable, settings.diyBatteryEnableActiveHigh ? HIGH : LOW);
            delay(2);
        }
        uint32_t mv = 0;
        for (int i = 0; i < 8; i++)
            mv += analogReadMilliVolts(settings.diyPinBatteryAdc);
        if (settings.diyPinBatteryEnable >= 0)
            digitalWrite(settings.diyPinBatteryEnable, settings.diyBatteryEnableActiveHigh ? LOW : HIGH);
        batteryVoltage = (mv / 8.0f) / 1000.0f * settings.diyBatteryDividerRatio;
    }

    // Single-cell Li-ion resting voltage curve (approximate, 25 C)
    static const float v[] = {3.30, 3.50, 3.60, 3.70, 3.75, 3.80, 3.85, 3.95, 4.05, 4.20};
    static const int pct[] = {0, 5, 10, 25, 40, 50, 60, 75, 90, 100};
    int percent = 0;
    if (batteryVoltage >= v[9])
        percent = 100;
    else
        for (int i = 1; i < 10; i++)
            if (batteryVoltage < v[i])
            {
                percent = pct[i - 1] + (int)((batteryVoltage - v[i - 1]) / (v[i] - v[i - 1]) * (pct[i] - pct[i - 1]));
                break;
            }
    if (percent < 0)
        percent = 0;
    batteryLevelPercent = percent;
}

//----------------------------------------
// Print the DIY hardware configuration
//----------------------------------------
static void diyPrintValue(const DiyMenuItem &m)
{
    const RTK_Settings_Entry *e = diyEntry(m.name);
    double v = diyGetValue(e);
    switch (m.kind)
    {
    case DIY_KIND_SELECT:
        systemPrintf("%s", ((int)v >= 0 && (int)v < m.optionCount) ? m.options[(int)v] : "?");
        break;
    case DIY_KIND_CHECK:
        systemPrint(v ? "yes" : "no");
        break;
    case DIY_KIND_FLOAT:
        systemPrintf("%g", v);
        break;
    case DIY_KIND_PIN:
        if ((int)v < 0)
            systemPrint("-");
        else
            systemPrintf("GPIO%d", (int)v);
        break;
    default:
        systemPrintf("%ld", (long)v);
        break;
    }
}

void diyPrintHardware()
{
#ifdef DIY_BOARD
    systemPrintf("Board: %s (%s, %s)\r\n", DIY_BOARD_NAME, DIY_BOARD_ID, CONFIG_IDF_TARGET);
#endif // DIY_BOARD
    systemPrintf("GNSS: %s, ESP32 on receiver UART%d at %d bps\r\n",
                 diyGnssTypeNames[settings.diyGnssType < DIY_GNSS_TYPE_MAX ? settings.diyGnssType : 0], diyGnssEspUart(),
                 diyGnssCommunicationRate());
    systemPrintf("IMU: %s\r\n", diyImuTypeNames[settings.diyImuType < DIY_IMU_TYPE_MAX ? settings.diyImuType : 0]);
    systemPrintf("Display: %s, touch: %s\r\n",
                 diyDisplayTypeNames[settings.diyDisplayType < DIY_DISPLAY_TYPE_MAX ? settings.diyDisplayType : 0],
                 diyTouchTypeNames[settings.diyTouchType < DIY_TOUCH_TYPE_MAX ? settings.diyTouchType : 0]);
    systemPrintf("LoRa: %s%s, power: %s\r\n",
                 diyLoraTypeNames[settings.diyLoraType < DIY_LORA_TYPE_MAX ? settings.diyLoraType : 0],
                 (settings.diyLoraType && !settings.diyLoraEnable) ? " (off)" : "",
                 diyPowerTypeNames[settings.diyPowerType < DIY_POWER_TYPE_MAX ? settings.diyPowerType : 0]);
    systemPrint("Pins:");
    int n = 0;
    for (int i = 0; i < diyMenuItemCount; i++)
    {
        if (diyMenuItems[i].kind != DIY_KIND_PIN)
            continue;
        int v = (int)diyGetValue(diyEntry(diyMenuItems[i].name));
        if (v < 0)
            continue;
        systemPrintf("%s %s %d", (n % 6) ? "," : (n ? "\r\n     " : ""), diyMenuItems[i].name + 6, v);
        n++;
    }
    systemPrintln();
#ifdef COMPILE_DIY_TILT
    if (present.imu_diy)
        systemPrintf("Tilt: %s\r\n", diyTiltStatusText());
#endif
}

//----------------------------------------
// Serial menu: System menu 'w'. Groups and items come from tools/diy_settings.py.
//----------------------------------------
static bool diyMenuEdit(const DiyMenuItem &m)
{
    const RTK_Settings_Entry *e = diyEntry(m.name);
    if (!e)
        return false;
    systemPrintf("%s (now ", m.label);
    diyPrintValue(m);
    systemPrintln(")");
    if (m.kind == DIY_KIND_SELECT)
    {
        for (int i = 0; i < m.optionCount; i++)
            systemPrintf("  %d) %s\r\n", i, m.options[i]);
        long v = getUserInputNumber();
        if (v < 0 || v >= m.optionCount)
            return false;
        diySetValue(e, v);
        return true;
    }
    if (m.kind == DIY_KIND_CHECK)
    {
        diySetValue(e, diyGetValue(e) ? 0 : 1);
        return true;
    }
    if (m.kind == DIY_KIND_FLOAT)
    {
        double d;
        systemPrint("Value: ");
        if (getUserInputDouble(&d) != INPUT_RESPONSE_VALID)
            return false;
        diySetValue(e, d);
        return true;
    }
    systemPrint(m.kind == DIY_KIND_PIN ? "GPIO (-1 = not connected): " : "Value: ");
    long v = getUserInputNumber();
    if (v == INPUT_RESPONSE_GETNUMBER_EXIT || v == INPUT_RESPONSE_GETNUMBER_TIMEOUT)
        return false;
    if (m.kind == DIY_KIND_PIN && (v < -1 || v >= SOC_GPIO_PIN_COUNT))
    {
        systemPrintln("Error: pin out of range");
        return false;
    }
    diySetValue(e, v);
    return true;
}

static bool diyMenuGroup(int group)
{
    bool changed = false;
    while (1)
    {
        systemPrintln();
        systemPrintf("Menu: DIY Hardware - %s (changes apply after a reboot)\r\n", diyMenuGroups[group]);
        int map[64], n = 0;
        for (int i = 0; i < diyMenuItemCount && n < 64; i++)
        {
            if (diyMenuItems[i].group != group)
                continue;
            map[n++] = i;
            systemPrintf("%d) %s: ", n, diyMenuItems[i].label);
            diyPrintValue(diyMenuItems[i]);
            systemPrintln();
        }
        systemPrintln("x) Exit");
        long incoming = getUserInputNumber();
        if (incoming == INPUT_RESPONSE_GETNUMBER_EXIT || incoming == INPUT_RESPONSE_GETNUMBER_TIMEOUT)
            break;
        if (incoming < 1 || incoming > n)
        {
            printUnknown((int)incoming);
            continue;
        }
        const DiyMenuItem &m = diyMenuItems[map[incoming - 1]];
        if (diyMenuEdit(m))
        {
            changed = true;
            if (!strcmp(m.name, "diyGnssType"))
                settings.detectedGnssReceiver = GNSS_RECEIVER_UNKNOWN;
        }
    }
    return changed;
}

void menuDiyHardware()
{
    if (productVariant != RTK_DIY)
        return;
    bool changed = false;
    while (1)
    {
        systemPrintln();
        systemPrintln("Menu: DIY Hardware (changes apply after a reboot)");
        diyPrintHardware();
        for (int g = 0; g < diyMenuGroupCount; g++)
            systemPrintf("%d) %s\r\n", g + 1, diyMenuGroups[g]);
        int calibrate = diyMenuGroupCount + 1;
        int redetect = diyMenuGroupCount + 2;
        systemPrintf("%d) Accelerometer 6-position calibration (I2C / UART IMUs)\r\n", calibrate);
        systemPrintf("%d) Re-detect the GNSS receiver at next boot\r\n", redetect);
        systemPrintln("x) Exit");

        long incoming = getUserInputNumber();
        if (incoming == INPUT_RESPONSE_GETNUMBER_EXIT || incoming == INPUT_RESPONSE_GETNUMBER_TIMEOUT)
            break;
        if (incoming >= 1 && incoming <= diyMenuGroupCount)
            changed |= diyMenuGroup(incoming - 1);
        else if (incoming == calibrate)
        {
#ifdef COMPILE_DIY_TILT
            changed |= diyAccelCalibrate();
#else
            systemPrintln("Tilt support is not compiled into this build");
#endif
        }
        else if (incoming == redetect)
        {
            settings.detectedGnssReceiver = GNSS_RECEIVER_UNKNOWN;
            changed = true;
        }
        else
            printUnknown((int)incoming);
    }
    if (changed)
    {
        diyCheckPins(true);
        recordSystemSettings();
        systemPrintln("DIY settings saved. Reboot to apply them.");
    }
}
