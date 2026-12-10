#!/usr/bin/env python3
"""Board positions for the case, as OpenSCAD constants: case/case_layout.scad.

    case/tools/export_case.sh            (runs this; or by hand:)
    $KPY hardware/tools/connectors_json.py conn.json hardware/controller hardware/circle-generator hardware/power hardware/tube-board hardware/sid
    python3 case/tools/case_layout.py conn.json > case/case_layout.scad

The layout is concept B long (case/tools/concept_b.py, VARIANT=long): the tube runs front to
back on top, the boards lie in the base. Scene coordinates in mm: x right, y back, z up, the
tube axis at x = 0. Board positions, mounting holes and connector pads come from the KiCad
boards (conn.json), so the case follows when a board changes. A few heights come from the
parts' 3D models and are constants here (see the notes below).
"""
import json
import sys

# lower-left corner of the turned board, turn (degrees, counter-clockwise seen from above)
PLACE = {
    "controller": (-101.0, 4.0, -90),
    "power": (-63.1, 173.0, -90),         # beside the tube board, USB-C (J1) to the back wall
    "circle-generator": (-37.0, 2.0, 0),
    "tube-board": (-20.0, 105.0, -90),    # behind the circle generator, USB-C (J1) to the back wall
    "sid": (-104.5, 98.0, 180),           # behind the controller, line out (J3) and USB-C (J6) to the left wall
}
GROMMET = (-4.0, 167.0)    # top plate, just behind the DG7-32's socket: the socket wires come down here. The case
                           # moves it back (same x) behind a longer tube's socket (LAYOUT_GROMMET)
SPEAKER = (-83.0, 201.0, 36.0)  # top plate, left rear corner: [x, y, cone diameter] of the Visaton FRWS 4 ND
                                # (41 mm square frame). Beside the power board, behind the SID board, 1.6 mm from
                                # the left wall, clear of the corner block, about 13 cm from the electron gun

# heights from the 3D models (measured on the KiCad GLB export):
BNC_AXIS = 10.35            # BNC TRU 740845 (datasheet): axis 8.15 above its housing, which stands 0.6 on
                            # the board; + 1.6 board: above the board's underside, on pad 1
USB_C_AXIS = 3.2            # HRO TYPE-C-31-M-12 (no KiCad model): centre above the board's underside
JACK_AXIS = 4.1            # PJ-320D 3.5 mm jack (no KiCad model; datasheet: 5 mm high body, plug
                            # axis 2.5 mm above the board): axis above the board's underside
PICO_USB_AXIS = 6.5         # Pico 2 W soldered flat on its 2.54 mm pin headers: micro-USB centre above the
                            # board's underside, from the KiCad model (concept_b.py prints it)

BASE_Y0, BASE_Y1 = -6.0, 241.0          # back wall 3 mm behind the tube and power boards; the front for the
                                        # DG7-32 (LAYOUT_Y0): a longer tube moves it forward (TUBE in the case)
FRONT_BOARDS = ("controller", "circle-generator", "sid")   # in a longer base (the DG7-74A's) these move forward
                                                         # with the front wall; the power and tube boards stay
FRONT = dict(enc_x=-73.0, led_x=-90.0)    # the logo sits in the middle (LOGO_X in the case file)
SW_Y = 200.0    # power switch, a 2-pole M6 miniature toggle (one pole to power board J3, one to tube
                # board J5), in the right wall's rear part, lever up and down: free floor between the
                # tube board's right edge (x = 68.1) and the wall, clear of the rear corner block (y > 224)


