# I/O board

**Status: first draft.** The circuit and a placement are in [tools/design.py](tools/design.py) and [tools/placement.py](tools/placement.py). Nothing has been generated yet: schematic, PCB, routing and fab files come from the [pipeline](../README.md#pipeline) on the Mac. Before that, see [To do before ordering](#to-do-before-ordering).

A small board on the controller's I2C header (J3), so the built controller doesn't change. It does three things:

- switches the **tube board** on and off from software,
- measures the **room's light**, for night dimming,
- measures the **temperature inside the case**,
- keeps the **time through a power cut**: an RTC with a CR2032, so the clock shows the time at once instead of "--:--" until Wi-Fi is back,
- sets the **speaker's volume**: a DS1882 audio potentiometer (1 dB steps, no clicks) in place of the SID board's trimmer RV1.

The speaker needs no switch here. The SID board already shuts its amplifier down with AMP_EN (bit 14 of its 595 chain), so muting the speaker for the line out is a firmware setting.

## What's on the board

| Block | Parts | Notes |
| --- | --- | --- |
| I2C in and on | J1, J2 (1×4, 2.54 mm) | The controller J3's pin order: 1 GND, 2 +3V3, 3 SDA, 4 SCL. J2 passes the bus on (later the tube board's brightness). No pull-ups: the controller's 4.7k are the bus's |
| I/O expander | PCA9536 (0x41) | IO0 = TUBE_ON, IO1 = SID_ON; IO2, IO3 spare on J4 |
| Tube board on/off | TLP241A photo relay K1, J3 (JST XH 2-pin) | K1's contact goes in series with the tube board's +15 V, through its J5. TUBE_ON high: 5 mA in K1's LED, contact closed. R1 100k holds TUBE_ON low after power-up: the tube board stays off until the firmware switches it on. JP1 (solder jumper) closed: always on |
| Light | VEML7700 (0x10) | Looks up: the board's top faces a hole or window in the case |
| Temperature | TMP102 (0x48) | Inside the case, at the end away from K1 |
| Volume | DS1882 (0x28), J5 (1×3) | Dual audio log pot, 45k, 63 steps of 1 dB plus mute, zero-crossing detection (a step waits for the signal's zero, at most 50 ms: no click). Pot 0 replaces the SID board's RV1, so no change to the SID board; pot 1 unused. The audio goes straight through, DC-coupled: the pot runs on +5 V and −5 V, so the SID board's audio, which swings around 0 V, fits |
| SID board on/off | AO3401A P-MOSFET Q2, 2N7002 driver Q1 | Switches the +5 V to J7. SID_ON high: on (soft start, ~1 ms). R7 100k holds it low after power-up: the SID board stays off until the firmware switches it on. JP2 (solder jumper) closed: always on. Muted with AMP_EN the SID board still draws ~0.25 A; off, nothing. Only with the SID board's JP4 on 1–2 |
| 5 V, −5 V | J6 (JST XH 3-pin), J7 (JST XH 2-pin), L79L05 | +5 V and −15 V from the power board; J7 passes the +5 V on to the SID board (up to ~0.5 A), so the power board needs one tap for both; −5 V from the 79L05 (linear: nothing switches on this board). The circle generator's power cable stays direct, so the clock's main current doesn't pass this board |
| I2C 5 V for extensions | J8 (1×4: GND, +5V, SDA5, SCL5) | The PCA9306's 5 V side and the unswitched +5 V from J6: for 5 V parts (displays, older sensors) without a level shifter of their own. 3.3 V parts go on J2. For the current available, see below |
| I2C 3.3 ↔ 5 V | PCA9306 | The DS1882 needs 4 V for a logic high at 5 V; the bus is 3.3 V. Without the 5 V, the rest of the bus works on |
| Clock | MCP7940N (0x6F), 32.768 kHz crystal, CR2032 (BT1, underside) | Switches to the cell by itself once the firmware sets VBATEN. About 1 µA from the cell, so it lasts beyond its shelf life. Crystal ±20 ppm (under 2 s a day); the firmware trims it against NTP (OSCTRIM). A DS3231 would be ±2 ppm, but it costs about $8 and wasn't in JLC's stock |

Power: the Pico's 3.3 V through the I2C cable, a few mA; +5 V and −15 V from the power board on J6: a few mA for the volume part, plus the SID board's up to 0.5 A passed on through J7.

## Extensions

- **3.3 V parts:** J2 (GND, +3V3, SDA, SCL), the bus as it comes from the controller. Power from the Pico's 3.3 V: keep it to a few tens of mA.
- **5 V parts:** J8 (GND, +5V, SDA5, SCL5), through the PCA9306, with 4.7k pull-ups to 5 V already on the board. It works only with J6 connected.
- **Current on +5 V:** whatever the power board's fuse leaves. With the eFuse of a power board 0.2 at ~2 A, about 0.7 A while the clock and the SID board are at their peak (≈ 1.2 A). With today's 1.1 A polyfuse, next to nothing while the SID plays loud. More current also costs voltage on the USB-C cable, and the 6581 needs at least 4.75 V: measure at the SID board's J2. Give heavy loads (fans, LED strips) their own supply.
- **Addresses:** pick ones not in the table below.

## I2C addresses

| Address | Part | Where |
| --- | --- | --- |
| 0x10 | VEML7700, light | this board |
| 0x28 | DS1882, volume | this board |
| 0x41 | PCA9536, I/O | this board |
| 0x48 | TMP102, temperature | this board |
| 0x60 | MCP4725, brightness | tube board, planned ([i2c-brightness.md](../tube-board/i2c-brightness.md)) |
| 0x6F | MCP7940N, clock | this board |

## Wiring

- **Controller J3 → J1:** 4-wire Dupont cable, pin 1 to pin 1.
- **J3 → tube board J5:** two wires, where J5's jumper sits today. In the case, the front switch's tube pole stays in series, so the switch is still the hard off. K1 is isolated from its LED, so it can sit in the + line. A switch in the ground line wouldn't work: the ribbon's ground would bridge it.

- **Power board → J6:** on a power board 0.2, its new 3-pin output, pin for pin ([V0.2.md](../V0.2.md)). On the board as built, three wires to the underside of the power board's J2: pin 1 +5 V → J6.1, pin 2 GND → J6.2, pin 5 −15 V → J6.3. Use 0.5 mm² wire: the SID board's current comes this way too. The circle generator's 5-pin cable stays as it is.
- **J7 → SID board J2:** two wires, pin for pin (1 +5 V, 2 GND), with the SID board's JP4 on 1–2. The SID board's own wires to the power board go away. The 6581 needs at least 4.75 V: keep both cables short (with Q2's ~30 mV, the I/O board and the wires take ~60–80 mV at full volume; measure at the SID board's J2).
- **SID board RV1 → J5:** leave RV1 out and solder a 1×3 pin header into its holes. Three wires, twisted, pin for pin: 1 AUDIO, 2 VOL (the wiper), 3 GND. Check RV1's pin order on the SID board before the first power-on.

## Firmware (controller, later)

- I2C1 on GP14/GP15.
- **Tube on:** at startup write `0x03 = 0x0C` (IO0 and IO1 outputs), then set IO0 (`0x01`, bit 0: TUBE_ON) high. Wait for the heater before the picture: 20–60 s, to be measured.
- **Tube off:** blank first, then IO0 low.
- **SID board on:** IO1 high (output port `0x01`, bit 1; configuration `0x03 = 0x0C`, IO0 and IO1 outputs), wait ~20 ms, then start the SID bus (PHI2, the 595s' OE#). **Off:** AMP_EN low, stop PHI2, OE# high (the board's pull-downs hold the 595 outputs low), then IO1 low. Never drive the 595 outputs into an unpowered SID.
- **Light:** VEML7700, ALS register, gain and integration time for dark rooms. Maps to the brightness once the tube board has its DAC.
- **Temperature:** TMP102, register 0, 12 bits at 0.0625 °C. A warning above a limit; maybe switch the tube off.
- **Volume:** DS1882 at 0x28. Once: configuration `0x86` (volatile wipers, zero-crossing on, 63 positions + mute; the factory's `0x87` has 33 positions). The wipers then start muted at power-up: no pop, no EEPROM wear; the volume lives in the clock's settings and is written at boot. Pot 0: `0x00 | position` (0 = 0 dB, 1 dB per step, 62 = −62 dB, 63 = mute). The pot's own resistance takes up to ~2 dB more off in the middle positions (it drives the SID board's 47k); a small table can take that up. The SID tunes set the SID's own volume register themselves, so this is the only volume control the clock has.
- **Clock:** at boot, read the MCP7940N (BCD registers 0x00–0x06) and show the time until NTP answers. After each NTP sync, write it back, with ST (0x00 bit 7, the oscillator) and VBATEN (0x03 bit 3) set; without VBATEN the time is lost in a power cut. Then compare the RTC's drift with NTP over a day and set OSCTRIM (0x08). If the cell ran down, the PWRFAIL flag (0x03 bit 4) says so: show "--:--" as today.
- If a part doesn't answer, hide its setting.

## Place in the case

Not decided yet. It needs:

- a place on a wall or the top plate, with a hole or window of about 5 mm in front of U2;
- standoff space behind it (the board is 76 × 38 mm; about 10 mm above it for headers and connectors, and the CR2032 holder, about 4 mm, below it);
- cable reach to the controller's J3, the tube board's J5, the SID board's RV1 and the power board's J2.

After that, add a stand-in in [../../case/](../../case/README.md).

## To do before ordering

1. **VEML7700 footprint:** `ScopeClock:Vishay_VEML7700` doesn't exist yet. Draw it in `hardware/lib/ScopeClock.pretty/` from the datasheet's land pattern.
2. **Pinouts:** check the new symbols in [../lib/gen_lib.py](../lib/gen_lib.py) against the datasheets (PCA9536, VEML7700, TMP102, TLP241A, MCP7940N). They're from memory. The DS1882 and PCA9306 symbols are from their datasheets; the L79L05 is KiCad's (the same pinout as the circle generator's L79L12).
3. **K1 footprint:** the TLP241A(TP1,F) is the SMD lead form. Check that `Package_DIP:SMDIP-4_W9.53mm` matches its land pattern.
4. **MCP7940N and the CR2032 holder:** the MCP7940N-I/SN wasn't in JLC's stock: order it for hand soldering, or through JLC's global sourcing. Check that KiCad has `Battery:BatteryHolder_Keystone_3034_1x20mm`, and that the 12 pF (C38523) is still a C0G basic part.
5. **DS1882:** JLC had only 4 DS1882Z-050+ (C7458313) in stock: order early, or for hand soldering. Check RV1's pin order on the SID board (1 AUDIO, 2 wiper, 3 GND) and the PCA9306's footprint (`VSSOP-8_2.3x2mm_P0.5mm`, the DCU package).
6. **Pipeline:** schematic, check, PCB, placement picture, route, fab, order list, pictures. Add the board to `render_system.sh` and to the [list of boards](../README.md#boards).
