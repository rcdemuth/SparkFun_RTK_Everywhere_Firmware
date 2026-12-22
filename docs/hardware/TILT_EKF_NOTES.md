# GNSS/IMU fusion for single-antenna pole tilt: design notes (ESP32)

Written 2026-12-22. Sources are in §9. Statements tagged **[derived]** are my own algebra or arithmetic (checked in Python), not quoted from a source.

## 1. How commercial tilt receivers get heading without a magnetometer

- **FMI IM19** (SparkFun Torch, Flex): needs RTK fix plus PPS time sync. Initialization, quoting [IM19-PIG §§3.1.5, 5]:
  1. "Shake the RTK pole back and forth for 1 to 2 times" with the tip on the ground.
  2. On first use, or if the install angle is not factory-calibrated: "shake the RTK pole forward and backward for 3-5 seconds, rotate the RTK pole by 90° and shake again".

  The status word flags each step: `Direction1` 0x2000, `Direction2` 0x4000, `FInitOk` 0x20000, `TiltReject` 0x8 ("Tilt angle over threshold"), `GnssReject` 0x10. Work modes: 152 (tip fixed, shake), 408 (shake or walk), 410 (hand-held, no pole) [IM19-PIG §3 item 9]. Spec: "Tilt survey accuracy 1cm with up to 30° tilt angle", initialization "1 second (95%)" [IM19-PIG §1].
- **Unicore UM981S:** `CONFIG INS SLANTMEAS` and `CONFIG ANTENNADELTAHEN <m>` on every power-up, then watch `SLANTSTATUSA`. The states are [UM981S §2.2]:
  - STATIC: "keep the survey pole static and as vertical to the ground as possible"
  - RTKNOFIX
  - MOVING: "move the survey pole left and right, back and forth, while keeping the pole tip on the ground"
  - INSBIGERR: "rock the survey pole"
  - CONVERGENCE

  The tip coordinates come out in `SLANTAPA`, which includes the slant angle and azimuth. Unicore's first-time note asks for "no magnetic interference", which suggests a magnetometer assists the first calibration.
- **Emlid Reach RS3:** after FIX, "move the receiver in a figure-eight pattern until you hear a notification sound". Compensation "may be temporarily lost ... if the receiver remains stationary for some time" [EMLID]. This is the observability problem in §2: heading is unobservable when nothing moves.
- **Leica GS18 T:** "an inertial navigation system (INS) utilizes precise IMU measurements, along with GNSS position and velocity estimates, to provide ... pole tilt, direction of tilt and sensor heading". Leica claims it is "immune to magnetic disturbances" and "applicable at large tilt angles of more than 30 degrees" [LEICA].
- **Wuhan University i2Nav** (the only open description I found with equations) [I2NAV]:
  - Heading alignment: "the initial heading from the angle between INS-indicated and RTK-indicated trajectories". The INS-indicated trajectory is computed "by treating the pole movement as rigid body motion and discarding accelerometer measurement".
  - Motion: "tilt the pole at an arbitrary position A and remain still for 2 seconds; and then wiggle the pole to the position B within 2∼3 seconds".
  - Results: heading 1.15° at 98.2 % confidence within 2 to 3 s, and horizontal error within 2 cm at 96.97 % "at a normal tilt angle".
- **CHCNAV:** not checked in this session.

## 2. Why rocking the pole makes heading observable [derived]

The tip is fixed at r_T. The antenna (ARP/APC) is at:

r_A = r_T + C_b^n · l^b

Here l^b is the tip-to-antenna vector in the body frame, and for a straight pole l^b = [0, 0, −L] (body z points down the pole toward the tip). The horizontal part of C_b^n·l^b has length L·sinθ and points in the tilt azimuth.

- Roll and pitch come from gravity. Gyro integration gives the *change* in attitude.
- Yaw is the only unknown. It rotates the gyro-predicted antenna track about the vertical through the tip, and RTK measures the true track.
- When the pole rocks, the predicted and measured tracks differ only by that yaw rotation. That is the i2Nav "angle between INS-indicated and RTK-indicated trajectories" [I2NAV].

