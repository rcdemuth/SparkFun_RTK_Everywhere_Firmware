# Architecture of the DIY RTK surveyor builder

Written 2026-12-22 after a review of every branch and commit in `rcdemuth/SparkFun_RTK_Everywhere_Firmware`, and updated the same day for the second round (every board and accessory from the original AI Studio design, RTK Lite, version 3.5u). It covers how hardware is defined, how it is chosen in the two web GUIs, how firmware is compiled and how it is loaded onto a board. It also lists everything that already existed and everything this round added.

Related documents:

- [UPSTREAMS.md](UPSTREAMS.md): which code comes from which upstream, with tags and commits.
- [FIXES.md](FIXES.md): every error found and fixed.
- [BUILDING.md](BUILDING.md): Codespaces and local builds.
- [FIRMWARE_UPDATES.md](FIRMWARE_UPDATES.md): releases, OTA and version numbers.
- [TILT.md](TILT.md): tilt compensation.
- [hardware/SUMMARY.md](hardware/SUMMARY.md): hardware research.
- [HARDWARE_INVENTORY.md](HARDWARE_INVENTORY.md): every board, receiver, IMU and accessory of the original AI Studio design and how the firmware supports it.
- [MEMORY.md](MEMORY.md): flash and RAM per board, and what each tier leaves out.
- [RTK_LITE.md](RTK_LITE.md): the lighter firmware for ESP32-C3/C6, RP2040/RP2350 and nRF52840 boards.

## 1. What the repository contains

The repository has three programs and one shared library.

| Part | Path | What it is |
|---|---|---|
| **Firmware (full tier)** | `Firmware/RTK_Everywhere/` | SparkFun RTK Everywhere v3.5 (ESP32 / ESP32-S3, Arduino core 3.0.7) plus the DIY builder additions. One code base runs on SparkFun RTK products and on 21 DIY boards. |
| **RTK Lite (lite tier)** | `Firmware/RTK_Lite/` | A smaller RTK controller in the style of SparkFun's BlueSMiRF-v2 and RTK_Firmware projects for boards RTK Everywhere cannot run on: ESP32-C3/C6 (single core), RP2040/RP2350 and nRF52840. GNSS setup, NTRIP client, Bluetooth/BLE bridge, tilt, LoRa, display, buttons and LEDs, configured with AT commands. [RTK_LITE.md](RTK_LITE.md). |
| **Shared library** | `Firmware/libraries/DiyRtkCore/` | Portable C++ used by both firmware tiers and by the host tests: tilt EKF, IMU drivers (UART frames and I2C registers), NMEA tap and tip splice, GNSS setup scripts for every receiver family, stream demultiplexer, LoRa / NTRIP / EBYTE / REYAX framing, and the hardware enums (`DiyTypes.h`). |
| **RTK Firmware Studio** | `src/`, `index.html`, `package.json`, `vite.config.ts` | React + Vite web app made in Google AI Studio. You pick a board, GNSS, IMU, add-ons, buttons and LEDs. It resolves pin conflicts, generates configuration files and triggers a cloud build. GitHub Pages deploys it from `main` (`.github/workflows/deploy.yml`). |

Supporting parts:

- `tools/`: toolchain setup, build, board table, target resolver, release packaging, host tests.
- `.github/workflows/`: CI, release and the Studio cloud compiler.
- `.devcontainer/`: GitHub Codespaces.
- `docs/`: the upstream product manual (mkdocs) and the DIY documents.

## 2. History (all branches, reviewed 2026-12-22)

