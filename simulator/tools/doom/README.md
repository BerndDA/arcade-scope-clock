# Doom as lines

Doom (1993) on the clock as a vector game: the edges of its rooms, its monsters, things and the weapon as strokes for the circle generator. The game runs on the Mac and sends each frame to the clock's VIDEO scene over Wi-Fi, as [GTA](../gta-city/README.md) and [Giana Sisters](../orbit-game/README.md) do, so the firmware doesn't change. The strokes are plain C, single-precision float, so they also run on the Pico itself, with the engine: [firmware/doom](../../../firmware/doom/README.md).

```
make get                               # once: Doom's source and the shareware episode, to build/doom
make play                              # Doom in a window, its view on the clock (CLOCK=<its address> if it isn't found)
make play ARGS="-warp 1 3 -skill 3"    # Doom's own arguments: episode 1, level 3
make play PICTURE=1                    # the game's own picture, dithered, instead of strokes, to compare
make stills                            # places in E1M1, the title and the menus as pictures, Doom's own beside them: build/doom/still
make stats                             # the orbits over the game's three demos
make check                             # the sender against a stand-in for the clock on this Mac, 14 s
node still.js --demo=3 --tics=900,1400 # stills of a demo; more options at the top of still.js
```

**Keys** (in the window on the Mac: the gamepad sleeps while VIDEO plays): arrows, Ctrl fires, Space opens doors, Shift runs, Alt or `,` `.` strafe, 1 to 7 the weapons, Tab the map, Esc the menu. The sound comes from the Mac. Needs `sdl2` and `sdl2_mixer` from Homebrew.

