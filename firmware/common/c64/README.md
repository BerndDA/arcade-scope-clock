# C64 emulator (shared)

Just enough of a C64 to play `.sid` files: a 6502 and the parts of the machine that SID tunes use. Plain C with no platform code, so the same files build into:

- the [controller](../../controller/README.md#sid-tunes) (Pico 2 W): SID TUNES, with the flat 64 KB RAM;
- the [simulator](../../../simulator/wasm/README.md), compiled to WebAssembly.

Code that depends on a platform stays in the firmware that uses it: loading files, timing the SID writes and the bus to the SID board.

| File | What |
| --- | --- |
| [c64.h](c64.h) | The interface: load a tune, run it, the SID-write callback |
| [c64.c](c64.c) | Just enough C64: 64 KB RAM, `$01` banking, a stub KERNAL (IRQ and NMI entry and exit), the VIC's raster counter and raster interrupt, both CIAs' timers A and B, PSID/RSID loading |
| [cpu6502.c](cpu6502.c) | NMOS 6502 with the stable undocumented opcodes, one flat switch; c64.c compiles it in, so memory accesses inline |
| [d64.c](d64.c), [d64.h](d64.h) | The programs on a D64 disk image, for the games' start ([../giana](../giana/README.md), [../bubble](../bubble/README.md), [../frogger](../frogger/README.md), [../boulder](../boulder/README.md), [../thrust](../thrust/README.md)); compiled only there |
| [c64pic.c](c64pic.c), [c64pic.h](c64pic.h) | The C64's screen as it is, as 200 lines for the controller's `vfill.c`, for a game that isn't drawn as strokes ([../thrust](../thrust/README.md), whose `make check` tests it) |
| [test/](test/) | Host tests, see below |

## Using it

Compile only `c64.c` (it includes `cpu6502.c`) and put this folder on the include path. It is the hot path, so build it with `-O2` even in a size-optimised build. In CMake (Zephyr or the Pico SDK):

```cmake
set(C64_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../common/c64)
target_sources(app PRIVATE ${C64_DIR}/c64.c)
target_include_directories(app PRIVATE ${C64_DIR})
set_source_files_properties(${C64_DIR}/c64.c PROPERTIES COMPILE_OPTIONS "-O2")
```

Load a tune with `c64_reset()`, then `c64_load(load, data, len)` (in pieces if need be; the pointer `c64_reset()` returns works too, but not with `C64_PAGED`), then `c64_start()`. `c64_sid_regs()` gives the SID registers as the tune wrote them, before any rescaling, for a picture.

Five compile switches, all off by default (the SID board):

- `C64_RAW_SID` passes the SID writes on unchanged. Without it, the frequency registers are rescaled for a SID clocked at 1.000 MHz.
- `C64_SID_IN` sends reads of the SID to an outside SID model (`sid_in()`). The SID board is write-only, so without it the paddles read $FF and envelope 3 reads 0. Oscillator 3 always comes from the emulator, and so do the write-only registers: they read the last byte written to the SID, as on a real C64, where it lingers on the bus for about 7400 cycles. Players use that for read-modify-write: Fred Gray's Hysteria starts its notes with `STA $D404` and `INC $D404`.

- `C64_PAGED` keeps the RAM in 256-byte pages from the platform (`c64_set_pager(alloc, release)`), for a board without 64 KB to spare. A page is taken when a tune first writes something other than 0 to it; one never written reads 0, as the flat RAM after a reset. `c64_reset()` gives them all back. If the platform has no page left, the write is lost and `c64_pages_short()` says so. In the HVSC sample a tune needs 19 pages (4.75 KB) at the median, 46 for 90 % of them, 178 for 99 %.

- `C64_GAME` runs a whole game, not only its music, from the state of a C64 that has loaded it: `c64_game_start()`, then `c64_game_frame(joystick)` 50 times a second. It adds the VIC-II's registers, the cycles the VIC-II takes from the CPU for characters and sprites, colour RAM (Giana notes there which blocks are used up), sprites touching each other (`$D01E`), a joystick in port 2, a typed key (GETIN, `c64_key()`) and the keys space, RUN/STOP, 1 and 2 for a program that reads the keyboard itself (`c64_keys()`). No picture: `c64_on_line()` calls back at each raster line, to look at memory and registers as the VIC-II would. The controller's [GIANA SISTERS](../../controller/README.md#giana-sisters) uses it, through [../giana](../giana/README.md). Tunes play as before. A game that needs the C64's own ROMs (FROGGER is compiled BASIC) gets them with `c64_game_roms()` after `c64_reset()`, 16 KB read in place; they aren't in the repo. `c64_game_port_1()` puts the joystick in port 1 (BOULDER DASH), `c64_key_down()` presses any key, and `c64_game_ground()` looks for sprites touching the background, too (`$D01F`: THRUST; off, it reads 0 as before and costs nothing).

- `C64_GAME_BOOT`, with `C64_GAME`, starts a program from its file, without any ROM: `c64_game_boot()` sets the machine up as after a reset and does what RUN would (the SYS in the BASIC line). Where an unpacker ends in BASIC's RUN, it does that again; other BASIC and KERNAL routines return at once, so a program that loads more from the disk doesn't work. `c64_space()` is the space bar, `c64_game_save()` takes the state for `c64_game_start()`. The Mac and the simulator use it to get a game to its first stage; the clock doesn't need it.

The simulator builds with `C64_RAW_SID` and `C64_SID_IN`. Nothing builds with `C64_PAGED` now (the ESP32 XY game did).

## How it works

- **Pitch:** PHI2 on the SID board is 1.000 MHz, but tunes are written for a PAL C64 at 985 kHz or an NTSC one at 1.023 MHz. The frequency registers are rescaled on the way out, so tunes play in the right key. Envelope times are 1.5 % shorter than on a PAL C64, which you can't hear. A build can set another PHI2 with `-DC64_OUT_CLOCK_HZ=...`: the controller's SIDKick build runs it at 986,842 Hz ([../../controller](../../controller/README.md#without-the-sid-board-a-sidkick-pico)).
- **Two ways to run a tune.**
  - *Play calls*, for PSID tunes with a play address: init once, then play at the tune's rate (VBI at 50 or 60 Hz, or its CIA timer), with interrupts off.
  - *Real time*, for RSID tunes and PSID tunes with play address 0: the C64 runs without pause, init as its main program. Interrupts come from the CIA timers and the raster compare, NMIs from CIA 2, as on the real machine, so main loops, multi-speed raster tricks and NMI sample players work.
- **Cycle stamps:** every SID write comes with its C64 cycle, so the caller can space the writes as a real C64 would (some sounds rely on it).
- **Idle loops are skipped.** A loop that comes back to the same address with the same registers, without changing memory or touching I/O (`JMP *`, or polling a flag that an interrupt sets), can only end by an interrupt. The emulation jumps straight to the next timer or raster event. That turns most real-time tunes from a full-speed C64 into a few percent of the CPU.
- **Cost:** about 31 CPU clocks per C64 cycle on the nRF52840 (Cortex-M4F at 64 MHz).
- **What plays:** PSID tunes, nearly all of HVSC, and most RSID tunes. Not supported:
  - Tunes that read envelope 3 back from the SID board, which is write-only. Oscillator 3 ($D41B) works: the emulator runs its own copy of voice 3's oscillator, cycle by cycle, so players that use it as a timer or random source (speech in Jonah Barrington's Squash, for example) get the right values.
  - Players timed to the exact cycle, that read the CIA timers at a precise bus cycle or jump into the timer registers. The emulator executes whole instructions, not bus cycles.
  - BASIC tunes and MUS files are refused.

After a change here, rebuild the simulator's copy (`make` in [simulator/wasm](../../../simulator/wasm/)) and run the tests.

## Tests on the Mac

`make test` builds and runs both with the Mac's own compiler:

- `make test-cpu`: Klaus Dormann's 6502 functional test (downloaded on first run), all opcodes and decimal mode.
- `make test-sid`: 10 s of every 40th tune of a local HVSC copy (`HVSC=~/Downloads/C64Music` by default), on all cores, in about a second. It prints how many passed and lists the failures. A tune passes if it plays notes with some volume, or writes samples to the volume register. A tune still running after 20 s is reported as a hang. `build-host/sid_test -v file.sid` dumps a tune's first SID writes.
- `make test-rsid`: the same for just the RSID tunes of the sample.
- `make test-paged`: the sample with flat RAM and with `C64_PAGED`. Every tune must write the same (a hash over every write and its cycle), then it prints how many pages the tunes used.

Last run: the CPU test passes. Of 1528 tunes, 1432 of 1433 PSID tunes and 75 of 82 RSID tunes play (13 more are BASIC tunes, refused). Of the 7 RSID failures, Killer 551 and Monophono are cycle-exact sample players; the other five run into a JAM opcode, not looked into yet. With `C64_PAGED` all 1528 tunes write exactly the same as with flat RAM.
