/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  DiyTypes.h - receiver, IMU, display, LoRa and input choices shared by RTK Everywhere DIY,
  RTK Lite and the Studio. The numbers are stored in settings and sent by Web Config / the
  Studio, so ONLY ADD NEW VALUES AT THE END of each list.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#pragma once
#include <stdint.h>

typedef enum
{
    DIY_GNSS_AUTO = 0,   // Auto-detect LG290P, ZED-F9P, ZED-X20P, UM98x (full firmware)
    DIY_GNSS_LG290P,     // Quectel LG290P / LG580P / LG680P
    DIY_GNSS_UM980,      // Unicore UM980 / UM981 / UM981S / UM982 / UM960
    DIY_GNSS_ZED_F9P,    // u-blox ZED-F9P
    DIY_GNSS_ZED_X20P,   // u-blox ZED-X20P
    DIY_GNSS_MOSAIC_X5,  // Septentrio mosaic-X5
    DIY_GNSS_BYNAV,      // Bynav M10/M20/M21/M22, WitMotion WTRTK-M10/M20
    DIY_GNSS_COMNAV,     // ComNav / SinoGNSS K8xx (K802, K803, K827) / K9xx (K901, K902, K922)
    DIY_GNSS_ALLYSTAR,   // Allystar TAU1312 / TAU1308 / TAU1201 (Cynosure III/IV, HD binary)
    DIY_GNSS_SKYTRAQ,    // SkyTraq PX1122R / PX1172R / PX1172RH (Phoenix, AN0037)
    DIY_GNSS_LC29H,      // Quectel LC29H DA / EA / BA
    DIY_GNSS_NMEA_ONLY,  // Any receiver that already outputs NMEA: no configuration is sent
    DIY_GNSS_LG69T,      // Quectel LG69T AM / AP (RTK) - small PQTM set, 460800
    DIY_GNSS_TESEO,      // ST Teseo-LIV4F (dual-band PVT + RTCM DGNSS, no on-module RTK)
    DIY_GNSS_CM260R,     // ICOE CM260R (NMEA, ICOE protocol not public)
    DIY_GNSS_NAVSPARK,   // NavSpark NS-HP-GL / NS-HP-5 (SkyTraq Venus 8, AN0028)
    // Add new receivers above this line
    DIY_GNSS_TYPE_MAX,
} DIY_GNSS_TYPE_e;

static const char *const diyGnssTypeNames[] = {
    "Auto-detect (LG290P, ZED-F9P/X20P, UM98x)",
    "Quectel LG290P / LG580P / LG680P",
    "Unicore UM980 / UM981S / UM982 / UM960",
    "u-blox ZED-F9P",
    "u-blox ZED-X20P",
    "Septentrio mosaic-X5",
    "Bynav M10/M20/M21/M22, WitMotion WTRTK-M",
    "ComNav / SinoGNSS K802/K803/K827/K9xx",
    "Allystar TAU1312 / TAU1308",
    "SkyTraq PX1122R / PX1172R(H)",
    "Quectel LC29H (DA/EA/BA)",
    "Other NMEA receiver (no configuration)",
    "Quectel LG69T (AM/AP)",
    "ST Teseo-LIV4F (DGNSS, not RTK)",
    "ICOE CM260R",
    "NavSpark NS-HP-GL / NS-HP-5",
};
static_assert(sizeof(diyGnssTypeNames) / sizeof(diyGnssTypeNames[0]) == DIY_GNSS_TYPE_MAX, "diyGnssTypeNames");

