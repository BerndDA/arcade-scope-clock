# CRAZY CLOCK

The third clock face: an analog clock that is never left alone. Small orbs roll down its hands, drop onto the dial's rim and out of the picture, and every few seconds somebody from the games comes by and messes with the time. The clock takes it back each time.

The time itself is never changed. Each hand has an offset to it, which a visitor pulls at and a spring takes back; a numeral that was knocked off bounces around in the dial and flies home. Over an hour of visits the hands show the right time for more than 90 % of it (`make check` measures it), and the picture needs about 200 orbits at most.

Each visit is an **act**: a small Lua script. Ten are built in, others come from the server as files, so a new one needs no new firmware.

## The acts

| Act | What happens |
| --- | --- |
| [kart](acts/kart.lua) | One of Mario Kart's eight drivers races in from the left or the right and crashes into the dial; numerals fall, the hands spin |
| [giana](acts/giana.lua) | Hops over the dial, jumps on the 12 and stomps; 11, 12 and 1 drop out |
| [mario](acts/mario.lua) | Leaps to the minute hand and pushes it back, slower and slower, until the clock has had enough, and he flies |
| [dragon](acts/dragon.lua) | BUBBLE BOBBLE's dragon, Ember, blows three bubbles; each floats off with a numeral and bursts |
| [ghost](acts/ghost.lua) | Sneaks up behind the second hand, which runs twice round, turns and scares back |
| [guard](acts/guard.lua) | CORE GUARD: the second hand is the turret and shoots the rocks that come in. For the last one it is empty |
| [shell](acts/shell.lua) | A shell bounces around inside the dial and knocks down numerals; from six on it is a strike, with a fanfare |
| [banana](acts/banana.lua) | A kart drops a banana ahead of the second hand, which slips on it, three times round |
| [kiwi](acts/kiwi.lua) | The Kiwi des Schicksals rolls over the top. It is heavy |
| [parade](acts/parade.lua) | Each full hour: Giana, Mario, Ember and a kart over the dial, with fireworks |
| **From the server** | |
| [cat](more/cat.lua) | Sits on the clock, looks at you and pushes a numeral off the edge, very slowly. Then another one |
| [ufo](more/ufo.lua) | Beams up the 10 and then the minute hand, which is longer than it thought |
| [cuckoo](more/cuckoo.lua) | Lives behind the 12, eats an orb if one passes, swallows the 1 and doesn't feel well |
| [fishing](more/fishing.lua) | Giana fishes from the top: an old boot, the 6, and then something very big |
| [countdown](more/countdown.lua) | The numerals jump one by one, and the 12 takes off as a rocket |

Every second visitor is one from [the USB stick or the server](../../controller/README.md#from-a-usb-stick), if it has any. Fire calls the next one at once, left and right the one before or after in this list. The sounds are the games' effects ([../scope/sfx.c](../scope/sfx.c)), off at the start: a clock on a shelf shouldn't bang all day.

## A new act

A text file, up to 24 KB: `more/name.lua`, or `server/acts/name.lua` for one that shouldn't be in the repo.

```lua
-- wind: A gust from the left bends the minute hand
local done

function update(dt)                 -- 50 times a second: what happens
  if t < 2 then push(MINUTE, 0.4 * smooth(t / 2))
  elseif not done then done = true; release(MINUTE, -6); sound("spring") end
  if t > 4 then finish() end
end

function draw()                     -- then the picture; it can't change the clock
  for i = 0, 2 do line(-1.2 + t % 1, 0.2 * i, -1 + t % 1, 0.2 * i) end
end
```

```sh
make act ACT=more/wind.lua          # what it has to pass
make stills ACT=more/wind.lua       # eight pictures of it: build-host/stills.png; SEED=3 for others
```

Or drop the file on the simulator's page (`simulator/index.html`): it plays at once, with a mistake's line above the clock. `make serve` in the controller hands it to the clock, which looks at the list when the face is chosen and every 10 minutes; the console prints each act's name (the first line's, up to the colon) and what went wrong with it.

- **No words:** movement and sound tell it. There is no function for text.
- **Everything goes back by itself** when the act ends: held hands, numerals, orbs. Nothing has to be tidied up.
- **To build one in:** into `acts/`, its name into `crazy.h` before `CRAZY_PARADE`, `make acts.c`.

### What it can call

Places are around the dial's middle, y up; the dial's radius is `R` (0.8), the tube's edge 1.3 from the picture's middle, which is 0.1 above the dial's. Angles are radians, clockwise from 12 o'clock. Arguments in brackets may be left out.

