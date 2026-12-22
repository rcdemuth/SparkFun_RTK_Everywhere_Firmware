/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
DiyUi.ino  (DIY builder fork)

  The DIY builder's screens and controls on the board's own hardware:
    * Status screen and menu on TFT, small OLED, e-paper and 16x2 LCD panels (drivers: DiyDisplay.cpp).
      The SparkFun OLED screens and SSD1306 / SSD1315 128x64 panels keep the upstream Display.ino UI.
    * Touch: XPT2046 (SPI, bit-banged when no SPI host is free, as on the CYD), FT6336 / FT5x06 and
      CST816 (I2C, main or second bus).
    * Up to four buttons with functions (DIY_BUTTON_FUNC_e), an EC11 rotary encoder, a 4x4 keypad.
    * Up to four LEDs with functions (DIY_LED_FUNC_e) and a WS2812B / SK6812 / APA102 strip.
  Drawing runs in its own low-priority task so a slow e-paper refresh never stalls loop().

  Menu use: MENU_NEXT / PREV / SELECT / BACK buttons, the encoder (turn, push, long push = back),
  the keypad (2/A up, 8/B down, 5/#/D select, * /C back, 1-9 jump) or touch (tap a row). With a single
  menu button, a short press moves and a long press selects.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

//----------------------------------------
// SPI hosts: the default SPI object (VSPI / FSPI) and one more (HSPI). The microSD claims the default
// one in diyApplySettings(); the display, touch and LoRa radio share a host when their pins match.
//----------------------------------------
struct DiySpiSlot
{
    SPIClass *spi;
    int8_t sck, miso, mosi;
    bool used;
    bool external; // owned by a library (Heltec e-paper)
};
static DiySpiSlot diySpiSlots[2] = {{nullptr, -1, -1, -1, false, false}, {nullptr, -1, -1, -1, false, false}};

static void diySpiInit()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    diySpiSlots[0].spi = &SPI;
    if (present.microSd && settings.diyPinSpiSck >= 0)
    {
        diySpiSlots[0].sck = settings.diyPinSpiSck;
        diySpiSlots[0].miso = settings.diyPinSpiMiso;
        diySpiSlots[0].mosi = settings.diyPinSpiMosi;
        diySpiSlots[0].used = true;
    }
    if (settings.diyDisplayType != DIY_DISPLAY_NONE && diyDisplayOwnsHspi(settings.diyDisplayType))
    {
        diySpiSlots[1].used = true;
        diySpiSlots[1].external = true;
    }
}

SPIClass *diySpiFor(int8_t sck, int8_t miso, int8_t mosi)
{
    diySpiInit();
    if (sck < 0 || mosi < 0)
        return nullptr;
    for (auto &s : diySpiSlots)
        if (s.used && !s.external && s.sck == sck && s.mosi == mosi && (miso < 0 || s.miso < 0 || s.miso == miso))
        {
            if (s.miso < 0 && miso >= 0)
            {
                // A device that reads joins a write-only bus: restart it with MISO
                s.spi->end();
                s.spi->begin(sck, miso, mosi);
                s.miso = miso;
            }
            return s.spi;
        }
    for (int i = 0; i < 2; i++)
    {
        DiySpiSlot &s = diySpiSlots[i];
        if (s.used)
            continue;
        if (!s.spi)
            s.spi = new SPIClass(HSPI);
        if (!s.spi)
            return nullptr;
        s.spi->begin(sck, miso, mosi);
        s.sck = sck;
        s.miso = miso;
        s.mosi = mosi;
        s.used = true;
        return s.spi;
    }
    return nullptr; // ESP32 / S3 have two usable SPI hosts
}

#ifdef COMPILE_DIY_UI

#include <Adafruit_DotStar.h>

//----------------------------------------
// State
//----------------------------------------
static bool diyUiStarted = false;
static bool diyUiDisplay = false; // DiyDisplay draws (not the upstream screens)
static bool diyBacklightOn = true;
static char diyUiMessage[40] = "";
static uint32_t diyUiMessageMs = 0;

static bool diyMenuOpen = false;
static int diyMenuSel = 0;
static int diyMenuTop = 0;
static uint32_t diyMenuLastUse = 0;
static bool diyUrgent = false;

// Drawing task
static TaskHandle_t diyUiTaskHandle = nullptr;
static SemaphoreHandle_t diyUiMutex = nullptr;
static DiyLine diyUiLines[16];
static int diyUiLineCount = 0;
static volatile bool diyUiDirty = false;

static void diyUiSay(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(diyUiMessage, sizeof(diyUiMessage), fmt, ap);
    va_end(ap);
    diyUiMessageMs = millis();
    systemPrintf("DIY: %s\r\n", diyUiMessage);
}

//----------------------------------------
// Actions shared by the menu and the buttons
//----------------------------------------
enum DiyAction
{
    DIY_ACT_ROVER_BASE = 0,
    DIY_ACT_RESTART_SURVEY,
    DIY_ACT_BT_MODE,
    DIY_ACT_BT_PAIR,
    DIY_ACT_TILT_REALIGN,
    DIY_ACT_MARK,
    DIY_ACT_WEB_CONFIG,
    DIY_ACT_FIRMWARE,
    DIY_ACT_BACKLIGHT,
    DIY_ACT_POWER_OFF,
    DIY_ACT_CLOSE,
    DIY_ACT_COUNT,
};

static const char *diyActionLabel(int a, char *buf, size_t n)
{
    switch (a)
    {
    case DIY_ACT_ROVER_BASE:
        return inBaseMode() ? "Switch to Rover" : "Switch to Base";
    case DIY_ACT_RESTART_SURVEY:
        return "Restart base survey";
    case DIY_ACT_BT_MODE:
        snprintf(buf, n, "Bluetooth: %s",
                 settings.bluetoothRadioType == BLUETOOTH_RADIO_SPP           ? "SPP"
                 : settings.bluetoothRadioType == BLUETOOTH_RADIO_BLE         ? "BLE"
                 : settings.bluetoothRadioType == BLUETOOTH_RADIO_SPP_AND_BLE ? "SPP+BLE"
                                                                              : "off");
        return buf;
    case DIY_ACT_BT_PAIR:
        return "Bluetooth pairing";
    case DIY_ACT_TILT_REALIGN:
        return "Restart tilt alignment";
    case DIY_ACT_MARK:
        return "Mark point";
    case DIY_ACT_WEB_CONFIG:
        return inWebConfigMode() ? "Leave Web Config" : "Web Config (Wi-Fi)";
    case DIY_ACT_FIRMWARE:
        return "Update firmware";
    case DIY_ACT_BACKLIGHT:
        return "Screen off";
    case DIY_ACT_POWER_OFF:
        return "Power off";
    default:
        return "Back";
    }
}

