# WitMotion RTK boards (WTRTK-M10/M20/M20D, WTRTK-980/982/960 and DT versions), verified 2026-12-22

Prices are from WitMotion's Shopify product JSON, read on **2026-12-22**, in USD, excluding shipping and tax. Shopify returned `available: true` for every variant except WTRTK-LORA. Anything marked "(prior)" comes from the 2026-12-21 research and could not be re-read today, because WitMotion's product pages now render their spec tables as images. **UNVERIFIED** means no primary confirmation.

## 1. Bottom line

- **WTRTK-M10 / M20 / M20D are Bynav ("BeiYun") Alice-SoC boards.** The M20D manual says the board is "based on the Alice chip ... from Beiyun Technology" [W4]. They are configured with **Bynav's NovAtel-style ASCII commands** (`LOG`, `SERIALCONFIG`, `SAVECONFIG`; Bynav UG017 [B1]). They are the cheapest multi-band RTK boards found: **$56.90 (M10) and $62.90 (M20, M20D)** [W1].
- **WTRTK-980 / 982 / 960 are Unicore UM980 / UM982 / UM960 boards**, driven with the Unicore N4 command set. Default **115200** baud, per the WTRTK-982 manual [W3]. Prices: **$119.90 / $117.90 / $107.90** [W1]. The new **"DT" versions** (980DT/982DT/960DT, published 2026-08-14) add a metal ESD shield and GH1.25 locking connectors, at **$182.00 / $167.00 / $116.00** [W2].
- **None of these boards has an IMU.** WitMotion's own text (prior) says the WTRTK-98x "does not have an internal IMU", and the WTRTK-M datasheet lists no IMU. For tilt, see [IMU_INTEGRATED_GNSS_BOARDS.md](IMU_INTEGRATED_GNSS_BOARDS.md).
- **For the firmware:** the WTRTK-980 needs no new driver, because the firmware already drives the UM980 at 115200. The WTRTK-982 and 960 can reuse the UM980 path with the same commands (see GNSS_PROTOCOLS.md §1). WTRTK-M boards need a new, small Bynav driver (GNSS_PROTOCOLS.md §5).

## 2. Product table

