# GNSS receiver integration table (for coding the ESP32 driver)

Verified 2026-12-22 against the manuals listed in §10. Each entry cites its document, version and section (and page where the PDF has page footers). Two kinds of string appear in this file:

- **Verbatim**: copied from a manual example. Marked "(doc)".
- **Computed**: assembled by me from the documented syntax, with the checksum calculated in code (`tools/nmea_ubx_checksums.py`). Marked "(computed)". That script also reproduces **every** manual example checksum quoted below (Quectel PQTM/PAIR, Allystar, SkyTraq, UBX MON-VER), which validates the algorithms.

**UNVERIFIED** means no primary source was found. Do not ship UNVERIFIED commands without testing them on hardware.

Line endings: ASCII commands end with `\r\n`. NMEA-style checksums are the XOR of every character between `$` and `*`, written as 2 uppercase hex digits.

---

## 0. Quick reference

| Family | Factory baud | Set baud | NMEA on a UART at N Hz | Rover | Save | E6/HAS | Version query |
|---|---|---|---|---|---|---|---|
| Unicore UM980/982/960/981(S) | 115200 | `CONFIG COM1 460800` | `GPGGA COM1 0.2` (period in s) | `MODE ROVER SURVEY` | `SAVECONFIG` | `CONFIG PPP ENABLE E6-HAS` (build ≥ 11833; secondary source) | `VERSIONA` |
| Quectel LG290P/LG580P/LG680P/LG293P | 460800 | `$PQTMCFGUART,W,1,115200*05` | `$PQTMCFGFIXRATE,W,200*6A` + `$PQTMCFGMSGRATE,W,1,1,GGA,1*0A` | `$PQTMCFGRCVRMODE,W,1*2A` | `$PQTMSAVEPAR*5A` | `$PQTMCFGPPP,W,2,1,120,0.10,0.15*68` | `$PQTMVERNO*58` |
| Quectel LC29H (DA/EA/BA) | DA/BA 115200, EA 460800 | `$PAIR864,0,0,115200*1B` (reboot) | `$PAIR050,<ms>` + `$PAIR062,0,1*3F` | `$PQTMCFGRCVRMODE,W,1*2A` + save + restart | `$PQTMSAVEPAR*5A` or `$PAIR513*3D` | none (L1/L5) | `$PQTMVERNO*58` |
| u-blox F9P / X20P | 38400 | UBX-CFG-VALSET `CFG-UART1-BAUDRATE` | VALSET `CFG-MSGOUT-NMEA_ID_*_UART1` + `CFG-RATE-MEAS` | default | VALSET layers incl. Flash | X20P: `CFG-NAVCOR-ENABLE_GAL_HAS`=1 | UBX-MON-VER poll |
| Bynav M10/M20/M21 (WTRTK-M) | UNVERIFIED (WitMotion: 115200) | `SERIALCONFIG COM1 460800` | `LOG COM1 GPGGA ONTIME 0.2` | default (UNVERIFIED) | `SAVECONFIG` | special firmware only; no command documented | `LOG VERSION` |
| ComNav K8xx/K9xx | 115200 | `COM COM1 460800` | `LOG COM1 GPGGA ONTIME 0.2` (form inferred) | default (UNVERIFIED) | `SAVECONFIG` | K9 claims HAS; command UNVERIFIED | `LOG VERSIONA` |
| Allystar TAU13xx | 115200 | binary CFG-PRT | binary CFG-MSG | default (UNVERIFIED) | binary CFG-CFG | none | binary MON-VER |
| SkyTraq PX11xx | 115200 | binary 0x05 | binary 0x0E + 0x64/0x3B | binary 0x6A/0x06 | attribute byte = 1 (Flash) | none | binary 0x02 |

---

## 1. Unicore N4 family: UM980, UM982, UM960/UM960E, UM981, UM981S

Primary documents: *Unicore Reference Commands Manual for N4 High Precision Products* V2 R1.1 (2023-05) [U2]; *UM981/UM981S Commands and Logs Reference Book* R1.2 (July 2025) [U9]; *UM981S Tilt Compensation Instructions* R1.1 (Sept 2024) [U10]; *UM981 Commands and Logs Reference Book* R1.1 [U11].

**Factory default baud: 115200.** N4 manual Table 1-1 (p.1): `freset` "Clear the saved configurations ... and reset the baud rate to 115200 bps." Also WitMotion WTRTK-982 manual v24-01.26: "The default baud rate is 115200" [W3].

**Syntax.** Abbreviated ASCII. No CRC is needed on input (N4 §1, p.1). Logs use `<LOG> [port] [period|ONCHANGED]`. With no port, output goes to the current port (examples `GPDTM 1` / `GPDTM COM2 1`, §7.1.1.1 p.53; `KSXT 1` / `KSXT COM2 1`, §7.3.56 p.248).

| Item | Command | Source |
|---|---|---|
| (a) Set baud | `CONFIG COM1 460800` (also `CONFIG COM1 115200 8 n 1`). Ports COM1/COM2/COM3. Rates 9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600. "COM2 can be configured through COM1, vice versa." | N4 §4.2, Tables 4-3/4-4, p.19-20 (doc) |
| (b) NMEA at N Hz | `GPGGA COM1 0.2`, `GPRMC COM1 0.2`, `GPGSA COM1 0.2`, `GPGST COM1 0.2`. The argument is the **period in seconds**: "1, 0.5, 0.2, 0.1 corresponds to 1Hz, 2Hz, 5Hz, 10Hz". Always type `GP` on input; output talker becomes GN/GB/GA etc. ("Example of the incorrect input: GBGSV / GLGSV / GAGGA"). Stop: `UNLOG COM1` (one port) / `UNLOG` (current port, all). | N4 Table 1-1 p.2; §7.1 p.52; §8.1 p.270 |
| (c) Rover | `MODE ROVER SURVEY` (other options `MODE ROVER UAV`, `MODE ROVER SURVEY MOW`, `MODE ROVER AUTOMOTIVE`). Factory default mode: UM980 SURVEY, UM982 UAV, UM960 SURVEY MOW (Table 3-9). Plain `mode rover` "transfers the receiver from base station mode to rover station mode" (Table 1-1). Applies to UM980 Build7923+ and UM982 Build7650+. | N4 §3.6 p.13-14 |
| (d) Save | `SAVECONFIG` | N4 §8.4 p.272 |
| (e) E6 tracking | `CONFIG SIGNALGROUP 2` (TypeNum 2 = adds GPS L1C, GLO G3, **GAL E6**). The module **resets automatically** and the setting **saves itself** ("unnecessary to use Saveconfig"). RTK Everywhere disables all output before sending it so the OK is seen. | N4 §4.21 Tables 4-27/4-28 p.37-38 (doc); fork `GNSS_UM980.ino configureOnce()` |
| (e) HAS PPP | `CONFIG PPP ENABLE E6-HAS` then `CONFIG PPP DATUM WGS84`. Disable: `CONFIG PPP DISABLE`. Optional: `CONFIG PPP CONVERGE <HorSTD_cm> <VerSTD_cm>` (e.g. `CONFIG PPP CONVERGE 10 20`). **The `E6-HAS` keyword is not in N4 R1.1**, which lists only `B2b-PPP` and `SSR-RX` (Table 4-24) and `DATUM` "for UM980 only". Sources for `E6-HAS`: SparkFun RTK Everywhere code (gate: firmware build ≥ **11833**, read from `VERSIONA`) and an AgOpenGPS forum post (`CONFIG SIGNALGROUP 3 6` / `CONFIG PPP ENABLE E6-HAS` / `SAVECONFIG`). **Secondary source: UNVERIFIED against a Unicore manual.** PPP solution shows as pos type 68 PPP_CONVERGING / 69 PPP. | N4 §4.19 p.35-36; fork `GNSS_UM980.ino setPppService()`; [F1] |
| (f) Dual-antenna heading (UM982) | "The heading function is enabled by default for dual-antenna receivers" (§1.3). Baseline mode `CONFIG HEADING FIXLENGTH` (default) / `VARIABLELENGTH` / `STATIC` / `LOWDYNAMIC` (§4.8, p.26-27). Output: `GPTHS COM1 1`, `UNIHEADINGA COM1 1` (ASCII) / `UNIHEADINGB` (binary, ID 972), `KSXT COM1 1`. The port form for UNIHEADINGA follows the general syntax; the manual's own example is `UNIHEADINGA 1`. Moving-base heading on single-antenna parts: `MODE HEADING2` + `GPTHS2 ONCHANGED` (UM960/UM980/UM982) | N4 §1.3, §1.4 p.5; §7.3.46 p.227 |
| (f) Tilt (UM981S only) | See §1.3 below | [U9][U10] |
| Antenna height (base / RTCM 1006 only) | `CONFIG ANTENNADELTAHEN <H> <E> <N>`, e.g. `CONFIG ANTENNADELTAHEN 1.521 0.0 0.0`. On the UM981S the same keyword with one value sets the **pole length** for tilt. | N4 §4.22 p.40; [U9] §1.4 |
| Identification | `VERSIONA` (ASCII) / `VERSIONB` (binary, Message ID 37) | N4 §7.3.1 p.115 |

