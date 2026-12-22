# Driver facts (code from these)

Compiled 2026-12-22. Each fact cites its primary source (document, version and section). Where a fact comes from vendor source code rather than a manual, the file, repository and commit date are given. Anything not confirmed in a primary source is marked **UNVERIFIED**.

Changes from `rcdemuth/esp32bt-bridge` `src/Imu/*.h` (2026-12-21):
- **Hipnuc:** the SDK requires the HI91 payload length to be exactly 76 bytes. The bridge parser accepts ≥76; tighten it to `== 76`. The SDK also decodes HI81 and HI83, which may appear on newer products (§1.4).
- **WitMotion:** the accel-frame temperature is raw/100 °C on standard-protocol products, but WT61 uses a different formula (§2.3). The RRATE codes above 0x0B differ between the SDK and the manual (§2.5).
- **ST:** every LSM6DSV16X register value marked "verify" in `St6AxisImu.h` (CTRL1=0x06, CTRL2=0x06, CTRL6=0x01, CTRL8=0x01, CTRL3=0x44) matches DS13510 Rev 4 (§4.3).
- **ICM-42688-P:** the data registers are **big-endian** (high byte at the lower address), unlike ST (§5).

---

## 1. Hipnuc HI91 binary frame (CH010/CH020/CH040, HI02/HI05/HI12/HI13/HI14)

Sources:
- [HSDK] `hipnuc/products`, `c/hipnuc/hipnuc_decoder.c`, `hipnuc_data.h`, `python/src/hipnuc/serial_device.py`. HEAD commit `246d2d3`, 2026-12-22. https://github.com/hipnuc/products
- [CH0X0] CH0X0 Series datasheet REV 1.6, §9.1 "Interface Initial Configuration", Table 19. https://download.hipnuc.com/datasheets/ch0x0_datasheet_en.pdf
- The "Command & Programming Manual" is listed in the datasheet §5.3 but is **not public** on download.hipnuc.com. Command facts below come from the SDK.

### 1.1 Link defaults [CH0X0 §9.1]
- UART **115200**, 8 data bits, 1 stop bit, no parity. Protocol "二进制协议(91)" (binary protocol 91). Data frame rate **100 Hz**. Configurable from 9600 to 921600.
- CAN: CANopen, 500 kbps, 100 Hz. Needs an external transceiver on the CH0X0.
- Logic level: I/O-to-ground absolute maximum 3.6 V on the HI12 (datasheet §11.4). The CH0X0 lists IO to GND −0.3 to 5 V absolute maximum. Use 3.3 V logic.

### 1.2 Frame [HSDK `hipnuc_decoder.c`]
```
offset 0  0x5A            SYNC1
offset 1  0xA5            SYNC2
offset 2  u16 LE          payload length (bytes)
offset 4  u16 LE          CRC
offset 6  payload[len]    first byte = tag (0x91 / 0x81 / 0x83)
```
- Header length is 6 bytes (`#define HEADER 6U /* sync (2), payload length (2), CRC (2) */`).
- **CRC:** "CRC-16/XMODEM: poly 0x1021, init 0, no reflection, no final XOR". It is computed over bytes 0 to 3 (sync and length), continued over the payload, and skips the CRC field: `crc16(crc16(0, f, 4), f + HEADER, total - HEADER) == hn_u16(f + 4)`.
- Check value for code testing: CRC-16/XMODEM("123456789") = 0x31C3. This is the standard catalogue value for this algorithm, recomputed on 2026-12-22 with the bitwise algorithm; it is not taken from Hipnuc.

### 1.3 HI91 payload [HSDK `decode_hi91()`]
`HI91_SIZE` is **76** and the SDK rejects any other length. All fields are little-endian.

