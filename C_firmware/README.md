# C_firmware – Totem-pole PFC, one phase (TIDA-01604, F280049C)

Deliverable C, Group 1. Average-current-mode control of fast leg A + slow leg,
230 V AC → 400 V DC, 2.2 kW, 100 kHz. Build levels 1, 2 (DC/AC) and 3 as in the assignment.

## Files

| File | Content |
|---|---|
| `src/config.h` | **All parameters**: build level, operating point, trip levels, scalings, controller gains, pins (with sources) |
| `src/main.c` | ADC interrupt (100 kHz) and state machine (idle → precharge → relay → run, latched fault) |
| `src/control.c/.h` | Control algorithm, no hardware access: polarity / zero crossing, current PI + feed-forward, V_rms, notch, voltage PI |
| `src/hw.c/.h` | Peripheral setup: ePWM, ADC, CMPSS trips, GPIO; functions that write the PWM |
| `test/test_control.c` | Runs `control.c` on a PC against a simple model of the power stage |
| `ti/` | Unchanged TI files from C2000Ware 26.01.00.00 (device init, driverlib, linker file) |
| `pfc.projectspec` | CCS project (import), `Makefile` = command-line build |

## How it works

**Every 10 µs** (ADC interrupt, started by ePWM2 at counter = 0, i.e. in the middle of the PWM period → average inductor current):

1. Read i_L, v_line, v_neutral, v_bus and convert to A / V.
2. `Ctrl_fast()`
   - Polarity from v_in = v_line − v_neutral. Inside |v_in| < 15 V all switches are off.
   - Build 1: fixed duty `ctrl.dutyOpenLoop`.
   - Build 2/3: current reference, eq. (10) with K·u_v = P: **i_ref = P · |v_in| / V_rms²**
     (P = power command in W, so i_ref is the sinusoidal current that draws P; with a DC input it is simply P / V_in).
     Duty = feed-forward d_ff = 1 − |v_in| / V_bus (eq. 9) + PI(i_ref − |i_L|).
   - Soft start after each zero crossing (TIDUE54B Sec. 2.3.4): the duty limit ramps from 0 to 0.95 in 0.5 ms,
     the synchronous switch stays off during the ramp, the slow leg turns on after 0.1 ms.
3. Every 10th call (10 kHz) `Ctrl_slow()`: V_rms² over one line period (20 ms); build 3: set-point ramp 50 V/s,
   100 Hz notch on v_bus, voltage PI → power command P.
4. Write the PWM. Positive half wave: low-side switch of leg A is the boost switch, slow leg low side on.
   Negative half wave: high-side switch is the boost switch, slow leg high side on.

**PWM (ePWM2, up-down count, period 500 counts = 100 kHz):** each switch has its own compare value,
A (high side) is on while counter < CMPA, B (low side) while counter > CMPB, with CMPB = CMPA + 10 counts → **100 ns dead time**
at both edges. This way the synchronous switch can be switched off on its own during soft start.
Slow leg (ePWM1) is set by software force (line frequency). ePWM3/4 (legs B/C) are synchronised with 120°/240° phase shift
(extension; `NUM_PHASES 3` only gives them the same duty for the open-loop scope test, no current balancing yet).

**Protection (hardware, independent of the CPU):** CMPSS1 compares the inductor current with ±20 A,
CMPSS4 the bus voltage with 450 V → X-BAR TRIP4 → trip zone of all ePWMs → all outputs low, latched.
Gate-driver faults (FLT) force the same trip in software. A fault is only cleared by `clearFault = 1`.

## Controller design (values in `config.h`)

| Loop | Plant | Crossover | Kp | Ki |
|---|---|---|---|---|
| Current, 100 kHz | i_L/d = V_bus/(sL) | 3 kHz | 2π·f_c·L/V_bus = 0.0059 1/A | Kp·2π·f_c/10 = 11.2 1/(A·s) |
| Voltage, 10 kHz | v_bus/P = 1/(s·C·V_bus) | 10 Hz | 2π·f_c·C·V_bus = 22.6 W/V | Kp·2π·f_c/5 = 284 W/(V·s) |