**VERSIONA response (doc, N4 §7.3.1 p.115):**
```
#VERSIONA,94,GPS,FINE,2190,117325000,0,0,18,160;"UM982","R4.10Build5251","HRPT00-S10C-P","-","ffff48ffff0fffff","2021/11/26"*e195b254
```
Data fields in order: product type, sw version, auth, PSN, efuse ID, date. In binary the type is an enum: 17 = UM982, 18 = UM980, 19 = UM960, 24 = UM960L (Table 7-50). For auto-detect, match `#VERSIONA,` and then field 2 of the header is a **number (CPUIdle)**. NovAtel-style receivers (ComNav, Bynav) put a **port name** there instead (see §5/§6). The firmware build number (for example 11833) is what RTK Everywhere parses as `getVersion()`. The exact substring it uses is not documented in the manual.

**Unicore ASCII log header (N4 Table 7-49 p.114):**
`#NAME,CPUIdle,TimeRef,TimeStatus,Wn,Ms,Reserved,Version,LeapSec,OutputDelay;<data>*<crc32 hex>`. The CRC is a 32-bit CRC "calculating all data except #" (Table 7-46). Binary sync is `AA 44 B5` with a 24-byte header (Tables 7-47/7-48).

### 1.1 UNIHEADINGA field layout (N4 §7.3.46, Table 7-115, p.228)
Example (doc): `#UNIHEADINGA,97,GPS,FINE,2190,365174000,0,0,18,12;INSUFFICIENT_OBS,NONE,0.0000,0.0000,0.0000,0.0000,0.0000,0.0000,"",0,0,0,0,0,00,0,0*ee072604`

| # after `;` | Field | Type | Notes |
|---|---|---|---|
| 1 | sol stat | Enum | Solution status |
| 2 | pos type | Enum | e.g. NARROW_INT. If INS is enabled, type INS means heading came from INS |
| 3 | length | Float | baseline length, m |
| 4 | heading | Float | 0-360°, master→slave, clockwise from true north |
| 5 | pitch | Float | ±90° |
| 6 | reserved | Float | |
| 7 | hdgstddev | Float | ° |
| 8 | ptchstddev | Float | ° |
| 9 | stn id | Char[4] | quoted |
| 10 | #SVs | Uchar | tracked |
| 11 | #solnSVs | Uchar | used |
| 12 | #obs | Uchar | above mask |
| 13 | #multi | Uchar | with L2 above mask |
| 14 | reserved | Uchar | |
| 15 | ext sol stat | Uchar | |
| 16 | Galileo & BDS3 sig mask | Uchar | |
| 17 | GPS/GLONASS/BDS2 sig mask | Uchar | |
| - | CRC32 | 8 hex | |

### 1.2 KSXT field layout (Unicore N4 §7.3.56, Table 7-127, p.248-250). ASCII only. UM980/UM982/UM960
Example (doc): `$KSXT,20190909084745.00,116.23662400,40.07897925,68.3830,299.22,-67.03,190.28,0.022,,1,3,46,28,,,,-0.004,-0.021,-0.020,,*27`

| # after `$KSXT` | Field | Format |
|---|---|---|
| 1 | UTC | yyyymmddhhmmss.ss |
| 2 | Lon | deg, 8 dp |
| 3 | Lat | deg, 8 dp |
| 4 | Height (MSL) | m, 4 dp |
| 5 | Heading | 2 dp |
| 6 | Pitch | 2 dp |
| 7 | Track true (COG) | 2 dp |
| 8 | Vel | km/h, 3 dp |
| 9 | Roll | 2 dp |
| 10 | Pos qual | 0 none, 1 single, 2 RTK float, 3 RTK fixed |
| 11 | Heading qual | same coding |
| 12 | #hsolnSVs (slave) | |
| 13 | #msolnSVs (master) | |
| 14-16 | East, North, Up from base | m, 3 dp |
| 17-19 | EastVel, NorthVel, UpVel | km/h, 3 dp, null if none |
| 20-21 | Reserved | |
| - | `*xx` | XOR checksum |

