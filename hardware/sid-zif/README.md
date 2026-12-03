# SID sound board, ZIF version

The same board as [../sid/](../sid/README.md), with a **zero insertion force (ZIF) socket** for the SID instead of a turned-pin socket. Lift the lever, drop the chip in, and lower the lever again. Swapping a 6581 for an 8580 or a replacement chip then bends no pins and wears out no socket.

Everything else is identical: the circuit, the values, the jumpers, how the Pico drives it, the wiring and the first power-on. Read [../sid/README.md](../sid/README.md) for all of that. This folder only changes the socket and the layout.

- Circuit: [tools/design.py](tools/design.py) loads [../sid/tools/design.py](../sid/tools/design.py) unchanged and swaps U1's footprint. A change to the circuit goes in `sid/` and reaches both boards; rerun the pipeline for each.
- Placement: [tools/placement.py](tools/placement.py).

## What's different

| | sid/ | sid-zif/ |
| --- | --- | --- |
| U1 | 28-pin DIP socket, turned pins | ZIF socket, 3M Textool 228-1277-00-0602J |
| Board | 80 × 64 mm | 80 × 72 mm |
| Layout | 595s below and beside the socket | 595s, filter caps and jumpers in a strip left of the socket |

**The socket:** the 3M 228-1277 is 25 × 64 mm: its lever's cam end reaches 23 mm past pin 1, towards the board's top edge. Other brands work if they fit the same holes (600 mil rows, 2.54 mm pitch) and their body stays inside that outline. The Aries 28-6554-10 and the cheap Textool-style clones are similar, but check the pin-1-to-lever distance on the datasheet. KiCad has no 3D model for it, so the 3D renders show only its pads.

**Height:** with the lever up, a ZIF stands about 30 mm above the board. In the case, the top plate is about 37 mm above the board, so the lever clears it. Change chips with the top plate off.

**In the case:** the line out (J3), the USB-C (J6) and the top two mounting holes are at the same board positions as on `sid/`, so both boards use the same openings in the left wall. The case's floor has holes for the bottom mounting holes of both.

## Building and ordering

Same pipeline as the other boards (see [../README.md](../README.md)), with `hardware/sid-zif` as the board. The order list is `fab/sid-zif-order.md`.
