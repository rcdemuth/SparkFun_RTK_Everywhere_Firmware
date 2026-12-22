/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteIo.cpp - shared I2C / SPI buses, buttons (DIY_BUTTON_FUNC_e), status LED (DIY_LED_FUNC_e),
  NeoPixel and battery voltage.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"
#include <Wire.h>
#if defined(LITE_HAS_NEOPIXEL)
#include <Adafruit_NeoPixel.h>
static Adafruit_NeoPixel *pixel = nullptr;
#endif

//----------------------------------------
// Buses
//----------------------------------------
TwoWire *liteWire()
{
    static int state = 0; // 0 not tried, 1 running, -1 unavailable
    if (state)
        return state > 0 ? &Wire : nullptr;
    state = -1;
    if (settings.pinI2cSda < 0 || settings.pinI2cScl < 0)
        return nullptr;
#if defined(LITE_MCU_ESP32)
    if (!Wire.begin(settings.pinI2cSda, settings.pinI2cScl, 400000))
        return nullptr;
#elif defined(LITE_MCU_RP2040)
    if (!Wire.setSDA(settings.pinI2cSda) || !Wire.setSCL(settings.pinI2cScl))
    {
        statusMessage("I2C pins must be I2C0 pins on RP2040 (GP4/GP5 ...)");
        return nullptr;
    }
    Wire.setClock(400000);
    Wire.begin();
#elif defined(LITE_MCU_NRF52)
    Wire.setPins(settings.pinI2cSda, settings.pinI2cScl);
    Wire.begin();
    Wire.setClock(400000);
#endif
    state = 1;
    return &Wire;
}

SPIClass *liteSpi()
{
    static int state = 0;
    static SPIClass *spi = nullptr;
    if (state)
        return spi;
    state = 1;
    if (settings.pinSpiSck < 0 || settings.pinSpiMosi < 0)
        return nullptr;
#if defined(LITE_MCU_ESP32)
    SPI.begin(settings.pinSpiSck, settings.pinSpiMiso, settings.pinSpiMosi, -1);
    spi = &SPI;
#elif defined(LITE_MCU_RP2040)
    // SPI0 or SPI1, whichever owns the pins
    if (SPI.setSCK(settings.pinSpiSck) && SPI.setTX(settings.pinSpiMosi) &&
        (settings.pinSpiMiso < 0 || SPI.setRX(settings.pinSpiMiso)))
    {
        SPI.begin();
        spi = &SPI;
    }
    else if (SPI1.setSCK(settings.pinSpiSck) && SPI1.setTX(settings.pinSpiMosi) &&
             (settings.pinSpiMiso < 0 || SPI1.setRX(settings.pinSpiMiso)))
    {
        SPI1.begin();
        spi = &SPI1;
    }
    else
        statusMessage("SPI pins do not match SPI0 or SPI1");
#elif defined(LITE_MCU_NRF52)
    SPI.setPins(settings.pinSpiMiso < 0 ? 0xFF : settings.pinSpiMiso, settings.pinSpiSck, settings.pinSpiMosi);
    SPI.begin();
    spi = &SPI;
#endif
    return spi;
}

//----------------------------------------
// Buttons
//----------------------------------------
struct Button
{
    int8_t pin = -1;
    bool down = false;
    bool holdDone = false;
    uint32_t changeMs = 0, downMs = 0;
};
static Button buttons[2];

static void reboot()
{
    delay(300);
#if defined(LITE_MCU_ESP32)
    ESP.restart();
#elif defined(LITE_MCU_RP2040)
    rp2040.reboot();
#else
    NVIC_SystemReset();
#endif
}

