# Architecture of the DIY RTK surveyor builder

Written 2026-12-22 after a review of every branch and commit in `rcdemuth/SparkFun_RTK_Everywhere_Firmware`. It covers how hardware is defined, how it is chosen in the two web GUIs, how firmware is compiled and how it is loaded onto a board. It also lists everything that already existed and everything this round added.

Related documents:

- [UPSTREAMS.md](UPSTREAMS.md): which code comes from which upstream, with tags and commits.
- [FIXES.md](FIXES.md): every error found and fixed.
- [BUILDING.md](BUILDING.md): Codespaces and local builds.
- [FIRMWARE_UPDATES.md](FIRMWARE_UPDATES.md): releases, OTA and version numbers.
- [TILT.md](TILT.md): tilt compensation.
- [hardware/SUMMARY.md](hardware/SUMMARY.md): hardware research.

## 1. What the repository contains

The repository has two programs.

| Part | Path | What it is |
|---|---|---|
| **Firmware** | `Firmware/RTK_Everywhere/` | SparkFun RTK Everywhere v3.5 (ESP32, Arduino core 3.0.7) plus the DIY builder additions. One code base runs on SparkFun RTK products and on DIY boards. |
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
| Board table | `tools/boards.json` | One record per board: id, chip, flash/PSRAM, Bluetooth Classic, pin defaults, how the pins were verified (V = maker document, C = community, U = unverified), notes. **The single source of truth.** |
| Generator | `tools/gen_board_profiles.py` | Writes `Firmware/RTK_Everywhere/Board_Profiles.h` and `src/data/boardPins.generated.ts` from the table. `tools/build.sh` runs it every build. |
| Compile-time selection | `Board_Profiles.h` | One macro (for example `-DBOARD_ESP32_DEVKITC`, or `BOARD_ID_<ID>` from a Studio `user_config.h`) selects a board. That defines `DIY_BOARD`, `DIY_BOARD_ID`/`NAME` and `DIY_PIN_*`. A `user_config.h` may override any `DIY_PIN_*`, `DIY_GNSS_TYPE_DEFAULT` or `DIY_IMU_TYPE_DEFAULT`. With no board macro the build is a stock SparkFun build. |
| Run-time settings | `settings.h` (`diy*` settings) | Every pin, the receiver type, its baud and UART number, the IMU type, IMU mounting, heading source, display, fuel gauge and battery divider are settings with the compile-time values as defaults. They are stored in LittleFS like every other setting. |
| Boot | `Begin.ino` `identifyBoard()` sets `RTK_DIY` when `DIY_BOARD` is defined. `beginBoard()` calls `diyBeginBoard()`. `setup()` calls `diyApplySettings()` (DIY.ino) right after the settings file is loaded, which assigns the `pin_*` globals, `present.*` flags and pin modes, checks pins for conflicts, flash pins and input-only pins, and forces BLE on chips without Bluetooth Classic. |
| GNSS | `GNSS.ino` `gnssDetectReceiverType()` now also runs for `RTK_DIY`. `diyGnssPrepareDetect()` forces a receiver chosen in settings; otherwise the Facet FP detection order runs (LG290P over UART, ZED-F9P and ZED-X20P over I2C, then the new UM98x test). Receivers without a SparkFun driver use `GNSS_Generic` (section 6). |
| Settings visibility | `menuCommands.ino` `settingAvailableOnPlatform()` asks `diySettingAvailable()`. A DIY unit borrows the column of the SparkFun platform with the same receiver (UM980 → Torch, LG290P/ZED/mosaic → Facet FP rules). `diy*` settings exist only on `RTK_DIY`. |

The supported and CI-built boards (pins in [hardware/PINOUTS.md](hardware/PINOUTS.md)):

