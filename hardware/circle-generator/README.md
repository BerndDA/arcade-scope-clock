# Circle generator

The analog board between the controller and the display. It turns two square waves from the Pico into a clean sine and cosine, and two pairs of DACs scale and shift them. Every digit, arc and line on the screen is one **orbit** of this sine/cosine pair: the beam goes round once in 32 µs, and the next orbit can have a different size, position and shape. The beam never jumps in steps, so nothing looks pixelated.

4 layers, 140 × 88 mm. Fab files are in [fab/](fab/): JLCPCB places every SMD part, and the hand-fitted parts are in [fab/circle-generator-order.md](fab/circle-generator-order.md).

The circuit as data, with every value and the reason for it: [tools/design.py](tools/design.py). Placement and layers: [tools/placement.py](tools/placement.py). How the board is regenerated: [../README.md](../README.md). The design in context: [scope-clock-design.md](../../scope-clock-design.md), "Circle generator board".

![The board, top](circle-generator-top.png)

Schematic: [circle-generator.png](circle-generator.png).

## How it works

```mermaid
flowchart LR
    SQ["SIN_SQ, COS_SQ<br/>31.25 kHz squares<br/>from the Pico"] --> BUF["74LVC2G04<br/>on +2.5 V ref<br/>2.5 V p-p"]
    BUF --> BP["2 × MFB bandpass<br/>f₀ 31.25 kHz, Q ≈ 20<br/>OPA1655"]
    BP -- "sin, cos ±6 V" --> MUX["DG409<br/>X: sin<br/>Y: cos / sin / −sin / 0"]
    BP -- sin --> INV["inverter"] -- "−sin" --> MUX
    MUX --> SIZE["DAC8812<br/>size X, Y<br/>16 bit, multiplying"]
    SIZE --> SUM["summer per axis<br/>0.4 × shape + 2 × position"]
    POS["MCP4922<br/>position X, Y<br/>12 bit"] --> SUM
    SUM --> OUT["X, Y out<br/>±2.5 V"]
    BL["BLANK, SYNC"] --> SK["spot killer<br/>polarity jumper"] --> Z["Z out"]
```

1. **Square waves.** The Pico sends SIN_SQ and COS_SQ, two 31.25 kHz square waves 90° apart. Their frequency and phase come from its crystal, so they don't drift. A 74LVC2G04, powered from the 2.5 V reference (REF5025), re-buffers them to exactly 2.5 V p-p: that amplitude becomes the sine's amplitude, so it has to come from the reference, not the noisy logic supply.
2. **Bandpass filters.** A square wave is its fundamental plus odd harmonics (⅓ of the 3rd, ⅕ of the 5th, …). A multiple-feedback bandpass per channel, tuned to 31.25 kHz with Q ≈ 20, keeps the fundamental and cuts the 3rd harmonic to about −44 dB below it. Out come a sine and a cosine of about ±6 V. Each filter has a 25-turn trimmer (RV1, RV2) to set its phase; these are the only trimmers on the board.
3. **Inverter.** A unity inverter with 0.1 % resistors makes −sine.
4. **Shape mux.** The DG409 picks what Y gets, with MUX_A1 A0: cosine (circle or ellipse), sine (a rising line), −sine (a falling line) or 0 V. X always gets the sine, but through the DG409's other section, so both axes see the same switch resistance and delay.
5. **Size.** The DAC8812 is a multiplying DAC: the sine or cosine is its reference, so its output is that signal times a 16-bit code. Equal codes on X and Y give a circle, unequal an ellipse; for a line, the two codes set its length and angle. An OPA1678 per axis turns the DAC's current into a voltage.
6. **Position.** The MCP4922 (12 bit, from the 2.5 V reference) sets the centre. An inverting summer per axis adds 0.4 × shape and 2 × position, centred by −2.5 V. Both DACs load over SPI during an orbit and change together when LDAC goes low at the start of the next.
7. **Output.** Each summer drives X_OUT / Y_OUT through 100 Ω: ±2.5 V range, ±2.44 V for the largest circle (0.96 in picture units). There are no gain or centre trimmers: amplitude match, size and centre are calibrated in firmware.
8. **Blanking and the spot killer.** BLANK (high = beam on) and SYNC come from the Pico. A 74LVC1G123 is retriggered by SYNC every orbit; if SYNC stops for about 100 µs (three orbits: firmware stuck, controller unplugged), it forces BLANK dark, so a stopped beam can't burn a spot into the phosphor. Jumper JP1 sets the Z output's polarity for the scope's Z input. The board outputs X, Y and Z on BNCs (J3–J5) for the scope, and X, Y, BLANK and SYNC on the 2×5 header J6 for the tube board.
9. **Power.** +5 V and ±14.5 V from the [power board](../power/) on J1. L78L12 / L79L12 make the analog ±12 V next to the op-amps; the DACs get +5 V behind a ferrite, the logic 3.3 V from an LDO. In1 is a solid ground plane under the whole analog chain.

