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
tools/build.sh lilygo-t-display-s3 # any board id in tools/boards.json
```

3. Download `build/<target>/*_merged_flash_at_0x0.bin` (right-click → Download) and flash it at 0x0 with https://espressif.github.io/esptool-js/ (Chrome or Edge), or with `esptool.py write_flash 0x0 <file>`.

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
| `VERSION` | `tools/VERSION` | `MAJOR.MINOR` compiled in (FIRMWARE_UPDATES.md) |
| `DEBUG_LEVEL` | `none` | ESP32 core log level: `none`, `error`, `verbose` |
| `ENABLE_DEVELOPER` | `false` | Upstream developer mode |
| `SKIP_WEB` | `0` | `1` skips regenerating `form.h` |
| `POINTPERFECT_IP_TOKEN`, `POINTPERFECT_RTCM_TOKEN` | upstream dummy | Your u-blox PointPerfect tokens, if any |

## GitHub Actions

| Workflow | When | What |
|---|---|---|
| `build-firmware.yml` | Push / PR to `main`, manual | Host tests, Studio type check and build, firmware for all 6 targets. Binaries are attached to the run as artifacts. |
| `release.yml` | Tag `v*` or manual | Builds all targets with the tag version, creates a GitHub release with every binary, and publishes OTA files to `firmware-binaries` |
| `compile_firmware.yml` | Studio cloud compiler (manual) | One board with your `user_config.h` |
| `deploy.yml` | Push to `main` | Studio to GitHub Pages |
| `build_documentation.yml` | Push to `main` | Upstream mkdocs manual to `gh-pages` |
| `compile-rtk-everywhere.yml`, `non-release-build.yml` | Manual | Upstream SparkFun release flows. They need SparkFun secrets and are not used here. |

## Targets

`tools/targets.txt`. Each line holds: name, FQBN, partition table, app size limit, defines, notes. 4 MB targets add `-DDISABLE_ETHERNET -DDISABLE_CELLULAR -DDISABLE_MOSAICX5 -DDISABLE_LORA -DDISABLE_BQ40Z50 -DDISABLE_MP2762A_CHARGER`. To add a board, add it to `tools/boards.json`, then (optionally) a line to `tools/targets.txt` and the CI matrix.

Measured in GitHub Actions on 2026-12-22 (v3.51, core 3.0.7, PR #1):

| Target | App size (bytes) | Limit | Use |
|---|---|---|---|
| sparkfun-rtk | 3,432,720 | 4,055,040 | 85 % |
| sparkfun-bluesmirf-v2 | 3,212,352 | 4,055,040 | 79 % |
| esp32-devkitc | 3,182,832 | 3,866,624 | 82 % |
| esp32-wrover-devkit-16mb | 3,432,112 | 4,055,040 | 85 % |
| cyd-esp32-2432s028 | 3,182,816 | 3,866,624 | 82 % |
| esp32-s3-devkitc-1 | 3,005,920 | 4,055,040 | 74 % |

## Smoke test in QEMU

`tools/qemu_smoke.sh <classic ESP32 target>` boots the merged image in Espressif's QEMU and prints the serial log. QEMU has no radio, so the boot stops at the Bluetooth controller. Everything before that runs: board identification, DIY pins, settings, I2C and GNSS detection. Two DIY boot bugs were found this way (FIXES.md F19, F20).
