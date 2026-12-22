/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  ImuI2c.h  (DIY builder fork, RTK Lite)

  Register-level I2C drivers for the tilt IMUs in DIY_IMU_TYPE_e, written against a tiny bus
  interface so the same code runs on ESP32, RP2040, nRF52840 and the host test
  (tools/tilt_host_test/test_imu_i2c.cpp). Output: diytilt::ImuSample in SI units, sensor frame.

  ST ISM330DHCX / ASM330LHHX / LSM6DSOX, ST LSM6DSV16X and TDK ICM-42688-P use exactly the
  register values of RTK Everywhere DiyTilt.ino (diyI2cImuBegin / diyI2cImuRead).
  Added for RTK Lite, values from research/proto2/IMU_MORE.md:
    TDK ICM-20948   DS-000189 Rev 1.3: WHO_AM_I 0xEA, banks via 0x7F, +-250 dps / +-4 g, DLPF 3,
                    ~102 Hz (GYRO_CONFIG_1 0x19, ACCEL_CONFIG 0x1B), big-endian burst from 0x2D
    MPU-6050/9250   RM-MPU-6000A Rev 4.0 / RM-MPU-9250A Rev 1.4: WHO_AM_I 0x68 / 0x71 (0x70 MPU-6500 and
                    0x73 MPU-9255 accepted too: UNVERIFIED), 100 Hz, DLPF 44/42 Hz, +-250 dps, +-4 g,
                    big-endian burst from 0x3B (accel, temp, gyro)
    BNO085/BNO086   BNO08X datasheet v1.17, SH-2 Rev 1.2, SHTP Rev 1.7: I2C 0x4A/0x4B, Set Feature 0xFD on
                    channel 2 for Accelerometer (0x01, Q8 m/s^2), Gyroscope Calibrated (0x02, Q9 rad/s)
                    and Game Rotation Vector (0x08, Q14) at 10 ms; reports on channel 3.
                    The bus must allow clock stretching. UNVERIFIED on hardware.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef DIY_IMU_I2C_H
#define DIY_IMU_I2C_H

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <initializer_list>
#include "DiyTypes.h"
#include "ImuParsers.h"

namespace diytilt
{

class I2cBus
{
  public:
    virtual bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) = 0;
    virtual bool readRegs(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t count) = 0;
    virtual bool writeRaw(uint8_t addr, const uint8_t *data, size_t count) = 0;
    virtual size_t readRaw(uint8_t addr, uint8_t *data, size_t count) = 0; // returns bytes read
    virtual size_t maxRead() const { return 32; }                         // largest single read
    virtual void delayMs(uint32_t ms) = 0;
    virtual uint32_t millis() = 0;
    virtual ~I2cBus() {}
};

static inline bool imuIsI2c(uint8_t type)
{
    return type == DIY_IMU_ISM330DHCX || type == DIY_IMU_LSM6DSV16X || type == DIY_IMU_ICM42688 ||
           type == DIY_IMU_ICM20948 || type == DIY_IMU_BNO08X_I2C || type == DIY_IMU_MPU6050;
}

static inline bool imuIsUart(uint8_t type)
{
    return type == DIY_IMU_HIPNUC || type == DIY_IMU_WITMOTION || type == DIY_IMU_BNO08X_RVC ||
           type == DIY_IMU_YESENSE;
}

class I2cImu
{
  public:
    uint8_t whoAmI = 0;

