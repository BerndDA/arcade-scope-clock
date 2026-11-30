"""Board outline and part placement for circle-generator.kicad_pcb.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

4 layers: In1 is a solid GND plane under the whole analog chain, In2 carries signals,
GND pours on top and bottom.

  +----------------------------------------------------------------+
  | power: 15 VAC, rectifiers,   |  summers U13       | BNC X  ->  |
  | reservoir caps, 7812 / 7912  |                    | BNC Y  ->  |
  | buck (corner, away from the  |  inverter U8       | BNC Z  ->  |
  |  filters)                    |                    |            |
  |     U6 -> SIN | COS filters  |  mux U9 -> AD5415  | J6 display |
  |J2 ->  (identical copies)     |   U10 -> I/V U11   |            |
  |(from controller)  REF U5     |  MCP4922 U12       |            |
  |                              |  blanking logic, spot killer    |
  +----------------------------------------------------------------+

The two filter channels are identical copies, side by side (FILTER, CHANNELS).
BNCs face right; their housing front (12.7 mm from the centre pin) sits on the board edge.
"""
BOARD_W = 160.0
BOARD_H = 110.0
CORNER_R = 2.0
COPPER_LAYERS = 4
ZONES = [("F.Cu", "GND"), ("In1.Cu", "GND"), ("B.Cu", "GND")]
PLANE_LAYERS = "In1"            # autorouter keeps signals off the GND plane

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),
    ("Power", 0.4, 0.2, 0.6, 0.3),     # 0.4 mm: fine for 0.5 A, fits the buck's 0.95 mm pitch
]
NETCLASS_PATTERNS = [(c, p) for c, p in (
    ("Power", "+12V"), ("Power", "-12V"), ("Power", "+5V"), ("Power", "+5VA"), ("Power", "+3V3"),
    ("Power", "/RAW_*"), ("Power", "/AC_*"), ("Power", "/BUCK_*"))]
STITCH_VIA = (0.6, 0.3)
# GND pads of ICs, connectors and capacitors connect to the pours solid: short return
# paths for the decoupling caps, and no thermal spokes starved between tracks
FULL_GND_PREFIXES = ("U", "J", "C")

BNC_X = BOARD_W - 12.7          # centre pin x: housing front on the right edge


def row(x0, y, parts, dx):
    """Parts in a row: {ref: (x, y, rot, side)} from a list of (ref, rot) at x0 + i * dx."""
    return {ref: (x0 + i * dx, y, rot, "F") for i, (ref, rot) in enumerate(parts)}


