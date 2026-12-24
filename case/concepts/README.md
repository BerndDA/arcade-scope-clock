# How the layout was chosen

The design history: the concepts the [case](../README.md) grew from. Where the two differ (for example the concepts' 3D-printed base), the case is current.

![Three rough layouts](layout-concepts.png)

Rough blocks, not a design: real board sizes, a generic 3-inch CRT (76 mm face, about 200 mm long), the tube board guessed at 120 × 90 mm. Green = circle generator, red = tube board (HV), blue = controller, orange = power.

- **A, all in one clear box** (about 190 × 235 × 200 mm): the tube lies at the top, the boards flat below it, the tube board upright behind the socket. Compact, HV fully enclosed.
- **B, tube on top, boards in a base** (about 230 × 200 × 165 mm): the tube on clear saddles above a low base with the boards on two levels, a clear cap over the socket. The tube is the showpiece. Chosen, in its long variant (below).
- **C, scope style** (about 260 × 235 × 140 mm): the tube on the left, the boards on edge in a card cage on the right. Low and serviceable, but the widest.

For every option: the tube board sits at the socket end (short deflection leads, HV in one corner), the power board's inductors stay away from the neck (or a mu-metal shield goes around it), and the final sizes follow the tube that gets chosen.

`../tools/layout_concepts.py` makes the picture (Blender, a few seconds).

## Concept B in more detail

![Concept B, front](concept-b.png)
![Concept B, top plate off](concept-b-inside.png)

The controller, circle generator and power board are the real KiCad models. They sit as in the system model: the controller left of the circle generator, the power board behind it. With that layout everything fits on one level, so the base is only 55 mm high instead of two levels. Overall about 250 × 220 × 145 mm, with the tube face standing 22 mm out past the front.

- **Base**: 3D-printed in the concept (the case now defaults to laser-cut black acrylic), with a clear acrylic top plate so the boards show. Brass standoffs, rubber feet.
- **Front**: the encoder (on its cable to controller J2), a power LED, the name.
- **Sides**: the X/Y/Z BNCs come straight off the circle generator through the right wall, so an external scope still works. Both USB-C inputs (5 V power board, 15 V tube board) go through the back wall.
- **Tube board** (the routed board, 128 × 88 mm, in the long variant; still a stand-in in the wide one): it lies behind the circle generator, turned 90°, under the tube's socket, its own USB-C (15 V PD) through the back wall. It is fed from the circle generator's J6 by a 10-way ribbon, the same 2×5 interface the scope would use; the socket wires come down through the grommet to its J3 and J4.
- **Tube**: on two saddles with felt lining and an O-ring over the funnel at the front one. The socket wires drop through a grommet straight to the tube board. A clear cap with an HV label covers the socket end.

## Concept B, long: the tube along the case

![Concept B long, front](concept-b-long.png)
![Concept B long, top plate off](concept-b-long-inside.png)

The same parts in a narrow, deep base, so the tube runs along the long side. Overall about 216 × 253 × 145 mm, with the tube face standing 6 mm out past the front. That is 34 mm narrower and 33 mm deeper than the wide version. The table area is almost the same, but the tube now covers most of the base's length, so it looks more like one object.

- The controller is turned 90° (clockwise, seen from above) so it fits beside the circle generator. Its J1 is then at the front, close to the circle generator's J2, and the 20-way ribbon twists a quarter turn between them. The Pico's micro-USB is about 4 mm inside the left wall, so a hole there lets you flash firmware without opening the case. The Pico W's antenna end then points to the middle of the case, next to the circle generator and under the tube's funnel. Check the gamepad's range there; turned the other way round (90° counter-clockwise), the antenna sits at the left wall instead, but the USB faces the circle generator.
- The power board sits beside the tube board, turned 90° too, its USB-C 5 V also through the back wall.
- The tube board lies behind the circle generator, turned 90° clockwise: USB-C 15 V at the back wall, the tube connectors J3 and J4 below the grommet, the 2×5 input towards the circle generator.
- The SID sound board (optional, [../../hardware/sid/](../../hardware/sid/README.md)) lies behind the controller, turned 180°: its line out and USB-C go through the left wall. A 16-way ribbon comes from the controller's J4. Its 40 mm speaker hangs under the top plate in the left rear corner, beside the power board, cone up and magnet down, about 13 cm from the electron gun.
- Encoder, LED and name on the front, BNCs on the right, the Pico's USB on the left, both USB-C inputs at the back.

3D model: [concept-b-long.glb](concept-b-long.glb). Open it [in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/concepts/concept-b-long.glb) (GitHub Pages), or offline: drop it on [../../hardware/pcb-viewer.html](../../hardware/pcb-viewer.html). Every part and every cable is its own row in the part list, so you can hide the top plate, the HV cap or the tube and follow each cable. Clear parts are drawn half-transparent there, not as glass.

`../tools/concept_b.sh` exports the board models and renders all four pictures (Blender Cycles, about a minute per variant). `VARIANT=wide` or `VARIANT=long` renders one variant, and `SAMPLES=64` gives a quick look. `../tools/concept_b.sh glb` writes the GLB (a few seconds).
