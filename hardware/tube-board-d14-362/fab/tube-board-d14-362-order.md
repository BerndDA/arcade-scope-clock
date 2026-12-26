# Order list: tube-board-d14-362

Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.

**JLCPCB** makes the board and places 279 parts: upload `tube-board-d14-362-gerbers.zip`, `tube-board-d14-362-bom.csv` and `tube-board-d14-362-cpl.csv` from this folder. Everything below is ordered separately.

## Hand-fitted parts on the board

| Qty | Part / order number | Refs | What for |
| --- | --- | --- | --- |
| 1 | 2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch) | J5 | Power switch |
| 1 | 2x5 box header 2.54 ([LCSC C5665](https://www.lcsc.com/product-detail/C5665.html)) | J2 | From circle generator J6 |
| 1 | JST B4P-VH (3.96 mm, 4-pin) | J3 | Tube: g1, k, h, h |
| 1 | Solder pad for the focus HV wire (the wire is on the order list) | J6 | Tube: focus (HV wire) |
| 1 | JST B6B-XH-A (2.5 mm, 6-pin) | J4 | Tube: y2, y1, g2+g4, g5, x1, x2 |
| 1 | Bourns 3296W-1-202LF | RV7 | 2k rotation |
| 1 | 2.54 mm pin header 1x02 | J8 | Tube: rotation coil |
| 1 | Würth 7687480121, WE-TI HV, 120 uH 2.7 A 400 V radial (DigiKey 732-7687480121-ND) | L1 | 120uH 400V |
| 2 | EGS2GM4R7F12OT, 4.7 uF 400 V radial ([LCSC C112470](https://www.lcsc.com/product-detail/C112470.html)) | C10, C12 | 4.7uF 400V |
| 1 | RDER73A104K5E1H03A, 100 nF 1 kV X7R, 5 mm ([LCSC C1620052](https://www.lcsc.com/product-detail/C1620052.html)) | C11 | 100nF 1kV |
| 2 | Bourns 3296W-1-503LF | RV6, RV1 | 50k astigmatism, 50k max brightness |
| 1 | Bourns 3296W-1-104LF | RV3 | 100k geometry |
| 1 | Bourns 3296W-1-105LF | RV2 | 1M focus |
| 1 | Murata MGJ6D121505SC, 9-18 V -> 15 + 5 V 0.3 A, 3 kVDC continuous isolation | PS1 | MGJ6D121505SC |
| 1 | 2.54 mm pin header 1x04 (a 4-wire Dupont cable from the controller's J3) | J7 | I2C from controller J3 |
| 2 | Bourns 3296W-1-103LF | RV4, RV5 | 10k X centre, 10k Y centre |

## Also needed

| Qty | Part | Order number / note | What for |
| --- | --- | --- | --- |
| 1 | CRT Philips D14-362GH (or GY; /93: with a graticule inside) |  | The display. Its rotation coil and mu-metal shield: keep the donor's |
| 1 | Socket for the base B12-246, Philips 55594 (solder tags) |  | On the tube's base; or the donor's |
| 1 | JST XH housing, 6-pin | JST XHP-6 | Socket wires to J4 (deflection, g2+g4, g5) |
| 6 | JST XH crimp contact | JST SXH-001T-P0.6 | Socket wires to J4 |
| 1 | JST VH housing, 4-pin | JST VHR-4N | Socket wires to J3 (cathode group) |
| 4 | JST VH crimp contact | JST SVH-21T-P1.1 | Socket wires to J3 |
| 5 x ~25 cm | HV wire, silicone, rated >= 3 kV DC, heater pair >= 0.35 mm2 |  | g1, k, h, h and focus (J3, J6): up to 1.75 kV from the deflection wires |
| 6 x ~25 cm | HV wire, silicone or PTFE, rated >= 1 kV |  | Socket to J4 |
| 1 | Insulated (ceramic or plastic) trimming tool |  | RV1 and RV2 sit at up to -1.4 kV |
| 1 | 2.54 mm Dupont housing, 2-pin, with contacts |  | The rotation coil's wires to J8; turned round, the trace turns the other way |
| 1 | USB-C cable |  | 15 V in, from the charger's second port |
| 1 | Dupont cable, 4 wires, female-female, ~30 cm |  | I2C: controller J3 to J7 (brightness) |

Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).
