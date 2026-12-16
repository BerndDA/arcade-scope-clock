# BUBBLE BOBBLE, level 1

Level 1 of the C64 game Bubble Bobble on the shared C64 emulator ([../c64](../c64/README.md), `C64_GAME`), for the [controller](../../controller/README.md#bubble-bobble) and the [simulator](../../../simulator/wasm/README.md). The original program runs, so it plays and sounds as it does; the picture is the clock's own. The game isn't here: you bring your own disk image.

| File | What |
| --- | --- |
| [bubble_game.c](bubble_game.c) | A frame of the game (`bubble_game_play()`, or `bubble_game_demo()` with its own player), level 1 over and over, and the picture |
| [bubble_mem.h](bubble_mem.h) | Where the game keeps its figures, bubbles, level, score and lives in memory |
| [bubble_boot.c](bubble_boot.c) | From a D64 to level 1, on the Mac and in the browser (`C64_GAME_BOOT`); not in the clock's firmware |
| [tools/bubble_state.c](tools/bubble_state.c) | The same as a program: `bubble_state GAME.D64 bubble.c64`, for `make bubble` in the controller |
| [test/bubble_test.c](test/bubble_test.c) | `make check`: what isn't the game is refused; with `D64=GAME.D64` the game starts and plays ten minutes, with the sanitizers on. `SVG=dir` writes pictures |

## From the disk to level 1

As with [GIANA SISTERS](../giana/README.md#from-the-disk-to-the-title): the programs on the disk are tried in turn, no ROM needed. Whenever the CPU stays in a small loop, keys are pressed in turn: the space bar (through the keyboard's matrix and typed, for GETIN), RUN/STOP, 1. On the one disk tried that passes a cracker's screen, its instructions (RUN/STOP leaves them) and a trainer (space starts it, every cheat off), then 1 starts a game for one player. The state is taken when level 1 stands in memory and the player flies in: about 37 s of C64 time. A version that loads more from the disk can't work, and one that keeps its things elsewhere in memory isn't recognised.

## Level 1 only

When `$10` (the level) becomes 1, or no player is left, a card shows the score for 4 s and level 1 starts again from the state. The other levels would run; the picture's rules were only looked at with level 1.

## The picture

None of the game's graphics are drawn or traced: characters of our own stand where the game has its figures, and move as those do (where they are, which way they look, when they blow).

| In the game | Here | From |
| --- | --- | --- |
| Platforms, walls | planks: a bright stroke on top, the rest dim | the level's characters without anything moving, `$8B00` |
| The player | Fizz, a tiny dragon: a long neck, one horn swept back, a bat's wing, an arrow at the tail's end. The legs step as far as it goes, the mouth opens while it blows, the wing beats in the air. Hit, it curls up and tumbles; it blinks while safe | `$B2`, `$BA`, `$C2`; the pose `$8520`: 0 to 3 right, 4 to 7 left, 8 to `$0B` blowing |
| Monsters | Jellies: a bell, one eye that looks where they go, three waving tentacles. Knocked out they fall upside down and leave a gem | `$B4` to `$B9`, the same tables |
| Bubbles | circles that wobble, with a glint, small while being blown; a caught Jelly wriggles inside; the skin flies apart when they burst | 18 of them: `$CA`, `$AA0C`, `$AA1E` |
| Score, lives | the clock's font | `$0400` (two digits a byte), `$045A` |

The whole level fits the round screen, at 0.0085 picture units per pixel. In the demo 186 to 192 orbits on average, at most 247 of the 625 that 50 Hz allows.

Not drawn: the second player (the game runs for one), and letters or special bubbles beyond their circle.
