#!/usr/bin/env python3
"""Board positions for the case, as OpenSCAD constants: case/case_layout.scad.

    case/tools/export_case.sh            (runs this; or by hand:)
    $KPY hardware/tools/connectors_json.py conn.json hardware/controller hardware/circle-generator hardware/power hardware/tube-board hardware/tube-board-74a hardware/tube-board-d13-621gh hardware/tube-board-d14-362 hardware/sid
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
FRONT = dict(enc_x=-73.0, led_x=-90.0)    # the logo sits in the middle (LOGO_X in the case file)
SW_Y = 200.0    # power switch, a 2-pole M6 miniature toggle (one pole to power board J3, one to tube
                # board J5), in the right wall's rear part, lever up and down: free floor between the
                # tube board's right edge (x = 68.1) and the wall, clear of the rear corner block (y > 224)

# The DG7-74A's base (TUBE="DG7-74A" in the case) is 108 mm deeper at the front. There the controller,
# circle generator and SID board move forward with the front wall, 18 mm behind its inside (the case
# checks it: FRONT_GAP); the tube board, turned 180 degrees, lies across the back under the socket and
# the power board, also turned, in front of it on the right: both USB-C sockets go through the right
# wall (2.9 mm from its inside, as at the back), 56 mm apart, the power board's (5 V) right above a
# T-slot screw (y = 102.67), its standoffs 16 mm either side of the screw's slot. The power switch
# goes on the front.
FRONT_BOARDS = ("controller", "circle-generator", "sid")
FRONT_SHIFT_74A = -93.0
PLACE_74A = {n: (x, y + FRONT_SHIFT_74A, t) if n in FRONT_BOARDS else (x, y, t) for n, (x, y, t) in PLACE.items()}
PLACE_74A["power"] = (40.6, 82.62, 180)
PLACE_74A["tube-board"] = (None, 145.0, 180)    # its own board (tube-board-74a), its right edge (J1) on the
                                                # power board's, 3 mm inside the right wall: x0 from its width
TUBE_BOARD_X1 = 100.7
SOURCE_74A = {"tube-board": "tube-board-74a"}   # layout name -> KiCad board, where it differs

# The D13-621GH's base (TUBE="D13-621GH") is another 15 mm deeper than the DG7-74A's and 260 mm wide
# instead of 219. Its boards are turned round: the circle generator's BNCs, the power board and the tube
# board (both USB-C) are on the left wall, the controller and the SID board on the right one. So the
# circle generator's J6 and the tube board's J2 face each other along the left wall, 15 cm apart instead
# of 31, and the tube board's cathode side is in the middle of the case. The speaker is in the right rear
# corner, beside the tube board. The encoder is on the right of the front, near the
# controller, the switch on the left, near the two boards it switches, the LED left of the switch.
D13_X = 130.0                                   # half the base's outside width; its walls are 5 mm
PLACE_D13 = {
    "controller": (D13_X - 71.1, -104.0, 90),
    "power": (-D13_X + 7.9, 26.0, 0),           # clear of the T-slot screws at y = 14.3 and 97.7
    "circle-generator": (-D13_X + 5.5, -106.0, 180),   # 0.5 mm inside the left wall (BNC_GAP)
    "tube-board": (-D13_X + 7.9, 105.0, 0),
    "sid": (D13_X - 85.7, -10.0, 0),            # its sockets 0.6 mm inside the right wall
}
SOURCE_D13 = {"tube-board": "tube-board-d13-621gh"}
SPEAKER_D13 = (102.9, 201.0, 36.0)
FRONT_D13 = dict(enc_x=93.0, led_x=-110.0)

# The D14-362 (rectangular face) takes the D13-621GH's base and places: its tube board has the same outline,
# holes and connector places, and the tube is 7 mm shorter with its socket.
SOURCE_D14 = {"tube-board": "tube-board-d14-362"}

# tube -> prefix in case_layout.scad, board places, sources, speaker, front
TUBES = {"DG7-32": ("D32", PLACE, {}, SPEAKER, FRONT),
         "DG7-74A": ("D74", PLACE_74A, SOURCE_74A, SPEAKER, FRONT),
         "D13-621GH": ("D13", PLACE_D13, SOURCE_D13, SPEAKER_D13, FRONT_D13),
         "D14-362": ("D14", PLACE_D13, SOURCE_D14, SPEAKER_D13, FRONT_D13)}


def layout(conn, place, source=None):
    """Everything the case needs from one board placement (source: layout name -> KiCad board)."""
    conn = {n: conn[(source or {}).get(n, n)] for n in place}
    place = dict(place)
    for n, (x, y, t) in place.items():
        if x is None:
            place[n] = (TUBE_BOARD_X1 - conn[n]["w"], y, t)
    def at(board, xy):
        """Board coordinates (mm from the left edge, y down from the top) to case x, y."""
        wx, wy, turn = place[board]
        w, h = conn[board]["w"], conn[board]["h"]
        u, v = xy[0], h - xy[1]
        return {0: (wx + u, wy + v), 180: (wx + w - u, wy + h - v), 90: (wx + h - v, wy + u), -90: (wx + v, wy + w - u)}[turn]

    rects, holes = [], []
    for name, (wx, wy, turn) in place.items():
        w, h = conn[name]["w"], conn[name]["h"]
        dx, dy = (w, h) if turn in (0, 180) else (h, w)
        rects.append((name, wx, wy, wx + dx, wy + dy))
        for ref, xy in sorted(conn[name]["parts"].items()):
            if ref.startswith("H") and ref[1:].isdigit():
                holes.append((name, ref, *at(name, xy)))
    cg = "circle-generator"
    cg_edge = place[cg][0] + conn[cg]["w"]                  # the right wall goes just past it
    L = dict(rects=rects, holes=holes, cg_edge=cg_edge)
    L["bnc"] = [(lbl, at(cg, conn[cg]["connectors"][ref]["pads"]["1"])[1], BNC_AXIS)
                for ref, lbl in (("J3", "X"), ("J4", "Y"), ("J5", "Z"))]
    L["pico"] = (at("controller", (18.89, 61.5))[1], PICO_USB_AXIS)
    L["sid_jack"] = (at("sid", conn["sid"]["parts"]["J3"])[1], JACK_AXIS)     # the footprint's origin is on the plug axis
    upads = conn["sid"]["connectors"]["J6"]["pads"].values()
    L["sid_usb"] = (sum(at("sid", p)[1] for p in upads) / len(upads), USB_C_AXIS)
    L["usb_back"], L["usb_right"], L["usb_left"] = [], [], []                  # the USB-C inputs, on the wall their board's edge is at
    for board, label in (("power", "5V"), ("tube-board", "15V")):
        x, y = at(board, conn[board]["parts"]["J1"])
        if x > cg_edge - 10:
            L["usb_right"].append((label, y, USB_C_AXIS))
        elif x < -100:
            L["usb_left"].append((label, y, USB_C_AXIS))
        else:
            L["usb_back"].append((label, x, USB_C_AXIS))
    L["front_y"] = min(r[2] for r in rects if r[0] in FRONT_BOARDS)
    return L


def main():
    conn = json.load(open(sys.argv[1]))
    lays = [(pre, tube, layout(conn, place, source), speaker, front) for tube, (pre, place, source, speaker, front) in TUBES.items()]
    f = lambda v: f"{v:.2f}"
    out = ["// Generated by case/tools/case_layout.py from the KiCad boards: don't edit, re-run it.",
           f"// Layout: concept B long. x right, y back, z up (mm); tube axis at x = 0.", "",
           "// heights (dz) are above the boards' underside; the case adds its own standoff height",
           f"CG_EDGE = {f(lays[0][2]['cg_edge'])};   // right edge of the circle generator",
           f"LAYOUT_Y0 = {f(BASE_Y0)};   // front of the base for the DG7-32; the case moves it forward for a longer tube",
           f"BASE_Y1 = {f(BASE_Y1)};",
           f"LAYOUT_GROMMET = [{f(GROMMET[0])}, {f(GROMMET[1])}];   // socket wires down to the tube board (DG7-32)",
           f"D13_X = {f(D13_X)};   // D13-621GH, D14-362: half the base's outside width", f"SW_Y = {SW_Y};   // power switch, right wall (DG7-32)"]
    for pre, tube, L, spk, front in lays:
        out += ["", f"// ---- {tube} ({pre}_*): the case picks one set by TUBE",
                "// boards: [name, x0, y0, x1, y1]",
                f"{pre}_BOARDS = [" + ", ".join(f'["{n}", {f(a)}, {f(b)}, {f(c)}, {f(d)}]' for n, a, b, c, d in L["rects"]) + "];",
                "// M3 mounting holes: [board, ref, x, y]",
                f"{pre}_HOLES = [" + ", ".join(f'["{n}", "{r}", {f(x)}, {f(y)}]' for n, r, x, y in L["holes"]) + "];",
                "// BNC sockets through the right wall (D13-621GH, D14-362: left): [label, y, dz]",
                f"{pre}_BNC = [" + ", ".join(f'["{l}", {f(y)}, {f(z)}]' for l, y, z in L["bnc"]) + "];",
                "// USB-C inputs (power board J1 5 V, tube board J1 15 V PD): back wall [label, x, dz], right and left wall [label, y, dz]",
                f"{pre}_USB_BACK = [" + ", ".join(f'["{l}", {f(x)}, {f(z)}]' for l, x, z in L["usb_back"]) + "];",
                f"{pre}_USB_RIGHT = [" + ", ".join(f'["{l}", {f(y)}, {f(z)}]' for l, y, z in L["usb_right"]) + "];",
                f"{pre}_USB_LEFT = [" + ", ".join(f'["{l}", {f(y)}, {f(z)}]' for l, y, z in L["usb_left"]) + "];",
                f"{pre}_PICO_USB = [{f(L['pico'][0])}, {f(L['pico'][1])}];   // Pico micro-USB, left wall (D13-621GH, D14-362: right): [y, dz] (Pico soldered flat)",
                f"{pre}_SID_JACK = [{f(L['sid_jack'][0])}, {f(L['sid_jack'][1])}];   // SID board J3 (line out), the same wall: [y, dz]",
                f"{pre}_SID_USB_C = [{f(L['sid_usb'][0])}, {f(L['sid_usb'][1])}];  // SID board J6 (5 V), the same wall: [y, dz]",
                f"{pre}_FRONT_Y = {f(L['front_y'])};   // front edge of the front boards (controller, circle generator, SID)",
                f"{pre}_SPEAKER = [{f(spk[0])}, {f(spk[1])}, {f(spk[2])}];   // top plate: [x, y, cone diameter]",
                f"{pre}_ENC_X = {front['enc_x']};", f"{pre}_LED_X = {front['led_x']};"]
    print("\n".join(out))


if __name__ == "__main__":
    main()
