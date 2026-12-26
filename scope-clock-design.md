# Arcade Scope Clock – Modular Analog Design

Dec 1, 2026 · Bernd

## Overview

Build the clock as three stages joined by one fixed interface: a controller, an analog circle generator, and a display stage. Today the display stage is a used analog oscilloscope in XY mode; later it becomes a bare CRT on its own tube board, with a high-voltage supply and deflection amplifiers. Neither the controller nor the circle generator changes when you swap. A power board feeds the circle generator and the controller, and an optional SID board adds sound, so the finished clock has five PCBs.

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
        PIO1["PIO: sin/cos squares, SYNC, LDAC, mux, octant blanking"]
        PIO2["PIO: SPI to the DACs"]
        CORE["Cores: display list via DMA, NTP time, UI"]
    end
    subgraph GEN["Circle generator"]
        BPF["Bandpass filters: sine + cosine"] --> MUX["Shape mux (Y): cos / sin / −sin"]
        MUX --> MDAC["Multiplying DACs: size"]
        MDAC --> SUM["Summers + position DACs"]
        SUM --> OUT["Output buffers + spot killer"]
    end
    PIO1 -- square waves --> BPF
    PIO1 -- mux select --> MUX
    PIO2 -- SPI --> MDAC
    PIO1 -- BLANK --> OUT
    CORE -- DMA --> PIO1
    CORE -- DMA --> PIO2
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

Connector: a 2×5 IDC header (1 X, 3 Y, 5 BLANK, 7 SYNC, even pins and 9 GND, 10 free), plus three BNCs (X, Y, Z) for the scope. Using the same header later means the tube board plugs straight in.

## Controller board

A Raspberry Pi Pico 2 W replaces Clock II's two AVRs: its PIO state machines produce the precise timing, and its CPU cores handle drawing and timekeeping.

- **PIO, orbit timing and blanking:** one program steps through 64 states per orbit at 31.25 kHz (one orbit = 32 µs, 0.5 µs per state), from a byte per state that DMA brings. It outputs the sine and cosine square waves (90° apart), the SYNC pulse, the DAC latch strobe (LDAC) at the orbit boundary, the shape selection, and BLANK octant by octant from the shape's 8-bit mask, which draws arcs. With 8 states per octant, the blanking can be lined up with the circle in 5.6° steps.
- **Core 1, display list:** for each shape the size and position values (SPI, by a second PIO program) and the shape selection go to the circle generator, timed to the orbit. DMA feeds the PIO programs from blocks of 32 orbits; core 1 only refills them from the display list, so nothing else can delay the picture. Large shapes repeat for several orbits to keep brightness even. Details: [firmware/controller/README.md](firmware/controller/README.md).
- **Core 0, time, UI and drawing:** NTP over Wi-Fi, a rotary encoder and button for settings, the scenes drawn into the display list at 50 Hz, and a slow drift of the whole picture to avoid burn-in.
- **Games:** a Bluetooth LE gamepad pairs with the Pico 2 W's radio (BTstack's HID host, HID over GATT), so no extra hardware: our own ODROID-GO gamepad ([firmware/odroid-go-gamepad](firmware/odroid-go-gamepad/README.md)). Games draw through the same display list as the clock. At 31.25 kHz per orbit and 50–60 frames per second, that's roughly 500–600 primitives (circles, arcs, lines) per frame.

**No RTC.** NTP sets the time whenever Wi-Fi is up, and syncing every hour hides the crystal's drift of a few seconds a day. Without network (for example right after a power cut, while the router boots), the clock shows "--:--" until the first sync. An I2C header is on the board, so a DS3231 module or a light sensor for night dimming can be added later. The [I/O board](hardware/io-board/README.md) (a draft) sits on the I2C header (the tube board's and the SID board's power switches, the speaker's volume) and passes the bus on to three breakouts: an RTC (DS3231 module), a light sensor and a temperature sensor.

