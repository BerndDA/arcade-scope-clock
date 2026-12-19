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

[Ember](ember.c) is the hand-drawn player dragon. For walking (`$60–67`) the sprite pointer gives the facing direction, but the feet follow actual horizontal travel: one pose per two C64 pixels, four poses per cycle. At rest or blocked by a wall, Ember stands still even though the game continues cycling its sprite. `$68–6B` open the jaws to blow, and `$6C–72` show Ember stunned. The bubbles still come from the game.

Monsters and fruit are traced while the game runs: the firmware's sprite tracer ([../scope/sprite.c](../scope/sprite.c)) follows the borders between a sprite's colours through the middles of the pixels' edges (a staircase becomes a slope), thins them, and makes small enclosed spots (eyes) ellipses; the outline bright, the borders inside at 0.4 of it. They come from your disk image as the game shows them: nothing of the game's pictures is in the repo. What a sprite gives is kept by its pixels (16 of them; a new one takes about 1 ms on the Pico), so a figure that blinks black isn't traced again. To see each sprite beside its strokes: `node shapes.js sheet bubble` in [simulator/tools/orbit-game](../../../simulator/tools/orbit-game/README.md).

| In the game | Here | From |
| --- | --- | --- |
| Platforms, walls | planks: a bright stroke on top, the rest dim | the level's characters without anything moving, `$8B00` |
| The player, monsters, fruit | Ember for the player, traced sprites for the rest, where the VIC-II shows them; Ember blinks while safe | the VIC-II's sprites 0 to 7 (the figures `$B2` to `$B9` are those sprites) |
| On the way to the level | the big bubble (made of sprites from `$D1` on) as a circle, Ember standing in it at three-quarter scale | `$20` |
| Bubbles | circles that wobble, with a glint, small while being blown; a caught monster (the game draws it in characters: here its sprite, `$73` on, smaller) wriggles inside; the skin flies apart when they burst | 18 of them: `$CA`, `$AA0C`, `$AA1E` |
| Score, lives | the clock's font | `$0400` (two digits a byte), `$045A` |

The whole level fits the round screen, at 0.0085 picture units per pixel. In the five-minute host demo with Ember: 242 orbits on average on the DG7-32 (peak 352), 225 on the DG7-74A (peak 334), out of the 625 that 50 Hz allows.

Not drawn: the second player (the game runs for one), and letters or special bubbles beyond their circle.
