/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  NmeaTipSplice.h  (DIY builder fork)

  Portable port of RTK Everywhere's nmeaApplyCompensation() / applyCompensationCommon()
  (Firmware/RTK_Everywhere/Tilt.ino): writes the tilt-compensated pole-tip position into the
  outgoing GGA / GNS / RMC / GLL before the NMEA leaves the MCU. Pure C++ for host testing
  (tools/tilt_host_test/test_splice.cpp) and for RTK Lite.

  Same rules as the full firmware:
    tip valid,   outputTipAltitude off: lat/lon = tip, altitude = tipHeightEll - undulation + pole
                                        (the altitude reads as if the pole were vertical, so the
                                        phone app can subtract the pole height as usual)
    tip valid,   outputTipAltitude on : lat/lon = tip, altitude = tipHeightEll - undulation
    tip invalid, outputTipAltitude on : lat/lon unchanged, altitude = altitude - pole
    tip invalid, outputTipAltitude off: sentence unchanged
    RMC and GLL (no altitude) only change while the tip is valid.
    GNS: if its undulation differs from the last GGA undulation by more than 0.1 m (another datum),
         the undulation is adjusted exactly as upstream does (upstream marks that formula TODO /
         not validated, it is kept so both firmwares output the same numbers).
    Lat/lon are written as DDMM.mmmmmmmm / DDDMM.mmmmmmmm and then truncated or zero-padded to the
    width of the receiver's own field, altitude as %0.4f fitted the same way, so the sentence keeps
    the receiver's precision and (normally) its length. The checksum is recomputed and the sentence
    ends in CR LF.
  Differences from upstream (deliberate, documented in docs/RTK_LITE.md):
    - The splice never truncates digits in front of the decimal point (upstream could turn "9" into
      "1" when 10.0000 was fitted into a one-character field); the sentence grows instead.
    - N/S and E/W follow the sign of the tip coordinate (upstream wrote |lat| and kept the receiver's
      hemisphere letter, which is only wrong within 2 m of the equator / prime meridian).
    - Heights are computed in double (upstream: float, about 0.1 mm resolution at 1600 m).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef DIY_NMEA_TIP_SPLICE_H
