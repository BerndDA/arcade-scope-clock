# Super Mario Kart as lines

Super Mario Kart (SNES, 1992) as a vector game: the track's edges in perspective, the karts with their eight drivers, the map above the horizon. The game runs on the Mac in a window, its strokes go to the simulator's viewer page, or over Wi-Fi to the clock's VIDEO scene. On the clock itself, without the Mac: [firmware/kart](../../../firmware/kart/README.md).

```
make get                 # once: the emulator and the maths chip's emulation, to build/snes
make play                # the game in a window, straight to the first race; its strokes in Chrome
make play MENUS=1        # from the title on
make play SCENE=podium   # straight to a scene, also with CLOCK=1: title menu driver twoplayers cup start finish
                         # results standings podium courses record giveup rankedout
make menus               # these scenes beside the game's own pictures: build/snes/menus
make play CLOCK=1        # on the clock, too, found by broadcast (or CLOCK=<its address>); it switches to VIDEO by itself
make sound               # the first race's sound as WAVs, the game's own and the SID's: build/snes/sound
make stills              # stills beside the game's own picture: build/snes/still
node still.js 2280 2700  # other frames; 2480:BrL presses buttons from a frame on, 2300@80,215,32768 puts the kart elsewhere, 2316=d70,4 writes a byte to the RAM; --scope: for a scope's 10 x 8 cm
node drivers.js          # all eight drivers from five sides: build/snes/still/drivers.png
```

