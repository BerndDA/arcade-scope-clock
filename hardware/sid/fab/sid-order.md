# Order list: sid

Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.

**JLCPCB** makes the board and places 51 parts: upload `sid-gerbers.zip`, `sid-bom.csv` and `sid-cpl.csv` from this folder. Everything below is ordered separately.

## Hand-fitted parts on the board

| Qty | Part / order number | Refs | What for |
| --- | --- | --- | --- |
| 1 | Box header 2x8, 2.54 mm ([LCSC C2977594](https://www.lcsc.com/product-detail/C2977594.html)) | J1 | From controller J4 |
| 1 | 2.54 mm pin header 1x06 | J5 | Buttons (GP0 GP1 GP9 GP13) |
| 1 | ZIF socket 28-pin, 600 mil: Reichelt TEX 28 (50.4 x 22.9 mm; mount the lever towards the board's top edge, and check that the end without the lever reaches no more than 7 mm past the last pin). Or 3M Textool 228-1277-00-0602J, or a plain DIP-28 socket, 600 mil, in the same holes | U1 | 6581 / 8580 |
| 2 | 22 nF C0G (NP0) 0805, 50 V, e.g. Samsung CL21C223JBFNNNE; or add an LCSC number in JLC's BOM step | C10, C11 | 22nF C0G |
| 2 | 2.54 mm pin header 1x02, plus a jumper (8580 only) | JP2, JP3 | 8580 filter 1, 8580 filter 2 |
| 2 | JST B2B-XH-A ([LCSC C158012](https://www.lcsc.com/product-detail/C158012.html)) | J2, J4 | +5 V from power board, Speaker 8R |
| 2 | 2.54 mm pin header 1x03, plus a jumper | JP4, JP1 | 5 V: J2 / USB-C, VDD: 12 V / 9 V |
| 1 | Bourns 3296W-1-103LF | RV1 | 10k |

## Also needed

| Qty | Part | Order number / note | What for |
| --- | --- | --- | --- |
| 1 | SID chip: MOS 6581 or 8580, or a replacement (ARMSID, SwinSID, FPGASID) | buy from a seller who tests them: many 'new' SIDs are relabelled or dead | Sound; set JP1 (and JP2/JP3) for the chip before power-on |
| 2 | IDC socket 2×8, 2.54 mm, for 1.27 mm ribbon |  | Ribbon from the controller's J4 |
| ~20 cm | Flat ribbon cable, 16-way, 1.27 mm |  | Ribbon from the controller's J4 |
| 2 | JST XH housing, 2-pin | JST XHP-2 | Power cable to J2, speaker cable to J4 |
| 4 | JST XH crimp contact | JST SXH-001T-P0.6 | Power and speaker cables |
| ~30 cm | Stranded wire, red and black, 0.25 mm² |  | +5 V and GND from the underside of the power board's J2 (pins 1 and 2) to J2 |
| 1 | Speaker, 8 Ω, 1–2 W, about 40 mm | keep it away from the tube: its magnet bends the beam | Sound |
| 4 | Jumper, 2.54 mm |  | JP1 (VDD), JP2 and JP3 (8580 filter), JP4 (5 V source) |
| 1 | USB-C cable and a 5 V charger port | only when J6 is used instead of J2 | 5 V in |

Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).
