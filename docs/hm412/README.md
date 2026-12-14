# Hameg HM 412: setup pictures

The front panel of the HM 412, redrawn from the manual's "Frontbild" as SVG. For each job a setup file says how the controls are set; the picture marks the ones that matter with red numbers, explains them below the panel, and shows the expected trace on the screen.

| Picture | For |
| --- | --- |
| [00-panel.svg](00-panel.svg) | the bare panel |
| [01-xy-game.svg](01-xy-game.svg) | [ESP32 XY game](../../firmware/esp32-xy-game/README.md) in XY mode |
| [06-probe-compensation.svg](06-probe-compensation.svg) | compensating a 10:1 probe on the calibrator |
| [07-z-test.svg](07-z-test.svg) | [Z input test](../../firmware/esp32-z-test/README.md): grey levels on Z, Y-t mode with external trigger |
| [08-controller-squares.svg](08-controller-squares.svg) | [controller](../../firmware/controller/README.md#on-the-scope-before-the-circle-generator): the orbit's square waves on the Pico's pins, Y-t |
| [09-controller-rc-circle.svg](09-controller-rc-circle.svg) | controller: a circle from the square waves through two RC low-passes, XY mode |
| [10-controller-sid-writes.svg](10-controller-sid-writes.svg) | controller: SID TUNES' writes on CS#, spread at their own time (no SID board needed) |
| [11-circle-generator-test.svg](11-circle-generator-test.svg) | [circle generator](../../hardware/circle-generator/README.md#bringing-it-up): the first picture, the controller's test pattern in XY mode, with Z |
| [02-sid-check1-phi2.svg](02-sid-check1-phi2.svg) to [05-sid-check4-clocks.svg](05-sid-check4-clocks.svg) | [SID player scope check](../../firmware/sid-player/SCOPE-CHECK.md) |

## The panel in short

- **XY mode:** `Hor.ext.` pressed in. Input II ("Hor. Inp.") then drives X and input I drives Y.
- **Automatic trigger:** LEVEL turned to the **AT** stop. Anywhere else the trigger is "normal": the screen stays dark until the level is crossed.
- **Calibrated:** the centre knobs of AMPL. I/II at **C**, VARIABLE at **Cal.**. The screen is 10 × 8 cm; the scales are per cm.
- **Magnifier:** pull X-POS. for ×5. The fastest time base is 0.5 µs/cm, 0.1 µs/cm with ×5.
- **Push buttons:** read as "out/in": `Mono/Dual` out is mono, in is dual; `Alt/Chop` out alternates; `AC/DC` (trigger coupling) out is AC; `+/−` out triggers on the rising edge. This follows the labels, not the manual's text; if a button does the opposite, fix the setup file.
- **Z input** (intensity modulation): on the back. **Low is dark**; tested with the ESP32 game's Z blanking.

## Making a new picture

Copy a file in [setups/](setups/), change it, then:

```
node hm412.js                    # renders every setups/*.json to *.svg
rsvg-convert -w 1200 01-xy-game.svg -o /tmp/xy.png   # PNG, if needed
```

- `state`: how the controls are set. Names and values: `DEFAULTS` and `CONTROLS` in [hm412.js](hm412.js). Rotary switches take their label (`"ampl1": "0,5 V"`, `"timebase": "1 µs"`), push buttons `true` for pressed in, slide switches their position (`"coupling1": "GD"`, `"trigSource": "II"`), knobs an angle in degrees clockwise from straight up (`"level": "AT"`, `"variable": "cal"`).
- `steps`: `{ "control": ..., "text": ... }` in order; `"badge"` moves the number around its ring (degrees). `"control": "screen"` is for what to expect.
- `screen`: traces as point lists in cm from the centre (x −5..5, y −4..4, y up), and labels.
