# Upstream sources

Record of what in this fork comes from where, and at which tag or commit. Updated 2026-12-22.

## 1. Primary upstream: SparkFun RTK Everywhere Firmware

| Item | Value |
|---|---|
| Repository | https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware |
| Synced to | Release **v3.5**, tag commit `3a1bb8dd2f9cde4a4d5f8d1e21c23a816d7006c8` (2026-12-07). This was the latest release on 2026-12-22. |
| Previous base | `0accaad9` (upstream `main`, 2026-10-14) |
| Merge commit | "Merge upstream SparkFun RTK Everywhere v3.5 (3a1bb8dd) ..." on branch `sync/upstream-v3.5` |
| Not merged | Upstream `main` after v3.5 (up to `15a93fac`, 2026-12-21: docs updates and release-candidate fixes). Merge the next release tag, not `main`. |
| ESP32 Arduino core | **esp32:esp32 3.0.7** (ESP-IDF `release/v5.1`, `idf-release_v5.1-632e0c2a`), the version v3.5 builds with (`CORE_VERSION: 3.0.7` in `compile-rtk-everywhere.yml` and `Firmware/Dockerfile`) |
| Libraries | Pinned exactly as in upstream `Firmware/Dockerfile` (see `tools/setup-toolchain.sh`): ESP32Time 2.0.0, JC_Button 2.1.2, PubSubClient 2.8.0, SdFat 2.1.1, SparkFun MAX1704x 1.0.4, SparkFun u-blox GNSS v3 3.1.14, SparkFun Qwiic OLED 1.0.15, SSLClientESP32 2.0.0, SparkFun BQ40Z50 1.0.0, ArduinoMqttClient 0.1.8, SparkFun u-blox PointPerfect 1.11.4, SparkFun IM19 1.1.1, SparkFun UM980 2.0.3, SparkFun LG290P 3.1.1, SparkFun I2C Expander 1.0.1, SparkFun SSD168x 1.0.1, ArduinoJson 7.4.2, SparkFun Extensible Message Parser 2.0.2, SparkFun Toolkit 1.0.6, SparkFun ESP32_BleSerial fork (git) |
| Binary patches | `Firmware/RTK_Everywhere/Patch/libbt.a`, `libmbedtls*.a`, `libmbedcrypto.a`, `libmbedx509.a` from v3.5, copied into the core exactly like the upstream Dockerfile. ESP32 only. |

How the merge was done:

1. `git merge v3.5`. Upstream changes merged without conflicts in every file Robert had changed.
2. The Google AI Studio import had deleted upstream files that it could not carry (all of `docs/`, `mkdocs.yml`, `Patch/libbt.a`, large test-sketch data, tool scripts, file modes). Every file present in v3.5 but missing from the tree was restored from v3.5. Robert's own files were not touched.
3. `.gitignore` conflict: both sides kept.

**Bluetooth on core 3.0.7.** Upstream v3.5 already carries its own port of `BluetoothSerial` (`Firmware/RTK_Everywhere/src/BluetoothSerial/`) for core 3.x, plus the patched `libbt.a`. The fork did not have a separate Bluetooth port: the AI Studio `BLE_UART_Bridge.h` was a declaration with no implementation. The upstream code is used. The only Bluetooth changes in this round are for the ESP32-S3: `BtClassicStubs.cpp`, three `#ifdef CONFIG_BT_SSP_ENABLED` guards in `bluetoothSelect.h`, and a BLE-only fallback in `diyApplySettings()`.

### Fork changes to upstream files

These are the files to watch when merging the next release. Every change is wrapped in `productVariant == RTK_DIY`, `DIY_BOARD`, `COMPILE_DIY_TILT` or `COMPILE_GNSS_GENERIC`, so SparkFun hardware behaves as in v3.5. Two exceptions are listed after the table.

| File | Change |
|---|---|
| `RTK_Everywhere.ino` | Includes `Board_Profiles.h`, `DIY.h`, `<DiyRtkCore.h>` (Firmware/libraries/DiyRtkCore), `GNSS_Generic.h`. `DISABLE_*` guards around optional features. OTA CSV URL now points at this fork. Calls `diyApplySettings()` after `loadSettingsPartial()`. |
| `settings.h` | `RTK_DIY = 8` variant, housing and product rows; `diy*` settings and table rows; `present.imu_diy`, `online.imu_diy` |
| `Begin.ino` | DIY identify, `beginBoard()` branch, GNSS baud, optional I2C on DIY |
| `GNSS.h`, `GNSS.ino` | `GNSS_RECEIVER_GENERIC = 6` (after UNKNOWN, so stored values keep their meaning). UM98x and generic detection entries. DIY detection path. |
| `GNSS_LG290P.ino`, `GNSS_UM980.ino/.h`, `GNSS_ZED.ino` | DIY branches for the ESP32-connected UART, radio UART and reset. `um980EspPort()` replaces the hard-coded `"COM3"`, which is still the Torch value. `GNSS_UM980::sendRawCommand()`. |
| `Tasks.ino` | `diyNmeaTap()` call before `nmeaApplyCompensation()` |
| `Tilt.ino` | `diyTiltUpdate()` hook, `tiltPositionPublish()`/`tiltPositionClear()`, DIY-safe IM19 setup, no reboot autodetect on DIY |
| `System.ino`, `LED.ino`, `menuSystem.ino`, `menuCommands.ino`, `support.ino` | DIY GNSS reset, charger STAT, battery ADC, active-low LED, `w` menu, settings visibility, Web Config model, device name |
| `OTA.ino` | `otaGithubRaw`/`otaRawBranch` point at this fork |
| `bluetoothSelect.h` | `CONFIG_BT_SSP_ENABLED` guards (S3) |
| `AP-Config/index.html`, `AP-Config/src/main.js` | DIY Hardware card. `isFpLike()` / `isTorchLike()` helpers in place of literal "FP" / "Torch" prefix tests. |
| `Firmware/Tools/generate_settings_defaults_js.py` | `DIYN` Web Config model |

