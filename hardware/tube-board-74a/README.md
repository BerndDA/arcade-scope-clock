# Tube board for the DG7-74A

**This board carries up to about 760 V, and about 1500 V between its positive and negative rails.** Measure only with the power off and the capacitors discharged.

The driver for the Telefunken DG7-74A (3", post-deflection acceleration), next to the DG7-32 board in [../tube-board/](../tube-board/), which stays unchanged. It is a copy of that board with the changes the DG7-74A needs. Like that board, it reads the 2×5 interface (X, Y, BLANK, SYNC) from the circle generator's J6. The case for it is the DG7-74A variant in [../../case/](../../case/).

**Status:** routed again after a review (new grid-rail feed, J3 a JST VH, IPC-2221B B2 clearance rules for every pair of high-voltage nets): 2 layers, still 158 × 88 mm, DRC clean with refilled pours and matching the schematic (five silkscreen warnings at the board edge and the slot). Fab files are in [fab/](fab/): JLCPCB places 143 parts, and the rest is in [fab/tube-board-74a-order.md](fab/tube-board-74a-order.md). Before ordering, see "Before ordering" below. Not built yet.

The circuit as data, with every value and the reason for it: [tools/design.py](tools/design.py). Placement, the HV areas and the isolation slot: [tools/placement.py](tools/placement.py).

![The board, top](tube-board-74a-top.png)

## Layout

The DG7-32 board's layout with a 30 mm wide band added for a2, between the HT boost and the negative pumps:

- **Top:** the two positive pump stages (H500, H750) and their bleeders.
- **Bottom:** the a2 output: the zener, the 4 × 100k, the filter capacitor and J6, the pad for the HV wire.
- **No ground pour** in the band.
- **The strip:** 8 mm without copper between the band and the negative pumps. SW_HT, the switch node that drives both pump blocks, crosses the strip on a track drawn in `placement.py`.

**Clearances.** `placement.py` lists every high-voltage net with its voltage to ground and writes a DRC rule for every pair of nets: the IPC-2221B spacing for external, uncoated conductors (B2). For example, 1.25 mm up to 300 V, 2.5 mm up to 500 V, 3.8 mm at 760 V and 5.1 mm at 1020 V. The switch node and the pump nodes ride on the same square wave, so they're compared at the same instant. Only pads within one part rated for the voltage (the HV capacitors, diodes, transistors, resistor chains, connectors and the isolated module) are exempt from each other. The GND and K pours keep the same spacing.

![Placement and connections](tube-board-74a-placement.png)

## What differs from the DG7-32 board

| Block | Change | Why |
| --- | --- | --- |
| a2 (post-deflection anode) | Two positive pump stages on HT (about +750 V), then a 120 V zener, 4 × 100k and 100 nF: about +630 V on J6, a soldered HV wire to the bulb's side contact | The zener keeps a2 / a1 at about 1.82; the limit is 2. The filter keeps switching ripple off a2, so the picture size doesn't breathe |
| Deflection | Gain resistors 3.9k (X) and 6.8k (Y): gains 25.6 and 14.7 | The firmware's ±1 (±2.5 V) becomes about 77 × 75 mm, larger than the 68 mm screen, so the beam can reach all of it. The firmware shrinks the picture to fit and cuts it at the round edge |
| Brightness | R26 10k, a 200k trimmer, 200k (2 × 100k) to the grid rail: grid −1.0 V (brightest) to −59 V | Cut-off is −31 to −44 V here; g1 must never go above 0 V |
| Grid rail | Fed from N3 through 2 × 100k (~0.75 mA) instead of 1M | The DG7-32 board's 1M gives 150 µA, but its 50k pull-down draws 2.4 mA while the beam is on, so the rail rises to ~15 V below the cathode and doesn't blank. Here the pull-down takes at most 0.6 mA. Blanking falls to cut-off in ~1.3 µs |
| Tube wiring | J3 (JST VH, 3.96 mm): g1, k, h, h/k, g3; J4 (JST XH, 2.5 mm): D3, D4 (Y), a1, D1, D2 (X); J6: a2 | Different connector series, so the plugs can't be swapped. On J3, g1 and g3 sit at the ends, with the cathode pins between them. DG7-74A pins: 1 f, 2 g1, 3 k, 4 g3, 6/7 D1/D2, 8 a1, 9/10 D3/D4, 12 f |

Why the deflection gain is that high: the firmware draws from −1 to +1, and the gain decides how many millimetres that becomes. The firmware can shrink the picture but not enlarge it, so ±1 has to cover the whole screen, even on a less sensitive tube. In option C, the firmware's round edge (`SCOPE_TUBE_R`) is about 0.9 instead of the DG7-32's 1.3.

![From firmware coordinates to the screen: three choices of deflection gain](deflection-gain.png)

Everything else (power in, HT +251 V, cathode −490 V, heater, focus) is the DG7-32 board's. The DG7-32 board has the same grid-rail fault and needs the same fix before it's built.

## The tube's limits

From Telefunken's export data sheet for the same tube, the [3ARP1](https://frank.pocnet.net/sheets/201/3/3ARP1.pdf) (1959). These are design-centre maximum values:

| Limit | Max | This board |
| --- | --- | --- |
| a2 to cathode | 2000 V | about 1120 V |
| a1 to cathode | 1000 V | about 615 V |
| a2 / a1 | 2 | about 1.82 (1.80 to 1.85 with the zener's spread; see below) |
| Focus g3 | 500 V | 0 to 163 V |
| Grid g1 | −250 to 0 V | −1.0 to −120 V |
| Heater to cathode | 180 V | 0 V (tied) |
| a1 to any deflection plate | 500 V | ±32 V (X), ±19 V (Y) |
| Heater | 6.3 V, 0.3 A | 6.1 V |

`design.py` explains each value.

**a2 / a1, worst case.** The margin below 2 is (V<sub>Z</sub> − ΔN + ΔP) / U<sub>a1</sub>. V<sub>Z</sub> is D15's drop. ΔN and ΔP are how far the negative and positive pumps fall short of their ideal voltages. D15 is specified at 5 mA (114–127 V) but runs at ~0.13 mA, a few per cent lower; even 96 V gives 1.84. The pumps' shortfalls are a few volts each, so the ratio only reaches 2 if D15 shorts (then exactly 2.0). At power-on a2 is the slowest rail, so the ratio rises to its final value from below. At switch-off HT falls first. If C34 then holds a2 up longer than the cathode supply holds K, the ratio passes 2. The beam is cut off by then, but this hasn't been measured. Check it at the first switch-off: K, a1 and a2 on a scope through HV probes.

## Before ordering and building

- The 3ARP1 sheet has pin 6 = D1 and 7 = D2; the DG7-74A sheet has them the other way round. This only mirrors X: check it on the tube, and swap the X pair's wires if needed.
- On the board, keep at least 8 mm between the +750 V rail and the −760 V rail. Every other pair is checked by the DRC rules (see Clearances).
- Have the high-voltage layout reviewed by someone else before ordering. The DRC checks copper clearance on the board, not the harness or the assembled tube socket.
- Measure a2 / a1 at the first switch-off (see above).
- From the socket to J3 and J4, use HV wire rated for at least 1 kV. For a2, use 3 mm silicone wire rated for 3 kV or more.
