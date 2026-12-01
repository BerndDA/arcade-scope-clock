# Case

3D-printed enclosure, made the same way as the matter_bridge cases (`~/matter_bridge/hardware/enocean-bridge-pcb/case/`):

- `scope_clock_case.scad`: OpenSCAD, parametric. Choose a part with `-D 'part="..."'`; `"assembly"` is the preview.
- `tools/export_case.sh`: writes all STLs and preview PNGs into this folder.
- `tools/render_case.sh` + `render_case.py`: photo-style renders in Blender (Cycles), using the OpenSCAD STLs and the KiCad 3D exports (`.glb`) of the boards.

The case for the scope phase holds the controller and circle generator. It has BNC outputs (X, Y, Z) to the scope, the 2×5 interface header, the encoder and the power input. Board positions come from each board's `placement.py`, so keep the two in step.

The tube-phase enclosure (CRT, mu-metal shield, enclosed HV section, earthed chassis) is a separate design. It comes later, together with [../hardware/tube-board/](../hardware/tube-board/).
