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

int diyCheckPins(bool print)
{
    struct
    {
        const char *name;
        int8_t pin;
        bool output;
    } pins[] = {
        {"GNSS TX", settings.diyPinGnssTx, true},       {"GNSS RX", settings.diyPinGnssRx, false},
        {"GNSS reset", settings.diyPinGnssReset, true}, {"GNSS PPS", settings.diyPinGnssPps, false},
        {"I2C SDA", settings.diyPinI2cSda, true},       {"I2C SCL", settings.diyPinI2cScl, true},
        {"IMU TX", settings.diyPinImuTx, true},         {"IMU RX", settings.diyPinImuRx, false},
        {"Button", settings.diyPinButton, false},       {"Status LED", settings.diyPinStatusLed, true},
        {"Battery ADC", settings.diyPinBatteryAdc, false}, {"Charger STAT", settings.diyPinChargerStat, false},
        {"SD CS", settings.diyPinSdCs, true},           {"SPI SCK", settings.diyPinSpiSck, true},
        {"SPI MOSI", settings.diyPinSpiMosi, true},     {"SPI MISO", settings.diyPinSpiMiso, false},
    };
    const int count = sizeof(pins) / sizeof(pins[0]);
    int problems = 0;
    for (int i = 0; i < count; i++)
    {
        if (pins[i].pin < 0)
            continue;
        if (pins[i].pin >= SOC_GPIO_PIN_COUNT)
        {
            if (print)
                systemPrintf("DIY pin error: %s on GPIO%d does not exist on this chip\r\n", pins[i].name, pins[i].pin);
            problems++;
            continue;
        }
        if (diyPinIsFlash(pins[i].pin))
        {
            if (print)
                systemPrintf("DIY pin error: %s on GPIO%d is used by flash/PSRAM\r\n", pins[i].name, pins[i].pin);
            problems++;
        }
        if (pins[i].output && diyPinIsInputOnly(pins[i].pin))
        {
            if (print)
                systemPrintf("DIY pin error: %s on GPIO%d is an input-only pin\r\n", pins[i].name, pins[i].pin);
            problems++;
        }
        for (int j = i + 1; j < count; j++)
            if (pins[j].pin == pins[i].pin)
            {
                if (print)
                    systemPrintf("DIY pin conflict: %s and %s both use GPIO%d\r\n", pins[i].name, pins[j].name,
                                 pins[i].pin);
                problems++;
            }
#if CONFIG_IDF_TARGET_ESP32
        if (pins[i].pin == 1 || pins[i].pin == 3)
        {
            if (print)
                systemPrintf("DIY pin warning: %s on GPIO%d shares UART0 with the serial console\r\n", pins[i].name,
                             pins[i].pin);
        }
#endif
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
        pinMode(pin_microSD_CS, OUTPUT);
        gpioSdDeselectCard();
        beginSPI(true);
    }

    // Display: I2C OLEDs supported by the SparkFun Qwiic OLED library (SSD1306 128x64, 64x48)
    if (haveI2c && settings.diyDisplayType == 1)
    {
        present.display_i2c0 = true;
        present.display_type = DISPLAY_128x64;
        present.i2c0BusSpeed_400 = true;
    }
    else if (haveI2c && settings.diyDisplayType == 2)
    {
        present.display_i2c0 = true;
        present.display_type = DISPLAY_64x48;
        present.i2c0BusSpeed_400 = true;
    }
    else
        present.display_type = DISPLAY_MAX_NONE;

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
// Battery voltage through a resistor divider, when no fuel gauge answered
//----------------------------------------
void diyBatteryUpdate()
{
    if (productVariant != RTK_DIY || settings.diyPinBatteryAdc < 0 || online.batteryFuelGauge)
        return;
    static uint32_t lastRead = 0;
    if (lastRead && (millis() - lastRead) < 5000)
        return;
    lastRead = millis();

    uint32_t mv = 0;
    for (int i = 0; i < 8; i++)
        mv += analogReadMilliVolts(settings.diyPinBatteryAdc);
    batteryVoltage = (mv / 8.0f) / 1000.0f * settings.diyBatteryDividerRatio;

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
void diyPrintHardware()
{
#ifdef DIY_BOARD
    systemPrintf("Board: %s (%s, %s)\r\n", DIY_BOARD_NAME, DIY_BOARD_ID, CONFIG_IDF_TARGET);
#endif // DIY_BOARD
    systemPrintf("GNSS: %s, ESP32 on receiver UART%d at %d bps\r\n",
                 diyGnssTypeNames[settings.diyGnssType < DIY_GNSS_TYPE_MAX ? settings.diyGnssType : 0], diyGnssEspUart(),
                 diyGnssCommunicationRate());
    systemPrintf("IMU: %s\r\n", diyImuTypeNames[settings.diyImuType < DIY_IMU_TYPE_MAX ? settings.diyImuType : 0]);
    systemPrintf("Pins: GNSS TX %d RX %d reset %d PPS %d | I2C SDA %d SCL %d | IMU TX %d RX %d\r\n",
                 settings.diyPinGnssTx, settings.diyPinGnssRx, settings.diyPinGnssReset, settings.diyPinGnssPps,
                 settings.diyPinI2cSda, settings.diyPinI2cScl, settings.diyPinImuTx, settings.diyPinImuRx);
    systemPrintf("      button %d, LED %d%s, battery ADC %d (x%0.2f), charger STAT %d, SD CS %d SCK %d MOSI %d MISO %d\r\n",
                 settings.diyPinButton, settings.diyPinStatusLed, settings.diyStatusLedActiveLow ? " (active low)" : "",
                 settings.diyPinBatteryAdc, settings.diyBatteryDividerRatio, settings.diyPinChargerStat,
                 settings.diyPinSdCs, settings.diyPinSpiSck, settings.diyPinSpiMosi, settings.diyPinSpiMiso);
#ifdef COMPILE_DIY_TILT
    if (present.imu_diy)
        systemPrintf("Tilt: %s\r\n", diyTiltStatusText());
#endif
}

//----------------------------------------
// Serial menu: System menu 'w'
//----------------------------------------
static void diyMenuPin(const char *name, int8_t *pin)
{
    systemPrintf("Enter GPIO for %s (-1 = not connected, current %d): ", name, *pin);
    long v = getUserInputNumber();
    if (v == INPUT_RESPONSE_GETNUMBER_EXIT || v == INPUT_RESPONSE_GETNUMBER_TIMEOUT)
        return;
    if (v < -1 || v >= SOC_GPIO_PIN_COUNT)
    {
        systemPrintln("Error: pin out of range");
        return;
    }
    *pin = (int8_t)v;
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
        systemPrintln("1) GNSS receiver type");
        systemPrintln("2) GNSS baud rate (0 = receiver default)");
        systemPrintln("3) Receiver UART wired to the ESP32");
        systemPrintln("4) GNSS TX / RX / reset / PPS pins");
        systemPrintln("5) I2C SDA / SCL pins");
        systemPrintln("6) IMU type");
        systemPrintln("7) IMU TX / RX pins");
        systemPrintln("8) Button / status LED / battery ADC / charger STAT pins");
        systemPrintln("9) microSD CS / SCK / MOSI / MISO pins");
        systemPrintln("10) Display type (0 none, 1 OLED 128x64, 2 OLED 64x48)");
        systemPrintln("11) IMU mounting angles");
        systemPrintln("12) Re-detect the GNSS receiver at next boot");
        systemPrintln("x) Exit");

        long incoming = getUserInputNumber();
        if (incoming == INPUT_RESPONSE_GETNUMBER_EXIT || incoming == INPUT_RESPONSE_GETNUMBER_TIMEOUT)
            break;
        if (incoming == 1)
        {
            for (int i = 0; i < DIY_GNSS_TYPE_MAX; i++)
                systemPrintf("  %d) %s\r\n", i, diyGnssTypeNames[i]);
            long v = getUserInputNumber();
            if (v >= 0 && v < DIY_GNSS_TYPE_MAX)
            {
                settings.diyGnssType = v;
                settings.detectedGnssReceiver = GNSS_RECEIVER_UNKNOWN;
                changed = true;
            }
        }
        else if (incoming == 2)
        {
            systemPrint("Baud: ");
            long v = getUserInputNumber();
            if (v >= 0 && v <= 921600)
            {
                settings.diyGnssBaud = v;
                changed = true;
            }
        }
        else if (incoming == 3)
        {
            systemPrint("Receiver UART number (1-3): ");
            long v = getUserInputNumber();
            if (v >= 1 && v <= 3)
            {
                settings.diyGnssUart = v;
                changed = true;
            }
        }
        else if (incoming == 4)
        {
            diyMenuPin("GNSS TX (ESP32 TX -> receiver RX)", &settings.diyPinGnssTx);
            diyMenuPin("GNSS RX (receiver TX -> ESP32 RX)", &settings.diyPinGnssRx);
            diyMenuPin("GNSS reset", &settings.diyPinGnssReset);
            diyMenuPin("GNSS PPS", &settings.diyPinGnssPps);
            changed = true;
        }
        else if (incoming == 5)
        {
            diyMenuPin("I2C SDA", &settings.diyPinI2cSda);
            diyMenuPin("I2C SCL", &settings.diyPinI2cScl);
            changed = true;
        }
        else if (incoming == 6)
        {
            for (int i = 0; i < DIY_IMU_TYPE_MAX; i++)
                systemPrintf("  %d) %s\r\n", i, diyImuTypeNames[i]);
            long v = getUserInputNumber();
            if (v >= 0 && v < DIY_IMU_TYPE_MAX)
            {
                settings.diyImuType = v;
                changed = true;
            }
        }
        else if (incoming == 7)
        {
            diyMenuPin("IMU TX (ESP32 TX -> IMU RX)", &settings.diyPinImuTx);
            diyMenuPin("IMU RX (IMU TX -> ESP32 RX)", &settings.diyPinImuRx);
            changed = true;
        }
        else if (incoming == 8)
        {
            diyMenuPin("button", &settings.diyPinButton);
            diyMenuPin("status LED", &settings.diyPinStatusLed);
            diyMenuPin("battery ADC", &settings.diyPinBatteryAdc);
            diyMenuPin("charger STAT", &settings.diyPinChargerStat);
            changed = true;
        }
        else if (incoming == 9)
        {
            diyMenuPin("SD CS", &settings.diyPinSdCs);
            diyMenuPin("SPI SCK", &settings.diyPinSpiSck);
            diyMenuPin("SPI MOSI", &settings.diyPinSpiMosi);
            diyMenuPin("SPI MISO", &settings.diyPinSpiMiso);
            changed = true;
        }
        else if (incoming == 10)
        {
            systemPrint("Display type: ");
            long v = getUserInputNumber();
            if (v >= 0 && v <= 2)
            {
                settings.diyDisplayType = v;
                changed = true;
            }
        }
        else if (incoming == 11)
        {
            double d;
            systemPrint("Mount roll (deg): ");
            if (getUserInputDouble(&d) == INPUT_RESPONSE_VALID)
                settings.diyImuMountRoll = d;
            systemPrint("Mount pitch (deg): ");
            if (getUserInputDouble(&d) == INPUT_RESPONSE_VALID)
                settings.diyImuMountPitch = d;
            systemPrint("Mount yaw (deg): ");
            if (getUserInputDouble(&d) == INPUT_RESPONSE_VALID)
                settings.diyImuMountYaw = d;
            changed = true;
        }
        else if (incoming == 12)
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
