"""Boost inductor design for the 2 kW, two-leg interleaved totem-pole PFC.

Changed assignment (EnergyVille, 30 Nov 2026): one phase, 2 kW, two fast legs
shifted by 180 deg, each with its own inductor. Same design flow as Part B
(T. Geboers workshop slides 11-41, assignment section 5.2), now per leg and
for the two cores handed out: E100 (Magnetics 0R49928EC, R material) and
U46/40/28 (Ferroxcube, 3C95). Two inductance values are compared
(30 % and 20 % ripple at the line peak).

Run:  python3 inductor_design_2kW.py
Out:  results_2kW.csv, results_2kW.md (next to this file)
"""

import csv
import math
from pathlib import Path

MU0 = 4 * math.pi * 1e-7

# ---------------------------------------------------------------------------
# Converter specification (e-mail T. Geboers, 30 Nov 2026)
# ---------------------------------------------------------------------------
P_OUT = 2000.0      # W
V_IN_RMS = 230.0    # V
V_O = 400.0         # V
F_SW = 120e3        # Hz
ETA = 0.985
PF = 0.99
N_PH = 2            # interleaved legs, each with its own inductor
MARGIN = 1.20       # current margin for saturation (e-mail)
T_OP = 100.0        # degC, design temperature

# Input current (Part A, eq. 3, with PF) and share per leg
P_IN = P_OUT / ETA
I_RMS = P_IN / (PF * V_IN_RMS)
I_PK = math.sqrt(2) * I_RMS
I_PK_LEG = I_PK / N_PH
I_RMS_LEG = I_RMS / N_PH
V_PK = math.sqrt(2) * V_IN_RMS

# Ripple targets at the line peak (peak-to-peak, relative to I_PK_LEG)
RIPPLE_TARGETS = [0.30, 0.20]

# ---------------------------------------------------------------------------
# Design rules (as in Part B)
# ---------------------------------------------------------------------------
B_MARGIN = 0.8      # B at the saturation current <= 0.8 * B_sat(100 degC), eq. 6
FILL = 0.3          # rule-of-thumb fill factor (assignment); only reported here.
                    # With the bobbin (STEP) and the litz diameter the turns are
                    # counted directly (layer check), which is the real limit.
T_AMB = 25.0        # degC, open lab bench (assumption)
RHO_CU = 1.72e-8 * (1 + 0.00393 * (T_OP - 20))   # copper at 100 degC

# Litz 80 x 0.20 mm, outer diameter 2.50 mm (T. Geboers, e-mail Nov 2026)
LITZ_STRANDS, LITZ_D = 80, 0.20     # -, mm
LITZ_OD = 2.50                      # mm

# ---------------------------------------------------------------------------
# Cores. Ae, le, Ve from the core datasheets. Bobbin from the STEP files of
# T. Geboers (30 Nov 2026), dimensions read from the coordinates:
#   tube_a x tube_b : outer size of the bobbin tube (mm)
#   wind_h          : winding height between the end flanges (mm)
#   wind_d          : winding depth from the tube to the flange edge (mm)
#   bobbins         : number of bobbins the turns are split over
#   window          : core window used for the fill factor (mm^2)
# E100 (0R49928EC): window per side M x 2D = 22.65 x 93.7 mm.
# U46/40/28: window B x 2C = 18 x 51 mm, shared by the two bobbins (one per
# leg), so each bobbin only has about 6 mm depth towards the window.
# ---------------------------------------------------------------------------
CORES = {
    "E100": dict(material="R", Ae=738, le=274, Ve=202000,
                 tube_a=30.6, tube_b=30.6, wind_h=89.3, wind_d=20.0,
                 bobbins=1, window=22.65 * 93.7),
    "U46/40/28": dict(material="3C95", Ae=392, le=182, Ve=71300,
                      tube_a=17.4, tube_b=31.4, wind_h=45.9, wind_d=6.0,
                      bobbins=2, window=18.0 * 51.0),
}

