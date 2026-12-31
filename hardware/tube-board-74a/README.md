# Tube board for the DG7-74A (v0.3)

**This board carries up to about 760 V, and about 1500 V between its positive and negative rails.** Measure only with the power off and the capacitors discharged.

[../tube-board-74a-old/](../tube-board-74a-old/) with another HT boost: a UCC28C53 peak-current controller in place of the MC34063. Everything else (deflection, grid driver, brightness, a2, cathode side, connectors, size, holes) is that board's (v0.1) and described in [its README](../tube-board-74a-old/README.md), with the simulations of the deflection and the grid driver.

**Status:** routed, DRC clean and matching the schematic (silkscreen warnings and one 0.1 mm stub on the 15 V), fab files in [fab/](fab/). Two v0.2 boards are here from JLCPCB with the SMD parts placed; the first tests are under way, the hand-fitted parts still to come. The boost is simulated, not measured.

**v0.2 boards need one cut.** On them J5 pin 1 has 9 V instead of 15 V: U1's CFG2 and CFG3 (pins 13 and 12) were tied to DRV and CFG1, and their pull-downs hold that line at 0 V, which the CH224D reads as 9 V. Cut the short track that runs down from R3's left end, halfway:

![Where to cut on v0.2](tube-board-74a-u1-cut.png)

Don't cut the track to the left of R3 (green): without R3 the CH224D asks for 20 V, too much for this board. Then, with J5 open, J5 pin 1 has to read 14.2–15.8 V (measured: 15 V). v0.3 leaves the two pins open and is otherwise the same board.

![The board, top](tube-board-74a-top.png)

## Why

The MC34063's own spread (current limit 250–350 mV, oscillator 24–42 kHz) leaves the first board's boost short of power with the tolerances the bad way, and no part around it narrows that. Simulating the boost together with the pump stages also showed a second problem: slow pump diodes. The RS1M (500 ns recovery) pull so much charge back in every cycle that, at the slow end of their data sheet, the pumps take all of the boost's power.

## What changed

| Part | tube-board-74a-old | Here | Why |
| --- | --- | --- | --- |
| U3 | MC34063 | UCC28C53 (C20346032) | Limit ±10 %, oscillator ±5 %, drives the gate both ways. 30 V supply maximum; the UCC28C43 has the same pins, but 20 V |
| L1 | 220 µH, 1.19 A | 120 µH, 3.2 A, 400 V: Würth 7687480121, two leads, hand-fitted | More current, and rated for the ~240 V across it, which the SMD part (C10144) isn't |
| R10, C7 | 820 pF | 18k, 1 nF C0G | ~96 kHz |
| R6–R8 | 3 × 0.91 Ω, 15 V side | 3 × 2.2 Ω, Q2's source to GND | Limit 1.36 A |
| R96, C71 | – | 1k, 220 pF | Hides the pumps' charging pulse, which now runs through the sense resistor |
| R5, R9 | Q1, D20, 2.2k | 22 Ω, 10k | Gate drive |
| R97, C73, C74 | – | 510k, 10 nF, 220 pF | Control loop |
| R13 | 10k | 20k | 2.5 V reference: HT 252 V |
| D4–D9, D11–D14 | RS1M | US1M | 75 ns; the same part as D3, a JLC basic part |

JLCPCB: 22 extended parts, as before.

## The HT boost in ngspice

[tools/boost_spice.py](tools/boost_spice.py) (`--start` for start-up and light load, `--step` for load steps) models the controller, Q2, a saturating L1, all five pump stages and the loads, the grid driver's on the cutoff rail included. Power left over at HT, once the pumps have settled:

| | Left over |
| --- | --- |
| Typical, 251 V | +2.3 W (+63 % of the load) |
| Every tolerance the bad way, L1 20 % low, 251 V | +1.2 W (+30 %) |
| Every tolerance the bad way, L1 20 % high, 251 V | +1.3 W (+34 %) |
| Every tolerance the bad way, set to 264 V | +0.6 W (+15 %) |
| Typical, but with RS1M pump diodes at 500 ns | −3.2 W: doesn't work |

