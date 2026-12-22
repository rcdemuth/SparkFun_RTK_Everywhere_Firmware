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
    return diyrtk::gnssDefaultBaud(type); // LC29H(EA) is 460800: set diyGnssBaud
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
// Per-family setup: shared with RTK Lite (DiyRtkCore/GnssProfiles.h)
//----------------------------------------
class GenericGnssSink : public diyrtk::GnssCmdSink
{
  public:
    GNSS_Generic *g;
    void ascii(const char *line) override
    {
        g->sendAsciiPublic(line);
    }
    void binary(const uint8_t *data, size_t length) override
    {
        g->sendBinaryPublic(data, length);
    }
};

bool GNSS_Generic::runSetupScript()
{
    GenericGnssSink sink;
    sink.g = this;
    diyrtk::gnssSetupScript(_type, diyGnssEspUart(), _rateHz, sink);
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
    GenericGnssSink sink;
    sink.g = this;
    diyrtk::gnssBaudScript(_type, diyGnssEspUart(), baud, sink);
    return true; // Receivers without a documented command keep their rate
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
    GenericGnssSink sink;
    sink.g = this;
    diyrtk::gnssSaveScript(_type, sink);
    return true;
}

#endif // COMPILE_GNSS_GENERIC
