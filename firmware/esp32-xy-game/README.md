# Games on an oscilloscope (ESP32, XY mode)

The simulator's games [CORE GUARD](../../simulator/js/core-guard.js) (a turret defends the core against rocks) and [BEAM RUNNER](../../simulator/js/runner.js) (a jump and run) on a plain two-channel scope in XY mode. It needs nothing but an ESP32 board: the two 8-bit DACs drive the beam.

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

Needs [PlatformIO](https://platformio.org/) (`brew install platformio`).

```
pio run -t upload
pio device monitor
```

The monitor shows a key list and every 5 s the points per frame and how often the beam redraws.

## Controls

**Best: the [ODROID-GO gamepad](../odroid-go-gamepad/README.md)** over Bluetooth. Switch it on; the ESP32 searches for "Scope Clock Pad", pairs and connects by itself, and reconnects after the pad was off. The ESP32's blue LED (GPIO2) blinks while it searches and stays on when connected. The pad can only be connected to one host: disconnect it on the Mac first.

| ODROID-GO | |
| --- | --- |
| d-pad left/right | turn, run |
| A, B, d-pad up | fire, jump, start a game |
| Start | next game |

Keyboard and buttons work at the same time:

| Key in the serial monitor | Button | |
| --- | --- | --- |
| `a`, left arrow | GPIO32 | turn left, run left |
| `d`, right arrow | GPIO33 | turn right, run right |
| space, `w`, up arrow | BOOT, GPIO27 | fire, jump (hold for higher), start a game |
| `g` | both direction buttons for 1 s | next game |
| `b` | | show the pad's reports (for debugging) |
| `t` | | test screens in turn: test pattern, dot test, the case logo, back to the game |
| `x`, `1`, `2` | | swap X/Y, mirror X, mirror Y |
| `+`, `-` | | beam slower/faster (default 1 µs per point) |
| `f` | | fine lines: a point at every DAC step instead of every 1.5 (smoother lines, about 1.5 times the points, so fewer redraws per second) |
| `z` | | Z blanking: off, on with high = dark, on with low = dark |
| `[`, `]` | | fewer/more dark settle points after a jump (default 3) |

The settings (`x` to `]`, and `f`) are saved in flash and survive a reset.

A terminal sends key repeats, not key releases, so a key press holds for 160 ms. Holding a key works, with a stutter at the start until key repeat sets in. Buttons are better.

Without input the game plays itself (attract mode), as in the simulator. The game you picked last is saved.

The levels come from the simulator too: `node tools/gen_levels.js > src/levels.h` regenerates them from `simulator/js/runner.js`.

## How it works

- **Core 0** reads the input, runs the game at 50 Hz and builds the frame. `DisplayList` turns lines, arcs (with the clock's octant masks) and text into strokes of points 0.012 apart (about 1.5 DAC steps), so every part of the picture gets the same beam time. Each stroke end gets two extra points, which keeps corners sharp. Strokes are ordered greedily: always the nearest stroke end next, drawn backwards if that end is closer.
- **Core 1** only moves the beam. It writes Z, then X and Y straight into the registers, one point per microsecond timed by the cycle counter, with interrupts off during each pass (an interrupt would leave a bright dot). After each pass it takes the next frame if there is one.
- It writes a register only when its value changes. A peripheral write takes several hundred nanoseconds, and the other core waits for the bus meanwhile: with X, Y and Z written at every point, core 1 kept the bus busy without a break, core 0 slowed down hundreds of times and the task watchdog reset the chip.
- A frame is about 1,000 to 1,300 points, so the beam redraws the picture about 800 times a second. No flicker, and plenty of room for more on screen.
- The font is the simulator's: `node tools/gen_font.js > src/font.h` regenerates it from `simulator/js/display.js`.

## Preview on the computer

```
mkdir -p build-host
c++ -O2 -std=c++17 -Itools/host -Isrc -o build-host/preview tools/preview.cpp src/game.cpp src/draw.cpp src/runner.cpp src/logo.cpp
build-host/preview 600 build-host/frame.pgm          # attract mode after 600 frames (12 s)
build-host/preview 1 build-host/test.pgm test        # the test pattern
build-host/preview 1 build-host/logo.pgm logo        # the case logo
build-host/preview 600 build-host/z.pgm game z       # with Z blanking
build-host/preview 600 build-host/run.pgm runner     # BEAM RUNNER
```

It runs the same game and drawing code and writes the points of one frame as an image, with the jumps between them as faint lines (gone with `z`).
