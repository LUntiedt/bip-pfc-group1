Operating point: P_in = 2030 W, I_rms = 8.92 A, I_pk = 12.61 A, per leg I_pk = 6.31 A, I_rms = 4.46 A, f_sw = 120 kHz

- 30% ripple at line peak: L = 268 uH, dI_peak = 1.89 A, dI_max = 3.11 A, I_Lmax = 7.25 A, I_sat = 8.70 A
- 20% ripple at line peak: L = 402 uH, dI_peak = 1.26 A, dI_max = 2.08 A, I_Lmax = 6.94 A, I_sat = 8.32 A

| L (uH) | Core | Mat. | N | N/bobbin | Layers (max) | B @I_sat (mT) | B @I_Lmax (mT) | l_g (mm) | Spacer (mm) | Fill | P_core (W) | P_cu (W) | T_hot (degC) | Feasible | Reason |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 268 | E100 | R | 11 | 11 | 1 (8) x 35 | 287 | 239 | 0.30 | 0.15 | 0.01 | 2.64 | 0.26 | 34 | yes | - |
| 268 | U46/40/28 | 3C95 | 19 | 10 | 1 (2) x 18 | 313 | 261 | 0.60 | 0.30 | 0.05 | 0.37 | 0.37 | 29 | yes | - |
| 402 | E100 | R | 16 | 16 | 1 (8) x 35 | 283 | 236 | 0.47 | 0.24 | 0.02 | 0.92 | 0.38 | 29 | yes | - |
| 402 | U46/40/28 | 3C95 | 26 | 13 | 1 (2) x 18 | 328 | 273 | 0.77 | 0.38 | 0.07 | 0.15 | 0.50 | 28 | yes | - |

U46/40/28, turns varied (B at I_sat against 0.8 * 410 mT = 328 mT):

- L = 268 uH, N = 19: B = 313 mT (0.76 of B_sat), spacer 0.30 mm, P_core 0.37 W, P_cu 0.37 W
- L = 268 uH, N = 21: B = 283 mT (0.69 of B_sat), spacer 0.38 mm, P_core 0.28 W, P_cu 0.41 W
- L = 268 uH, N = 23: B = 258 mT (0.63 of B_sat), spacer 0.46 mm, P_core 0.21 W, P_cu 0.45 W
- L = 268 uH, N = 25: B = 238 mT (0.58 of B_sat), spacer 0.54 mm, P_core 0.17 W, P_cu 0.48 W
- L = 268 uH, N = 27: B = 220 mT (0.54 of B_sat), spacer 0.64 mm, P_core 0.13 W, P_cu 0.52 W
- L = 402 uH, N = 26: B = 328 mT (0.80 of B_sat), spacer 0.38 mm, P_core 0.15 W, P_cu 0.50 W
- L = 402 uH, N = 28: B = 305 mT (0.74 of B_sat), spacer 0.45 mm, P_core 0.12 W, P_cu 0.53 W
- L = 402 uH, N = 30: B = 284 mT (0.69 of B_sat), spacer 0.52 mm, P_core 0.10 W, P_cu 0.57 W
- L = 402 uH, N = 32: B = 266 mT (0.65 of B_sat), spacer 0.60 mm, P_core 0.08 W, P_cu 0.61 W
- L = 402 uH, N = 34: B = 251 mT (0.61 of B_sat), spacer 0.68 mm, P_core 0.07 W, P_cu 0.65 W

Fill factor is reported for information only. With the bobbin (STEP) and the litz diameter the turns are counted directly (layer check), which is the real limit.