    bool begin(uint8_t imuType, I2cBus &b)
    {
        bus = &b;
        type = imuType;
        address = 0;
        switch (type)
        {
        case DIY_IMU_ISM330DHCX: // DS13012 Rev 7 §9: WHO_AM_I 0x6B (ISM330DHCX, ASM330LHHX), 0x6C (LSM6DSOX)
            if (!probe(0x6A, 0x0F, 0x6B, 0x6C) && !probe(0x6B, 0x0F, 0x6B, 0x6C))
                return false;
            wr(0x12, 0x01); // CTRL3_C software reset
            bus->delayMs(20);
            wr(0x12, 0x44); // BDU + IF_INC
            wr(0x10, 0x48); // CTRL1_XL 104 Hz, +-4 g
            wr(0x11, 0x40); // CTRL2_G 104 Hz, +-250 dps
            return true;
        case DIY_IMU_LSM6DSV16X: // DS13510 Rev 4 §9: WHO_AM_I 0x70
            if (!probe(0x6A, 0x0F, 0x70, 0) && !probe(0x6B, 0x0F, 0x70, 0))
                return false;
            wr(0x12, 0x01); // CTRL3 software reset
            bus->delayMs(20);
            wr(0x12, 0x44); // BDU + IF_INC
            wr(0x10, 0x06); // CTRL1 accel 120 Hz high performance
            wr(0x11, 0x06); // CTRL2 gyro 120 Hz high performance
            wr(0x15, 0x01); // CTRL6 +-250 dps
            wr(0x17, 0x01); // CTRL8 +-4 g
            return true;
        case DIY_IMU_ICM42688: // DS-000347 Rev 1.8 §14: WHO_AM_I (0x75) = 0x47
            if (!probe(0x68, 0x75, 0x47, 0) && !probe(0x69, 0x75, 0x47, 0))
                return false;
            wr(0x76, 0x00); // Bank 0
            wr(0x11, 0x01); // DEVICE_CONFIG soft reset
            bus->delayMs(5);
            wr(0x4F, 0x68); // GYRO_CONFIG0 +-250 dps, 100 Hz
            wr(0x50, 0x48); // ACCEL_CONFIG0 +-4 g, 100 Hz
            wr(0x4E, 0x0F); // PWR_MGMT0 gyro + accel low noise
            bus->delayMs(50);
            return true;
        case DIY_IMU_ICM20948: // DS-000189 Rev 1.3 §8-10
            for (uint8_t a : {(uint8_t)0x68, (uint8_t)0x69})
            {
                address = a;
                if (wr(0x7F, 0x00) && probe(a, 0x00, 0xEA, 0))
                    break;
                address = 0;
            }
            if (!address)
                return false;
            wr(0x06, 0x80); // PWR_MGMT_1 device reset
            bus->delayMs(100);
            wr(0x7F, 0x00);
            wr(0x06, 0x01); // PWR_MGMT_1 wake, CLKSEL 1 (auto / PLL)
            wr(0x07, 0x00); // PWR_MGMT_2 accel + gyro on
            wr(0x7F, 0x20); // Bank 2
            wr(0x01, 0x19); // GYRO_CONFIG_1 DLPFCFG 3 (51.2 Hz), +-250 dps, FCHOICE 1
            wr(0x00, 10);   // GYRO_SMPLRT_DIV 1125 / 11 = 102.3 Hz
            wr(0x14, 0x1B); // ACCEL_CONFIG DLPFCFG 3 (50.4 Hz), +-4 g, FCHOICE 1
            wr(0x10, 0x00); // ACCEL_SMPLRT_DIV_1
            wr(0x11, 0x0A); // ACCEL_SMPLRT_DIV_2 -> 102.3 Hz
            wr(0x7F, 0x00); // Bank 0
            return true;
        case DIY_IMU_MPU6050: // RM-MPU-6000A Rev 4.0, RM-MPU-9250A Rev 1.4
            if (!probe(0x68, 0x75, 0x68, 0x71) && !probe(0x69, 0x75, 0x68, 0x71) && !probe(0x68, 0x75, 0x70, 0x73) &&
                !probe(0x69, 0x75, 0x70, 0x73))
                return false;
            wr(0x6B, 0x80); // PWR_MGMT_1 device reset
            bus->delayMs(100);
            wr(0x6B, 0x01); // wake, CLKSEL 1 (PLL, X gyro)
            wr(0x1A, 0x03); // CONFIG DLPF 44/42 Hz (gyro rate 1 kHz)
            wr(0x19, 9);    // SMPLRT_DIV 1000 / 10 = 100 Hz
            wr(0x1B, 0x00); // GYRO_CONFIG +-250 dps (MPU-9250: FCHOICE_B 00 = DLPF in use)
            wr(0x1C, 0x08); // ACCEL_CONFIG +-4 g
            if (whoAmI != 0x68)
                wr(0x1D, 0x03); // MPU-6500/9250 ACCEL_CONFIG2 41 Hz
            return true;
        case DIY_IMU_BNO08X_I2C:
            return bnoBegin();
        default:
            return false;
        }
    }

    uint8_t i2cAddress() const
    {
        return address;
    }

