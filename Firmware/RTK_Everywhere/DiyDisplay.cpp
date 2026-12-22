/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  DiyDisplay.cpp  (DIY builder fork) - see DiyDisplay.h
  Panel parameters (offsets, inversion, pins) come from research/boards2 (docs/hardware/DISPLAY_BOARDS.md).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "DiyDisplay.h"

#if !defined(DISABLE_DIY_UI)

#include <DiyTypes.h>
#include <GxEPD2_BW.h>
#include <U8g2lib.h>
#include <Arduino_GFX_Library.h>

typedef GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> DiyEpd154;
typedef GxEPD2_BW<GxEPD2_213_BN, GxEPD2_213_BN::HEIGHT> DiyEpd213;
typedef GxEPD2_BW<GxEPD2_290_BS, GxEPD2_290_BS::HEIGHT> DiyEpd290;

static uint8_t dispClass = DIY_DC_NONE;
static uint8_t dispType = 0;
static int rows = 0, cols = 0, rowH = 0, topY = 0;
static DiyLine shown[16];
static int shownN = -1;
static uint32_t lastEpdMs = 0;
static uint32_t epdCount = 0;
static int8_t blPin = -1;
static bool blActiveLow = false;

//----------------------------------------
// U8g2 on any TwoWire (the upstream i2c_0 / i2c_1 objects, not the global Wire)
//----------------------------------------
static U8G2 *oled = nullptr;
static TwoWire *oledWire = nullptr;

static uint8_t diyU8x8Byte(u8x8_t *u8x8, uint8_t msg, uint8_t argInt, void *argPtr)
{
    switch (msg)
    {
    case U8X8_MSG_BYTE_SEND:
        oledWire->write((const uint8_t *)argPtr, argInt);
        break;
    case U8X8_MSG_BYTE_INIT:
    case U8X8_MSG_BYTE_SET_DC:
        break;
    case U8X8_MSG_BYTE_START_TRANSFER:
        oledWire->beginTransmission(u8x8_GetI2CAddress(u8x8) >> 1);
        break;
    case U8X8_MSG_BYTE_END_TRANSFER:
        oledWire->endTransmission();
        break;
    default:
        return 0;
    }
    return 1;
}

class DiyU8g2 : public U8G2
{
  public:
    DiyU8g2(uint8_t type, const u8g2_cb_t *rot)
    {
        switch (type)
        {
        case DIY_DISPLAY_SH1106_128X64:
            u8g2_Setup_sh1106_i2c_128x64_noname_f(&u8g2, rot, diyU8x8Byte, u8x8_gpio_and_delay_arduino);
            break;
        case DIY_DISPLAY_SSD1306_72X40:
            u8g2_Setup_ssd1306_i2c_72x40_er_f(&u8g2, rot, diyU8x8Byte, u8x8_gpio_and_delay_arduino);
            break;
        case DIY_DISPLAY_SSD1306_128X32:
            u8g2_Setup_ssd1306_i2c_128x32_univision_f(&u8g2, rot, diyU8x8Byte, u8x8_gpio_and_delay_arduino);
            break;
        case DIY_DISPLAY_SPARKFUN_OLED_64X48:
            u8g2_Setup_ssd1306_i2c_64x48_er_f(&u8g2, rot, diyU8x8Byte, u8x8_gpio_and_delay_arduino);
            break;
        default:
            u8g2_Setup_ssd1306_i2c_128x64_noname_f(&u8g2, rot, diyU8x8Byte, u8x8_gpio_and_delay_arduino);
            break;
        }
    }
};

//----------------------------------------
// HD44780 16x2: PCF8574 backpack (P0 RS, P1 RW, P2 EN, P3 backlight, P4-P7 D4-D7) or 4-bit GPIO
//----------------------------------------
static TwoWire *lcdWire = nullptr;
static uint8_t lcdAddr = 0;
static bool lcdBacklight = true;
static int8_t lcdRs = -1, lcdEn = -1, lcdD[4] = {-1, -1, -1, -1};

static void lcdNibble(uint8_t nibble, bool rs)
{
    if (lcdWire)
    {
        uint8_t b = (nibble << 4) | (rs ? 0x01 : 0) | (lcdBacklight ? 0x08 : 0);
        lcdWire->beginTransmission(lcdAddr);
        lcdWire->write(b | 0x04); // EN high
        lcdWire->write(b);        // EN low latches
        lcdWire->endTransmission();
        delayMicroseconds(50);
        return;
    }
    digitalWrite(lcdRs, rs);
    for (int i = 0; i < 4; i++)
        digitalWrite(lcdD[i], (nibble >> i) & 1);
    digitalWrite(lcdEn, HIGH);
    delayMicroseconds(1);
    digitalWrite(lcdEn, LOW);
    delayMicroseconds(50);
}

