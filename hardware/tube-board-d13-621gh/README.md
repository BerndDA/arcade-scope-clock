# Tube board for the Telefunken D13-621GH (v0.1)

**This board carries up to about 1650 V (1750 V while it starts), at currents that can kill.** Measure only with the power off and the capacitors discharged: 10 s after switch-off, and check.

The driver for a D13-621GH, a 13 cm oscilloscope tube with a flat face. It is the [7VP1 board](../tube-board-7vp1/), changed only where this tube needs it: same outline, holes, high-voltage ladder, isolation, blanking and monitor. Those are explained in [its README](../tube-board-7vp1/README.md); here is what differs.

**Status:** schematic, simulations and a routed PCB (no DRC errors, no open connections). `fab/` is a first export, good for a quote; the part rotations aren't checked in JLCPCB's preview. Nothing built or measured. Open points: [OPEN.md](OPEN.md).

![Schematic](tube-board-d13-621gh.png)

## The tube

From [Telefunken's data sheet](https://frank.pocnet.net/sheets/151/d/D13-621GH.pdf) (March 1980). It gives its values at 2000 V. This board runs the tube at 1500 V, where voltages and deflection factors are 0.75 times as large.

| | Sheet, 2000 V | At 1500 V | This board |
| --- | --- | --- | --- |
| ACC to cathode | 2000 V | | 1500 V (1585 V at most) |
| Focus, above the cathode | 340–500 V | 255–375 V | 200–400 V |
| Grid g1, cut-off | −45 to −75 V | −34 to −56 V | −32 to −62 V lit, −118 V dark |
| Grid, limits | −200 to −3 V, 30 V above cut-off | the same | see [Brightness](#brightness-r79-sets-the-ceiling) |
| Astigmatism, against the plates' mean | ±40 V | ±30 V | ±50 V (RV3) |
| Deflection Y (D3–D4) | 11.3–13.7 V/cm | 8.5–10.3 V/cm | ±57 V |
| Deflection X (D1–D2) | 20–25 V/cm | 15–18.8 V/cm | ±101 V |
| Useful scan | 80 mm (Y) × 100 mm (X) | | see [Picture size](#picture-size) |
| Spot without deflection | within 6 mm of the centre | | centring about ±8 mm (RV4, RV5) |
| ACC to any plate | 750 V at most | | about 240 V |
| Heater | 6.3 V, about 0.3 A | | 6.1 V, at cathode potential |

**Why 1500 V and not 2000 V.** At 1500 V the 7VP1's ladder, clearances and isolators fit as they are. 2000 V would take nine ladder stages, about 10.5 mm in place of 8 mm at the barrier, and isolators for more than the ISO7710DW's 2121 V DC. The price is a dimmer and slightly wider trace. The sheet gives no lower limit for the voltage, but no data at 1500 V either.

## What differs from the 7VP1 board

| Block | Change | Why |
| --- | --- | --- |
| Astigmatism | Its own output, AST: RV3 → Q29 (emitter follower) → R159, C81 → J4 | A separate electrode on this tube. The sheet asks for a source of low resistance; RV3 alone has ~50 kΩ |
| ACC | R99, R100 now 100k: a fixed 126 V, HT / 2. Size 2010, 0.16 W each: 48 K above the air | On the 7VP1 this was the ultor, moved by RV3. Here ACC stays at the plates' mean, as the sheet has it |
| Deflection | R43 2.4k (gain 40), R58 4.3k (gain 23), were 1.2k and 1.5k | A more sensitive tube. The plate loads stay: they set the plates' 126 V at rest |
| Focus | From ladder stage 4 and the cathode: R30, RV2, R31 + R155 | A lower focus voltage |
| Brightness, dimmest | R156 in series with R84: 2 × 620k | A deeper cut-off. Two, because one 0603 would carry 67 of its 75 V |
| Brightness, ceiling | R79 82k, was 47k | At most 30 V above the cut-off, wherever RV1 stands: [Brightness](#brightness-r79-sets-the-ceiling) |
| Followers and sinks | Q19–Q22, Q24–Q27: PZTA42 (SOT-223) on cooling copper, were MMBTA42 (SOT-23) | [Heat](#pcb): 64 K in place of 93 K above the air |
| J4 | 6 pins (was 5) | AST |
| Heater | Nothing | 0.3 A in place of 0.6 A: PS1 has 6 W and gives 2.3 W. Smaller ones were checked, none is better: [OPEN.md](OPEN.md) |

## Connections

| Connector | Pin | Net | Tube pin (14-25 DIN 44438) |
| --- | --- | --- | --- |
| **J3** JST VH, about −1375 V | 1 | G1_OUT | 3 (g1) |
| | 2 | K | 4 (k) |
| | 3 | HTR | 1 (heater) |
| | 4 | K | 2 (heater) |
| **J6** solder pad, about −1070 V | 1 | G3_OUT | 5 (focus) |
| **J4** JST XH, about +40 to +210 V | 1, 2 | PLATE_Y1, PLATE_Y2 | 11 (D3), 13 (D4) |
| | 3 | ACC | 10 |
| | 4 | AST | 6 |
| | 5, 6 | PLATE_X1, PLATE_X2 | 8 (D1), 7 (D2) |

Tube pins 9, 12 and 14 aren't labelled in the sheet: leave them free. J1, J2, J5 and J7 are as on the [DG7-74A board](../tube-board-74a/README.md#connections). J4 is not compatible with the 7VP1 board's.

### Picture size

±2.5 V at J2 moves the spot 60 mm from the centre on a middling tube, 54 mm on the least sensitive one, the same in X and Y, so circles stay round. The sheet guarantees only ±40 mm in Y and ±50 mm in X: a round clock face can be 80 mm across for certain. That is about ±1.7 V on a middling tube, set in the firmware. The glass shows at least 115 mm.

### Brightness: R79 sets the ceiling

The sheet allows the grid at most 30 V above the cut-off, and 0.3 W (cathode current × ACC voltage, so 0.2 mA). For the deepest cut-off, −56 V, g1 must stay below −26 V. R79 sees to that, not RV1. g1 with the DAC at 0 V (brightest), from `blank_spice.py --trim`; "worst" has the grid rail's zener 6 V low, V5K 3 % high and the resistors 1 % off, all the bad way:

| R79 | RV1 at 0: typical | RV1 at 0: worst | RV1 at 25k | RV1 at 50k | Within 30 V for cut-offs down to |
| --- | --- | --- | --- | --- | --- |
| 47k (until now) | −10 V | −3.5 V | −28 V | −37 V | −33 V |
| 56k | −18 V | −12 V | −32 V | −39 V | −42 V |
| 62k | −22 V | −16 V | −34 V | −40 V | −46 V |
| 75k | −29 V | −23.5 V | −37 V | −42 V | −53 V |
| **82k** | **−32 V** | **−26.6 V** | **−39 V** | **−43 V** | **−56 V: every tube** |

The dimmest level stays at −61 V. RV1 may stand anywhere now; it only lowers the ceiling further.

**The price: a tube with a shallow cut-off is dim with 82k**, and one that cuts off at −34 V shows almost nothing. No fixed value suits both ends of the sheet's range. So measure the tube first, with 82k and RV1 at 0: turn the brightness down (DAC up) until the picture just disappears, then read the cut-off from the DAC's output:

| Picture disappears at | Cut-off about | R79 |
| --- | --- | --- |
| below 1.5 V, or no picture at all | above −42 V | 56k |
| 1.5–2.1 V | −42 to −46 V | 62k |
| above 2.1 V | below −46 V | stays 82k |

No picture at all can also mean a fault: check focus, heater and the voltages before changing R79. R79 is at the cathode's −1375 V: change it only with the power off and the capacitors discharged.

## Simulations

All of these are models. The scripts are the 7VP1 board's, with this board's values, in [tools/](tools/).

**Boost and ladder** (`boost_spice.py`). Power left over at HT 252 V:

| | Left over | ACC to cathode |
| --- | --- | --- |
| Typical, 0.2 mA of cathode current (the tube's limit) | +3.1 W (+64 % of the load) | 1480 V |
| Every tolerance the bad way, L1 20 % low | +1.2 W (+23 %) | 1483 V |
| The same, HT set to 264 V | +0.6 W (+10 %) | 1553 V |

A little more load on HT than on the 7VP1 board, from ACC's divider and Q29. Start-up (`--start`): HT reaches 245 V in 48 ms, 80 ms with every tolerance the bad way, at most 259 V; L1 peaks at 1.9 A.

**Deflection** (`xy_spice.py`). Distortion 0.02 %, lag 2.5°, the same on both axes within 0.1°. A 41 mm jump is within 0.1 mm of its place after 2.3 µs, a 60 mm jump after 3.0 µs, both 0.14 µs later than on the HM 412 (assumed). That is with the board's own capacitances from the finished copper (`stray.py`, `--stray`): 2.1–2.2 pF at each collector, 3.5 pF at each follower's output with the sinks' cooling copper. With the least sensitive tube, HT at 240 V and the spot 6 mm off centre, the largest circle is still undistorted.

**Grid driver** (`blank_spice.py`). The beam comes on 0.15–0.21 µs late and goes off within 0.04 µs. The dimmest level, −62 V, is past the highest cut-off.

**Heater** (`heater_sim.py`). PS1 gives at most 2.5 W while it warms up, 2.8 W with C49 40 % low, then 2.3 W. Warm after ~12 s.

**Switch-off and hot restart** (`hv_sim.py`). The dark grid stays at least 2.1 times past the highest cut-off (2.7 on the 7VP1 board, whose tube cuts off earlier). Everything is below 60 V about 2 s after switch-off.

**When a supply fails** (`faildark_sim.py`), how long a still spot stays lit with BLANK high all the time:

| Fault | Typical | Tolerances the bad way |
| --- | --- | --- |
| 15 V gone, also every normal switch-off | 0.03 ms | 0.6 ms |
| +12 V regulator dead | none | 0.4 ms |
| Boost dead, HT shorted | none | none |

At power-on with the heater still hot, g1 is above the cut-off for 2.5 ms, before the grid rail is up (1.7 ms on the 7VP1 board).

## PCB

![Top](tube-board-d13-621gh-top.png)

190 × 128 mm, 2 layers, laid out like the 7VP1 board ([its README](../tube-board-7vp1/README.md#pcb)). New: the astigmatism follower between the boost and RV3, with its output on the back down to J4; the focus chain, one ladder cell further right.

- **Clearances on the finished copper** (`gaps.py`): all as IPC-2221B asks. 8.0 mm between ground and the cathode side, where 1.58 kV needs 7.9.
- **Heat** (`heat.py`, still air): 7.3 W in all. The deflection transistors stay at or below 64 K above the air, with the largest circle and with the spot held at the edge (before: 93 K). At 40 °C in the case that is 104 °C, of 150 °C allowed. The followers sit on an HT copper column on both sides of the board, tied together by vias; each sink has its own copper on top. The plate loads reach 58 K, 68 K with the spot held. The warmest part is now Q2, 82 K with 0.9 W assumed for it.
- **J7** (I2C for the brightness) is at the front edge, not beside the isolators: the cable from the controller is shorter and stays off the board, away from the cathode side.
- **Silkscreen:** the DG7-74A board's unicorn, and what the board taught, in the empty areas on the front (`ART` and `art()` in `placement.py`). None of it lies in the isolation gap or on the ladder.

![Placement and drawn tracks](tube-board-d13-621gh-placement.png)

## The tube in a case

The case is drawn from the sheet: [case/d13-621gh](../../case/d13-621gh/README.md). Its size and how the board sits in it:

| | Tube | Case, outside | Why |
| --- | --- | --- | --- |
| Width | 133 ± 2 mm face | **260 mm** | Proportions, and the speaker beside the board |
| Depth | at most 334.5 mm with pins, 320 mm without | **about 370 mm** (DG7-74A: 355) | Tube + 20 mm socket + 30 mm behind it for the wires |
| Height | 135 mm face, 51 ± 1 mm neck | **about 199 mm** | 56 mm base + 8 mm under the face + the face |

**The board fits.** It lies across the back under the socket, not turned, its USB-C to the left wall and its input J2 towards the front, facing the circle generator's output (15 cm of ribbon):

- Inside, the base is 250 mm wide: 57 mm stay free to the board's right, where the speaker hangs.
- 43 mm between it and the SID board, 123 mm between it and the circle generator. The power board (60 × 40 mm) sits in the second gap.
- The high-voltage ladder is at the back edge: the case's back wall has no floor screw and no vent slots there.
- PS1, the tallest part at 28 mm, has 37 mm under the top plate.
- With Telefunken's shield (141 mm across, 286 mm long) the case would get about 6 mm higher and need other saddles.

The socket's length is assumed (20 mm, as the DG7-74A's).
