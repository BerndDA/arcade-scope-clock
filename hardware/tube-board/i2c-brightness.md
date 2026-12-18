# Brightness over I2C (plan)

**Status:** an idea, not in `design.py` yet. To be done on the Mac (it needs KiCad for placement, routing, DRC and fab files). Applies to [tube-board](README.md) and, with the same circuit, [tube-board-74a](../tube-board-74a/README.md).

**Goal:** the clock sets the tube's overall brightness from the controller's I2C header (J3), for example from a menu setting, later from a light sensor for night dimming. One level for the whole picture, not per orbit: the per-shape brightness (`dl.bright`, the repeats) stays in the firmware as it is.

**Rule:** the brightness trimmer RV1 stays and sets the **maximum**. No I2C value, firmware bug or failed part can make the beam brighter than the trimmer allows; in the worst case the board behaves as it does today with RV1 alone.

## Today

Cathode side, everything at K (about −490 V): 6N137 → Q3 (MMBTA92, emitter at V5K) pulls DRV up through R26 18k + RV1 200k against R27 + R28 (200k) to G_NEG (K − 120 V). Beam on: DRV = −5.4 V (brightest) to −60 V; beam off: −120 V. Q4 / Q5 follow DRV onto the grid.

## The change

### 1. I2C across the isolation slot

- **ISO1640BDR** (TI, SOIC-8, LCSC C5122339, about $1.90, about 10k in stock). Basic isolation 3 kVrms, working voltage 637 V DC: enough for K at −490 V. It sits on the slot like the 6N137 (side 1 pads on the ground side, side 2 on the K side). Side 2 then gets **no** GND-side pour or tracks within 1.5 mm (HVN rule).
  - Pins: 1 VCC1, 2 SDA1, 3 SCL1, 4 GND1 | 5 GND2, 6 SCL2, 7 SDA2, 8 VCC2.
  - Side 1: VCC1 = +3V3 from the controller via the new header, 100 nF to GND. No pull-ups here: the controller already has 4.7k on SDA/SCL (its R5, R6).
  - Side 2: VCC2 = V5K, 100 nF to K, 4.7k pull-ups to V5K on SDA_K and SCL_K.
- **New header (J6 on tube-board, J7 on tube-board-74a)**, 1×4 2.54 mm, the same pin order as the controller's J3: 1 GND, 2 +3V3, 3 SDA, 4 SCL. A 4-wire Dupont cable from the controller's J3 (it still takes a DS3231 module or a light sensor in parallel). On the ground side, near J2.
  - Without the cable: side 1 unpowered, side 2's pull-ups keep the bus idle, and the DAC keeps its stored value (below).

### 2. DAC at cathode potential

- **MCP4725A0T-E/CH** (Microchip, SOT-23-6, LCSC C144198, about $0.95). 12 bit, VDD = V5K, so its output is 0 to V5K (ratiometric: Q3's collector sits at nearly V5K too, so V5K's tolerance cancels out). I2C address **0x60** (A0 to K). No conflict with a DS3231 (0x68).
  - Pins: 1 VOUT, 2 VSS (K), 3 VDD (V5K), 4 SDA, 5 SCL, 6 A0 (K). 100 nF + 1 µF on VDD to K.
  - Its own EEPROM holds the value it powers up with, so the tube comes up at the stored brightness before the controller talks to it, or with no cable at all. The firmware writes the EEPROM only when the setting changes (endurance about 1 million writes).
  - VOUT → 1k → node BRT_B (Q14's base), 100 nF from BRT_B to K: holds the base steady against Q3's switching edges and slows a value change to about 0.1 ms (harmless for brightness).

### 3. Current source instead of the resistor pull-up

```
V5K ──Q3 (MMBTA92, switch, as today: 6N137 → R25 → base)
        │ Q3C
       R26 7.5k   (was 18k)
        │
       RV1 10k trimmer, as a rheostat (wiper to one end)   (was 200k)
        │ QS_E
        └─ Q14 emitter   Q14 = MMBTA92 (new, 300 V PNP)
           Q14 base  ← BRT_B (DAC via 1k, 100 nF to K)
           Q14 collector → DRV ── R27 + R28 (200k) ── G_NEG
```

With the beam on (Q3 saturated, Q3C ≈ 4.8 V), Q14 is a current source:

- I = (4.8 V − 0.65 V − V_DAC) / (R26 + RV1) = I_max × (1 − V_DAC / 4.15 V)
- DRV = G_NEG + I × 200k = −120 V + I × 200k (relative to K)

| RV1 | I_max (DAC at 0 V) | Brightest grid (DG7-32) |
| --- | --- | --- |
| 0 | 0.553 mA | −9 V (−3 V with the 120 V zener 5 % low) |
| 5k | 0.332 mA | −54 V |
| 10k | 0.237 mA | −73 V (dark) |

- **RV1 sets the maximum**, the DAC takes a fraction of it away: V_DAC = 0 V gives the trimmer's maximum, V_DAC ≥ 4.15 V gives zero current (grid at −120 V, dark). Usable codes: 0 to about 3470 (4.15 V of 4.9 V).
- The grid can't go above 0 V: with RV1 at 0 and the DAC at 0 V the current is limited by R26 alone. On top of that, Q4's base-collector junction clamps DRV at about +0.6 V above K.
- Beam off (Q3 off): Q14's emitter has no supply, no current; DRV falls to G_NEG through the 200k as today (~1.3 µs). The on edge stays fast (Q3 switches, Q14 sources 0.2 to 0.55 mA into DRV's ~15 pF).
- Q14: up to ~125 V collector-emitter, at most ~20 mW. Q3 now sees only 5 V.
- BOM: RV1 becomes Bourns 3296W-1-103LF (10k). R26 becomes 7.5k (0603). New: Q14 MMBTA92 (C20069146, already on the board), U9 ISO1640BDR, U10 MCP4725A0T-E/CH, J6 header, 4.7k ×2, 1k, 100 nF ×4, 1 µF. Check the next free reference numbers in `design.py` (the deflection blocks use `nr()` and C70/C80).

