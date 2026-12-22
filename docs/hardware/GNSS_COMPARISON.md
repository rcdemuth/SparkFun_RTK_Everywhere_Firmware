# Low-cost multi-band RTK GNSS: chips and boards (verified 2026-12-22)

Scope: hardware for a DIY RTK surveyor built on a fork of SparkFun RTK Everywhere (ESP32). Priority is Galileo E6 / HAS PPP-capable parts and boards under $150, then non-E6 boards that are easy to buy.

**Dates and prices.** Every price below was seen on **2026-12-22** unless it is marked "(prior 2026-12-21, not re-checked)". Prices exclude shipping, VAT and tariffs. gnss.store and ArduSimple prices are in EUR. AliExpress prices come from aliexpress.us **search-result cards**, which show the cheapest variant of a listing. Item pages were blocked by a captcha, so the variant behind a low price (for example an antenna-only option) could not be confirmed. Treat any AliExpress price as a lower bound and check the variant before buying. **UNVERIFIED** means no primary or vendor source confirmed the claim.

**"NEW vs GUI" column.** The repo web GUI already lists `um980, um981, zed_f9p, lg290p, lc29h, cm260r, bynav_m21_m22, commnav_k827_k922, comnav_k802, skytraq_px1122r, skytraq_px1172r, quectel_lg69t, allystar_tau1308, st_teseo_liv4f, navspark_nshp`. The firmware natively drives only UM980, LG290P, ZED-F9P and mosaic-X5. "NEW" means the part is not one of the GUI keys.

Command syntax for each family is in [GNSS_PROTOCOLS.md](GNSS_PROTOCOLS.md). Tilt boards are in [IMU_INTEGRATED_GNSS_BOARDS.md](IMU_INTEGRATED_GNSS_BOARDS.md), and WitMotion boards are in [WITMOTION.md](WITMOTION.md).

---

## 1. Bottom line

| Rank | Pick | Why | Cheapest verified price (2026-12-22) |
|---|---|---|---|
| 1 | **Quectel LG290P**, specifically the **Waveshare LG290P GNSS RTK Module** | Quad-band L1/L2/L5/E6. `$PQTMCFGPPP` E6-HAS documented in Quectel protocol spec V1.2 (2026-03-16) [Q2]. Already driven by the firmware. | Waveshare.com **$88.99-$89.99** [P1]. AliExpress bare LG290P modules from **$57.91** [A2]. SparkFun Flex module $99.95 [P3] |
| 2 | **Unicore UM980** (or the WitMotion WTRTK-980 board) | Triple-band plus E6. HAS through `CONFIG PPP ENABLE E6-HAS` on build ≥ 11833 [S1]. Already driven by the firmware. Default 115200 matches the ESP32 side. | WitMotion WTRTK-980 **$119.90** [W1]. AliExpress UM980 board with antenna $117.89 [A3]. gnss.store bare module €140 [G1] |
| 3 | **ComNav/SinoGNSS K922 / K902 / K901 (new K9 series, QC7820 SoC)** | Vendor sheets (Ver.2025.06.17) claim E6c and "PPP-B2b, PPP-HAS service". K922 adds dual-antenna heading plus an IMU. Sold on AliExpress at $111-$195 for dev boards. **Command manual for the K9 series is not public: HAS and IMU commands are UNVERIFIED.** | AliExpress K922 dev boards $111.59-$194.89 [A1] |
| 4 | **Bynav M10 / M20 (WitMotion WTRTK-M, gnss.store)** | Cheapest multi-band RTK found: WTRTK-M10 **$56.90**, M20 $62.90 [W1]. Bynav lists E6 for both, but E6/HAS needs "special firmware" per the M20 datasheet [B2]. NovAtel-style ASCII commands, fully documented in UG017 [B1]. | WitMotion $56.90-$62.90 [W1]. gnss.store M10 boards €75-85, M20 €130 [G2] |
| 5 | Unicore UM960 / UM960E (WitMotion WTRTK-960) | Same command set as UM980, 20 Hz. E6 listed for UM960E [U5]. **HAS support not stated by Unicore: UNVERIFIED.** | WitMotion WTRTK-960 **$107.90** [W1] |
| Over budget | u-blox ZED-X20P, Septentrio mosaic-X5/G5, Quectel LG580P | X20P has documented HAS (`CFG-NAVCOR-ENABLE_GAL_HAS`) [X2][X3]. Cheapest board is $299.95. | SparkFun ZED-X20P $299.95, LG580P $249.95, mosaic-X5 pHAT $649.95 [P3] |
| Not E6 but cheap | Quectel LC29H (DA/EA), u-blox ZED-F20P, Allystar TAU1312, SkyTraq PX1122R | L1/L5 or L1/L2/L5 only. See §3. | LC29H boards from about $25-$77 on AliExpress [A4] |

