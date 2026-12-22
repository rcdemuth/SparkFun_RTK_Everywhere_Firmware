/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteSettings.cpp - defaults, flash storage and the setting table used by the AT commands.

  Storage: ESP32 Preferences (NVS), RP2040/RP2350 EEPROM emulation (last 4 KB of flash),
  nRF52840 InternalFS (LittleFS) file /rtklite.cfg. One blob with a header; a blob of another
  size or version is ignored and the defaults are used.

  AT names: the RTK Everywhere setting name without its "diy" prefix (AT-GnssType = diyGnssType,
  AT-PinGnssTx = diyPinGnssTx); the full names (AT-diyGnssType, AT-ntripClientCasterHost,
  AT-antennaHeight ...) are accepted as aliases.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#include "Lite.h"
#include "LiteSettingsTable.h"

#if defined(LITE_MCU_ESP32)
#include <Preferences.h>
#elif defined(LITE_MCU_RP2040)
#include <EEPROM.h>
#elif defined(LITE_MCU_NRF52)
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>
using namespace Adafruit_LittleFS_Namespace;
#endif

LiteSettings settings;

static const uint32_t kMagic = 0x4C4B5452; // "RTKL"
static const uint16_t kVersion = 1;

struct BlobHeader
{
    uint32_t magic;
    uint16_t size;
    uint16_t version;
    uint32_t checksum;
};