**Expansion header.** The physical controls aren't final yet, so a 2×8 header (J4) carries every free GPIO: GP0, GP1, GP9, GP13, GP20–22 and GP26–28 (the last three also analog), plus 2× 3V3 and 4× GND. That's enough for two more encoders and four buttons. Use the Pico's internal pull-ups and debounce in firmware. For more, an I/O expander goes on the I2C header.

**Link to the circle generator.** A 2×10 IDC ribbon carries 11 signals: the sine and cosine square waves, SYNC, BLANK, LDAC, SPI clock and data, two DAC chip selects and two mux selects. It also carries +5 V from the generator's supply, which powers the Pico through a Schottky diode into VSYS. The signals leave the controller as 5 V logic through 74HCT541 buffers, because the generator's DACs run at 5 V (the MCP4922 needs 3.5 V for a high), and each has a 33 Ω series resistor. Wire order equals pin order, with a ground wire beside every fast signal. Pin assignment and pinout: `hardware/controller/tools/design.py`.

Budget: at a 50 Hz refresh you get about 640 orbits per frame. That's plenty for six digits, a date line and an analog face.

| Part | Qty | Notes |
| --- | --- | --- |
| Raspberry Pi Pico 2 W | 1 | RP2350 + Wi-Fi; 3.3 V logic |
| Rotary encoder with push switch | 1 | Settings; on a 4-wire cable to the front panel. ALPS EC11E type: M7 bushing, Ø6 mm shaft 20 mm long ([case/ORDERING.md](case/ORDERING.md)) |
| 74HCT541 buffer | 2 | 3.3 V GPIO to 5 V logic for the circle generator |
| 2×10 IDC header + ribbon | 1 | To the circle generator, also brings +5 V |
| B5819W Schottky diode | 1 | +5 V from the generator into VSYS |
| 1×4 pin header | 1 | I2C, optional (DS3231 module or light sensor) |
| 2×8 pin header, 2.54 mm | 1 | Expansion: free GPIOs for future controls |

## Circle generator board

This board turns two square waves into scaled, shifted sine shapes. Its quality decides how round your circles look, so spend the money here.

