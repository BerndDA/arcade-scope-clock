# I/O board

**Status: routed, with fab files, not ordered yet.** The circuit is in [tools/design.py](tools/design.py), the placement in [tools/placement.py](tools/placement.py); the KiCad files, [fab/](fab/) and the pictures come from the [pipeline](../README.md#pipeline). 60 × 32 mm, 2 layers. DRC: no errors, two silkscreen warnings (U1's and K1's reference labels at an edge and an outline). Before ordering, see [To do before ordering](#to-do-before-ordering).

![The board from the top](io-board-top.png)

A small board on the controller's I2C header (J3), so the built controller doesn't change. It does these things:

- switches the **tube board** on and off from software,
- switches the **SID board's** 5 V,
- sets the **speaker's volume**: a PT2259 volume controller (0 to −79 dB in 1 dB steps, mute) in place of the SID board's trimmer RV1.

It also passes the I2C bus on to three breakouts: an RTC, a light sensor (night dimming) and a temperature sensor (inside the case). They're cheap modules on Dupont cables, so the board needs no special parts for them and the light sensor can sit at a window in the case wherever the board ends up.

The speaker needs no switch here. The SID board already shuts its amplifier down with AMP_EN (bit 14 of its 595 chain), so muting the speaker for the line out is a firmware setting.

## What's on the board

| Block | Parts | Notes |
| --- | --- | --- |
| I2C in and on | J1 in; J2, J9, J10 on (1×4, 2.54 mm) | The controller J3's pin order: 1 GND, 2 +3V3, 3 SDA, 4 SCL. J2 for the RTC breakout, J9 for the light sensor, J10 for the temperature sensor (see [Extensions](#extensions)); any of them later for the tube board's brightness. No pull-ups on this board: the controller's 4.7k and the breakouts' own |
| I/O expander | PCA9536 (0x41) | IO0 = TUBE_ON, IO1 = SID_ON; IO2, IO3 spare on J4 |
| Tube board on/off | TLP241A photo relay K1, J3 (JST XH 2-pin) | K1's contact goes in series with the tube board's +15 V, through its J5. TUBE_ON high: 5 mA in K1's LED, contact closed. R1 100k holds TUBE_ON low after power-up: the tube board stays off until the firmware switches it on. JP1 (solder jumper) closed: always on |
| Volume | PT2259-S U5 (0x44), J5 (1×3) | 2-channel volume controller, 0 to −79 dB in 1 dB steps, mute; the left channel replaces the SID board's RV1, so no change to the SID board; the right channel is unused. On +5 V alone through an RC filter (R11 100 Ω, C11 100 µF, C13), so its inputs and outputs sit at half the supply: the audio goes in through C8 (10 µF) and R10 (2k, the datasheet's input resistor) and out through C9 (10 µF). No zero-crossing detection: a step while sound plays can click a little |
| SID board on/off | AO3401A P-MOSFET Q2, 2N7002 driver Q1 | Switches the +5 V to J7. SID_ON high: on (soft start, ~1 ms). R7 100k holds it low after power-up: the SID board stays off until the firmware switches it on. JP2 (solder jumper) closed: always on. Muted with AMP_EN the SID board still draws ~0.25 A; off, nothing. Only with the SID board's JP4 on 1–2 |
| 5 V | J6, J7 (JST XH 2-pin each) | +5 V from the power board; J7 passes it on to the SID board (up to ~0.5 A), so the power board needs one tap for both. The circle generator's power cable stays direct, so the clock's main current doesn't pass this board |
| I2C 5 V for extensions | J8, J11, J12 (1×4: GND, +5V, SDA5, SCL5, all three the same) | The PCA9306's 5 V side and the unswitched +5 V from J6: for 5 V parts (displays, older sensors) without a level shifter of their own. 3.3 V parts go on J2, J9, J10. For the current available, see below |
| I2C 3.3 ↔ 5 V | PCA9306 | The PT2259 needs 3.5 V for a logic high; the bus is 3.3 V. Without the 5 V, the rest of the bus works on |

Power: the Pico's 3.3 V through the I2C cable, a few mA; +5 V from the power board on J6: ~3 mA for the PT2259, plus the SID board's up to 0.5 A passed on through J7.

## Extensions

