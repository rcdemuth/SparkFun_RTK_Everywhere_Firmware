# Memory: what fits on which board

Memory decides which firmware a board can run and what that firmware leaves out. This page explains the limits, then gives the measured size of every build. The numbers come from CI run 51162183918 of PR #2 (commit `f3f4d328`), on 2026-12-22:

- version 3.5u;
- arduino-esp32 3.0.7 for the ESP32 / ESP32-S3 / C3 / C6;
- arduino-pico 6.5.0 for the RP2040 / RP2350;
- Adafruit nRF52 1.7.0 for the nRF52840.

## 1. The four kinds of memory

| Memory | What uses it | Where it runs out |
|---|---|---|
| **Flash, app partition** | The firmware image | 4 MB boards. RTK Everywhere is 3.1-3.7 MB (section 3), and the 4 MB table (`Firmware/partitions/RTKEverywhere_4MB.csv`) has one 3.69 MB app slot. With one slot there is nowhere to download an update, so **4 MB boards cannot update over the air**: flash them over USB. 8 MB and 16 MB boards have two 3.87 MB slots and update over the air. |
| **Internal SRAM** (ESP32 520 KB, S3 512 KB, C3 400 KB, C6 512 KB, RP2040 264 KB, RP2350 520 KB, nRF52840 256 KB) | Globals, FreeRTOS task stacks, Wi-Fi and Bluetooth stacks, the GNSS ring buffer (`gnssHandlerBufferSize`, 4 KB), UART buffers (`uartReceiveBufferSize`, 2 KB), RTCM and NTRIP buffers, the TLS client for NTRIP / PointPerfect | Boards **without PSRAM**: everything above has to fit in SRAM next to Bluetooth Classic + BLE + Wi-Fi. The compiler only reports globals (85-92 KB on these builds); the rest is heap at run time and has not been measured on hardware yet. |
| **PSRAM** (2-8 MB on WROVER, S3 R8 / N16R8, Core2, CoreS3, T-Beam Supreme, Feather S3, BlueSMiRF) | Upstream moves large buffers there (`rtkMalloc`, `online.psram`) | Boards with PSRAM keep every feature. |
| **IRAM** (classic ESP32: 128 KB for code that must run with the flash cache off) | Wi-Fi, Bluetooth and flash drivers, interrupt handlers | The classic ESP32 build is close to full. This round hit the limit twice (FIXES.md F22): the RMT driver behind Adafruit NeoPixel and the deep-sleep code each needed IRAM that is not left. The fixes are a cycle-counted WS2812 driver, and power-off without deep sleep on the classic ESP32. Keep new interrupt handlers out of IRAM on that chip. |

### What the AI Studio design said, and what was done

The original Studio code generator wrote two memory rules into its configuration header:

- **4 MB flash:** "4MB Flash Budget Optimization" with `COMPILE_MINIMAL_MEMORY` and `#undef COMPILE_CELLULAR / COMPILE_AUTHENTICATION / COMPILE_POINTPERFECT_LIBRARY`.
- **No PSRAM:** `NO_PSRAM_AVAILABLE` with `RING_BUFFER_SIZE_SMALL 2048`.

Nothing in the firmware read those macros. They are now real build rules in `tools/boards.json` / `tools/targets.txt`:

- **4 MB boards and boards without PSRAM** are built with `-DDISABLE_ETHERNET -DDISABLE_CELLULAR -DDISABLE_MOSAICX5 -DDISABLE_LORA -DDISABLE_BQ40Z50 -DDISABLE_MP2762A_CHARGER`. These remove:
  - the W5500 Ethernet driver;
  - the cellular modem;
  - the Septentrio mosaic-X5 driver;
  - SparkFun's STM32WL LoRa radio code;
  - the BQ40Z50 and MP2762A battery chips.

  None of that hardware exists on those boards. The DIY LoRa link (`DiyLora.ino`) stays in.
- **PointPerfect library and MFi authentication** are already off in upstream v3.5 (`COMPILE_POINTPERFECT_LIBRARY` and `COMPILE_AUTHENTICATION` are commented out).
- **Ring buffer:** the GNSS ring buffer stays at upstream's 4 KB. It is a setting (`gnssHandlerBufferSize`), so you can shrink it on a board that runs short of heap. 2 KB is enough for NMEA plus RTCM at 1 Hz, but not for high-rate raw logging.
- **`COMPILE_DIY_UI` / `COMPILE_DIY_LORA`** (screens, touch, LEDs; LoRa link) can be dropped with `-DDISABLE_DIY_UI` / `-DDISABLE_DIY_LORA`. All of the second round's board-hardware code added about 295 KB to the DevKitC image (3,184,448 to 3,479,088 bytes). No target needs to drop it today, and no CI target builds with these flags.