**Keys** (in the game's window): arrows steer, X accelerates, Y brakes, Space or A hops and drifts, C the item, S X on the pad, Enter start, Esc quits. The sound comes from the Mac, or with `CLOCK` from the clock's SID; with `SOUND=pcm` besides, the clock plays the SNES' own sound. Needs `sdl2` from Homebrew.

**Gamepad:** the clock's ([ODROID-GO](../../../firmware/odroid-go-gamepad/README.md)), connected to the Mac over Bluetooth; the window needn't be in front. It has too few buttons for the SNES, so they change with the scene:

| Pad | Racing | Menus |
| --- | --- | --- |
| A | accelerate | OK |
| B | hop, drift | back |
| Up | use the item, if there is one | up |
| Down | brake | down |
| Menu, Volume | item, brake | |
| Select, Start | Select, Start (pause) | |

The pad talks to one host at a time. While VIDEO runs the clock leaves it alone, so: start the game with `CLOCK=1`, then connect "Scope Clock Pad" in the Mac's Bluetooth settings (the first time it pairs). Afterwards disconnect it there, or the clock doesn't get it back. Other gamepads that SDL knows (Xbox, PlayStation, Switch) work by their buttons' places, as on the SNES pad.

**The game** is yours to bring: `build/snes/Super Mario Kart (USA).sfc` (512 KB, no copier header). The emulator is [LakeSnes](https://github.com/dinkc64/LakeSnes) (MIT), the cartridge's maths chip [bsnes](https://github.com/bsnes-emu/bsnes)' DSP-1, both unchanged at fixed commits in `build/snes`, never in the repo. bsnes is GPL-3.0, so a program built with it is, too; `smklines.c` doesn't use it.

| File | What |
| --- | --- |
| [smklines.h](smklines.h), [smklines.c](smklines.c) | The track traced to lines, the view, the karts: plain C, float |
| [smkdrivers.h](smkdrivers.h), [smkdrivers.c](smkdrivers.c) | The eight drivers' strokes, drawn by hand |
| [drivers_host.c](drivers_host.c), [drivers.js](drivers.js) | The sheet of all drivers |
| [smk.h](smk.h), [dsp1.cpp](dsp1.cpp), [cart1.c](cart1.c) | The DSP-1 in LakeSnes' cartridge, and what the game asks it |
| [smk_play.c](smk_play.c), [play.js](play.js) | The game in a window (SDL2); the page and the strokes on localhost |
| [smkpad.h](smkpad.h), [smkpad.c](smkpad.c) | The gamepad |
| [smk_host.c](smk_host.c), [still_host.c](still_host.c), [still.js](still.js) | Without a window: frames, RAM, the camera's log, stills |
| [smksid.h](smksid.h), [smksid.c](smksid.c) | The sound for a SID: plain C, float |
| [sound1.c](sound1.c) | The tap at LakeSnes' sound chip |
| [sound_host.c](sound_host.c), [sound.js](sound.js) | The sound as WAVs, without a window |
| [../doom/clock.c](../doom/clock.c) | To the clock (GPL-2.0-or-later) |
| [build.js](build.js) | Build |

## How it is drawn

- **The track** is a map of 128 x 128 tiles (RAM `$7F0000`), and the game has a table of what each tile is to the karts (`$7E0B00`: road, slow ground, wall, end of the world, things on the road). So its edges come from the driving physics, not from colours: marching squares between the tiles, the road smoothed so its diagonals are straight, thinned (Ramer-Douglas-Peucker). Once a track, and again when a coin is taken. The first track: 48 lines, 322 points.
- **White lines on the road:** from the pixels of the road's tiles (mode 7 VRAM and colours), not from tile numbers: a small bright shape becomes the bars it is made of, so a grid box is three strokes. What is longer than 48 pixels is left out: the white borders are the road's edges, already there. The chequered start line is drawn as a ladder, and marked on the map. Far away, strokes too short to see are left out.
- **Item panels and coins:** from the same table (`14`: a panel, 2 x 2 tiles; `1A`: a coin, one tile), and gone from the map when taken. A panel is its frame, near by also the question mark, turned as on the panel itself; a coin is a flat ring.
- **The camera** is the game's own. For the perspective it gives the DSP-1 the point looked at, the distances, the azimuth and the tilt ("parameter", command 2), once for each half of the screen; the view uses the last one, player 1's in a one-player race.
- **The karts:** place, height, heading and driver from their 256 bytes each at `$7E1000` (`+18`, `+1C`, `+20`, `+2A`, `+12`). Their fractions (`+17`, `+1B`, `+1F`) count: the camera moves in quarters of a pixel, and without them the player's kart jumped sideways by up to 0.04 units while driving at an angle. The kart is a small solid in the track's perspective, only the sides that face the eye. The driver stands upright on it, drawn from behind, from the side (mirrored for the left) or from the front, whichever is closest. Farther away the details go, then the kart, and at last a small ring is left.
- **Pipes:** the game keeps the four next ones as objects of 128 bytes at `$7E1800`, laid out as the karts, and exchanges them as the player comes round; `+04`, the address of the object's code, is `$E4E7` for a pipe. Other kinds of object aren't drawn yet.
- **Fewer strokes:** the small map leaves out islands and has as few lines as stay within 16 of its 1024 pixels of the edge (0.4 mm on a scope), found once a track (`small_map`), as each takes a whole orbit; Koopa Beach 2, a tangle of shallows, has one drawn by hand (`smk_map_by_hand`: shore, wall, start; 55 lines instead of 311). And far away the road's edge skips points that fall together on the screen: Koopa Beach 2 had filled all 1024 strokes with its shores.
- **Place, lap and item** stand in the sky beside the map. Place: `$7E1040`, doubled; lap: `$7E10C1` (`7F` before the line, `80` the first); item: `$7E0D70` (0 mushroom, feather, star, banana, green shell, red shell, ghost, coin, 8 lightning) and its state `$7E0D71` (`A0` the box rolls, `80` it blinks, `C0` ready). The red shell, the one that finds its aim, has a crosshair instead of the green one's hexagon.
- **Thrown items** are objects of the same kind at `$7E1A00` (code `$F243`; `+12` is 0 once gone). `+7C`, the picture, tells them apart: `8000` a banana, `8280` and `8500` a turning shell (`+14` with `0600`: a red one), `8780` a poison mushroom. Any other is a ring. In the air, a small ring on the road shows where it is.
- **Hiding:** the karts and pipes are drawn from the nearest on, those well behind the player left out (they would cover the player; in the game the picture ends there), and each leaves two boxes (kart, driver) that cut the lines and the eighths of the ellipses of everything behind it.
- **The page:** `pico.html?live` reads the packets the clock sends over USB ([viewer.h](../../../firmware/controller/src/system/viewer.h)) from the server it came from. The strokes are made into orbits by the firmware's own [dlist.c](../../../firmware/common/scope/dlist.c), so what is seen is what the clock would draw.

## The other scenes

[smkmenus.c](smkmenus.c) draws everything that isn't a race anew, with the race's karts and drivers, instead of sending the game's picture: the eight drive past below the title, circle round the cups, turn on a stage when chosen, stand in the results and wait on the podium. Only what is chosen, written and who is where comes from the game. `$7E0036` is the screen: 4 the title and its questions, 6 the drivers, 8 the cups, 2 a race, `0A` results and standings, `16` a time trial's courses, `18` the winners; 0 between two of them, when the player's kart drives by.

- **Letters:** the game's font is learned from the title's sprites (tiles 0 to `2A`: 0-9, A-Z, then ?!.,'"cc) and later found again by its pixels, wherever a screen has put it; nothing of it is in the source. Drawn in the clock's own font.
- **Choices:** the title's question `$80` (0: PUSH B) and its sprites; the drivers `$66`, `$68` (doubled, in the board's order) and `$70`, `$72` (1: OK?, 2: OK); the cup `$150`; the courses from the sprite tables `$200` and `$400` (upper and lower half; there a tile is the letter).
- **Results:** the text layer of background 3. **Winners:** the points in each kart's `+F0`. The cup's text is ours.
- **The course's model** needs what each tile is (`$7E0B00`), which the game has only in a race: taken from the last race on such a track, else guessed from the colours round the start line (95 to 99 % of the tiles of four tracks; Bowser's castle has no line there and is a guess by what is most frequent).
- **Over a race:** the round (`$152`), Lakitu with the lights or the flag, those who are home (`$12E` how many, doubled, `$130` who), lap times, RANKED OUT with the tries left (`$154`), GIVE UP? and a time trial's menu. The race leaves their place free.

`SCENE` runs the keys in [scenes.js](scenes.js) at full speed; laps are given away on the way, so nothing is saved to the cartridge's memory then. The podium takes about 20 s the first time, then its state is kept in `build/snes/state`. A frame has 180 to 590 orbits; over 490 the sender dims it a little. Not seen yet: 150cc, the special cup, the match race's and battle's own screens (a two-player game still shows one view).

## The sound

The SNES plays eight voices of samples, the SID three of its own. The loudest three of the eight carry over 80 % of the energy, and the title, the menus and the first race use one bank of samples, so each has its fixed counterpart: a waveform and a pitch (`bank` in [smksid.c](smksid.c); the pitches measured from the samples' loops). 200 times a second:

- **Voice 1: the bass** (always sample 12), or without one the lowest of the other notes.
- **Voice 2: the melody**, the highest of the loud notes, until another is struck above it.
- **Voice 3: all the rest.** A drum goes first (five of them, each a short table of frequencies), then the tyres (a hop, a drift, off the road: a sawtooth that trembles, as the samples are a band of noise around a tone; the SID's own noise crackles that low), else up to three more notes in turn, 20 ms each, or the engine. While that runs, only effects take its place, the chords are left out. The engine is a square wave two octaves above the original's 50 Hz, where its strongest partials are; its pitch follows the speed.
- **Loudness** follows the samples' envelopes: down by the sustain level, up only by a new attack. Each attack goes to full volume first, a short click, so there is one only for a new note: a note is struck at the level its sample's attack will reach, the notes in turn on voice 3 share one level, a drum ends at the level of what follows it, and a melody that goes back to a note still sounding doesn't strike it again. (Until 2026-12-24 voice 3 was struck 18 times a second in a race, now 7, voice 2 in the title 13 times, now 5.5: it crackled.) The release is 0, too: with 2, the SID's ADSR bug held up two thirds of the notes for up to 33 ms, garbled on the clock (the SIDKick's reSID has the bug, the simulator, and so `make sound`, doesn't). With 0, reSID starts all 1185 notes of the test race in time.

About 300 to 520 writes a second, two thirds of them pitch and level. Samples the bank doesn't know are silent. The first race against the original (`make sound`; the simulator's 8580): the same balance within 4 dB from 125 Hz to 4 kHz, brighter above. Written for the 8580; the clock's SID setting AUTO takes it.

## On the clock

The sender is Doom's ([clock.c](../doom/clock.c)), with a frame's orbits limited to 490 for 60 frames a second. The race goes as shapes: wide, filling the scope's 10 x 8 cm, or round if the clock is set to the tube (its answer to the search says so; an older firmware gets the round ones). The menus go as shapes, too (below). The sound goes as writes to the SID, a packet a frame with those of the last three again, and plays in step with the picture; the Mac is silent then. With an older firmware the sound stays on the Mac.

**The SNES' own sound** (`make play CLOCK=1 SOUND=pcm`): the sound chip's output, mono, 8 bits, 32 kHz, twice as loud, through the SIDKick's DAC mode, in which its SID is off: so one or the other. A packet a frame with the frame's before again, 64 KB/s, 20 ms after the picture: unheard, and Wi-Fi's late packets are mostly still in time (a late sample is silence).

**In step:** the game makes 60.1 frames a second, the Mac's window waits for its display's 60.0. Until 2026-12-24 everything reached the clock 1.3 ms later each second, up to 170 ms, then it jumped. Now the window leaves out a frame when it falls behind.

The clock's gamepad is off during VIDEO; it can be connected to the Mac instead (above).

**Measured** on the clock (2026-12-23, about 11 s each, standing at the start): all 60 frames a second arrive and are shown. `SMK_DELAY` is how long after the fastest packet a frame is shown: with 40 ms (the default) 3 of 660 frames were skipped, all in one second, with 25 ms 14, with 15 ms 28. The game itself takes a frame or two from a key to the kart's heading, and six to its own picture turning. With the sound (a 15 s race): 903 frames shown, one skipped, no write lost, 17 of 5900 late, together with that frame. The title (10 s, 2026-12-24): 60 frames a second, none lost or skipped. `SMK_STATS=1` prints the clock's statistics, `SMK_SECONDS=12` ends after so long.

## State (2026-12-23)

The first track, one player: 150 to 470 orbits a frame (the most on the item panels) of the 520 there are at 60 Hz. Of the sound, effects not heard yet in the first track may be missing or odd. Missing: coins flying off after a bump, hills, the time and the number of coins. Other tracks and two players are not looked at.