| Off | Type | Field | Unit on the wire (SDK conversion) |
|---|---|---|---|
| 0 | u8 | tag = 0x91 | |
| 1 | u16 | main_status | bit flags, below |
| 3 | i8 | temperature | °C |
| 4 | f32 | pressure | (Pa, per the SDK field; models without a barometer: **UNVERIFIED** contents) |
| 8 | u32 | system_time | ms |
| 12 | f32[3] | acc x,y,z | **g** (SDK × 9.8 → m/s²; `HIPNUC_GRAVITY 9.8f`) |
| 24 | f32[3] | gyr x,y,z | **°/s** (SDK × π/180) |
| 36 | f32[3] | mag x,y,z | **µT** (SDK × 1e-6 → T) |
| 48 | f32 | roll | ° |
| 52 | f32 | pitch | ° |
| 56 | f32 | yaw | ° |
| 60 | f32[4] | quaternion | (w,x,y,z order **UNVERIFIED**; the SDK copies 4 floats) |

main_status bits (`hipnuc_data.h`):

| Bit | Meaning |
|---|---|
| 0-2 | coordinate setting |
| 3 | gyro bias not yet converged |
| 4 | magnetic disturbance |
| 5 | accel saturated |
| 6 | gyro saturated |
| 7 | attitude not yet converged |
| 9 | device static |
| 10 | magnetometer aiding heading |
| 11 | UTC not synchronized |
| 12 | SOUT pulse |

Use bits 3, 5, 6 and 7 to gate your filter.

Angle convention [CH0X0 §7 "coordinate system"]: "Rotation around the X-axis: Pitch θ, range −90° to 90°; Rotation around the Y-axis: Roll φ, range −180° to 180°". **Hipnuc's pitch is about X and roll is about Y**, the reverse of the NED aerospace convention. Map axes explicitly in your mounting transform.

### 1.4 Other tags the SDK decodes
- **HI81** (104 bytes; INS products, fixed-point):
  - gyro i16 ×0.001 at offset 12
  - acc i16 ×0.0048828 at 18
  - roll/pitch i16 ×0.01° at 42/44
  - heading u16 ×0.01° at 46
  - lon/lat i32 ×1e-7 at 56/60
- **HI83** (bitmap-selected fields): 8-byte header (tag, main_status u16, ins_status, bitmap u32), then fields in ascending bit order. Bit 0 acc f32[3], bit 1 gyr f32[3], bit 3 roll/pitch/yaw f32[3], bit 4 quat, bit 5 device_time u64 (µs), bit 21 att_std f32[3]. Field sizes are in `hi83_size()`.

### 1.5 ASCII commands [HSDK `serial_device.py`, `ros/README.md`, `stm32/hipnuc_f407/User/app.c`]
- Commands are ASCII lines terminated `\r\n`. The device replies with a line `OK` (or `ERR`).
- `LOG VERSION`: identity reply with `KEY=VALUE` fields (`PNAME`, `APP_VER`/`SW_VERSION`, `UUID`/`SN`, `BUILD`).
- `LOG HI91 ONTIME <period_s>`: for example `LOG HI91 ONTIME 0.01` for 100 Hz, `0.02` for 50 Hz (from the STM32 example), `0` to stop.
- `LOG [COMn] <MSG> ONMARK ONCE`: one-shot output; no `OK` acknowledgement.
- `SERIALCONFIG <baud>`: the device ACKs, then switches baud immediately.
- `SAVECONFIG`, `REBOOT`, `FRESET` (factory reset), and `LOG DISABLE` (lasts only until reboot, per `python/README.md`).
- Changing the output coordinate system, the 6-axis/AHRS mode and the gyro range is described only in the non-public manual. **UNVERIFIED.**

---

## 2. WitMotion 0x55 standard protocol (WT901C, HWT901B, HWT905, WT61)

Sources:
- [WSTD] WitMotion SDK documentation, "WIT Standard Communication Protocol" (gitbook, accessed 2026-12-22). https://wit-motion.gitbook.io/witmotion-sdk/wit-standard-protocol/wit-standard-communication-protocol
- [WSDK] `WITMOTION/WitStandardProtocol_JY901`, `ESP32/ESP32_sdk/main/REG.h`, `wit_c_sdk.c` and `main.c` (repo last pushed 2024-08-29). https://github.com/WITMOTION/WitStandardProtocol_JY901
- [WT61P] "WT61 Communication protocol" (gitbook). https://wit-motion.gitbook.io/witmotion-sdk/wt61-protocol/wt61-communication-protocol

