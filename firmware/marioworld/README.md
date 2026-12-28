# Super Mario World on the clock

Super Mario World played on the clock's own Pico 2 W, the way of [F-Zero](../fzero/README.md): the SNES' processors ([../common/snes](../common/snes)) and [the game as strokes](../../simulator/tools/mario-world/README.md) on core 0, 60 times a second, the beam on core 1, the ODROID-GO gamepad over Bluetooth, the game's own sound by a SIDKick with [our SNES firmware](../sidkick/README.md). A program of its own.

**State (2026-12-26): runs on the clock, the game at full speed.** In the fullest levels a few pictures are left out. GAMES in the clock's menu, MARIO WORLD, starts it. It takes the games' place in the flash; the ones that aren't there come from [the clock's server](../controller/README.md#files-from-a-server) ([../boot](../boot/README.md)).

```
make check     # on the Mac: 110 scenes drawn from our console, on one sheet: build/marioworld/stills/all.png; the processors as split for the Pico
make build     # build/scope_mworld.uf2
make flash     # the game into the games' place, and start it; the clock stays. And a copy for the clock's server
make image     # only that copy: the clock loads it when MARIO WORLD is chosen
make measure   # the tests' run on the Pico: its checksums beside the Mac's, its times
make viewer    # the picture and the sound live on the Mac, over USB, in Chrome
```

Needs `make get` in [simulator/tools/mario-kart](../../simulator/tools/mario-kart/README.md), the ROM as in [simulator/tools/mario-world](../../simulator/tools/mario-world/README.md), the Pico SDK ([../controller/env.sh](../controller/env.sh)) and the boot loader ([../boot](../boot/README.md)). The game is the owner's and never in the repo; neither are the traced backgrounds or the built firmware, which has the game in it.

| Button | |
| --- | --- |
| D-pad | walk, climb, duck |
| A | jump (the SNES' B) |
| B | run, grab (Y) |
| MENU | spin jump (A) |
| VOLUME, SELECT | the item in reserve (Select) |
| START | pause; START or SELECT held for 1.5 s: back to the clock |

| File | What |
| --- | --- |
| [src/main.c](src/main.c) | The firmware: main loop, the pad's buttons, console, the lines that core 1 follows |
| [src/scene.c](src/scene.c) | The strokes, by the Mac tool's `smwlines.c`, `smwhero.c` and `smwmenus.c`; also for the Mac |
| [src/rom.S](src/rom.S), [src/far.S](src/far.S) | The game and the backgrounds, always at the same place in the flash |
| [tools/far.c](tools/far.c) | The backgrounds of all rooms traced on the Mac beforehand |
| [hot65.txt](hot65.txt), [hotspc.txt](hotspc.txt) | Which of the processors' instructions stay in the RAM: `make hot` |
| [tools/stills.js](tools/stills.js), [test/scene.c](test/scene.c), [test/run.c](test/run.c) | The checks on the Mac |

From Mario Kart come `picture.c` and `sound_snes.c`, what it keeps goes by [saves.c](../common/boot/saves.c), from Doom the picture over USB, from the clock the beam, the pad, the SID's bus and the settings.

The console, by `PRODUCT="Arcade Scope MWorld" python3 ../doom/tools/say.py SECONDS TEXT ...`: `s` statistics, `tXX` straight to a level (its number on the maps, two hexadecimal digits), `fXX` there and flown through, `n` switched off and on, `kB` a button (B Y s select S start u d l r A X L R), `T` and `W` the picture for the tube or a scope, `p` the picture as text, `m` the tests' run, `c` back to the clock.

## What it takes

- **The backgrounds** are made beforehand: finding their borders takes 1.6 MB for a moment. The 512 rooms have 81 of them, 197 KB, found again by where the layer comes from, its tiles, its colours and the sky.
- **Scenery and maps** are followed on core 1, beside the beam (up to 96 ms for a map); the old lines stay until the new ones are there. A piece's pixels are drawn by core 0 before that, 72 rows a picture, and the next piece to each side before one sees it. New figures are followed at once, some 1.5 ms each: several new ones together make the longest pictures.
- **RAM:** 500 of 512 KB. **Flash:** 1.84 MB with the ROM and the backgrounds.
- **Orbits:** up to 590 a picture (`PIC_ORBITS`; Kart, too, F-Zero 490), only above that are the strokes made darker. The beam runs free of the game: at the end of a list it takes the newest one, or the same again. Up to 520 orbits it keeps up with the game's 60 pictures a second; 590 are shown 53 times a second, less the dark orbits of long jumps, and the game's pictures in between are left out, some 7 a second, which may show as a slight jerk when scrolling. The fullest scene of `make check` in [the Mac's tool](../../simulator/tools/mario-world/README.md) has 527 (level `3E`), so none is made darker now. Measured (2026-12-28): on the Pico none darker in `3E`, `04` and `0F`; `3E` through the beam's own code on the Mac, at the default settling time, needs at most 541 orbits with the jumps, 57.7 pictures a second, and no picture of the game is skipped.
- **What the game saves**, the cartridge's 2 KB, goes the way of [Mario Kart's best times](../kart/README.md): on the clock's server (`state/mworld`), handed over in the RAM ([../common/boot/carry.h](../common/boot/carry.h)). A power cut loses what the clock hasn't sent yet. The tests' run and a level reached by `t` or `f` neither read nor write it.

## Result (2026-12-27)

**The same game:** over the tests' run of 3,400 frames (`m`) the console's memory has the Mac's 17 checksums.

**Time** a frame, at 150 MHz, in ms (average, most), with the sound. 60 frames a second leave 16.6. Flying through a level (`fXX`), which brings new scenery and figures faster than playing does:

| Level | Game | Picture | Pictures left out |
| --- | --- | --- | --- |
| 3E | 5.1, 7.0 | 6.5, 11.6 | 0 of 616 |
| 0F | 4.8, 6.7 | 6.4, 11.8 | 0 of 618 |
| 25 | 4.5, 5.7 | 7.1, 13.3 | 1 of 519 |
| 04 | 4.4, 6.0 | 8.9, 20.5 | 14 of 517 |

The game itself never waits for a picture: one that would be late is left out and the last one stays.

**Sound:** no write to the SIDKick dropped. While a level loads, some come up to 85 ms late, as the game then takes up to 98 ms for a frame.

**Loading and saves:** loaded from the server it starts after 8 to 9 s ([by the clock](../controller/README.md#another-snes-game-into-the-flash)). A save from the server reached the game, and one changed in the game came back to the server.

**Not tried yet:** played through with the pad, the sound by ear, the bosses.
