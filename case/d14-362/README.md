# Case for the Philips D14-362

The [case](../README.md) with `TUBE = "D14-362"`: the first tube here with a rectangular face. It uses the [D13-621GH's](../d13-621gh/README.md) base unchanged; laser files in [export/](export/), how to order them in [ORDERING.md](../ORDERING.md). Base outside **260 × 370 × 56 mm**, 166 mm high with the tube and its mask.

> **Drawn from the data sheet: nothing is built or measured.** Before ordering, measure the tube and, if you keep the donor oscilloscope's magnetic shield, the shield (below). Set the `TUBE_*`, `RECT_*`, `SHIELD` and `SOCKET_*` values in [the .scad](../arcade_scope_clock_case.scad) and export again.

| With the mask | Without |
| --- | --- |
| ![The case, front, with the mask](acrylic-case.png) | ![The case, front, without the mask](acrylic-case-no-mask.png) |
| ![Top plate off, with the mask](acrylic-case-inside.png) | ![Top plate off, without the mask](acrylic-case-inside-no-mask.png) |
| ![The right side: USB and SID, with the mask](acrylic-case-right.png) | ![The right side: USB and SID, without the mask](acrylic-case-right-no-mask.png) |

[![The case opens and closes; a click plays the whole film](film.gif)](https://berndda.github.io/arcade-scope-clock/case/d14-362/film.mp4)

[The whole film](https://berndda.github.io/arcade-scope-clock/case/d14-362/film.mp4) (22 s, no sound): once around the clock, with a game and the clock face on the screen. `case/tools/film.sh` makes both.

**The tube** ([Philips' sheet](https://frank.pocnet.net/other/CRT_Heerlen/D14-362xx_D14362xx-93.pdf), October 1983): faceplate 118 × 98 ± 0.5 mm, corners R10; with the glass seam behind it, it passes an opening of 122 × 102 mm. Face to neck 178 ± 5 mm, neck 51 ± 1.5 mm, 308 ± 6 mm long without the pins, at most 333 mm with the socket, about 1 kg. The rotation coil is glued to the rear of the cone, at most 75 mm across and up to 171 mm behind the face. The case is drawn for the maxima.

Read off the sheet's drawing, not dimensioned there, so **measure these**: the seam ends 12 mm behind the face; the cone narrows in a straight line to about 84 mm round at 121 mm. At the front saddle that makes 116.4 × 97.9 mm. The socket is assumed 45 mm across.

What is different from the D13-621GH's case:

- **The base, the boards' places and all openings are the same.** The [tube board](../../hardware/tube-board-d14-362/) has the same outline, holes and connector places. The tube is 7 mm shorter with its socket; that room stays free behind the HV cap.
- **A flat front saddle.** Its cut-out is a rectangle with rounded corners, 20 mm behind the face, on the cone behind the glass seam. The upright sides keep the tube from rolling, so the screen stays level. Small errors of the picture are turned out with RV7 on the tube board, not by turning the tube. Put it in with y1 up (the sheet's Fig. 1). The felt goes on the bottom and both sides.
- **The rear saddle** is on the neck, 63 mm behind the coil's furthest rear end. The sheet forbids holding the tube by its socket or its base alone.
- **A mask in front of the face** (`BEZEL`), 124 × 104 mm with an opening of 102 × 82 mm. The sheet recommends one, because the glass seam shows through the faceplate. It is cut from the black sheet and lies flat on the glass, held on the faceplate's edge by thin double-sided tape (0.2 mm). The picture is on the inner side of the faceplate, so it still sits a glass thickness (about 6 mm in the sheet's drawing) behind the mask. **The mask is optional**: leave the part out, or export with `BEZEL = false`. In the 3D models it is a part of its own, "Mask (optional)" in the part list.
- **The tube lies 18 mm lower** at its axis, since the face is only 98 mm high. The HV cap is 96 mm high instead of 118, its neck hole 58.5 mm.
- **The rotation coil's leads go through the rear saddle.** They run back under the neck, through a 6.5 mm hole in the saddle (`COIL_LEAD`), and right behind it down an 8 mm hole with a grommet in the top plate (`COIL_HOLE`), in front of the HV cap, to J8. So they can't be seen from the front, and with a small cable tie on each side the saddle takes a pull, not the coil. They carry up to 15 V and stay away from the socket wires' high voltage. At least 35 cm of lead comes with the coil, about 20 cm are needed. A 2-pin Dupont housing passes both holes.
- **O-ring** 115 × 4 mm, stretched by a third like the others'. It presses on the cone's two upper corners.
- **The black sheet** is laid out differently: the mask lies beside the front and back walls, the rear saddle in its opening.

**The magnetic shield.** The donor oscilloscope's shield should stay on the tube, but its size isn't known, so **the saddles are drawn for the bare tube**. If the shield sits evenly round cone and neck, set `SHIELD` to what it adds on each side (gap and sheet): both saddles and the cap's hole grow, and the tube lies that much higher. Up to 7 mm the black sheet still has room (an assert says so beyond that); checked without collisions at 5 mm. A shield of another shape needs its own saddles. The O-ring gets longer with it too.

Checked in OpenSCAD: tube and coil at their maximum sizes touch neither saddles, plate, cap nor base.

Wires as in the [D13-621GH's case](../d13-621gh/README.md) (its table), and the coil's two to J8.

3D models: [acrylic-case.glb](acrylic-case.glb) ([in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/d14-362/acrylic-case.glb)) and the case alone, [acrylic-case-only.glb](acrylic-case-only.glb) ([in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/d14-362/acrylic-case-only.glb)). `TUBE=D14-362 case/tools/render_case.sh [glb]` makes them.
