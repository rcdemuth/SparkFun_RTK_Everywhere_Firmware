# GNSS boards with integrated IMU for tilt-compensated survey (≤ $200), verified 2026-12-22

Prices were seen on **2026-12-22** unless they are marked "(prior)". They exclude shipping and tax. AliExpress figures are cheapest-variant prices from aliexpress.us search-result cards; item pages were captcha-blocked, so the variant was not confirmed. **UNVERIFIED** means no primary confirmation. Exact commands and field layouts are in [GNSS_PROTOCOLS.md](GNSS_PROTOCOLS.md).

**Survey pole tilt vs vehicle INS.** These are different things. A pole-tilt solution outputs the **pole-tip** position while the pole is tilted, after a "rock the pole" initialization. A vehicle INS (UM981, Bynav M21, LC29H-BA, UM681A, and the K902/K922 as described by ComNav) aligns by driving and is not documented for pole use.

## 1. Bottom line

1. **Unicore UM981S is still the only sub-$200 multi-band board with a documented, primary-source pole-tilt mode.** Commands are `CONFIG INS SLANTMEAS` and `CONFIG ANTENNADELTAHEN <pole m>`; output is `SLANTAPA` (pole-tip lat/lon/height + tilt angle/azimuth) [U9][U10]. AliExpress UM981S boards cost **$166.49-$222.79** [A5]; gnss.store charges €245 [G1]. Tilt arrives in a Unicore log, **not GGA**, so the ESP32 must splice it into GGA.
2. **ComNav K922 / K902 dev boards ($111.59-$194.89 on AliExpress)** carry an IMU plus E6/HAS claims. ComNav describes the IMU as GNSS/INS fusion for outages, **not pole tilt**, and no command set is public. Only the K803D sheet claims "Auto-IMU for 60° tilt compensation" [C6]. **Tilt on the K9 series is UNVERIFIED.**
3. **Bynav M21 (RTK + IMU) boards from €150 (gnss.store)** are a deeply coupled vehicle INS. Bynav UG017 has INS lever arm and profile commands but **no pole-tilt mode** [B1][G2].
4. **The LG290P + FMI IM19 route works today in RTK Everywhere (`Tilt.ino`), but costs more than $200.** SparkPNT Flex LG290P + IM19 is $249.95, the Flex pHAT is $274.95, and the IM19 breakout alone is $199.95 [P3].
5. **The fork's `GNSS_Tilt_Integrated.ino` command strings for UM981, ComNav and Bynav match nothing in any manual retrieved.** See GNSS_PROTOCOLS.md §9.

## 2. Candidates

