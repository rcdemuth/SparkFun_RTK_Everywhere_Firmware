/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  DiyDisplay.h  (DIY builder fork)

  Text-row display drivers for the DIY builder, kept in their own translation unit (DiyDisplay.cpp)
  so the display libraries' colour macros never meet the RTK Everywhere sketch.
    U8g2 2.36.19                  SH1106 128x64, SSD1306 72x40 / 128x32 (I2C, on any TwoWire)
    GFX Library for Arduino 1.5.0 ILI9341, ILI9342C, ST7789 (240x320, 135x240, 172x320), ST7735S (SPI),
                                  ST7789 170x320 8-bit parallel (T-Display-S3, ESP32-S3 only)
    GxEPD2 1.6.9                  e-paper 2.13" SSD1680, 1.54" SSD1681, 2.9" SSD1680 (SPI)
    heltec-eink-modules 4.6.0     Heltec Wireless Paper V1.1 / V1.1.1 / V1.2 panels (DiyEinkHeltec.cpp)
    built in                      HD44780 16x2 LCD on a PCF8574 I2C backpack or 4-bit GPIO
  The SparkFun OLED screens and SSD1306 / SSD1315 128x64 panels use the upstream Display.ino instead.
  DiyUi.ino decides what to show; this file only draws rows of text.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#ifndef __DIY_DISPLAY_H__
#define __DIY_DISPLAY_H__

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

struct DiyDisplayConfig
{
    uint8_t type;     // DIY_DISPLAY_TYPE_e
    uint8_t rotation; // 0-3
    uint8_t i2cAddr;  // 7-bit, 0 = default
    bool invert;      // IPS panels
    bool blActiveLow;
    int8_t cs, dc, rst, busy, bl, sck, mosi, miso, wr, rd, d4, d5, d6, d7;
    TwoWire *wire; // I2C displays
    SPIClass *spi; // SPI displays: bus already started on sck / miso / mosi
};

enum DiyColor : uint8_t
{
    DIY_COLOR_WHITE = 0,
    DIY_COLOR_GREEN,
    DIY_COLOR_YELLOW,
    DIY_COLOR_RED,
    DIY_COLOR_CYAN,
    DIY_COLOR_GREY,
};

struct DiyLine
{
    char text[40];
    uint8_t color;
    bool inverse; // menu selection
};

enum DiyDisplayClass : uint8_t
{
    DIY_DC_NONE = 0,
    DIY_DC_MONO,   // small monochrome OLED
    DIY_DC_TEXT,   // 16x2 character LCD
    DIY_DC_EPAPER, // slow refresh
    DIY_DC_TFT,    // colour, fast, may have touch
};

bool diyDisplayStart(const DiyDisplayConfig &c, char *err, size_t errLen);
uint8_t diyDisplayClass();
int diyDisplayRows();
int diyDisplayCols();
// Draw the rows that changed. E-paper redraws at most every 15 s unless urgent (menu use).
void diyDisplayShow(const DiyLine *lines, int n, bool urgent);
void diyDisplaySetBacklight(bool on);
// Screen coordinates -> row index (touch), -1 outside the rows
int diyDisplayRowAt(int x, int y);
int diyDisplayWidth();
int diyDisplayHeight();
// Uses its own SPI host (Heltec e-paper library): the SPI allocator must not hand that host out
bool diyDisplayOwnsHspi(uint8_t type);

// Heltec Wireless Paper V1.1+ (DiyEinkHeltec.cpp, compiled with -DDIY_HELTEC_EINK)
bool diyHeltecEinkBegin(uint8_t rotation, int8_t rstPin, int8_t busyPin, char *err, size_t errLen);
void diyHeltecEinkDraw(const DiyLine *lines, int n, bool full);
int diyHeltecEinkWidth();
int diyHeltecEinkHeight();

#endif // __DIY_DISPLAY_H__
