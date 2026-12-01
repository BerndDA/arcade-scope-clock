# Arcade Scope Clock

A clock drawn by an analog circle generator: every digit, arc and line is one orbit of a clean sine/cosine pair, scaled and shifted by DACs. Between the hours it plays vector arcade games with a Bluetooth gamepad. The clock is three boards joined by one fixed interface (X, Y, BLANK, SYNC). Today the display is an analog oscilloscope in XY mode. Later it will be a bare CRT on its own tube board.

The design, interface levels, parts and build order are in [scope-clock-design.md](scope-clock-design.md).

![The three boards, wired up to an oscilloscope in XY mode](hardware/arcade-scope-clock.png)

**[Open the 3D model in your browser](https://berndda.github.io/arcade-scope-clock/)** (GitHub Pages; labels on the main parts, click one for an explanation).

The 3D model [hardware/arcade-scope-clock.glb](hardware/arcade-scope-clock.glb) shows the boards, cables and scope; offline: open [hardware/pcb-viewer.html](hardware/pcb-viewer.html) in a browser and drop the file on it. Labels name the main parts; click one for a short explanation. `hardware/tools/render_system.sh` rebuilds it (KiCad and Blender).

## Layout

| Path | Contents |
| --- | --- |
| [firmware/controller/](firmware/controller/) | Pico 2 W firmware (Pico SDK, C): PIO orbit timing and octant blanking, display list, NTP time, UI |
| [firmware/spike/](firmware/spike/) | Bring-up experiments, one folder each (for example, square waves 90° apart, blanking pattern) |
| [hardware/controller/](hardware/controller/) | Controller board: Pico 2 W, 74HCT541 buffers to 5 V logic, encoder, I2C and GPIO expansion headers, 2×10 link to the circle generator |
| [hardware/circle-generator/](hardware/circle-generator/) | Circle generator: bandpass filters, shape mux, multiplying/position DACs, output stage, spot killer |
| [hardware/power/](hardware/power/) | Power board: USB-C 5 V in, ±14.5 V for the circle generator |
| [hardware/tube-board/](hardware/tube-board/) | Later: CRT, HV supply, deflection and blanking amplifiers. Not started |
| [hardware/lib/](hardware/lib/) | Shared KiCad symbols and footprints that KiCad's own libraries don't have |
| [hardware/tools/](hardware/tools/) | Board-independent generator scripts (S-expression I/O, autorouting, fab export, renders) |
| [case/](case/) | Enclosure (OpenSCAD) and photo renders (Blender) |

## License

MIT, for everything in this repository: hardware designs, firmware and scripts. See [LICENSE](LICENSE).
