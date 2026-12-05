# CORE GUARD on an oscilloscope (ESP32, XY mode)

The simulator's first game, [CORE GUARD](../../simulator/js/core-guard.js), on a plain two-channel scope in XY mode. It needs nothing but an ESP32 board: the two 8-bit DACs drive the beam.

It is a stand-in for the clock, not a preview of its picture. The clock draws with an analog circle generator, so its circles are smooth and the beam can be blanked. Here every shape is a row of DAC points (256 × 256 steps), and the beam can't be switched off: you see faint lines where it jumps from one shape to the next. The strokes are ordered to keep those jumps short.

## Wiring

| ESP32 | Scope |
| --- | --- |
| GPIO25 (DAC1) | CH1, X |
| GPIO26 (DAC2) | CH2, Y |
| GND | both probe grounds |

Optional buttons to GND (internal pull-ups): GPIO32 left, GPIO33 right, GPIO27 fire. The board's BOOT button also fires.

Must be an original ESP32 (ESP32-WROOM/-WROVER, "ESP32 DevKit"). The ESP32-S2 also has DACs but would need other register names; the S3, C3 and C6 have none.

## Scope settings (Hameg HM 412)

| Setting | Value |
| --- | --- |
| Mode | X-Y (button), the time base is off |
| Probes | 1:1 is fine (the signal is slow), or 10:1 with the volts/div ten times finer |
| Coupling | DC on both channels |
| Volts/div | 0.5 V/div on both (the DACs swing about 0.1 to 3.1 V, about 6 divisions) |
| Fine controls | CAL on both, so X and Y have the same gain and circles stay round |
| Position | the signal sits around +1.6 V: turn X and Y position until the picture is centred |
| Intensity | low. Turn it up only as far as needed, and down when the ESP32 is off (a stopped beam is a bright dot that burns the screen) |

Which channel is X differs between scopes. Press `t` for the test pattern: a square border, a circle, the text "XY TEST", and a small arc open at the bottom in the upper right corner. If the text is mirrored or the arc is in another corner, press `x` (swap X and Y), `1` (mirror X) or `2` (mirror Y) until it's right, or swap the probes. If the circle is an ellipse, check that both fine controls are in CAL.

In XY mode the X amplifier of many older scopes has much less bandwidth than Y. If shapes look slanted or text smears, slow the beam with `+`.

## Build and flash

Needs [PlatformIO](https://platformio.org/) (`brew install platformio`).

```
pio run -t upload
pio device monitor
```

The monitor shows a key list and every 5 s the points per frame and how often the beam redraws.

## Controls

| Key in the serial monitor | Button | |
| --- | --- | --- |
| `a`, left arrow | GPIO32 | turn left |
| `d`, right arrow | GPIO33 | turn right |
| space, `w`, up arrow | BOOT, GPIO27 | fire, start a game |
| `t` | | test pattern on/off |
| `x`, `1`, `2` | | swap X/Y, mirror X, mirror Y |
| `+`, `-` | | beam slower/faster (default 1 µs per point) |

A terminal sends key repeats, not key releases, so a key press holds for 160 ms. Holding a key works, with a stutter at the start until key repeat sets in. Buttons are better.

Without input the game plays itself (attract mode), as in the simulator.

## How it works

- **Core 0** reads the input, runs the game at 50 Hz and builds the frame. `DisplayList` turns lines, arcs (with the clock's octant masks) and text into strokes of points 0.012 apart (about 1.5 DAC steps), so every part of the picture gets the same beam time. Each stroke end gets two extra points, which keeps corners sharp. Strokes are ordered greedily: always the nearest stroke end next, drawn backwards if that end is closer.
- **Core 1** only moves the beam. It writes X and Y straight into the DAC registers, one point per microsecond timed by the cycle counter, with interrupts off during each pass (an interrupt would leave a bright dot). After each pass it takes the next frame if there is one.
- A frame is about 1,000 to 1,300 points, so the beam redraws the picture about 800 times a second. No flicker, and plenty of room for more on screen.
- The font is the simulator's: `node tools/gen_font.js > src/font.h` regenerates it from `simulator/js/display.js`.

## Preview on the computer

```
mkdir -p build-host
c++ -O2 -std=c++17 -Itools/host -Isrc -o build-host/preview tools/preview.cpp src/game.cpp src/draw.cpp
build-host/preview 600 build-host/frame.pgm          # attract mode after 600 frames (12 s)
build-host/preview 1 build-host/test.pgm test        # the test pattern
```

It runs the same game and drawing code and writes the points of one frame as an image.
