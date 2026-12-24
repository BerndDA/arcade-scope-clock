# The firmware's C code for the simulator

Parts of the firmware run in the simulator as WebAssembly, so it shows what the firmware's own code produces, not a JavaScript copy of it:

- **The C64 emulator** ([firmware/common/c64](../../firmware/common/c64/README.md): c64.c and cpu6502.c) plays `.sid` files in the SID worklet. It is tested against the HVSC; the simulator gets the same results without a second 6502 written in JavaScript.
- **The sound driver** ([firmware/common/sound](../../firmware/common/sound/README.md)), in the same module: the sound effects, chimes, demo loop and BEAM RUNNER's theme as SID writes. The worklet ticks it 50 times a second and its SID model plays the writes.
- **The picture code** ([firmware/common/scope](../../firmware/common/scope/README.md)): the display list and font, the clock faces, the test pattern and the Sound scene. [js/display.js](../js/display.js) wraps it as the `DisplayList` the remaining JavaScript scenes (font, sculpture) draw with, so they go through the firmware's orbit code and font too.
- **GIANA SISTERS** ([firmware/common/giana](../../firmware/common/giana/README.md)): the C64 emulator again, as a whole machine, with the game's start from a disk image and its picture. A module of its own ([js/giana-wasm.js](../js/giana-wasm.js)) that runs in the page, not the worklet, and holds no game data: the page ([js/giana.js](../js/giana.js)) gives it the user's D64. Its SID writes go to the worklet with their times, as the real clock's do in pico.html. The picture is VICE's `scopegame.c` (GPL 2 or later), so this file comes under the GPL; its source is here, in firmware/common and in the `vice` submodule (`git submodule update --init vice` before `make`).
- **BUBBLE BOBBLE**, level 1 ([firmware/common/bubble](../../firmware/common/bubble/README.md)): the same again, in [js/bubble-wasm.js](../js/bubble-wasm.js), without VICE's file. [js/bubble.js](../js/bubble.js) takes the loading, timing and sound from giana.js.
- **Super Mario Kart** ([firmware/kart](../../firmware/kart/README.md)), for a page of its own, [kart.html](../kart.html) (not linked from index.html): our SNES ([firmware/common/snes](../../firmware/common/snes/README.md)), its picture and its SID writes from the Pico's own files, in [js/kart-wasm.js](../js/kart-wasm.js). No game data: the page ([js/kart.js](../js/kart.js)) gives it the user's ROM (USA), and the twenty tracks are traced there, in a second. The sound side's boot ROM is ours (`ipl.h`). GPL-3.0, for bsnes' DSP-1; to build it, `make get` in [tools/mario-kart](../tools/mario-kart/README.md) first. `node simulator/tools/kart-check.js` compares it with the Mac's programs (`make check` in firmware/kart before).
- **The SIDKick as the SNES' sound chip** ([firmware/sidkick](../../firmware/sidkick/README.md)), for [pico.html](../pico.html): the firmware's own `player.c`, `slink.c` and `schip.c`, in [js/sidkick-wasm.js](../js/sidkick-wasm.js). The worklet gives it the writes the Pico sends over USB. `node simulator/tools/snes-check.js` (run by `make check` in firmware/controller) compares it with the chip on the bus.

| File | What |
| --- | --- |
| [c64-glue.c](c64-glue.c) | The emulator's exports the worklet calls: a file buffer, `load(len, song)`, `play()` (one period of C64 time), `period()`, `clock_hz()`, `pc()`, `mode()`, `strerror_sid()`; and the sound driver's: `drv_init()`, `drv_sfx(e)`, `drv_chime(kind, hour)`, `drv_demo()`, `drv_music()`, `drv_stop_music()`, `drv_tick()`, `drv_clear()`, `drv_tracks()`, `drv_voices()` |
| [scope-glue.c](scope-glue.c) | The picture code's exports: `dl_begin()`, `dl_round()` (the tube's round screen, its radius from `tube_r()`), `dl_gain()` (picture units to the outputs, from `tube_gain(tube, axis)`: 0 the DG7-32, 1 the DG7-74A), shapes (`dl_line`, `dl_ellipse`, `dl_text`, `dl_glyph`), the scenes (`scene_digital` …, `scene_sound` after the `snd_*` setters), the games (`cg_*` CORE GUARD, `br_*` BEAM RUNNER, `rd_*` RING DIVER, `kw_*` KIWI DES SCHICKSALS (`kw_show(i)` shows answer i of `kw_count()` at once): reset, update, then `scene_…` to draw and `sfx_take` for their sound effects), the font's characters and widths; the orbits come back at `dl_items()`, 16 bytes each (struct scope_orbit) |
| [giana-glue.c](giana-glue.c) | GIANA SISTERS' exports: `disk_buf()`, `boot(len)` (0, or why not), `start(go)` (the title, or straight on to stage 1), `play(left, right, down, jump, fire)` or `demo(random)` for a frame, `scene(demo)` to draw, `sid_writes()`, and the `dl_*` that `DisplayList.run()` needs |
| [bubble-glue.c](bubble-glue.c) | BUBBLE BOBBLE's exports, the same but for `start()` and `play(left, right, jump, fire)` |
| [kart-glue.c](kart-glue.c), [kart/](kart) | kart.html's exports: `rom_buf()`, `trace(k)` for each of `tracks()`, `power_on()`, `sram_buf()` (the best times), `frame(pad, us, play)`, `draw()`, `sid_writes()`; and headers in place of the Pico's beam, settings and USB |
| [sidkick-glue.c](sidkick-glue.c) | The SIDKick's exports: `start()`, `heard(sample, adr, val)` (a write on the bus), `run()` (the next 32 stereo samples at 32 kHz), `writes()`, `gaps()`, `late()` |
| [pack.cjs](pack.cjs) | Packs a .wasm into a script as base64 ([js/c64-wasm.js](../js/c64-wasm.js), [js/scope-wasm.js](../js/scope-wasm.js), [js/giana-wasm.js](../js/giana-wasm.js), [js/bubble-wasm.js](../js/bubble-wasm.js), [js/kart-wasm.js](../js/kart-wasm.js), [js/sidkick-wasm.js](../js/sidkick-wasm.js)), so the page needs no fetch and opens from file:// too |
| [Makefile](Makefile) | `make` rebuilds them all; needs Emscripten (`brew install emscripten`) |

The C64 module of the worklet imports three functions from the worklet ([js/sid-worklet.js](../js/sid-worklet.js)):

- `sid_out(reg, value, cycle)`: a SID write and its cycle within the current `play()` call. The
  worklet queues it and plays it at the matching sample, so digis and multi-speed tunes keep their
  timing.
- `sid_in(reg)`: a read of the SID, answered by the simulator's SID model (envelope 3, paddles). Oscillator 3
  comes from the emulator itself, at the exact cycle: the simulator's SID runs behind the emulation, so its
  value would stand still for a whole period.
- `drv_write(reg, value)`: a write of the sound driver, straight to the SID model.

All js/*-wasm.js files are checked in: run `make` again after every change in firmware/common. The picture code loads asynchronously; the page starts its main loop once it is ready (`scopeReady` in display.js). After a change to the picture code, `make check` in firmware/common/scope compares it with the former JavaScript scenes; after one to the sound driver, `make check` in firmware/common/sound.
