/*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
  LiteBoards.h - pin defaults per board, selected with -DLITE_BOARD_<ID> (tools/targets_lite.txt).

  Pins are Arduino pin numbers of each core (ESP32: GPIO, RP2040: GPn, nRF52840: port * 32 + pin).
  -1 = not connected. Every pin is a setting (AT-Pin...=), these are only the factory values.
  Sources (read-only research, 2026-12-22):
    [OB] research/boards3/OTHER_BOARDS.md + other_boards.json
    [DB] research/boards2/DISPLAY_BOARDS.md + display_boards.json
    [BJ] tools/boards.json (RTK Everywhere DIY profiles)
  Pins marked "Lite" are this firmware's own choice for a function the research did not assign.
=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=*/
#pragma once
#include <DiyTypes.h>

#if defined(LITE_BOARD_YD_ESP32_C3)
// [OB] §2a YD-ESP32-C3 (ESP32-C3-MINI-1, DevKitM-1 header). Every header GPIO is used by this plan.
#define LB_ID "yd-esp32-c3"
#define LB_NAME "YD-ESP32-C3 (ESP32-C3-MINI-1, 4 MB)"
#define LB_GNSS_TX 6
#define LB_GNSS_RX 7
#define LB_GNSS_PPS 3
#define LB_GNSS_RESET 0
#define LB_IMU_TX 10 // UART0 remapped
#define LB_IMU_RX 1
#define LB_I2C_SDA 4
#define LB_I2C_SCL 5
#define LB_BUTTON 9 // BOOT
#define LB_BUTTON2 2 // pull-up, keep released at reset (strapping)
#define LB_NEOPIXEL 8 // addressable RGB on GPIO8

#elif defined(LITE_BOARD_ESP32_C3_SUPERMINI)
// [OB] §2b ESP32-C3 SuperMini (community sources only)
#define LB_ID "esp32-c3-supermini"
#define LB_NAME "ESP32-C3 SuperMini (4 MB)"
#define LB_GNSS_TX 21
#define LB_GNSS_RX 20
#define LB_GNSS_PPS 3
#define LB_GNSS_RESET 10
#define LB_IMU_TX 6
#define LB_IMU_RX 7
#define LB_I2C_SDA 4
#define LB_I2C_SCL 5
#define LB_BUTTON 9
#define LB_BUTTON2 2
#define LB_LED 8
#define LB_LED_ACTIVE_LOW 1

#elif defined(LITE_BOARD_ESP32_C3_OLED_12864)
// [DB] §11 ESP32-C3 OLED board (ABrobot / 01Space). OLED SSD1306 on I2C SDA 5 / SCL 6 at 0x3C.
// The common board is 72x40 (0.42"); the Studio lists 128x64 (0.96", [U]). AT-DisplayType=5 for 72x40.
#define LB_ID "esp32-c3-oled-12864"
#define LB_NAME "ESP32-C3 OLED (0.96\" 128x64 / 0.42\" 72x40)"
#define LB_GNSS_TX 21
#define LB_GNSS_RX 20
#define LB_GNSS_PPS 3
#define LB_IMU_TX 7
#define LB_IMU_RX 10
#define LB_I2C_SDA 5
#define LB_I2C_SCL 6
#define LB_BUTTON 9 // BOOT
#define LB_BUTTON2 4
#define LB_LED 8 // ABrobot blue LED, active low
#define LB_LED_ACTIVE_LOW 1
#define LB_DISPLAY DIY_DISPLAY_SSD1306_128X64

#elif defined(LITE_BOARD_ESP32_C6_DEVKIT)
// [OB] §3 ESP32-C6-DevKitC-1 / nanoESP32-C6 (valid on both)
#define LB_ID "esp32-c6-devkit"
#define LB_NAME "ESP32-C6-DevKitC-1 / nanoESP32-C6"
#define LB_GNSS_TX 10
#define LB_GNSS_RX 11
#define LB_GNSS_PPS 2
#define LB_GNSS_RESET 3
#define LB_IMU_TX 18 // UART0 remapped, 16/17 stay with the USB bridge
#define LB_IMU_RX 19
#define LB_I2C_SDA 23
#define LB_I2C_SCL 22
#define LB_BUTTON 9 // BOOT
#define LB_BUTTON2 7
#define LB_LED 6 // external LED
#define LB_NEOPIXEL 8
#define LB_SPI_SCK 21 // Lite: SPI LoRa module on the J3 header
#define LB_SPI_MOSI 20
#define LB_SPI_MISO 15
#define LB_LORA_CS 0
#define LB_LORA_DIO1 1
#define LB_LORA_RST 4
#define LB_LORA_BUSY 5

