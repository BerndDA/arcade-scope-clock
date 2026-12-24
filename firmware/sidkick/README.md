# The SIDKick pico as the SNES' sound chip

The SIDKick pico in the SID board's socket (an RP2350 with 2 MB of flash, the DAC version) keeps its own firmware, the SID, and gets a second one: the sound chip of the SNES, for Super Mario Kart ([../kart](../kart)). The clock switches between them over the SID's bus. State and what is open: [#19](https://github.com/BerndDA/arcade-scope-clock/issues/19).

**On the chip so far** (2026-12-24): the tryout firmware reads all writes of the clock's `@sidtest`, each once and in order, and the sound chip calculates the same as on the Mac: a second of its hardest sound in 0.85 s at 150 MHz; the DAC plays a tone. The second firmware is written, tested on the Mac, and runs from the RAM: in races on the clock none of 670,000 writes lost, core 1 busy 40 to 49 %, the sound never late. Loader and second firmware are in its flash, the game switches it over, and the clock's own firmware back to the SID, whose tunes and radio sound as before. **Not yet tried:** `make unflash` on the chip.

| Where in the flash | What |
| --- | --- |
| `0x10000000` | The SIDKick's own firmware, as and where it was: it writes its settings to fixed places. Only its start address leads to the loader (three bytes) |
| `0x10100000` | Ours, up to 960 KB |
| `0x101F0000` | The loader ([src/loader.c](src/loader.c)), one sector |

**Which one starts:** after power on always the SID, at once. To the SNES: the clock starts the chip anew (`$FF`, `$FB` to `$D41F`; `$FC`, `$F9`, as at the end of the web radio, only sets firmware 0.30 up anew, without the loader: found in its code), and the loader then looks at the bus for 60 ms; if the clock says `SNES` there, ours starts. The game says it for 0.65 s at its start (`SID_BUS_SNES` in [sid_bus.c](../controller/src/sound/sid_bus.c); the clock's SNES TUNES by `sid_bus_snes`), and after power on once more at 1.2 s, when the SIDKick is up for sure. Back: `$FC`, `$F9`, which start the chip anew when ours runs. So the clock's own firmware, which sends them at its start, needs no change.

**The protocol** is in [slink.h](../common/snes/slink.h), both ends of it, tested on the Mac (`make check` in [../common/snes](../common/snes)). Nothing comes back over the bus: a lost write is noticed by the count in the address, and everything is repeated within 11 s.

## Its parts

[src/bus.pio](src/bus.pio) looks at the bus once each PHI2 cycle and hands over what comes with CS# low; [src/bus.c](src/bus.c) gives each write its time. [src/dac.c](src/dac.c) plays 32,000 stereo samples a second. [src/player.c](src/player.c) makes samples of the writes, each heard 4 ms after it came, so that their distances stay; [src/main.c](src/main.c) has it on core 1, bus and USB on core 0. It is silent when no write comes for 0.3 s, and when what comes isn't our protocol but a SID's notes. Both sides play the same, half left, half right, until `m`: only one may be connected. The RGB LED is switched off at the start; else it keeps the colour it had. Pins: [src/pins.h](src/pins.h), found on the chip. `player.c` also runs in the clock's viewer page, as WebAssembly: after a change, `make` in [../../simulator/wasm](../../simulator/wasm). **Not those of the published source**, which is for another board: it has an output where this one has PHI2.

## Commands

| Command | What |
| --- | --- |
| `make loader` | To `build/`: `start.bin` (the first 4 KB with the new start address), `loader.bin`, and `original.bin` (the first 4 KB as they were). From the backup; nothing is sent |
| `make image` | `build/flash.bin`: the whole flash as it shall be, from the backup, ours and the loader. Nothing is sent |
| `make check-loader` | The loader's code in an emulated processor ([test/loader.py](test/loader.py)): which firmware starts in which case, pins and clocks left as they were; and `flash.py` against a file, cut off at each write |
| `make flash` | Ours and the loader into the flash, the SIDKick in its boot mode ([tools/flash.py](tools/flash.py)). It writes only if the flash is what the backup has, the start address last, and reads all again |
| `make unflash` | Out again: the flash as in the backup |
| `make tryout` | Loads [src/tryout.c](src/tryout.c) into the SIDKick's RAM (in its boot mode) and starts it; its flash stays untouched, and switched off and on it is the SID again. Over USB, a letter each: `d` and `p` the pins, `w` the bus' writes, `t` a tone on the DAC, `s` the sound chip's speed, `b` back to the boot mode |
| `make run` | Loads the sound chip into the RAM and starts it, the flash untouched as well; if a firmware of ours is running, it is sent to the boot mode first. Over USB: `s` writes, losses, load, loudest sample since the last `s`; `m` one side or two; `+` `-` the volume; `b`; `?`. From the RAM it ignores the clock's call back to the SID: it would be gone |
| `make check` | The game in our console, the clock's end ([../kart/src/sound_snes.c](../kart/src/sound_snes.c)), the bus with its times and `player.c`, beside a chip told directly; `WAV=1`: to be heard, `build/player.wav`. And the checksum the tryout's `s` must report |

[tools/image.py](tools/image.py) checks the backup first: the right firmware, nothing in the upper half, no hash or signature over the start address.

## Backup and boot mode

The whole flash as it came (SKpico 0.30, whose source isn't published) is in `build/sidkick/sidkick-original.bin`, not in the repo. **Boot mode:** the BOOT jumper on when the SID board gets its power, the SIDKick on USB (its 5 V pin stays open); afterwards jumper off, power off and on. It is in the chip's ROM, so no firmware can lock it. The SID firmware itself doesn't use USB.

Always name the chip to picotool, since the clock is a Pico, too, and never `-f`: `picotool load -v build/sidkick/sidkick-original.bin -t bin -o 0x10000000 --ser FE07A113D0193951` writes everything back.