PLACE = {
    # ---------------------------------------------------------------- power (top left)
    "J1": (10.0, 8.0, 0, "F"),               # 15 VAC
    "F1": (20.0, 18.0, 0, "F"),
    "D1": (25.5, 14.0, 0, "F"),
    "D2": (25.5, 22.0, 0, "F"),
    "C1": (34.0, 10.0, 0, "F"),              # 4700 uF, RAW_P
    "C2": (34.0, 28.0, 0, "F"),              # 2200 uF, RAW_N
    "C3": (47.0, 12.0, 90, "F"),
    "C4": (47.0, 26.0, 90, "F"),
    "U1": (52.0, 6.0, 0, "F"),               # L7812, tab towards the top edge
    "U2": (63.0, 6.0, 0, "F"),               # L7912
    "C5": (56.0, 14.0, 0, "F"),
    "C6": (67.0, 14.0, 0, "F"),
    # buck, in the corner below the AC input
    "FB1": (6.0, 40.0, 90, "F"),
    "C7": (10.0, 40.0, 90, "F"),
    "C8": (13.0, 40.0, 90, "F"),
    "U3": (19.0, 40.0, 0, "F"),
    "C9": (19.0, 35.5, 0, "F"),
    "L1": (26.0, 40.0, 0, "F"),
    "C10": (32.0, 38.0, 90, "F"),
    "C11": (35.5, 38.0, 90, "F"),
    # +5VA ferrite
    "FB2": (42.0, 40.0, 0, "F"),
    "C12": (46.0, 40.0, 90, "F"),
    "C13": (49.0, 40.0, 90, "F"),

    # ---------------------------------------------------------------- controller link, square waves
    # J2 low on the left edge: its square-wave pins (top) face U6 and the filters, its
    # SPI / mux / LDAC / SYNC / BLANK pins (bottom) leave along the bottom, below the filters
    "J2": (4.5, 72.0, 0, "F"),
    "U6": (16.0, 64.0, 0, "F"),              # 74LVC2G04 from +2V5
    "C16": (16.0, 59.5, 0, "F"),
    # reference
    "U5": (46.0, 92.0, 0, "F"),
    "C33": (40.0, 92.0, 90, "F"),
    "C34": (52.0, 95.0, 90, "F"),
    "C35": (52.0, 89.0, 90, "F"),

    # filters: see FILTER below (two identical channels, placed and routed as copies)

    # ---------------------------------------------------------------- inverter, -2.5 V
    "U8": (80.0, 50.0, 0, "F"),
    "R9": (74.0, 46.0, 0, "F"), "R10": (80.0, 44.5, 0, "F"),
    "R7": (86.0, 44.5, 0, "F"), "R8": (86.0, 47.0, 0, "F"),
    "C37": (76.0, 55.0, 0, "F"), "C38": (84.0, 55.0, 0, "F"),

    # ---------------------------------------------------------------- mux, size DAC, I/V
    "U9": (88.0, 66.0, 0, "F"),              # DG409
    "C25": (82.0, 73.0, 90, "F"), "C26": (94.0, 73.0, 90, "F"),
    "U10": (104.0, 66.0, 0, "F"),            # AD5415
    "C27": (100.0, 73.0, 90, "F"), "C28": (103.0, 73.0, 90, "F"),
    "U11": (118.0, 62.0, 0, "F"),            # current-to-voltage
    "C31": (118.0, 57.0, 0, "F"), "C32": (118.0, 67.0, 0, "F"),
    "C29": (124.0, 58.0, 90, "F"), "C30": (124.0, 66.0, 90, "F"),
    # position DAC
    "U12": (104.0, 84.0, 0, "F"),            # MCP4922
    "C36": (98.0, 84.0, 90, "F"),

    # ---------------------------------------------------------------- summers, outputs
    "U13": (124.0, 32.0, 0, "F"),
    "C39": (124.0, 26.5, 0, "F"), "C40": (124.0, 37.5, 0, "F"),
    "R15": (136.0, 22.0, 0, "F"),            # X 100R
    "R20": (136.0, 40.0, 0, "F"),            # Y 100R
    "J3": (BNC_X, 20.0, 270, "F"),           # X
    "J4": (BNC_X, 38.0, 270, "F"),           # Y
    "J5": (BNC_X, 56.0, 270, "F"),           # Z
    "J6": (148.0, 70.0, 0, "F"),             # 2x5 display interface

    # ---------------------------------------------------------------- blanking (bottom right)
    "U14": (108.0, 98.0, 0, "F"), "R21": (103.0, 95.0, 90, "F"), "R22": (103.0, 101.0, 90, "F"),
    "C41": (108.0, 104.0, 0, "F"),
    "U15": (120.0, 98.0, 0, "F"), "R23": (118.0, 92.0, 0, "F"), "C43": (124.0, 92.0, 0, "F"),
    "C42": (120.0, 104.0, 0, "F"),
    "U16": (132.0, 98.0, 0, "F"), "C44": (132.0, 104.0, 0, "F"),
    "U17": (142.0, 98.0, 0, "F"), "C45": (142.0, 104.0, 0, "F"),
    "JP1": (152.0, 94.0, 0, "F"), "R24": (148.0, 104.0, 0, "F"),
    "R25": (146.0, 90.0, 0, "F"),            # BLANK_OUT 100R
    "R26": (136.0, 90.0, 0, "F"),            # SYNC_OUT 100R
    "U4": (92.0, 100.0, 0, "F"),             # +3V3 LDO
    "C14": (88.0, 100.0, 90, "F"), "C15": (96.0, 100.0, 90, "F"),

    # ---------------------------------------------------------------- test points, holes
    "TP1": (47.0, 49.8, 0, "F"),             # SIN_A, between the two channels, level with R3
    "TP2": (73.5, 49.8, 0, "F"),             # COS_A, level with R6
    "TP3": (90.0, 56.0, 0, "F"),             # NSIN_A
    "TP4": (96.0, 58.0, 0, "F"),             # X_REF
    "TP5": (96.0, 76.0, 0, "F"),             # Y_REF
    "TP6": (47.0, 74.0, 0, "F"),             # GND, below the filters
    "TP7": (130.0, 84.0, 0, "F"),            # GND
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}
# ---------------------------------------------------------------- filter channels
# One MFB bandpass channel, relative to its op-amp (single OPA1655, rot 0, pin 1 top left):
#   Cin -> Rin -> N1 node (x -9) -> Rsh to GND, Cb to -in, Ca to the output;
#   output (pin 6) -> A line at x +4.5 -> R3 (above) -> trimmer (top row) -> -in (pin 2).
# Both channels use the same offsets and the same tracks (customize()), so their stray
# capacitances match: with Q ~ 20 a small difference would shift one channel's phase.
FILTER = {   # role: (dx, dy, rot)
    "U": (0.0, 0.0, 0), "Cin": (-15.5, 2.0, 0), "Rin": (-11.5, 2.0, 0), "Rsh": (-9.0, 9.5, 270),
    "Ca": (-6.5, 6.5, 0), "Cb": (-6.5, -0.635, 0), "R3": (4.5, -9.0, 90), "RV": (1.0, -11.0, 0),
    "Cp": (1.5, -4.2, 0), "Cn": (-0.5, 4.2, 0),
}
CHANNELS = [   # origin (op-amp centre), refs by role, net prefix
    ((40.0, 58.0), dict(U="U7", Cin="C17", Rin="R1", Rsh="R2", Ca="C18", Cb="C19", R3="R3", RV="RV1",
                        Cp="C23", Cn="C24"), "SIN"),
    ((66.0, 58.0), dict(U="U18", Cin="C20", Rin="R4", Rsh="R5", Ca="C21", Cb="C22", R3="R6", RV="RV2",
                        Cp="C46", Cn="C47"), "COS"),
]
for (ox, oy), refs, _ in CHANNELS:
    for role, (dx, dy, rot) in FILTER.items():
        PLACE[refs[role]] = (ox + dx, oy + dy, rot, "F")

