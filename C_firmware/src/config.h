// config.h - all parameters of the PFC firmware in one place.
// Values from Part A/B and from the TIDA-01604 documents (source in brackets).

#ifndef CONFIG_H
#define CONFIG_H

// ---------------------------------------------------------------------------
// Build level (assignment Sec. 6)
//   1 = open loop, fixed duty (DC input)
//   2 = closed current loop, power command P_cmd (DC or AC input)
//   3 = closed voltage + current loop (AC input)
// ---------------------------------------------------------------------------
#define BUILD_LEVEL         1

// 1 = leg A only. 3 = legs B/C get the same duty with 120/240 deg phase shift
// (extension, only for the open-loop scope test, no current balancing yet).
#define NUM_PHASES          1

// Read the FLT outputs of the gate-driver cards. Keep 1 on the power board.
// Set to 0 only when the controlCARD is tested alone (inputs float).
#define CHECK_DRIVER_FAULT  1

// ---------------------------------------------------------------------------
// Operating point (Part A)
// ---------------------------------------------------------------------------
#define F_SW            100000.0f   // switching frequency [Hz]
#define F_SLOW          10000.0f    // voltage loop update rate [Hz]
#define L_BOOST         126e-6f     // boost inductance [H], replace by measured L
#define C_BUS           900e-6f     // DC-link capacitance [F] (assignment Tab. 2.1)
#define V_BUS_REF       400.0f      // output voltage set point [V]
#define P_MAX           2400.0f     // limit of the power command [W] (2.2 kW + margin)

// ---------------------------------------------------------------------------
// Protection
// ---------------------------------------------------------------------------
#define I_TRIP          20.0f       // hardware over-current trip [A] (Part A)
#define V_BUS_TRIP      450.0f      // hardware bus over-voltage trip [V]
                                    // (bus caps 2 x 350 V in series, BOM C1-C24)
#define V_ZC            15.0f       // |v_in| below this = zero-crossing band [V]

// ---------------------------------------------------------------------------
// PWM
// ---------------------------------------------------------------------------
#define SYSCLK          100e6f                       // [Hz] (device.h)
#define PWM_PERIOD      ((uint16_t)(SYSCLK / (2.0f * F_SW)))   // up-down count -> 500
#define DEAD_TIME_NS    100.0f      // dead time [ns], assumption, check on scope
#define DEAD_TIME       ((uint16_t)(DEAD_TIME_NS * 1e-9f * SYSCLK + 0.5f))  // -> 10 counts (rounded)
#define D_MAX           0.95f       // duty limit of the boost switch
// Soft start after each zero crossing (TIDUE54B Sec. 2.3.4): the boost switch
// duty ramps up from 0, the synchronous switch stays off during the ramp and
// the slow leg turns on after a short delay. Counted in PWM periods (10 us).
#define SOFTSTART_STEPS 50          // 0.5 ms
#define SLOW_LEG_DELAY  10          // 0.1 ms

// ---------------------------------------------------------------------------
// Sensing (schematic tidrvs8a, BOM tidrvs9a, ADC 12 bit, 3.3 V internal ref)
// ---------------------------------------------------------------------------
#define ADC_VREF        3.3f
#define ADC_COUNTS      4096.0f

// Inductor current: ACS722LLCTR-20AB-T, 66 mV/A, 1.65 V at 0 A, +-20 A
#define I_SENS_GAIN     0.066f      // [V/A]
#define I_SENS_ZERO     1.65f       // [V]

// Line/neutral voltage divider: 3 x 361k + 5.23k (R616/R617)
#define K_VAC           ((3.0f * 361e3f + 5.23e3f) / 5.23e3f)   // = 208 V/V
// Bus voltage divider: 3 x 361k (R602/R605/R607) + 5.49k (R609)
#define K_VBUS          ((3.0f * 361e3f + 5.49e3f) / 5.49e3f)   // = 198 V/V
// Note: the schematic label says "400V/1.94V" (= 206 V/V), the resistors give
// 198 V/V. Calibrate both gains in build 1 against a multimeter.

// ---------------------------------------------------------------------------
// Controller design
// Current loop: plant i_L/d = V_bus/(s L)  ->  Kp = 2 pi f_c L / V_bus
// Voltage loop: plant v_bus/P = 1/(s C V_bus) ->  Kp = 2 pi f_c C V_bus
// PI zero one decade (current) / five times (voltage) below crossover.
// ---------------------------------------------------------------------------
#define PI_F            3.14159265f
#define FC_I            3000.0f     // current loop crossover [Hz]; kept low because the
                                    // 11 kHz RC filter + sampling delay cost phase
#define FC_V            10.0f       // voltage loop crossover [Hz] (assignment)

#define KP_I            (2.0f * PI_F * FC_I * L_BOOST / V_BUS_REF)  // [1/A]
#define KI_I            (KP_I * 2.0f * PI_F * FC_I / 10.0f)         // [1/(A s)]
#define KP_V            (2.0f * PI_F * FC_V * C_BUS * V_BUS_REF)    // [W/V]
#define KI_V            (KP_V * 2.0f * PI_F * FC_V / 5.0f)          // [W/(V s)]

#define F_NOTCH         100.0f      // notch on the bus voltage (2 x 50 Hz)
#define V_REF_RAMP      50.0f       // set point ramp during soft start [V/s]

// ---------------------------------------------------------------------------
// Pins (TIDUE54B Tab. 5 + schematic J600 + controlCARD pinout
// C2000Ware boards/.meta/TMDSCNCD280049C.syscfg.json)
//   HSEC 49/51  PFCG_4H/L slow leg       -> ePWM1A/B (GPIO0/1)
//   HSEC 53/55  PFCG_1H/L fast leg A     -> ePWM2A/B (GPIO2/3)
//   HSEC 50/52  PFCG_2H/L fast leg B     -> ePWM3A/B (GPIO4/5)  extension
//   HSEC 54/56  PFCG_3H/L fast leg C     -> ePWM4A/B (GPIO6/7)  extension
//   HSEC 15     IL1 (L100_CS)            -> ADC-A2, CMPSS1
//   HSEC 17     ACN_SENSE (neutral)      -> ADC-A3
//   HSEC 20     ACL_SENSE (line)         -> ADC-B3
//   HSEC 24     HVBUS                    -> ADC-B4, CMPSS4
//   HSEC 57     RELAY_CTRL               -> GPIO12
//   HSEC 69     RST (gate drivers)       -> GPIO17
//   HSEC 77     F1 (fault leg A driver)  -> GPIO25 (S5 switch 2 up)
//   HSEC 67     F4 (fault slow leg)      -> GPIO16
//   HSEC 63     PWM_DEBUG                -> GPIO15 (high while the ISR runs)
//   controlCARD LED D3                   -> GPIO34 (low = on). LED D2/GPIO31 not used:
//                                           it also drives HSEC 74 = PRI_FAULT on the board
// ---------------------------------------------------------------------------
#define GPIO_RELAY      12
#define GPIO_DRV_RST    17
#define GPIO_FLT_LEG_A  25
#define GPIO_FLT_SLOW   16
#define GPIO_ISR_TIME   15
#define GPIO_LED        34

#endif
