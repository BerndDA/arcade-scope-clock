# Tube board

**This board carries up to about 750 V.** Measure only with the power off and the capacitors discharged.

The DG7-32 CRT driver. It replaces the oscilloscope and reads the same 2×5 interface (X, Y, BLANK, SYNC) from the circle generator's J6, so the controller and the circle generator don't change. Background and the reasons behind it: "Later: the raw tube board" in [../../scope-clock-design.md](../../scope-clock-design.md).

**Status:** routed, 2 layers, 128 × 88 mm, fab files in [fab/](fab/) (JLCPCB places 121 parts, the rest is in [fab/tube-board-order.md](fab/tube-board-order.md)). Not built yet: build it once the clock runs reliably on the scope.

The circuit as data, with every value and the reason for it: [tools/design.py](tools/design.py). Placement, the HV areas and the isolation slot between the opto's sides: [tools/placement.py](tools/placement.py).

## What's on the board

| Block | Parts | Notes |
| --- | --- | --- |
| Power in | USB-C, CH224D PD trigger for 15 V, polyfuse, TVS | A second port of the same PD charger; J5 is the power switch (jumper, or one pole of the case's switch) |
| HT, about +251 V | MC34063 boost with an external 600 V MOSFET | Deflection amplifiers; HT/2 (about 125 V) is the final anode (g2, g4) and the plates' centre |
| Cathode and grid | Three-stage negative charge pump from the MOSFET drain | Cathode about −490 V (about 615 V anode to cathode), grid rail 120 V below it, focus trimmer RV2 |
| Cathode side | EVISUN B1509S-3WR2 isolated module (1500 V), TPS54202H buck, HT7550 | Heater 6.1 V / 0.3 A and +5 V, all at cathode potential |
| Blanking | 6N137 opto, MMBTA92 driver, complementary emitter follower | No BLANK signal = beam off; RV1 sets the brightness |
| Deflection | Long-tailed pairs of PZTA42 (300 V), OPA1678 per axis | Gain 50 (X) and 33 (Y): about 60 × 55 mm picture. No trimmers: size and centre are calibrated in firmware |
| Tube | J3 (cathode group), J4 (deflection group), JST XH 5 | Wires from the Duodecal socket on the tube, through the case's grommet |

## Before ordering and building

- Check which tube you have: the DG7-32/01 has more sensitive D1 plates.
- Verify the Duodecal pinout on your socket against `design.py` (D1 = Y, D2 = X; swap a pair's wires to mirror an axis).
- Use HV wire rated for at least 1 kV from the socket to J3/J4; the two groups differ by about 600 V.
