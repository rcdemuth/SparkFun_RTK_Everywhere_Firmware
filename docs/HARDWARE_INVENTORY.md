# Hardware inventory: the AI Studio list and what the firmware supports

Date: 2026-12-22.

This file audits every hardware item that the original Google AI Studio version of the DIY RTK builder
listed, and records how the firmware in this repository supports it today. Each original item appears in
exactly one row. A row may cite several original identifiers when they name the same part (for example a
board's `displayType` and the add-on screen of the same controller).

**Nothing here has been bench-tested on hardware.** Every claim below rests on code that compiles for its
targets and on host tests of the shared code (`tools/tilt_host_test`, including `test_gnss_profiles.cpp`). Pin plans
and command strings come from vendor documents where the notes say so; anything marked unverified needs a
bench check before field use.

## Sources

- **Original list:** the last AI Studio commit, `04469427`, read from git history: `src/data/boards.ts`,
  `src/data/gnssModules.ts`, `src/data/accessories.ts`, `src/types/config.ts`, `src/utils/codeGenerator.ts`,
  `src/utils/pinAllocator.ts` and `src/components/*` (`SwitchesLedsEditor.tsx`, `AddonAccessoriesEditor.tsx`,
  `MultiDisplaySimulator.tsx`, `GnssTiltSelector.tsx`, `HardwareCatalogModal.tsx`, `RoleAndComms.tsx`), plus
  the firmware files the AI Studio commits added (`Firmware/RTK_Everywhere/Board_Profiles.h`,
  `GNSS_Tilt_Integrated.h` / `.ino`, `BLE_UART_Bridge.h`, `board_config.json`, `metadata.json`).
- **Firmware support:** `tools/boards.json`, `Firmware/libraries/DiyRtkCore/src/` (`DiyTypes.h`,
  `GnssProfiles.h`, `ImuI2c.h`, `ImuParsers.h`), `tools/diy_settings.py`, `Firmware/RTK_Everywhere/`
  (`DIY.ino`, `DiyUi.ino`, `DiyDisplay.cpp`, `DiyEinkHeltec.cpp`, `DiyLora.ino`, `DiyRadio.cpp`,
  `DiyPower.ino`, `DiyTilt.ino`, `GNSS_Generic.ino`), `Firmware/RTK_Lite/`, `docs/RTK_LITE.md`,
  `docs/TILT.md`, `docs/hardware/*.md` and the research notes `boards2/DISPLAY_BOARDS.md`,
  `boards3/OTHER_BOARDS.md`, `proto2/GNSS_MORE.md`, `proto2/IMU_MORE.md`, `proto2/LORA_RADIOS.md`.

## Legend

**Firmware tiers**

- **Full** = RTK Everywhere (`Firmware/RTK_Everywhere`, product variant RTK_DIY) on ESP32 and ESP32-S3
  boards: Web Config, SD logging, NTRIP client and server, ESP-NOW, OTA (8 MB and 16 MB boards), menus.
- **Lite** = RTK Lite (`Firmware/RTK_Lite`) on ESP32-C3, ESP32-C6, RP2040 (Pico, Pico W), RP2350 (Pico 2 W)
  and nRF52840 (T-Echo), and optionally a classic ESP32. Receiver bridge, NTRIP client, LoRa, tilt, one
  status screen, AT commands. Lite has no Web Config, SD logging, NTRIP server, ESP-NOW, touch, encoder,
  keypad or menu, and it omits the FMI IM19, the 8-bit parallel TFT, the parallel LCD 1602 and the
  Heltec V1.1 e-paper panel.

Both tiers share the type numbers in `DiyTypes.h` (receiver, IMU, display, touch, LoRa, button, LED, strip,
power).

**Status**

- **Supported:** the firmware has a target, driver or setting for the item, and nothing the original
  described is missing.
- **Supported with caveat:** it works, with a stated limitation (one tier only, community or unverified pin
  source, wiring the user must add, a hardware limit of the part, or a behavior that differs in detail).
- **Partial:** some of what the original described does not work; the notes say what is missing.
- **Not supported:** the firmware has nothing for it.

**Board verification level** (from `tools/boards.json`): V = manufacturer document, C = community source,
U = unverified.

**Scope.** Rows cover hardware and the hardware-facing functions the original defined (switch functions,
LED functions, radio links). Software settings that need no extra hardware are not rows: NTRIP client,
caster and server, local TCP and USB serial outputs, Wi-Fi AP and station modes, SD logging formats
(`logRawUbx`, `logNmea`, `logRinex`), base survey-in and fixed-position settings, and in-field role
switching. The six "Recommended Combos" in `HardwareCatalogModal.tsx` reuse boards and receivers listed
below. Passive wiring advice from `RESISTOR_GUIDELINES` (series resistors, capacitor, MOSFET, level shifter)
needs no firmware and is noted in the LED rows it belongs to.

## 1. Microcontroller boards

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| `cyd-esp32-2432s028` "Cheap Yellow Display (CYD) ESP32-2432S028" (also `BOARD_CYD_ESP32_2432S028` in the AI Studio `Board_Profiles.h`) | Full, target `cyd-esp32-2432s028`, verified V. Defaults: display 8 (ILI9341 240x320), touch 1 (XPT2046), microSD CS 5 on VSPI, RGB LED as status LED (blue 17) plus LED 1 (green 16, RTK fix) and LED 2 (red 4, corrections), all active low | Supported with caveat | No free I2C without rework (use 23/18 and give up the microSD). For a UART IMU use 17/16 and clear the LED pins. The AI Studio I2C pins 25/26 collide with the touch controller (the firmware bit-bangs XPT2046 on 25/32/39). 4 MB flash: one app slot, no OTA, update over USB. Onboard audio is not used (section 10). "CYD2USB" boards with an ST7789 need display 10. |
| `ai-s3-n16r8` "AI-S3 ESP32-S3 N16R8 (DevKit C Dual USB)" (also `BOARD_AI_S3_N16R8`) | Full, target `ai-s3-n16r8`, verified C. WS2812 strip on GPIO48, button 1 (GPIO2) = menu next | Supported with caveat | Community pin source: marketplace AI-S3 boards match the VCC-GND YD-ESP32-S3 (WS2812 through the "RGB" link, CH343P on the COM port). Use the COM port for the console. BLE only (the ESP32-S3 has no Bluetooth Classic). |
| `yd-esp32-c3` "YD-ESP32-C3 2022-V1.3 (Mini-1 4MB)" (also `BOARD_YD_ESP32_C3`) | Lite, target `yd-esp32-c3`, verified C. BLE NUS, NeoPixel on GPIO8, buttons 9 and 2 | Supported with caveat | Lite feature set. BLE only. Every header GPIO is used by the pin plan, so an SPI LoRa module needs pins taken from another function. One spare UART: a UART IMU or a UART LoRa module, not both. Community pin source. |
| `esp32-c6-devkit` "ESP32-C6-DevKit C N4R2 / nancESP32-C6 v1.0" (also `BOARD_ESP32_C6_DEVKIT`) | Lite, target `esp32-c6-devkit`, verified V. The pin plan is valid on the ESP32-C6-DevKitC-1 and the nanoESP32-C6 | Supported with caveat | Lite feature set. BLE only. The Lite SPI LoRa plan on J3 uses strapping pins 4, 5 and 15 (fine with default eFuses, unverified). The 4 MB image runs on N4, N8 and N16 parts; PSRAM is not used. |
| `esp32-lite` "ESP32 Lite V1.0.0 (1A Lipo Charger)" (also `BOARD_ESP32_LITE`) | Full, target `esp32-lite`, verified V (Wemos LOLIN32 Lite schematic). Status LED GPIO22, active low | Supported with caveat | The schematic shows a TP4054 charger with no STAT pin and no battery divider: wire 100k/100k from BAT to GPIO34 and set the battery ADC to 34. GPIO21 is not on a header, so I2C is 19/18. 4 MB flash: no OTA. |
| `esp32-s3-supermini` "ESP32-S3 Super Mini (Ultra Compact)" (also `BOARD_ESP32_S3_SUPERMINI`) | Full, target `esp32-s3-supermini`, verified C | Supported with caveat | Community pinout only. The AI Studio profile put the LED on GPIO8, which is I2C SDA; fixed. 4 MB flash: one app slot, no OTA. BLE only. |
| `esp32-wroom-32-devkit` "ESP32-DevKitC-32 (ESP-WROOM-32)" (also the "Generic ESP-WROOM-32" fallback in `Board_Profiles.h`) | Full, target `esp32-devkitc` (lists `esp32-wroom-32-devkit` in `studioIds`), verified V. Also an RTK Lite build (`esp32-devkitc`) | Supported | Pins from the Espressif DevKitC user guide J2/J3 tables. Bluetooth Classic SPP and BLE. 4 MB flash: no OTA, update over USB. |
| `waveshare-c6-lcd-147` "Waveshare ESP32-C6-LCD-1.47" (also `BOARD_WAVESHARE_C6_LCD_147`) | Lite, target `waveshare-c6-lcd-147`, verified C. Onboard ST7789 172x320 (display 12), NeoPixel on GPIO8 | Partial | The board's TF (microSD) slot does not work: RTK Lite has no SD logging, and the SD CS is held high so the card stays off the shared bus. Lite feature set, BLE only. An SPI LoRa module would share the LCD bus. ST7789 offsets on this panel are untested. |
| `lolin-s3-pro` "Lolin S3 Pro V1.0.0 (16MB Flash / 8MB PSRAM)" (also `BOARD_LOLIN_S3_PRO`) | Full, target `lolin-s3-pro`, verified V. microSD CS 46, WS2812 on GPIO38, battery IO3 (100k/100k via JP2), LOLIN TFT port pre-filled (CS 48, DC 47, RST 21, backlight 14, touch CS 45) | Supported | The AI Studio pins (I2C 11/12, SD CS 10) were wrong; the Wemos schematic values replace them. The I2C connector is SH1.0 GND/SDA/SCL/3V3, not Qwiic order. Pick the display type of the panel plugged into the TFT port. BLE only. |
| `esp32-c3-oled-12864` "ESP32-C3 0.96" OLED (ESP32C3FN4 / FH4)" | Lite, target `esp32-c3-oled-12864`, verified C. Onboard SSD1306 on I2C 5/6 at 0x3C: display 3 (128x64) by default, display 5 for the 0.42-inch 72x40 panel | Supported with caveat | Maker documents were found only for the 0.42-inch 72x40 board; the 0.96-inch 128x64 version named in the AI Studio list uses the same pins but is unverified. Lite feature set, BLE only. |
| `lilygo-lora32-v21` "LILYGO LoRa32 V2.1 / T3 V1.6.1" (also `BOARD_LILYGO_LORA32_V21`) | Full, target `lilygo-lora32-v21`, verified V. SSD1306 (display 3), SX1276 (LoRa 2) on 5/27/19, microSD CS 13 on 14/15/2 | Supported | No user button (IO0 on header JP2 is the upstream mode button). The green LED (GPIO25) doubles as IMU TX. Battery on GPIO35 (100k/100k). 4 MB flash: no OTA. |
| `heltec-wireless-paper` "HT-VME213/290 Heltec Wireless Paper (ESP32-S3 + E-Ink)" | Full, target `heltec-wireless-paper`, verified C. E-paper display 20 (Heltec V1.1, V1.1.1, V1.2 panels, `DiyEinkHeltec.cpp`) or 15 (V1.0, SSD1680), SX1262 (LoRa 1, TCXO 1.8 V), power type 1 (Heltec Vext) | Supported with caveat | No user header is documented: the GNSS pins 47/48 and I2C 41/42 are unverified; inspect the PCB first. The battery ADC (GPIO20) is on ADC2 and reads only while Wi-Fi is off. Only the 2.13-inch Wireless Paper is profiled; no 2.9-inch Heltec board profile exists (a 2.9-inch SSD1680 panel is display 17 with your own pins). No RTK Lite target. |
| `heltec-wifi-lora-32` "HTIT-WB32LA (Heltec WiFi LoRa 32 V3)" | Full, target `heltec-wifi-lora-32-v3` (lists `heltec-wifi-lora-32` in `studioIds`), verified V. SSD1306 on its own bus 17/18 (display 3, second I2C bus), SX1262 (LoRa 1, TCXO 1.8 V), power type 1 (Vext) | Supported | Battery ADC GPIO1 (390k/100k) with ADC_Ctrl GPIO37: low enables on V3.0/V3.1, high on V3.2, so set the polarity for your revision. The 1.8 V TCXO value comes from Meshtastic, not a maker document. Set the LoRa frequency for your region before enabling the link. |
| `es3c28p-cyd-s3` "ES3C28P (CYD S3 2.8" Touch Display)" (also `BOARD_ES3C28P_CYD_S3`) | Full, target `es3c28p-cyd-s3`, verified V. ILI9341V IPS (display 8, inverted), FT6336G touch (touch 2) on I2C 16/15, WS2812B on GPIO42, battery GPIO9 (200k/200k) | Supported with caveat | microSD runs in SPI mode on the SDMMC wiring (SCK 38, MOSI 40, MISO 39, CS 47). Not tried on hardware. |
| `tenstar-t-display` "TENSTAR T-Display ESP32-D0WD (1.14" IPS)" | Full, target `tenstar-t-display`, verified V. ST7789 135x240 (display 11), buttons GPIO0 = menu next and GPIO35 = menu select, battery GPIO34 enabled by GPIO14 | Supported with caveat | GPIO35 is input only: add a 10k pull-up if the board lacks one. TENSTAR clones may differ from the LilyGO original in flash size (4 vs 16 MB) and USB chip. 4 MB build: no OTA. |
| `raspberry-pi-pico` "Raspberry Pi Pico (RP2040 Dual ARM Cortex-M0+)" | Lite, target `raspberry-pi-pico`, verified V | Supported with caveat | No radio on the board: the phone link is an external Bluetooth module (HC-05, HM-10 or BlueSMiRF) on a PIO UART, and there is no Wi-Fi or NTRIP. All four LoRa module kinds work (SPI0, PIO UART). Battery on GP29 (VSYS/3). I2C pins must be I2C0 pins. This matches the AI Studio note "lightweight non-ESP RTK Bridge mode". |
| `lilygo-t-beam-supreme` "LILYGO T-Beam Supreme (ESP32-S3 + SX1262 + 18650)" (also `BOARD_LILYGO_T_BEAM_SUPREME`) | Full, target `lilygo-t-beam-supreme`, verified V. SH1106 OLED (display 4), SX1262 (LoRa 1, TCXO 1.8 V), AXP2101 (power type 5), microSD CS 47; external receiver on UART0 43/44, console on USB CDC | Supported | The AI Studio entry calls the OLED an SSD1306; the firmware profile drives it as an SH1106. The onboard L76K / MAX-M10S GNSS is single-band and is not used; the onboard QMI8658 IMU is not used either. |
| `seeed-xiao-esp32-s3` "Seeed Studio XIAO ESP32-S3 (Thumb Sized)" (also `BOARD_SEEED_XIAO_ESP32_S3`) | Full, target `seeed-xiao-esp32-s3`, verified V. User LED GPIO21, active low | Supported with caveat | The Seeed wiki says the board has no battery-voltage pin, so the AI Studio battery pin 1 is not used: add a divider and set the battery ADC if you want a reading. GPIO21 is also the SD CS on the Sense expansion. BLE only. |
| `seeed-xiao-esp32-c6` "Seeed Studio XIAO ESP32-C6 (Wi-Fi 6 / BLE 5.3)" (also `BOARD_SEEED_XIAO_ESP32_C6`) | Lite, target `seeed-xiao-esp32-c6`, verified V | Supported with caveat | Lite feature set, BLE only. No on-board battery divider (the Seeed wiki suggests 200k/200k into A0). GPIO3 and GPIO14 drive the RF switch and must not be reused. All pads are used, so a LoRa module needs pins taken from another function. |
| `m5stack-cores3` "M5Stack CoreS3 / Core2 (Rugged IP-Ready Enclosure)" (also `BOARD_M5STACK_CORES3`) | Full, two targets: `m5stack-cores3` (verified V; ILI9342C display 9, FT6336U touch, AXP2101 + AW9523B, power type 3) and `m5stack-core2` (verified V; display 9, FT6336U, AXP192 or AXP2101 detected at boot, power type 4) | Partial | On the CoreS3 the microSD MISO is GPIO35, which is also the LCD DC line, so the profile leaves the CoreS3 microSD off and the CoreS3 does not log to SD by default. The Core2 microSD works. No physical buttons: the touch screen is the menu (Core2 touch keys: section 5). Speaker and RTC are not used (section 10). Core2 has Bluetooth Classic; CoreS3 is BLE only. |
| `adafruit-feather-esp32-s3` "Adafruit Feather ESP32-S3 (with Stemma QT)" (also `BOARD_ADAFRUIT_FEATHER_ESP32_S3`) | Full, target `adafruit-feather-esp32-s3`, verified V. NeoPixel GPIO33 (powered by GPIO21), STEMMA QT on 3/4 (powered by GPIO7), MAX17048 fuel gauge, power type 2 | Supported with caveat | Built for the 4 MB flash / 2 MB PSRAM Feather; the 8 MB no-PSRAM Feather uses the same build. 4 MB: no OTA. Battery is read only through the MAX17048: older Feathers with an LC709203F gauge get no battery reading. BLE only. |
| `lilygo-t-echo` "LILYGO T-Echo (Nordic nRF52840 + E-Ink + LoRa)" | Lite, target `lilygo-t-echo`, verified V. Onboard SX1262 (TCXO 1.8 V), 1.54-inch SSD1681 e-paper (display 16), button P1.10, LED P0.14 active low, peripheral power P0.12 | Supported with caveat | The onboard Quectel L76K is an L1 receiver, not RTK; Lite starts with it at 9600 baud (unverified). For RTK, wire a receiver to CN1 (those pins are untested). No Wi-Fi, so no NTRIP: corrections come from the phone app or LoRa. The AI Studio T-Echo pins (GNSS 13/14, reset 15, PPS 16, LED 7, button 0) were wrong; Lite uses the LilyGO schematic values. Touch key: section 5. |
| `raspberry-pi-pico-2-w` "Raspberry Pi Pico 2 W (RP2350 Dual Arm/RISC-V + Wi-Fi)" | Lite, target `raspberry-pi-pico-2-w`, verified V. Wi-Fi + BLE or SPP (CYW43439) | Supported with caveat | Lite feature set. BLE or SPP, not both at once. No VSYS battery read (GP29 is the radio clock): add a divider on GP26-28 and set the battery ADC. Use external pull-ups on inputs (RP2350 A2 pull-down erratum, unverified). |