| Branch | State | Notes |
|---|---|---|
| `main` | Upstream main as of 2026-10-14 (`0accaad9`) plus 8 commits by Robert (2026-10-19 to 2026-12-22) | The 8 commits added the Studio and four firmware files (`Board_Profiles.h`, `GNSS_Tilt_Integrated.h/.ino`, `BLE_UART_Bridge.h`, `board_config.json`). The Google AI Studio import also **deleted** about 576,000 lines of upstream files it could not carry: all of `docs/`, `mkdocs.yml`, the large test-sketch data arrays, upstream tool scripts and `Firmware/RTK_Everywhere/Patch/libbt.a` (needed by the Bluetooth build). See FIXES.md F1. |
| `diy_gnss` | 1 commit on upstream 2025-08-29 (`4155a457`, 2025-09-02) | Comments out `COMPILE_CELLULAR`, `COMPILE_MOSAICX5`, `COMPILE_IM19_IMU`, `COMPILE_POINTPERFECT_LIBRARY` and `COMPILE_BQ40Z50` to shrink the build. The idea is kept: 4 MB targets now drop features with `-DDISABLE_*` flags (section 5). IM19 stays enabled because the tilt code needs it. |
| `AP_STA_ChannelSwitch`, `MFi_RemoveAccMode`, `leeUpdates` | Old upstream feature branches (2025) | Upstream work, superseded by later upstream releases. Not merged. |
| `AddFlexTilt`, `AddTorchX2`, `networkUserAdd_debug`, `pcUpdates`, `release_candidate` | 0 commits ahead of upstream `main` | Already contained in upstream. |
| `gh-pages` | mkdocs output | Written by the upstream `build_documentation.yml`. The live Pages site is the Studio (Pages source = GitHub Actions). |

## 3. How hardware is defined

### 3.1 SparkFun products (upstream, unchanged)

`identifyBoard()` (Begin.ino) reads ID resistors on GPIO35, or probes I2C for the Torch, and sets `productVariant` (EVK, Facet mosaic, Torch, Postcard, Facet FP, Torch X2). `beginBoard()` then hard-codes the pins and `present.*` flags for that product. The Facet FP also auto-detects its GNSS module (LG290P, ZED-F9P, ZED-X20P, mosaic-X5) with `gnssDetectReceiverType()` and stores the result in `settings.detectedGnssReceiver`.

### 3.2 DIY boards (new product variant `RTK_DIY`)

| Layer | File | Role |
|---|---|---|
| Board table | `tools/boards.json` | One record per board: id, tier (`full` or `lite`), build target, FQBN, partition table, chip, flash/PSRAM, Bluetooth Classic, pin defaults (`pins`), board-default hardware such as the display, touch, LoRa radio, power controller, buttons and LEDs (`hw`), how the pins were verified (V = maker document, C = community, U = unverified) and notes. **The single source of truth for boards.** |
| Settings specification | `tools/diy_settings.py` | Every `diy*` setting (136): name, type, label, group, option list, help text and whether its default comes from the board. **The single source of truth for settings.** |
| Generators | `tools/gen_board_profiles.py` (runs `diy_settings.py`) | Write `Board_Profiles.h`, `DiySettingsFields.h` (the `diy*` members of `struct Settings`), `DiySettingsTable.h` (their `rtkSettingsEntries[]` rows), `DiySettingsMenu.h` (serial menu groups and labels), the Web Config DIY Hardware card in `AP-Config/index.html`, `tools/targets.txt` and `src/data/boardPins.generated.ts`. `tools/build.sh` runs them every build; CI fails if the committed files are stale. |
| Compile-time selection | `Board_Profiles.h` | One macro (for example `-DBOARD_ESP32_DEVKITC`, or `BOARD_ID_<ID>` from a Studio `user_config.h`) selects a board. That defines `DIY_BOARD`, `DIY_BOARD_ID`/`NAME`, `DIY_PIN_*` and `DIY_HW_*`. A `user_config.h` may override any `DIY_PIN_*`, `DIY_HW_*`, `DIY_GNSS_TYPE_DEFAULT` or `DIY_IMU_TYPE_DEFAULT`. With no board macro the build is a stock SparkFun build. |
| Run-time settings | `DiySettingsFields.h`, included in `settings.h` | Every pin and every hardware choice (receiver, IMU, display, touch, buttons and their functions, encoder, keypad, LEDs and their functions, LED strip, LoRa radio and its parameters, power controller, battery divider, IMU mounting and calibration) is a setting with the board value as default, stored in LittleFS like every other setting. |
| Boot | `Begin.ino` `identifyBoard()` sets `RTK_DIY` when `DIY_BOARD` is defined. `beginBoard()` calls `diyBeginBoard()`. `setup()` calls `diyApplySettings()` (DIY.ino) right after the settings file is loaded. It first powers the board (`diyPowerBegin()`, DiyPower.ino: Heltec Vext, enable pins, AXP2101 / AXP192 / AW9523B), then assigns the `pin_*` globals, `present.*` flags and pin modes, sets up the display bus, checks every pin (conflicts, flash pins, input-only pins, shared SPI lines, UART budget) and forces BLE on chips without Bluetooth Classic. After `beginSD()`, `diyUiBegin()` (DiyUi.ino) starts the screen, touch, buttons, encoder, keypad, LEDs and strip, and `diyLoraBegin()` (DiyLora.ino) the LoRa link. `loop()` calls `diyUiUpdate()` and `diyLoraUpdate()`. |
| GNSS | `GNSS.ino` `gnssDetectReceiverType()` now also runs for `RTK_DIY`. `diyGnssPrepareDetect()` forces a receiver chosen in settings; otherwise the Facet FP detection order runs (LG290P over UART, ZED-F9P and ZED-X20P over I2C, then the new UM98x test). Receivers without a SparkFun driver use `GNSS_Generic` (section 6). |
| Settings visibility | `menuCommands.ino` `settingAvailableOnPlatform()` asks `diySettingAvailable()`. A DIY unit borrows the column of the SparkFun platform with the same receiver (UM980 → Torch, LG290P/ZED/mosaic → Facet FP rules). `diy*` settings exist only on `RTK_DIY`. |

