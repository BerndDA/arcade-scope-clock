"""Board outline and part placement for sid.kicad_pcb.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

  +-----------------------------------------------------------------+
  | JP2 JP3  filter   +-------+  J2 +5V in   boost  LC  L78L12 / 78L09|
  | J1       caps     |  SID  |  VDD caps                  JP1       |
  | (ribbon  U3 addr  | socket|  +5VA                                |
  |  from    (595)    |       |  audio: 1k, 10u      line out J3  -> |
  |  J4)              +-------+  RV1  PAM8302                        |
  | J5 buttons        U2 data (595)            speaker J4           |
  +-----------------------------------------------------------------+

2 layers, GND poured on both. Logic on the left, the SID in the middle, its supplies
top right and the audio bottom right: the boost's switch node (L1, D1, U4) stays away
from the audio path, and the PAM8302 sits near J2, so its supply current doesn't run
under the SID.
"""
BOARD_W = 100.0
BOARD_H = 60.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.2, 0.2, 0.6, 0.3),    # 0.2 mm fits the MSOP-8 pitch without necking
    ("Power", 0.4, 0.2, 0.6, 0.3),
]
NETCLASS_PATTERNS = [("Power", n) for n in ("+5V", "/+5V_EXT", "/+5V_USB", "/VBUS", "+5VA", "+3V3", "/VBOOST", "/SW", "+15V", "+12V", "+9V",
                                            "/VDD", "/SPK_P", "/SPK_N")]
FULL_GND_PREFIXES = ("U", "J", "C")

SID = (34.0, 12.0)              # pin 1; pins 1-14 run down at x, 15-28 up at x + 15.24
PLACE = {
    # ribbon from the controller's J4 (pin 1 at the top) and the button header
    "J1": (8.0, 14.0, 0, "F"),
    "C1": (16.5, 33.0, 90, "F"),
    "R4": (18.0, 19.0, 0, "F"),              # OE# pull-up
    "R1": (18.0, 22.0, 0, "F"),              # PHI2 33 ohm
    "R2": (18.0, 25.0, 0, "F"),              # CS# 33 ohm
    "R3": (18.0, 28.0, 0, "F"),              # CS# pull-up
    "TP1": (21.5, 22.0, 0, "F"),
    "J5": (10.0, 52.0, 90, "F"),
    # shift registers: U3 (address) beside the socket's A0-A4, U2 (data) below its D0-D7
    "U3": (25.0, 36.0, 0, "F"), "C3": (19.3, 33.5, 90, "F"),
    "U2": (42.0, 52.0, 270, "F"), "C2": (48.5, 54.0, 90, "F"),
    "R5": (30.5, 24.0, 90, "F"),             # RES# pull-down
    # the SID and its filter caps (pins 1-4 at the top of the left row)
    "U1": (*SID, 0, "F"),
    "C10": (26.5, 13.3, 90, "F"), "C8": (29.5, 13.3, 90, "F"),
    "C11": (26.5, 18.4, 90, "F"), "C9": (29.5, 18.4, 90, "F"),
    "JP2": (20.0, 6.0, 90, "F"), "JP3": (27.5, 6.0, 90, "F"),
    "C4": (54.5, 11.0, 90, "F"), "C5": (57.0, 11.0, 90, "F"),          # VDD (pin 28)
    "C12": (54.5, 16.5, 90, "F"),                                       # EXT IN (pin 26)
    "C6": (54.5, 20.5, 90, "F"), "C7": (57.0, 20.5, 90, "F"),          # VCC (pin 25)
    "FB1": (60.5, 20.5, 90, "F"),
    # +5 V in and the VDD supply, along the top
    "J2": (57.0, 4.5, 0, "F"),
    "JP4": (51.5, 2.8, 0, "F"),              # 5 V source: 1-2 J2 (pin 1 at the top), 2-3 USB-C
    # or 5 V from USB-C on the right edge, below the line out
    "J6": (95.8, 47.0, 90, "F"),
    "F2": (88.8, 42.5, 90, "F"), "D2": (91.8, 38.8, 0, "F"),
    "R15": (88.5, 48.0, 0, "F"), "R16": (88.5, 50.5, 0, "F"),
    "C13": (64.5, 5.0, 90, "F"),
    "L1": (69.0, 6.0, 0, "F"),
    "U4": (68.0, 12.0, 0, "F"), "C14": (63.0, 10.5, 90, "F"),
    "D1": (74.0, 6.0, 0, "F"),
    "C15": (78.0, 6.0, 90, "F"),
    "R7": (72.0, 12.0, 90, "F"), "R8": (74.5, 12.0, 90, "F"),
    "L2": (82.0, 5.0, 0, "F"), "C16": (86.5, 6.0, 90, "F"),
    "C17": (85.0, 12.5, 90, "F"),
    "U5": (90.0, 12.5, 0, "F"), "C18": (94.5, 12.5, 90, "F"),
    "U6": (90.0, 20.0, 0, "F"), "C19": (94.5, 20.0, 90, "F"),
    "JP1": (78.0, 20.0, 90, "F"), "TP2": (78.0, 24.0, 0, "F"),
    # audio, bottom right; line out on the right edge (opening outwards)
    "R10": (56.0, 30.0, 90, "F"),
    "C20": (60.0, 30.0, 0, "F"),
    "R11": (63.0, 33.0, 90, "F"),
    "R12": (66.0, 30.0, 0, "F"),
    "TP3": (60.0, 34.0, 0, "F"),
    "J3": (91.3, 32.0, 180, "F"),
    "RV1": (76.0, 40.0, 0, "F"),
    "R13": (68.0, 45.0, 0, "F"), "C21": (72.0, 45.0, 0, "F"),
    "R14": (68.0, 48.0, 0, "F"), "C22": (72.0, 48.0, 0, "F"),
    "U7": (79.0, 47.0, 0, "F"),
    "C23": (84.0, 44.0, 90, "F"), "C24": (86.5, 44.0, 90, "F"),
    "R6": (76.0, 52.0, 0, "F"),              # AMP_EN pull-down
    "J4": (84.0, 55.5, 0, "F"),              # speaker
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
LABEL = (62.0, 57.0, 1.3)
