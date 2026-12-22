/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  Lite.h - shared declarations for the RTK Lite sketch.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#pragma once
#include <Arduino.h>
#if defined(ARDUINO_ARCH_NRF52)
#include <Adafruit_TinyUSB.h> // Serial on the Adafruit nRF52 core (research LIBRARIES.md §2.8)
#endif
#include "LiteConfig.h"
#include "LiteBoards.h"
#include <DiyTypes.h>
#include <GnssProfiles.h>
#include <GnssStream.h>
#include <NmeaTap.h>

//----------------------------------------
// Settings (stored as one blob; names in LiteSettings.cpp follow RTK Everywhere's diy* settings)
//----------------------------------------
enum LiteBtMode : uint8_t
{
    LITE_BT_OFF = 0,
    LITE_BT_BLE = 1,  // Nordic UART Service (iOS and Android)
    LITE_BT_SPP = 2,  // Bluetooth Classic SPP (Pico W / Pico 2 W / classic ESP32; Android, Windows)
    LITE_BT_BOTH = 3, // SPP + BLE (classic ESP32 only)
};

enum LiteGnssMode : uint8_t
{
    LITE_MODE_ROVER = 0,
    LITE_MODE_BASE = 1, // RTCM from the receiver goes out on the LoRa link
};

struct LiteSettings
{
    // GNSS
    uint8_t gnssType;     // DIY_GNSS_TYPE_e
    uint32_t gnssBaud;    // MCU <-> receiver, 0 = receiver default / auto-detect
    uint8_t gnssUart;     // Receiver COM port wired to the MCU (1-3)
    float gnssRateHz;     // Position rate requested by the setup script
    bool gnssConfigure;   // Send the setup script when the type, port or rate changes
    uint8_t gnssMode;     // LiteGnssMode
    char gnssRoverCmds[160]; // Extra receiver lines sent after the setup script, ';' separated
    char gnssBaseCmds[160];  // Lines sent at start-up in base mode, ';' separated
    int8_t pinGnssTx, pinGnssRx, pinGnssReset, pinGnssPps, pinGnssWake, pinPowerEnable;
    // I2C
    int8_t pinI2cSda, pinI2cScl;
    // Tilt
    uint8_t imuType; // DIY_IMU_TYPE_e
    uint32_t imuBaud;
    int8_t pinImuTx, pinImuRx;
    float imuMountRoll, imuMountPitch, imuMountYaw;
    uint8_t headingSource; // 0 auto, 1 GNSS motion only, 2 dual antenna only
    float tiltMaxDeg;
    float motionHeadingMinSpeed;
    bool enableTiltCompensation;
    int16_t antennaHeight_mm;     // Pole length
    float antennaPhaseCenter_mm;  // ARP to APC
    bool outputTipAltitude;
    // Bluetooth / USB
    uint8_t btMode; // LiteBtMode
    char btName[24];
    uint32_t btModuleBaud; // External module on the BT UART (plain Pico)
    int8_t pinBtTx, pinBtRx;
    bool usbGnss; // Send the receiver's output to USB
    // Wi-Fi + NTRIP client
    char wifiSsid[33];
    char wifiPassword[65];
    bool ntripEnable;
    char ntripHost[50];
    uint16_t ntripPort;
    char ntripMount[50];
    char ntripUser[50];
    char ntripPassword[50];
    bool ntripSendGga;
    // LoRa
    uint8_t loraType; // DIY_LORA_TYPE_e
    float loraFreqMHz;
    uint16_t loraBwKHz;
    uint8_t loraSf, loraCr;
    int8_t loraPowerDbm;
    uint8_t loraSyncWord;
    float loraTcxoV;
    uint32_t loraUartBaud;
    uint8_t loraChannel;  // EBYTE channel register
    uint8_t loraAirRate;  // EBYTE air rate code
    uint16_t loraAddress; // EBYTE / REYAX address
    uint8_t loraNetworkId; // REYAX network id
    bool loraConfigure;   // Write the module / radio parameters at start-up
    uint8_t loraDutyPct;  // Transmit duty-cycle limit in percent (0 = none; EU 869.4-869.65 MHz: 10)
    int8_t pinSpiSck, pinSpiMosi, pinSpiMiso;
    int8_t pinLoraCs, pinLoraDio1, pinLoraRst, pinLoraBusy, pinLoraTx, pinLoraRx, pinLoraM0, pinLoraM1;
    // Display
    uint8_t displayType; // DIY_DISPLAY_TYPE_e
    uint8_t displayAddress;
    uint8_t displayRotation;
    int8_t pinDisplayCs, pinDisplayDc, pinDisplayRst, pinDisplayBusy, pinDisplayBacklight, pinDisplaySck,
        pinDisplayMosi, pinSdCs;
    // Buttons, LEDs, battery
    int8_t pinButton, pinButton2;
    uint8_t buttonFunction, button2Function, buttonHoldFunction; // DIY_BUTTON_FUNC_e
    int8_t pinStatusLed;
    bool statusLedActiveLow;
    uint8_t ledFunction; // DIY_LED_FUNC_e
    int8_t pinNeoPixel;
    uint8_t neoPixelBrightness;
    int8_t pinBatteryAdc;
    float batteryDividerRatio;
    int8_t pinChargerStat;
    // Command mode
    uint8_t escapeCharacter;
    uint8_t escapeCount;
    uint16_t escapeGuardMs;
    uint8_t debug;
    // Not a user setting: what the setup script was last sent for (type, port, rate, mode)
    uint32_t gnssConfiguredSig;
};

