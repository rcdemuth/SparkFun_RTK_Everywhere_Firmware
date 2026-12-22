/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteLora.cpp - RTCM over LoRa: the base sends its receiver's RTCM, the rover writes what it
  hears into its receiver.
    SX1262 / SX1276 (SPI, RadioLib 7.8.1): whole RTCM frames packed into <= 255-byte packets
    EBYTE E22 / E32 (UART transparent mode): raw RTCM bytes, the module packetises
    REYAX RYLR998 / RYLR896 (UART AT commands): base64 in AT+SEND (<= 180 raw bytes per packet)
  Parameters and limits: research/proto2/LORA_RADIOS.md. Default 915 MHz, SF7, BW250, CR 4/5,
  10 dBm. Check the rules for your band and country before transmitting (docs/RTK_LITE.md).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"

#if defined(LITE_HAS_LORA)
#include <LinkCodecs.h>
#include <RadioLib.h>

static bool isBase()
{
    return settings.gnssMode == LITE_MODE_BASE;
}

//----------------------------------------
// Packet queue (base) and duty-cycle budget
//----------------------------------------
struct LoraPacket
{
    uint8_t len;
    uint8_t data[255];
};
static const int kQueue = 8;
static LoraPacket queue[kQueue];
static int qHead = 0, qTail = 0;
static diyrtk::RtcmPacketizer packetizer(255);
static uint32_t lastFrameMs = 0;
static float dutyBudgetMs = 0;
static uint32_t dutyLastMs = 0;

static void enqueue(const uint8_t *d, size_t n)
{
    int next = (qHead + 1) % kQueue;
    if (next == qTail)
        qTail = (qTail + 1) % kQueue; // full: drop the oldest, fresh corrections matter more
    queue[qHead].len = (uint8_t)n;
    memcpy(queue[qHead].data, d, n);
    qHead = next;
}

static bool dutyAllows(uint32_t airMs)
{
    if (!settings.loraDutyPct)
        return true;
    uint32_t now = millis();
    float rate = settings.loraDutyPct / 100.0f;
    dutyBudgetMs += (now - dutyLastMs) * rate;
    dutyLastMs = now;
    float cap = 3600000.0f * rate; // ERC/REC 70-03: duty cycle over a one-hour window
    if (dutyBudgetMs > cap)
        dutyBudgetMs = cap;
    if (dutyBudgetMs < airMs)
        return false;
    dutyBudgetMs -= airMs;
    return true;
}

//----------------------------------------
// SPI radios (RadioLib)
//----------------------------------------
static PhysicalLayer *radio = nullptr;
static volatile bool radioIrq = false;
static bool transmitting = false;

#if defined(LITE_MCU_ESP32)
static void IRAM_ATTR radioIsr()
#else
static void radioIsr()
#endif
{
    radioIrq = true;
}

