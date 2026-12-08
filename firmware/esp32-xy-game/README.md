# Games and clocks on an oscilloscope (ESP32, XY mode)

The clock's games [CORE GUARD](../common/scope/core_guard.c) (a turret defends the core against rocks), [BEAM RUNNER](../common/scope/runner.c) (a jump and run) and [RING DIVER](../common/scope/ring_diver.c) (a flight through a tunnel of rings), and its two clock faces (digital and analog), on a plain two-channel scope in XY mode. They are the same C code as on the clock and in the simulator ([firmware/common/scope](../common/scope/README.md)). With the [SID board](../../hardware/sid/README.md) connected, the games have their sounds and BEAM RUNNER its theme, and the clock chimes every quarter hour (see [Sound](#sound)). It needs nothing but an ESP32 board: the two 8-bit DACs drive the beam.

It is a stand-in for the clock, not a preview of its picture. The clock draws with an analog circle generator, so its circles are smooth. Here every shape is a row of DAC points (256 × 256 steps). Without blanking you see faint lines where the beam jumps from one shape to the next; the strokes are ordered to keep those jumps short. With the scope's Z input connected, the firmware blanks them (see [Z blanking](#z-blanking)).

## Wiring

| ESP32 | Scope |
| --- | --- |
| GPIO25 (DAC1) | X: on the HM 412 input II ("Hor. Inp.") |
| GPIO26 (DAC2) | Y: input I |
| GND | both probe grounds |
| GPIO4 (optional) | Z input (blanking), if the scope has one (the HM 412 has it on the back) |

Optional buttons to GND (internal pull-ups): GPIO32 left, GPIO33 right, GPIO27 fire. The board's BOOT button also fires.

Must be an original ESP32 (ESP32-WROOM/-WROVER, "ESP32 DevKit"). The ESP32-S2 also has DACs but would need other register names; the S3, C3 and C6 have none.

## Scope settings (Hameg HM 412)

![HM 412 settings for the XY game](../../docs/hm412/01-xy-game.svg)

In short: `Hor.ext.` pressed in (XY), both inputs DC, both attenuators at 0,5 V/cm with the centre knobs at C, INTENS. low, then centre the picture with X-POS. and Y-POS. I. A stopped beam is a bright dot that burns the screen, so turn INTENS. down before the ESP32 stops.

Other scopes: XY mode, DC, 0.5 V/div on both channels, fine controls calibrated. Which channel is X differs between scopes. Press `t` for the test pattern: a square border, a circle, the text "XY TEST", and a small arc open at the bottom in the upper right corner. If the text is mirrored or the arc is in another corner, press `x` (swap X and Y), `1` (mirror X) or `2` (mirror Y) until it's right, or swap the probes. If the circle is an ellipse, check that both fine controls are calibrated. A third `t` shows the clock's logo from the case front ([src/logo.cpp](src/logo.cpp)), and a fourth goes back to the game.

**Probes:** 1:1 probes or plain BNC cables are best. A 10:1 probe must be compensated ([picture](../../docs/hm412/06-probe-compensation.svg)): an uncompensated one makes every step creep for about 100 µs, so shapes shift with whatever was drawn before them, corners don't meet and things jump when the picture changes. The dot test (`t` twice) shows it: every dot becomes a short streak.

In XY mode the X amplifier of many older scopes has much less bandwidth than Y. If shapes look slanted or text smears, slow the beam with `+`.

## Z blanking

Many older scopes, Hamegs included, have a Z (intensity modulation) input, usually a BNC socket on the back marked "Z" or "Z-Mod". A voltage there darkens the beam. Connect GPIO4 to it (the centre pin; the shell goes to GND).

1. Press `z` until the monitor shows the polarity that works: with the right one the lines between shapes disappear. With the wrong one you see *only* the jumps, as faint dots and lines. On the HM 412 low is dark (`z` until "on, low = dark").
2. If the start of strokes looks smeared or a short tail of the jump is still visible, the Z amplifier or the DACs are slower than 3 µs: press `]` for more settle points. If the strokes look fine, `[` gives fewer.

What it does: after every jump between strokes the frame has a few dark points at the new stroke's start. Core 1 sets GPIO4 before it writes the DACs, so the beam goes dark as the jump begins and comes back once the DACs have settled. Strokes that touch (jumps of a DAC step or two) stay lit. Between passes, and while it waits for a frame, the beam is dark. With `z` off the pin stays low and no dark points are added (without a Z input they would only be bright dots).

