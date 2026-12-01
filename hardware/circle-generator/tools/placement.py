"""Board outline and part placement for circle-generator.kicad_pcb.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

4 layers: In1 is a solid GND plane under the whole analog chain, In2 carries signals,
GND pours on top and bottom.

  +------------------------------------------------------------+
  | J1 power in, +-12 V LDOs, +5VA       summers U13      BNC X ->
  | ------------------------------- SIN_A line -----------      |
  |      SIN filter | COS filter    inverter U8           BNC Y ->
  |  U6 (identical copies)          mux U9  DAC8812 U10   BNC Z ->
  | J2                REF U5        I/V U11 (below U10)   J6    |
  | (controller)                    MCP4922 U12            disp. |
  |                3V3   blanking logic, spot killer, JP1        |
  +------------------------------------------------------------+

Power comes from the power board (hardware/power) on J1. The two filter channels are
identical copies, side by side (FILTER, CHANNELS). BNCs face right; their housing front
(12.7 mm from the centre pin) sits on the board edge.
"""
BOARD_W = 140.0
BOARD_H = 88.0
CORNER_R = 2.0
COPPER_LAYERS = 4
ZONES = [("F.Cu", "GND"), ("In1.Cu", "GND"), ("B.Cu", "GND")]
PLANE_LAYERS = "In1"            # autorouter keeps signals off the GND plane

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),
    ("Power", 0.4, 0.2, 0.6, 0.3),     # 0.4 mm: plenty for the < 0.5 A here
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+15V", "-15V", "+12V", "-12V", "+5V", "+5VA", "+3V3")]
STITCH_VIA = (0.6, 0.3)
# GND pads of ICs, connectors and capacitors connect to the pours solid: short return
# paths for the decoupling caps, and no thermal spokes starved between tracks
FULL_GND_PREFIXES = ("U", "J", "C")

# JLC assembly: corrections on top of export_fab.py's per-package table, for parts whose
# JLC model sits differently (seen in JLC's preview, 2026-12-01)
JLC_ROTATION = {
    "U14": 90,      # 74LVC2G17 (C10429): model lay across the pads, pin 1 top right
    "U15": 270,     # 74LVC1G123 SSOP-8 (C123302): leads top/bottom, pin 1 bottom left
}

BNC_X = BOARD_W - 12.7          # centre pin x: housing front on the right edge

