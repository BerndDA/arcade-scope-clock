# FROGGER

The C64 game Frogger 64 (Interceptor Software, 1983) on the shared C64 emulator ([../c64](../c64/README.md), `C64_GAME`), for the [controller](../../controller/README.md#frogger). The original program runs, so it plays and sounds as it does; the picture is the clock's own. Neither the game nor the C64's ROMs are here: you bring your own disk image, and the ROMs come from our VICE's build.

| File | What |
| --- | --- |
| [frogger_game.c](frogger_game.c) | A frame of the game (`frogger_game_play()`, or `frogger_game_demo()` with its own player), game after game, and the picture |
| [frogger_mem.h](frogger_mem.h) | The game's screen, characters and sprites |
| [frogger_boot.c](frogger_boot.c) | From a D64 to the start of a game, on the Mac (`C64_GAME_BOOT`); not in the clock's firmware |
| [tools/frogger_state.c](tools/frogger_state.c) | The same as a program, for `make frogger` in the controller |
| [test/frogger_test.c](test/frogger_test.c) | `make check`: what isn't the game is refused; with `D64=GAME.D64` the game starts and plays twenty minutes, with the sanitizers on, and everything it shows must be something the picture knows. `SVG=dir` writes pictures |

## From the disk to the game

The game is compiled BASIC: it calls the number routines of the BASIC ROM and the KERNAL. So the emulator gets both ROMs (`c64_game_roms()`), is switched on as a C64 would be, and after READY. each program on the disk is loaded in turn and RUN typed, with a key now and then for the title. The state is taken when the playfield stands and the frog sits at its start. The ROMs go behind it: registers, 64 KB of RAM, 16 KB of ROM.

## The original's bug

A hop to the right on a log, at the moment the log's own step takes the frog over x = 255, makes the program POKE a number above 255: it stops with `?ILLEGAL QUANTITY ERROR`. So on the logs from x = 228 to 255 "right" isn't passed on; the frog only rides, for a few steps. If the program ever stops all the same, that is GAME OVER.

## The picture

Everything is read from the screen's characters (`$8800`) and the sprites, and drawn anew:

| In the game | Here |
| --- | --- |
| Lanes, moved by one character (8 pixels) at a time | glide between two steps, at most 4 pixels from where the game has them; the frog on a log with it |
| Logs | round, with bark, the cut end with a ring |
| Turtles | shells with paddling legs |
| Trucks, racing cars, cars, bulldozers | a small drawing each, seen from above |
| The bank, median, start | lines, the five bays open below |
| The frog (sprite 0) | drawn, facing where it hops, legs stretched on the way; flat with crosses for eyes when it is over |
| In the bays (sprites 3 to 7) | the frogs that are home, a fly, 200 for eating it, a crocodile's jaws |
| From level 2, level 3 | a crocodile among the logs; a snake on the median (sprite 2), a second frog on a log (sprite 1) |
| Score, lives, time | the clock's font |

The whole playfield fits the round screen, at 0.0077 picture units per pixel; the bank's and start's corners are cut. On a scope (SCREEN SCOPE) all 320 pixels fill its 10 cm (`SCOPE_GAIN`), nothing cut. On the DG7-32 the outputs don't reach the screen's edge at the sides, so what would sit beyond is left out. In the demo: about 460 orbits, 576 at most, of the 625 that 50 Hz allows. Levels 1 to 3 were looked at; what later ones may add would be missing from the picture.

The demo's player looks six hops ahead: for each it works out from the lanes' steps where it would stand and what would hit it. It isn't good, just alive for a while.
