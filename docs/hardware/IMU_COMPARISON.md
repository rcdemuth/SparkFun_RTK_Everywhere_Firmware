# Low-cost IMUs for GNSS-fused pole tilt (DIY RTK pole, ESP32, under $75)

Prepared for Robert DeMuth. Research date **2026-12-22**. This revises the 2026-12-21 comparison in `rcdemuth/esp32bt-bridge` (`docs/hardware/IMU_COMPARISON.md`). Every spec cites a source in section 7. Every price gives a URL and the date it was seen. Prices are single-unit USD, before shipping, tax and tariffs.

Conventions:
- **"seen 12-22"**: I loaded the page myself on 2026-12-22.
- **"snippet"**: the number appeared in a search-result excerpt, but the page itself did not load (Cloudflare or a login wall). Treat it as unverified.
- **"prior 12-21"**: carried over from the 2026-12-21 report and not re-checked today.
- **n/p**: the vendor does not publish the figure.

## 1. Bottom line

1. **Accelerometer bias sets roll/pitch accuracy. Gyro bias instability sets how long heading holds between GNSS-observable motions.** Each 1 mg of accelerometer bias is 0.057° of tilt; 10 mg is 0.57° (computed: asin(b/1 g)). On a 2.0 m pole, 0.1° of tilt error moves the tip 3.5 mm. A heading error δψ at tilt θ moves the tip L·sinθ·δψ: 1° at 15° tilt is about 9 mm, and 5° at 15° is about 45 mm (computed). Raw consumer and industrial chips ship with typical zero-g offsets of ±10 to ±20 mg [ISM][LSMV][ICM426][BMI270], so they need calibration. Factory-calibrated modules (Hipnuc, Yesense) do that work for you.
2. **No sub-$75 part does single-antenna GNSS heading by itself.** The IM19 does, for $199.95 [SF-IM19]. Under $75 you get attitude plus raw IMU data, and the ESP32 runs the GNSS/IMU filter (see TILT_EKF_NOTES.md).
3. **Corrections to the 2026-12-21 report:**
   - **Yesense YIS100 is not discontinued.** Its product page is live: YIS100-A, 0.5° roll/pitch, gyro BI 10°/h, UART and I2C [YIS100].
   - **The YIS130 is cheaper than reported.** It is on AliExpress at $46.79 to $61.79 [Ali-YIS].
   - **The Hipnuc CH0X0 (CH010/CH020/CH040) family is missing from Hipnuc's current English product menu** (HI02, HI05, HI06, HI12, HI13, HI14, HI70 are listed) [HIP-WEB]. Its datasheet is still downloadable [CH0X0]. The CH100 does not appear anywhere on Hipnuc's site.
   - **SMT soldering costs accuracy on Hipnuc's solder-down modules.** The HI05 static pitch/roll is 0.1° typ before SMT but 0.3° typ after, and its accelerometer initial bias goes from 1 mg to 5 mg typ [HI05]. The HI02 is similar [HI02], and the CH0X0 datasheet warns that values "may be affected after soldering" [CH0X0]. The connectorized **HI12** avoids this [HI12].
   - **The LSM6DSV16X zero-g offset is published:** ±12 mg typ [LSMV]. The LSM6DSV16X register bit fields marked "verify" in `St6AxisImu.h` are confirmed (IMU_DRIVER_FACTS.md §4).
   - **The Murata SCH16T-K01 fits the budget as a bare chip,** about $54 to $66 at DigiKey (snippet), but it needs your own PCB [DK-SCH].

## 2. Ranking for tilt with GNSS-aided heading

The ranking weighs, in order: (a) accelerometer bias after the vendor's own calibration, (b) gyro bias instability and ARW, (c) raw, timestamped gyro and accel available for your own ESKF, and (d) verified price and how easy it is to buy.