### 2.1 Defaults [WSTD register table]
- BAUD register default 0x0002, which means **9600 bps**.
- RRATE register default 0x0006, which means **10 Hz**.
- 8N1 (8N1 is **UNVERIFIED** in WSTD; it is what the SDK examples assume).

### 2.2 Output frame (11 bytes) [WSTD "Protocol Format"; WSDK `WitSerialDataIn()`]
`0x55 | TYPE | D1L D1H D2L D2H D3L D3H D4L D4H | SUM`
- Each value is a signed int16, low byte first.
- `SUM = (0x55 + TYPE + all 8 data bytes) & 0xFF`.
- The SDK resynchronizes by dropping one byte whenever the first byte is not 0x55 or the sum fails.

| TYPE | Content [WSTD] |
|---|---|
| 0x50 | time (YY MM DD HH MN SS, ms u16) |
| 0x51 | acceleration + temperature |
| 0x52 | angular velocity + voltage (voltage only on Bluetooth products) |
| 0x53 | angle (roll, pitch, yaw) + version |
| 0x54 | magnetic field + temperature |
| 0x55 | port status |
| 0x56 | barometric altitude |
| 0x57 | lat/lon |
| 0x58 | ground speed |
| 0x59 | quaternion |
| 0x5A | GPS accuracy |
| 0x5F | register read reply |

### 2.3 Scaling [WSTD §§ "Acceleration Output", "Angular velocity output", "Angular output"; matches WSDK `main.c` lines 91-93]
- `0x51`: acc = raw / 32768 × 16 **g**, per axis. The 4th word is temperature = raw / 100 °C.
- `0x52`: gyro = raw / 32768 × 2000 **°/s**. The resolution is 0.061 °/s per LSB (computed).
- `0x53`: roll (X), pitch (Y), yaw (Z) = raw / 32768 × 180 **°**. The 4th word is the version number. The resolution is 0.0055° per LSB (computed).
- **WT61 exception** [WT61P]: its 0x51 temperature word is `raw / 32768 × 96.38 + 36.53` °C. WT61 frames are only 0x51, 0x52 and 0x53.

### 2.4 Commands (5 bytes) [WSTD "Write Format"; WSDK `WitWriteReg()`]
`0xFF 0xAA | REG | dataL | dataH`

The manual gives three steps: unlock, write, save. The serial command sequence "must be completed within 10S, otherwise it will be automatically locked".

| Purpose | Bytes | Source |
|---|---|---|
| Unlock (KEY reg 0x69 = 0xB588) | `FF AA 69 88 B5` | WSTD; WSDK `KEY_UNLOCK 0xB588` |
| Save (SAVE reg 0x00 = 0x0000) | `FF AA 00 00 00` | WSTD |
| Restart | `FF AA 00 FF 00` | WSTD |
| Factory reset | `FF AA 00 01 00` | WSTD |
| Output rate 100 Hz (RRATE reg 0x03 = 0x09) | `FF AA 03 09 00` | WSTD table / WSDK `RRATE_100HZ` |
| Output rate 200 Hz | `FF AA 03 0B 00` | WSTD / WSDK |
| Baud 115200 (BAUD reg 0x04 = 6) | `FF AA 04 06 00` | WSTD example |
| Output content (RSW reg 0x02) | e.g. `FF AA 02 3E 00` | WSTD example |
| Accel calibration, level surface (CALSW reg 0x01 = 1); then CALSW = 0 and save | `FF AA 01 01 00` … `FF AA 01 00 00` | WSTD; WSDK `WitStartAccCali()` |
| Bandwidth (reg 0x1F) | e.g. `FF AA 1F 01 00` | WSTD |
| Gyro range (reg 0x20) | e.g. `FF AA 20 03 00` (2000 °/s) | WSTD |

RSW bits [WSDK REG.h]: 0x01 time, 0x02 acc, 0x04 gyro, 0x08 angle, 0x10 mag, 0x20 port, 0x40 press, 0x80 GPS, 0x100 velocity, 0x200 quaternion, 0x400 GSA. Acc + gyro + angle = 0x0E.

