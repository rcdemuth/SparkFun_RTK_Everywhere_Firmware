/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
GNSS_Generic.ino  (DIY builder fork)

  See GNSS_Generic.h. Commands below are taken from the vendor manuals cited there; strings
  marked "computed" were assembled from the documented syntax (see GNSS_PROTOCOLS.md).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifdef COMPILE_GNSS_GENERIC

//----------------------------------------
// Factory default baud of each family (0 = use 115200)
//----------------------------------------
uint32_t genericDefaultBaud(uint8_t type)
{
    switch (type)
    {
    case DIY_GNSS_LC29H:
        return 115200; // DA/BA. LC29H(EA) is 460800: set diyGnssBaud
    default:
        return 115200; // Bynav (WitMotion WTRTK-M), ComNav, Allystar, SkyTraq
    }
}

void genericNewClass()
{
    gnss = (GNSS *)new GNSS_Generic(settings.diyGnssType);
}

//----------------------------------------
// Low level output
//----------------------------------------
void GNSS_Generic::sendAscii(const char *line)
{
    if (serialGNSS == nullptr)
        return;
    serialGNSS->write((const uint8_t *)line, strlen(line));
    serialGNSS->write((const uint8_t *)"\r\n", 2);
    if (settings.debugGnss)
        systemPrintf("GNSS_Generic > %s\r\n", line);
    delay(60); // Receivers need a moment between commands
}

void GNSS_Generic::sendNmeaWithChecksum(const char *body)
{
    uint8_t cs = 0;
    for (const char *p = body; *p; p++)
        cs ^= (uint8_t)*p;
    char line[128];
    snprintf(line, sizeof(line), "$%s*%02X", body, cs);
    sendAscii(line);
}

void GNSS_Generic::sendBinary(const uint8_t *data, size_t length)
{
    if (serialGNSS == nullptr)
        return;
    serialGNSS->write(data, length);
    if (settings.debugGnss)
        systemPrintf("GNSS_Generic > %d binary bytes\r\n", (int)length);
    delay(60);
}