The **key idea** (from Oscilloscope Clock II): the filters run all the time on a steady square wave, and the shape is made only *after* them, by switches and DACs that change in well under a microsecond. A Q-20 filter needs about 0.2 ms (τ = Q / π f₀) to settle to a new amplitude, about seven orbits. Switching the square wave itself on and off, or changing its amplitude, would smear every shape into the next.

### One orbit

One orbit is 32 µs, cut by the Pico's PIO into 64 steps of 0.5 µs ([firmware/controller](../../firmware/controller/README.md#how-the-output-works)):

| Time | What happens |
| --- | --- |
| 0–1 µs | LDAC low: the values loaded in the previous orbit reach the DAC outputs, and the mux switches with it |
| 0–2 µs | SYNC high (retriggers the spot killer); the beam stays dark for `settle` = 2 µs after any change of DACs or mux |
| 1–10 µs | SPI: the next orbit's four DAC words (sizes X, Y on the DAC8812, centres X, Y on the MCP4922) |
| 2–32 µs | the shape is drawn; BLANK lights the octants in the shape's 8-bit mask |

An arc is a circle with only some of its eight octants lit (0x0F is the top half). The mask can be lined up with the circle in 0.5 µs = 5.6° steps (`blank_phase`).

## What it can draw

X is always `sx · sin`, Y is `sy · cos`, `sy · sin`, `−sy · sin` or 0. So, per orbit:

- **Ellipses with axes along X and Y**, circles included. Tilted ellipses aren't possible (X and Y are either 90° or 0° apart).
- **Straight lines** at any angle, through the centre given by the position DACs; the beam runs there and back once per orbit. It slows down at the ends (it's a sine), so line ends come out a little brighter.
- **Arcs** in whole octants, 45° of the orbit's phase. On an ellipse that isn't 45° of its outline.

Everything else, the letters of the font and the games' ships, is made of these. [firmware/common/scope](../../firmware/common/scope/README.md) turns lines, ellipses and text into orbits.

## Limits and why

### The orbit frequency: 31.25 kHz

It's the same as Oscilloscope Clock II (16 MHz ÷ 512 there; on the Pico, 64 PIO steps of 0.5 µs). It's fixed in hardware: the filters are tuned to it.

**Why not faster**, for more orbits per frame:

- **The filters.** An MFB bandpass with Q ≈ 20 wants an open-loop gain of at least 2Q² ≈ 800 at f₀. The OPA1655 (56 MHz) has about 1800 at 31.25 kHz; at 62.5 kHz it would be about 900, with no margin left.
- **Dead time per orbit.** After each change the beam stays dark for 2 µs while the DACs, the mux and the summers settle: 6 % of an orbit now, 12 % at twice the frequency. That time doesn't shrink with the orbit.
- **The tube board.** Its deflection amplifiers have a pole at about 200 kHz on both axes: 9° of phase lag at 31.25 kHz, matched between X and Y and trimmed out with the filters. At twice the frequency it would be 17°, with lower amplitude, and any mismatch between the axes doubles with it. Its blanking driver turns the beam on in about 0.5 µs and off in about 1.3 µs: 6° and 15° of an orbit now, twice that at twice the frequency, so arc ends would blur. The design says: keep the 32 kHz orbit, the tube's amplifiers are designed around it.
- **Brightness.** The faster the beam moves, the less light per millimetre in each pass. Faster orbits would need more repeats for the same brightness, which eats most of the gain.

**Why not slower:** fewer orbits per frame, so fewer shapes or more flicker (below).

### Orbits per frame: 625 at 50 Hz

31,250 orbits a second ÷ 50 frames = **625 orbits per frame**. That's the budget for a picture: six digits, a date line and an analog face fit easily, a game frame uses 13 to 142, an xkcd comic page is cut to fit 625.

- **More than 625:** the frame stretches past 20 ms and the refresh drops below 50 Hz: 1000 orbits take 32 ms, 31 Hz, and the picture flickers visibly. A display list holds up to 2048 shapes (`SCOPE_DL_MAX`), so the firmware doesn't stop you; the scenes and the comic converter keep to 625.
- **Fewer than 625:** the controller shows the list again until a new one is ready, so a short picture is drawn several times per 20 ms. Each shape then gets more beam time: a sparse picture is brighter than a full one.

### Brightness and repeats

A shape's brightness depends on how long the beam spends on each millimetre. A large circle is a long path in the same 32 µs, so it would look much dimmer than a small letter. The display list therefore repeats long shapes: `orbits = path length / 0.45` (picture units), 1 to 16 ([dlist.c](../../firmware/common/scope/dlist.c)). The largest circle, 6 units round, is shown 13 times in a row; a letter's stroke once. That's why the budget counts orbits, not shapes.

Only the first orbit of a shape has the 2 µs dark settle time; repeats of the same values don't. A shape shown once loses those 2 µs (22.5° of its orbit, in octant 2 with today's `blank_phase`). The time is calibrated with the controller's `@cal` (SETTLE): as short as the board allows without streaks.

