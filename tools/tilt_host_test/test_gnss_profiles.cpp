// Host tests for DiyRtkCore/GnssProfiles.h against frames and strings quoted from the vendor manuals.
#include "GnssProfiles.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace diyrtk;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
struct Rec : GnssCmdSink {
    std::vector<std::string> lines; std::vector<std::vector<uint8_t>> frames;
    void ascii(const char *l) override { lines.push_back(l); }
    void binary(const uint8_t *d, size_t n) override { frames.emplace_back(d, d + n); }
};
static bool has(const Rec &r, const char *s) { for (auto &l : r.lines) if (l == s) return true; return false; }
static bool hasFrame(const Rec &r, std::vector<uint8_t> f) { for (auto &x : r.frames) if (x == f) return true; return false; }
int main()
{
    char out[64];
    nmeaWithChecksum("PQTMSAVEPAR", out, sizeof(out)); CHECK(std::string(out) == "$PQTMSAVEPAR*5A");              // Quectel V1.2 §2.3.7 (doc)
    nmeaWithChecksum("PQTMCFGMSGRATE,W,1,1,GGA,1", out, sizeof(out)); CHECK(std::string(out) == "$PQTMCFGMSGRATE,W,1,1,GGA,1*0A"); // (doc)
    nmeaWithChecksum("PSTMSAVEPAR", out, sizeof(out)); CHECK(std::string(out) == "$PSTMSAVEPAR*58");              // ST UM3009 (doc)
    // UBX UART1 115200 VALSET frame from GNSS_PROTOCOLS.md §4
    uint8_t p[12] = {0x00, 0x07, 0x00, 0x00, 0x01, 0x00, 0x52, 0x40, 0x00, 0xC2, 0x01, 0x00}; uint8_t f[32];
    size_t n = fletcherFrame(0xB5, 0x62, 0x06, 0x8A, p, 12, f);
    CHECK(n == 20 && f[18] == 0xF9 && f[19] == 0xE7);
    Rec a; gnssSetupScript(DIY_GNSS_ALLYSTAR, 1, 1, a);
    CHECK(hasFrame(a, {0xF1, 0xD9, 0x06, 0x01, 0x03, 0x00, 0xF0, 0x00, 0x01, 0xFB, 0x10}));               // GGA (doc)
    CHECK(hasFrame(a, {0xF1, 0xD9, 0x06, 0x01, 0x03, 0x00, 0xF0, 0x02, 0x01, 0xFD, 0x14}));               // GSA
    CHECK(hasFrame(a, {0xF1, 0xD9, 0x06, 0x01, 0x03, 0x00, 0xF0, 0x05, 0x01, 0x00, 0x1A}));               // RMC
    CHECK(hasFrame(a, {0xF1, 0xD9, 0x06, 0x01, 0x03, 0x00, 0xF0, 0x08, 0x01, 0x03, 0x20}));               // GST
    CHECK(hasFrame(a, {0xF1, 0xD9, 0x06, 0x09, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x1A, 0x07})); // save (doc)
    Rec s; gnssSetupScript(DIY_GNSS_SKYTRAQ, 1, 1, s);
    CHECK(hasFrame(s, {0xA0, 0xA1, 0x00, 0x07, 0x64, 0x3B, 0x47, 0x47, 0x41, 0x01, 0x01, 0x1E, 0x0D, 0x0A})); // GGA (doc)
    uint8_t v8[15] = {0x64, 0x02, 0x01, 0x01, 0x03, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01};
    n = skytraqFrame(v8, 15, f); CHECK(n == 22 && f[19] == 0x64);                                       // AN0028 0x64/0x02 (doc)
    Rec q; gnssSetupScript(DIY_GNSS_LG290P, 1, 5, q);
    CHECK(has(q, "$PQTMCFGMSGRATE,W,1,1,GGA,1*0A") && has(q, "$PQTMCFGRCVRMODE,W,1*2A") && has(q, "$PQTMCFGFIXRATE,W,200*6A"));
    Rec t; gnssSetupScript(DIY_GNSS_TESEO, 1, 1, t); CHECK(has(t, "$PSTMSETPAR,1201,0x4E*20"));
    Rec u; gnssSetupScript(DIY_GNSS_UM980, 3, 5, u); CHECK(has(u, "GPGGA COM3 0.20") && has(u, "SAVECONFIG"));
    Rec l; gnssSetupScript(DIY_GNSS_LC29H, 1, 1, l); CHECK(has(l, "$PAIR062,0,1*3F"));
    Rec z; gnssSetupScript(DIY_GNSS_ZED_F9P, 1, 5, z); CHECK(z.frames.size() == 1 && z.frames[0][0] == 0xB5 && z.frames[0].size() == 38);
    printf(fails ? "%d GNSS profile checks FAILED\n" : "all GNSS profile checks passed\n", fails);
    return fails ? 1 : 0;
}