static void runButtonFunction(uint8_t f)
{
    switch (f)
    {
    case DIY_BTN_NONE:
        return;
    case DIY_BTN_GNSS_MODE_SWITCH:
        settings.gnssMode = settings.gnssMode == LITE_MODE_BASE ? LITE_MODE_ROVER : LITE_MODE_BASE;
        settingsSave();
        statusMessage("Switching to %s", settings.gnssMode == LITE_MODE_BASE ? "base" : "rover");
        reboot();
        return;
    case DIY_BTN_COMMS_MODE_SWITCH: {
        uint8_t m = settings.btMode;
#if defined(LITE_MCU_ESP32) && defined(LITE_HAS_SPP)
        m = (m % 3) + 1; // BLE -> SPP -> both
#elif defined(LITE_HAS_BLE) && defined(LITE_HAS_SPP)
        m = (m == LITE_BT_BLE) ? LITE_BT_SPP : LITE_BT_BLE;
#else
        statusMessage("Only one Bluetooth mode on this board");
        return;
#endif
        settings.btMode = m;
        settingsSave();
        statusMessage("Bluetooth mode %u", m);
        reboot();
        return;
    }
    case DIY_BTN_BT_PAIRING:
        linksRestartBluetooth();
        return;
    case DIY_BTN_FIRMWARE_UPDATE:
#if defined(LITE_MCU_RP2040)
        statusMessage("UF2 bootloader");
        delay(200);
        rp2040.rebootToBootloader();
#elif defined(LITE_MCU_NRF52)
        statusMessage("UF2 bootloader");
        delay(200);
        enterUf2Dfu();
#else
        statusMessage("Update with esptool over USB");
#endif
        return;
    case DIY_BTN_MARK_WAYPOINT: {
        const diytilt::GnssSnapshot &s = gnssTap.s;
        double lat = s.latDeg, lon = s.lonDeg, h = s.altMsl + s.geoidSep;
        bool tip = tiltTip(lat, lon, h);
        statusMessage("Waypoint %.8f %.8f %.3f%s", lat, lon, h - s.geoidSep, tip ? " tip" : "");
        return;
    }
    case DIY_BTN_ZERO_TILT_IMU:
        tiltRestart();
        return;
    case DIY_BTN_TOGGLE_WIFI_AP:
        wifiToggle();
        return;
    case DIY_BTN_DISPLAY_BACKLIGHT:
        displayToggleBacklight();
        return;
    case DIY_BTN_BASE_RESTART_SURVEY:
        if (settings.gnssMode == LITE_MODE_BASE)
            gnssRunSetup(true);
        return;
    case DIY_BTN_POWER_SLEEP:
#if defined(LITE_MCU_NRF52)
        statusMessage("Power off (press the button to wake)");
        delay(300);
        systemOff(settings.pinButton, 0);
#else
        statusMessage("Sleep is not supported on this board in RTK Lite");
#endif
        return;
    default: // Menu navigation: RTK Lite has a single status screen
        return;
    }
}

static void buttonPoll(Button &b, uint8_t pressFunction, uint8_t holdFunction)
{
    if (b.pin < 0)
        return;
    bool down = digitalRead(b.pin) == LOW;
    uint32_t now = millis();
    if (down != b.down && now - b.changeMs > 30) // 30 ms debounce
    {
        b.down = down;
        b.changeMs = now;
        if (down)
        {
            b.downMs = now;
            b.holdDone = false;
        }
        else if (!b.holdDone)
            runButtonFunction(pressFunction);
    }
    if (b.down && !b.holdDone && holdFunction != DIY_BTN_NONE && now - b.downMs > 2000)
    {
        b.holdDone = true;
        runButtonFunction(holdFunction);
    }
}

//----------------------------------------
// LED / NeoPixel / battery
//----------------------------------------
static void ledWrite(bool on)
{
    if (settings.pinStatusLed < 0)
        return;
    digitalWrite(settings.pinStatusLed, (on != settings.statusLedActiveLow) ? HIGH : LOW);
}

static bool blink(uint32_t periodMs, uint32_t onMs)
{
    return (millis() % periodMs) < onMs;
}

static bool ledState()
{
    uint32_t now = millis();
    if (status.configMode)
        return blink(400, 100); // command mode: quick blink
    const diytilt::GnssSnapshot &s = gnssTap.s;
    switch (settings.ledFunction)
    {
    case DIY_LED_POWER_BATTERY:
        return status.batteryPercent >= 0 && status.batteryPercent < 20 ? blink(1000, 500) : true;
    case DIY_LED_BT_STATUS:
        return status.btConnected ? true : blink(2000, 100);
    case DIY_LED_RTK_FIX_STATUS:
        if (!status.gnssAlive || s.quality == 0)
            return false;
        if (s.quality == 4)
            return true;
        if (s.quality == 5)
            return blink(250, 125);
        return blink(1000, 100);
    case DIY_LED_NTRIP_CORR_STATUS:
        if (status.lastRtcmToGnssMs && now - status.lastRtcmToGnssMs < 5000)
            return true;
        return status.ntripConnected || status.loraOnline ? blink(1000, 100) : false;
    case DIY_LED_GNSS_MODE:
        return settings.gnssMode == LITE_MODE_BASE;
    case DIY_LED_BASE_CASTER_STATUS: {
        static uint32_t lastTx = 0, flashMs = 0;
        if (status.loraPacketsTx != lastTx)
            lastTx = status.loraPacketsTx, flashMs = now;
        return now - flashMs < 60;
    }
    case DIY_LED_WIFI_STATUS:
        return status.wifiConnected ? true : (settings.wifiSsid[0] ? blink(1000, 500) : false);
    case DIY_LED_CUSTOM_HEARTBEAT:
        return blink(1000, 50);
    case DIY_LED_TILT_STATUS:
        return status.tiltCorrecting ? true : (settings.imuType != DIY_IMU_NONE ? blink(1000, 100) : false);
    default: // NONE, SD logging
        return false;
    }
}

