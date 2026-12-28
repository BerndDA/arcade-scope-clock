# Jack in the Dark as lines

Jack in the Dark (Infogrames, 1993), the small Christmas game in the engine of Alone in the Dark, as a vector game for the clock, the way of [Doom](../doom/README.md) and [Wolfenstein](../wolfenstein/README.md): on the Mac first, its view on the clock's VIDEO scene.

**State: a start.** The game runs without a window, from the credits into the shop and through its cameras, with stills and counts ([below](#result-2026-12-29)). `make play` has not been built yet, and nothing was tried on the clock.

```
make get GAME=<zip or folder>   # once: the engine, and the game's files from your copy, to build/jack
make rooms    # every camera's picture, its lines beside it: build/jack/still/rooms.png
make stills   # the game at some moments, its lines beside it (FRAMES=100,300 KEYS=U60,L20)
make stats    # the orbits over a stretch of the game
make play     # the game in a window, its view on the clock (CLOCK=<its address> if it isn't found)
```

**The game:** [FITD](https://github.com/yaz0r/FITD) at a fixed commit, unchanged, GPL-2.0-or-later, so the files here are, too. The game's files (`*.PAK`, `*.ITD`) are Infogrames': the disk was given away then, but it is not free software. Engine and data are never in the repo. `make play` needs `sdl3` and `pkg-config` from Homebrew.

| File | What |
| --- | --- |
| [jacksys.h](jacksys.h), [jacksys.cpp](jacksys.cpp) | The machine the engine wants, without a graphics card: keeps the frame's polygons and which of them is seen at each point; also makes the game's own picture |
| [jacklines.h](jacklines.h), [jacklines.cpp](jacklines.cpp) | The frame as strokes |
| [jacktrace.h](jacktrace.h), [jacktrace.cpp](jacktrace.cpp) | A room's picture traced to polylines; no engine in it |
| [jack_play.cpp](jack_play.cpp) | The game in its window, with Doom's sender ([clock.c](../doom/clock.c)) |
| [jack_host.cpp](jack_host.cpp), [still.js](still.js) | Without a window: stills, statistics |
| [build.js](build.js), [stub/](stub) | Build: the engine without its files for SDL, bgfx and ImGui; the headers it still names are empty ones |

## How it is drawn

- **Figures and things** are real polygons in this engine, 3D before painted rooms. An edge with only one face towards the eye is outline, bright; one between two colours (a collar, a glove, a face) is drawn dimmer, and only on figures at least 40 pixels high. Edges between faces of one colour are left out. What meets becomes a polyline again and is thinned, a small figure more and dimmer: a stroke is an orbit at least, however short.
- **What hides what** comes from a buffer (640 x 400) with the number of the polygon seen at each point: an edge is drawn where one of its faces is seen beside it. The game's own masks (what in a room stands before a figure) are applied to it the same way, so a figure goes behind the furniture, and the room's lines end at the figure.
- **Rooms** are pictures of 320 x 200. Their edges are found once for each camera (smoothed against the dither, only the crest of each step, what is shorter than 9 pixels left out), longest and strongest first, those along a mask before others; one that runs beside lines already there (floorboards, bricks) counts less. They are dim and get at most 300 orbits (`--room=`), chosen without the figures, so no line comes or goes when somebody walks past.
- **Texts** in the clock's font, as wide as the game's, without accents, a page to read without its paper; the chosen line of a menu is brighter and underlined.
- **The picture** is 4:3 and as wide as the round screen, which cuts off its corners; on a scope (10 x 8 cm, `--wide`) it goes from edge to edge.

**Not there yet:** pictures of a book, music, the Pico.

## Result (2026-12-29)

At the usual 3 times beam time per length, counted by the firmware's own picture code, over a walk from the credits through four cameras (3749 frames): median 410 orbits, 95 % below 501, at most 521; the most in a single still 568. So all of them stay below the 625 orbits that 50 Hz allow. A room takes some 300 of them, figures and things 110 to 250, a page of the credits 417.

The figures read well from some 60 pixels on. The game has only eight cameras, and their traced rooms are the weak part: shelves full of toys become loose bits.
