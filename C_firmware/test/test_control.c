// test_control.c - runs control.c on the PC against a simple model of the
// power stage (averaged boost leg, DC-link capacitor, resistive load).
// Build and run: make test
//
// Model per PWM period (10 us), solved in 1 us steps:
//   L di/dt = |v_in| - (1 - d) v_bus        (i >= 0 while the sync switch is off)
//   C dv/dt = (1 - d) i - v_bus / R_load
// The measured current goes through the 11 kHz RC filter of the board, and the
// duty is applied one period after sampling (like the shadow-loaded compare).

#include <stdio.h>
#include <math.h>
#include "config.h"
#include "control.h"

static int failures = 0;
static void check(const char *name, int ok, double value)
{
    printf("  %-48s %10.3f  %s\n", name, value, ok ? "ok" : "FAIL");
    if (!ok) failures++;
}

typedef struct { double vin, vbus, rLoad; int busFixed; } Case;
typedef struct { double iRms, vRms, pIn, iPeak, vbusMin, vbusMax, vbusEnd; } Result;

// Simulate tEnd seconds; evaluate the last line period
static Result simulate(int build, Case cs, double pCmd, double tEnd, int ac)
{
    Ctrl c;
    c.vbus = cs.vbus;
    Ctrl_init(&c);
    c.pCmd = pCmd;
    c.dutyOpenLoop = 0.5;

    double i = 0, iFilt = 0, vbus = cs.vbus, dApplied = 0;
    int polApplied = 0, syncApplied = 0;
    const double Ts = 1.0 / F_SW, h = Ts / 10, tauRC = 1.40e3 * 0.01e-6;
    Result r = {0, 0, 0, 0, 1e9, 0, 0};
    double tEval = tEnd - 0.02;
    int n = (int)(tEnd / Ts), slow = 0;

    for (int k = 0; k < n; k++) {
        double t = k * Ts;
        double vin = ac ? cs.vin * sqrt(2.0) * sin(2 * M_PI * 50 * t) : cs.vin;

        // controller (sample at the start of the period)
        c.vin = (float)vin;
        c.iL = (float)(vin >= 0 ? iFilt : -iFilt);   // board sign: negative in the negative half wave
        c.vbus = (float)vbus;
        if (++slow >= 10) { slow = 0; Ctrl_slow(&c, build); }
        Ctrl_fast(&c, build);

        // power stage during this period uses the previous duty
        for (int s = 0; s < 10; s++) {
            double va = fabs(vin);
            double vL = (polApplied == 0) ? (va - vbus) : (va - (1 - dApplied) * vbus);
            i += vL / L_BOOST * h;
            if (i < 0 && (!syncApplied || polApplied == 0)) i = 0;  // diode blocks
            if (!cs.busFixed) {
                double iBus = (polApplied == 0) ? i : (1 - dApplied) * i;
                vbus += (iBus - vbus / cs.rLoad) / C_BUS * h;
            }
            iFilt += (i - iFilt) * h / tauRC;

            if (t >= tEval) {
                double iLine = (vin >= 0) ? i : -i;
                r.iRms += iLine * iLine * h;
                r.vRms += vin * vin * h;
                r.pIn  += vin * iLine * h;
                if (i > r.iPeak) r.iPeak = i;
            }
        }
        if (k > n / 2) {
            if (vbus < r.vbusMin) r.vbusMin = vbus;
            if (vbus > r.vbusMax) r.vbusMax = vbus;
        }
        dApplied = c.duty;
        polApplied = c.polarity;
        syncApplied = c.softStart >= SOFTSTART_STEPS;
    }
    r.iRms = sqrt(r.iRms / 0.02);
    r.vRms = sqrt(r.vRms / 0.02);
    r.pIn /= 0.02;
    r.vbusEnd = vbus;
    return r;
}

int main(void)
{
    printf("Controller: KP_I=%.4f 1/A, KI_I=%.1f 1/(A s), KP_V=%.2f W/V, KI_V=%.1f W/(V s)\n",
           KP_I, KI_I, KP_V, KI_V);

    printf("\n1) Notch filter (10 kHz sample rate)\n");
    {
        Notch nf;
        Notch_init(&nf, F_NOTCH, F_SLOW);
        double ampl = 0, dc = 0;
        for (int k = 0; k < 20000; k++) {
            double y = Notch_run(&nf, (float)(1.0 + sin(2 * M_PI * 100 * k / F_SLOW)));
            if (k > 15000) { if (fabs(y - 1.0) > ampl) ampl = fabs(y - 1.0); dc = y; }
        }
        check("DC gain", fabs(dc - 1.0) < 0.02, dc);
        check("100 Hz attenuation [dB] (> 30)", 20 * log10(ampl) < -30, 20 * log10(ampl));
    }

    printf("\n2) Build 2, DC input 50 V, bus fixed 100 V, P_cmd = 200 W\n");
    {
        Case cs = {50, 100, 0, 1};
        Result r = simulate(2, cs, 200, 0.2, 0);
        check("input current [A] (expected 4.0)", fabs(r.iRms - 4.0) < 0.1, r.iRms);
    }

    printf("\n3) Build 2, AC 230 V, bus fixed 400 V, P_cmd = 2200 W\n");
    {
        Case cs = {230, 400, 0, 1};
        Result r = simulate(2, cs, 2200, 0.3, 1);
        double pf = r.pIn / (r.vRms * r.iRms);
        check("input power [W] (2200 +- 5 %)", fabs(r.pIn - 2200) < 110, r.pIn);
        check("rms current [A] (approx. 9.6)", fabs(r.iRms - 9.6) < 0.5, r.iRms);
        check("power factor (>= 0.99)", pf >= 0.99, pf);
        check("peak inductor current [A] (< 20 A trip)", r.iPeak < I_TRIP, r.iPeak);
    }

    printf("\n4) Build 3, AC 230 V, 2.2 kW load, start from precharge (325 V)\n");
    {
        Case cs = {230, 325, 400.0 * 400.0 / 2200.0, 0};
        Result r = simulate(3, cs, 0, 3.0, 1);
        double pf = r.pIn / (r.vRms * r.iRms);
        check("bus voltage at the end [V] (400 +- 5)", fabs(r.vbusEnd - 400) < 5, r.vbusEnd);
        check("max bus voltage, 2nd half [V] (< 450 trip)", r.vbusMax < V_BUS_TRIP, r.vbusMax);
        check("bus ripple pk-pk [V]", 1, r.vbusMax - r.vbusMin);
        check("power factor (>= 0.99)", pf >= 0.99, pf);
        check("peak inductor current [A] (< 20 A trip)", r.iPeak < I_TRIP, r.iPeak);
    }

    printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL OK", failures, failures == 1 ? "" : "s");
    return failures != 0;
}