All boards are built in CI. Pins, sources and caveats per board: `tools/boards.json` (notes), [hardware/PINOUTS.md](hardware/PINOUTS.md) and [HARDWARE_INVENTORY.md](HARDWARE_INVENTORY.md).

**Full tier: RTK Everywhere** (`tools/build.sh <target>`)

| Target | Board | Flash / PSRAM | Bluetooth | On-board hardware the firmware drives |
|---|---|---|---|---|
| `sparkfun-rtk` | Stock SparkFun hardware (EVK, Facet mosaic, Torch, Postcard, Facet FP, Torch X2) | 16 MB / 8 MB | SPP + BLE | Upstream behaviour, OTA from this fork |
| `sparkfun-bluesmirf-v2` | SparkFun BlueSMiRF v2 | 8 MB / 2 MB | SPP + BLE | Status LED |
| `esp32-devkitc` | ESP32 DevKitC / WROOM-32 DevKits | 4 MB / - | SPP + BLE | Anything wired: every display, IMU, LoRa module and LED is a setting |
| `esp32-wrover-devkit-16mb` | ESP32-WROVER-E boards | 16 MB / 8 MB | SPP + BLE | As DevKitC |
| `cyd-esp32-2432s028` | CYD 2.8 in ESP32-2432S028R | 4 MB / - | SPP + BLE | ILI9341 TFT, XPT2046 touch (bit-banged), RGB LED, speaker (beeper), microSD |
| `cyd-esp32-3248s035` | CYD 3.5 in ESP32-3248S035R / C | 4 MB / - | SPP + BLE | ST7796 TFT, XPT2046 (R) or GT911 (C) touch, RGB LED, speaker, microSD |
| `esp32-s3-devkitc-1` | ESP32-S3-DevKitC-1 N16R8 and clones | 16 MB / 8 MB | BLE | WS2812 RGB LED |
| `ai-s3-n16r8` | AI-S3 / YD-ESP32-S3 dual USB-C | 16 MB / 8 MB | BLE | WS2812 RGB LED, second button |
| `esp32-s3-supermini` | ESP32-S3 SuperMini | 4 MB / 2 MB | BLE | - |
| `lilygo-t-display-s3` | LilyGO T-Display-S3 | 16 MB / 8 MB | BLE | 8-bit parallel ST7789, CST816 touch (touch version), two buttons, power-on pin, battery ADC |
| `heltec-wifi-lora-32-v3` | Heltec WiFi LoRa 32 V3 | 8 MB / - | BLE | SSD1306 OLED (upstream screens, second I2C bus), SX1262, Vext, LED, battery ADC |
| `heltec-wireless-paper` | Heltec Wireless Paper | 8 MB / - | BLE | 2.13 in e-paper (V1.0 GxEPD2, V1.1+ heltec-eink-modules), SX1262, Vext, LED, battery ADC |
| `esp32-lite` | ESP32 Lite / LOLIN32 Lite | 4 MB / - | SPP + BLE | LED |
| `lilygo-lora32-v21` | LilyGO TTGO LoRa32 V2.1 | 4 MB / - | SPP + BLE | SSD1306 OLED (upstream screens), SX1276, microSD, battery ADC |
| `lolin-s3-pro` | Wemos LOLIN S3 Pro | 16 MB / 8 MB | BLE | WS2812, microSD, battery ADC, LOLIN TFT port pins pre-filled |
| `es3c28p-cyd-s3` | ES3C28P 2.8 in CYD-S3 | 16 MB / 8 MB | BLE | ILI9341V IPS TFT, FT6336G touch, WS2812, microSD (SPI mode on the SDMMC wiring), battery ADC |
| `tenstar-t-display` | TENSTAR / TTGO T-Display | 4 MB / - | SPP + BLE | ST7789 135x240, two buttons, battery ADC with enable |
| `lilygo-t-beam-supreme` | LilyGO T-Beam Supreme | 8 MB / 8 MB | BLE | SH1106 OLED, SX1262, AXP2101 rails, microSD |
| `seeed-xiao-esp32-s3` | Seeed XIAO ESP32S3 | 8 MB / 8 MB | BLE | LED |
| `m5stack-cores3` | M5Stack CoreS3 | 16 MB / 8 MB | BLE | ILI9342C TFT, FT6336U touch, AXP2101 + AW9523B, PMIC battery |
| `m5stack-core2` | M5Stack Core2 | 16 MB / 8 MB | SPP + BLE | ILI9342C TFT, FT6336U touch, AXP192 / AXP2101, microSD, PMIC battery |
| `adafruit-feather-esp32-s3` | Adafruit Feather ESP32-S3 | 4 MB / 2 MB | BLE | NeoPixel and STEMMA QT power pins, MAX17048 |