| Product | GNSS | IMU / tilt | How tilt is enabled | Tilt output | Price (2026-12-22) | ≤ $200, multi-band, pole tilt? |
|---|---|---|---|---|---|---|
| **AliExpress UM981S boards** (titles include "UM981S RTK GNSS Module IMU INS Tilt Surveying Board", "UM981S INS inertial guidance ...") | UM981S: UM980 bands incl. E6 | Built-in IMU, **pole tilt (documented)** | `CONFIG IMUTOANT OFFSET ...` (once) → `SAVECONFIG`; each boot `CONFIG INS SLANTMEAS`, `CONFIG ANTENNADELTAHEN <m>`, `SLANTSTATUSA 1`; rock until `CONVERGENCE` [U10] §2 | `SLANTAPA ONCHANGED` / `SLANTAPB` (ID 514); status `SLANTSTATUSA` (ID 513); attitude `INSATTCOVSA` (ID 1449, ≤ 100 Hz) [U9] | **$166.49**, $176.79, $200.59, $222.79, $226.87, $238.09 [A5] | **Yes** (≤ $200 options exist; confirm the seller ships S-grade tilt firmware) |
| gnss.store UM981 boards (ELT0260/0261/0263) | UM981S or UM981-02 | as above (S) / vehicle INS (-02) | as above | as above | UM981S €245; UM981-02 €230 [G1] | No (price) |
| AliExpress UM981 (non-S) EVB boards, e.g. "EM-981DM", "EM-981D1/D2" | UM981 | **Vehicle INS** (enabled by default; aligns by driving above `CONFIG INS ALIGNMENTVEL`, default 5 m/s) [U11] §1.1, §1.12 | n/a for pole | `INSPVAXA` (ID 1465) [U11] | $148.44-$298.41 [A5] | No (not pole tilt) |
| **ComNav K922 dev boards** (AliExpress: "Sino K922 Full-Band GNSS RTK Development Board ... Integrated IMU", "Sinognss K922 with Imu Inertial Navigation Module ... Rtk Ppp Spp") | K922: full band incl. E6c*, dual-antenna heading, "PPP-B2b, PPP-HAS" [C1] | Onboard IMU: "seamless RTK positioning through GNSS/INS fusion ... during GNSS signal outages" [C1]. **Pole tilt not claimed** | **UNVERIFIED** (no public K9 command manual) | **UNVERIFIED** | $111.59, $121.89, $123.59, $142.69, $161.99, $165.99, $194.89 [A1] | Price yes, multi-band yes, tilt **UNVERIFIED** |
| ComNav K902 boards (listed with K922) | K902: as K922 without heading [C2] | Onboard IMU (as K922) | **UNVERIFIED** | **UNVERIFIED** | $161.79, $188.09 [A1] | as above |
| ComNav K803D | Full band incl. E6c | "**Auto-IMU for 60° tilt compensation**", "eliminating the need for manual [calibration]" (sheet Ver.2024.11.20) [C6] | **UNVERIFIED** (2019 reference manual has no IMU/tilt commands) [C4] | Sheet lists NMEA plus PTNL,PJK / PTNL,AVR / PTNL,GGK [C6]. Tilt sentence **UNVERIFIED** | No retail price found. AliExpress K803/K803S/K803D card $95.33 (variant **UNVERIFIED**) [A6] | Possibly. Needs the vendor manual |
| **Bynav M21** (gnss.store ELT0650-0659) | M21: GPS L1C/A/L1C/L2/L5, GAL incl. E6, L-band [G2] | "Deeply coupled IMU" vehicle INS [G2] | Lever arm `SETINSTRANSLATION ANT1 x y z`; `SETINSPROFILE` (LAND, FOOT, ...); `INSCALIBRATE RBV NEW 0.5` [B1] §3.3 | `INSPVAA` (ID 507), `INSATT`, `INSCALSTATUS` [B1] §4.2 | €150 board; €160 HAT / M.2 / mPCIe / dongle; €180+ smart antenna [G2] | Price yes. Pole tilt **not documented** |
| LG290P + FMI IM19 (SparkFun) | LG290P | IM19 external module, pole tilt (1 cm to 30°, 2 cm to 60°; prior) | RTK Everywhere `Tilt.ino` (see §3.2) | IM19 binary NAVI → firmware splices into GGA | SparkPNT Flex LG290P + IM19 $249.95; Flex pHAT $274.95; IM19 breakout $199.95 [P3] | No (price), but already supported |
| Quectel LC29H (BA) | L1/L5 only | Integrated IMU for **vehicle DR** (ADR/UDR) [Q4][Q8] | n/a | n/a | AliExpress $42.18-$88.45 [A4] | No |
| Unicore UM681A | L1/L5 only + 6-axis IMU (prior) | Automotive INS | n/a | n/a | AliExpress card $131.89 (undated snippet) | No |
| Allystar TAU951M-K2 | **L1/L5 only** | Distributor text: dual-band RTK "mit IMU ... Totalskompensation" [AL2] | **UNVERIFIED** | **UNVERIFIED** | AliExpress "TAU951M-K200" board $75.79 (undated snippet) | No (no L2/E6); tilt unverified |
| Dual-antenna heading boards (UM982, LG580P, Bynav M20D, PX1172RH) | various | **Heading, not pole tilt** | - | UNIHEADINGA / PQTMTAR / HEADINGA / PSTI | WTRTK-982 $117.90; M20D $62.90 [W1] | No (heading only) |

## 3. How tilt is enabled and output

