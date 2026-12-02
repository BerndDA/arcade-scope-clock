# Case

3D-printed enclosure, made the same way as the matter_bridge cases (`~/matter_bridge/hardware/enocean-bridge-pcb/case/`):

- `scope_clock_case.scad`: OpenSCAD, parametric. Choose a part with `-D 'part="..."'`; `"assembly"` is the preview.
- `tools/export_case.sh`: writes all STLs and preview PNGs into this folder.
- `tools/render_case.sh` + `render_case.py`: photo-style renders in Blender (Cycles), using the OpenSCAD STLs and the KiCad 3D exports (`.glb`) of the boards.

The case for the scope phase holds the controller and circle generator. It has BNC outputs (X, Y, Z) to the scope, the 2×5 interface header, the encoder and the power input. Board positions come from each board's `placement.py`, so keep the two in step.

The tube-phase enclosure (CRT, mu-metal shield, enclosed HV section, earthed chassis) is a separate design. It comes later, together with [../hardware/tube-board/](../hardware/tube-board/).

## Layout concepts with the tube

![Three rough layouts](layout-concepts.png)

Rough blocks, not a design: real board sizes, a generic 3-inch CRT (76 mm face, about 200 mm long), the tube board guessed at 120 × 90 mm. Green = circle generator, red = tube board (HV), blue = controller, orange = power.

- **A, all in one clear box** (about 190 × 235 × 200 mm): the tube lies at the top, the boards flat below it, the tube board upright behind the socket. Compact, HV fully enclosed.
- **B, tube on top, boards in a base** (about 230 × 200 × 165 mm): the tube on clear saddles above a low base with the boards on two levels, a clear cap over the socket. The tube is the showpiece. Current favourite.
- **C, scope style** (about 260 × 235 × 140 mm): the tube on the left, the boards on edge in a card cage on the right. Low and serviceable, but the widest.

For every option: the tube board sits at the socket end (short deflection leads, HV in one corner), the power board's inductors stay away from the neck (or a mu-metal shield goes around it), and the final sizes follow the tube that gets chosen.

`tools/layout_concepts.py` makes the picture (Blender, a few seconds).
