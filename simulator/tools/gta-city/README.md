# GTA 1's city as lines

Grand Theft Auto (1997) drawn like a vector arcade game, the way [Giana Sisters](../orbit-game/README.md) is: the city's roofs, kerbs and shores as strokes for the circle generator. So far the map only, from the game's own map file: stills, and a flight over Liberty City that plays on the clock. No game is running yet. The game itself is to run in a patched DOSBox that reads the camera and the cars from its memory, as VICE does for Giana, and sends the same shape packets ("SVS1", [video.h](../../../firmware/controller/src/scenes/video.h)), so the firmware wouldn't change ([#13](https://github.com/BerndDA/arcade-scope-clock/issues/13)).

```
node still.js                                  # four views of Liberty City (NYC.CMP): build/gta/still/nyc-<x>-<y>-<scale>.png, with the orbit counts
node still.js 60,60 160,205                    # other views: the camera's block, x,y (y down, as on the game's printed map)
node still.js MIAMI.CMP 128,128 --scale=0.16   # another city; picture units per block at street level (0.1: about 13 blocks to each side)
node still.js --height=20 --nowalls --scope    # the camera's height in blocks; without the buildings' corners; for a scope's +-1
node still.js 60,60 --game                     # the game's own picture beside it (gtaview.c): <name>-game.png
node still.js --nomiddles --nohidden           # without the road markings; with what the buildings hide
node still.js --nowater --t=2.5                # without the waves; the water's time in seconds (1 by default)
node still.js --nobases                        # without the walls' feet (also for flyover.js)
node flyover.js play                           # the flight on the clock, over Wi-Fi: it switches to VIDEO by itself; Ctrl+C ends it (--ip=A if the broadcast doesn't find it, --once)
node flyover.js play --hz=50                   # 50 frames a second, up to 600 orbits each instead of 1225
node flyover.js play --inside                  # the nearer view: the round screen within the game's 640 x 480, not around it
node flyover.js film                           # the same as a film, build/gta/flyover.mp4 (--fps=50, --seconds=20)
node flyover.js side                           # the game's own picture beside it: build/gta/flyover-side.mp4
node flyover.js stats                          # only the counts
```

**The game** is yours to bring: here the CD re-release (archive.org, `gta1_cd`), unpacked into `build/gta/cd` (out of git, like the Giana disk image). It has the DOS version (`GTADOS/GTA8.EXE`, DOS/4GW) and the three cities in `GTADATA/`: `NYC.CMP`, `MIAMI.CMP`, `SANB.CMP`. Rockstar gave the game away in 2004, but that was a statement on their site, not a written licence: the game's files don't go into the repo.

## The map file (.CMP)

Version 331. A header of 28 bytes (u32 version, u8 style, u8 sample, u16, then the sizes of the routes, objects, columns, blocks and navigation data), then a u32 offset into the column data for each of the 256 × 256 columns, `[y][x]`, then the columns, the blocks, the objects, the routes, the navigation data, and 108 bytes more. The sizes add up to the file's length in all three cities.

- **A column:** u16, the empty levels at its top (0 to 5), then a u16 block number for each level below, from the top. Level 0 is the highest and level 5 the lowest, which is almost always empty. The street's surface is the lid of the level-4 block, so a car drives in level 3, and a building block in level z has its top 4 - z blocks above the street.
- **A block** (8 bytes): u16 type (bits 4 to 6: 0 air, 1 water, 2 road, 3 pavement, 4 field, 5 building; bit 7 flat; bits 8 to 13 the slope), u8 more bits (traffic lights, railway, flips), then the textures of its left, right, top and bottom sides and its lid (0: none).
- **Checked** against the game's printed map (`maps.pdf` on the CD): drawn by type, the park with its lake and both rivers of Liberty City are where they are there, the same way round.

## How it is drawn

[gtacity.c](gtacity.c) is plain C with no platform code, so that the same file can go into DOSBox, as [scopegame.c](../../../vice/vice/src/video/scopegame.c) went into VICE. [gtacity_host.c](gtacity_host.c) runs it on the Mac. [still.js](still.js) turns its strokes into orbits with the firmware's own picture code (the WebAssembly, through [../orbit-game/orbits.js](../orbit-game/orbits.js), the same code as for Giana) and draws the tube's phosphor.