## 2. GNSS receivers

RTK Everywhere drives the LG290P, UM980 family and ZED-F9P (and ZED-X20P, mosaic-X5) with the SparkFun
drivers, which support rover and base. Every other receiver uses `GNSS_Generic`: it sends the family setup
script from `GnssProfiles.h` (rover mode, GGA/RMC/GSA/GST, rate, save) and works from the NMEA output.
`GNSS_Generic::configureBase()` returns false, so **these receivers are rover-only in RTK Everywhere**; RTK
Lite can run them as a base only with user commands (`GnssBaseCmds`). The scripts are host-tested against
the manuals, not run on receivers.

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| `um981` "Unicorecomm UM981 (Integrated IMU Tilt RTK)" | Full: `DIY_GNSS_UM980` ("Unicore UM980 / UM981S / UM982 / UM960"), SparkFun UM980 driver, auto-detected, rover and base. Lite: UM980 setup script in `GnssProfiles.h` | Supported with caveat | The receiver runs as a UM980-class receiver. Its integrated tilt is a separate row in section 3: pole tilt exists only on UM981S firmware; a plain UM981 has a vehicle INS, not pole tilt. The AI Studio commands (`CONFIG INS ENABLE`, `CONFIG TILTCOMPENSATION ENABLE`, `$KSXT` parsing) appear in no Unicore manual and are not sent. |
| `um980` "Unicorecomm UM980" | Full: `DIY_GNSS_UM980`, SparkFun driver, auto-detected, rover and base. Lite: script `UNLOG`, `GPGGA/GPRMC/GPGSA/GPGST COMn`, `MODE ROVER SURVEY`, `SAVECONFIG` | Supported | Tilt through an external IMU (section 3). The IM19 path in Tilt.ino is written for the LG290P and UM980. |
| `skytraq_px1122r` "Skytraq PX1122R (Ultra-Budget Dual-Band RTK)" | Both tiers: `DIY_GNSS_SKYTRAQ`, SkyTraq Phoenix AN0037 binary script (0x64/0x3B GGA/RMC/GSA/GST, 0x0E rate) | Supported with caveat | Rover only in RTK Everywhere. |
| `skytraq_px1172r` "Skytraq PX1172R (Triple-Band RTK Rover/Base)" | Both tiers: `DIY_GNSS_SKYTRAQ` ("SkyTraq PX1122R / PX1172R(H)") | Supported with caveat | Rover only in RTK Everywhere, so the "Base" role the original named needs RTK Lite with base commands. |
| `quectel_lg69t` "Quectel LG69T-AM/AP (Dual-Band RTK + Integrated IMU)" | Both tiers: `DIY_GNSS_LG69T`, default baud 460800, no setup script | Supported with caveat | The public AM/AP specifications have no message-rate command, so the receiver runs on its default NMEA (RMC/GGA/GSA/GSV at 1 Hz, no GST). The AA/AJ variants output raw data only and are not RTK rovers. Integrated IMU: section 3. Rover only in RTK Everywhere. |
| `allystar_tau1308` "Allystar TAU1308 / HD8040 (Budget Dual-Band RTK)" | Both tiers: `DIY_GNSS_ALLYSTAR` ("Allystar TAU1312 / TAU1308"), HD binary CFG-MSG for GGA/GSA/RMC/GST and CFG-CFG save | Supported with caveat | The HD binary protocol is documented for Cynosure III parts (TAU1312, TAU1201); for the TAU1308 it is inferred, unverified. The TAU1308 product sheet describes a single-band L1 module with a 5 Hz maximum, not dual-band. HD8040 is a Cynosure III L1+L5 chip; modules built on it use the same family setting (unverified). Rover only in RTK Everywhere. |
| `commnav_k827_k922` "ComNav SinoGNSS K827 / K922 (Integrated IMU Tilt RTK)" | Both tiers: `DIY_GNSS_COMNAV` ("ComNav / SinoGNSS K802/K803/K827/K9xx"): `LOG COMn GPGGA/GPRMC/GPGSA/GPGST/GPGSV`, `HEADINGA`, `SAVECONFIG`, `COM` baud command | Supported with caveat | Receiver output only; the integrated IMU tilt is section 3 (not supported). Commands follow the ComNav OEM Reference Manual Rev 1.8 (2019); the per-port form is by analogy. Rover only in RTK Everywhere. |
| `comnav_k802` "ComNav SinoGNSS K802 (Miniature OEM RTK Module)" | Both tiers: `DIY_GNSS_COMNAV` | Supported with caveat | Same driver and caveats as the K827/K922 row. Rover only in RTK Everywhere. |
| `bynav_m21_m22` "Bynav M21 / M22 (GNSS + Integrated MEMS INS Tilt)" | Both tiers: `DIY_GNSS_BYNAV` ("Bynav M10/M20/M21/M22, WitMotion WTRTK-M"): `INTERFACEMODE`, `LOG COMn ... ONTIME`, `HEADINGA`, `SAVECONFIG`, `SERIALCONFIG` (Bynav UG017 V2.1) | Supported with caveat | Receiver output only; the INS tilt is section 3 (not supported). Rover only in RTK Everywhere. |
| `zed_f9p` "u-blox ZED-F9P" | Full: `DIY_GNSS_ZED_F9P`, SparkFun ZED driver, auto-detected, rover and base. Lite: UBX-CFG-VALSET script over the UART (38400) | Supported with caveat | RTK Everywhere configures the ZED over I2C (the receiver setting's help says "needs I2C"), so wire SDA/SCL as well as the UART. |
| `lg290p` "Quectel LG290P" | Full: `DIY_GNSS_LG290P`, SparkFun LG290P driver, auto-detected, rover and base, IM19 tilt path. Lite: PQTM script (460800) | Supported | Set the receiver UART wired to the ESP32 (`diyGnssUart`, 2 or 3 on the Waveshare LG290P header). |
| `lc29h` "Quectel LC29H (LC29H(DA)/LC29H(BS))" | Both tiers: `DIY_GNSS_LC29H` ("Quectel LC29H (DA/EA/BA)"): `PAIR062` GGA/GSA/RMC, `PQTMCFGRCVRMODE,W,1`, `PQTMSAVEPAR` | Partial | The DA rover (and EA, BA) is covered. The base-station variant LC29H(BS) is not in the firmware's list, and RTK Everywhere's generic driver has no base mode; only RTK Lite's base mode, which forwards any RTCM the receiver outputs, could carry a BS module's corrections (untested). LC29H DA/EA/BA cannot output GST, non-EA parts use 2.8 V I/O, the EA defaults to 460800 baud, and the module is L1/L5 only. |
| `st_teseo_liv4f` "STMicroelectronics Teseo-LIV4F (Automotive RTK)" | Both tiers: `DIY_GNSS_TESEO` ("ST Teseo-LIV4F (DGNSS, not RTK)"): `PSTMSETPAR` CDB 201/228, `PSTMSAVEPAR` | Supported with caveat | The module has no on-module RTK engine: it gives sub-meter DGNSS from RTCM, not centimeter RTK, whatever the firmware does. The "Automotive RTK" label in the original overstates the part. Rover only in RTK Everywhere. |
| `cm260r` "Allystar / ICOE-Tec CM260R (TAU1302/TAU1312)" | Both tiers: `DIY_GNSS_CM260R` ("ICOE CM260R"), NMEA only, no setup commands | Supported with caveat | The maker is ICOE (Shanghai), not Allystar. Its "ICOE protocol" is not public, so nothing is sent: the receiver must already output NMEA at the right rate. Default baud is unverified (the firmware assumes 115200; set `diyGnssBaud`). Rover only in RTK Everywhere. |
| `navspark_nshp` "Navspark NS-HP-50 / NS-HP-GL" | Both tiers: `DIY_GNSS_NAVSPARK` ("NavSpark NS-HP-GL / NS-HP-5"), SkyTraq Venus 8 (AN0028) 0x64/0x02 NMEA interval frame with GST | Supported with caveat | L1 GPS/GLONASS RTK. The NS-HP-GL user guide puts RTCM input on RX2 at 57600 baud, while the firmware writes corrections to the receiver UART it reads NMEA from, so corrections from the MCU may not reach the receiver: bench-check. No product named NS-HP-50 was found; the firmware lists NavSpark's NS-HP-5 (described as a "$50 RTK capable GPS receiver"), whose manual was not retrieved. Rover only in RTK Everywhere. |

## 3. IMUs and tilt

Tilt output is spliced into GGA, GNS, RMC and GLL before NMEA leaves the MCU (`docs/TILT.md`). Low-cost
IMUs feed the ESP32 pole-tilt EKF (`PoleTiltEkf.h`); its 54 simulated cases pass with at most 17.3 mm
attitude-induced tip error, which is a simulation result, not a field result.

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| `im19` external IMU (`tilt.externalImuType`), `TILT_EXTERNAL_IM19` in the AI Studio `GNSS_Tilt_Integrated.h`, "IM19" in the GNSS notes | Full only: `DIY_IMU_IM19`, upstream SparkFun `Tilt.ino` path and IM19 library | Supported with caveat | Not in RTK Lite (needs the SparkFun IM19 library and PPS wiring). Wire it as on the Torch / Facet FP: receiver second UART to IM19 UART2, IM19 UART1 to the ESP32 IMU pins, PPS to the IM19. The upstream path expects 5 Hz GGA/RMC/GST from an LG290P or UM980. A UART IM19 and a UART LoRa module cannot both use the ESP32's spare UART (an EBYTE module can move to the receiver's radio UART instead). |
| `icm20948` external IMU, "ICM-20948" | Both tiers: `DIY_IMU_ICM20948` (I2C), register driver in `ImuI2c.h` | Supported with caveat | ICM-20948 I/O is 1.71-1.95 V: use a breakout with level shifting. Driver values come from datasheet DS-000189 Rev 1.3 and are unverified on hardware. Feeds the ESP32 EKF. |
| `bno085` external IMU, "BNO085" | Both tiers: `DIY_IMU_BNO08X_RVC` (UART-RVC, `ImuParsers.h`) and `DIY_IMU_BNO08X_I2C` (SH-2 over I2C, `ImuI2c.h`) | Supported with caveat | Bubble-level grade: about 1.5 degrees static error (`docs/TILT.md`). The I2C (SH-2) client needs an I2C bus that allows clock stretching and is unverified on hardware. |
| UM981 integrated IMU tilt: `um981` `hasOnboardIMU` / `tiltType: 'native_onboard_imu'`, `tilt.useOnboardImu`, `TILT_UM981_ONBOARD`, `$KSXT` | Both tiers: `DIY_IMU_GNSS_INTERNAL` ("Receiver internal tilt (UM981S)"): `CONFIG INS SLANTMEAS`, `CONFIG ANTENNADELTAHEN <pole>`, `SLANTSTATUSA 1`, `SLANTAPA ONCHANGED`, re-sent when SLANTAPA stops; the SLANTAPA tip position is spliced into NMEA | Supported with caveat | Works only with UM981S tilt firmware; a plain UM981 has a vehicle INS that aligns by driving, not pole tilt. The AI Studio commands and the `$KSXT` tilt parsing are replaced by the commands from Unicore's UM981S Tilt Compensation Instructions R1.1. The one-time `CONFIG IMUTOANT OFFSET` lever arm is not sent by the firmware. |
| ComNav K827 / K922 integrated IMU tilt: `commnav_k827_k922` `hasOnboardIMU`, `TILT_COMMNAV_K827_K922`, `$GNTLT` | None | Not supported | No public ComNav document gives IMU or tilt commands; the AI Studio strings (`SET IMU ENABLE`, `SET POLEHEIGHT`, `$GNTLT`) are in no ComNav manual retrieved. ComNav describes the K9 IMU as GNSS/INS fusion for outages. Alternative: an external IMU with the ESP32 EKF. |
| Bynav M21 / M22 integrated INS tilt: `bynav_m21_m22` `hasOnboardIMU`, `TILT_BYNAV_M21_M22`, `#INSPVA` | None | Not supported | Bynav UG017 documents a vehicle INS (`SETINSTRANSLATION`, `SETINSPROFILE`, `INSPVAA`) but no pole-tilt mode; the AI Studio strings (`ALIGNMENTMODE AUTOMATIC`, `INSCOMMAND ENABLE`, `SET POLEOFFSET`) are not in the manual. Alternative: an external IMU with the ESP32 EKF. |
| Quectel LG69T integrated IMU: `quectel_lg69t` `hasOnboardIMU`, `$PQTMTILT` | None | Not supported | The LG69T (AP) IMU is documented for dead reckoning and raw IMU output (`$PQTMSENMSG`), not pole tilt; no tilt output was found in the public specifications. Alternative: an external IMU with the ESP32 EKF. |
| `tilt.poleHeightMeters` (pole height, 0.50-3.00 m slider) | Both tiers: upstream `antennaHeight_mm` (tip to antenna reference point) plus `antennaPhaseCenter_mm` (ARP to phase center) | Supported | Lite: `AntennaHeight` and `AntennaPhaseCenter` in millimeters. |
| `tilt.leverArmX` / `leverArmY` / `leverArmZ` (antenna phase center lever arm offsets) | Vertical offset only: `antennaPhaseCenter_mm`; IMU orientation through `diyImuMountRoll/Pitch/Yaw` | Partial | The EKF and the UM981S path use one lever along the pole (`diyLeverM`). Horizontal X/Y offsets between IMU and antenna phase center are not modeled. |
| `tilt.maxTiltAngleDeg` (15-60 degree slider) | Both tiers: `diyTiltMaxDeg` (default 30), no correction above it | Supported | The EKF was simulated at 5, 15 and 25 degrees; validate at larger angles on hardware before relying on them. |
| `tilt.autoRockCalibration` ("Shake-to-Align / Auto Rock Initializer") | Both tiers: the EKF aligns yaw from RTK motion while the pole is rocked (hold still, rock, turn about 90 degrees, rock again); the UM981S uses its own rock procedure | Supported | Always on; there is no setting to turn it off. Restart with the "Restart tilt alignment" button or menu item. |

