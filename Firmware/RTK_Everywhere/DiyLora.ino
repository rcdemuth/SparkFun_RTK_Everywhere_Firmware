/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
DiyLora.ino  (DIY builder fork)

  RTCM over a LoRa link between two DIY units: the base sends its receiver's RTCM, the rover writes
  what it hears into its receiver. This is separate from the SparkFun STM32WL radio in the Torch and
  Facet FP (LoRa.ino), and uses the same correction source (CORR_RADIO_LORA) and priority list.
    SX1262 / SX1276 (SPI, DiyRadio.cpp, RadioLib 7.8.1): whole RTCM frames packed into <= 255-byte packets
    EBYTE E22 / E32 (UART transparent mode): raw RTCM bytes, the module makes packets. The module may
                    instead be wired to the receiver's radio UART (diyLoraUartOnGnss); the ESP32 then only
                    sets M0/M1 and writes the module configuration.
    REYAX RYLR998 / RYLR896 (UART AT commands): base64 in AT+SEND (<= 180 raw bytes per packet)
  Same packet format and parameters as RTK Lite (LiteLora.cpp), so a Lite unit and a full unit can
  share a link. Defaults: 915 MHz, SF7, 250 kHz, CR 4/5, 10 dBm, off until diyLoraEnable is set.
  Check the rules for your band and country before transmitting (docs/hardware/LORA_RADIOS.md).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifdef COMPILE_DIY_LORA

struct DiyLoraPacket
{
    uint8_t len;
    uint8_t data[255];
};
static const int diyLoraQueueSize = 8;
static DiyLoraPacket *diyLoraQueue = nullptr; // 2 KB, allocated only when the link is used
static int diyLoraHead = 0, diyLoraTail = 0;
static diyrtk::RtcmPacketizer diyLoraPacker(255);
static bool diyLoraOnline = false;
static bool diyLoraSpiRadio = false;
static bool diyLoraBusy = false; // SPI radio transmitting / RYLR waiting for +OK
static uint32_t diyLoraBusyMs = 0;
static uint32_t diyLoraLastFrameMs = 0;
static uint32_t diyLoraLastRxMs = 0;
static uint32_t diyLoraLastTxMs = 0;
static uint32_t diyLoraRx = 0, diyLoraTx = 0;
static int diyLoraRssi = 0;
static float diyLoraDutyBudgetMs = 0;
static uint32_t diyLoraDutyLastMs = 0;
static HardwareSerial *diyLoraSerial = nullptr;
static char diyLoraLine[300];
static size_t diyLoraLineLen = 0;

static void diyLoraEnqueue(const uint8_t *d, size_t n)
{
    int next = (diyLoraHead + 1) % diyLoraQueueSize;
    if (next == diyLoraTail)
        diyLoraTail = (diyLoraTail + 1) % diyLoraQueueSize; // full: drop the oldest, fresh corrections matter more
    diyLoraQueue[diyLoraHead].len = (uint8_t)n;
    memcpy(diyLoraQueue[diyLoraHead].data, d, n);
    diyLoraHead = next;
}

static bool diyLoraDutyAllows(uint32_t airMs)
{
    if (!settings.diyLoraDutyPct)
        return true;
    uint32_t now = millis();
    float rate = settings.diyLoraDutyPct / 100.0f;
    diyLoraDutyBudgetMs += (now - diyLoraDutyLastMs) * rate;
    diyLoraDutyLastMs = now;
    float cap = 3600000.0f * rate; // ERC/REC 70-03: duty cycle over one hour
    if (diyLoraDutyBudgetMs > cap)
        diyLoraDutyBudgetMs = cap;
    if (diyLoraDutyBudgetMs < airMs)
        return false;
    diyLoraDutyBudgetMs -= airMs;
    return true;
}

// Rover: received RTCM goes to the receiver when LoRa is the best correction source
static void diyLoraToGnss(const uint8_t *data, int n)
{
    diyLoraRx++;
    diyLoraLastRxMs = millis();
    if (correctionLastSeen(CORR_RADIO_LORA))
    {
        if (gnss)
            gnss->pushRawData((uint8_t *)data, n);
        rtcmLastPacketReceived = millis();
        if ((settings.debugCorrections || settings.debugLora) && !inMainMenu)
            systemPrintf("DIY LoRa: %d RTCM bytes to the receiver (RSSI %d)\r\n", n, diyLoraRssi);
    }
    else if (settings.debugCorrections && !inMainMenu)
        systemPrintf("DIY LoRa: %d RTCM bytes not used (a higher priority source is active)\r\n", n);
}

static bool diyLoraIsUart()
{
    return settings.diyLoraType == DIY_LORA_EBYTE_E22 || settings.diyLoraType == DIY_LORA_EBYTE_E32 ||
           settings.diyLoraType == DIY_LORA_REYAX_RYLR;
}