#elif defined(LITE_BOARD_SEEED_XIAO_ESP32_C6)
// [OB] §7 Seeed XIAO ESP32-C6. GPIO3 / GPIO14 drive the RF switch (the core's initVariant sets them).
#define LB_ID "seeed-xiao-esp32-c6"
#define LB_NAME "Seeed Studio XIAO ESP32-C6"
#define LB_GNSS_TX 16 // D6
#define LB_GNSS_RX 17 // D7
#define LB_GNSS_PPS 1 // D1
#define LB_GNSS_RESET 21 // D3
#define LB_IMU_TX 19 // D8
#define LB_IMU_RX 20 // D9
#define LB_I2C_SDA 22
#define LB_I2C_SCL 23
#define LB_BUTTON 9 // BOOT
#define LB_BUTTON2 2 // D2
#define LB_LED 15 // user LED, active low
#define LB_LED_ACTIVE_LOW 1

#elif defined(LITE_BOARD_WAVESHARE_C6_LCD_147)
// [DB] §5 Waveshare ESP32-C6-LCD-1.47: ST7789 172x320 (MOSI 6, SCLK 7, MISO 5, CS 14, DC 15, RST 21, BL 22), SD CS 4
#define LB_ID "waveshare-c6-lcd-147"
#define LB_NAME "Waveshare ESP32-C6-LCD-1.47"
#define LB_GNSS_TX 16 // header TXD
#define LB_GNSS_RX 17 // header RXD
#define LB_GNSS_PPS 2
#define LB_IMU_TX 18
#define LB_IMU_RX 19
#define LB_I2C_SDA 0
#define LB_I2C_SCL 1
#define LB_BUTTON 9 // BOOT
#define LB_BUTTON2 3
#define LB_NEOPIXEL 8 // WS2812B-0807
#define LB_SPI_SCK 7
#define LB_SPI_MOSI 6
#define LB_SPI_MISO 5
#define LB_DISPLAY DIY_DISPLAY_ST7789_172X320
#define LB_DISP_CS 14
#define LB_DISP_DC 15
#define LB_DISP_RST 21
#define LB_DISP_BL 22
#define LB_SD_CS 4 // held high so the SD card stays off the shared bus

#elif defined(LITE_BOARD_RASPBERRY_PI_PICO) || defined(LITE_BOARD_RASPBERRY_PI_PICO_W) ||                     \
    defined(LITE_BOARD_RASPBERRY_PI_PICO_2_W)
// [OB] §9 / §10 Raspberry Pi Pico, Pico W, Pico 2 W
#if defined(LITE_BOARD_RASPBERRY_PI_PICO)
#define LB_ID "raspberry-pi-pico"
#define LB_NAME "Raspberry Pi Pico (RP2040)"
#define LB_LED 25
#define LB_BATTERY_ADC 29 // VSYS/3
#define LB_BATTERY_RATIO 3.0f
#define LB_BT_TX 6 // Lite: external Bluetooth module (HC-05 / HM-10 / BlueSMiRF) on a PIO UART
#define LB_BT_RX 7
#elif defined(LITE_BOARD_RASPBERRY_PI_PICO_W)
#define LB_ID "raspberry-pi-pico-w"
#define LB_NAME "Raspberry Pi Pico W (RP2040 + CYW43439)"
#define LB_LED 64 // CYW43 WL_GPIO0. GP29 (VSYS/3) is the radio SPI clock: no battery ADC by default
#else
#define LB_ID "raspberry-pi-pico-2-w"
#define LB_NAME "Raspberry Pi Pico 2 W (RP2350 + CYW43439)"
#define LB_LED 64
#endif
#define LB_GNSS_TX 0 // Serial1 (UART0)
#define LB_GNSS_RX 1
#define LB_GNSS_PPS 2
#define LB_GNSS_RESET 3
#define LB_I2C_SDA 4
#define LB_I2C_SCL 5
#define LB_IMU_TX 8 // Serial2 (UART1)
#define LB_IMU_RX 9
#define LB_LORA_M0 10 // Lite: EBYTE mode pins
#define LB_LORA_M1 11
#define LB_LORA_TX 12 // Lite: LoRa UART module (E22 / E32 / RYLR998) on a PIO UART
#define LB_LORA_RX 13
#define LB_BUTTON 14
#define LB_BUTTON2 15
#define LB_SPI_MISO 16 // SPI0 defaults
#define LB_LORA_CS 17
#define LB_SPI_SCK 18
#define LB_SPI_MOSI 19
#define LB_LORA_DIO1 20 // Lite: SX1262 DIO1 / SX127x DIO0
#define LB_LORA_RST 21
#define LB_LORA_BUSY 22 // Lite: SX1262 BUSY / SX127x DIO1