Baud codes [WSTD / WSDK]: 1 = 4800, 2 = 9600, 3 = 19200, 4 = 38400, 5 = 57600, 6 = 115200, 7 = 230400. Codes 8 (460800) and 9 (921600) apply only to WT931/JY931/HWT606/HWT906.

The SDK waits 10 ms after unlock (20 ms in Modbus mode) and 500 ms after a baud change. After writing BAUD, reopen the host UART at the new rate before sending save.

### 2.5 Conflicts to handle
- **RRATE above 0x0B:** WSDK REG.h has `RRATE_ONCE 0x0c` and `RRATE_NONE 0x0d`. The WSTD table lists 0x0C "single return" and 0x0D "no return", but its note says "HWT906, WT931 can output ... FF AA 03 0C 00: 500Hz, FF AA 03 0D 00: 1000Hz, FF AA 03 10 00: single return". Use only 0x01 to 0x0B on the HWT901B/WT901C.
- **The gyro range register (0x20) exists, but neither source says whether 0x52 scaling follows it.** Keep the default and scale by 2000. **UNVERIFIED** for other ranges.
- **The HWT9073-485 uses the separate "High precision Modbus Protocol"** (listed in the gitbook index), not the 0x55 stream. Not extracted.

---

## 3. CEVA BNO085/BNO086 UART-RVC

Source: [BNO] BNO08X Datasheet 1000-3927 **v1.17**, §1.2.5 "UART-RVC interface", §1.2.5.1 and §1.2.5.2, Figure 1-5 and Figure 1-25. https://www.ceva-ip.com/wp-content/uploads/BNO080_085-Datasheet.pdf

- Mode select (Fig. 1-5): **PS1 = 0, PS0 = 1** selects UART-RVC. The pins are sampled at reset. The external clock or crystal must be used ("The internal clock is not accurate enough").
- Link (§1.2.5.1): **115200 b/s, 8 data bits, 1 stop, no parity**. The device transmits at **100 Hz**.
- Frame (§1.2.5.2, 19 bytes):

| Byte | Field |
|---|---|
| 0-1 | header `0xAA 0xAA` |
| 2 | index u8 (0 to 255, increments) |
| 3-4 | yaw i16 LE, 0.01° (±180) |
| 5-6 | pitch i16 LE, 0.01° (±90) |
| 7-8 | roll i16 LE, 0.01° (±180) |
| 9-10 | x accel i16 LE, **mg** |
| 11-12 | y accel i16 LE, mg |
| 13-14 | z accel i16 LE, mg |
| 15 | MI (motion intent, BNO086 only; otherwise reserved) |
| 16 | MR (motion request, BNO086 only; otherwise reserved) |
| 17 | reserved (0) |
| 18 | checksum = low 8 bits of the sum of bytes 2..17 |

- Datasheet example: `AA AA DE 01 00 92 FF 25 08 8D FE EC FF D1 03 00 00 00 E7`. That decodes to index 222, yaw 0.01°, pitch −1.10°, roll 20.85°, ax −371 mg, ay −20 mg, az 977 mg, checksum 0xE7. Recomputed 2026-12-22: the sum of bytes 2..17 & 0xFF = 0xE7.
- Rotation order: "the rotations should be applied in the order yaw, pitch then roll."
- Accuracy (datasheet accuracy table): Game RV static non-heading error 1.5°, dynamic 2.5°, heading drift 0.5°/min. "In practice the rotation vector is typically accurate to 5˚".

---

## 4. ST ISM330DHCX / ASM330LHHX / LSM6DSOX / LSM6DSV16X (I2C/SPI)

Sources:
- [ISM] ISM330DHCX DS13012 **Rev 7** (Nov 2020)
- [ASMX] ASM330LHHX DS13197 **Rev 9** (Nov 2023)
- [LSMOX] LSM6DSOX DS12814 **Rev 4** (Jun 2024)
- [LSMV] LSM6DSV16X DS13510 **Rev 4** (May 2023)
- [HGK] ISM6HGK256X DS15340 **Rev 1** (Sep 2026)
- [DSK] LSM6DSK320X DS15060 **Rev 1** (Jul 2026)

