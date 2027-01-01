# Doom on the clock

Doom (the shareware episode) played on the clock's own Pico 2 W: the engine and [its view as strokes](../../simulator/tools/doom/README.md) on core 0, the beam on core 1, the ODROID-GO gamepad over Bluetooth, Doom's sampled sounds and its music, in the manner of a SID, through the SIDKick's DAC. A program of its own that takes the place of the clock and Kart: the WAD, even cut, takes 3.3 of the 4 MB. **GAMES, DOOM in the clock's menu** loads it from the USB stick or the clock's server, QUIT GAME brings the clock back from there ([../boot](../boot/README.md)), each in about 25 s. Doom itself has no Wi-Fi: it would take RAM that it needs.

```
make image     # Doom for the server, to server/firmware; make serve in ../controller serves it (a running one, too)
make flash     # the same over USB, instead of the clock and Kart (../boot first, once)
make check     # on the Mac: the lean engine draws what the original draws; every screen once
make measure   # its times over USB, beside the Mac's checksums (2 min); WIDE=1: with the picture for a scope
make song      # SONG=E1M1 LENGTH=100: a song as a WAV in build/doom/music (also INTER, INTRO, VICTOR)
make viewer    # the picture live on the Mac, over USB, in Chrome: the clock's viewer page (no sound)
make film      # a demo video in build/doom/film: the strokes and sounds above, drawn as on the tube, on the Mac; WIDE=1: as on a scope
```

