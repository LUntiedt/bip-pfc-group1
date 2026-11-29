# C_firmware - totem-pole PFC, one phase (TIDA-01604, F280049C)

Deliverable C, group 1. Average current mode control of fast leg A and the slow leg,
230 V AC to 400 V DC, 2.2 kW, 100 kHz. Build levels 1, 2 (DC/AC) and 3 like in the assignment.

## Files

- `src/config.h`: all parameters (build level, operating point, trip levels, scaling, controller gains, pins)
- `src/main.c`: ADC interrupt (100 kHz) and state machine (idle, precharge, relay, run, fault)
- `src/control.c/.h`: control algorithm without hardware access (polarity, current PI with feed-forward, V_rms, notch, voltage PI)
- `src/hw.c/.h`: setup of ePWM, ADC, CMPSS trips and GPIO, functions that write the PWM
- `test/test_control.c`: runs control.c on a PC against a simple model of the power stage
- `ti/`: unchanged TI files from C2000Ware 26.01.00.00 (device init, driverlib, linker file)
- `pfc.projectspec`: CCS project for import, `Makefile`: build from the command line

## How it works

The ADC interrupt runs every 10 us. ePWM2 starts the conversions at counter = 0, which is the middle of the
PWM period, so we get the average inductor current.

1. Read i_L, v_line, v_neutral, v_bus and convert them to A and V.
2. `Ctrl_fast()`:
   - Polarity from v_in = v_line - v_neutral. For |v_in| < 15 V all switches are off.
   - Build 1: fixed duty `ctrl.dutyOpenLoop`.
   - Build 2/3: current reference from eq. (10) with K*u_v = P, i.e. i_ref = P*|v_in|/V_rms^2.
     P is a power command in W. With a DC input this is simply P/V_in.
     Duty = d_ff + PI(i_ref - |i_L|) with d_ff = 1 - |v_in|/V_bus (eq. 9).
   - Soft start after every zero crossing (TIDUE54B 2.3.4): the duty limit ramps from 0 to 0.95 in 0.5 ms,
     the synchronous switch stays off during the ramp and the slow leg turns on after 0.1 ms.
3. Every 10th call (10 kHz) `Ctrl_slow()`: V_rms^2 over one line period (20 ms). In build 3 also the
   set point ramp (50 V/s), the 100 Hz notch on v_bus and the voltage PI, which gives the power command P.
4. Write the PWM. Positive half wave: the low side switch of leg A is the boost switch and the slow leg low side is on.
   Negative half wave: the other way round.

PWM: ePWM2 counts up-down with a period of 500 counts (100 kHz). Each switch has its own compare value.
The high side (A) is on while counter < CMPA, the low side (B) while counter > CMPB, and CMPB = CMPA + 10 counts.
This gives 100 ns dead time at both edges and lets us turn off the synchronous switch alone during soft start.
The slow leg (ePWM1) is set by software force. ePWM3/4 (legs B and C) are synchronised with 120 and 240 deg phase shift.
With `NUM_PHASES 3` they only get the same duty for an open loop scope test, there is no current balancing yet.

Protection in hardware: CMPSS1 compares the inductor current with +-20 A, CMPSS4 the bus voltage with 450 V.
Both go through X-BAR TRIP4 to the trip zone of all ePWMs, which switches all outputs off until the fault is cleared.
A gate driver fault (FLT) triggers the same trip from software. Faults are cleared with `clearFault = 1`.

## Controller design (values in config.h)

Current loop (100 kHz): plant i_L/d = V_bus/(sL), crossover 3 kHz,
Kp = 2*pi*f_c*L/V_bus = 0.0059 1/A, Ki = Kp*2*pi*f_c/10 = 11.2 1/(A s).

Voltage loop (10 kHz): plant v_bus/P = 1/(s C V_bus), crossover 10 Hz,
Kp = 2*pi*f_c*C*V_bus = 22.6 W/V, Ki = Kp*2*pi*f_c/5 = 284 W/(V s).

The current loop crossover is only 3 kHz because the 11 kHz RC filter of the current sensor and the delay of
one period cost phase. After building the inductor, the measured L has to go into `L_BOOST`.

## Pins and scaling

Sources: TIDUE54B Tab. 5, schematic tidrvs8a (J600), BOM tidrvs9a, controlCARD pinout from C2000Ware.

| Signal | HSEC pin | F280049C | Scaling |
|---|---|---|---|
| Slow leg high/low (PFCG_4H/L) | 49/51 | ePWM1A/B, GPIO0/1 | |
| Leg A high/low (PFCG_1H/L) | 53/55 | ePWM2A/B, GPIO2/3 | |
| Leg B/C (extension) | 50/52, 54/56 | ePWM3, ePWM4 | |
| Inductor current IL1 | 15 | ADC-A2, CMPSS1 | ACS722-20AB, 66 mV/A, 1.65 V at 0 A, +-20 A |
| Neutral voltage | 17 | ADC-A3 | 3 x 361k + 5.23k = 208 V/V |
| Line voltage | 20 | ADC-B3 | 3 x 361k + 5.23k = 208 V/V |
| Bus voltage | 24 | ADC-B4, CMPSS4 | 3 x 361k + 5.49k = 198 V/V |
| Inrush relay | 57 | GPIO12, high = closed (to check) | |
| Gate driver reset | 69 | GPIO17, high pulse (to check) | |
| Driver fault leg A / slow leg | 77 / 67 | GPIO25 / GPIO16, high = fault | |
| ISR timing | 63 | GPIO15, high while the ISR runs | |
| LED D3 on controlCARD | | GPIO34, low = on | blinks when running, on at fault |

