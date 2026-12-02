"""Board outline and part placement for power.kicad_pcb.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

  +--------------------------------------------------+
  |        C3  L1  D2 -> VPOS caps   L3 -> +15V  C17  |
  | USB-C  fuse      TPS65131   feedback        J2 -> |
  |  CC  TVS  C1     (U1)       R3/R4, R6/R7    (to   |
  |        C7 R5     L2  D3 -> VNEG caps   L4 -> -15V  generator)
  +--------------------------------------------------+

2 layers, GND poured on both. The two switching loops (L1-INP-D2-C5/C6 and
INN-OUTN-L2-D3-C13/C14) are kept short; the feedback dividers sit at their pins, away
from the switch nodes (SWP, SWN).
"""
BOARD_W = 60.0
BOARD_H = 40.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.25, 0.2, 0.6, 0.3),
    ("Power", 0.3, 0.2, 0.6, 0.3),     # 0.3 mm: fits the QFN's 0.5 mm pitch, > 1 A
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+5V", "+15V", "-15V", "/VBUS", "/VFUSE", "/SWP", "/SWN", "/VPOS", "/VNEG")]
FULL_GND_PREFIXES = ("U", "J", "C")

U1 = (30.0, 20.0)
PLACE = {
    # USB-C in, left edge (opening facing left)
    "J1": (4.2, 20.0, 270, "F"),
    "R1": (11.0, 14.5, 90, "F"), "R2": (11.0, 25.5, 90, "F"),
    "F1": (14.0, 20.0, 90, "F"),
    "C1": (17.5, 15.5, 90, "F"), "C2": (20.0, 15.5, 90, "F"),
    "D1": (17.5, 24.5, 90, "F"),
    "D4": (9.0, 33.0, 0, "F"), "R8": (13.0, 33.0, 0, "F"),
    "J3": (11.5, 5.5, 90, "F"),              # power switch header, pins along the top edge
    # TPS65131
    "U1": (*U1, 0, "F"),
    "R5": (23.0, 24.0, 90, "F"), "C8": (26.0, 26.0, 0, "F"),     # VIN filter
    "C7": (25.0, 19.5, 90, "F"),                                  # INN input cap
    "C12": (27.5, 14.0, 0, "F"),                                  # CP
    "C11": (34.5, 17.0, 0, "F"),                                  # CN
    "C10": (34.5, 23.5, 0, "F"),                                  # VREF
    # boost (top): +5V -> C3 -> L1 -> SWP -> D2 -> VPOS
    "C3": (19.0, 9.0, 90, "F"),
    "L1": (23.0, 9.0, 0, "F"),
    "D2": (29.5, 9.0, 180, "F"),
    "C5": (34.0, 8.0, 90, "F"), "C6": (36.5, 8.0, 90, "F"),
    "R3": (33.0, 12.5, 0, "F"), "R4": (33.0, 14.8, 0, "F"), "C4": (36.8, 12.5, 0, "F"),
    # inverting (bottom): SWN -> L2 to GND, D3 from VNEG
    "D3": (35.0, 26.5, 0, "F"),
    "L2": (30.0, 28.5, 270, "F"),
    "C13": (40.0, 27.5, 90, "F"), "C14": (42.5, 27.5, 90, "F"),
    "R6": (37.5, 19.5, 0, "F"), "R7": (37.5, 21.8, 0, "F"), "C9": (41.0, 19.5, 0, "F"),
    # LC filters, output
    "L3": (42.0, 8.0, 0, "F"), "C15": (42.5, 12.5, 0, "F"), "C17": (49.5, 12.0, 90, "F"),
    "L4": (42.0, 33.0, 0, "F"), "C16": (37.0, 33.0, 0, "F"), "C18": (49.5, 28.0, 90, "F"),
    "J2": (57.0, 14.0, 270, "F"),            # +5V GND +15V GND -15V, top to bottom
    # mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}


def customize(board, ctx):
    """Four thermal vias in the TPS65131's exposed pad, 0.3 mm drill (JLC's 2-layer minimum;
    the footprint's own vias are 0.2 mm). They tie the pad to the bottom GND pour."""
    for dx in (-0.6, 0.6):
        for dy in (-0.6, 0.6):
            ctx.via(U1[0] + dx, U1[1] + dy, "GND", d=0.6, drill=0.3)

# CPL corrections on top of export_fab's footprint table, from JLC's preview:
# U1's QFN model has pin 1 a quarter turn off, C17/C18's + was on the wrong side
JLC_ROTATION = {"U1": 90, "C17": 180, "C18": 180}

# board label on the top silkscreen (gen_pcb LABEL), in a free spot
LABEL = (23.5, 35.5, 1.3)
