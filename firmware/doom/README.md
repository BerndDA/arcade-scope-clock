# Doom on the clock

A firmware of its own for the clock's Pico 2 W: Doom's engine there, its view as strokes ([how it is drawn](../../simulator/tools/doom/README.md)). **So far without a picture:** the engine runs and is measured, the beam stays dark. Not a mode of the clock's firmware, because the flash is too small for both: the shareware WAD alone (4,196,020 bytes) is larger than the Pico's 4 MB, and cut it is 2.2 MB beside 2.7 MB for the clock's tunes, ROMs and games.

```
make backup    # the clock's whole flash (firmware, settings, pairing, files) to build/doom/clock.bin, checked
make flash     # Doom instead; refuses without the backup
make measure   # its numbers over USB, 3 min
make restore   # the clock as it was
make check     # on the Mac: the lean engine draws what the original draws
```

Needs `make get` in [simulator/tools/doom](../../simulator/tools/doom/README.md) (Doom's source and WAD, never in the repo) and the Pico SDK ([../controller/env.sh](../controller/env.sh)). **The backup holds the Wi-Fi password**, so it stays in `build/`. An existing backup is never written over: after changing settings or files on the clock, move the old one away and make a new one. Doom writes only up to 0x2A4000 in the flash; the clock's settings and pairing keys above 0x3FC000 stay where they are.

| File | What |
| --- | --- |
| [engine.txt](engine.txt) | The files taken from doomgeneric, unchanged: all of the game, the BSP, the sprites' list |
| [engine/lite_render.c](engine/lite_render.c) | The renderer without pixels: what is visible, nothing painted |
| [engine/lite_data.c](engine/lite_data.c) | The WAD and the textures, read in place in the flash |
| [engine/lite_system.c](engine/lite_system.c) | The rest of a computer: no files, no settings |
| [engine/flash_tables.h](engine/flash_tables.h) | The monsters' tables (40 KB) stay in the flash |
| [tools/cutwad.py](tools/cutwad.py) | The WAD without what strokes never need: walls' and floors' pictures, full screens, sampled sounds, music |
| [src/main.c](src/main.c), [src/measure.c](src/measure.c) | The firmware; what it measures |
| [tools/measure.py](tools/measure.py), [test/](test) | The numbers over USB beside the Mac's; the checks on the Mac |

GPL-2.0-or-later, as Doom: these files are built into it, or come from it.

## Result (2026-12-23)

**The same picture:** over the game's three demos (10,986 frames, 2.09 million strokes) the lean engine gives exactly the original's strokes (`make check`). **The same game on the Pico:** a checksum over the player, the random numbers, every visible wall piece and sprite of every frame is the Mac's, for the three demos and all nine levels (`make measure`).

**Time**, at 150 MHz, one core, the code in the flash. A frame has 28.6 ms at Doom's 35 a second:

| | Average | 95 % under | Most |
| --- | --- | --- | --- |
| Demo 1, E1M5 | 1.4 ms | 2.0 ms | 4.1 ms |
| Demo 2, E1M3 | 1.3 ms | 2.0 ms | 4.1 ms |
| Demo 3, E1M7 | 1.6 ms | 2.2 ms | 4.3 ms |

About half is the game, half finding what is visible. The strokes (`doomlines.c`) aren't in it. Loading a level takes 9 to 42 ms.

**Memory** is the tight part. Doom's zone (the level, its monsters and things), skill "Ultra-Violence":

| E1M1 | E1M2 | E1M3 | E1M4 | E1M5 | E1M6 | E1M7 | E1M8 | E1M9 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 155 KB | 287 KB | 302 KB | 236 KB | 243 KB | 387 KB | 286 KB | 153 KB | 208 KB |

(1 KB = 1000 bytes; the levels with nobody at the keys for 10 s.) Beside it the engine's and the SDK's own variables, about 123 KB of the 524. The stack: 1.2 KB. So E1M6 fits only just, and with nothing else.

## What the picture needs

- **The level's fixed parts in the flash:** corners, wall pieces, the BSP and the block map never change. In E1M6 they are 121 KB, which leaves 266 KB in RAM, in the others at most 212 KB. `cutwad.py` can lay them out ready to use, with the walls, sides and sectors at a fixed address.
- **`doomlines.c` smaller:** it was written for the Mac and takes 1.55 MB, three times the Pico's RAM: the columns of up to 130 sprites, and bitmaps to trace them. The outlines can be traced beforehand on the Mac and lie in the flash (1.4 MB are free there); then the bitmaps go, and most of the time tracing takes. The columns need a leaner form.
- **Unneeded tables away:** 20 KB of network tics, 11 KB of light tables.
- **The display lists shorter:** the clock's three hold 2048 shapes each (96 KB); Doom's frames have at most about 900 orbits.
- **Nightmare** writes to the monsters' tables, which are in the flash now: not possible until they are copied for it.
