// Host tests for DiyRtkCore/src/GnssStream.h: NMEA / ASCII log / RTCM 3 demux and RTCM packetizer.
#include "GnssStream.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace diyrtk;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
struct Rec : GnssStreamSink {
    std::vector<uint8_t> pass; std::vector<std::string> lines; std::vector<std::vector<uint8_t>> frames;
    std::vector<uint8_t> all; // everything in order, to prove nothing is lost or reordered
    void onPass(const uint8_t *d, size_t n) override { pass.insert(pass.end(), d, d + n); all.insert(all.end(), d, d + n); }
    void onLine(char *l, size_t n) override { lines.emplace_back(l, n); all.insert(all.end(), l, l + n); }
    void onRtcm(const uint8_t *f, size_t n) override { frames.emplace_back(f, f + n); all.insert(all.end(), f, f + n); }
};
int main()
{
    // CRC-24Q check value (CRC catalogue "CRC-24/LTE-A": poly 0x864CFB, init 0, check 0xCDE703)
    const uint8_t chk[] = "123456789";
    CHECK(crc24q(chk, 9) == 0xCDE703);

    // RTCM 1005 payload (19 bytes) framed with rtcmFrame
    uint8_t p1005[19] = {0x3E, 0xD0, 0x00, 0x03, 0x8A, 0x0E, 0xDE, 0xEF, 0x34, 0xB4, 0xBD, 0x62, 0xAC, 0x09, 0x41, 0x98, 0x6F, 0x33, 0x36};
    uint8_t f1005[32]; size_t fl = rtcmFrame(p1005, 19, f1005);
    CHECK(fl == 25 && f1005[0] == 0xD3 && f1005[2] == 19 && rtcmMessageNumber(f1005, fl) == 1005);

    std::vector<uint8_t> in;
    auto add = [&](const std::string &s) { in.insert(in.end(), s.begin(), s.end()); };
    auto nmea = [&](const std::string &body) { // "$..." -> "$...*hh\r\n" with a correct checksum
        unsigned cs = 0; for (size_t i = 1; i < body.size(); i++) cs ^= (unsigned char)body[i];
        char t[8]; snprintf(t, sizeof(t), "*%02X\r\n", cs); add(body + t); };
    nmea("$GNGGA,213441.00,4005.41769994,N,10507.40740734,W,4,12,0.99,1602.348,M,-21.3612,M,1.0,0000");
    in.insert(in.end(), f1005, f1005 + fl);
    add("noise");
    add("$GNGGA,bad checksum*00\r\n");
    std::vector<uint8_t> ubx = {0xB5, 0x62, 0x01, 0x07, 0x02, 0x00, 0x24, 0xD3, 0x10, 0x20}; // '$' and 0xD3 inside binary
    in.insert(in.end(), ubx.begin(), ubx.end());
    add("#SLANTAPA,39,GPS,FINE,2283,115797630,0,0,18,1;1,0,2283,115797600,40.07863686795*32d1306a\r\n");
    uint8_t bad[32]; memcpy(bad, f1005, fl); bad[10] ^= 1; in.insert(in.end(), bad, bad + fl); // CRC error
    nmea("$GPGSV,3,1,11,03,03,111,00,04,15,270,00,06,01,010,00,13,06,292,00");

    Rec r; GnssStreamDemux d;
    // Feed in odd-sized chunks
    for (size_t i = 0; i < in.size(); i += 7) d.feed(in.data() + i, std::min<size_t>(7, in.size() - i), r);
    d.flush(r);
    CHECK(r.lines.size() == 3);
    CHECK(r.lines.size() >= 3 && r.lines[0].rfind("$GNGGA,213441", 0) == 0 && r.lines[1].rfind("#SLANTAPA", 0) == 0 &&
          r.lines[2].rfind("$GPGSV", 0) == 0);
    CHECK(r.frames.size() == 1 && r.frames[0].size() == 25);
    CHECK(d.badRtcm >= 1 && d.badLines >= 1);
    CHECK(r.all == in); // byte-exact pass-through, same order

    // A 300-character ASCII log is still one line; a 500-character one is passed on raw
    { Rec r2; GnssStreamDemux d2; std::string longLog = "#BESTNAVA,COM1;" + std::string(280, 'x') + "*12345678\r\n";
      std::string tooLong = "#BESTNAVA,COM1;" + std::string(480, 'x') + "*12345678\r\n";
      d2.feed((const uint8_t *)longLog.data(), longLog.size(), r2); d2.feed((const uint8_t *)tooLong.data(), tooLong.size(), r2); d2.flush(r2);
      CHECK(r2.lines.size() == 1 && r2.lines[0] == longLog && r2.all.size() == longLog.size() + tooLong.size()); }

    // Packetizer: 3 x 100-byte frames into 255-byte packets -> [200], [100]; a 600-byte frame splits 255/255/90
    RtcmPacketizer pk(255); std::vector<size_t> sizes;
    auto emit = [&](const uint8_t *, size_t n) { sizes.push_back(n); };
    std::vector<uint8_t> f(600, 0x55);
    pk.add(f.data(), 100, emit); pk.add(f.data(), 100, emit); pk.add(f.data(), 100, emit); pk.flush(emit);
    CHECK((sizes == std::vector<size_t>{200, 100}));
    sizes.clear(); pk.add(f.data(), 600, emit); pk.flush(emit);
    CHECK((sizes == std::vector<size_t>{255, 255, 90}));
    printf(fails ? "%d stream checks FAILED\n" : "all stream checks passed\n", fails);
    return fails ? 1 : 0;
}
