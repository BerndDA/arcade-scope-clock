# Brightness over I2C (plan)

**Status:** in the [DG7-74A board](../tube-board-74a-old/README.md#brightness-over-i2c) (`design.py`, placed and routed). Not in this DG7-32 board. The clock's firmware has it, not yet tried with a DAC ([below](#firmware-firmwarecontroller); what is left: [#8](https://github.com/BerndDA/arcade-scope-clock/issues/8)).

**Goal:** the clock sets the tube's overall brightness from the controller's I2C header (J3), for example from a menu setting, later from a light sensor for night dimming. One level for the whole picture, not per orbit: the per-shape brightness (`dl.bright`, the repeats) stays in the firmware as it is.

**Rule:** the brightness trimmer RV1 stays and sets the **maximum**. No I2C value, firmware bug or failed part can make the beam brighter than the trimmer allows.

## The circuit (as on the DG7-74A board)

1. **I2C across the isolation slot:** ISO1640DWR (TI, SOIC-16 wide, LCSC C5216237): 2121 V peak, 8 mm creepage. It sits across the slot like the 6N137. Side 1 from a new 1×4 header (GND, +3V3, SDA, SCL: the controller's J3 order; the controller has the 4.7k pull-ups). Side 2 at the cathode: V5K, 4.7k pull-ups to V5K. Side 1 only pulls down to 0.57–0.71 V and needs the others on its bus to pull below 0.48 V: the Pico 2 W and a DS3231 do.
2. **DAC at cathode potential:** MCP4725A0T-E/CH (LCSC C144198), VDD = V5K, address 0x60 (A0 to K). Its EEPROM holds the power-up level. VOUT → 1k → Q14's base, 100 nF to K.
3. **The level:** a DC level REF (100 nF to K) from V5K through 510k and 1M to the grid rail (the dimmest), lifted by Q14 (MMBTA92), a current source from V5K through RV1 (50k rheostat) and 47k, its base at the DAC: I = (4.35 V − V_DAC) / (47k + RV1).
4. **Driver:** a push-pull grid driver clamps the grid at REF while the beam is on, with edges of ~0.1–0.2 µs ([the grid driver](../tube-board-74a-old/README.md#the-grid-driver)).

   **How it got there:** the first plan fed DRV with the current source alone, and the beam would have come on ~5 µs after BLANK. The routed first version added a resistor from Q3C (91k), so the on edge became an RC: ~1.3 µs late, fading in and out over 0.6–1 µs, depending on the brightness. Since [#11](https://github.com/BerndDA/arcade-scope-clock/issues/11) the level is a DC reference and transistors move DRV.

## For the DG7-32 board, if it gets it too

Undecided: [#10](https://github.com/BerndDA/arcade-scope-clock/issues/10).

The same circuit, with the grid driver ([#12](https://github.com/BerndDA/arcade-scope-clock/issues/12)). Its cut-off is a little different (`design.py` there): pick the resistor for the dimmest level and the current for the brightest, check that g1 stays below 0 V with the grid rail 5 % low, and make room across its slot for the SOIC-16 wide isolator.

## Firmware (`firmware/controller`)

[brightness.c](../../firmware/controller/src/output/brightness.c); tested against a model of the DAC, not yet on the board. Still open in [#8](https://github.com/BerndDA/arcade-scope-clock/issues/8): the curve and night dimming.

- I2C1 on GP14 (SDA) / GP15 (SCL), 100 kHz. Not in the `make sidkick` build (SID_BUS_PARALLEL uses GP14/GP15 for the SIDKick's bus).
- MCP4725 fast write: 2 bytes, `0x0H 0xLL` (12-bit code). DAC and EEPROM: `0x60 H L` with the code left-aligned (`code >> 4`, `(code & 15) << 4`); wait for RDY (about 25 ms) before the next EEPROM write.
- BRIGHTNESS in the menu, 1 to 10: written to the DAC on change, to its EEPROM when the menu closes. The DAC keeps the setting, not the clock's flash: the clock reads it back at the start and whenever the menu opens. So it also holds while Kart, Doom or another program runs, and after the tube board's power was off. If nothing answers at 0x60 (a scope instead of the tube board), the line says NO I2C and nothing is written.
- Mapping: code 0 is the brightest, about 3560 and up the dimmest (code = 4096 × V_DAC / 5 V, V_DAC 0 to 4.35 V). For now ten even steps of the code; then a table measured on the tube (`@bright code N` sets any code): brightness isn't linear in the grid voltage.
- Later: a light sensor on the same bus for night dimming.
- Simulator: optional, a global brightness factor for the beam in `pico.html` from a field in the viewer stream.
