// DiyRtkCore: shared, platform-independent parts of the DIY RTK builder (RTK Everywhere, RTK Lite and the
// host tests in tools/tilt_host_test).
#pragma once
#include "DiyTypes.h"      // hardware enums and names
#include "PoleTiltEkf.h"   // 12-state pole tilt EKF
#include "ImuParsers.h"    // UART IMU frame parsers
#include "ImuI2c.h"        // I2C IMU register drivers
#include "NmeaTap.h"       // GGA / RMC / GST / heading tap
#include "NmeaTipSplice.h" // pole-tip position into GGA / GNS / RMC / GLL
#include "GnssProfiles.h"  // receiver setup scripts
#include "GnssStream.h"    // NMEA / RTCM / UBX demultiplexer, RTCM packetizer
#include "LinkCodecs.h"    // base64, NTRIP, EBYTE and REYAX framing
