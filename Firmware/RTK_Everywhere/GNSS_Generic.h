/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
GNSS_Generic.h  (DIY builder fork)

  A GNSS layer for receivers without a SparkFun driver. It sends a short, documented setup
  script for the receiver family (NMEA messages on the ESP32 port, rate, rover mode, save),
  then works from the NMEA the receiver outputs (GGA, RMC, GST). RTCM corrections from NTRIP,
  ESP-NOW or LoRa are written to the same UART. Base mode is not supported for these receivers.

  Families and their command sources (docs/hardware/GNSS_PROTOCOLS.md):
    Bynav M10/M20/M21, WitMotion WTRTK-M10/M20  Bynav UG017 Interface Protocol V2.1
    ComNav / SinoGNSS K8xx/K9xx                 ComNav OEM Board Reference Manual Rev 1.8
    Allystar TAU1312                            Allystar Receiver Protocol Specification V2.3
    SkyTraq PX1122R / PX1172RH                  SkyTraq AN0037 v1.4.69
    Quectel LC29H                               LC29H&LC79H GNSS Protocol Specification V1.5
    Other NMEA receivers                        nothing is sent
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef __GNSS_GENERIC_H__
#define __GNSS_GENERIC_H__

#ifdef COMPILE_GNSS_GENERIC

class GNSS_Generic : public GNSS_None
{
  private:
    uint8_t _type;            // DIY_GNSS_TYPE_e
    float _rateHz = 1.0;
    bool _configured = false;

    void sendAscii(const char *line);                    // Adds \r\n
    void sendNmeaWithChecksum(const char *body);         // body without $ and *hh
    void sendBinary(const uint8_t *data, size_t length); // Raw frame
    bool runSetupScript();

  public:
    void sendAsciiPublic(const char *line)
    {
        sendAscii(line);
    }
    void sendBinaryPublic(const uint8_t *data, size_t length)
    {
        sendBinary(data, length);
    }
    GNSS_Generic(uint8_t type) : GNSS_None(), _type(type)
    {
    }

    void begin() override;
    bool configure() override
    {
        return runSetupScript();
    }
    bool configureRover() override
    {
        return runSetupScript();
    }
    bool configureBase() override;
    bool baudIsAllowed(uint32_t baudRate) override
    {
        return (baudRate >= 9600 && baudRate <= 921600);
    }
    uint32_t baudGetMinimum() override
    {
        return 9600;
    }
    uint32_t baudGetMaximum() override
    {
        return 921600;
    }
    bool fixRateIsAllowed(uint32_t fixRateMs) override
    {
        return (fixRateMs >= 100 && fixRateMs <= 10000);
    }
    uint32_t fixRateGetMinimumMs() override
    {
        return 100;
    }
    uint32_t fixRateGetMaximumMs() override
    {
        return 10000;
    }
    double getRateS() override
    {
        return 1.0 / _rateHz;
    }
    bool setRate(double secondsBetweenSolutions) override;

    // Position and time from the NMEA tap
    double getLatitude() override;
    double getLongitude() override;
    double getAltitude() override;
    double getGeoidalSeparation() override;
    float getHorizontalAccuracy() override;
    uint8_t getFixType() override;
    uint8_t getCarrierSolution() override;
    uint8_t getSatellitesInView() override;
    uint16_t getYear() override;
    uint8_t getMonth() override;
    uint8_t getDay() override;
    uint8_t getHour() override;
    uint8_t getMinute() override;
    uint8_t getSecond() override;
    uint8_t getMillisecond() override;
    bool isValidDate() override;
    bool isValidTime() override;
    bool isConfirmedDate() override
    {
        return isValidDate();
    }
    bool isConfirmedTime() override
    {
        return isValidTime();
    }
    bool isFixed() override;
    bool isRTKFix() override;
    bool isRTKFloat() override;
    bool isDgpsFixed() override;
    bool isFullyResolved() override
    {
        return isRTKFix();
    }
    uint16_t getFixAgeMilliseconds() override;
    bool gnssInRoverMode() override
    {
        return true;
    }
    uint8_t getActiveMessageCount() override
    {
        return 4;
    }
    const char *getId() override;
    void printModuleInfo() override;
    int pushRawData(uint8_t *dataToSend, int dataLength) override;
    bool reset() override;
    bool saveConfiguration() override;
    bool setMessagesNMEA() override
    {
        return true; // Part of the setup script
    }
    bool setMessagesRTCMRover() override
    {
        return true;
    }
    bool standby() override
    {
        return true;
    }
    void createMessageList(String &returnText) override
    {
        returnText = "GGA,RMC,GSA,GST (configured by the receiver setup script)";
    }
    void menuMessages() override;
    bool setBaudRateComm(uint32_t baud) override;
};

#endif // COMPILE_GNSS_GENERIC
#endif // __GNSS_GENERIC_H__