**Closed-form coarse alignment** over a window [t0, tk] with the tip planted [derived]:
1. Propagate the attitude from gyros only, with roll and pitch from the accelerometer at t0 and a provisional yaw of 0. Call the result C'(t).
2. Predicted horizontal antenna displacement: d'_i = H·(C'(t_i) − C'(t0))·l^b, where H takes the N and E rows.
3. Measured displacement: d_i = H·(r_A,GNSS(t_i) − r_A,GNSS(t0)).
4. Yaw: ψ0 = atan2( Σ (d'_i × d_i)_z , Σ d'_i·d_i ). This is the least-squares 2D rotation between the two tracks. Then set C(t) = R_z(ψ0)·C'(t).
5. Require Σ|d'_i|² above a threshold (for example 0.05 m² over the window) and ψ0 consistent across two rocking directions. The second direction is why the IM19 asks for a 90° turn.

**Heading information scales with the horizontal lever L·sinθ** [derived]:

| Tilt | Horizontal lever (2 m pole) | Single-epoch heading noise (10 mm RTK noise) | Averaged over 20 epochs |
|---|---|---|---|
| 5° | 0.17 m | about 3.3° | about 0.7° |
| 15° | 0.52 m | about 1.1° | about 0.25° |
| 30° | 1.0 m | about 0.6° | about 0.13° |

The tip error caused by heading, L·sinθ·δψ, scales the same way. So near-vertical poles need little heading accuracy, and steep poles provide more heading information.

## 3. Error-state EKF sized for an ESP32

Conventions: NED navigation frame; Hamilton quaternion q = q_b^n; local (body-frame) attitude error δθ, so q_true = q ⊗ Exp(δθ). This follows Solà's ESKF formulation [SOLA §5, §7].

### Option A: "pivot" filter (recommended first; 12 states) [derived, design choice]
- **Nominal state:** q (4), tip position r_T in local NED (3), gyro bias b_g (3), accel bias b_a (3, or 2 horizontal).
- **Error state:** δx = [δθ(3), δr_T(3), δb_g(3), δb_a(3)].
- **Propagation:**
  - q ← q ⊗ Exp((ω_m − b_g)Δt).
  - r_T is a random walk: small σ while the tip is planted, large σ (or reset to r_A − C·l) while walking.
  - b_g and b_a are random walks sized from the datasheet bias instability. Examples: ISM330DHCX 3 °/h, CH040 1.6 °/h, SCH16T 0.5 °/h [IMU_COMPARISON.md].
  - No velocity state, and no double integration of accelerometer data. This matches i2Nav's "discarding accelerometer measurement" for the alignment phase [I2NAV].
- **Updates:**
  1. **GNSS antenna position** (5 to 20 Hz): z = r_A,GNSS − (r_T + C·l^b). Jacobian: H_δr_T = I3, H_δθ = −C·[l^b]× (body-frame error). R comes from the GNSS position std (GST or receiver covariance). Gate on RTK FIX.
  2. **Gravity (accelerometer)**, only when ‖f_m‖ ≈ g and ‖ω‖ is small: z = f_m − b_a − C^T·[0, 0, −g]. Jacobian: H_δθ = −[C^T·g^n]×, H_δb_a = I3. This fixes roll and pitch.
  3. **Optional pivot velocity** (if the receiver gives Doppler velocity at ≥5 Hz): with the tip planted, v_A = C·(ω^b × l^b), so z = v_GNSS − C·((ω_m − b_g) × l^b).
- **Size:** 12×12 covariance. Propagation at 100 to 200 Hz plus updates at ≤20 Hz is a small load for single-precision float. Keep geodetic lat/lon in double and the filter in a local NED tangent frame. Cost is an engineering estimate; not benchmarked.

### Option B: full loosely-coupled INS (15 to 21 states)
- **Error state:** δx = [δr, δv, δθ, δb_g, δb_a] (15). i2Nav adds gyro and accel scale factors s_g, s_a for 21: "x = [(δr^n)^T (δv^n)^T φ^T b_g^T b_a^T s_g^T s_a^T]^T" [I2NAV eq. 10].
- **Updates:** RTK position with lever arm, plus "ZUPT with lever arm compensation" at the tip: v_T^n = v_I^n − [(ω_ie^n×) + (ω_en^n×)]·C_b^n·l^b − C_b^n·(l^b×)·ω_ib^b, observed as 0 whenever the tip is on the ground [I2NAV eq. 14].
- **Use this if** you want walking-mode initialization (IM19 mode 408 behaviour) or dead reckoning through short GNSS gaps. On a MEMS-grade IMU, ignoring Earth rate and transport rate is reasonable for pole tilt (Earth rate is 15 °/h, comparable to cheap gyro bias) **[derived; check in simulation]**.

### Practical gating (both options)
- **Start** only after RTK FIX and time sync.
- **Measure** the GNSS latency and the IMU-to-GNSS time offset. The IM19 insists on PPS for exactly this reason [IM19-PIG §3.1.5 bits 16-18].
- **Heading readiness:** declare heading valid only when P_ψψ < (target)². Keep propagating while static, but grow P_ψψ with gyro-bias uncertainty. Ask the user to "rock" again when it exceeds the threshold, which mirrors Emlid's "Move the receiver" [EMLID].
- **Gyro bias:** estimate it during the static vertical phase. UM981S also starts in STATIC [UM981S]. A 1 °/s uncorrected ZRO (ISM330DHCX typ) drifts yaw by 10° in 10 s [derived], so the static bias capture is not optional on raw chips.

## 4. Pole-tip lever arm and conversion to lat/lon/height [derived; standard geodesy]

**Lever arm.** Body frame: x forward (receiver reference mark), y right, z down along the pole. The ARP-to-tip vector is l_AT^b = [0, 0, L], where L = pole length + ARP-to-APC offset as your antenna height convention requires. With RTK Everywhere's IM19 `CLUB_VECTOR`, L = (antennaHeight_mm + antennaPhaseCenter_mm)/1000 [TILT].

Δ^n = C_b^n·l_AT^b = [ΔN, ΔE, ΔD]

With Euler angles (yaw ψ, pitch θ, roll φ, ZYX), the third column of C_b^n times L is:
- ΔN = L·(cosφ·sinθ·cosψ + sinφ·sinψ)
- ΔE = L·(cosφ·sinθ·sinψ − sinφ·cosψ)
- ΔD = L·cosφ·cosθ

The vertical part ΔD = L·cos(tilt) does **not** depend on heading, so "electronic bubble" height reduction is exact without heading. This is what `TiltMath.h` already does.

**Convert to geodetic (WGS84)**, with a = 6378137 m, f = 1/298.257223563, e² = f(2 − f) = 0.00669437999 (computed):
- N(φ) = a / √(1 − e²sin²φ) (prime vertical)
- M(φ) = a(1 − e²) / (1 − e²sin²φ)^{3/2} (meridian)
- φ_T = φ_A + ΔN / (M + h)
- λ_T = λ_A + ΔE / ((N + h)·cosφ_A)
- h_T = h_A − ΔD

For L ≤ 2 m the small-offset form is far below a millimetre in error **[derived]**. At 38.35° N (WV), 1 m north ≈ 9.009e-6° and 1 m east ≈ 1.144e-5° (computed).

**NMEA output.** GGA altitude is orthometric. Subtracting ΔD from it is valid because it is a height difference; the geoid separation field stays the same. Alternatively, follow RTK Everywhere, which converts IM19 ellipsoidal height using the GGA undulation [TILT].

**Misalignment.** Calibrate the IMU-to-pole rotation once: the IMU z axis is not exactly the pole axis. One way is to spin the pole about a planted tip and fit the cone axis. The IM19 has `INSTALL_ANGLE` and a multi-stage installation-angle estimate (status bits 0x40 to 0x400) [IM19-PIG §3.1.5]. UM981S uses `CONFIG INS ANGLE` [UM981S].

## 5. Tilt limits

| Source | What it says |
|---|---|
| IM19 | 1 cm up to 30° [IM19-PIG]; flags `TiltReject` above a threshold |
| UM981S | Unicore rates better than 2.5 cm within 30° and 10 mm + 0.7 mm/° (per the 2026-12-21 report, citing Unicore's product brief; not re-read today) |
| i2Nav | Tested at 15°, 30°, 45° and 60°. Advises "slight tilt on normal points, because a large tilt …" degrades accuracy [I2NAV] |
| Leica | Claims usable above 30° [LEICA] |

Recommendation [derived]: compensate up to 30° by default, warn between 30° and 60°, and refuse above 60°. The error terms grow with sinθ: horizontal tip error = L·sinθ·δψ plus L·cosθ·δtilt.

## 6. Dual-antenna heading as an observation

If you add a dual-antenna receiver (UM982, LG580P; WitMotion lists the WTRTK-982 heading at 0.1° [WIT-RTK]), use the **baseline vector**, not just the reported heading:

z = b^n_GNSS − C·b^b, with Jacobian H_δθ = −C·[b^b]×

At large pole tilt, the reported "heading" is the azimuth of a tilted baseline, not body yaw. The vector form handles that automatically [derived]. Use the receiver's heading std as R (rotated into the vector). Dual-antenna heading needs a crossbar on the pole, so it is more suited to boom or vehicle mounts than to a hand pole.

## 7. Minimum data each IMU option gives the filter

| IMU | Rate | Gyro | Accel | Timestamp |
|---|---|---|---|---|
| Hipnuc HI91 | 100 Hz default, up to 1 kHz | f32 °/s | f32 g | u32 ms system_time |
| ST raw | you choose (104 / 120 Hz) | int16 at 8.75 mdps/LSB (±250) | 0.122 mg/LSB (±4 g) | your ESP32 sample time (or the chip's timestamp registers, not covered here) |
| WitMotion | ≤200 Hz | 0.061 °/s/LSB | 0.49 mg/LSB | none in 0x51/0x52/0x53; timestamp on UART receipt |

IMU_DRIVER_FACTS.md has the field layouts.

## 8. Implementation checklist
1. Static vertical: capture gyro bias and roll/pitch.
2. Rock about two axes: run the coarse yaw (§2) and seed the ESKF with P_ψψ from the residuals.
3. Run the ESKF (§3) with GNSS position (+ velocity) and gravity updates.
4. Gate on FIX, P_ψψ, tilt ≤ limit and tip-planted detection. Then rewrite NMEA (the existing `NmeaTilt.h`).
5. Validate the tip on a known mark at 0°, 15° and 30° tilt and 8 azimuths before trusting it.

## 9. Sources
- [EMLID] Emlid, "How to enable tilt compensation on rover", Reach RS3 docs, https://docs.emlid.com/reachrs3/rtk-quickstart/reachrs3-as-rover/tilt-compensation/ (accessed 2026-12-22)
- [I2NAV] H. Lin (GNSS Research Center, Wuhan University), "High-precision RTK Positioning with Tilt Compensation: Data Fusion Algorithm", PDF hosted by i2Nav, http://i2nav.net/ueditor/jsp/upload/file/20211014/1634213540499006299.pdf (accessed 2026-12-22; publication venue not confirmed)
- [IM19-PIG] FMI, IM19 Product Integration Guide v1.4.1 (12-2023), §§1, 3.1.5, 3 item 9, 4, 5, https://cdn.sparkfun.com/assets/6/c/c/a/0/IM19_Product_Integration_Guide_v1.4.1.pdf
- [LEICA] "High-Precision RTK Positioning with Calibration-Free Tilt Compensation" (Leica Geosystems), FIG Congress 2018, http://leica-geosystems.com/-/media/files/leicageosystems/products/other/lgs-ts04e_proceedings-fig-congress-2018.pdf (also https://www.researchgate.net/publication/325022922). Quotes are from the search excerpt; the PDF was not opened; authors not recorded
- [SOLA] J. Solà, "Quaternion kinematics for the error-state Kalman filter", arXiv:1711.02508 (2017), https://arxiv.org/abs/1711.02508
- [TILT] SparkFun RTK Everywhere `Firmware/RTK_Everywhere/Tilt.ino` (local fork, read 2026-12-22)
- [UM981S] Unicore, "UM981S Tilt Compensation" instructions R1.1 (Sept 2024), §§2.1-2.3, https://cdn.shopify.com/s/files/1/0991/6262/0236/files/UM981S_Instructions_for_Tilt_Compensation_EN_R1.1.pdf?v=1773302181
- [WIT-RTK] WitMotion WTRTK-982 page, per the 2026-12-21 WITMOTION.md: https://witmotion-sensor.com/products/rtk-gps-gnss-modules-centimeter-level-um982-um980-um960
