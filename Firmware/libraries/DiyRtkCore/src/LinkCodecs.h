/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LinkCodecs.h  (DIY builder fork, RTK Lite)

  Small encoders / decoders for the correction links. Pure C++ for host testing
  (tools/tilt_host_test/test_links.cpp).
    - Base64 (RFC 4648): NTRIP Basic authorization, RTCM over REYAX AT+SEND (ASCII payload only)
    - NTRIP client request (same HTTP/1.0 form as RTK Everywhere NtripClient.ino) and the
      caster response check
    - EBYTE E22-xxxT22S register frame (manual v1.4 §7.1-7.2) and E32-xxxT20x frame (v1.6 §7.5)
    - REYAX RYLR998 / RYLR896 AT commands and +RCV parsing (AT command guides 2025-08-07 / 2022-07-28)
  Register values are composed from the manuals' bit tables (research/proto2/LORA_RADIOS.md §2),
  not vendor examples: read them back on the module (E22: C1 00 09, E32: C1 C1 C1).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef DIY_LINK_CODECS_H
#define DIY_LINK_CODECS_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace diyrtk
{

//----------------------------------------
// Base64
//----------------------------------------
static inline size_t base64Encode(const uint8_t *in, size_t n, char *out, size_t outSize)
{
    static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t o = 0;
    for (size_t i = 0; i < n; i += 3)
    {
        uint32_t v = (uint32_t)in[i] << 16;
        if (i + 1 < n)
            v |= (uint32_t)in[i + 1] << 8;
        if (i + 2 < n)
            v |= in[i + 2];
        if (o + 4 >= outSize)
            break;
        out[o++] = t[(v >> 18) & 63];
        out[o++] = t[(v >> 12) & 63];
        out[o++] = (i + 1 < n) ? t[(v >> 6) & 63] : '=';
        out[o++] = (i + 2 < n) ? t[v & 63] : '=';
    }
    if (outSize)
        out[o < outSize ? o : outSize - 1] = 0;
    return o;
}

static inline int base64Value(char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 26;
    if (c >= '0' && c <= '9')
        return c - '0' + 52;
    if (c == '+')
        return 62;
    if (c == '/')
        return 63;
    return -1;
}

// Returns the number of bytes decoded, or -1 on a bad character
static inline int base64Decode(const char *in, size_t n, uint8_t *out, size_t outSize)
{
    uint32_t acc = 0;
    int bits = 0;
    size_t o = 0;
    for (size_t i = 0; i < n; i++)
    {
        char c = in[i];
        if (c == '=')
            break;
        int v = base64Value(c);
        if (v < 0)
            return -1;
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            if (o >= outSize)
                return -1;
            out[o++] = (uint8_t)((acc >> bits) & 0xFF);
        }
    }
    return (int)o;
}

//----------------------------------------
// NTRIP client (NTRIP 1.0 style request, as RTK Everywhere sends it)
//----------------------------------------
static inline int ntripRequest(char *out, size_t outSize, const char *mount, const char *user, const char *password,
                               const char *agent)
{
    int n = snprintf(out, outSize, "GET /%s HTTP/1.0\r\nUser-Agent: NTRIP %s\r\n", mount, agent);
    if (n < 0 || (size_t)n >= outSize)
        return -1;
    if (user && *user)
    {
        char cred[112], enc[160];
        snprintf(cred, sizeof(cred), "%s:%s", user, password ? password : "");
        base64Encode((const uint8_t *)cred, strlen(cred), enc, sizeof(enc));
        n += snprintf(out + n, outSize - n, "Authorization: Basic %s\r\n", enc);
    }
    else
        n += snprintf(out + n, outSize - n, "Accept: */*\r\nConnection: close\r\n");
    if ((size_t)n + 3 > outSize)
        return -1;
    n += snprintf(out + n, outSize - n, "\r\n");
    return n;
}

enum NtripResponse
{
    NTRIP_RESPONSE_MORE = 0,       // Not enough bytes yet
    NTRIP_RESPONSE_OK = 1,         // "ICY 200 OK" or "HTTP/1.x 200"
    NTRIP_RESPONSE_UNAUTHORIZED = -1,
    NTRIP_RESPONSE_NO_MOUNT = -2,  // Caster returned its source table
    NTRIP_RESPONSE_BANNED = -3,    // rtk2go "banned" / "sandbox"
    NTRIP_RESPONSE_ERROR = -4,
};

static inline bool containsNoCase(const char *h, const char *n)
{
    size_t ln = strlen(n);
    for (; *h; h++)
    {
        size_t i = 0;
        while (i < ln && h[i] && (h[i] | 0x20) == (n[i] | 0x20))
            i++;
        if (i == ln)
            return true;
    }
    return false;
}

// response: NUL-terminated start of what the caster sent
static inline NtripResponse ntripCheckResponse(const char *response)
{
    if (strlen(response) < 10)
        return NTRIP_RESPONSE_MORE;
    if (strstr(response, "401"))
        return NTRIP_RESPONSE_UNAUTHORIZED;
    if (containsNoCase(response, "SOURCETABLE"))
        return NTRIP_RESPONSE_NO_MOUNT;
    if (strstr(response, "200"))
    {
        if (containsNoCase(response, "banned") || containsNoCase(response, "sandbox"))
            return NTRIP_RESPONSE_BANNED;
        return NTRIP_RESPONSE_OK;
    }
    return NTRIP_RESPONSE_ERROR;
}