| Target | Board | Chip / flash | Bluetooth | GNSS TX/RX | IMU TX/RX | I2C | Notes |
|---|---|---|---|---|---|---|---|
| `sparkfun-bluesmirf-v2` | SparkFun BlueSMiRF v2 | ESP32-PICO-MINI-02, 8 MB, 2 MB PSRAM | SPP + BLE | 22 / 19 (RTS / CTS pads) | none | none | Console stays on the header TX/RX. OTA capable. |
| `esp32-devkitc` | Espressif ESP32-DevKitC and 30/38-pin clones | ESP32, 4 MB | SPP + BLE | 17 / 16 | 27 / 26 | 21 / 22 | PPS 34, reset 25, button 32, LED 13, battery ADC 35, charger STAT 39 |
| `esp32-wrover-devkit-16mb` | ESP32-WROVER-E boards | ESP32, 16 MB, 8 MB PSRAM | SPP + BLE | 27 / 26 | 33 / 32 | 21 / 22 | All features, OTA |
| `cyd-esp32-2432s028` | Cheap Yellow Display ESP32-2432S028R | ESP32, 4 MB | SPP + BLE | 27 / 22 (CN1) | none by default | none by default | PPS IO35, LED IO4 active low. TFT not driven yet. |
| `esp32-s3-devkitc-1` | ESP32-S3-DevKitC-1 N16R8/N8R8, YD-ESP32-S3 clones | ESP32-S3, 16 MB, 8 MB OPI PSRAM | **BLE only** | 17 / 18 | 4 / 5 | 8 / 9 | All features, OTA |
| `sparkfun-rtk` | Stock SparkFun hardware | ESP32, 16 MB | SPP + BLE | per product | | | Same firmware as upstream v3.5, OTA from this fork |

Any other board in `tools/boards.json` (S3 Super Mini, T-Display-S3, Heltec V3, ESP32 Lite, LoRa32, Lolin S3 Pro, ES3C28P, T-Beam Supreme, XIAO S3, M5Stack CoreS3, Feather S3, T-Display) can be built with `tools/build.sh <board id>` and from the Studio cloud compiler; `tools/target_for_board.py` derives the FQBN, partition table and feature set from its chip and flash size. Single-core RISC-V parts (ESP32-C3/C6), the RP2040/RP2350 and the nRF52840 boards that the Studio lists cannot run this firmware (it pins tasks to two cores); `tools/boards.json` records why.

## 4. How hardware is selected in the web GUIs

There are two GUIs.

1. **RTK Firmware Studio** (the React app, `src/`). This is the design tool. You pick a board (`src/data/boards.ts`), GNSS (`src/data/gnssModules.ts`), tilt/IMU, role and comms (`RoleAndComms.tsx`), add-on screens, SD and LoRa (`AddonAccessoriesEditor.tsx`), switches and LEDs (`SwitchesLedsEditor.tsx`) and edits pins (`PinMatrixEditor.tsx`). `src/utils/pinAllocator.ts` resolves conflicts. `CodeOutputModal.tsx` shows a design header, `board_config.json` and a `platformio.ini`. `CloudCompilerModal.tsx` now sends the compact firmware `user_config.h` (`generateFirmwareUserConfig()`), which only contains what the firmware reads (`BOARD_ID_*`, `DIY_PIN_*`, `DIY_GNSS_TYPE_DEFAULT`, `DIY_IMU_TYPE_DEFAULT`), dispatches `compile_firmware.yml` and flashes the result with esptool-js over Web Serial.
2. **On-device Web Config** (`Firmware/RTK_Everywhere/AP-Config/`, served by the ESP32 in AP or station mode). This is where a running unit is configured. A DIY unit shows a new **DIY Hardware** card (board name, Bluetooth type, pin check, tilt status, every `diy*` setting) and the usual Instrument Configuration card (Enable Tilt Compensation, pole length, antenna phase centre). The same settings are in the serial menu (System → `w`) and the CLI (`$SPSET,diyPinGnssTx,17`). Pin and type changes apply after a reboot.