#elif defined(LITE_BOARD_LILYGO_T_ECHO)
// [OB] §11 LilyGO T-Echo (nRF52840). Pins = port * 32 + pin.
#define LB_ID "lilygo-t-echo"
#define LB_NAME "LilyGO T-Echo (nRF52840, SX1262, 1.54\" e-paper)"
#define LB_GNSS_TYPE DIY_GNSS_NMEA_ONLY // Onboard Quectel L76K (L1, not RTK)
#define LB_GNSS_BAUD 9600              // L76K factory baud (UNVERIFIED, as Meshtastic uses)
#define LB_GNSS_TX 40 // P1.08 -> L76K RXD
#define LB_GNSS_RX 41 // P1.09 <- L76K TXD
#define LB_GNSS_PPS 36 // P1.04
#define LB_GNSS_RESET 37 // P1.05, low > 100 ms resets
#define LB_GNSS_WAKE 34 // P1.02, high = force wake
#define LB_POWER_EN 12 // P0.12 PWR_ON: e-paper, GNSS, LoRa, sensors
#define LB_I2C_SDA 26
#define LB_I2C_SCL 27
#define LB_IMU_TX 8 // CN1 pin 8 (P0.08) [U: untested]
#define LB_IMU_RX 6 // CN1 pin 9 (P0.06)
#define LB_BUTTON 42 // P1.10, active low
#define LB_LED 14 // P0.14, active low
#define LB_LED_ACTIVE_LOW 1
#define LB_BATTERY_ADC 4 // P0.04 / AIN2, 100k/100k divider
#define LB_BATTERY_RATIO 2.0f
#define LB_LORA_TYPE DIY_LORA_SX1262
#define LB_SPI_SCK 19 // LoRa bus
#define LB_SPI_MOSI 22
#define LB_SPI_MISO 23
#define LB_LORA_CS 24
#define LB_LORA_DIO1 20
#define LB_LORA_RST 25
#define LB_LORA_BUSY 17
#define LB_LORA_TCXO 1.8f // DIO3 powers the TCXO (Meshtastic SX126X_DIO3_TCXO_VOLTAGE 1.8)
#define LB_DISPLAY DIY_DISPLAY_EPD_154_SSD1681
#define LB_DISP_CS 30
#define LB_DISP_DC 28
#define LB_DISP_RST 2
#define LB_DISP_BUSY 3
#define LB_DISP_SCK 31 // e-paper has its own SPI bus (SPIM2)
#define LB_DISP_MOSI 29
#define LB_DISP_BL 43 // P1.11 E_link_EN (front light)

#elif defined(LITE_BOARD_ESP32_DEVKITC)
// [BJ] esp32-devkitc (Espressif DevKitC J2/J3 plan); RTK Lite build for a classic ESP32
#define LB_ID "esp32-devkitc"
#define LB_NAME "Espressif ESP32-DevKitC (WROOM-32, 4 MB) - Lite"
#define LB_GNSS_TX 17
#define LB_GNSS_RX 16
#define LB_GNSS_RESET 25
#define LB_GNSS_PPS 34
#define LB_I2C_SDA 21
#define LB_I2C_SCL 22
#define LB_IMU_TX 27
#define LB_IMU_RX 26
#define LB_BUTTON 32
#define LB_LED 13
#define LB_BATTERY_ADC 35
#define LB_SPI_SCK 18
#define LB_SPI_MOSI 23
#define LB_SPI_MISO 19
#define LB_LORA_CS 5 // Lite: SPI LoRa module where the profile has the SD card
#define LB_LORA_DIO1 4
#define LB_LORA_RST 14
#define LB_LORA_BUSY 33

