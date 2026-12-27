# Arcade Scope Clock

This was done using Claude AI in almost every aspect of the project: circuit design and board layout, the generator scripts, firmware, the case, the display simulator with its games and SID player, and this documentation. The ideas and decisions are mine, and so is the soldering iron: I build and test the hardware.

Status: the clock runs on an oscilloscope in XY mode, with its firmware on the Pico 2 W ([firmware/controller/](firmware/controller/README.md)). The tube board for the DG7-74A is ordered, not tested yet. The simulator shows the clock without any hardware. Open work is in the [issues](https://github.com/BerndDA/arcade-scope-clock/issues) and on the [project board](https://github.com/users/BerndDA/projects/1).

A clock drawn by an analog circle generator: every digit, arc and line is one orbit of a clean sine/cosine pair, scaled and shifted by DACs. Between the hours it plays vector arcade games with a Bluetooth gamepad. The signal path is three stages joined by one fixed interface (X, Y, BLANK, SYNC): the controller, the circle generator and the display. The display is an analog oscilloscope in XY mode, or a bare CRT, such as the DG7-32 or the DG7-74A, on its own high-voltage tube board. With the power board and the optional SID sound board, that makes five PCBs.

The design, interface levels, parts and build order are in [scope-clock-design.md](scope-clock-design.md).

![The five boards, wired up to an oscilloscope in XY mode, the DG7-74A tube and the SID board's speaker](hardware/arcade-scope-clock.png)

**[Open the 3D model in your browser](https://berndda.github.io/arcade-scope-clock/)** (GitHub Pages; labels on the main parts, click one for an explanation).

**[Display simulator](https://berndda.github.io/arcade-scope-clock/simulator/)** ([simulator/](simulator/): index.html and plain scripts in js/, opens offline from the file too): the clock faces, four small vector games (a shooter, a jump & run with ASCII-map levels, a 3D tunnel flight whose gates are octant-blanked rings, and KIWI DES SCHICKSALS, a kiwi that answers when asked), xkcd comics (converted on the Mac: the picture traced, the speech in the clock's font, `make comics` in the controller) the C64 game Giana Sisters and level 1 of Bubble Bobble from your own disk images (`.d64`, they stay in the browser), a cinema's sound trailer for one SID, a test pattern and a font page (step through every glyph: capitals, lowercase, German umlauts and ß, French accents, Œ, Æ, « », and punctuation including ? ; " and €), drawn the way the hardware draws them. Each shape is one orbit with its DAC codes, mux setting and octant mask, computed by the firmware's own C code ([firmware/common/scope](firmware/common/scope/): display list, font, clock faces, the Sound scene and the games) compiled to WebAssembly. It runs on a scope, the DG7-32 or the DG7-74A, in green, blue, amber or white phosphor, in real time or in slow motion, with sliders for filter phase errors, third harmonic, blanking timing and leakage. A built-in SID emulation (the firmware's C64 emulator, [firmware/common/c64](firmware/common/c64/), compiled to WebAssembly, a SID model and a PSID loader) plays the clock's chimes, the game sounds, a demo tune or any dropped `.sid` file, and the Sound scene draws what is playing using only the SID registers the firmware writes. If a tune stays silent, the page lists what went wrong, and `node simulator/tools/sid-check.js *.sid` checks many files at once. The settings live in the URL, so a bookmark or a reload brings you back to the same view. A second page, `pico.html`, shows the real controller: connected over USB (Web Serial, Chrome), the Pico sends its display lists and SID writes and the page draws and plays them ([firmware/controller](firmware/controller/README.md#on-the-mac-the-viewer), `make viewer`). A third, `video.html`, shows how the clock's VIDEO scene ([firmware/controller](firmware/controller/README.md#video)) looks on the tube: a video, the webcam or a test picture as filled rings.

The case in 3D, also in the browser:
- **[The acrylic case](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/dg7-32/acrylic-case.glb)**, as it will be built: black laser-cut base, clear top plate, saddles and HV cap, with all five boards, the tube and the cables ([case/dg7-32/acrylic-case.glb](case/dg7-32/acrylic-case.glb), details and the cases for the bigger tubes in [case/](case/README.md))
- **[Concept B long](https://berndda.github.io/arcade-scope-clock/hardware/pcb-viewer.html?model=../case/concepts/concept-b-long.glb)**, the layout concept the case grew from ([case/concepts/concept-b-long.glb](case/concepts/concept-b-long.glb))

The 3D model [hardware/arcade-scope-clock.glb](hardware/arcade-scope-clock.glb) shows the boards, cables, scope, tube and speaker; offline: open [hardware/pcb-viewer.html](hardware/pcb-viewer.html) in a browser and drop the file on it. Labels name the main parts; click one for a short explanation. `hardware/tools/render_system.sh` rebuilds it (KiCad and Blender).

## Layout

| Path | Contents |
| --- | --- |
| [hardware/controller/](hardware/controller/) | Controller board: Pico 2 W, 74HCT541 buffers to 5 V logic, encoder, I2C and GPIO expansion headers, 2×10 link to the circle generator |
| [hardware/circle-generator/](hardware/circle-generator/) | Circle generator: bandpass filters, shape mux, multiplying/position DACs, output stage, spot killer |
| [hardware/power/](hardware/power/) | Power board: USB-C 5 V in, ±14.5 V for the circle generator |
| [hardware/tube-board/](hardware/tube-board/) | DG7-32 CRT driver (up to ~750 V): own USB-C 15 V PD input, HT boost and negative pumps, isolated heater and blanking, deflection amplifiers. Routed, not built |
| [hardware/tube-board-74a/](hardware/tube-board-74a/) | The same for the DG7-74A, with its a2 supply (about +630 V) and the brightness over I2C; the one in the 3D model. Ordered, not tested yet |
| [hardware/sid/](hardware/sid/) | Optional sound board: C64 SID (6581 or 8580) on the controller's J4 expansion header, speaker amplifier and line out |
| [hardware/lib/](hardware/lib/) | Shared KiCad symbols and footprints that KiCad's own libraries don't have |
| [hardware/tools/](hardware/tools/) | Board-independent generator scripts (S-expression I/O, autorouting, fab export, renders) |
| [firmware/controller/](firmware/controller/) | Pico 2 W clock firmware (Pico SDK, C): the output to the circle generator, NTP time, the games, SID tunes, web radio, video, the gamepad over Bluetooth |
| [firmware/odroid-go-gamepad/](firmware/odroid-go-gamepad/) | ODROID-GO as a Bluetooth LE gamepad |
| [firmware/common/c64/](firmware/common/c64/) | The C64 emulator that plays `.sid` files, shared by the controller and the simulator |
| [firmware/common/scope/](firmware/common/scope/) | The picture in C: display list, font, clock faces, Sound scene, the games; the controller draws with it and the simulator runs it as WebAssembly |
| [firmware/common/giana/](firmware/common/giana/) | GIANA SISTERS: the C64 game on the C64 emulator, from your own disk image to stage 1 and drawn as lines and circles; the controller and the simulator |
| [firmware/common/bubble/](firmware/common/bubble/) | BUBBLE BOBBLE: level 1 of the C64 game the same way, with a picture of the clock's own |
| [firmware/common/frogger/](firmware/common/frogger/) | FROGGER: the C64 game the same way, controller only |
| [firmware/common/boulder/](firmware/common/boulder/) | BOULDER DASH: the C64 game the same way, controller only |
| [firmware/common/thrust/](firmware/common/thrust/) | THRUST: the C64 game as it is, its own screen as lines, controller only |
| [firmware/common/vectrex/](firmware/common/vectrex/) | VECTREX: a Vectrex (after Vectrex_EMU, its timings measured on a real one) with your own ROMs, its beam's lines on the clock; GPL-3.0 |
| [firmware/common/gameboy/](firmware/common/gameboy/) | GAME BOY: an ordinary Game Boy emulator (Peanut-GB) with your own ROMs, its screen drawn as lines, its sound on the SID |
| [firmware/common/marioland/](firmware/common/marioland/) | Super Mario Land in GAME BOY, drawn as strokes instead, from the running game's tiles and sprites |
| [simulator/](simulator/) | Browser display simulator with the games and the SID emulation (above) |
| [case/](case/) | Enclosure (OpenSCAD), laser exports and photo renders (Blender) |
| [docs/hm412/](docs/hm412/) | Hameg HM 412 front panel pictures with the settings for each test setup |
| [docs/hm204-2/](docs/hm204-2/) | The same for a Hameg HM 204-2: the clock in XY mode |

## Credits

The clock builds on other people's work:

- **David Forbes, [Cathode Corner](https://manuals.online/cathode-corner/watch/sctv/use-and-care-manual/14vh4):** the drawing method (every shape is one orbit of an analog sine/cosine pair, cut into arcs by octant blanking) and the push-pull deflection amplifier the tube board uses.
- **Oscilloscope Clock II ([design essay](https://mail.c6337754.myzen.co.uk/scope2.html), [build notes](https://www.c6337754.myzen.co.uk/scope2z.html)):** the analog circle generator this design follows, the DG7-32 operating values and the low-cost high-voltage supply approach.
- **[TGI, the Teensy Graphics Interface](https://nutsvolts.com/magazine/article/tgi-the-teensy-graphics-interface) (Nuts and Volts):** the all-digital alternative, used for comparison.

The simulator:

- **Dag Lem's reSID:** the SID envelope timing constants (attack/decay/release rate periods and the exponential decay steps) and the size of the 6581's DC offset follow reSID's values.
- **Klaus Dormann's [6502 functional test](https://github.com/Klaus2m5/6502_65C02_functional_tests):** used to check the 6502 emulation (not included here).
- **[HVSC, the High Voltage SID Collection](https://www.hvsc.c64.org/):** the PSID/RSID file format documentation, and tunes used to test the player (not included here).
- **The Westminster Quarters:** the traditional chime melody the clock plays every quarter hour.
- The games, the vector font, the Beam Runner music and the sound effects are original to this project.

## License

MIT, for everything in this repository: hardware designs, firmware and scripts. See [LICENSE](LICENSE). The exception is [firmware/common/vectrex/](firmware/common/vectrex/), a port of Vectrex_EMU, which is GPL-3.0 ([its LICENSE](firmware/common/vectrex/LICENSE)). A controller firmware built with it is GPL-3.0 as a whole. [Peanut-GB](firmware/common/gameboy/peanut_gb/) is MIT, by Mahyar Koshkouei, with parts by Lior Halphon.