typedef enum
{
    DIY_IMU_NONE = 0,
    DIY_IMU_IM19,          // FMI IM19 (UART): upstream Tilt.ino path
    DIY_IMU_GNSS_INTERNAL, // Receiver's own tilt engine: Unicore UM981S (SLANTAPA)
    DIY_IMU_HIPNUC,        // Hipnuc CH010/CH040/HI12/HI13 (UART, HI91)
    DIY_IMU_WITMOTION,     // WitMotion HWT901B / WT901C / WT61 (UART, 0x55)
    DIY_IMU_BNO08X_RVC,    // CEVA BNO085/BNO086 UART-RVC
    DIY_IMU_YESENSE,       // Yesense YIS130/YIS100 (UART, experimental)
    DIY_IMU_ISM330DHCX,    // ST ISM330DHCX / ASM330LHHX / LSM6DSOX (I2C)
    DIY_IMU_LSM6DSV16X,    // ST LSM6DSV16X (I2C)
    DIY_IMU_ICM42688,      // TDK ICM-42688-P (I2C)
    DIY_IMU_ICM20948,      // TDK ICM-20948 (I2C)
    DIY_IMU_BNO08X_I2C,    // CEVA BNO085/BNO086 over I2C (SH-2)
    DIY_IMU_MPU6050,       // InvenSense MPU-6050 / MPU-6500 / MPU-9250 (I2C)
    // Add new IMUs above this line
    DIY_IMU_TYPE_MAX,
} DIY_IMU_TYPE_e;

static const char *const diyImuTypeNames[] = {
    "None",
    "FMI IM19 (UART)",
    "Receiver internal tilt (UM981S)",
    "Hipnuc CH040 / HI12 / CH010 (UART)",
    "WitMotion HWT901B / WT901C (UART)",
    "BNO085 / BNO086 UART-RVC (bubble level grade)",
    "Yesense YIS130 / YIS100 (UART, experimental)",
    "ST ISM330DHCX / ASM330LHHX / LSM6DSOX (I2C)",
    "ST LSM6DSV16X (I2C)",
    "TDK ICM-42688-P (I2C)",
    "TDK ICM-20948 (I2C)",
    "BNO085 / BNO086 (I2C, SH-2)",
    "MPU-6050 / MPU-6500 / MPU-9250 (I2C)",
};
static_assert(sizeof(diyImuTypeNames) / sizeof(diyImuTypeNames[0]) == DIY_IMU_TYPE_MAX, "diyImuTypeNames");

// Displays (diyDisplayType). 1 and 2 use the upstream SparkFun OLED screens; the rest use DiyDisplay.
typedef enum
{
    DIY_DISPLAY_NONE = 0,
    DIY_DISPLAY_SPARKFUN_OLED_128X64, // Upstream RTK Everywhere screens (SSD1306 via SparkFun Qwiic OLED)
    DIY_DISPLAY_SPARKFUN_OLED_64X48,
    DIY_DISPLAY_SSD1306_128X64,       // I2C (0.96"): upstream screens in RTK Everywhere, U8g2 in RTK Lite
    DIY_DISPLAY_SH1106_128X64,        // U8g2, I2C (1.3")
    DIY_DISPLAY_SSD1306_72X40,        // U8g2, I2C (0.42" ESP32-C3 OLED boards)
    DIY_DISPLAY_SSD1306_128X32,       // U8g2, I2C (0.91")
    DIY_DISPLAY_SSD1315_128X64,       // SSD1306-compatible (keypad/encoder combo boards): as SSD1306_128X64
    DIY_DISPLAY_ILI9341_240X320,      // SPI TFT (CYD original)
    DIY_DISPLAY_ILI9342_320X240,      // SPI TFT (M5Stack Core2 / CoreS3)
    DIY_DISPLAY_ST7789_240X320,       // SPI TFT (2.4"/2.8", CYD2USB, ES3C28P)
    DIY_DISPLAY_ST7789_135X240,       // SPI TFT (TTGO/TENSTAR T-Display 1.14")
    DIY_DISPLAY_ST7789_172X320,       // SPI TFT (Waveshare ESP32-C6-LCD-1.47)
    DIY_DISPLAY_ST7789_170X320_I80,   // 8-bit parallel TFT (LilyGO T-Display-S3)
    DIY_DISPLAY_ST7735S_128X160,      // SPI TFT (1.8")
    DIY_DISPLAY_EPD_213_SSD1680,      // e-paper 2.13" 122x250 (GxEPD2_213_BN; Heltec Wireless Paper V1.0)
    DIY_DISPLAY_EPD_154_SSD1681,      // e-paper 1.54" 200x200 (GxEPD2_154_D67; LilyGO T-Echo)
    DIY_DISPLAY_EPD_290_SSD1680,      // e-paper 2.9" 128x296 (GxEPD2_290_BS)
    DIY_DISPLAY_LCD1602_I2C,          // HD44780 16x2 with PCF8574 backpack
    DIY_DISPLAY_LCD1602_PARALLEL,     // HD44780 16x2, 4-bit GPIO
    DIY_DISPLAY_EPD_213_HELTEC_V11,   // Heltec Wireless Paper V1.1+ panel (JD79656 / SSD1682 class)
    DIY_DISPLAY_ST7796_320X480,       // SPI TFT 3.5" (CYD ESP32-3248S035)
    // Add new displays above this line
    DIY_DISPLAY_TYPE_MAX,
} DIY_DISPLAY_TYPE_e;

