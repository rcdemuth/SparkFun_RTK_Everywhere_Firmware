# Firmware releases and over-the-air updates

Firmware updates come from **this repository**, never from SparkFun.

## Version numbers

The version follows SparkFun's release number with a **`u`** ("universal") at the end. This fork, built on SparkFun RTK Everywhere v3.5, is **v3.5u**. It is set in `tools/VERSION` and shown on the screen, in the serial menus and in Web Config.

| Situation | Version |
|---|---|
| This fork on SparkFun v3.5 | 3.5u |
| A DIY-only update on the same SparkFun base | 3.5.1u, 3.5.2u, ... |
| After merging SparkFun v3.6 | 3.6u |

How the firmware compares versions:

- The numbers are compiled in as `FIRMWARE_VERSION_MAJOR`, `FIRMWARE_VERSION_MINOR` and `FIRMWARE_VERSION_PATCH`, with `FIRMWARE_VERSION_UNIVERSAL=1` for the `u`. `tools/build.sh` sets all four from `tools/VERSION`.
- Over-the-air updates compare major, minor and patch.
- When the numbers are equal, the `u` build counts as newer: 3.5u is newer than SparkFun's 3.5 (`firmwareVersionIsReportedNewer()` in `menuFirmware.ino`).
- RTK Lite carries the same version in `Firmware/RTK_Lite/LiteConfig.h`. `tools/build_lite.sh` refuses to build if the two differ.

## Making a release

```bash
echo 3.5u > tools/VERSION     # and LITE_VERSION in Firmware/RTK_Lite/LiteConfig.h
git commit -am "Release 3.5u" && git push
git tag v3.5u && git push origin v3.5u
```

Or run **Actions → Release firmware → Run workflow** with version `3.5u`. Tick "prerelease" for a release candidate.

`release.yml` then:

1. Builds every RTK Everywhere target (`tools/targets.txt`) and every RTK Lite target (`tools/targets_lite.txt`) with that version.
2. Creates the GitHub release `v3.5u` with these files:
   - per RTK Everywhere board: `RTK_Everywhere_DIY_<target>_v3_5u.bin` (app, for OTA and Web Config upload), `..._merged_flash_at_0x0.bin` (USB) and `FLASHING_<target>.txt`;
   - per RTK Lite board: the merged `.bin` (ESP32-C3/C6) or `.uf2` (Pico, Pico W, Pico 2 W, T-Echo) and `FLASHING_lite_<target>.txt`.
3. Commits to the `firmware-binaries` branch:
   - `soc/esp32/<target>/RTK_Everywhere_DIY_<target>_v3_5u.bin`;
   - `variants/<target>.csv` in the upstream CSV format. It holds major, minor and patch, plus the CRC from upstream's `Firmware/Tools/File_CRC`.

## How a unit finds updates

`settings.csvUrl` defaults to `https://raw.githubusercontent.com/rcdemuth/SparkFun_RTK_Everywhere_Firmware/firmware-binaries/variants/<board id>.csv`.

- Stock SparkFun hardware built from this fork uses `variants/sparkfun-rtk.csv`.
- The file names in the CSV are relative to `.../firmware-binaries/soc/esp32/`.
- GitHub release downloads redirect to another host. `raw.githubusercontent.com` does not, and the firmware already carries its certificate. So the branch mirrors the releases.

Only the ESP32 firmware (`SOC`) is listed. GNSS, IMU and LoRa module firmware is not mirrored, because those files belong to the vendors. Update those modules with the vendor tools (UPrecise, QGNSS, u-center, the IM19 tool) or the upstream passthrough modes.

Which boards update over the air:

- **Over the air:** boards with 8 MB or more of flash (see [MEMORY.md](MEMORY.md)). Use System → Firmware, the screen menu's "Update firmware", or Web Config → Firmware.
- **USB only:** 4 MB boards (DevKitC, ESP32 Lite, CYD 2.8 and 3.5, TENSTAR T-Display, LoRa32 V2.1, S3 SuperMini, Feather S3) have a single app slot.
- **RTK Lite boards:** flashed over USB (merged `.bin` or `.uf2`).

To use a private fork or a different host, change `OTA_GITHUB_RAW_BASE` and `OTA_GITHUB_RAW_BRANCH` in `RTK_Everywhere.ino`, or set `csvUrl` on the unit.

A unit running SparkFun's own firmware checks SparkFun's feed, not this one. Move it to this fork once over USB; after that it updates from here.
