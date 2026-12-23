# The SIDKick pico as the SNES' sound chip

The SIDKick pico in the SID board's socket (an RP2350 with 2 MB of flash, the DAC version) keeps its own firmware, the SID, and gets a second one: the sound chip of the SNES, for Super Mario Kart ([../kart](../kart)). The clock switches between them over the SID's bus. State and what is open: [#19](https://github.com/BerndDA/arcade-scope-clock/issues/19).

**On the chip so far** (2026-12-24, from its RAM, the flash untouched): the tryout firmware reads all writes of the clock's `@sidtest`, each once and in order, and the sound chip calculates the same as on the Mac: a second of its hardest sound in 0.85 s at 150 MHz. **Not yet:** the DAC, the loader, the second firmware (not written).

| Where in the flash | What |
| --- | --- |
| `0x10000000` | The SIDKick's own firmware, as and where it was: it writes its settings to fixed places. Only its start address leads to the loader (three bytes) |
| `0x10100000` | Ours, up to 960 KB |
| `0x101F0000` | The loader ([src/loader.c](src/loader.c)), one sector |

**Which one starts:** after power on always the SID, at once. To the SNES: the clock lets the SID firmware start anew (`$FC`, `$F9` to `$D41F`, as it does at the end of the web radio), and the loader then looks at the bus for 60 ms; if the clock says `SNES` there, ours starts. Back: the same two writes. So the clock's own firmware, which sends them at its start, needs no change.

**The protocol** is in [slink.h](../common/snes/slink.h), both ends of it, tested on the Mac (`make check` in [../common/snes](../common/snes)). Nothing comes back over the bus: a lost write is noticed by the count in the address, and everything is repeated within 11 s.

## Its parts

[src/bus.pio](src/bus.pio) looks at the bus once each PHI2 cycle and hands over what comes with CS# low; [src/bus.c](src/bus.c) gives each write its time. [src/dac.c](src/dac.c) plays 32,000 stereo samples a second. Pins: [src/pins.h](src/pins.h), found on the chip. **Not those of the published source**, which is for another board: it has an output where this one has PHI2.

## Commands

| Command | What |
| --- | --- |
| `make loader` | To `build/`: `start.bin` (the first 4 KB with the new start address), `loader.bin`, and `original.bin` (the first 4 KB as they were). From the backup; nothing is sent |
| `make tryout` | Loads [src/tryout.c](src/tryout.c) into the SIDKick's RAM (in its boot mode) and starts it; its flash stays untouched, and switched off and on it is the SID again. Over USB, a letter each: `d` and `p` the pins, `w` the bus' writes, `t` a tone on the DAC, `s` the sound chip's speed, `b` back to the boot mode |
| `make check` | The checksum `s` must report, from the Mac |

[tools/image.py](tools/image.py) checks the backup first: the right firmware, nothing in the upper half, no hash or signature over the start address.

## Backup and boot mode

The whole flash as it came (SKpico 0.30, whose source isn't published) is in `build/sidkick/sidkick-original.bin`, not in the repo. **Boot mode:** the BOOT jumper on when the SID board gets its power, the SIDKick on USB (its 5 V pin stays open); afterwards jumper off, power off and on. It is in the chip's ROM, so no firmware can lock it. The SID firmware itself doesn't use USB.

Always name the chip to picotool, since the clock is a Pico, too, and never `-f`: `picotool load -v build/sidkick/sidkick-original.bin -t bin -o 0x10000000 --ser FE07A113D0193951` writes everything back.