- **3.3 V parts:** J2, J9, J10 (GND, +3V3, SDA, SCL), the bus as it comes from the controller, one breakout each.
- **RTC on J2:** a DS3231 breakout (ZS-042 and similar) runs on 3.3 V. With a CR2032 in it, remove its charging resistor or diode: that circuit is meant for a rechargeable LIR2032.
- **Light sensor on J9:** a BH1750 (0x23) or VEML7700 (0x10) breakout, behind a small hole or window in the case, facing the room, away from the tube's glow.
- **Temperature sensor on J10:** an AHT20 (0x38), SHT31 or BME280 (0x76) breakout. An SHT31 must go to 0x45 (its ADDR pad or pin high): 0x44 is the PT2259. Put it inside the case, away from the power board and K1.
- **Pull-ups:** most breakouts bring their own (4.7k or 10k). With three of them and the controller's 4.7k the bus is at about 1.5k: 2.2 mA at 3.3 V, within I2C's 3 mA. With more modules, remove the pull-ups from some.
- **Power** for all of them from the Pico's 3.3 V: keep it to a few tens of mA.
- **5 V parts:** J8, J11, J12 (GND, +5V, SDA5, SCL5), one module each, through the PCA9306, with 4.7k pull-ups to 5 V already on the board (modules with their own pull-ups add to them: as on the 3.3 V side, keep the total above ~1.7k, 3 mA at 5 V). It works only with J6 connected.
- **Current on +5 V:** whatever the power board's fuse leaves. With the eFuse of a power board 0.2 at ~2 A, about 0.7 A while the clock and the SID board are at their peak (≈ 1.2 A). With today's 1.1 A polyfuse, next to nothing while the SID plays loud. More current also costs voltage on the USB-C cable, and the 6581 needs at least 4.75 V: measure at the SID board's J2. Give heavy loads (fans, LED strips) their own supply.
- **Addresses:** pick ones not in the table below.

## I2C addresses

| Address | Part | Where |
| --- | --- | --- |
| 0x10 or 0x23 | VEML7700 or BH1750, light | breakout on J9 |
| 0x41 | PCA9536, I/O | this board |
| 0x44 | PT2259, volume (5 V side) | this board |
| 0x38, 0x45 or 0x76 | AHT20, SHT31 (at 0x45) or BME280, temperature | breakout on J10 |
| 0x60 | MCP4725, brightness | tube board, planned ([i2c-brightness.md](../tube-board/i2c-brightness.md)) |
| 0x68 | DS3231, clock (its EEPROM at 0x57) | RTC breakout on J2 (optional) |

## Wiring

- **Controller J3 → J1:** 4-wire Dupont cable, pin 1 to pin 1.
- **J2, J9, J10 → breakouts:** 4-wire Dupont cables. The breakouts' own pin orders differ: match GND, VCC (3.3 V), SDA, SCL by name.
- **J3 → tube board J5:** two wires, where J5's jumper sits today. In the case, the front switch's tube pole stays in series, so the switch is still the hard off. K1 is isolated from its LED, so it can sit in the + line. A switch in the ground line wouldn't work: the ribbon's ground would bridge it.

- **Power board → J6:** on a power board 0.2, its new 2-pin output, pin for pin ([V0.2.md](../V0.2.md)). On the board as built, two wires to the underside of the power board's J2: pin 1 +5 V → J6.1, pin 2 GND → J6.2. Use 0.5 mm² wire: the SID board's current comes this way too. The circle generator's 5-pin cable stays as it is.
- **J7 → SID board J2:** two wires, pin for pin (1 +5 V, 2 GND), with the SID board's JP4 on 1–2. The SID board's own wires to the power board go away. The 6581 needs at least 4.75 V: keep both cables short (with Q2's ~30 mV, the I/O board and the wires take ~60–80 mV at full volume; measure at the SID board's J2).
- **SID board RV1 → J5:** leave RV1 out and solder a 1×3 pin header into its holes. Three wires, twisted, pin for pin: 1 AUDIO, 2 VOL (where the wiper was), 3 GND. Check RV1's pin order on the SID board before the first power-on.

## Firmware (controller, later)