//----------------------------------------
// UART modules
//----------------------------------------
static void diyLoraModePins(bool m0, bool m1)
{
    if (settings.diyPinLoraM0 >= 0)
        digitalWrite(settings.diyPinLoraM0, m0);
    if (settings.diyPinLoraM1 >= 0)
        digitalWrite(settings.diyPinLoraM1, m1);
    delay(50); // no AUX pin is read: wait longer than the module's 1 ms mode switch
}

static bool diyLoraReadUntil(const char *what, uint32_t ms)
{
    char buf[64];
    size_t n = 0;
    uint32_t t = millis();
    while (millis() - t < ms)
    {
        while (diyLoraSerial->available() && n < sizeof(buf) - 1)
        {
            buf[n++] = (char)diyLoraSerial->read();
            buf[n] = 0;
            if (strstr(buf, what))
                return true;
        }
        delay(2);
    }
    return false;
}

static uint8_t diyLoraEbytePower(bool e22)
{
    int p = settings.diyLoraPowerDbm;
    if (e22)
        return p >= 22 ? 0 : p >= 17 ? 1 : p >= 13 ? 2 : 3;
    return p >= 20 ? 0 : p >= 17 ? 1 : p >= 14 ? 2 : 3;
}

static bool diyLoraUartBegin()
{
    bool ebyte = settings.diyLoraType != DIY_LORA_REYAX_RYLR;
    if (settings.diyPinLoraM0 >= 0)
        pinMode(settings.diyPinLoraM0, OUTPUT);
    if (settings.diyPinLoraM1 >= 0)
        pinMode(settings.diyPinLoraM1, OUTPUT);
    bool espUart = !(ebyte && settings.diyLoraUartOnGnss);
    if (settings.diyPinLoraRx < 0 || settings.diyPinLoraTx < 0)
    {
        if (espUart)
        {
            systemPrintln("DIY LoRa: set the module TX / RX pins");
            return false;
        }
        // Wired to the receiver only: no configuration possible, just normal mode
        diyLoraModePins(false, false);
        return true;
    }
    if (diyLoraSerial == nullptr)
        diyLoraSerial = new HardwareSerial(2); // UART1 is the GNSS; a UART IMU cannot be used at the same time
    diyLoraSerial->setRxBufferSize(2048);
    if (ebyte && settings.diyLoraConfigure && settings.diyPinLoraM0 >= 0 && settings.diyPinLoraM1 >= 0)
    {
        // Configuration mode at 9600 8N1: E22 M1=1 M0=0, E32 M1=1 M0=1
        diyLoraSerial->begin(9600, SERIAL_8N1, settings.diyPinLoraRx, settings.diyPinLoraTx);
        uint8_t f[16];
        size_t n;
        if (settings.diyLoraType == DIY_LORA_EBYTE_E22)
        {
            diyLoraModePins(false, true);
            n = diyrtk::e22ConfigFrame(f, settings.diyLoraAddress, 0, settings.diyLoraUartBaud, settings.diyLoraAirRate, 0,
                                       diyLoraEbytePower(true), settings.diyLoraChannel, false, false);
        }
        else
        {
            diyLoraModePins(true, true);
            n = diyrtk::e32ConfigFrame(f, settings.diyLoraAddress, settings.diyLoraUartBaud, settings.diyLoraAirRate,
                                       settings.diyLoraChannel, false, true, diyLoraEbytePower(false));
        }
        diyLoraSerial->write(f, n);
        bool ok = diyLoraReadUntil("\xC1", 500) || settings.diyLoraType == DIY_LORA_EBYTE_E32;
        systemPrintf("DIY LoRa: module configuration %s\r\n", ok ? "written" : "sent, no reply");
        diyLoraSerial->flush();
        diyLoraSerial->updateBaudRate(settings.diyLoraUartBaud);
    }
    else
        diyLoraSerial->begin(settings.diyLoraUartBaud, SERIAL_8N1, settings.diyPinLoraRx, settings.diyPinLoraTx);
    if (ebyte)
    {
        diyLoraModePins(false, false); // normal (transparent) mode
        if (!espUart)
        {
            diyLoraSerial->end(); // the receiver's radio UART carries the data
            diyLoraSerial = nullptr;
        }
        return true;
    }
    if (settings.diyLoraConfigure)
    {
        int bw = settings.diyLoraBwKhz >= 500 ? 9 : settings.diyLoraBwKhz >= 250 ? 8 : 7;
        char cmd[5][48];
        snprintf(cmd[0], 48, "AT+ADDRESS=%u\r\n", settings.diyLoraAddress);
        snprintf(cmd[1], 48, "AT+NETWORKID=%u\r\n", settings.diyLoraNetworkId);
        snprintf(cmd[2], 48, "AT+BAND=%lu\r\n", (unsigned long)(settings.diyLoraFreqMhz * 1000000.0f + 0.5f));
        snprintf(cmd[3], 48, "AT+PARAMETER=%u,%d,%u,12\r\n", settings.diyLoraSf, bw, settings.diyLoraCr - 4);
        snprintf(cmd[4], 48, "AT+CRFOP=%d\r\n", settings.diyLoraPowerDbm < 0 ? 0 : settings.diyLoraPowerDbm);
        int ok = 0;
        for (int i = 0; i < 5; i++)
        {
            diyLoraSerial->print(cmd[i]);
            ok += diyLoraReadUntil("+OK", 500);
        }
        systemPrintf("DIY LoRa: RYLR accepted %d of 5 settings\r\n", ok);
    }
    return true;
}