static void diyMarkPoint()
{
    if (!gnss || !online.gnss)
    {
        diyUiSay("Mark: no GNSS");
        return;
    }
    static int count = 0;
    char line[160];
    snprintf(line, sizeof(line), "%d,%04d-%02d-%02dT%02d:%02d:%02dZ,%0.9f,%0.9f,%0.3f,%s,%0.3f,%s\r\n", ++count,
             gnss->getYear(), gnss->getMonth(), gnss->getDay(), gnss->getHour(), gnss->getMinute(), gnss->getSecond(),
             gnss->getLatitude(), gnss->getLongitude(), gnss->getAltitude(),
             gnss->isRTKFix() ? "RTK fix" : gnss->isRTKFloat() ? "RTK float" : gnss->isFixed() ? "GNSS" : "none",
             gnss->getHorizontalAccuracy(), diyTiltIsCorrecting() ? "antenna (tip in NMEA)" : "antenna");
    systemPrint("DIY mark: ");
    systemPrint(line);
    bool saved = false;
    if (online.microSD && sdCardSemaphore && xSemaphoreTake(sdCardSemaphore, fatSemaphore_longWait_ms) == pdPASS)
    {
        markSemaphore(FUNCTION_FILEMANAGER_OPEN1);
        SdFile f;
        bool isNew = !sd->exists("/waypoints.csv");
        if (f.open("/waypoints.csv", O_CREAT | O_APPEND | O_WRITE))
        {
            if (isNew)
                f.print("n,time,latitude,longitude,height_m,solution,h_accuracy_m,position\r\n");
            f.print(line);
            f.close();
            saved = true;
        }
        xSemaphoreGive(sdCardSemaphore);
    }
    diyUiSay("Point %d %s", count, saved ? "saved to SD" : "(serial only)");
}

static void diyPowerOffNow()
{
    diyUiSay("Powering off");
    diyDisplaySetBacklight(false);
    endSD(false, false);
    if (gnss)
        gnss->standby();
    systemFlush();
    diyPowerOff(); // PMIC boards switch off here
#if CONFIG_IDF_TARGET_ESP32
    // Classic ESP32: the deep-sleep code does not fit in IRAM next to RTK Everywhere (docs/MEMORY.md).
    // Stop here like upstream powerDown(); remove power with the board's switch.
    powerDown(false);
#else
    // Deep sleep, wake on the first button that can wake the chip
    int8_t wake = settings.diyPinBtn0 >= 0 ? settings.diyPinBtn0 : settings.diyPinButton;
    if (wake >= 0 && esp_sleep_is_valid_wakeup_gpio((gpio_num_t)wake))
        esp_sleep_enable_ext0_wakeup((gpio_num_t)wake, 0);
    esp_deep_sleep_start();
#endif
}

static void diyRunAction(int a)
{
    switch (a)
    {
    case DIY_ACT_ROVER_BASE:
        if (inBaseMode())
        {
            requestChangeState(STATE_ROVER_NOT_STARTED);
            diyUiSay("Rover mode");
        }
        else
        {
            requestChangeState(STATE_BASE_NOT_STARTED);
            diyUiSay("Base mode");
        }
        break;
    case DIY_ACT_RESTART_SURVEY:
        if (inBaseMode())
        {
            requestChangeState(STATE_BASE_NOT_STARTED);
            diyUiSay("Base restarted");
        }
        else
            diyUiSay("Not in base mode");
        break;
    case DIY_ACT_BT_MODE: {
        BluetoothRadioType_e t = settings.bluetoothRadioType;
#if defined(CONFIG_BT_CLASSIC_ENABLED)
        t = (t == BLUETOOTH_RADIO_SPP_AND_BLE) ? BLUETOOTH_RADIO_SPP
            : (t == BLUETOOTH_RADIO_SPP)       ? BLUETOOTH_RADIO_BLE
                                               : BLUETOOTH_RADIO_SPP_AND_BLE;
#else
        t = BLUETOOTH_RADIO_BLE; // ESP32-S3: BLE only
#endif
        settings.bluetoothRadioType = t;
        recordSystemSettings();
        bluetoothStop();
        bluetoothStart();
        diyUiSay("Bluetooth restarted");
        break;
    }
    case DIY_ACT_BT_PAIR:
        bluetoothStop();
        bluetoothStart();
        diyUiSay("Bluetooth: pair now");
        break;
    case DIY_ACT_TILT_REALIGN:
        diyTiltRealign();
        diyUiSay("Tilt: hold still, then rock");
        break;
    case DIY_ACT_MARK:
        diyMarkPoint();
        break;
    case DIY_ACT_WEB_CONFIG:
        if (inWebConfigMode())
            requestChangeState(STATE_ROVER_NOT_STARTED);
        else
        {
            requestChangeState(STATE_WEB_CONFIG_NOT_STARTED);
            diyUiSay("Web Config: join the AP");
        }
        break;
    case DIY_ACT_FIRMWARE:
        if (settings.wifiNetworks[0].ssid[0])
        {
            otaRequestFirmwareUpdate = true; // otaUpdate() checks the fork's release feed over Wi-Fi
            diyUiSay("Checking for update");
        }
        else
        {
            requestChangeState(STATE_WEB_CONFIG_NOT_STARTED);
            diyUiSay("No Wi-Fi: upload in Web Config");
        }
        break;
    case DIY_ACT_BACKLIGHT:
        diyBacklightOn = !diyBacklightOn;
        diyDisplaySetBacklight(diyBacklightOn);
        diyPowerBacklight(diyBacklightOn);
        break;
    case DIY_ACT_POWER_OFF:
        diyPowerOffNow();
        break;
    default:
        break;
    }
}

//----------------------------------------
// Menu navigation
//----------------------------------------
static void diyMenuMove(int d)
{
    if (!diyMenuOpen)
    {
        diyMenuOpen = true;
        diyMenuSel = 0;
    }
    else
        diyMenuSel = (diyMenuSel + d + DIY_ACT_COUNT) % DIY_ACT_COUNT;
    diyMenuLastUse = millis();
    diyUrgent = true;
}

static void diyMenuSelect()
{
    diyMenuLastUse = millis();
    diyUrgent = true;
    if (!diyMenuOpen)
    {
        diyMenuOpen = true;
        diyMenuSel = 0;
        return;
    }
    int a = diyMenuSel;
    diyMenuOpen = false;
    if (a != DIY_ACT_CLOSE)
        diyRunAction(a);
}

static void diyMenuBack()
{
    diyMenuOpen = false;
    diyUrgent = true;
}

