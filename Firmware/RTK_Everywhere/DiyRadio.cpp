/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  DiyRadio.cpp  (DIY builder fork)

  SPI LoRa radios through RadioLib 7.8.1 (the float begin() API; 8.0.0 changed it), in their own
  translation unit. DiyLora.ino holds the RTCM logic. Same radio parameters as RTK Lite (LiteLora.cpp):
  SX1262 with DIO2 as the RF switch and an optional TCXO on DIO3; SX1276 / SX1278 with DIO0 as the
  interrupt (diyPinLoraDio1) and DIO1 on diyPinLoraBusy.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include <Arduino.h>
#include <SPI.h>

#include "DiyRadio.h"

#if !defined(DISABLE_DIY_LORA)

#include <DiyTypes.h>
#include <RadioLib.h>

static PhysicalLayer *radio = nullptr;
static volatile bool radioIrq = false;

static void diyRadioIsr()
{
    radioIrq = true;
}

int diyRadioBegin(const DiyRadioConfig &c)
{
    if (c.cs < 0 || c.irq < 0 || !c.spi)
        return -1000;
    int16_t st;
    uint32_t nc = RADIOLIB_NC;
    if (c.type == DIY_LORA_SX1262)
    {
        Module *m = new Module(c.cs, c.irq, c.rst < 0 ? nc : c.rst, c.busy < 0 ? nc : c.busy, *c.spi);
        SX1262 *r = new SX1262(m);
        st = r->begin(c.freqMhz, c.bwKhz, c.sf, c.cr, c.syncWord, c.powerDbm, 8, c.tcxoV, false);
        if (st == RADIOLIB_ERR_NONE)
            r->setDio2AsRfSwitch(true);
        radio = r;
    }
    else
    {
        Module *m = new Module(c.cs, c.irq, c.rst < 0 ? nc : c.rst, c.busy < 0 ? nc : c.busy, *c.spi);
        SX1276 *r = new SX1276(m);
        int8_t p = c.powerDbm < 2 ? 2 : (c.powerDbm > 17 ? 17 : c.powerDbm);
        st = r->begin(c.freqMhz, c.bwKhz, c.sf, c.cr, c.syncWord, p, 8, 0);
        radio = r;
    }
    if (st != RADIOLIB_ERR_NONE)
    {
        radio = nullptr;
        return st;
    }
    radio->setPacketReceivedAction(diyRadioIsr);
    radio->setPacketSentAction(diyRadioIsr);
    return 0;
}

bool diyRadioIrqPending()
{
    if (!radioIrq)
        return false;
    radioIrq = false;
    return true;
}

void diyRadioStartReceive()
{
    if (radio)
        radio->startReceive();
}

bool diyRadioStartTransmit(const uint8_t *data, size_t len)
{
    return radio && radio->startTransmit(data, len) == RADIOLIB_ERR_NONE;
}

void diyRadioFinishTransmit()
{
    if (radio)
        radio->finishTransmit();
}

int diyRadioRead(uint8_t *buf, size_t max, int *rssi)
{
    if (!radio)
        return 0;
    size_t n = radio->getPacketLength();
    if (n > max)
        n = max;
    if (radio->readData(buf, n) != RADIOLIB_ERR_NONE)
        return 0;
    if (rssi)
        *rssi = (int)radio->getRSSI();
    return (int)n;
}

uint32_t diyRadioTimeOnAirMs(size_t len)
{
    return radio ? (uint32_t)(radio->getTimeOnAir(len) / 1000) : 0;
}

#else
int diyRadioBegin(const DiyRadioConfig &)
{
    return -1001;
}
bool diyRadioIrqPending()
{
    return false;
}
void diyRadioStartReceive() {}
bool diyRadioStartTransmit(const uint8_t *, size_t)
{
    return false;
}
void diyRadioFinishTransmit() {}
int diyRadioRead(uint8_t *, size_t, int *)
{
    return 0;
}
uint32_t diyRadioTimeOnAirMs(size_t)
{
    return 0;
}
#endif
