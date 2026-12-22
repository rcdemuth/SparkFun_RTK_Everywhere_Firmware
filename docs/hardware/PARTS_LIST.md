# Parts list: off-the-shelf components for the DIY RTK rover

Prepared 2026-12-22. Builds on, and partly re-verifies, `rcdemuth/esp32bt-bridge/docs/hardware/BOM.md` (research date 2026-12-21).

**Price basis codes**
- **V**: read from the vendor product page on **2026-12-22**.
- **P**: taken from the prior BOM (seen 2026-12-21) and **not re-checked** today.
- **S**: search-result snippet or marketplace listing seen 2026-12-22. Unverified: marketplace prices change daily, and coupons or "new shopper" pricing distort them.
- **E**: engineering estimate with no listing.

All prices are single-unit USD before shipping, tax and tariffs, unless noted. A "V" price confirms only the price. Stock status was not checked.

## 1. Battery chargers and power path

| Part | Board / source | Price | Basis | Power path | Notes |
|---|---|---|---|---|---|
| **BQ24074** | [Adafruit #4755](https://www.adafruit.com/product/4755) | $14.95 | V | Yes | Recommended. Load sharing, 5-10 V input. Add the 10 k NTC for outdoor use. |
| **MCP73871** | [Adafruit USB/DC/Solar charger Rev C #390](https://www.adafruit.com/product/390) | $17.50 | V | Yes | Older load-sharing alternative (MCP73871 per Adafruit's product line; IC not re-read). |
| MCP73833 | [Adafruit USB LiIon/LiPoly charger v1.2 #259](https://www.adafruit.com/product/259) | $12.50 | V | No | Charge only. IC identity not re-verified [U]. |
| MCP73831 | [Adafruit Micro-Lipo USB-C #4410](https://www.adafruit.com/product/4410) | $5.95 | V | No | 100/500 mA: too slow for large packs. |
| **TP4056** (with DW01A + 8205A) | [Amazon 10-pack](https://www.amazon.com/clp/B08DNK398S) | $7.99 / 10 | P | **No** | Caveats below. |
| BQ24075 + BQ27441 | [SparkFun Battery Babysitter](https://www.sparkfun.com/sparkfun-battery-babysitter-lipo-battery-manager.html) | $23.95 | V | Yes | Charger and fuel gauge in one. **Micro-USB** input (product page). |
| **IP5306** power-bank SoC | [AliExpress module search](https://www.aliexpress.com/w/wholesale-ip5306-type-c-module.html) | ~$1-4 | S | Partial | 5 V boost output. Auto-shutdown at light load is documented by [done.land](https://done.land/components/power/powersupplies/battery/chargers/charge-discharge/ip5306/). Avoid unless you use the I2C variant and disable auto-off. |
| **IP5328P** power bank (QC/PD, 2xA + C) | [Amazon 2-pack (hiBCTR)](https://www.amazon.com/IP5328P-Charging-Bidirectional-Protocols-Interface/dp/B0DSZBL88G); [AliExpress](https://www.aliexpress.com/w/wholesale-ip5328p-power-bank-module.html) ~$3.21 | ~$3-15 | S | Partial | Same light-load-shutdown class of behavior as power banks [U]. Gives 5/9/12 V; regulate back down. Use only as an "external power bank" approach. |
| **BQ25895** | [TI BQ25895RTWR](https://www.ti.com/product/BQ25895/part-details/BQ25895RTWR) | $2.557 (1-99, IC only) | S | Yes (NVDC) | I2C switching charger, 3.9-14 V input, 5 V boost. No common hobby breakout found. [EVM $108.90](https://www.ti.com/product/BQ25895EVM-664/part-details/BQ25895EVM-664). Custom PCB territory. |
| PowerBoost 500C | [Adafruit #1944](https://www.adafruit.com/product/1944) | $14.95 | V | Yes (5 V out) | Handy for a CYD (5 V input) from 1S Li-ion. |

**TP4056 caveats**
- No power path. Running the rover while charging confuses termination, so charge with the rover off.
- Linear charging at 1 A runs hot.
- No NTC input is wired on most modules.
- Many modules ship with the program resistor (RPROG) set for 1 A, which is too high for small LiPos [U].
- Clone quality varies.

**IP5306 / IP5328P (power-bank SoCs)**
- They give a 5 V rail, which suits a CYD or a 5 V GNSS breakout input.
- Their auto-off logic can cut power at low load.
- They are switching designs, so keep them away from the GNSS antenna input.

## 2. Fuel gauges (I2C)

| IC | Board | Price | Basis | I2C addr | Notes |
|---|---|---|---|---|---|
| **MAX17048** | [Adafruit #5580](https://www.adafruit.com/product/5580) | $5.95 | V | 0x36 [U] | Recommended. ModelGauge, no sense resistor. STEMMA QT. |
| MAX17048 | [SparkFun LiPo Fuel Gauge](https://www.sparkfun.com/sparkfun-lipo-fuel-gauge.html) | $13.95 | V | 0x36 [U] | |
| **LC709203F** | [Adafruit #4712](https://www.adafruit.com/product/4712) | $6.95 | V | 0x0B (per prior BOM, Adafruit guide) | Adafruit moved its Feathers to the MAX17048 in 2023 (prior BOM). |
| **BQ27441-G1A** | [SparkFun Battery Babysitter](https://www.sparkfun.com/sparkfun-battery-babysitter-lipo-battery-manager.html) | $23.95 (with charger) | V | 0x55 [U] | Coulomb counting (mA, mAh). Needs the design capacity programmed. |

Address notes:
- On the Heltec V3, 0x36 (MAX17048) does not collide with the SSD1306 OLED at 0x3C.
- 0x36 and 0x55 are datasheet values not re-read this session.

## 3. Regulators

| Part | Source | Price | Basis | Notes |
|---|---|---|---|---|
| **Pololu S9V11F3S5** 3.3 V buck-boost, 1.5 A, 2-16 V in | [Pololu 2872](https://www.pololu.com/product/2872) | $5.95 | V | Best single-cell 3.3 V choice. |
| Pololu S9V11F3S5C3 (3.0 V low-voltage cutoff) | [Pololu 2873](https://www.pololu.com/product/2873) | $5.95 | V | Protects a bare cell. |
| **Pololu S7V8F3** 3.3 V buck-boost | [Pololu 2122](https://www.pololu.com/product/2122) | $9.95 | V | |
| Pololu S7V8F5 5 V buck-boost | [Pololu 2123](https://www.pololu.com/product/2123) | $9.95 | V | 5 V rail for a CYD or 5 V GNSS input. |
| Pololu U3V16F5 5 V step-up | [Pololu 4941](https://www.pololu.com/product/4941) | $7.95 | V | 1S to 5 V. |
| Pololu U1V10F5 5 V step-up | [Pololu 2564](https://www.pololu.com/product/2564) | $7.95 | V | Lower current. |
| **TPS63020** buck-boost modules (1.8-5.5 V in, 3.3 V out, 2 A per TI) | [Amazon 2-pack (Senzooe)](https://www.amazon.com/TPS63020-Automatic-Supply-Voltage-Converter/dp/B0D297VDM2) $17.92; [jumper-select 3.3/4.2/5 V](https://www.amazon.com/TPS63020-Buck-Boost-Module-3-3-Power/dp/B0H6QJRWV2) $22.53; [TI IC $3.379 (1-99)](https://www.ti.com/product/TPS63020/part-details/TPS63020DSJR) | as listed | S | 2.4 MHz switching (TI EVM page). Keep away from the RF input. |
| AMS1117-3.3 | on CYD / clone dev boards | — | — | **Caveat:** high-dropout LDO (about 1 V or more, datasheet value not re-read [U]). It cannot hold 3.3 V from a 1S Li-ion below roughly 4.3-4.4 V, so feed AMS1117-based boards (CYD, many clones) from a regulated 5 V rail. |

**GNSS noise**
- Keep switchers and the ESP32 radio away from the antenna coax and LNA bias.
- Most SparkFun GNSS breakouts carry their own LDO.
- Use ferrite + capacitor filtering on the antenna bias (VANT).

## 4. Batteries and holders

| Item | Source | Price | Basis | Notes |
|---|---|---|---|---|
| Samsung 35E 18650 3500 mAh (flat top) | [18650BatteryStore](https://www.18650batterystore.com/collections/flat-top-18650-batteries) | $5.99 | P | Today's collection page shows $4.99-$6.99 across cells. Confirm the specific cell. |
| Adafruit 18650 cell 2200 mAh (protected) | [Adafruit #1781](https://www.adafruit.com/product/1781) | $9.95 | V | |
| Adafruit Li-ion pack 4400 mAh (2x18650, protected, JST-PH) | [Adafruit #354](https://www.adafruit.com/product/354) | $19.95 | V | About 16.3 Wh. |
| Adafruit Li-ion pack 6600 mAh (3x18650) | [Adafruit #353](https://www.adafruit.com/product/353) | $24.50 | V | |
| Adafruit LiPo 2500 mAh | [Adafruit #328](https://www.adafruit.com/product/328) | $14.95 | V | A pouch cell is fragile on a pole. |
| Keystone 1042 18650 PCB holder | [Mouser AU](https://au.mouser.com/ProductDetail/Keystone-Electronics/1042?qs=/7TOpeL5Mz4qPdWi9tuLKw%3D%3D) $8.62 (AUD likely, currency not confirmed); [Newark 1042P](https://www.newark.com/pt-BR/keystone/1042p/battery-holder-18650-smd/dp/53Y2622) $5.44 | ~$5-9 | S | Rugged and vibration resistant. |
| 21700 cells and holders | not priced | — | E | About 4-5 Ah per cell; the same chargers apply. |

## 5. Multi-band GNSS antennas

| Antenna | Bands / mount | Price | Basis | Source / note |
|---|---|---|---|---|
| **SparkFun SPK6618H** (GPS-21801) | L1/L2/L5/E6 (prior BOM), 5/8"-11, TNC | $169.95 | V | [SparkFun](https://www.sparkfun.com/gnss-multi-band-l1-l2-l5-surveying-antenna-tnc-spk6618h.html). Recommended. |
| ArduSimple Calibrated Survey Tripleband | NGS-calibrated, TNC | 199 (EUR per prior) | V (number) | [ArduSimple](https://www.ardusimple.com/product/calibrated-survey-gnss-quadband-antenna-ip67/) |
| ArduSimple Budget Survey Multiband | not verified | 89 (currency not confirmed) | S | [ArduSimple](https://www.ardusimple.com/product/survey-gnss-multiband-antenna/). Page blocked automated reads. |
| Beitian BT-208 | per prior: L1/L2/L5/E6; TNC | $90.88 | P | [Beitian store](https://store.beitian.com/collections/gnss-antenna) |
| Beitian BT-800S | "Base station / deformation monitoring survey antenna"; bands not read | $40.88 | S | Same store collection. Prior research: BT-800**D** is L1/L2 only. |
| **Beitian BT-160** | not verified | not found | — | Appears in AliExpress/Alibaba bundles only. No price or band list confirmed. |
| Harxon **HX-CSX601A** | full band, NGS, IP67, TNC | JPY 59,400 (~$380) | P | [Geosense](https://store.shopping.yahoo.co.jp/geosense2/csx601a.html) |
| Tallysman/Calian **TW7972** | L1/L2/L5 + L-band (no E6) | EUR 332-335 | P | [Calian](https://www.calian.com/advanced-technologies/gnss_product/tw7972-triple-band-gnss-antenna-with-l-band/) (no price on page) |
| Beitian BT-3B45AJL2 magnetic L1/L2 (ANN-MB-00 class) | L1/L2, SMA, magnetic | $16.88 | S | [Beitian](https://store.beitian.com/products/beitian-l1-l2-multi-band-high-precision-gnss-antenna-support-gps-glonass-galileo-beidou-zed-f9p-ann-mb-00-rtk-antenna-bt-3b45ajl2). Bench/vehicle use, not survey. |

## 6. Enclosures

| Item | Price | Basis | Source |
|---|---|---|---|
| Hammond 1554E2GY polycarbonate IP68 (90x90x60) | $21.95 | P | [DigiKey](https://www.digikey.com/en/products/detail/hammond-manufacturing/1554E2GY/2359929) (blocked today) |
| LeMotech IP67 ABS 100x100x75 mm | $9.99 | S | [Amazon](https://www.amazon.com/dp/B0D97HXF4P) |
| LeMotech IP67 ABS 125x125x100 mm | not shown | — | [Amazon](https://us.amazon.com/LeMotech-Waterproof-Dustproof-Junction-Enclosure/dp/B075X1GY7M) |
| 3D-printed PETG/ASA plus TPU gasket | ~$5-10 filament | E | ASA for UV resistance. PLA softens in sun. CYD cases exist in the CYD repo's `3dModels/`. |

## 7. Pole hardware

| Item | Price | Basis | Source |
|---|---|---|---|
| AdirPro 2 m aluminum rover rod (5/8"-11) | $66.49 | P | [Walmart](https://www.walmart.com/ip/AdirPro-2-m-Two-Piece-GPS-Rover-Rod-Green/15336007812) |
| SitePro QuickTip pole adapter, 5/8-11, 150 mm | $31.10 | S | [EngineerSupply](https://www.engineersupply.com/SitePro-QuickTip-Pole-Adapter-for-GNSS-Antenna-07-2090-150.aspx) |
| Generic 5/8"-11 coupler / brass insert for the enclosure | ~$5-15 | E | Record the antenna reference point (ARP) height. |
| Carbon 2.2 m telescopic poles (various) | not priced | — | Amazon listings (see the [AdirPro magnet mount page](https://www.amazon.com/AdirPro-Triple-Magnet-Mount-Antennas/dp/B01HIL3762) "related" items) |

## 8. Correction radios and LoRa

| Radio | Price | Basis | Notes |
|---|---|---|---|
| **Holybro SiK Telemetry Radio V3** 915 MHz | $58.99 (page also shows $62.99, likely a variant) | V | [Holybro](https://holybro.com/products/sik-telemetry-radio-v3). FHSS, JST-GH, 3.3 V UART. |
| **SparkFun LoRaSerial Kit 915 MHz** (pair, enclosed) | $179.95 | V | [SparkFun](https://www.sparkfun.com/sparkfun-loraserial-kit-915mhz-enclosed.html) |
| RFD900x-US (single) / bundle | $129 / $399 | P | Prior BOM links ([NW Blue](https://nwblue.com/products/rfd-900x-us-telemetry-modem)). The rfdesign.com.au page returned 404 today. |
| **Ebyte E22-900T22D / E22-900T30D** (SX1262, UART) | price hidden on vendor page; Ebyte store lists E22-900M30S at $8.15-$10.19 | S | [cdebyte](https://www.cdebyte.com/products/E22-900T30D), [ebyteiot.com](https://ebyteiot.com/). 850.125-930.125 MHz, **default 868.125 MHz: retune to 902-928**. |
| Ebyte E32-900T30D (SX1276) | not priced | — | [es-ebyte](https://www.es-ebyte.com/products/E32-900T30D/3). Older generation. |
| **Heltec WiFi LoRa 32 V3** (ESP32-S3 + SX1262 + OLED) | $18.90-$20.90 | V | [heltec.org](https://heltec.org/project/wifi-lora-32-v3/). The pin plan is in PINOUTS.md. |

**Licensing note (US):** 902-928 MHz unlicensed operation falls under 47 CFR 15.247. The prior BOM summarizes the limits: frequency-hopping radios get 1 W with at least 50 channels, and digital modulation needs at least 500 kHz of 6 dB bandwidth. Narrow-band non-hopping LoRa does not meet the digital-modulation rule. Prefer FCC-certified radios (SiK, RFD900x-US, LoRaSerial) for agency field use. 433 MHz at 1 W is amateur (Part 97) territory. These rule details were not re-read from the CFR this session. Confirm them before deploying.

## 9. Connectors and cables

| Item | Price | Basis | Source |
|---|---|---|---|
| SMA-M to TNC-M reinforced cable, 300 mm | $19.50 | V | [SparkFun CAB-21739](https://www.sparkfun.com/reinforced-interface-cable-sma-male-to-tnc-male-300mm.html) |
| SMA to U.FL pigtail | $3.95 | V | [Adafruit #851](https://www.adafruit.com/product/851). U.FL is rated for only a few dozen matings. Use it inside the box only. |
| STEMMA QT / Qwiic (JST-SH 4-pin) 50 / 100 mm | $0.95 each | V | [Adafruit #4399](https://www.adafruit.com/product/4399), [#4210](https://www.adafruit.com/product/4210) |
| Qwiic to male headers, 150 mm | $0.95 | V | [Adafruit #4209](https://www.adafruit.com/product/4209) |
| SparkFun flexible Qwiic 100 mm | $1.95 | V | [SparkFun](https://www.sparkfun.com/flexible-qwiic-cable-100mm.html) |
| JST-GH (SiK, SparkFun RTK, BlueSMiRF JST) | not priced | — | Locking connector. Prefer it over JST-SH on a vibrating pole. |
| CYD connectors | — | — | **1.25 mm Molex PicoBlade ("MX1.25")**, not JST (CYD `PINS.md`). |

## 10. Screens

| Screen | Price | Basis | Bus / notes |
|---|---|---|---|
| SSD1306 0.96" 128x64 STEMMA QT | $17.50 | V | [Adafruit #326](https://www.adafruit.com/product/326). I2C. |
| SSD1306 0.91" 128x32 | $12.50 / $9.95 | V | [Adafruit #4440](https://www.adafruit.com/product/4440) / [SparkFun 24606](https://www.sparkfun.com/sparkfun-qwiic-oled-display-0-91-in-128x32-lcd-24606.html) |
| 1.3" 128x64 OLED (SH1106/SSD1306 class) | $19.95 | V | [Adafruit #938](https://www.adafruit.com/product/938), [SparkFun Qwiic OLED 1.3"](https://www.sparkfun.com/sparkfun-qwiic-oled-1-3in-128x64.html). Controller IC not re-read [U]. |
| ST7789 1.3" 240x240 TFT with microSD | $16.95 | V | [Adafruit #4313](https://www.adafruit.com/product/4313). SPI. Weak in direct sun. |
| 2.13" monochrome e-ink | $22.50 | V | [Adafruit #4197](https://www.adafruit.com/product/4197). SPI. Sunlight-readable, slow refresh. |
| CYD ESP32-2432S028R | ~$8-16 | S | [AliExpress](https://it.aliexpress.com/w/wholesale-ESP32-2432S028R,.html). MCU plus 2.8" touch TFT. |
| LilyGO T-Display-S3 | $12.61-$15.47 (variants) | V | [LilyGO](https://lilygo.cc/products/t-display-s3) |

## 11. Buttons and encoders

| Item | Price | Basis | Source |
|---|---|---|---|
| 16 mm panel-mount momentary pushbutton | $0.95 | V | [Adafruit #1504](https://www.adafruit.com/product/1504). Not sealed: add a boot or cap. |
| Mini illuminated momentary pushbutton (power symbol) | $1.95 | V | [Adafruit #3105](https://www.adafruit.com/product/3105) |
| Tactile button assortment (15) | $5.95 | V | [Adafruit #1009](https://www.adafruit.com/product/1009) |
| Rotary encoder + knob | $4.50 | V | [Adafruit #377](https://www.adafruit.com/product/377) |
| I2C rotary encoder (STEMMA QT, NeoPixel) | $5.95 | V | [Adafruit #4991](https://www.adafruit.com/product/4991). Saves GPIO. |
| SparkFun Qwiic Twist RGB encoder | $25.50 | V | [SparkFun](https://www.sparkfun.com/sparkfun-qwiic-twist-rgb-rotary-encoder-breakout.html) |

For outdoor use, prefer IP67 panel switches (not priced).

## 12. MCU boards (prices)

| Board | Price | Basis | Source |
|---|---|---|---|
| SparkFun BlueSMiRF v2 / JST | $10.95 / $12.95 | V | [SparkFun](https://www.sparkfun.com/sparkfun-bluesmirf-v2.html), [JST](https://www.sparkfun.com/sparkfun-bluesmirf-v2-jst.html) |
| Espressif ESP32-DevKitC-32E | $10.00 | S | [DigiKey](https://www.digikey.com/en/products/detail/espressif-systems/ESP32-DEVKITC-32E/12091810) (search listing; site blocked a direct read) |
| Espressif ESP32-S3-DevKitC-1-N8R8 | $19.95 | V | [Adafruit #5336](https://www.adafruit.com/product/5336) |
| ESP32-S3 N16R8 dual-USB-C clone, 3-pack | $19.99 | S | [Amazon (DORHEA)](https://www.amazon.com/Development-ESP32-S3-DevKit-Bluetooth-Internet-ESP32-S3-1-N16R8/dp/B0H5HKSNVX) |
| ESP32-S3 Super Mini, 6-pack | $24.99 | S | [Amazon (DWEII)](https://www.amazon.com/DWEII-Development-Ultra-Small-ESP32-S3FH4R2-Micropython/dp/B0GRNC5MFC) |
| Heltec WiFi LoRa 32 V3 | $18.90-$20.90 | V | [Heltec](https://heltec.org/project/wifi-lora-32-v3/) |
| SparkFun RTK Postcard (reference: LG290P + ESP32-PICO-MINI-02, finished) | $219.95 | V | [SparkFun](https://www.sparkfun.com/sparkfun-rtk-postcard.html) |

## 13. GNSS and IMU modules used in the BOMs

| Item | Price | Basis | Source |
|---|---|---|---|
| SparkFun LG290P Quadband RTK breakout | $189.95 | V | [SparkFun](https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html) |
| SparkFun IM19 9DoF tilt IMU | $199.95 | V | [SparkFun](https://www.sparkfun.com/sparkfun-9dof-imu-breakout.html) |

## 14. Example complete rover BOMs

Totals were computed in Python on 2026-12-22. The Basis column uses the codes above. The total row splits the sum by basis.

Notes on the options:
- **Option A** is the cheapest path. It has no IMU or fuel gauge unless you take Plan B or C in PINOUTS.md §d.
- **Option B** is BLE only (ESP32-S3). Check that the phone app (for example SW Maps) is set up for BLE. Tilt with the IM19 also needs firmware support in the fork [U].
- **Option C** keeps Classic SPP for Android apps.

### A. Budget all-in-one: CYD display rover (Classic SPP, no tilt)

| # | Item | Qty | Unit $ | Line $ | Basis | Source |
|---|---|---|---|---|---|---|
| 1 | Cheap Yellow Display ESP32-2432S028R (with acrylic case) | 1 | 15.60 | 15.60 | S | [th.aliexpress.com](https://th.aliexpress.com/w/wholesale-esp32-touch-screen-with-case.html) |
| 2 | SparkFun Quadband GNSS RTK Breakout LG290P (GPS-26620) | 1 | 189.95 | 189.95 | V | [www.sparkfun.com](https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html) |
| 3 | Beitian BT-208 survey antenna (verify E6 + 5/8in thread) | 1 | 90.88 | 90.88 | P | [store.beitian.com](https://store.beitian.com/collections/gnss-antenna) |
| 4 | SparkFun SMA-M to TNC-M 300 mm cable (CAB-21739) | 1 | 19.50 | 19.50 | V | [www.sparkfun.com](https://www.sparkfun.com/reinforced-interface-cable-sma-male-to-tnc-male-300mm.html) |
| 5 | TP4056 USB-C charger w/ protection, 10-pack | 1 | 7.99 | 7.99 | P | [www.amazon.com](https://www.amazon.com/clp/B08DNK398S) |
| 6 | Pololu U3V16F5 5 V step-up (feeds CYD VIN + GNSS 5 V) | 1 | 7.95 | 7.95 | V | [www.pololu.com](https://www.pololu.com/product/4941) |
| 7 | Samsung 35E 18650 3500 mAh | 2 | 5.99 | 11.98 | P | [www.18650batterystore.com](https://www.18650batterystore.com/collections/flat-top-18650-batteries) |
| 8 | 2x18650 parallel holder | 1 | 4.00 | 4.00 | E | EST |
| 9 | LeMotech IP67 ABS box 100x100x75 mm | 1 | 9.99 | 9.99 | S | [www.amazon.com](https://www.amazon.com/dp/B0D97HXF4P) |
| 10 | 5/8in-11 insert/coupler | 1 | 10.00 | 10.00 | E | EST |
| 11 | AdirPro 2 m aluminum rover rod | 1 | 66.49 | 66.49 | P | [www.walmart.com](https://www.walmart.com/ip/AdirPro-2-m-Two-Piece-GPS-Rover-Rod-Green/15336007812) |
| 12 | Wire, switch, PicoBlade 1.25 mm pigtails, heat-shrink | 1 | 10.00 | 10.00 | E | EST |
| | **Total** | | | **444.33** | | V $217.40 / P $177.34 / S $25.59 / E $24.00 |

### B. Recommended: ESP32-S3-DevKitC-1 + LG290P + IM19 tilt (BLE)

| # | Item | Qty | Unit $ | Line $ | Basis | Source |
|---|---|---|---|---|---|---|
| 1 | Espressif ESP32-S3-DevKitC-1-N8R8 (Adafruit #5336) | 1 | 19.95 | 19.95 | V | [www.adafruit.com](https://www.adafruit.com/product/5336) |
| 2 | SparkFun Quadband GNSS RTK Breakout LG290P (GPS-26620) | 1 | 189.95 | 189.95 | V | [www.sparkfun.com](https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html) |
| 3 | SparkFun 9DoF IMU Breakout IM19 (SEN-30381) | 1 | 199.95 | 199.95 | V | [www.sparkfun.com](https://www.sparkfun.com/sparkfun-9dof-imu-breakout.html) |
| 4 | SparkFun SPK6618H survey antenna (GPS-21801) | 1 | 169.95 | 169.95 | V | [www.sparkfun.com](https://www.sparkfun.com/gnss-multi-band-l1-l2-l5-surveying-antenna-tnc-spk6618h.html) |
| 5 | SparkFun SMA-M to TNC-M 300 mm cable (CAB-21739) | 1 | 19.50 | 19.50 | V | [www.sparkfun.com](https://www.sparkfun.com/reinforced-interface-cable-sma-male-to-tnc-male-300mm.html) |
| 6 | Adafruit BQ24074 USB/DC/Solar charger (#4755) | 1 | 14.95 | 14.95 | V | [www.adafruit.com](https://www.adafruit.com/product/4755) |
| 7 | Pololu S7V8F3 3.3 V buck-boost | 1 | 9.95 | 9.95 | V | [www.pololu.com](https://www.pololu.com/product/2122) |
| 8 | Adafruit MAX17048 fuel gauge (#5580) | 1 | 5.95 | 5.95 | V | [www.adafruit.com](https://www.adafruit.com/product/5580) |
| 9 | SparkFun Qwiic OLED 1.3in 128x64 | 1 | 19.95 | 19.95 | V | [www.sparkfun.com](https://www.sparkfun.com/sparkfun-qwiic-oled-1-3in-128x64.html) |
| 10 | Adafruit 16 mm panel-mount momentary button (#1504) | 2 | 0.95 | 1.90 | V | [www.adafruit.com](https://www.adafruit.com/product/1504) |
| 11 | Adafruit Li-ion pack 3.7 V 4400 mAh (#354) | 1 | 19.95 | 19.95 | V | [www.adafruit.com](https://www.adafruit.com/product/354) |
| 12 | STEMMA QT/Qwiic 100 mm cable (#4210) | 3 | 0.95 | 2.85 | V | [www.adafruit.com](https://www.adafruit.com/product/4210) |
| 13 | Hammond 1554E2GY IP68 polycarbonate box | 1 | 21.95 | 21.95 | P | [www.digikey.com](https://www.digikey.com/en/products/detail/hammond-manufacturing/1554E2GY/2359929) |
| 14 | Waterproof USB-C panel jack + SMA bulkhead | 1 | 9.00 | 9.00 | E | EST |
| 15 | 5/8in-11 coupler/standoff + pole bracket | 1 | 15.00 | 15.00 | E | EST |
| 16 | AdirPro 2 m aluminum rover rod | 1 | 66.49 | 66.49 | P | [www.walmart.com](https://www.walmart.com/ip/AdirPro-2-m-Two-Piece-GPS-Rover-Rod-Green/15336007812) |
| 17 | Phone/data-collector pole clamp | 1 | 20.00 | 20.00 | E | EST |
| 18 | Wire, JST, standoffs, misc | 1 | 15.00 | 15.00 | E | EST |
| | **Total** | | | **822.24** | | V $674.80 / P $88.44 / S $0.00 / E $59.00 |

### C. Classic-SPP DevKitC rover (Android SW Maps over SPP), no tilt

| # | Item | Qty | Unit $ | Line $ | Basis | Source |
|---|---|---|---|---|---|---|
| 1 | Espressif ESP32-DevKitC-32E (DigiKey/Mouser list) | 1 | 10.00 | 10.00 | S | [www.digikey.com](https://www.digikey.com/en/products/detail/espressif-systems/ESP32-DEVKITC-32E/12091810) |
| 2 | SparkFun Quadband GNSS RTK Breakout LG290P (GPS-26620) | 1 | 189.95 | 189.95 | V | [www.sparkfun.com](https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html) |
| 3 | ArduSimple Budget Survey Multiband antenna (price shown as 89; currency/bands not verified) | 1 | 89.00 | 89.00 | S | [www.ardusimple.com](https://www.ardusimple.com/product/survey-gnss-multiband-antenna/) |
| 4 | SparkFun SMA-M to TNC-M 300 mm cable (CAB-21739) | 1 | 19.50 | 19.50 | V | [www.sparkfun.com](https://www.sparkfun.com/reinforced-interface-cable-sma-male-to-tnc-male-300mm.html) |
| 5 | Adafruit BQ24074 USB/DC/Solar charger (#4755) | 1 | 14.95 | 14.95 | V | [www.adafruit.com](https://www.adafruit.com/product/4755) |
| 6 | Pololu S9V11F3S5 3.3 V buck-boost | 1 | 5.95 | 5.95 | V | [www.pololu.com](https://www.pololu.com/product/2872) |
| 7 | Adafruit MAX17048 fuel gauge (#5580) | 1 | 5.95 | 5.95 | V | [www.adafruit.com](https://www.adafruit.com/product/5580) |
| 8 | Adafruit 0.96in 128x64 OLED STEMMA QT (#326) | 1 | 17.50 | 17.50 | V | [www.adafruit.com](https://www.adafruit.com/product/326) |
| 9 | Adafruit 16 mm panel-mount momentary button (#1504) | 2 | 0.95 | 1.90 | V | [www.adafruit.com](https://www.adafruit.com/product/1504) |
| 10 | Adafruit Li-ion pack 3.7 V 6600 mAh (#353) | 1 | 24.50 | 24.50 | V | [www.adafruit.com](https://www.adafruit.com/product/353) |
| 11 | LeMotech IP67 ABS box 100x100x75 mm | 1 | 9.99 | 9.99 | S | [www.amazon.com](https://www.amazon.com/dp/B0D97HXF4P) |
| 12 | 5/8in-11 insert/coupler | 1 | 10.00 | 10.00 | E | EST |
| 13 | AdirPro 2 m aluminum rover rod | 1 | 66.49 | 66.49 | P | [www.walmart.com](https://www.walmart.com/ip/AdirPro-2-m-Two-Piece-GPS-Rover-Rod-Green/15336007812) |
| 14 | Wire, Qwiic cables, misc | 1 | 12.00 | 12.00 | E | EST |
| | **Total** | | | **477.68** | | V $280.20 / P $66.49 / S $108.99 / E $22.00 |

Optional add-on (any option): a local base/rover radio link.
- Holybro SiK V3 pair: 2 x $58.99 = $117.98 (V).
- SparkFun LoRaSerial kit (pair): $179.95 (V).

## Open items before ordering

- Re-check every **P** and **S** price. Shipping and tariffs are excluded.
- Confirm E6 band support and the 5/8"-11 thread on any Beitian or ArduSimple budget antenna. BT-160 is unpriced and has unknown bands.
- Confirm the RTK Everywhere binary size against 4 MB boards (Options A and C). See PINOUTS.md §0.