| Rank | Part | Why | Main risk |
|---|---|---|---|
| 1 | **Hipnuc HI12S2** (6-axis, low-noise, connectorized 22×22×10 mm) | Factory-calibrated −40 to 85 °C. Static pitch/roll 0.1° typ / 0.15° max. Accel initial bias 1 mg typ RMS. Gyro BI 1.5 to 2.2°/h, ARW 0.10 to 0.12°/√h. Accel noise 0.05 mg/√Hz. HI91 binary stream with float gyro and accel. No SMT penalty [HI12] | **Price unverified.** Quote needed |
| 1b | **Hipnuc CH040** (SMT 25×20 mm) | BI 1.6°/h, ARW 0.25°/√h, accel BI 18 µg. Static and dynamic 0.1° typ / 0.2° max. Same HI91 protocol [CH0X0] | Price unverified. Not on the current English product menu. Soldering may degrade accuracy |
| 2 | **Yesense YIS130** (SMT 14.3×11.8 mm) | 0.15° roll/pitch, 0.3° no-reference heading, factory error compensation [YIS130]. **Verified price** $46.79 to $61.79 [Ali-YIS] | Gyro and accel noise and bias not published. Protocol known only from vendor-derived ROS code. Datasheet only through sales |
| 3 | **Murata SCH16T-K01** (bare chip, SafeSPI) | Best gyro in reach: BI 0.3 typ / 0.5°/h, noise 0.0004 to 0.0006 °/s/√Hz, ARW 0.015°/√h. Accel offset over −40 to 110 °C ±0.02 m/s² typ (about 2 mg) [SCH-DS][SCH-FLY] | Needs a custom PCB and a SafeSPI driver. Price is a snippet. Not detailed further here |
| 4 | **ST ISM330DHCX** (Adafruit 4502) | **Best budget pick.** $19.95. BI 3°/h, ARW 0.21°/√h. Rate noise 5 mdps/√Hz, accel 60 µg/√Hz. −40 to 105 °C [ISM][ADA4502] | Zero-g offset ±10 mg typ (±65 max). You must run a 6-position plus temperature calibration |
| 5 | **WitMotion HWT901B-TTL** | Plug-and-play, IP68 housing, "0.1° statically" [WIT-HWT901B], $62.00 | MPU9250-based. Gyro over the 0x55 stream is quantized to 0.061 °/s/LSB (2000/32768), which is coarse for bias estimation. No published BI. Magnetometer heading is unusable near steel |
| 6 | ST LSM6DSV16X, ISM6HG256X / ISM6HGK256X (2025-26), ASM330LHHX, LSM6DSOX | Same register family. BI 3°/h on the ISM6HG and ASM parts [ISM6HG][ISM6HGK][ASMX] | Same calibration burden as rank 4. The new ISM6HG boards were "expected ... by November 2026" [EEN] |
| 7 | TDK ICM-42688-P | 2.8 mdps/√Hz, 65 to 70 µg/√Hz [ICM426] | Zero-g ±20 mg and ZRO ±0.5 °/s. BI not published. AliExpress modules may carry clones ("ICM42686P compatible") [Ali-ICM] |
| - | Not recommended for 0.1 to 0.3° tilt | BMI088, BMI270, ICM-20948, ICM-45686, WT901C, WT61/WT61C, BNO085/BNO086, CEVA FSM300, Yesense YIS100 | See table 3/4 |
| - | Over budget | FMI IM19 ($199.95), WitMotion HWT9073-485 ($477), ADI ADIS16470/16500, Hipnuc HI14/HI15/N300 | |

**Best budget pick:** ST ISM330DHCX on Adafruit 4502 ($19.95, seen 12-22), with your own calibration and ESKF. **Best verified-price factory-calibrated module under $75:** Yesense YIS130 ($46.79 to $61.79, seen 12-22). **Best overall if the quote fits:** Hipnuc HI12S2 (or the CH040).

## 3. Raw 6-axis IMUs (you write the fusion)

