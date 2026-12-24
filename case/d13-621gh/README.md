# Case for the Telefunken D13-621GH

The [case](../README.md) with `TUBE = "D13-621GH"`, derived from the [DG7-74A's](../dg7-74a/README.md); laser files in [export/](export/), how to order them in [ORDERING.md](../ORDERING.md). Base outside **260 × 370 × 56 mm**, 199 mm high with the tube.

> **Drawn from the datasheet: nothing is built or measured.** Before ordering, measure the tube (face, neck, the band at the neck's end, face to neck) and the socket, set the `TUBE_*` and `SOCKET_*` values in [the .scad](../arcade_scope_clock_case.scad) and export again.

![The case, front](acrylic-case.png)
![Top plate off](acrylic-case-inside.png)
![The right side: USB and SID](acrylic-case-right.png)

**The tube** (Telefunken's sheet, March 1980): face 133 ± 2 mm, front cylinder 60 ± 5 mm, face to neck 177 ± 5 mm, neck 51 ± 1 mm, 317 ± 3 mm long without the pins, about 700 g, no contact on the bulb. The case is drawn for the maxima. Two values are not from the sheet's figures: the protective band round the neck's last 30 mm is about 61 mm across in the drawing (`TUBE_BAND_D`), and the socket is assumed 52 mm across and 20 mm long.

What is different from the DG7-74A's case:

- **41 mm wider, 15 mm deeper, 51 mm higher.** The width is for the proportions (the face takes 52 % of it) and makes room for the speaker. The tube lies 8 mm above the top plate instead of 14 (`SADDLE_LIFT`), which keeps the rear saddle and the cap lower.
- **The boards are turned round** (`PLACE_D13` in [case_layout.py](../tools/case_layout.py)). The circle generator, the power board and the [tube board](../../hardware/tube-board-d13-621gh/) are at the left wall, the controller and the SID board at the right one. So the circle generator's output faces the tube board's input: their ribbon is about 15 cm instead of 31, and the analog signals stay on the left, away from the controller.
- **Openings**: X, Y, Z, 5 V and 15 V on the left, USB and SID on the right. On the front, the encoder is on the right, near the controller, the power switch on the left with the LED left of it.
- **The speaker** is in the right rear corner, beside the tube board.
- **High voltage and the back wall.** The tube board's high-voltage ladder (up to about 1.6 kV) lies in the middle of its back edge, 9 mm behind the wall. The case's screws are steel and their heads can be touched, so the wall has no screw in the middle (`TS_X`): the two at ±90 mm stay 16 mm or more from any high voltage. Nor are there vent slots there (`VENT_NONE`), only seven on each side. Eleven more are in each side wall instead, beside the tube board (`VENT_SIDE`), where only its low-voltage edge is near.
- **The HV cap is 84 mm wide and 118 mm high** (60 × 86). Its neck hole is 67 mm, to pass over the band, which it then holds with 3 mm all round, less the edge trim.
- **Saddles**: the front one on the rim, 20 mm behind the face, 163 mm wide; the rear one on the neck, 60 mm behind the funnel. O-ring 130 × 4 mm, stretched by a third like the others'.
- **A support under the top plate** (`SUP`, `support_2d`): a black bridge on the floor, 120 mm wide, just in front of the rear saddle and the tube board. The rear saddle stands in the middle of the 3 mm plate, which would sag about 0.8 mm under the 0.7 kg tube, twice that over the years (calculated, not measured). The front saddle needs none, it stands 9 mm behind the front wall. The bridge's two tabs are glued into the floor; on its top goes a strip of the saddles' 2 mm felt, so the plate lifts off. The cable to J7 passes through its opening, a flat arch (a part circle, 86 mm wide and 36 mm high). It fits beside the front saddle on the black sheet, which stays the same size.
- **The grommet** is 16 mm: eleven wires go through it, to J3 and J6 (up to −1375 V) and J4.
- **Room for three more switches in the right wall**, all the way at the back, under the speaker: the last vent slots have a 6.4 mm hole each, every second one (`SW_RIGHT_Y`), 16 mm apart, for the same M6 miniature toggles as the power switch. The holes sit near the slots' lower ends, so a body 13 mm high ends 1.5 mm below the speaker's magnet: take no higher one. No board is behind them, and the tube board's high-voltage edge is about 40 mm from their lugs. Put heat-shrink on the lugs all the same. Empty, they are vents like the others. The back wall has none, unlike the DG7-74A's: the high voltage is there.
- No a2 lead.
- **Telefunken's shield** (141 mm across, 286 mm long) doesn't fit the saddles as drawn.

Wires, straight from plug to plug (cut them longer):

| From | To | About |
| --- | --- | --- |
| Circle generator J6 | Tube board J2, 10-way ribbon | 15 cm |
| Controller J1 | Circle generator J2, 20-way ribbon | 9 cm |
| Controller J4 | SID board J1, 16-way ribbon | 11 cm |
| Controller J3 | Tube board J7, brightness | 18 cm |
| Power board J2 | Circle generator J1 | 16 cm |
| Power board J2 | SID board J2 | 17 cm |
| Power switch | Power board J3 | 19 cm |
| Power switch | Tube board J5 | 36 cm |
| Speaker | SID board J4 | 20 cm |

3D models: [acrylic-case.glb](acrylic-case.glb) ([in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/d13-621gh/acrylic-case.glb)) and the case alone, [acrylic-case-only.glb](acrylic-case-only.glb) ([in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/d13-621gh/acrylic-case-only.glb)). `TUBE=D13-621GH case/tools/render_case.sh [glb]` makes them.