### Failure cases

| Fault | Beam |
| --- | --- |
| DAC output at 0 V (dead, unpowered, power-down mode pulls it to K) | the trimmer's maximum, as today |
| DAC output stuck high | dark |
| Cable unplugged, controller off or old firmware | the DAC's stored value, at most the trimmer's maximum |
| Wrong value from the firmware | anywhere from dark to the trimmer's maximum |
| No BLANK signal | dark, as today (Q3 off) |

A spot standing still is a separate risk; the circle generator's spot killer covers it as before.

### DG7-74A board

The same circuit. Today R26 10k + 200k give −1.0 to −59 V; its cut-off is only −31 to −44 V. With R26 7.5k the brightest is −9 V as on the DG7-32 board; −9 V is still far from its cut-off, but dimmer than today's −1 V. If that turns out too dim, 7.15k gives about −5 V (−0.7 V with the zener 5 % low; Q4 clamps at +0.6 V anyway). RV1 10k: at 10k, −73 V, dark.

## On the Mac, step by step

1. `tube-board/tools/design.py`: the parts above (cathode-side group and the interface group for J6), the BOM entries in `JLC` / `BY_REF`, the docstring's blanking paragraph (the formula and the range), `ORDER_EXTRAS`: a 4-wire Dupont cable J3 → J6.
2. `tube-board/tools/placement.py`:
   - New K-side nets to `HVN`: `SDA_K`, `SCL_K`, `BRT_DAC`, `BRT_B`, `QS_E` (and whatever the trimmer's ends are called). `Q3C` and `BRT` are there already.
   - U9 across `SLOT` like U6 (the slot may need to run a little further); J6 on the ground side next to J2; U10, Q14 and the passives near Q3 / R26 / RV1.
   - If it doesn't fit, the board may get wider (CLAUDE.md allows it; then update its stand-in in the case).
3. Pipeline from the repo root (see [../README.md](../README.md)): schematic, check, `gen_pcb.py --force`, placement picture, route, fab, order list, pictures, system model.
4. The same for `tube-board-74a`, then the README of each board (the Blanking row, a "Brightness over I2C" section) and [../V0.2.md](../V0.2.md) if it lists the tube boards.
5. Firmware (`firmware/controller`):
   - I2C1 on GP14 (SDA) / GP15 (SCL), 100 kHz (the ISO1640 goes to 1.7 MHz, the cable is the limit).
   - MCP4725 fast write: 2 bytes, `0x0H 0xLL` (12-bit code). DAC and EEPROM: `0x60 H L` with the code left-aligned (`code >> 4`, `(code & 15) << 4`); wait for RDY (about 25 ms) before the next EEPROM write.
   - A BRIGHTNESS setting in the menu (in `settings.c`), written at boot and on change; the EEPROM only when the menu closes. If nothing answers at 0x60 (scope instead of the tube board), hide the setting.
   - Mapping: percentage → code, roughly code = 3470 × (1 − b), then a table measured on the tube (brightness isn't linear in the grid voltage).
   - Later: a light sensor on the same bus for night dimming.
6. Simulator: optional, a global brightness factor for the beam in `pico.html` from a field in the viewer stream.
7. Bring-up: RV1 to its middle, DAC code 3470 (dark) via `make monitor`, then step it down; set RV1 for the brightest picture you want with the DAC at 0.