Notes:
- The 20 A trip level is at the end of the sensor range. We chose it in Part A and kept it.
- The schematic says "400V/1.94V" for the bus divider (206 V/V), the resistors give 198 V/V. Needs calibration.
- The current offset is measured automatically while the converter is idle.
- LED D2 (GPIO31) is not used because GPIO31 also goes to HSEC 74 (PRI_FAULT) on the power board.
- TIDUE54B Tab. 5 has pin 63 as "AC current sense gain change", the schematic has G_AC_I on pin 59 and PWM_DEBUG on 63.
  We went with the schematic.

## Build and run

1. controlCARD switches (TIDUE54B 3.1.1, spruic4d Tab. 5-1): S1:A both up (JTAG), S8 both left (internal 3.3 V ADC reference),
   S5 switch 2 up (GPIO25 to pin 77).
2. CCS: File > Import > CCS project, select `C_firmware/pfc.projectspec`. The source files stay in this folder.
   Build and debug with `TMS320F280049C.ccxml` (XDS100v2 on the controlCARD). The program runs from RAM.
3. Command line: `make` (gives `build/pfc.out`) and `make test` (control test on the PC).
4. Build level in `config.h`. `CHECK_DRIVER_FAULT` stays 1 on the power board, 0 only for the controlCARD alone.
5. Do not halt the CPU (breakpoint, suspend) with power on, the PWM outputs keep their state.
   The watch window also works while the program is running.
6. Watch window: `state`, `start`, `ctrl` (dutyOpenLoop, pCmd, vin, iL, vbus, iRef, duty), `tripSource`, `clearFault`, `calVac`, `calVbus`.

## Test without power (commissioning step 1)

| Check | How | Expected |
|---|---|---|
| Frequency | build 1, `ctrl.testPolarity = 1` (test mode without line voltage, also skips the precharge check), `ctrl.dutyOpenLoop = 0.3`, `start = 1`, scope on GPIO2/3 after about 2 s | 100 kHz |
| Duty | same | low side (GPIO3) 3.0 us, high side 6.8 us (70 % minus 2 x 100 ns) |
| Negative half wave | `ctrl.testPolarity = -1` | high side (GPIO2) has 30 %, slow leg GPIO0/1 swap after 0.1 ms with both off |
| Dead time | zoom on an edge | about 100 ns at both edges, never both high |
| Phase shift | `NUM_PHASES 3`, scope on GPIO2, 4, 6 | 0 / 120 / 240 deg (3.33 us / 6.67 us) |
| Over-current trip | board on 12 V aux supply: set CMPSS1 DACHVALS = 1000 in the register view. controlCARD alone: pull HSEC 15 to 3.3 V via 1k | all PWM outputs low, `state` = FAULT, `tripSource` = 1, LED on |
| Over-voltage trip | pull HSEC 24 to 3.3 V via 1k | `tripSource` = 4 |
| Clear fault | DAC value back, `clearFault = 1` | `state` = IDLE |
| ISR time | GPIO15 at the controlCARD / HSEC 63 (PWM_DEBUG on the board has an RC filter) | pulse < 10 us, expected 4-6 us |
| Relay / driver reset | `start = 1`, GPIO12 and GPIO17 | relay clicks after 2 s (with voltage only when the bus is charged), 1 ms reset pulse at power-up |

Without power the voltage readings mean nothing. Set `ctrl.testPolarity` back to 0 before testing with voltage.

On the controlCARD alone (docking station, `CHECK_DRIVER_FAULT 0`) the open pin 15 trips the low comparator right away.
Put HSEC 15 at about 1.65 V (two 10k resistors between 3.3 V and GND) and HSEC 24 to GND via 10k.
On the power board with the 12 V aux supply the sensors give defined levels.

## First tests with power (steps 2 and 3)

- Build 1 with DC <= 50 V: check the sign of `ctrl.iL` first. It has to be positive with DC+ on the line terminal,
  otherwise the current loop would have positive feedback. Calibrate `calVac` and `calVbus` with a multimeter and
  then put the corrected gain into `K_VBUS`, because the over-voltage trip level is calculated from it.
- Build 2 has no voltage loop, so the bus rises until P_cmd equals the load power. Start with a small P_cmd and a matching load,
  otherwise the 450 V trip stops the converter.
- With low AC voltage from the variac the 15 V zero crossing band is wide (about +-12 deg at 50 V rms).

## Control test on the PC (make test)

Averaged model without switching ripple, including the RC filter of the current sensor and one period delay.

- Notch: DC gain 1.00, 100 Hz attenuated by more than 80 dB
- Build 2, DC 50 V, P = 200 W: 4.00 A
- Build 2, AC 230 V, P = 2.2 kW, bus fixed at 400 V: 2201 W, 9.58 A rms, PF 0.999, peak 13.5 A (without ripple)
- Build 3, AC 230 V, 2.2 kW load, start at 325 V: 399.5 V, max 410 V, ripple 21 V pk-pk, PF 0.999

The ripple fits the estimate dV = P/(2*pi*100 Hz*C*V_bus) = 9.7 V amplitude, i.e. 19.5 V peak-to-peak.

## Not included

CLA, flash (the program runs from RAM via the debugger), SFRA, current balancing and phase shedding for three phases,
burst mode, extra software protections besides the CMPSS trips, watchdog.

## Still to check in the lab

Polarity of relay, driver reset and FLT (taken from the schematics), dead time on the scope, divider gains
(calibrate in build 1), measured L into `L_BOOST`, ISR time, soft start timing around the zero crossing.
