/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
DiyTilt.ino  (DIY builder fork)

  Tilt compensation on the ESP32 for low-cost IMUs, plus the Unicore UM981S internal tilt.
  The corrected pole-tip position is published with tiltPositionPublish() and spliced into the
  outgoing GGA/GNS/RMC/GLL by the upstream nmeaApplyCompensation() BEFORE the NMEA reaches
  Bluetooth, TCP, SD and USB. The phone app never knows the position was corrected.

  Settings (Web Config > DIY Hardware and > Tilt, or $SPSET):
    enableTiltCompensation   on/off (upstream setting)
    antennaHeight_mm         pole length, tip to antenna reference point (upstream setting)
    antennaPhaseCenter_mm    ARP to phase centre (upstream setting)
    diyImuType, diyImuBaud, diyPinImuTx/Rx, diyImuMountRoll/Pitch/Yaw
    diyHeadingSource         0 auto, 1 GNSS motion (rock the pole / walk), 2 dual-antenna receiver
    diyTiltMaxDeg            no correction above this tilt

  User procedure (low-cost IMU): get RTK fixed, hold the pole still and vertical for 2 s, then
  rock it back and forth with the tip planted, turn about 90 degrees and rock again. The status
  goes Waiting for still -> Rock the pole -> Correcting. See docs/TILT.md.

  IMU mounting: the default assumes the IMU board lies flat on top of the pole electronics,
  component side up, with its X arrow toward the front mark. Use diyImuMount* for anything else.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifdef COMPILE_DIY_TILT

static diytilt::PoleTiltEkf diyEkf;
static SemaphoreHandle_t diyEkfMutex = nullptr;
static HardwareSerial *diyImuSerial = nullptr;
static TaskHandle_t diyImuTaskHandle = nullptr;
static volatile bool diyImuTaskRun = false;
static volatile uint32_t diyImuSamples = 0;
static volatile uint32_t diyImuLastSampleMs = 0;
static uint8_t diyImuI2cAddress = 0;
static bool diyTiltStarted = false;
static bool diyTiltImuFound = false;
static diytilt::Mat3 diyMount;
static float diyLeverM = 0;
static char diyTiltText[96] = "Off";
static uint32_t diySlantLastCount = 0;
static uint32_t diySlantLastMs = 0;
static uint32_t diySlantConfigMs = 0;

static volatile bool diyCalCapture = false; // 6-position accelerometer calibration (diyAccelCalibrate)
static double diyCalSum[3];
static volatile uint32_t diyCalCount = 0;

static diytilt::HipnucParser diyHipnuc;
static diytilt::WitMotionParser diyWit;
static diytilt::BnoRvcParser diyBno;
static diytilt::YesenseParser diyYesense;

const char *diyTiltStatusText()
{
    return diyTiltText;
}

static bool diyEkfLock()
{
    return diyEkfMutex && (xSemaphoreTake(diyEkfMutex, pdMS_TO_TICKS(10)) == pdTRUE);
}
static void diyEkfUnlock()
{
    xSemaphoreGive(diyEkfMutex);
}

//----------------------------------------
// Sensor frame -> pole (body) frame
//----------------------------------------
static void diyBuildMount()
{
    using namespace diytilt;
    Quat base = qFromEuler(3.14159265f, 0, 0); // IMU z up -> body z down the pole
    Quat user = qFromEuler(settings.diyImuMountRoll * kDegToRad, settings.diyImuMountPitch * kDegToRad,
                           settings.diyImuMountYaw * kDegToRad);
    diyMount = qToMat(qmul(user, base));
}

//----------------------------------------
// One IMU sample in sensor units -> EKF
//----------------------------------------
static void diyProcessSample(diytilt::ImuSample &s)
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
            {
                d.w = -d.w;
                d.x = -d.x;
                d.y = -d.y;
                d.z = -d.z;
            }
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

    // 6-position calibration capture (raw sensor frame), then bias / scale correction
    if (diyCalCapture)
    {
        for (int i = 0; i < 3; i++)
            diyCalSum[i] += s.accel[i];
        diyCalCount = diyCalCount + 1;
    }
    const float bias[3] = {settings.diyAccelBiasX, settings.diyAccelBiasY, settings.diyAccelBiasZ};
    const float scale[3] = {settings.diyAccelScaleX, settings.diyAccelScaleY, settings.diyAccelScaleZ};
    for (int i = 0; i < 3; i++)
        s.accel[i] = (s.accel[i] - bias[i]) / ((scale[i] > 0.5f && scale[i] < 1.5f) ? scale[i] : 1.0f);

    Vec3 w = mul(diyMount, v3(s.gyro[0], s.gyro[1], s.gyro[2]));
    Vec3 f = mul(diyMount, v3(s.accel[0], s.accel[1], s.accel[2]));
    if (diyEkfLock())
    {
        diyEkf.imuUpdate(w, f, dt);
        diyEkfUnlock();
    }
    diyImuSamples = diyImuSamples + 1;
    diyImuLastSampleMs = millis();
}