static void lcdByte(uint8_t v, bool rs)
{
    lcdNibble(v >> 4, rs);
    lcdNibble(v & 0x0F, rs);
}

static bool lcdBegin()
{
    if (lcdWire)
    {
        lcdWire->beginTransmission(lcdAddr);
        if (lcdWire->endTransmission() != 0)
            return false;
    }
    else
    {
        pinMode(lcdRs, OUTPUT);
        pinMode(lcdEn, OUTPUT);
        for (int i = 0; i < 4; i++)
            pinMode(lcdD[i], OUTPUT);
    }
    delay(50);
    // HD44780 datasheet figure 24: 4-bit initialisation
    lcdNibble(0x03, false);
    delay(5);
    lcdNibble(0x03, false);
    delayMicroseconds(150);
    lcdNibble(0x03, false);
    lcdNibble(0x02, false);
    lcdByte(0x28, false); // 4-bit, 2 lines, 5x8
    lcdByte(0x0C, false); // display on, no cursor
    lcdByte(0x06, false); // entry mode: increment
    lcdByte(0x01, false); // clear
    delay(2);
    return true;
}

static void lcdRow(int row, const char *text)
{
    lcdByte(0x80 | (row ? 0x40 : 0x00), false);
    for (int i = 0; i < 16; i++)
        lcdByte(*text ? *text++ : ' ', true);
}

//----------------------------------------
// Colour TFT (Arduino_GFX) and e-paper (GxEPD2)
//----------------------------------------
static Arduino_GFX *tft = nullptr;
static int tftSize = 2;
static DiyEpd154 *epd154 = nullptr;
static DiyEpd213 *epd213 = nullptr;
static DiyEpd290 *epd290 = nullptr;

static uint16_t tftColor(uint8_t c)
{
    switch (c)
    {
    case DIY_COLOR_GREEN:
        return RGB565(0, 220, 0);
    case DIY_COLOR_YELLOW:
        return RGB565(255, 210, 0);
    case DIY_COLOR_RED:
        return RGB565(255, 40, 40);
    case DIY_COLOR_CYAN:
        return RGB565(0, 200, 255);
    case DIY_COLOR_GREY:
        return RGB565(140, 140, 140);
    default:
        return RGB565(255, 255, 255);
    }
}

