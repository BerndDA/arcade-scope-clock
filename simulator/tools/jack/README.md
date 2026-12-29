# Jack in the Dark as lines

Jack in the Dark (Infogrames, 1993), the small Christmas game in the engine of Alone in the Dark, as a vector game for the clock, the way of [Doom](../doom/README.md) and [Wolfenstein](../wolfenstein/README.md): on the Mac first, its view on the clock's VIDEO scene.

**On the clock's Pico itself:** [firmware/jack](../../../firmware/jack/README.md), with the strokes from here.

**State: a start.** The game runs without a window, from the credits into the shop and through its cameras, with stills and counts ([below](#result-2026-12-29)). `make play` builds on the Mac, but has not been played yet, and nothing was tried on the clock.

```
make get GAME=<zip or folder>   # once: the engine, and the game's files from your copy, to build/jack
make rooms    # every camera's picture, its lines beside it: build/jack/still/rooms.png
make stills   # the game at some moments, its lines beside it (FRAMES=100,300 KEYS=U60,L20)
make stats    # the orbits over a stretch of the game
make film     # a film, the game beside the strokes, with its sounds: build/jack/film.mp4 (KEYS=, TO=3000)
make demo     # the demo's keys anew, from its way (demo.way); after that make check in firmware/jack
make play     # the game in a window, its view on the clock (CLOCK=<its address> if it isn't found)
```

**The game:** [FITD](https://github.com/yaz0r/FITD) at a fixed commit, unchanged, GPL-2.0-or-later, so the files here are, too. The game's files (`*.PAK`, `*.ITD`) are Infogrames': the disk was given away then, but it is not free software. Engine and data are never in the repo. `make play` needs `sdl3` and `pkg-config` from Homebrew.

| File | What |
| --- | --- |
| [jacksys.h](jacksys.h), [jacksys.cpp](jacksys.cpp) | The machine the engine wants, without a graphics card: hands on the frame's polygons; also makes the game's own picture |
| [jackseen.h](jackseen.h), [jackseen.cpp](jackseen.cpp) | The frame's polygons and which of them is seen at each point; without the engine, also the Pico's |
| [jacklines.h](jacklines.h), [jacklines.cpp](jacklines.cpp) | The frame as strokes, also the Pico's |
| [jackroom.h](jackroom.h), [jackroom.cpp](jackroom.cpp) | A picture's strokes, by hand or traced |
| [jacktrace.h](jacktrace.h), [jacktrace.cpp](jacktrace.cpp) | A room's picture traced to polylines, for one that is not drawn; no engine in it |
| [jackart.h](jackart.h), [jackart.cpp](jackart.cpp) | The eight rooms drawn by hand |
| [jackfly.h](jackfly.h), [jackfly.cpp](jackfly.cpp) | The flight from one camera to the next, also the Pico's |
| [jackfly_make.cpp](jackfly_make.cpp) | What it needs, made from the game's files: the drawings in space, the boxes that hide them |
| [jackdemo.h](jackdemo.h), [jackdemo.cpp](jackdemo.cpp), [demo.way](demo.way) | The demo, also the Pico's: the whole game played by itself ([below](#the-demo)) |
| [jack_play.cpp](jack_play.cpp) | The game in its window, with Doom's sender ([clock.c](../doom/clock.c)) |
| [jack_host.cpp](jack_host.cpp), [still.js](still.js) | Without a window: stills, statistics; `JACK_WHERE=1` prints where the one played is, to find a way for `KEYS`. `JACK_WAY="x,z;x,z"` steers them along these points once the keys are used up (all rooms in one space, as in [jackfly.h](jackfly.h)); `x,z,N` stands there N frames, `@x,z,N` turns to look at a point first; the other steps (keys, things from the inventory) are in its head. `JACK_TRACE=1` prints what changes in the game. A point not reached is given up after `JACK_PATIENCE` frames (1500). A walk without bumping into anything: `-3500,-2300;-3800,-600;-3800,2000;-3400,3400;@-2080,4150,300;-4100,2500;@-5740,2420,150;-3900,0;-3900,-2700;-6000,-4600;-7700,-5000;-9600,-2600;-9700,-2300;@-10000,-850,200;@-10800,-4000,150` after the `IN` of [firmware/jack/Makefile](../../../firmware/jack/Makefile); between the toys at the store room's door only a slanting way fits |
| [film.js](film.js) | The film: its parts are made side by side, the game runs the same with the same keys. `JACK_FOLLOW=1 JACK_WAY=...`: on the left the game's own cameras, on the right the camera behind. The demo: `JACK_TICKS=4 JACK_DEMO=1 JACK_FOLLOW=1 node film.js --to=5241` |
| [build.js](build.js), [stub/](stub) | Build: the engine without its files for SDL, bgfx and ImGui; the headers it still names are empty ones |

## How it is drawn

- **Figures and things** are real polygons in this engine, 3D before painted rooms. An edge with only one face towards the eye is outline, bright; one between two colours (a collar, a glove, a face) is drawn dimmer, and only on figures at least 40 pixels high. Edges between faces of one colour are left out. What meets becomes a polyline again and is thinned, a small figure more and dimmer: a stroke is an orbit at least, however short.
- **What hides what** comes from a buffer (640 x 400) with the number of the polygon seen at each point: an edge is drawn where one of its faces is seen beside it. The game's own masks (what in a room stands before a figure) are applied to it the same way, so a figure goes behind the furniture, and the room's lines end at the figure.
- **Rooms** are pictures of 320 x 200, the game has only eight. They are drawn by hand over those pictures, as lines and ellipses in the game's pixels: walls, counter, doors and shelves as they are, of the toys only those that can be recognised, of the floor some boards. A picture is known by eight of its rows, of which four must fit. They are dim, and end at the figures.
- **A picture that is not drawn** is traced: its edges are found once for each camera (smoothed against the dither, only the crest of each step, what is shorter than 9 pixels left out), longest and strongest first, those along a mask before others; one that runs beside lines already there (floorboards, bricks) counts less. They get at most 300 orbits (`--room=`), chosen without the figures, so no line comes or goes when somebody walks past.
- **From camera to camera** the game cuts; here the view flies over in 0.5 to 0.9 s and the game waits. Seen from the cameras themselves nothing is changed.
  - The engine knows each room as boxes against which its figures bump, and where each camera stands. A ray through each stroke of a drawing finds the box behind it, so the stroke gets a place in space; what is a toy on a shelf lies flat on the shelf's front.
  - The first camera's strokes are drawn up to 0.8 of the way, the second's from 0.3 on, only once where both have a line, and between them the boxes' own edges. The boxes hide what is behind them, by a buffer of 160 x 100. Figures are drawn by the engine through the moving camera.
  - To the street and the store room it flies through the door. Between the two cameras in the store room, and within a second after a flight, it stays a cut. `JACK_FLY=0`: cuts everywhere.
- **The camera behind** the one played, in the shop and the store room (`JACK_FOLLOW=1`; on the clock in the menu, CAMERA): the game goes on switching its own cameras unseen. The street is only the intro and keeps the game's camera; from there the view glides through the door. Near the door between the two rooms both are drawn. The gum machine on the counter, where the dime goes, and Jack's box have shapes of their own (`gum()`, `jack()` in [jackfly_make.cpp](jackfly_make.cpp)), a little brighter than the room: put together from the cameras' drawings they could not be made out. Whoever stands before Jack's box sees him from close by (`before_jack()`), from where his eyes are seen most over the talk; when she gives him something, a cut to her face from beside the box for a moment. At the gum machine she is seen past its glass while she puts the dime in. A small figure that the game follows for a moment (the marionette) is seen from the front; while she stands before it, with the oil, both from the side. With the drum at the chest first her face, then the toys on their way into it, and her face again for each that is in. Whoever walks always has the camera behind. The shelves behind the counter are drawn anew, too (`shelves()`): each board once and a few toys, where the drawings had a dozen lines beside each other for it.
- **Jack's face**: his eyes and his mouth, each known by its colour, are drawn whatever his size, with a pupil in each eye (which the game doesn't have); the thin black lines on his face are left out (`is_jack()`, `pupils()` in [jacklines.cpp](jacklines.cpp)).
  - The shop's five drawings become one: of an edge that several have only the best one's line, a thin board as one line, and a floor of its own instead of theirs, whose boards crossed. 982 strokes.
  - The camera follows with a delay, inside the walls and closer where something is behind it. It shows all figures of the room, not only those the game's camera would.
  - The toy train in the shop window is made for the camera outside only: its loop is larger and lies below the sill. It is moved along that camera's lines of sight until it stands on the rails, so from outside nothing changes.
- **Texts** in the clock's font, as wide as the game's, without accents, a page to read without its paper; the chosen line of a menu is brighter and underlined.
- **The picture** is 4:3 and as wide as the round screen, which cuts off its corners; on a scope (10 x 8 cm, `--wide`) it goes from edge to edge.

## The demo

The game has none, so here is one: the whole game in 5:49 minutes, from the knock at the door to its last pictures. [demo.way](demo.way) says where to go and what to use, at a pace one can follow: in the inventory a rest at each row, a look at what is chosen, two seconds for what is found. `make demo` plays it once and keeps only the keys held at each frame ([jackdemo_keys.inc](jackdemo_keys.inc), 1.2 KB of text, nothing of the game).

Played back, each of the engine's frames gets its keys and always 4 of the game's 60 ticks a second, and the engine's `rand()` is ours: so it goes the same way on the Mac and on the clock, with each camera setting. If the way changes: nine variants of its waits in the shop all came to the end, it doesn't hang on a frame.

**The end** was never to be seen before: the engine reads three numbers after a command that has one in this game, and stumbled right after THE END. Ours steps back (`playSequence()`), and seven pictures of Alone in the Dark 2 follow, as in the original. They are traced, and hard to make out.

**Not there yet:** pictures of a book, music (the clock's firmware [has it](../../../firmware/jack/README.md#how-it-fits)).

## Result (2026-12-29)

At the usual 3 times beam time per length, counted by the firmware's own picture code, over a walk from the street through six of the eight cameras (2590 frames of a film): median 393 orbits, 95 % below 466, at most 520; 50 Hz allow 625. A room takes 210 to 340 of them, figures and things 60 to 250, a page of the credits 417.

The figures read well from some 60 pixels on; far away they are a bright spot. Traced, the rooms had taken as much and their shelves were loose bits: hence drawn. The two of the store room have been seen only without figures.
