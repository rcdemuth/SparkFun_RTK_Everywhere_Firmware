/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteTilt.cpp - survey-pole tilt compensation, ported from RTK Everywhere DiyTilt.ino without
  FreeRTOS tasks: the IMU is polled from loop() (I2C at 100 Hz, UART frames as they arrive) and
  drives the same diytilt::PoleTiltEkf. The pole tip is spliced into the outgoing NMEA by
  LiteGnss.cpp (NmeaTipSplice.h) before it leaves the MCU.

  Same settings and behaviour as DiyTilt.ino: IMU mounting rotation (board flat, component side
  up, X arrow forward; AT-ImuMount* for anything else), heading source, tilt limit, UM981S
  internal tilt through #SLANTAPA (commands from the UM981S Tilt Compensation Instructions R1.1).
  User procedure: RTK fix, hold the pole still 2 s, rock it with the tip planted, turn 90 degrees,
  rock again (docs/TILT.md).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"

#if defined(LITE_HAS_TILT)
#include <ImuI2c.h>
#include <ImuParsers.h>
#include <PoleTiltEkf.h>
#include <Wire.h>

TwoWire *liteWire();

static diytilt::PoleTiltEkf ekf;
static diytilt::I2cImu i2cImu;
static diytilt::HipnucParser hipnuc;
static diytilt::WitMotionParser wit;
static diytilt::BnoRvcParser bnoRvc;
static diytilt::YesenseParser yesense;
static diytilt::Mat3 mountMat;
static Stream *imuSerial = nullptr;
static bool started = false, imuFound = false;
static uint32_t imuSamples = 0, imuLastSampleMs = 0, lastI2cMs = 0;
static float leverM = -1;
static uint32_t slantLastCount = 0, slantLastMs = 0, slantConfigMs = 0;
static bool correcting = false;

class WireBus : public diytilt::I2cBus
{
  public:
    TwoWire *w;
    explicit WireBus(TwoWire *wire) : w(wire) {}
    bool writeReg(uint8_t a, uint8_t reg, uint8_t v) override
    {
        w->beginTransmission(a);
        w->write(reg);
        w->write(v);
        return w->endTransmission() == 0;
    }
    bool readRegs(uint8_t a, uint8_t reg, uint8_t *d, uint8_t n) override
    {
        w->beginTransmission(a);
        w->write(reg);
        if (w->endTransmission(false) != 0)
            return false;
        if (w->requestFrom(a, n) != n)
            return false;
        for (int i = 0; i < n; i++)
            d[i] = (uint8_t)w->read();
        return true;
    }
    bool writeRaw(uint8_t a, const uint8_t *d, size_t n) override
    {
        w->beginTransmission(a);
        w->write(d, n);
        return w->endTransmission() == 0;
    }
    size_t readRaw(uint8_t a, uint8_t *d, size_t n) override
    {
        size_t got = w->requestFrom(a, (uint8_t)n);
        for (size_t i = 0; i < got; i++)
            d[i] = (uint8_t)w->read();
        return got;
    }
    size_t maxRead() const override
    {
        return 32;
    }
    void delayMs(uint32_t ms) override
    {
        delay(ms);
    }
    uint32_t millis() override
    {
        return ::millis();
    }
};
static WireBus *bus = nullptr;

Stream *uartForImu()
{
    return imuSerial;
}

static void buildMount()
{
    using namespace diytilt;
    Quat base = qFromEuler(3.14159265f, 0, 0); // IMU z up -> body z down the pole
    Quat user = qFromEuler(settings.imuMountRoll * kDegToRad, settings.imuMountPitch * kDegToRad,
                           settings.imuMountYaw * kDegToRad);
    mountMat = qToMat(qmul(user, base));
}

