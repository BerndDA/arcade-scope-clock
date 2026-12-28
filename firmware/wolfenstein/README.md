# Wolfenstein 3D on the clock

The shareware's first episode played on the clock's own Pico 2 W, the way of [Doom](../doom/README.md): the engine without its pixels and [its view as strokes](../../simulator/tools/wolfenstein/README.md) on core 0, the beam on core 1, the ODROID-GO gamepad over Bluetooth, music and sounds by the SIDKick's DAC. A program of its own.

**State (2026-12-28): runs on the clock,** in level 1 at about 9 ms a frame ([measured](#measured)). On the Mac the lean engine draws the game's four demos stroke for stroke as the original does. Not yet seen: a level's end, dying, the victory screen, the levels after the first.

```
make check     # on the Mac: the four demos beside the original engine's; our AdLib beside its exact one
make build     # build/scope_wolf.uf2
make flash     # the game into Mario Kart's place, and start it; the clock stays. And a copy for the clock's server
make image     # only that copy: WOLFENSTEIN in the clock's menu loads it
make viewer    # the picture live on the Mac, over USB, in Chrome
```

Needs `make get` in [simulator/tools/wolfenstein](../../simulator/tools/wolfenstein/README.md), the Pico SDK ([../controller/env.sh](../controller/env.sh)), and a boot loader and a clock that know this game ([../boot](../boot/README.md): `make flash` there, once). The game's data and the built firmware, which has it inside, are never in the repo.

| Button | In a level | In a menu |
| --- | --- | --- |
| D-pad | walk, turn | choose; a letter of the name in the high scores |
| A | fire | select, yes |
| B | open, push; held: walk sideways | back, no |
| SELECT | the next weapon | |
| START | pause | select |
| VOLUME | run, walk; held for half a second: the next detail, 1 to 3 | |
| MENU | the menu; QUIT there leads back to the clock | back |

**Detail:** how far away one sees what is on the walls, 1 to 3, 2 at each start ([the numbers](../../simulator/tools/wolfenstein/README.md#how-it-is-drawn)). Its number stands at the top for a moment; it isn't kept.

| File | What |
| --- | --- |
| [engine.txt](engine.txt), [tools/lean.py](tools/lean.py) | Which of the engine's files we take, and which functions are cut out of them; the engine itself stays unchanged in `build/wolf` |
| [engine/](engine) | What takes their place: files, keys, screen, sound, an AdLib ([adlib.cpp](engine/adlib.cpp)); what it all wants from its platform ([lean_game.h](engine/lean_game.h)) |
| [tools/pack.cpp](tools/pack.cpp), [engine/data.h](engine/data.h) | The game's data for the flash, made by the original engine: 648 KB, read in place |
| [src/main.c](src/main.c) | The firmware: sound, console, the way back |
| [src/picture.c](src/picture.c), [src/keys.c](src/keys.c), [src/shapes.cpp](src/shapes.cpp) | The strokes into the clock's display list, the pad as keys, the bridge to the strokes' C++ |
| [test/](test) | The checks on the Mac |

## How it fits

- **RAM: 262 of 512 KB, flash: 1.7 of 2.0 MB** in Kart's place. No pixels are kept: of the pictures the flash has only the fonts' widths and the sprites' traces.
- **The rays stay.** The engine still follows its 320 rays a frame, as they decide what the player sees and who sees him; only the drawing is cut.
- **Which game is in Kart's place** the clock and the boot loader tell by the data's first word, `WFL1`, 1 MB behind the start, where the others have their cartridge's title.
- **Sound:** one stream of bytes, 14084 a second, twice the rate of the game's own samples, to the SIDKick in its DAC mode, mixed by an interrupt every 5 ms. The AdLib is our own, in float, at twice that rate with a filter behind it, else harsh sounds fold back (up to 5 dB more). Beside the engine's exact one all songs and effects are within 2.6 dB in each of three bands, `make check` allows 3.
- **Not there:** saving and loading ([#22](https://github.com/BerndDA/arcade-scope-clock/issues/22)), the choice of keys and of the view's size (all grey in the menu); the high scores are forgotten at the end ([#23](https://github.com/BerndDA/arcade-scope-clock/issues/23)). The story text at the episode's end has no strokes ([#21](https://github.com/BerndDA/arcade-scope-clock/issues/21)).

## Measured

With detail 1. The start is now 2: in the first room 7 to 8 ms a frame with each of the three (2026-12-29), long corridors not measured.

On the clock, 2026-12-28, about 1,400 frames of level 1, over USB (`s`):

| | |
| --- | --- |
| A frame | 8.8 to 11.6 ms on average, the longest 16.9; of it the strokes 7.3 to 9.9, the longest 13.0 |
| Strokes, orbits | at most 184 and 402; no frame had to be made darker |
| Refills of the beam | none late |
| Sound | 7 to 15 % of the time, at most 1.9 ms at once; no sample lost |
| Stack | 3.5 of 16 KB |

## Over USB

`s` numbers (time of a frame and of its strokes, orbits, sound, stack), `p` the list on the screen as text, `d` the next detail, `c` back to the clock, `R`, `W` the picture for the round tube or a scope until the next start; `k` and a letter presses a key: `E` Escape, `N` Enter, `U` `D` `L` `R` the arrows, `F` fire, `S` open, `W` the next weapon.

GPL-2.0, as [Intenseflow](https://github.com/fabiangreffrath/intenseflow), whose engine it is.
