# Scope Clock – Modular Analog Design

Dec 1, 2026 · Bernd

## Overview

Build the clock as three boards joined by one fixed interface: a controller, an analog circle generator, and a display stage. Today the display stage is a used analog oscilloscope in XY mode; later it becomes a bare CRT with its own high-voltage supply and deflection amplifiers. Neither the controller nor the circle generator changes when you swap.

The method follows Oscilloscope Clock II, itself based on David Forbes's Cathode Corner designs. Every circle, ellipse, arc and line is one orbit of a clean analog sine/cosine pair, scaled and shifted by DACs, so the beam never steps and nothing looks pixelated.

Key decisions:

- **Square waves + bandpass filters** make the sine and cosine. The frequency and 90° phase come from the controller's crystal, so they don't drift.
- **Multiplying DACs** set each shape's size; ordinary DACs set its position.
- **Octant blanking** turns a full orbit into an arc by lighting only some eighths of it.
- **One interface (X, Y, BLANK, SYNC)** at fixed levels, so the scope can be swapped for a tube without touching the other two boards.
- **Beam protection from day one.** A stopped beam burns a scope screen just as fast as a bare tube.

## Block diagram

```mermaid
flowchart LR
    subgraph CTRL["Controller (Pico 2 W)"]
        PIO1["PIO: sin/cos squares, SYNC, DAC latch"]
        PIO2["PIO: octant blanking"]
        CORE["Cores: display list (SPI), NTP time, UI"]
    end
    subgraph GEN["Circle generator"]
        BPF["Bandpass filters: sine + cosine"] --> MUX["Shape mux (Y): cos / sin / −sin"]
        MUX --> MDAC["Multiplying DACs: size"]
        MDAC --> SUM["Summers + position DACs"]
        SUM --> OUT["Output buffers + spot killer"]
    end
    PIO1 -- square waves --> BPF
    CORE -- mux select --> MUX
    CORE -- SPI --> MDAC
    PIO2 -- BLANK --> OUT
    OUT -- "X, Y, BLANK, SYNC" --> SCOPE["Now: analog scope (XY mode + Z input)"]
    OUT -. "same interface" .-> TUBE["Later: tube board (HV supply, deflection amps, opto blanking, CRT)"]
```

The controller sends square waves, the shape selection and DAC values into the circle generator. Its outputs reach the display stage through the fixed interface, so the scope and the later tube board are interchangeable.

## Board interface

The circle generator always outputs the same four signals. The scope reads them directly today, and the tube board will read the same signals later.

| Signal | Level | Impedance | Notes |
| --- | --- | --- | --- |
| X | ±2.5 V max, ±2.0 V for a full clock face, 0 V = centre | < 100 Ω source, DC coupled | Matches a scope at 0.5 V/div; the tube board adds its own gain |
| Y | same as X | same as X | Keep X and Y gain and delay identical |
| BLANK | 3.3 V logic, high = beam on | logic buffer | Polarity jumper on the output: scope Z inputs differ |
| SYNC | 3.3 V pulse, one per orbit | logic | For triggering while debugging; the tube board can use it for a spot-killer |
| GND | analog ground | — | One ground per signal in the cable |

Connector: a 2×5 IDC header carrying all of the above, plus three BNCs (X, Y, Z) for the scope. Using the same header later means the tube board plugs straight in.

## Controller board

A Raspberry Pi Pico 2 W replaces Clock II's two AVRs: its PIO state machines produce the precise timing, and its CPU cores handle drawing and timekeeping.

- **PIO 1, orbit timing:** steps through 8 states per orbit at about 32 kHz (one orbit ≈ 31 µs). It outputs the sine and cosine square waves (90° apart), the SYNC pulse and the DAC latch strobe at the orbit boundary.
- **PIO 2, blanking:** takes an 8-bit octant mask per orbit from a FIFO and drives BLANK octant by octant, which draws arcs.
- **Core 0, display list:** for each shape it sends the size and position values (SPI) and the shape selection (2 GPIOs) to the circle generator, timed to the orbit. It repeats large shapes for several orbits to keep brightness even.
- **Core 1, time and UI:** NTP over Wi-Fi, a rotary encoder and button for settings, and a slow drift of the whole picture to avoid burn-in.

**No RTC.** NTP sets the time whenever Wi-Fi is up, and syncing every hour hides the crystal's drift of a few seconds a day. Without network (for example right after a power cut, while the router boots), the clock shows "--:--" until the first sync. An I2C header is on the board, so a DS3231 module or a light sensor for night dimming can be added later.