### Why 50 Hz

The phosphors of the HM 412 and of the DG7 tubes are short-persistence: the picture fades within milliseconds, so it has to be redrawn often enough for the eye. Below about 40–50 Hz it flickers. 50 Hz is also the rate at which core 0 draws the scenes and steps the games (dt 0.02 s).

### Roundness

- **Phase between sine and cosine.** A Q-20 filter's phase changes fast near f₀: about 2Q = 40 radians per unit of detuning, so a filter 1 % off frequency is 23° off in phase. The 2.2 nF capacitors are 1 % parts, so the two filters can be that far apart from the factory: hence a trimmer on each (±5.5 % range, about 10° per turn). 1° of phase error between X and Y makes a circle a tilted ellipse about 1.7 % out of round. Both filters see the same frequency, so the crystal's own error moves both alike and doesn't matter; only their *difference* does. C0G capacitors (±30 ppm/°C), identical copies of both filter channels side by side on the PCB, and no foreign tracks under them keep that difference stable with temperature.
- **Amplitude.** A detuned filter also loses gain (7 % at 1 % off). Trimming for phase leaves a small amplitude mismatch, which the firmware calibrates out (there's no trimmer for it).
- **Third harmonic.** At −44 dB (0.6 %), it makes the radius ripple by about ±0.6 % with four bumps per turn: a faint squareness, ±0.15 mm on a 50 mm circle. If it shows, a second filter stage would cut it further.

### Resolution

- **Size:** 16 bits (DAC8812), far finer than the beam is wide.
- **Position:** 12 bits (MCP4922) over the whole ±2.5 V: about 12 µm per step on the DG7-32.
- **Arcs:** whole octants, aligned in 5.6° steps.

## Bringing it up

Steps 3 and 4 of "Build order and calibration" in [scope-clock-design.md](../../scope-clock-design.md): in XY mode, turn RV1 / RV2 until the tilted ellipse becomes upright, then set the firmware's Y/X amplitude until it's round. With sine on both axes (mux 01) a thin 45° line should appear; any opening is phase error in the filters, the outputs or the scope's XY channels. The controller's `@cal` shows all of this in one picture and sets the size (the square's corners), the Y/X, the blanking's phase and the settle time with the arrow keys ([firmware/controller](../../firmware/controller/README.md#calibrating-the-circle-generator)); the HM 412's settings: [11-circle-generator-test.svg](../../docs/hm412/11-circle-generator-test.svg). The test points TP1–TP5 carry SIN_A, COS_A, NSIN_A, X_REF and Y_REF.
