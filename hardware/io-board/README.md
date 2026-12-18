# I/O board

**Status: first draft.** The circuit and a placement are in [tools/design.py](tools/design.py) and [tools/placement.py](tools/placement.py). Nothing has been generated yet: schematic, PCB, routing and fab files come from the [pipeline](../README.md#pipeline) on the Mac. Before that, see [To do before ordering](#to-do-before-ordering).

A small board on the controller's I2C header (J3), so the built controller doesn't change. It does these things:

- switches the **tube board** on and off from software,
- switches the **SID board's** 5 V,
- sets the **speaker's volume**: a DS1882 audio potentiometer (1 dB steps, no clicks) in place of the SID board's trimmer RV1.

It also passes the I2C bus on to three breakouts: an RTC, a light sensor (night dimming) and a temperature sensor (inside the case). They're cheap modules on Dupont cables, so the board needs no special parts for them and the light sensor can sit at a window in the case wherever the board ends up.

The speaker needs no switch here. The SID board already shuts its amplifier down with AMP_EN (bit 14 of its 595 chain), so muting the speaker for the line out is a firmware setting.

## What's on the board

| Block | Parts | Notes |
| --- | --- | --- |
| I2C in and on | J1 in; J2, J9, J10 on (1×4, 2.54 mm) | The controller J3's pin order: 1 GND, 2 +3V3, 3 SDA, 4 SCL. J2 for the RTC breakout, J9 for the light sensor, J10 for the temperature sensor (see [Extensions](#extensions)); any of them later for the tube board's brightness. No pull-ups on this board: the controller's 4.7k and the breakouts' own |
| I/O expander | PCA9536 (0x41) | IO0 = TUBE_ON, IO1 = SID_ON; IO2, IO3 spare on J4 |
| Tube board on/off | TLP241A photo relay K1, J3 (JST XH 2-pin) | K1's contact goes in series with the tube board's +15 V, through its J5. TUBE_ON high: 5 mA in K1's LED, contact closed. R1 100k holds TUBE_ON low after power-up: the tube board stays off until the firmware switches it on. JP1 (solder jumper) closed: always on |
| Volume | DS1882 (0x28), J5 (1×3) | Dual audio log pot, 45k, 63 steps of 1 dB plus mute, zero-crossing detection (a step waits for the signal's zero, at most 50 ms: no click). Pot 0 replaces the SID board's RV1, so no change to the SID board; pot 1 unused. The audio goes straight through, DC-coupled: the pot runs on +5 V and −5 V, so the SID board's audio, which swings around 0 V, fits |
| SID board on/off | AO3401A P-MOSFET Q2, 2N7002 driver Q1 | Switches the +5 V to J7. SID_ON high: on (soft start, ~1 ms). R7 100k holds it low after power-up: the SID board stays off until the firmware switches it on. JP2 (solder jumper) closed: always on. Muted with AMP_EN the SID board still draws ~0.25 A; off, nothing. Only with the SID board's JP4 on 1–2 |
| 5 V, −5 V | J6 (JST XH 3-pin), J7 (JST XH 2-pin), L79L05 | +5 V and −15 V from the power board; J7 passes the +5 V on to the SID board (up to ~0.5 A), so the power board needs one tap for both; −5 V from the 79L05 (linear: nothing switches on this board). The circle generator's power cable stays direct, so the clock's main current doesn't pass this board |
| I2C 5 V for extensions | J8, J11, J12 (1×4: GND, +5V, SDA5, SCL5, all three the same) | The PCA9306's 5 V side and the unswitched +5 V from J6: for 5 V parts (displays, older sensors) without a level shifter of their own. 3.3 V parts go on J2, J9, J10. For the current available, see below |
| I2C 3.3 ↔ 5 V | PCA9306 | The DS1882 needs 4 V for a logic high at 5 V; the bus is 3.3 V. Without the 5 V, the rest of the bus works on |

Power: the Pico's 3.3 V through the I2C cable, a few mA; +5 V and −15 V from the power board on J6: a few mA for the volume part, plus the SID board's up to 0.5 A passed on through J7.

## Extensions

- **3.3 V parts:** J2, J9, J10 (GND, +3V3, SDA, SCL), the bus as it comes from the controller, one breakout each.
- **RTC on J2:** a DS3231 breakout (ZS-042 and similar) runs on 3.3 V. With a CR2032 in it, remove its charging resistor or diode: that circuit is meant for a rechargeable LIR2032.
- **Light sensor on J9:** a BH1750 (0x23) or VEML7700 (0x10) breakout, behind a small hole or window in the case, facing the room, away from the tube's glow.
- **Temperature sensor on J10:** an AHT20 (0x38), SHT31 (0x44) or BME280 (0x76) breakout, inside the case, away from the power board and K1.
- **Pull-ups:** most breakouts bring their own (4.7k or 10k). With three of them and the controller's 4.7k the bus is at about 1.5k: 2.2 mA at 3.3 V, within I2C's 3 mA. With more modules, remove the pull-ups from some.
- **Power** for all of them from the Pico's 3.3 V: keep it to a few tens of mA.
- **5 V parts:** J8, J11, J12 (GND, +5V, SDA5, SCL5), one module each, through the PCA9306, with 4.7k pull-ups to 5 V already on the board (modules with their own pull-ups add to them: as on the 3.3 V side, keep the total above ~1.7k, 3 mA at 5 V). It works only with J6 connected.
- **Current on +5 V:** whatever the power board's fuse leaves. With the eFuse of a power board 0.2 at ~2 A, about 0.7 A while the clock and the SID board are at their peak (≈ 1.2 A). With today's 1.1 A polyfuse, next to nothing while the SID plays loud. More current also costs voltage on the USB-C cable, and the 6581 needs at least 4.75 V: measure at the SID board's J2. Give heavy loads (fans, LED strips) their own supply.
- **Addresses:** pick ones not in the table below.

## I2C addresses

| Address | Part | Where |
| --- | --- | --- |
| 0x10 or 0x23 | VEML7700 or BH1750, light | breakout on J9 |
| 0x28 | DS1882, volume | this board |
| 0x41 | PCA9536, I/O | this board |
| 0x38, 0x44 or 0x76 | AHT20, SHT31 or BME280, temperature | breakout on J10 |
| 0x60 | MCP4725, brightness | tube board, planned ([i2c-brightness.md](../tube-board/i2c-brightness.md)) |
| 0x68 | DS3231, clock (its EEPROM at 0x57) | RTC breakout on J2 (optional) |

## Wiring

- **Controller J3 → J1:** 4-wire Dupont cable, pin 1 to pin 1.
- **J2, J9, J10 → breakouts:** 4-wire Dupont cables. The breakouts' own pin orders differ: match GND, VCC (3.3 V), SDA, SCL by name.
- **J3 → tube board J5:** two wires, where J5's jumper sits today. In the case, the front switch's tube pole stays in series, so the switch is still the hard off. K1 is isolated from its LED, so it can sit in the + line. A switch in the ground line wouldn't work: the ribbon's ground would bridge it.

- **Power board → J6:** on a power board 0.2, its new 3-pin output, pin for pin ([V0.2.md](../V0.2.md)). On the board as built, three wires to the underside of the power board's J2: pin 1 +5 V → J6.1, pin 2 GND → J6.2, pin 5 −15 V → J6.3. Use 0.5 mm² wire: the SID board's current comes this way too. The circle generator's 5-pin cable stays as it is.
- **J7 → SID board J2:** two wires, pin for pin (1 +5 V, 2 GND), with the SID board's JP4 on 1–2. The SID board's own wires to the power board go away. The 6581 needs at least 4.75 V: keep both cables short (with Q2's ~30 mV, the I/O board and the wires take ~60–80 mV at full volume; measure at the SID board's J2).
- **SID board RV1 → J5:** leave RV1 out and solder a 1×3 pin header into its holes. Three wires, twisted, pin for pin: 1 AUDIO, 2 VOL (the wiper), 3 GND. Check RV1's pin order on the SID board before the first power-on.

## Firmware (controller, later)

- I2C1 on GP14/GP15.
- **Tube on:** at startup write `0x03 = 0x0C` (IO0 and IO1 outputs), then set IO0 (`0x01`, bit 0: TUBE_ON) high. Wait for the heater before the picture: 20–60 s, to be measured.
- **Tube off:** blank first, then IO0 low.
- **SID board on:** IO1 high (output port `0x01`, bit 1; configuration `0x03 = 0x0C`, IO0 and IO1 outputs), wait ~20 ms, then start the SID bus (PHI2, the 595s' OE#). **Off:** AMP_EN low, stop PHI2, OE# high (the board's pull-downs hold the 595 outputs low), then IO1 low. Never drive the 595 outputs into an unpowered SID.
- **Light:** the breakout on J9, found by its address (BH1750 0x23 or VEML7700 0x10), set for dark rooms. Maps to the brightness once the tube board has its DAC.
- **Temperature:** the breakout on J10, found by its address (AHT20 0x38, SHT31 0x44, BME280 0x76). A warning above a limit; maybe switch the tube off.
- **Volume:** DS1882 at 0x28. Once: configuration `0x86` (volatile wipers, zero-crossing on, 63 positions + mute; the factory's `0x87` has 33 positions). The wipers then start muted at power-up: no pop, no EEPROM wear; the volume lives in the clock's settings and is written at boot. Pot 0: `0x00 | position` (0 = 0 dB, 1 dB per step, 62 = −62 dB, 63 = mute). The pot's own resistance takes up to ~2 dB more off in the middle positions (it drives the SID board's 47k); a small table can take that up. The SID tunes set the SID's own volume register themselves, so this is the only volume control the clock has.
- **Clock:** an RTC breakout on J2 (a DS3231 module). At boot, read it and show the time until NTP answers; after each NTP sync, write it back.
- If a part doesn't answer, hide its setting.

## Place in the case

Not decided yet. It needs:

- a place on a wall or the floor (the light sensor is a breakout on a cable: it goes to a window of its own, about 5 mm);
- standoff space behind it (the board is 72 × 36 mm; about 10 mm above it for headers and connectors);
- cable reach to the controller's J3, the tube board's J5, the SID board's RV1 and the power board's J2.

After that, add a stand-in in [../../case/](../../case/README.md).

## To do before ordering

1. **Pinouts:** check the new symbols in [../lib/gen_lib.py](../lib/gen_lib.py) against the datasheets (PCA9536, TLP241A). They're from memory. The DS1882 and PCA9306 symbols are from their datasheets; the L79L05 is KiCad's (the same pinout as the circle generator's L79L12).
2. **K1 footprint:** the TLP241A(TP1,F) is the SMD lead form. Check that `Package_DIP:SMDIP-4_W9.53mm` matches its land pattern.
3. **DS1882:** JLC had only 4 DS1882Z-050+ (C7458313) in stock: order early, or for hand soldering. Check RV1's pin order on the SID board (1 AUDIO, 2 wiper, 3 GND) and the PCA9306's footprint (`VSSOP-8_2.3x2mm_P0.5mm`, the DCU package).
4. **Pipeline:** schematic, check, PCB, placement picture, route, fab, order list, pictures. Add the board to `render_system.sh` and to the [list of boards](../README.md#boards).
