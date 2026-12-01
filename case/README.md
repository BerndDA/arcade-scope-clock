# Case

The case follows **concept B long** (below): the CRT on two clear saddles on top of a low 3D-printed base that holds all four boards under a clear top plate, with a clear cap over the tube's socket end.

![Case assembly](export/assembly.png)

**The tube is a placeholder** (a generic 3-inch electrostatic CRT: 76 mm face, about 210 mm long). Set the `TUBE_*` values in the .scad from the chosen tube's datasheet before ordering; the saddles, the cap and the grommet follow from them.

| File | What |
| --- | --- |
| [arcade_scope_clock_case.scad](arcade_scope_clock_case.scad) | The case, parametric. `-D 'part="..."'` picks a part; `"assembly"` (default) is the preview |
| [case_layout.scad](case_layout.scad) | Board positions, mounting holes and connector heights, generated from the KiCad boards by `tools/case_layout.py` (don't edit) |
| [tools/export_case.sh](tools/export_case.sh) | Regenerates the layout, then writes everything below into `export/` |
| [export/base.stl](export/base.stl) | Base, 3D print: PETG or ASA (not PLA: the tube gets warm), 4 walls, 20 % infill, no supports |
| [export/laser-3mm.dxf](export/laser-3mm.dxf) (.svg) | Top plate and the five HV cap panels, 3 mm clear acrylic |
| [export/laser-6mm.dxf](export/laser-6mm.dxf) (.svg) | The two tube saddles, 6 mm clear acrylic |

**The base** (216 × 247 × 55 mm) fits a 256 mm print bed, for example a Bambu X1/P1. It has:
- printed standoffs with M3 heat-set inserts under every board, so the boards screw straight in
- a ledge with corner blocks for the top plate (4 × M3 into inserts)
- the encoder (M7 bushing), the power LED and the engraved name on the front
- X/Y/Z BNC holes on the right (the board's bulkhead BNCs, with nuts)
- USB-C 5 V and the Pico's micro-USB (flashing without opening the case) on the left
- vent slots behind the tube board, and recesses for stick-on rubber feet

**The acrylic parts**: the saddles stand in slots in the top plate (tabs, glued with acrylic cement); the front saddle has two slots for a hook-and-loop strap over the tube. The HV cap is a glued 5-panel box whose side tabs sit in slots in the plate; its front has the hole for the tube's neck (fit a rubber edge trim), and the socket wires go down through a grommet in the plate to the tube board. Put an HV warning sticker on the cap.

**Ordering in Europe**: the base from any 3D-print service (Craftcloud compares many; JLC3DP can ride along with a PCB order) or your own printer; the DXFs go to a laser-cutting service (Formulor in Berlin, Sculpteo) or an acrylic cut-to-size shop that cuts from DXF.

**Not decided yet**: the tube (all `TUBE_*` values), the tube board (a 120 × 90 mm stand-in with 4 M3 holes; its real outline and holes go into `tools/case_layout.py`), the encoder and LED part numbers (hole sizes), and the BNC bulkhead thread (`BNC_HOLE`; check the Amphenol datasheet).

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
- **Sides**: the X/Y/Z BNCs come straight off the circle generator through the right wall, so an external scope still works. USB-C 5 V goes through the left wall at the power board.
- **Tube board** (a stand-in: HV transformer, multiplier, bulk caps, regulators on a heatsink): it lies behind the circle generator, right under the socket. It is fed from the circle generator's J6 by a 10-way ribbon, the same 2×5 interface the scope would use.
- **Tube**: on two clear saddles with felt lining and a strap over the front one. The socket wires drop through a grommet straight to the tube board. A clear cap with an HV label covers the socket end.

### Concept B, long: the tube along the case

![Concept B long, front](concept-b-long.png)
![Concept B long, top plate off](concept-b-long-inside.png)

The same parts in a narrow, deep base, so the tube runs along the long side. Overall about 216 × 253 × 145 mm, with the tube face standing 6 mm out past the front. That is 34 mm narrower and 33 mm deeper than the wide version. The table area is almost the same, but the tube now covers most of the base's length, so it looks more like one object.

- The controller is turned 90° (clockwise, seen from above) so it fits beside the circle generator. Its J1 is then at the front, close to the circle generator's J2, and the 20-way ribbon twists a quarter turn between them. The Pico's micro-USB is about 4 mm inside the left wall, so a hole there lets you flash firmware without opening the case. The Pico W's antenna end then points to the middle of the case, next to the circle generator and under the tube's funnel. Check the gamepad's range there; turned the other way round (90° counter-clockwise), the antenna sits at the left wall instead, but the USB faces the circle generator.
- The power board sits behind the controller.
- The tube board is turned 90° too, so it runs front to back behind the circle generator, a little right of centre. Its HV corner (transformer, multiplier, socket wires) is at the back left, under the back of the tube. Its 2×5 input header is at the front right, near the circle generator's J6. That makes the ribbon from J6 about 11 cm instead of 15 cm. For the real board: keep the input header at the opposite end from the HV transformer.
- Encoder, LED and name on the front, BNCs on the right, USB-C on the left, as before.

3D model: [concept-b-long.glb](concept-b-long.glb). Open it [in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/concept-b-long.glb) (GitHub Pages), or offline: drop it on [../hardware/pcb-viewer.html](../hardware/pcb-viewer.html). Every part and every cable is its own row in the part list, so you can hide the top plate, the HV cap or the tube and follow each cable. Clear parts are drawn half-transparent there, not as glass.

`tools/concept_b.sh` exports the board models and renders all four pictures (Blender Cycles, about a minute per variant). `VARIANT=wide` or `VARIANT=long` renders one variant, and `SAMPLES=64` gives a quick look. `tools/concept_b.sh glb` writes the GLB (a few seconds).
