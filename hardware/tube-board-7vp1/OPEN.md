# Open points

Kept here for now instead of as GitHub issues.

## 7VP1 board

- [ ] **Heater supply PS1: stock.** Murata's current data sheet lists the MGJ6D121510SC, but on 2026-12-24 no confirmed stock was found. By the data sheet's terminal table the MGJ6D122005SC and MGJ6D121505SC have the same outputs on the same pins: ask Murata whether they are interchangeable here (RS has dropped the first; DigiKey had none of the second). The DIP versions (…DC) have other pins.
- [ ] **Dark when something fails: find a simple way.** Nothing watches for it now. Until then: blank the beam before switching this board off, and don't leave the tube unattended. What the simulations showed, with BLANK staying high (the circle generator has its own supply and notices nothing):

  | Fault | Beam without deflection |
  | --- | --- |
  | 15 V gone, also **every normal switch-off** | ~12 ms |
  | +12 V regulator dead | ~2 ms |
  | Boost dead or HT shorted | until the ladder is empty, ~0.3 s |
  | Grid rail lost | the beam can't be blanked, after ~60 ms (rail shorted: at once), but it is still deflected |

  - Taken out: comparators on +12 V and HT in front of U6 (`U13` and `faildark_sim.py` in commit `f0bdfce`). They worked in the simulation, with 15 parts. Never committed: a switch in the cathode lead (a 240 V MOSFET that opens when the grid rail is above −75 V, the cathode pulled up and clamped at ~70 V). It covers the grid rail, and can turn the beam off without it, so it could be the "off" of any monitor.
  - Ideas: watch the result, not each supply, for example that the plates really move; or let the controller watch and pull BLANK low. U11's second input is free for either.
- [ ] **At the first power-on, before the tube is connected:** HT and +12 V on a scope at switch-off. V25K without the heater: at most 29 V. The current from the 15 V input: ~0.85 A is an estimate, and F1 is chosen by it.
- [ ] **PCB.**
  - Clearances and slots for up to 1.65 kV to ground (1.75 kV while starting), and between the ladder and the plates.
  - A footprint for PS1 (`Converter_DCDC_Murata_MGJ6DxxxxxxSC_THT`; drawing in its data sheet, with an area that must stay free of copper on every layer).
  - Placement, connectors and the wiring to the B12-37 socket. RV1 and RV2 sit at up to −1.4 kV: they need an insulated trimming tool, and room for it.
  - The plate loads: keep the collector ends of the strings short (jumps settle more slowly with every pF there), and spread the 32 resistors for heat: together ~1.5 W with a large circle.
- [ ] **Stock.** LCSC had 88 of the ISO7710DWR (C2859830) and 52 of the ISO1640DWR (C5216237) on 2026-12-24.

## DG7-74A board

- [ ] **Cold heater on the 3 W supply.** [That board](../tube-board-74a/) has no slow start. By the estimate used here (cold resistance a seventh of the hot one, assumed), its heater asks for roughly 13 W when cold. Not simulated. At the first power-on, watch V9K and the heater voltage; if the supply doesn't come up, this board's slow start (Q23, C49, R107, R108, D20) is a remedy.
- [ ] **Plate loads at their power rating.** Its 2 × 100 kΩ per X plate see about 160 V with the spot held at the edge: 0.25 W each, exactly a 1206's rating (the voltage, 200 V, is fine). With a moving picture it is less, ~0.17 W. Calculated from its ±32 V swing, not simulated.
- [ ] **No fail-dark there either.** A dead boost or +12 V regulator leaves a still spot while the pumps' capacitors discharge. Whatever is found for the 7VP1 could fit here; whether it is worth it at that tube's lower beam power is open. Not simulated.
