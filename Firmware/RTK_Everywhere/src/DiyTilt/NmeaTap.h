/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  NmeaTap.h  (DIY builder fork)

  Small parser for the receiver sentences the DIY code needs, fed with complete sentences from
  processUart1Message(). Pure C++ for host testing.
    GGA  position, quality, satellites, geoid separation, UTC
    RMC  date, speed, course over ground
    GST  position standard deviations
    Dual-antenna heading: Unicore #UNIHEADINGA, NovAtel-style #HEADINGA (Bynav, ComNav),
                          Quectel $PQTMTAR (LG580P), $xxHDT / $xxTHS
    UM981S tilt: #SLANTAPA (pole-tip position from the receiver's own IMU)
  Field layouts: docs/hardware/GNSS_PROTOCOLS.md (Unicore N4 R1.1 §7.3.46, UM981S R1.2 §2.2,
  Bynav UG017 V2.1 §4.2.10, Quectel LG29xP/LGx80P protocol V1.2 §2.3.42).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef DIY_NMEA_TAP_H
#define DIY_NMEA_TAP_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace diytilt
{

struct GnssSnapshot
{
    // GGA
    bool ggaValid = false;
    uint32_t ggaCount = 0;
    double latDeg = 0, lonDeg = 0;
    double altMsl = 0;       // metres
    double geoidSep = 0;     // metres
    uint8_t quality = 0;     // 0 none, 1 SPS, 2 DGPS, 4 RTK fixed, 5 RTK float, 6 DR
    uint8_t satellites = 0;
    float hdop = 99;
    uint8_t hour = 0, minute = 0, second = 0;
    uint16_t millisecond = 0;
    // RMC
    bool rmcValid = false;
    uint8_t day = 0, month = 0;
    uint16_t year = 0;
    float speedMps = 0;
    float courseDeg = 0;
    bool courseValid = false;
    // GST
    bool gstValid = false;
    float sigmaLat = 0, sigmaLon = 0, sigmaAlt = 0;
    // Dual-antenna heading
    bool headingValid = false;
    uint32_t headingCount = 0;
    float headingDeg = 0, headingSigmaDeg = 0, baselineM = 0;
    // UM981S tilt (SLANTAPA)
    bool slantValid = false;
    uint32_t slantCount = 0;
    double slantLat = 0, slantLon = 0, slantHgt = 0;
    float slantAngleDeg = 0, slantAzimuthDeg = 0;
};

class NmeaTap
{
  public:
    GnssSnapshot s;

    // Returns a bit mask of what changed: 1 GGA, 2 RMC, 4 GST, 8 heading, 16 slant
    int feed(const char *sentence, int length)
    {
        if (length < 6 || length > 400)
            return 0;
        char line[401];
        memcpy(line, sentence, length);
        line[length] = 0;
        // Strip checksum and line endings
        char *star = strrchr(line, '*');
        if (star)
            *star = 0;
        for (char *p = line; *p; p++)
            if (*p == '\r' || *p == '\n')
                *p = 0;

        char *f[48];
        int n = split(line, f, 48);
        if (n < 1)
            return 0;
        const char *id = f[0];
        if (id[0] == '$' && strlen(id) >= 6)
        {
            const char *t = id + 3;
            if (!strncmp(t, "GGA", 3))
                return parseGGA(f, n) ? 1 : 0;
            if (!strncmp(t, "RMC", 3))
                return parseRMC(f, n) ? 2 : 0;
            if (!strncmp(t, "GST", 3))
                return parseGST(f, n) ? 4 : 0;
            if (!strncmp(t, "HDT", 3) || !strncmp(t, "THS", 3))
                return parseHDT(f, n) ? 8 : 0;
            if (!strcmp(id, "$PQTMTAR"))
                return parsePQTMTAR(f, n) ? 8 : 0;
        }
        else if (id[0] == '#')
        {
            // NovAtel-style header: name,... ; data. Find the ';' split
            int semi = -1;
            for (int i = 0; i < n; i++)
                if (strchr(f[i], ';'))
                {
                    semi = i;
                    break;
                }
            if (semi < 0)
                return 0;
            // f[semi] = "<last header field>;<first data field>"
            char *first = strchr(f[semi], ';') + 1;
            const char *d[40];
            int m = 0;
            d[m++] = first;
            for (int i = semi + 1; i < n && m < 40; i++)
                d[m++] = f[i];
            if (!strncmp(id, "#UNIHEADINGA", 12) || !strncmp(id, "#HEADINGA", 9))
                return parseHeadingA(d, m) ? 8 : 0;
            if (!strncmp(id, "#SLANTAPA", 9))
                return parseSlantA(d, m) ? 16 : 0;
        }
        return 0;
    }

    static double nmeaToDeg(const char *v, const char *hemi)
    {
        if (!v || !*v)
            return 0;
        double x = atof(v);
        int deg = (int)(x / 100);
        double d = deg + (x - deg * 100) / 60.0;
        if (hemi && (*hemi == 'S' || *hemi == 'W'))
            d = -d;
        return d;
    }

  private:
    static int split(char *line, char **f, int maxf)
    {
        int n = 0;
        f[n++] = line;
        for (char *p = line; *p && n < maxf; p++)
            if (*p == ',')
            {
                *p = 0;
                f[n++] = p + 1;
            }
        return n;
    }
    void parseTime(const char *t)
    {
        if (strlen(t) < 6)
            return;
        s.hour = (t[0] - '0') * 10 + (t[1] - '0');
        s.minute = (t[2] - '0') * 10 + (t[3] - '0');
        s.second = (t[4] - '0') * 10 + (t[5] - '0');
        s.millisecond = (t[6] == '.') ? (uint16_t)(atof(t + 6) * 1000 + 0.5) : 0;
    }
    bool parseGGA(char **f, int n)
    {
        if (n < 12)
            return false;
        parseTime(f[1]);
        s.quality = (uint8_t)atoi(f[6]);
        s.satellites = (uint8_t)atoi(f[7]);
        s.hdop = *f[8] ? (float)atof(f[8]) : 99;
        if (s.quality == 0 || !*f[2] || !*f[4])
        {
            s.ggaValid = false;
            return true;
        }
        s.latDeg = nmeaToDeg(f[2], f[3]);
        s.lonDeg = nmeaToDeg(f[4], f[5]);
        s.altMsl = atof(f[9]);
        s.geoidSep = atof(f[11]);
        s.ggaValid = true;
        s.ggaCount++;
        return true;
    }
    bool parseRMC(char **f, int n)
    {
        if (n < 10)
            return false;
        parseTime(f[1]);
        s.speedMps = (float)(atof(f[7]) * 0.514444);
        s.courseValid = *f[8] != 0;
        s.courseDeg = (float)atof(f[8]);
        if (strlen(f[9]) >= 6)
        {
            s.day = (f[9][0] - '0') * 10 + (f[9][1] - '0');
            s.month = (f[9][2] - '0') * 10 + (f[9][3] - '0');
            s.year = 2000 + (f[9][4] - '0') * 10 + (f[9][5] - '0');
        }
        s.rmcValid = (f[2][0] == 'A');
        return true;
    }
    bool parseGST(char **f, int n)
    {
        if (n < 9 || !*f[6] || !*f[7])
            return false;
        s.sigmaLat = (float)atof(f[6]);
        s.sigmaLon = (float)atof(f[7]);
        s.sigmaAlt = (float)atof(f[8]);
        s.gstValid = true;
        return true;
    }
    bool parseHDT(char **f, int n)
    {
        if (n < 2 || !*f[1])
            return false;
        // THS: mode field 2 must be A (autonomous) or D
        if (n >= 3 && strlen(f[0]) >= 6 && !strncmp(f[0] + 3, "THS", 3) && !(f[2][0] == 'A' || f[2][0] == 'D'))
            return false;
        s.headingDeg = (float)atof(f[1]);
        s.headingSigmaDeg = 1.0f; // not reported; conservative
        s.headingValid = true;
        s.headingCount++;
        return true;
    }
    bool parsePQTMTAR(char **f, int n)
    {
        // $PQTMTAR,1,time,quality,res,length,pitch,roll,heading,accPitch,accRoll,accHeading,usedSV
        if (n < 12 || !*f[8])
            return false;
        int q = atoi(f[3]);
        if (q != 4) // fixed heading only
            return false;
        s.baselineM = (float)atof(f[5]);
        s.headingDeg = (float)atof(f[8]);
        s.headingSigmaDeg = *f[11] ? (float)atof(f[11]) : 1.0f;
        s.headingValid = true;
        s.headingCount++;
        return true;
    }
    bool parseHeadingA(const char **d, int m)
    {
        // sol stat, pos type, length, heading, pitch, reserved, hdg std dev, ...
        if (m < 7)
            return false;
        if (strcmp(d[0], "SOL_COMPUTED") != 0 || strstr(d[1], "NARROW_INT") == nullptr)
            return false;
        s.baselineM = (float)atof(d[2]);
        s.headingDeg = (float)atof(d[3]);
        s.headingSigmaDeg = (float)atof(d[6]);
        if (s.headingSigmaDeg <= 0)
            s.headingSigmaDeg = 0.5f;
        s.headingValid = true;
        s.headingCount++;
        return true;
    }
    bool parseSlantA(const char **d, int m)
    {
        // ValidFlag, res, week, towMs, lat, lon, hgt, latStd, lonStd, hgtStd, slant angle, slant azimuth
        if (m < 12)
            return false;
        s.slantValid = atoi(d[0]) == 1;
        if (!s.slantValid)
            return true;
        s.slantLat = atof(d[4]);
        s.slantLon = atof(d[5]);
        s.slantHgt = atof(d[6]);
        s.slantAngleDeg = (float)atof(d[10]);
        s.slantAzimuthDeg = (float)atof(d[11]);
        s.slantCount++;
        return true;
    }
};

} // namespace diytilt

#endif // DIY_NMEA_TAP_H
