# ESP32 board pin plans for the DIY RTK rover (RTK Everywhere fork)

Prepared 2026-12-22 for Robert DeMuth's fork of SparkFun RTK Everywhere. Read-only research: no repository was modified.

**Conventions**
- "TX" and "RX" are from the ESP32's side. "GNSS TX (ESP32 TX)" means the ESP32 pin that drives the receiver's RX input.
- **[V]** means verified this session against the manufacturer document cited.
- **[C]** means community or secondary source only (no manufacturer document found).
- **[U]** means unverified or inferred. Check it on the bench before committing a board profile.
- Arduino core: arduino-esp32 **3.0.7**, the version the fork's CI pins (`.github/workflows/compile_firmware.yml`: `arduino-cli core install esp32:esp32@3.0.7`). 3.0.7 is also the last 3.0.x tag on GitHub.

## 0. Chip-level rules that apply to every board

| Rule | ESP32 (classic) | ESP32-S3 | Source |
|---|---|---|---|
| Strapping pins | GPIO0, GPIO2, GPIO5, MTDI (GPIO12), MTDO (GPIO15) | GPIO0, GPIO3, GPIO45, GPIO46 | ESP32 datasheet v5.3, "Boot Configurations", Table 3-1; ESP32-S3 datasheet v2.2, "Boot Configurations", Table 3-1 [V] |
| Flash/PSRAM pins (never use) | GPIO6-11, plus GPIO16/17 on WROVER/PSRAM modules | GPIO26-32; also GPIO33-37 with octal flash or PSRAM (R8 parts) | ESP-IDF GPIO docs (esp32 and esp32s3 pages, "SPI0/1" notes) [V] |
| Input-only pins | GPIO34-39, with no internal pull-up or pull-down | none | ESP-IDF GPIO doc (esp32) [V] |
| USB pins | n/a (external USB-UART bridge) | GPIO19 (D-) and GPIO20 (D+) are USB-JTAG by default; reusing them disables USB-JTAG | ESP-IDF GPIO doc (esp32s3) [V] |
| ADC with Wi-Fi | "ADC2 is also used by Wi-Fi." Put battery sensing on ADC1 (GPIO32-39). | Prefer ADC1 (GPIO1-10) as well; the S3 ADC2/Wi-Fi interaction was not checked this session **[U]**. | ESP-IDF ADC oneshot doc (esp32) [V] |
| Bluetooth Classic (SPP) | **Yes.** "Bluetooth v4.2 BR/EDR and Bluetooth LE" | **No.** The S3 has a Bluetooth LE (Bluetooth 5) baseband only, so BLE serial only. | ESP32 datasheet; ESP32-S3 datasheet [V] |

Strapping-pin notes:
- GPIO12 (MTDI) selects the flash voltage at reset. If an attached device pulls it high at reset, a 3.3 V-flash module will not boot. (The datasheet names MTDI for "VDD_SDIO" voltage; the boot failure is the practical consequence.)
- On the S3, GPIO45 selects the VDD_SPI voltage, and GPIO46 must be low for SPI boot.

**arduino-esp32 3.0.7 default UART pins.** These come from `cores/esp32/HardwareSerial.h` [V]. Always pass pins explicitly to `SerialN.begin(baud, cfg, rx, tx)`.

| Target | Serial1 RX/TX | Serial2 RX/TX |
|---|---|---|
| ESP32 | 26 / 27 | 4 / 25 |
| ESP32-S3 | 15 / 16 | **19 / 20 (the USB pins)** |

On an S3, calling `Serial2.begin(baud)` without pins takes over native USB.

### Firmware-build facts to carry into every board profile

Partition tables in the fork:
- `Firmware/RTKEverywhere.csv` ends at 0xF90000, so it **needs 16 MB flash**. It has two 6 MB OTA app slots.
- `RTKEverywhere_8MB.csv` ends at 0x7F7000, for **8 MB flash**. It has two 0x3DE000 (4,055,040-byte) app slots. That matches the CI flag `upload.maximum_size=4055040`.
- Neither table fits a 4 MB board (DevKitC-32E, CYD, S3 Super Mini).
- Whether the RTK Everywhere app fits a 4 MB OTA layout (the `min_spiffs` scheme allows 1.9 MB per app) is **[U]**. Check the compiled `.bin` size.