All at https://www.st.com/resource/en/datasheet/<part>.pdf

### 4.1 Common facts
- **I2C address:** 7-bit `0b110101x`, where x = SDO/SA0. That gives **0x6A** (SA0 = GND) and **0x6B** (SA0 = VDD) [ISM §5.1.1 "I²C serial interface"; LSMV §5.1.1; same rule in ASMX, LSMOX].
- **WHO_AM_I, register 0x0F:**

| Part | Value | Source |
|---|---|---|
| ISM330DHCX | 0x6B | [ISM §9.11] |
| ASM330LHHX | 0x6B | [ASMX §9.11] |
| LSM6DSOX | 0x6C | [LSMOX §9.14] |
| LSM6DSV16X | 0x70 | [LSMV §9.13] |
| ISM6HGK256X and LSM6DSK320X | 0x75 | [HGK][DSK register map] |

- **Output registers:**
  - OUT_TEMP_L 0x20 / H 0x21 at 256 LSB/°C [ISM Table 4 "Temperature sensor characteristics"]
  - OUTX_L_G **0x22** to OUTZ_H_G 0x27
  - OUTX_L_A **0x28** to OUTZ_H_A 0x2D
  - All int16, **little-endian**. A 12-byte burst from 0x22 returns gyro then accel, with IF_INC set [ISM §8 register map; LSMV §8].
- **Sensitivity** [ISM Table 2 "Mechanical characteristics"; LSMV Table 3 "Mechanical characteristics"; ASMX; LSMOX]:

| Sensor | Full scale | Sensitivity |
|---|---|---|
| Accel | ±2 / 4 / 8 / 16 g | 0.061 / 0.122 / 0.244 / 0.488 mg/LSB |
| Gyro | ±125 / 250 / 500 / 1000 / 2000 / 4000 dps | 4.375 / 8.75 / 17.50 / 35 / 70 / 140 mdps/LSB |

  The ±4000 dps figure comes from [ISM].

### 4.2 ISM330DHCX (also ASM330LHHX and LSM6DSOX; same layout)
- **CTRL1_XL 0x10** [ISM §9.12, Tables 42-43]:
  - `ODR_XL[3:0]` in bits 7:4. 0100 = 104 Hz (high-performance when XL_HM_MODE = 0).
  - `FS[1:0]_XL` in bits 3:2: **00 ±2 g, 01 ±16 g, 10 ±4 g, 11 ±8 g**. Not monotonic.
  - `LPF2_XL_EN` in bit 1.
  - **0x48** = 104 Hz, ±4 g.
- **CTRL2_G 0x11** [ISM §9.13, Tables 44-46]:
  - `ODR_G[3:0]` in bits 7:4.
  - `FS[1:0]_G` in bits 3:2: 00 ±250, 01 ±500, 10 ±1000, 11 ±2000.
  - `FS_125` in bit 1; `FS_4000` in bit 0.
  - **0x40** = 104 Hz, ±250 dps.
- **CTRL3_C 0x12** [ISM §9.14, Table 47]:
  - BOOT bit 7, **BDU bit 6**, H_LACTIVE bit 5, PP_OD bit 4, SIM bit 3, **IF_INC bit 2**, bit 1 must be 0, **SW_RESET bit 0**.
  - **0x44** = BDU + IF_INC. Write **0x01** to reset.
- **Bias figures for your calibration budget** [ISM Table 2]: zero-g ±10 mg typ (±65 max); ZRO ±1 dps typ; ZRO drift ±0.005 dps/°C typ.

