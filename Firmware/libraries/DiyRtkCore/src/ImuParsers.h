/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  ImuParsers.h  (DIY builder fork)

  Byte-stream parsers for low-cost UART IMUs. Pure C++ for host testing.
  Frame formats and scaling: docs/hardware/IMU_DRIVER_FACTS.md (sources: Hipnuc SDK hipnuc/products
  2026-12-22, WitMotion standard protocol, CEVA BNO08X datasheet v1.17 §1.2.5, Yesense vendor decoder).
  Each parser returns true when a complete, checksum-valid frame produced a new sample.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef DIY_IMU_PARSERS_H
#define DIY_IMU_PARSERS_H

#include <stdint.h>
#include <string.h>

namespace diytilt
{

struct ImuSample
{
    bool hasGyro;
    bool hasAccel;
    bool hasEuler;
    float gyro[3];  // rad/s, sensor frame
    float accel[3]; // m/s^2, sensor frame (specific force)
    float roll, pitch, yaw; // degrees, sensor's own convention (see notes per parser)
    uint16_t status;
};

static inline float rdF32(const uint8_t *p)
{
    float f;
    memcpy(&f, p, 4);
    return f;
}
static inline int16_t rdI16(const uint8_t *p)
{
    return (int16_t)(p[0] | (p[1] << 8));
}
static inline int32_t rdI32(const uint8_t *p)
{
    return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

//----------------------------------------
// Hipnuc HI91 (CH010/CH040/HI12/HI13...): 5A A5 len16 crc16 payload(76, tag 0x91)
// CRC-16/XMODEM over bytes 0-3 then the payload. Default 115200, 100 Hz.
//----------------------------------------
class HipnucParser
{
  public:
    static uint16_t crc16(uint16_t crc, const uint8_t *d, int n)
    {
        for (int i = 0; i < n; i++)
        {
            crc ^= (uint16_t)d[i] << 8;
            for (int b = 0; b < 8; b++)
                crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
        return crc;
    }
    bool feed(uint8_t c, ImuSample &out)
    {
        if (n == 0 && c != 0x5A)
            return false;
        if (n == 1 && c != 0xA5)
        {
            n = (c == 0x5A) ? 1 : 0;
            return false;
        }
        buf[n++] = c;
        if (n == 4)
        {
            len = buf[2] | (buf[3] << 8);
            if (len != 76) // HI91 only (the SDK rejects any other length)
            {
                n = 0;
                return false;
            }
        }
        if (n >= 6 && n == 6 + len)
        {
            n = 0;
            uint16_t crc = crc16(crc16(0, buf, 4), buf + 6, len);
            if (crc != (uint16_t)(buf[4] | (buf[5] << 8)) || buf[6] != 0x91)
                return false;
            const uint8_t *p = buf + 6;
            const float d2r = 0.017453292519943295f;
            memset(&out, 0, sizeof(out));
            out.status = (uint16_t)(p[1] | (p[2] << 8));
            for (int i = 0; i < 3; i++)
            {
                out.accel[i] = rdF32(p + 12 + 4 * i) * 9.80665f; // g -> m/s^2
                out.gyro[i] = rdF32(p + 24 + 4 * i) * d2r;       // deg/s -> rad/s
            }
            out.roll = rdF32(p + 48);
            out.pitch = rdF32(p + 52);
            out.yaw = rdF32(p + 56);
            out.hasGyro = out.hasAccel = out.hasEuler = true;
            return true;
        }
        if (n >= (int)sizeof(buf))
            n = 0;
        return false;
    }

  private:
    uint8_t buf[6 + 76 + 2];
    int n = 0;
    int len = 0;
};

//----------------------------------------
// WitMotion standard protocol (HWT901B, WT901C, HWT905, WT61): 11-byte frames 0x55 TYPE d[8] SUM
// 0x51 accel raw/32768*16 g, 0x52 gyro raw/32768*2000 dps, 0x53 angle raw/32768*180 deg.
// A sample is emitted when the 0x53 angle frame completes a set.
//----------------------------------------
class WitMotionParser
{
  public:
    bool feed(uint8_t c, ImuSample &out)
    {
        if (n == 0 && c != 0x55)
            return false;
        buf[n++] = c;
        if (n < 11)
            return false;
        n = 0;
        uint8_t sum = 0;
        for (int i = 0; i < 10; i++)
            sum += buf[i];
        if (sum != buf[10])
            return false;
        const float d2r = 0.017453292519943295f;
        switch (buf[1])
        {
        case 0x51:
            for (int i = 0; i < 3; i++)
                acc[i] = rdI16(buf + 2 + 2 * i) / 32768.0f * 16.0f * 9.80665f;
            haveAcc = true;
            break;
        case 0x52:
            for (int i = 0; i < 3; i++)
                gyr[i] = rdI16(buf + 2 + 2 * i) / 32768.0f * 2000.0f * d2r;
            haveGyr = true;
            break;
        case 0x53:
            memset(&out, 0, sizeof(out));
            out.roll = rdI16(buf + 2) / 32768.0f * 180.0f;
            out.pitch = rdI16(buf + 4) / 32768.0f * 180.0f;
            out.yaw = rdI16(buf + 6) / 32768.0f * 180.0f;
            out.hasEuler = true;
            if (haveAcc)
            {
                memcpy(out.accel, acc, sizeof(acc));
                out.hasAccel = true;
            }
            if (haveGyr)
            {
                memcpy(out.gyro, gyr, sizeof(gyr));
                out.hasGyro = true;
            }
            haveAcc = haveGyr = false;
            return true;
        default:
            break;
        }
        return false;
    }
    // Configuration frames (unlock, then write, then save; within 10 s)
    static const uint8_t *unlock() { static const uint8_t f[5] = {0xFF, 0xAA, 0x69, 0x88, 0xB5}; return f; }
    static const uint8_t *rate100Hz() { static const uint8_t f[5] = {0xFF, 0xAA, 0x03, 0x09, 0x00}; return f; }
    static const uint8_t *contentAccGyroAngle() { static const uint8_t f[5] = {0xFF, 0xAA, 0x02, 0x0E, 0x00}; return f; }
    static const uint8_t *baud115200() { static const uint8_t f[5] = {0xFF, 0xAA, 0x04, 0x06, 0x00}; return f; }
    static const uint8_t *save() { static const uint8_t f[5] = {0xFF, 0xAA, 0x00, 0x00, 0x00}; return f; }

  private:
    uint8_t buf[11];
    int n = 0;
    float acc[3] = {0}, gyr[3] = {0};
    bool haveAcc = false, haveGyr = false;
};

//----------------------------------------
// CEVA BNO085/BNO086 UART-RVC (PS1=0, PS0=1): AA AA idx yaw pitch roll ax ay az (i16) MI MR res sum
// 0.01 deg, mg. 115200, 100 Hz. No gyro: the glue code differentiates attitude.
//----------------------------------------
class BnoRvcParser
{
  public:
    bool feed(uint8_t c, ImuSample &out)
    {
        if (n < 2)
        {
            if (c == 0xAA)
                buf[n++] = c;
            else
                n = 0;
            return false;
        }
        if (n == 2 && c == 0xAA)
            return false; // extra header byte, stay aligned
        buf[n++] = c;
        if (n < 19)
            return false;
        n = 0;
        uint8_t sum = 0;
        for (int i = 2; i < 18; i++)
            sum += buf[i];
        if (sum != buf[18])
            return false;
        memset(&out, 0, sizeof(out));
        out.yaw = rdI16(buf + 3) * 0.01f;
        out.pitch = rdI16(buf + 5) * 0.01f;
        out.roll = rdI16(buf + 7) * 0.01f;
        for (int i = 0; i < 3; i++)
            out.accel[i] = rdI16(buf + 9 + 2 * i) * 0.001f * 9.80665f;
        out.hasEuler = out.hasAccel = true;
        return true;
    }

  private:
    uint8_t buf[19];
    int n = 0;
};

//----------------------------------------
// Yesense (YIS130/YIS100): 59 53 tid16 len8 payload ck1 ck2, payload = {id, len, data} records.
// From the vendor decoder (no public manual): 0x10 accel, 0x20 gyro (int32 * 1e-6), 0x40 euler
// pitch, roll, yaw (* 1e-6 deg). Units UNVERIFIED: treat as experimental.
//----------------------------------------
class YesenseParser
{
  public:
    bool feed(uint8_t c, ImuSample &out)
    {
        if (n == 0 && c != 0x59)
            return false;
        if (n == 1 && c != 0x53)
        {
            n = (c == 0x59) ? 1 : 0;
            return false;
        }
        buf[n++] = c;
        if (n == 5)
            len = buf[4];
        if (n >= 5 && n == 5 + len + 2)
        {
            n = 0;
            uint8_t a = 0, b = 0;
            for (int i = 2; i < 5 + len; i++)
            {
                a += buf[i];
                b += a;
            }
            if (a != buf[5 + len] || b != buf[6 + len])
                return false;
            memset(&out, 0, sizeof(out));
            const float d2r = 0.017453292519943295f;
            int p = 5;
            while (p + 2 <= 5 + len)
            {
                uint8_t id = buf[p], l = buf[p + 1];
                const uint8_t *d = buf + p + 2;
                if (p + 2 + l > 5 + len)
                    break;
                if (id == 0x10 && l == 12)
                {
                    for (int i = 0; i < 3; i++)
                        out.accel[i] = rdI32(d + 4 * i) * 1e-6f;
                    out.hasAccel = true;
                }
                else if (id == 0x20 && l == 12)
                {
                    for (int i = 0; i < 3; i++)
                        out.gyro[i] = rdI32(d + 4 * i) * 1e-6f * d2r;
                    out.hasGyro = true;
                }
                else if (id == 0x40 && l == 12)
                {
                    out.pitch = rdI32(d) * 1e-6f;
                    out.roll = rdI32(d + 4) * 1e-6f;
                    out.yaw = rdI32(d + 8) * 1e-6f;
                    out.hasEuler = true;
                }
                p += 2 + l;
            }
            return out.hasAccel || out.hasGyro || out.hasEuler;
        }
        if (n >= (int)sizeof(buf))
            n = 0;
        return false;
    }

  private:
    uint8_t buf[5 + 255 + 2];
    int n = 0;
    int len = 0;
};

} // namespace diytilt

#endif // DIY_IMU_PARSERS_H
