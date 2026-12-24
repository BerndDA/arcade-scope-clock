# Open points

Kept here for now instead of as GitHub issues.

## 7VP1 board

- [ ] **Order the scarce parts early.** One of each per board; checked on 2026-12-24.
  - PS1, Murata MGJ6D121505SC: active, but none at DigiKey (30 due on 13 January 2027, lead time 14 weeks), TME 0, Sager (USA) 126. About $18. The sister types are not drop-in: on the MGJ6D121510SC the pin used here as K is marked NC, the MGJ6D122005SC gives only 4.8 W between these pins; both were out of stock almost everywhere too.
  - U6, ISO7710DWR (C2859830): 88 at LCSC. The ISO7710FDWR is no substitute: without input power it turns the beam on.
  - U9, ISO1640DWR (C5216237): 52 at LCSC. The SOIC-8 versions of both have plenty of stock but are only rated for 637 V DC.
- [ ] **Dark when something fails: find a simple way.** Nothing watches for it now. Until then: blank the beam before switching this board off, and don't leave the tube unattended. What the simulations showed, with BLANK staying high (the circle generator has its own supply and notices nothing):

  | Fault | Beam without deflection |
  | --- | --- |
  | 15 V gone, also **every normal switch-off** | ~12 ms |
  | +12 V regulator dead | ~2 ms |
  | Boost dead or HT shorted | until the ladder is empty, ~0.3 s |
  | Grid rail lost | the beam can't be blanked, after ~60 ms (rail shorted: at once), but it is still deflected |

  - Taken out: comparators on +12 V and HT in front of U6 (`U13` and `faildark_sim.py` in commit `f0bdfce`). They worked in the simulation, with 15 parts. Never committed: a switch in the cathode lead (a 240 V MOSFET that opens when the grid rail is above −75 V, the cathode pulled up and clamped at ~70 V). It covers the grid rail, and can turn the beam off without it, so it could be the "off" of any monitor.
  - Ideas: watch the result, not each supply, for example that the plates really move; or let the controller watch and pull BLANK low. U11's second input is free for either.
- [ ] **At the first power-on, before the tube is connected:** HT and +12 V on a scope at switch-off. V20K without the heater: at most 23 V. The current from the 15 V input: ~0.85 A is an estimate, and F1 is chosen by it.
- [ ] **PCB: check the first layout.** It is routed, without DRC errors (README, "PCB"), but nobody has looked it over yet:
  - The plate loads' heat: 32 resistors in four tight double rows, together ~1.5 W with a large circle.
  - The capacitance at the collectors: the simulation assumes 4 pF each.
  - The return currents of the boost and of the heater supply, and the width of their tracks. The boost is the DG7-74A board's layout, the heater supply came from the router.
  - RV1 and RV2 sit at up to −1.4 kV and need an insulated trimming tool, and room for it.
  - PS1's copper-free area is measured from the picture in its data sheet, which gives no dimensions for it.
- [ ] **PCB: decide before ordering.** The size (190 × 128 mm, generous on purpose) and the mounting holes, with the case; room for a fail-dark monitor (free now: between J4 and U11); then fab files, and the CPL rotations in JLC's preview.
- [ ] **PCB: small things.** Five short copied track ends lead nowhere (harmless), some labels overlap.
- [x] **Routing without 40 loops.** Four router runs here, about 45 for the DG7-74A board. What helped, for the next board too: freeze the circuit first; start with too much room and one block per voltage; draw all high voltage by script, repeated cells once; take over tracks of blocks that exist already; clean DRC before the first run; draw what stays open instead of trying again.

## DG7-74A board

- [ ] **Cold heater on the 3 W supply.** [That board](../tube-board-74a/) has no slow start. By the estimate used here (cold resistance a seventh of the hot one, assumed), its heater asks for roughly 13 W when cold. Not simulated. At the first power-on, watch V9K and the heater voltage; if the supply doesn't come up, this board's slow start (Q23, C49, R107, R108, D20) is a remedy.
- [ ] **Plate loads at their power rating.** Its 2 × 100 kΩ per X plate see about 160 V with the spot held at the edge: 0.25 W each, exactly a 1206's rating (the voltage, 200 V, is fine). With a moving picture it is less, ~0.17 W. Calculated from its ±32 V swing, not simulated.
- [ ] **No fail-dark there either.** A dead boost or +12 V regulator leaves a still spot while the pumps' capacitors discharge. Whatever is found for the 7VP1 could fit here; whether it is worth it at that tube's lower beam power is open. Not simulated.
