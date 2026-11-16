# BIP PE Converters – Gruppe 1: SiC Totem-Pole PFC (TIDA-01604)

Gruppe: Laurenz Untiedt · Deniz Eckert · Johannes Rollmann
Assignment: [`docs/Assignment_PFC_TIDA-01604.md`](docs/Assignment_PFC_TIDA-01604.md)
Abgaben jeweils per Mail an Annick Dexters (annick.dexters@kuleuven.be).

## Fristen

| Teil | Abgabe | Inhalt | Status |
|---|---|---|---|
| A | Fr 13.11. | Arbeitspunkt, L, I_L,max, Trip-Level (1 Seite) | abgegeben (Laurenz, vor Gruppeneinteilung) |
| A | – | Simulation 1 Phase + 3 Phasen interleaved | offen (Johannes) |
| B | **Fr 20.11.** | Drosselauslegung 8 Kerne, Entscheidungstabelle, Kernwahl, Wickelplan (max. 6 S.) | offen |
| C | Fr 27.11. | Firmware F280049C, kompiliert + läuft ohne Leistung | offen |
| Lab | 30.11.–03.12. | EnergyVille, Genk | – |
| Präsentation | Fr 04.12. | jedes Mitglied wird befragt | – |

## Gemeinsame Auslegungswerte (aus Part A)

| Größe | Wert |
|---|---|
| Arbeitspunkt | 2,2 kW, 230 V AC → 400 V DC, f_sw = 100 kHz, η = 0,975 (Annahme) |
| I_in,rms / I_pk | 9,81 A / 13,87 A |
| L | 126 µH |
| ΔI_L am Netzscheitel / max. | 4,82 A_pp / 7,94 A_pp |
| I_L,max | 16,3 A |
| **Trip-Level** | **20 A → Drossel darf bei 20 A und 100 °C nicht sättigen** (L·I = 2,52 mWb) |

Änderungen an diesen Werten bitte in der Gruppe absprechen, B und C bauen darauf auf.

## Aufteilung Part B (Vorschlag)

- **Johannes:** Simulation aus Part A (PLECS oder Simulink) → `simulation/`
- **Deniz:** Kerndaten (A_e, l_e, V_e, Wickelraum, A_L) + Verlustdaten 3F3/3F36 aus Ferroxcube-Datenblättern → `B_inductor/`
- **Laurenz:** Auslegung aller 8 Kerne, Entscheidungstabelle, Bericht (LaTeX) → `B_inductor/`

## Workflow

- Nur `main`, alle pushen direkt (keine Pull Requests).
- Vor dem Arbeiten immer `git pull --rebase`, danach committen und `git push`. Kein `git push --force`.
- Jeder arbeitet möglichst in seinem Ordner (Laurenz `B_inductor/` + Bericht, Johannes `simulation/`, Deniz Kerndaten). Den LaTeX-Bericht schreibt einer, die anderen liefern Zahlen/Plots.
- Absprache über WhatsApp, bei Bedarf kurzer Call nach den Q&A-Sessions (Di).
- **Interne Frist jeweils Do abends**, Freitag gegenlesen und abschicken.
- Kleine Commits mit kurzer Nachricht (z. B. „Add core data“).
- Part C: Das CCS-Projekt verwaltet eine Person.
- Laborwoche: abends Messdaten, Fotos und Code pushen.

## Struktur

```
docs/               Assignment, Datenblätter
A_operating_point/  Deliverable A
B_inductor/         Rechnung + Bericht Deliverable B
simulation/         PLECS/Simulink-Modelle
C_firmware/         CCS-Projekt F280049C (ab 23.11.)
```

## Offene Fragen (an Tim Geboers / Diego Acevedo Bueno)

- Passen große Kerne (E65/32/27, PQ50/50) auf das TIDA-01604-Board?
- Messbereich der Hall-Stromsensoren ≥ 20 A?
- Bekommen wir F280049C + Debugger vor der Laborwoche (nötig für Deliverable C)?
- Simulation separat oder mit Deliverable B abgeben?
