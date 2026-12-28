# Wolfenstein 3D as lines

Wolfenstein 3D (1992) as a vector game for the clock, the way of [Doom](../doom/README.md): the edges of its walls, doors, guards, things and the weapon as strokes for the circle generator. So far on the Mac: stills beside the game's own picture, and a player that sends its view to the clock's VIDEO scene. The strokes are float only and without platform code, for the Pico later.

```
make get       # once: the engine and the shareware episode, to build/wolf
make stills    # places in the first level and the game's demos, the game's own picture beside them: build/wolf/still
make screens   # title, menus and a level's end, the game's own beside them: screens.png there
make wide      # places, demos and screens as on a scope's 10 x 8 cm: *-wide.png
make sheet     # every wall picture, sprite and weapon with its lines beside it: sheet-*.png there
make stats     # the orbits over the game's four demos
make play      # the game in a window, its view on the clock (CLOCK=<its address> if it isn't found)
```

**The game:** [Intenseflow](https://github.com/fabiangreffrath/intenseflow) at a fixed commit, unchanged, by its choice of licences under the GPL-2.0, so the C++ files here are, too. id's own source is only for DOS. The data is the shareware episode, **version 1.4**: the engine doesn't know the 1.0. The stills and the wall pictures are made for it; the full game's (`*.WL6`) other walls have no pictures yet. Engine and data are never in the repo. Needs `sdl3` and `pkg-config` from Homebrew.

| File | What |
| --- | --- |
| [wolflines.h](wolflines.h), [wolflines.cpp](wolflines.cpp) | The frame the game has just drawn as strokes; the wall pictures and the weapons |
| [wolftrace.h](wolftrace.h), [wolftrace.cpp](wolftrace.cpp) | Sprites traced to polylines, with Doom's tracer |
| [wolfscreen.h](wolfscreen.h), [wolfscreen.cpp](wolfscreen.cpp) | Title, menus, messages and a level's end as strokes |
| [wolfart.h](wolfart.h), [wolfart.cpp](wolfart.cpp) | Drawn by hand: furniture, faces, the title |
| [wolf_play.cpp](wolf_play.cpp) | The game in its window, with Doom's sender ([clock.c](../doom/clock.c)) |
| [wolf_host.cpp](wolf_host.cpp), [still.js](still.js), [sheet.js](sheet.js) | Without a window: stills, statistics, the sheets |
| [build.js](build.js) | Build: a few of the engine's functions get other names, so ours take their place |

## How it is drawn

- **Walls:** a level is a grid of 64 x 64 tiles, all walls equally high. A ray for each of 320 columns finds the wall behind it; where two columns see different walls, the corner between them is searched for more finely. So a wall of many tiles is one line above and one below, with an upright only at real corners. Farther is darker, as in Doom.
- **Pictures on walls** (flags, portraits, cells, eagles, signs, the elevator's switch) are drawn by hand over the game's; from afar only their frame. A secret wall looks like any other, and takes its picture along when pushed.
- **Plain walls** (stone, brick, wood, slime) have a few joints of their texture, drawn by hand, too, each kind its own. They are dim, so they take a third of the beam time: the longest from 12 tiles on, all of them from 7 on. They come last, the nearest first, and get at most 400 orbits, or what the frame has left (`wolflines_stones`; `WOLFLINES_STONES=0`, for `still.js` `--stones=0`: walls without them). That is detail 2, the owner's choice (2026-12-29); until then it was 1.
- **Detail** (`wolflines_detail` 0 to 2, on the clock 1 to 3; `WOLFLINES_DETAIL=`, for `still.js` `--detail=`): from how many tiles on one sees what is on the walls, and the orbits it may take. For a scope's screen, demos 0 and 2:

  | | Longest joints, all | Pictures' frames, all | Doors' frame, all | A frame's orbits, at most (estimated) | Median | 95 % | Most | Over 625 (50 Hz) |
  | --- | --- | --- | --- | --- | --- | --- | --- | --- |
  | 1 | 5, 3.3 | 11, 4.2 | 11, 3.3 | 600 | 268, 271 | 371, 392 | 507, 488 | none |
  | 2 | 12.5, 7 | 20, 8.3 | 20, 8.3 | 600 | 311, 309 | 442, 438 | 669, 530 | 0.2 %, none |
  | 3 | 20, 11 | 25, 12.5 | 25, 12.5 | 840 | 331, 319 | 463, 477 | 697, 530 | 0.4 %, none |
- **Doors** have a frame and a lock, sliding with them; one that needs a key has its letter, G (gold) or S (silver), as over the key itself and in the status.
- **The weapons** are drawn by hand, too: parts (gun, hand, muzzle flash) that move for each of a weapon's five frames as in the game.
- **Guards, things:** outlines and the borders of their lighter parts. Furniture (tables, barrels, pillars, cages, armour and the like) is drawn by hand, from afar traced. Their shadows on the floor, and the light below a lamp, are left out. The dead and flat things (puddles, bones) hide nothing. The dead are drawn by hand, too, darker than the living, to about 5 tiles away; what is only seen from near (soles, belt, ribs) from 2.5 on.
- **Status:** health behind a cross, ammunition behind a cartridge; a ring round it all when hit.

- **Title, menus, messages, a level's end:** the engine draws them with a few functions (a text, a picture, a bar, a line); ours stand in their place, note what is on the screen and call its own. So every menu is there without being written again, texts in the clock's font, as large as they fit into the round. Pictures of words become words; the title, the hero at a level's end and the four faces are drawn by hand. A message stands alone, without the menu behind it. The small pictures beside the episodes are left out.
- **While the engine waits** (a title, "Press a key") it draws nothing; the player sends the picture again ten times a second. Faded to black, the picture before stays.

- **On a scope** (10 x 8 cm; the clock says so itself, `still.js` `--wide`): the view goes from edge to edge, 0.8 of half its width up and down, the weapon stands on the lower edge, the status in the lower corners. Title and menus fill the screen instead of the round.

**Not there yet:** the story at an episode's end (`make play` sends it as a picture in lines), the full game's walls, the Pico.

## Result (2026-12-28)

With detail 1; the start is now 2, some 40 orbits more ([above](#how-it-is-drawn)).

At the usual 3 times beam time per length, counted by the firmware's own picture code:

| Demo | Frames | Orbits: median | 95 % | Most | Left at 50 Hz (625), least |
| --- | --- | --- | --- | --- | --- |
| 0 | 1055 | 253 | 348 | 472 | 153 |
| 1 | 1284 | 221 | 311 | 414 | 211 |
| 2 | 671 | 257 | 359 | 476 | 149 |
| 3 | 633 | 234 | 295 | 405 | 220 |

So every frame stays below the 625 orbits that 50 Hz allow (Doom: up to 872). The joints of the plain walls are 30 to 50 orbits of a typical one. Title 304, main menu 264, a level's end 340, the fullest screens the credits (549) and the episodes (497). On a scope's screen a typical frame has 230 to 266, the fullest 507, the credits 555. Not yet tried on the clock itself.
