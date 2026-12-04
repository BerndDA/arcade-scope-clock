# Order list: circle-generator

Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.

**JLCPCB** makes the board and places 87 parts: upload `circle-generator-gerbers.zip`, `circle-generator-bom.csv` and `circle-generator-cpl.csv` from this folder. Everything below is ordered separately.

## Hand-fitted parts on the board

| Qty | Part / order number | Refs | What for |
| --- | --- | --- | --- |
| 1 | JST B5B-XH-A ([LCSC C157991](https://www.lcsc.com/product-detail/C157991.html)) | J1 | Power in |
| 2 | Bourns 3296W-1-203LF ([LCSC C34845](https://www.lcsc.com/product-detail/C34845.html)) | RV1, RV2 | 20k 25-turn |
| 3 | Amphenol B6252HB-NPP3G-50 ([LCSC C22457552](https://www.lcsc.com/product-detail/C22457552.html)) | J3, J4, J5 | X, Y, Z |
| 1 | 1x3 pin header 2.54 + jumper | JP1 | Z polarity |
| 1 | 2x10 box header 2.54 ([LCSC C160781](https://www.lcsc.com/product-detail/C160781.html)) | J2 | From controller |
| 1 | 2x5 box header 2.54 ([LCSC C5665](https://www.lcsc.com/product-detail/C5665.html)) | J6 | Display (scope / tube board) |

## Also needed

| Qty | Part | Order number / note | What for |
| --- | --- | --- | --- |
| 2 | IDC socket 2×5, 2.54 mm, for 1.27 mm ribbon |  | Ribbon J6 to the tube board's J2 |
| ~15 cm | Flat ribbon cable, 10-way, 1.27 mm |  | Ribbon J6 to the tube board's J2 |
| 3 | BNC–BNC cable | only with an oscilloscope as the display | X, Y, Z to the scope |

Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).
