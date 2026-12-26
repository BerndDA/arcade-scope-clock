# Super Mario World as lines

Super Mario World (SNES, 1990) as a vector game, the way of [Super Mario Kart](../mario-kart/README.md) and [F-Zero](../f-zero/README.md): the ground, the blocks, the scenery and the hills far behind, the figures, the maps with their open roads, the title. The game runs on the Mac in a window, its strokes beside it on the simulated clock (the simulator's viewer page) or on the clock's VIDEO scene over Wi-Fi.

```
make get                 # once: the emulator, to build/snes (Mario Kart's)
make play                # the game from the title on; beside it the simulated clock in Chrome
make play LEVEL=2A       # straight into a level: its number on the maps, 1 to 5C (29, 2A: Yoshi's Island 1 and 2); a new game, yours isn't touched
make play CLOCK=1        # also on the clock over Wi-Fi (or CLOCK=its address), by Doom's sender; the sound stays on the Mac
make scenes              # title, maps, levels beside the game's own pictures, on one sheet: build/snes/smw/scenes/all.png; ROUND=1: the round screen
node still.js castle map # only these (scenes.js)
make check               # flies through all 92 levels of the maps with the sanitizers, counts the orbits (40 s)
```

**Keys** (in the game's window): arrows, X or Space jumps, Y or Z runs and grabs, C spins, A and D look aside, Enter start, Backspace the item in reserve, Esc quits. **Gamepad:** as for Mario Kart; on the clock's own A jumps, B runs, MENU spins, VOLUME is the reserve. Needs `sdl2` from Homebrew.

**The game** is yours to bring: `build/snes/Super Mario World (USA).sfc` (512 KB, no copier header), never in the repo, nor pictures of it. The emulator is [LakeSnes](https://github.com/dinkc64/LakeSnes) (MIT), unchanged. The cartridge has no maths chip. What is saved goes to `build/snes/smw/smw.srm`.

| File | What |
| --- | --- |
| [smwlines.h](smwlines.h), [smwlines.c](smwlines.c) | The level, what is behind it, the figures, the maps: plain C, float |
| [smwhero.h](smwhero.h), [smwhero.c](smwhero.c) | The hero, drawn by hand |
| [smwmenus.h](smwmenus.h), [smwmenus.c](smwmenus.c) | The words: title, messages, the line above, the maps' names |
| [smwdraw.h](smwdraw.h), [smwdraw.c](smwdraw.c) | Lines cut by what is in front of them; strokes from pixels |
| [smw_play.c](smw_play.c), [play.js](play.js) | The game in a window (SDL2); the page and the strokes on localhost |
| [smw_host.c](smw_host.c), [still.js](still.js), [scenes.js](scenes.js), [smwway.h](smwway.h) | Without a window: the ways to the scenes, stills. All start from one game at the map, each in a process of its own |
| [build.js](build.js) | The build; `make check` |

## How it is drawn

- **The level** is the game's own map of 16 x 16 pixel blocks (`$7EC800`, high bytes `$7FC800`; screens of 16 x 27 blocks, in a tall level 32 x 16; `$5B`), and a block's number says what it is to the feet, in every tile set: from `$100` on it holds from above, from `$111` all round, `$16E` to `$1D7` are slopes. So the ground comes from the physics, not from colours.
- **Slopes** from the tables the feet use: `$82` points to each slope's form, `$00E632` has 16 heights for each form, from `$F0` on a ceiling's. Slopes that go on are one line.
- **Scenery** (blocks below `$100`: bushes, trees, castle walls, ropes, doors) has black outlines in its art. These and its rims are thinned to one pixel, followed and straightened, in pieces of the level that are kept while they are near. What is black all over keeps only its rim. Climbing nets are their outline with a few diagonals: whole they took 800 orbits.
- **Far behind** (the second layer, 512 x 512 pixels) there are no outlines: the borders where the brightness changes, after a blur in which the hatched shadows melt (Canny's way), once a level. With more than 420 lines only the longer and stronger ones stay. The level cuts them.
- **A second layer built of blocks** that is only looked at (`$5B` bit 7 clear, `$6A` not `$0C`) is drawn from its blocks, dim, not by its borders.
- **On the Pico** (`SMW_LATER`, `SMW_ROWS`, `smw_far_file`) scenery and maps are followed beside the game, the old lines staying until the new ones are ready, and the backgrounds come ready from a file. The Mac does it all at once.
- **Two layers to stand on** (`$5B` bit 7): the second is drawn like the first, with its own scroll. With `$1403` set it is a tide instead, whose height is the third layer's scroll.
- **The figures** are the sprites' table (`$0200`, `$0400`): those that touch are one figure, followed from their outlines like the scenery, and kept. In a level only an enemy's own are put together (`$15EA`: where each one's begin): a heap of turtles as one figure would look new in each picture, and following it again and again made the Pico stutter. What a figure's pixels cover isn't drawn (in bands of 8 lines: the empty part of a sprite, as over small Mario on Yoshi, hides nothing).
- **The hero** is drawn by hand after the pose number `$13E0`: standing, walking, running, jumping, falling, braking, kicking, turning, ducking, the end. For other poses (swimming, flying, climbing) his sprites are followed, as his cape always is.
- **The background is dim:** scenery and all that is far behind get a third of the beam time per length (ellipses two thirds). A short line would still take a whole orbit and be as bright as the hero, so it is lit for a part of its orbit only, as the clock's VIDEO scene does ([controller README](../../../firmware/controller/README.md#games-as-shapes)): no more orbits, no flicker.
- **The maps:** the dark lines of both layers in the part one sees. The roads have no outline, so they come from the game's tables: which level is where (`$7ED000`), the road's pieces (`$7EC800`), and which ways are open from it (`$1EA2`). Only those are drawn, so none is given away.
- **The words** are the third layer's characters, read back to text and written in the clock's font. A message leaves out the scenery: its letters need the beam. The title is the clock's font, too, the level behind it is the one the game plays to itself.
- **Which screen:** `$0100`; `$14` a level, `$0E` a map, `$07` the title, `$0B` and `$0F` fades, which show on what was there.

## State (2026-12-26)

`make check`: 110 scenes, 117,820 frames, no fault; of the 520 orbits there are at 60 Hz a frame takes 100 to 480. Over 490 in 236 frames (the ghost houses' front with 497, level `3E` with 527 for 40 frames, a little more than there are). The sender ([clock.c](../doom/clock.c)) doesn't dim them: it counts a line's way out but not back, so its estimate stays at 438 or less in the fullest ones. On the Mac a picture takes 0.03 ms, a new level's background up to 30 ms, once.

Seen in stills: the title and its menus, both kinds of map, about 50 of the 92 levels at one or two places each, some castles and ghost houses inside. Not looked at: the bosses (several are drawn by the picture chip's mode 7, which isn't read, so parts of them will be missing), riding Yoshi beyond the title's demo, the end. Not drawn: score, bonus stars, stars in the night sky. On the clock itself (`CLOCK=1`) the dim background works (2026-12-26).

**On the clock's Pico** it runs, too, from these same files: [firmware/marioworld](../../../firmware/marioworld/README.md).
