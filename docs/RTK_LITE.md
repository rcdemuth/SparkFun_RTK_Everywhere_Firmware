# RTK Lite

RTK Lite is a small firmware for the DIY RTK builder boards that cannot run RTK Everywhere:
single-core ESP32-C3 and ESP32-C6, Raspberry Pi Pico (RP2040), Pico W, Pico 2 W (RP2350) and the
LilyGO T-Echo (nRF52840). It also builds for a classic ESP32 (DevKitC) when you want a simpler
firmware there.

It works like a SparkFun BlueSMiRF (a UART-to-Bluetooth bridge with an escape sequence and AT
commands) that has grown into a small RTK controller:

- **Bridge.** Receiver UART to USB CDC and to the board's wireless link (BLE Nordic UART Service,
  Bluetooth Classic SPP, or an external HC-05 / HM-10 / BlueSMiRF module on a plain Pico). RTCM from
  the phone goes into the receiver.
- **Receiver setup.** The same scripts as RTK Everywhere DIY (`diyrtk::gnssSetupScript`) for every
  `DIY_GNSS_*` family, with automatic baud detection.
- **Corrections.** NTRIP client over Wi-Fi (ESP32-C3/C6, Pico W, Pico 2 W). LoRa base-to-rover link
  with SX1262 / SX1276 (RadioLib), EBYTE E22 / E32 and REYAX RYLR998 / RYLR896.
- **Tilt.** The `PoleTiltEkf` of RTK Everywhere with UART IMUs (Hipnuc, WitMotion, BNO08x RVC,
  Yesense), I2C IMUs (ISM330DHCX family, LSM6DSV16X, ICM-42688-P, ICM-20948, MPU-6050/6500/9250,
  BNO085/086) or the UM981S's own tilt engine. The pole-tip position is spliced into GGA / GNS / RMC /
  GLL before the NMEA leaves the MCU, so the phone app needs no tilt support.
- **Status screen** on onboard or add-on displays, buttons, status LED / NeoPixel, battery voltage.
- **AT commands** over USB or Bluetooth after `$$$`, settings kept in flash.

## RTK Lite or RTK Everywhere?

| Use RTK Everywhere (full firmware) when | Use RTK Lite when |
|---|---|
| The board is an ESP32 or ESP32-S3 with 4 MB+ flash (the Studio badge says "RTK Everywhere (full)") | The board is an ESP32-C3, ESP32-C6, RP2040, RP2350 or nRF52840 |
| You want Web Config, SD logging, PointPerfect, NTRIP server / caster, TCP/UDP, ESP-NOW, multiple Wi-Fi networks, OTA from GitHub, the SparkFun menus | You want a rover or LoRa base that is configured once with AT commands and then just works |
| You use the FMI IM19 tilt module | You use a low-cost IMU or a UM981S for tilt |

RTK Lite uses the same numbers for receiver, IMU, display, LoRa, button and LED types as RTK
Everywhere and the Studio (`Firmware/libraries/DiyRtkCore/src/DiyTypes.h`), and the same setting
names where they overlap (`AT-GnssType` = `diyGnssType`, see the AT reference).

Every board in the Studio is covered: the ESP32 / ESP32-S3 boards by RTK Everywhere (`tier: "full"` in
`tools/boards.json`, including the Heltec Wireless Paper, whose header pins are still unverified) and the
ESP32-C3/C6, RP2040/RP2350 and nRF52840 boards by RTK Lite (`tier: "lite"`). Why the small boards
cannot run RTK Everywhere: [MEMORY.md](MEMORY.md).

## Targets, memory and features

All numbers are from `tools/build_lite.sh all` on 2026-12-22 (arduino-cli 1.6.1; arduino-esp32
3.0.7, arduino-pico 6.5.0, Adafruit nRF52 1.7.0). "Flash" is the application image against the
application partition / region; "RAM" is static RAM (globals) as arduino-cli reports it. Wi-Fi and
Bluetooth stacks also take heap at run time, which a compile cannot measure (see "Untested").

| Target | MCU | Flash used / available | Static RAM used / available | Flash region |
|---|---|---|---|---|
| yd-esp32-c3 | ESP32-C3 | 1,810 KB / 3,072 KB (58 %) | 67 KB / 320 KB (20 %) | 3 MB app partition (huge_app) of 4 MB |
| esp32-c3-supermini | ESP32-C3 | 1,810 KB / 3,072 KB (58 %) | 67 KB / 320 KB (20 %) | 3 MB app partition (huge_app) of 4 MB |
| esp32-c3-oled-12864 | ESP32-C3 | 1,810 KB / 3,072 KB (58 %) | 67 KB / 320 KB (20 %) | 3 MB app partition (huge_app) of 4 MB |
| esp32-c6-devkit | ESP32-C6 | 1,902 KB / 3,072 KB (61 %) | 71 KB / 320 KB (22 %) | 3 MB app partition of 4 MB |
| seeed-xiao-esp32-c6 | ESP32-C6 | 1,901 KB / 3,072 KB (61 %) | 71 KB / 320 KB (22 %) | 3 MB app partition of 4 MB |
| waveshare-c6-lcd-147 | ESP32-C6 | 1,902 KB / 3,072 KB (61 %) | 71 KB / 320 KB (22 %) | 3 MB app partition of 4 MB |
| raspberry-pi-pico | RP2040 | 210 KB / 1,532 KB (13 %) | 21 KB / 256 KB (8 %) | 1.5 MB sketch area of 2 MB (512 KB FS) |
| raspberry-pi-pico-w | RP2040 | 680 KB / 1,532 KB (44 %) | 102 KB / 256 KB (39 %) | 1.5 MB sketch area of 2 MB (512 KB FS) |
| raspberry-pi-pico-2-w | RP2350 | 668 KB / 3,064 KB (21 %) | 108 KB / 512 KB (21 %) | 3 MB sketch area of 4 MB (1 MB FS) |
| lilygo-t-echo | nRF52840 | 349 KB / 796 KB (43 %) | 32 KB / 232 KB (13 %) | 796 KB application area (S140 + bootloader take the rest of 1 MB) |
| esp32-devkitc | ESP32 | 2,206 KB / 3,072 KB (71 %) | 70 KB / 320 KB (21 %) | 3 MB app partition of 4 MB |

**What each target has, and why the rest is left out.** Every target compiles every optional
feature (`LiteConfig.h`): nothing had to be removed for memory. The largest image (classic ESP32
with BLE + SPP + Wi-Fi) uses 71 % of its 3 MB partition, the T-Echo 43 % of its 796 KB, the plain
Pico 13 %. What is missing is missing because the hardware does not have it:

