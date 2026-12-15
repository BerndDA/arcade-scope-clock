# Sprite-to-orbit (experiment)

An original C64 game, played by VICE, drawn like a vector arcade game: only the shapes that matter, as lines and circles for the circle generator. So far offline: The Great Giana Sisters, the first 12 seconds of stage 1, as stills and a film. No clock, no change to VICE or the firmware.

```
(cd ../../../firmware/sid-bridge && make vice)   # once
python3 capture.py "GIANA SISTERS.D64"           # plays in VICE (its window opens), records: about a minute
node shapes.js stills                            # build/orbit-game/still-{gap,jump,hit,owl}.png and the orbit counts
node shapes.js film                              # film.mp4: the run beside the original
node shapes.js poses                             # poses.png: the figures, large
```

The disk image is yours to bring. What the capture takes from it (memory, screens) and the pictures stay in `build/orbit-game`, out of the repo.

## How it works

- **Capture** ([capture.py](capture.py), [vmon.py](vmon.py)): VICE's binary monitor stops the game once a frame at its raster interrupt. A small bot runs right and jumps at gaps, walls and owls; a second run hits the first gold block.
- **What the game gives:** screen codes at `$C800`, the level's fine scroll in `$0404`, the sprites' registers. Giana is always sprites 0 to 2 (a pixel lower each), enemies 3 to 7; even the crystal that pops out of a block is a screen code. A live feed needs no more than that.
- **The playfield** ([shapes.js](shapes.js), `playfield`): a rule per group of codes: ground as one stroke from gap to gap, rows of blocks as two long strokes with walls between, an oval in a gold block, crystals as diamonds, mushrooms, pipes, stairs, bridges. Clouds, bushes, brick texture and the status line are left out. `stills` and `film` name the codes without a rule.
- **Giana:** tracing her 25 pixels faithfully gave 50 strokes and a blob. So she is a cartoon of about 25 shapes whose skirt, shoes and stretched arm are measured in each sprite: all 15 poses come from one drawing. Each shoe is a stroke with the tilt of its white pixels, its height over the ground counted 1.2 times, so that the feet lift in the walk as they do in the game. The owl is drawn by hand, other enemies are still traced (`borders`) and would need a drawing too.
- **The view:** 0.0135 picture units per C64 pixel, the ground at -0.8, 22 pixels ahead of Giana: about 75 pixels to each side at the ground.
- **The orbits** come from the firmware's own picture code (the WebAssembly), with the DG7-74A's gain. A centre can't lie beyond ±1 of the outputs, so at gain 1 (DG7-32, a scope) the outer shapes would fold in: `--scope` draws all of it smaller.

## Result (2026-12-16)

At 3 times the usual beam time per length, as there is room; 50 Hz allows 625 orbits. A blank move costs an orbit only beyond about half the screen (`long_jump` in the controller's stream.c).

| Still | Orbits | Giana | Enemies | Playfield | Blank moves |
| --- | --- | --- | --- | --- | --- |
| Approaching a gap | **79** | 25 | 0 | 53 | 1 |
| Mid-jump over it | **85** | 28 | 0 | 57 | 0 |
| Hitting a block, the crystal pops out | **162** | 28 | 0 | 134 | 0 |
| An owl on its pipe | **148** | 25 | 18 | 105 | 0 |

The whole run, 609 frames: median 137 orbits, at most 185; every code in it has a rule.

Not tried yet: the rest of the stage and the other stages (more codes and enemies), and the real beam.