Needs `make get` in [simulator/tools/doom](../../simulator/tools/doom/README.md) (Doom's source and WAD, never in the repo) and the Pico SDK ([../controller/env.sh](../controller/env.sh)). What `make image` makes gets onto [the USB stick](../controller/README.md#from-a-usb-stick) by `@fill` or `make stick` there. Doom uses the clock's settings (calibration, tube or scope, speaker), at 0x3FC000 in the flash, and changes only one of them: SPEAKER, in Doom's options. Without either the clock comes back over USB: `make flash` in [../controller](../controller) and [../kart](../kart).

| Button | In the game | In a menu |
| --- | --- | --- |
| D-pad | walk, turn | choose |
| A | fire | OK, yes |
| B | open, use; held: sideways | back, no |
| SELECT | next weapon | |
| START | map | OK |
| VOLUME | run on, off | |
| MENU | menu | close |

Not there: loading and saving (no files); Nightmare (it writes to the monsters' tables, which are in the flash). Those are crossed out in the menu.

| File | What |
| --- | --- |
| [src/main.c](src/main.c) | The firmware: main loop, sound to the SID's bus, console |
| [src/picture.c](src/picture.c), [src/keys.c](src/keys.c) | Strokes to the clock's display lists; the pad as Doom's keys |
| [src/usbview.c](src/usbview.c) | The picture over USB, while Doom waits for its next tic |
| [src/measure.c](src/measure.c) | What it measures |
| [engine.txt](engine.txt) | The files taken from doomgeneric, unchanged; a few of their functions are renamed in the build and so dropped |
| [engine/lite_render.c](engine/lite_render.c) | The renderer without pixels: what is visible, nothing painted |
| [engine/lite_data.c](engine/lite_data.c) | The WAD and the textures, read in place in the flash |
| [engine/lite_level.c](engine/lite_level.c) | A level: what never changes stays in the flash |
| [engine/lite_loop.c](engine/lite_loop.c), [engine/lite_sound.c](engine/lite_sound.c) | The loop for one player; the sounds' mixer |
| [engine/lite_music.c](engine/lite_music.c), [test/song.c](test/song.c) | The songs, from Doom's own MUS lumps: pulse, sawtooth, a filter, up to 12 voices; as a WAV on the Mac |
| [engine/lite_system.c](engine/lite_system.c) | The rest of a computer: no files, no settings |
| [engine/flash_tables.h](engine/flash_tables.h) | The monsters' tables (40 KB) stay in the flash |
| [tools/pack.c](tools/pack.c), [tools/cutwad.py](tools/cutwad.py) | The WAD for the flash: sprites and switches traced beforehand, the levels laid out, no pictures of walls and floors |
| [tools/say.py](tools/say.py), [tools/shot.js](tools/shot.js) | Its console; what it shows, as a PNG |
| [tools/film.js](tools/film.js), [test/film_host.c](test/film_host.c) | The demo video: its script (keys, stretches of the game's demos), the phosphor |
| [tools/measure.py](tools/measure.py), [test/](test) | The numbers over USB beside the Mac's; the checks on the Mac |

The beam, the pad, the settings and the SID's bus are the clock's own files, from [../controller/src](../controller/src). The console, by `python3 tools/say.py SECONDS TEXT ...`: `s` statistics, `l3` level 3, `d3` the game's demo 3, `kE` a key (E Esc, N Enter, U D L R arrows, T map, F fire, S use), `c` back to the clock, as QUIT GAME, `x` the level's end, `v` the episode's, `p` the picture as text (`python3 tools/say.py 2 p | node tools/shot.js out.png`), `m` measure. After a crash it starts again by itself, and `s` says where it was.

GPL-2.0-or-later, as Doom: these files are built into it, or come from it.

## Result (2026-12-23)

**The same game, the same picture:** over the game's three demos (10,985 frames, 2.10 million strokes) the lean engine gives exactly the original's strokes on the Mac (`make check`). On the Pico, a checksum over the player, the random numbers, every visible wall piece and sprite of every frame is the Mac's, for the demos and all nine levels, and the number of strokes too (`make measure`).

**Time** a frame, at 150 MHz, with the music, the picture for a scope, in ms (average, 95 % under, most; the round one takes the same). Doom's 35 a second leave 28.6:

| | Game | What is visible | Strokes | All |
| --- | --- | --- | --- | --- |
| Demo 1, E1M5 | 1.7, 2.7, 4.9 | 1.4, 2.5, 3.9 | 8.4, 14.1, 21.0 | 11.6, 17.9, 25.7 |
| Demo 2, E1M3 | 1.6, 2.6, 4.9 | 1.4, 2.6, 3.7 | 7.5, 12.2, 18.0 | 10.5, 16.1, 24.0 |
| Demo 3, E1M7 | 2.1, 3.3, 7.0 | 1.6, 2.9, 3.8 | 8.0, 13.2, 16.2 | 11.7, 18.1, 22.3 |

A frame has at most 850 orbits (892 fit): fuller ones are drawn a little darker. Loading a level takes 12 to 35 ms.

**A scope's screen:** with the clock's menu on SCREEN: SCOPE the picture is 10 × 8 cm wide instead of round, health, keys and ammunition in the lower corners. Set the scope as in [setup 12](../../docs/hm412/12-scope-screen-corners.svg): 0.5 V/cm on both channels, the centre knobs at C. `W` and `R` on the console switch between the two until the next start.

**Sound:** one stream of 11,025 samples a second to our firmware on the SIDKick ([samples.c](../controller/src/sound/samples.c), for Wolfenstein and Jack in the Dark as well): 11 bits, and as loud as the clock was. If it doesn't say within 1.5 s that it takes them, its own firmware's DAC mode gets them in 8 bits, made quieter here.

**Music:** mixed into the samples, because the SIDKick's SID is off meanwhile. An interrupt below all others mixes every 5 ms, 15 ms ahead, so a slow frame or a level's loading leaves no hole. Mixing takes 7 to 9 % of the time. `cutwad.py` thins the songs from 245 to 201 KB: E1M8 alone has 15,000 volume steps.

**The picture over USB** goes out in the format of the clock's viewer, in small pieces straight from the display list, as there is no RAM for a copy: 35 frames a second; in the fullest fights (over 600 shapes) one is left out now and then.

**Memory:** 522 of the 524 KB. The two large parts are the level's walls, sides and sectors (146 KB, for E1M6) and Doom's zone (148 KB, of which E1M6 uses 105). `cutwad.py` writes the walls' address into the flash's data, so the WAD belongs to one build: `make flash` always makes both, and Doom refuses another's.
