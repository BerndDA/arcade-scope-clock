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
- [ ] **PCB.**
  - **How to route it without 40 loops.** The DG7-74A board took about 45 router runs. What cost them, and what to do here:
    1. *The circuit changed after routing* (brightness, grid driver, followers: 6 to 16 runs each time). Freeze the circuit first; the fail-dark monitor gets decided, or a free area, before placement.
    2. *Too little room.* Crowded corners (the DAC, the grid driver) stayed open until parts were moved apart. Start with a board that is too large, one block per voltage, and shrink it at the end if at all.
    3. *Pads the router can't reach:* it knows clearances per net class, not per pair, so parts with two high voltages block themselves. Draw all high voltage by script: the ladder is one stage repeated seven times, the plate loads one string repeated eight times, plus focus, cathode filter and grid rail. The router only gets the low-voltage nets and the cathode side's logic.
    4. *Errors found only after routing.* Run the DRC with the high-voltage rules on the placement plus drawn tracks first; no router run before that is clean.
    5. *Every run routed everything anew,* so a fix in one corner broke another. Route block by block and lock what is good.
    6. *Trying again with small changes.* After two runs with the same net open, draw that net or move its parts.
    - Consider 4 layers (GND, and K under the cathode side, as planes; none under the ladder and the plates): GND islands were among the open connections last time.
  - Clearances and slots for up to 1.65 kV to ground (1.75 kV while starting), and between the ladder and the plates.
  - A footprint for PS1 (`Converter_DCDC_Murata_MGJ6DxxxxxxSC_THT`; drawing in its data sheet, with an area that must stay free of copper on every layer).
  - Placement, connectors and the wiring to the B12-37 socket. RV1 and RV2 sit at up to −1.4 kV: they need an insulated trimming tool, and room for it.
  - The plate loads: keep the collector ends of the strings short (jumps settle more slowly with every pF there), and spread the 32 resistors for heat: together ~1.5 W with a large circle.

## DG7-74A board

- [ ] **Cold heater on the 3 W supply.** [That board](../tube-board-74a/) has no slow start. By the estimate used here (cold resistance a seventh of the hot one, assumed), its heater asks for roughly 13 W when cold. Not simulated. At the first power-on, watch V9K and the heater voltage; if the supply doesn't come up, this board's slow start (Q23, C49, R107, R108, D20) is a remedy.
- [ ] **Plate loads at their power rating.** Its 2 × 100 kΩ per X plate see about 160 V with the spot held at the edge: 0.25 W each, exactly a 1206's rating (the voltage, 200 V, is fine). With a moving picture it is less, ~0.17 W. Calculated from its ±32 V swing, not simulated.
- [ ] **No fail-dark there either.** A dead boost or +12 V regulator leaves a still spot while the pumps' capacitors discharge. Whatever is found for the 7VP1 could fit here; whether it is worth it at that tube's lower beam power is open. Not simulated.
