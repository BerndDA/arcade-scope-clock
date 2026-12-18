"""Board outline and part placement for io-board.kicad_pcb (a first draft: check it in
the placement picture before routing).

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

76 x 38 mm, 2 layers, GND poured on both. The RTC's CR2032 holder (Keystone 3034) sits on
the underside, under the middle of the board. The light sensor U2 sits in the middle of the
top edge's half, so a hole or window in the case wall in front of it lines up with the
board's centre line; the board stands off the wall on four M3 nylon standoffs.

  +--------------------------------------------------------------------+
  | H1        U2 (light)  C3          Q1 R8 R9 C17 Q2                     H2 |
  |  J1   C1      C2                           J6 in   J7 SID  J3     | J3 -> tube board J5
  | (I2C      U1 PCA9536   R2   K1 (photo relay)        C16            |
  |  in)            R1                     JP1   J5 (to SID RV1)       |
  |  J2      U3 TMP102 C4                 U6    U5 DS1882  C8  U7 79L05|
  |   (I2C on)                C6          C12              C9  C13     |
  | H3  J4 (spare I/O)  C5 U4 MCP7940N Y1  R6 R4 R5        C10 C11  H4 |
  +--------------------------------------------------------------------+   underside: BT1 (CR2032)
"""
BOARD_W = 76.0
BOARD_H = 38.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),    # 0.2 mm for the VSSOP-8 and SOT-563 pitch
    ("Power", 0.8, 0.2, 0.6, 0.3),      # +5 V carries the SID board's ~0.5 A; the tube switch 0.5 A
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+3V3", "+5V", "/+5V_SID", "-15V", "/TUBE_SW_A", "/TUBE_SW_B")]   # 15 V, 0.5 A
# AUDIO, VOL: keep them away from SDA/SCL and from K1's tracks in the placement
FULL_GND_PREFIXES = ("U", "J", "C")

PLACE = {
    # I2C in and on, left edge, pin 1 at the top
    "J1": (8.0, 6.0, 0, "F"),
    "J2": (8.0, 19.0, 0, "F"),
    "C1": (12.5, 9.0, 90, "F"),
    # light sensor in the middle of the board's top half (the window), its cap beside it
    "U2": (25.0, 6.5, 0, "F"), "C3": (31.0, 6.5, 90, "F"),
    # I/O expander and the tube board's switch
    "U1": (20.0, 15.0, 0, "F"), "C2": (16.0, 13.0, 90, "F"),
    "R1": (24.5, 18.0, 90, "F"), "R2": (27.0, 14.0, 0, "F"),
    "K1": (35.0, 15.0, 0, "F"),
    "J3": (63.0, 13.0, 90, "F"),
    "J6": (44.5, 13.0, 90, "F"), "C16": (51.5, 18.0, 0, "F"),     # +5 V, -15 V from the power board
    "J7": (54.0, 13.0, 90, "F"),                                  # +5 V on to the SID board
    # the SID board's switch: a strip along the top edge, Q2 next to J7, JP2 beside it
    "Q1": (42.0, 6.5, 0, "F"), "R8": (46.0, 6.5, 0, "F"), "R9": (50.0, 6.5, 0, "F"),
    "C17": (53.5, 6.5, 0, "F"), "Q2": (57.5, 7.0, 0, "F"), "JP2": (60.0, 18.5, 0, "F"),
    "R7": (30.0, 18.5, 90, "F"),                                  # SID_ON pull-down, at U1
    "JP1": (40.0, 22.5, 0, "F"),
    "J4": (9.0, 34.5, 90, "F"),              # spare I/O, along the bottom edge (pin 1 left)
    # temperature, away from K1
    "U3": (16.0, 24.0, 0, "F"), "C4": (12.5, 24.0, 90, "F"),
    # clock: crystal right beside X1/X2, short and symmetric; the cell underneath
    "C5": (27.5, 32.5, 90, "F"), "U4": (33.0, 32.5, 0, "F"),
    "Y1": (39.5, 32.5, 90, "F"), "C6": (39.5, 28.5, 0, "F"), "C7": (39.5, 36.5, 0, "F"),
    "BT1": (25.0, 17.0, 0, "B"),
    # volume: J5 (pin 1 left) to the SID board's RV1, the DS1882 below it; the level shifter
    # left of it, the 79L05 for -5 V right of it
    "J5": (48.0, 22.0, 90, "F"),
    "U5": (52.0, 30.0, 90, "F"), "C8": (58.5, 27.5, 90, "F"), "C9": (58.5, 31.0, 90, "F"),
    "C10": (55.0, 35.5, 0, "F"), "C11": (59.5, 35.5, 0, "F"),
    "U6": (44.0, 29.5, 0, "F"), "C12": (41.0, 32.5, 90, "F"),
    "R6": (41.0, 35.5, 0, "F"), "R4": (44.0, 35.5, 0, "F"), "R5": (47.0, 35.5, 0, "F"),
    "U7": (63.5, 28.5, 0, "F"), "C13": (63.0, 23.5, 0, "F"),
    "J8": (72.0, 17.0, 0, "F"),              # I2C 5 V + 5 V for extensions, right edge (pin 1 at the top)
    # mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}

NET_COLORS = [
    ("TUBE_SW_A", "#d7301f", "15 V to the tube board"), ("TUBE_SW_B", "#d7301f", "15 V to the tube board"),
    ("SDA", "#2c7bb6", "I2C"), ("SCL", "#2c7bb6", "I2C"),
]

LABEL = (42.0, 27.0, 1.2)
TITLE_AT = (36.0, 27.0)
