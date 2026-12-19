# Sprites to orbits: the sheets, and a hand-drawn dragon (2026-12-20)

How the games' sprites were taken once, put beside their orbits on a sheet, and what came of it: Bubble Bobble's figures are now traced while the game runs, and a hand-drawn dragon shows what drawing them by hand would give. The pictures and the sprite data are game data and stay in `build/orbit-game`, out of the repo. The links below only work in a checkout where they were made.

## The toolchain

```
your disk image (.d64)
 ├─ VICE, all 32 stages ─ sprites.py ─────────────▶ sprites.json ──┐
 └─ our C64 emulator, the demo ─ bubble_sprites ──▶ bubble-sprites.json ──┤
                                                                         ▼
  shapes.js sheet [bubble]: each sprite ─▶ its shapes ─▶ orbits ─▶ phosphor ─▶ PNG
     Giana:         VICE's scopegame.c (shapes_host), as the clock gets them from VICE
     Bubble Bobble: the firmware's tracer, firmware/common/scope/sprite.c (sprite_host)
     orbits:        the firmware's picture code as WebAssembly (simulator/js/scope-wasm.js)
```

Run it from this folder. The C64 state `bubble.c64` comes from `make bubble D64=...` in the controller, and `start.vsf` from `reference.py` or `capture.py`.

```
python3 sprites.py [frames [stages]]   # Giana: about 25 minutes in VICE
cc -O2 -std=c11 -DC64_GAME -I../../../firmware/common/c64 -I../../../firmware/common/scope -I../../../firmware/common/bubble bubble_sprites.c \
  ../../../firmware/common/bubble/bubble_game.c ../../../firmware/common/c64/c64.c ../../../firmware/common/scope/*.c -lm -o ../../../build/orbit-game/bubble_sprites
../../../build/orbit-game/bubble_sprites ../../../build/orbit-game/bubble.c64 > ../../../build/orbit-game/bubble-sprites.json
node shapes.js sheet                   # sheet-giana.png, sheet-others.png
node shapes.js sheet bubble            # sheet-bubble.png
```

| Step | What it does |
| --- | --- |
| [sprites.py](sprites.py) | Starts from the stage-1 snapshot and goes to each stage with the game's cheat (`$20`, `$46D`). The bot of `capture.py` plays, with its jumps a bit at random so each try gets elsewhere. Every sprite of sprites 3 to 7 is noted once: its 63 bytes, colour, multicolour registers, expansion, stage and frame. After a game over the game shows its high score and its raster interrupt stops; after 10 s without it the stage starts again. Giana's 15 poses come from memory: `$CC00`, and the punk set at `$A080` (`$30` to `$57`; `$5A` is never swapped). |
| [bubble_sprites.c](bubble_sprites.c) | Bubble Bobble's demo on our emulator (30,000 frames): every sprite the VIC-II shows, with its figure (`$B2` on), state and pose (`$8520`). There's no VICE run: our emulator matched VICE frame for frame for Giana. |
| [shapes.js](shapes.js) `sheet` | Three panels per sprite, all at 8 screen pixels per C64 pixel and centred on the sprite's point (12, 12): the C64's pixels in their colours, the orbits, and the orbits over the dimmed pixels. The label gives the shapes and the orbits at game size. Only the sprite's own shapes are counted (part 0 for Giana, 1 for the others). |
| [sprite_host.c](sprite_host.c) | The firmware's tracer on the Mac: sprites in, shapes out, for `sheet bubble`. |

Results: [sheet-giana.png](../../../build/orbit-game/sheet-giana.png) (29 poses), [sheet-others.png](../../../build/orbit-game/sheet-others.png) (67 sprites from 32 stages; only what the bot met, as most stages weren't played to their end), [sheet-bubble.png](../../../build/orbit-game/sheet-bubble.png) (64 sprites).

## Bubble Bobble: the figures traced at runtime

Fizz and the Jellies, our own figures, are gone. [bubble_game.c](../../../firmware/common/bubble/bubble_game.c) now takes each figure's sprite from the VIC-II (bank, pointer, colours, place) and draws what [sprite.c](../../../firmware/common/scope/sprite.c) makes of it:

- the borders between colours, followed through the middles of the pixels' edges (a staircase becomes a slope) and thinned with Douglas–Peucker, as scopegame.c does for Giana's enemies;
- small enclosed spots (eyes, holes) as ellipses;
- the outline bright, the borders inside at 0.4 of it;
- at most 56 shapes: if a sprite needs more, it is traced again more coarsely;
- the last 16 results kept, keyed by which pixels share a colour, so a figure that blinks black isn't traced again. That takes about 10 KB of RAM (the firmware went from 92.1 to 94.1 %).

Two places don't use the game's sprites: the big bubble a player flies in with (sprites from `$D1` on) stays a circle with the standing dragon in it, and a caught monster, which the game draws in characters, is its sprite, smaller. On the clock: a frame takes 3.7 ms on average and 5.8 ms at most, none of 1,249 frames over 17 ms (5.7 and 11.5 ms before). In the demo 234 to 251 orbits a frame, at most 366 of 625.

## A dragon by hand (a study, not in git)

To see what a proper dragon would look like on the scope, the player's standing pose (`$60`) and blowing pose (`$68`) were drawn by hand. The script and the picture are kept out of git on purpose: [dragon.png](../../../build/orbit-game/dragon.png), made by `node build/orbit-game/dragon.js` from the repo's root. It reads `bubble-sprites.json` and `sprite_host` (both from `sheet bubble` above), and takes `orbits` and `png` from shapes.js.

Each row: the C64 sprite, today's trace, the drawing by hand, and both at game size (0.0085 units a pixel).

- **Drawn for the circle generator.** An ellipse, or an arc of one by octants, is a single orbit and perfectly smooth, but always axis-aligned. So the head, eyes, pupils, body and feet are ellipses and arcs; the spikes, fang, tuft, grin, jaws and tail are lines.
- **Standing:** a round head with a tuft, two big eyes with pupils looking ahead, a wide grin with the fang, three spikes down the back, a round body with the feet as half-ovals, and the tail on the ground. 21 shapes, 23 orbits (traced: 56).
- **Blowing:** the head lifted on a thin neck, its jaws open to the right like a crocodile's (the upper one long, the lower short), a fang, the eye behind the mouth's corner, and nothing under the chin down to the body. 27 shapes, 29 orbits (traced: 50).
- **At game size**, with a scope's thin beam (`dragon.js` draws with its own `phosphor`, 0.0022 units, instead of the simulator's softer glow), the hand-drawn dragon reads as one. The trace is busy: its many corners are bright dots, as a line's ends are brighter. At that size every shape gets one orbit, so the game-size panels are shown with more gain.

What it would take for the game: one drawing for each of the player's 12 walking and blowing poses and 7 hit poses, and the monsters'. Nothing of this is in the firmware.