static uint32_t blobChecksum(const LiteSettings &s)
{
    const uint8_t *p = (const uint8_t *)&s;
    uint32_t h = 2166136261u; // FNV-1a
    for (size_t i = 0; i < sizeof(s); i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

void settingsDefaults(LiteSettings &s)
{
    memset(&s, 0, sizeof(s));
    s.gnssType = LB_GNSS_TYPE;
    s.gnssBaud = LB_GNSS_BAUD;
    s.gnssUart = 1;
    s.gnssRateHz = 1.0f;
    s.gnssConfigure = true;
    s.gnssMode = LITE_MODE_ROVER;
    s.pinGnssTx = LB_GNSS_TX;
    s.pinGnssRx = LB_GNSS_RX;
    s.pinGnssReset = LB_GNSS_RESET;
    s.pinGnssPps = LB_GNSS_PPS;
    s.pinGnssWake = LB_GNSS_WAKE;
    s.pinPowerEnable = LB_POWER_EN;
    s.pinI2cSda = LB_I2C_SDA;
    s.pinI2cScl = LB_I2C_SCL;

    s.imuType = DIY_IMU_NONE;
    s.imuBaud = 0;
    s.pinImuTx = LB_IMU_TX;
    s.pinImuRx = LB_IMU_RX;
    s.headingSource = 0;
    s.tiltMaxDeg = 30.0f;
    s.motionHeadingMinSpeed = 0.3f;
    s.enableTiltCompensation = true;
    s.antennaHeight_mm = 1800; // RTK Everywhere default pole length
    s.antennaPhaseCenter_mm = 0;
    s.outputTipAltitude = false;

#if defined(LITE_HAS_BLE)
    s.btMode = LITE_BT_BLE;
#elif defined(LITE_HAS_SPP)
    s.btMode = LITE_BT_SPP;
#else
    s.btMode = (LB_BT_RX >= 0) ? LITE_BT_SPP : LITE_BT_OFF; // external module
#endif
    s.btModuleBaud = 9600; // HC-05 / HM-10 data-mode default; BlueSMiRF v2 is 115200
    s.pinBtTx = LB_BT_TX;
    s.pinBtRx = LB_BT_RX;
    s.usbGnss = true;

    strcpy(s.ntripHost, "rtk2go.com"); // RTK Everywhere default caster
    s.ntripPort = 2101;
    s.ntripSendGga = true;

    s.loraType = LB_LORA_TYPE;
    s.loraFreqMHz = 915.0f;
    s.loraBwKHz = 250;  // LORA_RADIOS.md §1.4: SF7 / BW250 carries dual-band MSM4 at 1 Hz
    s.loraSf = 7;
    s.loraCr = 5;
    s.loraPowerDbm = 10; // Low by default: check your band's rules before raising it (docs/RTK_LITE.md)
    s.loraSyncWord = 0x12; // RadioLib private sync word
    s.loraTcxoV = LB_LORA_TCXO;
    s.loraUartBaud = 115200;
    s.loraChannel = 65; // E22-900: 850.125 + 65 = 915.125 MHz
    s.loraAirRate = 7;  // E22 62.5 kbps
    s.loraAddress = 0;
    s.loraNetworkId = 18; // REYAX default
    s.loraConfigure = true;
    s.loraDutyPct = 0;
    s.pinSpiSck = LB_SPI_SCK;
    s.pinSpiMosi = LB_SPI_MOSI;
    s.pinSpiMiso = LB_SPI_MISO;
    s.pinLoraCs = LB_LORA_CS;
    s.pinLoraDio1 = LB_LORA_DIO1;
    s.pinLoraRst = LB_LORA_RST;
    s.pinLoraBusy = LB_LORA_BUSY;
    s.pinLoraTx = LB_LORA_TX;
    s.pinLoraRx = LB_LORA_RX;
    s.pinLoraM0 = LB_LORA_M0;
    s.pinLoraM1 = LB_LORA_M1;

    s.displayType = LB_DISPLAY;
    s.displayAddress = 0x3C;
    s.displayRotation = 0;
    s.pinDisplayCs = LB_DISP_CS;
    s.pinDisplayDc = LB_DISP_DC;
    s.pinDisplayRst = LB_DISP_RST;
    s.pinDisplayBusy = LB_DISP_BUSY;
    s.pinDisplayBacklight = LB_DISP_BL;
    s.pinDisplaySck = LB_DISP_SCK;
    s.pinDisplayMosi = LB_DISP_MOSI;
    s.pinSdCs = LB_SD_CS;

    s.pinButton = LB_BUTTON;
    s.pinButton2 = LB_BUTTON2;
    s.buttonFunction = DIY_BTN_BT_PAIRING;
    s.button2Function = DIY_BTN_ZERO_TILT_IMU;
    s.buttonHoldFunction = DIY_BTN_GNSS_MODE_SWITCH;
    s.pinStatusLed = LB_LED;
    s.statusLedActiveLow = LB_LED_ACTIVE_LOW;
    s.ledFunction = DIY_LED_RTK_FIX_STATUS;
    s.pinNeoPixel = LB_NEOPIXEL;
    s.neoPixelBrightness = 32;
    s.pinBatteryAdc = LB_BATTERY_ADC;
    s.batteryDividerRatio = LB_BATTERY_RATIO;
    s.pinChargerStat = -1;

    s.escapeCharacter = '$'; // BlueSMiRF v2 default: $$$ after a quiet period
    s.escapeCount = 3;
    s.escapeGuardMs = 1000;
    s.debug = 0;
}

static bool blobValid(const BlobHeader &h, const LiteSettings &s)
{
    return h.magic == kMagic && h.size == sizeof(LiteSettings) && h.version == kVersion && h.checksum == blobChecksum(s);
}

#if defined(LITE_MCU_ESP32)
bool settingsLoad()
{
    Preferences p;
    if (!p.begin("rtklite", true))
        return false;
    BlobHeader h;
    LiteSettings s;
    bool ok = p.getBytes("hdr", &h, sizeof(h)) == sizeof(h) && p.getBytes("cfg", &s, sizeof(s)) == sizeof(s) &&
              blobValid(h, s);
    p.end();
    if (ok)
        settings = s;
    return ok;
}
bool settingsSave()
{
    Preferences p;
    if (!p.begin("rtklite", false))
        return false;
    BlobHeader h = {kMagic, (uint16_t)sizeof(LiteSettings), kVersion, blobChecksum(settings)};
    bool ok = p.putBytes("cfg", &settings, sizeof(settings)) == sizeof(settings) &&
              p.putBytes("hdr", &h, sizeof(h)) == sizeof(h);
    p.end();
    return ok;
}

#elif defined(LITE_MCU_RP2040)
static const size_t kEepromSize = 4096;
static_assert(sizeof(BlobHeader) + sizeof(LiteSettings) <= kEepromSize, "settings do not fit the EEPROM sector");
bool settingsLoad()
{
    EEPROM.begin(kEepromSize);
    BlobHeader h;
    LiteSettings s;
    EEPROM.get(0, h);
    EEPROM.get(sizeof(h), s);
    if (!blobValid(h, s))
        return false;
    settings = s;
    return true;
}
bool settingsSave()
{
    EEPROM.begin(kEepromSize);
    BlobHeader h = {kMagic, (uint16_t)sizeof(LiteSettings), kVersion, blobChecksum(settings)};
    EEPROM.put(0, h);
    EEPROM.put(sizeof(h), settings);
    return EEPROM.commit();
}

#elif defined(LITE_MCU_NRF52)
static const char *kFile = "/rtklite.cfg";
bool settingsLoad()
{
    if (!InternalFS.begin())
        return false;
    File f(InternalFS);
    if (!f.open(kFile, FILE_O_READ))
        return false;
    BlobHeader h;
    LiteSettings s;
    bool ok = f.read(&h, sizeof(h)) == (int)sizeof(h) && f.read(&s, sizeof(s)) == (int)sizeof(s) && blobValid(h, s);
    f.close();
    if (ok)
        settings = s;
    return ok;
}
bool settingsSave()
{
    if (!InternalFS.begin())
        return false;
    InternalFS.remove(kFile);
    File f(InternalFS);
    if (!f.open(kFile, FILE_O_WRITE))
        return false;
    BlobHeader h = {kMagic, (uint16_t)sizeof(LiteSettings), kVersion, blobChecksum(settings)};
    bool ok = f.write((const uint8_t *)&h, sizeof(h)) == sizeof(h) &&
              f.write((const uint8_t *)&settings, sizeof(settings)) == sizeof(settings);
    f.close();
    return ok;
}
#endif

float tiltLeverM()
{
    return (settings.antennaHeight_mm + settings.antennaPhaseCenter_mm) / 1000.0f;
}

//----------------------------------------
// Setting table
//----------------------------------------
#define S(f) &settings.f, sizeof(settings.f)
const SettingEntry settingTable[] = {
    // name                  alias (RTK Everywhere)        type       storage                 min     max    flags
    {"GnssType", "diyGnssType", ST_U8, S(gnssType), 0, DIY_GNSS_TYPE_MAX - 1, SF_REBOOT},
    {"GnssBaud", "diyGnssBaud", ST_U32, S(gnssBaud), 0, 921600, SF_REBOOT},
    {"GnssUart", "diyGnssUart", ST_U8, S(gnssUart), 1, 3, SF_REBOOT},
    {"GnssRate", nullptr, ST_FLOAT, S(gnssRateHz), 0.1f, 20, SF_REBOOT},
    {"GnssConfigure", nullptr, ST_BOOL, S(gnssConfigure), 0, 1, 0},
    {"GnssMode", nullptr, ST_U8, S(gnssMode), 0, 1, SF_REBOOT},
    {"GnssRoverCmds", nullptr, ST_STRING, S(gnssRoverCmds), 0, 0, SF_REBOOT},
    {"GnssBaseCmds", nullptr, ST_STRING, S(gnssBaseCmds), 0, 0, SF_REBOOT},
    {"PinGnssTx", "diyPinGnssTx", ST_PIN, S(pinGnssTx), -1, 127, SF_REBOOT},
    {"PinGnssRx", "diyPinGnssRx", ST_PIN, S(pinGnssRx), -1, 127, SF_REBOOT},
    {"PinGnssReset", "diyPinGnssReset", ST_PIN, S(pinGnssReset), -1, 127, SF_REBOOT},
    {"PinGnssPps", "diyPinGnssPps", ST_PIN, S(pinGnssPps), -1, 127, SF_REBOOT},
    {"PinGnssWake", nullptr, ST_PIN, S(pinGnssWake), -1, 127, SF_REBOOT},
    {"PinPowerEnable", nullptr, ST_PIN, S(pinPowerEnable), -1, 127, SF_REBOOT},
    {"PinI2cSda", "diyPinI2cSda", ST_PIN, S(pinI2cSda), -1, 127, SF_REBOOT},
    {"PinI2cScl", "diyPinI2cScl", ST_PIN, S(pinI2cScl), -1, 127, SF_REBOOT},

    {"ImuType", "diyImuType", ST_U8, S(imuType), 0, DIY_IMU_TYPE_MAX - 1, SF_REBOOT},
    {"ImuBaud", "diyImuBaud", ST_U32, S(imuBaud), 0, 921600, SF_REBOOT},
    {"PinImuTx", "diyPinImuTx", ST_PIN, S(pinImuTx), -1, 127, SF_REBOOT},
    {"PinImuRx", "diyPinImuRx", ST_PIN, S(pinImuRx), -1, 127, SF_REBOOT},
    {"ImuMountRoll", "diyImuMountRoll", ST_FLOAT, S(imuMountRoll), -180, 180, SF_REBOOT},
    {"ImuMountPitch", "diyImuMountPitch", ST_FLOAT, S(imuMountPitch), -180, 180, SF_REBOOT},
    {"ImuMountYaw", "diyImuMountYaw", ST_FLOAT, S(imuMountYaw), -180, 180, SF_REBOOT},
    {"HeadingSource", "diyHeadingSource", ST_U8, S(headingSource), 0, 2, 0},
    {"TiltMaxDeg", "diyTiltMaxDeg", ST_FLOAT, S(tiltMaxDeg), 1, 60, 0},
    {"MotionHeadingMinSpeed", "diyMotionHeadingMinSpeed", ST_FLOAT, S(motionHeadingMinSpeed), 0.05f, 5, SF_REBOOT},
    {"EnableTilt", "enableTiltCompensation", ST_BOOL, S(enableTiltCompensation), 0, 1, 0},
    {"AntennaHeight", "antennaHeight", ST_I16, S(antennaHeight_mm), 0, 10000, 0},
    {"AntennaPhaseCenter", "antennaPhaseCenter", ST_FLOAT, S(antennaPhaseCenter_mm), -200, 500, 0},
    {"OutputTipAltitude", "outputTipAltitude", ST_BOOL, S(outputTipAltitude), 0, 1, 0},

    {"BtMode", nullptr, ST_U8, S(btMode), 0, 3, SF_REBOOT},
    {"BtName", nullptr, ST_STRING, S(btName), 0, 0, SF_REBOOT},
    {"BtModuleBaud", nullptr, ST_U32, S(btModuleBaud), 1200, 921600, SF_REBOOT},
    {"PinBtTx", nullptr, ST_PIN, S(pinBtTx), -1, 127, SF_REBOOT},
    {"PinBtRx", nullptr, ST_PIN, S(pinBtRx), -1, 127, SF_REBOOT},
    {"UsbGnss", nullptr, ST_BOOL, S(usbGnss), 0, 1, 0},

    {"WifiSsid", "wifiNetwork_0SSID", ST_STRING, S(wifiSsid), 0, 0, SF_REBOOT},
    {"WifiPassword", "wifiNetwork_0Password", ST_STRING, S(wifiPassword), 0, 0, SF_REBOOT | SF_SECRET},
    {"NtripEnable", "enableNtripClient", ST_BOOL, S(ntripEnable), 0, 1, SF_REBOOT},
    {"NtripHost", "ntripClientCasterHost", ST_STRING, S(ntripHost), 0, 0, SF_REBOOT},
    {"NtripPort", "ntripClientCasterPort", ST_U16, S(ntripPort), 1, 65535, SF_REBOOT},
    {"NtripMount", "ntripClientMountPoint", ST_STRING, S(ntripMount), 0, 0, SF_REBOOT},
    {"NtripUser", "ntripClientCasterUser", ST_STRING, S(ntripUser), 0, 0, SF_REBOOT},
    {"NtripPassword", "ntripClientCasterUserPW", ST_STRING, S(ntripPassword), 0, 0, SF_REBOOT | SF_SECRET},
    {"NtripSendGga", "ntripClientTransmitGGA", ST_BOOL, S(ntripSendGga), 0, 1, 0},

    {"LoraType", nullptr, ST_U8, S(loraType), 0, DIY_LORA_TYPE_MAX - 1, SF_REBOOT},
    {"LoraFreq", nullptr, ST_FLOAT, S(loraFreqMHz), 137, 1020, SF_REBOOT},
    {"LoraBw", nullptr, ST_U16, S(loraBwKHz), 7, 500, SF_REBOOT},
    {"LoraSf", nullptr, ST_U8, S(loraSf), 5, 12, SF_REBOOT},
    {"LoraCr", nullptr, ST_U8, S(loraCr), 5, 8, SF_REBOOT},
    {"LoraPower", nullptr, ST_I8, S(loraPowerDbm), -9, 22, SF_REBOOT},
    {"LoraSyncWord", nullptr, ST_U8, S(loraSyncWord), 0, 255, SF_REBOOT},
    {"LoraTcxo", nullptr, ST_FLOAT, S(loraTcxoV), 0, 3.3f, SF_REBOOT},
    {"LoraUartBaud", nullptr, ST_U32, S(loraUartBaud), 1200, 115200, SF_REBOOT},
    {"LoraChannel", nullptr, ST_U8, S(loraChannel), 0, 255, SF_REBOOT},
    {"LoraAirRate", nullptr, ST_U8, S(loraAirRate), 0, 7, SF_REBOOT},
    {"LoraAddress", nullptr, ST_U16, S(loraAddress), 0, 65535, SF_REBOOT},
    {"LoraNetworkId", nullptr, ST_U8, S(loraNetworkId), 0, 18, SF_REBOOT},
    {"LoraConfigure", nullptr, ST_BOOL, S(loraConfigure), 0, 1, SF_REBOOT},
    {"LoraDutyCycle", nullptr, ST_U8, S(loraDutyPct), 0, 100, SF_REBOOT},
    {"PinSpiSck", "diyPinSpiSck", ST_PIN, S(pinSpiSck), -1, 127, SF_REBOOT},
    {"PinSpiMosi", "diyPinSpiMosi", ST_PIN, S(pinSpiMosi), -1, 127, SF_REBOOT},
    {"PinSpiMiso", "diyPinSpiMiso", ST_PIN, S(pinSpiMiso), -1, 127, SF_REBOOT},
    {"PinLoraCs", nullptr, ST_PIN, S(pinLoraCs), -1, 127, SF_REBOOT},
    {"PinLoraDio1", nullptr, ST_PIN, S(pinLoraDio1), -1, 127, SF_REBOOT},
    {"PinLoraRst", nullptr, ST_PIN, S(pinLoraRst), -1, 127, SF_REBOOT},
    {"PinLoraBusy", nullptr, ST_PIN, S(pinLoraBusy), -1, 127, SF_REBOOT},
    {"PinLoraTx", nullptr, ST_PIN, S(pinLoraTx), -1, 127, SF_REBOOT},
    {"PinLoraRx", nullptr, ST_PIN, S(pinLoraRx), -1, 127, SF_REBOOT},
    {"PinLoraM0", nullptr, ST_PIN, S(pinLoraM0), -1, 127, SF_REBOOT},
    {"PinLoraM1", nullptr, ST_PIN, S(pinLoraM1), -1, 127, SF_REBOOT},

    {"DisplayType", "diyDisplayType", ST_U8, S(displayType), 0, DIY_DISPLAY_TYPE_MAX - 1, SF_REBOOT},
    {"DisplayAddress", nullptr, ST_U8, S(displayAddress), 0, 127, SF_REBOOT},
    {"DisplayRotation", nullptr, ST_U8, S(displayRotation), 0, 3, SF_REBOOT},
    {"PinDisplayCs", nullptr, ST_PIN, S(pinDisplayCs), -1, 127, SF_REBOOT},
    {"PinDisplayDc", nullptr, ST_PIN, S(pinDisplayDc), -1, 127, SF_REBOOT},
    {"PinDisplayRst", nullptr, ST_PIN, S(pinDisplayRst), -1, 127, SF_REBOOT},
    {"PinDisplayBusy", nullptr, ST_PIN, S(pinDisplayBusy), -1, 127, SF_REBOOT},
    {"PinDisplayBacklight", nullptr, ST_PIN, S(pinDisplayBacklight), -1, 127, SF_REBOOT},
    {"PinDisplaySck", nullptr, ST_PIN, S(pinDisplaySck), -1, 127, SF_REBOOT},
    {"PinDisplayMosi", nullptr, ST_PIN, S(pinDisplayMosi), -1, 127, SF_REBOOT},
    {"PinSdCs", "diyPinSdCs", ST_PIN, S(pinSdCs), -1, 127, SF_REBOOT},

    {"PinButton", "diyPinButton", ST_PIN, S(pinButton), -1, 127, SF_REBOOT},
    {"PinButton2", nullptr, ST_PIN, S(pinButton2), -1, 127, SF_REBOOT},
    {"ButtonFunction", nullptr, ST_U8, S(buttonFunction), 0, DIY_BTN_FUNC_MAX - 1, 0},
    {"Button2Function", nullptr, ST_U8, S(button2Function), 0, DIY_BTN_FUNC_MAX - 1, 0},
    {"ButtonHoldFunction", nullptr, ST_U8, S(buttonHoldFunction), 0, DIY_BTN_FUNC_MAX - 1, 0},
    {"PinStatusLed", "diyPinStatusLed", ST_PIN, S(pinStatusLed), -1, 127, SF_REBOOT},
    {"StatusLedActiveLow", "diyStatusLedActiveLow", ST_BOOL, S(statusLedActiveLow), 0, 1, 0},
    {"LedFunction", nullptr, ST_U8, S(ledFunction), 0, DIY_LED_FUNC_MAX - 1, 0},
    {"PinNeoPixel", nullptr, ST_PIN, S(pinNeoPixel), -1, 127, SF_REBOOT},
    {"NeoPixelBrightness", nullptr, ST_U8, S(neoPixelBrightness), 0, 255, 0},
    {"PinBatteryAdc", "diyPinBatteryAdc", ST_PIN, S(pinBatteryAdc), -1, 127, SF_REBOOT},
    {"BatteryDividerRatio", "diyBatteryDividerRatio", ST_FLOAT, S(batteryDividerRatio), 1, 20, 0},
    {"PinChargerStat", "diyPinChargerStat", ST_PIN, S(pinChargerStat), -1, 127, SF_REBOOT},

    {"EscapeCharacter", nullptr, ST_CHAR, S(escapeCharacter), 0x21, 0x7E, 0},
    {"EscapeCount", nullptr, ST_U8, S(escapeCount), 2, 10, 0},
    {"EscapeGuardMs", nullptr, ST_U16, S(escapeGuardMs), 0, 10000, 0},
    {"Debug", nullptr, ST_U8, S(debug), 0, 3, 0},
};
#undef S
const int settingCount = sizeof(settingTable) / sizeof(settingTable[0]);

static bool nameEq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return false;
    return *a == *b;
}

const SettingEntry *settingFind(const char *name)
{
    const char *bare = (strncasecmp(name, "diy", 3) == 0) ? name + 3 : name;
    for (int i = 0; i < settingCount; i++)
    {
        const SettingEntry &e = settingTable[i];
        if (nameEq(e.name, name) || nameEq(e.name, bare) || (e.alias && nameEq(e.alias, name)))
            return &e;
    }
    return nullptr;
}

bool settingSet(const SettingEntry *e, const char *value)
{
    char *end = nullptr;
    switch (e->type)
    {
    case ST_STRING:
        if (strlen(value) >= e->size)
            return false;
        strcpy((char *)e->ptr, value);
        return true;
    case ST_CHAR:
        if (strlen(value) != 1 || value[0] < e->min || value[0] > e->max)
            return false;
        *(uint8_t *)e->ptr = (uint8_t)value[0];
        return true;
    case ST_BOOL: {
        bool v;
        if (!strcasecmp(value, "1") || !strcasecmp(value, "true") || !strcasecmp(value, "on") || !strcasecmp(value, "yes"))
            v = true;
        else if (!strcasecmp(value, "0") || !strcasecmp(value, "false") || !strcasecmp(value, "off") ||
                 !strcasecmp(value, "no"))
            v = false;
        else
            return false;
        *(bool *)e->ptr = v;
        return true;
    }
    case ST_FLOAT: {
        float v = strtof(value, &end);
        if (end == value || *end || v < e->min || v > e->max)
            return false;
        *(float *)e->ptr = v;
        return true;
    }
    default: {
        long v = strtol(value, &end, 0);
        if (end == value || *end || v < (long)e->min || v > (long)e->max)
            return false;
        switch (e->type)
        {
        case ST_U8:
            *(uint8_t *)e->ptr = (uint8_t)v;
            break;
        case ST_I8:
        case ST_PIN:
            *(int8_t *)e->ptr = (int8_t)v;
            break;
        case ST_U16:
            *(uint16_t *)e->ptr = (uint16_t)v;
            break;
        case ST_I16:
            *(int16_t *)e->ptr = (int16_t)v;
            break;
        case ST_U32:
            *(uint32_t *)e->ptr = (uint32_t)strtoul(value, nullptr, 0);
            break;
        }
        return true;
    }
    }
}

void settingFormat(const SettingEntry *e, char *out, size_t n)
{
    switch (e->type)
    {
    case ST_STRING:
        if ((e->flags & SF_SECRET) && *(const char *)e->ptr)
            snprintf(out, n, "********");
        else
            snprintf(out, n, "%s", (const char *)e->ptr);
        break;
    case ST_CHAR:
        snprintf(out, n, "%c", *(const uint8_t *)e->ptr);
        break;
    case ST_BOOL:
        snprintf(out, n, "%d", *(const bool *)e->ptr ? 1 : 0);
        break;
    case ST_FLOAT:
        snprintf(out, n, "%g", (double)*(const float *)e->ptr);
        break;
    case ST_U8:
        snprintf(out, n, "%u", *(const uint8_t *)e->ptr);
        break;
    case ST_I8:
    case ST_PIN:
        snprintf(out, n, "%d", *(const int8_t *)e->ptr);
        break;
    case ST_U16:
        snprintf(out, n, "%u", *(const uint16_t *)e->ptr);
        break;
    case ST_I16:
        snprintf(out, n, "%d", *(const int16_t *)e->ptr);
        break;
    case ST_U32:
        snprintf(out, n, "%lu", (unsigned long)*(const uint32_t *)e->ptr);
        break;
    }
}