### 4.3 LSM6DSV16X (differs from 4.2)
- **CTRL1 0x10** [LSMV §9.14, Tables 50-52]: `OP_MODE_XL[2:0]` in bits 6:4 (000 = high-performance), `ODR_XL[3:0]` in bits 3:0. 0110 = 120 Hz, so **0x06** = 120 Hz high-performance. Bit 7 must be 0.
- **CTRL2 0x11** [§9.15, Tables 53-55]: the same layout for the gyro. **0x06** = 120 Hz high-performance.
- **CTRL3 0x12** [§9.16, Table 56]: BOOT bit 7, **BDU bit 6**, **IF_INC bit 2**, **SW_RESET bit 0**. All other bits must be 0. **0x44** is valid.
- **CTRL6 0x15** [§9.19, Tables 62-63]: `LPF1_G_BW[2:0]` in bits 6:4, `FS_G[3:0]` in bits 3:0. FS_G codes: 0000 ±125 (default), **0001 ±250**, 0010 ±500, 0011 ±1000, 0100 ±2000, 1100 ±4000. **0x01** = ±250 dps.
- **CTRL8 0x17** [§9.21, Tables 67-68]: `HP_LPF2_XL_BW[2:0]` in bits 7:5, `XL_DualC_EN` in bit 3, `FS_XL[1:0]` in bits 1:0. FS_XL codes: 00 ±2, **01 ±4**, 10 ±8, 11 ±16 (monotonic, unlike ISM330DHCX). **0x01** = ±4 g.
- Sensitivity at ±4 g is 0.122 mg/LSB, and at ±250 dps is 8.75 mdps/LSB [LSMV Table 3].
- **SFLP fusion** accuracy [LSMV Table 1 "Sensor fusion performance"]: static pitch/roll 1.5°; low-dynamic 0.5°. Do not use it for survey tilt. The SFLP enable sequence is in the 2026-12-21 IMU_COMPARISON.md §6.2 (not re-verified today).

---

## 5. TDK ICM-42688-P

Source: [ICM426] DS-000347 **Revision 1.8** (07/27/2023), mirror https://mosaic-component-datasheets.s3.eu-north-1.amazonaws.com/9/TDK_Invensense-ICM-42688P.pdf. TDK lists v1.9 as current on its product page; v1.9 was not retrieved because TDK's server returned 403/503.

- **I2C address:** `1101000` (0x68) when AP_AD0 = 0, so 0x69 when AD0 = 1 [§ "I2C interface"].
- **WHO_AM_I:** register **0x75** (bank 0), reset value **0x47** [§14.58].
- **REG_BANK_SEL:** 0x76, bits 2:0, accessible from all banks [§14.59].
- **DEVICE_CONFIG:** 0x11. Bit 0 is SOFT_RESET_CONFIG: write 1, then wait 1 ms [§14.1].
- **PWR_MGMT0:** 0x4E [§14.36].
  - Bits 3:2 GYRO_MODE: 11 = low-noise.
  - Bits 1:0 ACCEL_MODE: 11 = low-noise.
  - **0x0F** = both low-noise, temperature sensor on.
  - "Gyroscope needs to be kept ON for a minimum of 45ms". After turning a sensor on from off, "do not issue any register writes for 200µs".
- **GYRO_CONFIG0:** 0x4F [§14.37].
  - GYRO_FS_SEL in bits 7:5: 000 ±2000 (default), 001 ±1000, 010 ±500, **011 ±250**, 100 ±125, 101 ±62.5, 110 ±31.25, 111 ±15.625.
  - GYRO_ODR in bits 3:0: 0110 1 kHz (default), 0111 200 Hz, **1000 100 Hz**, 1001 50 Hz.
  - **0x68** = ±250 dps, 100 Hz.
- **ACCEL_CONFIG0:** 0x50 [§14.38].
  - ACCEL_FS_SEL in bits 7:5: 000 ±16 g (default), 001 ±8, **010 ±4**, 011 ±2.
  - ACCEL_ODR in bits 3:0 (same codes; 1000 = 100 Hz).
  - **0x48** = ±4 g, 100 Hz.
- **Data registers** (bank 0, **big-endian**: the *1 register is the high byte at the lower address) [§§14.5-14.18]:
  - TEMP_DATA1/0 at 0x1D/0x1E
  - ACCEL_DATA_X1 0x1F, X0 0x20, Y1 0x21, Y0 0x22, Z1 0x23, Z0 0x24
  - GYRO_DATA_X1 0x25 … Z0 0x2A
  - One 14-byte burst from 0x1D reads temperature, accel and gyro.