- **L1's peak** is 1.4 A at the limit, 1.6 A with every tolerance the bad way (at start-up); in regulation ~1.0 A. It loses 10 % of its inductance at 2.7 A, 30 % at 3.2 A.
- **L1's voltage:** ~240 V across it in every cycle (~250 V with HT at 264 V), before any ringing from the layout; its operating voltage is 400 V.
- **L1 is unshielded,** and in the case its centre is 115 mm from the beam: a rough calculation (a dipole from its inductance) gives 0.15–0.2 mm of beam shift at the switching frequency, at 1.2 A. Look for a fuzzy trace at the first test. If it shows, a small copper cup over the coil helps at 96 kHz: open at the bottom, a gap of ~3 mm all round (closer, it lowers L1's inductance), insulated from the coil and the parts beside it. It must go to GND, or it floats at part of the switch node's 240 V: solder a short wire from it to TP5, the hole marked GND to the left of L1. Only this one connection. TP5 also takes a scope's ground clip.
- **Start-up:** the pumps rise with HT, and the current sense doesn't trip on their charging pulses. HT reaches 245 V in ~50 ms with the deflection's full load. In the worst case it was still rising (226 V) when the 60 ms run ended.
- **Load steps, from regulation:** the deflection's load and the beam off: HT rises to 254 V, 255 V in the worst case (266 V if set to 264 V; the PZTA42 take 300 V). On again: it dips to 249 V at worst. Start-up without the deflection's load goes highest, 259 V.
- **Cutoff rail:** G_NEG stays 118 V below the cathode through these steps, with up to ~3 on/off pairs of the beam in every orbit. More pairs than that sustained, and the rail sags, because each takes ~4.6 nC: 92 V with 6 per orbit, still well past the tube's cut-off (31–44 V).
- **a2 / a1** stays at 1.84 or less in all these runs, and [tools/hv_sim.py](tools/hv_sim.py) gives the same values as on the first board (1.90 with one zener shorted).

Assumed, not measured: how L1 saturates, the diodes' recovery (from the data sheets' maximum), and no layout inductance. L1's current in the first 0.3 ms, as HT charges to 15 V through D3, isn't covered by any limit, as in every boost.

**Checklists to print,** with the measuring points on the board's picture (written by [tools/bringup.py](tools/bringup.py)): [1, as delivered](tube-board-74a-bringup-1.pdf), without L1 and so without high voltage; [2, all parts but no tube](tube-board-74a-bringup-2.pdf), low voltage first, then L1. The second needs a meter for 1000 V DC; one that ends at 250 V (VC130-1) must not be used there.

**To measure at the first power-on,** before the tube is connected: HT steady at ~252 V with the deflection running; the voltage across R6–R8 (÷ 0.73 Ω is L1's current) a straight ramp, its spike at turn-on gone at U3 pin 3; N3 about −750 V and H750 about +750 V, also with the deflection's load off; Q2 and L1 only warm.

## Connections

As pictures, seen from the top of the board, drawn from the board file with [render_pinout.py](../tools/render_pinout.py): [J2](tube-board-74a-J2.png), [J3](tube-board-74a-J3.png), [J4](tube-board-74a-J4.png), [J5](tube-board-74a-J5.png), [J6](tube-board-74a-J6.png) and [J7](tube-board-74a-J7.png). J1 is the USB-C socket (15 V from a PD charger).

**J3, J4 and J6 carry lethal voltages** (to ground, below). Socket pins are the DG7-74A's Duodecal pins: verify them on the socket.

| Connector | Pin | Net | Goes to |
| --- | --- | --- | --- |
| **J2** 2×5 box header | 1, 3, 5, 7 | X_IN, Y_IN, BLANK_IN, SYNC_IN | Circle generator J6, pin 1 to pin 1 |
| | 2, 4, 6, 8, 9 | GND | |
| | 10 | – | Not connected |
| **J3** JST VH, about −490 V | 1 | G1_OUT | g1, socket pin 2 |
| | 2 | K | k, socket pin 3 |
| | 3 | HTR | Heater, socket pin 1 (6.1 V above K) |
| | 4 | K | Heater return, socket pin 12 |
| | 5 | G3_OUT | g3 (focus), socket pin 4 |
| **J4** JST XH, about +75 to +175 V | 1 | PLATE_Y1 | D3, socket pin 9 |
| | 2 | PLATE_Y2 | D4, socket pin 10 |
| | 3 | ANODE | a1, socket pin 8 |
| | 4 | PLATE_X1 | D1, socket pin 7 |
| | 5 | PLATE_X2 | D2, socket pin 6 |
| **J5** 1×2 pin header | 1 | VPD | 15 V, to the power switch or a jumper |
| | 2 | VIN15 | 15 V back from it |
| **J6** solder pad, about +630 V | 1 | A2 | a2, the side contact on the bulb |
| **J7** 1×4 pin header | 1, 2, 3, 4 | GND, VI2C, SDA, SCL | Controller J3, pin 1 to pin 1 |

Swap D1 and D2, or D3 and D4, to mirror that axis. Leave socket pins 5 and 11 free.

## Layout

[tools/placement.py](tools/placement.py) takes over the first board's tracks as fixed wiring (`reuse_routing`), so its checked high-voltage layout stays, and Freerouting only routes the boost. So keep the first board's folder: this one is generated from it. The unicorn on the silkscreen is [tools/unicorn.py](tools/unicorn.py).

![Placement and connections](tube-board-74a-placement.png)

What to hand-fit and order besides the assembled board: [fab/tube-board-74a-order.md](fab/tube-board-74a-order.md).