**Lite tier: RTK Lite** (`tools/build_lite.sh <target>`): `yd-esp32-c3`, `esp32-c3-supermini`, `esp32-c3-oled-12864`, `esp32-c6-devkit`, `seeed-xiao-esp32-c6`, `waveshare-c6-lcd-147`, `raspberry-pi-pico`, `raspberry-pi-pico-w`, `raspberry-pi-pico-2-w`, `lilygo-t-echo`, plus `esp32-devkitc` as a lighter alternative. Pins: `Firmware/RTK_Lite/LiteBoards.h`. Why these boards cannot run RTK Everywhere: [MEMORY.md](MEMORY.md).

### 3.3 Board hardware in the full firmware

| Function | File | What it does |
|---|---|---|
| Power | `DiyPower.ino` | Heltec Vext (low = on), enable pins (high = on), M5Stack CoreS3 (AXP2101 + AW9523B), Core2 (AXP192 or AXP2101, detected), T-Beam Supreme (AXP2101 rails). Second I2C bus. Battery from the PMIC. Power-off. |
| Screens | `DiyUi.ino`, `DiyDisplay.cpp`, `DiyEinkHeltec.cpp` | Status screen (fix, satellites, accuracy, mode and corrections, Bluetooth / Wi-Fi / LoRa, battery, tilt, position) and a menu (rover/base, restart survey, Bluetooth mode, pairing, tilt alignment, mark point, Web Config, firmware update, screen off, power off). Drawn in its own task. SparkFun OLEDs and SSD1306 / SSD1315 128x64 panels keep the upstream SparkFun screens and button menu (`Display.ino`). |
| Touch | `DiyUi.ino` | XPT2046 (SPI, or bit-banged when no SPI host is free), FT6336 / FT5x06, CST816, GT911. Tap opens the menu; tap a row to choose. |
| Inputs | `DiyUi.ino` | Four buttons with functions (`DIY_BUTTON_FUNC_e`), active-low or active-high, pull-up or pull-down; EC11 encoder (interrupts); 4x4 keypad on GPIO or a PCF8574. Plus the upstream mode button. |
| LEDs | `DiyUi.ino` | Four LEDs with functions (`DIY_LED_FUNC_e`), WS2812B / SK6812 (cycle-counted driver) and APA102 strips, beeper. |
| SPI buses | `DiyUi.ino` `diySpiFor()` | The microSD, display, touch and LoRa radio share an SPI host when their pins match; otherwise the second host is used. |
| LoRa | `DiyLora.ino`, `DiyRadio.cpp` | Base sends its receiver's RTCM, rover feeds what it hears to the receiver through the upstream corrections priority (`CORR_RADIO_LORA`). SX1262 / SX1276 (RadioLib), EBYTE E22 / E32, REYAX RYLR998 / 896. Same packets as RTK Lite. |
| Tilt | `DiyTilt.ino` | See [TILT.md](TILT.md). I2C IMUs through `DiyRtkCore/ImuI2c.h`; 6-position accelerometer calibration. |

