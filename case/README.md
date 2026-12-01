# Case

The case follows **concept B long** (below): the CRT on two clear saddles on top of a low base that holds all four boards under a clear top plate, with a clear cap over the tube's socket end.

![Case assembly](export/assembly.png)

**The tube is a Philips/Valvo DG7-32** (7 cm round, green, low voltage: 500 V on the final anode; the most available small round tube in Europe, new old stock from German sellers). The `TUBE_*` values come from its datasheet: face 67–71 mm, neck max 38 mm, 159 mm long without the pins, Duodecal 12-pin base; the funnel length is read off the drawing. Measure the real tube before ordering the clear parts: the saddles, the cap and the grommet follow from these values.

Two kinds of base, set by `BASE_TYPE` in the .scad:
- **`"acrylic"` (default): glossy black acrylic, 5 mm, laser-cut.** Floor and four walls with finger joints at the corners, tabs into slots in the floor and in the top plate, glued with acrylic cement. The labels are laser-engraved (frosted grey on the gloss). The boards sit on M3 brass standoffs screwed through the floor; the top plate screws into glued corner blocks with tapped M3 holes. Outside 220 × 209 × 53 mm.
- **`"printed"`: one 3D print** (PETG or ASA, no supports) with printed posts and M3 heat-set inserts, a ledge and corner blocks for the plate, engraved labels and recesses for rubber feet. 216 × 209 × 55 mm, fits a 256 mm bed. See [export/assembly-printed.png](export/assembly-printed.png).

Both have the same openings: encoder (M7) and power LED on the front, X/Y/Z BNCs and the power board's USB-C 5 V on the right, the tube board's USB-C 15 V and the Pico's micro-USB (flashing without opening the case) on the left, vent slots at the back.

**How to order the acrylic parts: [ORDERING.md](ORDERING.md)** (shops in Europe, file conventions, what to check, the other hardware).

