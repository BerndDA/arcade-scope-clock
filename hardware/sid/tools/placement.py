"""Board outline and part placement for sid.kicad_pcb.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

80 x 64 mm: it fits in the case behind the controller (free area about 85 x 87 mm),
turned so its right edge, with the line out and the USB-C, faces the case's left wall.

  +----------------------------------------------+
  | JP2 JP3       JP4 J2 +5V  boost   L1  D1      |
  | J1     filter +-------+ VDD caps   LC         |
  | (ribbon caps  |  SID  | +5VA   L78L12 78L09   |
  |  from   R's   | socket| audio  JP1            |
  |  J4)   U3     |       | RV1          line out J3 ->
  |        (addr) +-------+ PAM8302               |
  | J5 buttons  J4 speaker  U2 (data)    USB-C J6 ->
  +----------------------------------------------+

2 layers, GND poured on both. Logic on the left, the SID in the middle, its supplies
top right and the audio below them: the boost's switch node (L1, D1, U4) stays at the
top edge, away from the audio path.
"""
BOARD_W = 80.0
BOARD_H = 64.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),    # 0.2 mm fits the MSOP-8 pitch without necking
    ("Power", 0.4, 0.2, 0.6, 0.3),
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+5V", "/+5V_EXT", "/+5V_USB", "/VBUS", "+5VA", "+3V3", "/VBOOST",
                                            "/SW", "+15V", "+12V", "+9V", "/VDD", "/SPK_P", "/SPK_N")]
FULL_GND_PREFIXES = ("U", "J", "C")
FULL_GND_REFS = ("R15", "R16")    # CC pull-downs beside the USB-C: no room for two thermal spokes