static void processSample(diytilt::ImuSample &s)
{
    using namespace diytilt;
    static uint32_t lastUs = 0;
    static Quat prevQ;
    static bool prevQValid = false;
    uint32_t nowUs = micros();
    float dt = lastUs ? (nowUs - lastUs) * 1e-6f : 0;
    lastUs = nowUs;

    // Orientation-only sensors (BNO08x RVC): body rate from successive attitudes
    if (!s.hasGyro && s.hasEuler)
    {
        Quat q = qFromEuler(s.roll * kDegToRad, s.pitch * kDegToRad, s.yaw * kDegToRad);
        if (prevQValid && dt > 0)
        {
            Quat inv = {prevQ.w, -prevQ.x, -prevQ.y, -prevQ.z};
            Quat d = qmul(inv, q);
            if (d.w < 0)
                d.w = -d.w, d.x = -d.x, d.y = -d.y, d.z = -d.z;
            s.gyro[0] = 2 * d.x / dt;
            s.gyro[1] = 2 * d.y / dt;
            s.gyro[2] = 2 * d.z / dt;
            s.hasGyro = true;
        }
        prevQ = q;
        prevQValid = true;
    }
    if (!s.hasGyro || !s.hasAccel || dt <= 0)
        return;
    Vec3 w = mul(mountMat, v3(s.gyro[0], s.gyro[1], s.gyro[2]));
    Vec3 f = mul(mountMat, v3(s.accel[0], s.accel[1], s.accel[2]));
    ekf.imuUpdate(w, f, dt);
    imuSamples++;
    imuLastSampleMs = millis();
}

static uint32_t imuDefaultBaud()
{
    if (settings.imuBaud)
        return settings.imuBaud;
    return settings.imuType == DIY_IMU_WITMOTION ? 9600 : 115200; // WitMotion factory default; others 115200
}

static bool uartImuBegin()
{
    imuSerial = uartOpen(UART_USER_IMU, imuDefaultBaud(), settings.pinImuTx, settings.pinImuRx, 1024);
    if (!imuSerial)
    {
        snprintf(status.tiltText, sizeof(status.tiltText), "No UART / RX pin for the IMU");
        return false;
    }
    if (settings.imuType == DIY_IMU_WITMOTION && settings.imuBaud == 0 && settings.pinImuTx >= 0)
    {
        // WitMotion standard protocol: unlock, baud 115200, reopen, unlock, 100 Hz, acc+gyro+angle, save
        imuSerial->write(diytilt::WitMotionParser::unlock(), 5);
        delay(20);
        imuSerial->write(diytilt::WitMotionParser::baud115200(), 5);
        imuSerial->flush();
        delay(500);
        uartSetBaud(UART_USER_IMU, 115200);
        imuSerial->write(diytilt::WitMotionParser::unlock(), 5);
        delay(20);
        imuSerial->write(diytilt::WitMotionParser::rate100Hz(), 5);
        delay(20);
        imuSerial->write(diytilt::WitMotionParser::contentAccGyroAngle(), 5);
        delay(20);
        imuSerial->write(diytilt::WitMotionParser::save(), 5);
        settings.imuBaud = 115200; // next start opens at 115200 directly
        settingsSave();
    }
    else if (settings.imuType == DIY_IMU_HIPNUC && settings.pinImuTx >= 0)
        imuSerial->print("LOG HI91 ONTIME 0.01\r\n"); // 100 Hz HI91 (Hipnuc SDK)
    return true;
}

static bool uartImuPoll(diytilt::ImuSample &s)
{
    int guard = 0;
    while (imuSerial && imuSerial->available() && guard++ < 512)
    {
        uint8_t c = (uint8_t)imuSerial->read();
        bool got = false;
        switch (settings.imuType)
        {
        case DIY_IMU_HIPNUC:
            got = hipnuc.feed(c, s);
            break;
        case DIY_IMU_WITMOTION:
            got = wit.feed(c, s);
            break;
        case DIY_IMU_BNO08X_RVC:
            got = bnoRvc.feed(c, s);
            break;
        case DIY_IMU_YESENSE:
            got = yesense.feed(c, s);
            break;
        default:
            break;
        }
        if (got)
            return true;
    }
    return false;
}

static void tiltStart()
{
    started = true;
    correcting = false;
    buildMount();
    ekf.reset();
    ekf.cfg.motionSpeedMin = settings.motionHeadingMinSpeed;
    leverM = -1;
    if (settings.imuType == DIY_IMU_GNSS_INTERNAL)
    {
        imuFound = settings.gnssType == DIY_GNSS_UM980;
        snprintf(status.tiltText, sizeof(status.tiltText),
                 imuFound ? "UM981S: waiting" : "Receiver tilt needs GnssType 2 (UM981S)");
        slantConfigMs = 0;
        return;
    }
    if (settings.imuType == DIY_IMU_IM19)
    {
        imuFound = false;
        snprintf(status.tiltText, sizeof(status.tiltText), "IM19 needs RTK Everywhere (not in Lite)");
        return;
    }
    if (diytilt::imuIsI2c(settings.imuType))
    {
        TwoWire *w = liteWire();
        if (!w)
        {
            snprintf(status.tiltText, sizeof(status.tiltText), "I2C IMU selected but no I2C pins");
            imuFound = false;
            return;
        }
        if (!bus)
            bus = new WireBus(w);
        imuFound = i2cImu.begin(settings.imuType, *bus);
        if (!imuFound)
            snprintf(status.tiltText, sizeof(status.tiltText), "IMU not found on I2C");
    }
    else
        imuFound = uartImuBegin();
    if (imuFound)
        statusMessage("Tilt: %s started", diyImuTypeNames[settings.imuType]);
    else
        statusMessage("Tilt: %s", status.tiltText);
}

