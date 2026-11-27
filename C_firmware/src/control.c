// control.c - control algorithm of the totem-pole PFC (one phase)
//
// Fast loop (100 kHz): polarity / zero crossing, current reference, current PI
// with duty feed-forward, soft start after each zero crossing.
// Slow loop (10 kHz): rms input voltage, 100 Hz notch, voltage PI.

#include <math.h>
#include "config.h"
#include "control.h"

// ---------------------------------------------------------------------------
// PI controller: out = kp*e + integral(ki*e), output and integrator limited
// ---------------------------------------------------------------------------
void PI_init(PI *pi, float kp, float ki, float ts, float min, float max)
{
    pi->kp = kp;  pi->ki = ki;  pi->ts = ts;
    pi->min = min;  pi->max = max;
    pi->integ = 0.0f;
}

float PI_run(PI *pi, float error)
{
    pi->integ += pi->ki * pi->ts * error;
    if (pi->integ > pi->max) pi->integ = pi->max;   // anti-windup
    if (pi->integ < pi->min) pi->integ = pi->min;

    float out = pi->kp * error + pi->integ;
    if (out > pi->max) out = pi->max;
    if (out < pi->min) out = pi->min;
    return out;
}

// ---------------------------------------------------------------------------
// Notch filter: zeros on the unit circle at f0, poles just inside (r < 1).
// H(z) = g (1 - 2cos(w0) z^-1 + z^-2) / (1 - 2r cos(w0) z^-1 + r^2 z^-2)
// g sets the DC gain to 1.
// ---------------------------------------------------------------------------
void Notch_init(Notch *n, float f0, float fs)
{
    const float r = 0.98f;                  // notch width approx. (1-r) fs / pi = 60 Hz
    float c = cosf(2.0f * PI_F * f0 / fs);
    float g = (1.0f - 2.0f * r * c + r * r) / (2.0f - 2.0f * c);

    n->b0 = g;  n->b1 = -2.0f * c * g;  n->b2 = g;
    n->a1 = -2.0f * r * c;  n->a2 = r * r;
    n->x1 = n->x2 = n->y1 = n->y2 = 0.0f;
}

float Notch_run(Notch *n, float x)
{
    float y = n->b0 * x + n->b1 * n->x1 + n->b2 * n->x2
            - n->a1 * n->y1 - n->a2 * n->y2;
    n->x2 = n->x1;  n->x1 = x;
    n->y2 = n->y1;  n->y1 = y;
    return y;
}

// ---------------------------------------------------------------------------
void Ctrl_init(Ctrl *c)
{
    c->dutyOpenLoop = 0.0f;
    c->pCmd  = 0.0f;
    c->testPolarity = 0;
    c->vrms2 = 230.0f * 230.0f;     // start value until the first measurement
    c->sumV2 = 0.0f;
    c->nV2   = 0;

    // Current PI: output is a duty correction around the feed-forward
    PI_init(&c->piI, KP_I, KI_I, 1.0f / F_SW, -0.5f, 0.5f);
    // Voltage PI: output is the power command in W
    PI_init(&c->piV, KP_V, KI_V, 1.0f / F_SLOW, 0.0f, P_MAX);
    Notch_init(&c->notch, F_NOTCH, F_SLOW);

    Ctrl_start(c);
}

// Called when the converter starts switching
void Ctrl_start(Ctrl *c)
{
    c->polarity  = 0;
    c->softStart = 0;
    c->duty      = 0.0f;
    c->iRef      = 0.0f;
    c->piI.integ = 0.0f;
    c->piV.integ = 0.0f;
#if BUILD_LEVEL == 3
    c->pCmd      = 0.0f;           // the voltage loop also ran while idle
#endif
    c->vRef      = c->vbus;        // build 3: ramp from the precharged bus voltage
    c->vbusFilt  = c->vbus;
    c->notch.x1 = c->notch.x2 = c->vbus;   // start the notch in steady state
    c->notch.y1 = c->notch.y2 = c->vbus;
}

// ---------------------------------------------------------------------------
// Fast loop, every PWM period
// ---------------------------------------------------------------------------
void Ctrl_fast(Ctrl *c, int buildLevel)
{
    float vabs = fabsf(c->vin);

    // 1. Polarity. Inside the zero-crossing band all switches stay off.
    int16_t oldPolarity = c->polarity;
    if (c->testPolarity != 0) c->polarity = c->testPolarity;
    else if (c->vin > V_ZC)   c->polarity = 1;
    else if (c->vin < -V_ZC)  c->polarity = -1;
    else                      c->polarity = 0;

    if (c->polarity != oldPolarity) c->softStart = 0;   // new half wave: soft start again

    if (c->polarity == 0) {
        c->softStart = 0;
        c->duty = 0.0f;
        c->piI.integ = 0.0f;
        return;
    }
    if (c->softStart < SOFTSTART_STEPS) c->softStart++;

    // 2. Duty of the boost switch
    float d;
    if (buildLevel == 1) {
        d = c->dutyOpenLoop;
    } else {
        // current reference, eq. (10) with K u_v = P: i_ref = P |v_in| / V_rms^2
        c->iRef = c->pCmd * vabs / c->vrms2;

        float iMeas = c->iL * c->polarity;          // current in the active direction
        float vbus  = (c->vbus > 10.0f) ? c->vbus : 10.0f;
        float dff   = 1.0f - vabs / vbus;           // feed-forward, eq. (9)
        d = dff + PI_run(&c->piI, c->iRef - iMeas);
    }

    // 3. Limits. During soft start the maximum duty ramps up from 0.
    float dMax = D_MAX * c->softStart / SOFTSTART_STEPS;
    if (d > dMax) d = dMax;
    if (d < 0.0f) d = 0.0f;
    c->duty = d;
}

// ---------------------------------------------------------------------------
// Slow loop, every 10th PWM period
// ---------------------------------------------------------------------------
void Ctrl_slow(Ctrl *c, int buildLevel)
{
    // 1. Squared rms input voltage, averaged over one line period (200 samples
    //    = 20 ms at 50 Hz). Also gives the right value for a DC input.
    c->sumV2 += c->vin * c->vin;
    if (++c->nV2 >= 200) {
        c->vrms2 = c->sumV2 / c->nV2;
        if (c->vrms2 < 100.0f) c->vrms2 = 100.0f;   // avoid division by ~0
        c->sumV2 = 0.0f;
        c->nV2 = 0;
    }

    // 2. Voltage loop (build 3): set point ramp, notch, PI -> power command
    c->vbusFilt = Notch_run(&c->notch, c->vbus);
    if (buildLevel == 3) {
        if (c->vRef < V_BUS_REF) c->vRef += V_REF_RAMP / F_SLOW;
        if (c->vRef > V_BUS_REF) c->vRef = V_BUS_REF;
        c->pCmd = PI_run(&c->piV, c->vRef - c->vbusFilt);
    }
}