//----------------------------------------
// Per-family setup: NMEA GGA/RMC/GSA/GST on the ESP32 port at the fix rate, rover, save
//----------------------------------------
bool GNSS_Generic::runSetupScript()
{
    char line[96];
    char period[12];
    snprintf(period, sizeof(period), "%0.2f", 1.0 / _rateHz);
    int com = diyGnssEspUart();

    switch (_type)
    {
    case DIY_GNSS_BYNAV:
        // Bynav UG017 V2.1: SERIALCONFIG §3.1.21, INTERFACEMODE §3.1.11, LOG §3.1.14, SAVECONFIG §3.1.20
        snprintf(line, sizeof(line), "INTERFACEMODE COM%d AUTO AUTO", com);
        sendAscii(line);
        for (const char *msg : {"GPGGA", "GPRMC"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME %s", com, msg, period);
            sendAscii(line);
        }
        for (const char *msg : {"GPGSA", "GPGST", "GPGSV"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME 1", com, msg);
            sendAscii(line);
        }
        // Dual-antenna boards (M20D/M21D) report heading; single-antenna boards reject this
        snprintf(line, sizeof(line), "LOG COM%d HEADINGA ONTIME 1", com);
        sendAscii(line);
        sendAscii("SAVECONFIG");
        break;

    case DIY_GNSS_COMNAV:
        // ComNav OEM Reference Manual Rev 1.8: LOG §3.2.15, SAVECONFIG §3.2.35. Port form by analogy (UNVERIFIED)
        for (const char *msg : {"GPGGA", "GPRMC"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME %s", com, msg, period);
            sendAscii(line);
        }
        for (const char *msg : {"GPGSA", "GPGST", "GPGSV"})
        {
            snprintf(line, sizeof(line), "LOG COM%d %s ONTIME 1", com, msg);
            sendAscii(line);
        }
        snprintf(line, sizeof(line), "LOG COM%d HEADINGA ONCHANGED", com); // Dual-antenna boards only
        sendAscii(line);
        sendAscii("SAVECONFIG");
        break;

    case DIY_GNSS_LC29H:
        // LC29H protocol V1.5: PAIR062 §2.4.13 (GGA 0, GSA 2, RMC 4), PQTMCFGRCVRMODE §2.3.14, PQTMSAVEPAR
        // GST is not available on the RTK variants. The fix rate is left at the variant default (DA: 1 Hz only)
        sendNmeaWithChecksum("PAIR062,0,1");
        sendNmeaWithChecksum("PAIR062,2,1");
        sendNmeaWithChecksum("PAIR062,4,1");
        sendNmeaWithChecksum("PQTMCFGRCVRMODE,W,1");
        sendNmeaWithChecksum("PQTMSAVEPAR");
        break;

    case DIY_GNSS_ALLYSTAR: {
        // Allystar protocol V2.3 §5.4.2 CFG-MSG: GGA every fix (computed; GSA/RMC/GSV are on by default)
        static const uint8_t ggaOn[] = {0xF1, 0xD9, 0x06, 0x01, 0x03, 0x00, 0xF0, 0x00, 0x01, 0xFB, 0x10};
        // §5.4.4 CFG-CFG save baud + NMEA rates (doc example)
        static const uint8_t save[] = {0xF1, 0xD9, 0x06, 0x09, 0x08, 0x00, 0x00, 0x00,
                                       0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x1A, 0x07};
        sendBinary(ggaOn, sizeof(ggaOn));
        sendBinary(save, sizeof(save));
        break;
    }

    case DIY_GNSS_SKYTRAQ: {
        // SkyTraq AN0037: 0x64/0x3B NMEA interval, attribute 1 = SRAM+FLASH (GGA doc example, others computed)
        static const uint8_t gga[] = {0xA0, 0xA1, 0x00, 0x07, 0x64, 0x3B, 0x47, 0x47, 0x41, 0x01, 0x01, 0x1E, 0x0D, 0x0A};
        static const uint8_t rmc[] = {0xA0, 0xA1, 0x00, 0x07, 0x64, 0x3B, 0x52, 0x4D, 0x43, 0x01, 0x01, 0x03, 0x0D, 0x0A};
        static const uint8_t gsa[] = {0xA0, 0xA1, 0x00, 0x07, 0x64, 0x3B, 0x47, 0x53, 0x41, 0x01, 0x01, 0x0A, 0x0D, 0x0A};
        static const uint8_t gst[] = {0xA0, 0xA1, 0x00, 0x07, 0x64, 0x3B, 0x47, 0x53, 0x54, 0x01, 0x01, 0x1F, 0x0D, 0x0A};
        sendBinary(gga, sizeof(gga));
        sendBinary(rmc, sizeof(rmc));
        sendBinary(gsa, sizeof(gsa));
        sendBinary(gst, sizeof(gst));
        break;
    }

    default: // DIY_GNSS_NMEA_ONLY: nothing is sent
        break;
    }
    _configured = true;
    return true;
}

bool GNSS_Generic::configureBase()
{
    systemPrintln("Base mode is not supported for this receiver by the DIY generic driver");
    return false;
}

void GNSS_Generic::menuMessages()
{
    systemPrintln("NMEA output is set by the DIY receiver setup script (GGA, RMC, GSA, GST).");
}

void GNSS_Generic::begin()
{
    if (serialGNSS == nullptr)
    {
        systemPrintln("GNSS UART not started");
        return;
    }
    online.gnss = true; // Data flows as soon as the UART is open
    systemPrintf("GNSS: %s (DIY generic NMEA driver)\r\n",
                 diyGnssTypeNames[_type < DIY_GNSS_TYPE_MAX ? _type : DIY_GNSS_NMEA_ONLY]);
}

bool GNSS_Generic::setRate(double secondsBetweenSolutions)
{
    if (secondsBetweenSolutions <= 0)
        return false;
    _rateHz = 1.0 / secondsBetweenSolutions;
    if (_configured)
        runSetupScript();
    return true;
}

bool GNSS_Generic::setBaudRateComm(uint32_t baud)
{
    char line[64];
    int com = diyGnssEspUart();
    switch (_type)
    {
    case DIY_GNSS_BYNAV:
        snprintf(line, sizeof(line), "SERIALCONFIG COM%d %lu", com, (unsigned long)baud);
        sendAscii(line);
        return true;
    case DIY_GNSS_COMNAV:
        snprintf(line, sizeof(line), "COM COM%d %lu", com, (unsigned long)baud);
        sendAscii(line);
        return true;
    default:
        return true; // Leave the receiver at its current rate
    }
}

//----------------------------------------
// State from the NMEA tap
//----------------------------------------
static diytilt::GnssSnapshot genericSnap()
{
    diytilt::GnssSnapshot s;
    diyTapSnapshot(&s);
    return s;
}

double GNSS_Generic::getLatitude()
{
    return genericSnap().latDeg;
}
double GNSS_Generic::getLongitude()
{
    return genericSnap().lonDeg;
}
double GNSS_Generic::getAltitude()
{
    return genericSnap().altMsl;
}
double GNSS_Generic::getGeoidalSeparation()
{
    return genericSnap().geoidSep;
}
float GNSS_Generic::getHorizontalAccuracy()
{
    diytilt::GnssSnapshot s = genericSnap();
    if (s.gstValid)
        return sqrtf(s.sigmaLat * s.sigmaLat + s.sigmaLon * s.sigmaLon);
    // No GST: rough figure by solution type
    switch (s.quality)
    {
    case 4:
        return 0.02;
    case 5:
        return 0.3;
    case 2:
        return 0.8;
    case 1:
        return 2.5;
    default:
        return 99.0;
    }
}
uint8_t GNSS_Generic::getFixType()
{
    diytilt::GnssSnapshot s = genericSnap();
    if (s.quality == 0 || !s.ggaValid)
        return 0;
    return 3; // 3D
}
uint8_t GNSS_Generic::getCarrierSolution()
{
    uint8_t q = genericSnap().quality;
    return (q == 4) ? 2 : ((q == 5) ? 1 : 0);
}
uint8_t GNSS_Generic::getSatellitesInView()
{
    return genericSnap().satellites;
}
uint16_t GNSS_Generic::getYear()
{
    return genericSnap().year;
}
uint8_t GNSS_Generic::getMonth()
{
    return genericSnap().month;
}
uint8_t GNSS_Generic::getDay()
{
    return genericSnap().day;
}
uint8_t GNSS_Generic::getHour()
{
    return genericSnap().hour;
}
uint8_t GNSS_Generic::getMinute()
{
    return genericSnap().minute;
}
uint8_t GNSS_Generic::getSecond()
{
    return genericSnap().second;
}
uint8_t GNSS_Generic::getMillisecond()
{
    return (uint8_t)(genericSnap().millisecond / 10); // Upstream convention: hundredths fit in a byte
}
bool GNSS_Generic::isValidDate()
{
    diytilt::GnssSnapshot s = genericSnap();
    return s.year >= 2024 && s.month >= 1 && s.day >= 1;
}
bool GNSS_Generic::isValidTime()
{
    return genericSnap().rmcValid;
}
bool GNSS_Generic::isFixed()
{
    return genericSnap().quality > 0;
}
bool GNSS_Generic::isRTKFix()
{
    return genericSnap().quality == 4;
}
bool GNSS_Generic::isRTKFloat()
{
    return genericSnap().quality == 5;
}
bool GNSS_Generic::isDgpsFixed()
{
    return genericSnap().quality == 2;
}
uint16_t GNSS_Generic::getFixAgeMilliseconds()
{
    uint32_t age = millis() - diyTapLastGgaMs;
    return (age > 65000) ? 65000 : (uint16_t)age;
}
const char *GNSS_Generic::getId()
{
    return diyGnssTypeNames[_type < DIY_GNSS_TYPE_MAX ? _type : DIY_GNSS_NMEA_ONLY];
}
void GNSS_Generic::printModuleInfo()
{
    systemPrintf("GNSS receiver: %s, generic NMEA driver, %0.1f Hz\r\n", getId(), _rateHz);
}
int GNSS_Generic::pushRawData(uint8_t *dataToSend, int dataLength)
{
    if (serialGNSS == nullptr)
        return 0;
    return serialGNSS->write(dataToSend, dataLength); // RTCM corrections in
}
bool GNSS_Generic::reset()
{
    gpioGnssReset();
    delay(200);
    gpioGnssBoot();
    return true;
}
bool GNSS_Generic::saveConfiguration()
{
    switch (_type)
    {
    case DIY_GNSS_BYNAV:
    case DIY_GNSS_COMNAV:
        sendAscii("SAVECONFIG");
        break;
    case DIY_GNSS_LC29H:
        sendNmeaWithChecksum("PQTMSAVEPAR");
        break;
    default:
        break;
    }
    return true;
}

#endif // COMPILE_GNSS_GENERIC
