# Brightness over I2C (plan)

**Status:** in the [DG7-74A board](../tube-board-74a/README.md#brightness-over-i2c) (`design.py`, placed and routed). Not in this DG7-32 board. The firmware isn't written yet: [#8](https://github.com/BerndDA/arcade-scope-clock/issues/8) (notes below).

**Goal:** the clock sets the tube's overall brightness from the controller's I2C header (J3), for example from a menu setting, later from a light sensor for night dimming. One level for the whole picture, not per orbit: the per-shape brightness (`dl.bright`, the repeats) stays in the firmware as it is.

**Rule:** the brightness trimmer RV1 stays and sets the **maximum**. No I2C value, firmware bug or failed part can make the beam brighter than the trimmer allows.

## The circuit (as on the DG7-74A board)

1. **I2C across the isolation slot:** ISO1640DWR (TI, SOIC-16 wide, LCSC C5216237): 2121 V peak, 8 mm creepage. It sits across the slot like the 6N137. Side 1 from a new 1×4 header (GND, +3V3, SDA, SCL: the controller's J3 order; the controller has the 4.7k pull-ups). Side 2 at the cathode: V5K, 4.7k pull-ups to V5K. Side 1 only pulls down to 0.57–0.71 V and needs the others on its bus to pull below 0.48 V: the Pico 2 W and a DS3231 do.
2. **DAC at cathode potential:** MCP4725A0T-E/CH (LCSC C144198), VDD = V5K, address 0x60 (A0 to K). Its EEPROM holds the power-up level. VOUT → 1k → Q14's base, 100 nF to K.
3. **Driver:** beam on, Q3 feeds DRV two ways, against the 200k to the grid rail:
   - a resistor from Q3C (91k on the DG7-74A board): the dimmest level, and the on edge's RC;
   - Q14 (MMBTA92), a current source from Q3C through a BAS21 (D17), RV1 (10k rheostat) and 8.2k, its base at the DAC: I = (3.55 V − V_DAC) / (8.2k + RV1).

   **Why the resistor:** the first version of this plan had only the current source. That charges DRV's ~18 pF through the 200k alone: τ ≈ 3.6 µs, and the beam would come on ~5 µs after BLANK, longer than an octant of the orbit (4 µs). With the resistor, the on edge is an RC of (91k ∥ 200k) × 18 pF ≈ 1.1 µs, whatever the current. D17 keeps Q14's emitter-base junction from breaking down while Q3 is off (then Q3C follows DRV down to −120 V).

## For the DG7-32 board, if it gets it too

Undecided: [#10](https://github.com/BerndDA/arcade-scope-clock/issues/10).

The same circuit. Its cut-off is a little different (`design.py` there): pick the resistor for the dimmest level and the current for the brightest, check that g1 stays below 0 V with the grid rail 5 % low, and make room across its slot for the SOIC-16 wide isolator.

## Firmware (`firmware/controller`)

Not written yet: [#8](https://github.com/BerndDA/arcade-scope-clock/issues/8).

- I2C1 on GP14 (SDA) / GP15 (SCL), 100 kHz. Not in the `make sidkick` build (SID_BUS_PARALLEL uses GP14/GP15 for the SIDKick's bus).
- MCP4725 fast write: 2 bytes, `0x0H 0xLL` (12-bit code). DAC and EEPROM: `0x60 H L` with the code left-aligned (`code >> 4`, `(code & 15) << 4`); wait for RDY (about 25 ms) before the next EEPROM write.
- A BRIGHTNESS setting in the menu (in `settings.c`), written at boot and on change; the EEPROM only when the menu closes. If nothing answers at 0x60 (scope instead of the tube board), hide the setting.
- Mapping: code 0 is the brightest, about 2900 and up the dimmest (code = 4096 × V_DAC / 5 V, V_DAC 0 to 3.55 V). Then a table measured on the tube: brightness isn't linear in the grid voltage.
- Later: a light sensor on the same bus for night dimming.
- Simulator: optional, a global brightness factor for the beam in `pico.html` from a field in the viewer stream.
