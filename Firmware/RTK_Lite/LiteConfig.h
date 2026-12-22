/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteConfig.h - what RTK Lite compiles in on each MCU family.

  Every feature can be removed at build time with -DLITE_NO_<FEATURE> (tools/targets_lite.txt), e.g.
  to make a build smaller. The defaults below are what fits each target (docs/RTK_LITE.md has the
  measured sizes).
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#pragma once

#define LITE_VERSION "3.5u" // Same as tools/VERSION (checked by tools/build_lite.sh)

#if defined(ARDUINO_ARCH_ESP32)
#define LITE_MCU_ESP32 1
#include <sdkconfig.h>
#if defined(CONFIG_IDF_TARGET_ESP32C3)
#define LITE_MCU_NAME "ESP32-C3"
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
#define LITE_MCU_NAME "ESP32-C6"
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
#define LITE_MCU_NAME "ESP32-S3"
#else
#define LITE_MCU_NAME "ESP32"
#endif
#define LITE_HAS_WIFI 1
#define LITE_HAS_BLE 1 // Arduino BLE (Bluedroid) Nordic UART Service
#if defined(CONFIG_BT_CLASSIC_ENABLED) && defined(CONFIG_BT_SPP_ENABLED) && defined(CONFIG_IDF_TARGET_ESP32)
#define LITE_HAS_SPP 1 // BluetoothSerial (classic ESP32 only)
#endif

#elif defined(ARDUINO_ARCH_RP2040)
#define LITE_MCU_RP2040 1
#if defined(PICO_RP2350)
#define LITE_MCU_NAME "RP2350"
#else
#define LITE_MCU_NAME "RP2040"
#endif
#if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
#define LITE_HAS_WIFI 1
#if defined(ENABLE_BLE)
#define LITE_HAS_BLE 1 // arduino-pico BLE library, BLEServiceUART (Nordic UART Service)
#endif
#if defined(ENABLE_CLASSIC)
#define LITE_HAS_SPP 1 // arduino-pico SerialBT (Bluetooth Classic SPP)
#endif
#endif

#elif defined(ARDUINO_ARCH_NRF52)
#define LITE_MCU_NRF52 1
#define LITE_MCU_NAME "nRF52840"
#define LITE_HAS_BLE 1 // Bluefruit BLEUart (Nordic UART Service)

#else
#error "RTK Lite supports ESP32 (incl. C3/C6), RP2040/RP2350 (arduino-pico) and nRF52840 (Adafruit nRF52)"
#endif

// Optional subsystems (all on by default)
#if !defined(LITE_NO_TILT)
#define LITE_HAS_TILT 1
#endif
#if !defined(LITE_NO_LORA)
#define LITE_HAS_LORA 1
#endif
#if !defined(LITE_NO_U8G2)
#define LITE_HAS_U8G2 1 // SSD1306 / SH1106 / SSD1315 I2C OLEDs
#endif
#if !defined(LITE_NO_LCD)
#define LITE_HAS_LCD 1 // HD44780 16x2 with PCF8574 backpack (hd44780 library)
#endif
#if !defined(LITE_NO_EPD)
#define LITE_HAS_EPD 1 // GxEPD2 e-paper (T-Echo 1.54", 2.13", 2.9")
#endif
#if !defined(LITE_NO_TFT)
#define LITE_HAS_TFT 1 // GFX Library for Arduino: ST7789 / ILI9341 / ST7735
#endif
#if !defined(LITE_NO_NEOPIXEL)
#define LITE_HAS_NEOPIXEL 1
#endif
#if defined(LITE_NO_WIFI)
#undef LITE_HAS_WIFI
#endif
#if defined(LITE_NO_BLE)
#undef LITE_HAS_BLE
#endif
#if defined(LITE_NO_SPP)
#undef LITE_HAS_SPP
#endif
#if defined(LITE_HAS_WIFI) && !defined(LITE_NO_NTRIP)
#define LITE_HAS_NTRIP 1
#endif