## 2. Why some boards run RTK Lite instead

RTK Everywhere is written for the dual-core ESP32 with ESP-IDF:

- it pins about a dozen FreeRTOS tasks to core 0 or core 1;
- it uses ESP-IDF's Wi-Fi, Bluetooth Classic, LittleFS partitions, HTTPS client and OTA;
- it needs about 3.2 MB of flash.

That rules out these chips:

| Chip | Boards | Reason |
|---|---|---|
| ESP32-C3, ESP32-C6 | YD-ESP32-C3, C3 SuperMini, C3 OLED, C6 DevKit, XIAO C6, Waveshare C6 LCD | Single RISC-V core: the pinned tasks would all land on one core with RTK Everywhere's timing assumptions. No Bluetooth Classic. 400-512 KB SRAM and no PSRAM for the full feature set. |
| RP2040, RP2350 | Raspberry Pi Pico, Pico W, Pico 2 W | Not an ESP32: no ESP-IDF, and a different Wi-Fi / Bluetooth stack (CYW43439). The Pico has 2 MB flash. |
| nRF52840 | LilyGO T-Echo | Not an ESP32: 1 MB flash (796 KB for the app), 256 KB RAM, BLE only, no Wi-Fi. |

RTK Lite ([RTK_LITE.md](RTK_LITE.md)) is the answer for those boards, in the spirit of SparkFun's BlueSMiRF-v2 firmware and the older ZED-only RTK_Firmware.

- **What it keeps:**
  - GNSS setup for every receiver family;
  - NTRIP client;
  - Bluetooth / BLE bridge;
  - tilt;
  - LoRa;
  - the board's display, buttons and LEDs;
  - AT-command configuration.
- **What it leaves out:**
  - Web Config;
  - SD logging;
  - NTRIP server and caster;
  - PointPerfect;
  - OTA;
  - the SparkFun menus.

It also runs on the classic ESP32 DevKitC as a lighter alternative.

## 3. Measured sizes, RTK Everywhere

App image against the app partition, and static RAM (globals) as reported by the compiler. Heap use at run time is not included.

| Target | Chip | Flash / PSRAM | App image / slot | Use | Static RAM | OTA | Features dropped |
|---|---|---|---|---|---|---|---|
| `sparkfun-rtk` | ESP32 | 16 MB / 8 MB | 3,718,464 / 4,055,040 | 92 % | 87 KB of 320 KB | yes | none |
| `sparkfun-bluesmirf-v2` | ESP32 | 8 MB / 2 MB | 3,500,368 / 4,055,040 | 86 % | 85 KB of 320 KB | yes | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `esp32-devkitc` | ESP32 | 4 MB / none | 3,466,816 / 3,866,624 | 90 % | 85 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `esp32-wrover-devkit-16mb` | ESP32 | 16 MB / 8 MB | 3,717,840 / 4,055,040 | 92 % | 87 KB of 320 KB | yes | none |
| `cyd-esp32-2432s028` | ESP32 | 4 MB / none | 3,466,848 / 3,866,624 | 90 % | 85 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `cyd-esp32-3248s035` | ESP32 | 4 MB / none | 3,466,864 / 3,866,624 | 90 % | 85 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `esp32-s3-devkitc-1` | ESP32-S3 | 16 MB / 8 MB | 3,300,288 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `ai-s3-n16r8` | ESP32-S3 | 16 MB / 8 MB | 3,300,256 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `esp32-s3-supermini` | ESP32-S3 | 4 MB / 2 MB | 3,086,768 / 3,866,624 | 80 % | 89 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `lilygo-t-display-s3` | ESP32-S3 | 16 MB / 8 MB | 3,304,256 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `heltec-wifi-lora-32-v3` | ESP32-S3 | 8 MB / none | 3,080,032 / 4,055,040 | 76 % | 88 KB of 320 KB | yes | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `heltec-wireless-paper` | ESP32-S3 | 8 MB / none | 3,097,152 / 4,055,040 | 76 % | 88 KB of 320 KB | yes | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `esp32-lite` | ESP32 | 4 MB / none | 3,466,816 / 3,866,624 | 90 % | 85 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `lilygo-lora32-v21` | ESP32 | 4 MB / none | 3,466,832 / 3,866,624 | 90 % | 85 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `lolin-s3-pro` | ESP32-S3 | 16 MB / 8 MB | 3,304,224 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `es3c28p-cyd-s3` | ESP32-S3 | 16 MB / 8 MB | 3,304,256 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `tenstar-t-display` | ESP32 | 4 MB / none | 3,466,832 / 3,866,624 | 90 % | 85 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |
| `lilygo-t-beam-supreme` | ESP32-S3 | 8 MB / 8 MB | 3,302,544 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `seeed-xiao-esp32-s3` | ESP32-S3 | 8 MB / 8 MB | 3,304,192 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `m5stack-cores3` | ESP32-S3 | 16 MB / 8 MB | 3,302,496 / 4,055,040 | 81 % | 90 KB of 320 KB | yes | none |
| `m5stack-core2` | ESP32 | 16 MB / 8 MB | 3,717,824 / 4,055,040 | 92 % | 87 KB of 320 KB | yes | none |
| `adafruit-feather-esp32-s3` | ESP32-S3 | 4 MB / 2 MB | 3,086,832 / 3,866,624 | 80 % | 89 KB of 320 KB | no (USB) | Ethernet, cellular, mosaic-X5, STM32WL LoRa, BQ40Z50, MP2762A |