`index.html` and `src/main.js` are compressed into `form.h` by `Firmware/Tools/*_zipper.py` (run by `tools/build.sh`, as upstream's Dockerfile does). `settingsDefaults.js` and `webConfigOptimizedSettings.h` are regenerated from `settings.h` by `generate_settings_defaults_js.py`; a DIY unit reports the Web Config model of the SparkFun platform with the same receiver, or `DIYN` for a generic NMEA receiver.

## 5. How firmware is compiled

`tools/build.sh <target|board id|all>` is the only build path. CI, the release workflow, the Studio cloud compiler and Codespaces all call it.

1. `tools/setup-toolchain.sh` (once): arduino-cli, `esp32:esp32@3.0.7`, the library versions pinned in upstream's `Firmware/Dockerfile`, SparkFun's `ESP32_BleSerial` fork and its patch, SparkFun's patched `libbt.a`/mbedTLS for the ESP32, and the partition tables.
2. Regenerate `Board_Profiles.h`, `settingsDefaults.js`, `webConfigOptimizedSettings.h` and `form.h`.
3. Look up the target in `tools/targets.txt` (or derive it with `tools/target_for_board.py`): FQBN, partition table, app size limit and defines.
4. `arduino-cli compile` with `-DFIRMWARE_VERSION_MAJOR/MINOR` from `tools/VERSION`.
5. Write `build/<target>/`: the app `.bin`, `*_merged_flash_at_0x0.bin`, bootloader, partitions, `.elf`, `FLASHING.txt` and `compile.log`.

| Flash | Partition table | App slot | OTA | Features dropped |
|---|---|---|---|---|
| 16 MB | `Firmware/RTKEverywhere.csv` (upstream) | 6 MB × 2 | yes | none |
| 8 MB | `Firmware/RTKEverywhere_8MB.csv` (upstream) | 3.87 MB × 2 | yes | Ethernet, cellular, mosaic-X5, SparkFun LoRa, BQ40Z50, MP2762A (not usable on a BlueSMiRF) |
| 4 MB | `Firmware/partitions/RTKEverywhere_4MB.csv` (new) | 3.69 MB × 1 | no (USB only) | same list |

ESP32-S3 builds link `BtClassicStubs.cpp` (the S3 has no Bluetooth Classic) and switch to BLE at run time.

## 6. GNSS receivers in the firmware

| Receiver | Driver | Detection | Notes |
|---|---|---|---|
| Quectel LG290P (Waveshare, SparkFun, AliExpress), LG580P, LG680P | `GNSS_LG290P` (upstream) | auto (UART, 460800) | ESP32 port = `diyGnssUart` (Waveshare header: UART2 or UART3) |
| Unicore UM980, UM981/UM981S, UM982, UM960 | `GNSS_UM980` (upstream) | auto (new UM98x entry, 115200) | Message port = `COM<diyGnssUart>` instead of the Torch's hard-coded COM3. UM981S tilt and UM982 heading through DiyTilt. |
| u-blox ZED-F9P, ZED-X20P | `GNSS_ZED` (upstream) | auto (I2C) | Needs I2C for configuration plus the UART for data |
| Septentrio mosaic-X5 | `GNSS_MOSAIC` (upstream) | auto | 16 MB builds only |
| Bynav M10/M20/M21 (WitMotion WTRTK-M10/M20), ComNav K8xx/K9xx, Allystar TAU1312, SkyTraq PX1122R/PX1172RH, Quectel LC29H, any NMEA receiver | `GNSS_Generic` (new) | chosen in settings | Sends the documented setup commands, parses GGA/RMC/GST, writes RTCM to the receiver. Rover only. |

## 7. How firmware is loaded

- **USB, first time**: flash `*_merged_flash_at_0x0.bin` at 0x0 with `esptool.py` or https://espressif.github.io/esptool-js/, or with the Studio's flasher (esptool-js).
- **Over the air (8 MB and 16 MB boards)**: System → Firmware, or Web Config. The firmware reads `variants/<board>.csv` from this repository's `firmware-binaries` branch, which `release.yml` fills from each GitHub release. See FIRMWARE_UPDATES.md.
- **Web Config upload**: upload the app `.bin` (8 MB+ boards).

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

## 9. Known limits

- The CYD's TFT and touch screen, the T-Display-S3 parallel LCD and other TFTs are not driven yet (I2C OLEDs are). The board still works as a Bluetooth/Wi-Fi rover.
- `GNSS_Generic` is rover-only. Base mode needs a full driver (LG290P, UM98x, ZED).
- The DIY boot path was smoke-tested in Espressif QEMU up to Bluetooth start (QEMU has no radio), not on a physical board.
- The low-cost IMU tilt filter is tested in simulation (`tools/tilt_host_test`, 54 cases, worst attitude-induced tip error 17 mm at up to 25° tilt) but **not yet on hardware**. Validate on a known mark before survey use (TILT.md).
- The UM981S SLANTAPA height datum is not stated by Unicore; the firmware decides it from the GGA geoid separation.
- Commands marked UNVERIFIED in [hardware/GNSS_PROTOCOLS.md](hardware/GNSS_PROTOCOLS.md) (ComNav port form, Bynav default baud, Allystar sub-IDs) need a bench test.