### 3.1 Unicore UM981S (primary sources: *UM981/UM981S Commands and Logs Reference Book* R1.2 July 2025 [U9]; *UM981S Tilt Compensation Instructions* R1.1 Sept 2024 [U10])
Verbatim command sequence:
```
VERSIONA                                                   ; check the tilt-capable firmware ([U10] §1.2)
CONFIG IMUTOANT OFFSET -0.025 0.031 0.040 0.010 0.010 0.010 ; lever arm module->antenna phase centre, m (+ std) ([U9] §1.1)
SAVECONFIG                                                 ; lever arm persists in FLASH
CONFIG INS ANGLE 0 9000 18000                              ; only if mounted vertical/face-down, 0.01 deg ([U9] §1.2)
CONFIG INS SLANTMEAS                                       ; enable tilt, EVERY power-up ([U10] §2.2)
CONFIG ANTENNADELTAHEN 2.190                               ; pole length, phase centre -> tip, m, EVERY power-up
SLANTSTATUSA 1                                             ; status at 1 Hz, EVERY power-up
SLANTAPA ONCHANGED                                         ; pole-tip output after CONVERGENCE ([U10] §2.3)
```
Status sequence: WAITING → STATIC (hold the pole vertical) → RTKNOFIX (no fix) → MOVING (rock the pole with the tip planted) → INSBIGERR (keep rocking) → **CONVERGENCE** (ready). The first calibration should be done "with no magnetic interference" ([U10] §2.2). Other controls: `CONFIG INSRELIABILITY 1|4|7` and `101|107` (auto-init on/off), `ERASE IMUPARAM`, `CONFIG INS DISABLE`, `CONFIG INS RESET` ([U9] §1.3-1.6).

Example output (doc) and the field layout from [U9] Table 2-4 are in GNSS_PROTOCOLS.md §1.3:
`#SLANTAPA,39,GPS,FINE,2283,115797630,0,0,18,1;1,0,2283,115797600,40.07863686795,116.23635885107,34.229092,0.009176,0.008366,0.024702,24.016890,107.756493,0.000000,0*32d1306a`
→ valid=1, week, tow ms, **lat, lon, hgt (pole tip)**, lat/lon/hgt std (m), **slant angle 24.02°**, **slant azimuth 107.76°**.

Neither manual says whether GGA is also tilt-compensated (**UNVERIFIED**). For SW Maps/QField, rewrite GGA lat/lon/alt from SLANTAPA when `ValidFlag = 1`, the same way `Tilt.ino`'s `tiltApplyCompensationGGA()` does for the IM19. Note that SLANTAPA `Hgt` is not labelled ellipsoidal or MSL (**UNVERIFIED**). Compare it against GGA altitude plus geoid separation on the bench.

### 3.2 FMI IM19 via RTK Everywhere `Tilt.ino` (fork source, read-only) and the SparkFun IM19 library
- The IM19 runs at **115200** only ("It looks like the IM19 only supports 115200 baud", Tilt.ino header). It needs GGA, RMC and GST at **≥ 5 Hz** from the LG290P (or BESTPOSB/PSRVELB/GPGGA at 5 Hz from the UM980).
- The library prefixes every command with `AT+` (`snprintf(fullCommand, ..., "AT+%s", command)`, SparkFun_IM19_IMU_Arduino_Library.cpp line ~249). The firmware sends, in order (Tilt.ino ~337-403): `LOAD_DEFAULT`, `GNSS_PORT=PHYSICAL_UART2`, `NAVI_OUTPUT=UART1,ON`, optional install angle, `LEVER_ARM...` from the housing table, `CLUB_VECTOR=0,0,<pole length m>`, `GNSS_CARD=...`, `WORK_MODE=408`, `HIGH_RATE=DISABLE`, `MEMS_OUTPUT=UART1,OFF`, optional `CORRECT_HOLDER=ENABLE`, `SET_PPS_EDGE=RISING`, `AHRS=ENABLE`, `MAG_AUTO_SAVE=ENABLE`. Version: `AT+VERSION`.
- Output: binary NAVI on UART1, spliced into GGA by the firmware (prior). The `GPFMI` NMEA variant comes from the SparkFun breakout README (prior, not re-checked).

### 3.3 ComNav K803D / K902 / K922 and Bynav M21: what is and is not documented
- **ComNav:** the public *OEM Board Reference Manual* Rev 1.8 (2019) has no IMU or tilt commands. A grep for "tilt" finds only `$PTNL,AVR` yaw/tilt for moving-baseline RTK, controlled by `SET RECEIVERROLE` [C4] §4.4.1.3. K9 and K803D tilt commands are **UNVERIFIED**. Request the "K9 series command manual" from the seller before relying on it. The fork's `SET IMU ENABLE` / `SET POLEHEIGHT` / `$GNTLT` strings are not in that manual.
- **Bynav M21:** INS commands are documented (UG017 V2.1 §3.3): `SETINSTRANSLATION ANT1|ANT2|USER x y z [sd]`, `SETINSPROFILE ...FOOT...`, `INSCALIBRATE`, `SETINSROTATION`. Output `INSPVAA` (§4.2.16). There is **no pole-tilt/"slant" mode**: grep finds 0 hits for SLANT, POLE, ALIGNMENTMODE or INSCOMMAND [B1]. Using `SETINSTRANSLATION USER 0 0 -<pole>` to move the output point to the pole tip is a plausible experiment, but it is **untested and UNVERIFIED**, and INS alignment on a hand-held pole is not described.

