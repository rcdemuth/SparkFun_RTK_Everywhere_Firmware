/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  GnssStream.h  (DIY builder fork, RTK Lite)

  Splits the byte stream from a GNSS receiver into
    - NMEA sentences ($...*hh CR LF, checksum verified)  -> onLine()
    - NovAtel-style ASCII logs (#...;...*crc32 CR LF, e.g. Unicore #SLANTAPA, Bynav #HEADINGA)
                                                         -> onLine()
    - RTCM 3 frames (D3, 10-bit length, CRC-24Q verified) -> onRtcm()
    - everything else (UBX, Unicore binary, noise)        -> onPass(), byte for byte, unchanged
  Nothing is dropped: a sentence or frame that turns out to be invalid is passed on raw.
  Pure C++, no Arduino dependency; host test: tools/tilt_host_test/test_stream.cpp.

  RTCM 3 framing and CRC-24Q (poly 0x1864CFB, init 0): RTCM 10403.x §4; the same code as
  RTKLIB rtcm.c / rtkcmn.c crc24q() (research/proto2/LORA_RADIOS.md §1.4).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef DIY_GNSS_STREAM_H
#define DIY_GNSS_STREAM_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace diyrtk
{

static inline uint32_t crc24q(const uint8_t *d, size_t n, uint32_t crc = 0)
{
    for (size_t i = 0; i < n; i++)
    {
        crc ^= (uint32_t)d[i] << 16;
        for (int b = 0; b < 8; b++)
        {
            crc <<= 1;
            if (crc & 0x1000000)
                crc ^= 0x1864CFB;
        }
    }
    return crc & 0xFFFFFF;
}

// Build an RTCM 3 frame around a payload (for tests and for re-framing). out needs len + 6 bytes.
static inline size_t rtcmFrame(const uint8_t *payload, uint16_t len, uint8_t *out)
{
    out[0] = 0xD3;
    out[1] = (len >> 8) & 0x03;
    out[2] = len & 0xFF;
    memcpy(out + 3, payload, len);
    uint32_t c = crc24q(out, 3 + len);
    out[3 + len] = (c >> 16) & 0xFF;
    out[4 + len] = (c >> 8) & 0xFF;
    out[5 + len] = c & 0xFF;
    return len + 6;
}

static inline int rtcmMessageNumber(const uint8_t *frame, size_t len)
{
    if (len < 6 || frame[0] != 0xD3)
        return -1;
    return (frame[3] << 4) | (frame[4] >> 4);
}

class GnssStreamSink
{
  public:
    virtual void onPass(const uint8_t *data, size_t len) = 0;
    virtual void onLine(char *line, size_t len) = 0; // NUL terminated, includes CR LF; may be modified
    virtual void onRtcm(const uint8_t *frame, size_t len) = 0;
    virtual ~GnssStreamSink() {}
};

class GnssStreamDemux
{
  public:
    static const size_t kMaxLine = 400; // same limit as NmeaTap (Unicore / Bynav #...A logs run to ~300)
    static const size_t kMaxRtcm = 1023 + 6;

    uint32_t lines = 0, rtcmFrames = 0, badLines = 0, badRtcm = 0;

    void feed(const uint8_t *d, size_t n, GnssStreamSink &sink)
    {
        for (size_t i = 0; i < n; i++)
            feedByte(d[i], sink);
        flushPass(sink);
    }

    // Pass any partial sentence / frame on raw (e.g. after a quiet period)
    void flush(GnssStreamSink &sink)
    {
        if (state == LINE)
            passRaw((const uint8_t *)line, lineLen, sink);
        else if (state == RTCM)
            passRaw(rtcm, rtcmLen, sink);
        state = IDLE;
        flushPass(sink);
    }

  private:
    enum State
    {
        IDLE,
        LINE,
        RTCM
    } state = IDLE;
    char line[kMaxLine + 1];
    size_t lineLen = 0;
    uint8_t rtcm[kMaxRtcm];
    size_t rtcmLen = 0, rtcmTotal = 0;
    uint8_t pass[64];
    size_t passLen = 0;

    void flushPass(GnssStreamSink &sink)
    {
        if (passLen)
            sink.onPass(pass, passLen);
        passLen = 0;
    }
    void passByte(uint8_t c, GnssStreamSink &sink)
    {
        pass[passLen++] = c;
        if (passLen == sizeof(pass))
            flushPass(sink);
    }
    void passRaw(const uint8_t *d, size_t n, GnssStreamSink &sink)
    {
        for (size_t i = 0; i < n; i++)
            passByte(d[i], sink);
    }
    static int hexVal(char c)
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    }
    bool lineValid() const
    {
        if (line[0] == '#')
            return strchr(line, ';') != nullptr; // NovAtel-style ASCII log, CRC-32 not checked here
        const char *star = strrchr(line, '*');
        if (!star || star + 3 > line + lineLen)
            return false;
        int h = hexVal(star[1]), l = hexVal(star[2]);
        if (h < 0 || l < 0)
            return false;
        uint8_t cs = 0;
        for (const char *p = line + 1; p < star; p++)
            cs ^= (uint8_t)*p;
        return cs == (uint8_t)((h << 4) | l);
    }

    void feedByte(uint8_t c, GnssStreamSink &sink)
    {
        switch (state)
        {
        case IDLE:
            if (c == '$' || c == '#')
            {
                flushPass(sink);
                line[0] = (char)c;
                lineLen = 1;
                state = LINE;
            }
            else if (c == 0xD3)
            {
                flushPass(sink);
                rtcm[0] = c;
                rtcmLen = 1;
                state = RTCM;
            }
            else
                passByte(c, sink);
            return;

        case LINE:
            if (c == '\n')
            {
                line[lineLen++] = (char)c;
                line[lineLen] = 0;
                state = IDLE;
                if (lineValid())
                {
                    lines++;
                    sink.onLine(line, lineLen);
                }
                else
                {
                    badLines++;
                    passRaw((const uint8_t *)line, lineLen, sink);
                }
                return;
            }
            if ((c < 0x20 && c != '\r') || c > 0x7E || lineLen >= kMaxLine - 1)
            {
                // Not a text line: pass what we have and look at this byte again
                badLines++;
                passRaw((const uint8_t *)line, lineLen, sink);
                state = IDLE;
                feedByte(c, sink);
                return;
            }
            line[lineLen++] = (char)c;
            return;

        case RTCM:
            if (rtcmLen == 1 && (c & 0xFC) != 0)
            {
                // Reserved bits must be zero: not RTCM
                badRtcm++;
                passRaw(rtcm, rtcmLen, sink);
                state = IDLE;
                feedByte(c, sink);
                return;
            }
            rtcm[rtcmLen++] = c;
            if (rtcmLen == 3)
                rtcmTotal = (((size_t)(rtcm[1] & 0x03) << 8) | rtcm[2]) + 6;
            if (rtcmLen >= 3 && rtcmLen == rtcmTotal)
            {
                state = IDLE;
                uint32_t crc = crc24q(rtcm, rtcmTotal - 3);
                uint32_t got = ((uint32_t)rtcm[rtcmTotal - 3] << 16) | ((uint32_t)rtcm[rtcmTotal - 2] << 8) |
                               rtcm[rtcmTotal - 1];
                if (crc == got)
                {
                    rtcmFrames++;
                    sink.onRtcm(rtcm, rtcmTotal);
                }
                else
                {
                    badRtcm++;
                    passRaw(rtcm, rtcmTotal, sink);
                }
            }
            return;
        }
    }
};

// Packs whole RTCM frames into radio packets of at most maxPacket bytes (first fit). A frame longer
// than a packet is split; the rover re-assembles RTCM by its own framing, so in-order packets are
// enough (research/proto2/LORA_RADIOS.md §1.4).
class RtcmPacketizer
{
  public:
    explicit RtcmPacketizer(size_t m = 255)
    {
        setMaxPacket(m);
    }
    void setMaxPacket(size_t m)
    {
        maxPacket = m > sizeof(buf) ? sizeof(buf) : (m < 16 ? 16 : m);
    }
    // Add a frame. Calls emit(packet, len) for every packet that is complete.
    template <typename Emit> void add(const uint8_t *frame, size_t len, Emit &&emit)
    {
        if (used && used + len > maxPacket)
        {
            emit(buf, used);
            used = 0;
        }
        while (len)
        {
            size_t take = maxPacket - used;
            if (take > len)
                take = len;
            memcpy(buf + used, frame, take);
            used += take;
            frame += take;
            len -= take;
            if (used == maxPacket)
            {
                emit(buf, used);
                used = 0;
            }
        }
    }
    // Send whatever is pending (end of an epoch)
    template <typename Emit> void flush(Emit &&emit)
    {
        if (used)
            emit(buf, used);
        used = 0;
    }
    size_t pending() const
    {
        return used;
    }

  private:
    uint8_t buf[255];
    size_t used = 0;
    size_t maxPacket = 255;
};

} // namespace diyrtk

#endif // DIY_GNSS_STREAM_H
