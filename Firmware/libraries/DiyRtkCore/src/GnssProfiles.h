/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  GnssProfiles.h - receiver setup scripts shared by RTK Everywhere DIY (GNSS_Generic) and RTK Lite.

  Each script puts the receiver in rover mode, turns on GGA, RMC, GSA and GST (where the receiver has
  them) on the UART wired to the MCU at the requested rate, and saves. The commands and their sources
  are in docs/hardware/GNSS_PROTOCOLS.md and docs/hardware/GNSS_PROTOCOLS_2.md. Commands marked
  UNVERIFIED there are not sent; those receivers are used with their default NMEA output.
  Pure C++, no Arduino dependency: output goes to a GnssCmdSink.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include "DiyTypes.h"

namespace diyrtk
{

class GnssCmdSink
{
  public:
    virtual void ascii(const char *line) = 0;                  // Sink appends \r\n
    virtual void binary(const uint8_t *data, size_t length) = 0;
    virtual ~GnssCmdSink() {}
};

// $<body>*hh
static inline void nmeaWithChecksum(const char *body, char *out, size_t outSize)
{
    uint8_t cs = 0;
    for (const char *p = body; *p; p++)
        cs ^= (uint8_t)*p;
    snprintf(out, outSize, "$%s*%02X", body, cs);
}

// u-blox / Allystar style frame: sync1 sync2 class id lenLE payload ckA ckB (Fletcher-8 over class..payload)
static inline size_t fletcherFrame(uint8_t sync1, uint8_t sync2, uint8_t cls, uint8_t id, const uint8_t *payload,
                                   uint16_t len, uint8_t *out)
{
    out[0] = sync1;
    out[1] = sync2;
    out[2] = cls;
    out[3] = id;
    out[4] = len & 0xFF;
    out[5] = len >> 8;
    memcpy(out + 6, payload, len);
    uint8_t a = 0, b = 0;
    for (int i = 2; i < 6 + len; i++)
    {
        a += out[i];
        b += a;
    }
    out[6 + len] = a;
    out[7 + len] = b;
    return 8 + len;
}

// SkyTraq frame: A0 A1 lenBE payload XOR 0D 0A
static inline size_t skytraqFrame(const uint8_t *payload, uint16_t len, uint8_t *out)
{
    out[0] = 0xA0;
    out[1] = 0xA1;
    out[2] = len >> 8;
    out[3] = len & 0xFF;
    memcpy(out + 4, payload, len);
    uint8_t cs = 0;
    for (int i = 0; i < len; i++)
        cs ^= payload[i];
    out[4 + len] = cs;
    out[5 + len] = 0x0D;
    out[6 + len] = 0x0A;
    return 7 + len;
}

static inline uint32_t gnssDefaultBaud(uint8_t type)
{
    switch (type)
    {
    case DIY_GNSS_LG290P:
    case DIY_GNSS_LG69T:
        return 460800;
    case DIY_GNSS_ZED_F9P:
    case DIY_GNSS_ZED_X20P:
        return 38400;
    default:
        return 115200; // Unicore, Bynav (WitMotion), ComNav, Allystar, SkyTraq, LC29H DA/BA, Teseo, NavSpark NMEA out
    }
}

// Commands that put the receiver in a known rover state. comPort = receiver UART wired to the MCU (1-3).
// Returns the number of commands emitted.
static inline int gnssSetupScript(uint8_t type, int comPort, float rateHz, GnssCmdSink &sink)
{
    char line[128], body[112];
    char period[12];
    if (rateHz <= 0)
        rateHz = 1;
    snprintf(period, sizeof(period), "%0.2f", 1.0f / rateHz);
    int n = 0;
    uint8_t frame[64];

    switch (type)
    {
    case DIY_GNSS_UM980: // Unicore N4 R1.1: <LOG> COMn <period>, MODE ROVER SURVEY, SAVECONFIG
        snprintf(line, sizeof(line), "UNLOG COM%d", comPort);
        sink.ascii(line), n++;
        for (const char *m : {"GPGGA", "GPRMC"})
        {
            snprintf(line, sizeof(line), "%s COM%d %s", m, comPort, period);
            sink.ascii(line), n++;
        }
        for (const char *m : {"GPGSA", "GPGST"})
        {
            snprintf(line, sizeof(line), "%s COM%d 1", m, comPort);
            sink.ascii(line), n++;
        }
        sink.ascii("MODE ROVER SURVEY"), n++;
        sink.ascii("SAVECONFIG"), n++;
        break;

    case DIY_GNSS_LG290P: // Quectel LG29xP/LGx80P protocol V1.2 §2.3.15, §2.3.25, §2.3.28, §2.3.7
        snprintf(body, sizeof(body), "PQTMCFGFIXRATE,W,%d", (int)(1000.0f / rateHz));
        nmeaWithChecksum(body, line, sizeof(line)), sink.ascii(line), n++;
        for (const char *m : {"GGA", "RMC", "GSA", "GST"})
        {
            snprintf(body, sizeof(body), "PQTMCFGMSGRATE,W,1,%d,%s,1", comPort, m);
            nmeaWithChecksum(body, line, sizeof(line)), sink.ascii(line), n++;
        }
        nmeaWithChecksum("PQTMCFGRCVRMODE,W,1", line, sizeof(line)), sink.ascii(line), n++;
        nmeaWithChecksum("PQTMSAVEPAR", line, sizeof(line)), sink.ascii(line), n++;
        break;

    case DIY_GNSS_ZED_F9P:
    case DIY_GNSS_ZED_X20P: { // UBX-CFG-VALSET, layers RAM+BBR+Flash (X20 HPG 2.10 interface description)
        // CFG-MSGOUT-NMEA_ID_*_UART1 keys; UART2 key = UART1 key + 1
        const uint32_t keys[] = {0x209100bb, 0x209100ac, 0x209100c0, 0x209100d4}; // GGA RMC GSA GST
        uint8_t p[4 + 4 * 5 + 6];
        size_t len = 0;
        p[len++] = 0x00; // version
        p[len++] = 0x07; // layers RAM | BBR | Flash
        p[len++] = 0x00;
        p[len++] = 0x00;
        for (uint32_t k : keys)
        {
            uint32_t key = k + (comPort == 2 ? 1 : 0);
            memcpy(p + len, &key, 4), len += 4;
            p[len++] = 1;
        }
        uint32_t rateKey = 0x30210001; // CFG-RATE-MEAS (U2, ms)
        uint16_t ms = (uint16_t)(1000.0f / rateHz);
        memcpy(p + len, &rateKey, 4), len += 4;
        memcpy(p + len, &ms, 2), len += 2;
        size_t fl = fletcherFrame(0xB5, 0x62, 0x06, 0x8A, p, (uint16_t)len, frame);
        sink.binary(frame, fl), n++;
        break;
    }

    case DIY_GNSS_BYNAV: // Bynav UG017 V2.1 §3.1.11, §3.1.14, §3.1.20
        snprintf(line, sizeof(line), "INTERFACEMODE COM%d AUTO AUTO", comPort);
        sink.ascii(line), n++;
        for (const char *m : {"GPGGA", "GPRMC"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME %s", comPort, m, period);
            sink.ascii(line), n++;
        }
        for (const char *m : {"GPGSA", "GPGST", "GPGSV"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME 1", comPort, m);
            sink.ascii(line), n++;
        }
        snprintf(line, sizeof(line), "LOG COM%d HEADINGA ONTIME 1", comPort); // Dual-antenna boards only
        sink.ascii(line), n++;
        sink.ascii("SAVECONFIG"), n++;
        break;

    case DIY_GNSS_COMNAV: // ComNav OEM Reference Manual Rev 1.8 §3.2.15, §3.2.35 (port form by analogy)
        for (const char *m : {"GPGGA", "GPRMC"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME %s", comPort, m, period);
            sink.ascii(line), n++;
        }
        for (const char *m : {"GPGSA", "GPGST", "GPGSV"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME 1", comPort, m);
            sink.ascii(line), n++;
        }
        snprintf(line, sizeof(line), "LOG COM%d HEADINGA ONCHANGED", comPort);
        sink.ascii(line), n++;
        sink.ascii("SAVECONFIG"), n++;
        break;

    case DIY_GNSS_ALLYSTAR: { // Allystar protocol V2.3 §5.4.2 CFG-MSG (GGA 00, GSA 02, RMC 05, GST 08), §5.4.4 CFG-CFG
        const uint8_t ids[] = {0x00, 0x02, 0x05, 0x08};
        for (uint8_t id : ids)
        {
            uint8_t p[3] = {0xF0, id, 0x01}; // rate 1 = every native epoch
            size_t fl = fletcherFrame(0xF1, 0xD9, 0x06, 0x01, p, 3, frame);
            sink.binary(frame, fl), n++;
        }
        const uint8_t save[8] = {0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00}; // save baud + NMEA rates
        size_t fl = fletcherFrame(0xF1, 0xD9, 0x06, 0x09, save, 8, frame);
        sink.binary(frame, fl), n++;
        break;
    }

    case DIY_GNSS_SKYTRAQ: { // SkyTraq AN0037 (Phoenix) 0x64/0x3B per-sentence interval, attribute 1 = SRAM+Flash
        for (const char *m : {"GGA", "RMC", "GSA", "GST"})
        {
            uint8_t p[7] = {0x64, 0x3B, (uint8_t)m[0], (uint8_t)m[1], (uint8_t)m[2], 0x01, 0x01};
            size_t fl = skytraqFrame(p, 7, frame);
            sink.binary(frame, fl), n++;
        }
        uint8_t hz = (uint8_t)(rateHz >= 10 ? 10 : rateHz >= 5 ? 5 : rateHz >= 2 ? 2 : 1);
        uint8_t rate[3] = {0x0E, hz, 0x01}; // 0x0E position rate
        size_t fl = skytraqFrame(rate, 3, frame);
        sink.binary(frame, fl), n++;
        break;
    }

    case DIY_GNSS_NAVSPARK: { // SkyTraq AN0028 (Venus 8) 0x64/0x02 extended NMEA intervals incl. GST
        // GGA, GSA, GSV, GLL, RMC, VTG, ZDA, GNS, GBS, GRS, DTM, GST, attribute
        uint8_t p[15] = {0x64, 0x02, 1, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0x01};
        size_t fl = skytraqFrame(p, 15, frame);
        sink.binary(frame, fl), n++;
        break;
    }

    case DIY_GNSS_LC29H: // LC29H protocol V1.5 §2.4.13 PAIR062 (GGA 0, GSA 2, RMC 4), §2.3.14, PQTMSAVEPAR
        for (const char *b : {"PAIR062,0,1", "PAIR062,2,1", "PAIR062,4,1", "PQTMCFGRCVRMODE,W,1", "PQTMSAVEPAR"})
        {
            nmeaWithChecksum(b, line, sizeof(line)), sink.ascii(line), n++;
        }
        break;

    case DIY_GNSS_TESEO: // ST UM3009 Rev 2 §7: CDB 201 NMEA list GGA|GSA|GST|RMC = 0x4E, 228 high word 0, save
        for (const char *b : {"PSTMSETPAR,1201,0x4E", "PSTMSETPAR,1228,0x0", "PSTMSAVEPAR"})
        {
            nmeaWithChecksum(b, line, sizeof(line)), sink.ascii(line), n++;
        }
        break;

    case DIY_GNSS_LG69T:    // Public AM/AP specs have no message-rate command: default RMC/GGA/GSA/GSV at 1 Hz
    case DIY_GNSS_CM260R:   // ICOE protocol not public: default NMEA
    case DIY_GNSS_NMEA_ONLY:
    default:
        break;
    }
    return n;
}

// Save command (some receivers save as part of each setting)
static inline int gnssSaveScript(uint8_t type, GnssCmdSink &sink)
{
    char line[48];
    switch (type)
    {
    case DIY_GNSS_UM980:
    case DIY_GNSS_BYNAV:
    case DIY_GNSS_COMNAV:
        sink.ascii("SAVECONFIG");
        return 1;
    case DIY_GNSS_LG290P:
    case DIY_GNSS_LC29H:
    case DIY_GNSS_LG69T:
        nmeaWithChecksum("PQTMSAVEPAR", line, sizeof(line));
        sink.ascii(line);
        return 1;
    case DIY_GNSS_TESEO:
        nmeaWithChecksum("PSTMSAVEPAR", line, sizeof(line));
        sink.ascii(line);
        return 1;
    default:
        return 0;
    }
}

// Baud change on the receiver UART wired to the MCU. Returns 0 if the family has no documented command.
static inline int gnssBaudScript(uint8_t type, int comPort, uint32_t baud, GnssCmdSink &sink)
{
    char line[96], body[80];
    switch (type)
    {
    case DIY_GNSS_UM980:
        snprintf(line, sizeof(line), "CONFIG COM%d %lu", comPort, (unsigned long)baud);
        sink.ascii(line);
        return 1;
    case DIY_GNSS_LG290P:
        snprintf(body, sizeof(body), "PQTMCFGUART,W,%d,%lu", comPort, (unsigned long)baud);
        nmeaWithChecksum(body, line, sizeof(line));
        sink.ascii(line);
        return 1;
    case DIY_GNSS_BYNAV:
        snprintf(line, sizeof(line), "SERIALCONFIG COM%d %lu", comPort, (unsigned long)baud);
        sink.ascii(line);
        return 1;
    case DIY_GNSS_COMNAV:
        snprintf(line, sizeof(line), "COM COM%d %lu", comPort, (unsigned long)baud);
        sink.ascii(line);
        return 1;
    default:
        return 0;
    }
}

} // namespace diyrtk
