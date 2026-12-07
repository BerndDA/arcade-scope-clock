# C64 emulator (shared)

Just enough of a C64 to play `.sid` files: a 6502 and the parts of the machine that SID tunes use. Plain C with no platform code, so the same files build into:

- the [SID player](../../sid-player/README.md) (nRF52840, Zephyr): the firmware that tests the SID board;
- the [controller](../../controller/) (Pico 2 W), for the clock's sound, once that firmware is written;
- the [simulator](../../../simulator/wasm/README.md), compiled to WebAssembly.

Code that depends on a platform stays in the firmware that uses it: loading files, timing the SID writes and the bus to the SID board.

| File | What |
| --- | --- |
| [c64.h](c64.h) | The interface: load a tune, run it, the SID-write callback |
| [c64.c](c64.c) | Just enough C64: 64 KB RAM, `$01` banking, a stub KERNAL (IRQ and NMI entry and exit), the VIC's raster counter and raster interrupt, both CIAs' timers A and B, PSID/RSID loading |
| [cpu6502.c](cpu6502.c) | NMOS 6502 with the stable undocumented opcodes, one flat switch; c64.c compiles it in, so memory accesses inline |
| [test/](test/) | Host tests, see below |

## Using it

Compile only `c64.c` (it includes `cpu6502.c`) and put this folder on the include path. It is the hot path, so build it with `-O2` even in a size-optimised build. In CMake (Zephyr or the Pico SDK):

```cmake
set(C64_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../common/c64)
target_sources(app PRIVATE ${C64_DIR}/c64.c)
target_include_directories(app PRIVATE ${C64_DIR})
set_source_files_properties(${C64_DIR}/c64.c PROPERTIES COMPILE_OPTIONS "-O2")
```

Two compile switches, both off by default (the SID board):

- `C64_RAW_SID` passes the SID writes on unchanged. Without it, the frequency registers are rescaled for a SID clocked at 1.000 MHz.
- `C64_SID_IN` sends reads of the SID to an outside SID model (`sid_in()`). The SID board is write-only, so without it the paddles read $FF and the other registers 0. Oscillator 3 always comes from the emulator.

The simulator builds with both.

## How it works

- **Pitch:** PHI2 on the SID board is 1.000 MHz, but tunes are written for a PAL C64 at 985 kHz or an NTSC one at 1.023 MHz. The frequency registers are rescaled on the way out, so tunes play in the right key. Envelope times are 1.5 % shorter than on a PAL C64, which you can't hear.
- **Two ways to run a tune.**
  - *Play calls*, for PSID tunes with a play address: init once, then play at the tune's rate (VBI at 50 or 60 Hz, or its CIA timer), with interrupts off.
  - *Real time*, for RSID tunes and PSID tunes with play address 0: the C64 runs without pause, init as its main program. Interrupts come from the CIA timers and the raster compare, NMIs from CIA 2, as on the real machine, so main loops, multi-speed raster tricks and NMI sample players work.
- **Cycle stamps:** every SID write comes with its C64 cycle, so the caller can space the writes as a real C64 would (some sounds rely on it).
- **Idle loops are skipped.** A loop that comes back to the same address with the same registers, without changing memory or touching I/O (`JMP *`, or polling a flag that an interrupt sets), can only end by an interrupt. The emulation jumps straight to the next timer or raster event. That turns most real-time tunes from a full-speed C64 into a few percent of the CPU.
- **Cost:** about 31 CPU clocks per C64 cycle on the nRF52840 (Cortex-M4F at 64 MHz). See the SID player's README for the load of typical tunes.
- **What plays:** PSID tunes, nearly all of HVSC, and most RSID tunes. Not supported:
  - Tunes that read envelope 3 back from the SID board, which is write-only. Oscillator 3 ($D41B) works: the emulator runs its own copy of voice 3's oscillator, cycle by cycle, so players that use it as a timer or random source (speech in Jonah Barrington's Squash, for example) get the right values.
  - Players timed to the exact cycle, that read the CIA timers at a precise bus cycle or jump into the timer registers. The emulator executes whole instructions, not bus cycles.
  - BASIC tunes and MUS files are refused.

After a change here, rebuild the simulator's copy (`make` in [simulator/wasm](../../../simulator/wasm/)) and run the tests.

## Tests on the Mac

`make test` builds and runs both with the Mac's own compiler (`make test` in the SID player's folder does the same):

- `make test-cpu`: Klaus Dormann's 6502 functional test (downloaded on first run), all opcodes and decimal mode.
- `make test-sid`: 10 s of every 40th tune of a local HVSC copy (`HVSC=~/Downloads/C64Music` by default), on all cores, in about a second. It prints how many passed and lists the failures. A tune passes if it plays notes with some volume, or writes samples to the volume register. A tune still running after 20 s is reported as a hang. `build-host/sid_test -v file.sid` dumps a tune's first SID writes.
- `make test-rsid`: the same for just the RSID tunes of the sample.

Last run: the CPU test passes. Of 1528 tunes, 1432 of 1433 PSID tunes and 75 of 82 RSID tunes play (13 more are BASIC tunes, refused). Of the 7 RSID failures, Killer 551 and Monophono are cycle-exact sample players; the other five run into a JAM opcode, not looked into yet.
