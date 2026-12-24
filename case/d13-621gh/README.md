# Case for the Telefunken D13-621GH

The [case](../README.md) with `TUBE = "D13-621GH"`, derived from the [DG7-74A's](../dg7-74a/README.md); laser files in [export/](export/), how to order them in [ORDERING.md](../ORDERING.md). Base outside **220 × 370 × 56 mm**, 199 mm high with the tube.

> **Drawn from the datasheet: nothing is built or measured.** Before ordering, measure the tube (face, neck, the band at the neck's end, face to neck) and the socket, set the `TUBE_*` and `SOCKET_*` values in [the .scad](../arcade_scope_clock_case.scad) and export again.

![The case, front](acrylic-case.png)
![Top plate off](acrylic-case-inside.png)
![The right side](acrylic-case-right.png)

**The tube** (Telefunken's sheet, March 1980): face 133 ± 2 mm, front cylinder 60 ± 5 mm, face to neck 177 ± 5 mm, neck 51 ± 1 mm, 317 ± 3 mm long without the pins, about 700 g, no contact on the bulb. The case is drawn for the maxima. Two values are not from the sheet's figures: the protective band round the neck's last 30 mm is about 61 mm across in the drawing (`TUBE_BAND_D`), and the socket is assumed 52 mm across and 20 mm long.

What is different from the DG7-74A's case:

- **15 mm deeper, 51 mm higher.** The tube lies 8 mm above the top plate instead of 14 (`SADDLE_LIFT`), which keeps the rear saddle and the cap lower. The front boards, with their openings in the side walls, move forward with the front wall.
- **The tube board** ([tube-board-d13-621gh](../../hardware/tube-board-d13-621gh/), 190 × 128 mm) covers the whole back, its USB-C (15 V) through the right wall. The power board sits in front of it, its 5 V 47 mm in front of the 15 V.
- **The speaker** hangs between the SID board and the tube board, over neither, 1 mm from each in plan. It is about 13 cm from the tube's axis there, beside the front end of the neck. Its magnet may shift the picture a little; if so, move it or fit Telefunken's shield.
- **The left screw in the back wall is in the corner** (x = −96 instead of −77, `TS_X`). The case's screws are steel and their heads can be touched. At −77 the nut would sit under copper at the cathode's −1375 V, 2.3 mm beside it and about 6 mm below; now it is at least 13 mm away.
- **No vent slots in front of that copper** (`VENT_NONE`), which lies at the board's back edge, 3 mm behind the wall. 13 of the 22 slots are left.
- **The HV cap is 84 mm wide and 118 mm high** (60 × 86). Its neck hole is 67 mm, to pass over the band, which it then holds with 3 mm all round, less the edge trim.
- **Saddles**: the front one on the rim, 20 mm behind the face, 163 mm wide; the rear one on the neck, 60 mm behind the funnel. O-ring 130 × 4 mm, stretched by a third like the others'.
- **The grommet** is 16 mm: eleven wires go through it, to J3 and J6 (up to −1375 V) and J4.
- No a2 lead, and no places for more switches in the back wall.
- **Telefunken's shield** (141 mm across, 286 mm long) doesn't fit the saddles as drawn.

Wires, plug to plug (cut them longer): 10-way ribbon from the circle generator about 31 cm (cut 42), brightness cable from the controller's J3 to the tube board's J7 about 27 cm, power switch to the power board's J3 about 19 cm and to the tube board's J5 about 24 cm.

3D models: [acrylic-case.glb](acrylic-case.glb) ([in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/d13-621gh/acrylic-case.glb)) and the case alone, [acrylic-case-only.glb](acrylic-case-only.glb) ([in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/d13-621gh/acrylic-case-only.glb)). `TUBE=D13-621GH case/tools/render_case.sh [glb]` makes them.
