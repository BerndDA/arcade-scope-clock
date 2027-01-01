# Jack in the Dark on the clock

Infogrames' small game of 1993 in the engine of Alone in the Dark, on the clock's own Pico 2 W, the way of [Wolfenstein](../wolfenstein/README.md): the engine without its pixels and [its view as strokes](../../simulator/tools/jack/README.md) on core 0, the beam on core 1, the ODROID-GO gamepad over Bluetooth, music and sounds by the SIDKick's DAC. A program of its own.

**State (2026-12-30): it runs on the clock** ([measured](#on-the-clock-2026-12-30); what is still to be tried: [#24](https://github.com/BerndDA/arcade-scope-clock/issues/24)). On the PC the lean engine draws a walk through the house stroke for stroke as the original does.

```
make check     # on the Mac: a walk, the menus and the demo (with either camera) beside the original engine's, the song beside its exact chip (build-host/song/song.wav)
make still FRAMES=1600,3000   # frames of the lean engine as PNGs, build-host/still
make build     # build/scope_jack.uf2 (LANGUAGE=DEUTSCH ...: after make clean)
make flash     # the game into Mario Kart's place, and start it; the clock stays. And a copy for the clock's server
make image     # only that copy: GAMES, JACK IN THE DARK in the clock's menu loads it
make viewer    # the picture live on the Mac, over USB, in Chrome
```

Needs `make get` in [simulator/tools/jack](../../simulator/tools/jack/README.md), the Pico SDK ([../controller/env.sh](../controller/env.sh)) and the boot loader ([../boot](../boot/README.md): `make flash` there, once, for the loader and the clock). The game's data and the built firmware, which has it inside, are never in the repo.

| Button | |
| --- | --- |
| D-pad | walk, turn; choose |
| A | look, take, fight; yes |
| B | held: run; in the inventory and the menu: back |
| START | the inventory; yes |
| VOLUME | the sound off and on |
| MENU | the menu; QUIT there leads back to the clock. Left and right change MUSIC and SOUNDS (OFF, 1 to 10) and CAMERA: BEHIND the one played, in the shop and the store room, or FIXED, the game's own. DEMO: the whole game from the start, by itself, in about 6 minutes ([how](../../simulator/tools/jack/README.md#the-demo)); a button ends it, and the game starts from its title. Kept for the next time (`/state/jack`, [saves.h](../common/boot/saves.h)) |

| File | What |
| --- | --- |
| [engine.txt](engine.txt), [tools/lean.py](tools/lean.py) | Which of the engine's files we take, which functions are cut out of them and which lines changed; the engine itself stays unchanged in `build/jack` |
| [engine/](engine) | What takes their place: files and caches ([lean_files.cpp](engine/lean_files.cpp)), screens, windows, sound ([lean_screen.cpp](engine/lean_screen.cpp)), a figure's faces ([lean_faces.cpp](engine/lean_faces.cpp)), the song ([lean_music.cpp](engine/lean_music.cpp)), the menu's own rows ([lean_options.cpp](engine/lean_options.cpp)); what it wants from its platform ([lean_game.h](engine/lean_game.h)) |
| [tools/pack.cpp](tools/pack.cpp), [engine/data.h](engine/data.h) | The game's data for the flash, made by the original engine: 992 KB |
| [src/main.c](src/main.c), [src/picture.c](src/picture.c) | The firmware: sound, pad, console, the way back; the strokes into the clock's display list |
| [test/](test) | The check on the Mac |

The strokes themselves are the Mac tool's files: [jackseen.cpp](../../simulator/tools/jack/jackseen.cpp), [jacklines.cpp](../../simulator/tools/jack/jacklines.cpp), [jackdemo.cpp](../../simulator/tools/jack/jackdemo.cpp) for the demo, and [jackfly.cpp](../../simulator/tools/jack/jackfly.cpp) for the [flights between the cameras](../../simulator/tools/jack/README.md#how-it-is-drawn), whose data (46 KB) `pack.cpp` makes.

## How it fits

- **RAM: 423 of 512 KB** before the heap, which took 33 KB on the PC (32 bits). **Flash: 1.9 of 2.0 MB** in Kart's place.
- **Read in place:** bodies and animations lie in the flash as the engine's own structs, their `std::vector`s arrays there ([view.h](engine/view.h)). Only a body's joints, which the engine writes, are in the RAM: 10 KB for all 45. A body's faces are bytes in a row instead ([data.h](engine/data.h)).
- **A screen is a number:** which picture was put there. The pictures' strokes, by hand or traced, are made beforehand (94 KB instead of 1.1 MB), and what in a room hides a figure is kept as runs. Windows are frames of four lines.
- **What hides what** needs the number of the polygon at each point, 320 x 200 (128 KB; the Mac tool has 640 x 400), but how near it is only for 20 rows at a time.
- **One polygon at a time** goes from the engine to the strokes, without its table of 500.
- **Slower than 5 frames a second** the game itself goes slower: a step would be too long.
- **Music:** the game has one song, for the AdLib. The engine's own player plays it, 58.8 steps a second, on [Wolfenstein's chip](../wolfenstein/engine/adlib.cpp), mixed with the sounds by their interrupt, and sent to the SIDKick in 11 bits, as loud as the clock was ([as Doom's](../doom/README.md)). Two things that the engine leaves out are there: the fade, and the next song when one is over (the game asks for the same again).
- **Not there:** saving and loading ([#25](https://github.com/BerndDA/arcade-scope-clock/issues/25)), the menu's other settings, the pictures' own small animations.

## Checked on the PC (2026-12-29)

| | |
| --- | --- |
| Walk, 5194 frames, 1.6 million strokes | all the same as the original engine's with the same buffer |
| Menus, 2923 frames | the same but for the 341 with windows |
| Demo (2026-12-30), 6112 frames, 1.8 million strokes | the whole game to its last picture, the same but for 1285 with windows or the last pictures, which are traced otherwise |
| Keys at random, 12 times, 157,000 frames | no fault found by the address and undefined behaviour sanitizers |
| Fullest frame | 953 faces and lines, 2851 points, 13 bodies; room for 1400, 4200, 60 |
| Stack | 7.6 of 16 KB (32 bit build) |
| Song (2026-12-30) | 146 s, as the original's; within 1.2 dB in each of three bands, 95 % of its seconds within 2.9 dB |

## On the clock (2026-12-30)

| | |
| --- | --- |
| A frame | 37.9 ms on average over the first 3666, at most 66; in the first room 58 ms, 39 of them the strokes |
| With the camera behind | 40 ms towards the shop's door, 68 to 80 ms across the whole shop. The game's figures are drawn for that camera only, those out of its sight not at all, and what takes longest (`JACK_HOT`) runs in RAM; before that 73 and 93 to 102 ms. A walk through the shop: median 70, at most 90 ms, 651 orbits. The store room, in the demo: median 42, at most 87 ms, 647 orbits |
| Faster (2027-01-01), the same strokes | the demo's shop with the camera behind: median 34 ms instead of 62, the worst second and a half 49 instead of 96, the worst picture 58 instead of 112. A face counts only in the bands it reaches, a wall only at the points that are looked at, a line beside the picture is dropped before its divisions, an edge whose faces are nowhere seen isn't followed, and while the camera rests its walls stay. A figure that is hidden as a whole has its faces not even read, and the faces of the others are dropped before they are copied: 3 ms instead of 12. What turns a figure's points runs in RAM. The rows above and below are from before |
| The demo | to THE END as on the Mac (which has at most 764 orbits), by its log every 3 s; the shop median 40, at most 84 ms, 754 orbits. A frame has 67 ms: the few longer ones make it some seconds longer |
| The talk with Jack, from close by | at most 43 ms, 477 orbits |
| A frame of a flight | 68 ms, at most 92: about ten for a flight. Walls 8 ms, figures 14, what hides what 14, outlines 11, the room's strokes 17 |
| Beam | never late; at most 600 orbits on that way, none made darker |
| Heap, stack | 19 KB; 4.2 of 16 KB |
| Sound | with the song 10 % of the time, without under 1 %; nothing dropped. With it a frame in the shop takes 57 ms |

## Over USB

`s` numbers (where one is, time of a frame and of its strokes, orbits, heap, stack), `p` the list on the screen as text, `c` back to the clock, `R`, `W` the picture for the round tube or a scope until the next start, `F`, `f` the camera behind or the game's own, `D` the demo; `k` and a letter presses a key: `U` `D` `L` `R` the D-pad, `A`, `B`, `N` START, `E` MENU.

GPL-2.0-or-later, as [FITD](https://github.com/yaz0r/FITD), whose engine it is.