**Integration traps found in this pass** (details in GNSS_PROTOCOLS.md):
1. **LG290P defaults to 460800 baud** [P2][S2], and the Waveshare board brings out **UART2 (labelled for RTCM input) and UART3 (labelled for NMEA output)** on its pins. USB-C goes through a CH343 bridge [P2]. Wire the ESP32 to the UART you then configure. The SparkFun library's per-port `PortID` matters.
2. **The Quectel forum's HAS example `$PQTMCFGPPP,W,1,2,...` enables B2b PPP, not HAS.** Per spec V1.2, mode `1` = B2b PPP and `2` = E6 HAS, so HAS with WGS84 is `$PQTMCFGPPP,W,2,1,120,0.10,0.15*68` (the checksum is the same because the swap cancels in XOR) [Q2][Q5].
3. **LC29H is L1/L5 only** (no L2). Many US state CORS/RTN mountpoints only carry L1/L2, so check that your caster sends L5 MSM before you buy. LC29H non-EA variants use **2.8 V I/O** [Q4]. LC29H(DA/EA/BA) **cannot output GST** (`$PAIR062` type limited to 0-5) [Q3].
4. **AliExpress LG290P "clones"**: a Quectel forum user (2025-08-29) reports an AliExpress LG290P that answers a Unicore-style command set (`mode rover`, `log com1 gpgga ontime 0.1`, `saveconfig`) instead of `$PQTM` [Q6]. Auto-detect should try both. **UNVERIFIED** beyond that single report.
5. **The fork's `GNSS_Tilt_Integrated.ino` sends commands that do not exist in any manual retrieved.** This applies to all three vendors: UM981, ComNav and Bynav. See GNSS_PROTOCOLS.md §9.

---

## 2. E6 / HAS-capable chips and boards

Key: "fw" means the firmware version required.

