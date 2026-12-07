# Picture code (shared)

What the clock draws, in plain C: the display list that turns lines, ellipses and text into orbits with their DAC codes, the vector font, and the scenes. One copy for:

- the [controller](../../controller/) (Pico 2 W): core 0 sends these orbits to the DACs;
- the [simulator](../../../simulator/wasm/README.md), compiled to WebAssembly: what it shows is what this code produces;
- the [ESP32 XY game](../../esp32-xy-game/README.md), later (see the port below).

Single-precision float throughout, because the RP2350 has an FPU for float only (double is software). No platform code: the time, the input and the sound state come in as arguments.

| File | What |
| --- | --- |
| [scope.h](scope.h) | The interface: the orbit and display list, drawing calls, font, scenes |
| [dlist.c](dlist.c) | Display list: shapes to DAC codes (DAC8812 sizes, MCP4922 centre, mux, octant mask, repeats); the font (with the German and French accented letters built from a base letter and an accent); UTF-8; a small PRNG |
| [clock.c](clock.c) | The digital and the analog face, the test pattern |
| [sound.c](sound.c) | The Sound scene: the SID's voices, waveform and spectrum, drawn from the registers the firmware wrote and an envelope model |

## Using it

```c
static struct scope_dl dl;                 // 2048 orbits, 32 KB
scope_dl_begin(&dl, drift_x, drift_y);     // every frame
scope_scene_digital(&dl, &now, false);
// dl.items[0 .. dl.n): send to the DACs; scope_dl_orbits(&dl) > SCOPE_ORBITS_PER_FRAME stretches the frame
```

Build all `.c` files with this folder on the include path. For the Pico SDK:

```cmake
set(SCOPE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../common/scope)
file(GLOB SCOPE_SRC ${SCOPE_DIR}/*.c)
target_sources(app PRIVATE ${SCOPE_SRC})
target_include_directories(app PRIVATE ${SCOPE_DIR})
```

`dl.bright` scales the repeats of the shapes that follow (the Sound scene draws a digi's trace at 0.35 under the waveform). An orbit's `path_len` is for the simulator's renderer; the firmware doesn't need it.

## Checks

`make check` compiles everything with `-Wdouble-promotion -Werror` (a stray double constant would make the Pico compute in software), then runs [simulator/tools/port-check.js](../../../simulator/tools/port-check.js). That compares this code, as the simulator's WebAssembly, with the scenes as they were in JavaScript (taken from git), orbit by orbit, for every glyph, random lines and ellipses, 600 times of day on both faces, the test pattern and 300 SID states. Rebuild the WebAssembly first (`make` in [simulator/wasm](../../../simulator/wasm/)).

Last run: 127,631 orbits, all alike. 1,955 differ by one DAC step, where a value sits on a rounding edge (float here, double in JavaScript). 24 are samples of the Sound scene's waveform that fall exactly on a saw or pulse edge: the waveform covers two periods of the lowest voice, so samples 32 and 64 sit on the edge, and float and double can land on either side.

## The port from the simulator

The simulator's scenes started out in JavaScript. They move here one by one; the simulator then runs them as WebAssembly, and the JavaScript copy is deleted.

| Part | Status |
| --- | --- |
| Display list, font | done |
| Digital and analog clock faces, test pattern | done (the "time not set" texts from the ESP32 port came along) |
| Sound scene (SID visualisation) | done |
| CORE GUARD | to do |
| BEAM RUNNER | to do |
| RING DIVER (3D tunnel) | to do |
| ESP32 XY game: use this code instead of its C++ copies (src/clock.cpp, the games, src/font.h), turning orbits into DAC points | to do |

The simulator's font and sculpture scenes stay in JavaScript (they are tools for the simulator, not clock features) but draw through this display list and font.
