BIP Design and Development of Power Electronic Converters · Student Assignment

SiC Totem-Pole PFC: Boost Inductor Design and Digital Control

Design the boost inductor, check whether your core saturates, solder the board, program the DSP, and run one phase (three phases if time allows).

Based on the TI TIDA-01604 reference design: 6.6 kW, three-phase interleaved CCM totem-pole PFC with SiC MOSFETs and a C2000 F280049C (design guide TIDUE54B).

| **Item**        | **Detail**                                                                                                                                                                                         |
|-----------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Course**      | BIP “Design and Development of Power Electronic Converters” 2026–2027                                                                                                                              |
| **Group size**  | 3 to 4 students                                                                                                                                                                                    |
| **Schedule**    | Online preparation 9 to 27 Nov 2026; physical week at EnergyVille 30 Nov to 4 Dec 2026; final presentation Fri 4 Dec 2026                                                                          |
| **Scope**       | **Main goal:** one interleaved phase (fast leg A plus the slow leg) at up to 2.2 kW. **Extension if time allows:** all three phases.                                                               |
| **Provided**    | TIDA-01604 PCBs and components; gate-driver cards; ferrite cores in 3F3 and 3F36 (PQ and E shapes, two sizes each); bobbins, wire and gap spacers; F280049C controller and debugger; lab equipment |
| **Students do** | 1\) Design the boost inductor and select the core; 2) program the DSP; 3) solder the power stage; 4) build and measure the inductor; 5) commission and test                                        |

# 1. Context and learning goals

Every on-board charger starts with a PFC stage that draws a sinusoidal current from the grid and builds a stable DC link. The totem-pole PFC removes the diode bridge: one leg switches at high frequency, the other at line frequency. With SiC MOSFETs and three interleaved legs, the TIDA-01604 design reaches 98.6 % efficiency at 6.6 kW and THD below 2 % at full load.

In this assignment the boost inductor is yours. You will choose between two ferrite materials, two core shapes and two sizes, and find out which combinations saturate. You then build the inductor, solder the power stage, program the controller, and bring one phase to life at line voltage. If time allows, you add the other two phases.

**By the end you should be able to:**

- Explain the operation of a CCM totem-pole PFC, including zero-crossing behaviour and interleaving.

- Design a gapped ferrite inductor: turns, air gap, peak flux density, saturation margin, core and winding loss, and fit.

- Compare ferrite materials (3F3 and 3F36) and core shapes (PQ and E) on saturation, loss and size.

- Implement average-current-mode PFC control on a C2000 DSP and commission it in build levels.

- Assemble and test a high-voltage SiC converter safely and compare measurements with your design.

# 2. System description

The board is a three-phase interleaved totem-pole PFC. Each fast leg (A, B, C) has two SiC MOSFETs (C3M0065100K, 1 kV, 65 mΩ) switching at 100 kHz with its own boost inductor; the legs are shifted by 120°. The slow leg switches at line frequency and connects the neutral to the positive or negative rail. Isolated gate drivers (UCC21520 on TIDA-01605 cards), Hall-effect current sensors per phase and resistor dividers for line, neutral and bus voltage connect the power stage to the F280049C controller.

![Figure 1: Simplified power stage](media/fig1_power_stage.png)

**Figure 1.** Simplified power stage (redrawn from TI TIDUE54B). You build fast leg A with inductor *L*<sub>A</sub> and the slow leg first. Legs B and C are the extension.

## 2.1 Specifications

| **Parameter**           | **Reference design (TIDA-01604)**                         | **This assignment**                                                               |
|-------------------------|-----------------------------------------------------------|-----------------------------------------------------------------------------------|
| **Input voltage**       | 85 to 265 V AC, 47 to 63 Hz                               | 230 V AC (lab supply)                                                             |
| **Output voltage**      | 400 to 600 V DC (adjustable)                              | 400 V DC                                                                          |
| **Output power**        | 6.6 kW (three phases)                                     | 2.2 kW with one phase; higher power with three phases (limited by the lab supply) |
| **Input current**       | 32 A rms max                                              | ≤ 10 A rms with one phase                                                         |
| **Switching frequency** | 100 kHz (fast legs), 120° interleaved                     | 100 kHz                                                                           |
| **Boost inductor**      | 126 µH per phase, about 12 A rms                          | Your design (Part B)                                                              |
| **DC-link capacitance** | 900 µF                                                    | As on the board                                                                   |
| **Efficiency**          | 98.6 % (TI also reports 98.86 % peak)                     | Measure and report                                                                |
| **PF / THD**            | ≥ 0.99 / \< 2 % at 240 V, full load                       | PF ≥ 0.99; THD ≤ 5 % above 50 % of your power                                     |
| **Controller**          | TMS320F280049C, current loop 100 kHz, voltage loop 10 kHz | Same                                                                              |

