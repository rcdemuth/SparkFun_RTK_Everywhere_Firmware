// Host tests for DiyRtkCore/src/ImuI2c.h with a fake register-file bus.
#include "ImuI2c.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>
using namespace diytilt;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
struct FakeBus : I2cBus {
    uint8_t dev = 0; std::map<int, uint8_t> regs; std::vector<std::pair<int, int>> writes; // (reg, value)
    std::vector<std::vector<uint8_t>> rawWrites; std::vector<uint8_t> shtp; size_t shtpPos = 0; uint32_t t = 0;
    bool writeReg(uint8_t a, uint8_t r, uint8_t v) override { if (a != dev) return false; writes.push_back({r, v}); regs[r] = v; return true; }
    bool readRegs(uint8_t a, uint8_t r, uint8_t *d, uint8_t n) override { if (a != dev) return false; for (int i = 0; i < n; i++) d[i] = regs.count(r + i) ? regs[r + i] : 0; return true; }
    bool writeRaw(uint8_t a, const uint8_t *d, size_t n) override { if (a != dev) return false; rawWrites.emplace_back(d, d + n); return true; }
    size_t readRaw(uint8_t a, uint8_t *d, size_t n) override {
        if (a != dev) return 0;
        // SHTP: every read starts with a header for what is left of the current packet
        size_t left = shtp.size() > shtpPos ? shtp.size() - shtpPos : 0;
        uint16_t len = left ? (uint16_t)(left + 4) : 0; uint8_t hdr[4] = {(uint8_t)(len & 0xFF), (uint8_t)(len >> 8), 3, 0};
        if (shtpPos > 0 && left) hdr[1] |= 0x80; // continuation
        for (size_t i = 0; i < n; i++) d[i] = i < 4 ? hdr[i] : (shtpPos + i - 4 < shtp.size() ? shtp[shtpPos + i - 4] : 0);
        if (n > 4) { shtpPos += n - 4; if (shtpPos >= shtp.size()) { shtp.clear(); shtpPos = 0; } }
        return n;
    }
    size_t maxRead() const override { return 16; }
    void delayMs(uint32_t ms) override { t += ms; }
    uint32_t millis() override { return t += 1; }
};
static void be(FakeBus &b, int reg, int16_t v) { b.regs[reg] = (uint8_t)(v >> 8); b.regs[reg + 1] = (uint8_t)(v & 0xFF); }
static void le(FakeBus &b, int reg, int16_t v) { b.regs[reg] = (uint8_t)(v & 0xFF); b.regs[reg + 1] = (uint8_t)(v >> 8); }
int main()
{
    const float g = 9.80665f, d2r = 0.017453292519943295f; ImuSample s; I2cImu imu;
    { // ISM330DHCX at 0x6B: same writes as DiyTilt.ino
        FakeBus b; b.dev = 0x6B; b.regs[0x0F] = 0x6B;
        CHECK(imu.begin(DIY_IMU_ISM330DHCX, b) && imu.i2cAddress() == 0x6B);
        CHECK((b.writes == std::vector<std::pair<int, int>>{{0x12, 0x01}, {0x12, 0x44}, {0x10, 0x48}, {0x11, 0x40}}));
        le(b, 0x22, 1000); le(b, 0x2C, 8197); // gyro x 1000 LSB = 8.75 dps, accel z 8197 LSB = 1.000 g
        CHECK(imu.read(s) && fabsf(s.gyro[0] - 8.75f * d2r) < 1e-5f && fabsf(s.accel[2] - 8197 * 0.000122f * g) < 1e-4f);
    }
    { // LSM6DSV16X wrong part -> not found
        FakeBus b; b.dev = 0x6A; b.regs[0x0F] = 0x6C; CHECK(!imu.begin(DIY_IMU_LSM6DSV16X, b));
    }
    { // ICM-42688-P: writes from DiyTilt.ino, big-endian data
        FakeBus b; b.dev = 0x68; b.regs[0x75] = 0x47;
        CHECK(imu.begin(DIY_IMU_ICM42688, b));
        CHECK((b.writes == std::vector<std::pair<int, int>>{{0x76, 0x00}, {0x11, 0x01}, {0x4F, 0x68}, {0x50, 0x48}, {0x4E, 0x0F}}));
        be(b, 0x1F + 4, 8192); be(b, 0x25, -131);
        CHECK(imu.read(s) && fabsf(s.accel[2] - g) < 1e-4f && fabsf(s.gyro[0] + d2r) < 1e-6f);
    }
    { // ICM-20948 at 0x69
        FakeBus b; b.dev = 0x69; b.regs[0x00] = 0xEA;
        CHECK(imu.begin(DIY_IMU_ICM20948, b) && imu.i2cAddress() == 0x69);
        bool sawGyroCfg = false, sawAccCfg = false;
        for (auto &w : b.writes) { if (w.first == 0x01 && w.second == 0x19) sawGyroCfg = true; if (w.first == 0x14 && w.second == 0x1B) sawAccCfg = true; }
        CHECK(sawGyroCfg && sawAccCfg && b.writes.back() == std::make_pair(0x7F, 0x00));
        b.regs[0x00] = 0; be(b, 0x2D + 4, -8192); be(b, 0x33 + 2, 262); // accel z -1 g, gyro y 2 dps
        CHECK(imu.read(s) && fabsf(s.accel[2] + g) < 1e-4f && fabsf(s.gyro[1] - 2 * d2r) < 1e-5f);
    }
    { // MPU-9250 (0x71) gets ACCEL_CONFIG2; MPU-6050 (0x68) does not
        FakeBus b; b.dev = 0x68; b.regs[0x75] = 0x71; CHECK(imu.begin(DIY_IMU_MPU6050, b));
        bool c2 = false; for (auto &w : b.writes) if (w.first == 0x1D) c2 = true; CHECK(c2);
        FakeBus b2; b2.dev = 0x68; b2.regs[0x75] = 0x68; CHECK(imu.begin(DIY_IMU_MPU6050, b2));
        c2 = false; for (auto &w : b2.writes) if (w.first == 0x1D) c2 = true; CHECK(!c2);
        be(b2, 0x3B, 4096); be(b2, 0x43 + 4, 131); // accel x 0.5 g, gyro z 1 dps (temp in between)
        CHECK(imu.read(s) && fabsf(s.accel[0] - 0.5f * g) < 1e-4f && fabsf(s.gyro[2] - d2r) < 1e-6f);
    }
    { // BNO08x: Set Feature frame matches the datasheet example layout (accel every 60 ms)
        uint8_t f[21]; I2cImu::bnoSetFeature(f, 7, 0x01, 60000);
        std::vector<uint8_t> ex = {0x15, 0x00, 0x02, 0x07, 0xFD, 0x01, 0x00, 0x00, 0x00, 0x60, 0xEA, 0x00, 0x00, 0, 0, 0, 0, 0, 0, 0, 0};
        CHECK(std::vector<uint8_t>(f, f + 21) == ex);
        FakeBus b; b.dev = 0x4B;
        CHECK(imu.begin(DIY_IMU_BNO08X_I2C, b) && imu.i2cAddress() == 0x4B && b.rawWrites.size() == 3);
        CHECK(b.rawWrites.size() == 3 && b.rawWrites[1][5] == 0x01 && b.rawWrites[1][3] == 1 && b.rawWrites[1][9] == 0x10 && b.rawWrites[1][10] == 0x27);
        // Channel 3 payload: timebase, accel (0, 0, 9.80665 * 256), gyro (0.5 rad/s * 512 on x), game RV identity
        b.shtp = {0xFB, 1, 0, 0, 0,
                  0x01, 1, 3, 0, 0, 0, 0, 0, (uint8_t)(2510 & 0xFF), (uint8_t)(2510 >> 8),
                  0x02, 1, 3, 0, 0, 1, 0, 0, 0, 0,
                  0x08, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0x00, 0x40};
        b.shtp[25 + 10] = 0x00; b.shtp[25 + 11] = 0x40;
        CHECK(imu.read(s) && s.hasGyro && s.hasAccel);
        CHECK(fabsf(s.accel[2] - 2510 / 256.0f) < 1e-4f && fabsf(s.gyro[0] - 256 / 512.0f) < 1e-6f);
    }
    printf(fails ? "%d I2C IMU checks FAILED\n" : "all I2C IMU checks passed\n", fails);
    return fails ? 1 : 0;
}