static const char *const diyDisplayTypeNames[] = {
    "None",
    "OLED 128x64 (SparkFun screens)",
    "OLED 64x48 (SparkFun screens)",
    "SSD1306 128x64 I2C OLED",
    "SH1106 128x64 I2C OLED (1.3 in)",
    "SSD1306 72x40 I2C OLED (0.42 in)",
    "SSD1306 128x32 I2C OLED",
    "SSD1315 128x64 OLED (keypad / encoder boards)",
    "ILI9341 240x320 SPI TFT",
    "ILI9342C 320x240 SPI TFT (M5Stack)",
    "ST7789 240x320 SPI TFT",
    "ST7789 135x240 SPI TFT (T-Display)",
    "ST7789 172x320 SPI TFT (Waveshare 1.47)",
    "ST7789 170x320 parallel TFT (T-Display-S3)",
    "ST7735S 128x160 SPI TFT",
    "E-paper 2.13 in SSD1680",
    "E-paper 1.54 in SSD1681",
    "E-paper 2.9 in SSD1680",
    "LCD 1602 I2C (PCF8574)",
    "LCD 1602 parallel 4-bit",
    "E-paper 2.13 in Heltec V1.1+",
    "ST7796 320x480 SPI TFT (3.5 in CYD)",
};
static_assert(sizeof(diyDisplayTypeNames) / sizeof(diyDisplayTypeNames[0]) == DIY_DISPLAY_TYPE_MAX, "diyDisplayTypeNames");

typedef enum
{
    DIY_TOUCH_NONE = 0,
    DIY_TOUCH_XPT2046, // Resistive, SPI (CYD)
    DIY_TOUCH_FT6336,  // Capacitive, I2C 0x38 (M5Stack, ES3C28P; FT5x06 family)
    DIY_TOUCH_CST816,  // Capacitive, I2C 0x15 (T-Display-S3 touch)
    DIY_TOUCH_GT911,   // Capacitive, I2C 0x5D / 0x14 (CYD ESP32-3248S035C)
    DIY_TOUCH_TYPE_MAX,
} DIY_TOUCH_TYPE_e;
static const char *const diyTouchTypeNames[] = {"None", "XPT2046", "FT6336", "CST816", "GT911"};
static_assert(sizeof(diyTouchTypeNames) / sizeof(diyTouchTypeNames[0]) == DIY_TOUCH_TYPE_MAX, "diyTouchTypeNames");

typedef enum
{
    DIY_LORA_NONE = 0,
    DIY_LORA_SX1262,       // SPI (Heltec V3, T-Beam Supreme, Wireless Paper, T-Echo, Waveshare/EBYTE E22-SPI)
    DIY_LORA_SX1276,       // SPI SX1276/SX1278 (LilyGO LoRa32, RFM95W, Ra-02)
    DIY_LORA_EBYTE_E22,    // UART transparent (M0/M1 mode pins)
    DIY_LORA_EBYTE_E32,    // UART transparent (M0/M1 mode pins)
    DIY_LORA_REYAX_RYLR,   // UART AT commands (RYLR998 / RYLR896)
    DIY_LORA_TYPE_MAX,
} DIY_LORA_TYPE_e;

