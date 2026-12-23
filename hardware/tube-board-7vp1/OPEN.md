# Open points

Kept here for now instead of as GitHub issues.

## 7VP1 board

- [ ] **Heater supply PS1: stock.** Murata's current data sheet lists the MGJ6D121510SC, but on 2026-12-24 no confirmed stock was found. By the data sheet's terminal table the MGJ6D122005SC and MGJ6D121505SC have the same outputs on the same pins: ask Murata whether they are interchangeable here (RS has dropped the first; DigiKey had none of the second). The DIP versions (…DC) have other pins.
- [ ] **Fuse F1.** The board takes about 0.85 A at 15 V (estimated), F1 holds 1.1 A at room temperature and less when warm. Check its derating curve, or measure.
- [ ] **Grid rail lost** (R19, R78 or the ladder's seventh stage open). The gate doesn't notice: the dark level drifts up over tens of ms, and the beam can't be blanked any more. It is still deflected, so no burn while a picture runs, but the circle generator's spot killer would have no effect either. Decide whether to watch the rail too.
- [ ] **At the first power-on, before the tube is connected:** HT, +12 V and DEFL_OK on a scope at switch-off, and with the boost stopped (U3 pin 1 to GND): DEFL_OK has to fall at about 205 V. V25K without the heater: at most 29 V.
- [ ] **PCB.**
  - Clearances and slots for up to 1.65 kV to ground (1.75 kV while starting), and between the ladder and the plates.
  - A footprint for PS1 (`Converter_DCDC_Murata_MGJ6DxxxxxxSC_THT`; drawing in its data sheet, with an area that must stay free of copper on every layer).
  - Placement, connectors and the wiring to the B12-37 socket. RV1 and RV2 sit at up to −1.4 kV: they need an insulated trimming tool, and room for it.
  - The plate loads: keep the collector ends of the strings short (jumps settle more slowly with every pF there), and spread the 32 resistors for heat: together ~1.5 W with a large circle.
- [ ] **Stock.** LCSC had 88 of the ISO7710DWR (C2859830) and 52 of the ISO1640DWR (C5216237) on 2026-12-24.

## DG7-74A board

- [ ] **Cold heater on the 3 W supply.** [That board](../tube-board-74a/) has no slow start. By the estimate used here (cold resistance a seventh of the hot one, assumed), its heater asks for roughly 13 W when cold. Not simulated. At the first power-on, watch V9K and the heater voltage; if the supply doesn't come up, this board's slow start (Q23, C49, R107, R108, D20) is a remedy.
- [ ] **Plate loads at their power rating.** Its 2 × 100 kΩ per X plate see about 160 V with the spot held at the edge: 0.25 W each, exactly a 1206's rating (the voltage, 200 V, is fine). With a moving picture it is less, ~0.17 W. Calculated from its ±32 V swing, not simulated.
- [ ] **No fail-dark there.** Its blanking watches neither +12 V nor HT, so a dead boost or +12 V regulator leaves a still spot while the pumps' capacitors discharge. This board's gate (U13, U11) shows a way; whether it is worth it at that tube's lower beam power is open. Not simulated.
