# Open points

Kept here for now instead of as GitHub issues.

## 7VP1 board

- [ ] **Heater supply's isolation.** PS1 (RECOM REC6-1212SRW/R10/A) is tested with 10 kV DC for 1 s and rated 5 kV AC for 1 minute; its data sheet gives no continuous DC voltage. Ask RECOM whether it may sit at −1.4 kV DC all the time (up to about −1.56 kV while starting, with the tolerances the bad way). If not, find another module or a transformer. U6 and U9 are rated for 2121 V DC continuously.
- [ ] **Start-up with every tolerance the bad way.** In `boost_spice.py --start`, ngspice stops at about 65 ms with HT at 235 V, at every frequency tried. In the load-step run the same corner holds 252 V. Get the run to its end, or measure it on the first board.
- [ ] **PCB.**
  - Clearances and slots for up to 1.65 kV to ground (1.75 kV while starting), and between the ladder and the plates.
  - A footprint for PS1 (`Converter_DCDC_RECOM_REC6-R_A`, "A" pinning; drawing in its data sheet).
  - Placement, connectors and the wiring to the B12-37 socket. RV1 and RV2 sit at up to −1.4 kV: they need an insulated trimming tool, and room for it.
  - The plate loads: keep the collector ends of the strings short (jumps settle more slowly with every pF there), and spread the 32 resistors for heat: together ~1.5 W with a large circle.
- [ ] **Stock.** LCSC had 88 of the ISO7710DWR (C2859830) and 52 of the ISO1640DWR (C5216237) on 2026-12-24.

## DG7-74A board

- [ ] **Cold heater on the 3 W supply.** [That board](../tube-board-74a/) has no slow start. By the estimate used here (cold resistance a seventh of the hot one, assumed), its heater asks for roughly 13 W when cold. Not simulated. At the first power-on, watch V9K and the heater voltage; if the supply doesn't come up, this board's slow start (Q23, C49, R107, R108, D20) is a remedy.
- [ ] **Plate loads at their power rating.** Its 2 × 100 kΩ per X plate see about 160 V with the spot held at the edge: 0.25 W each, exactly a 1206's rating (the voltage, 200 V, is fine). With a moving picture it is less, ~0.17 W. Calculated from its ±32 V swing, not simulated.