static void diyButtonFunction(uint8_t func, bool longPress, bool singleMenuButton)
{
    if (!diyBacklightOn && func != DIY_BTN_POWER_SLEEP)
    {
        // First press wakes the screen
        diyBacklightOn = true;
        diyDisplaySetBacklight(true);
        diyPowerBacklight(true);
        return;
    }
    switch (func)
    {
    case DIY_BTN_POWER_SLEEP:
        if (longPress)
            diyPowerOffNow();
        else
            diyRunAction(DIY_ACT_BACKLIGHT);
        break;
    case DIY_BTN_MENU_NEXT:
        if (singleMenuButton && longPress)
            diyMenuSelect();
        else
            diyMenuMove(+1);
        break;
    case DIY_BTN_MENU_PREV:
        diyMenuMove(-1);
        break;
    case DIY_BTN_MENU_SELECT:
        longPress ? diyMenuBack() : diyMenuSelect();
        break;
    case DIY_BTN_MENU_BACK:
        diyMenuBack();
        break;
    case DIY_BTN_GNSS_MODE_SWITCH:
        diyRunAction(DIY_ACT_ROVER_BASE);
        break;
    case DIY_BTN_COMMS_MODE_SWITCH:
        diyRunAction(DIY_ACT_BT_MODE);
        break;
    case DIY_BTN_BT_PAIRING:
        diyRunAction(DIY_ACT_BT_PAIR);
        break;
    case DIY_BTN_FIRMWARE_UPDATE:
        diyRunAction(DIY_ACT_FIRMWARE);
        break;
    case DIY_BTN_MARK_WAYPOINT:
        diyRunAction(DIY_ACT_MARK);
        break;
    case DIY_BTN_ZERO_TILT_IMU:
        diyRunAction(DIY_ACT_TILT_REALIGN);
        break;
    case DIY_BTN_TOGGLE_WIFI_AP:
        diyRunAction(DIY_ACT_WEB_CONFIG);
        break;
    case DIY_BTN_DISPLAY_BACKLIGHT:
        diyRunAction(DIY_ACT_BACKLIGHT);
        break;
    case DIY_BTN_BASE_RESTART_SURVEY:
        diyRunAction(DIY_ACT_RESTART_SURVEY);
        break;
    default:
        break;
    }
}

//----------------------------------------
// Buttons (active low, internal pull-up), short / long press
//----------------------------------------
struct DiyButton
{
    int8_t pin;
    bool activeHigh;
    bool latching;
    uint8_t func;
    bool down;
    bool longDone;
    uint32_t changeMs, downMs;
};
static DiyButton diyButtons[4];
static bool diySingleMenuButton = false;

static void diyButtonsBegin()
{
    int8_t pins[4] = {settings.diyPinBtn0, settings.diyPinBtn1, settings.diyPinBtn2, settings.diyPinBtn3};
    uint8_t funcs[4] = {settings.diyBtnFunc0, settings.diyBtnFunc1, settings.diyBtnFunc2, settings.diyBtnFunc3};
    int menuButtons = 0;
    bool haveNext = false;
    for (int i = 0; i < 4; i++)
    {
        diyButtons[i] = {pins[i], (bool)((settings.diyBtnActiveHighMask >> i) & 1),
                         (bool)((settings.diyBtnLatchMask >> i) & 1), funcs[i], false, false, 0, 0};
        if (pins[i] < 0 || funcs[i] == DIY_BTN_NONE)
        {
            diyButtons[i].pin = -1;
            continue;
        }
        pinMode(pins[i], ((settings.diyBtnPullDownMask >> i) & 1) ? INPUT_PULLDOWN : INPUT_PULLUP);
        if (funcs[i] >= DIY_BTN_MENU_NEXT && funcs[i] <= DIY_BTN_MENU_BACK)
            menuButtons++;
        if (funcs[i] == DIY_BTN_MENU_NEXT)
            haveNext = true;
    }
    diySingleMenuButton = haveNext && menuButtons == 1;
}

// Latching switches (toggle, rocker, slide, key, rotary positions): the position is the command
static void diyButtonPosition(uint8_t func, bool on)
{
    switch (func)
    {
    case DIY_BTN_GNSS_MODE_SWITCH:
        if (on != inBaseMode())
            diyRunAction(DIY_ACT_ROVER_BASE);
        break;
    case DIY_BTN_TOGGLE_WIFI_AP:
        if (on != inWebConfigMode())
            diyRunAction(DIY_ACT_WEB_CONFIG);
        break;
    case DIY_BTN_DISPLAY_BACKLIGHT:
        if (on == diyBacklightOn)
            diyRunAction(DIY_ACT_BACKLIGHT); // on = screen off
        break;
    default:
        if (on)
            diyButtonFunction(func, false, false); // other functions fire when the switch is turned on
        break;
    }
}

static void diyButtonsUpdate()
{
    uint32_t now = millis();
    static bool first = true;
    for (auto &b : diyButtons)
    {
        if (b.pin < 0)
            continue;
        bool down = digitalRead(b.pin) == (b.activeHigh ? HIGH : LOW);
        if (b.latching)
        {
            // Apply the start-up position once the state machine runs, then every debounced change
            if ((first && now > 5000) || (down != b.down && (now - b.changeMs) > settings.diyBtnDebounceMs))
            {
                b.changeMs = now;
                b.down = down;
                if (now > 5000)
                    diyButtonPosition(b.func, down);
            }
            continue;
        }
        if (down != b.down && (now - b.changeMs) > settings.diyBtnDebounceMs)
        {
            b.changeMs = now;
            b.down = down;
            if (down)
            {
                b.downMs = now;
                b.longDone = false;
            }
            else if (!b.longDone)
                diyButtonFunction(b.func, false, diySingleMenuButton);
        }
        if (b.down && !b.longDone && (now - b.downMs) > 800)
        {
            b.longDone = true;
            diyButtonFunction(b.func, true, diySingleMenuButton);
        }
    }
    if (now > 5000)
        first = false;
}

//----------------------------------------
// EC11 rotary encoder: quadrature decoded in interrupts, push button polled
//----------------------------------------
static volatile int32_t diyEncCount = 0;
static volatile uint8_t diyEncState = 0;
static int8_t diyEncPinA = -1, diyEncPinB = -1;

// Register read (fast; the Arduino GPIO interrupt service runs these handlers from flash, not IRAM)
static inline int diyGpioLevel(int pin)
{
    return (pin < 32) ? ((REG_READ(GPIO_IN_REG) >> pin) & 1) : ((REG_READ(GPIO_IN1_REG) >> (pin - 32)) & 1);
}
static int32_t diyEncLast = 0;
static DiyButton diyEncButton = {-1, false, false, 0, false, false, 0, 0};