//----------------------------------------
// EBYTE E22-xxxT22S (SX1262 / SX1268): 12-byte saved write C0 00 09 ADDH ADDL NETID REG0 REG1 REG2 REG3 KH KL
//----------------------------------------
static inline uint8_t e22BaudCode(uint32_t baud)
{
    switch (baud)
    {
    case 1200: return 0;
    case 2400: return 1;
    case 4800: return 2;
    case 9600: return 3;
    case 19200: return 4;
    case 38400: return 5;
    case 57600: return 6;
    default: return 7; // 115200
    }
}
// airRateCode: 0-2 = 2.4k, 3 4.8k, 4 9.6k, 5 19.2k, 6 38.4k, 7 62.5k; packetCode 0 = 240 B; powerCode 0 = 22 dBm
static inline size_t e22ConfigFrame(uint8_t *out, uint16_t address, uint8_t netId, uint32_t uartBaud, uint8_t airRateCode,
                                    uint8_t packetCode, uint8_t powerCode, uint8_t channel, bool fixedPoint, bool lbt)
{
    out[0] = 0xC0; // write, saved
    out[1] = 0x00; // start register
    out[2] = 0x09; // length
    out[3] = address >> 8;
    out[4] = address & 0xFF;
    out[5] = netId;
    out[6] = (uint8_t)((e22BaudCode(uartBaud) << 5) | (0 << 3) | (airRateCode & 7)); // 8N1
    out[7] = (uint8_t)(((packetCode & 3) << 6) | (powerCode & 3));
    out[8] = channel;
    out[9] = (uint8_t)((fixedPoint ? 0x40 : 0) | (lbt ? 0x10 : 0) | 0x03); // WOR period bits at default 3
    out[10] = 0;
    out[11] = 0;
    return 12;
}

//----------------------------------------
// EBYTE E32-xxxT20x (SX1276 / SX1278): 6-byte saved write C0 ADDH ADDL SPED CHAN OPTION
//----------------------------------------
// airRateCode: 0 0.3k, 1 1.2k, 2 2.4k (default), 3 4.8k, 4 9.6k, 5-7 19.2k; powerCode 0 = 20 dBm
static inline size_t e32ConfigFrame(uint8_t *out, uint16_t address, uint32_t uartBaud, uint8_t airRateCode, uint8_t channel,
                                    bool fixedPoint, bool fec, uint8_t powerCode)
{
    out[0] = 0xC0;
    out[1] = address >> 8;
    out[2] = address & 0xFF;
    out[3] = (uint8_t)((0 << 6) | (e22BaudCode(uartBaud) << 3) | (airRateCode & 7)); // same UART codes, 8N1
    out[4] = channel;
    out[5] = (uint8_t)((fixedPoint ? 0x80 : 0) | 0x40 /* push-pull */ | (0 << 3) /* 250 ms wake */ | (fec ? 0x04 : 0) |
                       (powerCode & 3));
    return 6;
}

//----------------------------------------
// REYAX RYLR998 / RYLR896
//----------------------------------------
// +RCV=<address>,<length>,<data>,<rssi>,<snr>. data points into line (not copied). Returns false if malformed.
static inline bool rylrParseRcv(const char *line, int &address, const char *&data, int &dataLen, int &rssi, int &snr)
{
    const char *p = strstr(line, "+RCV=");
    if (!p)
        return false;
    p += 5;
    char *end;
    address = (int)strtol(p, &end, 10);
    if (*end != ',')
        return false;
    p = end + 1;
    while (*p == ' ')
        p++;
    dataLen = (int)strtol(p, &end, 10);
    if (*end != ',' || dataLen < 0 || dataLen > 240)
        return false;
    p = end + 1;
    while (*p == ' ')
        p++;
    if ((int)strlen(p) < dataLen)
        return false;
    data = p;
    p += dataLen;
    if (*p != ',')
        return false;
    // Both RSSI and SNR must follow, so a wrong length cannot shift the fields
    const char *q = p + 1;
    while (*q == ' ')
        q++;
    rssi = (int)strtol(q, &end, 10);
    if (end == q || *end != ',')
        return false;
    q = end + 1;
    while (*q == ' ')
        q++;
    snr = (int)strtol(q, &end, 10);
    if (end == q)
        return false;
    while (*end == ' ' || *end == '\r' || *end == '\n')
        end++;
    return *end == 0;
}

// AT+SEND=<addr>,<len>,<data>\r\n with the payload base64 encoded (the guide only specifies ASCII payloads).
// Raw input up to 180 bytes -> 240 characters. Returns the command length or 0.
static inline size_t rylrSendCommand(char *out, size_t outSize, int address, const uint8_t *raw, size_t rawLen)
{
    if (rawLen > 180)
        return 0;
    char enc[248];
    size_t el = base64Encode(raw, rawLen, enc, sizeof(enc));
    int n = snprintf(out, outSize, "AT+SEND=%d,%u,%s\r\n", address, (unsigned)el, enc);
    return (n > 0 && (size_t)n < outSize) ? (size_t)n : 0;
}

} // namespace diyrtk

#endif // DIY_LINK_CODECS_H