# 3. Schedule

| **When**                     | **Phase**                                                                          | **Output**                                                               |
|------------------------------|------------------------------------------------------------------------------------|--------------------------------------------------------------------------|
| **Week of 9 Nov (online)**   | **Part A:** analysis and simulation                                                | Operating envelope, L value                                              |
| **Week of 16 Nov (online)**  | **Part B:** inductor design and core selection                                     | Design report; final core choice by Fri 20 Nov (so kits can be prepared) |
| **Week of 23 Nov (online)**  | **Part C:** firmware preparation                                                   | Code compiling and tested on the controller without power                |
| **Mon 30 Nov (EnergyVille)** | Wind the inductor; solder the leg-A power stage and slow leg                       | Inductor measured; board inspected and signed off                        |
| **Tue 1 Dec**                | Low-voltage bring-up; builds 1 and 2 at low voltage                                | Open loop and current loop working                                       |
| **Wed 2 Dec**                | Builds 2 and 3 at line voltage, single phase                                       | Regulated 400 V, PF and THD at 1 kW                                      |
| **Thu 3 Dec**                | Full single-phase power (2.2 kW); extension to three phases if leg A is signed off | Efficiency, PF, THD, inductor temperature                                |
| **Fri 4 Dec**                | Final measurements (morning); presentation (afternoon)                             | Presentation and short report                                            |

The physical week is fixed.

# 4. Part A: Analysis and simulation (online, week of 9 Nov)

For one phase operating alone, with output voltage *V*<sub>o</sub> and input voltage

$v_{in}(t) = \sqrt{2}V_{in}\left| \sin(\omega t) \right|$ (1)

the duty cycle, peak input current and inductor current ripple are:

$d(t) = 1 - \frac{\left| v_{in}(t) \right|}{V_{o}}$ (2)

$I_{pk} = \frac{\sqrt{2}P}{\eta V_{in}}$ (3)

${\Delta I}_{L} = \frac{\left| v_{in} \right|\left( 1 - \frac{\left| v_{in} \right|}{V_{o}} \right)}{Lf_{sw}}$ (4)

The ripple is largest where *\|v*<sub>in</sub>*\| = V*<sub>o</sub>*/2*:

${\Delta I}_{L,max} = \frac{V_{o}}{4Lf_{sw}}$ (5)

**Tasks:**

- Compute the peak and rms inductor current for one phase at 2.2 kW, 230 V AC, 400 V DC. As a check: about 9.8 A rms and 13.8 A peak before ripple.

- Choose *L* for a ripple target at the line peak and justify it. Compare with the 126 µH of the reference design (about 4.8 A peak-to-peak at the line peak).

- Compute the worst-case peak current *I*<sub>L,max</sub> = *I*<sub>pk</sub> + *ΔI*/2 and the hardware over-current trip level you will set. The inductor must not saturate at the trip level.

- Simulate one phase in PLECS or MATLAB/Simulink, then three interleaved phases, and show the input-ripple cancellation.

**Deliverable A (Fri 13 Nov):** one-page summary of the operating point and the chosen *L*, *I*<sub>L,max</sub> and trip level.

# 5. Part B: Boost inductor design (online, week of 16 Nov)

## 5.1 Cores available

You may only use the cores below. Two materials, two shapes, two sizes: eight options. Your job is to find which ones work.

| **Material** | **Shape** | **Small size** | **Large size** |
|--------------|-----------|----------------|----------------|
| **3F3**      | PQ        | PQ40/40        | PQ50/50        |
| **3F3**      | E         | E55/28/21      | E65/32/27      |
| **3F36**     | PQ        | PQ40/40        | PQ50/50        |
| **3F36**     | E         | E55/28/21      | E65/32/27      |

Take *A*<sub>e</sub>, *l*<sub>e</sub>, *V*<sub>e</sub>, window area and *A*<sub>L</sub> from the Ferroxcube datasheets.

| **Core (indicative)** | ***A*<sub>e</sub> (mm²)** | ***l*<sub>e</sub> (mm)** | ***V*<sub>e</sub> (mm³)** |
|-----------------------|---------------------------|--------------------------|---------------------------|
| **PQ40/40**           | ≈ 201                     | ≈ 102                    | ≈ 20 500                  |
| **PQ50/50**           | ≈ 328                     | ≈ 113                    | ≈ 37 100                  |
| **E55/28/21**         | ≈ 353                     | ≈ 124                    | ≈ 43 700                  |
| **E65/32/27**         | ≈ 540                     | ≈ 147                    | ≈ 79 000                  |