- I2C1 on GP14/GP15, at **100 kHz**: the PT2259 allows no more, and it sees the whole bus through the PCA9306.
- **Tube on:** at startup write `0x03 = 0x0C` (IO0 and IO1 outputs), then set IO0 (`0x01`, bit 0: TUBE_ON) high. Wait for the heater before the picture: 20–60 s, to be measured.
- **Tube off:** blank first, then IO0 low.
- **SID board on:** IO1 high (output port `0x01`, bit 1; configuration `0x03 = 0x0C`, IO0 and IO1 outputs), wait ~20 ms, then start the SID bus (PHI2, the 595s' OE#). **Off:** AMP_EN low, stop PHI2, OE# high (the board's pull-downs hold the 595 outputs low), then IO1 low. Never drive the 595 outputs into an unpowered SID.
- **Light:** the breakout on J9, found by its address (BH1750 0x23 or VEML7700 0x10), set for dark rooms. Maps to the brightness once the tube board has its DAC.
- **Temperature:** the breakout on J10, found by its address (AHT20 0x38, SHT31 0x45, BME280 0x76). A warning above a limit; maybe switch the tube off.
- **Volume:** PT2259 at 0x44. Wait 200 ms after power-on, then send `0xF0` (clear the register: it has no defaults), then the volume from the clock's settings. A volume is always two bytes in one transfer, the 10 dB code and then the 1 dB code, both channels: `0xE0 | tens`, `0xD0 | units` (−42 dB: `0xE4 0xD2`); never one of them alone (datasheet). Mute `0x77`, unmute `0x74`. No zero-crossing detection: change the volume in 1 dB steps, or while the clock is silent. Power-up: C9 charges through the SID board's 47k, so keep AMP_EN low for the first second. The SID tunes set the SID's own volume register themselves, so this is the only volume control the clock has.
- **Clock:** an RTC breakout on J2 (a DS3231 module). At boot, read it and show the time until NTP answers; after each NTP sync, write it back.
- If a part doesn't answer, hide its setting.

## Place in the case

Not decided yet. It needs:

- a place on a wall or the floor (the light sensor is a breakout on a cable: it goes to a window of its own, about 5 mm);
- standoff space behind it (the board is 60 × 32 mm; about 10 mm above it for headers and connectors);
- cable reach to the controller's J3, the tube board's J5, the SID board's RV1 and the power board's J2.

After that, add a stand-in in [../../case/](../../case/README.md).

## To do before ordering

1. **K1 footprint:** the TLP241A(TP1,F) is the SMD lead form (LCSC C2152214: "SMD-4P"). Check Toshiba's recommended land pattern against `Package_DIP:SMDIP-4_W9.53mm` and its pinout (1 LED anode, 2 cathode, 3 and 4 the contact, as on other DIP-4 photo relays) in the datasheet: it couldn't be fetched when the board was generated.
2. **RV1's pin order** on the SID board (1 AUDIO, 2 wiper, 3 GND): check before the first power-on.
3. **Audio level:** the PT2259 on ~4.75 V takes about 3 V peak-to-peak (its inputs sit at half the supply). Measure the SID board's AUDIO at full volume; if it's more, make R10 larger (it forms a divider with the PT2259's input).
4. **System model:** once the board's place in the case is decided, add it to `render_system.sh` and a stand-in to the case.

Checked (2026-12-18): the PT2259 against its datasheet (Princeton, V1.2: 1 LIN, 2 LOUT, 3 VSS, 4 SDA, 5 SCL, 6 VDD, 7 ROUT, 8 RIN; address 1000 1000 = 0x44; VIH 3.5 V; 100 kHz). The PCA9536 (1–3 IO0–IO2, 4 GND, 5 IO3, 6 SCL, 7 SDA, 8 VCC), PCA9306 (DCU), AO3401A and 2N7002 (1 G, 2 S, 3 D) match their usual pinouts, but not against a datasheet at hand: a look at each before ordering is cheap.

## Notes from the layout

- **+3V3 is in the Default class** (0.2 mm), not Power: it carries a few mA, and 0.8 mm tracks can't reach the PCA9306's 0.25 mm pads.
- **The 1×4 headers** sit in one row along the bottom edge, pin 1 at the top, 3.65 mm apart so Dupont housings fit side by side: J4 (spare I/O), J1 (in), J2, J9, J10 (3.3 V), J8, J11, J12 (5 V). J3, J6 and J7 (JST) along the top edge, J5 at the bottom right.
- **GND stubs:** U5 pin 3 and U6 pin 1 get a short track to a via before routing (`customize()` in placement.py), as on the controller: otherwise the signal tracks at their neighbouring pins box their piece of the top pour in.
- **JLC rotations:** in JLC's preview K1 and U6 lay a quarter turn off; `JLC_ROTATION` in placement.py corrects their CPL rotation. Check them again in the preview after uploading.
- **U6's own pins** have a 0.127 mm clearance rule (`io-board.kicad_dru`, from `DRU` in placement.py): its 0.5 mm pitch is closer than the Default class's 0.2 mm.

## Connectors as pictures

Seen from the top, drawn from the board file: [J1](io-board-J1.png) (I2C in), [J3](io-board-J3.png) (tube board), [J5](io-board-J5.png) (SID board's RV1), [J6](io-board-J6.png) (+5 V in), [J7](io-board-J7.png) (+5 V to the SID board).
