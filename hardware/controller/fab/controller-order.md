# Order list: controller

Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.

**JLCPCB** makes the board and places 27 parts: upload `controller-gerbers.zip`, `controller-bom.csv` and `controller-cpl.csv` from this folder. Everything below is ordered separately.

## Hand-fitted parts on the board

| Qty | Part / order number | Refs | What for |
| --- | --- | --- | --- |
| 1 | SC1634 | U1 | Pico 2 W |
| 1 | 2x10 box header 2.54 ([LCSC C160781](https://www.lcsc.com/product-detail/C160781.html)) | J1 | To circle generator |
| 2 | Pin header 1×4, 2.54 mm | J2, J3 | Encoder, I2C (optional RTC) |
| 1 | Pin header 2×8, 2.54 mm | J4 | Expansion (free GPIO) |

## Also needed

| Qty | Part | Order number / note | What for |
| --- | --- | --- | --- |
| 2 | Pin header 1×20, 2.54 mm, male | only if the Pico comes without headers fitted | Pico 2 W, soldered flat onto the board |
| 2 | IDC socket 2×10, 2.54 mm, for 1.27 mm ribbon |  | Ribbon to the circle generator's J2 |
| ~15 cm | Flat ribbon cable, 20-way, 1.27 mm |  | Ribbon to the circle generator's J2 |
| 1 | Rotary encoder with push switch | not chosen yet (the case has an M7 hole) | Settings, front panel |
| 1 | Knob for the encoder |  | Front panel |
| 1 | Dupont housing 1×4, 2.54 mm, + 4 crimp contacts, 4 stranded wires |  | Encoder to J2 |

Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).
