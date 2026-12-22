/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteGnss.cpp - receiver UART, baud detection, setup scripts, and the receiver -> phone path.

  Receiver bytes go through diyrtk::GnssStreamDemux:
    NMEA / ASCII logs -> NmeaTap (fix, accuracy, heading, SLANTAPA) -> tilt EKF -> NmeaTipSplice
                         (pole tip into GGA/GNS/RMC/GLL) -> USB / BLE / SPP / BT module
    RTCM 3 frames     -> ports, and in base mode the LoRa link
    anything else     -> ports unchanged
  Phone, NTRIP and LoRa data go the other way through gnssWrite().
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"
#include <ImuI2c.h>
#include <NmeaTipSplice.h>
#if defined(LITE_MCU_RP2040)
#include <SerialPIO.h>
#endif

Stream *gnssSerial = nullptr;
diytilt::NmeaTap gnssTap;
static diyrtk::GnssStreamDemux demux;
static diytilt::NmeaTipSplice splice;
static char latestGga[128];
static uint32_t latestGgaMs = 0;
static uint32_t lastValidMs = 0;

//----------------------------------------
// UART allocation
//----------------------------------------
#if defined(LITE_MCU_ESP32)
static HardwareSerial &gnssUart = Serial1;
#if SOC_UART_NUM > 2
static HardwareSerial &spareUart = Serial2; // classic ESP32: UART0 is the USB console
#else
static HardwareSerial &spareUart = Serial0; // C3 / C6: console on USB CDC, UART0 is free
#endif
#elif defined(LITE_MCU_RP2040)
static SerialUART &gnssUart = Serial1;
#elif defined(LITE_MCU_NRF52)
static Uart &gnssUart = Serial1;
static Uart &spareUart = Serial2;
#endif

static int spareOwner = -1;
static const char *const uartUserNames[] = {"IMU", "LoRa module", "Bluetooth module"};

const char *uartOwnerName()
{
    return spareOwner < 0 ? "free" : uartUserNames[spareOwner];
}

#if defined(LITE_MCU_RP2040)
static Stream *pioUarts[3] = {nullptr, nullptr, nullptr};
static uint32_t pioBaud[3];
#endif

Stream *uartOpen(LiteUartUser user, uint32_t baud, int8_t tx, int8_t rx, size_t rxBuffer)
{
    if (rx < 0 && tx < 0)
        return nullptr;
#if defined(LITE_MCU_RP2040)
    // IMU: hardware UART1 when the pins allow it, otherwise (and for the other users) a PIO UART
    if (user == UART_USER_IMU && spareOwner < 0)
    {
        bool ok = (tx < 0 || Serial2.setTX(tx)) && (rx < 0 || Serial2.setRX(rx));
        if (ok)
        {
            Serial2.setFIFOSize(rxBuffer);
            Serial2.begin(baud);
            spareOwner = user;
            return &Serial2;
        }
    }
    SerialPIO *p = new SerialPIO(tx < 0 ? NOPIN : tx, rx < 0 ? NOPIN : rx, rxBuffer);
    p->begin(baud);
    pioUarts[user] = p;
    pioBaud[user] = baud;
    return p;
#else
    if (spareOwner >= 0 && spareOwner != user)
    {
        logPrintf("No free UART for the %s: the %s has it\r\n", uartUserNames[user], uartUserNames[spareOwner]);
        return nullptr;
    }
    spareOwner = user;
#if defined(LITE_MCU_ESP32)
    spareUart.setRxBufferSize(rxBuffer);
    spareUart.begin(baud, SERIAL_8N1, rx, tx);
#else
    spareUart.setPins(rx < 0 ? 0xFF : rx, tx < 0 ? 0xFF : tx);
    spareUart.begin(baud);
#endif
    return &spareUart;
#endif
}

