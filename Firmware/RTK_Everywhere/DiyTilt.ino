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
// I2C IMUs
//----------------------------------------
static bool diyI2cWrite(uint8_t reg, uint8_t value)
{
    i2c_0->beginTransmission(diyImuI2cAddress);
    i2c_0->write(reg);
    i2c_0->write(value);
    return i2c_0->endTransmission() == 0;
}

static bool diyI2cRead(uint8_t reg, uint8_t *data, uint8_t count)
{
    i2c_0->beginTransmission(diyImuI2cAddress);
    i2c_0->write(reg);
    if (i2c_0->endTransmission(false) != 0)
        return false;
    if (i2c_0->requestFrom(diyImuI2cAddress, count) != count)
        return false;
    for (int i = 0; i < count; i++)
        data[i] = i2c_0->read();
    return true;
}

static bool diyI2cProbe(uint8_t address, uint8_t whoReg, uint8_t whoValue, uint8_t whoValue2)
{
    diyImuI2cAddress = address;
    uint8_t who = 0;
    if (!diyI2cRead(whoReg, &who, 1))
        return false;
    return (who == whoValue) || (whoValue2 && who == whoValue2);
}

static bool diyI2cImuBegin()
{
    if (online.i2c == false || i2c_0 == nullptr)
    {
        snprintf(diyTiltText, sizeof(diyTiltText), "I2C IMU selected but no I2C pins");
        return false;
    }
    switch (settings.diyImuType)
    {
    case DIY_IMU_ISM330DHCX: // DS13012 Rev 7 §9: WHO_AM_I 0x6B (ISM330DHCX, ASM330LHHX), 0x6C (LSM6DSOX)
        if (!diyI2cProbe(0x6A, 0x0F, 0x6B, 0x6C) && !diyI2cProbe(0x6B, 0x0F, 0x6B, 0x6C))
            return false;
        diyI2cWrite(0x12, 0x01); // CTRL3_C software reset
        delay(20);
        diyI2cWrite(0x12, 0x44); // BDU + IF_INC
        diyI2cWrite(0x10, 0x48); // CTRL1_XL 104 Hz, +-4 g
        diyI2cWrite(0x11, 0x40); // CTRL2_G 104 Hz, +-250 dps
        return true;
    case DIY_IMU_LSM6DSV16X: // DS13510 Rev 4 §9: WHO_AM_I 0x70
        if (!diyI2cProbe(0x6A, 0x0F, 0x70, 0) && !diyI2cProbe(0x6B, 0x0F, 0x70, 0))
            return false;
        diyI2cWrite(0x12, 0x01); // CTRL3 software reset
        delay(20);
        diyI2cWrite(0x12, 0x44); // BDU + IF_INC
        diyI2cWrite(0x10, 0x06); // CTRL1 accel 120 Hz high performance
        diyI2cWrite(0x11, 0x06); // CTRL2 gyro 120 Hz high performance
        diyI2cWrite(0x15, 0x01); // CTRL6 +-250 dps
        diyI2cWrite(0x17, 0x01); // CTRL8 +-4 g
        return true;
    case DIY_IMU_ICM42688: // DS-000347 Rev 1.8 §14: WHO_AM_I (0x75) = 0x47
        if (!diyI2cProbe(0x68, 0x75, 0x47, 0) && !diyI2cProbe(0x69, 0x75, 0x47, 0))
            return false;
        diyI2cWrite(0x76, 0x00); // Bank 0
        diyI2cWrite(0x11, 0x01); // DEVICE_CONFIG soft reset
        delay(5);
        diyI2cWrite(0x4F, 0x68); // GYRO_CONFIG0 +-250 dps, 100 Hz
        diyI2cWrite(0x50, 0x48); // ACCEL_CONFIG0 +-4 g, 100 Hz
        diyI2cWrite(0x4E, 0x0F); // PWR_MGMT0 gyro + accel low noise
        delay(50);
        return true;
    default:
        return false;
    }
}

static bool diyI2cImuRead(diytilt::ImuSample &s)
{
    uint8_t b[12];
    memset(&s, 0, sizeof(s));
    const float d2r = 0.017453292519943295f;
    if (settings.diyImuType == DIY_IMU_ICM42688)
    {
        if (!diyI2cRead(0x1F, b, 12)) // ACCEL_DATA_X1.. then GYRO_DATA, big-endian
            return false;
        for (int i = 0; i < 3; i++)
        {
            int16_t a = (int16_t)((b[2 * i] << 8) | b[2 * i + 1]);
            int16_t g = (int16_t)((b[6 + 2 * i] << 8) | b[6 + 2 * i + 1]);
            s.accel[i] = a / 8192.0f * 9.80665f;
            s.gyro[i] = g / 131.0f * d2r;
        }
    }
    else
    {
        if (!diyI2cRead(0x22, b, 12)) // OUTX_L_G.. then OUTX_L_A, little-endian
            return false;
        for (int i = 0; i < 3; i++)
        {
            int16_t g = (int16_t)(b[2 * i] | (b[2 * i + 1] << 8));
            int16_t a = (int16_t)(b[6 + 2 * i] | (b[6 + 2 * i + 1] << 8));
            s.gyro[i] = g * 0.00875f * d2r;          // 8.75 mdps/LSB at +-250 dps
            s.accel[i] = a * 0.000122f * 9.80665f;  // 0.122 mg/LSB at +-4 g
        }
    }
    s.hasGyro = s.hasAccel = true;
    return true;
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
static bool diyImuIsI2c()
{
    return settings.diyImuType == DIY_IMU_ISM330DHCX || settings.diyImuType == DIY_IMU_LSM6DSV16X ||
           settings.diyImuType == DIY_IMU_ICM42688;
}

static void diyImuTask(void *e)
{
    diytilt::ImuSample s;
    uint32_t lastI2c = 0;
    while (diyImuTaskRun)
    {
        if (diyImuIsI2c())
        {
            if (millis() - lastI2c >= 10) // 100 Hz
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

#else  // COMPILE_DIY_TILT
const char *diyTiltStatusText()
{
    return "Not compiled";
}
#endif // COMPILE_DIY_TILT
