# The Vectrex

The clock's own Vectrex: the 6809, the 6522 VIA, the analog side that moves the beam, and the AY-3-8912. Portable C, float only, no platform code. The controller's VECTREX scene runs it ([../../controller](../../controller/README.md#vectrex)), and the host test here runs it on the Mac.

**Where it comes from.** It is a port of [Vectrex_EMU](https://github.com/hugonl31/Vectrex_EMU) (`src/core/vecx.c`, `psg.c`, `e6809.c`; read at 20563d0, 2026-12-21), which grew out of Valavan Manohararajah's vecx. Vectrex_EMU was picked from the emulators there are because its timings were measured on a real Vectrex with test cartridges: the VIA's timer and shift-register quirks, the analog side's delays, the zero reference, the deflection's lag, open bus. Its default settings, the ones fitted to a real Vectrex, are built in as constants. **Licence: GPL-3.0** ([LICENSE](LICENSE)), unlike the rest of the repo (MIT). A firmware built with this folder is GPL-3.0 as a whole.

What comes out is the beam's path, frame by frame: lines with their start, end, brightness and how long they were lit, as the analog side draws them. The phosphor, the tube's look and the overlays are left to the clock's own tube. A frame ends where the game restarts its frame timer, the BIOS's `Wait_Recal`, so a picture never mixes two frames. The sound comes out two ways. As samples at 22,050 Hz, the AY plus the DAC's digis, exactly as Vectrex_EMU computes them. Or as the AY's register writes with their cycles (`vx_psg_writes`), for [ay2sid.c](ay2sid.c), which plays them on a SID; the samples can then be switched off (`vx_audio_synth`).

Left out, because the clock's tube does them or nothing here needs them: the mains hum, the DAC's bit errors, the deflection protect, speech modules, the 3D Imager, the light pen, flash and multi cartridges. A cartridge can be up to 64 KB: above 32 KB it has two banks, switched on PB6.

| File | |
| --- | --- |
| [vectrex.h](vectrex.h), [vectrex.c](vectrex.c) | The machine: the bus, the VIA, the analog side, the AY, the frames and the sound |
| [ay2sid.h](ay2sid.h), [ay2sid.c](ay2sid.c) | The AY on a SID: its register writes as SID writes, a few hundred a second instead of a stream of samples (below) |
| [e6809.h](e6809.h), [e6809.c](e6809.c) | The 6809 from Vectrex_EMU, changed for the clock: no stdio, the bus straight into `vectrex.c`, RAM writes with an undo log, `e6809_run` for a series of instructions |
| [test/vectrex_test.c](test/vectrex_test.c) | The host test and benchmark |

## How it runs on the clock

A Vectrex frame is 30,000 cycles at 1.5 MHz, so the Pico has 20 ms for each one. Vectrex_EMU steps the 6809, the VIA and the analog side together, one cycle at a time; that took 96 ms a frame on the Pico. Four changes bring it below 20. The first three don't change a cycle of the result; the fourth changes it only within rounding:

- **The bus.** The 6809 reads and writes the VIA in an instruction's last cycle. Each instruction runs once as a trial, with RAM writes going to an undo log. If it touched only RAM, the BIOS and the cartridge, the trial was the real run. If it touched the VIA, the RAM is restored, the VIA catches up to the instruction's last cycle, and the instruction runs again. Reads of VIA registers that can't change by then (peeks) count as good trials. `e6809_run` runs instructions in a row until one touches the VIA or the VIA has something due.
- **The VIA in bulk.** The VIA lags behind the 6809 and catches up only when it is read or written or has something due: a timer running out, or the shift register's bits. Quiet stretches are skipped in one go.
- **The analog side apart.** The analog side never acts back on the 6809 or the VIA; it only takes what the VIA puts out. So the VIA logs every change of those outputs (the DAC, Z's hold, the mux, /ZERO, /RAMP, /BLANK) as a word with its cycle, in a ring of 512. The analog side works through the log afterwards. On the controller (`vx_setup.apart`) it does that on core 1, between the beam's refills ([beam.c](../../controller/src/output/beam.c), `beam_core1_job`). The ring and the frames pass between the cores with atomics, and a frame being drawn is held (`vx_frame_hold`) while core 1 waits with the next.
- **Spans.** Within a stretch where the inputs don't change, every delay tap changes at most once. In such a stretch the integrators, the zero reference's RC and the deflection's lag have a closed form (powers by squaring, no `powf`), so a rest or a long line is computed in a few steps rather than cycle by cycle. These come out within rounding of the cycle-by-cycle result: at most 1 unit off in 781,501 lines over a minute.

The AY's quiet ticks are batched too, with exact float sums, so the sound stays bit for bit the same.

**Measured** on the clock (2026-12-22, Mine Storm in attract mode, Wi-Fi and the pad on): the 6809 and the VIA take 16.8 ms a frame on average on core 0, and 19.2 ms at most. The analog side takes about 11 ms on core 1. No lines are dropped and no beam refill is late. With so little room, the 6809 runs from the flash (20 KB; in RAM it was no faster) and the rest from RAM; see [CMakeLists.txt](../../controller/CMakeLists.txt). On the Mac a frame takes 0.18 ms.

**Too slow in play.** In Mine Storm's play, with several mines, the game works the VIA about 2.5 times as much as in attract mode (2,700 stops of the 6809 a frame against 1,300, 3,000 single VIA steps against 1,100). On the Mac that costs nothing extra, but on the Pico a frame then takes about 23 ms on core 0 and about 16 ms on core 1, so the game runs at about 85 % of its speed ([#16](https://github.com/BerndDA/arcade-scope-clock/issues/16)); cartridges haven't run yet ([#15](https://github.com/BerndDA/arcade-scope-clock/issues/15)).

## The AY on a SID

On the clock the samples were a problem: 22,050 writes a second to the SID board, and a gap whenever the emulator fell behind, which it does in busy scenes ([#16](https://github.com/BerndDA/arcade-scope-clock/issues/16)). So the controller plays the AY's registers on the SID instead. The Vectrex sets them about once a frame (Mine Storm: about 20 writes a second on the SID; Hyperchase, whose engine is switched by its tones, about 200). Nothing can run dry: when the emulator is slow, the music is slow with it. The SID writes go out 30 ms behind the emulator, timed by their cycle.

It sounds similar, not the same, as the AY and the SID differ:

- **Tone and noise.** A tone is a pulse wave at 50 %, at its pitch; above the SID's 3.9 kHz it drops an octave. Noise is the SID's noise at the AY's noise rate.
- **Both in a channel.** There the AY's tone switches the noise on and off. Up to 400 Hz (Hyperchase's engine: two channels at 24 to 60 Hz) the voice does the same: its wave changes between noise and a pulse that stays low, so the engine's hum is there. A faster tone (some of Mine Storm's effects) goes to the voice of a silent channel, and the noise gets a little quieter; with no silent channel only the noise would be heard, which didn't happen in two minutes of any of the four games tried.
- **Volume.** The SID has one volume for all, so a channel's volume becomes the voice's sustain level. The AY's 16 levels are logarithmic and the SID's linear, so a table maps them to the same loudness. A level goes down at once (decay 6 ms); up only with a new attack (2 ms to full, then down to it), which is where notes start anyway.
- **The AY's envelope.** One fall or rise becomes the SID's decay or attack at the nearest rate. A repeating one restarts the SID's envelope every period. One at the pitch of a note, with no tone or noise on (a "buzzer"), becomes the SID's sawtooth or triangle at that pitch. Mine Storm, Rip Off and the others use only the single fall; on the simulator's SID it keeps within 5 dB of the AY's. The repeating ones are untested so far ([#15](https://github.com/BerndDA/arcade-scope-clock/issues/15)).
- **Samples.** A game that plays samples through the DAC can't go on the SID. The controller notices (more than 40 changes of the DAC on the sound line in a frame) and from then on plays the samples as a digi, as before.

## The test on the Mac

The ROMs aren't in the repo. `server/vectrex/bios.bin` (8 KB) is where the test looks first.

```sh
make check [SECONDS=60] [CART=game.bin]   # with the sanitizers: what it draws, the sound, unknown opcodes
make bench [SECONDS=60] [CART=game.bin]   # the same at -O2: the time a frame takes
make sound [SECONDS=60] [CART=game.bin]   # WAVs in build-host: the AY, the SID, and both in turn (sound-ab.wav)
make check SVG=dir                        # pictures of some frames
make bench DIGEST=file / REF=file         # a hash of every frame (lines, sound, PC) / compared with one: the first frame that differs
make bench LINES=file / LREF=file [TOL=8] # every line written out / compared: sound and PC exactly, lines within TOL
make bench ASYNC=1 ...                    # the analog side in a thread of its own, as on core 1
make bench PRESS=200,250 PERSEC=1         # no input but button 4 at those frames; each second's time a frame, to find heavy parts
make check SIDOUT=file                    # the AY as SID writes (ay2sid.c) into the file; how many, and the DAC's changes
```

A change to the speed-ups must keep the sound and the PC the same as before (`LREF`, recorded beforehand), with the lines within 1. A change to the emulation itself shows up there as a difference, and that is intended.