| File | What |
| --- | --- |
| [arcade_scope_clock_case.scad](arcade_scope_clock_case.scad) | The case, parametric. `-D 'part="..."'` picks a part; `"assembly"` (default) is the preview |
| [case_layout.scad](case_layout.scad) | Board positions, mounting holes and connector heights, generated from the KiCad boards by `tools/case_layout.py` (don't edit) |
| [tools/export_case.sh](tools/export_case.sh) | Regenerates the layout, then writes everything below into `export/` |
| [export/laser-black-5mm.svg](export/laser-black-5mm.svg) | Acrylic base, black 5 mm: red = cut, black = engrave (also as separate `-cut` / `-engrave` DXF and SVG) |
| [export/laser-clear-3mm.dxf](export/laser-clear-3mm.dxf) (.svg) | Top plate and the five HV cap panels, 3 mm clear acrylic |
| [export/laser-clear-6mm.dxf](export/laser-clear-6mm.dxf) (.svg) | The two tube saddles, 6 mm clear acrylic |
| [export/base-printed.stl](export/base-printed.stl) | The printed base instead of the acrylic one |

**The clear parts**: the saddles stand in slots in the top plate (tabs, glued); the front saddle has two slots for a hook-and-loop strap over the tube. The HV cap is a glued 5-panel box whose side tabs sit in slots in the plate; its front has the hole for the tube's neck (fit a rubber edge trim), and the socket wires go down through a grommet in the plate to the tube board. Put an HV warning sticker on the cap.

The tube board (128 × 88 mm) sits behind the controller at the left wall, its USB-C there; the power board is turned 180° behind the circle generator, its USB-C through the right wall. That keeps the base at 209 mm deep, the least the tube's socket cover allows. **Not decided yet**: the encoder and LED part numbers (hole sizes), the BNC bulkhead thread (`BNC_HOLE`; check the Amphenol datasheet) and the Pico's USB height (it sits in sockets; estimated).

## Layout concepts with the tube

![Three rough layouts](layout-concepts.png)

Rough blocks, not a design: real board sizes, a generic 3-inch CRT (76 mm face, about 200 mm long), the tube board guessed at 120 × 90 mm. Green = circle generator, red = tube board (HV), blue = controller, orange = power.

- **A, all in one clear box** (about 190 × 235 × 200 mm): the tube lies at the top, the boards flat below it, the tube board upright behind the socket. Compact, HV fully enclosed.
- **B, tube on top, boards in a base** (about 230 × 200 × 165 mm): the tube on clear saddles above a low base with the boards on two levels, a clear cap over the socket. The tube is the showpiece. Current favourite.
- **C, scope style** (about 260 × 235 × 140 mm): the tube on the left, the boards on edge in a card cage on the right. Low and serviceable, but the widest.

For every option: the tube board sits at the socket end (short deflection leads, HV in one corner), the power board's inductors stay away from the neck (or a mu-metal shield goes around it), and the final sizes follow the tube that gets chosen.

`tools/layout_concepts.py` makes the picture (Blender, a few seconds).

### Concept B in more detail

![Concept B, front](concept-b.png)
![Concept B, top plate off](concept-b-inside.png)

The controller, circle generator and power board are the real KiCad models. They sit as in the system model: the controller left of the circle generator, the power board behind it. With that layout everything fits on one level, so the base is only 55 mm high instead of two levels. Overall about 250 × 220 × 145 mm, with the tube face standing 22 mm out past the front.

- **Base**: 3D-printed, with a clear acrylic top plate so the boards show. Brass standoffs, rubber feet.
- **Front**: the encoder (on its cable to controller J2), a power LED, the name.
- **Sides**: the X/Y/Z BNCs come straight off the circle generator through the right wall, so an external scope still works. USB-C 15 V (tube board) goes through the left wall, USB-C 5 V (power board) through the right wall behind the BNCs.
- **Tube board** (the routed board, 128 × 88 mm, in the long variant; still a stand-in in the wide one): it lies behind the controller at the left wall, under the tube's socket, its own USB-C (15 V PD) through that wall. It is fed from the circle generator's J6 by a 10-way ribbon, the same 2×5 interface the scope would use; the socket wires come down through the grommet to its J3 and J4.
- **Tube**: on two clear saddles with felt lining and a strap over the front one. The socket wires drop through a grommet straight to the tube board. A clear cap with an HV label covers the socket end.

### Concept B, long: the tube along the case

![Concept B long, front](concept-b-long.png)
![Concept B long, top plate off](concept-b-long-inside.png)

The same parts in a narrow, deep base, so the tube runs along the long side. Overall about 216 × 253 × 145 mm, with the tube face standing 6 mm out past the front. That is 34 mm narrower and 33 mm deeper than the wide version. The table area is almost the same, but the tube now covers most of the base's length, so it looks more like one object.

- The controller is turned 90° (clockwise, seen from above) so it fits beside the circle generator. Its J1 is then at the front, close to the circle generator's J2, and the 20-way ribbon twists a quarter turn between them. The Pico's micro-USB is about 4 mm inside the left wall, so a hole there lets you flash firmware without opening the case. The Pico W's antenna end then points to the middle of the case, next to the circle generator and under the tube's funnel. Check the gamepad's range there; turned the other way round (90° counter-clockwise), the antenna sits at the left wall instead, but the USB faces the circle generator.
- The power board sits behind the circle generator, turned 180°, so its USB-C 5 V goes through the right wall.
- The tube board lies behind the controller, not turned: USB-C 15 V at the left wall, the HV corner (pumps, cathode side) at the back right under the tube's socket cover, J3 and J4 on either side of the grommet. The base ends at 209 mm, set by the socket cover.
- Encoder, LED and name on the front, BNCs and USB-C 5 V on the right, USB-C 15 V and the Pico's USB on the left.

3D model: [concept-b-long.glb](concept-b-long.glb). Open it [in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/concept-b-long.glb) (GitHub Pages), or offline: drop it on [../hardware/pcb-viewer.html](../hardware/pcb-viewer.html). Every part and every cable is its own row in the part list, so you can hide the top plate, the HV cap or the tube and follow each cable. Clear parts are drawn half-transparent there, not as glass.

`tools/concept_b.sh` exports the board models and renders all four pictures (Blender Cycles, about a minute per variant). `VARIANT=wide` or `VARIANT=long` renders one variant, and `SAMPLES=64` gives a quick look. `tools/concept_b.sh glb` writes the GLB (a few seconds).
