# Hameg HM 412: setup pictures

The front panel of the HM 412, redrawn from the manual's "Frontbild" as SVG. For each job a setup file says how the controls are set; the picture marks the ones that matter with red numbers, explains them below the panel, and shows the expected trace on the screen.

| Picture | For |
| --- | --- |
| [00-panel.svg](00-panel.svg) | the bare panel |
| [01-xy-game.svg](01-xy-game.svg) | XY mode with an ESP32 (the former ESP32 XY game) |
| [06-probe-compensation.svg](06-probe-compensation.svg) | compensating a 10:1 probe on the calibrator |
| [07-z-test.svg](07-z-test.svg) | the former Z input test on an ESP32: grey levels on Z, Y-t mode with external trigger ([results](#z-input-what-the-test-showed)) |
| [08-controller-squares.svg](08-controller-squares.svg) | [controller](../../firmware/controller/README.md#on-the-scope-before-the-circle-generator): the orbit's square waves on the Pico's pins, Y-t |
| [09-controller-rc-circle.svg](09-controller-rc-circle.svg) | controller: a circle from the square waves through two RC low-passes, XY mode |
| [10-controller-sid-writes.svg](10-controller-sid-writes.svg) | controller: SID TUNES' writes on CS#, spread at their own time (no SID board needed) |
| [11-circle-generator-test.svg](11-circle-generator-test.svg) | [circle generator](../../hardware/circle-generator/README.md#bringing-it-up): the first picture, the controller's test pattern in XY mode, with Z |
| [12-scope-screen-corners.svg](12-scope-screen-corners.svg) | the scope's screen: the test pattern on SCREEN SCOPE marks its corners (at 0,5 V/cm on the graticule's corners), then the picture sized with the AMPL. centre knobs |
| [13-sid-board-phi2.svg](13-sid-board-phi2.svg) | the [SID board](../../hardware/sid/README.md): is PHI2 there, at TP1 |
| [14-tube-74a-size.svg](14-tube-74a-size.svg) | the [DG7-74A](../../hardware/tube-board-74a/README.md)'s picture on the scope at its real size, before the tube board is there: SCREEN TUBE, the test pattern's outer circle set to 6.7 cm |
| [02-sid-check1-phi2.svg](02-sid-check1-phi2.svg) to [05-sid-check4-clocks.svg](05-sid-check4-clocks.svg) | the SID bus, checked with the former SID player on an nRF52840 DK: PHI2, a write, OE#, the clocks |

## The panel in short

- **XY mode:** `Hor.ext.` pressed in. Input II ("Hor. Inp.") then drives X and input I drives Y.
- **Automatic trigger:** LEVEL turned to the **AT** stop. Anywhere else the trigger is "normal": the screen stays dark until the level is crossed.
- **Calibrated:** the centre knobs of AMPL. I/II at **C**, VARIABLE at **Cal.**. The screen is 10 × 8 cm; the scales are per cm.
- **Magnifier:** pull X-POS. for ×5. The fastest time base is 0.5 µs/cm, 0.1 µs/cm with ×5.
- **Push buttons:** read as "out/in": `Mono/Dual` out is mono, in is dual; `Alt/Chop` out alternates; `AC/DC` (trigger coupling) out is AC; `+/−` out triggers on the rising edge. This follows the labels, not the manual's text; if a button does the opposite, fix the setup file.
- **Z input** (intensity modulation): on the back. **Low is dark**; tested with a 3.3 V pin.

## Z input: what the test showed

Measured in December 2026 with an ESP32 (the firmware is gone from the repo: `git show 13e93a0:firmware/esp32-z-test/README.md`):

- **Drive:** on/off from a normal 3.3 V pin works. The ESP32's DAC is too weak for the Z input (nothing changes on screen); grey levels would need a buffer, not tried.
- **Speed:** with X-MAGN. ×5, on/off stripes show down to 0.25–0.375 µs. Without it only 0.75 µs and slower: at 20 µs/cm a shorter stripe is narrower than the spot (about 0.4 mm).
- **What that allows in Y-t mode:** about 250 × 150 on/off pixels at 50 Hz (lines of 100 µs, 32 µs between them).
- **Trigger:** TRIG. EXT. works with LEVEL off AT, at about 2 o'clock. At AT the lines wander.

## Making a new picture

Copy a file in [setups/](setups/), change it, then:

```
node hm412.js                    # renders every setups/*.json to *.svg
rsvg-convert -w 1200 01-xy-game.svg -o /tmp/xy.png   # PNG, if needed
```

- `state`: how the controls are set. Names and values: `DEFAULTS` and `CONTROLS` in [hm412.js](hm412.js). Rotary switches take their label (`"ampl1": "0,5 V"`, `"timebase": "1 µs"`), push buttons `true` for pressed in, slide switches their position (`"coupling1": "GD"`, `"trigSource": "II"`), knobs an angle in degrees clockwise from straight up (`"level": "AT"`, `"variable": "cal"`).
- `steps`: `{ "control": ..., "text": ... }` in order; `"badge"` moves the number around its ring (degrees). `"control": "screen"` is for what to expect.
- `screen`: traces as point lists in cm from the centre (x −5..5, y −4..4, y up), and labels.
