# Sprite-to-orbit

An original C64 game, played by VICE, drawn like a vector arcade game: only the shapes that matter, as lines and circles for the circle generator. The Great Giana Sisters so far. To play it on the clock alone, without VICE: GIANA SISTERS in its menu ([how](../../../firmware/controller/README.md#giana-sisters)); in the browser: Giana Sisters in the [simulator](../../index.html), with your own disk image. From VICE: `make vice-game ARGS=game.d64` in [../../../firmware/vice](../../../firmware/vice), and the clock switches to VIDEO ([how](../../../firmware/controller/README.md#games-as-shapes)).

The shapes are made in VICE ([scopegame.c](../../../vice/vice/src/video/scopegame.c) in the submodule). The tools here run that same file offline on a recording, for stills and a film: for work on the drawing without the clock.

```
(cd ../../../firmware/vice && make vice)         # once
python3 capture.py "GIANA SISTERS.D64"           # plays in VICE (its window opens), records: a few minutes
node shapes.js stills                            # build/orbit-game/still-{gap,jump,hit,owl}.png and the orbit counts
node shapes.js film                              # film.mp4: the run beside the original
node shapes.js poses [66 c0 ...]                 # poses.png: the figures, large (or the sprites with these numbers)
python3 sprites.py [frames [stages]]             # every sprite of the 32 stages, once, from VICE: sprites.json (about 25 minutes)
node shapes.js sheet                             # sheet-giana.png, sheet-others.png: each sprite as the C64 shows it, as orbits, and both over each other
cc -O2 -std=c11 -DC64_GAME -I../../../firmware/common/c64 -I../../../firmware/common/scope -I../../../firmware/common/bubble bubble_sprites.c \
  ../../../firmware/common/bubble/bubble_game.c ../../../firmware/common/bubble/ember.c ../../../firmware/common/c64/c64.c ../../../firmware/common/scope/*.c -lm -o ../../../build/orbit-game/bubble_sprites
../../../build/orbit-game/bubble_sprites ../../../build/orbit-game/bubble.c64 > ../../../build/orbit-game/bubble-sprites.json   # BUBBLE BOBBLE's, from its demo on our emulator
node shapes.js sheet bubble                      # sheet-bubble.png: through the firmware's sprite tracer (firmware/common/scope/sprite.c)
```

**The sheet** ([SPRITES.md](SPRITES.md): the whole toolchain, Bubble Bobble's traced figures, a hand-drawn dragon): [sprites.py](sprites.py) goes to each stage with the game's cheat, lets the bot play (again after a game over, its jumps a bit at random, so each try gets elsewhere) and notes every sprite other than Giana with its colours, as it was first seen; her 15 poses, both sets, come from the memory. `shapes.js sheet` puts each through scopegame.c: three panels at 8 screen pixels per C64 pixel, with the orbit count at game size. Only what the bot meets is in it. The cloud of the change isn't: the clock draws a star there.

The disk image is yours to bring. What the capture takes from it (memory, screens) and the pictures stay in `build/orbit-game`, out of the repo.

**Without VICE:** the clock and the simulator run the game on our own C64 emulator, which also starts it from the disk ([../../../firmware/common/giana](../../../firmware/common/giana/README.md); `make giana` writes giana.c64). Two tools that compare it with VICE:

```
python3 reference.py [frames [stage [GAME.D64]]]   # VICE's giana.c64: the C64's state at a stage's start; ref.bin: a run in VICE, frame by frame
cc -O2 -DC64_GAME -I../../../firmware/common/c64 -I../../../vice/vice/src game_host.c ../../../vice/vice/src/video/scopegame.c -o ../../../build/orbit-game/game_host
cd ../../../build/orbit-game
./game_host compare giana.c64 ref.bin              # the same run on our emulator: what differs from VICE
./game_host play giana.c64 15000 own [seed]        # our own run, with a bot
```

Compared with VICE (stages 1, 3, 7, 12, 18, 25 and 32): Giana, the scroll and the score are the same in every frame, deaths and restarts included; what differs are the stack and single bytes of a copy that is just running. Two things it took: colour RAM (the game notes there which blocks are used up; without it every block gave crystals forever) and the VIC-II's stolen cycles to the last one. All 32 stages come up without the disk.

## How it works

- **Capture** ([capture.py](capture.py), [vmon.py](vmon.py)): VICE's binary monitor stops the game once a frame at its raster interrupt. It plays to the first item (onto the lower row of blocks, under the upper gold one, after the ball that rolls out), then a small bot runs right and jumps at gaps, walls and owls; a second run hits the first gold block.
- **What the game gives:** screen codes at `$C800`, the level's fine scroll in `$0404`, the sprites' registers. Giana is always sprites 0 to 2 (a pixel lower each), enemies 3 to 7; even the crystal that pops out of a block is a screen code. No single moment shows the picture as a whole: the game moves the characters and sprites while the beam is on its way. So every row of characters and every sprite is read at the raster line where the VIC-II reads it (`scopevideo_line` in VICE, `record` in capture.py). Taken all at once, the level jumped 6 pixels to and fro every fourth frame.
- **The playfield** (`playfield`): a rule per group of codes: ground as one stroke from gap to gap, rows of blocks as two long strokes with walls between: bricks in two courses with staggered joints, a star in a gold block (it opens and closes with the game's characters), smooth stones (and emptied gold blocks) plain, crystals as diamonds in which a smaller one grows (the game's glint), a gold block that was hit brighter while its crystal flies, mushrooms, pipes, stairs, bridges. The status line is left out. Codes without a rule (walls and floors of other stages) get the outline of their region, so every stage has its ground.
- **Towers and barrels** (`rings`): a pipe is `$5D`, `$62`, `$67` down its left side, six characters wide. Thin ones (stage 3) are three wide, with a dim collar at each joint. The same characters, shifted, make the towers (with a cap two rows above their first rim) and barrels of stages 3, 11 and 23. Those get their outline, so Giana stands on what is drawn, and the rims of their rings dim inside.
- **Breaking bricks** (`breaking`, `rubble`): punk Giana smashes them, and the game then shows codes for 4 frames each: cracks (`$1C`), a lump (`$22`), a boulder (`$28`). A brick with `$44` in its upper middle becomes a boulder that falls, 8 pixels every 4 frames, and stays where it lands; one with `$EB` turns to dust (`$86`, `$89`, `$8C`). `$EA` hides something; it looks like any brick and is drawn like one. The drawing moves in every frame, and the dust flies for 24 frames instead of 12, so it keeps what broke from one picture to the next.
- **Water** (`water`): `$D0` to `$D2` (foam), `$D3` below and `$8F` at the bottom of a pit become waves that roll slowly and scroll with the level, so it doesn't look like ground.
- **What kills** (`deadly`): the game's table at `$9C20` tells (bit 6; with bit 5 too, an item protects her). Pins (`$72` to `$75`), fire (`$EC` to `$F1`), and the tips of the cones (`$A2`, `$A3`). The game moves pins and fire by changing the characters, so their height is read from those: the pins are as high as in the game at that moment, and gone when it's safe. `$F8` is a block nobody sees; it isn't drawn.
- **The background** (`clouds`, `plants`, `stones`): what Giana walks in front of, and some stones of the castles' walls and ceilings, are drawn a third as bright (`SCOPEGAME_BACK`; the clock gives them fewer orbits per length). One orbit is the least a stroke can get, too much for a short one, so that is the quick middle of a longer orbit with the rest blanked. The clouds scroll at their own speed (`$D016` at their rows), 22 pixels lower than in the game, where they would be over the round screen's edge. Mushrooms belong here too: nobody can stand on them.
- **The title** (`title`, `letters`, `columns`): THE GREAT GIANA SISTERS is a level of its own, 256 characters long and without a sprite, that rolls by at 3 pixels a frame (682 frames). Its letters are the stages' stones and bricks, so the same rules draw it, at 0.0092 units per pixel: two to four letters at a time. The outline of a letter is bright and its joints are dim, or its holes would look like more stones; the two I's are twisted columns. "PRESS A" and the credits are the clock's own font (giana_game.c). About 360 orbits, at most 426.
- **Giana:** tracing her 25 pixels faithfully gave 50 strokes and a blob. So she is a cartoon of about 25 shapes whose skirt, shoes and stretched arm are measured in each sprite: all 15 poses come from one drawing. Each shoe is a stroke with the tilt of its white pixels, its height over the ground counted 1.2 times, so that the feet lift in the walk as they do in the game. With the first item the game swaps all her sprites but one (`$CC00` with `$A080`, at `$14A3`; she changes in a cloud, sprites `$5D` to `$65`): then she has the wild spiky hair, as below. The one that stays (`$5A`) is how the game is recognised. The [reviewed enemy and item poses](SPRITES.md) use original vector drawings, including the stage-12 piranha. Unrecognised sprites are traced; an item waiting in its gold block stays hidden until it comes out.
- **Maria**, the second player, is Giana in other colours in the game. Here the status line's name tells whose turn it is, and she gets pigtails instead of the bow, and a mohawk instead of the wild hair.
- **The change** (`magic`, `changed`): the game stands still for 29 frames, shows one picture of a cloud and swaps the sprites after 22. Here a star pops up around her, spins faster and faster with sparks around it and swells; when the byte at `$CC03` tells that the sprites are swapped, it bursts, her hair shoots out, and the star's points fly on for 20 frames while the game goes on.
- **The view:** 0.0135 picture units per C64 pixel, the ground at -0.8, 22 pixels ahead of Giana: about 75 pixels to each side at the ground.
- **[shapes.js](shapes.js)** builds scopegame.c for the Mac (with [shapes_host.c](shapes_host.c)), feeds it the recorded frames and draws what comes back, through [orbits.js](orbits.js) (shared with [../gta-city](../gta-city/README.md)). The rules were first written here in JavaScript (commit `4a954f9`); the C gave the same 28750 shapes for all 613 recorded frames, then replaced them.
- **The orbits** come from the firmware's own picture code (the WebAssembly), with the DG7-74A's gain. A centre can't lie beyond ±1 of the outputs, so at gain 1 (DG7-32, a scope) the outer shapes would fold in: `--scope` draws all of it smaller.

## Result (2026-12-16)

At 3 times the usual beam time per length, as there is room; 50 Hz allows 625 orbits. A blank move costs an orbit only beyond about half the screen (`long_jump` in the controller's stream.c).

| Still | Orbits | Giana | Enemies | Playfield | Blank moves |
| --- | --- | --- | --- | --- | --- |
| Approaching a gap | **83** | 30 | 0 | 52 | 1 |
| Mid-jump over it | **88** | 32 | 0 | 56 | 0 |
| Hitting a block, the crystal pops out | **151** | 28 | 0 | 123 | 0 |
| An owl on its pipe | **137** | 32 | 18 | 87 | 0 |

(Punk Giana in all but the third.) The whole run, 745 frames: median 141 orbits, at most 181.

Looked at beside the original at their start: stages 2 to 10 (41 to 220 orbits). Not tried: stages 11 on, and the middle of most. `$046D` = `$FF` in the monitor ends a stage (the game's own A-R-M-I-N cheat does that).
