"""Boost inductor design for one phase of the TIDA-01604 totem-pole PFC.

Follows the design flow of the inductor workshop (T. Geboers, slides 11-41)
and the procedure in the assignment, section 5.2, for all eight core options.
Only the Python standard library is used.

Run:  python3 inductor_design.py
Out:  results.csv, results.md (next to this file)
"""

import csv
import math
from pathlib import Path

MU0 = 4 * math.pi * 1e-7

# ---------------------------------------------------------------------------
# Operating point (Deliverable A)
# ---------------------------------------------------------------------------
L = 126e-6          # H
I_TRIP = 20.0       # A, saturation must not occur here
I_LMAX = 16.3       # A, worst-case peak in normal operation
I_RMS_LF = 9.81     # A, rms of the 50 Hz input current (Part A, eq. 3)
I_RMS_DESIGN = 12.0  # A, rms used to size the copper (assignment: "about 12 A rms")
V_IN_RMS = 230.0    # V
V_O = 400.0         # V
F_SW = 100e3        # Hz

# ---------------------------------------------------------------------------
# Design rules (assignment 5.2 unless noted)
# ---------------------------------------------------------------------------
B_MARGIN = 0.8      # B_max <= 0.8 * B_sat(100 degC), eq. 6
J = 5.0             # A/mm^2, current density
FILL = 0.3          # copper fill factor of the window (assignment: 0.3 ... 0.4)
# (assignment range 0.3 ... 0.4; 0.3 is used because of the litz)
T_HOT_MAX = 100.0   # degC, hot-spot limit
T_AMB = 25.0        # degC, open lab bench (assumption)

# Copper resistivity, corrected to the hot-spot temperature (assumption:
# standard values for annealed copper, 1.72e-8 Ohm m at 20 degC, 0.00393 1/K)
RHO_20 = 1.72e-8
ALPHA_CU = 0.00393
RHO_CU = RHO_20 * (1 + ALPHA_CU * (T_HOT_MAX - 20))

# Litz wires available in the lab (workshop slide 43): (strands, strand diameter mm)
LITZ = {
    "80x0.20": (80, 0.20),
    "90x0.10": (90, 0.10),
    "200x0.20": (200, 0.20),
}
# Outer diameter of the litz (mm): 80x0.20 is 2.47 mm, 2.50 mm with margin
# (T. Geboers, e-mail to group 1, Nov 2026). Not known for the other two.
LITZ_OD = {"80x0.20": 2.50}
# 3D-printed bobbin: 2 mm next to the centre leg and 2 mm at the top and the
# bottom of the window cannot be used for the winding (same e-mail).
BOBBIN = 2.0        # mm

# ---------------------------------------------------------------------------
# Core geometry, Ferroxcube product specifications (2016), page 1
#   PQ: window width = (D2 - D3)/2, window height = H2, round centre leg D3
#   E:  window width = (B - C)/2,   window height = 2*E, centre leg C x F
# ---------------------------------------------------------------------------
CORES = {
    "PQ40/40": dict(shape="PQ", Ae=201, le=102, Ve=20500, D2=37.0, D3=14.9, H2=29.5),
    "PQ50/50": dict(shape="PQ", Ae=328, le=113, Ve=37100, D2=44.0, D3=20.0, H2=36.1),
    "E55/28/21": dict(shape="E", Ae=353, le=124, Ve=44000, B=37.5, C=17.2, E=18.5, F=21.0),
    "E65/32/27": dict(shape="E", Ae=540, le=147, Ve=79000, B=44.2, C=20.0, E=22.2, F=27.4),
}

# ---------------------------------------------------------------------------
# Materials at 100 degC
#   Bsat: 3F3  ~370 mT (3F3 material spec p.1, typical; not listed in the core
#               datasheets)
#         3F36 340 mT (core datasheets, Bsat min at 100 degC); the material spec
#               gives ~420 mT typical. 340 mT is used (conservative).
#   mu_r: initial permeability mu_i (material spec p.1)
#   Core loss: P_v = Pv_ref * (f/f_ref)^alpha * (B/B_ref)^beta  (Steinmetz,
#              workshop slides 27 and 30)
#     3F3:  reference point 100 kHz, 100 mT, <= 80 kW/m^3 (material spec p.1);
#           beta = 2.7 read from the slope of the 100 kHz curve (Fig. 6);
#           alpha not needed, the ripple is at f_ref.
#           The 100 kHz curve starts at about 60 mT; the ripple flux is
#           slightly below, so the fit is extrapolated a little.
#     3F36: no data below 500 kHz. Reference = maximum loss at 500 kHz,
#           100 degC from the core datasheets (W/set at 50 and 100 mT, divided
#           by Ve), beta from these two points. E65/32/27 has no 3F36 entry, so
#           the typical material values (~90 / ~700 kW/m^3) are used there.
#           alpha must be assumed: alpha = 1 (loss per cycle independent of f)
#           is the conservative choice; alpha = 2 is printed as sensitivity.
#   Both materials therefore use maximum (datasheet) loss values where they
#   exist.
# ---------------------------------------------------------------------------
MATERIALS = {
    "3F3": dict(Bsat=0.370, mu_r=2000, Pv_ref=80e3, f_ref=100e3, B_ref=0.100,
                beta=2.7, alpha=1.0),
    "3F36": dict(Bsat=0.340, mu_r=1600, Pv_ref=700e3, f_ref=500e3, B_ref=0.100,
                 beta=math.log(700 / 90) / math.log(2), alpha=1.0),
}
# 3F36 maximum loss per core set at 500 kHz, 100 degC: (W at 50 mT, W at 100 mT)
# Ferroxcube product specifications, p.2
LOSS_3F36_CORE = {
    "PQ40/40": (3.2, 24.0),
    "PQ50/50": (7.9, 53.0),
    "E55/28/21": (10.0, 64.0),
}
ALPHA_3F36_SENS = 2.0
N_LINE = 2000  # points per half line cycle for the averaging