## 4. How hardware is selected in the web GUIs

There are two GUIs.

1. **RTK Firmware Studio** (the React app, `src/`). This is the design tool. You pick a board (`src/data/boards.ts`), GNSS (`src/data/gnssModules.ts`), tilt/IMU, role and comms (`RoleAndComms.tsx`), add-on screens, SD and LoRa (`AddonAccessoriesEditor.tsx`), switches and LEDs (`SwitchesLedsEditor.tsx`) and edits pins (`PinMatrixEditor.tsx`). `src/utils/pinAllocator.ts` resolves conflicts. `CodeOutputModal.tsx` shows a design header, `board_config.json` and a `platformio.ini`. `CloudCompilerModal.tsx` sends the compact firmware `user_config.h` (`generateFirmwareUserConfig()`), which only contains what the firmware reads (`BOARD_ID_*`, `DIY_PIN_*`, `DIY_HW_*`, `DIY_GNSS_TYPE_DEFAULT`, `DIY_IMU_TYPE_DEFAULT`), dispatches `compile_firmware.yml` with the board's build target and flashes the result with esptool-js over Web Serial (ESP32 targets) or shows UF2 instructions (Pico, T-Echo). Every board in `tools/boards.json` gets a card with an "RTK Everywhere (full)" or "RTK Lite" badge; `src/data/firmware.ts` holds the firmware enums and `src/utils/boardDefaults.ts` pre-fills a board's pins and hardware. RTK Lite boards also get the matching AT commands.
2. **On-device Web Config** (`Firmware/RTK_Everywhere/AP-Config/`, served by the ESP32 in AP or station mode). This is where a running unit is configured. A DIY unit shows a **DIY Hardware** card (board name, Bluetooth type, pin check, tilt status, then every `diy*` setting in seven groups: GNSS receiver, IMU and tilt, display and touch, buttons and LEDs, LoRa, power and battery, buses and microSD; generated from `tools/diy_settings.py`) and the usual Instrument Configuration card (Enable Tilt Compensation, pole length, antenna phase centre). The same settings are in the serial menu (System → `w`, also generated, with the 6-position accelerometer calibration) and the CLI (`$SPSET,diyPinGnssTx,17`). Pin and type changes apply after a reboot. A board's own screen and buttons give a short menu for field use (section 3.3).

