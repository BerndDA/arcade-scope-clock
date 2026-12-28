# Super Mario Land as strokes

Super Mario Land (Game Boy) drawn by the clock instead of shown as a raster picture: the game runs on the [emulator](../gameboy/README.md), and its picture is made anew from the tile map and the sprites' list, as strokes and ellipses. For the controller's [GAME BOY](../../controller/README.md#game-boy) scene, which uses it by itself for this game. The ROM is your own file; nothing of the game is in the repo, nor any picture of it. Plain C, float only, no platform code; not in the simulator.

| File | What |
| --- | --- |
| [marioland.h](marioland.h), [marioland.c](marioland.c) | The rules and the drawings. About 5 KB of memory from the caller |
| [test/marioland_test.c](test/marioland_test.c) | Plays into all twelve levels and counts the orbits |
| [test/still.js](test/still.js) | What the tube or a scope shows, beside the Game Boy's own picture (needs `ffmpeg`) |

```
make check ROM=game.gb                       # every level within the 625 orbits of a picture, on the tube and on a scope; with the sanitizers
make still ROM=game.gb LEVEL=0 FRAMES="700 900"   # build-host/still.png; LEVEL -1 (the title) to 11, HIGH=1: see further into it; SCOPE=1: on a scope
```

**The view** is the whole playfield without the status bar, whose room makes the rest larger; the score, coins and lives aren't shown. When the time runs out, the last 99 blink at the bottom. On the round tube the picture's corners are cut. On a scope (SCREEN SCOPE) the playfield, 160 × 128 pixels, fills the 10 × 8 cm exactly, corners too: 0.625 mm a pixel, a third larger than the round picture fitted to its height would be; the burn-in drift takes up to 2 pixels off an edge.

**The rules** hold for all four worlds, though each has its own tiles:

- From tile $60 on a tile is solid (the game's own test). Such masses get their outline, bright, and nothing inside; blocks get dim joints, but only near the surface, or a thick wall would be a grid. `?` blocks, bricks, pipes and coins (they turn) have their own marks.
- Below that is what Mario walks in front of: mountains, palms. The dark pixels are followed as strokes, once per tile, and lines right through a tile are joined with the next tile's. They are dim. Filled ones (columns, water) get an outline.
- Clouds are GIANA SISTERS' ([scopegame.c](../../../vice/vice/src/video/scopegame.c)): three puffs and a flat belly, as wide as the game's; each world's tiles for them are in a table. The map is read three columns to the left of the screen, where the game hasn't overwritten it yet, so a cloud keeps its shape as it leaves.
- Letters are written in the clock's font.
- Mario, his submarine and plane, the walking mushroom, and the first world's fly and bee are drawings of our own, posed by the game's tile numbers. The on-foot drawing defaults to **2: Cloud Courier**, with a flight cap, scarf and satchel that lift as he jumps. To change it, set `MARIOLAND_STYLE` in [marioland.c](marioland.c) to `DUMPLING` (1, puffy cap and bib), `LAMP_TINKER` (3, headlamp and tool pack), or `POCKET` (the plain floppy cap) and rebuild. They share the same poses and rounded shoes. All other sprites are traced from their pixels ([sprite.c](../scope/sprite.c)), up to 24 × 21 pixels at a time, so bosses come in pieces.
- The title screen is our own, with the game's texts under it.

**The scroll:** the game notes at $FFA4 the scroll for the *next* frame, so it is read before a frame runs (`marioland_before()`); read after it, the ground would be a step ahead of the figures.