Check the scope's manual for the level: the ESP32 gives 3.3 V, which is enough for a TTL input. If the input is AC coupled, short gaps are still blanked, but a long dark pause is not.

## Build and flash

Needs [PlatformIO](https://platformio.org/) (`brew install platformio`). The [Makefile](Makefile) wraps the commands; `make` alone lists them.

```
make run                 # build, flash, then the serial monitor
make flash               # build and flash only (pio run -t upload)
make uploadfs            # the .sid files in data/ to the flash, for SID TUNES
make monitor             # pio device monitor
make reset               # restart the board, as the EN button (the clock then waits for its Wi-Fi sync)
make flash PORT=/dev/cu.usbserial-0001   # when more than one board is connected
```

The monitor shows a key list and every 5 s the points per frame and how often the beam redraws.

## Controls

**Best: the [ODROID-GO gamepad](../odroid-go-gamepad/README.md)** over Bluetooth. Switch it on; the ESP32 searches for "Scope Clock Pad", pairs and connects by itself, and reconnects after the pad was off. The ESP32's blue LED (GPIO2) blinks while it searches and stays on when connected. The pad can only be connected to one host: disconnect it on the Mac first.

| ODROID-GO | |
| --- | --- |
| d-pad left/right | turn, run |
| A, B, d-pad up | fire, jump, start a game |
| Start | next game or clock |
| Menu or Select | the [menu](#menu) |

Keyboard and buttons work at the same time:

| Key in the serial monitor | Button | |
| --- | --- | --- |
| `a`, left arrow | GPIO32 | turn left, run left |
| `d`, right arrow | GPIO33 | turn right, run right |
| space, `w`, up arrow | BOOT, GPIO27 | fire, jump (hold for higher), start a game |
| `g` | both direction buttons for 1 s | next game or clock |
| `m` | | the [menu](#menu) |
| `@` | | set the [clock](#clock), then enter: `@2026-12-24 18:30`, `@18:30:15`, `@2026-12-24`; `@` alone shows the time |
| `@wifi`, `@sync`, `@tz` | | the clock over Wi-Fi: store the network, sync now, show or set the time zone (see [Clock](#clock)) |
| `b` | | show the pad's reports (for debugging) |
| `c` | | play the hour chime now ([sound](#sound)) |
| `t` | | test screens in turn: test pattern, dot test, the case logo, back to the game |
| `x`, `1`, `2` | | swap X/Y, mirror X, mirror Y |
| `+`, `-` | | beam slower/faster (default 1 µs per point) |
| `f` | | fine lines: a point at every DAC step instead of every 1.5 (smoother lines, about 1.5 times the points, so fewer redraws per second) |
| `z` | | Z blanking: off, on with high = dark, on with low = dark |
| `[`, `]` | | fewer/more dark settle points after a jump (default 3) |

The settings (`x` to `]`, `f`, the brightness and 12 hours) are saved in flash and survive a reset.

A terminal sends key repeats, not key releases, so a key press holds for 160 ms. Holding a key works, with a stutter at the start until key repeat sets in. Buttons are better.

Without input the game plays itself (attract mode), as in the simulator. The game or clock you picked last is saved, so with a clock picked the ESP32 starts as a clock.

BEAM RUNNER's levels are ASCII maps in [firmware/common/scope/runner_levels.c](../common/scope/runner_levels.c).

## Menu

![The menu, from the host preview](docs/menu.png)

Menu or Select on the pad (or `m` in the serial monitor) opens a menu on the scope. The game waits behind it.

| Pad | Keyboard | |
| --- | --- | --- |
| d-pad up/down | `w`/`s`, arrows | choose a line (hold to repeat) |
| d-pad left/right | `a`/`d`, arrows | change the value |
| A | space, enter | play the game or show the test screen; on a value: the next step |
| B, Menu, Select | `m`, `q` | back to what was on screen |

| Line | |
| --- | --- |
| CORE GUARD, BEAM RUNNER, RING DIVER | starts the game at once (Start or a fire button isn't needed) |
| DIGITAL CLOCK, ANALOG CLOCK | the [clock](#clock) faces |
| SID TUNES | `.sid` files with the Sound scene ([SID tunes](#sid-tunes)) |
| HOUR, MINUTE, DAY, MONTH, YEAR | set the clock. A new hour or minute starts at second 0 |
| 12 HOURS | the digital face in 12 hours (1 to 12, no AM/PM) |
| SOUND | the SID board's sound on or off: game sounds, music, chimes |
| CHIMES | the Westminster chimes every quarter hour (with SOUND on) |
| TEST PATTERN, DOT TEST, LOGO | the test screens (as `t`). The menu or Start gets back to a game |
| BRIGHTNESS | 100, 70, 50, 35, 25, 15. Needs Z blanking: shows "(NO Z)" when it is off |
| Z BLANKING | off, high = dark, low = dark (as `z`) |
| POINT TIME | microseconds per point, 0.5 to 8 (as `+`/`-`): longer is brighter and sharper on a slow X amplifier, but flickers more |
| FINE LINES | as `f`. The menu itself always uses normal lines: with fine ones it would be too many points for a frame |

The list is longer than the screen and scrolls; a small arrowhead on the right shows that there are more lines above or below. The menu closes by itself after 30 s without input. Changes are saved when it closes. After it closes the game ignores the buttons until they are released, so the press that picked a game doesn't also fire.

**How dimming works:** after each pass the beam waits, dark, before it draws the picture again: at 50 the wait is as long as the pass. That needs the Z input, since a beam resting without blanking burns a bright dot; the HM 412's INTENS. knob still dims without it. The picture redraws less often when dimmed: a game frame (about 1,300 points) still comes about 115 times a second at 15, but the menu itself (about 3,300 points) only about 45 times and flickers at the lowest step.

## Clock

![The digital and the analog face, from the host preview](docs/digital.png) ![](docs/analog.png)

The faces are the shared ones in [firmware/common/scope/clock.c](../common/scope/clock.c), which the simulator and the controller use too. The clock's real faces are drawn by the circle generator; here the circles are rows of DAC points, as in the games.

**Over Wi-Fi, once after every start:** type `@wifi` and enter in the serial monitor, then the network name and the password (shown as `*`). They are stored in flash (plain, as all settings). From then on the ESP32 connects after each start, gets the time from NTP (pool.ntp.org), and switches Wi-Fi off again; the monitor shows each step (`wifi: ...`). That takes a few seconds. Wi-Fi stays off otherwise because it shares the radio with the pad's Bluetooth link. `@sync` syncs again now; `@wifi` with an empty name forgets the network.

**By hand:** the menu (HOUR to YEAR), or `@18:30`, `@18:30:15`, `@2026-12-24 18:30` in the serial monitor.

The time zone is Germany's by default, summer time included. `@tz` shows it; `@tz` with a [POSIX TZ string](https://www.gnu.org/software/libc/manual/html_node/TZ-Variable.html) sets another (`@tz GMT0BST,M3.5.0/1,M10.5.0` for the UK, `@tz UTC0`). Times set by hand are local time too.

Between syncs the ESP32 keeps the time with its own timer, accurate to a few seconds a day. It has no battery: after a power cut, until the sync is through or the time is set, the faces count from 00:00 and say "SET THE TIME IN THE MENU" (analog: "SET TIME").

## Sound

The [SID board](../../hardware/sid/README.md) plays the clock's own sounds with a real SID: the games' sound effects, BEAM RUNNER's theme while a game runs (not in attract mode), and the Westminster chimes every quarter hour, the full hour with its strokes. They come from the clock's sound driver, [firmware/common/sound](../common/sound/README.md), the same code as in the simulator. `.sid` tunes play in [SID TUNES](#sid-tunes).

Wire the board's J1 (the 2×8 box header; female jumper leads fit its pins):

| SID board J1 | Signal | ESP32 |
| --- | --- | --- |
| 7 | PHI2 (1 MHz) | GPIO21 |
| 8 | CS# | GPIO19 |
| 9 | OE# | GPIO22 |
| 11 | SCK | GPIO18 |
| 12 | SER | GPIO23 |
| 13 | RCLK | GPIO13 |
| 1, 15 | +3V3 | 3V3 |
| 2, 10, 14, 16 | GND | GND |

J1 pins 3 to 6 stay open. The board needs its own 5 V: the USB-C socket J6 with JP4 on 2–3 is simplest. JP1 and JP2/JP3 as for the chip in the socket (see the board's README). The speaker goes on J4, or a line-in on J3.

The menu switches SOUND and CHIMES (both on at first, saved); `c` in the serial monitor plays the hour chime at once, to try it out. The chimes need the time set. Without the board connected nothing happens: the writes go nowhere.

How: PHI2 comes from the LEDC (80 MHz ÷ 80, no processor time), each write is a 16-bit word over SPI into the board's two 74HC595s and a 2 µs CS# pulse, about 20 µs on core 0 with the SPI driver and the lock (measured). The driver ticks every 20 ms from an `esp_timer`, so the music keeps its tempo when a game frame runs late; it runs in the timer's existing task, as a task of its own would cost 3 KB of RAM.

## SID tunes

SID TUNES (in the menu, or with Start/`g`) plays `.sid` files on the SID board and shows the clock's Sound scene ([firmware/common/scope/sound.c](../common/scope/sound.c)) with them: per voice the waveform, note and envelope, the filter, and a digi's samples. The picture needs no SID board: it comes from the register writes and an envelope model ([firmware/common/sound/sid_env.c](../common/sound/sid_env.c)), as on the clock.

| | |
| --- | --- |
| left/right | the previous/next tune |
| fire | the next song in the tune |

**Tunes:** put `.sid` files in `data/` here (it stays out of git: HVSC tunes belong to their composers) and run `make uploadfs`. They go to the flash's file system (LittleFS on the 896 KB `spiffs` partition), in name order. `make uploadfs` replaces everything there; `make flash` leaves it alone. With none, the scene says "NO TUNES: MAKE UPLOADFS".

**How:** the shared C64 emulator ([firmware/common/c64](../common/c64/README.md)) runs the tune in a task on core 0, woken by an `esp_timer` at the tune's rate, above the game task. The pad's task runs above both: at the lowest priority, behind a real-time tune, the steps of a connection came too late and the pad never connected. Its 64 KB of RAM don't fit next to Wi-Fi and Bluetooth, so it is built with `C64_PAGED`: memory in 256-byte pages from the heap, taken as the tune writes to them, at most 96 (24 KB), and never below 14 KB of free heap. That covers about 95 % of the HVSC; a bigger tune plays with writes missing and says "TOO BIG". The file system, the pages and the player's buffers are only taken while the scene is on (about 25 KB with a tune of 10 KB), and the Wi-Fi time sync waits until it is off. The log shows the emulator's share of core 0 every 5 s. Measured with Rob Hubbard's Commando (a play call 50 times a second): 7 %, with the slowest frame drawn in about 20 ms. Martin Galway's Arkanoid (real time, with digi drums: 3,000 writes a second) runs the whole machine without pause and takes 38 %; frames then take up to 60 ms, so the picture stutters a little but keeps up. Two things that were tried: the opcode switch compiles to a jump table again (the framework builds with `-fno-jump-tables`, which made it a tree of compares: 49 %), set in the emulator's `library.json`; the run loop in IRAM instead of flash brought nothing (40 %) and took 17 KB of heap, so the time isn't lost in the flash cache.

**Timing:** a write waits, sleeping, until its millisecond is due; within it, writes go out at once. That is fine for music. The nRF player spins to the microsecond, but here that kept core 0 busy for the whole frame with a real-time tune and the picture crawled. Sample tunes (digis) will sound rough on the SID board until the writes get a timer of their own. Chimes stay off while a tune plays.

**TODO: the pad loses its link while a tune plays.** A few seconds (13 to 40 s) after the pad connects in SID TUNES, the pad reports a supervision timeout (`disconnect reason 0x208` in its log): it heard nothing from this board for 2.5 s. This board doesn't notice: it logs no disconnect, receives no reports from the connect on, and so never searches again; only a reset helps. Found with both serial logs and a debug key, in tests that start both boards from scratch:

| While SID TUNES runs | Link |
| --- | --- |
| Arkanoid (real time, 38 % of core 0) | drops after 13 to 20 s |
| Commando (play call, 7 %) | drops after 13 s |
| Arkanoid, emulator on, no writes to the SID bus | drops after 39 s |
| player task and timers on, emulator off | holds (40 s) |

So it is the emulator running, not the SPI writes, and not simply the load. Not yet tried: the emulator task on core 1 or at a lower priority than 3, its stack (3 KB), the heap the pages take from Bluetooth (about 35 KB stay free), and the other games for comparison. The pad's task runs at priority 4 since this was found; at 1 it didn't even finish connecting.

## How it works

- **Core 0** reads the input, runs the game at 50 Hz and builds the frame. The games and faces ([firmware/common/scope](../common/scope/README.md)) draw orbits for the clock's circle generator: an ellipse with an octant mask, or a line. [src/orbits.cpp](src/orbits.cpp) hands each orbit to `DisplayList` as an arc or a line, and `DisplayList` turns them into strokes of points 0.012 apart (about 1.5 DAC steps), so every part of the picture gets the same beam time. The clock's brightness per shape (`bright`, as in RING DIVER's near rings) has no effect here. Each stroke end gets two extra points, which keeps corners sharp. Strokes come in drawing order, the same every frame; `o` switches to nearest first (shorter jumps, but the picture jitters when something moves).
- RAM is tight. The Bluetooth scan for the pad pauses while the Wi-Fi time sync runs: Wi-Fi has the radio then anyway, and the scan's records of every device around, on top of Wi-Fi's buffers, ran the heap out (an abort in NimBLE, then a restart).
- The common code's shape list holds 256 orbits (`SCOPE_DL_MAX` in [platformio.ini](platformio.ini) and the [Makefile](Makefile)), 4 KB from the heap; a frame needs at most about 100 (the unset digital face 91, BEAM RUNNER 102). RAM is tight: the time sync over Wi-Fi needs most of what is left, and with a 16 KB list it ran out of memory (`ESP_ERR_NO_MEM`) and the ESP32 restarted at every start. With 256, about 62 KB are free while a game runs and 22 KB during the sync. The games' sound effects are dropped every frame (no sound here).
- RING DIVER is the heaviest: about 4,000 points per frame with Z blanking, drawing takes 17 to 20 ms of the 20 ms frame, and the beam redraws about 225 times a second.
- The two frame buffers come from the heap, not static data: with the Wi-Fi driver linked in, static RAM ran 8 KB short. With Wi-Fi and Bluetooth the firmware is 1.3 MB, so it uses the `huge_app` partition table (3 MB app, no OTA).
- **Core 1** only moves the beam. It writes Z, then X and Y straight into the registers, one point per microsecond timed by the cycle counter, with interrupts off (an interrupt would leave a bright dot). After each pass it takes the next frame if there is one.
- Interrupts get a short window at the start of every jump between strokes, where the beam is dark with Z, and at least every 200 µs. With interrupts off for a whole pass (1 to 6 ms) the Bluetooth link to the pad stalled within seconds: the pad dropped it (supervision timeout) while the ESP32 still thought it was connected. The point after an interrupt keeps its full time.
- It writes a register only when its value changes. A peripheral write takes several hundred nanoseconds, and the other core waits for the bus meanwhile: with X, Y and Z written at every point, core 1 kept the bus busy without a break, core 0 slowed down hundreds of times and the task watchdog reset the chip.
- A frame is about 1,000 to 1,300 points, so the beam redraws the picture about 800 times a second. No flicker, and plenty of room for more on screen.
- The font is the clock's ([firmware/common/scope/dlist.c](../common/scope/dlist.c)), for the menu and the test screens too: `DisplayList::text` takes its glyphs as orbits. It has no `<`, `>` or `%`; the menu draws its arrows as lines.

## Preview on the computer

```
make preview                                         # all of the below, as PGM and PNG in build-host/
build-host/preview 600 build-host/frame.pgm          # attract mode after 600 frames (12 s)
build-host/preview 1 build-host/test.pgm test        # the test pattern
build-host/preview 1 build-host/logo.pgm logo        # the case logo
build-host/preview 1 build-host/menu.pgm menu        # the menu
build-host/preview 600 build-host/z.pgm game z       # with Z blanking
build-host/preview 600 build-host/run.pgm runner     # BEAM RUNNER
build-host/preview 600 build-host/diver.pgm diver    # RING DIVER
build-host/preview 1 build-host/digital.pgm digital  # the clock faces, at a fixed time
build-host/preview 1 build-host/analog.pgm analog
```

It compiles firmware/common/scope with the host compiler, runs the same game and drawing code and writes the points of one frame as an image, with the jumps between them as faint lines (gone with `z`).