- **Temperature:** °C = TEMP_DATA / 132.48 + 25 for the registers, and FIFO_TEMP_DATA / 2.07 + 25 for the FIFO [§14.6].
- **Sensitivity** [Table "Gyroscope specifications" / "Accelerometer specifications"]:
  - Gyro: FS_SEL = 0 is 16.4 LSB/(°/s); FS_SEL = 3 (±250) is **131 LSB/(°/s)**.
  - Accel: FS_SEL = 0 (±16 g) is 2048 LSB/g; FS_SEL = 2 (±4 g) is **8192 LSB/g**.
- **Bias figures:** initial ZRO ±0.5 °/s (board level); zero-g initial tolerance ±20 mg; zero-g drift ±0.15 mg/°C [same tables].

---

## 6. Bosch BMI270 (config blob note)

Source: [BMI270] BST-BMI270-DS000-08, document revision 1.6 (March 2026), §4.4 "Power-On-Reset (POR) and Device Initialization", flow diagrams a to c. https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf

- CHIP_ID register 0x00 = **0x24**. On SPI, the first (dummy) read switches the interface from I2C to SPI.
- **The device needs a configuration file upload at every power-on.** The sequence is:
  1. Write PWR_CONF (0x7C) = 0x00 to disable adv_power_save, then wait ≥450 µs.
  2. Write INIT_CTRL (0x59) = 0x00.
  3. Burst-write the Bosch config array to INIT_DATA (0x5E), starting with byte 0.
  4. Write INIT_CTRL (0x59) = 0x01.
  5. Wait ≥20 ms, then read INTERNAL_STATUS (0x21). Bit 0 = 1 means initialization OK.
- The config array is published as `bmi270_config_file` in https://github.com/BoschSensortec/BMI270-Sensor-API/blob/master/bmi270.c (cited by the datasheet). Its size is **UNVERIFIED** here.
- The ESP32 I2C driver must support a long burst write, or chunk the write if Bosch's API allows it (chunking is **UNVERIFIED** in the datasheet).
- Not recommended for survey tilt anyway: zero-g ±20 mg; accel noise 0.16 mg/√Hz [BMI270 Table "Accelerometer"].

---

## 7. Yesense binary protocol (YIS130, YIS100, others)

**There is no public Yesense manual.** The facts below come from the vendor C decoder (`analysis_data.c`, Chinese comments, vendor ROS SDK style) as copied into the third-party repo `HViktorTsoi/yesense_ros_driver` (last pushed 2020-10-29), https://github.com/HViktorTsoi/yesense_ros_driver/blob/master/src/analysis_data.c. Confirm against a live capture and the datasheet from sales@yesense.com.

- **Frame:** `0x59 0x53 | TID u16 | payload_len u8 | payload[payload_len] | CK1 | CK2`. The minimum frame is 7 bytes.
- **Checksum:** Fletcher-style, computed over the TID, length and payload (payload_len + 3 bytes, starting at offset 2):
  ```c
  a = 0; b = 0;
  for (each byte d) { a += d; b += a; }   // 8-bit wrap
  ```
  On the wire, CK1 = a and CK2 = b (the decoder compares `data[pos] | data[pos+1] << 8` against `(b << 8) | a`).
- **Payload:** a sequence of `{data_id u8, data_len u8, data[data_len]}` records. Values are int32 little-endian.

| ID | Len | Content | Scale |
|---|---|---|---|
| 0x10 | 12 | accel x,y,z | ×1e-6 (unit m/s², **UNVERIFIED**) |
| 0x20 | 12 | angular rate x,y,z | ×1e-6 (°/s, **UNVERIFIED**) |
| 0x30 | 12 | normalized magnetic field | ×1e-6 |
| 0x31 | 12 | raw magnetic field | ×0.001 |
| 0x40 | 12 | Euler: **pitch, roll, yaw** (that order) | ×1e-6 ° |
| 0x41 | 16 | quaternion | ×1e-6 |
| 0x50 | 11 | UTC | |
| 0x51 | 4 | sample timestamp | |
| 0x52 | 4 | data-ready timestamp | |
| 0x60 | 12 | location | lat/lon ×1e-7, alt ×0.001 |
| 0x70 | 12 | speed | ×0.001 |

