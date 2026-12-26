# Ordering the acrylic parts

The case (acrylic variant) is made of two laser-cut sheets: **black acrylic (PMMA), glossy, 5 mm** and **clear acrylic, 3 mm**. Each tube has its own files, written by `tools/export_case.sh`.

> **Before ordering:** the cases are drawn from the tubes' datasheets. The saddles, the HV cap and the top plate's slots and holes depend on them, so measure your tube (face and neck diameter, funnel length), adjust the `TUBE_*` values in [arcade_scope_clock_case.scad](arcade_scope_clock_case.scad) if needed, and re-export first.

## What to order

| | DG7-32 | DG7-74A | D13-621GH | D14-362 |
| --- | --- | --- | --- | --- |
| Folder | [dg7-32/export/](dg7-32/export/) | [dg7-74a/export/](dg7-74a/export/) | [d13-621gh/export/](d13-621gh/export/) | [d14-362/export/](d14-362/export/) |
| Black 5 mm, layout | 349 × 377 mm | 349 × 485 mm | 390 × 576 mm | 394 × 561 mm |
| Clear 3 mm, layout | 347 × 354 mm | 347 × 369 mm | 450 × 372 mm | 448 × 372 mm |
| Top plate (to check the scale) | 220 × 247 mm | 220 × 355 mm | 260 × 370 mm | 260 × 370 mm |

- **Black sheet**: floor, 4 walls (the side walls on end beside the floor), 12 corner blocks, 2 tube saddles (D13-621GH, D14-362: and the bridge that supports the top plate; D14-362: and the mask, the rear saddle lies in its opening), packed tight since shops charge by the sheet. `laser-black-5mm.svg` (cut + engrave in one file), or `laser-black-5mm-cut.dxf` + `laser-black-5mm-engrave.dxf`. Check the shop's largest sheet for the three long ones.
- **Clear sheet**: top plate, 5 HV cap panels. `laser-clear-3mm.dxf` or `.svg`.
- **Engraving** is only on the black sheet: the logo on the front, SET, POWER, X/Y/Z, USB, SID, 5V and 15V. It's drawn on the walls' outside faces, so it must be engraved with the sheet **as drawn (not mirrored), on the top face**. On black gloss acrylic the engraving comes out frosted grey.
- **Colours in the SVGs** follow Formulor's rules: blue hairline (RGB 0,0,255, 0.01 mm) = cut; black filled areas = engrave (in the black sheet only). Both SVGs are coloured that way, and the separate `-cut` / `-engrave` SVGs of the black sheet share its page, so they line up. Other shops have their own rules: check them and change the two colour constants in [tools/laser_svg.py](tools/laser_svg.py), or send the separate DXFs and name them "cut" and "engrave".
- **Units are millimetres.** After uploading, check that the preview shows the top plate at its size (above). SVG imports in particular sometimes come out scaled.

## Where to order (Europe)