## 4. Displays

In RTK Everywhere, the SparkFun OLED screens and SSD1306 / SSD1315 128x64 panels use the upstream SparkFun
display UI (`Display.ino`); all other displays use `DiyDisplay.cpp` (U8g2 2.36.19, GFX Library for Arduino
1.5.0, GxEPD2 1.6.9, heltec-eink-modules 4.6.0, built-in HD44780 driver) with a text status screen and a
menu. RTK Lite has one status screen (U8g2, GFX Library for Arduino, GxEPD2, hd44780).

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| `none` "None / Headless / Using Onboard Display" (also board `displayType: 'none'`) | Both tiers: `DIY_DISPLAY_NONE` | Supported | Headless operation over Bluetooth, USB or Web Config. |
| `lcd1602_i2c` "1602 Character LCD with I2C Backpack (PCF8574)" (also the simulator's `lcd1602` "I2C Backpack" option) | Both tiers: `DIY_DISPLAY_LCD1602_I2C` (display 18). Full: built-in HD44780 driver; Lite: hd44780 1.3.2 `hd44780_I2Cexp` | Supported | I2C address 0x27 or 0x3F, or 0 for auto-detect. 16x2 text only (in RTK Lite, line 1 shows the fix and line 2 rotates the rest). Backpack detection is untested. |
| `lcd1602_parallel` "1602 Character LCD (Standard 4-Bit Parallel GPIO)" (also the simulator's `lcd1602` "4-Bit Parallel" option) | Full only: `DIY_DISPLAY_LCD1602_PARALLEL` (display 19); RS on the display DC pin, EN on the display CS pin, D4-D7 on `diyPinLcdD4..D7` | Supported with caveat | Not in RTK Lite. Uses six GPIOs. |
| `ssd1306_096_i2c` "0.96" OLED I2C 128x64 (SSD1306)" (also board `displayType: 'ssd1306_i2c'` on `esp32-c3-oled-12864`, `lilygo-lora32-v21`, `heltec-wifi-lora-32`, `lilygo-t-beam-supreme`; simulator `oled_128x64`; `ADDON_SCREEN_SSD1306_096_I2C`) | Both tiers: `DIY_DISPLAY_SSD1306_128X64` (display 3). Full: upstream SparkFun screens; Lite: U8g2 | Supported | I2C 0x3C or 0x3D, main or second I2C bus. The T-Beam Supreme panel is driven as an SH1106 (next row). |
| `sh1106_13_i2c` "1.3" OLED I2C 128x64 (SH1106)" (also `ADDON_SCREEN_SH1106_13_I2C`) | Both tiers: `DIY_DISPLAY_SH1106_128X64` (display 4), U8g2 | Supported | |
| `ssd1315_keypad_i2c` "SSD1315 0.96" OLED + 4x4 Keypad Board" (also `ADDON_SCREEN_SSD1315_KEYPAD`) | Display: both tiers, `DIY_DISPLAY_SSD1315_128X64` (display 7, driven as SSD1306). Keypad: full only, 4x4 GPIO matrix (section 6); full also reads a 4x4 keypad on a PCF8574 I2C backpack (`diyKeypadI2cAddr`, rows P0-P3, columns P4-P7) | Supported with caveat | The I2C keypad wiring of the AI Studio board is not documented; the firmware assumes the common PCF8574 layout. Not tried on hardware. |
| `oled_ec11_combo` "0.96" / 1.3" OLED + EC11 Rotary Encoder Module" (also `ADDON_SCREEN_OLED_EC11`) | Display: both tiers (display 3, 4 or 7). Encoder: full only (`diyPinEncA/B/Btn`, section 6) | Supported with caveat | The encoder works only in RTK Everywhere; RTK Lite has no menu. |
| `st7735s_18_spi` "1.8" Color TFT LCD SPI (ST7735S 128x160)" (also simulator `tft_18_color`; `ADDON_SCREEN_ST7735S_18_SPI`) | Both tiers: `DIY_DISPLAY_ST7735S_128X160` (display 14), GFX Library for Arduino | Supported | Text status screen, not the simulator's sky plot or C/N0 bars. |
| `st7789_24_spi` "2.4" IPS Color TFT LCD SPI (ST7789 240x320)" (also `ADDON_SCREEN_ST7789_24_SPI`) | Both tiers: `DIY_DISPLAY_ST7789_240X320` (display 10) | Supported | Set `diyDisplayInvert` for IPS panels. |
| `tft_ec11_combo` "1.8" / 2.4" TFT LCD + EC11 Rotary Encoder Module" (also `ADDON_SCREEN_TFT_EC11`) | Display: both tiers (display 14 or 10). Encoder: full only | Supported with caveat | The encoder works only in RTK Everywhere. |
| `eink_ssd1680` "1.54" / 2.9" E-Ink Paper Display (SSD1680 Driver)" (also simulator `epaper_ssd1680`; `ADDON_SCREEN_EINK_SSD1680`) | Both tiers: `DIY_DISPLAY_EPD_290_SSD1680` (display 17, 2.9-inch 128x296) and `DIY_DISPLAY_EPD_154_SSD1681` (display 16, 1.54-inch 200x200), GxEPD2 | Supported with caveat | 1.54-inch 200x200 panels use the SSD1681 controller, so pick display 16 for them. E-paper refreshes every 15 s (partial, full every 20th); ghosting and partial refresh are untested. |
| CYD onboard panel: board `displayType: 'tft_spi_touch'`, `displayResolution: '240x320 ILI9341'` on `cyd-esp32-2432s028` (also simulator `cyd_touch` "CYD 2.8"" and codeGenerator `HAS_SPI_TOUCH_DISPLAY`) | Full: `DIY_DISPLAY_ILI9341_240X320` (display 8), board default | Supported | Backlight GPIO21. |
| CYD 3.5-inch touchscreen (simulator `cyd_touch` label "CYD 2.8" / 3.5" Touchscreen") | Full: target `cyd-esp32-3248s035` (ESP32-3248S035R / C), `DIY_DISPLAY_ST7796_320X480` (display 21), XPT2046 (touch 1, R version) or `DIY_TOUCH_GT911` (touch 4, C version) | Supported with caveat | Pins from community sources (verified C), not a vendor schematic; touch calibration for the 3.5 in panel is approximate. Not tried on hardware. |
| ES3C28P onboard panel: `displayType: 'tft_spi_touch'`, `'240x320 ST7789 / ILI9341'` | Full: display 8 (ILI9341V, inverted), board default | Supported | |
| M5Stack onboard panel: `displayType: 'tft_spi_touch'`, `'320x240 Capacitive Touch'` (also simulator `m5stack_core` "320x240 LCD") | Full: `DIY_DISPLAY_ILI9342_320X240` (display 9), board default on CoreS3 and Core2 | Supported | Panel power and reset come from the AXP2101 / AXP192 setup (section 9). |
| Waveshare onboard panel: `displayType: 'st7789_spi'`, `'172x320 ST7789V'` | Lite (board default) and full: `DIY_DISPLAY_ST7789_172X320` (display 12, offsets 34/0) | Supported with caveat | The offsets on this panel are untested. |
| T-Display onboard panel: `displayType: 'st7789_spi'`, `'135x240 ST7789V'` | Full: `DIY_DISPLAY_ST7789_135X240` (display 11, offsets 52/40 and 53/40), board default | Supported | |
| Heltec Wireless Paper panel: `displayType: 'eink_spi'`, `'2.13" / 2.9" E-Ink'` | Full: `DIY_DISPLAY_EPD_213_HELTEC_V11` (display 20, V1.1 / V1.1.1 / V1.2 detected by heltec-eink-modules) or `DIY_DISPLAY_EPD_213_SSD1680` (display 15, V1.0 red tab) | Supported with caveat | Display 20 is full-tier only. The V1.0 panel needs display 15 chosen by hand. The Wireless Paper is a 2.13-inch board; 2.9-inch panels are display 17. |
| T-Echo panel: `displayType: 'eink_spi'`, `'1.54" E-Ink (200x200)'` | Lite: `DIY_DISPLAY_EPD_154_SSD1681` (display 16) on its own SPI bus, front light P1.11 | Supported | |

## 5. Touch

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| XPT2046 resistive touch on the CYD (`hasTouch` on `cyd-esp32-2432s028`, "XPT2046 resistive touch", `touchCs` / `touchIrq` pins, `HAS_SPI_TOUCH_SCREEN`, codeGenerator "ILI9341 + XPT2046") | Full only: `DIY_TOUCH_XPT2046` (touch 1), SPI or bit-banged when no SPI host is free | Supported with caveat | Not in RTK Lite. The calibration (x 300-3900, y 3700-200) is fixed for the CYD 240x320 panel; other XPT2046 panels may read off. |
| ES3C28P touch (`hasTouch`, "capacitive/resistive touch") | Full only: `DIY_TOUCH_FT6336` (touch 2), FT6336G at 0x38 on I2C 16/15, IRQ 17, reset 18 | Supported with caveat | The profile follows the lcdwiki documentation for the capacitive FT6336G; no resistive-touch variant is profiled. |
| M5Stack CoreS3 / Core2 capacitive touch (`hasTouch`, "2.0" capacitive touch screen") | Full only: `DIY_TOUCH_FT6336`, FT6336U on the internal (second) I2C bus | Supported | |
| M5Stack Core2 touch keys (simulator `m5stack_core` "320x240 LCD + 3 Touch Keys") | Full: the touch area is read as screen taps | Partial | The three keys below the Core2 screen have no functions of their own: a touch there counts as a tap on the bottom row. |
| T-Echo capacitive touch key (`hasTouch` on `lilygo-t-echo`, "capacitive touch key") | Lite: buttons are active low with internal pull-ups; the T-Echo default pins set only button 1 (P1.10) | Partial | The touch key (P0.11, listed as button 2 in `tools/boards.json`) is not configured in `LiteBoards.h`, and sources disagree on its active level (README: high; Meshtastic: low). It may need a code change, not only a pin setting. |
| Touch UI (`features.enableTouchUI`, `ENABLE_TOUCH_UI`, the CYD touch simulator) | Full only: tap opens the menu, tap a row to select, tap with the screen off wakes it | Supported with caveat | Not in RTK Lite. The screen is a text status and menu, not the simulator's graphical layout. |

## 6. Buttons, switch functions, encoder, keypad

RTK Everywhere reads up to four function buttons (`diyPinBtn0-3`, `diyBtnFunc0-3`) plus the upstream mode
button. Each input is active low with the internal pull-up, debounced 30 ms; a press shorter than 0.8 s and
a hold of 0.8 s are separate events. RTK Lite reads two buttons (button 1 press and 2 s hold, button 2 press).
The original allowed any number of switches with per-switch pole, action, contact, pull and debounce
settings.

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| `power_sleep` "Power / Deep-Sleep Toggle" | `DIY_BTN_POWER_SLEEP`. Full: hold = power off (SD closed, receiver standby, PMIC off, ESP32-S3 deep sleep waking on button 1), press = screen on/off. Lite: power off on nRF52840 only | Supported with caveat | On a classic ESP32 the deep-sleep code does not fit next to RTK Everywhere: the unit halts and the board switch must remove power. The original's 500 ms power-on hold is not implemented (power-on is a wake from deep sleep). |
| `gnss_mode_switch` "Switch GNSS Mode (Rover ↔ Base)" | Both tiers: `DIY_BTN_GNSS_MODE_SWITCH`, toggles rover and base (Lite saves and restarts) | Supported | Base mode needs a receiver the firmware can configure as a base (section 2). |
| `comms_mode_switch` "Cycle Comms Mode (WiFi → LoRa → ESP-NOW → BT)" | Both tiers: `DIY_BTN_COMMS_MODE_SWITCH`, cycles Bluetooth SPP / BLE / both (ESP32-S3: BLE only) | Partial | Cycles Bluetooth modes, not the correction transport (Wi-Fi, LoRa, ESP-NOW, Bluetooth) the original described. Correction sources are chosen by the upstream correction priority list. |
| `bt_pairing` "Enter Bluetooth Pairing Mode" | Both tiers: `DIY_BTN_BT_PAIRING`, restarts Bluetooth so a new phone can pair | Supported with caveat | No dedicated fast-blink pairing LED pattern. |
| `firmware_update_mode` "Enter Firmware Update Mode (ESP32 / GNSS)" | `DIY_BTN_FIRMWARE_UPDATE`. Full: checks the release feed over Wi-Fi, or opens Web Config for upload. Lite: UF2 bootloader on RP2040 and nRF52840, message only on ESP32 | Partial | Updates the MCU only. The button does not bridge USB to the receiver for vendor firmware updates (upstream offers receiver pass-through from the serial menu, not from a button). |
| `menu_next` "Menu Navigation: Next / Down" | Full: `DIY_BTN_MENU_NEXT`; with a single menu button, a press moves and a hold selects | Supported with caveat | RTK Everywhere only; RTK Lite has one screen and ignores menu buttons. |
| `menu_prev` "Menu Navigation: Previous / Up" | Full: `DIY_BTN_MENU_PREV` | Supported with caveat | RTK Everywhere only. |
| `menu_select` "Menu Navigation: Select / Enter" | Full: `DIY_BTN_MENU_SELECT` (hold = back) | Supported with caveat | RTK Everywhere only. The menu runs actions; it does not edit setting values. |
| `menu_back` "Menu Navigation: Back / Exit" | Full: `DIY_BTN_MENU_BACK` | Supported with caveat | RTK Everywhere only. |
| `mark_waypoint` "Log / Mark Waypoint (Survey Stakeout)" | Both tiers: `DIY_BTN_MARK_WAYPOINT`. Full: appends to `/waypoints.csv` on the microSD and prints to serial. Lite: message with the position | Supported with caveat | No beep (no buzzer support, section 10). The full-tier CSV records the antenna position from the receiver driver, labeled when the tilt-corrected tip is in the NMEA. |
| `zero_tilt_imu` "Zero IMU / Calibrate Tilt Sensor" | Both tiers: `DIY_BTN_ZERO_TILT_IMU`, restarts tilt alignment (hold still, then rock) | Supported | A 6-position accelerometer calibration is in the serial System menu (full). |
| `toggle_wifi_ap` "Toggle Wi-Fi AP Hotspot (Web GUI)" | Both tiers: `DIY_BTN_TOGGLE_WIFI_AP`. Full: enters or leaves Web Config (Wi-Fi AP). Lite: Wi-Fi on/off | Supported with caveat | In RTK Everywhere this switches the unit into Web Config mode rather than only switching the radio. |
| `display_backlight` "Display Backlight On/Off (Power Save)" | Both tiers: `DIY_BTN_DISPLAY_BACKLIGHT` (backlight pin, PMIC backlight rail, or OLED power) | Supported | |
| `base_restart_survey` "Base Station: Restart Survey-In" | `DIY_BTN_BASE_RESTART_SURVEY`. Full: restarts base mode (new survey-in). Lite: re-sends `GnssBaseCmds` | Supported | Needs a receiver the firmware can run as a base. |
| `spst` "SPST (Single-Pole Single-Throw) - 2 Pins" | One GPIO per button to ground | Supported | Up to four function buttons plus the mode button (full), two buttons (Lite). |
| `spdt` "SPDT (Single-Pole Double-Throw) - 3 Pins" | One GPIO per button; the second throw (`gpio2`) is not read | Supported with caveat | Wire the common to ground and one throw to the GPIO (a latching or momentary input); the second throw is not read. |
| `dpdt` "DPDT (Double-Pole Double-Throw) - 6 Pins" | One GPIO per button; `gpio2`-`gpio4` are not read | Supported with caveat | One pole and throw is read; the second pole can switch other circuits (the original's antenna or LNA power example) without firmware. |
| `momentary` "Momentary (Spring Return)" | Press and hold events | Supported | |
| `latching` "Latching / Maintained (Stay in Position)" | Full: `diyBtnLatchMask` (bit per button) makes the position the command: Rover/Base on = Base, Wi-Fi AP on = Web Config, screen on = off; other functions fire when switched on | Supported | Set the button's bit in `diyBtnLatchMask`. RTK Lite reads presses only. |
| `normally_open` "Normally Open (NO) - Standard Default" | Active-low inputs | Supported | |
| `normally_closed` "Normally Closed (NC)" | Full: `diyBtnActiveHighMask` (bit per button): a normally-closed switch to ground reads HIGH when pressed | Supported | Set the button's bit in the active-high mask. |
| `pullup` "INPUT_PULLUP (Active LOW)" | Internal pull-up on every button input | Supported | |
| `pulldown` "INPUT_PULLDOWN (Active HIGH)" | Full: `diyBtnPullDownMask` (internal pull-down) with `diyBtnActiveHighMask` | Supported | For switches to 3.3 V. |
| `external` "External Resistor" | Works for active-low wiring with an external pull-up (the internal pull-up stays on) | Supported with caveat | Required on input-only GPIO34-39 of a classic ESP32, which have no internal pull-up (for example GPIO35 on the T-Display). |
| `debounceMs` (per-switch debounce) | Fixed 30 ms | Supported with caveat | `diyBtnDebounceMs` (default 30 ms) applies to all four buttons, not per switch. |
| `push_button` "Push Button (Panel Mount)" | Momentary input | Supported | |
| `tactile` "Tactile Micro-Switch" | Momentary input | Supported | |
| `toggle` "Toggle Switch (Bat Handle)" | Full: `diyBtnLatchMask` (bit per button) makes the position the command: Rover/Base on = Base, Wi-Fi AP on = Web Config, screen on = off; other functions fire when switched on | Supported | Latching input (`diyBtnLatchMask`), see `latching`. |
| `rocker` "Rocker Switch" | Full: `diyBtnLatchMask` (bit per button) makes the position the command: Rover/Base on = Base, Wi-Fi AP on = Web Config, screen on = off; other functions fire when switched on | Supported | Latching input (`diyBtnLatchMask`), see `latching`. |
| `slide` "Slide Switch" | Full: `diyBtnLatchMask` (bit per button) makes the position the command: Rover/Base on = Base, Wi-Fi AP on = Web Config, screen on = off; other functions fire when switched on | Supported | Latching input (`diyBtnLatchMask`), see `latching`. |
| `rotary` "Rotary Selector Switch" | Each position can drive one button input | Supported with caveat | Wire up to four positions to buttons 1-4 as latching inputs; each position fires its function when selected. |
| `reed` "Magnetic Reed Switch" | Momentary input (NO contact) | Supported | |
| `key` "Key Lock Switch" | Full: `diyBtnLatchMask` (bit per button) makes the position the command: Rover/Base on = Base, Wi-Fi AP on = Web Config, screen on = off; other functions fire when switched on | Supported | Latching input (`diyBtnLatchMask`), see `latching`. |
| EC11 rotary encoder (`hasEncoder`, pins `ec11A` "EC11 Rotary Dial A (CLK)", `ec11B` "EC11 Rotary Dial B (DT)", `ec11Btn` "EC11 Rotary Switch (SW)", `HAS_EC11_ROTARY_ENCODER`) | Full only: `diyPinEncA`, `diyPinEncB`, `diyPinEncBtn`; quadrature decoded in interrupts, four transitions per detent; turn = move, push = select, long push = back | Supported with caveat | Not in RTK Lite. Navigates the action menu; the original's uses such as adjusting pole height in 1 cm steps are not menu items. |
| 4x4 matrix keypad (`hasKeypad`, "4x4 tactile matrix keypad (16 keys)") | Full only: `diyPinKeyR0-3`, `diyPinKeyC0-3`; 2/A up, 8/B down, 5/#/D select, */C back, 1-9 jump to a menu item | Partial | Menu navigation only: no numeric entry of coordinates, Wi-Fi or NTRIP passwords, which the original named as its use. GPIO matrix only (see `ssd1315_keypad_i2c`). Not in RTK Lite. |

## 7. LEDs, LED functions, LED strips

RTK Everywhere drives up to four LEDs with functions (`diyPinLed0-3`, `diyLedFunc0-3`), the upstream status LED
and one addressable strip. RTK Lite drives one status LED with a function and one NeoPixel. Blink patterns are
fixed by the LED function: on, slow blink (1 Hz), fast blink (4 Hz) or off.

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| `discrete_single` "Standard Single-Color LED" | Full: four LED outputs with functions plus the status LED. Lite: one status LED | Supported | Series resistor as in the wiring guide. |
| `rgb_discrete` "RGB 4-Pin LED (Common Cathode/Anode)" (also `RESISTOR_GUIDELINES.rgb_discrete`, the "4-Pin RGB Status LED" preset, the CYD "RGB LED") | Each color channel can be its own LED output with its own function | Partial | No color mixing on one RGB LED (for example one LED showing green for fixed and orange for float). The CYD RGB LED is set up as three single-color LEDs. Use one resistor per channel. |
| `addressable_strip` "WS2812B / NeoPixel Digital Strip" (also `stripPixelCount`, the "WS2812B NeoPixel Status Ring (8 Pixels)" preset, `HAS_WS2812B_STRIP`) | Full: `diyStripType`, `diyPinStripData`, `diyStripCount`; pixel 1 RTK fix, 2 Bluetooth, 3 corrections, 4 battery, 5 tilt, 6 base. Lite: one NeoPixel showing fix state | Supported with caveat | Pixels beyond the sixth stay dark. Brightness is fixed in RTK Everywhere (24 of 255); RTK Lite has a brightness setting. RTK Everywhere sends WS2812 data by CPU cycle counting with interrupts off (about 30 us per pixel), so keep strips short. |
| `single_color_strip` "12V / 5V MOSFET Driven LED Strip" (also `RESISTOR_GUIDELINES.single_color_strip`: logic-level N-MOSFET IRLZ44N or AO3400, 100 ohm gate resistor, 10k pull-down) | Any LED output can drive the MOSFET gate on/off | Supported with caveat | On/off and blink only; no PWM dimming. Never wire the strip directly to an MCU pin. |
| `red` "Red (Vf ≈ 1.9V)" (also `RESISTOR_GUIDELINES.red`: 220 ohm at 3.3 V) | LED outputs switch the GPIO; color is the part choice | Supported | |
| `green` "Green (Vf ≈ 3.0V)" (also `RESISTOR_GUIDELINES.green`: 150 ohm) | As red | Supported | |
| `blue` "Blue (Vf ≈ 3.1V)" (also `RESISTOR_GUIDELINES.blue`, blue / white guide: 100 ohm) | As red | Supported | |
| `yellow` "Yellow (Vf ≈ 2.0V)" | As red | Supported | |
| `amber` "Amber / Orange (Vf ≈ 2.0V)" | As red | Supported | |
| `white` "White (Vf ≈ 3.2V)" | As red | Supported | |
| `rgb_multi` "RGB Multicolor" | Strip / NeoPixel colors set by the firmware per state | Supported with caveat | Colors are fixed (for example green = RTK fixed, orange = float); they are not user-selectable. |
| `power_battery` "Power & Battery / Charging Status" | Both tiers: `DIY_LED_POWER_BATTERY`. Full: on, slow blink below 25 %, fast blink below 10 %. Lite: blinks below 20 % | Supported with caveat | No "charging in progress" blink. |
| `bt_status` "Bluetooth Connection Status" | Both tiers: `DIY_LED_BT_STATUS`, on when connected, blinking while waiting | Supported with caveat | No separate pairing-mode pattern. |
| `rtk_fix_status` "RTK Fix Precision Status" | Both tiers: `DIY_LED_RTK_FIX_STATUS`, on = RTK fixed, blinking = float or other fix, off = no fix | Supported | RTK Everywhere: slow blink = float, fast blink = 3D fix. RTK Lite: fast blink = float, short flash = other fix. |
| `ntrip_corr_status` "NTRIP / Correction Data Status" | Both tiers: `DIY_LED_NTRIP_CORR_STATUS`, on while RTCM arrived in the last 5 s (Lite also flashes while connected without data) | Supported with caveat | No "caster connection lost" double blink. |
| `gnss_mode` "GNSS Mode (Rover vs Base Indicator)" | Both tiers: `DIY_LED_GNSS_MODE`, on in base mode | Supported with caveat | No survey-in blink. |
| `base_caster_status` "Base Correction Server / Radio TX" | Both tiers: `DIY_LED_BASE_CASTER_STATUS`. Full: on while an NTRIP server or caster or the LoRa link is sending in base mode. Lite: flash per LoRa packet | Supported with caveat | No hardware-fault blink. |
| `sd_logging` "MicroSD Raw Logging Active" | Full only: `DIY_LED_SD_LOGGING`, on while logging | Supported with caveat | RTK Lite has no SD logging. No error blink for a missing card. |
| `wifi_status` "Wi-Fi AP / Station Link Status" | Both tiers: `DIY_LED_WIFI_STATUS`, on when connected, slow blink in Web Config mode (full) or while connecting (Lite) | Supported | |
| `custom` (LED function) | Both tiers: `DIY_LED_CUSTOM_HEARTBEAT`, a fixed heartbeat blink | Partial | No user-defined LED behavior; the slot is a heartbeat. |
| `solid` (blink pattern) | Pattern "on", chosen by the LED function | Supported with caveat | Patterns are not assignable per LED or per state. |
| `slow_blink` (blink pattern) | Pattern "slow blink" (1 Hz) | Supported with caveat | As `solid`. |
| `fast_blink` (blink pattern) | Pattern "fast blink" (4 Hz) | Supported with caveat | As `solid`. |
| `pulse_heartbeat` (blink pattern) | Heartbeat LED function only (blink, not a fading pulse) | Partial | No pulse waveform and not assignable. |
| `off` (blink pattern) | Pattern "off" | Supported with caveat | As `solid`. |
| `ws2812b` strip protocol (also `RESISTOR_GUIDELINES.ws2812b`: 330-470 ohm data resistor, 1000 uF capacitor, 74AHCT125 level shifter) | Full: `DIY_STRIP_WS2812B`. Lite: Adafruit NeoPixel, GRB 800 kHz | Supported | The wiring advice needs no firmware. |
| `sk6812` strip protocol | Full: `DIY_STRIP_SK6812`, same 3-byte GRB timing as WS2812B. Lite: as NeoPixel | Supported with caveat | RGBW SK6812 parts (4 bytes per pixel) are not handled. |
| `apa102` strip protocol | Full only: `DIY_STRIP_APA102`, Adafruit DotStar on `diyPinStripData` and `diyPinStripClk` | Supported with caveat | Not in RTK Lite. |
| `activeHigh` (LED polarity) | Full: `diyLedActiveLowMask`, `diyStatusLedActiveLow`. Lite: `StatusLedActiveLow` | Supported | |
| `onboard_led` "Onboard Development Board LED (e.g. CYD RGB, ESP32 GPIO 2)" (also board `ledStatus`, `statusLed`, `PIN_STATUS_LED_DEFAULT`) | Board defaults in `tools/boards.json` (status LED and LED pins per board) | Supported | Several AI Studio LED pins were wrong (for example the S3 Super Mini LED on the I2C SDA pin) and were replaced from board documents. |

## 8. LoRa and other radios

Both tiers share one LoRa packet format, so an RTK Lite unit and an RTK Everywhere unit can share a link.
Defaults: 915.0 MHz, SF7, 250 kHz, CR 4/5, 10 dBm, sync word 0x12. A dual-band MSM4 stream
plus 1005 (about 644 bytes per second) fits at SF7 with 250 or 500 kHz bandwidth. The firmware does not hop
channels or listen before talk; the 10 dBm default is a bench value above the US Part 15 §15.249 limit for a
fixed single-channel link (see `docs/RTK_LITE.md`, legal notes). The SPI links and EBYTE / REYAX framing are
untested on hardware.

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| `sx1262` "Semtech SX1262 SPI Transceiver (Waveshare / EBYTE E22-SPI)" (also `ADDON_LORA_SX1262_SPI`, the SX1262 on `heltec-wifi-lora-32`, `heltec-wireless-paper`, `lilygo-t-beam-supreme`, `lilygo-t-echo`) | Both tiers: `DIY_LORA_SX1262`, RadioLib 7.8.1; DIO2 as RF switch, optional TCXO on DIO3 (`diyLoraTcxoV`) | Supported with caveat | Board TCXO voltages (1.8 V) come from Meshtastic. Link untested. |
| `sx1276_sx1278` "Semtech SX1276 / SX1278 (HopeRF RFM95W / Ra-02)" (also `ADDON_LORA_SX1276_SX1278_SPI`, the SX1276 on `lilygo-lora32-v21`) | Both tiers: `DIY_LORA_SX1276`, RadioLib; DIO0 on the DIO1 pin setting, DIO1 on the BUSY pin setting | Supported with caveat | Power 2-17 dBm. Link untested. |
| `ebyte_e22_uart` "EBYTE E22 UART Wireless Data Transceiver" (also `ADDON_LORA_EBYTE_E22_UART`) | Both tiers: `DIY_LORA_EBYTE_E22`, transparent mode; M0/M1 pins; configuration frame written at start-up; full tier can also wire the module to the receiver's radio UART (`diyLoraUartOnGnss`) | Supported with caveat | The configuration register values are composed from the manual tables (read back `C1 00 09` to check). The original's AUX pin is not used. In RTK Everywhere a UART module and a UART IMU cannot both use the ESP32's spare UART. |
| `ebyte_e32_uart` "EBYTE E32 UART 100mW / 1W Module" (also `ADDON_LORA_EBYTE_E32_UART`) | Both tiers: `DIY_LORA_EBYTE_E32` | Supported with caveat | The E32 carries 58-byte packets at up to 19.2 kbps air rate: not enough for dual-band RTCM. AUX pin not used. |
| `reyax_rylr998_uart` "REYAX RYLR998 / RYLR896 UART LoRa Module" (also `ADDON_LORA_REYAX_RYLR998_UART`) | Both tiers: `DIY_LORA_REYAX_RYLR`, AT commands, base64 payload of up to 180 raw bytes, waits for `+OK` | Supported with caveat | Base64 and per-packet overhead mean dual-band RTCM does not fit at 1 Hz. |
| LoRa RTCM link: `lora_radio` (rover correction source and base broadcast), `baseConfig.loraBroadcastEnabled`, `loraFrequencyMhz`, `frequencyMhz`, `powerDbm`, `features.enableLoRa`, `ENABLE_LORA_RADIO` | Full: `DiyLora.ino`, correction source `CORR_RADIO_LORA`, settings `diyLoraEnable`, `diyLoraFreqMhz`, `diyLoraPowerDbm`, SF, bandwidth, coding rate, sync word, duty-cycle limit. Lite: `LiteLora.cpp` | Supported with caveat | The base sends its receiver's RTCM, so in RTK Everywhere the base receiver must be one the firmware can run as a base (LG290P, UM980 family, ZED, mosaic-X5). No channel hopping; check the band rules for your country. |
| ESP-NOW link: `esp_now` (rover correction source and base broadcast), `baseConfig.espNowBroadcastEnabled`, `features.enableEspNow`, `espNowChannel` | Full only: upstream ESP-NOW (`COMPILE_ESPNOW`), correction source `CORR_ESPNOW` | Supported with caveat | Not in RTK Lite. |
| External serial radio: `serial_radio` (rover correction source) | Full: `diyGnssRadioUart` (receiver UART wired to a radio) for the LG290P, UM980, ZED and mosaic-X5 drivers ("External radio" correction source, `CORR_RADIO_EXT`); EBYTE modules can be wired the same way | Supported with caveat | The radio connects to the receiver, not the MCU. With RTK Lite (or a generic receiver), a radio wired to the receiver's second UART can feed it directly if the receiver accepts RTCM on that UART; the firmware takes no part. |
| Corrections from the phone over Bluetooth: `bt_bridge` (rover correction source) | Both tiers: RTCM from the phone app goes into the receiver (full: correction source `CORR_BLUETOOTH`) | Supported | |
| `classic_spp` Bluetooth mode (also data collector output `bluetooth_spp`, `COMPILE_BT_CLASSIC_SPP`) | Full: `bluetoothRadioType` SPP on classic ESP32 boards. Lite: `BtMode=2` on the classic ESP32 and Pico W / Pico 2 W, or an external module on a plain Pico | Supported with caveat | ESP32-S3, C3, C6 and nRF52840 have no Bluetooth Classic, so those boards use BLE. |
| `ble_only` Bluetooth mode (also data collector output `ble`, `COMPILE_BLE_ONLY`, Nordic UART Service UUIDs, the AI Studio `BLE_UART_Bridge.h`) | Full: BLE with the Nordic UART Service (same UUIDs). Lite: `BtMode=1` (Bluedroid, Bluefruit or BTstack) | Supported | BLE throughput and reconnection are untested. |
| `ble_and_spp` Bluetooth mode | Full: SPP and BLE together on classic ESP32 boards. Lite: `BtMode=3` on the classic ESP32 only | Supported with caveat | Pico W and Pico 2 W run BLE or SPP, not both. Not available on BLE-only chips. |
| `wifi_only` Bluetooth mode (Bluetooth off) | Full: `bluetoothRadioType` off. Lite: `BtMode=0` | Supported | |

## 9. Power, battery, charger

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| Battery voltage ADC: board `batteryAdcPin` (also `pin_battery_adc` and `PIN_BATTERY_ADC_DEFAULT` in `Board_Profiles.h`) | Full: `diyPinBatteryAdc`, `diyBatteryDividerRatio`, `diyPinBatteryEnable` with polarity. Lite: `PinBatteryAdc`, `BatteryDividerRatio`. Board defaults in `tools/boards.json` | Supported with caveat | Several AI Studio ADC pins were wrong or point at boards without a divider (XIAO ESP32-S3, XIAO ESP32-C6, ESP32 Lite): those need a user-added divider. On the Heltec Wireless Paper the ADC2 pin reads only while Wi-Fi is off. Single-cell LiPo percentage from a voltage table. |
| On-board LiPo charging and battery management: board `hasBatteryMgmt` (13 boards) | Charging is done by the board hardware. Battery level from the ADC divider, a MAX17048 fuel gauge (`diyFuelGauge`) or the PMIC; charging state from a charger STAT pin where one exists (`diyPinChargerStat`, Lite `PinChargerStat`) | Supported with caveat | Older Feathers with an LC709203F gauge are not read. Boards without a STAT pin give no charging indication. |
| TP4056 charger (`esp32-lite` notes "built-in TP4056 lithium battery charging circuit") | No firmware needed for charging; battery reading through the ADC | Supported with caveat | The Wemos LOLIN32 Lite schematic shows a TP4054 with no STAT pin and no divider: add 100k/100k from BAT to GPIO34. |
| AXP2101 PMIC ("AXP2101 PMIC" on `lilygo-t-beam-supreme`, "AXP2101 power gauge" in the catalog combos) | Full: `DIY_POWER_TBEAM_SUPREME` (power type 5): ALDO1-4 and BLDO1-2 at 3.3 V for GNSS, LoRa, OLED and SD; battery percentage from the fuel-gauge register; software power off | Supported | The same chip is handled on the M5Stack CoreS3 and Core2 v1.1. |
| 18650 battery holder (`lilygo-t-beam-supreme` name and notes, "Swappable 18650" combo) | Battery state from the AXP2101 | Supported | The holder itself needs no firmware. |
| M5Stack built-in battery (`m5stack-cores3` notes "built-in battery") | Full: `DIY_POWER_M5_CORES3` (AXP2101 + AW9523B) and `DIY_POWER_M5_CORE2` (AXP192 on v1.0, AXP2101 on v1.1, detected at boot); battery voltage or percentage from the PMIC; software power off | Supported | |

## 10. Other accessories

| Original AI Studio item | Firmware support | Status | Notes |
|---|---|---|---|
| microSD over SPI: `MicroSdConfig.mode: 'spi'` "Standard SPI (Universal)", board `hasMicroSD`, `sdCs`, `features.enableSdLogging` (also `pin_sd_cs` in `Board_Profiles.h`) | Full: `diyPinSdCs`, `diyPinSpiSck/Mosi/Miso`, upstream SD logging; SPI bus shared with display, touch and LoRa when pins match | Supported with caveat | RTK Everywhere only; RTK Lite has no SD logging. On the CoreS3 the SD cannot be used with the LCD (section 1). |
| `sdmmc_1bit` "ESP32 SDMMC 1-Bit" | Full: a slot wired for SDMMC runs in SD SPI mode on the same wires (CLK = SCK, CMD = MOSI, D0 = MISO, D3 = CS), as the SD specification allows; set on the ES3C28P | Supported with caveat | Needs DAT3 on a GPIO (true on the ES3C28P). SPI mode is slower than SDMMC but enough for NMEA / RTCM logging. Not tried on hardware. |
| `sdmmc_4bit` "ESP32 SDMMC 4-Bit (High Speed)" | Full: same SPI-mode use of the slot (D1 / D2 unused) | Partial | Works as a card slot, but not at 4-bit SDMMC speed. |
| microSD card-detect pin: `MicroSdConfig.pins.cd` "Card Detect (CD) Pin", `PIN_SD_CD`, pin "MicroSD Card Detect" | Full: `diyPinSdCd`, `diySdCdActiveHigh` | Supported | Feeds the upstream card-detect logic (`present.microSdCardDetectLow/High`). |
| Speaker, audio and beep (CYD "audio", M5Stack "speaker", the "with beep" waypoint button) | Full: `diyPinBeeper` drives a passive buzzer or speaker amplifier with the upstream beeps (`tone()`): CYD 2.8 / 3.5 GPIO26 by default | Supported with caveat | Beeps for tilt, fix and button events as on the SparkFun Torch; no audio files. The M5Stack speakers sit behind an I2S amplifier and are not driven. |
| Real-time clock chip (M5Stack "RTC") | None | Not supported | Time comes from the GNSS receiver; the M5Stack RTC chip is not read or set. |
| Qwiic / STEMMA QT / Grove I2C connectors (Feather "Stemma QT / Qwiic I2C connector", M5Stack "Grove ports") | Main I2C pins ("I2C SDA (Qwiic / Grove / StemmaQT)"), second I2C bus, Feather STEMMA QT power on GPIO7 | Supported | The LOLIN S3 Pro connector uses a different pin order (section 1). |

## Count

Computed from the tables above with a short script (one row = one original item; a row that cites
several identifiers for the same part counts once).

| Category | Original items | Supported | Supported with caveat | Partial | Not supported |
|---|---|---|---|---|---|
| Microcontroller boards | 23 | 5 | 16 | 2 | 0 |
| GNSS receivers | 15 | 2 | 12 | 1 | 0 |
| IMUs and tilt | 11 | 3 | 4 | 1 | 3 |
| Displays | 19 | 11 | 8 | 0 | 0 |
| Touch | 6 | 1 | 3 | 2 | 0 |
| Buttons, switch functions, encoder, keypad | 35 | 18 | 14 | 3 | 0 |
| LEDs, LED functions, LED strips | 30 | 12 | 15 | 3 | 0 |
| LoRa and other radios | 13 | 3 | 10 | 0 | 0 |
| Power, battery, charger | 6 | 3 | 3 | 0 | 0 |
| Other accessories | 7 | 2 | 3 | 1 | 1 |
| **Total** | **165** | **60** | **88** | **13** | **4** |

Items still marked Partial or Not supported, in short:

- Boards (Partial): Waveshare ESP32-C6-LCD-1.47 (TF slot unused in RTK Lite), M5Stack CoreS3 (its microSD shares GPIO35 with the LCD DC line and is off by default; the Core2 microSD works).
- GNSS (Partial): Quectel LC29H, because the LC29H(BS) base variant is not covered.
- IMUs and tilt: the built-in tilt of the ComNav K827 / K922, Bynav M21 / M22 and Quectel LG69T is not supported, because no vendor document describes a pole-tilt mode. These receivers still get tilt through an external IMU and the ESP32 filter. Horizontal lever-arm offsets are Partial.
- Touch (Partial): M5Stack Core2 touch keys (read as taps on the bottom row), T-Echo touch key.
- Buttons (Partial): the comms-mode switch cycles Bluetooth modes rather than correction transports; the firmware-update switch updates the ESP32, not the receiver; the 4x4 keypad navigates the menu but does not enter numbers.
- LEDs (Partial): discrete RGB color mixing, the `custom` LED function, the `pulse_heartbeat` pattern.
- Other accessories: 4-bit SDMMC speed (slots work in SPI mode) is Partial; the M5Stack RTC chip is not used (time comes from GNSS).

Updated the same day after the second round's follow-up work: the 3.5 in CYD, normally-closed and pull-down inputs, latching switches, debounce setting, card-detect pin, beeper, PCF8574 keypad and SDMMC slots in SPI mode moved from Partial / Not supported to Supported (with caveats where noted).

## Added beyond the original list

Supported now, not in the AI Studio list:

- **Boards (full):** SparkFun BlueSMiRF v2 (`sparkfun-bluesmirf-v2`), ESP32-WROVER 16 MB DevKit
  (`esp32-wrover-devkit-16mb`), ESP32-S3-DevKitC-1 N16R8 (`esp32-s3-devkitc-1`), LilyGO T-Display-S3
  (`lilygo-t-display-s3`), a separate M5Stack Core2 profile (`m5stack-core2`; the original named the Core2
  only inside the CoreS3 entry), and the stock SparkFun RTK hardware build (`sparkfun-rtk` in
  `tools/targets.txt`).
- **Boards (Lite):** ESP32-C3 SuperMini (`esp32-c3-supermini`), Raspberry Pi Pico W
  (`raspberry-pi-pico-w`), and an RTK Lite build for the classic ESP32 DevKitC (`esp32-devkitc`).
- **GNSS:** auto-detection (LG290P, ZED-F9P / X20P, UM98x); Quectel LG580P / LG680P (LG290P family);
  Unicore UM981S / UM982 / UM960 (UM980 family); u-blox ZED-X20P; Septentrio mosaic-X5 (on builds that keep
  it); Bynav M10 / M20 and WitMotion WTRTK-M10 / M20; ComNav K803 and K9xx; Allystar TAU1312 / TAU1201;
  SkyTraq PX1172RH; Quectel LC29H EA / BA; NavSpark NS-HP-5; "Other NMEA receiver" (no configuration); a
  receiver radio UART setting (`diyGnssRadioUart`); in RTK Lite, receiver baud detection and user rover /
  base command lists (`GnssRoverCmds`, `GnssBaseCmds`).
- **IMUs and tilt:** Hipnuc CH010 / CH040 / HI12 / HI13, WitMotion HWT901B / WT901C / WT61, Yesense YIS130 /
  YIS100 (experimental), ST ISM330DHCX / ASM330LHHX / LSM6DSOX, ST LSM6DSV16X, TDK ICM-42688-P, MPU-6050 /
  MPU-6500 / MPU-9250, BNO086; the ESP32 pole-tilt EKF (`PoleTiltEkf.h`); heading source (GNSS motion or
  dual-antenna receiver); IMU mount roll / pitch / yaw; 6-position accelerometer calibration (bias and
  scale); walking-heading minimum speed.
- **Displays:** SparkFun OLED 128x64 and 64x48 screens (upstream UI), SSD1306 72x40 (0.42-inch) and
  128x32 (0.91-inch), ST7789 170x320 8-bit parallel TFT (T-Display-S3); display rotation, color inversion,
  backlight polarity and a second I2C bus for onboard displays.
- **Touch:** CST816 capacitive (T-Display-S3 touch version).
- **Buttons:** single-menu-button mode (press moves, hold selects), separate press and hold events, and
  wake from deep sleep on button 1 (ESP32-S3).
- **LEDs:** a tilt-status LED function; an LED color scheme on the strip or NeoPixel for fix, Bluetooth,
  corrections, battery, tilt and base.
- **Power:** board power controllers (Heltec Vext, enable pin high for LilyGO PIN_POWER_ON and the Feather
  I2C / NeoPixel power, M5Stack CoreS3 AXP2101 + AW9523B, M5Stack Core2 AXP192 / AXP2101), a second power
  enable pin, the MAX17048 fuel gauge, a charger STAT input and a battery-divider enable pin with polarity.
- **LoRa:** spreading factor, bandwidth, coding rate, sync word and TCXO settings; an EU duty-cycle budget;
  EBYTE channel, air rate and address and the REYAX network ID; an EBYTE module wired to the receiver's
  radio UART; one packet format shared by both tiers.
- **Other:** RTK Lite's AT command interface with a `$$$` escape (in the style of the SparkFun BlueSMiRF
  v2); an external Bluetooth module (HC-05, HM-10, BlueSMiRF) on a plain Pico; UF2 and BLE DFU updates on
  RP2040 / nRF52840; boot-time checks for pins that cannot work on the chip or are used twice; SPI bus
  sharing between microSD, display, touch and LoRa.
