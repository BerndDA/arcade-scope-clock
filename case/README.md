# Case

The case follows **concept B long** (below): the CRT on two black saddles on top of a low base that holds all the boards under a clear top plate, with a clear cap over the tube's socket end.

![The acrylic case, rendered](acrylic-case.png)
![The acrylic case, top plate off](acrylic-case-inside.png)

**The tube is a Philips/Valvo DG7-32** (7 cm round, green, low voltage: 500 V on the final anode; the most available small round tube in Europe, new old stock from German sellers). The `TUBE_*` values come from its datasheet: face 67–71 mm, neck max 38 mm, 159 mm long without the pins, Duodecal 12-pin base; the funnel length is read off the drawing. Measure the real tube before ordering the clear parts: the saddles, the cap and the grommet follow from these values.

**Or the Telefunken DG7-74A** (`TUBE = "DG7-74A"` in the .scad; files in [export/dg7-74a/](export/dg7-74a/), the DG7-32's stay in `export/`). From its datasheet: 76.2 mm flat face, neck max 40 mm, 300 mm long, Duodecal base, and a post-deflection anode (a2, about +760 V from the tube board) on a contact in the bulb's side, 41 mm behind the face. The base grows 108 mm at the front, to **220 × 355 × 56 mm**: the tube lies with its socket 38 mm further back (as far as the HV cap allows), and the front wall moves forward to 6 mm behind its face. What changes with it:
- The boards are laid out for it (`PLACE_74A` in [tools/case_layout.py](tools/case_layout.py)): the controller, circle generator and SID board move 93 mm forward with the front wall, 18 mm behind it (`FRONT_GAP`), and with them the BNCs, the Pico's USB and the SID slot in the side walls. The tube board, its own one for this tube ([hardware/tube-board-74a](../hardware/tube-board-74a/), 158 × 88 mm, taken from its KiCad file: `SOURCE_74A`), turned 180°, lies across the back under the socket, from 3 mm inside the right wall (its USB-C) to 5 mm short of the speaker frame; the floor has room for it to grow about 20 mm towards the front (left of the power board), or up to 45 mm further left, under the speaker (mind its depth) (the laser files in export/dg7-74a/ and the DG7-74A renders still show the old 128 mm board in its old place: to regenerate, run `tools/export_case.sh` and `TUBE=DG7-74A tools/render_case.sh`), and the power board, also turned, in front of it on the right. **Both USB-C inputs go through the right wall**, behind the BNCs, 56 mm apart (5 V right above a T-slot screw, then 15 V), so all cables leave on one side and the back wall has only the vent slots. The ribbon from the circle generator's J6 to the tube board is about 27 cm long (cut 30 cm; its signals each run between two ground wires, and the same outputs drive a scope's metre of coax), the SID speaker's wires about 9 cm longer; the speaker stays in the left rear corner, away from the deflection plates (around the middle of the case). The power board's two inductors (4.7 µH, shielded, at most 0.3 A) are about 10 cm from the beam.
- The power switch moves to the front, at the right, mirroring the encoder and labelled POWER (`SW_FRONT`); its two wire pairs go to the power board's J3 (about 20 cm) and the tube board's J5 (about 30 cm).
- The front saddle sits on the 45 mm cylindrical rim, 20 mm behind the face, clear of the a2 contact; the rear one on the neck, 60 mm behind the funnel. The O-ring is 75 × 4 mm.
- The a2 contact (red in [export/dg7-74a/assembly.png](export/dg7-74a/assembly.png)) is on D2's side: on the right seen from the front, with D3 (the vertical plates) at the top. It gets an insulating silicone boot. Its lead (3 mm silicone, at least 3 kV) runs back along the tube's right side, 8 mm below the axis: through a snug 3.5 mm hole in the rear saddle with a small cable tie on the lead either side of it, so a pull is taken by the saddle and not by the contact's glass seal, then through a 4 mm hole in the HV cap's right side (`A2_*`) and down through the grommet with the socket wires; the grommet is 16 mm instead of 12. Outside, along the tube, is the usual route for this lead: it carries DC, the beam inside the bulb is screened by its conductive coating, and a mu-metal shield over the tube screens it entirely. Inside the base it would pass the circle generator's X/Y lines instead.
- Four T-slot screws per side wall instead of three, evenly spaced and 60 mm from the ends (with 31 mm as on the DG7-32, or with five, one would sit on a front board's standoff), and three tabs into the floor and the top plate instead of two, halfway between them.
- No printed base: at 355 mm it fits no common printer bed.
- The split of the 125 mm from the face to the neck into the rim (45) and the funnel (80) is read off the datasheet drawing: measure the tube.

![The acrylic case for the DG7-74A](acrylic-case-dg7-74a.png)
![The same, top plate off: the a2 lead in red along the tube's right side](acrylic-case-dg7-74a-inside.png)
![The right side: power switch, X/Y/Z, 5 V and 15 V](acrylic-case-dg7-74a-right.png)

3D models: [acrylic-case-dg7-74a.glb](acrylic-case-dg7-74a.glb) ([in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/acrylic-case-dg7-74a.glb)) and the case alone, [acrylic-case-dg7-74a-only.glb](acrylic-case-dg7-74a-only.glb). `TUBE=DG7-74A tools/render_case.sh [glb]` makes them (`CAM=x,y,z,tx,ty,tz,lens` renders one close-up instead). The tube board has no a2 connector yet, so the lead ends beside J4.

Two kinds of base, set by `BASE_TYPE` in the .scad:
- **`"acrylic"` (default): glossy black acrylic, 5 mm, laser-cut.** Four walls with finger joints at the corners go down to the table. The floor sits between them, 3 mm above their bottom edges, with its tabs in slots in the walls. The walls' tabs go into slots in the top plate. Walls and floor aren't glued: T-slot joints hold them together. Three M3 screws per wall go in from outside, sideways through the wall into a slot in the floor's edge, and each ends in a square nut sitting in the slot's cross bar. On the front they sit right under the encoder, the logo and the right-hand counterpart of the encoder (the DG7-74A case's power switch). The finger joints and tabs only locate the parts, so the base comes apart again. The top plate screws into corner blocks with tapped M3 holes, glued into the four inside corners. The labels and the logo on the front are laser-engraved (frosted grey on the gloss). The logo (a clock face standing on the horizon of a vector landscape, a perspective grid below it with the player's ship) sits in the middle of the front, under the tube and level with the encoder, 32.9 × 32 mm (`LOGO_H`, `LOGO_X`). It is `logo/arcade-scope-clock-engrave.svg` redrawn in `logo_2d()` so that it engraves cleanly: lines 0.28–0.56 mm, no spurs or slivers where lines meet; `export/logo-engrave.svg` is the redrawn logo on its own. `LOGO_CHESS = true` fills every other cell of its grid (`export/logo-engrave-chess.svg`). The boards sit on M3 brass standoffs screwed through the floor. Outside 220 × 247 × 56 mm.
- **`"printed"`: one 3D print** (PETG or ASA, no supports) with printed posts and M3 heat-set inserts, a ledge and corner blocks for the plate, engraved labels and recesses for rubber feet. 216 × 247 × 55 mm, fits a 256 mm bed. See [export/assembly-printed.png](export/assembly-printed.png).

Both have the same openings: power LED and encoder (M7) on the front, X/Y/Z BNCs and, at the back, the power switch (2-pole, M6 miniature toggle) on the right, the Pico's micro-USB (flashing without opening the case) and the SID board's line out and USB-C on the left, both USB-C inputs (5 V power board, 15 V tube board) and vent slots at the back.

**How to order the acrylic parts: [ORDERING.md](ORDERING.md)** (shops in Europe, file conventions, what to check, the other hardware).

| File | What |
| --- | --- |
| [arcade_scope_clock_case.scad](arcade_scope_clock_case.scad) | The case, parametric. `-D 'part="..."'` picks a part; `"assembly"` (default) is the preview |
| [case_layout.scad](case_layout.scad) | Board positions, mounting holes and connector heights, generated from the KiCad boards by `tools/case_layout.py` (don't edit) |
| [tools/export_case.sh](tools/export_case.sh) | Regenerates the layout, then writes everything below into `export/` (DG7-32), and the laser sheets and preview for the DG7-74A into `export/dg7-74a/` |
| [export/laser-black-5mm.svg](export/laser-black-5mm.svg) | Acrylic base, black 5 mm: blue = cut, black = engrave (also as separate `-cut` / `-engrave` DXF and SVG) |
| [export/logo-engrave.svg](export/logo-engrave.svg) | The front logo alone, as it is engraved (from `logo_2d()`, 32.9 × 32 mm) |
| [export/logo-engrave-chess.svg](export/logo-engrave-chess.svg) | The same with every other cell of the grid filled (`LOGO_CHESS = true`), not used |
| [export/laser-clear-3mm.dxf](export/laser-clear-3mm.dxf) (.svg) | Top plate and the five HV cap panels, 3 mm clear acrylic |
| [export/base-printed.stl](export/base-printed.stl) | The printed base instead of the acrylic one |
| [acrylic-case.png](acrylic-case.png), [-inside](acrylic-case-inside.png) | The acrylic case rendered with the real boards, tube and cables (above), a vector game on the screen and the Bluetooth gamepad in front; OpenSCAD's own preview: [export/assembly.png](export/assembly.png) |
| [acrylic-case.glb](acrylic-case.glb) | The same as a 3D model, [in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/acrylic-case.glb) or dropped on [../hardware/pcb-viewer.html](../hardware/pcb-viewer.html) |
| [acrylic-case-only.glb](acrylic-case-only.glb) | The case alone (base, top plate, saddles, HV cap, screws, standoffs, feet), [in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/acrylic-case-only.glb). In the full model, the part list's **Case only** button does the same |
| [tools/render_case.sh](tools/render_case.sh) | Writes those four (`TUBE=DG7-74A`: the same for the DG7-74A, named `acrylic-case-dg7-74a*`, plus a view of the right side): the laser-cut parts come from the .scad (`part="asm_*"`, in place, one STL per material), the rest from `tools/concept_b.py` (`VARIANT=acrylic`). `glb` for the two models only, `SAMPLES=64` for a quick look |

**The saddles and clear parts**: the saddles (black 5 mm, cut with the base) stand in slots in the top plate (tabs; glue them, or leave them loose so they come out with the tube); both are lined with 2 mm self-adhesive felt. The front saddle has two 3.2 mm holes for M3 × 20 nylon screws, which stick out behind it as posts. An O-ring (63 × 4 mm) hooks over the posts and holds the tube down on the funnel, just behind the saddle. Take nylon, not steel: steel screws can be slightly magnetic and bend the low-voltage tube's beam (stainless A2 or brass work too). On each screw: a nut on the saddle's back face, the O-ring, a washer and a nut at the end. Unhook the O-ring to lift the tube out. The HV cap is a glued 5-panel box whose side tabs sit in slots in the plate; its front has the hole for the tube's neck (fit a rubber edge trim), and the socket wires go down through a grommet in the plate to the tube board. The tube's heater (1.9 W) sits in the neck under the cap, so the cap has vent slots: a low row in both sides lets cool air in, and a high row in the sides and the back lets the warm air out (`CAP_VENT_*`). The slots are 2 mm wide, too narrow for fingers or tools to reach the socket pins at cathode potential. The lid has none, so dust or a dropped paperclip can't fall onto the pins. Put an HV warning sticker on the cap. In the plate's left rear corner, a grille of 3 mm holes sits over the SID board's speaker (Visaton FRWS 4 ND, 41 mm square, 21 mm deep), which hangs from the plate on four M3 screws.

The tube board (128 × 88 mm) and the power board stand side by side behind the circle generator, both turned so their USB-C sockets go through the back wall. The HV cap covers only the tube's socket end. **Power switch**: one pole switches the power board's 5 V (its J3), the other the tube board's 15 V (its J5); both headers sit right after the boards' fuses and carry the full current. Without the case, a jumper on each header does the same. **Front and side parts** (datasheets in docs/datasheets): power switch: a 2-pole M6 miniature toggle (right wall, at the back; part not chosen yet, see ORDERING.md), LED holder Signal-Construct SMQ1089 (M8), BNC sockets TRU 740845 (1/2"-28, the B6252HB footprint). Encoder: ALPS EC11E type with push switch (M7, Ø6 mm shaft, 20 mm), under a Ø17 mm knurled knob. The Pico is soldered flat on its 2.54 mm pin headers (no sockets), and its USB hole is at that height.

## How the layout was chosen

This section is the design history: the concepts the case above grew from. The case itself is described above; where the two differ (for example the concepts' 3D-printed base), the case above is current.

![Three rough layouts](layout-concepts.png)

Rough blocks, not a design: real board sizes, a generic 3-inch CRT (76 mm face, about 200 mm long), the tube board guessed at 120 × 90 mm. Green = circle generator, red = tube board (HV), blue = controller, orange = power.

- **A, all in one clear box** (about 190 × 235 × 200 mm): the tube lies at the top, the boards flat below it, the tube board upright behind the socket. Compact, HV fully enclosed.
- **B, tube on top, boards in a base** (about 230 × 200 × 165 mm): the tube on clear saddles above a low base with the boards on two levels, a clear cap over the socket. The tube is the showpiece. Chosen, in its long variant (below).
- **C, scope style** (about 260 × 235 × 140 mm): the tube on the left, the boards on edge in a card cage on the right. Low and serviceable, but the widest.

For every option: the tube board sits at the socket end (short deflection leads, HV in one corner), the power board's inductors stay away from the neck (or a mu-metal shield goes around it), and the final sizes follow the tube that gets chosen.

`tools/layout_concepts.py` makes the picture (Blender, a few seconds).

### Concept B in more detail

![Concept B, front](concept-b.png)
![Concept B, top plate off](concept-b-inside.png)

The controller, circle generator and power board are the real KiCad models. They sit as in the system model: the controller left of the circle generator, the power board behind it. With that layout everything fits on one level, so the base is only 55 mm high instead of two levels. Overall about 250 × 220 × 145 mm, with the tube face standing 22 mm out past the front.

- **Base**: 3D-printed in the concept (the case now defaults to laser-cut black acrylic), with a clear acrylic top plate so the boards show. Brass standoffs, rubber feet.
- **Front**: the encoder (on its cable to controller J2), a power LED, the name.
- **Sides**: the X/Y/Z BNCs come straight off the circle generator through the right wall, so an external scope still works. Both USB-C inputs (5 V power board, 15 V tube board) go through the back wall.
- **Tube board** (the routed board, 128 × 88 mm, in the long variant; still a stand-in in the wide one): it lies behind the circle generator, turned 90°, under the tube's socket, its own USB-C (15 V PD) through the back wall. It is fed from the circle generator's J6 by a 10-way ribbon, the same 2×5 interface the scope would use; the socket wires come down through the grommet to its J3 and J4.
- **Tube**: on two saddles with felt lining and an O-ring over the funnel at the front one. The socket wires drop through a grommet straight to the tube board. A clear cap with an HV label covers the socket end.

### Concept B, long: the tube along the case

![Concept B long, front](concept-b-long.png)
![Concept B long, top plate off](concept-b-long-inside.png)

The same parts in a narrow, deep base, so the tube runs along the long side. Overall about 216 × 253 × 145 mm, with the tube face standing 6 mm out past the front. That is 34 mm narrower and 33 mm deeper than the wide version. The table area is almost the same, but the tube now covers most of the base's length, so it looks more like one object.

- The controller is turned 90° (clockwise, seen from above) so it fits beside the circle generator. Its J1 is then at the front, close to the circle generator's J2, and the 20-way ribbon twists a quarter turn between them. The Pico's micro-USB is about 4 mm inside the left wall, so a hole there lets you flash firmware without opening the case. The Pico W's antenna end then points to the middle of the case, next to the circle generator and under the tube's funnel. Check the gamepad's range there; turned the other way round (90° counter-clockwise), the antenna sits at the left wall instead, but the USB faces the circle generator.
- The power board sits beside the tube board, turned 90° too, its USB-C 5 V also through the back wall.
- The tube board lies behind the circle generator, turned 90° clockwise: USB-C 15 V at the back wall, the tube connectors J3 and J4 below the grommet, the 2×5 input towards the circle generator.
- The SID sound board (optional, [../hardware/sid/](../hardware/sid/README.md)) lies behind the controller, turned 180°: its line out and USB-C go through the left wall. A 16-way ribbon comes from the controller's J4. Its 40 mm speaker hangs under the top plate in the left rear corner, beside the power board, cone up and magnet down, about 13 cm from the electron gun.
- Encoder, LED and name on the front, BNCs on the right, the Pico's USB on the left, both USB-C inputs at the back.

3D model: [concept-b-long.glb](concept-b-long.glb). Open it [in the browser](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/concept-b-long.glb) (GitHub Pages), or offline: drop it on [../hardware/pcb-viewer.html](../hardware/pcb-viewer.html). Every part and every cable is its own row in the part list, so you can hide the top plate, the HV cap or the tube and follow each cable. Clear parts are drawn half-transparent there, not as glass.

`tools/concept_b.sh` exports the board models and renders all four pictures (Blender Cycles, about a minute per variant). `VARIANT=wide` or `VARIANT=long` renders one variant, and `SAMPLES=64` gives a quick look. `tools/concept_b.sh glb` writes the GLB (a few seconds).
