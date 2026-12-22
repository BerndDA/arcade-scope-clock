# Order list: io-board

Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.

**JLCPCB** makes the board and places 29 parts: upload `io-board-gerbers.zip`, `io-board-bom.csv` and `io-board-cpl.csv` from this folder. Everything below is ordered separately.

## Hand-fitted parts on the board

| Qty | Part / order number | Refs | What for |
| --- | --- | --- | --- |
| 4 | 2.54 mm pin header 1x04 | J1, J2, J9, J10 | I2C from controller J3, I2C on (RTC breakout), I2C on (light breakout), I2C on (temperature breakout) |
| 3 | JST B2B-XH-A ([LCSC C158012](https://www.lcsc.com/product-detail/C158012.html)) | J3, J6, J7 | To tube board J5 (15 V), +5 V from the power board, +5 V on to the SID board's J2 |
| 4 | 2.54 mm pin header 1x04 (only if used) | J4, J8, J11, J12 | Spare I/O, I2C 5 V and +5 V for extensions |
| 1 | 2.54 mm pin header 1x03 | J5 | To SID board RV1 (1 AUDIO 2 VOL 3 GND) |

## Also needed

| Qty | Part | Order number / note | What for |
| --- | --- | --- | --- |
| 1 | Dupont cable, 4 wires, female-female, ~30 cm |  | Controller J3 to J1 |
| 1 | JST XH housing, 2-pin | JST XHP-2 | J3 to the tube board's J5 |
| 2 | JST XH crimp contact | JST SXH-001T-P0.6 | J3's cable |
| 1 | Dupont housing 2-pin with 2 contacts |  | On the tube board's J5, instead of its jumper |
| ~40 cm | Stranded wire, 0.25 mm², two colours |  | J3 to the tube board's J5 (15 V, 0.5 A), pin for pin: 1 IN, 2 OUT |
| 4 | M3 nylon standoff and screws |  | Mounting |
| 3 | Dupont cable, 4 wires, female-female |  | J2, J9, J10 to the RTC, light and temperature breakouts |
| 1 | RTC breakout, DS3231 (ZS-042 or similar) | with a CR2032: remove its charging resistor or diode | J2 |
| 1 | Light sensor breakout, BH1750 or VEML7700 |  | J9; behind a small window in the case |
| 1 | Temperature breakout, AHT20, SHT31 or BME280 | an SHT31 on 0x45 (its ADDR pad): 0x44 is the PT2259 | J10; inside the case |
| 1 | 2.54 mm pin header 1x03 |  | In the SID board's RV1 holes, instead of the trimmer |
| 1 | Dupont cable, 3 wires, female-female, twisted, ~30 cm |  | SID board RV1 to J5 |
| 1 | JST XH housing, 2-pin, 2 contacts | JST XHP-2 | J6's cable |
| ~30 cm | Stranded wire, 0.5 mm², red and black |  | +5 V, GND from the underside of the power board's J2 (pins 1, 2) to J6 |
| 1 | JST XH housing, 2-pin, 2 contacts | JST XHP-2 | J7 to the SID board's J2 |
| ~30 cm | Stranded wire, 0.5 mm², red and black |  | J7 to the SID board's J2 (+5 V, GND) |

Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).