| Part | Gyro noise density | Gyro BI | Accel noise | Accel zero-g offset (typ) | Interface / addr | VDD | Typical breakout, price (URL, date) | Calibration needed |
|---|---|---|---|---|---|---|---|---|
| ST ISM330DHCX | 5 mdps/√Hz typ, 8 max | 3°/h; ARW 0.21°/√h | 60 µg/√Hz | ±10 mg (±65 max); ZRO ±1 dps | I2C 0x6A/0x6B, SPI, I3C | 1.71 to 3.6 V [ISM] | Adafruit 4502 **$19.95** [ADA4502] seen 12-22. SparkFun SEN-19764 **$25.50** [SF19764] seen 12-22 | 6-pos accel + temperature; gyro bias online |
| ST ISM6HG256X (2025) / ISM6HGK256X (Sep 2026) | 4.5 typ / 5.5 max mdps/√Hz | 3°/h | low-g 65 µg/√Hz typ (HGK) | ±10 mg (±65 max); ZRO ±0.5 dps | I2C/SPI; WHO_AM_I 0x75 (HGK) | n/p here | ST adapter boards announced, "expected ... by November 2026" [EEN]. Price not found | Same |
| ST ASM330LHHX | 5 typ / 12 max mdps/√Hz | 3°/h; accel BI 40 µg | 60 µg/√Hz | ±20 mg | I2C/SPI; WHO_AM_I 0x6B | 1.71 to 3.6 V [ASMX] | STEVAL-MKI212V1 $17.04 DigiKey [DK212] prior 12-21 | Same |
| ST LSM6DSV16X | 2.8 mdps/√Hz | n/p | 60 µg/√Hz HP | **±12 mg** | I2C 0x6A/0x6B; WHO_AM_I 0x70 | 1.71 to 3.6 V [LSMV] | SparkFun SEN-21325 **$24.54**; Micro SEN-21336 **$25.50** [SF21325][SF21336] seen 12-22 | Same. On-chip SFLP is 1.5° static, so do not use it for tilt [LSMV] |
| ST LSM6DSV320X / LSM6DSK320X (2025-26) | 3.8 mdps/√Hz | n/p | 60 µg/√Hz | ±12 mg | WHO_AM_I 0x75 (DSK320X) | n/p here | Not priced | Same |
| ST LSM6DSOX | 3.8 mdps/√Hz | n/p | 70 µg/√Hz (±2 g) | ±20 mg | WHO_AM_I 0x6C | 1.71 to 3.6 V [LSMOX] | Adafruit 4438 **$11.95** [ADA4438] seen 12-22 | Same |
| TDK ICM-42688-P | 2.8 mdps/√Hz | n/p | 65 XY / 70 Z µg/√Hz | ±20 mg (board level); ZRO ±0.5 dps | I2C 0x68/0x69, SPI; WHO_AM_I 0x47 | 1.71 to 3.6 V [ICM426] | AliExpress modules $16.65 / $25.09 / $57.99 [Ali-ICM] seen 12-22 (genuineness unknown) | Same |
| TDK ICM-45686 | 3.8 mdps/√Hz | n/p | 70 to 80 µg/√Hz | n/p in extracted text | I2C 0x68, SPI, I3C | 1.71 to 3.6 V [ICM456] | EV_ICM-45686 $36.69 DigiKey [DK45686] prior 12-21 | Same |
| TDK ICM-20948 (9-axis) | 15 mdps/√Hz | n/p | 230 µg/√Hz | ±25 mg component, **±50 mg board** | I2C/SPI; WHO_AM_I 0xEA | 1.71 to 3.6 V [ICM209] | SparkFun SEN-15335 **$21.95** [SF15335] seen 12-22 | Too noisy. Not recommended |
| Bosch BMI270 | 7 mdps/√Hz (performance mode) | n/p | 160 µg/√Hz | ±20 mg | I2C/SPI; CHIP_ID 0x24. **Needs config blob** | 1.71 to 3.6 V [BMI270] | SparkFun SEN-22397 **$14.95** [SF22397] seen 12-22 | Not recommended |
| Bosch BMI088 | 14 mdps/√Hz | n/p | 160 to 190 µg/√Hz | 20 mg | I2C/SPI (separate accel and gyro dies) | 2.4 to 3.6 V [BMI088] | Seeed Grove 101020584 **$28.15** (page also shows $31.99) [SEEED088] seen 12-22 | Not recommended |
| Murata SCH16T-K01 | 0.4 to 0.6 mdps/√Hz | 0.3 typ / 0.5 °/h | 0.8 (mm/s²)/√Hz, about 80 µg/√Hz | ±0.02 m/s² typ over temp (about 2 mg) | SafeSPI 2.0, 20-bit frames | 3.0 to 3.6 V (eval board) [SCH-DS][SCH-FLY] | Chip $53.85 (K01-10), $63.21 (K01-1), $65.75 (K01-004) at DigiKey; Mikroe 6DOF IMU 26 Click $165 [DK-SCH] (snippet) | Light: mounting only. Accel still worth a 6-position check |
| ADI ADIS16500 / 16470 | - | 8.1°/h (16500) | - | - | SPI | 3 to 3.6 V | ADIS16500 "1ku from $336.19" [ADI16500]. ADIS16470AMLZ $547.56 DigiKey (snippet) | **Over budget** |

## 4. Modules with on-board fusion (AHRS/VRU)