# ---------------------------------------------------------------------------
def window(core):
    """Window width, height, area (mm, mm^2) and mean length per turn (mm)."""
    if core["shape"] == "PQ":
        w = (core["D2"] - core["D3"]) / 2
        h = core["H2"]
        mlt = math.pi * (core["D3"] + w)          # mean diameter D3 + w
        leg = core["D3"]
    else:
        w = (core["B"] - core["C"]) / 2
        h = 2 * core["E"]
        mlt = 2 * (core["C"] + core["F"]) + math.pi * w   # rectangle + rounded corners at w/2
        leg = core["C"]
    return w, h, w * h, mlt, leg


def ripple_pp(v_in):
    """Peak-to-peak inductor ripple at instantaneous |v_in| (Part A, eq. 4)."""
    d = 1 - v_in / V_O
    return v_in * d / (L * F_SW)


def line_cycle_averages(n_turns, ae_m2, mat, alpha):
    """Average core loss density and ripple rms^2 over a half line cycle."""
    v_pk = math.sqrt(2) * V_IN_RMS
    pv_sum = 0.0
    irip2_sum = 0.0
    for k in range(N_LINE):
        theta = math.pi * (k + 0.5) / N_LINE
        di = ripple_pp(v_pk * math.sin(theta))
        b_hat = L * di / (2 * n_turns * ae_m2)          # eq. 8, amplitude = dB/2
        pv_sum += (mat["Pv_ref"] * (F_SW / mat["f_ref"]) ** alpha
                   * (b_hat / mat["B_ref"]) ** mat["beta"])
        irip2_sum += di ** 2 / 12                      # rms^2 of a triangle
    return pv_sum / N_LINE, irip2_sum / N_LINE


def dowell_fr(delta, m=1):
    """Dowell factor, workshop slide 31."""
    d2 = 2 * delta
    skin = delta * (math.sinh(d2) + math.sin(d2)) / (math.cosh(d2) - math.cos(d2))
    prox = delta * 2 / 3 * (m ** 2 - 1) * (math.sinh(delta) - math.sin(delta)) / (
        math.cosh(delta) + math.cos(delta))
    return skin + prox


