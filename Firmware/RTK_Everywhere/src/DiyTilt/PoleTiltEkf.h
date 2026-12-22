/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  PoleTiltEkf.h  (DIY builder fork)

  GNSS + low-cost IMU fusion for survey-pole tilt compensation on the ESP32.
  Pure C++ (no Arduino), so it is unit tested on the host: tools/tilt_host_test.

  Frames
    NED local tangent frame anchored at the first RTK fix.
    Body: x forward (IMU mark), y right, z down the pole toward the tip.
    Antenna phase centre relative to the tip, body frame: l = [0, 0, -L],
    L = pole length + ARP-to-APC offset (same convention as RTK Everywhere's IM19 CLUB_VECTOR).

  Method (docs/TILT.md has the derivation and references)
    1. Static capture: pole held still -> gyro bias and roll/pitch from gravity.
    2. Coarse yaw ("rock to align"): with the tip planted, propagate attitude from the gyro with
       a provisional yaw of 0, predict the antenna track C'(t)*l and rotate it onto the RTK track.
       yaw = atan2(sum(d' x d), sum(d' . d)), the least-squares 2D rotation between the tracks
       (the alignment used by Wuhan University i2Nav and, in effect, the IM19 / UM981S).
    3. 12-state error-state EKF (Sola 2017): attitude error (3), tip position (3), gyro bias (3),
       accel bias (3). Updates: RTK antenna position through the lever arm (this keeps yaw
       observable while the pole moves), gravity (roll/pitch), optional dual-antenna heading,
       optional course-over-ground heading.
    4. Output: tip = antenna - C*l, only when RTK fixed, yaw converged and tilt <= limit.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef POLE_TILT_EKF_H
#define POLE_TILT_EKF_H

#include <math.h>
#include <stdint.h>
#include <string.h>

namespace diytilt
{

static const float kGravity = 9.80665f;
static const float kDegToRad = 0.017453292519943295f;
static const float kRadToDeg = 57.29577951308232f;

struct Vec3
{
    float x, y, z;
};
static inline Vec3 v3(float x, float y, float z)
{
    Vec3 v = {x, y, z};
    return v;
}
static inline Vec3 add(const Vec3 &a, const Vec3 &b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline Vec3 sub(const Vec3 &a, const Vec3 &b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline Vec3 scale(const Vec3 &a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float dot(const Vec3 &a, const Vec3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 cross(const Vec3 &a, const Vec3 &b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float norm(const Vec3 &a) { return sqrtf(dot(a, a)); }

struct Mat3
{
    float m[3][3];
};
static inline Vec3 mul(const Mat3 &A, const Vec3 &v)
{
    return v3(A.m[0][0] * v.x + A.m[0][1] * v.y + A.m[0][2] * v.z, A.m[1][0] * v.x + A.m[1][1] * v.y + A.m[1][2] * v.z,
              A.m[2][0] * v.x + A.m[2][1] * v.y + A.m[2][2] * v.z);
}
static inline Vec3 mulT(const Mat3 &A, const Vec3 &v)
{
    return v3(A.m[0][0] * v.x + A.m[1][0] * v.y + A.m[2][0] * v.z, A.m[0][1] * v.x + A.m[1][1] * v.y + A.m[2][1] * v.z,
              A.m[0][2] * v.x + A.m[1][2] * v.y + A.m[2][2] * v.z);
}
static inline Mat3 matMul(const Mat3 &A, const Mat3 &B)
{
    Mat3 C;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            C.m[i][j] = A.m[i][0] * B.m[0][j] + A.m[i][1] * B.m[1][j] + A.m[i][2] * B.m[2][j];
    return C;
}
static inline Mat3 skew(const Vec3 &v)
{
    Mat3 S = {{{0, -v.z, v.y}, {v.z, 0, -v.x}, {-v.y, v.x, 0}}};
    return S;
}

// Hamilton quaternion, q = q_b^n (rotates body vectors into NED)
struct Quat
{
    float w, x, y, z;
};
static inline Quat qmul(const Quat &a, const Quat &b)
{
    Quat r = {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
              a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
    return r;
}
static inline Quat qnormalize(Quat q)
{
    float n = sqrtf(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (n < 1e-9f)
    {
        Quat i = {1, 0, 0, 0};
        return i;
    }
    q.w /= n;
    q.x /= n;
    q.y /= n;
    q.z /= n;
    if (q.w < 0)
    {
        q.w = -q.w;
        q.x = -q.x;
        q.y = -q.y;
        q.z = -q.z;
    }
    return q;
}
static inline Quat qexp(const Vec3 &dtheta) // rotation vector -> quaternion
{
    float a = norm(dtheta);
    Quat q;
    if (a < 1e-8f)
    {
        q.w = 1;
        q.x = 0.5f * dtheta.x;
        q.y = 0.5f * dtheta.y;
        q.z = 0.5f * dtheta.z;
        return qnormalize(q);
    }
    float s = sinf(0.5f * a) / a;
    q.w = cosf(0.5f * a);
    q.x = dtheta.x * s;
    q.y = dtheta.y * s;
    q.z = dtheta.z * s;
    return q;
}
static inline Mat3 qToMat(const Quat &q)
{
    Mat3 C;
    float ww = q.w * q.w, xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    C.m[0][0] = ww + xx - yy - zz;
    C.m[0][1] = 2 * (q.x * q.y - q.w * q.z);
    C.m[0][2] = 2 * (q.x * q.z + q.w * q.y);
    C.m[1][0] = 2 * (q.x * q.y + q.w * q.z);
    C.m[1][1] = ww - xx + yy - zz;
    C.m[1][2] = 2 * (q.y * q.z - q.w * q.x);
    C.m[2][0] = 2 * (q.x * q.z - q.w * q.y);
    C.m[2][1] = 2 * (q.y * q.z + q.w * q.x);
    C.m[2][2] = ww - xx - yy + zz;
    return C;
}
// ZYX Euler (yaw, pitch, roll), radians
static inline Quat qFromEuler(float roll, float pitch, float yaw)
{
    float cr = cosf(roll * 0.5f), sr = sinf(roll * 0.5f);
    float cp = cosf(pitch * 0.5f), sp = sinf(pitch * 0.5f);
    float cy = cosf(yaw * 0.5f), sy = sinf(yaw * 0.5f);
    Quat q = {cr * cp * cy + sr * sp * sy, sr * cp * cy - cr * sp * sy, cr * sp * cy + sr * cp * sy,
              cr * cp * sy - sr * sp * cy};
    return q;
}
static inline void qToEuler(const Quat &q, float &roll, float &pitch, float &yaw)
{
    Mat3 C = qToMat(q);
    roll = atan2f(C.m[2][1], C.m[2][2]);
    float s = -C.m[2][0];
    if (s > 1)
        s = 1;
    if (s < -1)
        s = -1;
    pitch = asinf(s);
    yaw = atan2f(C.m[1][0], C.m[0][0]);
}
static inline float wrapPi(float a)
{
    while (a > 3.14159265f)
        a -= 6.2831853f;
    while (a < -3.14159265f)
        a += 6.2831853f;
    return a;
}

// Roll and pitch from a static accelerometer sample (specific force, body frame)
static inline void levelFromAccel(const Vec3 &f, float &roll, float &pitch)
{
    // At rest f_b = C^T * [0,0,-g]
    roll = atan2f(-f.y, -f.z);
    pitch = atan2f(f.x, sqrtf(f.y * f.y + f.z * f.z));
}

//----------------------------------------
// Geodesy: WGS84 small-offset conversion between geodetic and a local NED frame
//----------------------------------------
struct LocalFrame
{
    double lat0, lon0, h0; // degrees, degrees, metres (ellipsoidal)
    double mPerDegLat, mPerDegLon;
    bool valid;
    void init(double latDeg, double lonDeg, double h)
    {
        const double a = 6378137.0, f = 1.0 / 298.257223563, e2 = f * (2 - f);
        double phi = latDeg * 0.017453292519943295;
        double s = sin(phi);
        double w = 1.0 - e2 * s * s;
        double N = a / sqrt(w);
        double M = a * (1 - e2) / (w * sqrt(w));
        lat0 = latDeg;
        lon0 = lonDeg;
        h0 = h;
        mPerDegLat = (M + h) * 0.017453292519943295;
        mPerDegLon = (N + h) * cos(phi) * 0.017453292519943295;
        valid = true;
    }
    Vec3 toNed(double latDeg, double lonDeg, double h) const
    {
        return v3((float)((latDeg - lat0) * mPerDegLat), (float)((lonDeg - lon0) * mPerDegLon), (float)(h0 - h));
    }
    void fromNed(const Vec3 &n, double &latDeg, double &lonDeg, double &h) const
    {
        latDeg = lat0 + n.x / mPerDegLat;
        lonDeg = lon0 + n.y / mPerDegLon;
        h = h0 - n.z;
    }
};

//----------------------------------------
// Tuning
//----------------------------------------
struct EkfConfig
{
    float gyroNoise = 0.0035f;        // rad/s/sqrt(Hz) incl. vibration (ISM330DHCX ARW ~0.2 deg/sqrt(h) is far lower)
    float accelNoise = 0.03f;         // m/s^2 white noise used in the gravity update
    float gyroBiasWalk = 2e-5f;       // rad/s/sqrt(s)
    float accelBiasWalk = 2e-4f;      // m/s^2/sqrt(s)
    float tipWalkPlanted = 0.002f;    // m/sqrt(s) while the tip is planted
    float tipWalkMoving = 1.0f;       // m/sqrt(s) while walking
    float gravityGate = 0.6f;         // | |f| - g | limit for the gravity update, m/s^2
    float gravityRateGate = 0.5f;     // |omega| limit for the gravity update, rad/s
    float yawConvergedDeg = 3.0f;     // 1-sigma yaw needed before positions are corrected
    float maxTiltDeg = 30.0f;         // above this the tip is not output
    float alignMinSpread = 0.02f;     // m^2, sum |d'|^2 needed for the coarse yaw
    float alignMinFit = 0.85f;        // |sum rotation| / sum(|d'||d|) needed for the coarse yaw
    float motionSpeedMin = 0.3f;      // m/s, course-over-ground heading
    float walkResidual = 0.15f;       // m, antenna residual that means the tip moved
};

enum TiltPhase
{
    PHASE_WAIT_STATIC = 0, // Waiting for the pole to be still (bias + level capture)
    PHASE_WAIT_ROCK,       // Level known, waiting for rocking to observe yaw
    PHASE_RUNNING,         // EKF running, yaw known
};

class PoleTiltEkf
{
  public:
    EkfConfig cfg;

    PoleTiltEkf()
    {
        reset();
    }

    void reset()
    {
        q = qFromEuler(0, 0, 0);
        rT = v3(0, 0, 0);
        bg = v3(0, 0, 0);
        ba = v3(0, 0, 0);
        memset(P, 0, sizeof(P));
        phase = PHASE_WAIT_STATIC;
        staticCount = 0;
        staticGyro = v3(0, 0, 0);
        staticAcc = v3(0, 0, 0);
        alignCount = 0;
        tipPlanted = false;
        lastAntennaValid = false;
        frame.valid = false;
        yawSource = 0;
    }

    void setLever(float lengthMeters)
    {
        lever = v3(0, 0, -lengthMeters);
    }

    // Body-frame sample (already rotated from the IMU into the pole frame). omega rad/s, f m/s^2
    void imuUpdate(const Vec3 &omegaMeas, const Vec3 &fMeas, float dt)
    {
        if (dt <= 0 || dt > 0.2f)
            return;
        lastOmega = omegaMeas;
        lastF = fMeas;

        if (phase == PHASE_WAIT_STATIC)
        {
            float fn = norm(fMeas);
            bool still = (norm(omegaMeas) < 0.05f) && (fabsf(fn - kGravity) < 0.25f);
            if (!still)
            {
                staticCount = 0;
                staticGyro = v3(0, 0, 0);
                staticAcc = v3(0, 0, 0);
                return;
            }
            staticGyro = add(staticGyro, omegaMeas);
            staticAcc = add(staticAcc, fMeas);
            staticCount++;
            staticTime += dt;
            if (staticCount >= 100) // ~1 s at 100 Hz
            {
                bg = scale(staticGyro, 1.0f / staticCount);
                Vec3 f = scale(staticAcc, 1.0f / staticCount);
                float roll, pitch;
                levelFromAccel(f, roll, pitch);
                q = qFromEuler(roll, pitch, 0);
                setInitialCovariance();
                phase = PHASE_WAIT_ROCK;
                alignCount = 0;
            }
            return;
        }

        // Propagate nominal attitude
        Vec3 w = sub(omegaMeas, bg);
        q = qnormalize(qmul(q, qexp(scale(w, dt))));

        // Propagate covariance: d(dtheta)/dt = -[w]x dtheta - dbg
        propagateCovariance(w, dt);

        // Gravity update (roll / pitch / accel bias) when the dynamics are small
        float fn = norm(fMeas);
        if ((fabsf(fn - kGravity) < cfg.gravityGate) && (norm(w) < cfg.gravityRateGate))
        {
            float r = cfg.accelNoise + 2.0f * fabsf(fn - kGravity) + 0.5f * norm(w);
            gravityUpdate(fMeas, r * r);
        }
    }

    // RTK antenna position (ellipsoidal). sigmaH/sigmaV: 1-sigma metres. fixed: RTK fixed
    // attitudeAgeS: GNSS latency (time since the epoch), used to back-date the attitude
    void gnssUpdate(double latDeg, double lonDeg, double hEll, float sigmaH, float sigmaV, bool fixed)
    {
        if (!fixed)
        {
            lastAntennaValid = false;
            return;
        }
        if (!frame.valid)
            frame.init(latDeg, lonDeg, hEll);
        Vec3 rA = frame.toNed(latDeg, lonDeg, hEll);
        lastAntenna = rA;
        lastAntennaValid = true;
        lastLat = latDeg;
        lastLon = lonDeg;
        lastH = hEll;

        if (phase == PHASE_WAIT_STATIC)
            return;

        Mat3 C = qToMat(q);
        if (phase == PHASE_WAIT_ROCK)
        {
            coarseAlign(C, rA);
            return;
        }

        // Walking detection: a large antenna residual means the tip moved
        Vec3 pred = add(rT, mul(C, lever));
        Vec3 res = sub(rA, pred);
        float horiz = sqrtf(res.x * res.x + res.y * res.y);
        if (horiz > cfg.walkResidual)
        {
            walkCount++;
            if (walkCount > 3)
            {
                tipPlanted = false;
                rT = sub(rA, mul(C, lever)); // re-plant at the current estimate
                for (int i = 3; i < 6; i++)
                {
                    for (int j = 0; j < 12; j++)
                        P[i][j] = P[j][i] = 0;
                    P[i][i] = 0.05f * 0.05f;
                }
            }
            return;
        }
        walkCount = 0;
        tipPlanted = true;

        positionUpdate(C, rA, sigmaH, sigmaV);
    }

    // Dual-antenna heading (degrees from true north, of the body x axis after mounting) and 1-sigma
    void headingUpdate(float headingDeg, float sigmaDeg)
    {
        if (phase == PHASE_WAIT_STATIC)
            return;
        float roll, pitch, yaw;
        qToEuler(q, roll, pitch, yaw);
        if (phase == PHASE_WAIT_ROCK)
        {
            q = qFromEuler(roll, pitch, headingDeg * kDegToRad);
            startRunning(sigmaDeg);
            yawSource = 2;
            return;
        }
        yawUpdate(headingDeg * kDegToRad, sigmaDeg * kDegToRad);
    }

    // Course over ground while walking with the pole carried upright, IMU x axis forward.
    // Only used to seed yaw when rocking alignment has not happened yet.
    void courseUpdate(float cogDeg, float speedMps)
    {
        if (phase != PHASE_WAIT_ROCK || speedMps < cfg.motionSpeedMin)
            return;
        float roll, pitch, yaw;
        qToEuler(q, roll, pitch, yaw);
        if (sqrtf(roll * roll + pitch * pitch) > 15 * kDegToRad)
            return;
        q = qFromEuler(roll, pitch, cogDeg * kDegToRad);
        startRunning(25.0f); // weak: the EKF must still refine it from pole motion
        yawSource = 1;
    }

    // Results
    bool tipValid() const
    {
        if (phase != PHASE_RUNNING || !lastAntennaValid || !tipPlanted)
            return false;
        if (yawSigmaDeg() > cfg.yawConvergedDeg && tiltDeg() > 2.0f)
            return false; // Near vertical the tip barely depends on yaw
        return tiltDeg() <= cfg.maxTiltDeg;
    }
    void tipPosition(double &latDeg, double &lonDeg, double &hEll) const
    {
        Vec3 tip = sub(lastAntenna, mul(qToMat(q), lever));
        frame.fromNed(tip, latDeg, lonDeg, hEll);
    }
    float tiltDeg() const
    {
        Mat3 C = qToMat(q);
        float c = C.m[2][2]; // body z vs NED down
        if (c > 1)
            c = 1;
        if (c < -1)
            c = -1;
        return acosf(c) * kRadToDeg;
    }
    float tiltAzimuthDeg() const
    {
        Mat3 C = qToMat(q);
        // Direction the antenna leans: horizontal part of -C*z_b
        float n = -C.m[0][2], e = -C.m[1][2];
        float az = atan2f(e, n) * kRadToDeg;
        return az < 0 ? az + 360 : az;
    }
    float yawSigmaDeg() const
    {
        return sqrtf(P[2][2] > 0 ? P[2][2] : 0) * kRadToDeg; // body z error ~ yaw when near vertical
    }
    void euler(float &rollDeg, float &pitchDeg, float &yawDeg) const
    {
        float r, p, y;
        qToEuler(q, r, p, y);
        rollDeg = r * kRadToDeg;
        pitchDeg = p * kRadToDeg;
        yawDeg = y * kRadToDeg;
        if (yawDeg < 0)
            yawDeg += 360;
    }
    TiltPhase getPhase() const
    {
        return phase;
    }
    int getYawSource() const
    {
        return yawSource; // 0 rocking, 1 course over ground, 2 dual antenna
    }
    Vec3 gyroBias() const
    {
        return bg;
    }

    // Public for the host test
    Quat q;
    Vec3 rT, bg, ba;
    float P[12][12];

  private:
    TiltPhase phase;
    Vec3 lever = v3(0, 0, -2.0f);
    LocalFrame frame;
    int staticCount;
    float staticTime = 0;
    Vec3 staticGyro, staticAcc;
    Vec3 lastOmega, lastF;
    Vec3 lastAntenna;
    bool lastAntennaValid;
    double lastLat, lastLon, lastH;
    bool tipPlanted;
    int walkCount = 0;
    int yawSource;

    // Coarse alignment buffers
    static const int kAlignMax = 120;
    int alignCount;
    Vec3 alignPred0, alignMeas0;
    float sumCross, sumDot, sumPred2, sumNorms;

    void setInitialCovariance()
    {
        memset(P, 0, sizeof(P));
        P[0][0] = P[1][1] = (2 * kDegToRad) * (2 * kDegToRad);
        P[2][2] = 3.14159f * 3.14159f;
        for (int i = 3; i < 6; i++)
            P[i][i] = 1.0f;
        for (int i = 6; i < 9; i++)
            P[i][i] = (0.2f * kDegToRad) * (0.2f * kDegToRad);
        for (int i = 9; i < 12; i++)
            P[i][i] = 0.1f * 0.1f;
    }

    void startRunning(float yawSigmaDeg)
    {
        P[2][2] = (yawSigmaDeg * kDegToRad) * (yawSigmaDeg * kDegToRad);
        for (int j = 0; j < 12; j++)
            if (j != 2)
                P[2][j] = P[j][2] = 0;
        if (lastAntennaValid)
            rT = sub(lastAntenna, mul(qToMat(q), lever));
        for (int i = 3; i < 6; i++)
            P[i][i] = 0.05f * 0.05f;
        phase = PHASE_RUNNING;
        tipPlanted = true;
    }

    void coarseAlign(const Mat3 &C, const Vec3 &rA)
    {
        Vec3 pred = mul(C, lever); // antenna relative to tip with the provisional yaw
        if (alignCount == 0)
        {
            alignPred0 = pred;
            alignMeas0 = rA;
            sumCross = sumDot = sumPred2 = sumNorms = 0;
            alignCount = 1;
            return;
        }
        float dpx = pred.x - alignPred0.x, dpy = pred.y - alignPred0.y;
        float dmx = rA.x - alignMeas0.x, dmy = rA.y - alignMeas0.y;
        // Tip must be planted: the measured track must be about as long as the predicted one
        float lp = sqrtf(dpx * dpx + dpy * dpy), lm = sqrtf(dmx * dmx + dmy * dmy);
        if (lm > 3.0f * lp + 0.10f)
        {
            alignCount = 0; // walking, restart
            return;
        }
        sumCross += dpx * dmy - dpy * dmx;
        sumDot += dpx * dmx + dpy * dmy;
        sumPred2 += dpx * dpx + dpy * dpy;
        sumNorms += lp * lm;
        alignCount++;

        float fit = (sumNorms > 1e-6f) ? sqrtf(sumCross * sumCross + sumDot * sumDot) / sumNorms : 0;
        if (sumPred2 > cfg.alignMinSpread && fit > cfg.alignMinFit && alignCount > 10)
        {
            float yaw = atan2f(sumCross, sumDot);
            // Rotate the attitude by yaw about NED down
            Quat qz = qFromEuler(0, 0, yaw);
            q = qnormalize(qmul(qz, q));
            // Residual-based yaw uncertainty: worse fit -> larger sigma
            float sigma = 2.0f + 40.0f * (1.0f - fit);
            startRunning(sigma);
            yawSource = 0;
            alignCount = 0;
        }
        else if (alignCount >= kAlignMax)
            alignCount = 0; // not enough motion in the window, start a new one
    }

    void propagateCovariance(const Vec3 &w, float dt)
    {
        // F (12x12) blocks: dtheta row: [-[w]x, 0, -I, 0]
        float F[3][3];
        Mat3 W = skew(w);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                F[i][j] = (i == j ? 1.0f : 0.0f) - W.m[i][j] * dt;
        // P = Phi P Phi^T with Phi = I except rows 0-2: [F, 0, -I dt, 0]
        float tmp[12][12];
        for (int i = 0; i < 12; i++)
            for (int j = 0; j < 12; j++)
            {
                if (i < 3)
                {
                    float s = 0;
                    for (int k = 0; k < 3; k++)
                        s += F[i][k] * P[k][j];
                    s -= dt * P[6 + i][j];
                    tmp[i][j] = s;
                }
                else
                    tmp[i][j] = P[i][j];
            }
        for (int i = 0; i < 12; i++)
            for (int j = 0; j < 12; j++)
            {
                if (j < 3)
                {
                    float s = 0;
                    for (int k = 0; k < 3; k++)
                        s += tmp[i][k] * F[j][k];
                    s -= dt * tmp[i][6 + j];
                    P[i][j] = s;
                }
                else
                    P[i][j] = tmp[i][j];
            }
        float qg = cfg.gyroNoise * cfg.gyroNoise * dt;
        float tipWalk = tipPlanted ? cfg.tipWalkPlanted : cfg.tipWalkMoving;
        float qt = tipWalk * tipWalk * dt;
        float qbg = cfg.gyroBiasWalk * cfg.gyroBiasWalk * dt;
        float qba = cfg.accelBiasWalk * cfg.accelBiasWalk * dt;
        for (int i = 0; i < 3; i++)
        {
            P[i][i] += qg;
            P[3 + i][3 + i] += qt;
            P[6 + i][6 + i] += qbg;
            P[9 + i][9 + i] += qba;
        }
        symmetrize();
    }

    void symmetrize()
    {
        for (int i = 0; i < 12; i++)
            for (int j = i + 1; j < 12; j++)
            {
                float a = 0.5f * (P[i][j] + P[j][i]);
                P[i][j] = P[j][i] = a;
            }
    }

    // Sequential scalar update. dx accumulates the error state for this batch.
    void scalarUpdate(const float h[12], float residual, float r, float dx[12])
    {
        float Ph[12];
        float S = r;
        for (int i = 0; i < 12; i++)
        {
            float s = 0;
            for (int j = 0; j < 12; j++)
                s += P[i][j] * h[j];
            Ph[i] = s;
            S += h[i] * s;
        }
        if (S <= 1e-12f)
            return;
        float hdx = 0;
        for (int i = 0; i < 12; i++)
            hdx += h[i] * dx[i];
        float innov = residual - hdx;
        // Innovation gate (5 sigma)
        if (innov * innov > 25.0f * S)
            return;
        float K[12];
        for (int i = 0; i < 12; i++)
            K[i] = Ph[i] / S;
        for (int i = 0; i < 12; i++)
            dx[i] += K[i] * innov;
        for (int i = 0; i < 12; i++)
            for (int j = 0; j < 12; j++)
                P[i][j] -= K[i] * Ph[j];
        symmetrize();
    }

    void inject(const float dx[12])
    {
        q = qnormalize(qmul(q, qexp(v3(dx[0], dx[1], dx[2]))));
        rT = add(rT, v3(dx[3], dx[4], dx[5]));
        bg = add(bg, v3(dx[6], dx[7], dx[8]));
        ba = add(ba, v3(dx[9], dx[10], dx[11]));
    }

    void gravityUpdate(const Vec3 &fMeas, float r)
    {
        Mat3 C = qToMat(q);
        Vec3 fPred = add(mulT(C, v3(0, 0, -kGravity)), ba);
        Vec3 fb = mulT(C, v3(0, 0, -kGravity));
        Mat3 Sf = skew(fb); // H_dtheta = [f_b]x
        float res[3] = {fMeas.x - fPred.x, fMeas.y - fPred.y, fMeas.z - fPred.z};
        float dx[12] = {0};
        for (int row = 0; row < 3; row++)
        {
            float h[12] = {0};
            h[0] = Sf.m[row][0];
            h[1] = Sf.m[row][1];
            h[2] = Sf.m[row][2];
            h[9 + row] = 1;
            scalarUpdate(h, res[row], r, dx);
        }
        inject(dx);
    }

    void positionUpdate(const Mat3 &C, const Vec3 &rA, float sigmaH, float sigmaV)
    {
        Vec3 pred = add(rT, mul(C, lever));
        float res[3] = {rA.x - pred.x, rA.y - pred.y, rA.z - pred.z};
        // H_dtheta = -C [l]x, H_drT = I
        Mat3 Hth = matMul(C, skew(lever));
        float dx[12] = {0};
        for (int row = 0; row < 3; row++)
        {
            float h[12] = {0};
            h[0] = -Hth.m[row][0];
            h[1] = -Hth.m[row][1];
            h[2] = -Hth.m[row][2];
            h[3 + row] = 1;
            float s = (row < 2) ? sigmaH : sigmaV;
            scalarUpdate(h, res[row], s * s, dx);
        }
        inject(dx);
    }

    void yawUpdate(float yawMeas, float sigma)
    {
        float roll, pitch, yaw;
        qToEuler(q, roll, pitch, yaw);
        if (sqrtf(roll * roll + pitch * pitch) > 20 * kDegToRad)
            return; // heading of a steeply tilted baseline is not body yaw
        // Body-frame error rotates yaw by the NED-z component of C*dtheta
        Mat3 C = qToMat(q);
        float h[12] = {0};
        h[0] = C.m[2][0];
        h[1] = C.m[2][1];
        h[2] = C.m[2][2];
        float dx[12] = {0};
        scalarUpdate(h, wrapPi(yawMeas - yaw), sigma * sigma, dx);
        inject(dx);
    }
};

} // namespace diytilt

#endif // POLE_TILT_EKF_H