static bool radioBegin()
{
    if (settings.pinLoraCs < 0 || settings.pinLoraDio1 < 0)
    {
        snprintf(status.loraText, sizeof(status.loraText), "no CS / DIO pins");
        return false;
    }
    SPIClass *spi = liteSpi();
    if (!spi)
    {
        snprintf(status.loraText, sizeof(status.loraText), "no SPI pins");
        return false;
    }
    int16_t st;
    float tcxo = settings.loraTcxoV;
    if (settings.loraType == DIY_LORA_SX1262)
    {
        Module *m = new Module(settings.pinLoraCs, settings.pinLoraDio1,
                               settings.pinLoraRst < 0 ? RADIOLIB_NC : settings.pinLoraRst,
                               settings.pinLoraBusy < 0 ? RADIOLIB_NC : settings.pinLoraBusy, *spi);
        SX1262 *r = new SX1262(m);
        st = r->begin(settings.loraFreqMHz, settings.loraBwKHz, settings.loraSf, settings.loraCr, settings.loraSyncWord,
                      settings.loraPowerDbm, 8, tcxo, false);
        if (st == RADIOLIB_ERR_NONE)
            r->setDio2AsRfSwitch(true); // T-Echo / most SX1262 modules switch TX/RX with DIO2
        radio = r;
    }
    else
    {
        // SX127x: DIO0 on PinLoraDio1, DIO1 on PinLoraBusy
        Module *m = new Module(settings.pinLoraCs, settings.pinLoraDio1,
                               settings.pinLoraRst < 0 ? RADIOLIB_NC : settings.pinLoraRst,
                               settings.pinLoraBusy < 0 ? RADIOLIB_NC : settings.pinLoraBusy, *spi);
        SX1276 *r = new SX1276(m);
        int8_t p = settings.loraPowerDbm < 2 ? 2 : (settings.loraPowerDbm > 17 ? 17 : settings.loraPowerDbm);
        st = r->begin(settings.loraFreqMHz, settings.loraBwKHz, settings.loraSf, settings.loraCr, settings.loraSyncWord,
                      p, 8, 0);
        radio = r;
    }
    if (st != RADIOLIB_ERR_NONE)
    {
        snprintf(status.loraText, sizeof(status.loraText), "radio error %d", st);
        statusMessage("LoRa: %s", status.loraText);
        radio = nullptr;
        return false;
    }
    radio->setPacketReceivedAction(radioIsr);
    radio->setPacketSentAction(radioIsr);
    if (!isBase())
        radio->startReceive();
    return true;
}

static void radioUpdate()
{
    if (!radio)
        return;
    if (radioIrq)
    {
        radioIrq = false;
        if (transmitting)
        {
            radio->finishTransmit();
            transmitting = false;
            status.loraPacketsTx++;
        }
        else if (!isBase())
        {
            uint8_t buf[256];
            size_t n = radio->getPacketLength();
            if (n > sizeof(buf))
                n = sizeof(buf);
            if (radio->readData(buf, n) == RADIOLIB_ERR_NONE && n)
            {
                gnssWrite(buf, n, "LoRa");
                status.loraPacketsRx++;
                status.loraLastRxMs = millis();
                status.loraRssi = (int)radio->getRSSI();
            }
            radio->startReceive();
        }
    }
    if (isBase() && !transmitting && qTail != qHead)
    {
        LoraPacket &p = queue[qTail];
        uint32_t air = (uint32_t)(radio->getTimeOnAir(p.len) / 1000);
        qTail = (qTail + 1) % kQueue;
        if (!dutyAllows(air))
            return; // over the duty-cycle budget: this packet is dropped
        if (radio->startTransmit(p.data, p.len) == RADIOLIB_ERR_NONE)
            transmitting = true;
    }
}

//----------------------------------------
// UART modules
//----------------------------------------
static Stream *mod = nullptr;
static char line[300];
static size_t lineLen = 0;
static bool rylrBusy = false;
static uint32_t rylrSentMs = 0;

static void modePins(bool m0, bool m1)
{
    if (settings.pinLoraM0 >= 0)
        digitalWrite(settings.pinLoraM0, m0);
    if (settings.pinLoraM1 >= 0)
        digitalWrite(settings.pinLoraM1, m1);
    delay(50); // "after 1 ms it can start working"; no AUX pin is read, so wait longer
}

static bool readUntil(const char *what, uint32_t ms)
{
    char buf[64];
    size_t n = 0;
    uint32_t t = millis();
    while (millis() - t < ms)
    {
        while (mod->available() && n < sizeof(buf) - 1)
        {
            buf[n++] = (char)mod->read();
            buf[n] = 0;
            if (strstr(buf, what))
                return true;
        }
        delay(2);
    }
    return false;
}

static uint8_t ebytePowerCode(bool e22)
{
    int p = settings.loraPowerDbm;
    if (e22)
        return p >= 22 ? 0 : p >= 17 ? 1 : p >= 13 ? 2 : 3;
    return p >= 20 ? 0 : p >= 17 ? 1 : p >= 14 ? 2 : 3;
}