def design(core_name, mat_name, litz="80x0.20", alpha=None):
    core, mat = CORES[core_name], dict(MATERIALS[mat_name])
    alpha = mat["alpha"] if alpha is None else alpha
    ae = core["Ae"] * 1e-6
    le = core["le"] * 1e-3
    ve = core["Ve"] * 1e-9
    if mat_name == "3F36" and core_name in LOSS_3F36_CORE:
        p50, p100 = LOSS_3F36_CORE[core_name]
        mat["Pv_ref"] = p100 / ve
        mat["beta"] = math.log(p100 / p50) / math.log(2)

    # Step 1: turns for saturation (eq. 6)
    b_max = B_MARGIN * mat["Bsat"]
    n_min = L * I_TRIP / (b_max * ae)
    n = math.ceil(n_min)
    b_trip = L * I_TRIP / (n * ae)
    b_lmax = L * I_LMAX / (n * ae)

    # Step 2: air gap (workshop slide 37), spacer in all legs -> s = lg/2
    lg = MU0 * n ** 2 * ae / L - le / mat["mu_r"]
    w, h, aw, mlt, leg = window(core)

    # Step 3: window fit
    strands, d_strand = LITZ[litz]
    a_cu = strands * math.pi * (d_strand / 2) ** 2            # mm^2
    fill = n * a_cu / aw
    n_window_max = math.floor(FILL * aw / a_cu)

    # Step 3b: layer check with the bobbin and the litz diameter
    # (round wire side by side, no nesting -> conservative)
    if litz in LITZ_OD:
        d_od = LITZ_OD[litz]
        turns_per_layer = math.floor((h - 2 * BOBBIN) / d_od)
        layers_max = math.floor((w - BOBBIN) / d_od)
        n_layer_max = turns_per_layer * layers_max
        layers = math.ceil(n / turns_per_layer)
    else:
        turns_per_layer = layers_max = n_layer_max = layers = None

    # Step 4: core loss, averaged over the line cycle
    pv_avg, irip2 = line_cycle_averages(n, ae, mat, alpha)
    p_core = pv_avg * ve

    # Step 5: copper loss, LF part with R_DC, HF ripple with R_AC = Fr * R_DC
    r_dc = RHO_CU * n * mlt * 1e-3 / (a_cu * 1e-6)
    skin_depth = math.sqrt(RHO_CU / (math.pi * MU0 * F_SW))
    fr = dowell_fr(d_strand * 1e-3 / skin_depth, m=1)
    p_cu_dc = I_RMS_LF ** 2 * r_dc
    p_cu_ac = fr * r_dc * irip2
    p_cu = p_cu_dc + p_cu_ac

    # Step 6: temperature (workshop slide 41)
    r_th = 0.0457 / math.sqrt(ve)
    p_tot = p_core + p_cu
    d_t = r_th * p_tot
    t_hot = T_AMB + d_t

    # Feasibility
    reasons = []
    # N_sat must fit at the design fill factor; 0.3...0.4 would need a very
    # good winding, which is not realistic with litz -> rejected as well.
    if fill > FILL:
        reasons.append(f"window: fill {fill:.2f} > {FILL}")
    if n_layer_max is not None and n > n_layer_max:
        reasons.append(f"layers: {n} turns > {n_layer_max} "
                       f"({layers_max} x {turns_per_layer})")
    if t_hot > T_HOT_MAX:
        reasons.append(f"thermal: {t_hot:.0f} degC")
    if reasons:
        verdict = "no"
    else:
        verdict = "yes"

    return dict(
        core=core_name, material=mat_name, litz=litz,
        B_max_mT=b_max * 1e3, N_min=n_min, N=n, N_window_max=n_window_max,
        B_trip_mT=b_trip * 1e3, sat_margin_pct=(1 - b_trip / mat["Bsat"]) * 100,
        B_LMAX_mT=b_lmax * 1e3,
        lg_mm=lg * 1e3, spacer_mm=lg * 1e3 / 2, lg_over_leg=lg * 1e3 / leg,
        Aw_mm2=aw, MLT_mm=mlt, Acu_mm2=a_cu, fill=fill,
        turns_per_layer=turns_per_layer, layers_max=layers_max,
        N_layer_max=n_layer_max, layers=layers,
        J_A_mm2=I_RMS_DESIGN / a_cu,
        P_core_W=p_core, R_dc_mOhm=r_dc * 1e3, Fr=fr,
        P_cu_dc_W=p_cu_dc, P_cu_ac_W=p_cu_ac, P_cu_W=p_cu, P_tot_W=p_tot,
        R_th_K_W=r_th, dT_K=d_t, T_hot_C=t_hot,
        feasible=verdict, reason="; ".join(reasons) if reasons else "-",
    )


def main():
    out_dir = Path(__file__).resolve().parent
    rows = [design(c, m) for m in MATERIALS for c in CORES]

    with open(out_dir / "results.csv", "w", newline="") as fh:
        writer = csv.DictWriter(fh, fieldnames=rows[0].keys())
        writer.writeheader()
        for r in rows:
            writer.writerow({k: (f"{v:.4g}" if isinstance(v, float) else v)
                             for k, v in r.items()})

    head = ("| Core | Mat. | N | N_max,window | N_max,layers | Layers "
            "| B_pk @20 A (mT) | Sat. margin | l_g (mm) "
            "| Fill | P_core (W) | P_cu (W) | dT (K) | T_hot (degC) | Feasible | Reason |")
    sep = "|" + "---|" * 16
    lines = [head, sep]
    for r in rows:
        lines.append(
            f"| {r['core']} | {r['material']} | {r['N']} | {r['N_window_max']} "
            f"| {r['N_layer_max']} ({r['layers_max']} x {r['turns_per_layer']}) "
            f"| {r['layers']} "
            f"| {r['B_trip_mT']:.0f} | {r['sat_margin_pct']:.0f} % | {r['lg_mm']:.2f} "
            f"| {r['fill']:.2f} | {r['P_core_W']:.2f} | {r['P_cu_W']:.2f} "
            f"| {r['dT_K']:.0f} | {r['T_hot_C']:.0f} | {r['feasible']} | {r['reason']} |")

    lines += ["", f"Sensitivity 3F36 core loss with alpha = {ALPHA_3F36_SENS} "
              "(instead of the conservative alpha = 1):", ""]
    for c in CORES:
        r = design(c, "3F36", alpha=ALPHA_3F36_SENS)
        lines.append(f"- {c}: P_core = {r['P_core_W']:.3f} W")

    (out_dir / "results.md").write_text("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