| Part | Gyro BI / ARW | Accel bias / noise | Static roll/pitch | Interface, default | Voltage | Price (URL, date) | Calibration needed |
|---|---|---|---|---|---|---|---|
| **Hipnuc HI12S2 / S3** | X 2.2, Y 1.5, Z 1.7°/h typ; ARW 0.10 to 0.12°/√h | Initial 1 mg typ RMS (2 max); ND 0.05 mg/√Hz; BI 9 to 16 µg | **0.1° typ / 0.15° max**; dynamic 0.2/0.3 | 2×UART or UART+CAN (Molex). 115200, HI91, 100 Hz class | VDD 3.2 to 5.5 V; I/O ≤3.6 V | **Unverified.** Quote [HIP-WEB] | Mounting/pole axis only |
| Hipnuc HI12M0 / H1 / H2 | 1.5 to 3.2°/h depending on axis/variant | 1 mg typ RMS; ND 0.10 to 0.20 mg/√Hz | 0.1 / 0.15 | same | same [HI12] | Unverified | same |
| **Hipnuc CH040** (CH040MP adds mag + baro) | 1.6°/h; ARW 0.25°/√h | Accel BI 18 µg; initial bias 10 mg max; temp variation 1 typ / 5 max mg | 0.1 / 0.2 (static and dynamic) | UART 115200 8N1, HI91, 100 Hz; CAN 500k CANopen | 3.2 to 5.5 V [CH0X0] | Amazon CH040MP "Currently unavailable" [AMZ-CH040] seen 12-22. Otherwise unverified | Post-solder offset check |
| Hipnuc CH010 | 3°/h; ARW 0.42°/√h | BI 30 µg; repeatability 0.34 mg | 0.1 / 0.2 | same | same [CH0X0] | Unverified | same |
| Hipnuc HI05 (SMT 15×15) | 1.5°/h (Y) | 1 mg pre-SMT, **5 mg after SMT** typ | **0.3° typ after SMT** | 4×UART, 115200 | 3.2 to 5.5 V [HI05] | Unverified | Post-solder accel cal |
| Hipnuc HI02 (low cost SMT) | 3.2°/h (Y); ARW 0.82°/√h | BI 0.032 mg | 0.1 pre-SMT, **0.3 typ / 0.5 max post-SMT** | UART 115200, ≤200 Hz | 3.2 to 5.5 V [HI02] | Unverified | same |
| Hipnuc CH100 | - | - | - | - | - | Not on Hipnuc's site; treat as superseded (unverified) | - |
| **Yesense YIS130** | n/p | n/p | **0.15°**; 0.3° no-reference heading | UART, CAN, sync input. Protocol header `59 53` | n/p | AliExpress **$46.79**, **$47.17**, **$61.79** [Ali-YIS] seen 12-22 | Mounting only (per vendor) |
| Yesense YIS100-A | 10°/h | BI 0.03 mg | 0.5° (dynamic) | UART + I2C, 9.3×9.5 mm | n/p | Not priced | Not adequate |
| Yesense YIS810 | n/p | n/p | n/p | SMT | n/p | AliExpress $56.09 [Ali-YIS] seen 12-22 | Unknown; datasheet not retrieved |
| **WitMotion HWT901B** (TTL/232/485/CAN) | n/p | 0.005 g stability (Amazon) | "0.1° statically" | TTL 0x55 protocol, default 9600, 10 Hz | see note | TTL **$62.00**, 232 $63, 485 $65, CAN $75 [WIT-HWT901B] seen 12-22 | Level-surface accel cal command (CALSW=1) |
| WitMotion WT901C | n/p | 0.01 g accuracy | 0.05° headline vs **0.2° in table** [WT901C] | TTL 9600, 0x55 | 5 to 36 V | TTL **$23.90** [WIT-WT901C]; Amazon $38.90 [AMZ-CH040] seen 12-22 | Not adequate |
| WitMotion WT61 / WT61C (MPU6050) | n/p | n/p | "0.2° accuracy" | UART 0x55 (WT61 temperature formula differs) | n/p | WT61 **$15.90**, WT61C-TTL **$19.90** [WIT-WT61][WIT-WT61C] seen 12-22 | Not adequate |
| WitMotion HWT9073-485 | n/p | - | 0.001° claimed; 0.03° over temperature | RS485 Modbus ("High precision Modbus Protocol") | - | **$477.00** (485), $495 (CAN) [WIT-9073] seen 12-22 | Over budget |
| CEVA BNO085 / BNO086 | n/p | n/p | GRV 1.5° static, 2.5° dynamic. "In practice ... typically accurate to 5˚" | I2C/SPI/UART-SHTP/**UART-RVC 115200, 100 Hz** | 2.4 to 3.6 V [BNO] | Adafruit 4754 **$29.50** [ADA4754]; SparkFun SEN-22857 **$34.95** [SF22857] seen 12-22 | Not adequate (electronic bubble only) |
| CEVA FSM300 / FSM305 | BNO08x inside | - | RV 1.0° static / 3.0° dynamic (brief) | UART-RVC etc. | 2.4 to 3.6 V [FSM] | $64.48 on a 2018 DigiKey highlight page (stale; unverified) | Not adequate |
| FMI IM19 (reference: true tilt) | - | accel bias ±5 mg | ±0.05° attitude, ±0.5° heading; 1 cm to 30° tilt | 3 UART, `fmi` binary + `AT+` | 3.0 to 3.6 V, 130 mA [IM19-PIG] | SparkFun SEN-30381 **$199.95** [SF-IM19] seen 12-22 | Shake init, needs PPS + RTK fix |

Note on HWT901B voltage: the store page lists 9 to 36 V for TTL/232/485, and an Amazon listing says 5 to 36 V (prior 12-21). Confirm with WitMotion before you power it from a 5 V rail.

## 5. Which need calibration, and what kind

- **Raw ST/TDK/Bosch/Murata chips** need three things:
  1. **Accelerometer bias and scale.** Use a 6-position calibration (each axis up and down) at room temperature, plus a temperature model if you need 0.1° across seasons. ST lists ±0.1 mg/°C typ accel offset drift for the ISM330DHCX (prior 12-21); TDK lists ±0.15 mg/°C for the ICM-42688-P [ICM426].
  2. **Gyro bias,** estimated online by the ESKF.
  3. **Sensor-to-pole misalignment.** Spin the pole about its own axis on a fixed tip, or average readings at 0° and 180° pole rotation.
- **Hipnuc and Yesense** are factory-calibrated over temperature [CH0X0][HI12][YIS130]. You still need the mounting/pole-axis offset. On SMT modules, add a post-solder level check: Hipnuc itself recommends "online offset calibration" when its mounting guidance cannot be followed [CH0X0].
- **WitMotion:** run the level-surface accelerometer calibration (CALSW = 0x01, then save) [WIT-STD]. Ignore magnetometer calibration on a steel pole.
- **BNO08x/FSM30x:** CEVA's dynamic calibration runs on-chip, but the accuracy ceiling is still 1 to 1.5° [BNO][FSM].

## 6. What is still unverified

- **All Hipnuc prices** (CH010, CH040, HI02, HI05, HI12, HI13). Tmall needs a login, AliExpress only lists the $510+ N300WP and HI15, and the Amazon CH040MP listing is unavailable. Get a quote.
- **YIS130:** voltage, baud, output rate, and gyro/accel noise. The datasheet is "please contact us" [YIS130]. The protocol facts come from vendor-derived ROS code, not a Yesense manual.
- **SCH16T prices** (DigiKey snippets only), the ISM6HG adapter-board price, and the ADIS prices (snippets).
- **HWT901B supply-voltage conflict.** Also, whether WitMotion's GYRORANGE register changes the 0x52 scaling.
- **Vendor accuracy claims.** None of the Chinese modules' roll/pitch numbers were independently tested. Bench-check against a precision level before you trust 0.1°.

## 7. Sources

All accessed 2026-12-22 unless marked prior 12-21.

- [ADA4438] Adafruit LSM6DSOX 4438: https://www.adafruit.com/product/4438
- [ADA4502] Adafruit ISM330DHCX 4502: https://www.adafruit.com/product/4502
- [ADA4754] Adafruit BNO085 4754: https://www.adafruit.com/product/4754
- [ADI16500] ADI ADIS16500 product page (snippet): https://www.analog.com/en/products/adis16500.html
- [Ali-ICM] AliExpress search "icm42688p module": https://www.aliexpress.com/w/wholesale-icm42688p-module.html (items 3256813665510880, 3256809409946515, 3256813432205721)
- [Ali-YIS] AliExpress search "yis130": https://www.aliexpress.com/w/wholesale-yis130.html. Listings: https://www.aliexpress.us/item/3256811718165298.html ($46.79), https://www.aliexpress.us/item/3256808886342769.html ($47.17), https://www.aliexpress.us/item/3256812373510522.html ($61.79), https://www.aliexpress.us/item/3256808564637870.html (YIS810 $56.09)
- [AMZ-CH040] Amazon HiPNUC CH040MP: https://www.amazon.com/Generic-Performance-IMU-AHRS-Synchronous/dp/B0D9KN7PBB ("Currently unavailable"; the page also showed a WT901C-TTL listing at $38.90)
- [ASMX] ST ASM330LHHX datasheet DS13197 Rev 9: https://www.st.com/resource/en/datasheet/asm330lhhx.pdf
- [BMI088] Bosch BMI088 datasheet BST-BMI088-DS000-19, rev 1.9: https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi088-ds001.pdf
- [BMI270] Bosch BMI270 datasheet BST-BMI270-DS000-08, rev 1.6 (Mar 2026): https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf
- [BNO] CEVA BNO08X datasheet 1000-3927 v1.17: https://www.ceva-ip.com/wp-content/uploads/BNO080_085-Datasheet.pdf
- [CH0X0] Hipnuc CH0X0 Series datasheet REV 1.6 (2025-3-13): https://download.hipnuc.com/datasheets/ch0x0_datasheet_en.pdf
- [DK-SCH] DigiKey SCH16T listings (search snippets): https://www.digikey.com/en/products/detail/murata-electronics/sch16t-k01-10/22966163, https://www.digikey.com/en/products/detail/murata-electronics/SCH16T-K01-1/22966162, https://www.digikey.com/en/products/detail/murata-electronics/SCH16T-K01-004/22966165, https://www.digikey.com/en/products/detail/mikroelektronika/MIKROE-6572/26762033
- [DK212] DigiKey STEVAL-MKI212V1 (prior 12-21): https://www.digikey.com/en/products/detail/stmicroelectronics/STEVAL-MKI212V1/16546736
- [DK45686] DigiKey EV_ICM-45686 (prior 12-21): https://www.digikey.com/en/products/detail/tdk-invensense/EV-ICM-45686/24883422
- [EEN] eeNews Europe, "ST advances smart sensing with new sustainable 6-axis IMUs" (2026-10-04): https://www.eenewseurope.com/en/st-advances-smart-sensing-with-new-sustainable-6-axis-imus/
- [FSM] CEVA FSM30X product brief: https://www.ceva-ip.com/wp-content/uploads/FSM300-Product-Brief-Refresh.pdf; DigiKey highlight: https://www.digikey.com/en/product-highlight/h/hillcrest-labs/fsm300-imu-module
- [HI02] Hipnuc HI02 datasheet REV 1.1: https://download.hipnuc.com/datasheets/hi02_datasheet_en.pdf
- [HI05] Hipnuc HI05 datasheet REV 1.3: https://download.hipnuc.com/datasheets/hi05_datasheet_en.pdf
- [HI12] Hipnuc HI12 datasheet REV 1.5: https://download.hipnuc.com/datasheets/hi12_datasheet_en.pdf
- [HIP-WEB] Hipnuc English site and contact page: https://www.hipnuc.com/en/contact.html
- [ICM209] TDK ICM-20948 datasheet DS-000189 rev 1.3 (SparkFun mirror): https://cdn.sparkfun.com/assets/7/f/e/c/d/DS-000189-ICM-20948-v1.3.pdf
- [ICM426] TDK ICM-42688-P datasheet DS-000347 rev 1.8 (mirror): https://mosaic-component-datasheets.s3.eu-north-1.amazonaws.com/9/TDK_Invensense-ICM-42688P.pdf
- [ICM456] TDK ICM-45686 datasheet DS-000577 (distributor mirror, prior 12-21): https://cdn.semikey.com/upload/pdfs/5d/e0/5de0227da298aa08047b1c8eafccab03.pdf
- [IM19-PIG] FMI IM19 Product Integration Guide v1.4.1: https://cdn.sparkfun.com/assets/6/c/c/a/0/IM19_Product_Integration_Guide_v1.4.1.pdf
- [ISM] ST ISM330DHCX datasheet DS13012 Rev 7: https://www.st.com/resource/en/datasheet/ism330dhcx.pdf
- [ISM6HG] ST ISM6HG256X datasheet DS15034 Rev 2 (Oct 2025): https://www.st.com/resource/en/datasheet/ism6hg256x.pdf
- [ISM6HGK] ST ISM6HGK256X datasheet DS15340 Rev 1 (Sep 2026): https://www.st.com/resource/en/datasheet/ism6hgk256x.pdf
- [LSMOX] ST LSM6DSOX datasheet DS12814 Rev 4: https://www.st.com/resource/en/datasheet/lsm6dsox.pdf
- [LSMV] ST LSM6DSV16X datasheet DS13510 Rev 4: https://www.st.com/resource/en/datasheet/lsm6dsv16x.pdf. Also LSM6DSV320X DS14623 Rev 3 and LSM6DSK320X DS15060 Rev 1: https://www.st.com/resource/en/datasheet/lsm6dsv320x.pdf, https://www.st.com/resource/en/datasheet/lsm6dsk320x.pdf
- [SCH-DS] Murata SCH16T-K01 datasheet 1640-21648-0037-E-0425 (distributor mirror; snippet): https://sensorsandpower.angst-pfister.com/fileadmin/products/datasheets/191/SCH16T-K01_1640-21648-0037-E-0425.pdf
- [SCH-FLY] Murata SCH16T-K01 flyer Rev 6 (snippet): https://www.murata.com/-/media/webrenewal/products/sensor/pdf/flyer/flyer-sch16t-k01.ashx
- [SEEED088] Seeed Grove BMI088: https://www.seeedstudio.com/Grove-6-Axis-Accelerometer-Gyroscope-BMI088.html
- [SF-IM19] SparkFun SEN-30381: https://www.sparkfun.com/sparkfun-9dof-imu-breakout-im19.html
- [SF15335] SparkFun SEN-15335 ICM-20948: https://www.sparkfun.com/sparkfun-9dof-imu-breakout-icm-20948-qwiic.html
- [SF19764] SparkFun SEN-19764 ISM330DHCX: https://www.sparkfun.com/sparkfun-6dof-imu-breakout-ism330dhcx-qwiic.html
- [SF21325] SparkFun SEN-21325 LSM6DSV16X: https://www.sparkfun.com/sparkfun-6dof-imu-breakout-lsm6dsv16x-qwiic.html
- [SF21336] SparkFun SEN-21336 Micro LSM6DSV16X: https://www.sparkfun.com/sparkfun-micro-6dof-imu-breakout-lsm6dsv16x-qwiic.html
- [SF22397] SparkFun SEN-22397 BMI270: https://www.sparkfun.com/sparkfun-6dof-imu-breakout-bmi270-qwiic.html
- [SF22857] SparkFun SEN-22857 BNO086: https://www.sparkfun.com/sparkfun-vr-imu-breakout-bno086-qwiic.html
- [WIT-9073] WitMotion HWT9073: https://witmotion-sensor.com/products/ahrs-built-accelerometer-in-mmc3630-mag-filed-chip-and-ip67-waterproof
- [WIT-HWT901B] WitMotion HWT901B: https://witmotion-sensor.com/products/military-grade-accelerometer-inclinometer-hwt901b-mpu9250-9-axis-gyroscope-anglexy-0-05-accuracy-digital-compass-air-pressure-altitude-rm3100-magnetometer-compensation-and-kalman-filtering
- [WIT-STD] WitMotion "WIT Standard Communication Protocol": https://wit-motion.gitbook.io/witmotion-sdk/wit-standard-protocol/wit-standard-communication-protocol
- [WIT-WT61] WitMotion WT61: https://witmotion-sensor.com/products/6-axis-mpu6050-moduler-tilt-sensor-high-stability-acceleration
- [WIT-WT61C] WitMotion WT61C: https://witmotion-sensor.com/products/wt61c-high-accuracy-accelerometer-sensor-6-axis-acceleration-for-arduino
- [WIT-WT901C] WitMotion WT901C: https://witmotion-sensor.com/products/mpu9250-high-precision-accelerometer-magnetometer-wt901c-for-pc-arduino-raspberry-pi
- [WT901C] WitMotion WT901C-TTL datasheet v23-0627 (prior 12-21): https://m.media-amazon.com/images/I/81KVNjp6KjL.pdf
- [YIS100] Yesense YIS100 page: https://www.yesense.com/yis100
- [YIS130] Yesense YIS130 page: https://www.yesense.com/yis130