static bool uartModuleBegin()
{
    if (settings.pinLoraM0 >= 0)
        pinMode(settings.pinLoraM0, OUTPUT);
    if (settings.pinLoraM1 >= 0)
        pinMode(settings.pinLoraM1, OUTPUT);
    bool ebyte = settings.loraType == DIY_LORA_EBYTE_E22 || settings.loraType == DIY_LORA_EBYTE_E32;
    if (ebyte && settings.loraConfigure && settings.pinLoraM0 >= 0 && settings.pinLoraM1 >= 0)
    {
        // Configuration mode: E22 M1=1 M0=0, E32 M1=1 M0=1, UART 9600 8N1
        mod = uartOpen(UART_USER_LORA, 9600, settings.pinLoraTx, settings.pinLoraRx, 1024);
        if (!mod)
            return false;
        uint8_t f[16];
        size_t n;
        if (settings.loraType == DIY_LORA_EBYTE_E22)
        {
            modePins(false, true);
            n = diyrtk::e22ConfigFrame(f, settings.loraAddress, 0, settings.loraUartBaud, settings.loraAirRate, 0,
                                       ebytePowerCode(true), settings.loraChannel, false, false);
        }
        else
        {
            modePins(true, true);
            n = diyrtk::e32ConfigFrame(f, settings.loraAddress, settings.loraUartBaud, settings.loraAirRate,
                                       settings.loraChannel, false, true, ebytePowerCode(false));
        }
        mod->write(f, n);
        bool ok = readUntil("\xC1", 500) || settings.loraType == DIY_LORA_EBYTE_E32; // E32 echoes C0..
        statusMessage("LoRa module configuration %s", ok ? "written" : "sent, no reply");
        uartSetBaud(UART_USER_LORA, settings.loraUartBaud);
    }
    else if (!mod)
        mod = uartOpen(UART_USER_LORA, settings.loraUartBaud, settings.pinLoraTx, settings.pinLoraRx, 2048);
    if (!mod)
    {
        snprintf(status.loraText, sizeof(status.loraText), "no UART left");
        return false;
    }
    if (ebyte)
        modePins(false, false); // normal (transparent) mode
    if (settings.loraType == DIY_LORA_REYAX_RYLR && settings.loraConfigure)
    {
        char cmd[64];
        int bw = settings.loraBwKHz >= 500 ? 9 : settings.loraBwKHz >= 250 ? 8 : 7;
        const char *cmds[5];
        char c1[40], c2[40], c3[40], c4[40], c5[40];
        snprintf(c1, sizeof(c1), "AT+ADDRESS=%u", settings.loraAddress);
        snprintf(c2, sizeof(c2), "AT+NETWORKID=%u", settings.loraNetworkId);
        snprintf(c3, sizeof(c3), "AT+BAND=%lu", (unsigned long)(settings.loraFreqMHz * 1000000.0f + 0.5f));
        snprintf(c4, sizeof(c4), "AT+PARAMETER=%u,%d,%u,12", settings.loraSf, bw, settings.loraCr - 4);
        snprintf(c5, sizeof(c5), "AT+CRFOP=%d", settings.loraPowerDbm < 0 ? 0 : settings.loraPowerDbm);
        cmds[0] = c1, cmds[1] = c2, cmds[2] = c3, cmds[3] = c4, cmds[4] = c5;
        int ok = 0;
        for (const char *c : cmds)
        {
            snprintf(cmd, sizeof(cmd), "%s\r\n", c);
            mod->print(cmd);
            ok += readUntil("+OK", 500);
        }
        statusMessage("RYLR: %d/5 settings accepted", ok);
    }
    return true;
}