#define DIY_NMEA_TIP_SPLICE_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace diytilt
{

struct TipSpliceSettings
{
    bool outputTipAltitude = false; // RTK Everywhere settings.outputTipAltitude
    double poleLengthM = 0;         // (antennaHeight_mm + antennaPhaseCenter_mm) / 1000
};

// |deg| as DDMM.mmmmmmmm (degDigits 2) or DDDMM.mmmmmmmm (degDigits 3), rounded to 1e-8 minute first,
// same as coordinateConvertInput(COORDINATE_INPUT_TYPE_DDMM / _DDDMM) in System.ino
static inline void spliceFormatDdmm(double deg, int degDigits, char *out, size_t outSize)
{
    double magnitude = fabs(deg);
    const int64_t unitsPerMinute = 100000000LL;
    int64_t units = llround(magnitude * 60.0 * (double)unitsPerMinute);
    int degrees = (int)(units / (60 * unitsPerMinute));
    double minutes = (double)(units - (int64_t)degrees * 60 * unitsPerMinute) / (double)unitsPerMinute;
    snprintf(out, outSize, (degDigits == 2) ? "%02d%011.8f" : "%03d%011.8f", degrees, minutes);
}

class NmeaTipSplice
{
  public:
    float previousGGAUndulation = -9999.9999f; // Same sentinel as Tilt.ino

    // in: one complete sentence "$..*hh[\r\n]" of length len (need not be NUL terminated).
    // Returns the length of the new sentence written to out (NUL terminated), or 0 when the
    // sentence must be sent unchanged.
    int apply(const char *in, int len, char *out, int outSize, bool tipValid, double tipLat, double tipLon,
              double tipHeightEll, const TipSpliceSettings &cfg)
    {
        if (!tipValid && !cfg.outputTipAltitude)
            return 0;
        if (len < 7 || in[0] != '$' || outSize < 16)
            return 0;

        int latC, lonC, altC = -1, undC = -1;
        bool isGGA = false, isGNS = false;
        const char *t = in + 3;
        if (!strncmp(t, "GGA", 3))
        {
            latC = 2, lonC = 4, altC = 9, undC = 11;
            isGGA = true;
        }
        else if (!strncmp(t, "GNS", 3))
        {
            latC = 2, lonC = 4, altC = 9, undC = 10;
            isGNS = true;
        }
        else if (!strncmp(t, "RMC", 3))
        {
            if (!tipValid)
                return 0;
            latC = 3, lonC = 5;
        }
        else if (!strncmp(t, "GLL", 3))
        {
            if (!tipValid)
                return 0;
            latC = 1, lonC = 3;
        }
        else
            return 0;

        // Field k starts after comma k and stops at comma k + 1 (upstream's xxxStart / xxxStop)
        const int kMax = 16;
        int commaPos[kMax + 2];
        int commas = 0, star = -1;
        for (int i = 0; i < len && in[i]; i++)
        {
            if (in[i] == '*')
            {
                star = i;
                break;
            }
            if (in[i] == ',' && commas < kMax + 1)
                commaPos[++commas] = i; // commaPos[1] = first comma
        }
        int need = ((altC > 0) ? undC : lonC) + 1;
        if (star < 0 || commas < need)
            return 0; // upstream: "delineator not found"
        auto fStart = [&](int k) { return commaPos[k] + 1; };
        auto fStop = [&](int k) { return commaPos[k + 1]; };

        double altitude = 0, undulation = 0;
        char num[24];
        if (altC > 0)
        {
            altitude = fieldValue(in, fStart(altC), fStop(altC), num, sizeof(num));
            undulation = fieldValue(in, fStart(undC), fStop(undC), num, sizeof(num));
            if (isGGA)
                previousGGAUndulation = (float)undulation;
            const float undulationMismatchThreshold_m = 0.1f;
            if (previousGGAUndulation > -9900.0f && isGNS &&
                fabs(previousGGAUndulation - undulation) > undulationMismatchThreshold_m)
                undulation = undulation - (previousGGAUndulation - undulation); // upstream formula (TODO there)
        }

        Builder b(out, outSize);
        if (tipValid)
        {
            b.copy(in, 0, fStart(latC));
            spliceFormatDdmm(tipLat, 2, num, sizeof(num));
            b.fit(num, fStop(latC) - fStart(latC));
            copyWithHemisphere(b, in, fStop(latC), fStart(lonC), tipLat >= 0 ? 'N' : 'S', "NS");
            spliceFormatDdmm(tipLon, 3, num, sizeof(num));
            b.fit(num, fStop(lonC) - fStart(lonC));
        }
        else
            b.copy(in, 0, fStop(lonC));

        if (altC < 0)
        {
            if (tipValid)
                copyWithHemisphere(b, in, fStop(lonC), star, tipLon >= 0 ? 'E' : 'W', "EW");
            else
                b.copy(in, fStop(lonC), star);
        }
        else
        {
            if (tipValid)
                copyWithHemisphere(b, in, fStop(lonC), fStart(altC), tipLon >= 0 ? 'E' : 'W', "EW");
            else
                b.copy(in, fStop(lonC), fStart(altC));

            double newAltitude;
            if (tipValid)
                newAltitude = cfg.outputTipAltitude ? tipHeightEll - undulation
                                                    : tipHeightEll - undulation + cfg.poleLengthM;
            else
                newAltitude = altitude - cfg.poleLengthM; // outputTipAltitude must be on to get here
            snprintf(num, sizeof(num), "%0.4f", newAltitude);
            b.fit(num, fStop(altC) - fStart(altC));
            b.copy(in, fStop(altC), star);
        }
        return b.finish();
    }

  private:
    struct Builder
    {
        char *out;
        int size, n;
        bool ok;
        Builder(char *o, int s) : out(o), size(s), n(0), ok(true) {}
        void put(char c)
        {
            if (n < size - 8) // room for *hh\r\n\0
                out[n++] = c;
            else
                ok = false;
        }
        void copy(const char *in, int from, int to)
        {
            for (int i = from; i < to; i++)
                put(in[i]);
        }
        // Keep the receiver's field width: truncate or pad with '0' (upstream), but never cut the
        // integer part and never fill an empty field.
        void fit(const char *value, int width)
        {
            if (width <= 0)
                return;
            int len = (int)strlen(value);
            const char *dot = strchr(value, '.');
            int intLen = dot ? (int)(dot - value) : len;
            int w = width < intLen ? intLen : width;
            for (int i = 0; i < w; i++)
                put(i < len ? value[i] : '0');
        }
        int finish()
        {
            if (!ok)
                return 0;
            uint8_t cs = 0;
            for (int i = 1; i < n; i++)
                cs ^= (uint8_t)out[i];
            n += snprintf(out + n, size - n, "*%02X\r\n", cs);
            return n;
        }
    };

    // Copy in[from, to) and set the hemisphere letter that follows the coordinate
    static void copyWithHemisphere(Builder &b, const char *in, int from, int to, char letter, const char *pair)
    {
        // in[from] is the comma after the coordinate, in[from + 1] the hemisphere letter
        for (int i = from; i < to; i++)
        {
            char c = in[i];
            if (i == from + 1 && (c == pair[0] || c == pair[1]) && (i + 1 >= to || in[i + 1] == ','))
                c = letter;
            b.put(c);
        }
    }

    static double fieldValue(const char *in, int from, int to, char *tmp, size_t tmpSize)
    {
        int l = to - from;
        if (l < 0)
            l = 0;
        if (l > (int)tmpSize - 1)
            l = (int)tmpSize - 1;
        memcpy(tmp, in + from, l);
        tmp[l] = 0;
        return atof(tmp);
    }
};

} // namespace diytilt

#endif // DIY_NMEA_TIP_SPLICE_H