CI problem in the fork's workflow:
- The workflow passes `PSRAM=qio` for S3 boards.
- arduino-esp32 3.0.7 `boards.txt` offers only `PSRAM=disabled|enabled|opi` for `esp32s3` (the "enabled" value means QSPI PSRAM).
- `qio` is not a listed value. Use `PSRAM=opi` for N8R8/N16R8 modules and `PSRAM=enabled` for FH4R2/N8R2 parts. Whether arduino-cli rejects or ignores `qio` was not tested **[U]**.

---

## a. SparkFun BlueSMiRF v2 (WRL-24113 PTH / headers; WRL-30414 JST)

**Module:** ESP32-PICO-MINI-02 (ESP32-PICO-V3-02 SiP), **8 MB flash + 2 MB PSRAM**.

Sources:
- Hookup guide `docs/hardware-overview.md` §"ESP32 Pico-Mini" in github.com/sparkfun/SparkFun_BlueSMiRF-v2 [V].
- Espressif ESP32-PICO-MINI-02 datasheet: "8 MB SPI flash", "2 MB PSRAM" [V].
- The datasheet note also says: "Pins CMD/IO11 and CLK/IO6 are used for connecting the embedded flash, and pins SD2/IO9 and SD3/IO10 are used for connecting embedded PSRAM. These pins are not led out." So IO7 and IO8 are available on this module, unlike on WROOM [V].

### Pins actually used and broken out

Sources: hookup guide "Pin Connections" table; firmware `Firmware/BlueSMiRF-v2/Begin.ino` and `HardwareTest.ino`; PTH schematic `Hardware/PTH/SparkFun_BlueSMiRF-v2.kicad_sch` (net labels TX_HV/LV, RX_HV/LV, ~CTS, ~RTS, PAIR, Status, Connect) [V].

| ESP32 pin | Function | Header? | Notes |
|---|---|---|---|
| GPIO1 (U0TXD) | `TX` / TXO | yes | Through a BSS138 level shifter. The high side is `VCC` (3.3-6.0 V input). |
| GPIO3 (U0RXD) | `RX` / RXI | yes | Level shifted, as above. |
| GPIO19 | `CTS` (input) | yes | "Direct connection to GPIO; no logic-level conversion". The firmware comment says it has an external pull-up. |
| GPIO22 | `RTS` (output) | yes | Direct GPIO, 3.3 V only. |
| GPIO0 | PAIR button | no | Also the boot strap (hold for bootloader). |
| GPIO8 | STATUS LED (red) | no | The firmware moves it to GPIO14 when no PSRAM is found (dev-board fallback). |
| GPIO13 | CONNECT LED (green) | no | |
| EN | `RST` PTH pad | pad | |
| GPIO15 | struck through in the guide ("~~GPIO 15~~ Disables Debug") | no | Whether MTDO is strapped to silence the ROM boot log on the shipping board is **[U]**; check the schematic PDF. |

- The header is 6 pins: GND, CTS, VCC, TX, RX, RTS. Flow control is off by default (`AT-FlowControl=1` enables it).
- JP2 bypasses the AP2112K-3.3 LDO.

**Free GPIO for an IMU:**
- **None are broken out beyond the 6-pin header.** The other ~20 module GPIOs reach no pad.
- The only practical spare pins are **CTS (GPIO19) and RTS (GPIO22)**, which you can repurpose when flow control is not used.

**Errors in SparkFun's own hookup guide (do not copy them):**
- The "Serial Pins" tab lists `RX0 = GPIO1, TX0 = GPIO3`. On ESP32, GPIO1 is U0TXD and GPIO3 is U0RXD (DevKitC J3 table and the arduino-esp32 `esp32` variant: `TX = 1; RX = 3`).
- It also says the default SPI is SCK 32 / MISO 25 / MOSI 26 / SS 27. The arduino-esp32 `esp32` variant has SCK 18 / MISO 19 / MOSI 23 / SS 5. Neither SPI set is broken out anyway.

**Recommended assignment**

