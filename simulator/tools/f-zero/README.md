# F-Zero as lines

F-Zero (SNES, 1990) as a vector game, the way of [Super Mario Kart](../mario-kart/README.md): the track's edges with their lamps in perspective, the cars, the map above the horizon. The game runs on the Mac in a window, its strokes beside it on the simulated clock (the simulator's viewer page) or on the clock's VIDEO scene over Wi-Fi. For the clock's own Pico: [firmware/fzero](../../../firmware/fzero/README.md).

```
make get                 # once: the emulator, to build/snes (Mario Kart's)
make play                # straight to the first race, Mute City I; beside it the simulated clock in Chrome
make play COURSE=3       # alone on one of PRACTICE's seven courses
make play MENUS=1        # from the title on
make play CLOCK=1        # also on the clock over Wi-Fi (or CLOCK=its address), by Doom's sender; the sound stays on the Mac
make scenes              # the menus, the words over a race, its end: all beside the game's on one sheet, build/snes/fzero/scenes/all.png
make stills              # stills beside the game's own picture: build/snes/fzero/still; COURSE=3, ROUND=1 for the round screen
node still.js 1800 2100 --course=2 2060=B70,00   # other frames; 1955:Br presses buttons, 2060=B70,00 writes a byte to the RAM
```

**Keys** (in the game's window): arrows steer, X accelerates, Y brakes, Space or C the boost, A and D lean, Enter start, Backspace select, Esc quits. **Gamepad:** as for Mario Kart; on the clock's own A accelerates, B leans to the side one steers, up is the boost, down brakes. Needs `sdl2` from Homebrew.

**The game** is yours to bring: `build/snes/F-Zero (USA).sfc` or `build/snes/f-zero_202501/F-Zero (USA).sfc` (512 KB, no copier header), never in the repo, nor pictures of it. The emulator is [LakeSnes](https://github.com/dinkc64/LakeSnes) (MIT), unchanged. The cartridge has no maths chip.

| File | What |
| --- | --- |
| [fzlines.h](fzlines.h), [fzlines.c](fzlines.c) | The track traced to lines, the view, the cars: plain C, float |
| [fzmenus.h](fzmenus.h), [fzmenus.c](fzmenus.c), [fzdraw.h](fzdraw.h) | The words over a race and all other screens, from the RAM alone; what both draw with |
| [fz_play.c](fz_play.c), [play.js](play.js) | The game in a window (SDL2); the page and the strokes on localhost |
| [fz.h](fz.h), [ppu1.c](ppu1.c) | A tap at LakeSnes' picture chip, to look things up: each line's matrix, the sprites, the layers |
| [fz_host.c](fz_host.c), [still_host.c](still_host.c), [still.js](still.js) | Without a window: frames, RAM, stills |
| [scenes.js](scenes.js), [build.js](build.js) | The ways through the menus; the build |

## How it is drawn

- **The map** is 8192 x 4096 pixels, 1024 x 512 tiles, packed in three steps in bank `$7F`: 32 x 16 panels (a byte each, at the address in `$B0`, `$4C00`), each panel 16 rows (words at `$5000`), each row 16 blocks (words), each block 2 x 2 tiles. Two courses can share one map (Sand Ocean and Death Wind).
- **What a tile is** comes from the driving physics (`$00:8E3C`, `$03:9187`), not from colours: up to `68` the outer half of the barrier's lamps, up to `81` the wall, `82` to `CF` what one drives on, from `D0` on outside. On the road: `9B` start line, `A5` a hole, `A7`-`AF` rough, `B0`-`B8` ice, `B9` recharge, `BA`-`BF` jump plate, `C3`-`C7` dash arrow, `C8`-`CB` mine. `9E` is in Mute City's houses, too, in single columns, which are left out.
- **The lines:** marching squares and Ramer-Douglas-Peucker, as for Mario Kart; Mute City I has 20 lines with 490 points. The charging strips have rungs across that run forward, rough ground has loose stones (up to 30 a frame), both only within 200 pixels: so they are told apart. A ring each 32 pixels along the edge is a lamp: on a straight they are what shows the speed.
- **The camera** is the player's own place and heading. The matrix of line y has the scale 16000 / 256 / (y - 35.5): a level camera 62.5 pixels above the road and as far behind the player. The picture's pivot is the player's position, on line 176. The heading in the RAM is finer than the matrix (192 steps a turn), so the picture turns more smoothly than the game's. It is drawn 0.78 as high, to leave room for the map above the horizon.
- **The cars**, five, two bytes each: x `$0B70` (fraction `$0B80`), y `$0B90` (`$0BA0`), heading `$0BD0` (`$C000` a turn, clockwise from north), height `$0BC0` (256 a pixel, 5 to 6 on the ground), there or not `$0B00` bit 7, colours `$0C40` (palette 4 blue, 5 green, 6 gold, 7 pink). From behind they are drawn by hand after the sprites, from other sides as a small solid. The player's own has its body ahead of the back, too: shoulders, nose and canopy in depth, seen from above and turning with it.
- **Beside the map:** place `$0DC8`, speed `$0A58` (three digits), time `$C0` (BCD), power `$C9` (`$0800`: full), laps completed `$0F53` (drawn: the lap one is on, of five), the boosts left as marks above it.
- **Past the finish** the player's slot is only the camera, which looks around; the car drives on in a sixth slot (`$0B0A`, `$0B7A`, `$0B9A`, ...). Bit 5 of `$0B0A`: it broke, drawn as splinters flying apart.
- **The jets glow** while the throttle is held, as in the game: its sprites 60 to 63 (tiles `62`, `63`, `72`, then none, a frame each) say how, drawn as rings in the player's jets.
- **Fire:** `$0CF4` counts a boost down from 255: flames from the lower jets. While the power falls, sparks, on the side where the map has a barrier beside the car.
- **The skyline** turns with the heading, 48 fields around, one kind for each place by the course's number `$53` (0 to 14, the three leagues' five each): roofs, islands and clouds, dunes, a ridge, pillars, masts, pyramids, tables. Drawn anew after the game's, not read from it.

## The words and the menus

- **Which screen:** `$54` is 0 title, 1 menus, 2 race, 3 results, `$55` the step in it, `$5A` the cursor, `$52` the car chosen, `$F0` YES or NO, `$90` the league. The list is at the top of [fzmenus.c](fzmenus.c).
- **The game's words** (4 LAPS LEFT, POWER DOWN, GIVE UP?, the course names, the times) are sprites, 8 x 16 pixels a letter; their table's copy at `$0200` is read back to text and written in the clock's own font, at its place. Over a race the first 20 sprites are words. READY and GO are large sprites, known by their tiles. The road leaves room behind them.
- **The menus** are drawn anew, their texts and the cars' data sheets are in our code. A course's name comes with its map, large.
- **Q, X and Z** of the game's letters are not known, J is a guess: no word seen so far has them.

## State (2026-12-25)

Orbits a frame, of the 520 there are at 60 Hz (from `make scenes`; the race from its first 20 seconds or so on each of the 15 courses, frame by frame, the most at a start on Sand Ocean):

| Screen | Orbits |
| --- | --- |
| Race | 190 to 480 |
| Finish, explosion, YOU LOST | 100 to 260 |
| Title | 230 |
| Car and its data sheet | 340 to 400 |
| League, class, rival | 210 to 300 |
| Course name with map | 255 to 310 |
| Results, TRY AGAIN | 70 to 175 |

All 15 courses were looked at a few seconds after their start (c0 to c14 of `make scenes`), not all the way round. Not drawn: the score, the lives left, "S OK!!" when a boost is won, CHECK behind the car, the end of a league.
