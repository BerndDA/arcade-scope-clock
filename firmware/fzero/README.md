# F-Zero on the clock

F-Zero played on the clock's own Pico 2 W, the way of [Super Mario Kart](../kart/README.md): the SNES' processors ([../common/snes](../common/snes)) and [the game as strokes](../../simulator/tools/f-zero/README.md) on core 0, 60 times a second, the beam on core 1, the ODROID-GO gamepad over Bluetooth, the game's own sound by a SIDKick with [our SNES firmware](../sidkick/README.md). A program of its own.

**State (2026-12-25): runs on the clock at full speed.** GAMES in the clock's menu, F-ZERO, starts it. It takes Mario Kart's place in the flash: as does [Super Mario World](../marioworld/README.md): those that aren't there come from [the clock's server](../controller/README.md#files-from-a-server) ([../boot](../boot/README.md)).

```
make check     # on the Mac: every scene and all fifteen courses drawn from our console, on one sheet: build/fzero/stills/all.png (WIDE=1: for a scope); the processors as split for the Pico
make build     # build/scope_fzero.uf2, build/fzero_measure.uf2
make flash     # the game into Mario Kart's place, and start it; the clock stays. And a copy for the clock's server
make image     # only that copy: the clock loads it when F-ZERO is chosen and Kart is in the flash
make flash-measure, make measure   # the processors alone, timed, the checksums beside the Mac's
make viewer    # the picture and the sound live on the Mac, over USB, in Chrome
```

Needs `make get` in [simulator/tools/mario-kart](../../simulator/tools/mario-kart/README.md), the ROM as in [simulator/tools/f-zero](../../simulator/tools/f-zero/README.md), the Pico SDK ([../controller/env.sh](../controller/env.sh)) and the boot loader ([../boot](../boot/README.md)). The game is the owner's and never in the repo; neither are the traced courses or the built firmware, which has the game in it.

| Button | In a race | In a menu |
| --- | --- | --- |
| D-pad | steer; up: boost; down: brake | choose |
| A | drive | OK |
| B | lean to the side one steers | back |
| MENU | boost | |
| VOLUME | brake | |
| SELECT, START | the game's own, START: pause; one of them or MENU held for 1.5 s: back to the clock | the same |

| File | What |
| --- | --- |
| [src/main.c](src/main.c) | The firmware: main loop, the pad's buttons, console |
| [src/scene.c](src/scene.c) | The strokes, by `fzlines.c` and `fzmenus.c` of the Mac's tool, with the course from the flash; also for the Mac |
| [src/rom.S](src/rom.S), [src/tracks.S](src/tracks.S) | The game and the courses, always at the same place in the flash |
| [tools/tracks.c](tools/tracks.c) | The fifteen courses traced on the Mac beforehand (at most 259 lines, 1761 points) |
| [hot65.txt](hot65.txt), [hotspc.txt](hotspc.txt) | Which of the processors' instructions stay in the RAM: `make hot` |
| [tools/stills.js](tools/stills.js), [test/scene.c](test/scene.c), [test/run.c](test/run.c) | The checks on the Mac |

From Mario Kart come `picture.c` and `sound_snes.c`, what it keeps goes by [saves.c](../common/boot/saves.c), from Doom the picture over USB, from the clock the beam, the pad, the SID's bus and the settings.

The console, by `PRODUCT="Arcade Scope F-Zero" python3 ../doom/tools/say.py SECONDS TEXT ...`: `s` statistics, `tA` to `tO` straight to a course's race, `n` switched off and on, `kB` a button (B Y s select S start u d l r A X L R), `T` and `W` the picture for the tube or a scope, `p` the picture as text, `m` the tests' run, `c` back to the clock.

## What it takes

- **The game's time:** F-Zero leaves its processor only some 8 % of a frame free in a race, and is slow now and then on the SNES, too. So the console has to count its time closely ([../common/snes](../common/snes/README.md)): over 1,100 frames of each course ours is slow about as often as LakeSnes on 13 of the 15; on the other two (1 and 9) the same keys lead to different drives.
- **RAM:** 480 of 512 KB. **Flash:** 1.83 MB with the ROM and the courses, Mario Kart's place has 1.97. Both beside the clock don't fit.
- **Orbits:** 84 to 479 a frame in the scenes of `make check`; 490 fit.
- **The records**, the cartridge's 2 KB, go the way of [Mario Kart's best times](../kart/README.md): on the clock's server (`state/fzero`), handed over in the RAM ([../common/boot/carry.h](../common/boot/carry.h)). A power cut loses what the clock hasn't sent yet, about 10 s after the way back; so does Doom chosen before that, as its variables lie there. The tests' run (`m`) and a course reached by `t` neither read nor write them.
- **After Doom** Mario Kart is in the flash, and F-ZERO loads the game again.

## Result (2026-12-25)

**The same game:** over the tests' run of 3,000 frames (`m`) the console's memory has the Mac's six checksums.

**Time** a frame, at 150 MHz, in ms (average, most), with the sound. 60 frames a second leave 16.6; in the races, driving and at the start, no picture was left out:

| | Game | Picture | Both, most |
| --- | --- | --- | --- |
| Title | 3.3 | 2.2 | |
| Race, Mute City I | 5.6, 7.8 | 3.1, 4.2 | 11.7 |
| Race, Sand Ocean (the most orbits, 485) | 5.5, 6.1 | 4.8, 5.5 | 11.2 |
| Race, course 4 | 5.6, 6.7 | 3.5, 5.7 | 11.5 |
| Race, course 14 (the most points) | 5.7, 7.9 | 4.3, 6.5 | 12.5 |
| The same with the loading and the start | 4.5 to 4.9, 8.1 | 3.6 to 4.0, 8.8 | 16.0 |

**Sound:** no write to the SIDKick dropped or lost, at most 0.08 ms late in a race, 0.3 while a song loads.