template <class D> static void epdStart(D *d, const DiyDisplayConfig &c)
{
    if (c.spi)
        d->init(0, true, 10, false, *c.spi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
    else
        d->init(0, true, 10, false);
    d->setRotation(c.rotation);
    d->setTextColor(GxEPD_BLACK);
    d->setTextSize(2);
    d->setFullWindow();
    d->fillScreen(GxEPD_WHITE);
    d->display(false);
}

template <class D> static void epdDraw(D *d, const DiyLine *lines, int n, bool full)
{
    if (full)
        d->setFullWindow();
    else
        d->setPartialWindow(0, 0, d->width(), d->height());
    d->firstPage();
    do
    {
        d->fillScreen(GxEPD_WHITE);
        for (int i = 0; i < n && i < rows; i++)
        {
            int y = topY + i * rowH;
            if (lines[i].inverse)
            {
                d->fillRect(0, y - 2, d->width(), rowH, GxEPD_BLACK);
                d->setTextColor(GxEPD_WHITE);
            }
            else
                d->setTextColor(GxEPD_BLACK);
            d->setCursor(2, y);
            d->print(lines[i].text);
        }
    } while (d->nextPage());
    d->hibernate(); // panel draws no current between updates
}

static void setGrid(int w, int h, int charW, int lineH, int top)
{
    rowH = lineH;
    topY = top;
    rows = (h - top) / lineH;
    if (rows > 16)
        rows = 16;
    cols = w / charW;
    if (cols > 39)
        cols = 39;
}

static int dispW = 0, dispH = 0;

bool diyDisplayStart(const DiyDisplayConfig &c, char *err, size_t errLen)
{
    dispType = c.type;
    dispClass = DIY_DC_NONE;
    blPin = c.bl;
    blActiveLow = c.blActiveLow;
    if (blPin >= 0)
    {
        pinMode(blPin, OUTPUT);
        digitalWrite(blPin, blActiveLow ? LOW : HIGH);
    }
    const u8g2_cb_t *rot[4] = {U8G2_R0, U8G2_R1, U8G2_R2, U8G2_R3};

    switch (c.type)
    {
    case DIY_DISPLAY_SH1106_128X64:
    case DIY_DISPLAY_SSD1306_72X40:
    case DIY_DISPLAY_SSD1306_128X32:
        if (!c.wire)
        {
            snprintf(err, errLen, "OLED needs I2C pins");
            return false;
        }
        oledWire = c.wire;
        oled = new DiyU8g2(c.type, rot[c.rotation & 3]);
        oled->setI2CAddress((c.i2cAddr ? c.i2cAddr : 0x3C) * 2);
        if (!oled->begin())
        {
            snprintf(err, errLen, "OLED did not start");
            return false;
        }
        dispW = oled->getDisplayWidth();
        dispH = oled->getDisplayHeight();
        if (dispH < 48)
            setGrid(dispW, dispH, 5, 8, 0);
        else
            setGrid(dispW, dispH, 6, 10, 0);
        dispClass = DIY_DC_MONO;
        break;

    case DIY_DISPLAY_LCD1602_I2C:
    case DIY_DISPLAY_LCD1602_PARALLEL:
        if (c.type == DIY_DISPLAY_LCD1602_I2C)
        {
            if (!c.wire)
            {
                snprintf(err, errLen, "LCD needs I2C pins");
                return false;
            }
            lcdWire = c.wire;
            lcdAddr = c.i2cAddr;
            if (!lcdAddr)
            {
                // PCF8574 0x27 or PCF8574A 0x3F, the two common backpacks
                for (uint8_t a : {(uint8_t)0x27, (uint8_t)0x3F})
                {
                    lcdWire->beginTransmission(a);
                    if (lcdWire->endTransmission() == 0)
                    {
                        lcdAddr = a;
                        break;
                    }
                }
            }
            if (!lcdAddr)
            {
                snprintf(err, errLen, "LCD backpack not found at 0x27 / 0x3F");
                return false;
            }
        }
        else
        {
            lcdRs = c.dc;
            lcdEn = c.cs;
            lcdD[0] = c.d4;
            lcdD[1] = c.d5;
            lcdD[2] = c.d6;
            lcdD[3] = c.d7;
            if (lcdRs < 0 || lcdEn < 0 || lcdD[0] < 0 || lcdD[1] < 0 || lcdD[2] < 0 || lcdD[3] < 0)
            {
                snprintf(err, errLen, "LCD needs RS (DC), EN (CS) and D4-D7 pins");
                return false;
            }
        }
        if (!lcdBegin())
        {
            snprintf(err, errLen, "LCD did not answer");
            return false;
        }
        rows = 2;
        cols = 16;
        dispW = 16;
        dispH = 2;
        dispClass = DIY_DC_TEXT;
        break;

    case DIY_DISPLAY_EPD_213_SSD1680:
    case DIY_DISPLAY_EPD_154_SSD1681:
    case DIY_DISPLAY_EPD_290_SSD1680:
        if (c.cs < 0 || c.dc < 0 || c.busy < 0)
        {
            snprintf(err, errLen, "e-paper needs CS, DC and BUSY pins");
            return false;
        }
        if (c.type == DIY_DISPLAY_EPD_154_SSD1681)
        {
            epd154 = new DiyEpd154(GxEPD2_154_D67(c.cs, c.dc, c.rst, c.busy));
            epdStart(epd154, c);
            dispW = epd154->width();
            dispH = epd154->height();
        }
        else if (c.type == DIY_DISPLAY_EPD_213_SSD1680)
        {
            epd213 = new DiyEpd213(GxEPD2_213_BN(c.cs, c.dc, c.rst, c.busy));
            epdStart(epd213, c);
            dispW = epd213->width();
            dispH = epd213->height();
        }
        else
        {
            epd290 = new DiyEpd290(GxEPD2_290_BS(c.cs, c.dc, c.rst, c.busy));
            epdStart(epd290, c);
            dispW = epd290->width();
            dispH = epd290->height();
        }
        setGrid(dispW, dispH, 12, 22, 4);
        dispClass = DIY_DC_EPAPER;
        break;

    case DIY_DISPLAY_EPD_213_HELTEC_V11:
        if (!diyHeltecEinkBegin(c.rotation, c.rst, c.busy, err, errLen))
            return false;
        dispW = diyHeltecEinkWidth();
        dispH = diyHeltecEinkHeight();
        setGrid(dispW, dispH, 12, 22, 4);
        dispClass = DIY_DC_EPAPER;
        break;

    case DIY_DISPLAY_ST7789_170X320_I80: {
#if CONFIG_IDF_TARGET_ESP32S3
        if (c.dc < 0 || c.wr < 0)
        {
            snprintf(err, errLen, "parallel TFT needs DC and WR pins");
            return false;
        }
        // LilyGO T-Display-S3: D0-D7 = 39, 40, 41, 42, 45, 46, 47, 48 (fixed on that board)
        Arduino_DataBus *bus = new Arduino_ESP32PAR8Q(c.dc, c.cs, c.wr, c.rd, 39, 40, 41, 42, 45, 46, 47, 48);
        tft = new Arduino_ST7789(bus, c.rst, c.rotation, c.invert, 170, 320, 35, 0, 35, 0);
#else
        snprintf(err, errLen, "parallel TFT needs an ESP32-S3");
        return false;
#endif
        break;
    }

    case DIY_DISPLAY_ILI9341_240X320:
    case DIY_DISPLAY_ILI9342_320X240:
    case DIY_DISPLAY_ST7789_240X320:
    case DIY_DISPLAY_ST7789_135X240:
    case DIY_DISPLAY_ST7789_172X320:
    case DIY_DISPLAY_ST7735S_128X160:
    case DIY_DISPLAY_ST7796_320X480: {
        if (c.dc < 0 || !c.spi)
        {
            snprintf(err, errLen, "TFT needs DC and SPI pins (and a free SPI bus)");
            return false;
        }
        Arduino_DataBus *bus = new Arduino_HWSPI(c.dc, c.cs, c.sck, c.mosi, c.miso, c.spi, true);
        uint8_t r = c.rotation;
        switch (c.type)
        {
        case DIY_DISPLAY_ILI9341_240X320:
            tft = new Arduino_ILI9341(bus, c.rst, r, c.invert);
            break;
        case DIY_DISPLAY_ILI9342_320X240:
            tft = new Arduino_ILI9342(bus, c.rst, r, c.invert);
            break;
        case DIY_DISPLAY_ST7789_240X320:
            tft = new Arduino_ST7789(bus, c.rst, r, c.invert, 240, 320);
            break;
        case DIY_DISPLAY_ST7789_135X240: // T-Display: offsets 52/40 and 53/40
            tft = new Arduino_ST7789(bus, c.rst, r, c.invert, 135, 240, 52, 40, 53, 40);
            break;
        case DIY_DISPLAY_ST7789_172X320: // Waveshare 1.47": offsets 34/0
            tft = new Arduino_ST7789(bus, c.rst, r, c.invert, 172, 320, 34, 0, 34, 0);
            break;
        case DIY_DISPLAY_ST7796_320X480: // CYD ESP32-3248S035
            tft = new Arduino_ST7796(bus, c.rst, r, c.invert, 320, 480);
            break;
        default:
            tft = new Arduino_ST7735(bus, c.rst, r, c.invert, 128, 160);
            break;
        }
        break;
    }

    default:
        snprintf(err, errLen, "display type %u is not drawn by this firmware", c.type);
        return false;
    }

    if (tft)
    {
        if (!tft->begin())
        {
            snprintf(err, errLen, "TFT did not start");
            tft = nullptr;
            return false;
        }
        tft->fillScreen(RGB565(0, 0, 0));
        dispW = tft->width();
        dispH = tft->height();
        tftSize = (dispW >= 200 && dispH >= 200) ? 2 : (dispW >= 160 ? 2 : 1);
        setGrid(dispW, dispH, 6 * tftSize, 8 * tftSize + 4 * tftSize, 4);
        dispClass = DIY_DC_TFT;
    }
    shownN = -1;
    return true;
}

uint8_t diyDisplayClass()
{
    return dispClass;
}
int diyDisplayRows()
{
    return rows;
}
int diyDisplayCols()
{
    return cols;
}
int diyDisplayWidth()
{
    return dispW;
}
int diyDisplayHeight()
{
    return dispH;
}

bool diyDisplayOwnsHspi(uint8_t type)
{
    return type == DIY_DISPLAY_EPD_213_HELTEC_V11;
}

int diyDisplayRowAt(int x, int y)
{
    (void)x;
    if (dispClass != DIY_DC_TFT || y < topY)
        return -1;
    int r = (y - topY) / rowH;
    return (r < rows) ? r : -1;
}

void diyDisplaySetBacklight(bool on)
{
    if (blPin >= 0)
        digitalWrite(blPin, (on ^ blActiveLow) ? HIGH : LOW);
    if (oled)
        oled->setPowerSave(on ? 0 : 1);
    if (dispClass == DIY_DC_TEXT)
    {
        lcdBacklight = on;
        if (lcdWire)
        {
            lcdWire->beginTransmission(lcdAddr);
            lcdWire->write(on ? 0x08 : 0x00);
            lcdWire->endTransmission();
        }
    }
    if (tft)
        on ? tft->displayOn() : tft->displayOff();
}

void diyDisplayShow(const DiyLine *lines, int n, bool urgent)
{
    if (dispClass == DIY_DC_NONE)
        return;
    if (n > rows)
        n = rows;
    bool changed = (n != shownN);
    for (int i = 0; !changed && i < n; i++)
        changed = strcmp(lines[i].text, shown[i].text) || lines[i].inverse != shown[i].inverse ||
                  lines[i].color != shown[i].color;
    if (!changed)
        return;

    if (dispClass == DIY_DC_EPAPER)
    {
        uint32_t now = millis();
        if (!urgent && shownN >= 0 && (now - lastEpdMs) < 15000)
            return; // e-paper: no more than one update every 15 s unless someone is using the menu
        bool full = (++epdCount % 20) == 1; // a full refresh now and then clears ghosting
        if (dispType == DIY_DISPLAY_EPD_213_HELTEC_V11)
            diyHeltecEinkDraw(lines, n, full);
        else if (epd154)
            epdDraw(epd154, lines, n, full);
        else if (epd213)
            epdDraw(epd213, lines, n, full);
        else if (epd290)
            epdDraw(epd290, lines, n, full);
        lastEpdMs = millis();
    }
    else if (dispClass == DIY_DC_MONO)
    {
        bool small = rowH < 10;
        oled->setFont(small ? u8g2_font_5x7_tf : u8g2_font_6x10_tf);
        oled->clearBuffer();
        for (int i = 0; i < n; i++)
        {
            int base = (i + 1) * rowH - 1;
            if (lines[i].inverse)
            {
                oled->setDrawColor(1);
                oled->drawBox(0, i * rowH, oled->getDisplayWidth(), rowH);
                oled->setDrawColor(0);
                oled->drawStr(1, base, lines[i].text);
                oled->setDrawColor(1);
            }
            else
                oled->drawStr(0, base, lines[i].text);
        }
        oled->sendBuffer();
    }
    else if (dispClass == DIY_DC_TEXT)
    {
        for (int r = 0; r < 2; r++)
        {
            char row[17];
            const char *t = (r < n) ? lines[r].text : "";
            snprintf(row, sizeof(row), "%s%s", (r < n && lines[r].inverse) ? ">" : "", t);
            lcdRow(r, row);
        }
    }
    else if (dispClass == DIY_DC_TFT)
    {
        tft->setTextSize(tftSize);
        for (int i = 0; i < rows; i++)
        {
            const DiyLine *l = (i < n) ? &lines[i] : nullptr;
            bool same = (shownN >= 0 && i < shownN && l && !strcmp(l->text, shown[i].text) &&
                         l->inverse == shown[i].inverse && l->color == shown[i].color) ||
                        (!l && (shownN < 0 || i >= shownN));
            if (same)
                continue;
            int y = topY + i * rowH;
            uint16_t bg = (l && l->inverse) ? RGB565(255, 255, 255) : RGB565(0, 0, 0);
            tft->fillRect(0, y - 2, dispW, rowH, bg);
            if (l)
            {
                tft->setTextColor(l->inverse ? RGB565(0, 0, 0) : tftColor(l->color), bg);
                tft->setCursor(4, y);
                tft->print(l->text);
            }
        }
    }

    for (int i = 0; i < n; i++)
        shown[i] = lines[i];
    shownN = n;
}

#else // DISABLE_DIY_UI
bool diyDisplayStart(const DiyDisplayConfig &, char *err, size_t errLen)
{
    snprintf(err, errLen, "display support not compiled");
    return false;
}
uint8_t diyDisplayClass()
{
    return DIY_DC_NONE;
}
int diyDisplayRows()
{
    return 0;
}
int diyDisplayCols()
{
    return 0;
}
void diyDisplayShow(const DiyLine *, int, bool) {}
void diyDisplaySetBacklight(bool) {}
int diyDisplayRowAt(int, int)
{
    return -1;
}
int diyDisplayWidth()
{
    return 0;
}
int diyDisplayHeight()
{
    return 0;
}
bool diyDisplayOwnsHspi(uint8_t)
{
    return false;
}
#endif // DISABLE_DIY_UI
