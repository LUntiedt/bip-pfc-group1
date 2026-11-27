// control.h - control algorithm (no hardware access, also compiles on a PC)

#ifndef CONTROL_H
#define CONTROL_H

#include <stdint.h>

typedef struct {
    float kp, ki, ts;       // gains and sample time
    float integ;            // integrator state
    float min, max;         // output limits (integrator is clamped as well)
} PI;

typedef struct {
    float b0, b1, b2, a1, a2;   // coefficients
    float x1, x2, y1, y2;       // past inputs/outputs
} Notch;

typedef struct {
    // --- inputs from the ADC (physical units) ---
    float vin;          // v_line - v_neutral [V]
    float iL;           // inductor current [A], positive = into the fast leg
    float vbus;         // DC bus voltage [V]

    // --- commands, can be changed in the CCS watch window ---
    float dutyOpenLoop; // build 1: duty of the boost switch [0..1]
    float pCmd;         // build 2: power command [W]
    float vRef;         // build 3: bus voltage set point [V] (ramped)
    int16_t testPolarity; // 0 = from v_in; +1/-1 = forced (scope test without line voltage)

    // --- outputs to the PWM ---
    int16_t polarity;   // +1 positive half wave, -1 negative, 0 zero-crossing band
    float duty;         // duty of the active (boost) switch [0..1]

    // --- internal ---
    float iRef;         // current reference [A]
    float vrms2;        // squared rms input voltage [V^2]
    float sumV2;        // running sum for vrms2
    uint16_t nV2;       // number of samples in sumV2
    uint16_t softStart; // counts up after each zero crossing
    float vbusFilt;     // bus voltage after the 100 Hz notch
    PI piI;             // current controller
    PI piV;             // voltage controller
    Notch notch;        // 100 Hz notch for the voltage loop
} Ctrl;

void  PI_init(PI *pi, float kp, float ki, float ts, float min, float max);
float PI_run(PI *pi, float error);
void  Notch_init(Notch *n, float f0, float fs);
float Notch_run(Notch *n, float x);

void Ctrl_init(Ctrl *c);
void Ctrl_start(Ctrl *c);                  // before switching starts
void Ctrl_fast(Ctrl *c, int buildLevel);   // every PWM period (100 kHz)
void Ctrl_slow(Ctrl *c, int buildLevel);   // every 10th period (10 kHz)

#endif
