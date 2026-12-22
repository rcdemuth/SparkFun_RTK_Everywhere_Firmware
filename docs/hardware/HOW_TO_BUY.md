# How to buy the picks

Checked 2026-12-22. Prices are single-unit USD before shipping, tax and tariffs. Nothing has been ordered or sent.

## 1. Buy now (listed price, no quote needed)

| Part | Where | Price (seen 2026-12-22) | Notes |
|---|---|---|---|
| ST ISM330DHCX breakout | Adafruit 4502, https://www.adafruit.com/product/4502 | $19.95 | STEMMA QT/Qwiic. I2C default 0x6A (SA0 low). Also SparkFun SEN-19764 at $25.50: https://www.sparkfun.com/sparkfun-6dof-imu-breakout-ism330dhcx-qwiic.html |
| ST LSM6DSV16X breakout | SparkFun SEN-21325, https://www.sparkfun.com/sparkfun-6dof-imu-breakout-lsm6dsv16x-qwiic.html | $24.54 | Micro version SEN-21336 at $25.50 |
| ST LSM6DSOX breakout | Adafruit 4438, https://www.adafruit.com/product/4438 | $11.95 | Budget raw IMU (ZRO ±1 dps, zero-g ±20 mg) |
| Yesense YIS130 | AliExpress listings: https://www.aliexpress.us/item/3256811718165298.html ($46.79), https://www.aliexpress.us/item/3256808886342769.html ($47.17), https://www.aliexpress.us/item/3256812373510522.html ($61.79, titled "YESENSE Yuansheng Innovation") | $46.79 to $61.79 | Bare SMT module (14.3×11.8 mm). Ask the seller whether an evaluation board or carrier is included. Yesense's official small-batch store is on Taobao (below) |
| WitMotion HWT901B-TTL | WitMotion store: https://witmotion-sensor.com/products/military-grade-accelerometer-inclinometer-hwt901b-mpu9250-9-axis-gyroscope-anglexy-0-05-accuracy-digital-compass-air-pressure-altitude-rm3100-magnetometer-compensation-and-kalman-filtering | $62.00 (TTL); $63 (232); $65 (485); $75 (CAN) | Order the **TTL** variant for direct ESP32 UART. Confirm the supply voltage first (9 to 36 V vs 5 to 36 V conflict) |
| WitMotion WT901C-TTL / WT61 | WitMotion store | $23.90 / $15.90 | Bench and comparison use only |
| ICM-42688-P module | AliExpress, e.g. https://www.aliexpress.us/item/3256809409946515.html ($25.09) | $16.65 to $57.99 | Clones and "compatible" parts are listed alongside. Check WHO_AM_I (0x47) on arrival |
| BNO086 / BNO085 | SparkFun SEN-22857 $34.95; Adafruit 4754 $29.50 | | Electronic bubble only |
| FMI IM19 (if the budget moves) | SparkFun SEN-30381, https://www.sparkfun.com/sparkfun-9dof-imu-breakout-im19.html | $199.95 | Drop-in with RTK Everywhere `Tilt.ino` |
| Murata SCH16T-K01 bare chip | DigiKey 490-SCH16T-K01-… (search snippets show $53.85 to $65.75 at qty 1) | **UNVERIFIED** | Page blocked to automated browsers. Open it yourself. Needs your own PCB |

## 2. Get a quote

### 2.1 Hipnuc (CH040, CH010, HI12, HI05, HI02)

