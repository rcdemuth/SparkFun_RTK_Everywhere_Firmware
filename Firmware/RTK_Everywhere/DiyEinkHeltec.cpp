/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  DiyEinkHeltec.cpp  (DIY builder fork)

  Heltec Wireless Paper e-paper panels that GxEPD2 does not drive, through heltec-eink-modules 4.6.0.
  Compiled only for the heltec-wireless-paper target (-DWIRELESS_PAPER -DDIY_HELTEC_EINK): the library
  takes its pins from the WIRELESS_PAPER platform header (SPI 3/2 on its own HSPI bus, CS 4, DC 5, RST 6,
  BUSY 7).
    V1.1  (green tab)   LCMEN2R13EFC1, Fitipower JD79656: BUSY reads LOW while RST is held low
    V1.1.1 / V1.2       E0213A367, SSD1682:              BUSY reads HIGH while RST is held low
  Detection as in Meshtastic einkDetect.h (research boards2/DISPLAY_BOARDS.md). V1.0 panels (SSD1680)
  use the GxEPD2 "E-paper 2.13 in SSD1680" display type instead.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "DiyDisplay.h"

#if defined(DIY_HELTEC_EINK) && defined(WIRELESS_PAPER) && !defined(DISABLE_DIY_UI)

#include <heltec-eink-modules.h>

static BaseDisplay *eink = nullptr;

bool diyHeltecEinkBegin(uint8_t rotation, int8_t rstPin, int8_t busyPin, char *err, size_t errLen)
{
    int8_t rst = rstPin >= 0 ? rstPin : 6;
    int8_t busy = busyPin >= 0 ? busyPin : 7;
    pinMode(rst, OUTPUT);
    pinMode(busy, INPUT);
    digitalWrite(rst, LOW);
    delay(10);
    bool fitipower = digitalRead(busy) == LOW;
    digitalWrite(rst, HIGH);
    delay(10);
    if (fitipower)
        eink = new EInkDisplay_WirelessPaperV1_1();
    else
        eink = new EInkDisplay_WirelessPaperV1_1_1();
    if (!eink)
    {
        snprintf(err, errLen, "e-paper allocation failed");
        return false;
    }
    eink->setRotation(rotation);
    eink->fastmodeOn();
    return true;
}

int diyHeltecEinkWidth()
{
    return eink ? eink->width() : 0;
}

int diyHeltecEinkHeight()
{
    return eink ? eink->height() : 0;
}

void diyHeltecEinkDraw(const DiyLine *lines, int n, bool full)
{
    if (!eink)
        return;
    if (full)
        eink->fastmodeOff();
    else
        eink->fastmodeOn();
    const int rowH = 22, top = 4;
    while (eink->calculating())
    {
        eink->setTextSize(2);
        for (int i = 0; i < n; i++)
        {
            int y = top + i * rowH;
            if (lines[i].inverse)
            {
                eink->fillRect(0, y - 2, eink->width(), rowH, BLACK);
                eink->setTextColor(WHITE);
            }
            else
                eink->setTextColor(BLACK);
            eink->setCursor(2, y);
            eink->print(lines[i].text);
        }
    }
}

#else
bool diyHeltecEinkBegin(uint8_t, int8_t, int8_t, char *err, size_t errLen)
{
    snprintf(err, errLen, "Heltec e-paper support is only in the heltec-wireless-paper build");
    return false;
}
void diyHeltecEinkDraw(const DiyLine *, int, bool) {}
int diyHeltecEinkWidth()
{
    return 0;
}
int diyHeltecEinkHeight()
{
    return 0;
}
#endif
