Operating point: P_in = 2030 W, I_rms = 8.92 A, I_pk = 12.61 A, per leg I_pk = 6.31 A, I_rms = 4.46 A, f_sw = 120 kHz

- 30% ripple at line peak: L = 268 uH, dI_peak = 1.89 A, dI_max = 3.11 A, I_Lmax = 7.25 A, I_sat = 8.70 A
- 20% ripple at line peak: L = 402 uH, dI_peak = 1.26 A, dI_max = 2.08 A, I_Lmax = 6.94 A, I_sat = 8.32 A

| L (uH) | Core | Mat. | N | N/bobbin | Layers (max) | B @I_sat (mT) | B @I_Lmax (mT) | l_g (mm) | Spacer (mm) | Fill | P_core (W) | P_cu (W) | T_hot (degC) | Feasible | Reason |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 268 | E100 | R | 11 | 11 | 1 (8) x 35 | 287 | 239 | 0.30 | 0.15 | 0.01 | 2.64 | 0.26 | 34 | yes | - |
| 268 | U46/40/28 | 3C95 | 20 | 10 | 1 (2) x 18 | 297 | 248 | 0.68 | 0.34 | 0.05 | 0.32 | 0.39 | 29 | yes | - |
| 402 | E100 | R | 16 | 16 | 1 (8) x 35 | 283 | 236 | 0.47 | 0.24 | 0.02 | 0.92 | 0.38 | 29 | yes | - |
| 402 | U46/40/28 | 3C95 | 26 | 13 | 1 (2) x 18 | 328 | 273 | 0.77 | 0.38 | 0.07 | 0.15 | 0.50 | 28 | yes | - |

Sensitivity: U46 with the 3C90 core-datasheet B_sat (min 320 mT at 100 degC):

- L = 268 uH: N = 24, layers 1 (max 2), spacer 0.50 mm, T_hot 29 degC, feasible: yes -
- L = 402 uH: N = 34, layers 1 (max 2), spacer 0.68 mm, T_hot 29 degC, feasible: yes -

Turn sweep U46/40/28, 402 uH (B at I_sat against 410 mT typ. / 320 mT min.):

- N = 26 (13 per leg): B = 328 mT (0.80 / 1.02 of B_sat), spacer 0.38 mm, P_core 0.15 W, P_cu 0.50 W, layers 1
- N = 28 (14 per leg): B = 305 mT (0.74 / 0.95 of B_sat), spacer 0.45 mm, P_core 0.12 W, P_cu 0.53 W, layers 1
- N = 30 (15 per leg): B = 284 mT (0.69 / 0.89 of B_sat), spacer 0.52 mm, P_core 0.10 W, P_cu 0.57 W, layers 1
- N = 32 (16 per leg): B = 266 mT (0.65 / 0.83 of B_sat), spacer 0.60 mm, P_core 0.08 W, P_cu 0.61 W, layers 1
- N = 34 (17 per leg): B = 251 mT (0.61 / 0.78 of B_sat), spacer 0.68 mm, P_core 0.07 W, P_cu 0.65 W, layers 1
- N = 36 (18 per leg): B = 237 mT (0.58 / 0.74 of B_sat), spacer 0.76 mm, P_core 0.06 W, P_cu 0.69 W, layers 1

Final design:

- U46/40/28 in 3C95, L = 402 uH, N = 34 (17 per bobbin, 1 layer, max 18 per layer)
- Litz 80 x 0.20 mm, MLT 105 mm, R_dc 32 mOhm (100 degC)
- Air gap l_g = 1.36 mm -> spacer 0.68 mm in both legs
- B at I_sat (8.32 A) = 251 mT, at I_Lmax = 209 mT, dB_max = 63 mT pp
- Losses: core 0.07 W, copper 0.65 W, T_hot ~ 29 degC at 25 degC ambient
- Fill factor 0.09 (info only). Geometric limit: 72 turns = fill 0.20, so the 0.3 rule of thumb cannot even be reached with this bobbin and litz; the layer check is the real criterion.
