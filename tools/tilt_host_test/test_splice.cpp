// Host tests for DiyRtkCore/src/NmeaTipSplice.h (port of RTK Everywhere Tilt.ino applyCompensationCommon).
// Expected strings are worked out by hand from the upstream rules (see the header).
#include "NmeaTipSplice.h"
#include "NmeaTap.h"
#include <cmath>
#include <cstdio>
#include <string>
using namespace diytilt;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static std::string withCs(const std::string &body) // "$...," -> "$...*hh\r\n"
{
    unsigned cs = 0; for (size_t i = 1; i < body.size(); i++) cs ^= (unsigned char)body[i];
    char t[8]; snprintf(t, sizeof(t), "*%02X\r\n", cs); return body + t;
}
static std::string run(NmeaTipSplice &s, const char *in, bool valid, double lat, double lon, double h, bool tipAlt, double pole)
{
    char out[200]; TipSpliceSettings c; c.outputTipAltitude = tipAlt; c.poleLengthM = pole;
    int n = s.apply(in, (int)strlen(in), out, sizeof(out), valid, lat, lon, h, c);
    return n > 0 ? std::string(out, n) : std::string();
}
int main()
{
    const char *gga = "$GNGGA,213441.00,4005.41769994,N,10507.40740734,W,4,12,0.99,1602.348,M,-21.3612,M,1.0,0000*4C\r\n";
    const char *rmc = "$GNRMC,214210.00,A,4005.41769994,N,10507.40740734,W,1.944,90.5,070923,,,A,V*01\r\n";
    const char *gll = "$GNGLL,4005.41769994,N,10507.40740734,W,214210.00,A,A*6D\r\n";
    const char *gsv = "$GPGSV,3,1,11,03,03,111,00,04,15,270,00,06,01,010,00,13,06,292,00*74\r\n";
    char ddmm[32];
    spliceFormatDdmm(40.090295, 2, ddmm, sizeof(ddmm)); CHECK(std::string(ddmm) == "4005.41770000");
    spliceFormatDdmm(-105.12345679, 3, ddmm, sizeof(ddmm)); CHECK(std::string(ddmm) == "10507.40740740");
    spliceFormatDdmm(0.99999999999, 2, ddmm, sizeof(ddmm)); CHECK(std::string(ddmm) == "0100.00000000"); // no 60.0 minutes

    NmeaTipSplice s;
    // 1. Tilt correcting, outputTipAltitude off: alt = tipH - und + pole = 1581.0 + 21.3612 + 1.8 = 1604.1612 -> 8 chars
    CHECK(run(s, gga, true, 40.090295, -105.12345679, 1581.0, false, 1.8) ==
          withCs("$GNGGA,213441.00,4005.41770000,N,10507.40740740,W,4,12,0.99,1604.161,M,-21.3612,M,1.0,0000"));
    CHECK(fabsf(s.previousGGAUndulation + 21.3612f) < 1e-4f);
    // 2. Tilt correcting, outputTipAltitude on: alt = 1581.0 + 21.3612 = 1602.3612
    CHECK(run(s, gga, true, 40.090295, -105.12345679, 1581.0, true, 1.8) ==
          withCs("$GNGGA,213441.00,4005.41770000,N,10507.40740740,W,4,12,0.99,1602.361,M,-21.3612,M,1.0,0000"));
    // 3. Tilt off, outputTipAltitude on: alt - pole = 1600.548, lat/lon untouched
    CHECK(run(s, gga, false, 0, 0, 0, true, 1.8) ==
          withCs("$GNGGA,213441.00,4005.41769994,N,10507.40740734,W,4,12,0.99,1600.548,M,-21.3612,M,1.0,0000"));
    // 4. Tilt off, outputTipAltitude off: unchanged
    CHECK(run(s, gga, false, 0, 0, 0, false, 1.8).empty());
    // 5. RMC / GLL only while correcting
    CHECK(run(s, rmc, false, 0, 0, 0, true, 1.8).empty());
    CHECK(run(s, rmc, true, 40.090295, -105.12345679, 1581.0, false, 1.8) ==
          withCs("$GNRMC,214210.00,A,4005.41770000,N,10507.40740740,W,1.944,90.5,070923,,,A,V"));
    CHECK(run(s, gll, true, 40.090295, -105.12345679, 1581.0, false, 1.8) ==
          withCs("$GNGLL,4005.41770000,N,10507.40740740,W,214210.00,A,A"));
    CHECK(run(s, gsv, true, 40.090295, -105.12345679, 1581.0, false, 1.8).empty());
    // 6. GNS with the same undulation as the last GGA: no datum adjustment
    NmeaTipSplice g;
    run(g, "$GNGGA,024034.00,4004.73854216,N,11614.19720023,E,4,28,0.8,1589.4793,M,-8.4923,M,,*00\r\n", false, 0, 0, 0, true, 0);
    const char *gns = "$GNGNS,024034.00,4004.73854216,N,11614.19720023,E,ANAAA,28,0.8,1589.4793,-8.4923,,,S*48\r\n";
    // tipH 1579.0: alt = 1579.0 + 8.4923 + 2.0 = 1589.4923
    CHECK(run(g, gns, true, 40.0789757, 116.2366200, 1579.0, false, 2.0) ==
          withCs("$GNGNS,024034.00,4004.73854200,N,11614.19720000,E,ANAAA,28,0.8,1589.4923,-8.4923,,,S"));
    // 7. GNS with a different undulation: upstream adjustment und' = und - (ggaUnd - und) = -8.4923 - (-21.3612 + 8.4923) = 4.3766
    //    alt = 1579.0 - 4.3766 + 2.0 = 1576.6234
    CHECK(run(s, gns, true, 40.0789757, 116.2366200, 1579.0, false, 2.0) ==
          withCs("$GNGNS,024034.00,4004.73854200,N,11614.19720000,E,ANAAA,28,0.8,1576.6234,-8.4923,,,S"));
    // 8. Hemisphere follows the tip near the equator / prime meridian
    const char *eq = "$GPGGA,120000.00,0000.00000600,N,00000.00000600,E,4,12,0.9,10.1234,M,17.0,M,,*00\r\n";
    std::string r = run(s, eq, true, -0.00000005, -0.00000005, 27.1234, true, 0);
    CHECK(r == withCs("$GPGGA,120000.00,0000.00000300,S,00000.00000300,W,4,12,0.9,10.1234,M,17.0,M,,"));
    // 9. The integer part is never truncated (upstream would write "1"), an empty field stays empty
    CHECK(run(s, "$GPGGA,1,4005.4,N,10507.4,W,4,12,0.9,9,M,0,M,,*00\r\n", true, 40.09, -105.12, 10.5, false, 0) ==
          withCs("$GPGGA,1,4005.4,N,10507.2,W,4,12,0.9,10,M,0,M,,"));
    CHECK(run(s, "$GPGGA,1,,,,,0,0,,,M,,M,,*00\r\n", false, 0, 0, 0, true, 1.8) == withCs("$GPGGA,1,,,,,0,0,,,M,,M,,"));
    // 10. Round trip through NmeaTap
    NmeaTap tap; std::string out = run(s, gga, true, 40.12345678, -105.87654321, 1581.0, true, 1.8);
    CHECK(tap.feed(out.c_str(), (int)out.size()) == 1);
    CHECK(fabs(tap.s.latDeg - 40.12345678) < 2e-8 && fabs(tap.s.lonDeg + 105.87654321) < 2e-8);
    CHECK(fabs(tap.s.altMsl + tap.s.geoidSep - 1581.0) < 1e-3);
    printf(fails ? "%d splice checks FAILED\n" : "all splice checks passed\n", fails);
    return fails ? 1 : 0;
}