- **Default baud, output rate and the configuration commands are UNVERIFIED.**

---

## 8. SparkFun IM19 library and RTK Everywhere `Tilt.ino` (summary)

Sources:
- [TILT] Local fork `Firmware/RTK_Everywhere/Tilt.ino` (2230 lines; read 2026-12-22)
- [IM19LIB] `sparkfun/SparkFun_IM19_IMU_Arduino_Library`, `src/SparkFun_IM19_IMU_Arduino_Library.cpp` (HEAD `a065d60`, 2026-12-18)
- [IM19-PIG] FMI IM19 Product Integration Guide v1.4.1, §3.1.5 and §§4-5

**UART.** "It looks like the IM19 only supports 115200 baud" [TILT header]. GNSS data goes into IM19 UART2 at 115200 and 5 Hz:
- Torch: UM980 sends BESTPOSB, PSRVELB and GPGGA.
- Facet FP: GGA, RMC and GST.

The IM19 returns binary NAVI on UART1 to ESP32 UART2. The IM19 also needs **PPS**, and RTK Fix before initializing.

**Commands.** `IM19::sendCommand("X")` sends `AT+X\r\n` and waits for an `OK` reply [IM19LIB]. `beginTilt()` sends this sequence [TILT ~lines 337-407]:
1. `LOAD_DEFAULT`
2. `GNSS_PORT=PHYSICAL_UART2`
3. `NAVI_OUTPUT=UART1,ON`
4. `INSTALL_ANGLE=…` (optional)
5. `LEVER_ARM[2]=…`
6. `CLUB_VECTOR=0,0,<pole+APC m>`
7. `GNSS_CARD=…`
8. `WORK_MODE=408`
9. `HIGH_RATE=DISABLE`
10. `MEMS_OUTPUT=UART1,OFF`
11. `CORRECT_HOLDER=ENABLE` (old application firmware only)
12. `SET_PPS_EDGE=RISING`
13. `AHRS=ENABLE`
14. `MAG_AUTO_SAVE=ENABLE`
15. save (`AT+SAVE_ALL`)

`WORK_MODE` values [IM19-PIG §3, item 9]:
- 152: tilt mode 1, shake with the tip fixed (default).
- **408:** tilt mode 2, shake or walk; "optional with authorization code".
- 410: tilt mode 3.

**Framing** [IM19LIB]. Each frame starts with ASCII `fmi` plus a type byte (`n` NAVI, 100 bytes; `g` GNSS, 95 bytes; `m` MEMS, 52 bytes) and ends with `ed`. The checksum is a 16-bit sum. NAVI field offsets are in the 2026-12-21 IMU_COMPARISON.md §2 (roll/pitch/heading floats at 48/52/56; lat/lon/alt doubles at 12/20/28; status u32 at 92).

**NAVI status bits** [IM19-PIG §3.1.5; IM19LIB]:

| Bit | Mask | Meaning |
|---|---|---|
| 13 | 0x2000 | shake direction 1 |
| 14 | 0x4000 | shake direction 2 (rotate the pole 90° and shake again) |
| 16 | 0x10000 | GNSS lost |
| 17 | 0x20000 | filter init OK |
| 18 | 0x40000 | PPS ready |
| 19 | 0x80000 | time synced |
| 20 | 0x100000 | GNSS serial connected |

The library helpers build on these bits:
- `isReady()` = RTK fix and bits 18, 19 and 20.
- `isInitialized()` = ready and bit 13, but not yet correcting.
- `isCorrecting()` = ready and bits 17 to 20.

**State machine** [TILT]: TILT_NOT_PRESENT → TILT_STARTED → TILT_INITIALIZED → TILT_CORRECTING. While correcting, the ESP32 rewrites lat/lon/alt in GGA/GNS/RMC/GLL using `getNaviLatitude()/Longitude()/Altitude()`. Altitude is converted from ellipsoidal using the GGA undulation.