extern LiteSettings settings;
void settingsDefaults(LiteSettings &s);
bool settingsLoad();
bool settingsSave();
float tiltLeverM();

//----------------------------------------
// Ports: USB, BLE, SPP, external BT module. Each can enter AT command mode with the escape sequence.
//----------------------------------------
class LitePort
{
  public:
    const char *name;
    bool commandMode = false;
    explicit LitePort(const char *n) : name(n) {}
    virtual bool begin() { return true; }
    virtual bool connected() = 0;
    virtual int available() = 0;
    virtual int read() = 0;
    virtual size_t write(const uint8_t *d, size_t n) = 0; // must not block
    virtual void poll() {}
    void print(const char *s) { write((const uint8_t *)s, strlen(s)); }
    void printf(const char *fmt, ...);
    // Escape sequence / command line state (LiteCommands.cpp)
    uint32_t lastRxMs = 0;
    uint8_t escapeSeen = 0;
    uint32_t escapeMs = 0;
    char cmd[200];
    uint8_t cmdLen = 0;
    uint32_t cmdModeMs = 0;
    virtual ~LitePort() {}
};

#define LITE_MAX_PORTS 4
extern LitePort *ports[LITE_MAX_PORTS];
extern int portCount;

//----------------------------------------
// Status shared with display, LEDs, AT-Status
//----------------------------------------
struct LiteStatus
{
    bool gnssAlive;          // NMEA within the last 2 s
    uint32_t gnssBaud;       // Current MCU-side baud
    uint32_t gnssBytesIn, gnssBytesOut, rtcmToGnss;
    uint32_t lastRtcmToGnssMs;
    const char *correctionSource; // "Phone", "NTRIP", "LoRa"
    bool tiltCorrecting;
    char tiltText[64];
    bool btConnected;
    bool wifiConnected;
    bool ntripConnected;
    char ntripText[40];
    bool loraOnline;
    uint32_t loraPacketsTx, loraPacketsRx, loraLastRxMs;
    int loraRssi;
    char loraText[40];
    float batteryV;
    int batteryPercent; // -1 unknown
    bool configMode;    // A port is in command mode
    char lastMessage[48];
    uint32_t lastMessageMs;
};
extern LiteStatus status;
extern diytilt::NmeaTap gnssTap;
void statusMessage(const char *fmt, ...);
void logPrintf(const char *fmt, ...); // USB (and every port in command mode)

// LiteGnss.cpp
void gnssBegin();
void gnssUpdate();
void gnssWrite(const uint8_t *d, size_t n, const char *source); // corrections / commands to the receiver
void gnssSendLine(const char *line); // ASCII command line, adds $..*hh when needed and CR LF
int gnssRunSetup(bool force);
void gnssReset();
const char *gnssFixText(uint8_t quality);
bool gnssLatestGga(char *out, size_t size); // Unmodified antenna GGA for NTRIP
extern Stream *gnssSerial;

// LiteLink.cpp
void linksBegin();
void linksUpdate();
void linksWrite(const uint8_t *d, size_t n); // GNSS output to every data port
void linksRestartBluetooth();
bool linksBluetoothConnected();

// LiteCommands.cpp
void commandsUpdate();
void commandsPortInput(LitePort *p, const uint8_t *d, size_t n); // escape detection, data -> GNSS

// LiteNtrip.cpp
void ntripBegin();
void ntripUpdate();
void wifiToggle();

// LiteLora.cpp
void loraBegin();
void loraUpdate();
void loraSendRtcm(const uint8_t *frame, size_t len);
void loraEpochFlush();

// LiteTilt.cpp
void tiltBegin();
void tiltUpdate();
void tiltGnssEvent(int changed);
bool tiltTip(double &lat, double &lon, double &hEll);
void tiltRestart();
Stream *uartForImu(); // the IMU's serial port (null if none)

// LiteDisplay.cpp
void displayBegin();
void displayUpdate();
void displayPump(); // keep data moving while a slow display refreshes
void displayToggleBacklight();

// LiteIo.cpp
void ioBegin();
void ioUpdate();

// UART allocation (LiteGnss.cpp): one spare hardware UART on ESP32 and nRF52840, PIO UARTs on RP2040
enum LiteUartUser
{
    UART_USER_IMU = 0,
    UART_USER_LORA,
    UART_USER_BT,
};
Stream *uartOpen(LiteUartUser user, uint32_t baud, int8_t tx, int8_t rx, size_t rxBuffer);
void uartSetBaud(LiteUartUser user, uint32_t baud);
const char *uartOwnerName();

// Shared SPI bus on the PinSpi* pins (LoRa, TFT); null when the pins are not set
#include <SPI.h>
SPIClass *liteSpi();

// Main loop helper used while something blocks (display refresh, Wi-Fi connect)
void liteYield();
