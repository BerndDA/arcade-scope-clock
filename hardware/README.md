# Hardware

One KiCad 10 project per board. Each board is generated from Python data, the same way as in the matter_bridge project (`~/matter_bridge/hardware/enocean-bridge-pcb/`). The scripts are shared: they live once in [tools/](tools/) and take the board folder as their first argument.

## Board folder

```
hardware/<board>/
  tools/design.py       the circuit as data: parts, pin -> net, sheet positions (source of truth)
  tools/placement.py    outline, part placement, board options, optional customize() hook
  <board>.kicad_sch / .kicad_pcb / .kicad_pro    generated, then refined in KiCad
  fab/                  Gerbers, BOM, CPL for JLCPCB; <board>-order.md: what else to order
```

The board name is the folder name. `design.py` starts with `from parts import *` (helpers in [tools/parts.py](tools/parts.py)) and ends with `finish(...)`. The shared folder is on the import path when the scripts run.

## Pipeline

`KPY` is KiCad's bundled Python, needed wherever `pcbnew` is used:
`KPY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3`

| Step | Command (from the repository root) | What it does |
| --- | --- | --- |
| Schematic | `python3 hardware/tools/gen_schematic.py hardware/<board>` | Writes the `.kicad_sch` and library tables from `design.py`. Edit `design.py`, not the schematic |
| Check | `python3 hardware/tools/check_netlist.py hardware/<board>` | Compares KiCad's netlist against `design.py` |
| PCB | `$KPY hardware/tools/gen_pcb.py hardware/<board>` | Outline, footprints with nets, zones, keepouts, net classes and JLCPCB rules. Refuses to overwrite a routed board (`--force`) |
| Placement picture | `$KPY hardware/tools/render_placement.py hardware/<board>` | Courtyards, blocks, keepouts and ratsnest before routing (needs `rsvg-convert`) |
| Route | `python3 hardware/tools/route.py hardware/<board> [--first]` | Freerouting with several strategies, then `stitch.py` (GND vias, and any pour in `STITCH_NETS`, such as a K pour) and DRC; stops at the first clean try, else keeps the best result. `--first` tries only the default strategy (it has usually won; much quicker while iterating on a placement) |
| Fab | `python3 hardware/tools/export_fab.py hardware/<board>` | Gerbers + drill (zipped), BOM and CPL in `fab/`, and the order list below |
| Order list | `python3 hardware/tools/order_list.py hardware/<board>` | `fab/<board>-order.md`: the hand-fitted parts and everything off the board (cables, housings, the tube), from `design.py` (`ORDER_NOTES`, `ORDER_EXTRAS`). No KiCad needed |
| Pinout | `$KPY hardware/tools/render_pinout.py hardware/<board> J1 [J2 ...]` | `<board>-<ref>.svg/.png`: a connector seen from the top, each pin with its net from the `.kicad_pcb`, on a Pico board with its GPIO (needs `rsvg-convert`) |
| Measuring points | `$KPY hardware/tools/render_probes.py hardware/<board> out.png "Title" "D2.1=VPOS: 14.5 V" ...` | Numbered marks on pads of the board's top view (its own plot, so they sit on the pads as built), with a legend; zooms in on the marks on a large board. For bring-up and fault finding (needs `kicad-cli`, `rsvg-convert`) |
| Pictures | `hardware/tools/render_png.sh hardware/<board>` | Schematic PNG and 3D top/bottom renders (needs `pdftoppm`) |
| System model | `hardware/tools/render_system.sh` | The clock's five boards (the tube board is the DG7-74A's) with cables, the SID board's speaker, the DG7-74A and an oscilloscope as `arcade-scope-clock.glb` (Draco-compressed, about 9 MB; `pcb-viewer.html` has the decoder built in); `png <file>` renders a preview still. Needs Blender |