static void diyLoraUartUpdate(bool base)
{
    if (!diyLoraSerial)
        return;
    if (settings.diyLoraType == DIY_LORA_REYAX_RYLR)
    {
        while (diyLoraSerial->available())
        {
            char c = (char)diyLoraSerial->read();
            if (c == '\n')
            {
                diyLoraLine[diyLoraLineLen] = 0;
                diyLoraLineLen = 0;
                int addr, len, rssi, snr;
                const char *data;
                if (diyrtk::rylrParseRcv(diyLoraLine, addr, data, len, rssi, snr))
                {
                    uint8_t raw[200];
                    int n = diyrtk::base64Decode(data, len, raw, sizeof(raw));
                    diyLoraRssi = rssi;
                    if (n > 0 && !base)
                        diyLoraToGnss(raw, n);
                }
                else if (strstr(diyLoraLine, "+OK") || strstr(diyLoraLine, "+ERR"))
                {
                    if (diyLoraBusy && strstr(diyLoraLine, "+OK"))
                    {
                        diyLoraTx++;
                        diyLoraLastTxMs = millis();
                    }
                    diyLoraBusy = false;
                }
            }
            else if (c != '\r' && diyLoraLineLen < sizeof(diyLoraLine) - 1)
                diyLoraLine[diyLoraLineLen++] = c;
        }
        if (diyLoraBusy && millis() - diyLoraBusyMs > 2000)
            diyLoraBusy = false;
        if (base && !diyLoraBusy && diyLoraTail != diyLoraHead)
        {
            DiyLoraPacket &p = diyLoraQueue[diyLoraTail];
            diyLoraTail = (diyLoraTail + 1) % diyLoraQueueSize;
            char cmd[300];
            size_t n = diyrtk::rylrSendCommand(cmd, sizeof(cmd), 0, p.data, p.len);
            if (n)
            {
                diyLoraSerial->write((const uint8_t *)cmd, n);
                diyLoraBusy = true;
                diyLoraBusyMs = millis();
            }
        }
        return;
    }
    // EBYTE transparent mode: the rover forwards everything it receives
    if (!base)
    {
        uint8_t buf[128];
        int n = 0;
        while (n < (int)sizeof(buf) && diyLoraSerial->available())
            buf[n++] = (uint8_t)diyLoraSerial->read();
        if (n)
            diyLoraToGnss(buf, n);
    }
}

//----------------------------------------
// SPI radios
//----------------------------------------
static bool diyLoraRadioReceiving = false;

static void diyLoraRadioUpdate(bool base)
{
    if (diyRadioIrqPending())
    {
        if (diyLoraBusy)
        {
            diyRadioFinishTransmit();
            diyLoraBusy = false;
            diyLoraTx++;
            diyLoraLastTxMs = millis();
            diyLoraRadioReceiving = false;
        }
        else if (!base)
        {
            uint8_t buf[256];
            int n = diyRadioRead(buf, sizeof(buf), &diyLoraRssi);
            if (n > 0)
                diyLoraToGnss(buf, n);
            diyRadioStartReceive();
        }
    }
    if (!base && !diyLoraBusy && !diyLoraRadioReceiving)
    {
        diyRadioStartReceive(); // after a base -> rover switch
        diyLoraRadioReceiving = true;
    }
    if (base && !diyLoraBusy && diyLoraTail != diyLoraHead)
    {
        DiyLoraPacket &p = diyLoraQueue[diyLoraTail];
        diyLoraTail = (diyLoraTail + 1) % diyLoraQueueSize;
        if (!diyLoraDutyAllows(diyRadioTimeOnAirMs(p.len)))
            return; // over the duty-cycle budget: this packet is dropped
        if (diyRadioStartTransmit(p.data, p.len))
        {
            diyLoraBusy = true;
            diyLoraBusyMs = millis();
        }
    }
    if (diyLoraBusy && millis() - diyLoraBusyMs > 3000)
        diyLoraBusy = false; // lost TX-done interrupt
}

