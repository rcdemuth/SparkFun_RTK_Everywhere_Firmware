# Fixes (review of 2026-12-22)

Every error found in the review, what it broke, and what was changed. "Before" is `main` at `04469427` (2026-12-22).

| # | Area | Problem | Effect | Fix |
|---|---|---|---|---|
| F1 | Repository | The Google AI Studio import deleted about 576,000 lines of upstream files: all of `docs/` and `mkdocs.yml`, `Firmware/RTK_Everywhere/Patch/libbt.a`, the test-sketch data arrays (`TheData.h`), tool scripts, and the execute bit on the `check*.sh` scripts. | `Build Documentation` failed on every push. The upstream Docker build could not copy `libbt.a`, so Bluetooth would not build. | Restored every v3.5 file missing from the tree, during the v3.5 merge (UPSTREAMS.md). |
| F2 | CI | `.github/workflows/compile_firmware.yml` was invalid YAML: an unindented heredoc inside a `run:` block. | GitHub could not parse it. Every push showed a failed run of 0 s, and the Studio cloud compiler could never run. | Rewritten. It calls `tools/build.sh` and takes `board_id` as a string. The old `choice` list rejected Studio ids such as `esp32-wroom-32-devkit` and listed ids the Studio does not have (`generic-esp32-devkit`, `lilygo-t-display-s3`). |
| F3 | CI | The same workflow used `PSRAM=qio` for S3 boards (not an option in core 3.0.7, which has `disabled`/`enabled`/`opi`), the 16 MB partition table for every board, and `--flash_size 4MB` when merging every image. | Even with valid YAML, S3 and 4 MB boards would not have built or booted. | `tools/targets.txt` / `tools/target_for_board.py` pick the FQBN, PSRAM mode and partition table per board. The core produces the merged image with the right flash size. |
| F4 | Firmware | Nothing included `Board_Profiles.h`. `identifyBoard()` only knows SparkFun ID resistors. | On any DIY board the firmware stopped at boot with "Product variant unknown. Unable to proceed". No DIY board could run it. | New `RTK_DIY` product variant (ARCHITECTURE.md §3.2). |
| F5 | Firmware | `I2C0` pins were mandatory: undefined pins called `reportFatalError("Illegal I2C0 pin assignment.")`. | A BlueSMiRF or CYD (no free I2C pins) would halt. | On `RTK_DIY`, I2C is optional: devices on it are marked offline. |
| F6 | Firmware | `tiltDetect()` reboots to auto-detect an IM19 on any housing with `tiltPossible`. | A DIY housing with tilt enabled would reboot to look for an IM19. | Skipped on `RTK_DIY`. The IMU is chosen in settings. |
| F7 | Firmware | The UM980 message setup was hard-coded to `"COM3"` (the Torch wiring). The LG290P comm, data and radio UARTs were hard-coded per product. | A UM980 or LG290P wired to another UART would get no NMEA or RTCM. | `um980EspPort()` and DIY branches use the `diyGnssUart` / `diyGnssRadioUart` settings. The Torch and Postcard values are unchanged. |
| F8 | Pins | `Board_Profiles.h` and `src/data/boards.ts`, checked against maker documents (hardware/PINOUTS.md). |  |  |
|  | | CYD: I2C on GPIO25/26, which are the XPT2046 touch clock and the speaker amplifier | Touch breaks | I2C off by default. Use 23/18 if you give up microSD. |
|  | | ESP32-S3 Super Mini: status LED on GPIO8, the same pin as I2C SDA | I2C corrupted | GNSS 4/5, IMU 10/11, I2C 8/9, LED none |
|  | | ES3C28P: touch on 33/36 (not usable on octal-PSRAM S3 parts) and GPIO2 used for both SCL and TFT DC | Display/I2C clash | I2C and touch removed until verified |
|  | | Generic ESP32: PPS on GPIO15 (a strapping pin) | Boot mode can change if PPS is high at reset | PPS on GPIO34 (input-only) |
|  | | ESP32 Lite: status LED on GPIO22, the same pin as I2C SCL | I2C clash | I2C moved to 19/18 |
|  | | Adafruit Feather S3: GNSS TX on GPIO13, the red LED | LED flickers on TX | GNSS 39/38 |
| F9 | Firmware (S3) | `bluetoothSelect.h` called `enableSSP`, `onConfirmRequest` and `respondPasskey`, which do not exist without Bluetooth Classic. The S3 libbt has no BR/EDR, SPP or SDP symbols. | ESP32-S3 builds failed to compile, then to link. | `CONFIG_BT_SSP_ENABLED` guards, `BtClassicStubs.cpp` (returns `ESP_ERR_NOT_SUPPORTED`), and a BLE-only fallback at boot. |
| F10 | Firmware updates | OTA and the firmware CSV pointed at `sparkfun/SparkFun_RTK_Everywhere_Firmware_Binaries`. | Updates would replace DIY firmware with SparkFun firmware that cannot boot on DIY boards. | Points at this repository's `firmware-binaries` branch, with one CSV per board (FIRMWARE_UPDATES.md). |
| F11 | Partition tables | Only 16 MB and 8 MB tables existed. | 4 MB boards (DevKitC, CYD) could not be built. | `Firmware/partitions/RTKEverywhere_4MB.csv`: one 3.69 MB app slot, LittleFS settings. The app is 3.18 MB with the 4 MB feature set. |
| F12 | Firmware tilt | `GNSS_Tilt_Integrated.h/.ino` sends UM981, ComNav and Bynav commands (`CONFIG TILTCOMPENSATION ENABLE`, `CONFIG POLE LEVERARM`, `SET POLEHEIGHT`, `$GNTLT`, `ALIGNMENTMODE AUTOMATIC`, `SET POLEOFFSET`...). None of them appears in the vendor manuals (hardware/GNSS_PROTOCOLS.md §9). It also reads `$KSXT` heading/pitch/roll from the wrong fields (KSXT field 5 is heading, 6 pitch, 7 track, 9 roll). Nothing called it. | Would have silently failed on hardware. | Kept as a marked, superseded file. The UM981S now uses the documented `CONFIG INS SLANTMEAS` / `SLANTAPA` sequence (DiyTilt.ino). |
| F13 | Studio | The same invented commands were shown in `src/data/gnssModules.ts` for UM981, ComNav K827/K922 and Bynav M21/M22. The "UM981" entry did not say that pole tilt needs the **UM981S** firmware. | Misleading generated code. | Replaced with documented commands, or marked UNVERIFIED with the manual section. Added UM982, UM960, Bynav M10/M20 (WitMotion WTRTK-M), LG580P, ZED-X20P and TAU1312, with 2026-12-22 prices. |
| F14 | Studio flasher | `CloudCompilerModal` "flashed" by writing the raw `.bin` bytes to the serial port and then printing "Verifying checksum... Hash matches". | Nothing was programmed. A user would believe the board was flashed. | Real flashing with Espressif's esptool-js 0.7.1 (ROM bootloader, stub, compressed write, verify, hard reset). |
| F15 | Studio cloud build | The cloud compiler sent the long design header, which `#define`s and `#undef`s names the firmware also uses (`COMPILE_ESPNOW`, `PIN_LORA_CS`, ...). | Redefinition clashes; most values were ignored anyway. | It now sends `generateFirmwareUserConfig()`: only `BOARD_ID_*`, `DIY_PIN_*` and the default receiver and IMU types. |
| F16 | Sample config | `Firmware/RTK_Everywhere/board_config.json` put I2C on the GNSS pins (27/22) and GNSS reset on GPIO35, which is input-only. | Would mislead anyone copying it. | Corrected and labelled as reference only. |
| F17 | Docs | SparkFun's BlueSMiRF v2 hookup guide swaps RX0/TX0 (GPIO1 is TX) and lists SPI pins that are neither broken out nor the core defaults. | Wrong wiring if copied. | Noted in hardware/PINOUTS.md. The profile uses the schematic. |
| F18 | Docs | The Quectel forum's "HAS" example `$PQTMCFGPPP,W,1,2,...` actually selects B2b PPP. | Wrong PPP service. | Noted in hardware/GNSS_PROTOCOLS.md. The firmware uses upstream's correct mode 2 (E6 HAS). |

Checked and found correct, no change:

- Upstream v3.5 firmware: it builds for the SparkFun target.
- The Studio type check and build (`npm run lint`, `npm run build`).
- `deploy.yml` (Pages).
- The LSM6DSV16X register values in Robert's earlier esp32bt-bridge driver (verified against DS13510 Rev 4).