void uartSetBaud(LiteUartUser user, uint32_t baud)
{
#if defined(LITE_MCU_ESP32)
    if (spareOwner == user)
        spareUart.updateBaudRate(baud);
#elif defined(LITE_MCU_RP2040)
    if (spareOwner == user)
    {
        Serial2.end();
        Serial2.begin(baud);
    }
    else if (pioUarts[user])
    {
        ((SerialPIO *)pioUarts[user])->end();
        ((SerialPIO *)pioUarts[user])->begin(baud);
    }
#else
    if (spareOwner == user)
    {
        spareUart.end();
        spareUart.begin(baud);
    }
#endif
}

static void gnssOpen(uint32_t baud)
{
    status.gnssBaud = baud;
#if defined(LITE_MCU_ESP32)
    static bool started = false;
    if (!started)
    {
        gnssUart.setRxBufferSize(4096);
        gnssUart.begin(baud, SERIAL_8N1, settings.pinGnssRx, settings.pinGnssTx);
        started = true;
    }
    else
        gnssUart.updateBaudRate(baud);
#elif defined(LITE_MCU_RP2040)
    gnssUart.end();
    if (settings.pinGnssTx >= 0)
        gnssUart.setTX(settings.pinGnssTx);
    if (settings.pinGnssRx >= 0)
        gnssUart.setRX(settings.pinGnssRx);
    gnssUart.setFIFOSize(4096);
    gnssUart.begin(baud);
#else
    gnssUart.end();
    gnssUart.setPins(settings.pinGnssRx, settings.pinGnssTx);
    gnssUart.begin(baud);
#endif
    gnssSerial = &gnssUart;
}

//----------------------------------------
// Receiver -> ports
//----------------------------------------
class GnssOut : public diyrtk::GnssStreamSink
{
  public:
    bool forward = true;
    void onPass(const uint8_t *d, size_t n) override
    {
        if (forward)
            linksWrite(d, n);
    }
    void onLine(char *line, size_t len) override
    {
        lastValidMs = millis();
        int changed = gnssTap.feed(line, (int)len);
        if (changed & 1)
        {
            size_t l = len < sizeof(latestGga) - 1 ? len : sizeof(latestGga) - 1;
            memcpy(latestGga, line, l);
            latestGga[l] = 0;
            latestGgaMs = millis();
        }
#if defined(LITE_HAS_TILT)
        if (changed)
            tiltGnssEvent(changed);
        if (forward && (line[0] == '$'))
        {
            double lat = 0, lon = 0, h = 0;
            bool valid = tiltTip(lat, lon, h);
            if (valid || settings.outputTipAltitude)
            {
                diytilt::TipSpliceSettings cfg;
                cfg.outputTipAltitude = settings.outputTipAltitude;
                cfg.poleLengthM = tiltLeverM();
                char out[200];
                int n = splice.apply(line, (int)len, out, sizeof(out), valid, lat, lon, h, cfg);
                if (n > 0)
                {
                    linksWrite((const uint8_t *)out, n);
                    return;
                }
            }
        }
#endif
        if (forward)
            linksWrite((const uint8_t *)line, len);
    }
    void onRtcm(const uint8_t *frame, size_t len) override
    {
        lastValidMs = millis();
        if (forward)
            linksWrite(frame, len);
#if defined(LITE_HAS_LORA)
        if (settings.gnssMode == LITE_MODE_BASE)
            loraSendRtcm(frame, len);
#endif
    }
};
static GnssOut gnssOut;

//----------------------------------------
// Commands to the receiver
//----------------------------------------
class SerialCmdSink : public diyrtk::GnssCmdSink
{
  public:
    void ascii(const char *line) override
    {
        if (settings.debug)
            logPrintf("GNSS <- %s\r\n", line);
        gnssSerial->print(line);
        gnssSerial->print("\r\n");
        gnssSerial->flush();
        pause();
    }
    void binary(const uint8_t *d, size_t n) override
    {
        if (settings.debug)
            logPrintf("GNSS <- %u binary bytes\r\n", (unsigned)n);
        gnssSerial->write(d, n);
        gnssSerial->flush();
        pause();
    }
    void pause()
    {
        uint32_t t = millis();
        while (millis() - t < 80)
            liteYield();
    }
};