1. **Square-wave shaping:** a 74LVC2G04, powered from the 2.5 V reference (REF5025), re-buffers the Pico's square waves into clean 2.5 V p-p squares. Their amplitude becomes the sine's amplitude, so it must come from the reference, not the logic supply (Clock II feeds them straight from its AVR).
2. **Bandpass filters (one for sine, one for cosine):** multiple-feedback bandpass after Clock II's analog card: 12 kΩ in, 59 Ω to ground, two 2.2 nF C0G (1%), and 82 kΩ plus a 20 kΩ 25-turn trimmer in the feedback. That gives f₀ = 31.25 kHz, Q ≈ 20, a gain of about 3.8 (±6 V out) and the third harmonic at about −44 dB. **Both** filters have a tuning trimmer: each sets its own filter's phase at 31.25 kHz. These two are the only trimmers on the board. Each filter has its own single OPA1655 (56 MHz, enough open-loop gain for Q ≈ 20), and the PCB carries the two filter channels as identical, pre-routed copies side by side, with no foreign tracks under them, so their stray capacitances and temperatures match. If circles still look lumpy from the third harmonic, cascade a second stage.
3. **Inverter:** a unity-gain inverter (0.1% resistors) makes −sine.
4. **Shape mux:** a DG409 at ±12 V. Its Y section selects cosine (circle/ellipse), sine (rising line), −sine (falling line) or 0 V with A1 A0 = 00/01/10/11. X always gets sine, but through the DG409's other section, so both axes see the same switch resistance and delay. The Pico switches it only at an orbit boundary.
5. **Size, multiplying DACs:** a DAC8812 (TI, 2× 16-bit, current output, reference ±15 V, 10 MHz multiplying bandwidth), with an OPA1678 as current-to-voltage converter per channel and 6.8 pF across its internal 5 kΩ feedback resistor. Equal settings give a circle, unequal an ellipse; a line's length and angle come from the two values. 16-bit gives far finer sizes than Clock II's 8-bit AD7304. (The first design used an AD5415; JLC doesn't stock it.)
6. **Position DACs + summing amps:** an MCP4922 (0–2.5 V from the reference) sets the X and Y centres. An inverting summer per axis adds 0.4 × shape and 2 × position, centred by −2.5 V (the reference inverted by an op-amp). Both DACs load over SPI and update together when the shared LDAC goes low.
7. **Output stage:** the summer drives the output through 100 Ω: ±2.5 V range, ±2.44 V largest circle. There are no gain or centre trimmers: sine/cosine amplitude match, size and centre are calibrated in firmware and stored in flash.
8. **Power:** from the separate power board (below): +5 V and ±14.5 V on a 5-pin JST-XH. L78L12/L79L12 on this board make the analog ±12 V right next to the op-amps; the DACs get +5 V behind a ferrite, the interface logic +3.3 V from an LDO. Star ground, analog and digital returns kept apart.

| Function | Part | Qty | Notes |
| --- | --- | --- | --- |
| Op-amps: filters | OPA1655 (single) | 2 | 56 MHz; one per filter, identical layout copies |
| Op-amps: inverter, −2.5 V, current-to-voltage, summers | OPA1678 (dual) | 3 | 16 MHz |
| Filter capacitors | 2.2 nF C0G 1% | 4 | Clock II: NP0 is essential, filters drift otherwise |
| Filter tuning | 20 kΩ 25-turn cermet trimmer | 2 | The only trimmers |
| Precision resistors | 0.1% thin film | ~12 | Inverter, −2.5 V, summers |
| Shape mux | DG409 | 1 | ±12 V, logic high ≥ 2.4 V |
| Size DACs | DAC8812 | 1 | 2× 16-bit, current output, reference ±15 V; SPI words: A1 A0 + 16 data bits |
| Position DACs | MCP4922 | 1 | Has LDAC, shared with the DAC8812 |
| Voltage reference | REF5025 | 1 | Position DACs, square-wave buffer, −2.5 V |
| Square-wave buffer | 74LVC2G04 | 1 | Powered from the reference; 5 V tolerant inputs |
| Spot killer and blanking | 74LVC2G17, 74LVC1G123, 74LVC1G08, 74LVC1G86 | 1 each | 3.3 V logic, polarity jumper |
| Power | L78L12, L79L12 (SOT-89), XC6206 3.3 V | 1 each | ±14.5 V and +5 V from the power board |

Check each part's current price and stock before ordering. JLC assembles all SMD parts, the ICs included; only the through-hole parts (connectors, BNCs, trimmers, jumper) are hand-fitted. Hand-soldering the ICs would need a separate order that costs more than JLC's extended-part fees.

## Power board

A small 2-layer board (60 × 40 mm) between the USB-C supply and the circle generator, so no mains, transformer or switching converter sits on the analog board.

- **Input:** USB-C, plain 5 V: 5.1 kΩ on CC1/CC2, no Power Delivery, so any USB-C charger, power bank or laptop port works. The clock draws about 0.6 A peak (≈ 0.3 A for the analog rails, ≈ 0.3 A for the Pico in Wi-Fi bursts). Polyfuse and TVS on VBUS.
- **±14.5 V:** a TPS65131 (boost + inverting converter in one chip), power-save mode off so it always switches at its fixed ~1.25 MHz, far above the 31 kHz orbit. B5819W Schottkys (40 V), 4.7 µH inductors.
- **Filtering:** an LC filter per rail (10 µH, 22 µF ceramic, 47 µF electrolytic for damping) cuts the switching ripple by about 70 dB before the cable; the 78L12/79L12 on the circle generator do the rest.
- **Output:** JST-XH 5: +5 V, GND, +15 V, GND, −15 V. The +5 V goes on to the controller through the 2×10 ribbon.

Values and decisions in detail: `hardware/power/tools/design.py`.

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

- **CRT and shield:** the **Philips/Valvo DG7-32**, a 7 cm round, green, low-voltage scope tube, plus a mu-metal shield. It's the most available small round tube in Europe: new old stock from German sellers, around €65–80. The DG7-32/01 has the same outline but more sensitive D1 plates, so check which one you have. Fallbacks: the Soviet 6LO1I (small rectangular screen, 1.2 kV, cheap and common) or 8LO39 (3" round, but 270 mm long, so the case grows). The case can also be drawn for the **Telefunken DG7-74A** (76 mm flat face, 300 mm long, `TUBE` in [case/](case/README.md)). That tube is about three times as sensitive as the DG7-32 (13.5 V/cm X, 8 V/cm Y at 500 / 1000 V) and has a post-deflection anode: the tube board would need a second positive pump for it (about +760 V), lower deflection gains and a smaller brightness range (cut-off −25 to −36 V). Its plate pairs sit on the same socket pins, with X and Y swapped (6/7 = X, 9/10 = Y). From the Philips datasheet (1957):

  | | DG7-32 |
  | --- | --- |
  | Heater | 6.3 V, 300 mA, indirect |
  | Final anode (g2, g4) | 500 V typical, 800 V max |
  | Focus (g3) | 0 to 120 V |
  | Cut-off (g1) | −50 to −100 V |
  | Deflection, Y plates (D1) | 0.35–0.43 mm/V |
  | Deflection, X plates (D2) | 0.22–0.30 mm/V |
  | Size | face 67–71 mm, neck max 38 mm, 152–159 mm long (172 with pins), Duodecal 12-pin |

  A 50 mm wide picture therefore needs about 200 V peak-to-peak on the X plates and about 130 V on the Y plates. The low anode voltage keeps the HV supply small. The case ([case/](case/)) is drawn around this tube.
- **Power: its own USB-C cable.** The tube board has a USB-C socket with a CH224D PD trigger that requests **15 V** (56 kΩ set resistor), so a two-port USB-C PD charger feeds both boards: one port gives plain 5 V to the power board (unchanged), the other 15 V to the tube board. Budget about 7 W at 15 V (heater 1.9 W, deflection amps ~2.5 W, cathode/grid supplies ~0.5 W, at ~70 % converter efficiency); the 15 V port must offer 15 V (most do from about 30 W per port). Some multi-port chargers briefly drop all ports when a cable is plugged in, so plug both before switching on. In the scope phase only the 5 V cable is needed.
- **High-voltage supplies,** following the Oscilloscope Clock II low-cost supply (an MC34063 boost from 15 V, standard parts, no mains, no custom transformer). The values as routed (details and reasons in `hardware/tube-board/tools/design.py`):

  | Rail | Value | Made by |
  | --- | --- | --- |
  | Deflection amp supply (HT) | about +251 V | MC34063 boost with an external 600 V MOSFET |
  | Final anode (g2, g4) and plate centre | about +125 V | HT / 2, a 2 × 100 kΩ divider (also the bleeder) |
  | Cathode | about −490 V | Three-stage negative charge pump from the MOSFET drain (−255, −505, −760 V) |
  | Control grid (blanking) | down to 120 V below the cathode | 120 V zener from the cathode, fed from the third pump stage |
  | Focus (g3) | 0 to about 160 V above the cathode (0–120 V on the datasheet) | Trimmer on a divider from the cathode |
  | Heater | 6.1 V, 0.3 A, **at cathode potential** | Isolated DC-DC module (1500 V) and a buck converter |
  | Blanking driver supply | +5 V above the cathode | Same isolated module, LDO |

  Anode to cathode is then about 615 V, inside the DG7-32's 500 V typical / 800 V maximum (a little brighter, about 20 % less deflection than at 500 V).
- **Deflection amplifiers:** a push-pull long-tailed pair per axis after Forbes: 300 V NPNs (PZTA42) with current sinks, DC-coupled, run from HT. The collectors sit at about 124 V, right at the final anode, so the beam stays centred and astigmatism-free. Differential gain 50 (X) and 33 (Y): ±2.5 V in gives ±125 V on the X plates and ±83 V on the Y plates, about 60 × 55 mm. The plates' load gives a pole at about 200 kHz, the same on both axes; X and Y must match, or circles turn into tilted ellipses, and the remaining phase difference is trimmed with the circle generator's filters.
- **Blanking amplifier:** BLANK (from the circle generator, through its spot killer) crosses a 6N137 opto-isolator to a driver at cathode potential that swings the grid between −5…−60 V (beam on, set by the brightness trimmer) and −120 V (off). A complementary emitter follower drives the grid's capacitance; the beam turns on within about 0.5 µs and off within about 1.3 µs (the driver's 200k pull-down is all the grid rail's ~0.75 mA feed can carry). Without a BLANK signal the beam is off.
- **Interface:** the same 2×5 header (X, Y, BLANK, SYNC, GND) as the scope connection, from the circle generator's J6.
- **Safety:** the HV section in one corner under the case's HV cap, bleeder resistors on every HV capacitor, current limiting on the HV outputs, generous creepage (≥ 3–5 mm, slots in the board), and only ever measuring with power off and caps discharged. No mains anywhere in the clock.

Plan for it now:

- Keep the interface header and levels exactly as specified above.
- The tube board has its own 15 V supply (second USB-C cable), so the power board stays as it is.
- Keep the spot killer on the circle generator board, not in firmware alone.
- Keep the 32 kHz orbit; the tube's amplifiers will be designed around it.

## Later: SID sound

A C64 SID (6581 or 8580) for clock chimes and game sounds, on its own board: [hardware/sid/](hardware/sid/README.md). It plugs onto the controller's J4 expansion header with a 16-way ribbon, so the controller as built needs no change.

- **Write-only.** Two 74HC595s hold the address and data. They are loaded over SPI1 (GP26, GP27) and latched with GP28. GP20 is the 1 MHz PHI2 clock from a PWM slice, GP21 is CS#, and GP22 turns the 595 outputs on. The SID's inputs are TTL level, so 3.3 V drives them. With R/W tied low, the SID never drives its bus back at the Pico.
- **Own supplies.** +5 V comes either from two wires on the power board's J2 or from the board's own USB-C socket, picked with a jumper. It never runs through the circle generator, whose DACs share that rail. A small boost converter makes VDD: 12 V for a 6581 or 9 V for an 8580, chosen with a jumper.
- **Out:** a line-out jack and a PAM8302 for an 8 Ω speaker. The speaker has to sit away from the tube, because its magnet bends the beam.
- **Free pins:** GP0, GP1, GP9 and GP13 come out again on the SID board for buttons.

## Build order and calibration

Build and test one stage at a time, using the scope in normal (time-base) mode as a test instrument before switching it to XY.

1. **Controller:** check the two square waves are exactly 90° apart, and check SYNC and the octant blanking pattern.
2. **Filters:** check the sine and cosine for clean shape; turn each filter's trimmer for exactly 180° between its square wave and its sine (both filters invert).
3. **First circle:** switch to XY. Fine-tune the trimmers until the tilted ellipse becomes an upright one, then set the firmware's Y/X amplitude calibration until it's round rather than oval.
4. **Phase check of the whole chain:** select sine on both axes. You should see a thin 45° line; any opening into an ellipse is phase error in the filters, outputs or the scope's own XY channels.
5. **DACs:** step the sizes and positions and check lines of every angle and small and large circles.
6. **Blanking:** connect Z, set the polarity, then test arcs and the spot killer (`@spot` on the controller's console stops only SYNC for 3 s: the screen must go dark, and does on the built board, tested 2026-12-27. Unplugging the controller must darken it too, but the pull-down on BLANK does that alone).
7. **Firmware:** digit shapes from arcs and lines, analog face, date, settings, drift.

### References

- [Oscilloscope Clock II – design essay](https://mail.c6337754.myzen.co.uk/scope2.html): analog circle generator, Eagle files, GPL firmware
- [Oscilloscope Clock II – build notes](https://www.c6337754.myzen.co.uk/scope2z.html): PSU, filter tuning, safety
- [Cathode Corner SCTV kit manual](https://manuals.online/cathode-corner/watch/sctv/use-and-care-manual/14vh4) (David Forbes): theory of operation and schematic
- [TEENSY Graphics Interface](https://nutsvolts.com/magazine/article/tgi-the-teensy-graphics-interface): the all-digital alternative, for comparison
