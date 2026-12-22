# Order list: tube-board-74a

Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.

**JLCPCB** makes the board and places 188 parts: upload `tube-board-74a-gerbers.zip`, `tube-board-74a-bom.csv` and `tube-board-74a-cpl.csv` from this folder. Everything below is ordered separately.

## Hand-fitted parts on the board

| Qty | Part / order number | Refs | What for |
| --- | --- | --- | --- |
| 1 | 2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch) | J5 | Power switch |
| 1 | 2x5 box header 2.54 ([LCSC C5665](https://www.lcsc.com/product-detail/C5665.html)) | J2 | From circle generator J6 |
| 1 | JST B5P-VH (3.96 mm, 5-pin) | J3 | Tube: g1, k, h, h/k, g3 |
| 1 | JST B5B-XH-A ([LCSC C157991](https://www.lcsc.com/product-detail/C157991.html)) | J4 | Tube: D3, D4, a1, D1, D2 |
| 1 | Solder pad for the a2 HV wire (the wire is on the order list) | J6 | Tube: a2 (HV wire) |
| 1 | Würth 7687480121, WE-TI HV, 120 uH 2.7 A 400 V radial (DigiKey 732-7687480121-ND). Approved alternative: Fastron 07HVP-121K-51, 120 uH 1.45 A 400 V, same 5 mm pitch (Reichelt) | L1 | 120uH 400V |
| 1 | EGS2GM4R7F12OT, 4.7 uF 400 V radial ([LCSC C112470](https://www.lcsc.com/product-detail/C112470.html)) | C10 | 4.7uF 400V |
| 10 | RDER73A104K5E1H03A, 100 nF 1 kV X7R, 5 mm ([LCSC C1620052](https://www.lcsc.com/product-detail/C1620052.html)) | C11, C12, C13, C14, C15, C16, C17, C18, C19, C20 | 100nF 1kV |
| 1 | EVISUN B1509S-3WR2, 15 V -> 9 V 3 W isolated, SIP ([LCSC C22388247](https://www.lcsc.com/product-detail/C22388247.html)) | PS1 | B1509S-3WR2 |
| 1 | Bourns 3296W-1-105LF | RV2 | 1M focus |
| 1 | 2.54 mm pin header 1x04 (a 4-wire Dupont cable from the controller's J3) | J7 | I2C from controller J3 |
| 1 | Bourns 3296W-1-503LF | RV1 | 50k max brightness |

## Also needed

| Qty | Part | Order number / note | What for |
| --- | --- | --- | --- |
| 1 | CRT Telefunken DG7-74A | new old stock | The display |
| 1 | Duodecal (B12A) 12-pin tube socket with solder lugs |  | On the tube's base |
| 1 | JST XH housing, 5-pin | JST XHP-5 | Socket wires to J4 (deflection) |
| 5 | JST XH crimp contact | JST SXH-001T-P0.6 | Socket wires to J4 |
| 1 | JST VH housing, 5-pin | JST VHR-5N | Socket wires to J3 (cathode group) |
| 5 | JST VH crimp contact | JST SVH-21T-P1.1 | Socket wires to J3 |
| 10 × ~25 cm | HV wire, stranded, silicone or PTFE, rated ≥ 1 kV, several colours |  | Socket to J3/J4: up to ~600 V between the groups |
| ~40 cm | HV wire, silicone, 3 mm OD, rated ≥ 3 kV DC |  | a2: J6 to the bulb's side contact, outside along the tube |
| 1 | Anode clip with rubber boot for the bulb's side contact (a2) |  | Fits the DG7-74A's contact; check before ordering |
| 2 | Cable tie, small |  | a2 lead at the rear saddle |
| 1 | USB-C cable |  | 15 V in, from the charger's second port |
| 1 | Dupont cable, 4 wires, female-female, ~30 cm |  | I2C: controller J3 to J7 (brightness) |

Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).