| Target | MCU | Phone link | Wi-Fi / NTRIP | LoRa | Displays | Not available, and why |
|---|---|---|---|---|---|---|
| yd-esp32-c3 | ESP32-C3, 400 KB SRAM, 4 MB | BLE NUS | yes | SX1262/SX1276 (no free pins by default), UART modules (shares the IMU UART) | add-on I2C OLED / LCD | SPP (C3 is BLE only); one spare UART (UART IMU **or** UART LoRa module) |
| esp32-c3-supermini | ESP32-C3, 4 MB | BLE NUS | yes | as above | add-on | as above |
| esp32-c3-oled-12864 | ESP32-C3, 4 MB | BLE NUS | yes | as above | onboard SSD1306 (128x64 or 72x40) | as above |
| esp32-c6-devkit | ESP32-C6, 512 KB SRAM, 4 MB image | BLE NUS | yes | SPI module on J3 (Lite pins), UART modules | add-on | SPP (C6 is BLE only); one spare UART |
| seeed-xiao-esp32-c6 | ESP32-C6, 4 MB | BLE NUS | yes | needs pins (all pads are used) | add-on | as above |
| waveshare-c6-lcd-147 | ESP32-C6, 4 MB | BLE NUS | yes | UART modules; SPI module shares the LCD bus | onboard ST7789 172x320 | as above |
| raspberry-pi-pico | RP2040, 264 KB, 2 MB | external BT module (PIO UART) | no radio | all four types (SPI0, PIO UART) | add-on | Wi-Fi / NTRIP / built-in Bluetooth (no radio). GP29 VSYS battery works |
| raspberry-pi-pico-w | RP2040 + CYW43439 | BLE NUS **or** SPP | yes | all | add-on | BLE and SPP at the same time (both start the BTstack HCI; untested, so one at a time). No VSYS battery read: GP29 is the radio SPI clock |
| raspberry-pi-pico-2-w | RP2350 + CYW43439, 520 KB, 4 MB | BLE NUS or SPP | yes | all | add-on | as Pico W |
| lilygo-t-echo | nRF52840, 256 KB, 1 MB | BLE NUS (+ BLE DFU) | no Wi-Fi on the chip | onboard SX1262 | onboard 1.54" e-paper | NTRIP (no Wi-Fi): use the phone app or LoRa for corrections |
| esp32-devkitc | ESP32, 520 KB, 4 MB | BLE NUS, SPP, or both | yes | SPI module (Lite pins), UART modules | add-on | one spare UART |

Feature switches for a smaller or special build: `EXTRA_DEFINES="-DLITE_NO_EPD -DLITE_NO_TFT"
tools/build_lite.sh <target>`. Available: `LITE_NO_TILT`, `LITE_NO_LORA`, `LITE_NO_U8G2`,
`LITE_NO_LCD`, `LITE_NO_EPD`, `LITE_NO_TFT`, `LITE_NO_NEOPIXEL`, `LITE_NO_WIFI`, `LITE_NO_NTRIP`,
`LITE_NO_BLE`, `LITE_NO_SPP`.

The classic ESP32 target defines `RTK_CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC` because
`tools/setup-toolchain.sh` replaces the shared core's `libmbedcrypto.a` with SparkFun's patched build,
which references that flag (RTK Everywhere defines it in RTK_Everywhere.ino).

Not in RTK Lite on any board: FMI IM19 tilt (needs the SparkFun IM19 library and PPS wiring; use RTK
Everywhere), 8-bit parallel TFT (T-Display-S3, an ESP32-S3 board), LCD 1602 in 4-bit parallel mode,
the Heltec V1.1 e-paper panel, touch screens, SD logging, NTRIP server, Web Config.

## Wiring defaults

Pins are factory values from `Firmware/RTK_Lite/LiteBoards.h`; every one is a setting
(`AT-PinGnssTx=...`). TX / RX are from the MCU's side: "GNSS TX" drives the receiver's RX input.
Sources: [OB] = research `boards3/OTHER_BOARDS.md` + `other_boards.json`, [DB] = research
`boards2/DISPLAY_BOARDS.md` + `display_boards.json`, [BJ] = `tools/boards.json`. "Lite" marks a pin
this firmware chose where the research assigned none (check it on your board).

| Board | GNSS TX / RX | PPS / RESET | IMU UART TX / RX | I2C SDA / SCL | Buttons | LED | Other |
|---|---|---|---|---|---|---|---|
| yd-esp32-c3 [OB §2a] | 6 / 7 | 3 / 0 | 10 / 1 (UART0) | 4 / 5 | 9 (BOOT), 2 | NeoPixel 8 | Every header GPIO is used; LoRa needs pins taken from another function |
| esp32-c3-supermini [OB §2b] | 21 / 20 | 3 / 10 | 6 / 7 | 4 / 5 | 9, 2 | 8, active low | ROM boot log appears on GPIO21 at reset (harmless to NMEA parsers, [U]) |
| esp32-c3-oled-12864 [DB §11] | 21 / 20 | 3 / - | 7 / 10 | 5 / 6 (OLED 0x3C) | 9, 4 | 8, active low | Display SSD1306 128x64 by default; `AT-DisplayType=5` for the 0.42" 72x40 panel |
| esp32-c6-devkit [OB §3] | 10 / 11 | 2 / 3 | 18 / 19 | 23 / 22 | 9, 7 | 6 (external) | NeoPixel 8. Lite LoRa SPI: SCK 21, MOSI 20, MISO 15, CS 0, DIO1 1, RST 4, BUSY 5 (4, 5, 15 are strapping pins: fine with default eFuses, [U]) |
| seeed-xiao-esp32-c6 [OB §7] | 16 (D6) / 17 (D7) | 1 / 21 | 19 (D8) / 20 (D9) | 22 / 23 | 9, 2 | 15, active low | GPIO3 / GPIO14 are the RF switch (set by the core); never reuse them |
| waveshare-c6-lcd-147 [DB §5] | 16 / 17 (TXD / RXD) | 2 / - | 18 / 19 | 0 / 1 | 9, 3 | NeoPixel 8 | LCD: MOSI 6, SCLK 7, MISO 5, CS 14, DC 15, RST 21, BL 22; SD CS 4 held high |
| raspberry-pi-pico [OB §9] | GP0 / GP1 (Serial1) | GP2 / GP3 | GP8 / GP9 (Serial2) | GP4 / GP5 | GP14, GP15 | GP25 | Battery GP29 (VSYS/3). Lite: BT module GP6 (to module RX) / GP7; LoRa UART GP12 / GP13, M0 GP10, M1 GP11; SPI0 MISO 16, CS 17, SCK 18, MOSI 19, DIO1 20, RST 21, BUSY 22 |
| raspberry-pi-pico-w [OB §9] | same as Pico | | | | | CYW43 LED (pin 64) | No VSYS ADC (GP29 = radio clock); add a divider on GP26-28 and set `AT-PinBatteryAdc` |
| raspberry-pi-pico-2-w [OB §10] | same as Pico W | | | | | | Use pull-ups on inputs (RP2350 A2 pull-down erratum, [U]) |
| lilygo-t-echo [OB §11] | 40 / 41 (onboard L76K) | 36 / 37 | 8 / 6 (CN1 pins 8 / 9, [U]) | 26 / 27 | 42 (active low) | 14 (P0.14), active low | Power P0.12 high, L76K wake P1.02 high. LoRa SX1262: SCK 19, MOSI 22, MISO 23, CS 24, DIO1 20, RST 25, BUSY 17, TCXO 1.8 V, DIO2 RF switch. E-paper SSD1681: CS 30, DC 28, RST 2, BUSY 3, SCK 31, MOSI 29, light 43. Battery P0.04 x2 |
| esp32-devkitc [BJ] | 17 / 16 | 34 / 25 | 27 / 26 | 21 / 22 | 32 | 13 | Battery 35. Lite LoRa SPI: SCK 18, MOSI 23, MISO 19, CS 5, DIO1 4, RST 14, BUSY 33 |