void tiltBegin()
{
    snprintf(status.tiltText, sizeof(status.tiltText), "Off");
    if (settings.imuType != DIY_IMU_NONE && settings.enableTiltCompensation)
        tiltStart();
}

void tiltRestart()
{
    ekf.reset();
    ekf.setLever(tiltLeverM());
    leverM = tiltLeverM();
    statusMessage("Tilt alignment restarted");
}

void tiltGnssEvent(int changed)
{
    if (!started || !imuFound || settings.imuType == DIY_IMU_GNSS_INTERNAL)
        return;
    const diytilt::GnssSnapshot &s = gnssTap.s;
    if ((changed & 1) && s.ggaValid)
    {
        bool fixed = (s.quality == 4);
        float sh = 0.015f, sv = 0.03f;
        if (s.gstValid && s.sigmaLat > 0)
        {
            sh = sqrtf(0.5f * (s.sigmaLat * s.sigmaLat + s.sigmaLon * s.sigmaLon));
            sh = sh < 0.005f ? 0.005f : sh;
            sv = s.sigmaAlt < 0.01f ? 0.01f : s.sigmaAlt;
        }
        ekf.gnssUpdate(s.latDeg, s.lonDeg, s.altMsl + s.geoidSep, sh, sv, fixed);
    }
    if ((changed & 8) && s.headingValid && settings.headingSource != 1)
        ekf.headingUpdate(s.headingDeg, s.headingSigmaDeg < 0.2f ? 0.2f : s.headingSigmaDeg);
    if ((changed & 2) && s.courseValid && settings.headingSource != 2)
        ekf.courseUpdate(s.courseDeg, s.speedMps);
}

bool tiltTip(double &lat, double &lon, double &hEll)
{
    if (!started || !imuFound || !correcting)
        return false;
    const diytilt::GnssSnapshot &s = gnssTap.s;
    if (s.quality != 4)
        return false;
    if (settings.imuType == DIY_IMU_GNSS_INTERNAL)
    {
        if (!s.slantValid || millis() - slantLastMs > 2000 || s.slantAngleDeg > settings.tiltMaxDeg)
            return false;
        // SLANTAPA height datum is not stated in the manual: decide from the GGA (as DiyTilt.ino does)
        double h = s.slantHgt;
        double ggaEll = s.altMsl + s.geoidSep;
        if (fabs(s.geoidSep) > 5 && fabs(s.slantHgt - s.altMsl) < fabs(s.slantHgt - ggaEll))
            h = s.slantHgt + s.geoidSep; // reported as MSL
        lat = s.slantLat, lon = s.slantLon, hEll = h;
        return true;
    }
    if (!ekf.tipValid() || millis() - imuLastSampleMs > 1000)
        return false;
    ekf.tipPosition(lat, lon, hEll);
    return true;
}

static void um981sConfigure()
{
    char cmd[48];
    gnssSendLine("CONFIG INS SLANTMEAS");
    snprintf(cmd, sizeof(cmd), "CONFIG ANTENNADELTAHEN %0.3f", leverM);
    gnssSendLine(cmd);
    gnssSendLine("SLANTSTATUSA 1");
    gnssSendLine("SLANTAPA ONCHANGED");
}