static void batteryRead()
{
    if (settings.pinBatteryAdc < 0)
    {
        status.batteryPercent = -1;
        return;
    }
    float v;
#if defined(LITE_MCU_ESP32)
    v = analogReadMilliVolts(settings.pinBatteryAdc) / 1000.0f;
#elif defined(LITE_MCU_RP2040)
    analogReadResolution(12);
    v = analogRead(settings.pinBatteryAdc) * 3.3f / 4095.0f;
#else
    analogReference(AR_INTERNAL_3_0);
    analogReadResolution(12);
    v = analogRead(settings.pinBatteryAdc) * 3.0f / 4095.0f;
#endif
    v *= settings.batteryDividerRatio;
    status.batteryV = status.batteryV > 0.5f ? status.batteryV * 0.8f + v * 0.2f : v;
    // Single-cell LiPo, open-circuit approximation
    static const float volts[] = {3.30f, 3.50f, 3.60f, 3.70f, 3.75f, 3.80f, 3.90f, 4.00f, 4.10f, 4.20f};
    static const int pct[] = {0, 5, 10, 25, 40, 50, 65, 80, 92, 100};
    float b = status.batteryV;
    int p = 0;
    if (b >= volts[9])
        p = 100;
    else
        for (int i = 1; i < 10; i++)
            if (b < volts[i])
            {
                p = pct[i - 1] + (int)((b - volts[i - 1]) / (volts[i] - volts[i - 1]) * (pct[i] - pct[i - 1]));
                break;
            }
    status.batteryPercent = p < 0 ? 0 : p;
}

void ioBegin()
{
    buttons[0].pin = settings.pinButton;
    buttons[1].pin = settings.pinButton2;
    for (Button &b : buttons)
        if (b.pin >= 0)
            pinMode(b.pin, INPUT_PULLUP);
    if (settings.pinStatusLed >= 0)
    {
        pinMode(settings.pinStatusLed, OUTPUT);
        ledWrite(false);
    }
    if (settings.pinChargerStat >= 0)
        pinMode(settings.pinChargerStat, INPUT_PULLUP);
#if defined(LITE_HAS_NEOPIXEL)
    if (settings.pinNeoPixel >= 0)
    {
        pixel = new Adafruit_NeoPixel(1, settings.pinNeoPixel, NEO_GRB + NEO_KHZ800);
        pixel->begin();
        pixel->setBrightness(settings.neoPixelBrightness);
        pixel->show();
    }
#endif
    status.batteryPercent = -1;
}

void ioUpdate()
{
    buttonPoll(buttons[0], settings.buttonFunction, settings.buttonHoldFunction);
    buttonPoll(buttons[1], settings.button2Function, DIY_BTN_NONE);
    ledWrite(ledState());

    static uint32_t lastSlow = 0;
    if (millis() - lastSlow < 200)
        return;
    lastSlow = millis();
#if defined(LITE_HAS_NEOPIXEL)
    if (pixel)
    {
        uint32_t c;
        uint8_t q = gnssTap.s.quality;
        if (status.configMode)
            c = pixel->Color(128, 0, 128); // purple: command mode
        else if (!status.gnssAlive)
            c = pixel->Color(255, 0, 0);
        else if (q == 4)
            c = status.tiltCorrecting ? pixel->Color(0, 255, 128) : pixel->Color(0, 255, 0);
        else if (q == 5)
            c = pixel->Color(255, 160, 0);
        else if (q == 2)
            c = pixel->Color(0, 160, 255);
        else if (q)
            c = pixel->Color(0, 0, 255);
        else
            c = pixel->Color(255, 0, 0);
        // Short dark gap every 2 s while no phone is connected
        if (!status.btConnected && blink(2000, 150))
            c = 0;
        pixel->setPixelColor(0, c);
        pixel->show();
    }
#endif
    static uint32_t lastBattery = 0;
    if (millis() - lastBattery > 5000 || !lastBattery)
    {
        lastBattery = millis();
        batteryRead();
    }
}