SID = (28.0, 8.0)               # pin 1; pins 1-14 run down at x, 15-28 up at x + 15.24
PLACE = {
    # ribbon from the controller's J4 (pin 1 at the top) and the button header
    "J1": (7.0, 14.0, 0, "F"),
    "C1": (10.0, 42.0, 90, "F"),
    "R4": (17.0, 19.0, 0, "F"),              # OE# pull-up
    "R1": (17.0, 22.0, 0, "F"),              # PHI2 33 ohm
    "R2": (17.0, 25.0, 0, "F"),              # CS# 33 ohm
    "R3": (17.0, 28.0, 0, "F"),              # CS# pull-up
    "TP1": (21.0, 22.0, 0, "F"),
    "J5": (9.0, 60.0, 90, "F"),
    # shift registers: U3 (address) beside the socket's A0-A4, U2 (data) below its D0-D7
    "U3": (20.0, 38.0, 0, "F"), "C3": (15.0, 40.0, 90, "F"),
    "U2": (36.0, 50.0, 270, "F"), "C2": (42.5, 52.0, 90, "F"),
    "R5": (24.5, 24.0, 90, "F"),             # RES# pull-down
    # the SID and its filter caps (pins 1-4 at the top of the left row)
    "U1": (*SID, 0, "F"),
    "C10": (20.5, 9.3, 90, "F"), "C8": (23.5, 9.3, 90, "F"),
    "C11": (20.5, 14.4, 90, "F"), "C9": (23.5, 14.4, 90, "F"),
    "JP2": (15.0, 4.0, 90, "F"), "JP3": (21.5, 4.0, 90, "F"),
    "C4": (47.5, 11.0, 90, "F"), "C5": (51.5, 12.0, 90, "F"),          # VDD (pin 28)
    "C12": (47.5, 15.0, 90, "F"),                                       # EXT IN (pin 26)
    "C6": (47.5, 19.0, 90, "F"), "C7": (50.5, 19.0, 90, "F"),          # VCC (pin 25)
    "FB1": (54.0, 18.5, 90, "F"),
    # 5 V in (J2 from the power board, JP4 picks it or the USB-C) and the VDD supply
    "JP4": (51.5, 2.8, 0, "F"),              # 1-2 J2 (pin 1 at the top), 2-3 USB-C
    "J2": (57.0, 4.5, 0, "F"),
    "C13": (64.5, 5.0, 90, "F"),
    "L1": (70.0, 5.5, 0, "F"),
    "C14": (59.0, 11.0, 90, "F"),
    "U4": (64.0, 11.0, 0, "F"),
    "D1": (70.0, 11.0, 0, "F"),
    "C15": (75.5, 10.5, 90, "F"),
    "R7": (61.5, 16.0, 90, "F"), "R8": (64.0, 16.0, 90, "F"),
    "L2": (70.5, 16.0, 0, "F"), "C16": (75.5, 16.5, 90, "F"),
    "C17": (58.0, 22.0, 90, "F"),
    "U5": (63.0, 22.0, 0, "F"), "C18": (67.5, 22.0, 90, "F"),
    "U6": (72.5, 22.0, 0, "F"), "C19": (77.5, 22.0, 90, "F"),
    "JP1": (60.0, 28.0, 90, "F"), "TP2": (68.5, 28.0, 0, "F"),
    # audio; line out and USB-C on the right edge (openings outwards)
    "R10": (47.5, 24.0, 90, "F"),
    "C20": (51.0, 26.0, 0, "F"),
    "R11": (54.0, 29.0, 90, "F"),
    "R12": (56.0, 32.5, 0, "F"),
    "TP3": (50.5, 30.0, 0, "F"),
    "J3": (71.3, 40.0, 180, "F"),
    "RV1": (58.0, 40.0, 0, "F"),
    "R13": (50.0, 46.0, 0, "F"), "C21": (54.0, 46.0, 0, "F"),
    "R14": (50.0, 49.0, 0, "F"), "C22": (54.0, 49.0, 0, "F"),
    "U7": (60.0, 47.5, 0, "F"),
    "C23": (58.0, 53.0, 0, "F"), "C24": (62.0, 53.0, 0, "F"),
    "R6": (50.0, 52.0, 0, "F"),              # AMP_EN pull-down
    "J4": (32.0, 59.5, 0, "F"),              # speaker
    "J6": (75.8, 51.5, 90, "F"),
    "F2": (68.0, 58.5, 90, "F"), "D2": (64.0, 58.5, 90, "F"),
    "R15": (67.5, 52.0, 0, "F"), "R16": (67.5, 54.5, 0, "F"),
    # mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}

NET_COLORS = [
    ("PHI2", "#9b30d9", "PHI2 / CS#"), ("CS#", "#9b30d9", "PHI2 / CS#"),
    ("SW", "#e66101", "boost switch node"),
    ("SID_OUT", "#1a9850", "audio"), ("AUDIO", "#1a9850", "audio"),
]

# board label on the top silkscreen (gen_pcb LABEL), in a free spot
LABEL = (50.0, 61.0, 1.3)
TITLE_AT = (62.0, 33.5)          # bottom title: under the label it ran over J4's pads


def customize(board, ctx):
    """GND pins of the ICs out to a via before routing (as on the controller): otherwise
    the pour piece at a pin can end up boxed in by signal tracks, with no room for a
    stitching via (the PAM8302's pin 7 was, once, fenced in by its own +5V track).
    Each pin gets a short track 1.65 mm straight out of the package and a via."""
    from board import ORIGIN
    pcbnew = ctx.pcbnew
    for ref, num in (("U7", "7"), ("U2", "8"), ("U3", "8")):
        pos = board.FindFootprintByReference(ref).GetPosition()
        cx, cy = pcbnew.ToMM(pos.x) - ORIGIN[0], pcbnew.ToMM(pos.y) - ORIGIN[1]
        px, py = ctx.pad(ref, num)
        ox, oy = px - cx, py - cy
        if abs(ox) >= abs(oy):
            end = (px + (1.65 if ox > 0 else -1.65), py)
        else:
            end = (px, py + (1.65 if oy > 0 else -1.65))
        ctx.track("GND", [(px, py), end], 0.3)
        ctx.via(*end, "GND")