void tiltUpdate()
{
    if (!settings.enableTiltCompensation || settings.imuType == DIY_IMU_NONE)
    {
        if (started)
        {
            started = false;
            correcting = false;
            snprintf(status.tiltText, sizeof(status.tiltText), "Off");
        }
        status.tiltCorrecting = false;
        return;
    }
    if (!started)
        tiltStart();
    if (!imuFound)
    {
        status.tiltCorrecting = correcting = false;
        return;
    }
    float lever = tiltLeverM();
    if (fabsf(lever - leverM) > 0.0005f)
    {
        leverM = lever;
        ekf.setLever(lever);
        slantConfigMs = 0; // UM981S: resend the pole length
    }
    ekf.cfg.maxTiltDeg = settings.tiltMaxDeg;
    const diytilt::GnssSnapshot &g = gnssTap.s;
    bool rtkFix = g.quality == 4;

    if (settings.imuType == DIY_IMU_GNSS_INTERNAL)
    {
        // (Re)send the tilt commands at start and whenever SLANTAPA stops (a receiver reconfigure UNLOGs it)
        if (status.gnssAlive && (millis() - slantLastMs > 5000) && (slantConfigMs == 0 || millis() - slantConfigMs > 30000))
        {
            slantConfigMs = millis();
            um981sConfigure();
        }
        if (g.slantCount != slantLastCount)
        {
            slantLastCount = g.slantCount;
            slantLastMs = millis();
        }
        bool fresh = millis() - slantLastMs < 2000;
        correcting = fresh && g.slantValid && rtkFix && g.slantAngleDeg <= settings.tiltMaxDeg;
        if (correcting)
            snprintf(status.tiltText, sizeof(status.tiltText), "UM981S correcting, tilt %0.1f az %0.0f",
                     g.slantAngleDeg, g.slantAzimuthDeg);
        else
            snprintf(status.tiltText, sizeof(status.tiltText), "UM981S: get RTK fix, rock the pole");
        status.tiltCorrecting = correcting;
        return;
    }

    // Sample the IMU
    diytilt::ImuSample s;
    if (diytilt::imuIsI2c(settings.imuType))
    {
        if (settings.imuType == DIY_IMU_BNO08X_I2C)
        {
            if (millis() - lastI2cMs >= 2)
            {
                lastI2cMs = millis();
                if (i2cImu.read(s))
                    processSample(s);
            }
        }
        else if (millis() - lastI2cMs >= 10) // 100 Hz
        {
            lastI2cMs = millis();
            if (i2cImu.read(s))
                processSample(s);
        }
    }
    else
    {
        int guard = 0;
        while (guard++ < 8 && uartImuPoll(s))
            processSample(s);
    }

    diytilt::TiltPhase phase = ekf.getPhase();
    bool valid = ekf.tipValid();
    float tilt = ekf.tiltDeg(), yawSigma = ekf.yawSigmaDeg();
    bool imuAlive = millis() - imuLastSampleMs < 1000;
    correcting = valid && imuAlive && rtkFix;
    if (correcting)
    {
        float r, p, y;
        ekf.euler(r, p, y);
        snprintf(status.tiltText, sizeof(status.tiltText), "Correcting: tilt %0.1f, yaw %0.0f +-%0.1f", tilt, y,
                 yawSigma);
    }
    else if (!imuAlive)
        snprintf(status.tiltText, sizeof(status.tiltText), "No data from the IMU");
    else if (!rtkFix)
        snprintf(status.tiltText, sizeof(status.tiltText), "Waiting for RTK fix");
    else if (phase == diytilt::PHASE_WAIT_STATIC)
        snprintf(status.tiltText, sizeof(status.tiltText), "Hold the pole still 2 s");
    else if (phase == diytilt::PHASE_WAIT_ROCK)
        snprintf(status.tiltText, sizeof(status.tiltText), "Rock the pole, turn 90, rock");
    else if (tilt > settings.tiltMaxDeg)
        snprintf(status.tiltText, sizeof(status.tiltText), "Tilt %0.1f over %0.0f deg limit", tilt,
                 settings.tiltMaxDeg);
    else
        snprintf(status.tiltText, sizeof(status.tiltText), "Converging: yaw +-%0.1f", yawSigma);
    status.tiltCorrecting = correcting;

    static uint32_t lastPrint = 0;
    if (settings.debug >= 2 && millis() - lastPrint > 1000)
    {
        lastPrint = millis();
        float r, p, y;
        ekf.euler(r, p, y);
        logPrintf("Tilt: %s | roll %0.1f pitch %0.1f yaw %0.1f | %lu samples\r\n", status.tiltText, r, p, y,
                  (unsigned long)imuSamples);
    }
}

#else
void tiltBegin()
{
    snprintf(status.tiltText, sizeof(status.tiltText), "not compiled");
}
void tiltUpdate() {}
void tiltGnssEvent(int) {}
bool tiltTip(double &, double &, double &)
{
    return false;
}
void tiltRestart() {}
Stream *uartForImu()
{
    return nullptr;
}
#endif