The checksum is an NMEA-style 2-hex XOR. (Bynav's KSXT is different; see §5.)

### 1.3 UM981S tilt (survey pole). Commands and logs (UM981S manual R1.2 [U9] and Tilt Compensation Instructions R1.1 [U10])
1. Check the firmware is the tilt-capable build: `VERSIONA` on COM1 ([U10] §1.2).
2. Lever arm, once, then `SAVECONFIG`: `CONFIG IMUTOANT OFFSET <x> <y> <z> <stdx> <stdy> <stdz>`. Example `CONFIG IMUTOANT OFFSET -0.025 0.031 0.040 0.010 0.010 0.010`, in metres, "from the center of the UM981/UM981S module to the phase center of the antenna" ([U9] §1.1 p.1).
3. If the module is not mounted flat: `CONFIG INS ANGLE <X> <Y> <Z>` in 0.01° units, 0-36000. Example `CONFIG INS ANGLE 0 9000 18000` ([U9] §1.2 p.1-2).
4. **Every power-up** ([U10] §2.2): `CONFIG INS SLANTMEAS` (enable tilt), then `CONFIG ANTENNADELTAHEN 2.190` (pole length from antenna phase centre to pole tip, m), then `SLANTSTATUSA 1`.
5. Disable INS: `CONFIG INS DISABLE`. Reset to unaligned: `CONFIG INS RESET` ([U9] Table 1-2). Clear learned IMU params: `ERASE IMUPARAM` (effective after restart) ([U9] §1.5).
6. Reliability and auto-init: `CONFIG INSRELIABILITY 1|4|7` (4 is the default). `CONFIG INSRELIABILITY 101` enables auto-init (default) and `107` disables it ([U9] §1.6 p.3-4).
7. Output: `SLANTAPA ONCHANGED` (ASCII) / `SLANTAPB ONCHANGED` (binary, Message ID 514) ([U9] §2.2 p.7).
8. Attitude: `INSATTCOVSA 1` or `INSATTCOVSA COM2 0.01` (up to 100 Hz, Message ID 1449, short header `%`) ([U9] §2.3 p.9).

**SLANTSTATUSA (Message ID 513), [U9] §2.1 Table 2-1 p.5-6.** Example (doc): `#SLANTSTATUSA,40,GPS,FINE,2206,201002000,0,15,18,0;CONVERGENCE,0,0,0,0,0,0*b86cd091`

| # after `;` | Field | Notes |
|---|---|---|
| 1 | Status | ASCII text in A logs. Binary CHAR: 0 WAITING, 5 STATIC, 8 RTKNOFIX, 10 MOVING, 12 INSBIGERR, 15 CONVERGENCE |
| 2 | Calibrate | 0 normal init, 6 IMU calibration |
| 3 | Processing | 0-100 % progress |
| 4 | cReserved | |
| 5 | LeverHight | pole height, **mm** (INT) |
| 6-7 | iReserved[2] | |

The manual's binary table has 7 data fields, but the ASCII example shows 6 values after the status. **The mapping of ASCII values to binary fields is UNVERIFIED.** Parse by position cautiously and rely on the status text.

**SLANTAPA (Message ID 514), [U9] §2.2 Table 2-4 p.8-9.** Example (doc): `#SLANTAPA,39,GPS,FINE,2283,115797630,0,0,18,1;1,0,2283,115797600,40.07863686795,116.23635885107,34.229092,0.009176,0.008366,0.024702,24.016890,107.756493,0.000000,0*32d1306a`

| # after `;` | Field | Type | Unit |
|---|---|---|---|
| 1 | ValidFlag | CHAR | 1 valid / 0 invalid |
| 2 | Reserved | CHAR | |
| 3 | Week | USHORT | GPS week |
| 4 | TowMs | UINT | ms |
| 5 | Lat | DOUBLE | deg (**pole tip**) |
| 6 | Lon | DOUBLE | deg |
| 7 | Hgt | DOUBLE | m (the manual does not say ellipsoidal or MSL: **UNVERIFIED**) |
| 8 | Lat std | FLOAT | m |
| 9 | Lon std | FLOAT | m |
| 10 | Hgt std | FLOAT | m |
| 11 | Slant angle | FLOAT | deg (pole tilt) |
| 12 | Slant azimuth | FLOAT | deg |
| 13 | Reserved1 | FLOAT | |
| 14 | Reserved2 | INT | |

Whether the UM981S also writes tilt-compensated GGA is not stated in either manual: **UNVERIFIED**. Plan to splice SLANTAPA into GGA, as `Tilt.ino` does for the IM19.

**UM981 (non-S, vehicle INS) for contrast** [U11]: INS is enabled by default. Commands are `CONFIG INS DISABLE` / `CONFIG INS RESET`, `CONFIG IMUTOANT OFFSET x y z [a] [b] [c]`, `CONFIG INSSOL OFFSET x y z` (move the output point), `CONFIG INS ALIGNMENTVEL 5.0`, and `CONFIG INS ATTITUDE ...`. Output `INSPVAXA 1` (Message ID 1465). Initialization requires driving straight above the alignment speed (§1.12). **This firmware is not a pole-tilt solution.**

---

## 2. Quectel LG290P / LG580P / LG680P / LG293P

Primary documents: *LG29xP&LGx80P Series GNSS Protocol Specification* V1.2 (2026-03-16) [Q2]; LG290P Hardware Design V1.1 [Q7].

**Factory default baud: 460800.** Sources: Waveshare spec table "UART(4800~921600bps, 460800bps by default)" [P1][P2]; SparkFun hookup guide (prior); RTK Everywhere's LG290P platform rate is `115200 * 4` [S2]. The Quectel protocol spec does not state the default. Supported rates are 9600, 115200, 230400, 460800, 921600 [Q2 §2.3.10][Q7 §4.1.1].

| Item | Command | Source |
|---|---|---|
| (a) Set baud | Current port: `$PQTMCFGUART,W,115200*18` (doc). Specific UART: `$PQTMCFGUART,W,1,115200*05` (doc), `$PQTMCFGUART,W,1,460800*08` (computed). Read: `$PQTMCFGUART,R,1*2B` → `$PQTMCFGUART,OK,1,115200,8,0,1,0*5F` (doc). Whether the change needs `PQTMSAVEPAR` + reset to persist: save it. Immediate effect: **UNVERIFIED**. | V1.2 §2.3.10 p.38-40 |
| (b) Fix rate | `$PQTMCFGFIXRATE,W,<ms>*cs`. `$PQTMCFGFIXRATE,W,1000*59` (doc); 5 Hz `$PQTMCFGFIXRATE,W,200*6A` (computed); 10 Hz `$PQTMCFGFIXRATE,W,100*69` (computed). "In Rover mode, the fix rate is 10 Hz before changing the default value"; base mode is fixed at 1 Hz. | V1.2 §2.3.28 p.65 |
| (b) NMEA per port | `$PQTMCFGMSGRATE,W,<PortType>,<PortID>,<MsgName>,<Rate>*cs`. PortType 1 = UART; PortID 1/2/3. Rate N = "Output once every N position fix(es)", 0 = off. `$PQTMCFGMSGRATE,W,1,1,GGA,1*0A` (doc). Current port: `$PQTMCFGMSGRATE,W,GGA,1*0A` (doc), `...,RMC,1*17`, `...,GSA,1*1E`, `...,GST,1*0B` (computed). Supported names: RMC, GGA, GSV, GSA, VTG, GLL, GBS, GNS, GST, ZDA, HDT, THS, PQTMEPE, PQTMPVT, PQTMTAR, PQTMNAV, ... (Table 6). V1.0 notes GSA/GSV are fixed at 1 Hz. Disable all on a port: `$PQTMCLRMSG,1,1*1C` (doc). | V1.2 §2.3.15 p.45-50; §2.3.61 p.112 |
| (c) Rover | `$PQTMCFGRCVRMODE,W,1*2A` (computed; doc example is `,W,2*29` for base). Mode 1: "the receiver will restore to default NMEA message output state". Mode 2 base: disables NMEA, enables MSM4 + 1005. Read `$PQTMCFGRCVRMODE,R*32`. RTK Everywhere saves and resets after a mode change. | V1.2 §2.3.25 p.63 |
| Dynamics | `$PQTMCFGNAVMODE,W,<0\|5\|11\|14>`: 0 normal, 5 dynamic flight, 11 mower, 14 agriculture. Default LG290P: **11 (mower)**. Not supported on LG293P(00). | V1.2 §2.3.64 p.117 |
| (d) Save | `$PQTMSAVEPAR*5A` → `$PQTMSAVEPAR,OK*72` (doc). Factory restore `$PQTMRESTOREPAR*13` (doc, takes effect after restart). | V1.2 §2.3.7 p.36 |
| (e) HAS PPP | Syntax: `$PQTMCFGPPP,W,<Mode>[,<Datum>,<Timeout>,<HorStd>,<VerStd>]*cs`. Mode 0x00 disable, **0x01 B2b PPP, 0x02 E6 HAS**. Datum 1 WGS84, 2 PPP original, 3 CGCS2000. Timeout 90-180 s (default 120). HorStd/VerStd 0-5 m (defaults 0.10/0.15). **E6 HAS + WGS84: `$PQTMCFGPPP,W,2,1,120,0.10,0.15*68`** (computed; same string as the SparkFun code comment). The doc example `$PQTMCFGPPP,W,1,2,120,0.10,0.15*68` is **B2b PPP with PPP-original datum**; the Quectel forum reply (2026-12-14) posted that same string for HAS, which is wrong per the spec. Disable `$PQTMCFGPPP,W,0*6D`; read `$PQTMCFGPPP,R*74` → `$PQTMCFGPPP,OK,01,2,120,0.10,0.15*0B` (doc). Monitor: `$PQTMCFGMSGRATE,W,PQTMPPPNAV,1,1*47`. Firmware: RTK Everywhere enables HAS at version ≥ 2.01 (R02A01) or `PPP_TEMP` builds. LG293P(00): not supported. | V1.2 §2.3.60 p.111; §2.3.66 p.120; [Q5]; [S2] |
| (f) Heading (LG580P only) | Output `$PQTMTAR` ("Only LG580P (03) supports the sentence"); enable `$PQTMCFGMSGRATE,W,PQTMTAR,1,1*09` (computed, last field = MsgVer 1 per the PQTMEPE example form). Baseline hint `$PQTMCFGBLD,W,1.000*68` (doc; 0 = auto, max 5 m). Standard `HDT`/`THS` also exist. | V1.2 §2.3.42 p.86; §2.3.43 p.88 |
| (f) Tilt | No IMU in LG290P. Use an external IM19 (RTK Everywhere `Tilt.ino`) or splice your own IMU. `$PQTMCFGANTDELTA,W,E,N,H` is only an ARP offset reported in RTCM 1006 DF028, **not** a pole-tilt input. | V1.2 §2.3.47 p.92 |
| Identification | `$PQTMVERNO*58` → `$PQTMVERNO,LG290P03AANR01A03S,2024/04/30,10:53:07*18` (doc). The prefix gives the model (`LG290P03`, `LG580P03`, `LG680P03`, `LG293P..`), and `R01A03` gives the version (RTK Everywhere maps R02A01 → 201). There is also an output message `$PQTMVER,<MsgVer=1>,MODULE,<VerStr>,<BuildDate>,<BuildTime>*cs` (§2.3.1). When it is emitted (boot or on request) is **UNVERIFIED**. | V1.2 §2.3.9 p.37 |

**PQTMTAR field layout (V1.2 §2.3.42 p.86-87).** Example (doc): `$PQTMTAR,1,165034.000,4,,0.860,1.124780,1.254125,50.968541,0.254125,0.125485,0.012547,21*52`

| # | Field | Notes |
|---|---|---|
| 1 | MsgVer | always 1 |
| 2 | Time | UTC hhmmss.sss |
| 3 | Quality | 0 invalid, 1 SPS, 2 DGPS/SBAS, 3 PPS, **4 fixed heading (RTK int)**, 5 float heading |
| 4 | Res | always null |
| 5 | Length | baseline, m |
| 6 | Pitch | deg, -90..90, null if invalid |
| 7 | Roll | deg, -180..180 |
| 8 | Heading | deg, 0..360 |
| 9 | Acc_Pitch | deg |
| 10 | Acc_Roll | deg |
| 11 | Acc_Heading | deg |
| 12 | UsedSV | satellites in heading solution |

**PQTMPPPNAV (V1.2 §2.3.66 p.120-122)** fields: MsgVer, TimeStatus, TimeRef, UTC, Date, TOW, WN, LeapSec, Datumid, Reserved, **SolType** (0 none, 1 single, 2 SBAS, 3 fixed/survey-in, 5 DGNSS, **6 PPP converging, 7 PPP converged**, 8 RTK float, 12 RTK fixed), Reserved, Lat, Lon, Alt, Sep, Res, Res, LatStd, LonStd, AltStd, Res, Res, DiffID, DiffAge, Res, SatView, SatUsed, 6x Res, HVel, VVel, HVelStd, VVelStd, Res, Res, COG, Res, Res.

**Board wiring (Waveshare LG290P) [P2]:** the pins are TXD2/RXD2 (labelled "outputs base-station differential data" / "for RTCM differential input") and TXD3/RXD3 (labelled "supports NMEA output" / "for channel debugging"). USB-C is a CH343 USB-UART. Which LG290P UART the CH343 is on is not stated (probably UART1: **UNVERIFIED**). Recommended: connect the ESP32 to UART2 or UART3, then enable GGA/RMC/GSA/GST on that `PortID` and send RTCM into the same RX.

**Clone firmware warning [Q6]:** one forum user's AliExpress LG290P ran a Unicore-like command set (`mode rover`, `log com1 gpgga ontime 0.1`, `saveconfig`) documented in "LGXX0P高精度模组产品数据接口协议-20250401.pdf". If `$PQTMVERNO` gets no reply, try `VERSIONA`. **UNVERIFIED.**

---

## 3. Quectel LC29H (DA / EA / BA)

Primary documents: *LC29H&LC79H Series GNSS Protocol Specification* V1.5 (2025-09-12) [Q3]; LC29H Series Module Specification V1.9 [Q4].

**Factory default baud:** DA and BA **115200** on UART1. **EA 460800** [Q4]. LC29H non-EA I/O is **2.8 V typ** ("The voltage domain is 1.8 V for certain interfaces or pins (excluding LC29H (EA))") [Q4], so check the board level shifting before wiring 3.3 V ESP32 pins.

| Item | Command | Source |
|---|---|---|
| (a) Set baud | `$PAIR864,0,0,115200*1B` (doc), `$PAIR864,0,0,460800*16` (computed). PortType 0 = UART, Index 0 = UART1. "The module must be rebooted after changing the port baud rate." Losses are possible below 460800 at 10 Hz. | V1.5 §2.4.49 p.135 |
| (b) Fix rate | `$PAIR050,<ms>*cs`, range 100-1000. `$PAIR050,1000*12` (doc), `$PAIR050,200*21`, `$PAIR050,100*22` (computed). **DA: only 1000.** EA default 100 (10 Hz). EA procedure: `$PAIR382,1*2E`, `$PAIR003*39`, `$PAIR050,...`, `$PAIR513*3D`, `$PAIR002*38`, then an extra restart. On BA/EA above 1 Hz only RMC/GGA follow the rate; GSA/GSV stay at 1 Hz. | V1.5 §2.4.9 p.97 |
| (b) NMEA | `$PAIR062,<Type>,<N>*cs`: 0 GGA, 1 GLL, 2 GSA, 3 GSV, 4 RMC, 5 VTG, 8 GST. "LC29H (BA, CA, DA, EA) ... only support setting `<Type>` to 0-5" → **no GST on RTK variants**. "LC29H (EA) only supports setting `<OutputRate>` to 0 or 1." Examples: GGA `$PAIR062,0,1*3F`, RMC `$PAIR062,4,1*3B`, GSA `$PAIR062,2,1*3D`, GSV off `$PAIR062,3,0*3D` (computed). Response `$PAIR001,062,0*3F` (doc). | V1.5 §2.4.13 p.101 |
| (c) Rover | `$PQTMCFGRCVRMODE,W,1*2A` (computed). "Takes effect after executing $PQTMSAVEPAR and then restarting the module." Supported on BA/CA/DA/EA. | V1.5 §2.3.14 p.54 |
| (d) Save | `$PQTMSAVEPAR*5A` or `$PAIR513*3D` | V1.5 §2.3.2, §2.4.46 p.132 |
| (e) E6/HAS | Not supported (L1/L5 only) | [Q4] |
| (f) Tilt/heading | BA has an IMU for **vehicle** DR only. EA heading "implemented with two pieces of LC29H (EA) modules". No pole tilt. | [Q4] note ① |
| Identification | `$PQTMVERNO*58` → `$PQTMVERNO,LC29HAANR01A04S,2022/11/04,16:39:48*34` (doc). The prefix `LC29HDA`/`LC29HEA`/`LC29HBA` should identify the variant. Only the AA example is in the doc; variant prefixes are **UNVERIFIED**. | V1.5 §2.3.1 p.37 |

---

## 4. u-blox ZED-F9P / ZED-X20P (UBX binary)

Primary documents: *u-blox X20 HPG 2.10 Interface description* UBXDOC-304424225-21263 R02 [X4]; ZED-X20P Integration manual [X2]; HPG 2.10 release notes [X3]. The F9P interface description was **not** re-retrieved in this pass.

**Frame:** `B5 62 <class> <id> <len LE16> <payload> CK_A CK_B`. The Fletcher-8 checksum runs over class through payload.

**Factory default baud:** X20P **38400** (`CFG-UART1-BAUDRATE` 0x40520001 default 38400, [X4] p.229). F9P 38400: u-blox family default, not re-verified here.

**UBX-CFG-VALSET (0x06 0x8A)** payload: `version U1 (0x00)`, `layers X1` (bit0 RAM, bit1 BBR, bit2 Flash), `reserved U1[2]`, then key (U4 LE) + value pairs [X4] §3.10.6 p.58. Keys are from [X4] §6.9 (pages 194-229). Frames below are **computed**:

| Item | Key(s) | Frame (layers = RAM+BBR+Flash, 0x07) |
|---|---|---|
| (a) UART1 115200 | CFG-UART1-BAUDRATE 0x40520001 U4 | `B5 62 06 8A 0C 00 00 07 00 00 01 00 52 40 00 C2 01 00 F9 E7` |
| (b) GGA, RMC, GSA, GST on UART1 every epoch | CFG-MSGOUT-NMEA_ID_GGA_UART1 0x209100bb, _RMC_ 0x209100ac, _GSA_ 0x209100c0, _GST_ 0x209100d4 (U1; defaults 1, 1, 1, 0) | `B5 62 06 8A 18 00 00 07 00 00 BB 00 91 20 01 AC 00 91 20 01 C0 00 91 20 01 D4 00 91 20 01 72 47` |
| (b) 5 Hz | CFG-RATE-MEAS 0x30210001 U2 = 200 ms (default 1000) | `B5 62 06 8A 0A 00 00 07 00 00 01 00 21 30 C8 00 BB B7` |
| (c) Rover | Rover is the default (CFG-TMODE-MODE disabled). Dynamics: CFG-NAVSPG-DYNMODEL 0x20110021 (default 0 PORT) | - |
| (d) Save | Writing to the Flash layer (bit 2) persists. No separate save command is needed. | - |
| (e) HAS (X20P only) | CFG-NAVCOR-ENABLE_GAL_HAS 0x100d0002, type L, default 0 ([X4] p.194/224). The release notes spell it `CFG-NAVCOR-ENABLE_GALHAS` [X3]. The integration manual says HAS is "Supported as of firmware version HPG 2.11", while the HPG 2.10 RN lists it [X2][X3]. "Allows the receiver to fall back to Galileo HAS corrections when host-provided corrections are unavailable." | `B5 62 06 8A 09 00 00 07 00 00 02 00 0D 10 01 C0 B3` |
| (f) Heading | Two receivers, moving base (RTCM 4072 from base to rover). Output UBX-NAV-RELPOSNED (0x01 0x3C): offset 8 relPosN I4 cm, 12 relPosE, 16 relPosD, 20 relPosLength I4 cm, **24 relPosHeading I4 1e-5 deg**, 32-35 HP components (0.1 mm), 36-48 acc N/E/D/Length (0.1 mm), **52 accHeading U4 1e-5 deg**, 60 flags X4 | [X4] NAV-RELPOSNED; X20P moving-base app note |
| (f) Tilt | No IMU. Use IM19 (RTK Everywhere supports IM19 + ZED-X20P) | - |
| Identification | Poll UBX-MON-VER: `B5 62 0A 04 00 00 0E 34`. Reply payload: `swVersion CH[30]`, `hwVersion CH[10]`, then N × `extension CH[30]` ([X4] §3.13.10 p.91). Strings like `FWVER=HPG 2.10` / `MOD=ZED-X20P` are what the SparkFun library parses. Exact formats are **UNVERIFIED** in the u-blox doc. | |

---

## 5. Bynav M10 / M20 / M20D / M21 (incl. WitMotion WTRTK-M10/M20/M20D)

Primary documents: *Bynav UG017 Interface Protocol* V2.1 (2024-11-25), "applicable to all series of Bynav products" [B1]; M20 datasheet UG079 V1.23 [B2]; C2-M2X quick start AN117 [B5].

**Factory default baud: UNVERIFIED.** Bynav datasheets give only "Up to 921600 baud rate, 8 bits, no parity bit, 1 stop bit" (UG079 Table 5-2). WitMotion's WTRTK-M page gave 115200 (prior 2026-12-21; the page is now an image and could not be re-read). gnss.store sells "Factory default" vs "NMEA rover" presets, which suggests the factory NMEA output may be off. Probe 115200, then 460800, then 921600.

| Item | Command | Source |
|---|---|---|
| (a) Set baud | `SERIALCONFIG COM1 460800`. Ports COM1-COM3. Rates 4800-921600 incl. 576000. Then `SAVECONFIG`. | UG017 §3.1.21 p.36-37 (doc form `SERIALCONFIG COM1 19200`) |
| Port protocol | `INTERFACEMODE COM1 AUTO AUTO` (input AUTO = BYNAV + RTCM; doc example `INTERFACEMODE COM1 BYNAV BYNAV`) | UG017 §3.1.11 p.30 |
| (b) NMEA at N Hz | `LOG COM1 GPGGA ONTIME 0.2` (period in seconds; doc example `LOG COM1 GPGGA ONTIME 1 0.5 hold`). Same for `GPRMC`, `GPGSA`, `GPGST` (all in UG017 §4.1). `hold` makes it survive `UNLOG`. Stop: `UNLOG` (§3.1.33). Measurement/PVT rate: `SET OBSFREQ 5` ("min. 2Hz ... no need to set PVTFREQ"; takes effect after `SAVECONFIG` and reboot) | UG017 §3.1.14 p.32-33; §3.1.22 p.37 |
| (c) Rover | Rover appears to be the default. Base via `FIX BASE 60 3` / `FIX AUTO` / `FIX POSITION lat lon hgt`. `FIX NONE` "clear[s] the base station coordinates" but the doc does not say it returns to rover: **UNVERIFIED** | UG017 §3.1.36 p.46; §3.2.2 p.48 |
| (d) Save | `SAVECONFIG`. `REBOOT` §3.1.18. `FRESET` §3.2.3 | UG017 §3.1.20 p.36 |
| (e) E6/HAS | M20: "Galileo: E1, E5a, E5b, E6(HAS)*", where "*Supported in special firmware" (UG079 Table 1-1). UG017 V2.1 has **no** HAS/E6 command; PPP pos types there refer to TerraStar. **UNVERIFIED** | [B2] |
| (f) Dual-antenna heading (M20D/M21D) | `LOG COM1 HEADINGA ONTIME 1` (doc recommendation `LOG HEADINGA ONTIME 1`, Message ID 971). Also `GPHDT` (§4.1.9), `KSXT` (`LOG KSXT ONTIME 1`, §4.4.3), `HEADINGOFFSET` (§3.2.5) | UG017 §4.2.10 p.103 |
| (f) INS (M21/M22) | Lever arm `SETINSTRANSLATION ANT1 x y z [xsd ysd zsd]` (also `ANT2`, and `USER` = move the output point). Profile `SETINSPROFILE LAND\|MARINE\|FIXEDWING\|FOOT\|RAIL\|AGRICULTURE`. Calibration `INSCALIBRATE RBV NEW 0.5`. Output `LOG COM1 INSPVAA ONTIME 0.2` (Message ID 507). **No pole-tilt mode is documented in UG017.** | UG017 §3.3.1 p.58, §3.3.4 p.60, §3.3.6 p.61, §4.2.16 p.112 |
| Identification | `LOG VERSION` → `$BDVER,V7.54_0EC870_T,19060377,21010633,21010525,21010643,20122624,20101504,20073004,20122406*71` (doc). Fields: firmware, FPGA, ARM, PB, solution base, kernel, web server, web interface, checksum. Newer sample in AN117: `$BDVER,V7.81_D0808F_T,...*50` | UG017 §4.3.20 p.160; [B5] |

**HEADINGA layout (UG017 §4.2.10 p.103-104).** NovAtel-style header `#HEADINGA,<port>,...;`. Example (doc): `#HEADINGA,COM3,0,0,FINESTEERING,1975,394129.000,00000000,0000,113;SOL_COMPUTED,NARROW_INT,1.328605294,296.248487535,-71.075350314,0,0.200,0.500,"0000",29,24,29,7,00,00,10,01*63131FA1`
Fields after `;`: sol stat, pos type, length (m), heading (0-360°, ANT1→ANT2), pitch (±90°), reserved, hdg std dev (°), ptch std dev (°), stn ID (Char[4]), #SVs, #solnSVs, #obs, #multi, sol source (Hex; bits 2-3: 0 primary, 1 secondary antenna), ext sol stat, Galileo+BDS sig mask, GPS+GLONASS sig mask, CRC32.

**INSPVAA layout (UG017 §4.2.16 p.112).** Example (doc): `#INSPVAA,ICOM4,0,0.0,FINESTEERING,2107,34642.000,00000000,03de,68;2107,34642.000000000,28.23317128813,112.87712303748,81.5374,-0.0060,-0.0437,0.0013,179.714439972,-0.352008098,1.265366582,INS_ALIGNMENT_COMPLETE*3d5a8ba9`
Fields: Week, Seconds, Lat, Lon, Hgt (ellipsoid, m), North vel, East vel, Up vel (m/s), Roll, Pitch, Azimuth (°), Status (INS status enum, Table 4-8), CRC32.

**Bynav KSXT (UG017 §4.4.3 p.164-165)** differs from Unicore's. Example (doc): `$KSXT,20191219093115.00,112.87713062,28.23315515,65.5618,0.00,0.00,336.65,0.010,,3,0,0,23,-1075.146,-98.462,-8.618,-0.004,0.009,0.004,1.0,30,*3FCF0C9B`. Fields 1-19 match Unicore's order (time, lon, lat, height, heading, pitch, track, speed km/h, roll, pos status, heading status, #SV heading, #SV position, E/N/U, E/N/U vel). Bynav then appends extra fields (`1.0,30,` in the example), which are documented on p.165 but not captured here, and uses an **8-hex-digit checksum**. Write a parser that accepts both.

---

## 6. ComNav / SinoGNSS K8xx and K9xx

Primary document: *ComNav OEM Board Reference Manual* CNT-OEM-RM001 Rev 1.8 (2019-12-05) [C4]. This predates the K9 series (QC7820, 2025). **No public K9 command manual was found.** K9-specific features (HAS, IMU/tilt) are therefore UNVERIFIED.

**Factory default baud: 115200.** "Default baudrate:115200" (§3.2.4). The K-series User Guide v2.1.3 says "the default baud rate of OEM board is 115200".

| Item | Command | Source |
|---|---|---|
| (a) Set baud | `COM COM1 460800` (doc form `COM COM1 9600`). Ports COM1, COM2, COM3, USB, GPRS, COM4. Rates 1200-921600 | §3.2.4 |
| (b) NMEA | `LOG COM1 GPGGA ONTIME 0.2`. The doc gives `LOG <message-type> [trigger] [period] [offset]`, and its examples include the port form (`log com2 rtcm1005b ontime 10`), so the GPGGA string is formed by analogy. Same for `GPRMC`, `GPGSA`, `GPGST` (§4.3.1.1.x). Rate: `SET PVTFREQ 5` / `SET RTKFREQ 5` appear in the `SET` examples (Table 16); semantics **UNVERIFIED** | §3.2.15, §3.2.39 |
| (c) Rover | Default (UNVERIFIED). Base: `FIX POSITION lat lon hgt` (§3.2.9), `REFAUTOSETUP` (§3.2.23). Return to rover: **UNVERIFIED** | |
| (d) Save | `SAVECONFIG` (saves logs on all ports, FIX, COM baud, ECUTOFF, PJK, PPS offset, INTERFACEMODE; Table 14). `FRESET` §3.2.10 | §3.2.35 |
| (e) HAS | K901/K902/K922 sheets (Ver.2025.06.17) claim "PPP-B2b, PPP-HAS Service" and E6c*. **Command UNVERIFIED** | [C1][C2][C3] |
| (f) Heading | `LOG HEADINGA ONCHANGED` (recommended input `log headingb onchanged`, Message ID 971). Also `GPHDT` (§4.3.1.1.6, e.g. `$GPHDT,154.6566,T*06`) and `$PTNL,AVR` (`log ptnlavr ontime 1`, §4.4.1.3 p.204, yaw/tilt controlled by `SET RECEIVERROLE`). `HEADINGOFFSET` §3.2.11 | §4.2.4.1 p.99-100 |
| (f) IMU tilt (K803D "Auto-IMU for 60° tilt"; K902/K922 "Onboard IMU") | **No command or sentence documented in any public ComNav manual found. UNVERIFIED.** The fork's `SET IMU ENABLE` / `SET POLEHEIGHT` / `$GNTLT` do not appear in the reference manual. Ask the AliExpress seller for the K9 "command manual" | [C4] |
| Identification | `LOG VERSIONA` (doc example `LOG VERSIONA`; "Recommended Input: log version", Message ID 37). Abbreviated reply example (abridged line breaks) `<VERSION COM1 0 60.0 UNKNOWN 0 0.000 00000000 0000 1114 < 1 < GPSCARD "S2002" "00902165" "CARD-501AA-22" "1.10A-1.10A" "1.000" "2012/May/ 5" "18:18:52"`. Fields: #comp, type, model, PSN, HW ver, SW ver, boot ver, comp date, comp time. The ASCII header is NovAtel-style `#VERSIONA,COM1,...` (header example `#HEADINGA,COM1,0,60.0,FINESTEERING,...`, §3.1) | §4.2.3.4 p.97-98 |

**ComNav HEADING layout (§4.2.4.1 p.99-100).** Same order as Bynav/NovAtel: sol stat, pos type, length (0-3000 m), heading (0-360°), pitch (±90°), reserved, hdg std dev, ptch std dev, stn ID, #SVs, #solnSVs, #obs, #multi, reserved, ext sol stat, reserved, sig mask, CRC32.

---

## 7. Allystar TAU13xx (CYNOSURE binary "HD" protocol)

Primary documents: *ALLYSTAR GNSS Receiver Protocol Specification* V2.3 (T-5-1908-001, 2019) [AL3]; TAU1312 Datasheet V1.4 [AL1].

**Factory default baud: 115200** (TAU1312 DS V1.4 §5 Table 12). The default outputs are GGA, GSA, GSV, RMC, ZDA and TXT-ANT. Input "automatically accepts ... HD binary sentence, NMEA, RTCM."

**Frame:** `F1 D9 <class> <id> <len LE16> <payload> CK_1 CK_2`. Fletcher-8 over class..payload, the same algorithm as UBX (verified against all doc examples).

| Item | Bytes | Source |
|---|---|---|
| (a) Set baud | CFG-PRT 0x06 0x00, len 8: portID U1 (0 = UART0, 1 = UART1), res U1[3], baud U4. UART0 115200 (doc): `F1 D9 06 00 08 00 00 00 00 00 00 C2 01 00 D1 E0`. UART0 460800 (computed): `F1 D9 06 00 08 00 00 00 00 00 00 08 07 00 1D BE` | V2.3 §5.4.1 p.37 |
| (b) NMEA | CFG-MSG 0x06 0x01, len 3: class, msgID, period. NMEA class = 0xF0. Sub-IDs confirmed by doc examples: **GGA 0x00** (poll example), GLL 0x01, GSV 0x04, VTG 0x06. GGA every fix (computed): `F1 D9 06 01 03 00 F0 00 01 FB 10`. **GSA, RMC, GST sub-IDs: UNVERIFIED** (not in the examples). "Period" is described as "per update rate" in the RTCM example and as "1 per 2 seconds" in the GSV example: ambiguous | V2.3 §5.4.2 p.38 |
| (b) Rate | The TAU1312 caps RTK and PVT at **5 Hz**. The rate-setting message is not in the V2.3 overview table: **UNVERIFIED** | [AL1] |
| (c) Rover | Default (UNVERIFIED). Base via CFG-SURVEY / CFG-FIXEDLLA (§5.4.13-5.4.15) | |
| (d) Save | CFG-CFG 0x06 0x09: action U4 (0 save, 1 load, 2 clear), mask U4 (bit0 baud, bit1 NMEA rates, bit2 nav). Save baud + NMEA (doc): `F1 D9 06 09 08 00 00 00 00 00 03 00 00 00 1A 07`. Factory reset (doc): `F1 D9 06 09 08 00 02 00 00 00 FF FF FF FF 15 01` | V2.3 §5.4.4 p.41 |
| (e) E6/HAS | No (TAU1312: GAL E1/E5a) | [AL1] |
| (f) Heading/tilt | Not on TAU1312. TAU951M-K2 (L1/L5 + IMU) has tilt; protocol **UNVERIFIED** | |
| Identification | MON-VER poll (doc): `F1 D9 0A 04 00 00 0E 34`. Reply len 32: swVersion S1[16], hwVersion S1[16] | V2.3 §5.5.1 p.64 |

---

## 8. SkyTraq PX1122R / PX1172R / PX1172RH (Phoenix binary)

Primary documents: *AN0037 Binary Messages of SkyTraq Phoenix GNSS Receiver* Ver 1.4.69 (2025-03-26) [ST1]; PX1172RH and PX1122R datasheets [ST2][ST3].

**Factory default baud: 115200** for NMEA and RTCM ports (PX1122R/PX1172R/PX1172RH datasheets). PX1172RH's R-chip firmware-update UART defaults to 460800 [ST2].

**Frame:** `A0 A1 <PL hi> <PL lo> <payload> <CS> 0D 0A`. CS is the XOR of the payload bytes (verified against all doc examples).

| Item | Bytes | Source |
|---|---|---|
| (a) Set baud | 0x05 Configure Serial Port: COM (0 = COM1), baud index (0 4800, 1 9600, 2 19200, 3 38400, 4 57600, **5 115200**, 6 230400, **7 460800**, 8 921600), attribute (0 SRAM, 1 SRAM+FLASH, 2 temporary). 460800 + flash (computed): `A0 A1 00 04 05 00 07 01 03 0D 0A` | AN0037 "CONFIGURE SERIAL PORT (0x5)" |
| (b) Position rate | 0x0E: rate (1, 2, 4, 5, 8, 10, 20, 25, 40, 50) + attribute. 5 Hz to flash (computed): `A0 A1 00 03 0E 05 01 0A 0D 0A`. Doc notes higher baud is needed at ≥ 10 Hz. PX1172RH datasheet lists 1/2/4/5/8 Hz | AN0037 "CONFIGURE SYSTEM POSITION RATE (0xE)" |
| (b) NMEA | 0x64/0x3B Configure NMEA String Interval: 3 ASCII bytes of the sentence (no talker), interval (0-255, 0 = off; the doc says the unit is **second**, which conflicts with > 1 Hz use, so the behaviour at > 1 Hz is **UNVERIFIED**), attribute. GGA (doc): `A0 A1 00 07 64 3B 47 47 41 01 01 1E 0D 0A`. RMC `... 52 4D 43 01 01 03 0D 0A`, GSA `... 47 53 41 01 01 0A 0D 0A`, GST `... 47 53 54 01 01 1F 0D 0A` (computed). Supported: GGA, GNS, GSA, GSV, GLL, RMC, VTG, ZDA, DTM, GBS, GRS, GST, THS, HDT | AN0037 "CONFIGURE NMEA STRING INTERVAL (0x64/0x3B)" |
| (c) Rover | 0x6A/0x06 Configure RTK Mode and Operational Function, 37-byte payload. Field 3 RTK mode 0 = rover. Field 4 (rover) 0 normal / 1 float / 2 moving base. Doc example (rover, normal): `A0 A1 00 25 6A 06 00 00 00 00 07 D0 00 00 00 1E 00 ... 00 A5 0D 0A` (see the doc for the full 37 bytes). Query 0x6A/0x07 → 0x6A/0x83 | AN0037 "CONFIGURE RTK MODE AND OPERATIONAL FUNCTION (0x6A/0x6)" |
| (d) Save | Per-message attribute byte = 1 (SRAM + FLASH) | AN0037 |
| (e) E6 | No (GAL E1/E5b) | [ST2] |
| (f) Heading | PX1172RH: dual antenna, "directional vector from RF_IN1 antenna to RF_IN2 antenna". The heading sentence is `$PSTI,032` per AgOpenGPS forum users. PSTI interval via 0x64/0x21. **PSTI,032 field layout UNVERIFIED** (the SkyTraq PSTI document was not retrieved) | [ST2]; AN0037 0x64/0x21 |
| Identification | 0x02 Query Software Version (doc): `A0 A1 00 02 02 00 02 0D 0A`. Reply 0x80, 14 bytes: type, kernel ver U32, ODM ver U32, revision U32 (YYMMDD) | AN0037 (0x2), (0x80) |

---

## 9. Check of the fork's existing `GNSS_Tilt_Integrated.ino` command strings

`Firmware/RTK_Everywhere/GNSS_Tilt_Integrated.ino` (in the fork, read-only) sends the following. I searched the full text of every manual retrieved above (N4 R1.1, UM981 R1.1, UM981S R1.2, UM981S tilt R1.1, Bynav UG017 V2.1, ComNav RM001 Rev 1.8). The count of matches is 0 for every string listed below:

| Chip path in fork | Fork sends | Found in manual? | Documented equivalent |
|---|---|---|---|
| UM981 | `CONFIG HEADING ENABLE`, `CONFIG INS ENABLE`, `CONFIG ALIGNTYPE HEADING`, `CONFIG TILTCOMPENSATION ENABLE`, `CONFIG POLE LEVERARM 0 0 -h`, `CONFIG ANTENNA LEVERARM x y z`, `CONFIG INS OUTPUTPVA KSXT 5`; parses `$KSXT` for tilt | **No** (0 hits each) | UM981S: `CONFIG IMUTOANT OFFSET ...`, `CONFIG INS SLANTMEAS`, `CONFIG ANTENNADELTAHEN <h>`, `SLANTSTATUSA 1`, `SLANTAPA ONCHANGED` (§1.3). KSXT carries dual-antenna heading, not the pole-tip position |
| ComNav K827/K922 | `SET IMU ENABLE`, `SET IMUTYPE ONBOARD`, `SET TILT COMPENSATE ON`, `SET POLEHEIGHT h`, `SET NMEA GNTLT COM1 5`, `SAVE CONFIG`; parses `$GNTLT` | **No**. Also, the documented save command is `SAVECONFIG` (one word) | None public (§6) |
| Bynav M21/M22 | `ALIGNMENTMODE AUTOMATIC`, `INSCOMMAND ENABLE`, `SET POLEOFFSET 0 0 -h`, `LOG COM1 INSPVA ONTIME 0.2`, `SAVECONFIG` | Only `SAVECONFIG` and the LOG form exist. The doc recommends `INSPVAA` (ASCII suffix) | `SETINSTRANSLATION USER x y z` moves the output point, but no pole-tilt mode is documented (§5) |

Recommendation: treat that file as a placeholder. Replace the UM981 branch with the §1.3 sequence, and gate the ComNav and Bynav branches until vendor manuals are obtained.

---

## 10. Auto-detect sequence (suggested; built from the documented replies above)

For each baud in [115200, 460800, 38400, 921600, 230400] (stop when one matches):
1. Listen about 1.5 s. Classify passive output: `$PQTM` → Quectel; `#...A,<digits>,` → Unicore; `#...A,COM` → NovAtel-style (ComNav/Bynav); `$BDVER`/`$KSXT` → Bynav or Unicore; `B5 62` → u-blox; `F1 D9` → Allystar; `A0 A1` → SkyTraq.
2. Send `$PQTMVERNO*58\r\n` → `$PQTMVERNO,<model...>` (LG290P/LG580P/LG680P/LG293P/LC29H).
3. Send `VERSIONA\r\n` → `#VERSIONA,<num>,...;"UM9xx",...` = Unicore. `#VERSIONA,COM1,...` = ComNav/NovAtel-style.
4. Send `LOG VERSION\r\n` → `$BDVER,...` = Bynav.
5. Send UBX `B5 62 0A 04 00 00 0E 34` → UBX-MON-VER.
6. Send Allystar `F1 D9 0A 04 00 00 0E 34` → MON-VER (it shares bytes 3-8 with the UBX poll).
7. Send SkyTraq `A0 A1 00 02 02 00 02 0D 0A` → ACK + 0x80.

Order matters. Sending ASCII to a binary-only receiver is harmless per the docs (Allystar input "automatically accepts ... HD binary, NMEA, RTCM"). Whether a Unicore receiver ignores `$PQTMVERNO` or returns an error is **UNVERIFIED**.

---

## 11. Sources (accessed 2026-12-22)

- [U2] Unicore *Reference Commands Manual for N4 High Precision Products* V2 R1.1: https://docs.sparkfun.com/SparkFun_UM980_Triband_GNSS_RTK_Breakout/assets/component_documentation/Unicore_Reference_Commands_Manual_For_N4_High_Precision_Products_V2_EN_R1_1.pdf
- [U9] Unicore *UM981/UM981S Commands and Logs Reference Book* R1.2 (July 2025): https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981S_Reference_Commands_Manual_EN_R1.2.pdf?v=1773302181
- [U10] Unicore *UM981S Tilt Compensation Instructions* R1.1 (Sept 2024): https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981S_Instructions_for_Tilt_Compensation_EN_R1.1.pdf?v=1773302181
- [U11] Unicore *UM981 Commands and Logs Reference Book* R1.1: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981_Reference_Commands_Manual_EN_R1.1.pdf?v=1773302181
- [F1] AgOpenGPS forum (E6-HAS UPrecise commands, 2024-02): https://discourse.agopengps.com/t/accuracy-agopen-gps-without-correction-with-a-base/15556/13 ; SparkFun issue #281: https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/issues/281
- [S1]/[S2] Fork source files `GNSS_UM980.ino`, `GNSS_LG290P.ino`, `GNSS_Tilt_Integrated.ino`, `Tilt.ino` under `Firmware/RTK_Everywhere/`
- [Q2] Quectel *LG29xP&LGx80P Series GNSS Protocol Specification* V1.2 (2026-03-16): https://www.quectel.com/content/uploads/2024/09/Quectel_LG29xPLGx80P_Series_GNSS_Protocol_Specification_V1.2.pdf
- [Q3] Quectel *LC29H&LC79H Series GNSS Protocol Specification* V1.5 (2025-09-12): https://forums.quectel.com/uploads/short-url/kZpCxmSeKwY1W8F3DU7ZQXCbhnm.pdf
- [Q4] Quectel LC29H Series Module Specification V1.9: https://www.quectel.com/content/uploads/2024/03/Quectel_LC29H_Series_GNSS_Module_Specification_V1.9.pdf
- [Q5] Quectel forum, Galileo HAS settings LG290P (2026-12-14): https://forums.quectel.com/t/galileo-has-settings-lg290p/63706
- [Q6] Quectel forum, LG290P firmware types (2025-08-29): https://forums.quectel.com/t/lg290p-firmware-types/50331
- [Q7] Quectel LG290P (03) Hardware Design V1.1: https://www.quectel.com/content/uploads/2024/08/Quectel_LG290P03_Hardware_Design_V1.1.pdf
- [P1] Waveshare LG290P product page: https://www.waveshare.com/lg290p-gnss-rtk-module.htm ; [P2] Waveshare wiki: https://www.waveshare.com/wiki/LG290P_GNSS_RTK_Module
- [X2] u-blox ZED-X20P Integration manual: https://content.u-blox.com/sites/default/files/documents/ZED-X20P_IntegrationManual_UBXDOC-963802114-12901.pdf
- [X3] u-blox HPG 2.10 release notes: https://content.u-blox.com/sites/default/files/documents/HPG210_RN_UBXDOC-304424225-21261.pdf
- [X4] u-blox X20 HPG 2.10 Interface description R02: https://content.u-blox.com/sites/default/files/documents/u-blox-X20-HPG-2.10_InterfaceDescription_UBXDOC-304424225-21263.pdf
- [B1] Bynav *UG017 Interface Protocol* V2.1: https://gpswebshop-download.s3.us-east-1.amazonaws.com/Bynav/UG017_Interface+Protocol_Bynav.pdf
- [B2] Bynav *UG079 M20 Datasheet* V1.23: https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UG079_M20_Datasheet_Bynav.pdf?v=1763678951
- [B5] Bynav *AN117 C2-M2X Quick Start Guide*: https://gpswebshop-download.s3.us-east-1.amazonaws.com/Bynav/AN117_C2-M2X+Quick+Start+Guide_Bynav.pdf
- [W3] WitMotion WTRTK-982 manual v24-01.26 (IRB Labs mirror): https://files.irblabs.co/rtk/um982/wtrtk-982-product-specification.pdf
- [C1] [C2] [C3] ComNav K922 / K902 / K901 sheets Ver.2025.06.17: https://comnavtech.com/uploads/soft/20251104/9122daca20c7f5ab8a68f17f1e8cbe57.pdf , https://comnavtech.com/uploads/soft/20251104/81e187a4ddfb0edbfeb4267897f29877.pdf , https://comnavtech.com/uploads/soft/20251104/d50a9f933c1be3b274239271f24254a7.pdf
- [C4] *ComNav OEM Board Reference Manual* Rev 1.8: https://www.comnavtech.com/sp/uploads/soft/20240530/13318ef4a1b9f626ada0ef3df759ec83.pdf ; K-series OEM User Guide v2.1.3: https://www.comnavtech.com/fr/uploads/soft/20240530/5af2a87fd8dac4ecff61ee14dc919470.pdf
- [AL1] Allystar TAU1312 Datasheet V1.4: https://285624.selcdn.ru/syms1/iblock/b42/b42e85dd9a06b7aac048953db2d789fe/9415c414369365396bcc90bd25534734.pdf
- [AL3] *ALLYSTAR GNSS Receiver Protocol Specification* V2.3 (DATAGNSS mirror): https://docs.datagnss.com/rtk-board/files/T-5-1908-001-GNSS_Protocol_Specification-V2.3.pdf
- [ST1] SkyTraq *AN0037* Ver 1.4.69: https://www.skytraq.com.tw/homesite/AN0037.pdf
- [ST2] SkyTraq PX1172RH datasheet: https://macrogroup.ru/upload/iblock/55b/v12zw25p8yhm1cme870nzbz5vq2khzf0/PX1172RH.pdf
- [ST3] SkyTraq PX1122R datasheet v15: https://macrogroup.ru/upload/iblock/917/cctfj4iufzwhjq6yfbrbfcr7u9kfjm1m/PX1122R.pdf
- AgOpenGPS forum, SkyTraq `$PSTI,032`: https://discourse.agopengps.com/t/dual-gps-using-skytraq-receivers/1577/13
