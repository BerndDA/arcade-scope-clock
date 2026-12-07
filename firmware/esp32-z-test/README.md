# Z input test (ESP32, Y-t mode)

How many grey levels the oscilloscope's Z (intensity) input shows, and how fast it follows. It decides whether raster pictures in Y-t mode are worth building: every sweep of the time base is one line of the picture, Y steps down from line to line and Z sets the brightness along it. The [XY game](../esp32-xy-game/README.md) uses Z only as on/off; here the ESP32's first DAC drives it with 256 levels.

## Wiring

| ESP32 | Scope |
| --- | --- |
| GPIO26 (DAC2) | Y: input I |
| GPIO27 | Z input (HM 412: on the back), the centre pin: on/off, key `d`. Works on the HM 412 |
| GPIO25 (DAC1) | Z with 256 grey levels, but only through a buffer: the DAC alone is too weak for the HM 412's Z input (nothing changes on screen). In the XY game this pin is X |
| GPIO4 | TRIG. EXT.: a 2 µs pulse at the start of every line. In the XY game this pin is Z |
| GND | the shells of all three |

**Probes:** Z and TRIG. EXT. need the full 3.3 V: plain BNC cables, or probes switched to 1×. Through a 10:1 probe Z barely changes the brightness and the trigger may not fire. Y can go through a 10:1 probe: then set AMPL. I to 50 mV/cm (else all lines fall into one thick line).

## Scope settings (Hameg HM 412)

![HM 412 settings for the Z test](../../docs/hm412/07-z-test.svg)

In short: Y-t mode (`Hor.ext.` out), input I DC at 0,5 V/cm, trigger ext. on the rising edge, LEVEL off AT at about 2 o'clock (at AT the time base runs freely and the lines wander), 20 µs/cm with VARIABLE at Cal., then centre the picture with Y-POS. I. A line is 200 µs, the width of the screen. If lines go missing or flicker, the scope isn't ready for the next trigger yet: press `+` for a longer gap between lines.

## Build and flash

```
make run      # build, flash, then the serial monitor (PORT=/dev/cu.usbserial-... if needed)
```

## Test pictures

48 lines of 200 pixels, 1 µs each, about 80 pictures a second.

| Key | Picture | What it tells |
| --- | --- | --- |
| `1` | grey wedge: 16 columns, dark on the left | how many steps you can tell apart, and where the beam starts to light and stops getting brighter |
| `2` | ramp: dark to bright, left to right | the same without steps: where it starts, where it saturates, whether it's even |
| `3` | speed: 8 bands of stripes, 1, 2, 3, 4, 6, 8, 12 and 16 µs per pixel from top to bottom | the fastest band that still shows clear stripes is the shortest usable pixel. Where Z is too slow the stripes blur to an even grey |
| `4` | a shaded ball | what a grey raster picture looks like |
| `5` | fine speed: 8 bands of on/off stripes on GPIO27, 0.125, 0.19, 0.25, 0.375, 0.5, 0.75, 1 and 2 µs from top to bottom | the same as `3` below 1 µs, for on/off pictures |
| `i` | | invert Z, for a scope where high is dark (the HM 412: low is dark) |
| `d` | | also drive Z as on/off on GPIO27 (on from level 128 up). A normal pin drives much harder than the DAC: if Z only works from GPIO27, the DAC is too weak for the Z input and needs a buffer |
| `-`, `+` (or `[`, `]`) | | shorter or longer dark gap after each line (default 40 µs) |

## Results on the HM 412 (December 2026)

- **Trigger:** works from GPIO4 with LEVEL off AT, at about 2 o'clock. At AT the lines wander.
- **Z from the DAC (GPIO25): no effect.** The DAC can't drive the Z input. On/off Z from a normal pin (GPIO27, key `d`) works. Grey levels need a buffer between GPIO25 and Z (a rail-to-rail op-amp, for example); not tried yet.
- **Speed:** all bands of `3` are clean. In `5`, with X-MAGN. ×5 (X-POS. pulled), stripes show down to 0.25–0.375 µs. Without the magnifier only 0.75 µs and slower show: at 20 µs/cm a shorter stripe is narrower than the spot (about 0.4 mm).
- **What that allows:** the spot limits a line to about 250 pixels across 10 cm; at about 0.4 µs each a line takes 100 µs (10 µs/cm). At 50 pictures a second the dead time per line decides the number of lines.
- **Gap:** 20 µs keeps every line, 10 µs loses some. With the 10 µs Y settling and the 2 µs trigger pulse that is 32 µs per line: about 150 lines of 100 µs at 50 Hz, so **about 250 × 150 on/off pixels**. Moving Y during the gap (so its settling overlaps) would give about 160 lines.

## How it works

Core 1 drives the outputs: per line it darkens Z, sets Y, waits 10 µs, pulses GPIO4, then writes one Z level per microsecond straight into the DAC register (only when it changes), timed by the cycle counter with interrupts off. Core 0 reads the keys and draws the next picture into a second buffer.
