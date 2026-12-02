# Arcade Scope Clock

A clock drawn by an analog circle generator: every digit, arc and line is one orbit of a clean sine/cosine pair, scaled and shifted by DACs. Between the hours it plays vector arcade games with a Bluetooth gamepad. The clock is three boards joined by one fixed interface (X, Y, BLANK, SYNC). The display is an analog oscilloscope in XY mode, or a bare DG7-32 CRT on its own high-voltage tube board (routed, not built yet).

The design, interface levels, parts and build order are in [scope-clock-design.md](scope-clock-design.md).

![The four boards, wired up to an oscilloscope in XY mode and the DG7-32 tube](hardware/arcade-scope-clock.png)

**[Open the 3D model in your browser](https://berndda.github.io/arcade-scope-clock/)** (GitHub Pages; labels on the main parts, click one for an explanation).

The case in 3D, also in the browser:
- **[The acrylic case](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/acrylic-case.glb)**, as it will be built: black laser-cut base, clear top plate, saddles and HV cap, with all four boards, the tube and the cables ([case/acrylic-case.glb](case/acrylic-case.glb), details in [case/](case/README.md))
- **[Concept B long](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/concept-b-long.glb)**, the layout concept the case grew from ([case/concept-b-long.glb](case/concept-b-long.glb))

The 3D model [hardware/arcade-scope-clock.glb](hardware/arcade-scope-clock.glb) shows the boards, cables, scope and tube; offline: open [hardware/pcb-viewer.html](hardware/pcb-viewer.html) in a browser and drop the file on it. Labels name the main parts; click one for a short explanation. `hardware/tools/render_system.sh` rebuilds it (KiCad and Blender).

## Layout

| Path | Contents |
| --- | --- |
| [firmware/controller/](firmware/controller/) | Pico 2 W firmware (Pico SDK, C): PIO orbit timing and octant blanking, display list, NTP time, UI |
| [firmware/spike/](firmware/spike/) | Bring-up experiments, one folder each (for example, square waves 90° apart, blanking pattern) |
| [hardware/controller/](hardware/controller/) | Controller board: Pico 2 W, 74HCT541 buffers to 5 V logic, encoder, I2C and GPIO expansion headers, 2×10 link to the circle generator |
| [hardware/circle-generator/](hardware/circle-generator/) | Circle generator: bandpass filters, shape mux, multiplying/position DACs, output stage, spot killer |
| [hardware/power/](hardware/power/) | Power board: USB-C 5 V in, ±14.5 V for the circle generator |
| [hardware/tube-board/](hardware/tube-board/) | DG7-32 CRT driver (up to ~750 V): own USB-C 15 V PD input, HT boost and negative pumps, isolated heater and blanking, deflection amplifiers. Routed |
| [hardware/lib/](hardware/lib/) | Shared KiCad symbols and footprints that KiCad's own libraries don't have |
| [hardware/tools/](hardware/tools/) | Board-independent generator scripts (S-expression I/O, autorouting, fab export, renders) |
| [case/](case/) | Enclosure (OpenSCAD) and photo renders (Blender) |

## License

MIT, for everything in this repository: hardware designs, firmware and scripts. See [LICENSE](LICENSE).