The current-loop crossover is kept at 3 kHz (not f_sw/10) because the 11 kHz RC filter of the current sensor
and the one-period delay cost phase. **After the inductor is built: enter the measured L in `L_BOOST`.**

## Pins and scaling (sources: TIDUE54B Tab. 5, schematic tidrvs8a J600, BOM tidrvs9a, controlCARD pinout in C2000Ware)

| Signal | HSEC pin | F280049C | Scaling |
|---|---|---|---|
| Slow leg high / low (PFCG_4H/L) | 49 / 51 | ePWM1A/B, GPIO0/1 | – |
| Leg A high / low (PFCG_1H/L) | 53 / 55 | ePWM2A/B, GPIO2/3 | – |
| Leg B / C (extension) | 50/52, 54/56 | ePWM3, ePWM4 | – |
| Inductor current IL1 | 15 | ADC-A2, CMPSS1 | ACS722-20AB: 66 mV/A, 1.65 V at 0 A, ±20 A |
| Neutral voltage | 17 | ADC-A3 | divider 3×361k + 5.23k = 208 V/V |
| Line voltage | 20 | ADC-B3 | divider 3×361k + 5.23k = 208 V/V |
| Bus voltage | 24 | ADC-B4, CMPSS4 | divider 3×361k + 5.49k = 198 V/V |
| Inrush relay | 57 | GPIO12 (high = closed, to verify) | – |
| Gate-driver reset | 69 | GPIO17 (high pulse, to verify) | – |
| Driver fault leg A / slow leg | 77 / 67 | GPIO25 / GPIO16 (high = fault) | – |
| ISR timing (scope) | 63 | GPIO15 | high while the ISR runs |
| LED D3 on controlCARD | – | GPIO34, low = on | blinks = running, on = fault |

Notes:
- The trip level of 20 A is at the end of the sensor range (±20 A). Chosen in Part A, kept on purpose.
- The schematic label says "400V/1.94V" for the bus divider (206 V/V), the resistors give 198 V/V → calibrate.
- The current offset is learned automatically while the converter is idle.
- LED D2 (GPIO31) is not used: GPIO31 also drives HSEC 74 = PRI_FAULT on the power board.
- TIDUE54B Tab. 5 lists pin 63 as "AC current sense gain change"; the schematic has G_AC_I on pin 59 and PWM_DEBUG on 63. We follow the schematic.

## Build and run

1. **controlCARD switches** (TIDUE54B Sec. 3.1.1, spruic4d Tab. 5-1): S1:A both up (JTAG), **S8 both left** (internal 3.3 V ADC reference),
   S5 switch 2 up (GPIO25 → pin 77).
2. **CCS:** File → Import → CCS project → select `C_firmware/pfc.projectspec`. The source files stay in this folder (linked).
   Build, then Debug (target config `TMS320F280049C.ccxml`, XDS100v2 on the controlCARD). The program runs from RAM.
3. **Command line:** `make` (output `build/pfc.out`), `make test` (control test on the PC).
4. Choose the build level in `config.h` (`BUILD_LEVEL`). `CHECK_DRIVER_FAULT` stays 1 on the power board; set it to 0 only for the controlCARD alone.
5. **Never halt the CPU (breakpoint, suspend) with power on**: the PWM outputs freeze in their state. The watch window works while running (real-time mode).
6. Watch window: `state`, `start`, `ctrl` (dutyOpenLoop, pCmd, vin, iL, vbus, iRef, duty), `tripSource`, `clearFault`, `calVac`, `calVbus`.

## Test without power (commissioning step 1)

