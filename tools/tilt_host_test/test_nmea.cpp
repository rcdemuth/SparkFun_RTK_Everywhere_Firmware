// Host tests for DiyRtkCore/src/NmeaTap.h using example sentences from the manuals.
#include "NmeaTap.h"
#include <cmath>
#include <cstdio>
using namespace diytilt;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static int feed(NmeaTap &t, const char *s) { return t.feed(s, (int)strlen(s)); }
int main()
{
    NmeaTap t;
    CHECK(feed(t, "$GNGGA,213441.00,4005.41769994,N,10507.40740734,W,4,12,0.99,1602.348,M,-21.3612,M,1.0,0000*4C\r\n") == 1);
    CHECK(t.s.quality == 4 && fabs(t.s.latDeg - 40.090294999) < 1e-6 && fabs(t.s.lonDeg + 105.123456789) < 1e-6);
    CHECK(fabs(t.s.geoidSep + 21.3612) < 1e-6 && t.s.second == 41);
    CHECK(feed(t, "$GNRMC,214210.00,A,4005.41769994,N,10507.40740734,W,1.944,90.5,070923,,,A,V*01") == 2);
    CHECK(t.s.year == 2023 && t.s.month == 9 && fabs(t.s.speedMps - 1.0) < 0.01 && fabs(t.s.courseDeg - 90.5) < 1e-4);
    CHECK(feed(t, "$GNGST,214210.00,1.2,0.010,0.012,45.0,0.011,0.009,0.020*7F") == 4);
    CHECK(fabs(t.s.sigmaLat - 0.011f) < 1e-6 && fabs(t.s.sigmaAlt - 0.02f) < 1e-6);
    // Bynav UG017 §4.2.10 example
    CHECK(feed(t, "#HEADINGA,COM3,0,0,FINESTEERING,1975,394129.000,00000000,0000,113;SOL_COMPUTED,NARROW_INT,1.328605294,296.248487535,-71.075350314,0,0.200,0.500,\"0000\",29,24,29,7,00,00,10,01*63131FA1") == 8);
    CHECK(fabs(t.s.headingDeg - 296.2485f) < 1e-3 && fabs(t.s.headingSigmaDeg - 0.2f) < 1e-6);
    // Unicore N4 §7.3.46 example (insufficient obs -> rejected)
    CHECK(feed(t, "#UNIHEADINGA,97,GPS,FINE,2190,365174000,0,0,18,12;INSUFFICIENT_OBS,NONE,0.0000,0.0000,0.0000,0.0000,0.0000,0.0000,\"\",0,0,0,0,0,00,0,0*ee072604") == 0);
    // Quectel V1.2 §2.3.42 example
    CHECK(feed(t, "$PQTMTAR,1,165034.000,4,,0.860,1.124780,1.254125,50.968541,0.254125,0.125485,0.012547,21*52") == 8);
    CHECK(fabs(t.s.headingDeg - 50.968541f) < 1e-4);
    // UM981S R1.2 §2.2 example
    CHECK(feed(t, "#SLANTAPA,39,GPS,FINE,2283,115797630,0,0,18,1;1,0,2283,115797600,40.07863686795,116.23635885107,34.229092,0.009176,0.008366,0.024702,24.016890,107.756493,0.000000,0*32d1306a") == 16);
    CHECK(t.s.slantValid && fabs(t.s.slantLat - 40.07863686795) < 1e-9 && fabs(t.s.slantAngleDeg - 24.01689f) < 1e-4);
    printf(fails ? "%d NMEA checks FAILED\n" : "all NMEA checks passed\n", fails);
    return fails ? 1 : 0;
}
