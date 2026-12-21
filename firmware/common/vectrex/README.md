# The Vectrex

The clock's own Vectrex: the 6809, the 6522 VIA, the analog side that moves the beam, and the AY-3-8912. Portable C, float only, no platform code. The controller's VECTREX scene runs it ([../../controller](../../controller/README.md#vectrex)), and the host test here runs it on the Mac.

**Where it comes from.** It is a port of [Vectrex_EMU](https://github.com/hugonl31/Vectrex_EMU) (`src/core/vecx.c`, `psg.c`, `e6809.c`; read at 20563d0, 2026-12-21), which grew out of Valavan Manohararajah's vecx. Vectrex_EMU was picked from the emulators there are because its timings were measured on a real Vectrex with test cartridges: the VIA's timer and shift-register quirks, the analog side's delays, the zero reference, the deflection's lag, open bus. Its default settings, the ones fitted to a real Vectrex, are built in as constants. **Licence: GPL-3.0** ([LICENSE](LICENSE)), unlike the rest of the repo (MIT). A firmware built with this folder is GPL-3.0 as a whole.

What comes out is the beam's path, frame by frame: lines with their start, end, brightness and how long they were lit, as the analog side draws them. The phosphor, the tube's look and the overlays are left to the clock's own tube. A frame ends where the game restarts its frame timer, the BIOS's `Wait_Recal`, so a picture never mixes two frames. The sound comes out as samples at 22,050 Hz: the AY plus the DAC's digis.

Left out, because the clock's tube does them or nothing here needs them: the mains hum, the DAC's bit errors, the deflection protect, speech modules, the 3D Imager, the light pen, flash and multi cartridges. A cartridge can be up to 64 KB: above 32 KB it has two banks, switched on PB6.

| File | |
| --- | --- |
| [vectrex.h](vectrex.h), [vectrex.c](vectrex.c) | The machine: the bus, the VIA, the analog side, the AY, the frames and the sound |
| [e6809.h](e6809.h), [e6809.c](e6809.c) | The 6809 from Vectrex_EMU, changed for the clock: no stdio, the bus straight into `vectrex.c`, RAM writes with an undo log, `e6809_run` for a series of instructions |
| [test/vectrex_test.c](test/vectrex_test.c) | The host test and benchmark |

## How it runs on the clock

A Vectrex frame is 30,000 cycles at 1.5 MHz, so the Pico has 20 ms for each one. Vectrex_EMU steps the 6809, the VIA and the analog side together, one cycle at a time; that took 96 ms a frame on the Pico. Four changes bring it below 20. The first three don't change a cycle of the result; the fourth changes it only within rounding:

- **The bus.** The 6809 reads and writes the VIA in an instruction's last cycle. Each instruction runs once as a trial, with RAM writes going to an undo log. If it touched only RAM, the BIOS and the cartridge, the trial was the real run. If it touched the VIA, the RAM is restored, the VIA catches up to the instruction's last cycle, and the instruction runs again. Reads of VIA registers that can't change by then (peeks) count as good trials. `e6809_run` runs instructions in a row until one touches the VIA or the VIA has something due.
- **The VIA in bulk.** The VIA lags behind the 6809 and catches up only when it is read or written or has something due: a timer running out, or the shift register's bits. Quiet stretches are skipped in one go.
- **The analog side apart.** The analog side never acts back on the 6809 or the VIA; it only takes what the VIA puts out. So the VIA logs every change of those outputs (the DAC, Z's hold, the mux, /ZERO, /RAMP, /BLANK) as a word with its cycle, in a ring of 512. The analog side works through the log afterwards. On the controller (`vx_setup.apart`) it does that on core 1, between the beam's refills ([beam.c](../../controller/src/output/beam.c), `beam_core1_job`). The ring and the frames pass between the cores with atomics, and a frame being drawn is held (`vx_frame_hold`) while core 1 waits with the next.
- **Spans.** Within a stretch where the inputs don't change, every delay tap changes at most once. In such a stretch the integrators, the zero reference's RC and the deflection's lag have a closed form (powers by squaring, no `powf`), so a rest or a long line is computed in a few steps rather than cycle by cycle. These come out within rounding of the cycle-by-cycle result: at most 1 unit off in 781,501 lines over a minute.

The AY's quiet ticks are batched too, with exact float sums, so the sound stays bit for bit the same.

**Measured** on the clock (2026-12-22, Mine Storm in attract mode, Wi-Fi and the pad on): the 6809 and the VIA take 16.8 ms a frame on average on core 0, and 19.2 ms at most. The analog side takes about 11 ms on core 1. No lines are dropped and no beam refill is late. With so little room, the 6809 runs from the flash (20 KB; in RAM it was no faster) and the rest from RAM; see [CMakeLists.txt](../../controller/CMakeLists.txt). On the Mac a frame takes 0.18 ms. The margin is thin ([#16](https://github.com/BerndDA/arcade-scope-clock/issues/16)); cartridges haven't run yet ([#15](https://github.com/BerndDA/arcade-scope-clock/issues/15)).

## The test on the Mac

The ROMs aren't in the repo. `build/vectrex/bios.bin` (8 KB) is where the test looks first.

```sh
make check [SECONDS=60] [CART=game.bin]   # with the sanitizers: what it draws, the sound, unknown opcodes
make bench [SECONDS=60] [CART=game.bin]   # the same at -O2: the time a frame takes
make check SVG=dir                        # pictures of some frames
make bench DIGEST=file / REF=file         # a hash of every frame (lines, sound, PC) / compared with one: the first frame that differs
make bench LINES=file / LREF=file [TOL=8] # every line written out / compared: sound and PC exactly, lines within TOL
make bench ASYNC=1 ...                    # the analog side in a thread of its own, as on core 1
```

A change to the speed-ups must keep the sound and the PC the same as before (`LREF`, recorded beforehand), with the lines within 1. A change to the emulation itself shows up there as a difference, and that is intended.