| Check | How | Expected |
|---|---|---|
| Switching frequency | build 1, `ctrl.testPolarity = 1` (test mode without line voltage, also skips the precharge check), `ctrl.dutyOpenLoop = 0.3`, `start = 1`; scope GPIO2/3 (after 2.1 s precharge + relay) | 100 kHz |
| Duty | same | low side (GPIO3) 30 % = 3.0 µs, high side 68 % = 6.8 µs (70 % − 2 × 100 ns) |
| Negative half wave | `ctrl.testPolarity = -1` | now the high side (GPIO2) has 30 %; slow leg GPIO0/1 swap after 0.1 ms with both off (soft start restarts on every polarity change) |
| Dead time | both channels, zoom on an edge | ≈ 100 ns at both edges, never both high |
| Phase shift | `NUM_PHASES 3`, scope GPIO2, 4, 6 | 0° / 120° / 240° (3.33 µs / 6.67 µs) |
| Over-current trip | while running, with the power board on its 12 V auxiliary supply (sensor output 1.65 V): write CMPSS1 `DACHVALS` = 1000 (0.8 V) in the CCS register view. controlCARD alone: pull HSEC pin 15 to 3.3 V through 1 kΩ instead | all PWM outputs low within < 1 µs, `state` = FAULT, `tripSource` = 1, LED on |
| Over-voltage trip | pull HSEC pin 24 to 3.3 V through 1 kΩ (threshold 2.27 V) | `tripSource` = 4 |
| Clear fault | restore the DAC values, `clearFault = 1` | `state` = IDLE |
| ISR time | scope GPIO15 at the controlCARD / HSEC pin 63 (on the power board the net PWM_DEBUG has an RC filter) | pulse < 10 µs (estimated 4–6 µs) |
| Relay / driver reset | `start = 1`, listen / measure GPIO12, GPIO17 | relay clicks after 2 s (with voltage: only once the bus is charged); 1 ms pulse at power-up |

Without power the ADC voltage readings are meaningless in this test. **Set `ctrl.testPolarity` back to 0 before any test with voltage.**

controlCARD alone (docking station, `CHECK_DRIVER_FAULT 0`): the open pin 15 would trip the low over-current comparator at once.
Bias HSEC 15 to about 1.65 V (2 × 10 kΩ between 3.3 V and GND) and tie HSEC 24 to GND through 10 kΩ.
On the power board with its 12 V auxiliary supply the sensors give defined levels.

## First steps with power (commissioning steps 2 and 3)

- **Build 1, DC ≤ 50 V:** check the sign of `ctrl.iL` before closing the current loop: it must be positive with DC on the line
  terminal (+) → otherwise the current loop has positive feedback. Calibrate `calVac` / `calVbus` with a multimeter and then write
  the calibrated gain into `K_VBUS`, because the over-voltage trip level is computed from `K_VBUS`.
- **Build 2 has no voltage control:** the bus rises until P_cmd = load power. Start with a small P_cmd and a load that takes it;
  otherwise the 450 V trip stops the converter.
- With a low AC voltage from the variac the ±15 V zero-crossing band is wide (about ±12° at 50 V rms). That is expected.

## Test of the control algorithm on the PC (`make test`)

Averaged model (no switching ripple), current sensor RC filter and one-period delay included. Result:

| Case | Result |
|---|---|
| Notch | DC gain 1.00, 100 Hz attenuated by > 80 dB |
| Build 2, DC 50 V, P = 200 W | 4.00 A |
| Build 2, AC 230 V, P = 2.2 kW, bus fixed 400 V | 2201 W, 9.58 A rms, PF 0.999, peak 13.5 A (average, without ripple) |
| Build 3, AC 230 V, 2.2 kW load, start at 325 V | 399.5 V, max 410 V, ripple 21 V pk-pk, PF 0.999 |

The 21 V ripple agrees with ΔV = P/(2π·100 Hz·C·V_bus) ≈ 19.5 V.

## Deliberately left out (keep the code simple)

CLA, flash programming (runs from RAM via the debugger), SFRA, current balancing and phase shedding for three phases,
burst mode, software protections in addition to the CMPSS trips, watchdog.

## To verify in the lab

Polarity of relay, driver reset and FLT signals (derived from the schematics); dead time on the scope;
gains of the voltage dividers (calibrate with a multimeter in build 1, `calVac` / `calVbus`); measured L → `L_BOOST`;
ISR time; soft-start lengths around the zero crossing.
