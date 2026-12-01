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
  |     U6 -> SIN filter --+     |  mux U9 -> AD5415  | J6 display |
  |J2 ->      COS filter --+ U7  |   U10 -> I/V U11   |            |
  |(from controller)  REF U5     |  MCP4922 U12       |            |
  |                              |  blanking logic, spot killer    |
  +----------------------------------------------------------------+

The two filters are identical rows (SIN at y 52, COS at y 68) so their parasitics match.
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

    # ---------------------------------------------------------------- filters: identical rows
    # SIN row at y 52: 1uF, 12k, 59R (below), 2n2 x2, 82k, trimmer
    "C17": (24.0, 52.0, 0, "F"), "R1": (29.0, 52.0, 0, "F"), "R2": (34.0, 55.5, 90, "F"),
    "C18": (38.0, 50.0, 0, "F"), "C19": (38.0, 54.0, 0, "F"), "R3": (44.0, 50.0, 0, "F"),
    "RV1": (56.0, 52.0, 0, "F"),
    # COS row at y 68, same offsets
    "C20": (24.0, 68.0, 0, "F"), "R4": (29.0, 68.0, 0, "F"), "R5": (34.0, 71.5, 90, "F"),
    "C21": (38.0, 66.0, 0, "F"), "C22": (38.0, 70.0, 0, "F"), "R6": (44.0, 66.0, 0, "F"),
    "RV2": (56.0, 68.0, 0, "F"),
    "U7": (64.0, 60.0, 0, "F"),              # A = SIN filter, B = COS filter
    "C23": (64.0, 55.0, 0, "F"), "C24": (64.0, 65.0, 0, "F"),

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
    "TP1": (70.0, 50.0, 0, "F"),             # SIN_A
    "TP2": (70.0, 70.0, 0, "F"),             # COS_A
    "TP3": (90.0, 56.0, 0, "F"),             # NSIN_A
    "TP4": (96.0, 58.0, 0, "F"),             # X_REF
    "TP5": (96.0, 76.0, 0, "F"),             # Y_REF
    "TP6": (50.0, 60.0, 0, "F"),             # GND, near the filters
    "TP7": (130.0, 84.0, 0, "F"),            # GND
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}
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


def customize(board, ctx):
    """Pre-draw (locked) the links between two pins of one part on the same net.
    Freerouting 2.5 leaves such nets unrouted (seen with the trimmers' wiper + end pin and
    J2's two +5V pins); once the pins are joined it routes the rest of the net normally."""
    for ref, a, b, net, w in (("RV1", "2", "3", "/SIN_INV", 0.3), ("RV2", "2", "3", "/COS_INV", 0.3),
                              ("J2", "19", "20", "+5V", 0.6)):
        ctx.track(net, [ctx.pad(ref, a), ctx.pad(ref, b)], w)
    # GND pins whose pour piece is too small for a stitching via once routed (between an
    # IC's pins): a track straight out of the part to a GND via, before routing
    for ref, num, (ux, uy) in (("U12", "12", (1, 0)), ("U7", "3", (-1, 0)), ("U7", "5", (1, 0))):
        px, py = ctx.pad(ref, num)
        vx, vy = px + ux * 1.65, py + uy * 1.65
        ctx.track("GND", [(px, py), (vx, vy)], 0.3)
        ctx.via(vx, vy, "GND")