# ---------------------------------------------------------------------------
# Materials at 100 degC. Core loss P_v = Pv_ref (f/f_ref)^alpha (B/B_ref)^beta
#   R (Magnetics): mu_i 2300 (mag-inc.com R material page); B_sat(100 degC)
#     ~367 mT read from the graph "Flux density vs. temperature";
#     Pv_ref = 120 mW/cm^3 max at 100 kHz, 100 mT, 100 degC (core datasheet);
#     beta ~2.8 and alpha ~1.5 read from "Core loss vs. flux density at
#     100 degC" (100 and 200 kHz curves).
#   3C95 (Ferroxcube): mu_i 3000, B_sat ~410 mT at 100 degC (typical),
#     Pv ~290 kW/m^3 at 100 kHz, 200 mT, 100 degC (material spec p. 5, table);
#     beta ~2.9 and alpha ~1.7 read from Fig. 4 (100 and 200 kHz curves).
#     The U46 core datasheet only lists 3C90 (B_sat min 320 mT at 100 degC);
#     this value is used as a sensitivity check.
# ---------------------------------------------------------------------------
MATERIALS = {
    "R": dict(Bsat=0.367, mu_r=2300, Pv_ref=120e3, f_ref=100e3, B_ref=0.100,
              beta=2.8, alpha=1.5),
    "3C95": dict(Bsat=0.410, mu_r=3000, Pv_ref=290e3, f_ref=100e3, B_ref=0.200,
                 beta=2.9, alpha=1.7),
}
BSAT_SENS = {"3C95": 0.320}

# Final choice (group 1, 30 Nov 2026): U46/40/28 in 3C95, 20 % ripple (402 uH),
# 34 turns (2 x 17, one layer per bobbin). 34 turns keep B <= 0.8 * B_sat even
# with the 3C90 minimum of 320 mT, so the unknown 3C95 core data is covered.
FINAL = dict(core="U46/40/28", ripple=0.20, N=34)
N_LINE = 2000  # points per half line cycle


# ---------------------------------------------------------------------------
def ripple_pp(v_in, L):
    """Peak-to-peak inductor ripple at instantaneous |v_in| (Part A, eq. 4)."""
    return v_in * (1 - v_in / V_O) / (L * F_SW)


def l_from_ripple(ratio):
    """L that gives ratio * I_PK_LEG peak-to-peak ripple at the line peak."""
    return V_PK * (1 - V_PK / V_O) / (ratio * I_PK_LEG * F_SW)


def i_lmax(L):
    """Worst-case peak current per leg over the line cycle (checked numerically)."""
    best = 0.0
    for k in range(N_LINE):
        theta = math.pi * (k + 0.5) / N_LINE
        i = I_PK_LEG * math.sin(theta) + ripple_pp(V_PK * math.sin(theta), L) / 2
        best = max(best, i)
    return best


def dowell_fr(delta, m=1):
    """Dowell factor, workshop slide 31."""
    d2 = 2 * delta
    skin = delta * (math.sinh(d2) + math.sin(d2)) / (math.cosh(d2) - math.cos(d2))
    prox = delta * 2 / 3 * (m ** 2 - 1) * (math.sinh(delta) - math.sin(delta)) / (
        math.cosh(delta) + math.cos(delta))
    return skin + prox


