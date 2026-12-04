# Order list: power

Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.

**JLCPCB** makes the board and places 37 parts: upload `power-gerbers.zip`, `power-bom.csv` and `power-cpl.csv` from this folder. Everything below is ordered separately.

## Hand-fitted parts on the board

| Qty | Part / order number | Refs | What for |
| --- | --- | --- | --- |
| 1 | 2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch) | J3 | Power switch |
| 1 | JST B5B-XH-A ([LCSC C157991](https://www.lcsc.com/product-detail/C157991.html)) | J2 | To circle generator |

## Also needed

| Qty | Part | Order number / note | What for |
| --- | --- | --- | --- |
| 2 | JST XH housing, 5-pin | JST XHP-5 | Power cable J2 to the circle generator's J1 |
| 10 | JST XH crimp contact | JST SXH-001T-P0.6 (needs a crimp tool; or buy a ready-made 5-pin XH cable) | Power cable, with 5 stranded wires, 0.2–0.3 mm² |
| 1 | USB-C cable |  | 5 V in |
| 1 | USB-C PD charger, 2 ports | one port 5 V for this board, one 15 V for the tube board (≥ 30 W per port) | Supply for both boards |

Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).
