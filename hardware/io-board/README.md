# I/O board

**Status: first draft.** The circuit and a placement are in [tools/design.py](tools/design.py) and [tools/placement.py](tools/placement.py). Nothing has been generated yet: schematic, PCB, routing and fab files come from the [pipeline](../README.md#pipeline) on the Mac. Before that, see [To do before ordering](#to-do-before-ordering).

A small board on the controller's I2C header (J3), so the built controller doesn't change. It does three things:

- switches the **tube board** on and off from software,
- measures the **room's light**, for night dimming,
- measures the **temperature inside the case**,
- keeps the **time through a power cut**: an RTC with a CR2032, so the clock shows the time at once instead of "--:--" until Wi-Fi is back.

The speaker needs no switch here. The SID board already shuts its amplifier down with AMP_EN (bit 14 of its 595 chain), so muting the speaker for the line out is a firmware setting.

## What's on the board

| Block | Parts | Notes |
| --- | --- | --- |
| I2C in and on | J1, J2 (1×4, 2.54 mm) | The controller J3's pin order: 1 GND, 2 +3V3, 3 SDA, 4 SCL. J2 passes the bus on (later the tube board's brightness). No pull-ups: the controller's 4.7k are the bus's |
| I/O expander | PCA9536 (0x41) | IO0 = TUBE_ON; IO1–IO3 spare on J4 |
| Tube board on/off | TLP241A photo relay K1, J3 (JST XH 2-pin) | K1's contact goes in series with the tube board's +15 V, through its J5. TUBE_ON high: 5 mA in K1's LED, contact closed. R1 100k holds TUBE_ON low after power-up: the tube board stays off until the firmware switches it on. JP1 (solder jumper) closed: always on |
| Light | VEML7700 (0x10) | Looks up: the board's top faces a hole or window in the case |
| Temperature | TMP102 (0x48) | Inside the case, at the end away from K1 |
| Clock | MCP7940N (0x6F), 32.768 kHz crystal, CR2032 (BT1, underside) | Switches to the cell by itself once the firmware sets VBATEN. About 1 µA from the cell, so it lasts beyond its shelf life. Crystal ±20 ppm (under 2 s a day); the firmware trims it against NTP (OSCTRIM). A DS3231 would be ±2 ppm, but it costs about $8 and wasn't in JLC's stock |

Power: the Pico's 3.3 V through the I2C cable, a few mA.

## I2C addresses

| Address | Part | Where |
| --- | --- | --- |
| 0x10 | VEML7700, light | this board |
| 0x41 | PCA9536, I/O | this board |
| 0x48 | TMP102, temperature | this board |
| 0x60 | MCP4725, brightness | tube board, planned ([i2c-brightness.md](../tube-board/i2c-brightness.md)) |
| 0x6F | MCP7940N, clock | this board |

## Wiring

- **Controller J3 → J1:** 4-wire Dupont cable, pin 1 to pin 1.
- **J3 → tube board J5:** two wires, where J5's jumper sits today. In the case, the front switch's tube pole stays in series, so the switch is still the hard off. K1 is isolated from its LED, so it can sit in the + line. A switch in the ground line wouldn't work: the ribbon's ground would bridge it.

## Firmware (controller, later)

- I2C1 on GP14/GP15.
- **Tube on:** at startup write `0x03 = 0x0E` (IO0 output), then `0x01 = 0x01` (TUBE_ON high). Wait for the heater before the picture: 20–60 s, to be measured.
- **Tube off:** blank first, then `0x01 = 0x00`.
- **Light:** VEML7700, ALS register, gain and integration time for dark rooms. Maps to the brightness once the tube board has its DAC.
- **Temperature:** TMP102, register 0, 12 bits at 0.0625 °C. A warning above a limit; maybe switch the tube off.
- **Clock:** at boot, read the MCP7940N (BCD registers 0x00–0x06) and show the time until NTP answers. After each NTP sync, write it back, with ST (0x00 bit 7, the oscillator) and VBATEN (0x03 bit 3) set; without VBATEN the time is lost in a power cut. Then compare the RTC's drift with NTP over a day and set OSCTRIM (0x08). If the cell ran down, the PWRFAIL flag (0x03 bit 4) says so: show "--:--" as today.
- If a part doesn't answer, hide its setting.

## Place in the case

Not decided yet. It needs:

- a place on a wall or the top plate, with a hole or window of about 5 mm in front of U2;
- standoff space behind it (the board is 50 × 38 mm; about 10 mm above it for headers and connectors, and the CR2032 holder, about 4 mm, below it);
- cable reach to the controller's J3 and the tube board's J5.

After that, add a stand-in in [../../case/](../../case/README.md).

## To do before ordering

1. **VEML7700 footprint:** `ScopeClock:Vishay_VEML7700` doesn't exist yet. Draw it in `hardware/lib/ScopeClock.pretty/` from the datasheet's land pattern.
2. **Pinouts:** check the five new symbols in [../lib/gen_lib.py](../lib/gen_lib.py) against the datasheets (PCA9536, VEML7700, TMP102, TLP241A, MCP7940N). They're from memory.
3. **K1 footprint:** the TLP241A(TP1,F) is the SMD lead form. Check that `Package_DIP:SMDIP-4_W9.53mm` matches its land pattern.
4. **MCP7940N and the CR2032 holder:** the MCP7940N-I/SN wasn't in JLC's stock: order it for hand soldering, or through JLC's global sourcing. Check that KiCad has `Battery:BatteryHolder_Keystone_3034_1x20mm`, and that the 12 pF (C38523) is still a C0G basic part.
5. **Pipeline:** schematic, check, PCB, placement picture, route, fab, order list, pictures. Add the board to `render_system.sh` and to the [list of boards](../README.md#boards).