def design(core_name, L, bsat=None, n_fixed=None):
    core = CORES[core_name]
    mat = MATERIALS[core["material"]]
    bsat = mat["Bsat"] if bsat is None else bsat
    ae, le, ve = core["Ae"] * 1e-6, core["le"] * 1e-3, core["Ve"] * 1e-9

    # Currents
    i_max = i_lmax(L)
    i_sat = MARGIN * i_max

    # Step 1: turns for saturation (eq. 6). Split windings need an even N.
    b_max = B_MARGIN * bsat
    n_min = L * i_sat / (b_max * ae)
    n = math.ceil(n_min)
    if core["bobbins"] > 1 and n % core["bobbins"]:
        n += core["bobbins"] - n % core["bobbins"]
    if n_fixed is not None:
        n = n_fixed
    b_sat_i = L * i_sat / (n * ae)
    b_imax = L * i_max / (n * ae)

    # Step 2: air gap, spacer in both/all legs -> spacer = lg/2
    lg = MU0 * n ** 2 * ae / L - le / mat["mu_r"]

    # Step 3: window fill and layers per bobbin
    a_cu = LITZ_STRANDS * math.pi * (LITZ_D / 2) ** 2          # mm^2
    fill = n * a_cu / core["window"]
    n_bob = n // core["bobbins"]
    tpl = math.floor(core["wind_h"] / LITZ_OD)
    layers_max = math.floor(core["wind_d"] / LITZ_OD)
    layers = math.ceil(n_bob / tpl)
    n_geo_max = tpl * layers_max * core["bobbins"]        # turns that physically fit
    fill_geo_max = n_geo_max * a_cu / core["window"]       # fill factor at that limit
    mlt = 2 * (core["tube_a"] + core["tube_b"]) + math.pi * layers * LITZ_OD

    # Step 4: core loss over the line cycle (eq. 8, amplitude = dB/2)
    pv_sum = irip2_sum = 0.0
    for k in range(N_LINE):
        theta = math.pi * (k + 0.5) / N_LINE
        di = ripple_pp(V_PK * math.sin(theta), L)
        b_hat = L * di / (2 * n * ae)
        pv_sum += (mat["Pv_ref"] * (F_SW / mat["f_ref"]) ** mat["alpha"]
                   * (b_hat / mat["B_ref"]) ** mat["beta"])
        irip2_sum += di ** 2 / 12
    p_core = pv_sum / N_LINE * ve
    irip2 = irip2_sum / N_LINE
    db_max = L * V_O / (4 * L * F_SW) / (n * ae)     # dB at |v_in| = V_O/2 (eq. 5)

    # Step 5: copper loss (DC + Dowell for the ripple, m = 1 as in Part B)
    r_dc = RHO_CU * n * mlt * 1e-3 / (a_cu * 1e-6)
    delta = LITZ_D * 1e-3 / math.sqrt(RHO_CU / (math.pi * MU0 * F_SW))
    p_cu = I_RMS_LEG ** 2 * r_dc + dowell_fr(delta) * r_dc * irip2

    # Step 6: temperature (workshop slide 41)
    d_t = 0.0457 / math.sqrt(ve) * (p_core + p_cu)

    reasons = []
    if layers > layers_max:
        reasons.append(f"layers {layers} > {layers_max} per bobbin")
    if T_AMB + d_t > T_OP:
        reasons.append(f"T {T_AMB + d_t:.0f} degC")

    return dict(
        core=core_name, material=core["material"], L_uH=L * 1e6,
        I_Lmax=i_max, I_sat=i_sat, Bsat_mT=bsat * 1e3,
        N_min=n_min, N=n, N_per_bobbin=n_bob,
        B_Isat_mT=b_sat_i * 1e3, B_ILmax_mT=b_imax * 1e3, dB_max_mT=db_max * 1e3,
        lg_mm=lg * 1e3, spacer_mm=lg * 1e3 / 2,
        turns_per_layer=tpl, layers=layers, layers_max=layers_max,
        fill=fill, N_geo_max=n_geo_max, fill_geo_max=fill_geo_max, MLT_mm=mlt, R_dc_mOhm=r_dc * 1e3,
        P_core_W=p_core, P_cu_W=p_cu, P_tot_W=p_core + p_cu,
        dT_K=d_t, T_hot_C=T_AMB + d_t,
        feasible="no" if reasons else "yes",
        reason="; ".join(reasons) if reasons else "-",
    )