# X / Y summer networks left of U13: 49.9k, 10k, 20k (-2V5) in a column, feedback 20k
PLACE.update(row(112.0, 26.0, [("R11", 90), ("R12", 90), ("R13", 90)], 3.0))
PLACE.update(row(112.0, 38.0, [("R16", 90), ("R17", 90), ("R18", 90)], 3.0))
PLACE["R14"] = (124.0, 22.0, 0, "F")
PLACE["R19"] = (124.0, 42.0, 0, "F")

NET_COLORS = [
    ("SIN", "#9b30d9", "sine / cosine"), ("COS", "#9b30d9", "sine / cosine"),
    ("NSIN", "#9b30d9", "sine / cosine"),
    ("X_", "#1a9850", "X / Y analog"), ("Y_", "#1a9850", "X / Y analog"),
    ("SCK", "#e66101", "SPI, LDAC, mux"), ("MOSI", "#e66101", "SPI, LDAC, mux"),
    ("CS_", "#e66101", "SPI, LDAC, mux"), ("LDAC", "#e66101", "SPI, LDAC, mux"),
    ("MUX", "#e66101", "SPI, LDAC, mux"),
]


def filter_tracks(ctx, origin, refs, sig, w=0.25):
    """The tracks of one filter channel (locked), the same for both channels."""
    ox, oy = origin

    def P(role, num):
        return ctx.pad(refs[role], num)

    def o(dx, dy):
        return (round(ox + dx, 4), round(oy + dy, 4))

    n = f"/{sig}_"
    ctx.track(n + "AC", [P("Cin", "2"), P("Rin", "1")], w)
    # N1: vertical node at x -9, from Cb down past Rin and Ca to the shunt resistor
    ctx.track(n + "N1", [P("Cb", "1"), o(-9, -0.635), o(-9, 2.0), o(-9, 6.5), P("Rsh", "1")], w)
    ctx.track(n + "N1", [P("Rin", "2"), o(-9, 2.0)], w)
    ctx.track(n + "N1", [P("Ca", "1"), o(-9, 6.5)], w)
    ctx.track("GND", [P("Rsh", "2"), o(-9, 12.0)], w)
    ctx.via(*o(-9, 12.0), "GND")
    # -in: trimmer wiper + end, down the left of the op-amp, Cb joins
    inv_x = P("RV", "3")[0]
    ctx.track(n + "INV", [P("RV", "2"), P("RV", "3"), (inv_x, oy - 0.635), P("U", "2")], w)
    ctx.track(n + "INV", [P("Cb", "2"), (inv_x, oy - 0.635)], w)
    # feedback: R3 top -> trimmer end
    t = P("R3", "2")
    ctx.track(n + "T", [t, (t[0], P("RV", "1")[1]), P("RV", "1")], w)
    # output A: Ca -> right of the op-amp -> up to R3; pin 6 joins
    ctx.track(n + "A", [P("Ca", "2"), o(4.5, 6.5), o(4.5, 0.635), P("R3", "1")], w)
    ctx.track(n + "A", [P("U", "6"), o(4.5, 0.635)], w)
    # +in to GND
    ctx.track("GND", [P("U", "3"), o(-3.8, 0.635), o(-3.8, 3.2)], w)
    ctx.via(*o(-3.8, 3.2), "GND")


