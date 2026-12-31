# Picture code (shared)

What the clock draws, in plain C: the display list that turns lines, ellipses and text into orbits with their DAC codes, the vector font, and the scenes. One copy for:

- the [controller](../../controller/) (Pico 2 W): core 0 draws the clock faces and the games, core 1 sends the orbits to the circle generator;
- the [simulator](../../../simulator/wasm/README.md), compiled to WebAssembly: what it shows is what this code produces.

Each game also plays itself (attract mode) until fire is pressed.

Single-precision float, because the RP2350 has an FPU for float only (double is software). The one exception is RING DIVER's flight distance and the depths of its gates: in float, after a few minutes of flight the near rings would jitter, so those are double (a few additions per frame). No platform code: the time, the input and the sound state come in as arguments.

| File | What |
| --- | --- |
| [scope.h](scope.h) | The interface: the orbit and display list, drawing calls, font, scenes |
| [dlist.c](dlist.c) | Display list: shapes to DAC codes (DAC8812 sizes, MCP4922 centre, mux, octant mask, repeats); the font (with the German and French accented letters built from a base letter and an accent); UTF-8; a small PRNG; `scope_orbit_shape`, an orbit back in picture units (for the gamepad's screen); `scope_radio_mark`, the Bluetooth rune with the Wi-Fi's waves (its short strokes thinned like text) |
| [clock.c](clock.c) | The digital and the analog face, the test pattern |
| [spiral.c](spiral.c) | A spiral of quarter ellipses, turning (the controller's `@spiral`). See below |
| [tilt.c](tilt.c) | Tilted ellipses, a first try: an atom whose three orbits turn slowly (the controller's `@tilt`). See below |
| [sound.c](sound.c) | The Sound scene: the SID's voices, waveform and spectrum, drawn from the registers the firmware wrote and an envelope model |
| [radio.c](radio.c) | The web radio's scene: station, song (artist and title in two lines), waveform and spectrum of the samples just played, the station's number or what the radio does (a bar while it buffers) |
| [snes.c](snes.c) | SNES TUNES' scene: the song as a score that runs to the left, its eight voices as rings, drums as strokes below; its name, game, time and number |
| [tracker.c](tracker.c) | MOD TUNES' scene, after the Amiga's trackers: an oscilloscope for each channel, the pattern moving up through the row that plays |
| [sprite.c](sprite.c) | A C64 sprite (hires or multicolour) as strokes: the borders between its colours over the middles of the pixels' edges, thinned (Ramer-Douglas-Peucker, coarser until 56 shapes fit), small enclosed spots (eyes, holes) as ellipses; the outline told from the borders inside. Kept for the last 16 sprites by their pixels, not their colours. BUBBLE BOBBLE's figures; `scope_sprite_trace_pixels()` does the same for any 24 × 21 pixels (Super Mario Land's sprites) |
| [menu.c](menu.c) | A menu page: title, a scrolling list of lines with values, the cursor; the lines and what they do are the firmware's |
| [game.h](game.h), [sfx.c](sfx.c) | What the games share: the input (left, right, fire) and the queue of sound effects for the SID driver |
| [core_guard.c](core_guard.c) | CORE GUARD: a turret circles the core and shoots the rocks that fall in; eight shield segments |
| [runner.c](runner.c), [runner_levels.c](runner_levels.c) | BEAM RUNNER, a jump and run; its levels are ASCII maps, easy to edit ([below](#beam-runners-levels)) |
| [ring_diver.c](ring_diver.c) | RING DIVER, a 3D tunnel flight: every ring one orbit, the gates rings with octant blanking, the 8 lanes the 8 octants |
| [kiwi.c](kiwi.c), [kiwi_answers.c](kiwi_answers.c) | KIWI DES SCHICKSALS, an oracle: a kiwi traced from an icon (the skin and the core filled with circles 0.012 apart, about the spot; each of the 24 seeds a small filled oval of 5 short lines, where the drawing has it plus a little fixed unevenness). Fire spins the seeds for 1.5 s (silently), then, with a squish (someone stepped on the kiwi), one of [kiwidesschicksals.de](https://kiwidesschicksals.de/kiwi2.php)'s answers stands in the kiwi's place, at random and never the same twice in a row, word-wrapped, as large as fits between the title and -1 (no centre may lie beyond ±1) inside the round edge, the lines evened out; after 30 s the kiwi comes back. The answers are compiled in (997, 51 KB of flash): `make kiwi-answers` fetches them again ([tools/kiwi-answers.js](tools/kiwi-answers.js): base64, the answers between §, characters the font lacks to ASCII). The kiwi takes 263 orbits with the title, the answers 48 to 444 (median 133) |
| [trailer.c](trailer.c) | TRAILER, ORBY SURROUND 1.0: a cinema's sound trailer, 44 s. It opens with a splash of 5 s, ORBY ATMOS 2Z (two dimensions plus Z, the blanking): in the dark a point of light falls, ripples spread (flat ellipses, one orbit each) and it circles around us; the title unfolds from it, its strokes are turned in space and projected (`scope_glyph_map`), then it swells in brightness alone. The output repeats a short list at once, so drawing all strokes more often would change nothing; the splash's list is therefore always 560 orbits long, the rest dark (`scope_dl_fill`), and the swell turns dark orbits into strokes. Every frame is a function of the time alone; its cues are the sound's too ([../sound/trailer_cues.h](../sound/trailer_cues.h)). After the splash at most 217 orbits a frame. Laid out for a scope's ±1, on the round tube 1.2 times larger. Giana is our cartoon of her (VICE's `scopegame.c`) with legs of her own: no data of the game; `scope_giana` draws her for others, too ([../crazy](../crazy/README.md)) |
| [weather.c](weather.c) | WEATHER: now and the next three days as pictograms, of whole orbits where it can be (the cloud: three arcs on a line; what it hides of the sun: octants blanked); at most about 110 orbits. The controller's; not in the simulator |
| [comic.c](comic.c) | COMICS: xkcd comics from a pack (the format at its top; the controller's `make comics` makes it from the converter below): a title page with the credit, then the pages, the text in the clock's font |

## Using it

```c
static struct scope_dl dl;                 // 2048 orbits, 32 KB (-DSCOPE_DL_MAX=… for fewer, the same in every file)
scope_dl_begin(&dl, drift_x, drift_y);     // every frame
scope_scene_digital(&dl, &now, false);
// dl.items[0 .. dl.n): send to the DACs; scope_dl_orbits(&dl) > SCOPE_ORBITS_PER_FRAME stretches the frame
```

**The round screen:** `scope_dl_round(&dl, SCOPE_TUBE_R)` (kept by `scope_dl_begin`) cuts the picture at the DG7-32's round edge, 1.3 in picture units (the 50 mm picture is ±1 on a 70 mm screen; the phosphor doesn't quite reach the glass, to calibrate on the tube). Lines are cut exactly where they cross it; an ellipse loses the octants whose middle lies beyond it (the hardware blanks whole octants); what is wholly outside costs no beam time. BEAM RUNNER then draws as far as the circle reaches (±1.3) instead of a strip ±1.15 wide, so its level ends round, not square. The other scenes stay within 1.27 and don't change. Without it (0, the default) nothing changes: the scope has no edge. The controller sets it from its SCREEN setting, the simulator in its tube views.

**The tube's size:** `scope_dl_gain(&dl, gx, gy)` (kept by `scope_dl_begin`; 0, never set, counts as 1) scales centres, the drift and sizes from picture units to the outputs, per axis. The scenes are laid out for a screen whose edge is at 1.3 on both tubes; the gain fits that to the tube. The DG7-32: 1 (±1 = 50 mm, the edge at 1.3 of its 70 mm screen). The DG7-74A with full-screen deflection (option C, [tube-board-74a](../../../hardware/tube-board-74a/README.md): ±2.5 V = about 77 × 75 mm on a 68 mm screen): X 0.679, Y 0.697, so the edge, 34 mm, lands at 0.88 of the outputs and circles stay round (the Y gain also takes up the 77 vs 75 mm). `SCOPE_TUBE_GAIN_X/Y` picks by build (`SCOPE_TUBE_DG7_74A`), `SCOPE_DG7_32_GAIN_*` and `SCOPE_DG7_74A_GAIN_*` are both there for the simulator. The cut and the brightness (path_len, the repeats) stay in picture units, so on the DG7-74A the same beam time goes into 32 % shorter lines: brighter per millimetre, which the board's brightness trimmer takes up. Both gains to calibrate on the tube (its sensitivity is ±8 %). With the gain at 1 the orbits are what they were (`make check`: the same counts as before).

**A scope's screen:** `scope_dl_box(&dl, x, y)` (kept by `scope_dl_begin`; 0: none) cuts the picture at a rectangle, given at the outputs, whatever the gain: lines exactly, ellipses by whole octants, as the round screen. The controller sets it to 10 × 8 cm at 0.5 V/cm (±1, ±0.8) with SCREEN SCOPE, and `SCOPE_FIT_GAIN` (0.77) so that a scene laid out for ±1 fits its height with the drift; what is made for the round tube gets `SCOPE_FIT_ROUND`. Of the scenes only effects that fly past are cut (rocks in CORE GUARD, TRAILER). The simulator's scope still shows ±1 uncut.

**Its width:** the gain fits the height, so a scene laid out for the round tube leaves some 3 of the 10 cm empty. `scope_dl_reach(&dl, tube)` says how far to each side a scene may go: with a box to the scope's edges less the drift (1.25 picture units, 9.6 cm in all), else the `tube` it is given. The four music scenes (Sound, web radio, SNES TUNES, MOD TUNES) use it for their waveforms, spectrum, score and pattern, with longer and somewhat larger texts there; on the tube they are as before. Measured with SCREEN SCOPE, 2026-12-29: 9.4 to 9.6 cm (before 6.3 to 7.3).

**The screen's edge:** `scope_edge_mark(&dl, round)` draws it faintly, for testing: the tube's as a circle just inside `SCOPE_TUBE_R` (3 orbits, a long shape has 16), or a scope's 10 × 8 cm as a rectangle at ±1 and ±0.8 of the outputs (8 orbits). It doesn't move with the drift. The controller, Kart and Doom draw it when SCREEN EDGE is on; the simulator doesn't use it.

**The test pattern on a tube:** laid out for the scope's ±1 (outer circle 0.95). With a round edge it is scaled to the edge (×1.3) and gets one more circle at 0.98 of it: set the tube's gain until that circle runs round along the phosphor's edge. A deliberate change on the tubes only; `make check` compares without an edge, so it doesn't show there.

**The test pattern on a scope** (no edge) ends with the corners of the HM 412's 10 × 8 cm screen as the outputs give it at 0.5 V/cm: eight short strokes at X ±1 (the whole ±2.5 V), Y ±0.8 (±2 V). Set the scope so they sit on the graticule's corners, then size the picture with its AMPL. centre knobs ([12-scope-screen-corners.svg](../../../docs/hm412/12-scope-screen-corners.svg)). A deliberate change since 2026-12-20: `port-check.js` compares the test pattern without those last eight strokes.

Build all `.c` files with this folder on the include path. For the Pico SDK:

```cmake
set(SCOPE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../common/scope)
file(GLOB SCOPE_SRC ${SCOPE_DIR}/*.c)
target_sources(app PRIVATE ${SCOPE_SRC})
target_include_directories(app PRIVATE ${SCOPE_DIR})
```

A game, every frame (#include "game.h"):

```c
core_guard_update(dt, (struct scope_input){ left, right, fire });   // dt at most 0.05 s
core_guard_draw(&dl);
for (int e; (e = scope_sfx_take()) >= 0;) sound_effect(e);         // enum scope_sfx
```

The same for `runner_*`, `ring_diver_*` and `kiwi_*`. `*_reset(true)` starts the attract mode, which plays itself until fire. Seed the random numbers once at start (`scope_srand`). `runner_state()` tells when a game is on (the music plays then), `runner_tune()` which music the level has.

`dl.bright` scales the repeats of the shapes that follow (the Sound scene draws a digi's trace at 0.35 under the waveform). An orbit's `path_len` is for the simulator's renderer; the firmware doesn't need it. `dl.thin` and `dl.text_thin` (text, `SCOPE_TEXT_THIN` 4 by default) give a shape that wants less than one orbit `every`: the controller lights it on one pass of the list in that many, so short strokes aren't brighter than long ones; `scope_dl_thin_limit` turns it off in lists over 312 orbits, where it would flicker ([controller README](../../controller/README.md#the-letters-brightness)). The simulator ignores `every`, and `port-check.js` doesn't compare it. `scope_dl_window` (an experiment, the controller's `@strokes`) lights a line only near its middle instead (for text: `dl.text_window`, used by `scope_text`, the glyph functions and the Bluetooth rune): a line's mask of 1 to `SCOPE_WIN_MAX` (16) is a window of that many steps each side of the middle on the way back, the swing made longer to match; 0xFF is the whole line, and the ellipses' masks stay octants. `scope_dl_window_short` does it only to lines that want less than one orbit, for a dim background (the controller's VIDEO). The simulator draws windows ([beam.js](../../../simulator/js/beam.js)); the controller's `make build WINDOW=5` sets `text_window`, and `WINDOW_BRIGHT` `dl.text_bright`, a factor on windowed text's beam time per length (1 by default) ([controller README](../../controller/README.md#strokes-lit-only-where-the-beam-is-fastest)).

**Tilted ellipses** (`scope_ellipse_tilted`): the controller makes the cosine square wave itself, so shifting it by d of the orbit's 64 steps gives Y sin(t + 90° + d · 5.625°) in place of cos t: with the two sizes, an ellipse at any angle. The phase rides in bits 2-7 of an orbit's `mux` (`SCOPE_MUX_SEL`, `SCOPE_MUX_PHASE`) and, finer, in the 4 bits above `py`'s 12-bit code: sixteenths of a step, 1/1024 orbit in all (`scope_orbit_phase`; read `py` through `SCOPE_POS`). So an orbit stays 16 bytes. The controller dithers the square wave between the two steps around it, orbit by orbit, carrying the remainder on; the filter averages over about six orbits and lands in between. The catch is the filter (Q 20): it follows a new phase with a time constant of Q / π orbits (200 µs), so before a shape on the cosine with another phase the list gives it time: the lines since the last ellipse switch early (they use only the sine), dark orbits make up the rest, until less than `SCOPE_PHASE_TOL` (0.003, 7.5 mV) of the step is left. That costs 20 to 40 orbits a change: the atom spends 111 of its 151 orbits waiting. `scope_dl_settle` ends such a list, for the wrap from its last phase back to its first. Whole 5.6° steps left a flat ellipse up to 5 % off and made the turning atom's orbits jump, about 4 times a second (seen on the HM 412, 2026-12-20); with sixteenths it is 0.3 %, and the bounding box stays exact. The simulator models the filter and the dither ([beam.js](../../../simulator/js/beam.js), `cosFilter`), so a list that doesn't wait shows its ellipses skewed. The controller shifts the square wave orbit by orbit ([controller README](../../controller/README.md#tilted-ellipses), `@tilt`). `dl.phase_nowait` (a test, reset by `scope_dl_begin`) leaves out the waiting: the phase changes with the shape itself.

**Spirals** (`scope_spiral`): within an orbit an axis can change its size without a jump while it crosses zero, X at the top and bottom, Y at the right and left. So the controller loads the DACs four times in a spiral's orbit, each time the axis crossing zero, and each quarter is a quarter ellipse running on from the last. An orbit of the spiral is flagged in px's bit 12 (`SCOPE_POS_SPIRAL`; read px through `SCOPE_POS`); its sizes are the radius at its top, and the controller takes each load a quarter of the way on to the next orbit's (stream.c `spiral_spi`), so a list holds one orbit per turn plus a dark one at the end, the size it runs to. Turns from r0 to r1 evenly (Archimedes), upright only, not cut at a round screen. The simulator models the four loads at the zero crossings exactly; on the clock their timing is found with `@spiral`.

## Checks

`make kiwi-answers` fetches KIWI DES SCHICKSALS' answers again into kiwi_answers.c (checked in; then rebuild the WebAssembly and the firmware).

`make check` compiles everything with `-Wdouble-promotion -Werror` (a stray double constant would make the Pico compute in software), then runs [simulator/tools/port-check.js](../../../simulator/tools/port-check.js). That compares this code, as the simulator's WebAssembly, with the scenes as they were in JavaScript (taken from git), orbit by orbit, for every glyph, random lines and ellipses, 600 times of day on both faces, the test pattern and 300 SID states. Each game runs 60 times for 40 s, in play and in attract mode, with a scripted player and with fixed and varying frame times, and is compared frame by frame, sound effects included. The JavaScript version gets its random numbers from a second copy of the C generator, so both sides see the same rocks and gates. BEAM RUNNER is compared without its scenery and up to the end of level 2: the rest came after the port (2026-12-25). Rebuild the WebAssembly first (`make` in [simulator/wasm](../../../simulator/wasm/)).

**Line drawings to orbits:** `node simulator/tools/comic.js <xkcd number | file.png>` ([comic.js](../../../simulator/tools/comic.js)) shows how a drawing would look on the clock. It fetches the comic (xkcd's JSON, cached in `build/comics/`), thins the strokes to one pixel (Zhang-Suen), traces them into polylines, simplifies them (Douglas-Peucker; round closed loops become one ellipse) and draws them with this code (the WebAssembly), so the counts are the firmware's. `preview.png` shows the original next to the orbits on the DG7-32 (`--screen scope` for the scope's ±1), and `lines.json` holds the shapes in picture units. On the tube the drawing is centred as large as fits: every point inside the round edge and every shape's centre within ±1. `--panel N` takes one panel of a strip (split at the white gutters), and the panel's border is dropped (`--frame keep`). If a drawing needs more than 625 orbits (`--budget`), the tolerance goes up until it fits, to at most 8 px. It also takes a traced SVG (autotrace's centre lines, as [xkcd-trace.sh](../../../simulator/tools/xkcd-trace.sh) makes them): the curves are flattened and go the same way. `--pages` puts the text apart from the picture: macOS's text recognition ([ocr.swift](../../../simulator/tools/ocr.swift), Vision, compiled into `build/comics` on the first run) finds the text lines, pieces of one row are joined, lines stacked closely make a speech if they line up (left edge, centre or right edge, or mostly one over the other: two speakers stay apart), and only the strokes inside its lines are its text. Everything else stays in the picture, the speech tails too (a stroke that merely starts at a speech may be part of the drawing): so every page has the whole drawing. In the font a speech is left-aligned or centred as it was drawn; Cyrillic look-alikes the recognition reads for small raised letters (тн for TH) become Latin capitals. Every page has the whole picture and the next speeches in reading order, as many as fit the budget (a speech too big is split between lines), all at one scale so that only the text changes. `classes.png` shows what was taken for text, `page-N.png` and `pages.png` the pages. A strip whose panels each have a border (xkcd 2219) goes panel by panel with `--pages`: the panels are found at the white gutters of the PNG (for a trace its `comic.png`, scaled), each stroke and text line goes to the panel it lies in, the borders are dropped, and each panel is fitted to the screen on its own, with its own speeches on its own pages, in reading order across the strip; `lines.json` then holds `panels`, each with its `picture` and `pages`. Without a border on every panel (a single drawing with white gaps) the comic stays whole; `--panels whole` keeps a strip whole too. A speech too big for a page is split after a sentence where it can. `--font` puts the clock's own font in place of the handwriting: the lines as recognised (read from the comic enlarged to 1600 px, which gets apostrophes and colons right; for an SVG from xkcd-trace.sh its `dl/comic.png`, `--ocr` for another), one letter size, one left edge and even line spacing per speech, the tails still drawn. That is about 2 to 3 orbits a letter: xkcd 386 with its text fits one page (331 orbits), 3325 two (610 and 485). Underlines inside a speech go with the handwriting. One xkcd panel is about 300 orbits; whole strips and hatched or filled pictures get too coarse. xkcd is CC BY-NC 2.5: name Randall Munroe and the comic (the preview does), and nothing commercial.

Last run (14.7 million orbits, the game frames included): the scenes alike apart from one-DAC-step rounding (float here, double in JavaScript) and 24 samples of the Sound scene's waveform that fall exactly on a saw or pulse edge (it covers two periods of the lowest voice, so samples 32 and 64 sit on the edge). All 180 game runs stay alike for the whole 40 s, with 3 single-frame differences where something crosses an edge a frame apart. Animations that follow the game time (CORE GUARD's pulsing core, BEAM RUNNER's spinning rings) drift a few DAC steps over half a minute, as float and double add up the time differently; the check allows that.

Where float and double fall on different sides of an exact value, the port keeps the JavaScript's behaviour:

- BEAM RUNNER's attract mode counts its jumps in frames (held 21 frames, the next after 25), not in 1/60 s steps that land exactly on 0.05 and 0.
- The check steps 0.0201 s per frame, not 0.02: CORE GUARD's first rock comes after exactly 0.8 s, which 0.02 steps reach on the dot.

In attract mode the games are silent, except for BEAM RUNNER's die and level-clear sounds and RING DIVER's crash (the state has already changed when the sound is queued). That came from the JavaScript and is wanted: keep it.

## BEAM RUNNER's levels

Eight, as ASCII maps in [runner_levels.c](runner_levels.c) (the signs are listed at its top), each with its music (`SD_TUNE_*`, [../sound](../sound/README.md)) and its scenery:

| Level | New in it | Music | Scenery |
| --- | --- | --- | --- |
| 1 FIRST LIGHT, 2 PHOSPHOR PEAKS | sparks, spikes, springs | the theme | a sun that rises with the way made; two mountain ridges |
| 3 GROUND LOOP | hoppers that leap after the runner, crumbling bridges, a life to find | cave | stalactites |
| 4 SINE SEA | lifts, moths on a sine | sea | the moon, a boat, the horizon; water in the pits |
| 5 SPIKE TRAIN | urchins: they can't be stomped | the theme | a city |
| 6 RASTER RUINS | gates: an arc, on 1.1 s of 2.6, sparks announce it | cave | columns and arches |
| 7 HIGH VOLTAGE | all of it | sea | a power line |
| 8 THE BIG NOISE | the boss: three stomps; each landing sends a shock along the ground both ways; the exit opens when it is beaten | boss | ripples from where it sits |

After the last level it starts over, the enemies 25 % faster, then 50 %. A hundred rings are a life. After GAME OVER, jump goes on from the level reached, with a score of 0. The attract mode shows every level; where it dies three times or takes over 50 s it goes on to the next (in the new ones it doesn't get to the exit).

**The scenery** (`draw_scenery` in [runner.c](runner.c)) is a faint layer that passes more slowly than the level, at a quarter of its brightness (`SCENERY_BRIGHT`). A shape gets at least one orbit, so only long ones can be that faint: draw it with strokes from about 0.4 picture units on and big circles, one orbit each. `runner_scenery(false)` turns it off.

[tools/runner_test.c](tools/runner_test.c) (in `make check`) plays each level: a search over the keys has to find a way to the exit and to every ring and life; it also fails if something doesn't fit into the fixed arrays at the top of runner.c or a picture takes over 625 orbits (at most 126 so far). `build-host/runner_test still 4 116 file.svg` draws level 4 with the runner 116 tiles in.

## The port from the simulator

The simulator's scenes started out in JavaScript. They move here one by one; the simulator then runs them as WebAssembly, and the JavaScript copy is deleted.

| Part | Status |
| --- | --- |
| Display list, font | done |
| Digital and analog clock faces, test pattern | done (the "time not set" texts from the ESP32 port came along) |
| Sound scene (SID visualisation) | done |
| CORE GUARD | done |
| BEAM RUNNER | done |
| RING DIVER (3D tunnel) | done |

The simulator's font and sculpture scenes stay in JavaScript (they are tools for the simulator, not clock features) but draw through this display list and font.
