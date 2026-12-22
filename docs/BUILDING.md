# Building the firmware

One command builds flashable firmware, in GitHub Codespaces, on your own Linux/macOS machine or in GitHub Actions.

## GitHub Codespaces

1. On GitHub: **Code → Codespaces → Create codespace on main**. The devcontainer (`.devcontainer/devcontainer.json`) installs Python, Node 20, the GitHub CLI, arduino-cli, the ESP32 core 3.0.7, every pinned library and SparkFun's patches (`tools/setup-toolchain.sh`), then runs `npm ci`. The first start takes about 10 minutes.
2. In the terminal:

```bash
tools/build.sh                     # default target: esp32-devkitc
tools/build.sh cyd-esp32-2432s028  # one board
tools/build.sh all                 # every target in tools/targets.txt
tools/build.sh --list              # list targets
tools/build.sh lilygo-t-display-s3 # any RTK Everywhere board in tools/boards.json

tools/setup-toolchain-lite.sh      # once, for RTK Lite (arduino-pico, Adafruit nRF52, Lite libraries)
tools/build_lite.sh raspberry-pi-pico-w   # one RTK Lite board
tools/build_lite.sh all                   # every target in tools/targets_lite.txt
```

3. Download `build/<target>/*_merged_flash_at_0x0.bin` (right-click → Download) and flash it at 0x0 with https://espressif.github.io/esptool-js/ (Chrome or Edge), or with `esptool.py write_flash 0x0 <file>`. RTK Lite output is in `build/lite/<target>/` (merged `.bin` for ESP32-C3/C6, `.uf2` for the Pico boards and the T-Echo).

`npm run firmware`, `npm run firmware:all` and `npm run test:tilt` do the same. `npm run dev` starts the Studio on port 3000.

## Local machine

Requirements: bash, curl, Python 3, and about 3 GB of disk.

```bash
tools/setup-toolchain.sh   # once
tools/build.sh all
tools/tilt_host_test/run.sh
```

A build takes 4 to 8 minutes per target on a 2-core machine.

Options (environment variables):

| Variable | Default | Meaning |
|---|---|---|
| `VERSION` | `tools/VERSION` | SparkFun's version plus `u`, e.g. `3.5u` or `3.5.1u` (FIRMWARE_UPDATES.md) |
| `DEBUG_LEVEL` | `none` | ESP32 core log level: `none`, `error`, `verbose` |
| `ENABLE_DEVELOPER` | `false` | Upstream developer mode |
| `SKIP_WEB` | `0` | `1` skips regenerating `form.h` |
| `POINTPERFECT_IP_TOKEN`, `POINTPERFECT_RTCM_TOKEN` | upstream dummy | Your u-blox PointPerfect tokens, if any |

## GitHub Actions

| Workflow | When | What |
|---|---|---|
| `build-firmware.yml` | Push / PR to `main`, manual | Checks that generated files are current, host tests, Studio type check and build, then every RTK Everywhere target (`tools/targets.txt`) and every RTK Lite target (`tools/targets_lite.txt`) in parallel. Binaries are attached to the run as artifacts. |
| `release.yml` | Tag `v*` (e.g. `v3.5u`) or manual | Builds all targets of both tiers with the tag version, creates a GitHub release with every binary, and publishes OTA files to `firmware-binaries` |
| `compile_firmware.yml` | Studio cloud compiler (manual) | One board with your `user_config.h`; RTK Lite boards go to `tools/build_lite.sh` |
| `deploy.yml` | Push to `main` | Studio to GitHub Pages |
| `build_documentation.yml` | Push to `main` | Upstream mkdocs manual to `gh-pages` |
| `compile-rtk-everywhere.yml`, `non-release-build.yml` | Manual | Upstream SparkFun release flows. They need SparkFun secrets and are not used here. |

## Targets

- **RTK Everywhere:** `tools/targets.txt`, generated from `tools/boards.json` by `tools/gen_board_profiles.py` (do not edit it by hand). Each line holds: name, FQBN, partition table, app size limit, defines, notes. Boards without PSRAM and 4 MB boards add `-DDISABLE_ETHERNET -DDISABLE_CELLULAR -DDISABLE_MOSAICX5 -DDISABLE_LORA -DDISABLE_BQ40Z50 -DDISABLE_MP2762A_CHARGER` (`DISABLE_LORA` is SparkFun's STM32WL radio, not the DIY LoRa link).
- **RTK Lite:** `tools/targets_lite.txt` (name, FQBN, defines, notes); pins in `Firmware/RTK_Lite/LiteBoards.h`.

To add an RTK Everywhere board: add a record to `tools/boards.json` (tier `full`, target, FQBN, partitions, pins, hw), run `python3 tools/gen_board_profiles.py`, commit. CI picks it up automatically. To add a setting: add it to `tools/diy_settings.py` and run the same generator.

Sizes of every target, and what each tier leaves out: [MEMORY.md](MEMORY.md).

## Smoke test in QEMU

`tools/qemu_smoke.sh <classic ESP32 target>` boots the merged image in Espressif's QEMU and prints the serial log. QEMU has no radio, so the boot stops at the Bluetooth controller. Everything before that runs: board identification, DIY pins, settings, I2C and GNSS detection. Two DIY boot bugs were found this way (FIXES.md F19, F20).
