"""Board outline and part placement for sid-sd.kicad_pcb: hardware/sid with a microSD socket.

The socket is at the left edge between J1 and J5; the card goes in from the left and stands out about
3.5 mm there. Only C2 made room for it. J5 is three pins now, GP1 where it was. All else, outline, holes and connectors, is where it is on 0.1,
so the board fits the case the same way; the left edge faces its inside.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

80 x 72 mm: it fits in the case behind the controller, turned so its right edge, with the
line out and the USB-C, faces the case's left wall. The ZIF socket (3M 228-1277) takes a
25 x 64 mm column in the middle, its lever end at the top edge (a plain DIP-28 socket fits
the same holes).

  +----------------------------------------------+
  |      JP2 C10 +--------+ JP4 J2 +5V  boost L1 D1|
  |  J1  JP3 C11 | lever  |  VDD/VCC   LC          |
  | (rib-    C8  |  cam   |  caps FB1  L78L12 78L09|
  |  bon)    C9  |--------|  audio     JP1         |
  |    R1-R5 TP1 |  ZIF   |  RV1        line out J3 ->
  |  C1 C3 U3    | socket |  PAM8302               |
  <- J7 U2 (data)|        |             USB-C J6 ->
  | J5 GP1       +--------+  J4 speaker     F2 D2  |
  +----------------------------------------------+

2 layers, GND poured on both. The 595s sit left of the socket: U3's address lines go
straight across to pins 9-13, U2's data lines run under the socket to pins 15-22.
"""
BOARD_W = 80.0
BOARD_H = 72.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),    # 0.2 mm fits the MSOP-8 pitch without necking
    ("Power", 0.4, 0.2, 0.6, 0.3),
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+5V", "/+5V_EXT", "/+5V_USB", "/VBUS", "+5VA", "+3V3", "/VBOOST",
                                            "/SW", "+15V", "+12V", "+9V", "/VDD", "/SPK_P", "/SPK_N")]
FULL_GND_PREFIXES = ("U", "J", "C")
FULL_GND_REFS = ("R15", "R16")    # CC pull-downs beside the USB-C: no room for two thermal spokes

SID = (28.0, 25.0)              # ZIF pin 1; pins 1-14 run down at x, 15-28 up at x + 15.24.
                                # Its body: x - 5.5 .. x + 19.6, y - 23.4 .. y + 40.3 (lever end up)