def customize(board, ctx):
    """Pre-draw (locked) the links between two pins of one part on the same net.
    Freerouting 2.5 leaves such nets unrouted (seen with the trimmers' wiper + end pin and
    J2's two +5V pins); once the pins are joined it routes the rest of the net normally."""
    for ref, a, b, net, w in (("J2", "19", "20", "+5V", 0.6),):
        ctx.track(net, [ctx.pad(ref, a), ctx.pad(ref, b)], w)
    # the filter channels (they include the trimmers' wiper + end links); no foreign tracks
    # under them on In2 and the bottom (their own tracks are on top; vias stay allowed)
    for (ox, oy), refs, sig in CHANNELS:
        filter_tracks(ctx, (ox, oy), refs, sig)
        for layer in (ctx.pcbnew.In2_Cu, ctx.pcbnew.B_Cu):
            ctx.add_track_keepout(ctx.rect_poly(ox - 17.5, oy - 14.0, ox + 6.0, oy + 13.0), layer,
                                  f"{sig} filter: no other tracks")
    # square waves from U6: SIN straight to its channel, COS below the SIN channel and up
    # through the gap between the channels, so it never crosses a filter
    (sx, sy), (cx, cy) = (o for o, _, _ in CHANNELS)
    s6, c4 = ctx.pad("U6", "6"), ctx.pad("U6", "4")
    sin_in, cos_in = ctx.pad("C17", "1"), ctx.pad("C20", "1")
    ctx.track("/SIN_SQ_C", [s6, (20.0, s6[1]), (20.0, sin_in[1]), sin_in], 0.25)
    ctx.track("/COS_SQ_C", [c4, (21.5, c4[1]), (21.5, sy + 14.5), (cx - 18.5, sy + 14.5),
                            (cx - 18.5, cos_in[1]), cos_in], 0.25)
    # filter outputs leave at the top: SIN_A over TP1 and above the COS channel to the
    # inverter (R9), COS_A to TP2; the router takes them on from there
    top = sy - 15.0
    r9 = ctx.pad("R9", "1")
    ctx.track("/SIN_A", [ctx.pad("R3", "1"), ctx.pad("TP1", "1"), (ctx.pad("TP1", "1")[0], top),
                         (r9[0], top), r9], 0.25)
    ctx.track("/COS_A", [ctx.pad("R6", "1"), ctx.pad("TP2", "1")], 0.25)
    sin_to_mux(ctx)
    # GND pins whose pour piece is too small for a stitching via once routed (between an
    # IC's pins): a track straight out of the part to a GND via, before routing
    for ref, num, (ux, uy) in (("U12", "12", (1, 0)),):
        px, py = ctx.pad(ref, num)
        vx, vy = px + ux * 1.65, py + uy * 1.65
        ctx.track("GND", [(px, py), (vx, vy)], 0.3)
        ctx.via(vx, vy, "GND")


def sin_to_mux(ctx):
    """SIN_A from the y-43 line to the mux's sine inputs (U9 pin 4; the router links pins
    4-7 and 12), on In2 past the inverter: Freerouting didn't find this one by itself."""
    p4 = ctx.pad("U9", "4")
    ctx.track("/SIN_A", [(73.175, 43.0), (76.0, 43.0)], 0.25)
    ctx.via(76.0, 43.0, "/SIN_A")
    ctx.track("/SIN_A", [(76.0, 43.0), (76.0, 58.0), (83.0, 65.0), (83.0, p4[1])], 0.25,
              layer=ctx.pcbnew.In2_Cu)
    ctx.via(83.0, p4[1], "/SIN_A")
    ctx.track("/SIN_A", [(83.0, p4[1]), p4], 0.25)