`index.html` and `src/main.js` are compressed into `form.h` by `Firmware/Tools/*_zipper.py` (run by `tools/build.sh`, as upstream's Dockerfile does). `settingsDefaults.js` and `webConfigOptimizedSettings.h` are regenerated from `settings.h` by `generate_settings_defaults_js.py`; a DIY unit reports the Web Config model of the SparkFun platform with the same receiver, or `DIYN` for a generic NMEA receiver.

## 5. How firmware is compiled

`tools/build.sh <target|all>` builds RTK Everywhere and `tools/build_lite.sh <target|all>` builds RTK Lite. CI, the release workflow, the Studio cloud compiler and Codespaces all call them; `tools/target_for_board.py` maps a Studio board id to the tier and target.

1. `tools/setup-toolchain.sh` (once): arduino-cli, `esp32:esp32@3.0.7`, the library versions pinned in upstream's `Firmware/Dockerfile`, SparkFun's `ESP32_BleSerial` fork and its patch, SparkFun's patched `libbt.a`/mbedTLS for the ESP32, and the partition tables.
2. Regenerate `Board_Profiles.h`, the `DiySettings*.h` files, the Web Config card, `targets.txt`, `settingsDefaults.js`, `webConfigOptimizedSettings.h` and `form.h`.
3. Look up the target in `tools/targets.txt` (generated from `tools/boards.json`): FQBN, partition table, app size limit and defines.
4. `arduino-cli compile` with `-DFIRMWARE_VERSION_MAJOR/MINOR/PATCH/UNIVERSAL` from `tools/VERSION` (3.5u, see FIRMWARE_UPDATES.md) and `--library Firmware/libraries/DiyRtkCore`.
5. Write `build/<target>/`: the app `.bin`, `*_merged_flash_at_0x0.bin`, bootloader, partitions, `.elf`, `FLASHING.txt` and `compile.log`.

| Flash | Partition table | App slot | OTA | Features dropped |
|---|---|---|---|---|
| 16 MB | `Firmware/RTKEverywhere.csv` (upstream) | 6 MB × 2 | yes | none |
| 8 MB | `Firmware/RTKEverywhere_8MB.csv` (upstream) | 3.87 MB × 2 | yes | Boards without PSRAM (BlueSMiRF, Heltec V3, Wireless Paper): Ethernet, cellular, mosaic-X5, SparkFun STM32WL LoRa, BQ40Z50, MP2762A. 8 MB boards with PSRAM keep everything. |
| 4 MB | `Firmware/partitions/RTKEverywhere_4MB.csv` (new) | 3.69 MB × 1 | no (USB only) | same list |

Flash and RAM per board and the limits behind these choices: [MEMORY.md](MEMORY.md).

ESP32-S3 builds link `BtClassicStubs.cpp` (the S3 has no Bluetooth Classic) and switch to BLE at run time.

## 6. GNSS receivers in the firmware

| Receiver | Driver | Detection | Notes |
|---|---|---|---|
| Quectel LG290P (Waveshare, SparkFun, AliExpress), LG580P, LG680P | `GNSS_LG290P` (upstream) | auto (UART, 460800) | ESP32 port = `diyGnssUart` (Waveshare header: UART2 or UART3) |
| Unicore UM980, UM981/UM981S, UM982, UM960 | `GNSS_UM980` (upstream) | auto (new UM98x entry, 115200) | Message port = `COM<diyGnssUart>` instead of the Torch's hard-coded COM3. UM981S tilt and UM982 heading through DiyTilt. |
| u-blox ZED-F9P, ZED-X20P | `GNSS_ZED` (upstream) | auto (I2C) | Needs I2C for configuration plus the UART for data |
| Septentrio mosaic-X5 | `GNSS_MOSAIC` (upstream) | auto | 16 MB builds only |
| Bynav M10/M20/M21 (WitMotion WTRTK-M10/M20), ComNav K8xx/K9xx, Allystar TAU1312, SkyTraq PX1122R/PX1172RH, NavSpark NS-HP-GL / NS-HP-5, Quectel LC29H, Quectel LG69T, ST Teseo-LIV4F (DGNSS), ICOE CM260R, any NMEA receiver | `GNSS_Generic` with `DiyRtkCore/GnssProfiles.h` | chosen in settings | Sends the documented setup commands (the same scripts RTK Lite uses, host-tested), parses GGA/RMC/GST, writes RTCM to the receiver. Rover only. |

## 7. How firmware is loaded

- **USB, first time**: flash `*_merged_flash_at_0x0.bin` at 0x0 with `esptool.py` or https://espressif.github.io/esptool-js/, or with the Studio's flasher (esptool-js).
- **Over the air (8 MB and 16 MB boards)**: System → Firmware, or Web Config. The firmware reads `variants/<board>.csv` from this repository's `firmware-binaries` branch, which `release.yml` fills from each GitHub release. See FIRMWARE_UPDATES.md.
- **Web Config upload**: upload the app `.bin` (8 MB+ boards).
- **RTK Lite boards**: ESP32-C3/C6 take the merged `.bin` at 0x0; the Pico, Pico W, Pico 2 W and T-Echo take the `.uf2` on their USB drive ([RTK_LITE.md](RTK_LITE.md)).

## 8. Feature and hardware inventory

### 8.1 Already in the repository before this round

**Upstream RTK Everywhere v3.5 firmware** (all kept):

- Rover, base (survey-in, fixed), NTP server and ESP-NOW/LoRa correction links.
- NTRIP client, NTRIP server and caster, TCP client/server, UDP server, MQTT and PointPerfect (L-band and IP).
- Bluetooth SPP + BLE (and iOS MFi on SparkFun units).
- Wi-Fi station and AP Web Config, Ethernet (W5500) and cellular (LARA) on the EVK.
- microSD logging including RINEX conversion, user profiles, corrections priorities and OTA for the ESP32, GNSS, LoRa and IM19.
- Displays: 64x48 and 128x64 OLED, Facet FP 184x88 e-paper.
- Fuel gauges: MAX17048 and BQ40Z50. Chargers: MCP73833 and MP2762A.
- Tilt: FMI IM19 with NMEA splicing (Torch, Facet FP).
- Receivers: ZED-F9P, ZED-X20P, UM980, LG290P, mosaic-X5.
- Products: EVK, Facet mosaic, Torch, Postcard, Facet FP, Torch X2.

**Robert's additions before this round:**

- RTK Firmware Studio: 23 boards, 15 GNSS entries, tilt panel, add-on screens/SD/LoRa, switches and LEDs, display and CYD touch simulators, a live serial console, a hardware catalog, code output (design header, board JSON, PlatformIO), the cloud compiler and the flasher. It is deployed to GitHub Pages.
- Firmware headers made in AI Studio that nothing called: `Board_Profiles.h` (16 boards), `GNSS_Tilt_Integrated` (UM981, ComNav K827/K922 and Bynav M21/M22 tilt commands that do not exist in the vendor manuals), `BLE_UART_Bridge.h` (declaration only) and `board_config.json`.
- Workflows: `compile_firmware.yml` (invalid YAML, failed in 0 s on every push) and `deploy.yml` (works).

So before this round the IM19 was the only working tilt path, the UM981S was only a Studio list entry, and no DIY board could boot the firmware: without SparkFun ID resistors `beginBoard()` stops with "Product variant unknown".

### 8.2 Added in this round

- **`RTK_DIY` product variant** with run-time pins for every DIY function, a serial menu, Web Config card, CLI settings and pin checks.
- **Boards:** verified profiles for the BlueSMiRF v2, ESP32-DevKitC, ESP32-WROVER 16 MB, CYD and ESP32-S3-DevKitC-1 (plus the earlier AI Studio boards, with their pin conflicts fixed).
- **Receivers:**
  - UM98x auto-detection on DIY boards and a configurable receiver UART for LG290P and UM98x.
  - `GNSS_Generic` for Bynav/WitMotion WTRTK-M, ComNav/SinoGNSS, Allystar, SkyTraq, LC29H and any NMEA receiver.
- **Tilt (DiyTilt.ino):**
  - A 12-state GNSS/IMU error-state EKF with rock-to-align heading from GNSS motion, dual-antenna heading (UM982 #UNIHEADINGA, Bynav/ComNav #HEADINGA, LG580P $PQTMTAR, HDT/THS) and course-over-ground seeding.
  - Pole-tip correction is applied to GGA/GNS/RMC/GLL on the ESP32 before Bluetooth.
  - UM981S internal tilt (SLANTAPA).
  - IMU drivers: Hipnuc HI91, WitMotion, BNO08x RVC, Yesense (experimental), ISM330DHCX/LSM6DSOX, LSM6DSV16X and ICM-42688-P.
  - The IM19 can also be used on DIY boards.
- **Battery:** ADC divider battery gauge, charger STAT input and MAX17048 on any board with I2C.
- **ESP32-S3** builds (BLE only).
- **Build and delivery:**
  - One-command builds, a Codespaces devcontainer and CI for 6 targets with host tests and the Studio type check.
  - A release workflow that publishes binaries to GitHub Releases and OTA files to the `firmware-binaries` branch.
  - OTA now points at this fork.
- **Studio:**
  - BlueSMiRF and S3-DevKitC boards; corrected UM981S/ComNav/Bynav commands; six new receivers; an external-IMU selector.
  - Compact firmware `user_config.h`, a working esptool-js flasher, and a cloud compiler that works.
- **Documentation:** architecture, upstreams, fixes, building, firmware updates, tilt and hardware research.

### 8.3 Added in the second round (2026-12-22, after Robert's review)

Robert asked for every board, receiver, IMU and accessory of the original AI Studio design, the boards' own screens and controls, documentation of memory limits, lighter firmware for small MCUs, and SparkFun version numbers with a `u`.

- **Boards:** 21 RTK Everywhere boards (all ESP32 / ESP32-S3 boards of the AI Studio list, the M5Stack Core2 and the 3.5 in CYD) and 11 RTK Lite targets (ESP32-C3/C6, Pico, Pico W, Pico 2 W, T-Echo, DevKitC). Pins re-checked against maker documents where they exist; corrections are in FIXES.md.
- **RTK Lite** firmware and the **DiyRtkCore** shared library (section 1).
- **Receivers:** LG69T, Teseo-LIV4F, CM260R and NavSpark setup scripts; Allystar GST output.
- **IMUs:** ICM-20948, BNO085/086 over I2C, MPU-6050/6500/9250; 6-position accelerometer calibration.
- **Board hardware** (section 3.3): 22 display types, 5 touch types, buttons with functions and polarity, encoder, GPIO and I2C keypads, LEDs with functions, LED strips, beeper, 6 LoRa options, 6 power controllers.
- **Settings generator** (`tools/diy_settings.py`) for the settings, the Web Config card and the serial menu.
- **Version 3.5u** and per-board CI and release builds for both tiers, generated from the board table.
- **Studio:** all boards with tier badges, firmware enums, `DIY_HW_*` output, Lite AT commands and build routing.
- **Docs:** [HARDWARE_INVENTORY.md](HARDWARE_INVENTORY.md), [MEMORY.md](MEMORY.md), [RTK_LITE.md](RTK_LITE.md).

## 9. Known limits

- Nothing in this round has run on hardware: every board, screen, touch controller, PMIC sequence and radio is compiled and (for the shared code) host-tested only. Touch coordinates per rotation, panel offsets and the PMIC register sequences come from vendor and community sources and need a bench check per board.
- On the classic ESP32, "Power off" stops the unit like upstream `powerDown()` (deep sleep does not fit in IRAM, [MEMORY.md](MEMORY.md)); PMIC boards (Core2) switch off. ESP32-S3 boards deep-sleep and wake on the first button.
- The M5Stack CoreS3 microSD shares GPIO35 with the LCD DC line and is off by default. SDMMC-only card slots work only where DAT3 reaches a GPIO (SPI mode).
- `GNSS_Generic` is rover-only. Base mode needs a full driver (LG290P, UM98x, ZED).
- The DIY boot path was smoke-tested in Espressif QEMU up to Bluetooth start (QEMU has no radio), not on a physical board.
- The low-cost IMU tilt filter is tested in simulation (`tools/tilt_host_test`, 54 cases, worst attitude-induced tip error 17 mm at up to 25° tilt) but **not yet on hardware**. Validate on a known mark before survey use (TILT.md).
- The UM981S SLANTAPA height datum is not stated by Unicore; the firmware decides it from the GGA geoid separation.
- Commands marked UNVERIFIED in [hardware/GNSS_PROTOCOLS.md](hardware/GNSS_PROTOCOLS.md) (ComNav port form, Bynav default baud, Allystar sub-IDs) need a bench test.