def main():
    conn = json.load(open(sys.argv[1]))

    def at(board, xy):
        """Board coordinates (mm from the left edge, y down from the top) to case x, y."""
        wx, wy, turn = PLACE[board]
        w, h = conn[board]["w"], conn[board]["h"]
        u, v = xy[0], h - xy[1]
        return {0: (wx + u, wy + v), 180: (wx + w - u, wy + h - v), 90: (wx + h - v, wy + u), -90: (wx + v, wy + w - u)}[turn]

    rects, holes = [], []
    for name, (wx, wy, turn) in PLACE.items():
        w, h = conn[name]["w"], conn[name]["h"]
        dx, dy = (w, h) if turn in (0, 180) else (h, w)
        rects.append((name, wx, wy, wx + dx, wy + dy))
        for ref, xy in sorted(conn[name]["parts"].items()):
            if ref.startswith("H") and ref[1:].isdigit():
                holes.append((name, ref, *at(name, xy)))

    cg = "circle-generator"
    cg_edge = PLACE[cg][0] + conn[cg]["w"]                  # the right wall goes just past it
    bnc = [(lbl, at(cg, conn[cg]["connectors"][ref]["pads"]["1"])[1], BNC_AXIS)
           for ref, lbl in (("J3", "X"), ("J4", "Y"), ("J5", "Z"))]
    usb_c = (at("power", conn["power"]["parts"]["J1"])[0], USB_C_AXIS)
    pico = (at("controller", (18.89, 61.5))[1], PICO_USB_AXIS)
    grommet = GROMMET
    tb_usb = (at("tube-board", conn["tube-board"]["parts"]["J1"])[0], USB_C_AXIS)
    sid_jack = (at("sid", conn["sid"]["parts"]["J3"])[1], JACK_AXIS)     # the footprint's origin is on the plug axis
    upads = conn["sid"]["connectors"]["J6"]["pads"].values()
    sid_usb = (sum(at("sid", p)[1] for p in upads) / len(upads), USB_C_AXIS)

    f = lambda v: f"{v:.2f}"
    out = ["// Generated by case/tools/case_layout.py from the KiCad boards: don't edit, re-run it.",
           f"// Layout: concept B long. x right, y back, z up (mm); tube axis at x = 0.", "",
           "// heights (dz) are above the boards' underside; the case adds its own standoff height",
           f"CG_EDGE = {f(cg_edge)};   // right edge of the circle generator", f"LAYOUT_Y0 = {f(BASE_Y0)};   // front of the base for the DG7-32; the case moves it forward for a longer tube", f"BASE_Y1 = {f(BASE_Y1)};", "",
           "// boards: [name, x0, y0, x1, y1]. The case moves the front boards (FRONT_BOARDS) forward in a longer base",
           "LAYOUT_BOARDS = [" + ", ".join(f'["{n}", {f(a)}, {f(b)}, {f(c)}, {f(d)}]' for n, a, b, c, d in rects) + "];",
           "// M3 mounting holes: [board, ref, x, y]",
           "LAYOUT_HOLES = [" + ", ".join(f'["{n}", "{r}", {f(x)}, {f(y)}]' for n, r, x, y in holes) + "];",
           "// BNC sockets through the right wall: [label, y, dz]",
           "LAYOUT_BNC = [" + ", ".join(f'["{l}", {f(y)}, {f(z)}]' for l, y, z in bnc) + "];",
           f"USB_C = [{f(usb_c[0])}, {f(usb_c[1])}];      // power board J1 (5 V), back wall: [x, dz]",
           f"LAYOUT_PICO_USB = [{f(pico[0])}, {f(pico[1])}];   // Pico micro-USB, left wall: [y, dz] (Pico soldered flat)",
           f"TB_USB_C = [{f(tb_usb[0])}, {f(tb_usb[1])}];    // tube board J1 (15 V PD), back wall: [x, dz]",
           f"LAYOUT_SID_JACK = [{f(sid_jack[0])}, {f(sid_jack[1])}];   // SID board J3 (line out), left wall: [y, dz]",
           f"LAYOUT_SID_USB_C = [{f(sid_usb[0])}, {f(sid_usb[1])}];  // SID board J6 (5 V), left wall: [y, dz]",
           f"LAYOUT_GROMMET = [{f(grommet[0])}, {f(grommet[1])}];   // socket wires down to the tube board (DG7-32)",
           f"SPEAKER = [{f(SPEAKER[0])}, {f(SPEAKER[1])}, {f(SPEAKER[2])}];   // top plate: [x, y, cone diameter]",
           "FRONT_BOARDS = [" + ", ".join(f'"{n}"' for n in FRONT_BOARDS) + "];   // these move with the front wall",
           f"ENC_X = {FRONT['enc_x']};", f"LED_X = {FRONT['led_x']};", f"SW_Y = {SW_Y};   // power switch, right wall"]
    print("\n".join(out))


if __name__ == "__main__":
    main()
