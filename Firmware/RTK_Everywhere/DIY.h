/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  DIY.h  (DIY builder fork)
  Receiver and IMU choices for the RTK_DIY product variant. The numbers are stored in settings
  (diyGnssType, diyImuType) and used by Web Config, so only add new values at the end.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/

#ifndef __DIY_H__
#define __DIY_H__

typedef enum
{
    DIY_GNSS_AUTO = 0,   // Auto-detect LG290P, ZED-F9P, ZED-X20P, UM98x (in that order)
    DIY_GNSS_LG290P,     // Quectel LG290P / LG580P / LG680P (Waveshare, SparkFun, AliExpress boards)
    DIY_GNSS_UM980,      // Unicore UM980 / UM981 / UM981S / UM982 / UM960 (WitMotion WTRTK-980/982, gnss.store, ...)
    DIY_GNSS_ZED_F9P,    // u-blox ZED-F9P (needs I2C for configuration + UART for data)
    DIY_GNSS_ZED_X20P,   // u-blox ZED-X20P (I2C + UART)
    DIY_GNSS_MOSAIC_X5,  // Septentrio mosaic-X5 (only on builds with COMPILE_MOSAICX5)
    DIY_GNSS_BYNAV,      // Bynav M10/M20/M20D/M21, WitMotion WTRTK-M10/M20/M20D (NMEA, Bynav commands)
    DIY_GNSS_COMNAV,     // ComNav / SinoGNSS K8xx / K9xx boards (NMEA, ComNav commands)
    DIY_GNSS_ALLYSTAR,   // Allystar TAU1312 / TAU13xx (NMEA, HD binary config)
    DIY_GNSS_SKYTRAQ,    // SkyTraq PX1122R / PX1172R(H) (NMEA, Phoenix binary config)
    DIY_GNSS_LC29H,      // Quectel LC29H DA / EA / BA (NMEA, PAIR commands)
    DIY_GNSS_NMEA_ONLY,  // Any receiver that already outputs NMEA: no configuration is sent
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
    "Bynav M10/M20/M21, WitMotion WTRTK-M10/M20",
    "ComNav / SinoGNSS K8xx / K9xx",
    "Allystar TAU1312",
    "SkyTraq PX1122R / PX1172RH",
    "Quectel LC29H (DA/EA/BA)",
    "Other NMEA receiver (no configuration)",
};
static_assert(sizeof(diyGnssTypeNames) / sizeof(diyGnssTypeNames[0]) == DIY_GNSS_TYPE_MAX, "diyGnssTypeNames");

typedef enum
{
    DIY_IMU_NONE = 0,
    DIY_IMU_IM19,          // FMI IM19 (SparkFun Torch/Flex tilt module): upstream Tilt.ino path
    DIY_IMU_GNSS_INTERNAL, // Receiver's own tilt engine: Unicore UM981S (SLANTAPA)
    DIY_IMU_HIPNUC,        // Hipnuc CH010/CH040/HI12/HI13 (UART, HI91 frames)
    DIY_IMU_WITMOTION,     // WitMotion HWT901B / WT901C / WT61 (UART, 0x55 protocol)
    DIY_IMU_BNO08X_RVC,    // CEVA BNO085/BNO086 in UART-RVC mode (bubble-level grade)
    DIY_IMU_YESENSE,       // Yesense YIS130/YIS100 (UART, experimental: protocol from vendor code)
    DIY_IMU_ISM330DHCX,    // ST ISM330DHCX / ASM330LHHX / LSM6DSOX (I2C 0x6A/0x6B)
    DIY_IMU_LSM6DSV16X,    // ST LSM6DSV16X (I2C 0x6A/0x6B)
    DIY_IMU_ICM42688,      // TDK ICM-42688-P (I2C 0x68/0x69)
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
};
static_assert(sizeof(diyImuTypeNames) / sizeof(diyImuTypeNames[0]) == DIY_IMU_TYPE_MAX, "diyImuTypeNames");

#endif // __DIY_H__