- **Each column** gives its roof (the top of its highest building block, in blocks above the street), the height of a flat block overhead (below), the traffic on its road (type bits 0 to 3: up, down, left, right) and its surface: the highest water, road, pavement or field that has a texture (its own lid or the one on the block below), the level it is in and its slope. Without a texture it is a way nobody sees: Liberty City has roads in level 2 over the river, invisible in the game, which were drawn as two long lines over the water. In level z its floor is 3 - z blocks above the street: a bridge's deck is in level 1, 2 blocks up; water (level 4) counts as the street's height.
- **The camera** looks straight down from its height, so a point h blocks above the street is drawn height / (height - h) times as far from the middle. That is how GTA leans its buildings outward. At height 20, a roof 4 blocks up is drawn 1.25 times as far out. The camera may also turn (GTA's doesn't): the view's angle is the direction at the top of the picture.
- **Edges, not areas:** a stroke goes where something changes. Roofs get their outline at their own height, where they meet a lower roof or the street. On the ground there are the kerbs (road beside anything else), steps between surfaces, and the shores, all at the surface's own height. Each run of the same edge along a row or column of blocks, at the same slope, is one stroke.
- **Bridges and ramps:** GTA's slopes, by their number: 1 to 8 rise a level over 2 blocks, 9 to 40 over 8, 41 to 44 in one; each group in quarters that rise up (-y), down (+y), left (-x) and right (+x), and within a quarter from the low end up. Liberty City's western bridge on the avenue at y 150 climbs on two such ramps of 8 blocks (33 to 40, with 4 flat blocks between) to its deck, with railings of building blocks. Heights are in eighths of a block, so the ramps' kerbs join exactly.
- **Shores:** in the map the banks are steps of whole blocks; the game's textures make them diagonal. The unit edges are chained into lines through their middles, which lie on a step's diagonal, and each line is straightened to within half a block (Douglas-Peucker).
- **The elevated railway:** its girders are flat blocks with a lid in level 2, over the road; one of them has the type of a road. Flat blocks above the street don't count as surface (else that road was 2 blocks up); their outline is drawn at the lid's height.
- **Road markings**, dim, from the game's textures (the style file the map names in its header's byte 4, `STYLE00n.GRY`): for each lid tile, the sides with a yellow line within 6 texels of the side (a row or column at least 3/4 yellow: red and green at least 24 of 63, blue at most a third of red). They are turned as the block turns its lid, and a stroke goes between two roads at the same height where either's texture has a line on that side. The game's lanes alternate a tile with lines (Liberty City's 74, 75) and a plain one (80, 1), so its markings are dashes, the middle too; runs of lined tiles give solid lines. Which tiles carry the dash isn't tied to even or odd blocks, so only the textures tell. Without a style file: a solid dim line where lanes the other way meet (the lanes' directions, type bits 0 to 3), broken at junctions. Along the avenues there was nothing between the kerbs.
- **Water:** waves as dim marks like a "~", two half ellipses (the clock's own ellipses, octants 0 to 3 and 4 to 7). One on each 2 × 2 blocks, put somewhere in them by a hash, where all of it lies on open water wherever it sways. All the same size; each sways a little to and fro along the current (0.15 blocks to each side, once in 4 s), at its own phase. The view's time (`t`) moves them; the flight stretches it a little so that a round holds whole swings of the waves and nothing jumps where it starts again. From high up, where they would lie closer than 0.2 picture units on the picture, only some are drawn, fewer the higher (the share is the square of their spacing over 0.2), each wave with its own threshold so that they go one by one while the camera climbs.
- **Walls:** each outer corner of a building gets a dim stroke (`GTACITY_BACK`, a third as bright) from its roof down to what is next to it, and each wall its foot, dim, where it meets the street or a lower roof. The hidden lines leave out the feet behind the buildings, so a wall that faces the camera is a closed shape and the buildings stand on the ground. The walls themselves are left out.
- **At most 1024 shapes**, as many as the clock's VIDEO scene takes a frame (512 until 2026-12-21). With more, the least needed go first: the waves, then the road markings, then the walls' corners and feet; roofs, kerbs, shores and the railway always stay. A dim line shorter than 0.03 picture units (a dot: from high up a wall or a dash) isn't drawn at all.
- **Hidden lines:** a piece of a stroke (or a wave) is left out where a building or a raised surface (a bridge's deck, a ramp) stands higher than the line of sight from it to the camera. Looking down, that line climbs to the highest roof (4 blocks) within (4 - h) / (camera - h) of the way, so only a few cells are looked at, in quarter blocks. Each stroke is tested in pieces of a quarter block. The whole flight (6246 frames) takes 0.6 s on the Mac.

## Result (2026-12-21)

Liberty City at 0.1 picture units per block (about 13 blocks to each side), the camera 20 blocks high, at Giana's 3 times the usual beam time per length:

| View (block) | Orbits | Roofs, kerbs, shores, railway | Dim: corners, feet, road markings, waves | Blank moves | Shapes | Without the corners | Without the feet |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 60, 60: offices and streets | **583** | 428 | 127 | 28 | 201 | 561 | 537 |
| 160, 205: blocks around courtyards | **557** | 385 | 146 | 26 | 202 | 523 | 512 |
| 105, 105: river bank | **427** | 233 | 175 | 19 | 249 | 408 | 402 |
| 50, 215: a large block | **402** | 295 | 99 | 8 | 141 | 388 | 368 |

All within the 625 orbits of 50 Hz, with 42 to 223 to spare for the cars and people. From this high up there's a lot of city in the picture; the flight is lower.

## The flight

[flyover.js](flyover.js): a camera on a closed path through 18 points over Liberty City, 125 s a round. It goes low (9 to 10 blocks up) over the busiest blocks, those with the most roof edges: downtown in the north-west, the east side, the south. It climbs to 21 and 24 blocks over the rivers and crosses the western bridge at 11. Along an avenue a low flight saw only its two kerbs, so the path avoids them.

- **A real camera:** picture units per block = 1.15 / height, so flying lower brings the ground nearer and makes the buildings lean more, both at once.
- **The view:** the clock's round screen shows all of the game's 640 × 480, its corners on the tube's edge, and the city above and below it that the game's screen doesn't show: about 3 times what the round screen showed when it lay within the game's screen (`--inside`, 2 / height).
- **Speed:** 0.4 × the height in blocks a second, so the ground crosses the screen at the same 0.46 picture units a second at any height (the tube's radius is 1.3). Positions come from the distance along the path (Catmull-Rom), interpolated: looked up in steps, the camera stuttered.
- **Turning:** the top of the picture is where it flies, following the path with a lag of 0.7 s: at most 35° a second.
- **Each frame's beam time** is VICE's (48/16), less in a frame that would need more orbits than the frame rate allows. The firmware's own picture code (orbits.js) counts them, as the clock will.
- **Frame rate** (`--hz`, 25 by default): the clock draws a list as long as it takes (32 µs an orbit) and switches only at a list's end, so 40 frames a second need nothing new there: a frame may then take 756 orbits instead of 600 (31250 / 40, less 25), and each is shown for one pass of 25 ms. The sender must send at the same rate: at 50 frames and lists of 25 ms, frames would be dropped unevenly. At 40 Hz the flight's busiest frame (605) needs no less beam time. On the tube even 25 Hz (1225 orbits a frame) looks good: the phosphor holds the picture long enough, and that's the default now. A frame shorter than its budget is simply drawn again until the next one arrives, so only the busiest frames run at the slow rate.
- **To the clock:** the clock is found as `play.js` finds it (a broadcast of "SVU?"). Each frame goes out as "SVS1" packets (up to 144 shapes each) 60 ms before it is to be shown (VICE: 40 ms; here there's nothing to steer): the clock keeps only 6 frames of 1024 shapes waiting, so at 25 Hz that's 2 of them, and 3 at 50 Hz. "SVU." at the end sends the clock back to its scene. Tested against a stand-in on the Mac: every packet whole, frames 40 ms apart at 25 Hz.

**Beside the game** (`side`): [gtaview.c](gtaview.c) draws the same camera as the game would, from its map and the textures of its 8-bit style file (`STYLE001.GRY`, Liberty City's), at the game's resolution and at the same scale as the clock's picture beside it, as far as the clock's round screen reaches (the ring): the game's own 640 × 480 is the bright part, what lies beyond it darker. Every block's lid and the sides that face the camera, texture-mapped, with a depth buffer by height. The style file: 13 u32 sizes, then side, lid and aux textures, animations, the palette (6 bits) and the rest. The textures are tiles of 64 × 64, four to a row of 256, and the three kinds are one atlas: the side textures end in the middle of a row, and lid n is tile (side tiles) + n. Not drawn: cars, people, animations, the game's lighting (sides a little darker instead), the lids' flips. Compared with it, the railway and the road markings were added to the lines.

Result (2026-12-21): 3123 frames at 25 Hz; orbits median 504, at most 1225: 23 frames (1 %) a little less beam time (46/16). At most 766 shapes, so none is left out; with the clock's former 512, 196 frames lost their road markings and some waves, all of them high up (17 to 24 blocks) where the view takes in up to 27 blocks to each side. At 50 Hz, 33 % of the frames would get less beam time (down to 8/16) and the largest still need 808 orbits of 600. The nearer view (`--inside`): median 276, at most 647, at most 304 shapes.
