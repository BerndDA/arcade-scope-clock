"""Board outline and part placement for io-board.kicad_pcb (a first draft: check it in
the placement picture before routing).

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

72 x 36 mm, 2 layers, GND poured on both. No sensors on the board: it can sit anywhere in
the case, best near the power board and the SID board (short +5 V and audio cables).

  +-------------------------------------------------------------------+
  | H1                   J3 tube   J6 in    J7 SID                 H2 |
  |  J1   C1                              C16      Q2 C17             |
  | (I2C   C2 U1 PCA9536 R2   K1 (photo relay)  Q1 R8   R9  J8 J11 J12|
  |  in)      R7    R1        JP1         JP2  C13         (5 V I2C)  |
  |  J2               R6 R4 R5  J5 (to SID RV1)   U7 79L05            |
  | (RTC)          C12 U6       U5 DS1882  C8 C9                      |
  | H3  J9 light  J10 temp  J4 spare      C10 C11                  H4 |
  +-------------------------------------------------------------------+
"""
BOARD_W = 72.0
BOARD_H = 36.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),    # 0.2 mm for the VSSOP-8 pitch
    ("Power", 0.8, 0.2, 0.6, 0.3),      # +5 V carries the SID board's ~0.5 A; the tube switch 0.5 A
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+3V3", "+5V", "/+5V_SID", "-15V", "/TUBE_SW_A", "/TUBE_SW_B")]   # 15 V, 0.5 A
# AUDIO, VOL: keep them away from SDA/SCL and from K1's tracks in the placement
FULL_GND_PREFIXES = ("U", "J", "C")

PLACE = {
    # I2C: in (J1) and on to the RTC (J2) on the left edge, pin 1 at the top; the light (J9)
    # and temperature (J10) breakouts and the spare I/O (J4) along the bottom edge, pin 1 left
    "J1": (8.0, 6.0, 0, "F"), "C1": (12.5, 9.0, 90, "F"),
    "J2": (8.0, 18.5, 0, "F"),
    "J9": (10.0, 33.0, 90, "F"), "J10": (21.0, 33.0, 90, "F"), "J4": (32.0, 33.0, 90, "F"),
    # I/O expander and the tube board's switch; J3, J6, J7 along the top edge
    "U1": (18.0, 14.0, 0, "F"), "C2": (14.5, 14.0, 90, "F"),
    "R1": (22.0, 17.5, 90, "F"), "R2": (24.5, 12.5, 0, "F"), "R7": (18.0, 18.5, 0, "F"),
    "K1": (32.0, 13.0, 0, "F"), "JP1": (32.0, 18.5, 0, "F"),
    "J3": (35.0, 6.0, 90, "F"),                                   # to the tube board's J5
    "J6": (43.0, 6.0, 90, "F"), "C16": (47.0, 11.0, 0, "F"),      # +5 V, -15 V from the power board
    "J7": (52.0, 6.0, 90, "F"),                                   # +5 V on to the SID board
    # the SID board's switch, beside J7
    "Q1": (51.0, 15.0, 0, "F"), "R8": (55.0, 15.0, 0, "F"), "R9": (59.5, 14.5, 90, "F"),
    "C17": (59.5, 11.0, 90, "F"), "Q2": (56.0, 11.0, 0, "F"), "JP2": (46.5, 18.5, 0, "F"),
    # volume: J5 (pin 1 left) to the SID board's RV1, the DS1882 below it; the level shifter
    # left of it, the 79L05 for -5 V right of it, J8 (5 V I2C) on the right edge
    "J5": (44.0, 24.0, 90, "F"),
    "U5": (48.0, 30.5, 90, "F"), "C8": (55.5, 28.0, 90, "F"), "C9": (55.5, 31.5, 90, "F"),
    "C10": (50.0, 35.0, 0, "F"), "C11": (54.5, 35.0, 0, "F"),
    "U6": (38.0, 26.0, 0, "F"), "C12": (35.0, 26.0, 90, "F"),
    "R6": (35.0, 22.5, 0, "F"), "R4": (38.5, 22.5, 0, "F"), "R5": (41.5, 22.5, 90, "F"),
    "U7": (55.5, 22.5, 0, "F"), "C13": (51.5, 19.0, 0, "F"),
    # I2C 5 V + 5 V for extensions on the right edge, side by side (pin 1 at the top);
    # 3.5 mm apart, so Dupont housings fit next to each other
    "J8": (62.0, 13.0, 0, "F"), "J11": (65.5, 13.0, 0, "F"), "J12": (69.0, 13.0, 0, "F"),
    # mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}

NET_COLORS = [
    ("TUBE_SW_A", "#d7301f", "15 V to the tube board"), ("TUBE_SW_B", "#d7301f", "15 V to the tube board"),
    ("SDA", "#2c7bb6", "I2C"), ("SCL", "#2c7bb6", "I2C"),
]

LABEL = (22.0, 26.5, 1.2)
TITLE_AT = (22.0, 28.5)
