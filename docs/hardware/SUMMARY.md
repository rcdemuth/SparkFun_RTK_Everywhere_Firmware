# Hardware research summary (read this first)

Prepared 2026-12-22 for the DIY RTK surveyor builder (`rcdemuth/SparkFun_RTK_Everywhere_Firmware`).

- Prices are as seen on 2026-12-22, in USD unless marked, before shipping, tax and tariffs.
- AliExpress prices are the cheapest variant shown on search cards, so treat them as lower bounds.
- Each report cites its sources. **UNVERIFIED** marks claims without a primary source.
- Research from the 2026-12-21 run on `rcdemuth/esp32bt-bridge` was re-checked. The corrections it needed are listed in each report.

| Report | Contents |
|---|---|
| [GNSS_COMPARISON.md](GNSS_COMPARISON.md) | Multi-band RTK chips and boards: E6/HAS first, then non-E6 accessible boards. What is new versus the repo. |
| [GNSS_PROTOCOLS.md](GNSS_PROTOCOLS.md) | Per receiver family: default baud, commands for baud, NMEA, rover, save, HAS, tilt and heading, identification, and heading/tilt sentence layouts. The firmware was coded from this. |
| [WITMOTION.md](WITMOTION.md) | WitMotion WTRTK-M10/M20/M20D (Bynav) and WTRTK-980/982/960 (Unicore) |
| [IMU_INTEGRATED_GNSS_BOARDS.md](IMU_INTEGRATED_GNSS_BOARDS.md) | GNSS boards with a built-in IMU under $200: pole tilt versus vehicle INS |
| [IMU_COMPARISON.md](IMU_COMPARISON.md) | IMUs under $75 ranked for GNSS-aided pole tilt |
| [IMU_DRIVER_FACTS.md](IMU_DRIVER_FACTS.md) | Frame formats, registers and scaling used by the drivers |
| [TILT_EKF_NOTES.md](TILT_EKF_NOTES.md) | How commercial tilt receivers align, the EKF design, and the lever-arm maths |
| [PINOUTS.md](PINOUTS.md) | Verified pin plans: BlueSMiRF v2, ESP32-DevKitC, ESP32-S3-DevKitC-1, CYD, S3 Super Mini, T-Display-S3, Heltec V3 |
| [PARTS_LIST.md](PARTS_LIST.md) | Chargers, fuel gauges, regulators, batteries, antennas, enclosures, pole hardware, radios, connectors, screens and buttons. Three priced rover BOMs. |
| [HOW_TO_BUY.md](HOW_TO_BUY.md) | Where to buy, and how to get a quote from Hipnuc, Yesense and WitMotion, with a template email |

## 1. GNSS: top picks (under $150, E6/HAS first)

| Rank | Pick | Price (2026-12-22) | Firmware support |
|---|---|---|---|
| 1 | **Waveshare LG290P board** (L1/L2/L5/E6, HAS `$PQTMCFGPPP,W,2,...`) | $88.99-$89.99 at waveshare.com; bare modules from $57.91 on AliExpress | Full SparkFun driver, auto-detected. Defaults to **460800 baud**. The header exposes UART2 and UART3: set `diyGnssUart` to the one you wire. |
| 2 | **Unicore UM980** (WitMotion WTRTK-980, gnss.store) | $119.90 WitMotion; €140 module | Full driver, auto-detected (new UM98x test). HAS on build 11833 or later. |
| 3 | **ComNav / SinoGNSS K922 / K902 / K901** (claims E6c, PPP-HAS, dual antenna, IMU) | $111.59-$194.89 on AliExpress | New generic NMEA driver (`diyGnssType` 7). Dual-antenna heading feeds the tilt EKF. HAS and tilt commands are not public (UNVERIFIED). |
| 4 | **Bynav M10 / M20 / M20D (WitMotion WTRTK-M10/M20/M20D)**: the cheapest multi-band RTK | $56.90-$62.90 at WitMotion | Generic driver (`diyGnssType` 6), Bynav UG017 commands. E6/HAS needs Bynav's special firmware. |
| 5 | Unicore UM960 / UM960E (WTRTK-960) | $107.90 | Full driver (UM98x) |
| Over budget | u-blox ZED-X20P ($299.95), Quectel LG580P ($249.95), Septentrio mosaic-X5 ($649.95) | | All three have full drivers |
| Not E6 | Quectel LC29H (L1/L5; the DA variant is 1 Hz only), Allystar TAU1312 (5 Hz), SkyTraq PX1122R / PX1172RH | LC29H boards about $25-$77 | Generic driver |

SinoGNSS boards around $200: the ComNav K9 series above (K922 dev boards $111.59-$194.89). The older K803 boards cost $95.33-$126.59.

New versus the repo's Studio list: UM982, UM960/UM960E, UM980C/UM982C, ZED-X20P/ZED-F20P, LG580P/LG680P/LG293P, Bynav M10/M20/M20D, ComNav K803/K803D/K901/K902, Allystar TAU1312/TAU951M-K2, SkyTraq PX1172RH and UM981S tilt. The firmware now supports UM982, UM960, ZED-X20P, LG580P, Bynav, ComNav, Allystar, SkyTraq and LC29H. The Studio lists the main ones.

Robert's receivers:

- **LG290P, UM980 and ZED-F9P are auto-detected by the same firmware binary.** The F9P needs its I2C (Qwiic) wired as well as its UART.
- The X20P is detected the same way.

## 2. IMUs and tilt