Notes that apply to several boards:

- **UARTs.** ESP32-C3 / C6 have two UARTs and the classic ESP32 three, one of them the console:
  after the receiver there is **one** spare UART. It goes to the first user in start-up order: an
  external Bluetooth module (only if `PinBtTx/Rx` are set), the UART IMU, then a UART LoRa module
  (`ATI` shows who has it). Use an I2C
  IMU with a UART LoRa module, or a UART IMU with an SPI LoRa module. The nRF52840 is the same
  (UARTE1). RP2040 / RP2350 use UART1 for the IMU and PIO UARTs for the LoRa module and the
  Bluetooth module, so all three can be used.
- **Always give both TX and RX** for a UART. On ESP32 a missing pin keeps the UART's default pin,
  which on the C3 / C6 is a USB or receiver pin.
- **T-Echo GNSS.** The onboard Quectel L76K is an L1 receiver, not RTK: RTK Lite starts with it
  (`GnssType=11`, 9600 baud, [U]) so the board works out of the box. For RTK, wire a receiver to CN1
  and move the GNSS pins there (e.g. `AT-PinGnssTx=8`, `AT-PinGnssRx=6`), then use an I2C IMU on
  CN1 SDA / SCL for tilt.
- **The Studio's T-Echo pins differ.** The Studio entry lists GNSS TX / RX 13 / 14, reset 15, PPS 16,
  LED 7 and button 0; the research (LilyGO schematic, LilyGO and Meshtastic code) gives the values
  above, which RTK Lite uses (P0.13 is PWR_EN and P0.15 / P0.16 a no-connect net and the RTC
  interrupt on the real board).
- **ESP32-C3 OLED board.** The research found maker documents only for the 0.42" 72x40 board; the
  0.96" 128x64 version (the Studio's) uses the same pins but is [U].

### T-Echo board definition: pca10056 (stock) rather than a custom variant

The research (`OTHER_BOARDS.md` §11) offers two ways to build for the T-Echo: the stock Adafruit
"Nordic nRF52840 DK (pca10056)" board, which LilyGO's README tells users to select and whose S140
6.1.1 SoftDevice matches the T-Echo bootloader, or a custom Meshtastic-style variant added to the core.
RTK Lite uses **pca10056**: it needs no files added to the installed core (`tools/setup-toolchain-lite.sh`
stays a plain install), it is what the board's maker documents, and Meshtastic's variant files are
GPL-3.0, which this repository should not copy. The pca10056 caveats are handled in the firmware:

- `initVariant()` drives P0.13-P0.16 as LED outputs, high (= off) before `setup()`. On the T-Echo
  P0.13 is PWR_EN (high is its normal, pulled-up state), P0.14 the status LED, P0.15 a no-connect
  net and P0.16 the RTC's open-drain interrupt. `setup()` releases P0.15 and P0.16 to inputs at once.
- The pca10056 `Serial1` pins (P1.01 / P1.02) are an LED and GNSS WAKE: RTK Lite always calls
  `setPins()` with the GNSS pins before `begin()`, and `Serial2` likewise for the CN1 UART.
- The pca10056 `SPI` (SPIM3) is moved to the LoRa pins; the e-paper gets its own SPIM2 instance.
- The core's UART buffers are 64 bytes; the T-Echo target builds with `-DSERIAL_BUFFER_SIZE=1024`.

## First start

1. Flash the board (see "Flashing").
2. Wire the receiver: GNSS TX to the receiver's RX, GNSS RX to its TX, ground, power.
3. Open the USB serial port (any baud) or connect a BLE terminal app (e.g. "Serial Bluetooth
   Terminal", nRF Connect) to "RTK Lite XXXX". Receiver NMEA streams through.
4. Wait 1 s without sending anything, type `$$$`. The port answers `OK` and enters command mode.
5. `AT-List=Gnss` shows the receiver types; e.g. `AT-GnssType=2` (Unicore UM980 / UM981S),
   `AT-GnssUart=1` (the receiver COM port wired to the MCU), `AT-Save`, `AT-Reboot`.
6. On the next start RTK Lite finds the receiver's baud, sends the setup script once (and again
   whenever type, port, rate or mode change; `AT-GnssSetup` forces it), and the phone app connects to
   the same Bluetooth name for NMEA and RTCM.

## AT commands

Command mode: send `EscapeCharacter` (default `$`) `EscapeCount` times (default 3) after at least
`EscapeGuardMs` (default 1000 ms) of silence **from that port**. The port answers `OK` and stops
carrying receiver data until `ATX`; other ports keep streaming. Lines end with CR or LF; the port
echoes what you type. Command mode ends by itself after 5 minutes without input or when the link
drops.

