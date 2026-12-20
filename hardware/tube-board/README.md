# Tube board

**This board carries up to about 750 V.** Measure only with the power off and the capacitors discharged.

The DG7-32 CRT driver. It replaces the oscilloscope and reads the same 2×5 interface (X, Y, BLANK, SYNC) from the circle generator's J6, so the controller and the circle generator don't change. Background and the reasons behind it: "Later: the raw tube board" in [../../scope-clock-design.md](../../scope-clock-design.md).

**Status:** routed, 2 layers, 128 × 88 mm, fab files in [fab/](fab/) (JLCPCB places 122 parts, the rest is in [fab/tube-board-order.md](fab/tube-board-order.md)). Not built yet: build it once the clock runs reliably on the scope.

The circuit as data, with every value and the reason for it: [tools/design.py](tools/design.py). Placement, the HV areas and the isolation slot between the opto's sides: [tools/placement.py](tools/placement.py).

## What's on the board

| Block | Parts | Notes |
| --- | --- | --- |
| Power in | USB-C, CH224D PD trigger for 15 V, polyfuse, TVS | A second port of the same PD charger; J5 is the power switch (jumper, or one pole of the case's switch) |
| HT, about +251 V | MC34063 boost with an external 600 V MOSFET | Deflection amplifiers; HT/2 (about 125 V) is the final anode (g2, g4) and the plates' centre |
| Cathode and grid | Three-stage negative charge pump from the MOSFET drain | Cathode about −490 V (about 615 V anode to cathode), grid rail 120 V below it (zener D10, fed from N3 through R19 + R67, ~0.75 mA), focus trimmer RV2 |
| Cathode side | EVISUN B1509S-3WR2 isolated module (1500 V), TPS54202H buck, HT7550 | Heater 6.1 V / 0.3 A and +5 V, all at cathode potential |
| Blanking | 6N137 opto, MMBTA92 driver, complementary emitter follower | No BLANK signal = beam off; RV1 (200k) sets the brightness: grid −5 to −60 V. Off edge ~1.3 µs, on edge ~0.5 µs. The DG7-74A board's faster push-pull driver and this board's off level: [#12](https://github.com/BerndDA/arcade-scope-clock/issues/12) |
| Deflection | Long-tailed pairs of PZTA42 (300 V), OPA1678 per axis | Gain 50 (X) and 33 (Y): about 60 × 55 mm picture. No trimmers: size and centre are calibrated in firmware |
| Tube | J3 (cathode group), J4 (deflection group), JST XH 5 | Wires from the Duodecal socket on the tube, through the case's grommet |

## Planned: brightness over I2C

The clock sets the overall brightness over I2C (an isolator across the slot, a DAC at cathode potential, a current source), with RV1 kept as the hard maximum: [i2c-brightness.md](i2c-brightness.md). Built into the DG7-74A board; not in this board's `design.py`.

## Grid rail fix (rev 0.2)

The first layout fed the grid rail G_NEG from N3 through a single 1M (~150 µA), while the blanking divider (2 × 100k in parallel from DRV) drew ~2.4 mA from it with the beam on. G_NEG then sat only ~15 V below the cathode instead of 120 V, so "beam off" never reached cut-off. Now, as on the DG7-74A board:

- R27 + R28 are in series (200k, DRV – DRV_M – G_NEG): at most ~0.57 mA from the rail.
- The feed is R19 + R67, 2 × 100k (G_NEG – GN_M – N3): ~0.75 mA, so the zener keeps regulating.
- R26 18k and RV1 200k (×4) keep the same grid range: DRV = 4.9 V − 124.9 V × (R26 + RV1) / (R26 + RV1 + 200k) = −5.4 V (brightest) to −60 V.
- Cost: ~0.6 mA more from N3 (~0.45 W more from HT), and the beam turns off in ~1.3 µs instead of ~0.3 µs.

## Before ordering and building

Open: [#10](https://github.com/BerndDA/arcade-scope-clock/issues/10).

- Check which tube you have: the DG7-32/01 has more sensitive D1 plates.
- Verify the Duodecal pinout on your socket against `design.py` (D1 = Y, D2 = X; swap a pair's wires to mirror an axis).
- Use HV wire rated for at least 1 kV from the socket to J3/J4; the two groups differ by about 600 V.
