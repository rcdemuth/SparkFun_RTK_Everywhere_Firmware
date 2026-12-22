// DiyRadio.h (DIY builder fork): SPI LoRa radio wrapper, see DiyRadio.cpp
#ifndef __DIY_RADIO_H__
#define __DIY_RADIO_H__

#include <Arduino.h>
#include <SPI.h>

struct DiyRadioConfig
{
    uint8_t type; // DIY_LORA_SX1262 or DIY_LORA_SX1276
    int8_t cs, irq, rst, busy;
    SPIClass *spi;
    float freqMhz, bwKhz, tcxoV;
    uint8_t sf, cr, syncWord;
    int8_t powerDbm;
};

int diyRadioBegin(const DiyRadioConfig &c); // 0 = ok, else a RadioLib error code
bool diyRadioIrqPending();                  // packet sent or received since the last call
void diyRadioStartReceive();
bool diyRadioStartTransmit(const uint8_t *data, size_t len);
void diyRadioFinishTransmit();
int diyRadioRead(uint8_t *buf, size_t max, int *rssi);
uint32_t diyRadioTimeOnAirMs(size_t len);

#endif
