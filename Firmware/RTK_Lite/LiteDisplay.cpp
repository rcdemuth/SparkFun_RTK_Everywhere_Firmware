/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteDisplay.cpp - one status screen on whatever display the board has (AT-DisplayType, numbers
  from DIY_DISPLAY_TYPE_e): fix type, satellites, accuracy, tilt, links, battery, rover/base.
    U8g2 2.36.19               SSD1306 128x64 / 72x40 / 128x32 / 64x48, SH1106, SSD1315 (I2C)
    hd44780 1.3.2              LCD 1602 with PCF8574 backpack (I2C, address auto-detected)
    GxEPD2 1.6.9               e-paper 1.54" SSD1681 (T-Echo), 2.13" / 2.9" SSD1680 (SPI)
    GFX Library for Arduino 1.5.0  ST7789 (Waveshare C6 1.47", 240x320, 135x240), ILI9341, ILI9342,
                               ST7735S (SPI; Arduino_HWSPI, the bus class that builds on the C6)
  Library versions: research/proto2/LIBRARIES.md. Not in Lite: 8-bit parallel TFT (T-Display-S3),
  LCD 1602 parallel, the Heltec V1.1 e-paper panel.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"
#include <Wire.h>

TwoWire *liteWire();

#if defined(LITE_HAS_U8G2)
#include <U8g2lib.h>
static U8G2 *oled = nullptr;
#endif
#if defined(LITE_HAS_LCD)
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
static hd44780_I2Cexp *lcd = nullptr;
#endif
#if defined(LITE_HAS_EPD)
#include <GxEPD2_BW.h>
typedef GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> Epd154;
typedef GxEPD2_BW<GxEPD2_213_BN, GxEPD2_213_BN::HEIGHT> Epd213;
typedef GxEPD2_BW<GxEPD2_290_BS, GxEPD2_290_BS::HEIGHT> Epd290;
static Epd154 *epd154 = nullptr;
static Epd213 *epd213 = nullptr;
static Epd290 *epd290 = nullptr;
static uint32_t epdCount = 0;
#if defined(LITE_MCU_NRF52)
static SPIClass *epdSpi = nullptr;
#endif
#endif
#if defined(LITE_HAS_TFT)
#include <Arduino_GFX_Library.h>
static Arduino_GFX *tft = nullptr;
static char tftShown[8][28];
#endif

static uint8_t kind = 0; // 0 none, 1 OLED, 2 LCD, 3 EPD, 4 TFT
static uint32_t lastDrawMs = 0;
static bool backlightOn = true;
static uint8_t lastQuality = 255;

//----------------------------------------
// The status text, shared by every display
//----------------------------------------
static int buildLines(char lines[][28], int maxLines, int width)
{
    const diytilt::GnssSnapshot &s = gnssTap.s;
    int n = 0;
    auto add = [&](const char *fmt, ...) {
        if (n >= maxLines)
            return;
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(lines[n], 28, fmt, ap);
        va_end(ap);
        if (width < 27)
            lines[n][width] = 0;
        n++;
    };
    if (!status.gnssAlive)
        add("GNSS: no data");
    else
        add("%s %usv", gnssFixText(s.quality), s.satellites);
    if (s.gstValid && s.ggaValid)
    {
        float h = sqrtf(s.sigmaLat * s.sigmaLat + s.sigmaLon * s.sigmaLon);
        add(h < 10 ? "H%.3f V%.3f" : "H%.1f V%.1f", h, s.sigmaAlt);
    }
    else
        add("HDOP %.1f", s.hdop);
    if (settings.imuType == DIY_IMU_NONE)
        add("Tilt off");
    else
        add("%s", status.tiltText);
    char lora = !status.loraOnline ? '-' : (status.loraLastRxMs && millis() - status.loraLastRxMs < 5000) ? 'R'
                                       : settings.gnssMode == LITE_MODE_BASE ? 'T'
                                                                              : '?';
    add("BT%c NT%c LR%c %s", status.btConnected ? '+' : '-', status.ntripConnected ? '+' : (status.wifiConnected ? 'w' : '-'),
        lora, settings.gnssMode == LITE_MODE_BASE ? "BASE" : "ROVER");
    if (status.batteryPercent >= 0)
        add("Bat %d%% %.2fV%s", status.batteryPercent, status.batteryV, status.configMode ? " CFG" : "");
    else if (status.configMode)
        add("Config mode");
    if (status.lastMessage[0] && millis() - status.lastMessageMs < 10000)
        add("%s", status.lastMessage);
    return n;
}

//----------------------------------------
// E-paper: keep receiver data moving while the panel is busy
//----------------------------------------
#if defined(LITE_HAS_EPD)
static void epdBusy(const void *)
{
    displayPump();
}

template <class D> static void epdDraw(D *d, bool full)
{
    char lines[8][28];
    int n = buildLines(lines, 8, d->width() / 12);
    if (full)
        d->setFullWindow();
    else
        d->setPartialWindow(0, 0, d->width(), d->height());
    d->firstPage();
    do
    {
        d->fillScreen(GxEPD_WHITE);
        d->setTextColor(GxEPD_BLACK);
        d->setTextSize(2);
        for (int i = 0; i < n; i++)
        {
            d->setCursor(2, 4 + i * 24);
            d->print(lines[i]);
        }
    } while (d->nextPage());
}

template <class D> static void epdBegin(D *d)
{
#if defined(LITE_MCU_NRF52)
    if (settings.pinDisplaySck >= 0 && settings.pinDisplayMosi >= 0)
    {
        // Own bus (T-Echo): SPIM2, dummy MISO on P1.06 as LilyGO's code does
        epdSpi = new SPIClass(NRF_SPIM2, 38, settings.pinDisplaySck, settings.pinDisplayMosi);
        d->init(0, true, 10, false, *epdSpi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
    }
    else
#endif
    {
        SPIClass *spi = liteSpi();
        if (spi)
            d->init(0, true, 10, false, *spi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
        else
            d->init(0, true, 10, false);
    }
    d->epd2.setBusyCallback(epdBusy);
    d->setRotation(settings.displayRotation);
    epdDraw(d, true);
}
#endif

void displayBegin()
{
    uint8_t t = settings.displayType;
    if (t == DIY_DISPLAY_NONE)
        return;
    if (settings.pinSdCs >= 0)
    {
        pinMode(settings.pinSdCs, OUTPUT); // keep an SD card off the shared bus
        digitalWrite(settings.pinSdCs, HIGH);
    }
    if (settings.pinDisplayBacklight >= 0)
    {
        pinMode(settings.pinDisplayBacklight, OUTPUT);
        digitalWrite(settings.pinDisplayBacklight, HIGH);
    }
#if defined(LITE_HAS_U8G2)
    if (t <= DIY_DISPLAY_SSD1315_128X64)
    {
        if (!liteWire())
        {
            statusMessage("Display: no I2C pins");
            return;
        }
        const u8g2_cb_t *rot = settings.displayRotation == 2 ? U8G2_R2 : U8G2_R0;
        switch (t)
        {
        case DIY_DISPLAY_SPARKFUN_OLED_64X48:
            oled = new U8G2_SSD1306_64X48_ER_F_HW_I2C(rot);
            break;
        case DIY_DISPLAY_SH1106_128X64:
            oled = new U8G2_SH1106_128X64_NONAME_F_HW_I2C(rot);
            break;
        case DIY_DISPLAY_SSD1306_72X40:
            oled = new U8G2_SSD1306_72X40_ER_F_HW_I2C(rot);
            break;
        case DIY_DISPLAY_SSD1306_128X32:
            oled = new U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C(rot);
            break;
        default: // SparkFun 128x64, SSD1306 128x64, SSD1315 (SSD1306 compatible)
            oled = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(rot);
            break;
        }
        oled->setI2CAddress(settings.displayAddress * 2);
        oled->begin();
        kind = 1;
        return;
    }
#endif
#if defined(LITE_HAS_LCD)
    if (t == DIY_DISPLAY_LCD1602_I2C)
    {
        if (!liteWire())
            return;
        lcd = new hd44780_I2Cexp(); // auto-detects address and backpack wiring
        if (lcd->begin(16, 2) != 0)
        {
            statusMessage("LCD 1602 not found");
            delete lcd;
            lcd = nullptr;
            return;
        }
        kind = 2;
        return;
    }
#endif
#if defined(LITE_HAS_EPD)
    if (t == DIY_DISPLAY_EPD_154_SSD1681 || t == DIY_DISPLAY_EPD_213_SSD1680 || t == DIY_DISPLAY_EPD_290_SSD1680)
    {
        int8_t cs = settings.pinDisplayCs, dc = settings.pinDisplayDc, rst = settings.pinDisplayRst,
               busy = settings.pinDisplayBusy;
        if (cs < 0 || dc < 0 || busy < 0)
        {
            statusMessage("E-paper: set PinDisplayCs/Dc/Busy");
            return;
        }
        if (t == DIY_DISPLAY_EPD_154_SSD1681)
            epdBegin(epd154 = new Epd154(GxEPD2_154_D67(cs, dc, rst, busy)));
        else if (t == DIY_DISPLAY_EPD_213_SSD1680)
            epdBegin(epd213 = new Epd213(GxEPD2_213_BN(cs, dc, rst, busy)));
        else
            epdBegin(epd290 = new Epd290(GxEPD2_290_BS(cs, dc, rst, busy)));
        kind = 3;
        return;
    }
#endif
#if defined(LITE_HAS_TFT)
    if (t >= DIY_DISPLAY_ILI9341_240X320 && t <= DIY_DISPLAY_ST7735S_128X160 && t != DIY_DISPLAY_ST7789_170X320_I80)
    {
        int8_t cs = settings.pinDisplayCs, dc = settings.pinDisplayDc, rst = settings.pinDisplayRst;
        if (cs < 0 || dc < 0 || !liteSpi())
        {
            statusMessage("TFT: set PinDisplayCs/Dc and the SPI pins");
            return;
        }
#if defined(LITE_MCU_ESP32)
        Arduino_DataBus *bus =
            new Arduino_HWSPI(dc, cs, settings.pinSpiSck, settings.pinSpiMosi, settings.pinSpiMiso, &SPI, true);
#else
        Arduino_DataBus *bus = new Arduino_HWSPI(dc, cs, liteSpi(), true);
#endif
        uint8_t r = settings.displayRotation;
        switch (t)
        {
        case DIY_DISPLAY_ILI9341_240X320:
            tft = new Arduino_ILI9341(bus, rst, r, false);
            break;
        case DIY_DISPLAY_ILI9342_320X240:
            tft = new Arduino_ILI9342(bus, rst, r, false);
            break;
        case DIY_DISPLAY_ST7789_240X320:
            tft = new Arduino_ST7789(bus, rst, r, true, 240, 320);
            break;
        case DIY_DISPLAY_ST7789_135X240:
            tft = new Arduino_ST7789(bus, rst, r, true, 135, 240, 52, 40, 53, 40);
            break;
        case DIY_DISPLAY_ST7789_172X320: // Waveshare ESP32-C6-LCD-1.47: offsets 34/0 ([DB] §5)
            tft = new Arduino_ST7789(bus, rst, r, true, 172, 320, 34, 0, 34, 0);
            break;
        default: // ST7735S 128x160
            tft = new Arduino_ST7735(bus, rst, r, false, 128, 160);
            break;
        }
        if (!tft->begin())
        {
            statusMessage("TFT init failed");
            tft = nullptr;
            return;
        }
        tft->fillScreen(BLACK);
        memset(tftShown, 0, sizeof(tftShown));
        kind = 4;
        return;
    }
#endif
    statusMessage("Display type %u is not available in this build", t);
}

void displayToggleBacklight()
{
    backlightOn = !backlightOn;
    if (settings.pinDisplayBacklight >= 0)
        digitalWrite(settings.pinDisplayBacklight, backlightOn ? HIGH : LOW);
#if defined(LITE_HAS_U8G2)
    if (oled)
        oled->setPowerSave(backlightOn ? 0 : 1);
#endif
#if defined(LITE_HAS_LCD)
    if (lcd)
        backlightOn ? lcd->backlight() : lcd->noBacklight();
#endif
}

void displayPump()
{
    liteYield();
}

void displayUpdate()
{
    if (!kind)
        return;
    uint32_t now = millis();
    char lines[8][28];
#if defined(LITE_HAS_U8G2)
    if (kind == 1 && now - lastDrawMs >= 1000)
    {
        lastDrawMs = now;
        int w = oled->getDisplayWidth(), h = oled->getDisplayHeight();
        bool small = w < 100;
        oled->setFont(small ? u8g2_font_5x7_tf : u8g2_font_6x10_tf);
        int lh = small ? 8 : 10;
        int n = buildLines(lines, h / lh, w / (small ? 5 : 6));
        oled->clearBuffer();
        for (int i = 0; i < n; i++)
            oled->drawStr(0, (i + 1) * lh - 1, lines[i]);
        oled->sendBuffer();
    }
#endif
#if defined(LITE_HAS_LCD)
    if (kind == 2 && now - lastDrawMs >= 1000)
    {
        lastDrawMs = now;
        int n = buildLines(lines, 6, 16);
        // Line 1: fix; line 2 rotates through accuracy, tilt, links, battery every 3 s
        int second = 1 + (int)((now / 3000) % (n > 1 ? n - 1 : 1));
        for (int r = 0; r < 2; r++)
        {
            char row[17];
            snprintf(row, sizeof(row), "%-16s", r == 0 ? lines[0] : (second < n ? lines[second] : ""));
            lcd->setCursor(0, r);
            lcd->print(row);
        }
    }
#endif
#if defined(LITE_HAS_EPD)
    if (kind == 3)
    {
        uint8_t q = gnssTap.s.quality;
        bool due = now - lastDrawMs >= 15000 || (q != lastQuality && now - lastDrawMs >= 3000);
        if (due)
        {
            lastDrawMs = now;
            lastQuality = q;
            bool full = (++epdCount % 20) == 0; // a full refresh now and then clears ghosting
            if (epd154)
                epdDraw(epd154, full);
            else if (epd213)
                epdDraw(epd213, full);
            else if (epd290)
                epdDraw(epd290, full);
            lastDrawMs = millis();
        }
    }
#endif
#if defined(LITE_HAS_TFT)
    if (kind == 4 && now - lastDrawMs >= 500)
    {
        lastDrawMs = now;
        int ts = tft->width() >= 200 ? 3 : 2;
        int cw = 6 * ts, lh = 8 * ts + 6;
        int n = buildLines(lines, 8, tft->width() / cw);
        tft->setTextSize(ts);
        for (int i = 0; i < 8; i++)
        {
            const char *txt = i < n ? lines[i] : "";
            if (!strcmp(txt, tftShown[i]))
                continue;
            strncpy(tftShown[i], txt, sizeof(tftShown[i]) - 1);
            uint16_t color = WHITE;
            if (i == 0)
            {
                uint8_t q = gnssTap.s.quality;
                color = q == 4 ? GREEN : q == 5 ? YELLOW : q ? CYAN : RED;
            }
            else if (i == 2 && status.tiltCorrecting)
                color = GREEN;
            tft->fillRect(0, 4 + i * lh, tft->width(), lh, BLACK);
            tft->setTextColor(color);
            tft->setCursor(2, 4 + i * lh);
            tft->print(txt);
        }
    }
#endif
}