PLACE = {
    # ---------------------------------------------------------------- power in (top left)
    "J1": (10.0, 6.0, 0, "F"),               # JST XH 5: +5V GND +15V GND -15V
    "C1": (12.0, 12.0, 0, "F"),              # +5V bulk
    "C2": (25.0, 6.0, 90, "F"), "U1": (30.0, 6.0, 0, "F"),          # +15 -> +12
    "C4": (36.0, 6.0, 90, "F"), "C6": (39.0, 6.0, 90, "F"),
    "C3": (25.0, 14.0, 90, "F"), "U2": (30.0, 14.0, 0, "F"),        # -15 -> -12
    "C5": (36.0, 14.0, 90, "F"), "C7": (39.0, 14.0, 90, "F"),
    "FB2": (46.0, 6.0, 0, "F"), "C12": (50.0, 6.0, 90, "F"), "C13": (53.0, 6.0, 90, "F"),

    # ---------------------------------------------------------------- controller link, square waves
    # J2 on the left edge: its square-wave pins (top) face U6, its SPI / mux / LDAC /
    # SYNC / BLANK pins (bottom) leave below the filters
    "J2": (4.5, 48.0, 0, "F"),
    "U6": (16.0, 38.0, 0, "F"),              # 74LVC2G04 from +2V5
    "C16": (16.0, 33.5, 0, "F"),
    # reference
    "U5": (30.0, 60.0, 0, "F"),
    "C33": (24.0, 60.0, 90, "F"), "C35": (36.0, 57.0, 90, "F"), "C34": (36.0, 63.0, 90, "F"),

    # filters: see FILTER below (two identical channels, placed and routed as copies)

    # ---------------------------------------------------------------- inverter, -2.5 V
    "R9": (80.0, 21.0, 0, "F"),              # SIN_A in: end of the SIN_A line
    "R10": (86.0, 21.0, 0, "F"),
    "U8": (86.0, 26.0, 0, "F"),
    "R7": (93.0, 21.0, 0, "F"), "R8": (93.0, 23.5, 0, "F"),
    "C37": (82.0, 30.5, 0, "F"), "C38": (90.0, 30.5, 0, "F"),

    # ---------------------------------------------------------------- mux, size DAC, I/V
    "U9": (92.0, 42.0, 0, "F"),              # DG409
    "C25": (86.0, 49.0, 90, "F"), "C26": (98.0, 49.0, 90, "F"),
    # DAC8812 turned 90 deg: its analog pins (1-8: X on the left, Y on the right) face down to
    # the I/V op-amp U11 right below it (A = X left, B = Y right), digital pins face up
    "U10": (104.0, 42.0, 90, "F"),           # DAC8812
    "C27": (101.5, 35.3, 0, "F"), "C28": (105.5, 35.3, 0, "F"),   # VDD: 10 nF + 1 uF
    "U11": (104.0, 52.0, 0, "F"),            # current-to-voltage
    "C31": (100.5, 47.3, 0, "F"), "C32": (107.5, 47.3, 0, "F"),   # 6.8 pF across RFB
    "C29": (110.0, 51.0, 90, "F"), "C30": (110.0, 54.5, 90, "F"),
    # position DAC
    "U12": (104.0, 60.0, 0, "F"),            # MCP4922
    "C36": (98.0, 60.0, 90, "F"),

    # ---------------------------------------------------------------- summers, outputs
    "U13": (112.0, 19.0, 0, "F"),
    "C39": (112.0, 14.5, 0, "F"), "C40": (112.0, 23.5, 0, "F"),
    "R14": (106.0, 15.0, 0, "F"),            # X feedback
    "R19": (106.0, 23.0, 0, "F"),            # Y feedback
    "R15": (119.0, 16.0, 0, "F"),            # X 100R
    "R20": (119.0, 30.0, 0, "F"),            # Y 100R
    "J3": (BNC_X, 16.0, 270, "F"),           # X (below the corner hole)
    "J4": (BNC_X, 34.0, 270, "F"),           # Y
    "J5": (BNC_X, 52.0, 270, "F"),           # Z
    "J6": (126.0, 66.0, 0, "F"),             # 2x5 display interface

    # ---------------------------------------------------------------- blanking (bottom)
    "U4": (60.0, 80.0, 0, "F"),              # +3V3 LDO
    "C14": (56.0, 80.0, 90, "F"), "C15": (64.0, 80.0, 90, "F"),
    "U14": (72.0, 78.0, 0, "F"), "R21": (68.0, 75.0, 90, "F"), "R22": (68.0, 81.0, 90, "F"),
    "C41": (72.0, 84.0, 0, "F"),
    "U15": (84.0, 78.0, 0, "F"), "R23": (82.0, 72.0, 0, "F"), "C43": (88.0, 72.0, 0, "F"),
    "C42": (84.0, 84.0, 0, "F"),
    "U16": (96.0, 78.0, 0, "F"), "C44": (96.0, 84.0, 0, "F"),
    "U17": (106.0, 78.0, 0, "F"), "C45": (106.0, 84.0, 0, "F"),
    "JP1": (116.0, 74.0, 0, "F"), "R24": (112.0, 84.0, 0, "F"),
    "R25": (112.0, 70.0, 0, "F"),            # BLANK_OUT 100R
    "R26": (100.0, 70.0, 0, "F"),            # SYNC_OUT 100R

    # ---------------------------------------------------------------- test points, holes
    "TP1": (47.0, 25.8, 0, "F"),             # SIN_A, between the channels, level with R3
    "TP2": (73.5, 25.8, 0, "F"),             # COS_A, level with R6
    "TP3": (92.0, 33.0, 0, "F"),             # NSIN_A
    "TP4": (86.0, 55.0, 0, "F"),             # X_REF
    "TP5": (98.0, 55.0, 0, "F"),             # Y_REF
    "TP6": (52.0, 50.0, 0, "F"),             # GND, below the filters
    "TP7": (120.0, 72.0, 0, "F"),            # GND
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}
# X / Y summer networks left of U13: 49.9k (shape), 10k (position), 20k (-2V5)
for i, ref in enumerate(("R11", "R12", "R13")):
    PLACE[ref] = (97.0 + 3.0 * i, 14.0, 90, "F")
for i, ref in enumerate(("R16", "R17", "R18")):
    PLACE[ref] = (97.0 + 3.0 * i, 26.0, 90, "F")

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
    ((40.0, 34.0), dict(U="U7", Cin="C17", Rin="R1", Rsh="R2", Ca="C18", Cb="C19", R3="R3", RV="RV1",
                        Cp="C23", Cn="C24"), "SIN"),
    ((66.0, 34.0), dict(U="U18", Cin="C20", Rin="R4", Rsh="R5", Ca="C21", Cb="C22", R3="R6", RV="RV2",
                        Cp="C46", Cn="C47"), "COS"),
]
for (ox, oy), refs, _ in CHANNELS:
    for role, (dx, dy, rot) in FILTER.items():
        PLACE[refs[role]] = (ox + dx, oy + dy, rot, "F")