| Command | Action |
|---|---|
| `AT` | `OK` |
| `AT?`, `AT-Help` | Command list |
| `ATA`, `AT-All` | Every setting as `AT-Name=value` (`[R]` = applies after a restart) |
| `AT-Name?` | One setting, e.g. `AT-GnssType?` |
| `AT-Name=value` | Change a setting (RAM). `AT-Save` stores it. Booleans: 0/1, on/off, true/false |
| `ATW`, `AT-Save` | Store all settings in flash |
| `ATZ`, `AT-Reboot` | Restart |
| `ATF`, `AT-Factory` | Board defaults, saved |
| `ATI`, `AT-Info` | Version, board, compiled features, free heap, spare-UART owner |
| `ATS`, `AT-Status` | Fix, satellites, position, accuracy, corrections, tilt, links, battery |
| `AT-List=Gnss`, `=Imu`, `=Display`, `=Lora`, `=Button`, `=Led` | Numbers for the type settings |
| `AT-GnssSetup` | Send the receiver setup script now |
| `AT-GnssSend=<line>` | Send one line to the receiver; a `$...` line without `*` gets its NMEA checksum |
| `AT-GnssReset` | Pulse `PinGnssReset` low for 200 ms |
| `AT-ZeroTilt` | Restart the tilt alignment |
| `ATP`, `AT-Pair` | Restart Bluetooth advertising (drops the current phone) |
| `ATX`, `AT-Exit` | Leave command mode |

Setting names are RTK Everywhere's DIY names without the `diy` prefix; the full RTK Everywhere
name is accepted as an alias (case does not matter), so `AT-diyGnssType=2`,
`AT-ntripClientCasterHost=...` and `AT-antennaHeight=2000` work too. The numbers for the type
settings are the `DIY_*` enums of `DiyTypes.h`.

| Setting | RTK Everywhere alias | Type | Range | R | Meaning |
|---|---|---|---|---|---|
| GnssType | diyGnssType | u8 | 0 .. 15 | R | Receiver family (`AT-List=Gnss`); 0 = find the baud, send no configuration |
| GnssBaud | diyGnssBaud | u32 | 0 .. 921600 | R | MCU <-> receiver baud; 0 = family default (auto-detected) |
| GnssUart | diyGnssUart | u8 | 1 .. 3 | R | Receiver COM port wired to the MCU (used in the setup commands) |
| GnssRate |  | float | 0.1 .. 20 | R | Position rate in Hz requested by the setup script |
| GnssConfigure |  | bool | 0 / 1 |  | Send the setup script when type, port, rate or mode change |
| GnssMode |  | u8 | 0 .. 1 | R | 0 rover, 1 base (RTCM out on LoRa) |
| GnssRoverCmds |  | string | text | R | Extra receiver lines after the script in rover mode, `;` separated |
| GnssBaseCmds |  | string | text | R | Receiver lines sent in base mode, `;` separated |
| PinGnssTx | diyPinGnssTx | pin | -1 .. 127 | R | MCU TX -> receiver RX |
| PinGnssRx | diyPinGnssRx | pin | -1 .. 127 | R | MCU RX <- receiver TX |
| PinGnssReset | diyPinGnssReset | pin | -1 .. 127 | R | Receiver reset, active low |
| PinGnssPps | diyPinGnssPps | pin | -1 .. 127 | R | Receiver PPS (input) |
| PinGnssWake |  | pin | -1 .. 127 | R | Driven high (T-Echo L76K wake) |
| PinPowerEnable |  | pin | -1 .. 127 | R | Driven high at start (T-Echo peripheral power) |
| PinI2cSda | diyPinI2cSda | pin | -1 .. 127 | R | I2C data (IMU, OLED, LCD) |
| PinI2cScl | diyPinI2cScl | pin | -1 .. 127 | R | I2C clock |
| ImuType | diyImuType | u8 | 0 .. 12 | R | Tilt IMU (`AT-List=Imu`); 0 = tilt off |
| ImuBaud | diyImuBaud | u32 | 0 .. 921600 | R | UART IMU baud; 0 = IMU default |
| PinImuTx | diyPinImuTx | pin | -1 .. 127 | R | MCU TX -> IMU RX |
| PinImuRx | diyPinImuRx | pin | -1 .. 127 | R | MCU RX <- IMU TX |
| ImuMountRoll | diyImuMountRoll | float | -180 .. 180 | R | IMU mounting rotation, degrees |
| ImuMountPitch | diyImuMountPitch | float | -180 .. 180 | R | IMU mounting rotation, degrees |
| ImuMountYaw | diyImuMountYaw | float | -180 .. 180 | R | IMU mounting rotation, degrees |
| HeadingSource | diyHeadingSource | u8 | 0 .. 2 |  | 0 auto, 1 GNSS motion only, 2 dual-antenna only |
| TiltMaxDeg | diyTiltMaxDeg | float | 1 .. 60 |  | No correction above this tilt |
| MotionHeadingMinSpeed | diyMotionHeadingMinSpeed | float | 0.05 .. 5 | R | m/s before course over ground seeds yaw |
| EnableTilt | enableTiltCompensation | bool | 0 / 1 |  | Tilt compensation on / off |
| AntennaHeight | antennaHeight | i16 | 0 .. 10000 |  | Pole length, tip to ARP, mm |
| AntennaPhaseCenter | antennaPhaseCenter | float | -200 .. 500 |  | ARP to phase centre, mm |
| OutputTipAltitude | outputTipAltitude | bool | 0 / 1 |  | Report the tip height instead of "pole vertical" height |
| BtMode |  | u8 | 0 .. 3 | R | 0 off, 1 BLE, 2 SPP (or external module on a plain Pico), 3 BLE + SPP (classic ESP32) |
| BtName |  | string | text | R | Bluetooth name; empty = "RTK Lite XXXX" |
| BtModuleBaud |  | u32 | 1200 .. 921600 | R | External Bluetooth module baud |
| PinBtTx |  | pin | -1 .. 127 | R | MCU TX -> module RX |
| PinBtRx |  | pin | -1 .. 127 | R | MCU RX <- module TX |
| UsbGnss |  | bool | 0 / 1 |  | Send receiver data to USB |
| WifiSsid | wifiNetwork_0SSID | string | text | R | Wi-Fi network |
| WifiPassword | wifiNetwork_0Password | string | text | R | Wi-Fi password |
| NtripEnable | enableNtripClient | bool | 0 / 1 | R | Start the NTRIP client |
| NtripHost | ntripClientCasterHost | string | text | R | Caster host |
| NtripPort | ntripClientCasterPort | u16 | 1 .. 65535 | R | Caster port |
| NtripMount | ntripClientMountPoint | string | text | R | Mount point |
| NtripUser | ntripClientCasterUser | string | text | R | Caster user |
| NtripPassword | ntripClientCasterUserPW | string | text | R | Caster password |
| NtripSendGga | ntripClientTransmitGGA | bool | 0 / 1 |  | Upload the receiver GGA every 10 s |
| LoraType |  | u8 | 0 .. 5 | R | LoRa radio (`AT-List=Lora`) |
| LoraFreq |  | float | 137 .. 1020 | R | MHz (SPI radios, REYAX) |
| LoraBw |  | u16 | 7 .. 500 | R | kHz: 125, 250, 500 |
| LoraSf |  | u8 | 5 .. 12 | R | Spreading factor |
| LoraCr |  | u8 | 5 .. 8 | R | Coding rate 4/5 .. 4/8 as 5 .. 8 |
| LoraPower |  | i8 | -9 .. 22 | R | dBm (EBYTE: nearest step) |
| LoraSyncWord |  | u8 | 0 .. 255 | R | SPI radios |
| LoraTcxo |  | float | 0 .. 3.3 | R | SX1262 TCXO volts, 0 = crystal |
| LoraUartBaud |  | u32 | 1200 .. 115200 | R | UART module baud |
| LoraChannel |  | u8 | 0 .. 255 | R | EBYTE channel register |
| LoraAirRate |  | u8 | 0 .. 7 | R | EBYTE air-rate code |
| LoraAddress |  | u16 | 0 .. 65535 | R | EBYTE / REYAX address |
| LoraNetworkId |  | u8 | 0 .. 18 | R | REYAX network id |
| LoraConfigure |  | bool | 0 / 1 | R | Write the module / radio parameters at start-up |
| LoraDutyCycle |  | u8 | 0 .. 100 | R | Transmit airtime limit in %, one-hour window; 0 = none |
| PinSpiSck | diyPinSpiSck | pin | -1 .. 127 | R | Shared SPI clock (LoRa, TFT, e-paper) |
| PinSpiMosi | diyPinSpiMosi | pin | -1 .. 127 | R | Shared SPI MOSI |
| PinSpiMiso | diyPinSpiMiso | pin | -1 .. 127 | R | Shared SPI MISO |
| PinLoraCs |  | pin | -1 .. 127 | R | SPI radio chip select |
| PinLoraDio1 |  | pin | -1 .. 127 | R | SX1262 DIO1 / SX127x DIO0 |
| PinLoraRst |  | pin | -1 .. 127 | R | Radio reset |
| PinLoraBusy |  | pin | -1 .. 127 | R | SX1262 BUSY / SX127x DIO1 |
| PinLoraTx |  | pin | -1 .. 127 | R | MCU TX -> UART module RX |
| PinLoraRx |  | pin | -1 .. 127 | R | MCU RX <- UART module TX |
| PinLoraM0 |  | pin | -1 .. 127 | R | EBYTE M0 |
| PinLoraM1 |  | pin | -1 .. 127 | R | EBYTE M1 |
| DisplayType | diyDisplayType | u8 | 0 .. 20 | R | Display (`AT-List=Display`) |
| DisplayAddress |  | u8 | 0 .. 127 | R | I2C address (7-bit) |
| DisplayRotation |  | u8 | 0 .. 3 | R | 0-3 (OLED: 0 or 2) |
| PinDisplayCs |  | pin | -1 .. 127 | R | SPI display chip select |
| PinDisplayDc |  | pin | -1 .. 127 | R | Data / command |
| PinDisplayRst |  | pin | -1 .. 127 | R | Reset |
| PinDisplayBusy |  | pin | -1 .. 127 | R | E-paper busy |
| PinDisplayBacklight |  | pin | -1 .. 127 | R | Backlight / front light, high = on |
| PinDisplaySck |  | pin | -1 .. 127 | R | E-paper own SPI clock (nRF52840) |
| PinDisplayMosi |  | pin | -1 .. 127 | R | E-paper own SPI data (nRF52840) |
| PinSdCs | diyPinSdCs | pin | -1 .. 127 | R | Held high to keep an SD card off the bus |
| PinButton | diyPinButton | pin | -1 .. 127 | R | Button 1, active low |
| PinButton2 |  | pin | -1 .. 127 | R | Button 2, active low |
| ButtonFunction |  | u8 | 0 .. 14 |  | Button 1 press (`AT-List=Button`) |
| Button2Function |  | u8 | 0 .. 14 |  | Button 2 press |
| ButtonHoldFunction |  | u8 | 0 .. 14 |  | Button 1 held 2 s |
| PinStatusLed | diyPinStatusLed | pin | -1 .. 127 | R | Status LED |
| StatusLedActiveLow | diyStatusLedActiveLow | bool | 0 / 1 |  | LED lights when the pin is low |
| LedFunction |  | u8 | 0 .. 10 |  | What the LED shows (`AT-List=Led`) |
| PinNeoPixel |  | pin | -1 .. 127 | R | WS2812 data |
| NeoPixelBrightness |  | u8 | 0 .. 255 |  | 0-255 |
| PinBatteryAdc | diyPinBatteryAdc | pin | -1 .. 127 | R | Battery divider tap |
| BatteryDividerRatio | diyBatteryDividerRatio | float | 1 .. 20 |  | Vbat / Vpin |
| PinChargerStat | diyPinChargerStat | pin | -1 .. 127 | R | Charger STAT input |
| EscapeCharacter |  | char | one character |  | Command-mode escape character |
| EscapeCount |  | u8 | 2 .. 10 |  | How many in a row |
| EscapeGuardMs |  | u16 | 0 .. 10000 |  | Silence needed before the escape |
| Debug |  | u8 | 0 .. 3 |  | 0 quiet, 1 receiver commands and messages on USB, 2 + tilt trace |