**Link to the circle generator.** A 2×10 IDC ribbon carries 11 signals: the sine and cosine square waves, SYNC, BLANK, LDAC, SPI clock and data, two DAC chip selects and two mux selects. It also carries +5 V from the generator's supply, which powers the Pico through a Schottky diode into VSYS. The signals leave the controller as 5 V logic through 74HCT541 buffers, because the generator's DACs run at 5 V (the MCP4922 needs 3.5 V for a high), and each has a 33 Ω series resistor. Wire order equals pin order, with a ground wire beside every fast signal. Pin assignment and pinout: `hardware/controller/tools/design.py`.

Budget: at a 50 Hz refresh you get about 640 orbits per frame. That's plenty for six digits, a date line and an analog face.

| Part | Qty | Notes |
| --- | --- | --- |
| Raspberry Pi Pico 2 W | 1 | RP2350 + Wi-Fi; 3.3 V logic |
| Rotary encoder with push switch | 1 | Settings; on a 4-wire cable to the front panel |
| 74HCT541 buffer | 2 | 3.3 V GPIO to 5 V logic for the circle generator |
| 2×10 IDC header + ribbon | 1 | To the circle generator, also brings +5 V |
| B5819W Schottky diode | 1 | +5 V from the generator into VSYS |
| 1×4 pin header | 1 | I2C, optional (DS3231 module or light sensor) |

## Circle generator board

This board turns two square waves into scaled, shifted sine shapes. Its quality decides how round your circles look, so spend the money here.

1. **Square-wave shaping:** re-buffer the Pico's square waves with a CMOS gate powered from a clean 5 V reference, not the logic supply. The square wave's amplitude becomes the sine's amplitude, so supply noise would show as wobbling circles.
2. **Bandpass filters (one for sine, one for cosine):** multiple-feedback bandpass at 32 kHz, Q of about 10–20, to extract the fundamental. Use op-amps with ≥ 10 MHz gain-bandwidth, C0G or polypropylene capacitors and 1% (or better) metal-film resistors. On one channel, add a trimmer in the shunt resistor (tunes the centre frequency, which sets the phase) and one for gain. If circles still look slightly lumpy from the 3rd harmonic, cascade two stages.
3. **Inverter:** a unity-gain inverter makes −sine.
4. **Shape mux (Y channel):** a dual 4:1 analog switch selects cosine (circle/ellipse), sine (rising line) or −sine (falling line). X always gets sine. The Pico switches it only at an orbit boundary.
5. **Size, multiplying DACs:** one channel scales X and one scales Y. Equal settings give a circle, unequal an ellipse; a line's length and angle come from the two values. 12-bit gives finer sizes than Clock II's 8-bit.
6. **Position DACs + summing amps:** two DAC channels set the X and Y centres. An op-amp summer per axis adds the scaled shape to its offset.
7. **Output stage:** one op-amp buffer per axis with a gain trim and a centre trim, 100 Ω series resistor, out to the BNCs and the header at the interface levels.
8. **Power:** ±12 V from a linear supply (or a low-noise module), local 5 V reference, star ground, and the analog and digital returns kept apart.

| Function | Suggested part | Qty | Notes |
| --- | --- | --- | --- |
| Bandpass + inverter + summing op-amps | OPA2140 / OPA1642 (dual) | 4–5 | ≥ 10 MHz GBW, low noise; NE5532 also works |
| Filter capacitors | C0G/NP0 or polypropylene film | ~6 | 1% if you can get them |
| Resistors | Metal film 0.1–1% | ~40 | Matched pairs in the two filters |
| Shape mux | DG409 (or CD4052 at ±5 V) | 1 | Low on-resistance; switch during blanking |
| Size DACs | AD5415 dual 12-bit multiplying DAC | 1 | Current output, needs an op-amp per channel; accepts a bipolar (AC) reference |
| Position DACs | MCP4922 dual 12-bit | 1 | Has LDAC, so both channels update at the same moment |
| Voltage reference | REF5025 / LM4040 2.5 V | 1 | For the position DACs and square-wave buffer |
| Square-wave buffer | 74AC04 or 74LVC2G04 | 1 | Powered from the reference |
| Trimmers | Multi-turn cermet | 6 | Gain and phase on the filters, gain and centre on the outputs |
| Power | ±12 V linear supply, LM7805 / LDO | 1 set | Plus decoupling at every IC |

