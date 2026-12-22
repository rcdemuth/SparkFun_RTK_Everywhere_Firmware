// Host simulation test for Firmware/RTK_Everywhere/src/DiyTilt/PoleTiltEkf.h
// Build: g++ -O2 -std=c++17 -I../../Firmware/RTK_Everywhere/src/DiyTilt test_ekf.cpp -o test_ekf && ./test_ekf
// Simulates a 2 m pole with the tip planted on a known mark, a cheap IMU (bias + noise) and 10 Hz RTK
// with 1 cm noise. The pole is held still, rocked about two axes, then held at a steady tilt.
// Pass: attitude-induced tip error < 2 cm and total horizontal tip error < 4 cm (includes 1 cm RTK noise)
// at the end, for every true yaw, tilt and tilt azimuth tested.
#include "PoleTiltEkf.h"
#include <cstdio>
#include <random>
using namespace diytilt;

struct Result { double horizErr; double vertErr; bool valid; float yawErrDeg; double leverErr; };

static Result run(float trueYawDeg, float holdTiltDeg, float holdAzDeg, unsigned seed, bool verbose)
{
    std::mt19937 rng(seed);
    std::normal_distribution<float> n01(0, 1);
    const float L = 2.0f, dt = 0.01f;
    const double lat0 = 38.35, lon0 = -81.63, h0 = 200.0;
    LocalFrame truth; truth.init(lat0, lon0, h0);
    PoleTiltEkf ekf; ekf.setLever(L);
    Vec3 gyroBias = v3(0.8f * kDegToRad, -0.5f * kDegToRad, 0.6f * kDegToRad); // ~1 deg/s ZRO, typical cheap MEMS
    Vec3 accBias = v3(0.05f, -0.04f, 0.03f);                                  // ~5 mg
    Vec3 tip = v3(0, 0, 0);
    float yaw0 = trueYawDeg * kDegToRad;
    float T = 30.0f;
    float rollPrev = 0, pitchPrev = 0;
    Quat qPrev = qFromEuler(0, 0, yaw0);
    Mat3 Clast = qToMat(qPrev);
    for (int k = 0; k * dt < T; k++) {
        float t = k * dt;
        float roll = 0, pitch = 0;
        if (t > 3 && t < 9) { roll = 0; pitch = 10 * kDegToRad * sinf(2 * 3.14159f * 0.5f * (t - 3)); }            // rock fore/aft
        else if (t >= 9 && t < 15) { roll = 10 * kDegToRad * sinf(2 * 3.14159f * 0.5f * (t - 9)); pitch = 0; }     // rotate 90, rock
        else if (t >= 15) {                                                                                       // smooth move to hold tilt
            float a = fminf(1.0f, (t - 15) / 3.0f);
            float az = holdAzDeg * kDegToRad - yaw0;
            pitch = a * holdTiltDeg * kDegToRad * cosf(az);
            roll = -a * holdTiltDeg * kDegToRad * sinf(az);
        }
        Quat qt = qFromEuler(roll, pitch, yaw0);
        // Body rate from successive attitudes
        Quat dq = qmul(Quat{qPrev.w, -qPrev.x, -qPrev.y, -qPrev.z}, qt);
        Vec3 omega = scale(v3(dq.x, dq.y, dq.z), 2.0f / dt);
        qPrev = qt;
        Mat3 C = qToMat(qt);
        Clast = C;
        // Specific force: antenna acceleration is small, ignore lever accel except gravity
        Vec3 f = mulT(C, v3(0, 0, -kGravity));
        Vec3 om = add(add(omega, gyroBias), v3(n01(rng) * 0.002f, n01(rng) * 0.002f, n01(rng) * 0.002f));
        Vec3 fm = add(add(f, accBias), v3(n01(rng) * 0.02f, n01(rng) * 0.02f, n01(rng) * 0.02f));
        ekf.imuUpdate(om, fm, dt);
        if (k % 10 == 0 && t > 0.5f) {
            Vec3 rA = add(tip, mul(C, v3(0, 0, -L)));
            rA = add(rA, v3(n01(rng) * 0.01f, n01(rng) * 0.01f, n01(rng) * 0.02f));
            double la, lo, h; truth.fromNed(rA, la, lo, h);
            ekf.gnssUpdate(la, lo, h, 0.01f, 0.02f, true);
        }
        if (verbose && k % 200 == 0) {
            float r, p, y; ekf.euler(r, p, y);
            printf("t=%5.1f phase=%d tilt=%5.1f yaw=%6.1f (true %6.1f) yawSig=%5.2f valid=%d\n", t, ekf.getPhase(), ekf.tiltDeg(), y,
                   trueYawDeg, ekf.yawSigmaDeg(), ekf.tipValid());
        }
    }
    Result res;
    res.valid = ekf.tipValid();
    double la, lo, h; ekf.tipPosition(la, lo, h);
    Vec3 e = truth.toNed(la, lo, h);
    res.horizErr = sqrt(e.x * e.x + e.y * e.y);
    res.vertErr = fabs(e.z);
    float r, p, y; ekf.euler(r, p, y);
    Vec3 dl = sub(mul(qToMat(ekf.q), v3(0, 0, -L)), mul(Clast, v3(0, 0, -L)));
    res.leverErr = norm(dl); // attitude-induced tip error, excludes the receiver's own noise
    res.yawErrDeg = fabsf(wrapPi((y - trueYawDeg) * kDegToRad)) * kRadToDeg;
    return res;
}

int main()
{
    run(37, 20, 120, 1, true);
    int fails = 0, n = 0;
    double worst = 0;
    for (float yaw : {0.f, 37.f, 90.f, 181.f, 270.f, 333.f})
        for (float tilt : {5.f, 15.f, 25.f})
            for (float az : {0.f, 135.f, 250.f}) {
                Result r = run(yaw, tilt, az, (unsigned)(yaw * 7 + tilt * 13 + az), false);
                if (r.leverErr > worst) worst = r.leverErr;
                bool ok = r.valid && r.leverErr < 0.02 && r.horizErr < 0.04;
                n++;
                if (!ok) { fails++; printf("FAIL yaw=%.0f tilt=%.0f az=%.0f valid=%d herr=%.3f verr=%.3f yawErr=%.1f leverErr=%.3f\n", yaw, tilt, az, r.valid, r.horizErr, r.vertErr, r.yawErrDeg, r.leverErr); }
            }
    printf("%d/%d cases passed, worst attitude-induced tip error %.1f mm\n", n - fails, n, worst * 1000);
    return fails ? 1 : 0;
}
