// Host tests for DiyRtkCore/src/ImuParsers.h using the documented example frames.
#include "ImuParsers.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace diytilt;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
static bool near(float a, float b, float t) { return fabsf(a - b) < t; }

int main()
{
    // CRC-16/XMODEM check value
    const uint8_t s[] = "123456789";
    CHECK(HipnucParser::crc16(0, s, 9) == 0x31C3);

    // BNO08x RVC example from the BNO08X datasheet v1.17 §1.2.5.2
    const uint8_t rvc[] = {0xAA, 0xAA, 0xDE, 0x01, 0x00, 0x92, 0xFF, 0x25, 0x08, 0x8D, 0xFE, 0xEC, 0xFF, 0xD1, 0x03, 0x00, 0x00, 0x00, 0xE7};
    BnoRvcParser bno; ImuSample smp; bool got = false;
    for (uint8_t b : rvc) got |= bno.feed(b, smp);
    CHECK(got);
    CHECK(near(smp.yaw, 0.01f, 1e-3f)); CHECK(near(smp.pitch, -1.10f, 1e-3f)); CHECK(near(smp.roll, 20.85f, 1e-3f));
    CHECK(near(smp.accel[0], -0.371f * 9.80665f, 1e-3f)); CHECK(near(smp.accel[2], 0.977f * 9.80665f, 1e-3f));

    // Hipnuc HI91 synthetic frame
    std::vector<uint8_t> p(76, 0); p[0] = 0x91;
    float acc[3] = {0.01f, -0.02f, 1.0f}, gyr[3] = {1.5f, 0, -2.0f}, eul[3] = {3, 4, 5};
    memcpy(&p[12], acc, 12); memcpy(&p[24], gyr, 12); memcpy(&p[48], eul, 12);
    std::vector<uint8_t> f = {0x5A, 0xA5, 76, 0};
    uint16_t crc = HipnucParser::crc16(HipnucParser::crc16(0, f.data(), 4), p.data(), 76);
    f.push_back(crc & 0xFF); f.push_back(crc >> 8); f.insert(f.end(), p.begin(), p.end());
    HipnucParser hp; got = false;
    for (int i = 0; i < 3; i++) hp.feed(0x00, smp); // junk
    for (uint8_t b : f) got |= hp.feed(b, smp);
    CHECK(got); CHECK(near(smp.accel[2], 9.80665f, 1e-4f)); CHECK(near(smp.gyro[0], 1.5f * 0.0174533f, 1e-5f)); CHECK(near(smp.yaw, 5, 1e-5f));
    f[20] ^= 1; got = false; for (uint8_t b : f) got |= hp.feed(b, smp); CHECK(!got); // corrupted payload rejected

    // WitMotion: accel (0,0,1g), gyro (0,0,10 dps), angle (roll 10, pitch -5, yaw 90)
    auto wit = [](uint8_t type, int16_t a, int16_t b, int16_t c) {
        std::vector<uint8_t> v = {0x55, type, (uint8_t)a, (uint8_t)(a >> 8), (uint8_t)b, (uint8_t)(b >> 8), (uint8_t)c, (uint8_t)(c >> 8), 0, 0};
        uint8_t sum = 0; for (auto x : v) sum += x; v.push_back(sum); return v; };
    WitMotionParser wp; got = false;
    std::vector<uint8_t> st;
    for (auto &fr : {wit(0x51, 0, 0, 2048), wit(0x52, 0, 0, (int16_t)(10.0f / 2000 * 32768)), wit(0x53, (int16_t)(10.0f / 180 * 32768), (int16_t)(-5.0f / 180 * 32768), 16384)})
        st.insert(st.end(), fr.begin(), fr.end());
    for (uint8_t b : st) got |= wp.feed(b, smp);
    CHECK(got); CHECK(smp.hasAccel && smp.hasGyro); CHECK(near(smp.accel[2], 9.80665f, 1e-3f)); CHECK(near(smp.roll, 10, 0.01f)); CHECK(near(smp.yaw, 90, 0.01f));

    printf(fails ? "%d parser checks FAILED\n" : "all parser checks passed\n", fails);
    return fails ? 1 : 0;
}