| Role | Pin | Notes |
|---|---|---|
| GNSS UART | Header TX = GPIO1 (to GNSS RX), RX = GPIO3 (from GNSS TX); UART0 | Set `VCC` to the GNSS logic level (3.3 V). UART0 also carries the ROM boot banner and any `Serial` debug, so build with debug off. Confirm the receiver ignores the boot banner **[U]**. |
| GNSS reset / PPS | not available | |
| IMU UART (option 1) | Serial1 RX = GPIO19 (CTS pad), TX = GPIO22 (RTS pad) | Keep flow control disabled. 3.3 V logic only. |
| I2C (option 2, instead of IMU UART) | SDA = GPIO19, SCL = GPIO22 | Add a 4.7 k pull-up on GPIO22. Check the existing CTS pull-up value against your bus speed. |
| Buttons | PAIR = GPIO0 | Only one. |
| Status LEDs | GPIO8 (red), GPIO13 (green) | |
| Display, battery ADC, charger STAT | none | Use another MCU, or the GNSS board's own facilities. |

**Bottom line:** the BlueSMiRF v2 is a good Classic-SPP bridge for one UART. It cannot host GNSS + IMU UART + I2C at the same time.

- **Bluetooth:** Classic SPP yes (ESP32).
- **FQBN (3.0.7):** `esp32:esp32:esp32:FlashSize=8M,PSRAM=enabled,PartitionScheme=default_8MB`, or a custom table via `--build-property build.partitions=RTKEverywhere_8MB`. SparkFun's guide says to select "ESP32 Dev Module".
- Leave FlashMode at the default (QIO). Fall back to `FlashMode=dio` if it fails to boot **[U]**.

---

## b. Espressif ESP32-DevKitC V4 (ESP32-DevKitC-32E / -32UE) and 30-pin clones

**Module:** ESP32-WROOM-32E (PCB antenna) or WROOM-32UE (U.FL), **4 MB flash, no PSRAM** (Espressif user guide, "Ordering Information") [V].

On-board peripherals (user guide, "Functional Description") [V]:
- 5 V power LED (not GPIO).
- USB-UART bridge to UART0, GPIO1/3.
- **Boot button = GPIO0.**
- EN (reset) button.
- **No user LED and no RGB LED.**

### Header map (Espressif J2/J3 tables) [V]

- **J2:** 3V3, EN, VP (GPIO36), VN (GPIO39), IO34, IO35, IO32, IO33, IO25, IO26, IO27, IO14, IO12, GND, IO13, D2 (GPIO9), D3 (GPIO10), CMD (GPIO11), 5V
- **J3:** GND, IO23, IO22, TX (GPIO1), RX (GPIO3), IO21, GND, IO19, IO18, IO5, IO17, IO16, IO4, IO0, IO2, IO15, D1 (GPIO8), D0 (GPIO7), CLK (GPIO6)
- D0-D3, CMD and CLK "are used internally for communication between ESP32 and SPI flash memory … Avoid using these pins".
- GPIO16/17 are free on WROOM but reserved on WROVER boards.

### Classification

| Class | GPIOs |
|---|---|
| Free and safe (I/O) | 4, 13, 14\*, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33 |
| Input-only, no pulls | 34, 35, 36 (VP), 39 (VN) |
| Strapping, avoid or use with care | 0 (BOOT), 2, 5, 12 (never pull high at reset), 15 |
| Do not use | 6-11 (flash), 1/3 (USB-UART console) |

\* GPIO14 is not a strapping pin, but it is commonly reported to toggle during boot **[U]**. Avoid it for anything that must stay quiet at reset.

