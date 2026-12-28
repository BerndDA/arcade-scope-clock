# Hameg HM 204-2: setup pictures

The front panel of the HM 204-2 and the sockets on its back, redrawn from the "Frontbild" of [the manual](https://archive.org/details/hm-204-2-deutsch) as SVG, the way of the [HM 412's](../hm412/README.md).

| Picture | For |
| --- | --- |
| [00-panel.svg](00-panel.svg) | the bare panel |
| [01-clock-xy.svg](01-clock-xy.svg) | the clock on this scope: XY mode with Z, SCREEN SCOPE, the test pattern's corners on the screen's |
| [02-calibrator-overshoot.svg](02-calibrator-overshoot.svg) | does CH. I overshoot: the scope's own calibrator on it, at the clock's .5 V/DIV. (the first letter after a long jump of the beam sat too high) |

## The scope in short

From the manual, not measured yet:

- **XY mode:** `X-Y` pressed in. CH. II ("HOR. INP.") is X, CH. I is Y. X-POS. moves the picture sideways, Y-POS. II is off. `INV. I` turns Y over.
- **Same scale as the HM 412:** 10 × 8 cm, so 0.5 V/DIV. for SCREEN SCOPE. The small knobs are calibrated with the arrow to the right; pulled out they magnify (Y ×5, X ×10).
- **Speed:** X goes to 2 MHz (-3 dB), X and Y are less than 3° apart up to 120 kHz. The clock's orbits run at 31 kHz.
- **Z input,** on the back: TTL level, **low is dark**, open is bright, as on the HM 412. At most 5 V, no offset, no grey levels. The circle generator's Z is 3.3 V logic, high = beam on: JP1 on pins 1–2 or open.
- **Burn-in:** without a signal XY mode shows a very bright dot. INTENS. down first.

## Making a new picture

A file in [setups/](setups/), then `node hm204-2.js`. The files are like the [HM 412's](../hm412/README.md#making-a-new-picture), with the controls' names in `DEFAULTS` and `CONTROLS` in [hm204-2.js](hm204-2.js). A step may point at several controls (`"control": ["volts1", "volts2"]`, `"badge": {"volts1": -60}`).