## 4. Sources (accessed 2026-12-22)
- [U9] Unicore UM981/UM981S Commands and Logs Reference Book R1.2: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981S_Reference_Commands_Manual_EN_R1.2.pdf?v=1773302181
- [U10] Unicore UM981S Tilt Compensation Instructions R1.1: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981S_Instructions_for_Tilt_Compensation_EN_R1.1.pdf?v=1773302181
- [U11] Unicore UM981 Commands and Logs Reference Book R1.1: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981_Reference_Commands_Manual_EN_R1.1.pdf?v=1773302181
- [C1] ComNav K922 sheet Ver.2025.06.17: https://comnavtech.com/uploads/soft/20251104/9122daca20c7f5ab8a68f17f1e8cbe57.pdf
- [C2] ComNav K902 sheet Ver.2025.06.17: https://comnavtech.com/uploads/soft/20251104/81e187a4ddfb0edbfeb4267897f29877.pdf
- [C4] ComNav OEM Board Reference Manual Rev 1.8: https://www.comnavtech.com/sp/uploads/soft/20240530/13318ef4a1b9f626ada0ef3df759ec83.pdf
- [C6] ComNav K803D sheet Ver.2024.11.20: https://www.comnavtech.com/uploads/soft/20251017/aac971034c3a96c86aa52cd34e33f02f.pdf
- [B1] Bynav UG017 Interface Protocol V2.1: https://gpswebshop-download.s3.us-east-1.amazonaws.com/Bynav/UG017_Interface+Protocol_Bynav.pdf
- [G1] gnss.store UM981 collection JSON: https://gnss.store/collections/unicore-um981/products.json
- [G2] gnss.store Bynav collection JSON and M21 product: https://gnss.store/collections/bynav-gnss-modules/products.json , https://gnss.store/products/elt0653
- [P3] SparkFun: https://www.sparkfun.com/sparkpnt-gnss-flex-module-lg290p-im19-imu.html ($249.95), https://www.sparkfun.com/sparkfun-gnss-flex-phat-lg290p-im19-imu.html ($274.95), https://www.sparkfun.com/sparkfun-9dof-imu-breakout.html ($199.95)
- [Q4] Quectel LC29H Series Module Specification V1.9: https://www.quectel.com/content/uploads/2024/03/Quectel_LC29H_Series_GNSS_Module_Specification_V1.9.pdf
- [Q8] Quectel LC29H (BA,CA,DA,EA) DR&RTK Application Note V1.5: https://forums.quectel.com/uploads/short-url/jY1yx4elee34iZdJmNsKJZ3dLu2.pdf
- [AL2] Acal BFi TAU951M-K2: https://www.acalbfi.com/de/technologien/kommunikation/wireless-connectivity/gnss-und-gps/tau951m-k2-l1-band-lga-module/
- [W1] WitMotion product JSON: https://witmotion-sensor.com/products/rtk-gps-gnss-modules-centimeter-level-um982-um980-um960.json
- [A1] AliExpress US "K922": https://www.aliexpress.us/w/wholesale-K922.html ; [A4] "LC29H RTK": https://www.aliexpress.us/w/wholesale-LC29H-RTK.html ; [A5] "UM981S": https://www.aliexpress.us/w/wholesale-UM981S.html ; [A6] "ComNav K8 RTK": https://www.aliexpress.us/w/wholesale-ComNav-K8-RTK.html
- Fork source (read-only): `Firmware/RTK_Everywhere/Tilt.ino`, `GNSS_Tilt_Integrated.ino`; SparkFun IM19 library: https://github.com/sparkfun/SparkFun_IM19_IMU_Arduino_Library/blob/main/src/SparkFun_IM19_IMU_Arduino_Library.cpp
- Prior research (2026-12-21): `rcdemuth/esp32bt-bridge` `docs/hardware/IMU_INTEGRATED_GNSS_BOARDS.md`.