**Material notes (verify in the Ferroxcube data):**

- **3F3:** general-purpose power ferrite for up to about 500 kHz; saturation flux density about 440 mT at 25 °C, dropping to about 370 mT at 100 °C.

- **3F36:** newer power ferrite optimised for low loss at higher temperature and frequency; higher saturation flux density at 100 °C than 3F3 (about 420 mT).

The saturation flux density falls with temperature. **Always check saturation at the expected hot-spot temperature, not at 25 °C.**

## 5.2 Design procedure (repeat for each candidate)

1.  **Turns for saturation.** Choose *N* such that the peak flux density at the trip current stays below 80 % of the hot saturation flux density:

$N \geq \frac{LI_{L,max}}{B_{\max}A_{e}},\ \ B_{\max} \leq 0.8B_{sat}(100\ {^\circ}C)$ (6)

> For a 126 µH inductor at 20 A and 0.3 T this already needs about 42 turns on a PQ40/40 but only about 16 on an E65/32/27.

2.  **Air gap.** Estimate the gap (then correct for fringing). Check that the gap is practical with the spacers in the kit, and whether it sits in the centre leg or is split:

$l_{g} \approx \frac{\mu_{0}N^{2}A_{e}}{L}$ (7)

3.  **Window fit.** Copper area for *N* turns at about 5 A/mm², litz or multi-strand wire, fill factor about 0.3 to 0.4. Many candidates fail here before they fail on saturation.

4.  **Core loss.** Use the Ferroxcube loss curves or the Steinmetz parameters with the flux ripple below; integrate over the line cycle. Compare 3F3 and 3F36 at 100 kHz and 100 °C.

$\Delta B = \frac{L\ \Delta I}{NA_{e}}$ (8)

5.  **Winding loss.** DC plus high-frequency loss at 100 kHz (skin, proximity, gap fringing). Choose the strand diameter.

6.  **Thermal.** Estimate the temperature rise from the total loss and the core surface; hot spot ≤ 100 °C.

7.  **Decision table.** For all eight options, give *N*, gap, *B*<sub>pk</sub> at the trip current, saturation margin, window fill, core loss, copper loss and temperature. Mark each option as feasible or not, and say why.

**Deliverable B (Fri 20 Nov):** design report (max. 6 pages) with the decision table, your final choice, and a winding plan (turns, wire, gap, layers). The kit for the physical week is prepared from this choice.

## 5.3 Build and verify (Mon 30 Nov)

- Wind the inductor, insert the gap and assemble the core.

- Measure *L* with an LCR meter and *L* versus DC bias with the current-ramp test on the bench (low-voltage pulse into the inductor). Find the current where *L* drops by 10 %: this is your practical saturation point.

- Compare with your prediction. If you have time, also test one of the infeasible small cores to see saturation happen.

# 6. Part C: DSP firmware (online preparation, week of 23 Nov)

Target: TMS320F280049C with Code Composer Studio and C2000Ware. TI provides totem-pole PFC software for this design; you may study its structure, but the code you run must be yours and you must explain it in the presentation.

| **Block**             | **Requirement**                                                                                                                                             |
|-----------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **ePWM**              | Fast leg A at 100 kHz, complementary outputs with dead time; slow leg switched by input polarity. For the extension: legs B and C shifted by 120° and 240°. |
| **ADC**               | Sample the inductor current at the PWM midpoint; line, neutral and bus voltages; calibrate gains and offsets.                                               |
| **CMPSS / trip zone** | Hardware over-current (your trip level from Part A) and bus over-voltage trips.                                                                             |
| **GPIO**              | Inrush relay, gate-driver enable, status LED.                                                                                                               |

**Control structure:**

1.  **Polarity detection and zero-crossing handling.** Blank the fast leg near the zero crossing, switch the slow leg, then soft-start the duty cycle (TI uses a soft start around the zero crossing).

2.  **Current loop.** PI at 100 kHz with duty feed-forward, designed with the measured *L* of your inductor:

$d_{ff} = 1 - \frac{\left| v_{in} \right|}{V_{o}}$ (9)

3.  **Voltage loop.** PI at 10 kHz update rate and about 10 Hz bandwidth, with a notch on the 100 Hz ripple.

4.  **Current reference.** Shared equally between the active phases:

$i_{ref} = \frac{Ku_{v}\left| v_{in} \right|}{V_{rms}^{2}}$ (10)

5.  **Protections and state machine.** Precharge, relay closing, soft start, latched faults.

**Build levels (as in the TI software):**