Hipnuc's legal name is Beijing Hipnuc Electronic Technology Co., Ltd., per the CH0X0 EVK manual. Contact details were read from the Hipnuc site on 2026-12-22.
- **Website:** https://www.hipnuc.com/en/ ; contact page https://www.hipnuc.com/en/contact.html
- **Overseas sales email:** **overseas1@hipnuc.com** (English site and every datasheet's "Contact information" section).
- **Chinese-site email:** sales@hipnuc.com. Technical support: support@hipnuc.com (Chinese contact page; the EVK manual also lists support@hipnuc.com).
- **Phone, WeChat and WhatsApp:** +86 158 0150 1203 ("Tel&Wechat&WhatsApp:008615801501203"). Office: +86 010 6972 6346.
- **Official Tmall store:** https://hipnuc.tmall.com, which redirects to https://hipnuc.world.tmall.com. It needs a Taobao/Tmall login and China shipping or a forwarder. Prices were not visible without login.
- **AliExpress:** only third-party listings were found, all high-end: HI15 $526.59 and N300WP $510.39. No CH040, HI12 or HI05 listing found on 2026-12-22.
- **Amazon:** the "HiPNUC CH040MP" listing (ASIN B0D9KN7PBB) showed "Currently unavailable" on 2026-12-22.
- **Distributors:** no US distributor found. GitHub examples and the datasheets point only to Hipnuc directly.

Things to ask Hipnuc:
1. **Which product replaces the CH0X0?** It is missing from the current English product menu.
2. **Unit price at qty 2 and qty 10** for the HI12S2-MI0-000 (2×UART, Molex) and the CH040 / HI05R2.
3. **The price of an evaluation board or a CH0X0_EVK / HI12 cable.**
4. **The "Command & Programming Manual" PDF** (English). It is not public.
5. **Lead time and shipping to the US,** and whether they ship by DHL/FedEx and include duties.
6. **HI12 vs CH040 static roll/pitch after mounting,** and whether the HI12 needs any user calibration.

### 2.2 Yesense (Wuhan Yuansheng Innovation Technology, 武汉元生创新科技有限公司)

Contact details were read from https://www.yesense.com/yis130 on 2026-12-22.
- **Product inquiry and purchase:** **sales@yesense.com**, phone +86 186 7402 0517.
- **Custom development and technical cooperation:** technical@yesense.com, phone +86 180 6258 9662.
- **Other business:** bd@yesense.com.
- **Small-batch purchase ("小批量购买"):** the official Taobao store linked from the product page, https://shop545427074.taobao.com/
- **Datasheet, protocol manual and YIS Manager software:** "请联系我们" (please contact us). Ask sales for the **YIS130 datasheet and communication protocol manual in English**, default baud and output rate, supply voltage, and whether a USB evaluation board exists for the YIS130 (the YIS100 has one).

### 2.3 WitMotion (Shenzhen WitMotion)

The store has list prices, so a quote is only needed for volume or for documentation questions.
- **Store:** https://witmotion-sensor.com (Shopify; also sells on AliExpress and Amazon).
- **Documentation and SDK:** https://wit-motion.gitbook.io/witmotion-sdk/ and https://github.com/WITMOTION
- **Email:** not captured from an official page today. Use the store's contact form at https://witmotion-sensor.com/pages/contact (the page path follows the Shopify default and was **not opened**; if it does not load, use the "Contact" link in the store footer).
- Ask: the HWT901B-TTL supply-voltage range, whether `GYRORANGE` (reg 0x20) changes the 0x52 scaling, and the gyro bias instability (not published).

## 3. Quote request template (copy, edit, send yourself)

> **Subject:** Quote request: HI12S2 / CH040 IMU, qty 2 and 10, shipped to USA
>
> Hello,
>
> I am building a GNSS RTK survey rover with tilt compensation (ESP32 host, UART at 3.3 V logic). I would like a quotation for:
>
> 1. HI12S2-MI0-000 (2×UART, Molex), qty 2 and qty 10
> 2. CH040 (or its current replacement, if CH0X0 is no longer offered), qty 2 and qty 10
> 3. One evaluation board or USB cable suitable for the above
>
> Please include unit price, shipping to [CITY, STATE ZIP], USA (DHL/FedEx), lead time, and whether import duties are included.
>
> Could you also send the English "Command & Programming Manual" for these modules, and confirm:
> - default UART settings (I understand 115200 8N1, HI91 at 100 Hz)
> - typical static pitch/roll accuracy after mounting, and any recommended user calibration
> - whether HI91 accelerometer and gyroscope fields are temperature-compensated (calibrated) values
>
> Payment by [PayPal / credit card / wire] is preferred.
>
> Thank you,
> Robert DeMuth
> [phone] | [email]

Send to: overseas1@hipnuc.com

For **Yesense**, send to sales@yesense.com. Use the same text, but replace the part list with "YIS130, qty 2 and qty 10, plus evaluation board" and ask for the "YIS130 datasheet and communication protocol manual (English)". A short Chinese line can help: "您好，我想询价 YIS130 两片和十片，以及评估板，并索取英文数据手册和通信协议，谢谢。" (Hello, I would like a quote for YIS130 at two and ten pieces plus an evaluation board, and request the English datasheet and communication protocol. Thank you.)

## 4. Practical notes
- **Tariffs and shipping:** none of the prices above include these. AliExpress listings for the same part ranged from $46.79 to $61.79 on the same day, so check the seller's name ("YESENSE Yuansheng Innovation" was the only one naming the vendor).
- **SMT modules** (CH040, HI05, HI02, YIS130) need a carrier PCB, or the vendor EVK. Hipnuc's HI05 and HI02 datasheets show static accuracy dropping from 0.1° typ pre-SMT to 0.3° typ post-SMT. Ask whether hand soldering is acceptable: the CH0X0 datasheet says "not recommended ... to manually solder the module". The connectorized HI12 avoids both problems.