    // Read one sample. For the register IMUs call at the output rate (100 Hz); for the BNO08x call
    // often, it returns true when an accel + gyro pair has arrived.
    bool read(ImuSample &s)
    {
        uint8_t b[14];
        memset(&s, 0, sizeof(s));
        const float d2r = 0.017453292519943295f;
        const float g = 9.80665f;
        switch (type)
        {
        case DIY_IMU_ICM42688:
            if (!bus->readRegs(address, 0x1F, b, 12)) // ACCEL_DATA_X1.. then GYRO_DATA, big-endian
                return false;
            for (int i = 0; i < 3; i++)
            {
                s.accel[i] = be16(b + 2 * i) / 8192.0f * g;
                s.gyro[i] = be16(b + 6 + 2 * i) / 131.0f * d2r;
            }
            break;
        case DIY_IMU_ISM330DHCX:
        case DIY_IMU_LSM6DSV16X:
            if (!bus->readRegs(address, 0x22, b, 12)) // OUTX_L_G.. then OUTX_L_A, little-endian
                return false;
            for (int i = 0; i < 3; i++)
            {
                s.gyro[i] = le16(b + 2 * i) * 0.00875f * d2r; // 8.75 mdps/LSB at +-250 dps
                s.accel[i] = le16(b + 6 + 2 * i) * 0.000122f * g; // 0.122 mg/LSB at +-4 g
            }
            break;
        case DIY_IMU_ICM20948:
            if (!bus->readRegs(address, 0x2D, b, 12)) // ACCEL_XOUT_H.. GYRO_ZOUT_L, big-endian
                return false;
            for (int i = 0; i < 3; i++)
            {
                s.accel[i] = be16(b + 2 * i) / 8192.0f * g;
                s.gyro[i] = be16(b + 6 + 2 * i) / 131.0f * d2r;
            }
            break;
        case DIY_IMU_MPU6050:
            if (!bus->readRegs(address, 0x3B, b, 14)) // accel, temp, gyro, big-endian
                return false;
            for (int i = 0; i < 3; i++)
            {
                s.accel[i] = be16(b + 2 * i) / 8192.0f * g;
                s.gyro[i] = be16(b + 8 + 2 * i) / 131.0f * d2r;
            }
            break;
        case DIY_IMU_BNO08X_I2C:
            return bnoRead(s);
        default:
            return false;
        }
        s.hasGyro = s.hasAccel = true;
        return true;
    }

    // --- BNO08x SH-2 over I2C, public for the host test ---
    // Decode one channel-3 SHTP payload (after the 4-byte header). Returns true if a sample completed.
    bool bnoDecode(const uint8_t *p, size_t n, ImuSample &out)
    {
        size_t i = 0;
        bool done = false;
        while (i < n)
        {
            uint8_t id = p[i];
            size_t len;
            switch (id)
            {
            case 0xFB: // Timebase reference
            case 0xFA: // Timestamp rebase
                len = 5;
                break;
            case 0x01: // Accelerometer, Q8 m/s^2
            case 0x02: // Gyroscope calibrated, Q9 rad/s
                len = 10;
                break;
            case 0x08: // Game rotation vector, Q14
                len = 12;
                break;
            default:
                return done; // Unknown report: its length is unknown, stop here
            }
            if (i + len > n)
                return done;
            const uint8_t *r = p + i;
            if (id == 0x01)
            {
                for (int k = 0; k < 3; k++)
                    bnoAcc[k] = le16(r + 4 + 2 * k) / 256.0f;
                bnoHaveAcc = true;
            }
            else if (id == 0x02)
            {
                for (int k = 0; k < 3; k++)
                    bnoGyr[k] = le16(r + 4 + 2 * k) / 512.0f;
                bnoHaveGyr = true;
            }
            else if (id == 0x08)
            {
                float qi = le16(r + 4) / 16384.0f, qj = le16(r + 6) / 16384.0f, qk = le16(r + 8) / 16384.0f,
                      qr = le16(r + 10) / 16384.0f;
                // ZYX Euler from the quaternion (sensor's own frame)
                bnoRoll = atan2f(2 * (qr * qi + qj * qk), 1 - 2 * (qi * qi + qj * qj)) * 57.29578f;
                float sp = 2 * (qr * qj - qk * qi);
                bnoPitch = asinf(sp > 1 ? 1 : (sp < -1 ? -1 : sp)) * 57.29578f;
                bnoYaw = atan2f(2 * (qr * qk + qi * qj), 1 - 2 * (qj * qj + qk * qk)) * 57.29578f;
                bnoHaveEuler = true;
            }
            if (bnoHaveAcc && bnoHaveGyr)
            {
                memset(&out, 0, sizeof(out));
                memcpy(out.accel, bnoAcc, sizeof(bnoAcc));
                memcpy(out.gyro, bnoGyr, sizeof(bnoGyr));
                out.hasAccel = out.hasGyro = true;
                if (bnoHaveEuler)
                {
                    out.roll = bnoRoll, out.pitch = bnoPitch, out.yaw = bnoYaw;
                    out.hasEuler = true;
                }
                bnoHaveAcc = bnoHaveGyr = false;
                done = true;
            }
            i += len;
        }
        return done;
    }

