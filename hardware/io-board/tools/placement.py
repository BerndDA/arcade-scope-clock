"""Board outline and part placement for io-board.kicad_pcb (routed: regenerating needs
gen_pcb.py --force, then route.py again).

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

60 x 32 mm, 2 layers, GND poured on both. No sensors on the board: it can sit anywhere in
the case, best near the power board and the SID board (short +5 V and audio cables).

  +-----------------------------------------------------------+
  | H1     J3 tube    J6 in    J7 SID   R9 C17  R4 R6      H2 |
  | C2              C16      Q2   Q1   C12 U6 (PCA9306)       |
  | U1   K1 (photo relay)  JP1  JP2   R8 R7   R5              |
  | R2 R1                                  C8 U5 PT2259 C10  L |
  | C1  J4 J1 J2 J9 J10 J8 J11 J12        R10 (vol)   C13   A |
  | H3  (eight 1x4 headers, pin 1 at the top)  J5 C9 R11 C11 H4|
  (L, A: the label, up the right edge)
  +-----------------------------------------------------------+
"""
BOARD_W = 60.0
BOARD_H = 32.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),    # 0.2 mm for the VSSOP-8 pitch
    ("Power", 0.8, 0.2, 0.6, 0.3),      # +5 V carries the SID board's ~0.5 A; the tube switch 0.5 A
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+5V", "/+5V_SID", "/TUBE_SW_A", "/TUBE_SW_B")]   # +3V3 (a few mA) stays Default: 0.8 mm would not reach the PCA9306's 0.25 mm pads
# AUDIO, VOL: keep them away from SDA/SCL and from K1's tracks in the placement
FULL_GND_PREFIXES = ("U", "J", "C")

# the PCA9306's VSSOP-8 has 0.5 mm pitch: its pads are closer than the Default class's 0.2 mm
DRU = """(version 1)
(rule "pins of the fine-pitch PCA9306"
  (constraint clearance (min 0.127mm))
  (condition "A.memberOfFootprint('U6') && B.memberOfFootprint('U6')"))
"""

PLACE = {
    # all eight 1x4 headers in one row along the bottom edge, pin 1 at the top, 3.65 mm apart
    # so Dupont housings fit side by side: J4 spare I/O; J1 in from the controller, J2, J9, J10
    # on at 3.3 V (RTC, light, temperature); J8, J11, J12 at 5 V
    "J4": (9.00, 20.0, 0, "F"),
    "J1": (12.65, 20.0, 0, "F"),
    "J2": (16.30, 20.0, 0, "F"),
    "J9": (19.95, 20.0, 0, "F"),
    "J10": (23.60, 20.0, 0, "F"),
    "J8": (27.25, 20.0, 0, "F"),
    "J11": (30.90, 20.0, 0, "F"),
    "J12": (34.55, 20.0, 0, "F"),
    # left column: the I/O expander, its pull-down and K1's LED resistor, the 3.3 V bulk cap
    "C2": (3.5, 8.5, 0, "F"), "U1": (3.0, 13.0, 90, "F"),
    "R2": (3.5, 17.6, 0, "F"), "R1": (3.5, 19.6, 0, "F"), "C1": (3.5, 22.5, 0, "F"),
    # the tube board's switch: K1 under J3, JP1 beside its contact
    "J3": (16.5, 6.0, 90, "F"), "K1": (13.5, 13.0, 0, "F"), "JP1": (22.0, 12.5, 0, "F"),
    # +5 V in (J6) and on to the SID board (J7), switched by Q2 (driven by Q1)
    "J6": (25.5, 6.0, 90, "F"), "C16": (25.5, 11.5, 0, "F"),
    "J7": (33.5, 6.0, 90, "F"), "JP2": (29.5, 15.0, 0, "F"),
    "Q2": (34.5, 12.5, 0, "F"), "R9": (38.6, 6.5, 90, "F"), "C17": (40.4, 6.5, 90, "F"),
    "Q1": (40.5, 12.5, 0, "F"), "R8": (38.8, 16.4, 0, "F"), "R7": (42.4, 16.0, 270, "F"),
    # I2C 3.3 <-> 5 V: the PCA9306 and its parts, top right
    "U6": (49.0, 13.0, 0, "F"), "C12": (52.3, 13.0, 90, "F"),
    "R4": (47.0, 9.5, 0, "F"), "R6": (50.8, 9.5, 0, "F"), "R5": (49.0, 17.0, 0, "F"),
    # volume, bottom right: J5 on the bottom edge (pin 1 left) to the SID board's RV1, the
    # PT2259 above it (pins 1-4 LIN, LOUT, VSS, SDA left; 8-5 RIN, ROUT, VDD, SCL right),
    # C8/R10 into LIN, C9 from LOUT, its supply filter (R11, C11, C13) and C10 on the right
    "J5": (39.5, 29.5, 90, "F"),
    "U5": (44.5, 22.0, 0, "F"),
    "C8": (38.5, 25.0, 90, "F"), "R10": (38.5, 21.0, 90, "F"), "C9": (44.0, 26.2, 0, "F"),
    "C10": (50.5, 20.0, 0, "F"), "C13": (50.5, 22.7, 0, "F"), "R11": (50.5, 25.5, 0, "F"),
    "C11": (50.0, 29.5, 0, "F"),
    # mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}

# Seen in JLC's preview (2026-12-18): its models of the TLP241A(TP1,F) (K1) and of the
# PCA9306DCUR (U6) lie a quarter turn counter-clockwise off KiCad's footprints (model pin 1
# bottom-left instead of top-left): CPL rotation = KiCad rotation + table offset + this
JLC_ROTATION = {"K1": 270, "U6": 270}

NET_COLORS = [
    ("TUBE_SW_A", "#d7301f", "15 V to the tube board"), ("TUBE_SW_B", "#d7301f", "15 V to the tube board"),
    ("SDA", "#2c7bb6", "I2C"), ("SCL", "#2c7bb6", "I2C"),
]

LABEL = (57.0, 16.0, 1.0, 90)      # up the right edge, between H2 and H4
SILK = [("Arcade scope clock I/O board v0.1", 30.0, 17.0, 1.0, "B")]   # bottom, along the free channel



def customize(board, ctx):
    """GND pins of U5 (PT2259 pin 3, VSS) and U6 (PCA9306 pin 1) out to a via before routing,
    as on the controller: otherwise the signal tracks at their other pins box the pin's piece
    of the top pour in, with no room for a stitching via. The stub leaves the pin outwards,
    away from the package."""
    for ref, num, dy, w in (("U5", "3", 0.0, 0.3),
                            ("U6", "1", -0.6, 0.2)):     # U6: 0.5 mm pitch, so thinner and away from pin 2
        fp = board.FindFootprintByReference(ref)
        cx = ctx.pcbnew.ToMM(fp.GetPosition().x)
        px, py = ctx.pad(ref, num)
        ux = 1 if px > cx else -1
        pts = [(px, py)] + ([(px + ux * 0.6, py + dy)] if dy else []) + [(px + ux * 1.65, py + dy)]
        ctx.track("GND", pts, w)
        ctx.via(px + ux * 1.65, py + dy, "GND")
