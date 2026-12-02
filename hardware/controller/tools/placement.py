"""Board outline and part placement for controller.kicad_pcb.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

Signals flow left to right: Pico 2 W | 74HCT541 buffers | 33 ohm series resistors |
2x10 IDC to the circle generator. The Pico is turned 180 degrees, so its GP2-GP15
column faces the buffers: the square waves, SYNC, BLANK and LDAC run short and straight
to U2 (bottom), and only SPI and VSYS cross under the module. Its USB socket faces the
bottom edge. J1 has the same orientation as the circle generator's J2 (pin 1 at the top), so
the ribbon runs flat between the plugs, without a twist.
Encoder and I2C headers are on the top edge, the 2x8 expansion header on the bottom edge.
No case design yet: M3 holes in the corners, size to be revisited with the case.
"""
BOARD_W = 82.0
BOARD_H = 62.0
CORNER_R = 2.0

# 0.2 mm default tracks fit the TSSOP-20 buffers' 0.65 mm pitch without the router
# necking them down (it did, to 0.11 mm, below JLC's 0.127 mm minimum)
NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),
    ("Power", 0.4, 0.2, 0.8, 0.4),
]

# GND pads of ICs, connectors and capacitors connect to the pours solid: no thermal
# spokes starved between tracks
FULL_GND_PREFIXES = ("U", "J", "C")

PICO = (27.78, 58.5)            # pin 1 (rotated 180): pins 1-20 run up at x, 21-40 at x - 17.78
U2 = (44.0, 44.0)               # fast signals: square waves, SYNC, BLANK, LDAC
U3 = (44.0, 22.0)               # SPI, chip selects, mux selects
J1 = (70.0, 25.14)              # pin 1: odd pins at x, even at x + 2.54, going down (as the generator's J2)
RX = 57.0                       # series resistor column

PLACE = {
    "U1": (*PICO, 180, "F"),
    "R1": (33.5, 33.0, 90, "F"),             # BLANK pull-down, between Pico and U2
    "D1": (36.0, 58.5, 0, "F"),              # +5 V -> VSYS (pin 39, bottom left of the Pico)
    "C2": (34.5, 54.5, 0, "F"),              # VSYS
    "U2": (*U2, 0, "F"),
    "U3": (*U3, 0, "F"),
    "C3": (44.0, 35.0, 0, "F"),
    "C4": (53.0, 13.0, 0, "F"),
    "J1": (*J1, 0, "F"),
    "C1": (63.5, 51.0, 90, "F"),             # +5 V bulk beside J1 pins 19/20
    # encoder header, pull-ups and debounce caps
    "J2": (34.0, 3.5, 270, "F"),
    "R2": (34.0, 9.0, 90, "F"), "R3": (37.0, 9.0, 90, "F"), "R4": (40.0, 9.0, 90, "F"),
    "C5": (43.0, 9.0, 90, "F"), "C6": (46.0, 9.0, 90, "F"), "C7": (49.0, 9.0, 90, "F"),
    # I2C header and pull-ups
    "J3": (58.0, 3.5, 270, "F"),
    "R5": (58.0, 9.0, 90, "F"), "R6": (61.0, 9.0, 90, "F"),
    # expansion header along the bottom edge, below the buffers (pin 1 at the left)
    "J4": (43.0, 58.5, 90, "F"),
    # mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}
# series resistors beside their buffer's outputs
for i in range(5):
    PLACE[f"R{10 + i}"] = (RX, U2[1] - 4.0 + 2.0 * i, 0, "F")
for i in range(6):
    PLACE[f"R{15 + i}"] = (RX, U3[1] - 5.0 + 2.0 * i, 0, "F")

# render_placement.py colours: the timing-critical nets first
NET_COLORS = [
    ("SIN_SQ", "#9b30d9", "square waves"), ("COS_SQ", "#9b30d9", "square waves"),
    ("SYNC", "#e66101", "SYNC / BLANK / LDAC"), ("BLANK", "#e66101", "SYNC / BLANK / LDAC"),
    ("LDAC", "#e66101", "SYNC / BLANK / LDAC"),
    ("VSYS", "#1a9850", "VSYS"),
]

# board label on the top silkscreen (gen_pcb LABEL), in a free spot
LABEL = (4.8, 31.0, 1.5, 90)      # left of the Pico, reading upwards
TITLE_AT = (47.0, 30.5)          # bottom title: the label corner is too narrow for it


def customize(board, ctx):
    """GND pins of the buffers out to a via before routing (as on the circle generator):
    otherwise the pour piece at a pin can end up boxed in by the input tracks, with no
    room for a stitching via (U2 pin 1 after J1 was turned). Pins 1 (G1), 10 (GND) and 19
    (G2) get a via 1.65 mm out; the unused inputs tied to GND sit next to pin 10 and join
    it along the pin row."""
    pcbnew = ctx.pcbnew
    for ref in ("U2", "U3"):
        fp = board.FindFootprintByReference(ref)
        cx = pcbnew.ToMM(fp.GetPosition().x)
        gnd = sorted((int(p.GetNumber()) for p in fp.Pads() if p.GetNetname() == "GND"))
        inputs = [n for n in gnd if 2 <= n <= 9]
        if inputs:
            ctx.track("GND", [ctx.pad(ref, str(min(inputs))), ctx.pad(ref, "10")], 0.25)
        for num in ("1", "10", "19"):
            px, py = ctx.pad(ref, num)
            ux = 1 if px > cx else -1
            ctx.track("GND", [(px, py), (px + ux * 1.65, py)], 0.3)
            ctx.via(px + ux * 1.65, py, "GND")
