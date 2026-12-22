# Firmware releases and over-the-air updates

Firmware updates come from **this repository**, never from SparkFun.

## Version numbers

The firmware has a two-part version, `MAJOR.MINOR`, compiled in from `tools/VERSION`. Over-the-air (OTA) updates compare that pair. This fork uses:

- `MAJOR` = upstream major.
- `MINOR` = upstream minor × 10 + fork release number.

For example, the first fork release on top of upstream v3.5 is **3.51**, then 3.52. The next upstream sync (v3.6) gives 3.61. Fork releases always sort above the upstream release they are based on and below the next one.

## Making a release

```bash
echo 3.51 > tools/VERSION && git commit -am "Release 3.51" && git push
git tag v3.51 && git push origin v3.51
```

Or run **Actions → Release firmware → Run workflow** with version `3.51`. Tick "prerelease" for a release candidate.

`release.yml` then:

1. builds every target with that version;
2. creates the GitHub release `v3.51` with, per board, `RTK_Everywhere_DIY_<target>_v3_51.bin` (app, for OTA and Web Config upload), `..._merged_flash_at_0x0.bin` (USB) and `FLASHING_<target>.txt`;
3. commits to the `firmware-binaries` branch:
   - `soc/esp32/<target>/RTK_Everywhere_DIY_<target>_v3_51.bin`
   - `variants/<target>.csv` in the upstream CSV format, with the CRC from upstream's `Firmware/Tools/File_CRC`.

## How a unit finds updates

`settings.csvUrl` defaults to `https://raw.githubusercontent.com/rcdemuth/SparkFun_RTK_Everywhere_Firmware/firmware-binaries/variants/<board id>.csv`. Stock SparkFun hardware built from this fork uses `variants/sparkfun-rtk.csv`. The file names in the CSV are relative to `.../firmware-binaries/soc/esp32/`. GitHub release downloads redirect to another host. The `raw.githubusercontent.com` branch avoids that, and the firmware already carries its certificate. The branch is a mirror of the releases.

Only the ESP32 firmware (`SOC`) is listed. GNSS, IMU and LoRa module firmware is not mirrored, because those files are the vendors'. Update those modules with the vendor tools (UPrecise, QGNSS, u-center, the IM19 tool) or the upstream passthrough modes.

- **8 MB and 16 MB boards** (BlueSMiRF v2, WROVER 16 MB, ESP32-S3 N16R8, SparkFun units) update over the air: System → Firmware, or Web Config → Firmware.
- **4 MB boards** (DevKitC, CYD) have a single app slot and must be flashed over USB.

To use a private fork or a different host, change `OTA_GITHUB_RAW_BASE` and `OTA_GITHUB_RAW_BRANCH` in `RTK_Everywhere.ino`, or set `csvUrl` on the unit.
