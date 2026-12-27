# CRAZY CLOCK

The third clock face: an analog clock that is never left alone. Small orbs roll down its hands, drop onto the dial's rim and out of the picture, and every few seconds somebody from the games comes by and messes with the time. The clock takes it back each time.

The time itself is never changed. Each hand has an offset to it, which a visitor pulls at and a spring takes back; a numeral that was knocked off bounces around in the dial and flies home. Over an hour of visits the hands show the right time for more than 90 % of it (`make check` measures it), and the picture needs at most 199 orbits.

## The visitors

| Act | What happens |
| --- | --- |
| `KART` | One of Mario Kart's eight drivers races in from the left or the right and crashes into the dial; numerals fall, the hands spin |
| `GIANA` | Hops over the dial, jumps on the 12 and stomps; 11, 12 and 1 drop out |
| `HERO` | Mario leaps to the minute hand and pushes it back, slower and slower, until the clock has had enough, and he flies |
| `EMBER` | BUBBLE BOBBLE's dragon blows three bubbles; each floats off with a numeral and bursts |
| `GHOST` | Sneaks up behind the second hand, which runs twice round, turns and scares back |
| `GUARD` | CORE GUARD: the second hand is the turret and shoots the rocks that come in. For the last one it is empty |
| `SHELL` | A shell bounces around inside the dial and knocks down numerals; from six on it is a strike, with a fanfare |
| `BANANA` | A kart drops a banana ahead of the second hand, which slips on it, three times round |
| `KIWI` | The Kiwi des Schicksals rolls over the top. It is heavy |
| `PARADE` | Each full hour: Giana, Mario, Ember and a kart over the dial, with fireworks |

Fire calls the next one at once, left and right the one before or after in this list. The sounds are the games' effects ([../scope/sfx.c](../scope/sfx.c)), off at the start: a clock on a shelf shouldn't bang all day.

## Files

| File | What |
| --- | --- |
| [crazy.c](crazy.c), [crazy.h](crazy.h) | The clock, its orbs, the acts |
| [figures.c](figures.c), [figures.h](figures.h) | The visitors at a place on the picture. All of them are the games' own drawings: Giana from [../scope/trailer.c](../scope/trailer.c) (`scope_giana`), Ember from [../bubble/ember.c](../bubble/ember.c), the drivers, the shell and the banana from [smkdrivers.c](../../../simulator/tools/mario-kart/smkdrivers.c), Mario from [smwhero.c](../../../simulator/tools/mario-world/smwhero.c). They are drawn in C, there is no data of the games in them |
| [test/](test/) | `make check`: acts for an hour at many times of the day: everything comes back to its place, nothing leaves the tube's screen, the orbits. `make stills` (`SEED=3` for others): eight pictures of each act on one sheet, `build-host/stills.png` |

The controller shows it as a scene ([main.c](../../controller/src/system/main.c); not a mode, so the web radio may play behind it), the simulator from [scope-glue.c](../../../simulator/wasm/scope-glue.c).

## Another act

A name in `crazy.h` before `CRAZY_PARADE`, an `…_update(dt)` that returns false when it is over, an `…_draw(dl)`, and a line for each in the two `switch`es. `g.at` is the act's time, `g.v` its own variables (zero at the start), `moment(n, when)` is true once. To disturb the clock: `pull` and `let_go` for the hands, `loosen` and `knock` for the numerals, `shake` for the dial, `effect` for bursts and rings. No words: movement and sound tell it.