void gnssSendLine(const char *line)
{
    if (!gnssSerial || !*line)
        return;
    SerialCmdSink sink;
    if (line[0] == '$' && !strchr(line, '*'))
    {
        char out[200];
        diyrtk::nmeaWithChecksum(line + 1, out, sizeof(out));
        sink.ascii(out);
    }
    else
        sink.ascii(line);
}

static void sendCommandList(const char *list)
{
    char buf[sizeof(settings.gnssRoverCmds)];
    strncpy(buf, list, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = 0;
    for (char *tok = strtok(buf, ";"); tok; tok = strtok(nullptr, ";"))
    {
        while (*tok == ' ')
            tok++;
        gnssSendLine(tok);
    }
}

static uint32_t setupSignature()
{
    return (uint32_t)settings.gnssType | ((uint32_t)settings.gnssUart << 8) |
           ((uint32_t)(settings.gnssRateHz * 10) << 12) | ((uint32_t)settings.gnssMode << 24) | 0x80000000u;
}

int gnssRunSetup(bool force)
{
    if (!gnssSerial)
        return 0;
    if (!force && (!settings.gnssConfigure || settings.gnssConfiguredSig == setupSignature()))
        return 0;
    SerialCmdSink sink;
    int n = 0;
    if (settings.gnssType != DIY_GNSS_AUTO)
        n = diyrtk::gnssSetupScript(settings.gnssType, settings.gnssUart, settings.gnssRateHz, sink);
    if (settings.gnssMode == LITE_MODE_BASE)
        sendCommandList(settings.gnssBaseCmds);
    else
        sendCommandList(settings.gnssRoverCmds);
    settings.gnssConfiguredSig = setupSignature();
    settingsSave();
    statusMessage("Receiver setup: %d commands", n);
    return n;
}

void gnssWrite(const uint8_t *d, size_t n, const char *source)
{
    if (!gnssSerial || !n)
        return;
    gnssSerial->write(d, n);
    status.gnssBytesOut += n;
    status.rtcmToGnss += n;
    status.lastRtcmToGnssMs = millis();
    status.correctionSource = source;
}

void gnssReset()
{
    if (settings.pinGnssReset < 0)
        return;
    digitalWrite(settings.pinGnssReset, LOW);
    delay(200);
    digitalWrite(settings.pinGnssReset, HIGH);
}

const char *gnssFixText(uint8_t quality)
{
    switch (quality)
    {
    case 0:
        return "No fix";
    case 1:
        return "3D fix";
    case 2:
        return "DGNSS";
    case 4:
        return "RTK fix";
    case 5:
        return "RTK float";
    case 6:
        return "Dead reck.";
    default:
        return "Fix";
    }
}

bool gnssLatestGga(char *out, size_t size)
{
    if (!latestGgaMs || millis() - latestGgaMs > 5000 || !gnssTap.s.ggaValid)
        return false;
    strncpy(out, latestGga, size - 1);
    out[size - 1] = 0;
    return true;
}

//----------------------------------------
// Baud detection state machine
//----------------------------------------
enum GnssState
{
    GNSS_PROBE,
    GNSS_RUN
};
static GnssState state = GNSS_PROBE;
static uint32_t candidates[8];
static int candidateCount = 0, candidateIndex = 0;
static uint32_t probeStartMs = 0;
static uint32_t linesAtProbe = 0, rtcmAtProbe = 0;

static void addCandidate(uint32_t b)
{
    if (!b)
        return;
    for (int i = 0; i < candidateCount; i++)
        if (candidates[i] == b)
            return;
    if (candidateCount < 8)
        candidates[candidateCount++] = b;
}

static uint32_t desiredBaud()
{
    if (settings.gnssBaud)
        return settings.gnssBaud;
    return settings.gnssType == DIY_GNSS_AUTO ? 115200 : diyrtk::gnssDefaultBaud(settings.gnssType);
}

static void startProbe(int index)
{
    candidateIndex = index % candidateCount;
    gnssOpen(candidates[candidateIndex]);
    probeStartMs = millis();
    linesAtProbe = demux.lines;
    rtcmAtProbe = demux.rtcmFrames;
    gnssOut.forward = (candidateIndex == 0);
    state = GNSS_PROBE;
}

void gnssBegin()
{
    if (settings.pinPowerEnable >= 0)
    {
        pinMode(settings.pinPowerEnable, OUTPUT);
        digitalWrite(settings.pinPowerEnable, HIGH);
    }
    if (settings.pinGnssWake >= 0)
    {
        pinMode(settings.pinGnssWake, OUTPUT);
        digitalWrite(settings.pinGnssWake, HIGH);
    }
    if (settings.pinGnssReset >= 0)
    {
        pinMode(settings.pinGnssReset, OUTPUT);
        digitalWrite(settings.pinGnssReset, HIGH); // active low
    }
    if (settings.pinGnssPps >= 0)
        pinMode(settings.pinGnssPps, INPUT);

    candidateCount = 0;
    addCandidate(desiredBaud());
    if (settings.gnssType != DIY_GNSS_AUTO)
        addCandidate(diyrtk::gnssDefaultBaud(settings.gnssType));
    for (uint32_t b : {115200UL, 460800UL, 38400UL, 9600UL, 230400UL, 921600UL})
        addCandidate(b);
    startProbe(0);
}

static void gnssUpdateBody();
void gnssUpdate()
{
    static bool busy = false; // the setup script pauses through liteYield()
    if (!gnssSerial || busy)
        return;
    busy = true;
    gnssUpdateBody();
    busy = false;
}

static void gnssUpdateBody()
{
    uint8_t buf[256];
    int guard = 0;
    while (gnssSerial->available() && guard++ < 16)
    {
        int n = 0;
        while (n < (int)sizeof(buf) && gnssSerial->available())
            buf[n++] = (uint8_t)gnssSerial->read();
        status.gnssBytesIn += n;
        demux.feed(buf, n, gnssOut);
    }
    status.gnssAlive = lastValidMs && (millis() - lastValidMs < 3000);

    if (state == GNSS_PROBE)
    {
        // One checksum-valid sentence or CRC-valid RTCM frame cannot happen at a wrong baud
        bool found = (demux.lines - linesAtProbe) >= 1 || (demux.rtcmFrames - rtcmAtProbe) >= 1;
        if (found)
        {
            uint32_t want = desiredBaud();
            if (status.gnssBaud != want && settings.gnssBaud)
            {
                // Receiver answered at another baud: move it to the configured one if the family has a command
                SerialCmdSink sink;
                if (diyrtk::gnssBaudScript(settings.gnssType, settings.gnssUart, want, sink))
                {
                    statusMessage("Receiver %lu -> %lu baud", (unsigned long)status.gnssBaud, (unsigned long)want);
                    startProbe(0);
                    return;
                }
            }
            statusMessage("Receiver found at %lu baud", (unsigned long)status.gnssBaud);
            if (settings.gnssType == DIY_GNSS_AUTO && settings.gnssBaud != status.gnssBaud)
            {
                settings.gnssBaud = status.gnssBaud; // remember for the next start
                settingsSave();
            }
            state = GNSS_RUN;
            gnssOut.forward = true;
            gnssRunSetup(false);
        }
        else if (millis() - probeStartMs > 2200) // > 2 s: catches a receiver that sends one sentence per second
            startProbe(candidateIndex + 1);
        return;
    }

    // Lost the receiver for 10 s (power cycle, factory reset to another baud): look again
    if (millis() - lastValidMs > 10000)
    {
        statusMessage("Receiver silent, searching");
        startProbe(0);
    }
}
