# Tilt compensation on DIY units

The ESP32 computes the pole-tip position and writes it into the GGA, GNS, RMC and GLL sentences **before** they go out over Bluetooth, TCP, USB or to the SD card. The phone app (SW Maps, QField, Field Genius, ...) sees an ordinary position. This is the same splice SparkFun uses for the IM19 (`nmeaApplyCompensation()` in Tilt.ino). The DIY code only supplies a different source of tip positions.

## Settings

| Where | Setting | Meaning |
|---|---|---|
| Instrument Configuration | Enable Tilt Compensation (`enableTiltCompensation`) | On / off |
| Instrument Configuration | Antenna Height a.k.a. Pole Length (`antennaHeight_mm`) | Tip to antenna reference point |
| Instrument Configuration | Antenna Phase Center (`antennaPhaseCenter_mm`) | ARP to phase centre (from the antenna datasheet) |
| Instrument Configuration | Output Tip Altitude (`outputTipAltitude`) | Upstream option: report tip height when not tilting |
| DIY Hardware | IMU (`diyImuType`), IMU baud, IMU TX/RX pins, I2C pins | Which sensor and where it is wired |
| DIY Hardware | IMU mount roll / pitch / yaw | 0/0/0 = IMU board flat, component side up, X arrow toward the front mark |
| DIY Hardware | Heading source (`diyHeadingSource`) | Auto, GNSS motion only, dual-antenna only |
| DIY Hardware | Maximum tilt (`diyTiltMaxDeg`) | No correction above this (default 30°) |
| DIY Hardware | Accelerometer bias / scale X Y Z | Set by the 6-position calibration |

## Three ways to get tilt

| Path | Hardware | How heading is found | Status |
|---|---|---|---|
| **Receiver internal** (`diyImuType` 2) | Unicore **UM981S** board ($166-$223 on AliExpress, 2026-12-22) | Inside the UM981S | Commands from Unicore's UM981S Tilt Compensation Instructions R1.1. The firmware sends `CONFIG INS SLANTMEAS`, `CONFIG ANTENNADELTAHEN <pole>`, `SLANTSTATUSA 1` and `SLANTAPA ONCHANGED` at power-up and again whenever SLANTAPA stops. It splices the SLANTAPA tip position. |
| **FMI IM19** (`diyImuType` 1) | IM19 module ($199.95 SparkFun breakout) | Inside the IM19 | Upstream Tilt.ino. Wire it as on the Torch / Facet FP: receiver second UART → IM19 UART2, IM19 UART1 → ESP32 IMU pins, PPS → IM19. |
| **ESP32 EKF** (`diyImuType` 3-12) | Low-cost IMU: Hipnuc CH040/HI12, WitMotion HWT901B, ST ISM330DHCX / LSM6DSV16X, TDK ICM-42688-P and ICM-20948, Yesense YIS130, BNO085/086 (UART-RVC or I2C), MPU-6050/6500/9250 | RTK motion while rocking the pole; dual-antenna receivers; course over ground | `DiyTilt.ino` + `Firmware/libraries/DiyRtkCore/src/PoleTiltEkf.h`, `ImuI2c.h`, `ImuParsers.h`. RTK Lite runs the same filter (`LiteTilt.cpp`). |

Both the receiver-internal path (UM981S) and the low-cost IMU path are first-class: the same settings, the same NMEA splice, the same status on the screen and in Web Config.

## The ESP32 EKF

- **Rates and frames.** The filter runs at the IMU rate (about 100 Hz) in its own FreeRTOS task. Every RTK fix from the receiver updates it, through the GGA tap in `processUart1Message()`. It works in a local NED frame anchored at the first fix. The body frame is X forward and Z down the pole.
- **State.** Attitude error (3), tip position (3), gyro bias (3) and accelerometer bias (3).
- **Updates:**
  - RTK antenna position through the lever arm `r_A = r_T + C·[0,0,-L]`. This makes yaw observable while the pole moves.
  - Gravity, for roll and pitch, when the dynamics are small.
  - Dual-antenna heading, when present and the pole is within 20° of vertical.
- **Start-up sequence:**
  1. **Hold still** for about 1 s. This captures the gyro bias and levels the attitude from gravity.
  2. **Rock the pole** with the tip planted. A closed-form least-squares rotation between the gyro-predicted antenna track and the RTK track gives yaw (the method in the Wuhan University i2Nav tilt paper). The firmware asks you to rock in two directions.
  3. **Correcting.** The tip is output only with RTK fixed, yaw converged (1σ ≤ 3°, or tilt < 2°), the tip planted and tilt ≤ the limit.
- **Walking.** When the antenna residual says the tip moved, the tip state is re-planted. Course over ground seeds yaw (weakly) only if no rocking alignment has happened yet.
- **Status.** Shown in Web Config (DIY Hardware → Tilt), the CLI `tiltState`, and the serial debug (`enableImuDebug`). The upstream beeps are used when a beeper exists.

### Simulation results (tools/tilt_host_test, 2026-12-22)

Test setup:

- 2 m pole and 10 Hz RTK with 1 cm horizontal / 2 cm vertical noise.
- IMU with about 1 °/s gyro bias, 2 mrad/s gyro noise, 5 mg accelerometer bias and 0.02 m/s² noise.
- Sequence: 3 s still, 6 s rocking fore/aft, 6 s rocking left/right, then held at the test tilt.

Results:

- 54 of 54 cases pass, covering 6 headings × tilts of 5°, 15° and 25° × 3 tilt directions.
- Yaw converges within 1° within 1 s of rocking.
- The worst attitude-induced tip error is **17.3 mm**. The receiver's own position noise comes on top of that.

These are simulations. **Validate on hardware before survey use:** measure a known mark at 0°, 15° and 30° tilt and at eight azimuths, as recommended in hardware/TILT_EKF_NOTES.md §8.

### Which IMU

See hardware/IMU_COMPARISON.md. Short version:

- The Hipnuc HI12/CH040 (0.1° roll/pitch, 1.5-2 °/h) is the best under $75, but you need a quote.
- The ST ISM330DHCX (Adafruit 4502, $19.95) is the best budget pick. Run a 6-position accelerometer calibration: its ±10 mg offset is worth about 0.57° of tilt.
- The BNO085 is bubble-level grade: about 1.5° static error.

### Known limits

- No IMU-to-GNSS time synchronisation beyond arrival time. PPS-based sync like the IM19's is future work. Rock the pole slowly (about 1 Hz).
- No magnetometer heading (steel poles and vehicles disturb it).
- The 6-position accelerometer calibration is in the serial System menu → `w` → "Accelerometer 6-position calibration". Rest the IMU on each face in turn; the firmware stores a bias and scale per axis (`diyAccelBias*`, `diyAccelScale*`) and applies them before the filter. Worth doing for every MEMS IMU (the ISM330DHCX's ±10 mg offset alone is about 0.57° of tilt).
- The screen menu (or a button set to "Restart tilt alignment") restarts the hold-still / rock sequence.
- Dual-antenna heading assumes the baseline lies along the front mark (adjust with `diyImuMountYaw`).