Exceptions:

- **OTA source.** Stock SparkFun hardware built from this fork also updates from this fork. Robert asked that nothing point back to SparkFun.
- **Upstream workflows.** `compile-rtk-everywhere.yml` and `non-release-build.yml` are left as in v3.5. They are manual-only and push to SparkFun's binaries repository with SparkFun secrets, so they cannot run here. This fork releases with `release.yml`.

## 2. Reference upstreams (not sync targets)

| Repository | Commit checked (2026-12-22) | Used for |
|---|---|---|
| https://github.com/sparkfun/SparkFun_BlueSMiRF-v2 | `d04a9b88b5` (2026-11-07) | BlueSMiRF v2 pin map: `Firmware/BlueSMiRF-v2/Begin.ino`, `Hardware/PTH/SparkFun_BlueSMiRF-v2.kicad_sch`, `docs/hardware-overview.md`. Basis of the `sparkfun-bluesmirf-v2` profile. No code copied. |
| https://github.com/sparkfun/SparkFun_RTK_Firmware | `c324958d5c` (2026-10-14), release v4.4 | Reviewed; nothing needed. Its features (ZED-only Surveyor/Express/Facet) are a subset of RTK Everywhere. |
| https://github.com/sparkfun/SparkFun_RTK_LoRa_Firmware | `346dc08d45` (2026-12-07), release v3.0.4 | Reviewed. It runs on the STM32WL radio inside the Torch and Facet FP. The LoRa support RTK Everywhere already has is kept; DIY builds have no STM32WL radio. |
| https://github.com/rcdemuth/esp32bt-bridge (Robert's, read only) | `docs/hardware/*`, `Firmware/BlueSMiRF-v2/src/Imu/*` from the 2026-12-21 run | Research reused after re-verification. The IMU parsers were rewritten (HI91 length check tightened to exactly 76 bytes per the Hipnuc SDK). `TiltMath.h` / `NmeaTilt.h` were not needed: the upstream `nmeaApplyCompensation()` does the NMEA splice. |

## 3. Other third-party sources

| Source | Version | Used for |
|---|---|---|
| esptool-js (Espressif) | 0.7.1 (npm) | Studio Web Serial flasher |
| Espressif ESP32 / ESP32-S3 datasheets, DevKitC and S3-DevKitC-1 user guides | see hardware/PINOUTS.md | Board pin plans |
| witnessmenow/ESP32-Cheap-Yellow-Display | `0564a140c7` (2026-09-18) | CYD pins (`PINS.md`, schematic) |
| hipnuc/products SDK | `246d2d3b97` (2026-12-22) | HI91 frame and CRC |
| Vendor protocol manuals (Unicore N4 R1.1, UM981S R1.2, Quectel LG29xP/LGx80P V1.2, LC29H V1.5, Bynav UG017 V2.1, ComNav RM001 Rev 1.8, Allystar V2.3, SkyTraq AN0037 v1.4.69, u-blox X20 HPG 2.10) | see hardware/GNSS_PROTOCOLS.md §11 | GNSS commands and sentence layouts |
| ST, TDK, CEVA datasheets; WitMotion standard protocol | see hardware/IMU_DRIVER_FACTS.md | IMU registers and frames |
| Solà, "Quaternion kinematics for the error-state Kalman filter" (arXiv:1711.02508); Wuhan University i2Nav tilt paper | see hardware/TILT_EKF_NOTES.md | Tilt EKF |

## 4. Next upstream sync

```bash
git remote add upstream https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware   # once
git fetch upstream --tags
git checkout -b sync/upstream-vX.Y main
git merge vX.Y            # resolve conflicts in the files listed in section 1
tools/build.sh all        # every target must build
tools/tilt_host_test/run.sh
```

Then update this file: the tag, commit and core version. Also update `tools/setup-toolchain.sh` if upstream's `Firmware/Dockerfile` changed library versions, and bump `tools/VERSION` (see FIRMWARE_UPDATES.md).
