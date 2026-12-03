# Ordering the acrylic parts

The case (acrylic variant) is made of three laser-cut sheets. The files come from `tools/export_case.sh` and live in [export/](export/).

> **Before ordering:** the case is drawn for a DG7-32 tube from its datasheet. The saddles, the HV cap and the top plate's slots depend on it, so measure your tube (face and neck diameter, funnel length), adjust the `TUBE_*` values in [arcade_scope_clock_case.scad](arcade_scope_clock_case.scad) if needed, and re-export first.

## What to order

| Sheet | Material | Size of the layout | Parts | Files |
| --- | --- | --- | --- | --- |
| Black base | **Black acrylic (PMMA), glossy, 5 mm** | 477 × 371 mm | Floor, 4 walls, 12 corner blocks | [laser-black-5mm.svg](export/laser-black-5mm.svg) (cut + engrave in one file), or [laser-black-5mm-cut.dxf](export/laser-black-5mm-cut.dxf) + [laser-black-5mm-engrave.dxf](export/laser-black-5mm-engrave.dxf) |
| Clear 3 mm | **Clear acrylic, 3 mm** | 346 × 343 mm | Top plate, 5 HV cap panels | [laser-clear-3mm.dxf](export/laser-clear-3mm.dxf) / [.svg](export/laser-clear-3mm.svg) |
| Clear 6 mm | **Clear acrylic, 6 mm** | 172 × 51 mm | Front and rear tube saddle | [laser-clear-6mm.dxf](export/laser-clear-6mm.dxf) / [.svg](export/laser-clear-6mm.svg) |

- **Engraving** is only on the black sheet: the name, SET, POWER, X/Y/Z, 5V, USB and 15V. It's drawn on the walls' outside faces, so it must be engraved with the sheet **as drawn (not mirrored), on the top face**. On black gloss acrylic the engraving comes out frosted grey.
- **Colours in the SVGs** follow Formulor's rules: blue hairline (RGB 0,0,255, 0.01 mm) = cut; black filled areas = engrave (in the black sheet only). All three SVGs are coloured that way, and the separate `-cut` / `-engrave` SVGs of the black sheet share its page, so they line up. Other shops have their own rules: check them and change the two colour constants in [tools/laser_svg.py](tools/laser_svg.py), or send the separate DXFs and name them "cut" and "engrave".
- **Units are millimetres.** After uploading, check that the preview shows the floor at 220 × 247 mm. SVG imports in particular sometimes come out scaled.

## Where to order (Europe)

| Option | Good for | Notes |
| --- | --- | --- |
| **[Sculpteo](https://www.sculpteo.com/lasercutting/)** (France) | All three sheets, cut and engrave in one order | Online upload of 2D vector files; acrylic up to 10 mm (1, 3, 5, 8 and 10 mm in Europe); cutting and engraving set after upload; no minimum order. Check the black acrylic colours on the [acrylic page](https://pro.sculpteo.com/en/lasercutting/laser-cutting-materials/acrylic-material/) and the [design guidelines](https://info.sculpteo.com/hubfs/Material%20comparisons/Laser%20cutting%20materials%20design%20guidelines.pdf) |
| **Formulor** (Berlin) | All three sheets, German shop | Laser cutting from your own drawing, many acrylic colours and thicknesses. Upload the three SVGs as they are (blue = cut, black = engrave, as Formulor wants); the price shows in the preview. Check that each layout fits the sheet size you pick |
| **[Xometry](https://www.xometry.com/capabilities/sheet-cutting/acrylic-laser-cutting-service/)** | Larger or more professional orders | Acrylic laser cutting with opaque black in gloss finish. Check delivery and material availability in Europe (Xometry Europe) |
| **[Elecrow](https://www.elecrow.com/acrylic-cutting.html)** (China) | Cheap, if delivery time doesn't matter | Black acrylic available. Files uploaded as zip/rar. Engraving on request by e-mail. Ships from China (customs, import VAT) |
| **Local FabLab / makerspace** | Cheapest, and you can try the fit first | Cut it yourself on their CO₂ laser (5 mm acrylic is fine for most). Bring your own sheets, for example from an acrylic shop or the [Bambu Lab EU store](https://eu.store.bambulab.com/fr-fr/products/bambu-opaque-glossy-acrylic-sheet) (glossy black sheets) |
| **Acrylic cut-to-size shops** ("Acrylglas Zuschnitt") | Only if you cut the details yourself | They saw rectangles cheaply; holes, tabs and finger joints mostly need a laser. Some also laser-cut from DXF on request |

## Things to check with the shop

- **Sheet thickness tolerance.** Cast acrylic can vary a lot: Sculpteo quotes ±(0.4 + 0.1 × thickness) mm, so ±0.9 mm for 5 mm. The finger joints and tab slots are drawn for exactly 5 mm (`WALL`) and 3 mm (`PLATE_T`, `CAP_T`), with 0.15 mm extra (`FIT`). Ask for the measured thickness of the sheet they will use, or choose **extruded** acrylic, which has a tighter tolerance, then set the values and re-export.
- **Kerf** (the material the laser burns away, about 0.2–0.4 mm at these thicknesses): most shops compensate for it. Ask whether they do. If not, the slots come out a little loose, which is fine because everything gets glued.
- **Protective film** on both sides (default at most shops) keeps the gloss scratch-free. Peel it just before gluing.

## Other parts (not laser-cut)

| Part | Qty | For |
| --- | --- | --- |
| M3 brass standoffs, female-female, 6 mm | 16 | Boards on the floor (12 + 4 for the tube board) |
| M3 × 6 screws | 32 | Standoffs: 16 from below through the floor, 16 from above through the boards |
| M3 × 8 screws + M3 tap | 4 | Top plate into the corner blocks (glue 3 blocks per corner, then tap the M3 hole) |
| Solvent acrylic cement (e.g. Acrifix 1R 0192) and a needle applicator | 1 | Walls, corner blocks, HV cap, saddles. Use with good ventilation |
| Rubber grommet, 12 mm hole | 1 | Socket wires through the top plate |
| Rubber edge trim (U-profile) | ~12 cm | Neck hole in the HV cap |
| Hook-and-loop strap, ~20 mm wide | 1 | Over the tube at the front saddle |
| Self-adhesive felt, 2 mm | small piece | Saddle linings |
| Rubber feet, self-adhesive | 4 | Underside |
| HV warning sticker | 1 | HV cap |
| Power switch: 2-pole toggle (DPST or DPDT), mains type, M12 bushing, ≥ 2 A | 1 | Front panel, 12.2 mm hole (`SW_HOLE`). Not an illuminated one: a mains lamp won't light at 5–15 V. A rocker works too: change `SW_HOLE` to its cutout |
| 2-pin Dupont housings + crimp contacts, and stranded wire, 0.25–0.5 mm² | 2 | Switch to power board J3 (5 V, up to ~1 A) and tube board J5 (15 V): one pole each |