static void uartModuleUpdate()
{
    if (!mod)
        return;
    if (settings.loraType == DIY_LORA_REYAX_RYLR)
    {
        while (mod->available())
        {
            char c = (char)mod->read();
            if (c == '\n')
            {
                line[lineLen] = 0;
                lineLen = 0;
                int addr, len, rssi, snr;
                const char *data;
                if (diyrtk::rylrParseRcv(line, addr, data, len, rssi, snr))
                {
                    uint8_t raw[200];
                    int n = diyrtk::base64Decode(data, len, raw, sizeof(raw));
                    if (n > 0)
                    {
                        gnssWrite(raw, n, "LoRa");
                        status.loraPacketsRx++;
                        status.loraLastRxMs = millis();
                        status.loraRssi = rssi;
                    }
                }
                else if (strstr(line, "+OK") || strstr(line, "+ERR"))
                {
                    if (rylrBusy && strstr(line, "+OK"))
                        status.loraPacketsTx++;
                    rylrBusy = false;
                }
            }
            else if (c != '\r' && lineLen < sizeof(line) - 1)
                line[lineLen++] = c;
        }
        if (rylrBusy && millis() - rylrSentMs > 2000)
            rylrBusy = false;
        if (isBase() && !rylrBusy && qTail != qHead)
        {
            LoraPacket &p = queue[qTail];
            qTail = (qTail + 1) % kQueue;
            char cmd[300];
            size_t n = diyrtk::rylrSendCommand(cmd, sizeof(cmd), 0, p.data, p.len);
            if (n)
            {
                mod->write((const uint8_t *)cmd, n);
                rylrBusy = true;
                rylrSentMs = millis();
            }
        }
        return;
    }
    // EBYTE transparent mode: rover forwards everything it receives
    if (!isBase())
    {
        uint8_t buf[128];
        int n = 0;
        while (n < (int)sizeof(buf) && mod->available())
            buf[n++] = (uint8_t)mod->read();
        if (n)
        {
            gnssWrite(buf, n, "LoRa");
            status.loraPacketsRx++;
            status.loraLastRxMs = millis();
        }
    }
}

//----------------------------------------
// Public
//----------------------------------------
void loraBegin()
{
    snprintf(status.loraText, sizeof(status.loraText), "off");
    if (settings.loraType == DIY_LORA_NONE)
        return;
    bool ok;
    if (settings.loraType == DIY_LORA_SX1262 || settings.loraType == DIY_LORA_SX1276)
        ok = radioBegin();
    else
    {
        packetizer.setMaxPacket(settings.loraType == DIY_LORA_REYAX_RYLR ? 180 : 240);
        ok = uartModuleBegin();
    }
    status.loraOnline = ok;
    dutyLastMs = millis();
    if (ok)
    {
        snprintf(status.loraText, sizeof(status.loraText), "%s %s %.1f MHz", diyLoraTypeNames[settings.loraType],
                 isBase() ? "TX" : "RX", settings.loraFreqMHz);
        statusMessage("LoRa: %s", status.loraText);
    }
}

void loraSendRtcm(const uint8_t *frame, size_t len)
{
    if (!status.loraOnline || !isBase())
        return;
    lastFrameMs = millis();
    if (settings.loraType == DIY_LORA_EBYTE_E22 || settings.loraType == DIY_LORA_EBYTE_E32)
    {
        if (mod && mod->availableForWrite() >= (int)len)
        {
            mod->write(frame, len);
            status.loraPacketsTx++;
        }
        return;
    }
    packetizer.add(frame, len, [](const uint8_t *p, size_t n) { enqueue(p, n); });
}

void loraEpochFlush()
{
    packetizer.flush([](const uint8_t *p, size_t n) { enqueue(p, n); });
}

void loraUpdate()
{
    if (!status.loraOnline)
        return;
    // RTCM frames of one epoch arrive back to back; a 30 ms gap ends the epoch
    if (packetizer.pending() && millis() - lastFrameMs > 30)
        loraEpochFlush();
    if (radio)
        radioUpdate();
    else
        uartModuleUpdate();
    if (!isBase())
    {
        bool fresh = status.loraLastRxMs && millis() - status.loraLastRxMs < 5000;
        snprintf(status.loraText, sizeof(status.loraText), "%s RX %s", diyLoraTypeNames[settings.loraType],
                 fresh ? "receiving" : "waiting");
    }
}

#else
void loraBegin()
{
    snprintf(status.loraText, sizeof(status.loraText), "not compiled");
}
void loraUpdate() {}
void loraSendRtcm(const uint8_t *, size_t) {}
void loraEpochFlush() {}
#endif