| **Build**     | **Content**                                                          |
|---------------|----------------------------------------------------------------------|
| **1**         | Open loop, DC input                                                  |
| **2 (DC)**    | Closed current loop, DC input                                        |
| **2 (AC)**    | Closed current loop, AC input                                        |
| **3**         | Closed voltage and current loops, AC input                           |
| **Extension** | Three phases interleaved, current balancing; optional phase shedding |

**Deliverable C (Fri 27 Nov):** code in a Git repository that compiles and runs on the controller without power: PWM, phase shift, dead time and trip response checked on the scope.

# 7. Part D: Assembly and commissioning (physical week)

## 7.1 Assembly (Mon 30 Nov)

1.  **What you solder:** fast leg A (SiC MOSFETs on the heatsink with insulating pads), its gate-driver card, its Hall current sensor, the slow leg, the DC-link capacitors, the EMI filter and the terminals. Parts for legs B and C are in the kit for the extension.

2.  **Heatsink isolation:** check every TO-247 tab against the heatsink with a megger.

3.  **Inspection:** microscope and continuity checks; then 12 V auxiliary supply only: check rails and gate-drive signals (+15 V / −4 V) without high voltage.

No high-voltage test without the signed assembly checklist.

## 7.2 Commissioning steps

| **Step**     | **Setup**                                                         | **Goal**                                                 | **Sign-off** |
|--------------|-------------------------------------------------------------------|----------------------------------------------------------|--------------|
| **1**        | Controller and gate drivers, no power                             | PWM, dead time, trips                                    | TA           |
| **2**        | Builds 1 and 2, DC input ≤ 50 V, resistive load                   | Inductor current and current loop                        | TA           |
| **3**        | Build 2 (AC), low AC voltage via variac and isolation transformer | Sinusoidal current, zero-crossing behaviour              | TA           |
| **4**        | Build 3, 230 V AC, up to 1 kW                                     | Regulated 400 V bus, load steps                          | Supervisor   |
| **5**        | Build 3, up to 2.2 kW (one phase)                                 | Efficiency, PF, THD, inductor temperature                | Supervisor   |
| **6 (ext.)** | Legs B and C added, interleaved                                   | Current sharing, input-ripple cancellation, higher power | Supervisor   |

**Measure and present:**

- Inductor: predicted versus measured *L* and saturation current; temperature rise at full power.

- Efficiency, PF and THD versus power (at least 25 %, 50 %, 75 % and 100 % of your single-phase rating).

- Inductor current and input current at the line peak and at the zero crossing.

- If done: three-phase interleaving and the input-ripple reduction.

# 8. Safety (mandatory)

This converter runs from the mains and stores energy at 400 V DC in 900 µF (about 72 J).

- Complete the EnergyVille lab safety introduction on Monday before any work. No one works alone at high voltage.

- Supply through an isolation transformer and a current-limited AC source. Use differential probes for all floating measurements.

- Before touching the board: switch off, open the supply, wait, and verify the DC bus is below 50 V with a meter. Use the discharge tool.

- The debugger must be isolated from the power stage.

- Never defeat a hardware protection to make a test pass.

# 9. Assessment

| **Item**                                        | **Due**         | **Weight** |
|-------------------------------------------------|-----------------|------------|
| A. Operating point summary                      | Fri 13 Nov      | 10 %       |
| B. Inductor design report and decision table    | Fri 20 Nov      | 25 %       |
| C. Firmware ready on the controller             | Fri 27 Nov      | 15 %       |
| Assembly and lab work (checklist, measurements) | 30 Nov to 3 Dec | 20 %       |
| Final presentation and questions (each member)  | Fri 4 Dec       | 30 %       |

- **Inductor:** correct saturation and fit reasoning for all eight options, and agreement between predicted and measured *L(I)*.

- **Converter:** one phase working at 2.2 kW with PF ≥ 0.99. Three phases working earns a bonus of up to +10 %.

- **Lab practice:** commissioning steps followed in order; incidents count against the group.

# 10. References

1.  Texas Instruments, “98.6% Efficiency, 6.6-kW Totem-Pole PFC Reference Design for HEV/EV Onboard Charger”, TIDA-01604 design guide TIDUE54B.

2.  Texas Instruments, TMS320F280049C datasheet and technical reference manual; C2000Ware DigitalPower SDK.

3.  Ferroxcube, data sheets for 3F3 and 3F36 materials and for PQ and E cores; Ferroxcube Soft Ferrites and Accessories data handbook.

4.  R. W. Erickson, D. Maksimović, Fundamentals of Power Electronics, 3rd ed., chapters on PFC and magnetics design.