Notes:
- The ESP32-S3 images are about 160 KB smaller than the classic ESP32 ones because the S3 has no Bluetooth Classic.
- The largest DIY image on a 4 MB board is 3.47 MB of 3.69 MB (90 %), which leaves about 390 KB of room. The stock SparkFun build grew from 3.43 MB (v3.51 round) to 3.72 MB of 3.87 MB with the DIY board-hardware code linked in; it still has about 330 KB free.
- "Static RAM" is the compiler's figure for globals in internal DRAM. Task stacks, the Wi-Fi and Bluetooth stacks and upstream's buffers are allocated at run time on top of it.

## 4. Measured sizes, RTK Lite

| Target | Chip | Flash region | Image / region | Use | Static RAM |
|---|---|---|---|---|---|
| `yd-esp32-c3` | ESP32-C3 | 3 MB app (huge_app) of 4 MB | 1,853,660 / 3,145,728 | 59 % | 67 KB of 320 KB |
| `esp32-c3-supermini` | ESP32-C3 | 3 MB app of 4 MB | 1,853,410 / 3,145,728 | 59 % | 67 KB of 320 KB |
| `esp32-c3-oled-12864` | ESP32-C3 | 3 MB app of 4 MB | 1,853,668 / 3,145,728 | 59 % | 67 KB of 320 KB |
| `esp32-c6-devkit` | ESP32-C6 | 3 MB app of 4 MB | 1,947,128 / 3,145,728 | 62 % | 71 KB of 320 KB |
| `seeed-xiao-esp32-c6` | ESP32-C6 | 3 MB app of 4 MB | 1,946,848 / 3,145,728 | 62 % | 71 KB of 320 KB |
| `waveshare-c6-lcd-147` | ESP32-C6 | 3 MB app of 4 MB | 1,947,138 / 3,145,728 | 62 % | 71 KB of 320 KB |
| `raspberry-pi-pico` | RP2040 | 1.5 MB sketch area of 2 MB | 214,972 / 1,568,768 | 14 % | 21 KB of 256 KB |
| `raspberry-pi-pico-w` | RP2040 + CYW43439 | 1.5 MB sketch area of 2 MB | 696,472 / 1,568,768 | 44 % | 102 KB of 256 KB |
| `raspberry-pi-pico-2-w` | RP2350 + CYW43439 | 3 MB sketch area of 4 MB | 684,268 / 3,137,536 | 22 % | 108 KB of 512 KB |
| `lilygo-t-echo` | nRF52840 | 796 KB app area of 1 MB | 357,052 / 815,104 | 44 % | 32 KB of 232 KB |
| `esp32-devkitc` | ESP32 | 3 MB app of 4 MB | 2,079,153 / 3,145,728 | 66 % | 70 KB of 320 KB |

Every RTK Lite target compiles every Lite feature (`Firmware/RTK_Lite/LiteConfig.h`). What a board lacks is missing because the hardware lacks it, not because of memory. For example, the plain Pico has no radio, so it uses an external Bluetooth module. See [RTK_LITE.md](RTK_LITE.md).

## 5. If a board runs out of memory

- **Flash full on a 4 MB board.** Add `-DDISABLE_DIY_LORA` (no LoRa module) or `-DDISABLE_DIY_UI` (no screen) to the board's `defines` in `tools/boards.json`, or move to an 8 MB / 16 MB board.
- **Heap exhausted on a board without PSRAM.** The serial log shows `rtkMalloc` failures or resets under load. Try these, in order:
  1. lower `gnssHandlerBufferSize` (for example to 2048);
  2. use BLE only, or SPP only, instead of both (`bluetoothRadioType`);
  3. turn off the NTRIP server or TCP server if you do not use them.

  A board with PSRAM (ESP32-WROVER, S3 N16R8) removes the problem.
- **IRAM overflow when adding code to the classic ESP32 build.** Do not add `IRAM_ATTR` functions. Avoid ESP-IDF drivers whose interrupt handlers live in IRAM (RMT, deep sleep). Check with the link map.