static const char *const diyLoraTypeNames[] = {
    "None", "SX1262 (SPI)", "SX1276 / SX1278 (SPI)", "EBYTE E22 (UART)", "EBYTE E32 (UART)", "REYAX RYLR998 / RYLR896 (UART)",
};
static_assert(sizeof(diyLoraTypeNames) / sizeof(diyLoraTypeNames[0]) == DIY_LORA_TYPE_MAX, "diyLoraTypeNames");

// Button functions (same order as the Studio's SwitchFunction list)
typedef enum
{
    DIY_BTN_NONE = 0,
    DIY_BTN_POWER_SLEEP,
    DIY_BTN_MENU_NEXT,
    DIY_BTN_MENU_PREV,
    DIY_BTN_MENU_SELECT,
    DIY_BTN_MENU_BACK,
    DIY_BTN_GNSS_MODE_SWITCH,  // Rover <-> Base
    DIY_BTN_COMMS_MODE_SWITCH, // Bluetooth SPP / BLE / both
    DIY_BTN_BT_PAIRING,        // Restart Bluetooth so a new phone can pair
    DIY_BTN_FIRMWARE_UPDATE,   // Web Config (Wi-Fi AP) for firmware upload
    DIY_BTN_MARK_WAYPOINT,     // Log the current position as a waypoint (SD / serial)
    DIY_BTN_ZERO_TILT_IMU,     // Restart tilt alignment (hold still, then rock)
    DIY_BTN_TOGGLE_WIFI_AP,
    DIY_BTN_DISPLAY_BACKLIGHT,
    DIY_BTN_BASE_RESTART_SURVEY,
    DIY_BTN_FUNC_MAX,
} DIY_BUTTON_FUNC_e;

// Status LED functions (same order as the Studio's LedFunction list, plus tilt)
typedef enum
{
    DIY_LED_NONE = 0,
    DIY_LED_POWER_BATTERY,
    DIY_LED_BT_STATUS,
    DIY_LED_RTK_FIX_STATUS,
    DIY_LED_NTRIP_CORR_STATUS,
    DIY_LED_GNSS_MODE,
    DIY_LED_BASE_CASTER_STATUS,
    DIY_LED_SD_LOGGING,
    DIY_LED_WIFI_STATUS,
    DIY_LED_CUSTOM_HEARTBEAT,
    DIY_LED_TILT_STATUS,
    DIY_LED_FUNC_MAX,
} DIY_LED_FUNC_e;

typedef enum
{
    DIY_STRIP_NONE = 0,
    DIY_STRIP_WS2812B,
    DIY_STRIP_SK6812,
    DIY_STRIP_APA102,
    DIY_STRIP_TYPE_MAX,
} DIY_STRIP_TYPE_e;

// Board power / PMIC handling done before the display, LoRa and GNSS start
typedef enum
{
    DIY_POWER_NONE = 0,
    DIY_POWER_HELTEC_VEXT,      // GPIO low turns Vext on (OLED / e-paper / sensors)
    DIY_POWER_ENABLE_PIN_HIGH,  // e.g. LilyGO T-Display-S3 PIN_POWER_ON
    DIY_POWER_M5_CORES3,        // AXP2101 + AW9523B
    DIY_POWER_M5_CORE2,         // AXP192
    DIY_POWER_TBEAM_SUPREME,    // AXP2101 rails for GNSS, LoRa, OLED, SD
    DIY_POWER_TYPE_MAX,
} DIY_POWER_TYPE_e;
static const char *const diyPowerTypeNames[] = {"None", "Heltec Vext", "Enable pin high", "M5Stack CoreS3",
                                                "M5Stack Core2", "T-Beam Supreme"};
static_assert(sizeof(diyPowerTypeNames) / sizeof(diyPowerTypeNames[0]) == DIY_POWER_TYPE_MAX, "diyPowerTypeNames");