| | |
| --- | --- |
| Values | `t` seconds since its start; `year month day weekday hour minute second` at the start (Sunday is 0); `R PI TAU`, `GRAVITY`, `FLOOR` (y, below the picture) |
| `finish()` | the end |
| Math | `sin cos atan(y [, x]) sqrt abs exp floor ceil min max`, `clamp(x, a, b)`, `mix(a, b, k)`, `smooth(x)` 0 to 1 softly, `wrap(angle)` to ±PI, `random`, `pick(n)` 1 to n |
| Moving | `ground(x)` the dial's upper edge there; `hop(time, period, height)`; `bounce(x, y, vx, vy, r [, k])` inside a circle: returns the new x, y, vx, vy and whether it touched |
| Tables | `pairs ipairs next`, `insert(list, [place,] x)`, `remove(list [, place])` |
| Hands: `HOUR MINUTE SECOND` | `angle(h)` as seen, `true_angle(h)`, `length(h)`, `tip(h [, part])` x, y; `push(h, off)` softly, `set(h, off)` at once: held off its time until `release(h [, speed])`; `stretch(h, k)` |
| Numerals 1 to 12 | `home(n)` x, y; `numeral(n)` x, y and "home", "loose" or "held"; `loosen(n [, vx, vy])` it falls and comes back; `carry(n, x, y)` held there until loosened; `knock(x, y, reach [, vx, vy])` loosens all that are near, returns how many |
| The dial | `shake(vx, vy)` a blow, `lean(ax, ay)` a push, `shaken()` x, y |
| Orbs 1 to 6 | `orb(i)` x, y or nil; `new_orb(x, y [, vx, vy])`; `take_orb(i)` |
| Effects | `burst(x, y [, r, seconds])`, `ring(x, y [, r, seconds])`; `sound(name)`: `start shot explode bigboom shield wave jump ring stomp spring die check clear squish life crumble boss` |
| Drawing | `line(x1, y1, x2, y2)`, `circle(x, y, r)`, `ellipse(x, y, rx, ry [, octants])` (a bit for each lit eighth), `lines({x1,y1, x2,y2, ...}, x, y [, size, turn, flip])` a drawing of one's own |
| The figures | `giana(x, y [, size, right, ...])`, `mario(x, y [, size, right, pose])` (`stand walk1 walk2 walk3 run1 run2 run3 jump leap fall brake kick duck front back dead`), `dragon(x, y [, size, right, walk, mouth])`, `kart(x, y [, size, right, driver 1 to 8, wheels])`, `item(x, y, size, right, name)` (`mushroom feather star banana "green shell" "red shell" ghost coin lightning`), `kiwi(x, y [, r, turn])`, `rock(x, y [, r, turn, shape])` |

There is nothing else: no files, no network, no settings, no loading of further code.

### Its limits

An act that breaks one ends there, and the clock goes on.

| | |
| --- | --- |
| Steps of Lua's virtual machine | 20,000 for an `update` or a `draw`, 60,000 at the start |
| Memory | 48 KB with the compiled script; those here need 17 to 28 on the Mac, less on the Pico |
| Picture | 400 shapes, 500 orbits with the clock |
| Length | 45 s |

**Measured on the clock** (2026-12-28): 3 to 4 ms of a frame's 20 for script and drawing, 7 to 17 ms once at an act's start, none late. An endless loop costs 14 ms and is gone. 3 KB of Lua's own stack of 12 are used.

The ten built-in acts were C before; compared with it over 12 runs each, eight are the same in every orbit (within a step of the DAC), `shell` and `banana` are a frame off, and `dragon` chose another numeral once.

## Files

| File | What |
| --- | --- |
| [crazy.c](crazy.c), [crazy.h](crazy.h) | The clock, its orbs, and whose turn it is |
| [script.c](script.c), [script.h](script.h) | The acts' Lua ([../lua](../lua/README.md)): its functions, memory, limits, on the Pico its stack |
| [parts.h](parts.h) | The clock's parts, as `script.c` gets at them |
| [acts/](acts/), [acts.c](acts.c) | The built-in acts; `acts.c` is made of them by [tools/acts.py](tools/acts.py) (`make acts.c`) |
| [more/](more/) | The acts for the server |
| [sounds.c](sounds.c) | Effects on or off; outside the modes' shared RAM, so the setting stays |
| [figures.c](figures.c), [figures.h](figures.h) | The visitors at a place on the picture. All of them are the games' own drawings: Giana from [../scope/trailer.c](../scope/trailer.c) (`scope_giana`), Ember from [../bubble/ember.c](../bubble/ember.c), the drivers, the shell and the banana from [smkdrivers.c](../../../simulator/tools/mario-kart/smkdrivers.c), Mario from [smwhero.c](../../../simulator/tools/mario-world/smwhero.c). They are drawn in C, there is no data of the games in them |
| [test/](test/) | `make check`: every act at many times of the day, broken ones, and an hour of it: everything comes back to its place, nothing leaves the tube's screen, the orbits. `make stills`: eight pictures of each |

The controller shows it as a mode ([crazy_scene.c](../../controller/src/scenes/crazy_scene.c)), so the web radio stops for it; the simulator from [scope-glue.c](../../../simulator/wasm/scope-glue.c).