PLACE = {
    # ribbon from the controller's J4 (pin 1 at the top) and the button header
    "J1": (7.0, 14.0, 0, "F"),
    "C1": (10.0, 42.0, 90, "F"),
    "J5": (11.54, 69.5, 90, "F"),
    # filter caps for pins 1-4, with the 8580 jumpers, in the strip left of the socket
    "JP2": (15.0, 9.0, 90, "F"), "JP3": (15.0, 13.0, 90, "F"),
    "C10": (21.0, 10.0, 90, "F"), "C11": (21.0, 14.0, 90, "F"),
    "C8": (21.0, 18.5, 90, "F"), "C9": (21.0, 22.5, 90, "F"),
    # PHI2 / CS# series resistors and pull-ups, RES# pull-down
    "R4": (15.5, 27.5, 0, "F"),              # OE# pull-up
    "R1": (20.5, 27.5, 0, "F"),              # PHI2 33 ohm
    "R3": (15.5, 30.5, 0, "F"),              # CS# pull-up
    "R2": (20.5, 30.5, 0, "F"),              # CS# 33 ohm
    "TP1": (15.5, 33.6, 0, "F"),
    "R5": (20.5, 33.5, 0, "F"),              # RES# pull-down
    # shift registers: U3 (address) beside pins 5-13, U2 (data) below it
    "C3": (18.5, 36.2, 0, "F"), "U3": (18.5, 43.0, 0, "F"),
    "C2": (13.6, 47.6, 90, "F"), "U2": (18.5, 55.0, 0, "F"),
    # the card, its slot to the left, and its parts above it
    "J7": (6.65, 57.8, 90, "F"),
    "C25": (3.2, 49.4, 0, "F"), "C26": (7.6, 49.4, 0, "F"),
    # pull-ups in the order of the socket's pins, 8 to 1, so their tracks nest
    "R19": (2.0, 45.9, 90, "F"), "R23": (4.2, 45.9, 90, "F"), "R18": (6.6, 45.9, 90, "F"),
    "R17": (8.8, 45.9, 90, "F"), "R20": (11.0, 45.9, 90, "F"),
    "D3": (17.0, 64.0, 0, "F"), "R24": (20.2, 64.0, 0, "F"),      # activity LED
    "R21": (3.0, 41.5, 0, "F"), "R22": (3.0, 39.3, 0, "F"),
    # the SID in its ZIF socket
    "U1": (*SID, 0, "F"),
    "C4": (49.0, 24.5, 90, "F"), "C5": (52.0, 24.0, 90, "F"),          # VDD (pin 28)
    "C12": (49.0, 29.0, 90, "F"),                                       # EXT IN (pin 26)
    "C6": (49.0, 33.0, 90, "F"), "C7": (52.0, 33.0, 90, "F"),          # VCC (pin 25)
    "FB1": (55.0, 33.0, 90, "F"),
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
    # audio: SID_OUT (pin 27) front end beside the VDD caps; line out and USB-C on the right edge
    "R10": (49.0, 37.5, 90, "F"),
    "C20": (52.5, 28.5, 0, "F"),
    "R11": (56.0, 28.5, 90, "F"),
    "R12": (58.0, 35.5, 0, "F"),
    "TP3": (55.5, 25.0, 0, "F"),
    "J3": (71.3, 40.0, 180, "F"),
    "RV1": (58.0, 40.0, 0, "F"),
    "R13": (50.0, 46.0, 0, "F"), "C21": (54.0, 46.0, 0, "F"),
    "R14": (50.0, 49.0, 0, "F"), "C22": (54.0, 49.0, 0, "F"),
    "U7": (60.0, 47.5, 0, "F"),
    "C23": (58.0, 53.0, 0, "F"), "C24": (62.0, 53.0, 0, "F"),
    "R6": (50.0, 52.0, 0, "F"),              # AMP_EN pull-down
    "J4": (52.0, 62.0, 0, "F"),              # speaker
    "J6": (75.8, 51.5, 90, "F"),
    "F2": (68.0, 58.5, 90, "F"), "D2": (64.0, 58.5, 90, "F"),
    "R15": (67.5, 52.0, 0, "F"), "R16": (67.5, 54.5, 0, "F"),
    # mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}

# JLC's part models, checked in their assembly preview (export_fab.py adds these to its defaults)
JLC_ROTATION = {
    "U4": 90,       # MT3608 SOT-23-6 (C84817): model lay across the pads, pin 1 top right
    "U6": 180,      # 78L09 SOT-89 (C22458782): tab on the pin side, pin 1 bottom right (U5's L78L12 is fine)
}

NET_COLORS = [
    ("PHI2", "#9b30d9", "PHI2 / CS#"), ("CS#", "#9b30d9", "PHI2 / CS#"),
    ("SD_", "#1f6fd1", "SD card"),
    ("SW", "#e66101", "boost switch node"),
    ("SID_OUT", "#1a9850", "audio"), ("AUDIO", "#1a9850", "audio"),
]

# board label on the top silkscreen (gen_pcb LABEL), in a free spot
LABEL = (61.0, 68.0, 1.3)
SILK = [("Arcade scope clock SID sound board with SD card v0.2", 48.5, 68.5, 1.0, "B"),
        ("SD", 17.0, 65.9, 1.0, "F")]     # the LED
TITLE_AT = (48.5, 68.5)          # bottom title: under the label it ran into H4


def customize(board, ctx):
    """GND pins of the ICs out to a via before routing (as on the controller), so
    no pour piece at a pin ends up boxed in by signal tracks. Each pin gets a short track
    1.65 mm straight out of the package and a via."""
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
    # the socket's GND: pin 6 and the shield out to vias, as its signals box them in
    for (x0, y0), x1 in (((1.2, 55.405), 3.1), ((1.325, 63.365), 3.1), ((12.025, 60.04), 10.3), ((12.025, 54.07), 10.3)):
        ctx.track("GND", [(x0, y0), (x1, y0)], 0.3)
        ctx.via(x1, y0, "GND")
    # two GND pads whose piece of the pour the router's tracks cut off
    for ref, dx, dy in (("C2", 0.0, -1.3), ("R15", 0.0, -1.3)):
        x0, y0 = ctx.pad(ref, "2")
        ctx.track("GND", [(x0, y0), (x0 + dx, y0 + dy)], 0.3)
        ctx.via(x0 + dx, y0 + dy, "GND")
    # the socket's name: right of it there are the 595s, left the board's edge
    board.FindFootprintByReference("J7").Reference().SetPosition(ctx.mm(9.0, 65.9))
    board.FindFootprintByReference("J7").Reference().SetTextAngleDegrees(0)