#else
#error "Select a board: -DLITE_BOARD_<ID> (tools/targets_lite.txt)"
#endif

// Defaults for everything a board does not set
#ifndef LB_GNSS_TYPE
#define LB_GNSS_TYPE DIY_GNSS_AUTO // Lite: find the receiver's baud from its NMEA, send no configuration
#endif
#ifndef LB_GNSS_BAUD
#define LB_GNSS_BAUD 0
#endif
#ifndef LB_GNSS_PPS
#define LB_GNSS_PPS -1
#endif
#ifndef LB_GNSS_RESET
#define LB_GNSS_RESET -1
#endif
#ifndef LB_GNSS_WAKE
#define LB_GNSS_WAKE -1
#endif
#ifndef LB_POWER_EN
#define LB_POWER_EN -1
#endif
#ifndef LB_IMU_TX
#define LB_IMU_TX -1
#endif
#ifndef LB_IMU_RX
#define LB_IMU_RX -1
#endif
#ifndef LB_BUTTON
#define LB_BUTTON -1
#endif
#ifndef LB_BUTTON2
#define LB_BUTTON2 -1
#endif
#ifndef LB_LED
#define LB_LED -1
#endif
#ifndef LB_LED_ACTIVE_LOW
#define LB_LED_ACTIVE_LOW 0
#endif
#ifndef LB_NEOPIXEL
#define LB_NEOPIXEL -1
#endif
#ifndef LB_BATTERY_ADC
#define LB_BATTERY_ADC -1
#endif
#ifndef LB_BATTERY_RATIO
#define LB_BATTERY_RATIO 2.0f
#endif
#ifndef LB_BT_TX
#define LB_BT_TX -1
#endif
#ifndef LB_BT_RX
#define LB_BT_RX -1
#endif
#ifndef LB_SPI_SCK
#define LB_SPI_SCK -1
#endif
#ifndef LB_SPI_MOSI
#define LB_SPI_MOSI -1
#endif
#ifndef LB_SPI_MISO
#define LB_SPI_MISO -1
#endif
#ifndef LB_LORA_TYPE
#define LB_LORA_TYPE DIY_LORA_NONE
#endif
#ifndef LB_LORA_CS
#define LB_LORA_CS -1
#endif
#ifndef LB_LORA_DIO1
#define LB_LORA_DIO1 -1
#endif
#ifndef LB_LORA_RST
#define LB_LORA_RST -1
#endif
#ifndef LB_LORA_BUSY
#define LB_LORA_BUSY -1
#endif
#ifndef LB_LORA_TCXO
#define LB_LORA_TCXO 0.0f // 0 = crystal (most SX1262 / SX1276 breakouts); 1.6 / 1.8 for TCXO modules
#endif
#ifndef LB_LORA_TX
#define LB_LORA_TX LB_IMU_TX // one spare hardware UART on ESP32 / nRF52: shared with the UART IMU
#endif
#ifndef LB_LORA_RX
#define LB_LORA_RX LB_IMU_RX
#endif
#ifndef LB_LORA_M0
#define LB_LORA_M0 -1
#endif
#ifndef LB_LORA_M1
#define LB_LORA_M1 -1
#endif
#ifndef LB_DISPLAY
#define LB_DISPLAY DIY_DISPLAY_NONE
#endif
#ifndef LB_DISP_CS
#define LB_DISP_CS -1
#endif
#ifndef LB_DISP_DC
#define LB_DISP_DC -1
#endif
#ifndef LB_DISP_RST
#define LB_DISP_RST -1
#endif
#ifndef LB_DISP_BUSY
#define LB_DISP_BUSY -1
#endif
#ifndef LB_DISP_BL
#define LB_DISP_BL -1
#endif
#ifndef LB_DISP_SCK
#define LB_DISP_SCK -1 // -1 = the shared SPI pins
#endif
#ifndef LB_DISP_MOSI
#define LB_DISP_MOSI -1
#endif
#ifndef LB_SD_CS
#define LB_SD_CS -1
#endif