static void diyEncIsr()
{
    static const int8_t table[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    uint8_t s = (diyGpioLevel(diyEncPinA) << 1) | diyGpioLevel(diyEncPinB);
    diyEncState = ((diyEncState << 2) | s) & 0x0F;
    diyEncCount = diyEncCount + table[diyEncState];
}

static void diyEncoderBegin()
{
    if (settings.diyPinEncA < 0 || settings.diyPinEncB < 0)
        return;
    diyEncPinA = settings.diyPinEncA;
    diyEncPinB = settings.diyPinEncB;
    pinMode(diyEncPinA, INPUT_PULLUP);
    pinMode(diyEncPinB, INPUT_PULLUP);
    attachInterrupt(settings.diyPinEncA, diyEncIsr, CHANGE);
    attachInterrupt(settings.diyPinEncB, diyEncIsr, CHANGE);
    if (settings.diyPinEncBtn >= 0)
    {
        pinMode(settings.diyPinEncBtn, INPUT_PULLUP);
        diyEncButton.pin = settings.diyPinEncBtn;
    }
}

static void diyEncoderUpdate()
{
    if (settings.diyPinEncA >= 0 && settings.diyPinEncB >= 0)
    {
        int32_t detents = diyEncCount / 4; // EC11: four transitions per detent
        if (detents != diyEncLast)
        {
            diyMenuMove(detents > diyEncLast ? +1 : -1);
            diyEncLast = detents;
        }
    }
    DiyButton &b = diyEncButton;
    if (b.pin < 0)
        return;
    uint32_t now = millis();
    bool down = digitalRead(b.pin) == LOW;
    if (down != b.down && (now - b.changeMs) > 30)
    {
        b.changeMs = now;
        b.down = down;
        if (down)
        {
            b.downMs = now;
            b.longDone = false;
        }
        else if (!b.longDone)
            diyMenuSelect();
    }
    if (b.down && !b.longDone && (now - b.downMs) > 800)
    {
        b.longDone = true;
        diyMenuBack();
    }
}

//----------------------------------------
// 4x4 matrix keypad: rows driven low one at a time, columns read with pull-ups
//----------------------------------------
static const char diyKeys[4][4] = {{'1', '2', '3', 'A'}, {'4', '5', '6', 'B'}, {'7', '8', '9', 'C'}, {'*', '0', '#', 'D'}};
static char diyKeyLast = 0;
static uint32_t diyKeyScanMs = 0;

static void diyKeypadBegin()
{
    int8_t r[4] = {settings.diyPinKeyR0, settings.diyPinKeyR1, settings.diyPinKeyR2, settings.diyPinKeyR3};
    int8_t c[4] = {settings.diyPinKeyC0, settings.diyPinKeyC1, settings.diyPinKeyC2, settings.diyPinKeyC3};
    for (int i = 0; i < 4; i++)
    {
        if (r[i] >= 0)
        {
            pinMode(r[i], OUTPUT);
            digitalWrite(r[i], HIGH);
        }
        if (c[i] >= 0)
            pinMode(c[i], INPUT_PULLUP);
    }
}

// PCF8574 keypad backpack: rows on P0-P3 (driven low one at a time), columns on P4-P7 (quasi-bidirectional, read)
static char diyKeypadI2cScan()
{
    TwoWire *w = online.i2c ? i2c_0 : nullptr;
    if (!w)
        return 0;
    uint8_t addr = settings.diyKeypadI2cAddr;
    for (int r = 0; r < 4; r++)
    {
        w->beginTransmission(addr);
        w->write((uint8_t)(0xFF & ~(1 << r)));
        if (w->endTransmission() != 0)
            return 0;
        if (w->requestFrom(addr, (uint8_t)1) != 1)
            return 0;
        uint8_t v = w->read();
        for (int c = 0; c < 4; c++)
            if (!(v & (0x10 << c)))
                return diyKeys[r][c];
    }
    return 0;
}

static void diyKeypadUpdate()
{
    int8_t r[4] = {settings.diyPinKeyR0, settings.diyPinKeyR1, settings.diyPinKeyR2, settings.diyPinKeyR3};
    int8_t c[4] = {settings.diyPinKeyC0, settings.diyPinKeyC1, settings.diyPinKeyC2, settings.diyPinKeyC3};
    bool i2cKeypad = settings.diyKeypadI2cAddr != 0;
    if ((!i2cKeypad && (r[0] < 0 || c[0] < 0)) || (millis() - diyKeyScanMs) < 25)
        return;
    diyKeyScanMs = millis();
    char key = i2cKeypad ? diyKeypadI2cScan() : 0;
    for (int i = 0; i < 4 && !key && !i2cKeypad; i++)
    {
        if (r[i] < 0)
            continue;
        digitalWrite(r[i], LOW);
        delayMicroseconds(5);
        for (int j = 0; j < 4; j++)
            if (c[j] >= 0 && digitalRead(c[j]) == LOW)
            {
                key = diyKeys[i][j];
                break;
            }
        digitalWrite(r[i], HIGH);
    }
    if (key == diyKeyLast)
        return;
    diyKeyLast = key;
    if (!key)
        return;
    if (key == '2' || key == 'A')
        diyMenuMove(-1);
    else if (key == '8' || key == 'B')
        diyMenuMove(+1);
    else if (key == '5' || key == '#' || key == 'D')
        diyMenuSelect();
    else if (key == '*' || key == 'C')
        diyMenuBack();
    else if (key >= '1' && key <= '9' && diyMenuOpen && (key - '1') < DIY_ACT_COUNT)
    {
        diyMenuSel = key - '1';
        diyMenuLastUse = millis();
        diyUrgent = true;
    }
}

//----------------------------------------
// Touch
//----------------------------------------
static TwoWire *diyTouchWire = nullptr;
static SPIClass *diyTouchSpi = nullptr;
static bool diyTouchDown = false;
static uint32_t diyTouchMs = 0;

// XPT2046: 12-bit reads, command 0xD0 = X, 0x90 = Y (differential, 12-bit)
static uint16_t diyXptBitbang(uint8_t cmd)
{
    uint16_t v = 0;
    for (int i = 7; i >= 0; i--)
    {
        digitalWrite(settings.diyPinTouchMosi, (cmd >> i) & 1);
        digitalWrite(settings.diyPinTouchSck, HIGH);
        delayMicroseconds(1);
        digitalWrite(settings.diyPinTouchSck, LOW);
    }
    for (int i = 0; i < 16; i++)
    {
        digitalWrite(settings.diyPinTouchSck, HIGH);
        delayMicroseconds(1);
        v = (v << 1) | digitalRead(settings.diyPinTouchMiso);
        digitalWrite(settings.diyPinTouchSck, LOW);
    }
    return (v >> 4) & 0x0FFF; // first bit after the command is a busy cycle
}

static uint16_t diyXptRead(uint8_t cmd)
{
    if (diyTouchSpi)
    {
        diyTouchSpi->beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
        digitalWrite(settings.diyPinTouchCs, LOW);
        diyTouchSpi->transfer(cmd);
        uint16_t v = diyTouchSpi->transfer16(0) >> 3;
        digitalWrite(settings.diyPinTouchCs, HIGH);
        diyTouchSpi->endTransaction();
        return v & 0x0FFF;
    }
    digitalWrite(settings.diyPinTouchCs, LOW);
    uint16_t v = diyXptBitbang(cmd);
    digitalWrite(settings.diyPinTouchCs, HIGH);
    return v;
}

static void diyTouchBegin()
{
    if (settings.diyTouchType == DIY_TOUCH_NONE || !diyUiDisplay)
        return;
    if (settings.diyPinTouchRst >= 0)
    {
        pinMode(settings.diyPinTouchRst, OUTPUT);
        digitalWrite(settings.diyPinTouchRst, LOW);
        delay(10);
        digitalWrite(settings.diyPinTouchRst, HIGH);
        delay(50);
    }
    if (settings.diyPinTouchIrq >= 0)
        pinMode(settings.diyPinTouchIrq, INPUT);
    if (settings.diyTouchType == DIY_TOUCH_XPT2046)
    {
        if (settings.diyPinTouchCs < 0)
        {
            diyUiSay("Touch: set the XPT2046 CS pin");
            return;
        }
        pinMode(settings.diyPinTouchCs, OUTPUT);
        digitalWrite(settings.diyPinTouchCs, HIGH);
        diyTouchSpi = diySpiFor(settings.diyPinTouchSck, settings.diyPinTouchMiso, settings.diyPinTouchMosi);
        if (!diyTouchSpi && settings.diyPinTouchSck >= 0 && settings.diyPinTouchMosi >= 0 && settings.diyPinTouchMiso >= 0)
        {
            // No SPI host left (CYD: TFT and microSD use both): bit-bang
            pinMode(settings.diyPinTouchSck, OUTPUT);
            pinMode(settings.diyPinTouchMosi, OUTPUT);
            pinMode(settings.diyPinTouchMiso, INPUT);
            digitalWrite(settings.diyPinTouchSck, LOW);
        }
        return;
    }
    diyTouchWire = diyI2cFor(settings.diyTouchI2cBus);
    if (!diyTouchWire)
        diyUiSay("Touch: no I2C bus");
}

// Returns true with screen coordinates for a new touch
static bool diyTouchRead(int &x, int &y)
{
    int w = diyDisplayWidth(), h = diyDisplayHeight();
    if (!w || !h)
        return false;
    int nx = 0, ny = 0;
    bool pressed = false;
    // Native panel size (rotation 0): portrait for 240x320 class panels, landscape for the ILI9342
    int nw = (w < h) ? w : h, nh = (w < h) ? h : w;
    if (settings.diyDisplayType == DIY_DISPLAY_ILI9342_320X240)
    {
        nw = 320;
        nh = 240;
    }
    if (settings.diyTouchType == DIY_TOUCH_XPT2046)
    {
        if (settings.diyPinTouchCs < 0)
            return false;
        if (settings.diyPinTouchIrq >= 0 && digitalRead(settings.diyPinTouchIrq) == HIGH)
            pressed = false;
        else
        {
            uint16_t z = diyXptRead(0xB0); // Z1 pressure
            pressed = z > 100;
            if (pressed)
            {
                // CYD calibration (witnessmenow / LovyanGFX): x 300-3900, y 3700-200 for the 240x320 portrait panel
                int rx = diyXptRead(0xD0), ry = diyXptRead(0x90);
                nx = (int)((long)(rx - 300) * nw / 3600);
                ny = (int)((long)(3700 - ry) * nh / 3500);
            }
        }
    }
    else if (diyTouchWire && settings.diyTouchType == DIY_TOUCH_GT911)
    {
        // GT911: status 0x814E (bit 7 ready, bits 0-3 points), first point X/Y little-endian at 0x8150
        static uint8_t gtAddr = 0;
        for (uint8_t a : {(uint8_t)0x5D, (uint8_t)0x14})
        {
            if (gtAddr)
                break;
            diyTouchWire->beginTransmission(a);
            if (diyTouchWire->endTransmission() == 0)
                gtAddr = a;
        }
        if (!gtAddr)
            return false;
        uint8_t b[5];
        diyTouchWire->beginTransmission(gtAddr);
        diyTouchWire->write(0x81);
        diyTouchWire->write(0x4E);
        if (diyTouchWire->endTransmission(false) != 0 || diyTouchWire->requestFrom(gtAddr, (uint8_t)5) != 5)
            return false;
        for (int i = 0; i < 5; i++)
            b[i] = diyTouchWire->read(); // 0x814E status, 0x814F track id, 0x8150-0x8153 X, Y
        if (b[0] & 0x80)
        {
            diyTouchWire->beginTransmission(gtAddr);
            diyTouchWire->write(0x81);
            diyTouchWire->write(0x4E);
            diyTouchWire->write(0x00); // release the buffer
            diyTouchWire->endTransmission();
        }
        pressed = (b[0] & 0x80) && (b[0] & 0x0F);
        if (pressed)
        {
            uint8_t p[4];
            diyTouchWire->beginTransmission(gtAddr);
            diyTouchWire->write(0x81);
            diyTouchWire->write(0x50);
            if (diyTouchWire->endTransmission(false) != 0 || diyTouchWire->requestFrom(gtAddr, (uint8_t)4) != 4)
                return false;
            for (int i = 0; i < 4; i++)
                p[i] = diyTouchWire->read();
            nx = p[0] | (p[1] << 8);
            ny = p[2] | (p[3] << 8);
        }
        else if (!(b[0] & 0x80))
            return false; // no new data: keep the previous state
    }
    else if (diyTouchWire)
    {
        uint8_t addr = (settings.diyTouchType == DIY_TOUCH_CST816) ? 0x15 : 0x38;
        uint8_t b[5];
        diyTouchWire->beginTransmission(addr);
        diyTouchWire->write(0x02); // touch count, then XH XL YH YL (FT6336 and CST816 alike)
        if (diyTouchWire->endTransmission(false) != 0 || diyTouchWire->requestFrom(addr, (uint8_t)5) != 5)
            return false;
        for (int i = 0; i < 5; i++)
            b[i] = diyTouchWire->read();
        pressed = (b[0] & 0x0F) > 0;
        nx = ((b[1] & 0x0F) << 8) | b[2];
        ny = ((b[3] & 0x0F) << 8) | b[4];
    }
    if (!pressed)
    {
        diyTouchDown = false;
        return false;
    }
    if (diyTouchDown || (millis() - diyTouchMs) < 250)
        return false; // one event per tap
    diyTouchDown = true;
    diyTouchMs = millis();
    nx = constrain(nx, 0, nw - 1);
    ny = constrain(ny, 0, nh - 1);
    switch (settings.diyDisplayRotation & 3)
    {
    case 1:
        x = ny;
        y = nw - 1 - nx;
        break;
    case 2:
        x = nw - 1 - nx;
        y = nh - 1 - ny;
        break;
    case 3:
        x = nh - 1 - ny;
        y = nx;
        break;
    default:
        x = nx;
        y = ny;
        break;
    }
    return true;
}

static void diyTouchUpdate()
{
    if (settings.diyTouchType == DIY_TOUCH_NONE || !diyUiDisplay)
        return;
    int x, y;
    if (!diyTouchRead(x, y))
        return;
    if (!diyBacklightOn)
    {
        diyButtonFunction(DIY_BTN_DISPLAY_BACKLIGHT, false, false);
        return;
    }
    if (!diyMenuOpen)
    {
        diyMenuSelect(); // tap anywhere opens the menu
        return;
    }
    int row = diyDisplayRowAt(x, y);
    int item = (row >= 1) ? diyMenuTop + row - 1 : -1; // row 0 is the title
    if (item >= 0 && item < DIY_ACT_COUNT)
    {
        diyMenuSel = item;
        diyMenuSelect();
    }
    else
        diyMenuBack();
}

//----------------------------------------
// LEDs and the LED strip
//----------------------------------------
static Adafruit_DotStar *diyDot = nullptr;

//----------------------------------------
// WS2812B / SK6812 driven by CPU cycle counting. The RMT driver Adafruit NeoPixel uses puts about 2 KB
// of code in IRAM, which the classic ESP32 build no longer has (docs/MEMORY.md). A few pixels take
// 30 us each with interrupts off on this core.
//----------------------------------------
static uint8_t *diyPix = nullptr; // GRB, already scaled by the brightness
static int diyPixCount = 0;
static int8_t diyPixPin = -1;
static portMUX_TYPE diyPixMux = portMUX_INITIALIZER_UNLOCKED;

static void diyPixShow()
{
    if (!diyPix || diyPixPin < 0)
        return;
    uint32_t mhz = getCpuFrequencyMhz();
    uint32_t t0h = mhz * 400 / 1000, t1h = mhz * 800 / 1000, period = mhz * 1250 / 1000;
    int pin = diyPixPin;
    uint32_t mask = 1u << (pin & 31);
    volatile uint32_t *setReg = (volatile uint32_t *)(pin < 32 ? GPIO_OUT_W1TS_REG : GPIO_OUT1_W1TS_REG);
    volatile uint32_t *clrReg = (volatile uint32_t *)(pin < 32 ? GPIO_OUT_W1TC_REG : GPIO_OUT1_W1TC_REG);
    portENTER_CRITICAL(&diyPixMux);
    // Pass 0 runs the loop once with no pin change so the code is in the flash cache for pass 1
    for (int pass = 0; pass < 2; pass++)
    {
        uint32_t m = pass ? mask : 0;
        int bytes = pass ? diyPixCount * 3 : 1;
        uint32_t start = esp_cpu_get_cycle_count();
        for (int i = 0; i < bytes; i++)
        {
            uint8_t v = diyPix[i];
            for (int b = 7; b >= 0; b--)
            {
                uint32_t high = ((v >> b) & 1) ? t1h : t0h;
                while ((esp_cpu_get_cycle_count() - start) < period)
                    ;
                start = esp_cpu_get_cycle_count();
                *setReg = m;
                while ((esp_cpu_get_cycle_count() - start) < high)
                    ;
                *clrReg = m;
            }
        }
    }
    portEXIT_CRITICAL(&diyPixMux);
    // > 50 us low latches the data (the next update is 50 ms away)
}

static void diyPixSet(int i, uint32_t rgb)
{
    const uint8_t brightness = 24; // of 255: bright enough indoors, low current
    uint8_t r = (uint8_t)((((rgb >> 16) & 0xFF) * brightness) >> 8);
    uint8_t g = (uint8_t)((((rgb >> 8) & 0xFF) * brightness) >> 8);
    uint8_t b = (uint8_t)(((rgb & 0xFF) * brightness) >> 8);
    diyPix[3 * i] = g;
    diyPix[3 * i + 1] = r;
    diyPix[3 * i + 2] = b;
}
static uint32_t diyLedMs = 0;

// 0 off, 1 on, 2 slow blink, 3 fast blink
static uint8_t diyLedPattern(uint8_t func)
{
    switch (func)
    {
    case DIY_LED_POWER_BATTERY:
        if (batteryLevelPercent > 0 && batteryLevelPercent < 10)
            return 3;
        return (batteryLevelPercent > 0 && batteryLevelPercent < 25) ? 2 : 1;
    case DIY_LED_BT_STATUS:
        return bluetoothGetState() == BT_CONNECTED ? 1 : (bluetoothGetState() == BT_NOTCONNECTED ? 2 : 0);
    case DIY_LED_RTK_FIX_STATUS:
        if (!gnss || !online.gnss)
            return 0;
        return gnss->isRTKFix() ? 1 : gnss->isRTKFloat() ? 2 : gnss->isFixed() ? 3 : 0;
    case DIY_LED_NTRIP_CORR_STATUS:
        return (rtcmLastPacketReceived && (millis() - rtcmLastPacketReceived) < 5000) ? 1 : 0;
    case DIY_LED_GNSS_MODE:
        return inBaseMode() ? 1 : 0;
    case DIY_LED_BASE_CASTER_STATUS:
        return (inBaseMode() && (baseBroadcastIsActive(BCAST_NTRIP_SERVER) || baseBroadcastIsActive(BCAST_NTRIP_CASTER) ||
                                 diyLoraTransmitting()))
                   ? 1
                   : 0;
    case DIY_LED_SD_LOGGING:
        return online.logging ? 1 : 0;
    case DIY_LED_WIFI_STATUS:
        return wifiStationOnline ? 1 : (inWebConfigMode() ? 2 : 0);
    case DIY_LED_CUSTOM_HEARTBEAT:
        return 2;
    case DIY_LED_TILT_STATUS:
        if (diyTiltIsCorrecting() || tiltIsCorrecting())
            return 1;
        return (settings.enableTiltCompensation && (present.imu_diy || present.imu_im19)) ? 2 : 0;
    default:
        return 0;
    }
}

static bool diyPatternLevel(uint8_t p)
{
    uint32_t t = millis();
    switch (p)
    {
    case 1:
        return true;
    case 2:
        return (t % 1000) < 500;
    case 3:
        return (t % 250) < 125;
    default:
        return false;
    }
}

static void diyLedsBegin()
{
    int8_t pins[4] = {settings.diyPinLed0, settings.diyPinLed1, settings.diyPinLed2, settings.diyPinLed3};
    for (int i = 0; i < 4; i++)
        if (pins[i] >= 0)
        {
            pinMode(pins[i], OUTPUT);
            digitalWrite(pins[i], (settings.diyLedActiveLowMask >> i) & 1 ? HIGH : LOW);
        }
    uint16_t n = settings.diyStripCount ? settings.diyStripCount : 1;
    if (settings.diyStripType == DIY_STRIP_APA102 && settings.diyPinStripData >= 0 && settings.diyPinStripClk >= 0)
    {
        diyDot = new Adafruit_DotStar(n, settings.diyPinStripData, settings.diyPinStripClk, DOTSTAR_BGR);
        diyDot->begin();
        diyDot->setBrightness(24);
        diyDot->show();
    }
    else if ((settings.diyStripType == DIY_STRIP_WS2812B || settings.diyStripType == DIY_STRIP_SK6812) &&
             settings.diyPinStripData >= 0)
    {
        diyPix = (uint8_t *)calloc(n, 3);
        if (diyPix)
        {
            diyPixCount = n;
            diyPixPin = settings.diyPinStripData;
            pinMode(diyPixPin, OUTPUT);
            digitalWrite(diyPixPin, LOW);
            diyPixShow();
        }
    }
}

static uint32_t diyPixelColor(int index)
{
    // Pixel 1 RTK fix, 2 Bluetooth, 3 corrections, 4 battery, 5 tilt, 6 base
    uint8_t p;
    switch (index)
    {
    case 0:
        if (!gnss || !online.gnss)
            return 0x200000;
        if (gnss->isRTKFix())
            return 0x00FF00;
        if (gnss->isRTKFloat())
            return diyPatternLevel(2) ? 0xFFB000 : 0;
        return gnss->isFixed() ? 0x0040FF : (diyPatternLevel(2) ? 0xFF0000 : 0);
    case 1:
        p = diyLedPattern(DIY_LED_BT_STATUS);
        return diyPatternLevel(p) ? 0x0000FF : 0;
    case 2:
        return diyLedPattern(DIY_LED_NTRIP_CORR_STATUS) ? 0x00FFFF : 0;
    case 3:
        p = diyLedPattern(DIY_LED_POWER_BATTERY);
        return diyPatternLevel(p) ? (batteryLevelPercent < 25 ? 0xFF0000 : 0x00FF00) : 0;
    case 4:
        p = diyLedPattern(DIY_LED_TILT_STATUS);
        return diyPatternLevel(p) ? 0xFF00FF : 0;
    case 5:
        return inBaseMode() ? 0xFFFFFF : 0;
    default:
        return 0;
    }
}

static void diyLedsUpdate()
{
    if ((millis() - diyLedMs) < 50)
        return;
    diyLedMs = millis();
    int8_t pins[4] = {settings.diyPinLed0, settings.diyPinLed1, settings.diyPinLed2, settings.diyPinLed3};
    uint8_t funcs[4] = {settings.diyLedFunc0, settings.diyLedFunc1, settings.diyLedFunc2, settings.diyLedFunc3};
    for (int i = 0; i < 4; i++)
    {
        if (pins[i] < 0 || funcs[i] == DIY_LED_NONE)
            continue;
        bool on = diyPatternLevel(diyLedPattern(funcs[i]));
        bool activeLow = (settings.diyLedActiveLowMask >> i) & 1;
        digitalWrite(pins[i], (on ^ activeLow) ? HIGH : LOW);
    }
    int n = diyPix ? diyPixCount : diyDot ? diyDot->numPixels() : 0;
    for (int i = 0; i < n; i++)
    {
        uint32_t c = diyPixelColor(i);
        if (diyPix)
            diyPixSet(i, c);
        else
            diyDot->setPixelColor(i, c);
    }
    if (diyPix)
        diyPixShow();
    if (diyDot)
        diyDot->show();
}

//----------------------------------------
// Screen content
//----------------------------------------
static void diyLine(DiyLine *L, int &n, int max, uint8_t color, const char *fmt, ...)
{
    if (n >= max)
        return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(L[n].text, sizeof(L[n].text), fmt, ap);
    va_end(ap);
    L[n].color = color;
    L[n].inverse = false;
    n++;
}

static int diyBuildStatus(DiyLine *L, int max, int cols)
{
    int n = 0;
    bool message = diyUiMessage[0] && (millis() - diyUiMessageMs) < 5000;
    int room = message ? max - 1 : max;
    if (!gnss || !online.gnss)
        diyLine(L, n, room, DIY_COLOR_RED, "GNSS not found");
    else
    {
        bool fix = gnss->isRTKFix(), flt = gnss->isRTKFloat(), any = gnss->isFixed();
        diyLine(L, n, room, fix ? DIY_COLOR_GREEN : flt ? DIY_COLOR_YELLOW : any ? DIY_COLOR_CYAN : DIY_COLOR_RED,
                "%s %dsv", fix ? "RTK FIX" : flt ? "RTK FLOAT" : any ? "GNSS fix" : "No fix", gnss->getSatellitesInView());
        float h = gnss->getHorizontalAccuracy();
        diyLine(L, n, room, DIY_COLOR_WHITE, h < 10 ? "H %0.3f m" : "H %0.1f m", h);
    }
    char corr[24] = "";
    if (rtcmLastPacketReceived && (millis() - rtcmLastPacketReceived) < 10000)
    {
        CORRECTION_ID_T src = correctionGetSource();
        snprintf(corr, sizeof(corr), " %s %lus",
                 (src >= 0 && src < CORR_NUM) ? correctionsSourceNames[src] : "RTCM",
                 (unsigned long)((millis() - rtcmLastPacketReceived) / 1000));
    }
    diyLine(L, n, room, DIY_COLOR_WHITE, "%s%s", inWebConfigMode() ? "CONFIG" : inBaseMode() ? "BASE" : "ROVER", corr);
    char bat[16] = "";
    if (online.batteryFuelGauge || settings.diyPinBatteryAdc >= 0 || settings.diyPowerType >= DIY_POWER_M5_CORES3)
        snprintf(bat, sizeof(bat), " Bat%d%%", batteryLevelPercent);
    char lora = diyLoraStatusChar();
    diyLine(L, n, room, DIY_COLOR_WHITE, "BT%c WiFi%c%s%c%s", bluetoothGetState() == BT_CONNECTED ? '+' : '-',
            wifiStationOnline ? '+' : '-', lora ? " LoRa" : "", lora ? lora : ' ', bat);
    if (settings.enableTiltCompensation && (present.imu_diy || present.imu_im19))
    {
        const char *t = present.imu_diy ? diyTiltStatusText() : (tiltIsCorrecting() ? "Correcting" : "Starting");
        diyLine(L, n, room, (diyTiltIsCorrecting() || tiltIsCorrecting()) ? DIY_COLOR_GREEN : DIY_COLOR_YELLOW, "Tilt: %s",
                t);
    }
    if (gnss && online.gnss && gnss->isFixed())
    {
        diyLine(L, n, room, DIY_COLOR_GREY, "%0.8f", gnss->getLatitude());
        diyLine(L, n, room, DIY_COLOR_GREY, "%0.8f", gnss->getLongitude());
        diyLine(L, n, room, DIY_COLOR_GREY, "%0.3f m", gnss->getAltitude());
    }
    if (message)
        diyLine(L, n, max, DIY_COLOR_CYAN, "%s", diyUiMessage);
    for (int i = 0; i < n; i++)
        if ((int)strlen(L[i].text) > cols)
            L[i].text[cols] = 0;
    return n;
}

static int diyBuildMenu(DiyLine *L, int max, int cols)
{
    int n = 0;
    int visible = max - 1;
    if (visible < 1)
        visible = 1;
    if (diyMenuSel < diyMenuTop)
        diyMenuTop = diyMenuSel;
    if (diyMenuSel >= diyMenuTop + visible)
        diyMenuTop = diyMenuSel - visible + 1;
    if (max > 2)
        diyLine(L, n, max, DIY_COLOR_CYAN, "Menu");
    else
        diyMenuTop = diyMenuSel; // 16x2 LCD: one item at a time under the title
    char buf[40];
    for (int i = diyMenuTop; i < DIY_ACT_COUNT && n < max; i++)
    {
        diyLine(L, n, max, DIY_COLOR_WHITE, "%s", diyActionLabel(i, buf, sizeof(buf)));
        L[n - 1].inverse = (i == diyMenuSel);
    }
    for (int i = 0; i < n; i++)
        if ((int)strlen(L[i].text) > cols)
            L[i].text[cols] = 0;
    return n;
}

static void diyUiTask(void *e)
{
    DiyLine local[16];
    while (1)
    {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
        if (!diyUiDirty)
            continue;
        bool urgent = false;
        int n = 0;
        if (xSemaphoreTake(diyUiMutex, pdMS_TO_TICKS(50)) == pdTRUE)
        {
            n = diyUiLineCount;
            memcpy(local, diyUiLines, sizeof(DiyLine) * n);
            urgent = diyUrgent;
            diyUrgent = false;
            diyUiDirty = false;
            xSemaphoreGive(diyUiMutex);
        }
        diyDisplayShow(local, n, urgent);
    }
}

//----------------------------------------
// Start-up (after beginSD) and loop()
//----------------------------------------
void diyUiBegin()
{
    if (productVariant != RTK_DIY || diyUiStarted)
        return;
    diyUiStarted = true;
    diySpiInit();

    if (settings.diyDisplayType != DIY_DISPLAY_NONE && !diyDisplayIsUpstream())
    {
        DiyDisplayConfig c = {};
        c.type = settings.diyDisplayType;
        c.rotation = settings.diyDisplayRotation & 3;
        c.i2cAddr = settings.diyDisplayI2cAddr;
        c.invert = settings.diyDisplayInvert;
        c.blActiveLow = settings.diyDispBlActiveLow;
        c.cs = settings.diyPinDispCs;
        c.dc = settings.diyPinDispDc;
        c.rst = settings.diyPinDispRst;
        c.busy = settings.diyPinDispBusy;
        c.bl = settings.diyPinDispBl;
        c.sck = settings.diyPinDispSck;
        c.mosi = settings.diyPinDispMosi;
        c.miso = settings.diyPinDispMiso;
        c.wr = settings.diyPinDispWr;
        c.rd = settings.diyPinDispRd;
        c.d4 = settings.diyPinLcdD4;
        c.d5 = settings.diyPinLcdD5;
        c.d6 = settings.diyPinLcdD6;
        c.d7 = settings.diyPinLcdD7;
        bool i2cType = settings.diyDisplayType <= DIY_DISPLAY_SSD1315_128X64 ||
                       settings.diyDisplayType == DIY_DISPLAY_LCD1602_I2C;
        if (i2cType)
            c.wire = diyI2cFor(settings.diyDisplayI2cBus);
        else if (settings.diyDisplayType != DIY_DISPLAY_ST7789_170X320_I80 &&
                 settings.diyDisplayType != DIY_DISPLAY_LCD1602_PARALLEL && !diyDisplayOwnsHspi(settings.diyDisplayType))
        {
            if (c.cs >= 0)
            {
                pinMode(c.cs, OUTPUT);
                digitalWrite(c.cs, HIGH);
            }
            c.spi = diySpiFor(c.sck, c.miso, c.mosi);
        }
        char err[64] = "";
        diyUiDisplay = diyDisplayStart(c, err, sizeof(err));
        if (diyUiDisplay)
            systemPrintf("DIY display: %s, %d x %d characters\r\n", diyDisplayTypeNames[settings.diyDisplayType],
                         diyDisplayCols(), diyDisplayRows());
        else
            systemPrintf("DIY display: %s\r\n", err);
    }

    diyTouchBegin();
    diyButtonsBegin();
    diyEncoderBegin();
    diyKeypadBegin();
    diyLedsBegin();

    if (diyUiDisplay)
    {
        diyUiMutex = xSemaphoreCreateMutex();
        xTaskCreatePinnedToCore(diyUiTask, "DiyUi", 6144, nullptr, 1, &diyUiTaskHandle, 1);
    }
}

void diyUiUpdate()
{
    if (!diyUiStarted)
        return;
    diyButtonsUpdate();
    diyEncoderUpdate();
    diyKeypadUpdate();
    diyTouchUpdate();
    diyLedsUpdate();

    if (!diyUiDisplay)
        return;
    if (diyMenuOpen && (millis() - diyMenuLastUse) > 20000)
    {
        diyMenuOpen = false; // idle menu closes
        diyUrgent = true;
    }
    static uint32_t lastBuild = 0;
    uint8_t cls = diyDisplayClass();
    uint32_t period = (cls == DIY_DC_TFT) ? 250 : 500;
    if (!diyUrgent && (millis() - lastBuild) < period)
        return;
    lastBuild = millis();

    DiyLine lines[16];
    int rows = diyDisplayRows(), cols = diyDisplayCols();
    if (rows > 16)
        rows = 16;
    int n = diyMenuOpen ? diyBuildMenu(lines, rows, cols) : diyBuildStatus(lines, rows, cols);
    if (cls == DIY_DC_TEXT && !diyMenuOpen && n > 2)
    {
        // 16x2 LCD: fix on line 1, the rest rotates on line 2 every 3 s
        int second = 1 + (int)((millis() / 3000) % (n - 1));
        lines[1] = lines[second];
        n = 2;
    }
    if (xSemaphoreTake(diyUiMutex, pdMS_TO_TICKS(5)) == pdTRUE)
    {
        memcpy(diyUiLines, lines, sizeof(DiyLine) * n);
        diyUiLineCount = n;
        diyUiDirty = true;
        xSemaphoreGive(diyUiMutex);
        xTaskNotifyGive(diyUiTaskHandle);
    }
}

#else // COMPILE_DIY_UI
void diyUiBegin() {}
void diyUiUpdate() {}
#endif // COMPILE_DIY_UI