**The game:** [doomgeneric](https://github.com/ozkl/doomgeneric) at a fixed commit, unchanged, and the shareware episode's `doom1.wad` (version 1.9) from Debian's package. Both stay in `build/doom`, never in the repo. Doom's source is under the GPL-2.0-or-later, and as the C files here are built into it, so are they.

| File | What |
| --- | --- |
| [doomlines.h](doomlines.h), [doomlines.c](doomlines.c) | The frame Doom has just drawn as strokes |
| [doomtrace.h](doomtrace.h), [doomtrace.c](doomtrace.c) | Sprites and switches traced to polylines, here when first seen, for the Pico beforehand |
| [doomscreen.c](doomscreen.c) | The title, the menus and the ends of a level and the episode as strokes, and what to draw when |
| [doommap.c](doommap.c) | The map as strokes |
| [doomtext.c](doomtext.c) | Text in the clock's own font, from its one copy ([dlist.c](../../../firmware/common/scope/dlist.c)) |
| [doom_play.c](doom_play.c) | The game in a window (SDL2) |
| [clock.h](clock.h), [clock.c](clock.c) | To the clock: strokes, or the screen as a picture in lines; [Mario Kart](../mario-kart/README.md) uses it, too |
| [doom_host.c](doom_host.c), [still.js](still.js) | Without a window: stills and statistics |
| [build.js](build.js), [check.js](check.js) | Build; the check of the sender |

## How it is drawn

After a frame, the engine's own lists still hold what was visible: the pieces of wall, front to back, each with its columns (`drawsegs`), and the sprites with their pictures (`vissprites`). So the engine needs no change.

- **Walls:** each wall's lower and upper edge, steps, lintels and window sills, computed anew from the map in float (Doom's own are whole pixels). A window for each of the 320 columns keeps what is still open behind the walls in front, as Doom's renderer does. Between two open skies there is no edge.
- **Uprights** only where a wall really has a corner or ends in front of something: not where the BSP cut it, nor where the next wall goes straight on with the same heights.
- **More than the game's screen:** Doom's 90° of width fill the round screen, so above there is more of the world than the game shows. Below its picture are the health (behind a cross) and the ammunition (behind a cartridge). A ring round the screen: you are hit.
- **Monsters, things, the weapon:** their sprites' outlines, and the border of their lighter parts inside, traced from the pixels and thinned (Ramer-Douglas-Peucker) to what can be seen at their size. Far ones are only outlines; large monsters get their lightest parts too. Each hides what is behind it, from its top to its bottom pixel in a column (so nothing shows between its legs).
- **Farther is darker:** walls are bright up to 100 map units, then less and less down to a third at 700 (`doomlines_light`); monsters and things stay bright, so they stand out. Only on the clock's own Doom and in its film: the VIDEO scene knows bright and dim. It saves a seventh of the beam's time.
- **Dim:** walls beyond 700 map units, the dead, spectres. Spectres, the dead and splashes hide nothing: blood close to the camera blanked the whole room.
- **Switches:** the panel, and on it the lights, the slot or the lever, where the wall's texture has them (its offsets and pegging as in Doom). A switch has two textures, off and on; they differ only in the panel, so that is how it is found. The panel's dark parts are traced like a sprite, so they change when it is pressed. From afar only the panel's frame. (`SW1DIRT`'s two walls differ all over: its panel's place is given.)
- **Floors that hurt** (nukage, slime, lava, by the sector's kind) have small waves, each two arcs of an orbit each, at fixed places of the map, up and down in turn; up to 640 map units away, at most 40, and only whole arcs, so a corner of a pool may show none. A radiation suit doesn't change them. Not the trap at the end of E1M8, which looks like any floor in the game, too.
- **Doors:** a panel inside their outline, with a grip at the bottom, both rising with the door; from afar only the panel. They are found by their texture (BIGDOOR, DOOR, EXITDOOR), so a secret door, which has the wall's texture in the game, too, still looks like a wall.
- **The title:** the logo and the marine, drawn by hand over the original (`logo`, `marine` in doomscreen.c); traced automatically it was a tangle. He hides what is behind him.
- **The exit signs:** EXIT in the clock's font, where the sign's texture has it.
- **Keys:** the phosphor has one colour, so each has its letter: B, R or Y. It floats above a key, never too small to be read (on the key, the weapon would hide it), it is on a card on the face of the door that needs it, moving up with the door, in a ring at that door on the map, and in the status between health and ammunition once you have it. Switches that need a key (Doom II) have no letter.
- **For a scope** (`doomlines_wide`; `DOOMLINES_WIDE=1` with `doom_host`): the same view on 10 × 8 cm instead of the round screen: the same 90° of width, above 0.8 of half the width instead of 1, the status in the lower corners, the title larger. Used by the clock's own Doom ([firmware/doom](../../../firmware/doom/README.md)).
- **The map** (Tab): Doom's own window on it, so following, panning, zooming (`-`, `=`, `0`), the marks (`m`, `c`) and the cheat work. Its width fills the round screen; above and below there is more. Walls, teleporters and key doors are bright, steps in the floor or ceiling dim; the level's name stands below. The window is private to Doom's `am_map.c`, so [doommap.c](doommap.c) includes that file, unchanged, and is linked in its place.
- **The menus:** all of them, with the skull (its eyes glow in turn), the sliders, the saved games' names while you type, and the questions, their lines broken for the round screen. In the clock's font, alone on the screen.
- **Not there:** the walls' other textures and the messages ("You need a blue key").
- **The help and the credits** come as a picture in lines, dithered as VICE's and DOSBox's.

## Result (2026-12-27)

At the usual 3 times beam time per length (48/16), counted by the firmware's own picture code:

| Demo | Frames | Orbits: median | 95 % | Most | Over 625 (50 Hz) |
| --- | --- | --- | --- | --- | --- |
| 1 | 5023 | 376 | 603 | 834 | 3.5 % |
| 2 | 3833 | 325 | 531 | 854 | 1.1 % |
| 3 | 2130 | 289 | 592 | 872 | 3.6 % |

Doom makes 35 frames a second: 892 orbits each. The sender gives a frame that would need more than about 850 a little less beam time. The title takes 410 orbits, the menus 116 to 295. A whole level on the map, revealed by the cheat, needs up to about 1100: then the clock repeats a frame's list at 29 instead of 35 a second; walls come first, so what doesn't fit in the 1024 strokes are steps and things (in E1M6 129 of 1153). At most 639 strokes of the 1024 VIDEO takes, so none is left out. The strokes of a frame take 0.3 ms on the Mac, at most 1.4 ms.

`make check`: 35 frames a second, every packet whole and in the protocol's form. Not yet seen on the clock itself.