//----------------------------------------
// I2C IMUs: register drivers shared with RTK Lite and the host tests (DiyRtkCore/ImuI2c.h)
//   ST ISM330DHCX / ASM330LHHX / LSM6DSOX, LSM6DSV16X, TDK ICM-42688-P, ICM-20948, MPU-6050 / 6500 / 9250,
//   BNO085 / BNO086 (SH-2 over I2C)
//----------------------------------------
class DiyTwoWireBus : public diytilt::I2cBus
{
  public:
    TwoWire *w = nullptr;
    bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) override
    {
        w->beginTransmission(addr);
        w->write(reg);
        w->write(value);
        return w->endTransmission() == 0;
    }
    bool readRegs(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t count) override
    {
        w->beginTransmission(addr);
        w->write(reg);
        if (w->endTransmission(false) != 0)
            return false;
        if (w->requestFrom(addr, count) != count)
            return false;
        for (int i = 0; i < count; i++)
            data[i] = w->read();
        return true;
    }
    bool writeRaw(uint8_t addr, const uint8_t *data, size_t count) override
    {
        w->beginTransmission(addr);
        w->write(data, count);
        return w->endTransmission() == 0;
    }
    size_t readRaw(uint8_t addr, uint8_t *data, size_t count) override
    {
        size_t n = w->requestFrom(addr, (size_t)count);
        for (size_t i = 0; i < n; i++)
            data[i] = w->read();
        return n;
    }
    size_t maxRead() const override
    {
        return 128; // arduino-esp32 I2C buffer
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
static DiyTwoWireBus diyImuBus;
static diytilt::I2cImu diyI2cImu;

static bool diyImuIsI2c()
{
    return diytilt::imuIsI2c(settings.diyImuType);
}

static bool diyI2cImuBegin()
{
    if (online.i2c == false || i2c_0 == nullptr)
    {
        snprintf(diyTiltText, sizeof(diyTiltText), "I2C IMU selected but no I2C pins");
        return false;
    }
    diyImuBus.w = i2c_0;
    if (!diyI2cImu.begin(settings.diyImuType, diyImuBus))
        return false;
    diyImuI2cAddress = diyI2cImu.i2cAddress();
    return true;
}

static bool diyI2cImuRead(diytilt::ImuSample &s)
{
    return diyI2cImu.read(s);
}

//----------------------------------------
// UART IMUs
//----------------------------------------
static uint32_t diyImuDefaultBaud()
{
    if (settings.diyImuBaud)
        return settings.diyImuBaud;
    switch (settings.diyImuType)
    {
    case DIY_IMU_WITMOTION:
        return 9600; // Factory default; diyUartImuBegin raises it to 115200 / 100 Hz
    default:
        return 115200; // Hipnuc, BNO08x RVC, Yesense (UNVERIFIED)
    }
}

static bool diyUartImuBegin()
{
    if (pin_IMU_RX == PIN_UNDEFINED)
    {
        snprintf(diyTiltText, sizeof(diyTiltText), "No IMU RX pin assigned");
        return false;
    }
    if (diyImuSerial == nullptr)
        diyImuSerial = new HardwareSerial(2); // UART1 is the GNSS, UART2 is free on DIY builds
    uint32_t baud = diyImuDefaultBaud();
    diyImuSerial->setRxBufferSize(1024);
    diyImuSerial->begin(baud, SERIAL_8N1, pin_IMU_RX, pin_IMU_TX);

    if (settings.diyImuType == DIY_IMU_WITMOTION && settings.diyImuBaud == 0 && pin_IMU_TX != PIN_UNDEFINED)
    {
        // WitMotion standard protocol: unlock, baud 115200, reopen, unlock, 100 Hz, acc+gyro+angle, save
        diyImuSerial->write(diytilt::WitMotionParser::unlock(), 5);
        delay(20);
        diyImuSerial->write(diytilt::WitMotionParser::baud115200(), 5);
        diyImuSerial->flush();
        delay(500);
        diyImuSerial->updateBaudRate(115200);
        diyImuSerial->write(diytilt::WitMotionParser::unlock(), 5);
        delay(20);
        diyImuSerial->write(diytilt::WitMotionParser::rate100Hz(), 5);
        delay(20);
        diyImuSerial->write(diytilt::WitMotionParser::contentAccGyroAngle(), 5);
        delay(20);
        diyImuSerial->write(diytilt::WitMotionParser::save(), 5);
        settings.diyImuBaud = 115200; // Next boot opens at 115200 directly
        recordSystemSettings();
    }
    else if (settings.diyImuType == DIY_IMU_HIPNUC && pin_IMU_TX != PIN_UNDEFINED)
        diyImuSerial->print("LOG HI91 ONTIME 0.01\r\n"); // 100 Hz HI91 (Hipnuc SDK)
    return true;
}

static bool diyUartImuPoll(diytilt::ImuSample &s)
{
    while (diyImuSerial && diyImuSerial->available())
    {
        uint8_t c = diyImuSerial->read();
        bool got = false;
        switch (settings.diyImuType)
        {
        case DIY_IMU_HIPNUC:
            got = diyHipnuc.feed(c, s);
            break;
        case DIY_IMU_WITMOTION:
            got = diyWit.feed(c, s);
            break;
        case DIY_IMU_BNO08X_RVC:
            got = diyBno.feed(c, s);
            break;
        case DIY_IMU_YESENSE:
            got = diyYesense.feed(c, s);
            break;
        default:
            break;
        }
        if (got)
            return true;
    }
    return false;
}

//----------------------------------------
// IMU task: samples the IMU and runs the EKF prediction / gravity update
//----------------------------------------
static void diyImuTask(void *e)
{
    diytilt::ImuSample s;
    uint32_t lastI2c = 0;
    while (diyImuTaskRun)
    {
        if (diyImuIsI2c())
        {
            bool bno = settings.diyImuType == DIY_IMU_BNO08X_I2C; // reports arrive on their own schedule
            if (bno || millis() - lastI2c >= 10)                   // register IMUs: 100 Hz
            {
                lastI2c = millis();
                if (diyI2cImuRead(s))
                    diyProcessSample(s);
            }
        }
        else
        {
            while (diyUartImuPoll(s))
                diyProcessSample(s);
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    diyImuTaskHandle = nullptr;
    vTaskDelete(nullptr);
}

//----------------------------------------
// GNSS observations, called from the GNSS read task through diyNmeaTap()
//----------------------------------------
void diyTiltGnssEvent(int changed)
{
    if (!diyTiltStarted || settings.diyImuType == DIY_IMU_GNSS_INTERNAL)
        return;
    diytilt::GnssSnapshot s;
    diyTapSnapshot(&s);

    if ((changed & 1) && s.ggaValid)
    {
        bool fixed = (s.quality == 4);
        float sh = 0.015f, sv = 0.03f;
        if (s.gstValid && s.sigmaLat > 0)
        {
            sh = max(0.005f, sqrtf(0.5f * (s.sigmaLat * s.sigmaLat + s.sigmaLon * s.sigmaLon)));
            sv = max(0.01f, s.sigmaAlt);
        }
        if (diyEkfLock())
        {
            diyEkf.gnssUpdate(s.latDeg, s.lonDeg, s.altMsl + s.geoidSep, sh, sv, fixed);
            diyEkfUnlock();
        }
    }
    if ((changed & 8) && s.headingValid && settings.diyHeadingSource != 1)
    {
        if (diyEkfLock())
        {
            diyEkf.headingUpdate(s.headingDeg, max(0.2f, s.headingSigmaDeg));
            diyEkfUnlock();
        }
    }
    if ((changed & 2) && s.courseValid && settings.diyHeadingSource != 2)
    {
        if (diyEkfLock())
        {
            diyEkf.courseUpdate(s.courseDeg, s.speedMps);
            diyEkfUnlock();
        }
    }
}

//----------------------------------------
// Start / stop
//----------------------------------------
static void diyTiltStart()
{
    diyTiltStarted = true;
    if (diyEkfMutex == nullptr)
        diyEkfMutex = xSemaphoreCreateMutex();
    diyBuildMount();
    diyEkf.reset();
    diyEkf.cfg.motionSpeedMin = settings.diyMotionHeadingMinSpeed;

    if (settings.diyImuType == DIY_IMU_GNSS_INTERNAL)
    {
        diyTiltImuFound = present.gnss_um980;
        if (!diyTiltImuFound)
            snprintf(diyTiltText, sizeof(diyTiltText), "Receiver tilt needs a Unicore UM981S");
        online.imu_diy = diyTiltImuFound;
        return;
    }

    diyTiltImuFound = diyImuIsI2c() ? diyI2cImuBegin() : diyUartImuBegin();
    if (!diyTiltImuFound)
    {
        if (diyImuIsI2c())
            snprintf(diyTiltText, sizeof(diyTiltText), "%s not found on I2C", diyImuTypeNames[settings.diyImuType]);
        systemPrintf("DIY tilt: %s\r\n", diyTiltText);
        return;
    }
    online.imu_diy = true;
    diyImuTaskRun = true;
    if (diyImuTaskHandle == nullptr)
        xTaskCreatePinnedToCore(diyImuTask, "DiyImu", 4096, nullptr, 2, &diyImuTaskHandle, 1);
    systemPrintf("DIY tilt: %s started\r\n", diyImuTypeNames[settings.diyImuType]);
}

static void diyTiltStop()
{
    diyImuTaskRun = false;
    diyTiltStarted = false;
    online.imu_diy = false;
    tiltPositionClear();
    if (diyImuSerial)
        diyImuSerial->end();
    snprintf(diyTiltText, sizeof(diyTiltText), "Off");
}

//----------------------------------------
// UM981S: receiver computes the tip, we only configure it and splice SLANTAPA
// Unicore UM981S Tilt Compensation Instructions R1.1 §2.2: send at every power-up
//----------------------------------------
static void diyUm981sConfigure()
{
#ifdef COMPILE_UM980
    if (!present.gnss_um980 || !online.gnss)
        return;
    GNSS_UM980 *um = (GNSS_UM980 *)gnss;
    char cmd[48];
    um->sendRawCommand("CONFIG INS SLANTMEAS");
    snprintf(cmd, sizeof(cmd), "CONFIG ANTENNADELTAHEN %0.3f", diyLeverM);
    um->sendRawCommand(cmd);
    um->sendRawCommand("SLANTSTATUSA 1");
    um->sendRawCommand("SLANTAPA ONCHANGED");
#endif
}

static void diyUm981sUpdate()
{
    diytilt::GnssSnapshot s;
    diyTapSnapshot(&s);

    // (Re)send the tilt commands at start and whenever SLANTAPA stops (a GNSS reconfigure UNLOGs it)
    if ((millis() - diySlantLastMs > 5000) && (millis() - diySlantConfigMs > 30000))
    {
        diySlantConfigMs = millis();
        diyUm981sConfigure();
    }
    if (s.slantCount != diySlantLastCount)
    {
        diySlantLastCount = s.slantCount;
        diySlantLastMs = millis();
    }
    bool fresh = (millis() - diySlantLastMs) < 2000;
    if (fresh && s.slantValid && gnss->isRTKFix() && s.slantAngleDeg <= settings.diyTiltMaxDeg)
    {
        // SLANTAPA height datum is not stated in the manual. Decide from the GGA: the tip is within a
        // few metres of the antenna, the geoid separation is usually tens of metres.
        double hEll = s.slantHgt;
        double ggaEll = s.altMsl + s.geoidSep;
        if (fabs(s.geoidSep) > 5 && fabs(s.slantHgt - s.altMsl) < fabs(s.slantHgt - ggaEll))
            hEll = s.slantHgt + s.geoidSep; // Reported as MSL
        tiltPositionPublish(s.slantLat, s.slantLon, hEll);
        if (tiltState != TILT_CORRECTING)
            beepDurationMs(1000);
        tiltState = TILT_CORRECTING;
        snprintf(diyTiltText, sizeof(diyTiltText), "UM981S correcting, tilt %0.1f deg az %0.0f", s.slantAngleDeg,
                 s.slantAzimuthDeg);
    }
    else
    {
        tiltPositionClear();
        tiltState = TILT_STARTED;
        snprintf(diyTiltText, sizeof(diyTiltText), "UM981S: get RTK fix, then rock the pole");
    }
}

//----------------------------------------
// Called from tiltUpdate() in loop()
//----------------------------------------
void diyTiltUpdate()
{
    if (settings.enableTiltCompensation == false)
    {
        if (diyTiltStarted)
            diyTiltStop();
        tiltState = TILT_DISABLED;
        return;
    }
    if (!diyTiltStarted)
    {
        diyTiltStart();
        tiltState = TILT_STARTED;
    }
    if (!diyTiltImuFound)
    {
        tiltState = TILT_DISABLED;
        return;
    }

    // Pole length can change at any time in Web Config
    float lever = (settings.antennaHeight_mm + settings.antennaPhaseCenter_mm) / 1000.0f;
    if (fabsf(lever - diyLeverM) > 0.0005f)
    {
        diyLeverM = lever;
        if (diyEkfLock())
        {
            diyEkf.setLever(lever);
            diyEkfUnlock();
        }
        diySlantConfigMs = 0; // UM981S: resend the pole length
    }
    diyEkf.cfg.maxTiltDeg = settings.diyTiltMaxDeg;

    if (settings.diyImuType == DIY_IMU_GNSS_INTERNAL)
    {
        diyUm981sUpdate();
        return;
    }

    bool valid = false;
    double lat = 0, lon = 0, h = 0;
    diytilt::TiltPhase phase = diytilt::PHASE_WAIT_STATIC;
    float tilt = 0, yawSigma = 0, roll = 0, pitch = 0, yaw = 0;
    if (diyEkfLock())
    {
        phase = diyEkf.getPhase();
        valid = diyEkf.tipValid();
        if (valid)
            diyEkf.tipPosition(lat, lon, h);
        tilt = diyEkf.tiltDeg();
        yawSigma = diyEkf.yawSigmaDeg();
        diyEkf.euler(roll, pitch, yaw);
        diyEkfUnlock();
    }

    bool imuAlive = (millis() - diyImuLastSampleMs) < 1000;
    if (valid && imuAlive && gnss->isRTKFix())
    {
        tiltPositionPublish(lat, lon, h);
        if (tiltState != TILT_CORRECTING)
            beepMultiple(2, 300, 200);
        tiltState = TILT_CORRECTING;
        snprintf(diyTiltText, sizeof(diyTiltText), "Correcting: tilt %0.1f deg, yaw %0.0f +-%0.1f deg", tilt, yaw,
                 yawSigma);
    }
    else
    {
        tiltPositionClear();
        tiltState = (phase == diytilt::PHASE_RUNNING) ? TILT_INITIALIZED : TILT_STARTED;
        if (!imuAlive)
            snprintf(diyTiltText, sizeof(diyTiltText), "No data from the IMU (check wiring and baud)");
        else if (!gnss->isRTKFix())
            snprintf(diyTiltText, sizeof(diyTiltText), "Waiting for RTK fix");
        else if (phase == diytilt::PHASE_WAIT_STATIC)
            snprintf(diyTiltText, sizeof(diyTiltText), "Hold the pole still for 2 s");
        else if (phase == diytilt::PHASE_WAIT_ROCK)
            snprintf(diyTiltText, sizeof(diyTiltText), "Rock the pole (tip planted), turn 90 deg, rock again");
        else if (tilt > settings.diyTiltMaxDeg)
            snprintf(diyTiltText, sizeof(diyTiltText), "Tilt %0.1f deg is over the %0.0f deg limit", tilt,
                     settings.diyTiltMaxDeg);
        else
            snprintf(diyTiltText, sizeof(diyTiltText), "Converging: yaw +-%0.1f deg, keep moving the pole", yawSigma);
    }

    static uint32_t lastPrint = 0;
    if (settings.enableImuDebug && !inMainMenu && (millis() - lastPrint) > 1000)
    {
        lastPrint = millis();
        systemPrintf("DIY tilt: %s | roll %0.1f pitch %0.1f yaw %0.1f | IMU %d samples\r\n", diyTiltText, roll, pitch,
                     yaw, diyImuSamples);
    }
}

//----------------------------------------
// Restart the alignment (menu / button): hold still, then rock the pole again
//----------------------------------------
void diyTiltRealign()
{
    if (!diyTiltStarted)
        return;
    if (settings.diyImuType == DIY_IMU_GNSS_INTERNAL)
    {
        diySlantConfigMs = 0; // UM981S: resend the configuration, the receiver re-aligns
        return;
    }
    if (diyEkfLock())
    {
        diyEkf.reset();
        diyEkf.setLever(diyLeverM);
        diyEkfUnlock();
    }
    tiltPositionClear();
}

bool diyTiltIsCorrecting()
{
    return diyTiltStarted && tiltState == TILT_CORRECTING;
}

//----------------------------------------
// 6-position accelerometer calibration (serial menu). Each axis is held pointing up and then down;
// bias = (up + down) / 2 and scale = (up - down) / 2g, applied in the sensor frame before the EKF.
//----------------------------------------
static bool diyWaitKey(uint32_t timeoutMs)
{
    while (systemAvailable())
        systemRead();
    uint32_t start = millis();
    while ((millis() - start) < timeoutMs)
    {
        if (systemAvailable())
        {
            int c = systemRead();
            while (systemAvailable())
                systemRead();
            return (c != 'x') && (c != 'X');
        }
        delay(10);
    }
    return false;
}

bool diyAccelCalibrate()
{
    if (settings.diyImuType == DIY_IMU_NONE || settings.diyImuType == DIY_IMU_IM19 ||
        settings.diyImuType == DIY_IMU_GNSS_INTERNAL)
    {
        systemPrintln("Calibration needs an I2C or UART IMU (not the IM19 or the receiver's internal IMU)");
        return false;
    }
    bool started = diyTiltStarted;
    if (!started)
        diyTiltStart();
    if (!diyTiltImuFound)
    {
        systemPrintf("IMU not found: %s\r\n", diyTiltText);
        if (!started)
            diyTiltStop();
        return false;
    }
    // Measure raw values: clear the old calibration while capturing
    float oldB[3] = {settings.diyAccelBiasX, settings.diyAccelBiasY, settings.diyAccelBiasZ};
    float oldS[3] = {settings.diyAccelScaleX, settings.diyAccelScaleY, settings.diyAccelScaleZ};
    const char *pose[6] = {"+X (arrow X) pointing UP", "+X pointing DOWN", "+Y pointing UP",
                           "+Y pointing DOWN", "+Z (component side) pointing UP", "+Z pointing DOWN"};
    float mean[6] = {0};
    systemPrintln("6-position accelerometer calibration. Rest the IMU (or the pole head) on a still, level surface");
    systemPrintln("in each position. Press a key when it is in place (x = cancel).");
    for (int p = 0; p < 6; p++)
    {
        systemPrintf("Position %d of 6: %s. Press a key... ", p + 1, pose[p]);
        if (!diyWaitKey(120000))
        {
            systemPrintln("cancelled");
            if (!started)
                diyTiltStop();
            return false;
        }
        delay(500); // hands off
        diyCalSum[0] = diyCalSum[1] = diyCalSum[2] = 0;
        diyCalCount = 0;
        diyCalCapture = true;
        delay(2000);
        diyCalCapture = false;
        if (diyCalCount < 20)
        {
            systemPrintln("too few IMU samples, check the IMU");
            if (!started)
                diyTiltStop();
            return false;
        }
        int axis = p / 2;
        // Undo the current correction to get raw values: raw = corrected * scale + bias
        mean[p] = (float)(diyCalSum[axis] / diyCalCount);
        systemPrintf("%0.4f m/s2 (%lu samples)\r\n", mean[p], (unsigned long)diyCalCount);
    }
    const float g = 9.80665f;
    float bias[3], scale[3];
    for (int a = 0; a < 3; a++)
    {
        float up = mean[2 * a], down = mean[2 * a + 1];
        bias[a] = (up + down) / 2;
        scale[a] = (up - down) / (2 * g);
        if (scale[a] < 0.8f || scale[a] > 1.2f || fabsf(bias[a]) > 2.0f)
        {
            systemPrintf("Axis %c looks wrong (up %0.3f, down %0.3f): was the IMU turned the right way? Not saved.\r\n",
                         'X' + a, up, down);
            if (!started)
                diyTiltStop();
            return false;
        }
    }
    (void)oldB;
    (void)oldS;
    settings.diyAccelBiasX = bias[0];
    settings.diyAccelBiasY = bias[1];
    settings.diyAccelBiasZ = bias[2];
    settings.diyAccelScaleX = scale[0];
    settings.diyAccelScaleY = scale[1];
    settings.diyAccelScaleZ = scale[2];
    systemPrintf("Bias X %0.4f Y %0.4f Z %0.4f m/s2, scale X %0.4f Y %0.4f Z %0.4f. Saved.\r\n", bias[0], bias[1],
                 bias[2], scale[0], scale[1], scale[2]);
    if (!started)
        diyTiltStop();
    diyTiltRealign();
    return true;
}

#else  // COMPILE_DIY_TILT
const char *diyTiltStatusText()
{
    return "Not compiled";
}
void diyTiltRealign() {}
bool diyTiltIsCorrecting()
{
    return false;
}
#endif // COMPILE_DIY_TILT