| Part (vendor) | Bands (vendor sheet) | E6 / HAS (fw) | RTK rate | Default baud | Interface | Price, source, date | NEW vs GUI |
|---|---|---|---|---|---|---|---|
| **LG290P (Quectel)** | GPS L1C/A, L1C, L2C, L5. GLO L1/L2. GAL E1/E5a/E5b/**E6**. BDS B1I/B1C/B2a/B2b/B2I/B3I. QZSS incl. L6. NavIC L5 [Q1] | E6 tracked. `$PQTMCFGPPP` mode 0x02 = E6 HAS, in protocol spec **V1.2 (2026-03-16) §2.3.60** [Q2]. RTK Everywhere enables HAS at fw ≥ **R02A01 (2.01)** or a `PPP_TEMP` beta (GNSS_LG290P.ino) [S2]. Forum (2026-12-14) calls **R02A02S** the latest fw [Q5] | Default fix rate 10 Hz in rover; 20 Hz max [Q1][Q2] | **460800** [P2][S2] | 3x UART (9600-921600), NMEA 4.11 + PQTM + RTCM 3.x in/out [Q2][Q7] | SparkFun bare module $119.99. Flex module $99.95. Qwiic breakout $189.95 [P3]. AliExpress bare module $57.91-$61.99 [A2] | In GUI and firmware |
| **Waveshare LG290P GNSS RTK Module** (board) | as LG290P | as LG290P | as LG290P | **460800** ("UART 4800~921600bps, 460800bps by default") [P1][P2] | USB-C (CH343 USB-UART), castellated pins: 5V, 3V3, PWR, RST, **RXD2/TXD2** (labelled RTCM in / base RTCM out), **RXD3/TXD3** (labelled debug / NMEA out), PPS, RTK, EVENT. I2C reserved, "not supported at the moment". 2-pin JST RTC battery [P2] | Waveshare.com **$88.99-$89.99** (two variants; the page also lists a battery option) [P1]. OpenELAB €103.44 [P4]. AliExpress "Waveshare ... LG290P" cards $63.29 / $97.09 / $148.49 [A2] | Board for an in-GUI chip |
| **UM980 (Unicore)** | GPS L1C/A, L1C, L2C, L2P(Y), L5. BDS B1I/B2I/B3I/B1C/B2a/B2b. GLO G1/G2/G3. GAL E1/E5a/E5b/**E6**. QZSS. NavIC [U1] | E6 "supported by specific firmware" [U1]. `CONFIG SIGNALGROUP 2` adds E6 to tracking (N4 manual §4.21) [U2]. HAS: `CONFIG PPP ENABLE E6-HAS` on build **≥ 11833** (RTK Everywhere gate) [S1]. That syntax is **not** in N4 manual R1.1, which lists only `B2b-PPP` and `SSR-RX` [U2] | 50 Hz (WitMotion) [W2] | **115200** (`freset` "reset the baud rate to 115200 bps", N4 manual Table 1-1) [U2] | 3x COM, NMEA + Unicore ASCII/binary + RTCM [U2] | gnss.store module €140, boards €170 [G1]. ArduSimple simpleRTK3B Budget €223 (backorder) [P5]. WitMotion WTRTK-980 **$119.90**, WTRTK-980DT $182.00 [W1]. AliExpress UM980 + antenna board $117.89 (187 sold) [A3] | In GUI and firmware |
| UM980C (Unicore, launched 2025-10) | UM980 bands plus L-band. "Supports B2b-PPP, E6-HAS and QZSS L6E (MADOCA) PPP ... L6D (CLAS) ... TruePoint REACH Sat L-band PPP-AR" [U3] | Vendor claim. fw **UNVERIFIED** | "Up to 50 Hz RTK data output" [U3] | Assumed 115200 (same N4 family): **UNVERIFIED** | as UM980 | AliExpress "UM980C UM982C ... (Not UM980 UM982) ... L-Band" board **$169.59** [A3] | **NEW** |
| UM982 (Unicore, dual antenna) | Master incl. E6. Slave L1/L2 [U4] | E6 on master. HAS **UNVERIFIED** (the `CONFIG PPP` section of N4 R1.1 applies to UM980/UM982 for B2b only) [U2] | 20 Hz RTK+heading [U4] | **115200** [U2]. WitMotion WTRTK-982 manual v24-01.26: "default baud rate is 115200" [W3] | as UM980 | gnss.store module €140, boards €170-190 [G1]. WitMotion WTRTK-982 **$117.90**, 982DT $167.00 [W1]. Holybro H-RTK UM982 $249.99 (out of stock) [P6] | **NEW** |
| UM982C (2025-10) | "Cost-optimized dual-antenna RTK/INS" [U6] | **UNVERIFIED** | n/a | **UNVERIFIED** | as UM982 | Possibly the same AliExpress listing as UM980C, $169.59 [A3] | **NEW** |
| UM960 / UM960E (Unicore) | UM960E: GPS L1C/A, L2C, L2P(Y), L5. BDS incl. B2b. GLO G1/G2. GAL E1/E5a/E5b/**E6**. QZSS. **12.2 x 16.0 mm, 24-pin LGA** [U5] | E6 tracked. HAS not stated by Unicore: **UNVERIFIED** | 20 Hz [U5] | 115200 (WitMotion WTRTK-960, prior) | as UM980 | WitMotion WTRTK-960 **$107.90**, 960DT $116.00 [W1] | **NEW** |
| UM981 / UM981S (Unicore, RTK+INS) | UM980 bands + IMU | UM981S brief claims HAS (prior). fw **UNVERIFIED** | 50 Hz RTK, 100 Hz IMU (prior) | 115200 (N4 family) | as UM980 | gnss.store UM981S board €245, UM981-02 €230 [G1]. AliExpress UM981S boards $166.49-$222.79 [A5] | `um981` in GUI. UM981S tilt path is NEW |
| **ComNav K922 (SinoGNSS K9 series)** | GPS L1C/A/L2P/L2C/L5/L1C*. BDS-2/3 incl. B2b*. GAL E1/E5b/E5a/AltBOC*/**E6c***. GLO G1/G2/G3*. QZSS. NavIC*. "Support Dual Antenna Heading. Support PPP-B2b, PPP-HAS Service". Onboard IMU [C1] | Vendor claim. `*` = optional/firmware per sheet. Commands **UNVERIFIED** | 1/2/5/10 Hz, 20*/50* Hz [C1] | 115200 per the 2019 ComNav OEM ref manual (K8-era) [C4]. **UNVERIFIED for K9** | 2 UART + UART3/CAN. NMEA (GGA, GSA, GSV, RMC, HDT, VHD, ZDA, VTG, GST, GLL), ComNav binary, RTCM 2/3 [C1] | AliExpress K922 dev boards **$111.59, $121.89, $123.59, $142.69, $161.99, $165.99, $194.89** [A1]. Cards at $49.49 and $57.19 are probably accessory variants (UNVERIFIED) | `commnav_k827_k922` in GUI |
| ComNav K902 | as K922 without dual-antenna heading. Onboard IMU. "PPP-B2b, PPP-HAS" [C2] | as above | 1-10 Hz, 20*/50* Hz [C2] | **UNVERIFIED** | as K922 | AliExpress K902/K922 combo listings $161.79, $188.09 [A1] | **NEW** |
| ComNav K901 | GPS L1C/A/L2P/L2C/L5/L1C. GAL E1/E5b/E5a/AltBOC*/**E6c***. 12.2 x 16 mm, "full pin compatibility with industry-standard GNSS modules". No IMU [C3] | as above | 1-10 Hz, 20*/50* Hz [C3] | **UNVERIFIED** | 3 UART [C3] | AliExpress "K901 K922 K922S ..." card $49.49 (variant **UNVERIFIED**) [A1] | **NEW** |
| ComNav K803 | GPS L1/L2/L5. GAL E1/E5a/E5b/**E6**/AltBOC. L-band PPP. Older Quantum III, sheet Ver.2020.10.26 [C5] | E6 yes. HAS **UNVERIFIED** | up to 20 Hz [C5] | 115200 [C4] | NMEA, ComNav binary, RTCM, CMR [C5] | AliExpress K803 boards $95.33, $123.59, $126.59 [A6] | **NEW** (`comnav_k802` is in GUI) |
| ComNav K803D | GAL incl. **E6c**. "Auto-IMU for 60° tilt compensation" (sheet Ver.2024.11.20) [C6] | E6 yes. HAS **UNVERIFIED** | 1-10 Hz, 20* Hz [C6] | 115200 [C4] | adds PTNL,PJK / PTNL,AVR / PTNL,GGK [C6] | No retail price found | **NEW** |
| **Bynav M10** (WitMotion WTRTK-M10, gnss.store) | Bynav: GPS L1C/A, L1C, L2, L5. BDS-3 incl. B2b(PPP). GLO G1/G2. GAL E1/E5a/E5b/**E6**. QZSS incl. L6(CLAS). NavIC L5 [B3]. **Conflict:** WitMotion's WTRTK-M10 listing (prior, 2026-12-21) gave GPS L1CA only, and the WitMotion page is now an image so it could not be re-read | gnss.store marks E6* as special firmware [G2]. HAS **UNVERIFIED** | 10 Hz (prior) | WitMotion 115200 (prior). Bynav datasheet gives only "up to 921600" [B2] | 3x UART, NMEA + BYNAV + RTCM [G2] | WitMotion WTRTK-M10 **$56.90** [W1]. gnss.store M10 boards €75-85 [G2] | **NEW** |
| **Bynav M20 / M20D** | M20: GAL E1/E5a/E5b/**E6(HAS)\***, "*Supported in special firmware" (datasheet UG079 V1.23, 2025-04-28) [B2]. M20D: GAL **E1/E5b only**, GPS L1/L2 (UG073 V1.8) [B4] | M20: E6/HAS only in special firmware [B2]. M20D: no E6 | 10 Hz; "special firmware can support 20Hz" [B2] | Not given by Bynav (UART "up to 921600") [B2]. WitMotion 115200 (prior) | 4x UART, NMEA 4.11/4.10/4.0/2.3/2.1, BYNAV, RTCM 3.3 [B2] | WitMotion WTRTK-M20 / M20D **$62.90** each [W1]. gnss.store M20 board €130 [G2] | **NEW** (`bynav_m21_m22` in GUI) |
| u-blox **ZED-X20P** | GPS L1C/A/L2C/L5. GAL E1/E5a/**E6**. BDS. GLO. QZSS incl. L6. NavIC. L-band [X1] | HAS: `CFG-NAVCOR-ENABLE_GAL_HAS` (key 0x100d0002). The HPG 2.10 release notes list HAS Phase 1 SL1 [X3], but the integration manual says "Supported as of firmware version HPG 2.11" [X2]. **Treat as ≥ 2.10, prefer ≥ 2.11.** ZED-X20P-01B-01 ships HPG 2.12 [X2] | 25 Hz (prior) | **38400** (CFG-UART1-BAUDRATE default value table, X20 HPG 2.10 interface description p. 229) [X4] | UBX, NMEA 4.11, RTCM 3.4, SPARTN 2.0.2 [X1] | SparkFun breakout **$299.95** [P3]. DigiKey $186.98 (prior; DigiKey blocked automated access today) | **NEW** in GUI (`GNSS_ZED` upstream detects X20P) |
| Septentrio mosaic-X5 / mosaic-G5 | All-band, AIM+ | HAS supported per Septentrio (fw **UNVERIFIED**) | 100 Hz (X5) | 115200 (prior) | SBF/NMEA/RTCM | SparkFun Flex pHAT mosaic-X5 **$649.95** [P3]. mosaic-go G5 €440 (prior) | X5 driven by the firmware. G5 NEW |
| Quectel **LG580P** (dual antenna) | as LG290P [Q2] | `$PQTMCFGPPP` applies to the LGx80P family in spec V1.2 [Q2]. Field behaviour **UNVERIFIED** | n/a | 460800 (SparkFun, prior) | as LG290P plus `$PQTMTAR` heading | SparkFun LG580P breakout **$249.95** [P3] | **NEW** |
| Quectel LG680P | as LG290P. "L-band*" (prior) | as LG580P | 20 Hz (prior) | **UNVERIFIED** | as LG290P | No retail price found | **NEW** |

---

## 3. Non-E6 accessible boards

| Part | Bands | RTK rate | Default baud | Price, source, date | NEW vs GUI |
|---|---|---|---|---|---|
| **Quectel LC29H (DA)** | GPS/QZSS L1 C/A, L5. GLO L1. GAL E1/E5a. BDS B1I/B2a [Q4] | **1 Hz only** ("LC29H (DA), `<Time>` can only be set to 1000") [Q3] | **115200** UART1 [Q4] | AliExpress LC29H(DA) core boards $29.59-$47.29 [A4]. Waveshare LC29H HAT: waveshare.com shows **$39.99 / $54.99** (variant mapping UNVERIFIED) [P7] | In GUI (`lc29h`) |
| Quectel LC29H (EA) | same bands | 10 Hz default, 10 Hz max [Q3][Q4] | **460800** [Q4] | AliExpress "Dual LC29H ... LC29HEA" heading board $152.70 [A4] | In GUI |
| Quectel LC29H (BA) | same bands. RTK + DR with integrated IMU (vehicle DR, **not** pole tilt) [Q4] | 1-10 Hz | 115200 [Q4] | AliExpress LC29H(BA) $42.18-$88.45 [A4] | In GUI |
| Quectel **LG293P** (new in spec V1.2) | GPS L1C/A/L1C/L2C/L5. GLO G1. GAL E1/E5a/E5b. BDS B1I/B1C/B2a/B2b/B2I. QZSS. NavIC. **No E6, no GLO G2** [Q2] | n/a | **UNVERIFIED** | AliExpress "LG290P LG293P LG580P LG680P ..." card $69.09 (part **UNVERIFIED**) [A2] | **NEW** |
| u-blox **ZED-F20P** (mass production May 2026 with HPG 2.03) | L1/L2/L5. GAL E1/E5a only [X5] | RTK up to 25 Hz [X5] | 38400 assumed (u-blox family default): **UNVERIFIED** | DigiKey qty-1 **$139.37** from a search snippet (date unknown, page blocked): **UNVERIFIED** | **NEW** |
| u-blox ZED-F9P | L1/L2. No L5/E6 | 20 Hz | 38400 (u-blox default; F9P doc not re-retrieved: **UNVERIFIED** here) | SparkFun GPS-RTK-SMA **$259.95** [P3] | In GUI and firmware |
| Allystar TAU1312 | L1+L2 or L1+L5 variants. GAL E1/E5a [AL1] | **5 Hz max** [AL1] | **115200** (datasheet V1.4 Table 12) [AL1] | Not re-checked | **NEW** (`allystar_tau1308` in GUI) |
| Allystar **TAU1314** | **No such part found** (web search 2026-12-22 returned nothing) | | | | n/a |
| Allystar TAU951M-K2 | L1+L5. Built-in IMU tilt (CYNOSURE IV) [AL2] | n/a | n/a | AliExpress "TAU951M-K200" board $75.79 (search snippet, undated) | **NEW** |
| SkyTraq PX1122R | GPS/QZSS L1/L2C, BDS B1I/B2I, GAL E1/E5b, GLO L1/L2 (PX1172RH sheet lists these signals for the family) [ST2] | (prior) | **115200** NMEA and RTCM ports [ST3] | Not re-checked | In GUI |
| SkyTraq PX1172RH (dual-antenna heading) | as above. Heading 0.13° @ 1 m [ST2] | 1/2/4/5/8 Hz [ST2] | **115200** (R-chip update port 460800) [ST2] | Not re-checked | `skytraq_px1172r` in GUI; RH heading variant NEW |
| Unicore UM670A | "L1+L5 or L1+L2*" dual-frequency **single-point** and raw data. UC6580A [U7] | 1/5/10 Hz. No RTK listed [U7] | n/a | Not found | **NEW** (not recommended) |
| Unicore UM680A / UM681A | L1+L5 compact RTK. UM681A adds IMU (prior) | n/a | n/a | AliExpress UM681A card $131.89 (search snippet, undated) | **NEW** (not recommended: no L2/E6) |

---

## 4. Not found or not accessible

| Item | Finding (2026-12-22) |
|---|---|
| CASIC / Zhongke Microelectronics multi-band RTK | No retail multi-band RTK module or board with English documentation found. Searches returned only reseller pages for other brands. |
| Techtotop multi-band RTK | Nothing found ("TD-M2" hits are an unrelated FRS radio). |
| Bynav C1 | Bynav lists a C1 board (prior). No retail listing or price found. |
| "UM960L" | Named only in the N4 manual's "applicable to" lists [U2] and the SparkFun library comment. Not on Unicore's current product list [U6]. |
| Allystar TAU1314 | Not found (see §3). |

---

## 5. New in 2025-2026

- **Quectel spec V1.2 (2026-03-16)** adds `$PQTMCFGPPP`, `$PQTMPPPNAV`, `$PQTMCFGNAVMODE`, `$PQTMCLRMSG`, `$PQTMLSTMSG` and the **LG293P** and **LG580P (06)** variants [Q2].
- **Unicore UM980C / UM982C** (UM98XC series, Oct 2025): B2b, E6-HAS, MADOCA, CLAS and L-band PPP-AR. The UM980-EB manual R1.2 (Oct 2026) adds the UM980C-EB [U3][U8].
- **ComNav K9 series** (QC7820 SoC: K901, K902, K902T, K922). Sheets Ver.2025.06.17, posted 2025-11-04 [C1][C2][C3].
- **u-blox ZED-F20P** (L1/L2/L5, MP May 2026) [X5]. **ZED-X20P HPG 2.10/2.11/2.12** add Galileo HAS [X2][X3].
- **WitMotion WTRTK-DT series** (982DT/980DT/960DT), published 2026-08-14. Same Unicore parts with a metal shield and GH1.25 locking connectors [W1].
- **gnss.store Bynav M21 (RTK + IMU) boards** at €150-160 [G2].

---

## 6. Sources (all accessed 2026-12-22)

- [Q1] Quectel LG290P (03) module specification V1.3: https://www.quectel.com/content/uploads/2024/07/Quectel_LG290P03_GNSS_Module_Specification_V1.3.pdf
- [Q2] Quectel *LG29xP&LGx80P Series GNSS Protocol Specification* V1.2, 2026-03-16 (Table 1 applicable modules, Table 2 bands, §2.3.10 PQTMCFGUART, §2.3.15 PQTMCFGMSGRATE, §2.3.25 PQTMCFGRCVRMODE, §2.3.28 PQTMCFGFIXRATE, §2.3.42 PQTMTAR, §2.3.60 PQTMCFGPPP, §2.3.64 PQTMCFGNAVMODE, §2.3.66 PQTMPPPNAV): https://www.quectel.com/content/uploads/2024/09/Quectel_LG29xPLGx80P_Series_GNSS_Protocol_Specification_V1.2.pdf
- [Q3] Quectel *LC29H&LC79H Series GNSS Protocol Specification* V1.5, 2025-09-12 (§2.3.14 PQTMCFGRCVRMODE, §2.4.9 PAIR050, §2.4.13 PAIR062, §2.4.49 PAIR864): https://forums.quectel.com/uploads/short-url/kZpCxmSeKwY1W8F3DU7ZQXCbhnm.pdf
- [Q4] Quectel LC29H Series GNSS Module Specification V1.9: https://www.quectel.com/content/uploads/2024/03/Quectel_LC29H_Series_GNSS_Module_Specification_V1.9.pdf
- [Q5] Quectel forum, "Galileo HAS settings LG290P" (2026-12-12/14): https://forums.quectel.com/t/galileo-has-settings-lg290p/63706
- [Q6] Quectel forum, "LG290P firmware types" (2025-08-29): https://forums.quectel.com/t/lg290p-firmware-types/50331
- [Q7] Quectel LG290P (03) Hardware Design V1.1 §4.1.1: https://www.quectel.com/content/uploads/2024/08/Quectel_LG290P03_Hardware_Design_V1.1.pdf
- [U1] Unicore UM980 User Manual R1.1: https://en.unicore.com/uploads/file/um980-user-manual-en-r1-1.pdf
- [U2] Unicore *Reference Commands Manual for N4 High Precision Products* V2 R1.1 (2023-05), SparkFun mirror: https://docs.sparkfun.com/SparkFun_UM980_Triband_GNSS_RTK_Breakout/assets/component_documentation/Unicore_Reference_Commands_Manual_For_N4_High_Precision_Products_V2_EN_R1_1.pdf
- [U3] Unicore UM980C product page: https://en.unicore.com/products/UM980C/
- [U4] Unicore UM982 product page: https://en.unicore.com/products/um982/
- [U5] Unicore UM960E product page: https://en.unicore.com/products/um960E/
- [U6] Unicore products list (JSON-LD catalogue): https://en.unicore.com/products/
- [U7] Unicore UM670A product page: https://en.unicore.com/products/um670a/
- [U8] UM980 Series Evaluation Board User Manual R1.2: https://en.unicore.com/uploads/file/UM980%20Series%20Evaluation%20Board_User%20Manual_EN_R1.2.pdf
- [S1] Fork source `Firmware/RTK_Everywhere/GNSS_UM980.ino` (`configureOnce()` `CONFIG SIGNALGROUP 2`; `setPppService()` 11833 gate, `CONFIG PPP ENABLE E6-HAS`, `CONFIG PPP DATUM WGS84`). Local path `Firmware/RTK_Everywhere/GNSS_UM980.ino`. Upstream: https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/GNSS_UM980.ino
- [S2] Fork source `GNSS_LG290P.ino` (PPP_TEMP and ≥ 201 gate, `$PQTMCFGPPP` comment, 460800 platform rate, allowed bauds). Upstream: https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/Firmware/RTK_Everywhere/GNSS_LG290P.ino
- [P1] Waveshare LG290P GNSS RTK Module ($88.99-$89.99; spec table "460800bps by default"): https://www.waveshare.com/lg290p-gnss-rtk-module.htm
- [P2] Waveshare wiki, LG290P GNSS RTK Module (pin table, CH343, specs): https://www.waveshare.com/wiki/LG290P_GNSS_RTK_Module
- [P3] SparkFun product pages (og:price): LG290P cut tape https://www.sparkfun.com/quectel-lg290p-gps-gnss-module-quadband-cut-tape.html ($119.99); Flex LG290P https://www.sparkfun.com/sparkpnt-gnss-flex-module-lg290p.html ($99.95); Qwiic LG290P https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-breakout-lg290p-qwiic.html ($189.95); LG580P https://www.sparkfun.com/sparkfun-quadband-gnss-rtk-with-heading-breakout-lg580p-qwiic.html ($249.95); ZED-X20P https://www.sparkfun.com/sparkfun-allband-gnss-rtk-breakout-zed-x20p-qwiic.html ($299.95); ZED-F9P https://www.sparkfun.com/sparkfun-gps-rtk-sma-breakout-zed-f9p-qwiic.html ($259.95); mosaic-X5 pHAT https://www.sparkfun.com/sparkfun-gnss-flex-phat-mosaic-x5.html ($649.95)
- [P4] OpenELAB Waveshare-33000 (€103.44): https://openelab.io/products/waveshare-33000
- [P5] ArduSimple simpleRTK3B Budget (€223, backorder): https://www.ardusimple.com/product/simplertk3b-budget/
- [P6] Holybro H-RTK UM982 ($249.99, OutOfStock): https://holybro.com/products/h-rtk-unicore-um982
- [P7] Waveshare LC29H GPS HAT: https://www.waveshare.com/lc29h-gps-hat.htm
- [G1] gnss.store Shopify JSON: https://gnss.store/collections/um980-gnss-modules/products.json , https://gnss.store/collections/um982-gnss-modules/products.json , https://gnss.store/collections/unicore-um981/products.json
- [G2] gnss.store Bynav collection JSON and product bodies (M10 €75-85, M20 €130, M21 €150-160): https://gnss.store/collections/bynav-gnss-modules/products.json , https://gnss.store/products/elt0601 , https://gnss.store/products/elt0623 , https://gnss.store/products/elt0653
- [W1] WitMotion Shopify JSON (variant prices): https://witmotion-sensor.com/products/rtk-gps-gnss-modules-centimeter-level-um982-um980-um960.json and https://witmotion-sensor.com/products/witmotion-unicore-um982-um980-dual-rtk-gnss-module-high-precision-centimeter-gps-bds-glonass-positioning-sensor-board.json
- [W2] WitMotion WTRTK product description (50 Hz WTRTK-980, 20 Hz WTRTK-960): same URL as [W1] without `.json`
- [W3] WitMotion *WTRTK-982 manual v24-01.26* (IRB Labs mirror): https://files.irblabs.co/rtk/um982/wtrtk-982-product-specification.pdf
- [B1] Bynav *UG017 Interface Protocol* V2.1, 2024-11-25: https://gpswebshop-download.s3.us-east-1.amazonaws.com/Bynav/UG017_Interface+Protocol_Bynav.pdf
- [B2] Bynav *UG079 M20 Datasheet* V1.23, 2025-04-28 (Table 1-1, Table 5-2): https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UG079_M20_Datasheet_Bynav.pdf?v=1763678951
- [B3] Bynav M10 product page: https://www.bynav.com/en/products/gnss-boards/m10.html
- [B4] Bynav *UG073 M20D Datasheet* V1.8, 2024-12-30: https://gpswebshop-download.s3.us-east-1.amazonaws.com/Bynav/UG073_M20D_Datasheet_Bynav+.pdf
- [C1] ComNav K922 sheet Ver.2025.06.17: https://comnavtech.com/uploads/soft/20251104/9122daca20c7f5ab8a68f17f1e8cbe57.pdf
- [C2] ComNav K902 sheet Ver.2025.06.17: https://comnavtech.com/uploads/soft/20251104/81e187a4ddfb0edbfeb4267897f29877.pdf
- [C3] ComNav K901 sheet Ver.2025.06.17: https://comnavtech.com/uploads/soft/20251104/d50a9f933c1be3b274239271f24254a7.pdf
- [C4] *ComNav OEM Board Reference Manual* CNT-OEM-RM001 Rev 1.8 (2019-12-05): https://www.comnavtech.com/sp/uploads/soft/20240530/13318ef4a1b9f626ada0ef3df759ec83.pdf
- [C5] ComNav K803 sheet Ver.2020.10.26: https://www.comnavtech.com/sp/uploads/soft/20240530/e17361cc7d0801f76e359053fd704bb5.pdf
- [C6] ComNav K803D sheet Ver.2024.11.20: https://www.comnavtech.com/uploads/soft/20251017/aac971034c3a96c86aa52cd34e33f02f.pdf
- [X1] u-blox ZED-X20P product page / summary (prior): https://www.u-blox.com/en/product/zed-x20p-module
- [X2] u-blox *ZED-X20P Integration manual* UBXDOC-963802114-12901 (§2.6.1 Configuring Galileo HAS; product table HPG 2.10 / 2.12): https://content.u-blox.com/sites/default/files/documents/ZED-X20P_IntegrationManual_UBXDOC-963802114-12901.pdf
- [X3] u-blox *HPG 2.10 firmware for ZED-X20P-01B* release notes UBXDOC-304424225-21261: https://content.u-blox.com/sites/default/files/documents/HPG210_RN_UBXDOC-304424225-21261.pdf
- [X4] u-blox *X20 HPG 2.10 Interface description* UBXDOC-304424225-21263 R02 (17-Jun-2026): https://content.u-blox.com/sites/default/files/documents/u-blox-X20-HPG-2.10_InterfaceDescription_UBXDOC-304424225-21263.pdf
- [X5] u-blox ZED-F20P product summary and MP notice: https://content.u-blox.com/sites/default/files/documents/ZED-F20P_ProductSummary_UBXDOC-304424225-19912.pdf , https://content.u-blox.com/sites/default/files/documents/ZED-F20P-x0B-MP_IN_UBXDOC-304424225-21142.pdf
- [AL1] Allystar TAU1312 Datasheet V1.4: https://285624.selcdn.ru/syms1/iblock/b42/b42e85dd9a06b7aac048953db2d789fe/9415c414369365396bcc90bd25534734.pdf
- [AL2] Acal BFi TAU951M-K2 page: https://www.acalbfi.com/de/technologien/kommunikation/wireless-connectivity/gnss-und-gps/tau951m-k2-l1-band-lga-module/
- [ST2] SkyTraq PX1172RH datasheet (macrogroup mirror): https://macrogroup.ru/upload/iblock/55b/v12zw25p8yhm1cme870nzbz5vq2khzf0/PX1172RH.pdf
- [ST3] SkyTraq PX1122R datasheet v15 (macrogroup mirror): https://macrogroup.ru/upload/iblock/917/cctfj4iufzwhjq6yfbrbfcr7u9kfjm1m/PX1122R.pdf
- [A1] AliExpress US search "K922": https://www.aliexpress.us/w/wholesale-K922.html
- [A2] AliExpress US search "LG290P": https://www.aliexpress.us/w/wholesale-LG290P.html
- [A3] AliExpress US search "UM980 module": https://www.aliexpress.us/w/wholesale-UM980-module.html
- [A4] AliExpress US search "LC29H RTK": https://www.aliexpress.us/w/wholesale-LC29H-RTK.html
- [A5] AliExpress US search "UM981S": https://www.aliexpress.us/w/wholesale-UM981S.html
- [A6] AliExpress US search "ComNav K8 RTK": https://www.aliexpress.us/w/wholesale-ComNav-K8-RTK.html
- Prior research (2026-12-21) reused where marked: `rcdemuth/esp32bt-bridge` `docs/hardware/GNSS_COMPARISON.md`.