//----------------------------------------
// Public
//----------------------------------------
void diyLoraBegin()
{
    if (productVariant != RTK_DIY || settings.diyLoraType == DIY_LORA_NONE || !settings.diyLoraEnable)
        return;
    diyLoraQueue = (DiyLoraPacket *)rtkMalloc(sizeof(DiyLoraPacket) * diyLoraQueueSize, "diyLoraQueue");
    if (!diyLoraQueue)
        return;
    diyLoraDutyLastMs = millis();
    if (diyLoraIsUart())
    {
        diyLoraPacker.setMaxPacket(settings.diyLoraType == DIY_LORA_REYAX_RYLR ? 180 : 240);
        diyLoraOnline = diyLoraUartBegin();
    }
    else
    {
        DiyRadioConfig c = {};
        c.type = settings.diyLoraType;
        c.cs = settings.diyPinLoraCs;
        c.irq = settings.diyPinLoraDio1;
        c.rst = settings.diyPinLoraRst;
        c.busy = settings.diyPinLoraBusy;
        c.freqMhz = settings.diyLoraFreqMhz;
        c.bwKhz = settings.diyLoraBwKhz;
        c.sf = settings.diyLoraSf;
        c.cr = settings.diyLoraCr;
        c.syncWord = settings.diyLoraSyncWord;
        c.powerDbm = settings.diyLoraPowerDbm;
        c.tcxoV = settings.diyLoraTcxoV;
        c.spi = diySpiFor(settings.diyPinLoraSck, settings.diyPinLoraMiso, settings.diyPinLoraMosi);
        if (!c.spi)
        {
            systemPrintln("DIY LoRa: no SPI pins or no free SPI bus");
            return;
        }
        int st = diyRadioBegin(c);
        if (st != 0)
        {
            systemPrintf("DIY LoRa: radio error %d (check pins, TCXO voltage and frequency)\r\n", st);
            return;
        }
        diyLoraSpiRadio = true;
        diyLoraOnline = true;
    }
    if (diyLoraOnline)
        systemPrintf("DIY LoRa: %s at %0.3f MHz\r\n", diyLoraTypeNames[settings.diyLoraType], settings.diyLoraFreqMhz);
}

// Base: every RTCM frame from the receiver (Base.ino sendRTCMToConsumers)
void diyLoraProcessRTCM(uint8_t *data, uint16_t len)
{
    if (!diyLoraOnline || !inBaseMode())
        return;
    diyLoraLastFrameMs = millis();
    if (settings.diyLoraType == DIY_LORA_EBYTE_E22 || settings.diyLoraType == DIY_LORA_EBYTE_E32)
    {
        if (diyLoraSerial && diyLoraSerial->availableForWrite() >= (int)len)
        {
            diyLoraSerial->write(data, len);
            diyLoraTx++;
            diyLoraLastTxMs = millis();
        }
        return; // wired to the receiver: the receiver's radio UART already sends RTCM
    }
    diyLoraPacker.add(data, len, [](const uint8_t *p, size_t n) { diyLoraEnqueue(p, n); });
}

void diyLoraUpdate()
{
    if (!diyLoraOnline)
        return;
    bool base = inBaseMode();
    // The RTCM frames of one epoch arrive back to back; a 30 ms gap ends the epoch
    if (base && diyLoraPacker.pending() && millis() - diyLoraLastFrameMs > 30)
        diyLoraPacker.flush([](const uint8_t *p, size_t n) { diyLoraEnqueue(p, n); });
    if (diyLoraSpiRadio)
        diyLoraRadioUpdate(base);
    else
        diyLoraUartUpdate(base);
}

bool diyLoraTransmitting()
{
    return diyLoraOnline && inBaseMode() && diyLoraLastTxMs && (millis() - diyLoraLastTxMs) < 5000;
}

// Status letter for the screen: T transmitting, R receiving, ? waiting, 0 = no LoRa link
char diyLoraStatusChar()
{
    if (!diyLoraOnline)
        return 0;
    if (inBaseMode())
        return diyLoraTransmitting() ? 'T' : '?';
    return (diyLoraLastRxMs && (millis() - diyLoraLastRxMs) < 5000) ? 'R' : '?';
}

#else // COMPILE_DIY_LORA
void diyLoraBegin() {}
void diyLoraProcessRTCM(uint8_t *, uint16_t) {}
void diyLoraUpdate() {}
bool diyLoraTransmitting()
{
    return false;
}
char diyLoraStatusChar()
{
    return 0;
}
#endif // COMPILE_DIY_LORA