[tools/board.py](tools/board.py) holds the shared conventions: KiCad paths, the board folder, and stable UUIDs per board (so regenerating doesn't churn the files).

## Board options

These go in `placement.py`. All are optional, and the defaults suit a 2-layer JLCPCB board; [tools/gen_pcb.py](tools/gen_pcb.py) lists them in full. The ones you'll most likely set:

- `COPPER_LAYERS`: 2 or 4. The JLC rules and the fab layers follow it.
- `ZONES`: `[(layer, net)]`. Default: GND on both sides. A 4-layer board could use `[("F.Cu","GND"), ("In1.Cu","GND"), ("In2.Cu","+12V"), ("B.Cu","GND")]` together with `PLANE_LAYERS = "In1|In2"`, which keeps the router off the planes.
- `KEEPOUTS`, `BLOCKS`, `SILK`, `LABEL`, `CORNER_R`, `NET_CLASSES`, `NETCLASS_PATTERNS`, `RULES`, `DRU`, `STITCH_VIA`, `STITCH_NETS`, `STITCH_CLEAR_NET`, `NET_COLORS`.
- `ROUTER_CLASS_CLEARANCE`: `[(class_a, class_b, mm)]`, clearances between two net classes for Freerouting only (`class_class` rules in the DSN; "Default" is KiCad's default class). Freerouting knows no per-net-pair rules, so on a high-voltage board this keeps it from routing a track along a net far away in voltage, which DRC (`DRU`) would only reject afterwards. Keep them moderate: too wide, and pads can't be reached (the tube-board-74a sets a few).
- `customize(board, ctx)`: draws by hand anything that must not be autorouted. For the circle generator, that could be short, symmetric filter paths or a guarded analog track. `ctx` has `pad`, `track`, `via`, `add_zone`, `add_keepout` and `add_track_keepout`. These tracks are locked and go to Freerouting as fixed wiring. Freerouting joins a wire to a pad only at the pad's exact centre, so `autoroute.py` adds a short link in the DSN from every fixed wire end inside a pad to its centre (KiCad rounds wire ends in the DSN to 1 µm, pins to 0.5 µm). That lets a hand-drawn stub start anywhere inside its pad, for example at the end away from a high-voltage pin.

## Boards

- [controller/](controller/): Pico 2 W (soldered on its pin headers), two 74HCT541 buffers to 5 V logic, encoder, I2C and GPIO expansion headers, 2×10 IDC to the circle generator (pinouts: [J1](controller/controller-J1.png), [J2, the encoder](controller/controller-J2.png), [J3, I2C](controller/controller-J3.png), [J4, expansion](controller/controller-J4.png)). 2 layers, 82 × 62 mm.
- [circle-generator/](circle-generator/): the analog board, 4 layers, 140 × 88 mm; how it works and its limits (orbit frequency, orbits per frame, refresh) in its [README](circle-generator/README.md). Round circles depend on it: keep the filter pairs matched, use C0G capacitors, a star ground, and keep analog and digital returns separate. It also carries the spot killer, so the tube board is protected later too.
- [power/](power/): USB-C 5 V in, TPS65131 for ±14.5 V, LC filters, JST-XH 5 out to the circle generator ([J2's pinout](power/power-J2.png), [J3, the power switch](power/power-J3.png)). 2 layers, 60 × 40 mm.
- [tube-board/](tube-board/): the DG7-32 CRT driver, a separate high-voltage project (up to ~750 V): own USB-C 15 V PD input, MC34063 HT boost with negative charge pumps, isolated heater and blanking, push-pull deflection amplifiers. It reads the same 2×5 interface as the scope. Routed, with fab files, not built yet (128 × 88 mm).
- [tube-board-74a/](tube-board-74a/): the driver for the Telefunken DG7-74A (v0.3): the tube board with an a2 supply (post-deflection anode, about +630 V, from two more pump stages and a zener), full-screen deflection gains, the DG7-74A's pinout, and an HT boost with a UCC28C53. Routed, with fab files, not built yet (158 × 88 mm; [all connectors](tube-board-74a/README.md#connections)). The DG7-74A case variant takes it.
- [tube-board-7vp1/](tube-board-7vp1/): the driver for a 7-inch RCA 7VP1, for a future version: cathode at about −1375 V from a seven-stage ladder, 6 W heater supply, three times the plate swing. Schematic, simulations and a first routed layout (190 × 128 mm, 2 layers), no fab files yet.
- [tube-board-d13-621gh/](tube-board-d13-621gh/): the 7VP1 board for a Telefunken D13-621GH (13 cm, flat face), at the same 1500 V: smaller deflection gains, a separate astigmatism output (6-pin J4), other focus and brightness ranges. Routed, same size, not ordered.
- [tube-board-d14-362/](tube-board-d14-362/): the D13-621GH board for a Philips D14-362 (14 cm, rectangular flat face), at the same 1500 V: a low-impedance supply for g2/g4 with its own trimmer, the shield g5 on the former astigmatism output, a supply for the trace rotation coil, a lower brightness ceiling, all tube wires on JST VH plugs (one kind of wire). Routed, same size, not ordered.
- [tube-board-74a-old/](tube-board-74a-old/): its first version (v0.1), with an MC34063 boost that is too weak: don't order it. Kept because the new board takes over its track layout, and for its description of the other circuits.
- [sid/](sid/): optional sound board with a C64 SID (6581 or 8580) on the controller's J4 expansion header ([J1's pinout](sid/sid-J1.png), [all connectors](sid/README.md#connections)), write-only over two 74HC595s. Own boost converter for 12 V or 9 V, PAM8302 speaker amplifier and line out. +5 V from the power board or its own USB-C, picked with a jumper. ZIF socket for the chip (a plain DIP socket fits too). 2 layers, 80 × 72 mm (fits in the case behind the controller).
- [sid-sd/](sid-sd/): the SID board's version 0.2: the same with a microSD socket on the ribbon's three free GPIOs, its chip select from the 595s' spare output. The controller stays as it is. Routed, with fab files, not built yet.
- [io-board/](io-board/): routed, with fab files, not ordered yet. On the controller's I2C header: the tube board's 15 V on and off (a P-MOSFET in series with its J5), a PT2259 volume controller (1 dB steps, mute) for the speaker's volume in place of the SID board's RV1, on +5 V from the power board; it passes the +5 V on to the SID board, switched by a MOSFET; I2C at 3.3 V and at 5 V (three headers each), and +5 V, for extensions; the RTC, light and temperature sensors are breakouts on its 3.3 V I2C headers. 60 × 32 mm, 2 layers.

What to change in the next version: [V0.2.md](V0.2.md). Open work on all boards: the [issues](https://github.com/BerndDA/arcade-scope-clock/issues) and the [project board](https://github.com/users/BerndDA/projects/1).

## Library

[lib/](lib/): `ScopeClock.kicad_sym` and `ScopeClock.pretty/` for parts KiCad doesn't have (now: CH224D, DAC8812, DG409, SID_6581, PCA9536, PHOTOMOS_1A (no longer used), DS1882 (no longer used), PCA9306 (no longer used), PT2259, ISO1640DW, ISO7710DW, ISO_DCDC_MGJ6_SIP with its Murata MGJ6 footprint, a SOIC-16W footprint with 8.1 mm between the pad rows for the isolators at high voltage, ISO_DCDC_SIP6 with its EVISUN B_S-3WR2 footprint; the symbols are generated by [lib/gen_lib.py](lib/gen_lib.py)). Every library in this folder is added to each board's library tables automatically.

## Tools on this Mac

KiCad 10.0.8, OpenSCAD, Blender, Java (for Freerouting, downloaded on first use to `~/.cache/freerouting`), `rsvg-convert` and `pdftoppm` are all installed.
