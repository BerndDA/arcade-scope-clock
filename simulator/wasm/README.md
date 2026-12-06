# The C64 emulator for the simulator

The simulator's SID player runs the C64 emulator from the SID player firmware
([firmware/sid-player/src/c64.c](../../firmware/sid-player/src/c64.c) and cpu6502.c), compiled to
WebAssembly. The firmware's emulator is tested against the HVSC; the simulator gets the same results
without a second 6502 written in JavaScript.

| File | What |
| --- | --- |
| [glue.c](glue.c) | The exports the worklet calls: a file buffer, `load(len, song)`, `play()` (one period of C64 time), `period()`, `clock_hz()`, `pc()`, `mode()`, `strerror_sid()` |
| [pack.cjs](pack.cjs) | Packs the .wasm into [js/c64-wasm.js](../js/c64-wasm.js) as base64, so the page needs no fetch and opens from file:// too |
| [Makefile](Makefile) | `make` rebuilds js/c64-wasm.js; needs Emscripten (`brew install emscripten`) |

The module imports two functions from the worklet ([js/sid-worklet.js](../js/sid-worklet.js)):

- `sid_out(reg, value, cycle)`: a SID write and its cycle within the current `play()` call. The
  worklet queues it and plays it at the matching sample, so digis and multi-speed tunes keep their
  timing.
- `sid_in(reg)`: a read of the SID, answered by the simulator's SID model (envelope 3, paddles). Oscillator 3
  comes from the emulator itself, at the exact cycle: the simulator's SID runs behind the emulation, so its
  value would stand still for a whole period.

js/c64-wasm.js is checked in: run `make` again only after changing the firmware's emulator.