def main():
    out_dir = Path(__file__).resolve().parent
    l_values = [l_from_ripple(r) for r in RIPPLE_TARGETS]
    rows = [design(c, L) for L in l_values for c in CORES]

    with open(out_dir / "results_2kW.csv", "w", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=rows[0].keys())
        w.writeheader()
        for r in rows:
            w.writerow({k: (f"{v:.4g}" if isinstance(v, float) else v) for k, v in r.items()})

    lines = [
        f"Operating point: P_in = {P_IN:.0f} W, I_rms = {I_RMS:.2f} A, I_pk = {I_PK:.2f} A, "
        f"per leg I_pk = {I_PK_LEG:.2f} A, I_rms = {I_RMS_LEG:.2f} A, f_sw = {F_SW / 1e3:.0f} kHz",
        "",
    ]
    for ratio, L in zip(RIPPLE_TARGETS, l_values):
        lines.append(f"- {ratio:.0%} ripple at line peak: L = {L * 1e6:.0f} uH, "
                     f"dI_peak = {ripple_pp(V_PK, L):.2f} A, dI_max = {V_O / (4 * L * F_SW):.2f} A, "
                     f"I_Lmax = {i_lmax(L):.2f} A, I_sat = {MARGIN * i_lmax(L):.2f} A")
    lines += ["", "| L (uH) | Core | Mat. | N | N/bobbin | Layers (max) | B @I_sat (mT) "
              "| B @I_Lmax (mT) | l_g (mm) | Spacer (mm) | Fill | P_core (W) | P_cu (W) "
              "| T_hot (degC) | Feasible | Reason |",
              "|" + "---|" * 16]
    for r in rows:
        lines.append(
            f"| {r['L_uH']:.0f} | {r['core']} | {r['material']} | {r['N']} | {r['N_per_bobbin']} "
            f"| {r['layers']} ({r['layers_max']}) x {r['turns_per_layer']} | {r['B_Isat_mT']:.0f} "
            f"| {r['B_ILmax_mT']:.0f} | {r['lg_mm']:.2f} | {r['spacer_mm']:.2f} | {r['fill']:.2f} "
            f"| {r['P_core_W']:.2f} | {r['P_cu_W']:.2f} | {r['T_hot_C']:.0f} "
            f"| {r['feasible']} | {r['reason']} |")

    lines += ["", "Sensitivity: U46 with the 3C90 core-datasheet B_sat (min 320 mT at 100 degC):", ""]
    for L in l_values:
        r = design("U46/40/28", L, bsat=BSAT_SENS["3C95"])
        lines.append(f"- L = {L * 1e6:.0f} uH: N = {r['N']}, layers {r['layers']} "
                     f"(max {r['layers_max']}), spacer {r['spacer_mm']:.2f} mm, "
                     f"T_hot {r['T_hot_C']:.0f} degC, feasible: {r['feasible']} {r['reason']}")

    f = design(FINAL["core"], l_from_ripple(FINAL["ripple"]), n_fixed=FINAL["N"])
    lines += ["", "Turn sweep U46/40/28, 402 uH (B at I_sat against 410 mT typ. / 320 mT min.):", ""]
    for n in range(26, 38, 2):
        r = design("U46/40/28", l_from_ripple(0.20), n_fixed=n)
        lines.append(f"- N = {n} ({n // 2} per leg): B = {r['B_Isat_mT']:.0f} mT "
                     f"({r['B_Isat_mT'] / 410:.2f} / {r['B_Isat_mT'] / 320:.2f} of B_sat), "
                     f"spacer {r['spacer_mm']:.2f} mm, P_core {r['P_core_W']:.2f} W, "
                     f"P_cu {r['P_cu_W']:.2f} W, layers {r['layers']}")
    lines += ["", "Final design:", "",
              f"- {f['core']} in {f['material']}, L = {f['L_uH']:.0f} uH, N = {f['N']} "
              f"({f['N_per_bobbin']} per bobbin, {f['layers']} layer, max {f['turns_per_layer']} per layer)",
              f"- Litz 80 x 0.20 mm, MLT {f['MLT_mm']:.0f} mm, R_dc {f['R_dc_mOhm']:.0f} mOhm (100 degC)",
              f"- Air gap l_g = {f['lg_mm']:.2f} mm -> spacer {f['spacer_mm']:.2f} mm in both legs",
              f"- B at I_sat ({f['I_sat']:.2f} A) = {f['B_Isat_mT']:.0f} mT, at I_Lmax = {f['B_ILmax_mT']:.0f} mT, "
              f"dB_max = {f['dB_max_mT']:.0f} mT pp",
              f"- Losses: core {f['P_core_W']:.2f} W, copper {f['P_cu_W']:.2f} W, "
              f"T_hot ~ {f['T_hot_C']:.0f} degC at {T_AMB:.0f} degC ambient",
              f"- Fill factor {f['fill']:.2f} (info only). Geometric limit: {f['N_geo_max']} turns "
              f"= fill {f['fill_geo_max']:.2f}, so the 0.3 rule of thumb cannot even be reached "
              f"with this bobbin and litz; the layer check is the real criterion."]

    (out_dir / "results_2kW.md").write_text("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