| Model | Chip | Bands (source) | RTK rate | Default baud | Output | Price 2026-12-22 [W1][W2] | In repo GUI? |
|---|---|---|---|---|---|---|---|
| **WTRTK-M10** | Bynav **M10** (Alice SoC) | **Conflict.** Bynav's M10 page: GPS L1C/A, L1C, L2, L5; BDS-3 B1I/B1C/B3I/B2a/B2b(PPP); GLO G1/G2; GAL E1/E5a/E5b/**E6**; QZSS incl. L6(CLAS); NavIC L5 [B3]. WitMotion's listing (prior): GPS **L1CA only**, GAL E1/E5a/E5b. **Ask the seller which firmware ships before relying on L2/L5/E6** | 10 Hz (prior) | 115200 (prior, **UNVERIFIED** today) | TTL UART1+UART2, NMEA-0183 (prior) | **$56.90** | NEW (`bynav_m21_m22` is listed, M10 is not) |
| **WTRTK-M20** | Bynav M20 | Bynav M20 datasheet: GPS L1 C/A, L1C*, L2, L5; GAL E1/E5a/E5b/**E6(HAS)\***, where "*Supported in special firmware" [B2]. The WitMotion page (prior) called it "BeiYun M20D" and listed GAL E1/E5a/E5b | 10 Hz; "special firmware can support 20Hz" [B2] | 115200 (prior, **UNVERIFIED**) | NMEA, BYNAV, RTCM 3.3 [B2] | **$62.90** | NEW |
| **WTRTK-M20D** (dual antenna) | Bynav **M20D** | Manual V251230: main antenna BDS B1I/B2I/B1C*/B2b(PPP)*; GPS L1 C/A, L1C*, **L2**; GLO G1/G2; **GAL E1/E5b**; QZSS L1 C/A, L1C, L2. Slave antenna similar. **No L5, no E6** [W4] | 10 Hz positioning and orientation. Heading 0.2°/1 m baseline. Baseline 20 cm to unlimited, standard 1 m [W4] | Not stated in the manual. 115200 (prior) | TTL, NMEA (GNGGA). 5 V, 530 mW, 26 x 38 x 7.6 mm [W4] | **$62.90** | NEW |
| **WTRTK-980** | Unicore **UM980** | UM980: GAL E1/E5a/E5b/**E6** ("specific firmware") [U1] | "50Hz high-speed tracking" [W2] | **115200** (same family as the WTRTK-982 manual) [W3] | Type-C / UART / PPS, NMEA | **$119.90**; with 4G board $169.00 | Chip in GUI and firmware |
| **WTRTK-982** (dual antenna) | Unicore **UM982** | "BDS/GPS/GLONASS/GALILEO/QZSS/SBAS" [W3]. Unicore: master includes E6 (prior) | "Positioning and direction finding 20Hz". Heading 0.1°/1 m [W3] | **115200**, "Baud rate range: 4800 bps ~921600 bps" [W3] | NMEA0183. 3 x UART, I2C, SPI, CAN on module. XH2.54 x 6-pin. 5 V, 220 mA [W3] | **$117.90**; with 4G board $167.00; WTRTK982-LTE-G with shell $209.62 | Chip NEW (`um982` not in GUI) |
| **WTRTK-960** | Unicore **UM960** | UM960: GAL incl. E6 (prior) | "20Hz stable" [W2] | 115200 (prior) | as WTRTK-98x | **$107.90**; with 4G board $158.00 | NEW |
| **WTRTK-982DT / 980DT / 960DT** (new) | UM982 / UM980 / UM960 | as above | as above | 115200 assumed (**UNVERIFIED**) | "12-pin interface providing dual UART communication and PPS", GH1.25 locking, dual SMA, Type-C. 36 x 41 x 7.6 mm [W2] | **$167.00 / $182.00 / $116.00** | as above |
| WTRTK-LTE board / WTRTK-LORA | Comms add-ons | - | - | - | - | $57.90 / $415.62 (LORA unavailable) | n/a |
| WTGAHRS3 (GPS + 6-axis AHRS) | GNSS chip not named | metre-class, 1 Hz GPS (prior) | **No RTK** | 9600 (prior) | WitMotion 0x55 protocol | $89.60 | n/a (not RTK) |
| WTGPS-300P | not named | sub-metre INS (prior) | No RTK | - | NMEA | $29.95 | n/a |

## 3. How to configure

### 3.1 WTRTK-M10 / M20 / M20D (Bynav command set)
WitMotion's M20D manual V251230 only shows the GUI workflow. It uses RTKLIB `strsvr` to push NTRIP RTCM into the TTL UART and watches GGA quality go to 4 ("The number next to E should be changed to 4. At this point, you should also see the RTK light stay on"). The manual points to "UG016_Data Communication Interface Protocol.pdf" and Bynav's "BY_Connect" software [W4]. UG016 was not found publicly. Bynav's current public protocol document is **UG017 Interface Protocol V2.1**, which is "applicable to all series of Bynav products" [B1]. Commands from UG017 (full table in GNSS_PROTOCOLS.md §5):

```
SERIALCONFIG COM1 460800        ; §3.1.21  (rates 4800..921600, incl. 576000)
INTERFACEMODE COM1 AUTO AUTO    ; §3.1.11  (AUTO input = BYNAV+RTCM)
LOG COM1 GPGGA ONTIME 0.2       ; §3.1.14  period in s (doc example: LOG COM1 GPGGA ONTIME 1 0.5 hold)
LOG COM1 GPRMC ONTIME 0.2
LOG COM1 GPGSA ONTIME 1
LOG COM1 GPGST ONTIME 1
SET OBSFREQ 5                   ; §3.1.22  needs SAVECONFIG + reboot
LOG COM1 HEADINGA ONTIME 1      ; §4.2.10  M20D only (dual antenna)
LOG VERSION                     ; §4.3.20  -> $BDVER,V7.54_0EC870_T,...*71
SAVECONFIG                      ; §3.1.20
```
Which WTRTK-M UART pin maps to Bynav COM1 or COM2 is **UNVERIFIED**. Send `LOG VERSION` on each port to find out. RTCM input is accepted on the same TTL port per WitMotion's strsvr procedure [W4].

### 3.2 WTRTK-980 / 982 / 960 (Unicore N4 command set)
The WitMotion WTRTK-982 manual v24-01.26 shows typing commands into UPrecise: `GNGGA 1`, `GNRMC 1`, `GNGSA 1`, `GNGSV 1`, then `SAVECONFIG` [W3]. **Note:** Unicore's N4 manual says NMEA requests must use the `GP` prefix ("Example of the incorrect input: GBGSV / GLGSV / GAGGA") [U2 §7.1]. Use the documented form:
```
CONFIG COM1 115200     ; N4 §4.2
MODE ROVER SURVEY      ; N4 §3.6 (UM982 factory default is UAV)
GPGGA COM1 0.2         ; 5 Hz
GPRMC COM1 0.2
GPGSA COM1 1
GPGST COM1 1
GPTHS COM1 0.2         ; WTRTK-982 heading (enabled by default on UM982)
SAVECONFIG
```
For E6/HAS on the WTRTK-980/960, see GNSS_PROTOCOLS.md §1 (`CONFIG SIGNALGROUP 2`, `CONFIG PPP ENABLE E6-HAS` on UM980 build ≥ 11833. HAS on UM960/UM982 is **UNVERIFIED**).

## 4. Sources (accessed 2026-12-22)
- [W1] WitMotion product JSON (variant prices, SKUs): https://witmotion-sensor.com/products/rtk-gps-gnss-modules-centimeter-level-um982-um980-um960.json ; https://witmotion-sensor.com/products/gnss-receiver-wtrtk-m10-full-constellation-full-frequency-module.json ; collection https://witmotion-sensor.com/collections/rtk-modules/products.json
- [W2] WitMotion WTRTK-DT product (created/published 2026-08-14): https://witmotion-sensor.com/products/witmotion-unicore-um982-um980-dual-rtk-gnss-module-high-precision-centimeter-gps-bds-glonass-positioning-sensor-board ; description text of the WTRTK product page: https://witmotion-sensor.com/products/rtk-gps-gnss-modules-centimeter-level-um982-um980-um960
- [W3] WitMotion *WTRTK-982 manual v24-01.26* (IRB Labs mirror): https://files.irblabs.co/rtk/um982/wtrtk-982-product-specification.pdf
- [W4] WitMotion *WTRTK-M20D Data Sheet & User Manual V251230*: https://cdn.shopify.com/s/files/1/0601/1712/3269/files/WTRTK-M20D_Manual.pdf
- [B1] Bynav *UG017 Interface Protocol* V2.1 (2024-11-25): https://gpswebshop-download.s3.us-east-1.amazonaws.com/Bynav/UG017_Interface+Protocol_Bynav.pdf
- [B2] Bynav *UG079 M20 Datasheet* V1.23 (2025-04-28): https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UG079_M20_Datasheet_Bynav.pdf?v=1763678951
- [B3] Bynav M10 product page: https://www.bynav.com/en/products/gnss-boards/m10.html
- [U1] Unicore UM980 User Manual R1.1: https://en.unicore.com/uploads/file/um980-user-manual-en-r1-1.pdf
- [U2] Unicore N4 Reference Commands Manual V2 R1.1: https://docs.sparkfun.com/SparkFun_UM980_Triband_GNSS_RTK_Breakout/assets/component_documentation/Unicore_Reference_Commands_Manual_For_N4_High_Precision_Products_V2_EN_R1_1.pdf
- Prior research (2026-12-21): `rcdemuth/esp32bt-bridge` `docs/hardware/WITMOTION.md` (WTGAHRS details, 0x55 protocol notes).
