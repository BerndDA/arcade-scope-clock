# Super Mario Kart as lines

Super Mario Kart (SNES, 1992) as a vector game: the track's edges in perspective, the karts with their eight drivers, the map above the horizon. The game runs on the Mac in a window, its strokes go to the simulator's viewer page, or over Wi-Fi to the clock's VIDEO scene.

```
make get                 # once: the emulator and the maths chip's emulation, to build/snes
make play                # the game in a window, straight to the first race; its strokes in Chrome
make play MENUS=1        # from the title on (the menus are only in the window)
make play CLOCK=1        # on the clock, too, found by broadcast (or CLOCK=<its address>); it switches to VIDEO by itself
make stills              # stills beside the game's own picture: build/snes/still
node still.js 2280 2700  # other frames; 2480:BrL presses buttons from a frame on, 2300@80,215,32768 puts the kart elsewhere, 2316=d70,4 writes a byte to the RAM; --scope: for a scope's 10 x 8 cm
node drivers.js          # all eight drivers from five sides: build/snes/still/drivers.png
```

**Keys** (in the game's window): arrows steer, X accelerates, Y brakes, Space or A hops and drifts, C the item, S X on the pad, Enter start, Esc quits. The sound comes from the window. Needs `sdl2` from Homebrew.

**The game** is yours to bring: `build/snes/Super Mario Kart (USA).sfc` (512 KB, no copier header). The emulator is [LakeSnes](https://github.com/dinkc64/LakeSnes) (MIT), the cartridge's maths chip [bsnes](https://github.com/bsnes-emu/bsnes)' DSP-1, both unchanged at fixed commits in `build/snes`, never in the repo. bsnes is GPL-3.0, so a program built with it is, too; `smklines.c` doesn't use it.

| File | What |
| --- | --- |
| [smklines.h](smklines.h), [smklines.c](smklines.c) | The track traced to lines, the view, the karts: plain C, float |
| [smkdrivers.h](smkdrivers.h), [smkdrivers.c](smkdrivers.c) | The eight drivers' strokes, drawn by hand |
| [drivers_host.c](drivers_host.c), [drivers.js](drivers.js) | The sheet of all drivers |
| [smk.h](smk.h), [dsp1.cpp](dsp1.cpp), [cart1.c](cart1.c) | The DSP-1 in LakeSnes' cartridge, and what the game asks it |
| [smk_play.c](smk_play.c), [play.js](play.js) | The game in a window (SDL2); the page and the strokes on localhost |
| [smk_host.c](smk_host.c), [still_host.c](still_host.c), [still.js](still.js) | Without a window: frames, RAM, the camera's log, stills |
| [../doom/clock.c](../doom/clock.c) | To the clock (GPL-2.0-or-later) |
| [build.js](build.js) | Build |

## How it is drawn

- **The track** is a map of 128 x 128 tiles (RAM `$7F0000`), and the game has a table of what each tile is to the karts (`$7E0B00`: road, slow ground, wall, end of the world, things on the road). So its edges come from the driving physics, not from colours: marching squares between the tiles, the road smoothed so its diagonals are straight, thinned (Ramer-Douglas-Peucker). Once a track, and again when a coin is taken. The first track: 48 lines, 322 points.
- **White lines on the road:** from the pixels of the road's tiles (mode 7 VRAM and colours), not from tile numbers: a small bright shape becomes the bars it is made of, so a grid box is three strokes. What is longer than 48 pixels is left out: the white borders are the road's edges, already there. The chequered start line is drawn as a ladder, and marked on the map. Far away, strokes too short to see are left out.
- **Item panels and coins:** from the same table (`14`: a panel, 2 x 2 tiles; `1A`: a coin, one tile), and gone from the map when taken. A panel is its frame, near by also the question mark, turned as on the panel itself; a coin is a flat ring.
- **The camera** is the game's own. For the perspective it gives the DSP-1 the point looked at, the distances, the azimuth and the tilt ("parameter", command 2), once for each half of the screen; the view uses the last one, player 1's in a one-player race.
- **The karts:** place, height, heading and driver from their 256 bytes each at `$7E1000` (`+18`, `+1C`, `+20`, `+2A`, `+12`). The kart is a small solid in the track's perspective, only the sides that face the eye. The driver stands upright on it, drawn from behind, from the side (mirrored for the left) or from the front, whichever is closest. Farther away the details go, then the kart, and at last a small ring is left.
- **Pipes:** the game keeps the four next ones as objects of 128 bytes at `$7E1800`, laid out as the karts, and exchanges them as the player comes round; `+04`, the address of the object's code, is `$E4E7` for a pipe. Other kinds of object aren't drawn yet.
- **Place, lap and item** stand in the sky beside the map. Place: `$7E1040`, doubled; lap: `$7E10C1` (`7F` before the line, `80` the first); item: `$7E0D70` (0 mushroom, feather, star, banana, green shell, red shell, ghost, coin, 8 lightning) and its state `$7E0D71` (`A0` the box rolls, `80` it blinks, `C0` ready). The red shell, the one that finds its aim, has a crosshair instead of the green one's hexagon.
- **Thrown items** are objects of the same kind at `$7E1A00` (code `$F243`; `+12` is 0 once gone). `+7C`, the picture, tells them apart: `8000` a banana, `8280` and `8500` a turning shell (`+14` with `0600`: a red one), `8780` a poison mushroom. Any other is a ring. In the air, a small ring on the road shows where it is.
- **Hiding:** the karts and pipes are drawn from the nearest on, those well behind the player left out (they would cover the player; in the game the picture ends there), and each leaves two boxes (kart, driver) that cut the lines and the eighths of the ellipses of everything behind it.
- **The page:** `pico.html?live` reads the packets the clock sends over USB ([viewer.h](../../../firmware/controller/src/system/viewer.h)) from the server it came from. The strokes are made into orbits by the firmware's own [dlist.c](../../../firmware/common/scope/dlist.c), so what is seen is what the clock would draw.

## On the clock

The sender is Doom's ([clock.c](../doom/clock.c)), with a frame's orbits limited to 490 for 60 frames a second. The race goes as shapes, in the round version: the VIDEO scene cuts shapes to the tube's edge, on a scope, too. The menus go as a picture in lines, 30 a second. The keys are the Mac's: the clock's gamepad sleeps during VIDEO.

**Measured** on the clock (2026-12-23, about 11 s each, standing at the start): all 60 frames a second arrive and are shown. `SMK_DELAY` is how long after the fastest packet a frame is shown: with 40 ms (the default) 3 of 660 frames were skipped, all in one second, with 25 ms 14, with 15 ms 28. The game itself takes a frame or two from a key to the kart's heading, and six to its own picture turning. `SMK_STATS=1` prints the clock's statistics, `SMK_SECONDS=12` ends after so long.

## State (2026-12-23)

The first track, one player: 150 to 470 orbits a frame (the most on the item panels) of the 520 there are at 60 Hz. Missing: coins flying off after a bump, hills, the time and the number of coins. Other tracks and two players are not looked at.