Check each part's current price and stock; the AD5415 in particular isn't cheap, and an AD5429 (dual 8-bit) is a cheaper fallback. Make sure the DACs latch new values at the same moment (an LDAC pin or double buffering); otherwise write them during a blanked orbit.

## Blanking and beam protection

A beam that stops moving burns a spot into the phosphor within seconds, on a scope or a bare tube. So build blanking as a safety feature, not just a nicety.

- **Octant blanking:** every orbit is split into 8 eighths and the mask says which ones are lit. A full circle uses 0xFF; the top half of an "O" might use 0x0F.
- **Between shapes:** the beam stays blanked while the DACs and the mux change, so the jumps don't show as faint lines.
- **Polarity:** scope Z inputs differ in which polarity blanks and how many volts it needs. Check your scope's manual and set the jumper; start with a small signal.
- **Spot killer:** a retriggerable monostable, fed by SYNC, holds BLANK active whenever orbits stop arriving (firmware crash, unplugged controller). Put it on the circle generator so it also protects the tube later.
- **Burn-in:** firmware moves the whole picture by a few pixels every few minutes, and dims or sleeps at night.

## Later: the raw tube board

The tube board replaces the scope and reads the same X, Y, BLANK and SYNC signals. Everything else stays. It's a separate, high-voltage project: build it only after the clock runs reliably on the scope.

What it contains:

- **CRT and shield:** a small electrostatic-deflection scope tube (common choices are Soviet and older European types, e.g. the DG7 family) plus a mu-metal shield. Pick one you can get the datasheet for: it gives the voltages and the deflection sensitivity your amplifiers must meet.
- **High-voltage supply:** usually several hundred volts up to about 1–2 kV for acceleration and focus, plus filament power, intensity control and focus/astigmatism trims, all per the datasheet.
- **Deflection amplifiers:** differential (push-pull) high-voltage amplifiers for X and Y, built with high-voltage transistors. They turn ±2.5 V into the plate swing the tube needs. Bandwidth should be well above the 32 kHz orbit, and X and Y should match, or circles turn into tilted ellipses. Clock II copies Forbes's deflection amp unchanged, which makes it a good starting point.
- **Blanking amplifier:** the control grid sits near cathode potential, which is far from ground, so the blanking signal crosses an opto-isolator (as in both Forbes's design and Clock II).
- **Safety:** an enclosed HV section, bleeder resistors on every HV capacitor, a mains-earthed chassis, and only ever measuring with power off and caps discharged.

Plan for it now:

- Keep the interface header and levels exactly as specified above.
- Size the ±12 V supply with headroom, or plan for the tube board to have its own.
- Keep the spot killer on the circle generator board, not in firmware alone.
- Keep the 32 kHz orbit; the tube's amplifiers will be designed around it.

## Build order and calibration

Build and test one stage at a time, using the scope in normal (time-base) mode as a test instrument before switching it to XY.

1. **Controller:** check the two square waves are exactly 90° apart, and check SYNC and the octant blanking pattern.
2. **Filters:** check the sine and cosine for clean shape and equal amplitude; trim the gain.
3. **First circle:** switch to XY. Turn the phase trimmer until the ellipse becomes a circle, and the gain trimmer until it's round rather than oval.
4. **Phase check of the whole chain:** select sine on both axes. You should see a thin 45° line; any opening into an ellipse is phase error in the filters, outputs or the scope's own XY channels.
5. **DACs:** step the sizes and positions and check lines of every angle and small and large circles.
6. **Blanking:** connect Z, set the polarity, then test arcs and the spot killer (unplug the controller: the screen must go dark).
7. **Firmware:** digit shapes from arcs and lines, analog face, date, settings, drift.

### References

- [Oscilloscope Clock II – design essay](https://mail.c6337754.myzen.co.uk/scope2.html): analog circle generator, Eagle files, GPL firmware
- [Oscilloscope Clock II – build notes](https://www.c6337754.myzen.co.uk/scope2z.html): PSU, filter tuning, safety
- [Cathode Corner SCTV kit manual](https://manuals.online/cathode-corner/watch/sctv/use-and-care-manual/14vh4) (David Forbes): theory of operation and schematic
- [TEENSY Graphics Interface](https://nutsvolts.com/magazine/article/tgi-the-teensy-graphics-interface): the all-digital alternative, for comparison