| Rank | IMU | Price | Notes |
|---|---|---|---|
| 1 | **Hipnuc HI12S2 / CH040** | quote needed: overseas1@hipnuc.com | 0.1° roll/pitch, 1.5-2.2 °/h. UART HI91 driver. |
| 2 | **Yesense YIS130** | $46.79-$61.79 AliExpress | 0.15° roll/pitch. The protocol comes from vendor code, so the driver is experimental. |
| 3 | Murata SCH16T-K01 (bare chip) | about $54-$66 at DigiKey (UNVERIFIED) | Best gyro, but needs your own PCB. No driver yet. |
| 4 | **ST ISM330DHCX** (Adafruit 4502) | **$19.95** | **Best budget pick.** I2C driver. Needs a 6-position accelerometer calibration. |
| 5 | WitMotion HWT901B-TTL | $62 | Plug and play. UART driver (it switches the unit to 115200 / 100 Hz). |
| also | ST LSM6DSV16X ($24.54), TDK ICM-42688-P ($16.65+) | | I2C drivers |
| bubble only | BNO085 / BNO086 ($29.50 / $34.95) | | 1.5° static error. UART-RVC driver. |
| over budget | FMI IM19 ($199.95) | | Works today through upstream Tilt.ino, on DIY boards too |

**Real tilt with cheap IMUs.** The firmware fuses the IMU with RTK in a 12-state EKF on the ESP32:

- Heading comes from rocking the pole (GNSS motion), from dual-antenna receivers (UM982, Bynav M20D, ComNav K922, LG580P), or is seeded from course over ground.
- The corrected tip position is written into the NMEA before Bluetooth.
- Pole height and enable/disable are in Web Config.

See [../TILT.md](../TILT.md). It is tested in simulation, not yet on hardware.

**GNSS boards with an integrated IMU for pole tilt under $200:** only **Unicore UM981S** boards ($166.49 and up on AliExpress) have a documented pole-tilt mode (`CONFIG INS SLANTMEAS`, `SLANTAPA`). The firmware now drives it. The ComNav K922/K902, Bynav M21, LC29H-BA and UM981 (non-S) carry IMUs for vehicle INS, with no public pole-tilt commands. Of those, only the UM981S is new to the firmware; the UM981 was previously listed only in the Studio, with commands that do not work.

## 3. Boards

See [PINOUTS.md](PINOUTS.md).

| Board | Recommended use |
|---|---|
| **BlueSMiRF v2** | Classic SPP + BLE with OTA. Only one spare UART of pins: GNSS on RTS/CTS. Pair it with a UM981S for tilt. |
| **ESP32-DevKitC** | Cheapest full DIY rover with Classic SPP: GNSS + IMU UART + I2C + battery ADC. 4 MB means no OTA. |
| **ESP32-S3-DevKitC-1 N16R8** | Most GPIO, all features, OTA. **BLE only.** |
| **CYD** (2.8 in and 3.5 in) | Display board with Classic SPP. Only IO22/IO27/IO35 (2.8) or IO22/IO21/IO35 (3.5) are free. The TFT, touch, RGB LED and speaker are driven by the firmware. |

All 21 RTK Everywhere boards and 11 RTK Lite targets, with what each one's own hardware does: [../ARCHITECTURE.md](../ARCHITECTURE.md) §3.2 and [../HARDWARE_INVENTORY.md](../HARDWARE_INVENTORY.md). Memory per board: [../MEMORY.md](../MEMORY.md).

## 4. Off-the-shelf parts (details and links in [PARTS_LIST.md](PARTS_LIST.md))

- **Charger:**
  - Use a BQ24074 power-path board rather than a TP4056 (no power path).
  - Avoid the IP5306: it shuts off below about 45 mA.
  - The firmware reads a charger STAT pin.
- **Fuel gauge:** MAX17048 (about $5.95). The firmware probes it on I2C. With no gauge, a battery ADC divider is used.
- **Regulator:** Pololu S9V11F3S5 / S7V8F3 buck-boost ($5.95 / $9.95).
- **Antennas:**
  - SparkFun SPK6618H (E6 survey).
  - Beitian / HX-CSX601A budget helicals.
  - E6 support must be in the antenna's band list.
- **Radios:**
  - Phone NTRIP is free.
  - Holybro SiK V3 is $58.99 per radio.
  - For 915 MHz LoRa, buy FCC-certified modules.
- **Example rover BOMs (totals computed in code):**

| Build | Total |
|---|---|
| Budget CYD (no tilt) | $444.33 |
| Classic-SPP DevKitC (no tilt) | $477.68 |
| Recommended S3 + LG290P + IM19 tilt | $822.24 |

  A UM981S board or an ISM330DHCX + EKF are the lower-cost tilt options.

## 5. Suppliers that need a quote

[HOW_TO_BUY.md](HOW_TO_BUY.md) has the contacts and a template email:

- **Hipnuc** (CH040/HI12): overseas1@hipnuc.com, +86 158 0150 1203 (WeChat/WhatsApp), Tmall store.
- **Yesense** (datasheet and protocol).
- **WitMotion.**

Nothing was ordered or sent.

## 6. Open items

- No hardware was bench-tested in this round. Every vendor accuracy figure is the vendor's.
- Several items are UNVERIFIED:
  - Bynav default baud;
  - the ComNav K9 HAS and tilt commands;
  - Allystar GSA/RMC/GST sub-IDs;
  - the SkyTraq `$PSTI,032` layout;
  - the UM981S SLANTAPA height datum;
  - Hipnuc prices.