# The SIN_A line runs above both filter channels, SIN_LINE_DY above their op-amps: 2.5 mm
# clear of the channel keepouts, so supply tracks can still cross into the channels by via.
SIN_LINE_DY = 16.5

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
    top = sy - SIN_LINE_DY
    r9 = ctx.pad("R9", "1")
    ctx.track("/SIN_A", [ctx.pad("R3", "1"), ctx.pad("TP1", "1"), (ctx.pad("TP1", "1")[0], top),
                         (r9[0], top), r9], 0.25)
    ctx.track("/COS_A", [ctx.pad("R6", "1"), ctx.pad("TP2", "1")], 0.25)
    sin_to_mux(ctx)
    # GND pins of the ICs: a short track straight out of the part to a GND via, before
    # routing. Otherwise their pour piece between the pins can end up too small for a
    # stitching via, and the pin isn't grounded (seen on U6, U10, U12). The filter
    # op-amps' +inputs already have theirs (filter_tracks).
    pcbnew = ctx.pcbnew
    fanouts = [("C36", "2", (0, -1))]
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        if not ref.startswith("U") or ref in ("U7", "U18"):
            continue
        cx, cy = pcbnew.ToMM(fp.GetPosition().x), pcbnew.ToMM(fp.GetPosition().y)
        for pad in fp.Pads():
            if pad.GetNetname() != "GND" or pad.HasHole():
                continue
            px, py = pcbnew.ToMM(pad.GetPosition().x), pcbnew.ToMM(pad.GetPosition().y)
            dx, dy = px - cx, py - cy
            if abs(dx) < 0.3 and abs(dy) < 0.3:
                continue                    # a centre pad
            # out along the pad's long side (the pin's direction), away from the body
            bb = pad.GetBoundingBox()
            if bb.GetWidth() >= bb.GetHeight():
                fanouts.append((ref, pad.GetNumber(), ((1 if dx > 0 else -1), 0)))
            else:
                fanouts.append((ref, pad.GetNumber(), (0, (1 if dy > 0 else -1))))
    keep_clear = sin_to_mux_path(ctx)
    for ref, num, (ux, uy) in fanouts:
        px, py = ctx.pad(ref, num)
        vx, vy = px + ux * 1.65, py + uy * 1.65
        if any(_seg_dist(vx, vy, *a, *b) < 0.9 for a, b in zip(keep_clear, keep_clear[1:])):
            continue                        # would sit on the pre-routed SIN_A line on In2
        ctx.track("GND", [(px, py), (vx, vy)], 0.3)
        ctx.via(vx, vy, "GND")


def _seg_dist(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    L = dx * dx + dy * dy
    t = 0.0 if L == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / L))
    return ((px - ax - t * dx) ** 2 + (py - ay - t * dy) ** 2) ** 0.5


def sin_to_mux_path(ctx):
    """The In2 part of sin_to_mux(): via by R9, down, diagonally to the via left of U9 pin 4."""
    top = CHANNELS[0][0][1] - SIN_LINE_DY
    r9, p4 = ctx.pad("R9", "1"), ctx.pad("U9", "4")
    vx, tx = r9[0] + 2.825, p4[0] - 2.525
    return [(vx, top), (vx, p4[1] - (tx - vx)), (tx, p4[1])]


def sin_to_mux(ctx):
    """SIN_A from the SIN_A line (above the filters) to the mux's sine inputs (U9 pin 4; the
    router links pins 4-7 and 12): a via next to R9, down on In2 and diagonally to a via
    beside pin 4. Freerouting didn't find this connection by itself."""
    top = CHANNELS[0][0][1] - SIN_LINE_DY
    r9, p4 = ctx.pad("R9", "1"), ctx.pad("U9", "4")
    vx, tx = r9[0] + 2.825, p4[0] - 2.525          # via by R9; via left of pin 4
    ctx.track("/SIN_A", [(r9[0], top), (vx, top)], 0.25)
    ctx.via(vx, top, "/SIN_A")
    ctx.track("/SIN_A", [(vx, top), (vx, p4[1] - (tx - vx)), (tx, p4[1])], 0.25,
              layer=ctx.pcbnew.In2_Cu)
    ctx.via(tx, p4[1], "/SIN_A")
    ctx.track("/SIN_A", [(tx, p4[1]), p4], 0.25)

# board label on the top silkscreen (gen_pcb LABEL), in a free spot
LABEL = (30.0, 70.0, 2.0)