| Option | Good for | Notes |
| --- | --- | --- |
| **[Sculpteo](https://www.sculpteo.com/lasercutting/)** (France) | Both sheets, cut and engrave in one order | Online upload of 2D vector files; acrylic up to 10 mm (1, 3, 5, 8 and 10 mm in Europe); cutting and engraving set after upload; no minimum order. Check the black acrylic colours on the [acrylic page](https://pro.sculpteo.com/en/lasercutting/laser-cutting-materials/acrylic-material/) and the [design guidelines](https://info.sculpteo.com/hubfs/Material%20comparisons/Laser%20cutting%20materials%20design%20guidelines.pdf) |
| **Formulor** (Berlin) | Both sheets, German shop | Laser cutting from your own drawing, many acrylic colours and thicknesses. Upload the two SVGs as they are (blue = cut, black = engrave, as Formulor wants); the price shows in the preview. Check that each layout fits the sheet size you pick |
| **[Xometry](https://www.xometry.com/capabilities/sheet-cutting/acrylic-laser-cutting-service/)** | Larger or more professional orders | Acrylic laser cutting with opaque black in gloss finish. Check delivery and material availability in Europe (Xometry Europe) |
| **[Elecrow](https://www.elecrow.com/acrylic-cutting.html)** (China) | Cheap, if delivery time doesn't matter | Black acrylic available. Files uploaded as zip/rar. Engraving on request by e-mail. Ships from China (customs, import VAT) |
| **Local FabLab / makerspace** | Cheapest, and you can try the fit first | Cut it yourself on their CO₂ laser (5 mm acrylic is fine for most). Bring your own sheets, for example from an acrylic shop or the [Bambu Lab EU store](https://eu.store.bambulab.com/fr-fr/products/bambu-opaque-glossy-acrylic-sheet) (glossy black sheets) |
| **Acrylic cut-to-size shops** ("Acrylglas Zuschnitt") | Only if you cut the details yourself | They saw rectangles cheaply; holes, tabs and finger joints mostly need a laser. Some also laser-cut from DXF on request |

## Things to check with the shop

- **Sheet thickness tolerance.** Cast acrylic can vary a lot: Sculpteo quotes ±(0.4 + 0.1 × thickness) mm, so ±0.9 mm for 5 mm. The finger joints and tab slots are drawn for exactly 5 mm (`WALL`) and 3 mm (`PLATE_T`, `CAP_T`), with 0.15 mm extra (`FIT`). The floor's T-slots take an M3 square nut (5.5 mm), which stands 0.25 mm out of a 5 mm floor on both faces (hidden there); a much thinner sheet lets it tilt. Ask for the measured thickness of the sheet they will use, or choose **extruded** acrylic, which has a tighter tolerance, then set the values and re-export.
- **Kerf** (the material the laser burns away): **the files are already compensated**: the DG7-32's for Sculpteo (0.54 mm for 5 mm, 0.35 mm for 3 mm), the others' for the Dutch shops [Snijlab](https://snijlab.nl/en/pages/tekenregels) (0.15–0.2 mm) and [Het Laser Lokaal](https://laserlokaal.nl/en/products/acrylate-black) (0.2 mm): 0.2 mm on both sheets. Every outline is drawn half a kerf bigger and every hole and slot half a kerf smaller, so the parts come out at their nominal size. Tell the shop not to add its own compensation. For a shop that does compensate, or has different values, change `KERF_5` and `KERF_3` in the .scad (0 = none) and re-export. The values matter most for the corner blocks' 3.3 mm tap holes: uncompensated at Sculpteo, they'd come out about 3.8 mm, too big for an M4 thread. Measure one before tapping: if it's smaller than 3.3 mm, drill it out to 3.3 mm.
- **Protective film** on both sides (default at most shops) keeps the gloss scratch-free. Peel it just before gluing.

## Other parts (not laser-cut)

The table is for the DG7-32. What differs for the other three:

| | DG7-74A | D13-621GH | D14-362 |
| --- | --- | --- | --- |
| T-slot screws and square nuts | 14 | 13 | 13 |
| O-ring | 75 × 4 mm | 130 × 4 mm | 115 × 4 mm |
| Grommet | 16 mm | 16 mm | 16 mm, and 8 mm for the rotation coil's leads |
| Edge trim for the cap's neck hole | ~15 cm | ~22 cm | ~20 cm |
| Felt | ~20 cm | ~35 cm | ~40 cm |
| 10-way ribbon, circle generator to tube board | cut 40 cm | cut 25 cm | cut 25 cm |
| Power switch | On the front | On the front | On the front |
| Only here | For the a2 contact: a silicone boot, about 40 cm of 3 mm silicone HV wire (at least 3 kV), two small cable ties (2.5 mm) either side of the rear saddle | | Thin double-sided tape for the mask; a 2-pin Dupont housing for J8; two small cable ties (2.5 mm) on the rotation coil's leads, either side of the rear saddle |

| Part | Qty | For |
| --- | --- | --- |
| M3 nylon standoffs, female-female, 6 mm | 20 | Boards on the floor, 4 each: controller, circle generator, power, tube and SID board |
| M3 × 8 and M3 × 4 screws, steel | 20 + 20 | Standoffs: M3 × 8 from below through the 5 mm floor (3 mm into the nylon), M3 × 4 from above through the boards (2.4 mm in), so the two don't meet inside the 6 mm |
| M3 × 15 screws, extra-thin flat head (head ≈ 6 × 1 mm, Phillips, stainless; "Flachkopfschrauben extra flach") | 12 | T-slots: from outside through the walls into the floor's edges. Plain M3 × 12 button-head screws (ISO 7380) work too |
| M3 square nuts (DIN 562, 5.5 × 1.8 mm) | 12 | In the floor's T-slots |
| M3 × 10 screws + M3 nuts | 4 + 4 | SID speaker (Visaton FRWS 4 ND) under the top plate, screwed through its frame's 3.2 mm holes. Black screws look best on the clear plate |
| M4 tap | 1 | Corner blocks: glue 3 blocks per corner, then tap the M4 hole. The top plate is screwed in with 4 of the connector cubes' clear M4 × 6 screws (below), or take 4 spare cubes instead of the blocks: same size, hole in the same place |
| Solvent acrylic cement (e.g. Acrifix 1R 0192) and a needle applicator | 1 | Corner blocks (and the saddle tabs, if you want them fixed). D13-621GH, D14-362: also the plate support's two tabs in the floor. Walls and floor need none. Use with good ventilation |
| Rubber grommet, 12 mm hole | 1 | Socket wires through the top plate |
| Rubber edge trim (U-profile) | ~12 cm | Neck hole in the HV cap |
| Connector cubes, clear acrylic, 10 mm, M4 thread in each face, with clear M4 × 6 screws (uxcell, packs of 12 cubes + 36 screws) | 8 cubes, 28 screws (one pack) | HV cap, in its inside corners, 4 on the plate and 4 under the lid. The screws: 4 per side, 4 in the front, 4 in the back, 4 through the lid (undo these to open it), 4 from below through the top plate. 4 more screws hold the top plate (above). Not longer than 6 mm (they would meet in the cube's middle). Plastic also means nothing conductive or magnetic near the socket |
| O-ring, 63 × 4 mm, NBR or EPDM ("O-Ring 63 x 4") | 1 (+1 spare) | Over the tube's funnel behind the front saddle, hooked on the two nylon screws. 60–70 mm inner diameter works |
| M3 × 20 nylon screws, black ("Zylinderkopfschraube M3 x 20 Polyamid schwarz") + 4 M3 nylon nuts + 2 M3 nylon washers | 2 | Posts for the O-ring, through the front saddle's 3.2 mm holes: a nut on the back face, the O-ring, a washer and a nut at the end. Nylon, not steel, so nothing magnetic sits next to the beam |
| Self-adhesive felt, 2 mm ("Filzband selbstklebend 2 mm") | ~20 cm | Saddle linings, both saddles. D13-621GH, D14-362: ~40–50 cm, with a 12 cm strip, 5 mm wide, on the plate support |
| Rubber bumpers, Ø 8 × 8 mm with M3 stud (8 mm) and flange nut ("Gummipuffer M3") | 4 | Feet: the stud goes up through the floor's M3 holes near the corners, the nut holds it on top (3 mm of stud above the 5 mm floor). The floor sits 3 mm above the walls' bottom edges, so the walls stand 5 mm off the table |
| HV warning sticker | 1 | HV cap |
| Power switch: 2-pole miniature toggle (2 × ON-ON or 2 × OFF-ON), M6 × 0.75 bushing, at least 2 A | 1 | Right wall, rear part (the DG7-74A: the front, right; the two wide cases: the front, left), 6.4 mm hole (`SW_HOLE`, also fits a 1/4"-40 bushing), lever up and down. Its thread must be at least 8 mm long for the 5 mm wall plus washer and nut. The model has a stand-in of the usual size (body 13 × 13 × 10 mm); a body up to 20 × 32 mm fits. Not an illuminated one: a mains lamp won't light at 5–15 V. The DG7-74A case has room for two more in its back wall (6.4 mm holes in two vent slots, 16 mm apart: bodies up to 13 mm wide), the D13-621GH and D14-362 cases for three in their right wall |
| Power LED holder: Signal-Construct SMQ1089 (Conrad 185949), M8 × 0.75, for a 5 mm LED | 1 | Front panel, 8.1 mm hole (`LED_HOLE`). Only 2 mm of thread is left behind the 5 mm wall: the nut goes on without its washer |
| Rotary encoder: ALPS EC11E type with push switch, M7 × 0.75 bushing 7 mm long, Ø6 mm D-shaft 20 mm from the mounting face | 1 | Front, 7.3 mm hole (`ENC_HOLE`). Only 2 mm of thread is left behind the 5 mm wall: the nut goes on without its washer. Cut or bend off the locating lug (the wall has no hole for it). Wires to controller J2: A, B, the switch, and GND to C and the switch's other pin |
| Encoder knob: aluminium, diamond knurl, Ø17 × 16 mm, 6 mm bore with a set screw | 1 | On the encoder (front, `ENC_HOLE`), which therefore needs a 6 mm shaft. Its back is a recess over the encoder's nut; it clears the LED holder by about 4 mm |
| BNC socket: TRU Components 740845 (Conrad 1564889), right angle, 1/2"-28 | 3 | On the circle generator (J3–J5) instead of the Amphenol B6252HB: same footprint. Through the right wall, 12.9 mm holes (`BNC_HOLE`); about 3.4 mm of thread is left outside the wall for the washer and nut |
| 2-pin Dupont housings + crimp contacts, and stranded wire, 0.25–0.5 mm² | 2 | Switch to power board J3 (5 V, up to ~1 A) and tube board J5 (15 V): one pole each |