R = takes effect after `AT-Save` and `AT-Reboot`; the others apply at once.

## Receiver setup

`GnssType` selects the script from `GnssProfiles.h` (shared with RTK Everywhere GNSS_Generic): rover
mode, GGA / RMC / GSA / GST on the receiver port `GnssUart` at `GnssRate`, saved in the receiver.
Families whose commands are not public get no script and are used with their default NMEA
(LG69T, CM260R, "Other NMEA receiver").

- `GnssType=0` (auto) in RTK Lite means: find the baud from the receiver's NMEA, send nothing.
- `GnssBaud=0` uses the family default (`gnssDefaultBaud`: LG290P / LG69T 460800, u-blox 38400, the
  rest 115200). With a non-zero `GnssBaud`, RTK Lite moves the receiver there with the family's baud
  command (UM98x, LG290P, Bynav, ComNav) if it answers at another baud.
- Baud detection: the configured baud first, then the family default, 115200, 460800, 38400, 9600,
  230400, 921600, 2.2 s each, repeated until a checksum-valid NMEA sentence or RTCM frame arrives. After
  10 s of silence the search starts again (receiver power cycled or reset to another baud).
- `GnssRoverCmds` / `GnssBaseCmds`: extra lines, separated by `;`, sent after the script in rover /
  base mode. `$` lines without `*` get a checksum. Examples (check them against your receiver's
  manual, they are not sent by default):
  - Quectel LG290P base: `AT-GnssBaseCmds=$PQTMCFGRCVRMODE,W,2;$PQTMSAVEPAR` (base mode turns NMEA
    off and MSM4 + 1005 on; LG29xP/LGx80P protocol V1.2 §2.3.25, `docs/hardware/GNSS_PROTOCOLS.md`;
    RTK Everywhere resets the receiver after a mode change, so power-cycle it once).
  - Unicore UM980 base with a 60 s survey-in: `AT-GnssBaseCmds=MODE BASE TIME 60;RTCM1005 COM1 10;RTCM1074 COM1 1;RTCM1084 COM1 1;RTCM1094 COM1 1;RTCM1124 COM1 1;SAVECONFIG`
    (`MODE BASE TIME 60` is the form SparkFun's Unicore library sends; MSM4 keeps the LoRa load low).

## Corrections

The receiver takes RTCM from every source at once: a phone port, the NTRIP client and the LoRa
link. Use one at a time (two sources would interleave frames). `ATS` shows the last source.

### NTRIP client (ESP32-C3 / C6 / ESP32, Pico W, Pico 2 W)

```
AT-WifiSsid=MyPhoneHotspot
AT-WifiPassword=secret
AT-NtripHost=rtk2go.com
AT-NtripPort=2101
AT-NtripMount=MyMount
AT-NtripUser=me@example.com
AT-NtripPassword=none
AT-NtripEnable=1
AT-Save
AT-Reboot
```

The request is RTK Everywhere's NTRIP 1.0 form (HTTP/1.0 GET, Basic authorization). The receiver's
own GGA (the antenna, not the tilt-corrected tip) goes to the caster every 10 s when
`NtripSendGga=1`. Wrong user / password, an unknown mount point (source table) or a ban stops the
client until the settings change and the board restarts; a dropped connection retries after 5 s,
doubling to 60 s.

### LoRa link

The base (`GnssMode=1`, or a long press on button 1) finds RTCM 3 frames in its receiver's output
(CRC-24Q checked) and sends them; the rover (`GnssMode=0`) writes what it receives into its receiver.
Both ends need the same `LoraType`, frequency and radio parameters.

| `LoraType` | Hardware | How RTCM is carried | Settings used |
|---|---|---|---|
| 1 SX1262 | SPI (T-Echo onboard; E22-xxxM, Ra-01SH, Waveshare HAT) | Whole frames packed into packets of up to 255 bytes, split if longer; a 30 ms gap ends an epoch | `LoraFreq`, `LoraBw`, `LoraSf`, `LoraCr`, `LoraPower`, `LoraSyncWord`, `LoraTcxo` (0 = crystal; 1.8 T-Echo), DIO2 is the RF switch |
| 2 SX1276 / SX1278 | SPI (RFM95W, Ra-02, LoRa32) | as SX1262 | as above, power 2-17 dBm; DIO0 on `PinLoraDio1`, DIO1 on `PinLoraBusy` |
| 3 EBYTE E22 | UART, M0 / M1 | Transparent mode: raw RTCM bytes; the module packetises (240 B) | `LoraConfigure=1` writes `C0 00 09 ...` in configuration mode (M1=1, M0=0, 9600 baud): address, 8N1 at `LoraUartBaud`, `LoraAirRate` code, 240-byte packets, power, `LoraChannel` (E22-900: 850.125 + n MHz) |
| 4 EBYTE E32 | UART, M0 / M1 | as E22 (58-byte packets) | `C0 ADDH ADDL SPED CHAN OPTION` in sleep / configuration mode (M1=1, M0=1); E32-915: 900 + n MHz |
| 5 REYAX RYLR998 / 896 | UART, AT commands | Base64 in `AT+SEND` (at most 180 raw bytes per packet); the next packet waits for `+OK` | `AT+ADDRESS`, `AT+NETWORKID`, `AT+BAND`, `AT+PARAMETER=<sf>,<bw 7/8/9>,<cr 1-4>,12`, `AT+CRFOP` |

Defaults: 915.0 MHz, SF7, BW 250 kHz, CR 4/5, 10 dBm, sync word 0x12; E22 channel 65 (915.125 MHz),
air rate code 7 (62.5 kbps), 115200 baud. Facts behind them (research `proto2/LORA_RADIOS.md`,
computed with the Semtech SX1261/2 datasheet Rev 1.2 time-on-air formula):

- A dual-band, four-constellation MSM4 base stream plus 1005 is about 644 bytes per second. It fits
  at SF7 / BW500 (261 ms of airtime per second) or SF7 / BW250 (523 ms/s). SF7 / BW125 needs
  1046 ms/s and cannot keep up; MSM7 only fits at SF7 / BW250 or BW500. Configure the base receiver
  for MSM4 and send 1005 every 10 s.
- The E22 / E32 register values and the RYLR binary-over-base64 framing are composed from the
  manuals' tables, not vendor examples: read them back (E22 `C1 00 09`, E32 `C1 C1 C1`).
- E32 carries 58-byte packets at up to 19.2 kbps air rate: not enough for dual-band RTCM.
- REYAX adds 8 bytes per packet and base64 adds a third: dual-band RTCM does not fit at 1 Hz.

**Legal notes (engineering guidance, not a compliance determination; research `LORA_RADIOS.md`
§1.5-1.6).**

- **United States, 902-928 MHz (47 CFR Part 15).** A fixed single-channel LoRa link at 125 / 250 kHz
  is neither a §15.247(a)(1) frequency-hopping system nor a §15.247(a)(2) digital-modulation system
  (which needs a 6 dB bandwidth of at least 500 kHz). It then falls under §15.249: 50 mV/m at 3 m,
  about -1.25 dBm EIRP, a very short link. Full power needs hopping (at least 50 channels below
  250 kHz 20 dB bandwidth, 25 channels at or above, 0.4 s dwell) or BW500 with a measured 6 dB
  bandwidth of 500 kHz or more (unverified for LoRa). RTK Lite does not hop. The 10 dBm default is
  already above §15.249; it is a bench value, and you are responsible for the power, antenna and
  bandwidth you use. Whether the EBYTE / REYAX modules' grants allow this use was not checked.
- **433 MHz in the US** (§15.231) allows only control signals with long silent periods: a 1 Hz RTCM
  link is not workable there. Amateur-radio use is a separate licensing question.
- **Europe, 863-870 MHz (CEPT ERC/REC 70-03 Annex 1).** Only 869.40-869.65 MHz (band h1.7, 500 mW
  e.r.p., 10 % duty cycle or LBT+AFA) has a useful airtime budget, about 100 ms per second averaged
  over an hour, and it is 250 kHz wide (BW500 does not fit). Set `AT-LoraFreq=869.525`, `AT-LoraBw=125`
  or 250 and `AT-LoraDutyCycle=10`: the base then budgets airtime over a one-hour window and drops
  packets beyond it, so corrections arrive every few seconds at best. The other sub-bands allow
  0.1-1 %. National rules vary.

## Tilt

Settings and behaviour are those of RTK Everywhere DIY tilt (`docs/TILT.md`): `ImuType`,
`ImuBaud`, `ImuMountRoll/Pitch/Yaw`, `HeadingSource`, `TiltMaxDeg`, `MotionHeadingMinSpeed`,
`EnableTilt`, `AntennaHeight` (pole length, mm), `AntennaPhaseCenter` (mm), `OutputTipAltitude`.

| `ImuType` | In RTK Lite | Notes |
|---|---|---|
| 1 FMI IM19 | no | needs RTK Everywhere |
| 2 UM981S internal | yes | needs `GnssType=2`; sends `CONFIG INS SLANTMEAS`, `CONFIG ANTENNADELTAHEN <pole>`, `SLANTSTATUSA 1`, `SLANTAPA ONCHANGED` and re-sends them when SLANTAPA stops |
| 3 Hipnuc, 4 WitMotion, 5 BNO08x UART-RVC, 6 Yesense | yes | UART at 115200 (WitMotion: 9600, then switched to 115200 / 100 Hz once) |
| 7 ISM330DHCX / ASM330LHHX / LSM6DSOX, 8 LSM6DSV16X, 9 ICM-42688-P | yes | register values identical to RTK Everywhere `DiyTilt.ino` |
| 10 ICM-20948, 12 MPU-6050 / 6500 / 9250 | yes (new in Lite) | values from research `proto2/IMU_MORE.md`; ICM-20948 I/O is 1.8 V, use a breakout with level shifting |
| 11 BNO085 / BNO086 I2C | yes (new in Lite) | minimal SH-2 client: accelerometer, calibrated gyro, game rotation vector at 100 Hz |

Differences from RTK Everywhere: the IMU is read from `loop()` rather than a FreeRTOS task, and the
tip is computed for the GGA that is being sent (RTK Everywhere uses the position published by its
previous loop). The NMEA splice is `NmeaTipSplice.h`, a port of `nmeaApplyCompensation()` /
`applyCompensationCommon()` (Tilt.ino) with three deliberate changes: digits in front of the decimal
point are never truncated (the sentence grows instead), N/S and E/W follow the sign of the tip, and
heights are computed in double. The GNS undulation adjustment is kept exactly as upstream, which marks
it "TODO - validate".

## Display, buttons, LEDs, battery

The status screen shows: fix type and satellites; horizontal / vertical 1-sigma accuracy from GST
(else HDOP); tilt state; `BT+/-`, NTRIP (`NT+`, `w` = Wi-Fi only), LoRa (`LRR` receiving, `LRT` base
transmitting); ROVER / BASE; battery; the last message. E-paper refreshes every 15 s (3 s after a fix
change), partially, with a full refresh every 20th time; while the panel is busy the firmware keeps
moving receiver and Bluetooth data. A 16x2 LCD shows the fix on line 1 and rotates the rest on line
2.

| `DisplayType` | Driver | Boards |
|---|---|---|
| 1, 3, 7 (SSD1306 / SSD1315 128x64), 2 (64x48), 4 (SH1106), 5 (72x40), 6 (128x32) | U8g2, I2C `DisplayAddress` (0x3C) | C3 OLED board; any board with I2C |
| 8 ILI9341, 9 ILI9342, 10 ST7789 240x320, 11 ST7789 135x240, 12 ST7789 172x320, 14 ST7735S | GFX Library for Arduino 1.5.0, `Arduino_HWSPI` | Waveshare C6 1.47"; any board with SPI pins + `PinDisplayCs/Dc` |
| 15 2.13" SSD1680, 16 1.54" SSD1681, 17 2.9" SSD1680 | GxEPD2 1.6.9 | T-Echo; any board with SPI + `PinDisplayCs/Dc/Busy` |
| 18 LCD 1602 I2C | hd44780 1.3.2 (`hd44780_I2Cexp`, address auto-detected) | any board with I2C |

On RP2040 / RP2350 the I2C pins must belong to I2C0 (GP4 / GP5 by default): the display libraries
use `Wire`.

Buttons are active low with internal pull-ups, 30 ms debounce. Defaults: button 1 press =
Bluetooth pairing (`ButtonFunction=8`), button 1 held 2 s = rover / base switch (`ButtonHoldFunction=6`,
saves and restarts), button 2 press = restart tilt alignment (`Button2Function=11`). Functions
(`AT-List=Button`) that do something in Lite: 6 rover/base, 7 Bluetooth mode (classic ESP32 /
Pico W, restarts), 8 pairing, 9 firmware update (RP2040: UF2 bootloader; nRF52: UF2 bootloader;
ESP32: message only), 10 mark waypoint (message with the current, tilt-corrected if possible,
position), 11 tilt restart, 12 Wi-Fi on/off, 13 display backlight / OLED power, 14 base: re-send
`GnssBaseCmds`, 1 power off (nRF52840 only, wakes on button 1). The menu functions (2-5) do nothing:
there is one screen.

`LedFunction` (`AT-List=Led`): 1 power (blinks below 20 %), 2 Bluetooth (on = connected), 3 RTK fix
(default: on = fixed, fast blink = float, slow blink = other fix, off = none), 4 corrections (on =
RTCM in the last 5 s), 5 base mode, 6 LoRa transmit flash, 8 Wi-Fi, 9 heartbeat, 10 tilt (on =
correcting). In command mode the LED blinks quickly. A NeoPixel shows red (no data / no fix), blue
(3D), light blue (DGNSS), orange (float), green (fixed; mint while tilt corrects), purple (command
mode), with a short dark gap every 2 s while no phone is connected.

Battery: `PinBatteryAdc` x `BatteryDividerRatio` (ESP32 calibrated millivolts; RP2040 3.3 V / 12-bit;
nRF52840 3.0 V internal reference / 12-bit), single-cell LiPo percentage from a 10-point table.

## Flashing

Build outputs are in `build/lite/<target>/` (`tools/build_lite.sh <target>`), each with a
`FLASHING.txt`.

- **ESP32-C3 / C6 / ESP32:** `esptool.py --chip esp32c3 --baud 921600 write_flash 0x0
  RTK_Lite_<target>_merged_flash_at_0x0.bin` (`esp32c6`, `esp32`). Enter the ROM bootloader with
  BOOT held while plugging in or pressing RESET. The C3 / C6 boards enumerate on native USB; on the
  first flash of a board whose previous firmware disabled USB, hold BOOT.
- **Raspberry Pi Pico / Pico W / Pico 2 W:** hold BOOTSEL, plug in USB, copy
  `RTK_Lite_<target>.uf2` onto the RPI-RP2 (RP2350) drive. Later updates: button function 9, or
  `arduino-cli upload` (1200-baud touch).
- **LilyGO T-Echo:** double-tap RESET; the UF2 bootloader drive appears (its name was not checked,
  [U]); copy
  `RTK_Lite_lilygo-t-echo.uf2` onto it. Alternatives: `adafruit-nrfutil dfu serial -pkg
  RTK_Lite_lilygo-t-echo.zip -p <port> -b 115200 --singlebank`, or over the air with the `.zip` and
  nRF Connect / Bluefruit Connect (the BLE DFU service is built in). The image is for the S140 6.1.1
  SoftDevice that the T-Echo bootloader (0.6.1) carries.

Settings survive updates as long as the settings layout does not change (a different layout falls
back to the defaults). `ATF` restores the defaults.

## Building

```
tools/setup-toolchain-lite.sh          # once: cores esp32 3.0.7, rp2040 6.5.0, adafruit nrf52 1.7.0,
                                       # adafruit-nrfutil, pinned libraries in ~/Arduino-lite
tools/build_lite.sh --list
tools/build_lite.sh raspberry-pi-pico-w
tools/build_lite.sh all                # writes build/lite/SIZES.md
tools/tilt_host_test/run_lite.sh       # host tests for the shared code
```

The setup script writes its own arduino-cli config (`~/.arduino-lite/arduino-cli.yaml`) with a
separate sketchbook, so RTK Lite's libraries never change how RTK Everywhere resolves its own. The
cores are shared (`~/.arduino15`). Pinned libraries (research `proto2/LIBRARIES.md`, compile-tested
on all three cores): U8g2 2.36.19, GxEPD2 1.6.9, Adafruit GFX Library 2.0.1, Adafruit BusIO 1.17.4,
GFX Library for Arduino 1.5.0 (the newest that builds on arduino-esp32 3.0.7), hd44780 1.3.2,
RadioLib 7.8.1 (8.0.0 removed the float `begin()`), Adafruit NeoPixel 1.16.0.

Code layout: `Firmware/RTK_Lite/` (sketch: `LiteBoards.h` pins, `LiteConfig.h` features,
`LiteSettings.cpp` storage and AT table, `LiteCommands.cpp`, `LiteGnss.cpp`, `LiteLink.cpp`,
`LiteNtrip.cpp`, `LiteLora.cpp`, `LiteTilt.cpp`, `LiteDisplay.cpp`, `LiteIo.cpp`) and the shared,
host-tested headers in `Firmware/libraries/DiyRtkCore/src/`: new for RTK Lite are `NmeaTipSplice.h`,
`GnssStream.h` (NMEA / RTCM demux, CRC-24Q, RTCM packetizer), `LinkCodecs.h` (base64, NTRIP request,
EBYTE frames, REYAX parsing) and `ImuI2c.h` (I2C IMU drivers); existing headers are used unchanged.

## Known limits

- One correction source at a time (see "Corrections").
- No NTRIP server, no SD logging, no Web Config, no OTA from the internet. Updates go over USB (all),
  UF2 (RP2040, nRF52840) or BLE DFU (nRF52840).
- The NTRIP connect call blocks for up to 3 s. The receiver UART buffer (4 KB on ESP32 / RP2040)
  holds about 1-2 s of typical NMEA output, so a slow caster can cost a few sentences.
- USB and Bluetooth drop whole chunks of receiver data when the host does not read fast enough,
  rather than blocking the firmware.
- The tilt EKF runs in software floating point on the ESP32-C3 / C6 and RP2040 (no FPU); its 100 Hz
  update cost on those MCUs has not been measured.
- LoRa does not hop channels and does not do listen-before-talk.
- Pico W / Pico 2 W run BLE or SPP, not both.
- Base mode needs the receiver to be configured as a base (`GnssBaseCmds` or the vendor tool through
  the bridge).

## Untested on hardware (UNVERIFIED)

Everything here was compiled and the shared code host-tested; nothing ran on a board. In
particular:

- Run-time heap with Wi-Fi + BLE together on the ESP32-C3 / C6 and Pico W.
- BLE NUS throughput and reconnection on all three stacks (Bluedroid, Bluefruit, BTstack), and
  Classic SPP on Pico W / classic ESP32.
- Receiver baud detection and every setup script on real receivers (the scripts themselves are
  host-tested against the manuals in `test_gnss_profiles.cpp`).
- The L76K's 9600 baud default on the T-Echo; the T-Echo CN1 UART pins; touch button level.
- The SX1262 / SX1276 link (incl. T-Echo TCXO 1.8 V and DIO2 RF switch), EBYTE configuration frames
  and read-back, the RYLR base64 payloads, the duty-cycle budget.
- I2C IMU drivers new in Lite (ICM-20948, MPU-6050/9250, BNO08x SH-2) and clock stretching on each
  MCU; the IMU mounting conventions on the new parts.
- Display layouts on each panel size, e-paper partial refresh and ghosting, ST7789 offsets on the
  Waveshare C6, LCD 1602 backpack detection.
- Battery scaling on each board; the ESP32-C6 strapping pins used for the DevKit LoRa plan.
- The tilt EKF timing on MCUs without an FPU.

## Provenance

- The bridge idea, the `$$$` escape with a guard time and the `AT` / `AT-Name=value` /
  `AT-Name?` / `ATA` / `ATW` / `ATZ` / `ATF` / `ATX` command style follow SparkFun's BlueSMiRF v2
  firmware (`SparkFun_BlueSMiRF-v2/Firmware/BlueSMiRF-v2`, Commands.ino, Tasks.ino), MIT licence,
  Copyright (c) 2026 SparkFun Electronics. RTK Lite's code is new; no BlueSMiRF source was copied.
- `NmeaTipSplice.h` is a port of RTK Everywhere's `nmeaApplyCompensation()` /
  `applyCompensationCommon()` (Tilt.ino) and its DDMM formatting (`coordinateConvertInput`,
  System.ino); `LiteTilt.cpp` follows `DiyTilt.ino`; the NTRIP request follows `NtripClient.ino`.
  Same licence as RTK Everywhere.
- Pin plans, library pins, LoRa and IMU facts: research notes `boards3/OTHER_BOARDS.md`,
  `boards2/DISPLAY_BOARDS.md`, `proto2/LIBRARIES.md`, `proto2/LORA_RADIOS.md`, `proto2/IMU_MORE.md`,
  `imu/DRIVER_FACTS.md` (2026-12-22), and the vendor documents they cite.
