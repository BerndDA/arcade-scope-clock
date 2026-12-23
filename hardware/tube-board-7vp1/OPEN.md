# Open points

Kept here for now instead of as GitHub issues.

## 7VP1 board

- [ ] **Heater supply's isolation.** PS1 (RECOM REC6-1212SRW/R10/A) is tested with 10 kV DC for 1 s and rated 5 kV AC for 1 minute; its data sheet gives no continuous DC voltage. Ask RECOM whether it may sit at −1.4 kV DC all the time (up to about −1.56 kV while starting, with the tolerances the bad way). If not, find another module or a transformer. U6 and U9 are rated for 2121 V DC continuously.
- [ ] **Grid rail lost** (R19, R78 or the ladder's seventh stage open). The gate doesn't notice: the dark level drifts up over tens of ms, and the beam can't be blanked any more. It is still deflected, so no burn while a picture runs, but the circle generator's spot killer would have no effect either. Decide whether to watch the rail too.
- [ ] **At the first power-on, before the tube is connected:** HT, +12 V and DEFL_OK on a scope at switch-off, and with the boost stopped (U3 pin 1 to GND): DEFL_OK has to fall at about 205 V.
- [ ] **PCB.**
  - Clearances and slots for up to 1.65 kV to ground (1.75 kV while starting), and between the ladder and the plates.
  - A footprint for PS1 (`Converter_DCDC_RECOM_REC6-R_A`, "A" pinning; drawing in its data sheet).
  - Placement, connectors and the wiring to the B12-37 socket. RV1 and RV2 sit at up to −1.4 kV: they need an insulated trimming tool, and room for it.
  - The plate loads: keep the collector ends of the strings short (jumps settle more slowly with every pF there), and spread the 32 resistors for heat: together ~1.5 W with a large circle.
- [ ] **Stock.** LCSC had 88 of the ISO7710DWR (C2859830) and 52 of the ISO1640DWR (C5216237) on 2026-12-24.

## DG7-74A board

- [ ] **Cold heater on the 3 W supply.** [That board](../tube-board-74a/) has no slow start. By the estimate used here (cold resistance a seventh of the hot one, assumed), its heater asks for roughly 13 W when cold. Not simulated. At the first power-on, watch V9K and the heater voltage; if the supply doesn't come up, this board's slow start (Q23, C49, R107, R108, D20) is a remedy.
- [ ] **Plate loads at their power rating.** Its 2 × 100 kΩ per X plate see about 160 V with the spot held at the edge: 0.25 W each, exactly a 1206's rating (the voltage, 200 V, is fine). With a moving picture it is less, ~0.17 W. Calculated from its ±32 V swing, not simulated.
- [ ] **No fail-dark there.** Its blanking watches neither +12 V nor HT, so a dead boost or +12 V regulator leaves a still spot while the pumps' capacitors discharge. This board's gate (U13, U11) shows a way; whether it is worth it at that tube's lower beam power is open. Not simulated.