**Recommended assignment** (matches the fork's generic default for GNSS: TX 17 / RX 16):

| Role | Pin | Notes |
|---|---|---|
| GNSS UART (Serial2) | TX = **GPIO17** (to GNSS RX), RX = **GPIO16** (from GNSS TX) | Pass pins explicitly. The 3.0.7 Serial2 defaults are RX 4 / TX 25. |
| GNSS PPS | **GPIO34** | Input-only is fine. The fork currently uses GPIO15, a strapping pin; avoid that. |
| GNSS RESET | **GPIO25** | Drive open-drain or through an NPN to the receiver's active-low reset. |
| IMU UART (Serial1) | TX = **GPIO27**, RX = **GPIO26** | These equal the 3.0.7 Serial1 defaults. |
| I2C (fuel gauge, OLED) | SDA = **GPIO21**, SCL = **GPIO22** | Arduino `esp32` variant defaults. |
| SPI display (optional, VSPI) | SCK 18, MOSI 23, MISO 19, CS 5, DC 4, RST 14 (or tie to EN), BL 13 or 3V3 | CS on GPIO5 is acceptable because the strap default (pull-up) equals the CS idle level. |
| Buttons | BTN1 = **GPIO32**, BTN2 = **GPIO33** (internal pull-up, to GND) | GPIO0 BOOT is readable after boot as a third button. |
| Status LED | **GPIO13** with 330 ohm to an LED | |
| Battery ADC | **GPIO35** (ADC1_CH7) | Use a 100 k/100 k divider plus 100 nF. |
| Charger STAT / PGOOD | **GPIO39** / **GPIO36** | Add external 10 k pull-ups to 3V3. |

**30-pin clones (DOIT ESP32 DEVKIT V1 and similar):**
- The arduino-esp32 variant `doitESP32devkitV1` defines `LED_BUILTIN = 2` [V], so the on-board blue LED is on strapping GPIO2.
- The header set commonly omits GPIO0 and the six flash pins **[C]**.
- USB bridges vary (CP2102 or CH340) **[C]**, and some clones carry the older ESP32-WROOM-32 (not E) **[C]**.
- The plan above still works, because every pin it uses appears on the usual 30-pin header **[C]**. Verify against your board's silkscreen.

- **Bluetooth:** Classic SPP yes.
- **FQBN:** `esp32:esp32:esp32:FlashSize=4M,PSRAM=disabled,PartitionScheme=min_spiffs`. The fork's RTKEverywhere.csv (16 MB) and the 8 MB table do not fit. Use DevKitC-VE (WROVER-E, 8 MB) or another 8 MB+ board if the app exceeds 1.9 MB **[U]**.

---

## c. Espressif ESP32-S3-DevKitC-1 v1.1 (N8R8 / N16R8) and "ESP32-S3 N16R8 dual Type-C" clones

**Module:** ESP32-S3-WROOM-1 / -1U.

Current SKUs (Espressif user guide v1.1, "Ordering Information") [V]:
- ESP32-S3-DevKitC-1-N16R8 / 1U-N16R8: 16 MB flash, 8 MB PSRAM.
- N32R16V (WROOM-2).
- N8, N8R2 (EOL).
- Adafruit sells the **N8R8** as product #5336 (8 MB + 8 MB) [V].

Espressif note [V]: "For boards with Octal SPI flash/PSRAM memory embedded ESP32-S3-WROOM-1/1U modules … GPIO35, GPIO36 and GPIO37 are used for the internal communication … not available for external use." That applies to all **R8 variants**.

On-board peripherals [V]:
- **Addressable RGB LED on GPIO38** (v1.1). The initial board version used **GPIO48**.
- Boot = GPIO0.
- Reset.
- USB-to-UART port (UART0, GPIO43 TX / GPIO44 RX).
- Native USB port (GPIO19/20).
- 3.3 V power LED.

### Header map (J1/J3 tables) [V]

- **J1:** 3V3, 3V3, RST, 4, 5, 6, 7, 15, 16, 17, 18, 8, 3, 46, 9, 10, 11, 12, 13, 14, 5V, G
- **J3:** G, TX (43), RX (44), 1, 2, 42, 41, 40, 39, 38, 37, 36, 35, 0, 45, 48, 47, 21, 20, 19, G, G

### Classification (R8 boards)

| Class | GPIOs |
|---|---|
| Free and safe | 1, 2, 4-18, 21, 38 (if not using the RGB LED; v1.1), 39-42 (JTAG pins, free if not debugging), 47, 48 (v1.1) |
| Strapping | 0, 3, 45, 46 |
| USB | 19, 20 (free only if native USB and JTAG are unused) |
| Console | 43, 44 (UART0 via USB-UART bridge) |
| Not available | 26-32 (not on headers), 35-37 (octal PSRAM on R8) |

**Recommended assignment** (GNSS pins agree with the fork's `BOARD_AI_S3_N16R8` profile):

| Role | Pin | Notes |
|---|---|---|
| GNSS UART1 | TX = **GPIO17**, RX = **GPIO18** | These are U1TXD/U1RXD in Espressif's J1 table. |
| GNSS PPS / RESET | **GPIO16** / **GPIO15** | |
| IMU UART2 | TX = **GPIO4**, RX = **GPIO5** | Never rely on the Serial2 defaults (19/20). |
| I2C | SDA = **GPIO8**, SCL = **GPIO9** | `esp32s3` variant defaults. |
| SPI display (FSPI) | SCK 12, MOSI 11, MISO 13, CS 10, DC 14, RST 21, BL 47 | These are the `esp32s3` variant SPI defaults. |
| Buttons | BOOT = GPIO0, plus **GPIO1**, **GPIO2** | Internal pull-ups. |
| Status LED | On-board RGB: **GPIO38** (v1.1) or **GPIO48** (v1.0 and the YD clone) | Add an external LED on GPIO42 if wanted. |
| Battery ADC | **GPIO7** (ADC1_CH6) | |
| Charger STAT | **GPIO6** | |
| SD card (optional, SPI) | Share FSPI; CS = **GPIO39** | |

**"ESP32-S3 N16R8 dual Type-C" clone (VCC-GND Studio YD-ESP32-S3 and copies):**
- Vendor README (github.com/vcc-gnd/YD-ESP32-S3) [V]:
  - ESP32-S3-WROOM-1.
  - Header table identical to DevKitC-1.
  - **CH343P** USB-UART.
  - Second USB-C wired to GPIO19/20.
  - **WS2812 on GPIO48**, with TX and RX LEDs on GPIO43/44.
  - The same note that GPIO35-37 are used by octal flash/PSRAM.
- Solder jumpers "RGB", "IN-OUT" and "USB-OTG" may need bridging for the RGB LED to work and for USB VBUS to reach 5 V **[C]**.
- Amazon listings use the same name for various makers (DORHEA, Lonely Binary and others). Confirm the module marking and run `esptool flash_id`. PSRAM size shows in the boot log.

- **Bluetooth:** BLE only.
- **FQBN:**
  - N16R8: `esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,FlashMode=qio,USBMode=hwcdc,CDCOnBoot=default` with `build.partitions=RTKEverywhere`.
  - N8R8: the same with `FlashSize=8M` and `RTKEverywhere_8MB`.
  - With octal PSRAM, keep FlashMode=qio. `FlashMode=opi` is only for octal-flash modules (WROOM-2 / N32R16V).

---

## d. Cheap Yellow Display ESP32-2432S028R (and the 2-USB "CYD2USB" variant)

**Module and memory:** ESP32-WROOM-32 class.
- The schematic `OriginalDocumentation/5-Schematic/ESP32-2432S028-MCU.jpg` (V0.1, 2022-07-15) shows a separate 25Q32 flash (U4), so **4 MB flash, no PSRAM** [V]. The OriginalDocumentation folder holds the ESP32-WROOM-32 and 25Q32JVSSIQ datasheets.
- USB-UART: CH340C with two-transistor auto-reset (T1/T2 to IO0/RST); Micro-USB on the original board [V].
- Power: two AMS1117-3.3 regulators (U7 for the ESP32, U1 for the TFT). P1 VIN feeds the 5 V rail through an AO3401 [V, schematic].

Source for all pins below: witnessmenow/ESP32-Cheap-Yellow-Display `PINS.md`, cross-checked against the MCU schematic [V].

| Peripheral | Pins |
|---|---|
| Display (HSPI): ILI9341 (original) / **ST7789** (CYD2USB) | SCK 14, MOSI (SDI) 13, MISO (SDO) 12, CS 15, DC (RS) 2, **BL 21**, RST tied to EN (`TFT_RST -1`) |
| Touch: XPT2046 (separate pins) | CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36 |
| microSD (VSPI) | CS 5, SCK 18, MISO 19, MOSI 23 |
| RGB LED (active-low, 1 k to 3.3 V) | Red 4, Green 16, Blue 17 |
| LDR | 34 (1 M/1 M divider, LDR to GND per schematic; not a free input) |
| Speaker | 26 (to the amplifier; not usable as GPIO at the P4 connector) |
| Buttons | BOOT = IO0 (usable after boot), RESET = EN |
| USB-UART | IO1/IO3 (also on P1 through 100 ohm resistors) |

Display configuration for the 2-USB variant: `DisplayConfig/CYD2USB/User_Setup.h` uses `ST7789_DRIVER`, `TFT_RGB_ORDER TFT_BGR` and `TFT_INVERSION_OFF`, with the same pins (MISO 12, MOSI 13, SCLK 14, CS 15, DC 2, BL 21) [V]. The exact USB connector types on CYD2USB were not verified **[U]**.

### Connectors (all 1.25 mm "Molex PicoBlade", PINS.md) [V]

| Connector | Pins | Notes |
|---|---|---|
| **P1** | VIN, TX (IO1), RX (IO3), GND | Shared with the CH340, so it conflicts while USB is connected. |
| **P3** | GND, **IO35** (input-only, no pull-up), **IO22**, IO21 | IO21 is the TFT backlight: not usable. |
| **CN1** | GND, **IO22**, **IO27**, 3.3 V | The schematic shows a 10 k pull-up (R18) on IO27. |
| **P4** | Speaker (amp output) | |

**Truly free without rework:** IO22, IO27 and IO35 (input). IO0 is usable as a button after boot.

### Recommended assignment

| Plan | Role | Pins |
|---|---|---|
| **A: no rework (GNSS only)** | GNSS UART | TX = **IO27** (CN1), RX = **IO22** (CN1/P3) |
| | PPS | **IO35** (P3) |
| | IMU / I2C | none |
| | Buttons / status | IO0 BOOT plus the touchscreen; status on the RGB LED (IO4/16/17) |
| **B: sacrifice the RGB LED (solder to LED pads)** | IMU UART | TX = **IO17** (blue), RX = **IO16** (green) **[U]**: the LED flickers with traffic. IO4 is the status LED. |
| **C: sacrifice microSD (SD-sniffer or pad wiring)** | I2C | SDA = **IO23**, SCL = **IO18** **[U]**. Check which SD lines carry the RN2 10 k pull-ups. |
| | Spare | IO19 and IO5 (strapping; default pull-up) for a second UART or button **[U]** |

- **Battery:** the CYD has no battery input or battery ADC. Feed 5 V from a boost or power-bank module into VIN (P1) or USB. Read the charge state through a MAX17048 on Plan C's I2C, or from the charger module's own LEDs.

**Conflicts in the fork's `BOARD_CYD_ESP32_2432S028` profile (read-only finding):**
- It sets `PIN_I2C_SDA_DEFAULT 25` and `PIN_I2C_SCL_DEFAULT 26`. GPIO25 is the XPT2046 touch CLK and GPIO26 is the speaker amplifier, so I2C there breaks touch.
- `BOARD_FLASH_SIZE 4` conflicts with the 16 MB `RTKEverywhere.csv` partition that CI applies to every board.

- **Bluetooth:** Classic SPP yes.
- **FQBN:** `esp32:esp32:esp32:FlashSize=4M,PSRAM=disabled,PartitionScheme=min_spiffs` (see the partition caveat in §0).

---

## e. Briefly: other boards

### ESP32-S3 Super Mini ("ESP32-S3FH4R2" thumb board)

**No manufacturer documentation was found. Everything here is [C].**
- Chip: ESP32-S3**FH4R2**: 4 MB flash and 2 MB **quad** PSRAM in-package. Espressif's hardware design guide does confirm [V] that "The in-package Quad SPI PSRAM in ESP32-S3RH2 and ESP32-S3FH4R2 does not occupy GPIO33-GPIO37."
- Edge pins: GPIO1-13, 43, 44 plus 5V, 3V3 and GND. Back pads: GPIO14-18, 21, 33-42, 45-48.
- RGB (WS2812) and a red LED share GPIO48. A blue LED shows charging.
- Native USB only (GPIO19/20), BOOT = GPIO0.
- A small Li-ion charger (TP4054 reported) on B+/B- pads.
- GPIO3 reportedly connects to a 100 k/100 k VBUS divider.
- Clones vary.

Recommended assignment:

| Role | Pin |
|---|---|
| GNSS | TX = GPIO4, RX = GPIO5 |
| PPS / RESET | GPIO6 / GPIO7 |
| I2C | SDA 8, SCL 9 |
| IMU UART2 | TX = GPIO10, RX = GPIO11 |
| Buttons | GPIO0, GPIO2 |
| Status LED | GPIO48 (RGB) |
| Battery ADC | GPIO1 (external divider) |
| Charger STAT | GPIO13 |
| USB-power sense | GPIO3 |

Notes:
- The fork's `BOARD_ESP32_S3_SUPERMINI` profile puts the status LED on **GPIO8, the same pin as I2C SDA**: a conflict.
- It also puts GNSS on GPIO43/44 (UART0). That is workable because the console runs on USB CDC, but the ROM boot log still goes out U0TXD.
- **Bluetooth:** BLE only.
- **FQBN:** `esp32:esp32:esp32s3:FlashSize=4M,PSRAM=enabled,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=min_spiffs`.

### LilyGO T-Display-S3 (non-touch / touch)

- **Chip:** ESP32-S3R8 with **16 MB flash and 8 MB OPI PSRAM** (LilyGO README table) [V].
- **Display:** 1.9 in 170x320 over an **8-bit parallel (i80)** bus. Pins from the arduino-esp32 variant `lilygo_t_display_s3` and LilyGO `examples/factory/pin_config.h`, which agree [V]:
  - D0-D7 = 39, 40, 41, 42, 45, 46, 47, 48
  - WR 8, RD 9, DC 7, CS 6, RES 5
  - **Backlight 38**
  - **LCD/battery power enable 15** (`PIN_POWER_ON`)
- **Buttons:** **GPIO0** and **GPIO14**.
- **Battery ADC:** **GPIO4** (`PIN_BAT_VOLT`).
- **Touch version:** I2C SDA 18 / SCL 17, INT 16, RST 21.
- **Free pins** (the variant's `PIN_xx` list): 1, 2, 3, 10, 11, 12, 13, 16, 17, 18, 21, 43, 44. Pins 16, 17, 18 and 21 are taken on the touch version.

Recommended assignment:

| Role | Pin |
|---|---|
| GNSS | TX = GPIO43, RX = GPIO44 (the console is USB CDC; `build.cdc_on_boot=1` in boards.txt) |
| PPS / RESET | GPIO10 / GPIO11 |
| IMU UART2 | TX = GPIO1, RX = GPIO2 |
| I2C | SDA 18, SCL 17 (shared with touch on the touch version) |
| Buttons | GPIO0, GPIO14 |
| Status LED | none on board; use the display, or an external LED on GPIO12 |
| Battery ADC | GPIO4 |
| Charger STAT | GPIO13 (external charger only) |

- **Bluetooth:** BLE only.
- **FQBN:** `esp32:esp32:lilygo_t_display_s3:CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB`. Flash (16 MB) and PSRAM (opi) are fixed by the board entry. A custom 16 MB table is also fine.

### Heltec WiFi LoRa 32 V3 (V3.1 / V3.2)

Sources: the Heltec datasheet HTIT-WB32LA V3.2 PDF (tables 2.2-1/2.2-2) [V] and the arduino-esp32 variant `heltec_wifi_lora_32_V3` [V].

- **Chip:** ESP32-S3**FN8**: **8 MB in-package flash, no PSRAM** (Heltec datasheet). Note that boards.txt sets `psram_type=qspi` anyway.
- **SX1262:** NSS 8, SCK 9, MOSI 10, MISO 11, RST 12, BUSY 13, **DIO1 14**. The variant names GPIO14 `DIO0` (a holdover from SX127x).
- **OLED (SSD1306):** SDA 17, SCL 18, RST 21. It is powered from Vext: **GPIO36 LOW turns Vext on**.
- **LED:** GPIO35 ("LED Write Ctrl").
- **PRG button:** GPIO0.
- **VBAT:** GPIO1. The datasheet gives the divider as 100/(100+390). The **ADC enable on GPIO37** comes from community sources, and its polarity reportedly differs between V3.1 and V3.2 **[C]**.
- The UART0 header (43/44) goes to a CP2102.
- Heltec's datasheet lists GPIO33-37 on the header. The Heltec wiki calls GPIO33-38 reserved. Avoid them for new signals.

Recommended assignment:

| Role | Pin |
|---|---|
| GNSS | TX = GPIO47, RX = GPIO48 |
| PPS / RESET | GPIO38 / GPIO39 |
| IMU UART2 | TX = GPIO6, RX = GPIO7 |
| I2C | share the OLED bus on 17/18 (SSD1306 0x3C; MAX17048 0x36), remembering it is switched by Vext |
| Buttons | GPIO0 PRG, plus GPIO2 |
| Status LED | GPIO35 |
| Battery | GPIO1 with GPIO37 enable |
| Charger | on board |

- **Bluetooth:** BLE only.
- **FQBN:** `esp32:esp32:heltec_wifi_lora_32_V3`. Flash is fixed at 8 MB, so use `RTKEverywhere_8MB.csv`.
- **LoRa use:** in the US use the 902-928 MHz band under Part 15.247. See PARTS_LIST.md §radios.

---

## Summary table

| Board | Flash / PSRAM | Classic SPP | GNSS TX/RX | IMU TX/RX | I2C SDA/SCL | Status LED | Battery ADC |
|---|---|---|---|---|---|---|---|
| BlueSMiRF v2 | 8 MB / 2 MB | yes | 1 / 3 (header) | 22 / 19 (RTS/CTS pads) | (alt.) 19 / 22 | 8, 13 | none |
| DevKitC-32E | 4 MB / - | yes | 17 / 16 | 27 / 26 | 21 / 22 | 13 (ext) | 35 |
| S3-DevKitC-1 N16R8 / N8R8 | 16 or 8 MB / 8 MB OPI | no | 17 / 18 | 4 / 5 | 8 / 9 | 38 (v1.1) / 48 | 7 |
| CYD 2432S028R | 4 MB / - | yes | 27 / 22 | 17 / 16 (Plan B) | 23 / 18 (Plan C) | 4 (red) | none |
| S3 Super Mini [C] | 4 MB / 2 MB QSPI | no | 4 / 5 | 10 / 11 | 8 / 9 | 48 | 1 (ext) |
| T-Display-S3 | 16 MB / 8 MB OPI | no | 43 / 44 | 1 / 2 | 18 / 17 | (display) | 4 |
| Heltec V3 | 8 MB / - | no | 47 / 48 | 6 / 7 | 17 / 18 | 35 | 1 (+37) |

## Sources

- SparkFun BlueSMiRF v2 repo (hardware, firmware, docs): https://github.com/sparkfun/SparkFun_BlueSMiRF-v2
  - `docs/hardware-overview.md`
  - `Firmware/BlueSMiRF-v2/Begin.ino`
  - `Hardware/PTH/SparkFun_BlueSMiRF-v2.kicad_sch`
- ESP32-PICO-MINI-02 datasheet: https://www.espressif.com/sites/default/files/documentation/esp32-pico-mini-02_datasheet_en.pdf
- ESP32 datasheet v5.3: https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf
- ESP32-S3 datasheet v2.2: https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf
- ESP32-DevKitC user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html
- ESP32-S3-DevKitC-1 v1.1 user guide: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html
- ESP-IDF GPIO docs:
  - https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/gpio.html
  - https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/gpio.html
- ESP-IDF ADC oneshot: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/adc/adc_oneshot.html
- ESP32-S3 hardware design guidelines: https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/esp-hardware-design-guidelines-en-master-esp32s3.pdf
- arduino-esp32 3.0.7 (`boards.txt`; `variants/{esp32,esp32s3,heltec_wifi_lora_32_V3,lilygo_t_display_s3,doitESP32devkitV1}/pins_arduino.h`; `cores/esp32/HardwareSerial.h`): https://github.com/espressif/arduino-esp32/tree/3.0.7
- CYD repo (`PINS.md`, `DisplayConfig/CYD2USB/User_Setup.h`, `OriginalDocumentation/5-Schematic/ESP32-2432S028-MCU.jpg`): https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display
- YD-ESP32-S3: https://github.com/vcc-gnd/YD-ESP32-S3
- LilyGO T-Display-S3: https://github.com/Xinyuan-LilyGO/T-Display-S3 (`README.md`, `examples/factory/pin_config.h`)
- Heltec V3.2 datasheet: https://resource.heltec.cn/download/WiFi_LoRa_32_V3/datasheet/HTIT-WB32LA_V3.2.pdf
- Heltec pin guidance: https://wiki.heltec.org/docs/devices/open-source-hardware/esp32-series/lora-32/wifi-lora-32-v3/Pin-diagram-guidance
- Community sources [C]:
  - S3 Super Mini: https://deepbluembedded.com/esp32-s3-super-mini-pinout-datasheet-schematic/ , https://projedefteri.com/en/blog/esp32-s3-supermini-pinout-guide/
  - Heltec ADC_Ctrl: https://github.com/farbodahm/lora-from-zero/blob/main/reference/pinout-heltec-v3.md , https://chiptron.eu/pinouts/heltec-wifi-lora-32-v3-pinout/
  - YD jumpers: https://github.com/wavtrontec/YD-ESP32-23-devkitc-1
