# Z input test (ESP32, Y-t mode)

How many grey levels the oscilloscope's Z (intensity) input shows, and how fast it follows. It decides whether raster pictures in Y-t mode are worth building: every sweep of the time base is one line of the picture, Y steps down from line to line and Z sets the brightness along it. The [XY game](../esp32-xy-game/README.md) uses Z only as on/off; here the ESP32's first DAC drives it with 256 levels.

## Wiring

| ESP32 | Scope |
| --- | --- |
| GPIO26 (DAC2) | Y: input I |
| GPIO25 (DAC1) | Z input (HM 412: on the back), the centre pin. In the XY game this pin is X |
| GPIO4 | TRIG. EXT.: a 2 µs pulse at the start of every line. In the XY game this pin is Z |
| GND | the shells of all three |

## Scope settings (Hameg HM 412)

![HM 412 settings for the Z test](../../docs/hm412/07-z-test.svg)

In short: Y-t mode (`Hor.ext.` out), input I DC at 0,5 V/cm, trigger ext. on the rising edge, LEVEL at AT, 20 µs/cm with VARIABLE at Cal., then centre the picture with Y-POS. I. A line is 200 µs, the width of the screen. If lines go missing or flicker, the scope isn't ready for the next trigger yet: press `]` for a longer gap between lines.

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
| `i` | | invert Z, for a scope where high is dark (the HM 412: low is dark) |
| `[`, `]` | | shorter or longer dark gap after each line (default 40 µs) |

Report back: the number of wedge steps you can see, where the ramp starts and saturates, and the fastest clear band in the speed test.

## How it works

Core 1 drives the outputs: per line it darkens Z, sets Y, waits 10 µs, pulses GPIO4, then writes one Z level per microsecond straight into the DAC register (only when it changes), timed by the cycle counter with interrupts off. Core 0 reads the keys and draws the next picture into a second buffer.