    // Set Feature command (SH-2 §6.5.4) with its SHTP header, 21 bytes
    static size_t bnoSetFeature(uint8_t *out, uint8_t seq, uint8_t reportId, uint32_t intervalUs)
    {
        memset(out, 0, 21);
        out[0] = 21;
        out[1] = 0;
        out[2] = 2; // channel 2: SH-2 control
        out[3] = seq;
        out[4] = 0xFD;
        out[5] = reportId;
        out[9] = intervalUs & 0xFF;
        out[10] = (intervalUs >> 8) & 0xFF;
        out[11] = (intervalUs >> 16) & 0xFF;
        out[12] = (intervalUs >> 24) & 0xFF;
        return 21;
    }

  private:
    I2cBus *bus = nullptr;
    uint8_t type = 0;
    uint8_t address = 0;
    // BNO08x state
    uint8_t bnoSeq[6] = {0};
    float bnoAcc[3] = {0}, bnoGyr[3] = {0};
    float bnoRoll = 0, bnoPitch = 0, bnoYaw = 0;
    bool bnoHaveAcc = false, bnoHaveGyr = false, bnoHaveEuler = false;
    uint8_t pkt[300];

    static int16_t be16(const uint8_t *p)
    {
        return (int16_t)((p[0] << 8) | p[1]);
    }
    static int16_t le16(const uint8_t *p)
    {
        return (int16_t)(p[0] | (p[1] << 8));
    }
    bool wr(uint8_t reg, uint8_t value)
    {
        return bus->writeReg(address, reg, value);
    }
    bool probe(uint8_t addr, uint8_t whoReg, uint8_t whoValue, uint8_t whoValue2)
    {
        address = addr;
        uint8_t who = 0;
        if (!bus->readRegs(addr, whoReg, &who, 1))
            return false;
        whoAmI = who;
        return (who == whoValue) || (whoValue2 && who == whoValue2);
    }

    // Read one SHTP packet. Returns payload length (0 = nothing), channel in ch.
    size_t bnoReadPacket(uint8_t &ch)
    {
        uint8_t hdr[4];
        if (bus->readRaw(address, hdr, 4) != 4)
            return 0;
        size_t total = (size_t)((hdr[0] | (hdr[1] << 8)) & 0x7FFF);
        if (total <= 4 || total == 0x7FFF)
            return 0;
        ch = hdr[2];
        size_t payload = total - 4, got = 0;
        size_t chunkMax = bus->maxRead();
        if (chunkMax < 8)
            chunkMax = 8;
        uint8_t tmp[64];
        if (chunkMax > sizeof(tmp))
            chunkMax = sizeof(tmp);
        // Every read starts with a (continuation) header, then the next part of the payload
        while (got < payload)
        {
            size_t want = payload - got + 4;
            if (want > chunkMax)
                want = chunkMax;
            size_t r = bus->readRaw(address, tmp, want);
            if (r <= 4)
                break;
            for (size_t k = 4; k < r && got < payload; k++, got++)
                if (got < sizeof(pkt))
                    pkt[got] = tmp[k];
        }
        return got < sizeof(pkt) ? got : sizeof(pkt);
    }

    bool bnoBegin()
    {
        uint8_t hdr[4];
        address = 0;
        for (uint8_t a : {(uint8_t)0x4A, (uint8_t)0x4B})
            if (bus->readRaw(a, hdr, 4) == 4)
            {
                address = a;
                break;
            }
        if (!address)
            return false;
        // Drain the advertisement and the reset-complete message (datasheet: >= 94 ms after reset)
        uint32_t t0 = bus->millis();
        uint8_t ch;
        while (bus->millis() - t0 < 300)
        {
            if (!bnoReadPacket(ch))
                bus->delayMs(5);
        }
        uint8_t cmd[21];
        for (uint8_t id : {(uint8_t)0x08, (uint8_t)0x01, (uint8_t)0x02})
        {
            bnoSetFeature(cmd, bnoSeq[2]++, id, 10000);
            if (!bus->writeRaw(address, cmd, 21))
                return false;
            bus->delayMs(5);
        }
        whoAmI = address;
        return true;
    }

    bool bnoRead(ImuSample &s)
    {
        uint8_t ch = 0;
        for (int tries = 0; tries < 4; tries++)
        {
            size_t n = bnoReadPacket(ch);
            if (!n)
                return false;
            if (ch == 3 || ch == 4)
            {
                if (bnoDecode(pkt, n, s))
                    return true;
            }
        }
        return false;
    }
};

} // namespace diytilt

#endif // DIY_IMU_I2C_H
