# BOULDER DASH

The C64 game Boulder Dash (First Star Software, 1984) on the shared C64 emulator ([../c64](../c64/README.md), `C64_GAME`), for the [controller](../../controller/README.md#boulder-dash). The original program runs, so it plays and sounds as it does; the picture is the clock's own. The game isn't here: you bring your own disk image.

| File | What |
| --- | --- |
| [boulder_game.c](boulder_game.c) | A frame of the game (`boulder_game_play()`), what glides in it, the view, and the picture |
| [boulder_mem.h](boulder_mem.h) | The cave's tiles, the text line and the keys in the C64's memory |
| [boulder_boot.c](boulder_boot.c) | From a D64 to the title, on the Mac (`C64_GAME_BOOT`); not in the clock's firmware |
| [tools/boulder_state.c](tools/boulder_state.c) | The same as a program, for `make boulder` in the controller |
| [test/boulder_test.c](test/boulder_test.c) | `make check`: what isn't the game is refused; with `D64=GAME.D64` the game's demo plays cave A, and random hands play all 16 caves at levels 1 and 5, with the sanitizers on; every tile must be one the picture knows. `SVG=dir` writes pictures |

## From the disk to the title

As with [FROGGER](../frogger/README.md#from-the-disk-to-the-game) the emulator is switched on with the C64's ROMs, each program on the disk is loaded and RUN typed. The first title waits for F1, which is put where the game's interrupt notes its keys. The state is taken at the title behind it, and tried without the ROMs: it must get to its demo's cave. From there on the game needs no ROM.

RUN/STOP, which gives up a life, is put there the same way, with the joystick released for half a second: the interrupt forgets the keys while a direction is pressed. The joystick is in port 1.

## The picture

The cave stands in memory as 40 x 22 tiles, a byte each (`$0850`). The game's scrolling and its characters aren't looked at. The view is round and follows Rockford, 17 tiles across, or zoomed in 12 or 9 (`boulder_game_zoom()`). On a scope (SCREEN SCOPE) it is the whole 10 x 8 cm, 18, 14 or 10 tiles across, each a little larger (`SCOPE_GAIN`); cave J's many bricks then take up to 673 orbits, 46 Hz, all others stay at 50. In the demo (`boulder_game_demo()`) it keeps him in the middle and changes the zoom by itself: wide while the cave comes, then near and far in turn, 6 s each.

| In the game | Here |
| --- | --- |
| Earth | black, with a grain in every other tile; a line where it meets a tunnel |
| Brick and steel walls | outlines, with joints or hatching; the hidden exit looks like steel, as in the game |
| Boulders, diamonds | circles with a light on them; squares on their tip that glint |
| Rockford | a big head that blinks, arms and legs that run; standing, he taps his foot |
| Fireflies, butterflies, amoeba | a square with its light running outwards; wings; bubbles |
| The open exit, his hatch, explosions | pulsing squares; stars |
| The line of text | diamonds he has / needs, time, score; or its words (PLAYER 1, 3 MEN; OUT OF TIME; GAME OVER) |

**Gliding:** the game moves things by a whole tile, one round of moves every 5 to 20 frames. When a thing is new in a tile and the same kind has gone from beside it, it glides over during the frames a round takes. So the picture is up to one round behind the game. The cave as it was, and what is on its way, are kept in the C64's memory at `$B000`, in 8 KB the game never touches: the Pico's RAM is nearly full.

**Orbits:** 150 to 340 on average, by cave, 582 at most (cave J, full of diamonds), of the 625 that 50 Hz allows. The grains are left out from 540 on.
