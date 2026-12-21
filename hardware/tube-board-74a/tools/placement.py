"""Board outline and part placement for tube-board-74a.kicad_pcb.

The tube-board-74a-old's placement with another HT boost (U3 and what belongs to it); all else is unchanged.

The DG7-32 board's placement (hardware/tube-board/tools/placement.py) with a 30 mm wide band
(E) put in for the DG7-74A's a2 supply: everything right of x = 67.5 moves E to the right.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

Four voltage worlds, kept apart:

  +-----------------+----------------------+--------------+-------------------------------+
  | USB-C, CH224D,  | HT boost (UCC28C53,  | a2 pumps     | charge pumps, N1 -> N2 -> N3  |
  | +12 V  (0-15 V) | FET, L) 0..+251 V    | H500, H750   | (-255 / -505 / -760 V), K     |
  |                 |                      | (+500/+750)  | filter, grid zener            |
  +-----------------+-------+-----+--------+--------------+-+-----+-----------------------+
  | deflection X, Y (op-amps,   | J4 | J2 | a2 out: zener, | PS1 in | slot | cathode side |
  | PZTA42 pairs, loads)        |    |    | 4 x 100k, J6   | opto in|      | at K (-490 V)|
  +-----------------------------+----+----+----------------+--------+------+--------------+

The a2 band (HVA nets, up to +750 V) has no GND pour, and an 8 mm keepout strip separates
it from the negative pumps.

The slot runs between the 6N137's input and output pads and on past the isolated
module, so the cathode side's creepage to ground is the slot, not the board surface.
USB-C on the left edge: in the case, that edge goes to a wall.

Clearances: NET_V gives every high-voltage net its voltage to ground, and _dru() writes a
DRC rule for every pair of nets from it: IPC-2221B B2 (external, uncoated), e.g. 1.25 mm up
to 300 V, 2.5 mm up to 500 V, 3.8 mm at 760 V, 5.1 mm at 1020 V, and at least 8 mm between
nets more than 1300 V apart (HV_FLOOR: H750 and a2 against N3, P3). Nets on the switch node
(SW_HT, the pump nodes) are compared at the same instant. Pads within one part rated for
its voltages (HV_PARTS) are exempt from each other, nothing else is. Freerouting only knows
net classes, so the classes carry the usual clearance of their nets; DRC then checks the
real pairs. The cathode side gets a K pour instead of GND; the GND pour leaves the pump
and a2 areas out (no rule area: Freerouting would treat it as a keepout), and both pours
keep the IPC spacing on their own, through the rules.
"""
import math

E = 30.0                       # the a2 band: everything right of x = 67.5 sits E further right
BOARD_W = 128.0 + E
DX = 8.0                       # everything right of the deflection block sits 8 mm further right
BOARD_H = 88.0
ROW2 = 8.0                     # the bottom row sits 8 mm lower: a corridor for VIN15, HT, VB
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.25, 0.2, 0.6, 0.3),
    ("Power", 0.4, 0.2, 0.6, 0.3),
    ("HVP", 0.3, 1.3, 0.8, 0.3),        # router clearances: IPC-2221B B2 for the class's usual
    ("HVN", 0.3, 0.3, 0.6, 0.3),        # neighbours, +0.1 for the router's rounding. The DRC
    ("PUMP", 0.4, 1.3, 0.8, 0.3),       # rules below check every pair by its real voltage
    ("HVA", 0.4, 1.6, 0.8, 0.3),        # the a2 supply, up to +750 V
    ("HVF", 0.3, 1.3, 0.6, 0.3),       # focus divider and g3: up to ~330 V from the cathode side
    ("HVG", 0.3, 0.65, 0.6, 0.3),      # grid drive: ~120 V from the cathode
    ("HVD", 0.3, 0.7, 0.6, 0.3),       # deflection collectors, followers, plates: 60-190 V, at most
]                                      # ~130 V apart (X1 / X2 64 V, a follower's base / output 0.7 V)
# What Freerouting keeps between classes (class_class rules in its DSN): the largest IPC
# spacing between the two classes' nets that the router can still meet, +0.1 mm. DRC checks
# every pair exactly. No HVA-HVP pair: several a2 parts have an HT pad next to their a2 pad,
# and the router would then reach neither.
ROUTER_CLASS_CLEARANCE = [
    ("HVA", "Default", 3.3), ("HVA", "Power", 3.3), ("HVA", "PUMP", 4.0),
    ("HVA", "HVN", 4.0), ("HVA", "HVF", 4.0), ("HVA", "HVG", 4.0),
    ("PUMP", "Default", 2.6), ("PUMP", "Power", 2.6),
    ("HVN", "Power", 1.6), ("HVG", "Default", 1.6), ("HVG", "Power", 1.6),
    ("HVN", "Default", 2.6),          # the I2C isolator: SDA/SCL and SDA_K/SCL_K meet across the slot
    ("HVF", "HVN", 1.35), ("HVF", "HVG", 1.35),   # g3 (up to ~160 V above K) past the grid driver
    ("HVD", "Default", 1.35), ("HVD", "Power", 1.35),   # deflection (up to 190 V) to GND and 0-15 V;
]                                                       # to HT (HVP) the larger class clearance, 1.3
HVP = ["HT", "SW_HT", "ANODE", "FB_M"]
HVD = ["X_C1", "X_C2", "Y_C1", "Y_C2", "X_F1", "X_F2", "Y_F1", "Y_F2",
       "PLATE_X1", "PLATE_X2", "PLATE_Y1", "PLATE_Y2", "X_M1", "X_M2", "Y_M1", "Y_M2"]
PUMP = ["P1", "P2", "P3", "N1", "N2", "N3", "N1_BL", "GN_M"]
HVA = ["HP1", "HP2", "H500", "H750", "H500_BL", "H750_BL", "A2Z_M", "A2Z", "A2Z_1", "A2Z_2",
       "A2_1", "A2_2", "A2_3", "A2"]
HVN = ["K", "V9K", "V5K", "HTR", "HSW", "HBST", "HFB", "HEN", "BLK_O", "Q3B", "Q3C", "PU_E", "PD_E",
       "SDA_K", "SCL_K", "BRT_DAC", "BRT_B", "QS_R", "QS_E"]
HVG = ["G_NEG", "DRV", "DRV_M", "GRID", "G1_OUT", "REF", "CL_E", "PD_B"]
HVF = ["F_M", "F_TOP", "F_WIP", "G3_OUT"]
NETCLASS_PATTERNS = ([("Power", f"/{n}") for n in ("VBUS", "VPD", "SRC")] + [("Power", "+12V")]
                     + [("HVP", f"/{n}") for n in HVP] + [("PUMP", f"/{n}") for n in PUMP]
                     + [("HVN", f"/{n}") for n in HVN] + [("HVA", f"/{n}") for n in HVA]
                     + [("HVF", f"/{n}") for n in HVF] + [("HVG", f"/{n}") for n in HVG]
                     + [("HVD", f"/{n}") for n in HVD])
FULL_GND_PREFIXES = ("U", "J", "C")
FULL_GND_REFS = ("R3",)        # its GND pad sits among the CH224D's tracks: spokes get starved

# ---------------------------------------------------------------- HV clearances
# Every HV net's voltage to GND (min, max), from design.py. The nets that ride on the switch
# node (SW_HT, 0 / +256 V) are given as an offset to it, so a pump node and the switch node
# are compared at the same instant. Every other net (Default, Power) is 0-15 V.
# The deflection's collectors, follower outputs and plates: 60-190 V in use, but ~250 V
# (HT - 0.7) when the current sinks stop before HT has gone (every switch-off, #14), while
# K and the negative rails are still up. They rise together, so among themselves they stay
# at most 130 V apart (delta_v).
DEFL = ("X_C1", "X_C2", "Y_C1", "Y_C2", "X_F1", "X_F2", "Y_F1", "Y_F2", "PLATE_X1", "PLATE_X2", "PLATE_Y1", "PLATE_Y2")
NET_V = {
    "HT": (251, 251), "ANODE": (125, 125), "FB_M": (125, 125),
    **{n: (60, 250) for n in DEFL},
    **{n: (30, 125) for n in ("X_M1", "X_M2", "Y_M1", "Y_M2")},   # the followers' 240k pairs' middles (125: sinks off)
    "N1": (-255, -255), "N2": (-505, -505), "N3": (-760, -760), "N1_BL": (-128, -128),
    "GN_M": (-685, -685),
    **{n: (-492, -476) for n in ("K", "V9K", "V5K", "HTR", "HSW", "HBST", "HFB", "HEN", "BLK_O", "Q3B",
                                 "Q3C", "PU_E", "PD_E", "SDA_K", "SCL_K", "BRT_DAC", "BRT_B", "QS_R", "QS_E")},
    "G_NEG": (-610, -610), **{n: (-610, -476) for n in ("DRV", "GRID", "G1_OUT")},
    **{n: (-530, -476) for n in ("REF", "CL_E")},             # the beam-on level: K - 37 .. K - 5 V
    "PD_B": (-611, -608),                                     # Q16's base, at G_NEG
    "DRV_M": (-610, -543),
    "F_M": (-163, -163), "F_TOP": (-327, -327), "F_WIP": (-490, -327), "G3_OUT": (-490, -327),
    "H500": (506, 506), "H750": (756, 756), "H500_BL": (378, 378), "H750_BL": (631, 631),
    "A2Z_M": (694, 694), "A2Z": (632, 632), "A2Z_1": (505, 505), "A2Z_2": (378, 378),
    "A2_1": (632, 632), "A2_2": (632, 632), "A2_3": (632, 632), "A2": (632, 632),
}
SW_V = 256                     # the switch node swings 0 .. SW_V
NET_SW = {"SW_HT": 0, "P1": -SW_V, "P2": -2 * SW_V, "P3": -3 * SW_V, "HP1": 251, "HP2": 507}
LV = (0, 15)


def _levels(n):
    """The net's possible voltages as (switch state, volts) pairs."""
    if n in NET_SW:
        return [(s, NET_SW[n] + s) for s in (0, SW_V)]
    lo, hi = NET_V.get(n, LV)
    return [(None, lo), (None, hi)]


def delta_v(a, b):
    """Largest voltage between nets a and b, comparing switch-node nets at the same instant."""
    if a in DEFL and b in DEFL:
        return 190 - 60
    return max(abs(va - vb) for sa, va in _levels(a) for sb, vb in _levels(b)
               if sa is None or sb is None or sa == sb)


HV_FLOOR_V, HV_FLOOR_MM = 1300, 8.0   # nets more than 1300 V apart (H750, a2 against N3, P3): 8 mm


def ipc_b2(v):
    """IPC-2221B, external conductors, uncoated, sea level to 3050 m (B2), in mm."""
    for top, mm in ((30, 0.1), (150, 0.6), (300, 1.25), (500, 2.5)):
        if v <= top:
            return mm
    return 2.5 + 0.005 * (v - 500)


# Pads of one part keep the part's own spacing: each is rated for what it carries (1 kV
# caps and diodes, 300 V transistors, resistor chains at <= 160 V per resistor, the
# isolated module, the connectors). Only pad to pad inside the part is exempt.
HV_PARTS = (["J3", "J4", "J6", "Q2", "Q3", "Q4", "Q5", "Q14", "Q15", "Q16", "Q17", "Q18", "D17", "D18", "D19", "Q6", "Q7", "Q10", "Q11", "Q19", "Q20", "Q21", "Q22", "PS1", "U4", "U5", "U6",
             "D3", "D10", "D15", "D16", "RV1", "RV2", "L2"]
            + [f"D{n}" for n in range(4, 10)] + [f"D{n}" for n in range(11, 15)]
            + [f"C{n}" for n in (*range(10, 21), *range(22, 27), *range(30, 35))]
            + [f"R{n}" for n in (11, 12, 14, 15, 16, 17, 18, 19, *range(20, 33), *range(42, 52),
                                 *range(57, 67), *range(67, 79), 85, 86)])


def _dru():
    nets = sorted(set(NET_V) | set(NET_SW))
    rules = ['(version 1)',
             '# Generated by placement.py from NET_V: IPC-2221B B2 (uncoated) between every pair',
             '# of high-voltage nets, and from each to the low-voltage nets (0-15 V); at least',
             f'# {HV_FLOOR_MM:.0f} mm between nets more than {HV_FLOOR_V} V apart.']
    lv = "(B.NetClass == 'Default' || B.NetClass == 'Power')"
    for i, a in enumerate(nets):
        need = {}
        for b in nets[i + 1:]:
            dv = delta_v(a, b)
            need.setdefault(max(ipc_b2(dv), HV_FLOOR_MM) if dv > HV_FLOOR_V else ipc_b2(dv), []).append(b)
        need.setdefault(ipc_b2(delta_v(a, "GND")), []).append(None)
        for mm, bs in sorted(need.items()):
            mm = max(mm, 0.2)          # also overrides the router's class clearances
            terms = [f"B.NetName == '/{b}'" for b in bs if b]
            if None in bs:
                terms.append(lv)
            cond = f"A.NetName == '/{a}' && ({' || '.join(terms)})"
            rules.append(f'(rule "{a} {mm:.2f}"\n  (constraint clearance (min {mm:.2f}mm))\n  (condition "{cond}"))')
    # a track leaving a pad of a part ends at the pad's centre, a bit nearer the part's other
    # pad than the pad's own edge is: allow it the part's own spacing
    for ref, net, mm in (("C13", "P1", 2.8), ("C15", "P2", 2.8), ("C17", "P3", 2.8), ("R32", "G3_OUT", 1.0), ("R32", "F_WIP", 1.0)):
        rules.append(f'(rule "{ref} and its own {net} track"\n  (constraint clearance (min {mm}mm))\n'
                     f'  (condition "A.memberOfFootprint(\'{ref}\') && B.NetName == \'/{net}\'"))')
    for ref in HV_PARTS:
        rules.append(f'(rule "pins of {ref}"\n  (constraint clearance (min 0.2mm))\n'
                     f'  (condition "A.memberOfFootprint(\'{ref}\') && B.memberOfFootprint(\'{ref}\')"))')
    return "\n".join(rules) + "\n"


DRU = _dru()

SLOT = (66.4 + DX + E, 47.5 + ROW2, 67.2 + DX + E, 86.0)       # isolation slot: opto input | output, the I2C isolator, on towards PS1
K_AREA = (67.6 + DX + E, 42.0 + ROW2, BOARD_W, BOARD_H)       # cathode side: K pour
PUMP_AREA = (62.0 + DX + E, 0.0, BOARD_W, 42.0)     # charge pumps: no pour
HVA_AREAS = [(68.0, 0.0, 62.0 + DX + E, 42.0), (68.0, 49.0, 95.5, BOARD_H)]   # the top one up to the pumps   # a2 pumps and a2 out: no pour
STITCH_EXCLUDE = [K_AREA, PUMP_AREA] + HVA_AREAS
# 6 mm without copper between the a2 pumps (+750 V) and the negative pumps (-255 V and below;
# H750 runs down its left edge, 7.2 mm from R16):
# the router only knows net classes, so this keeps it from running an a2 track over there.
# Above it, SW_HT (both blocks' drive) crosses on a pre-drawn track (C30/C31 turned so their
# SW_HT pads face up; so do the negative pumps' C13, C15 and C17, so each pump node leaves
# its cap downwards, away from the switch node).
SW_HT_Y = 6.4
KEEPOUTS = [(94.5, 8.5, 100.5, 44.0, "a2 | negative pumps"),
            (74.5, 41.0, 84.7, 43.3, "under the a2 pumps"),    # keeps the corridor's tracks 2.5 mm from H500
            (85.3, 41.0, 92.5, 43.3, "under the a2 pumps, right")]
# H750 crosses the corridor on F.Cu at x = 85 (R69 to D15, pre-drawn): no other F.Cu track
# there, so nothing in the corridor comes nearer than its 3.8 mm
H750_X = 85.0
CORRIDOR_F_KEEPOUTS = [(68.0, 43.3, H750_X - 0.3, 49.2), (H750_X + 0.3, 43.3, 95.5, 49.2)]
STITCH_CLEAR = {f"/{n}": ipc_b2(delta_v(n, "GND")) + 0.1 for n in HVP + HVD + PUMP + HVN + HVF + HVG + HVA}   # stitch.py: GND vias keep the IPC spacing
# the K pour gets stitched too (its pieces between the grid driver's tracks), with K's own spacing
STITCH_NETS = {"/K": K_AREA, "GND": None}
STITCH_CLEAR_NET = {"/K": {f"/{n}": ipc_b2(delta_v(n, "K")) + 0.1 for n in set(NET_V) | set(NET_SW) if n != "K"}}

PLACE = {
    # ---- 15 V in (top left)
    "J1": (4.2, 14.0, 270, "F"),
    "R1": (11.0, 9.0, 90, "F"), "R2": (11.0, 19.0, 90, "F"),
    "F1": (15.0, 14.0, 90, "F"),
    "D1": (19.0, 8.0, 90, "F"), "C1": (19.0, 19.0, 90, "F"), "C2": (22.0, 19.0, 90, "F"),
    "J5": (22.0, 3.8, 0, "F"),               # power switch header, between D1 and R5
    "U1": (14.0, 26.0, 0, "F"), "C3": (10.0, 26.0, 90, "F"), "C4": (18.0, 29.5, 0, "F"),
    "R3": (18.0, 23.5, 0, "F"),
    "D2": (4.0, 32.0, 0, "F"), "R4": (8.0, 32.0, 0, "F"),
    "U2": (15.0, 35.0, 0, "F"), "C5": (9.5, 37.0, 0, "F"), "C6": (20.0, 36.0, 90, "F"),
    # ---- HT boost (top middle)
    "U3": (31.0, 11.0, 0, "F"),              # COMP, FB, CS, RT/CT to the left; VREF, VDD, OUT, GND to the right
    "C73": (25.4, 9.3, 180, "F"), "R97": (25.4, 7.7, 180, "F"), "C74": (28.0, 4.9, 0, "F"),   # loop
    "R13": (25.4, 11.0, 180, "F"),
    "C71": (25.4, 12.7, 180, "F"), "R96": (25.4, 14.4, 0, "F"),                               # current sense filter
    "C7": (28.6, 16.0, 180, "F"), "R10": (32.4, 16.0, 0, "F"),                                # CT, RT
    "C72": (32.6, 4.9, 0, "F"), "C8": (36.6, 10.0, 0, "F"), "C9": (36.6, 5.2, 90, "F"),
    "L1": (43.5, 8.5, 0, "F"),     # final position below
    "Q2": (50.0, 19.0, 0, "F"),
    "D3": (57.0, 19.0, 90, "F"),
    "C10": (38.0, 31.0, 0, "F"), "C11": (47.0, 33.0, 0, "F"),
    "R11": (28.0, 30.5, 90, "F"), "R12": (31.0, 30.5, 90, "F"),
    "R14": (44.0, 37.5, 0, "F"), "R15": (44.0, 40.5, 0, "F"), "C12": (30.0, 38.5, 0, "F"),
    "TP2": (58.0, 29.0, 0, "F"),
    # ---- charge pumps (top right): stage n at x = 68 / 84 / 100
    "C13": (68.0, 4.0, 270, "F"), "D4": (68.0, 17.0, 90, "F"), "D5": (73.5, 17.0, 270, "F"), "C14": (73.5, 30.0, 90, "F"),
    "C15": (84.0, 4.0, 270, "F"), "D6": (84.0, 17.0, 90, "F"), "D7": (89.5, 17.0, 90, "F"), "C16": (89.5, 30.0, 90, "F"),
    "C17": (100.0, 4.0, 270, "F"), "D8": (100.0, 17.0, 90, "F"), "D9": (105.5, 17.0, 90, "F"), "C18": (105.5, 30.0, 90, "F"),
    "R16": (64.0, 26.0, 90, "F"), "R17": (64.0, 31.5, 90, "F"),     # N1 bleeder, near the GND pour
    "R18": (95.0, 25.0, 90, "F"),
    "D10": (112.0, 20.0, 90, "F"), "R19": (112.0, 26.5, 90, "F"), "C20": (112.0, 36.0, 90, "F"),
    "TP3": (106.0, 44.0, 0, "F"), "TP4": (116.5, 31.0, 0, "F"),
    # ---- deflection (bottom left): X band from y 41, Y band from y 60 (+ ROW2)
    "R33": (3.5, 41.0, 0, "F"), "R34": (7.5, 41.0, 0, "F"), "C28": (11.5, 41.0, 0, "F"),     # VB / VBIAS, above the bands
    "R35": (15.5, 41.0, 0, "F"), "R36": (19.5, 41.0, 0, "F"), "C29": (23.5, 41.0, 0, "F"),
    "J4": (45.5, 46.0, 270, "F"),
    # ---- low-voltage strip (bottom middle)
    "J2": (52.5, 50.0, 0, "F"), "TP1": (56.0, 70.0, 0, "F"),
    "PS1": (63.0, 76.0, 90, "F"), "C21": (61.0, 66.5, 0, "F"),
    "U6": (66.8, 54.0, 0, "F"), "R23": (61.0, 46.0, 0, "F"),
    "R30": (66.8, 44.5, 0, "F"),                       # GND | F_M across the slot's top end
    # ---- cathode side (bottom right, at K)
    "C22": (71.0, 66.0, 0, "F"),
    "U4": (78.0, 72.0, 0, "F"), "R20": (75.0, 65.5, 90, "F"), "C23": (82.0, 68.0, 0, "F"),
    "L2": (86.5, 72.0, 0, "F"), "C24": (91.5, 72.0, 90, "F"),
    "R21": (81.0, 77.0, 0, "F"), "R22": (85.0, 77.0, 0, "F"),
    "U5": (97.0, 76.0, 0, "F"), "C25": (93.5, 77.0, 90, "F"), "C26": (100.5, 76.0, 90, "F"),
    "C27": (74.0, 50.0, 90, "F"), "R24": (76.5, 54.0, 90, "F"), "R25": (79.5, 57.5, 0, "F"),
    "Q3": (83.5, 57.5, 0, "F"), "R26": (87.5, 56.0, 90, "F"),
    "RV1": (97.0, 48.5, 0, "F"),
    "R27": (101.0, 55.0, 90, "F"), "R28": (104.0, 55.0, 90, "F"),
    "Q4": (92.0, 61.0, 180, "F"), "Q5": (96.5, 61.0, 0, "F"), "R29": (101.0, 61.5, 0, "F"),
    "R31": (73.0, 44.5, 0, "F"), "RV2": (86.0, 45.0, 0, "F"), "R32": (88.0, 51.0, 270, "F"),
    "J3": (115.5, 52.0, 270, "F"),
    # ---- mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}


def _axis(prefix_u, refs, y):
    """One deflection axis (refs in design.py order) in a 20 mm band starting at y. The
    current sinks, their resistors and REE sit left of the PZTA42 pair, by the emitter pins;
    only the collector tabs face right, to the loads and plate resistors."""
    u, c, r = refs
    PLACE[u] = (8.0, y + 8.0, 0, "F")
    PLACE[c] = (8.0, y + 2.5, 0, "F")
    (rin, rvb, rf, rg, rb1, rb2, ree, rs1, rs2, l1a, l1b, p1, l2a, l2b, p2) = r
    PLACE[rin] = (3.0, y + 5.0, 90, "F")
    PLACE[rvb] = (3.0, y + 9.0, 90, "F")
    PLACE[rf] = (13.0, y + 4.0, 0, "F")
    PLACE[rg] = (13.0, y + 12.0, 0, "F")
    PLACE[rb1] = (17.5, y + 1.7, 0, "F")
    PLACE[rb2] = (17.5, y + 11.7, 0, "F")
    PLACE[ree] = (24.2, y + 11.0, 90, "F")
    PLACE[rs1] = (17.5, y + 6.0, 0, "F")
    PLACE[rs2] = (17.5, y + 16.0, 0, "F")
    PLACE[l1a] = (38.0, y + 1.5, 90, "F")
    PLACE[l1b] = (41.0, y + 1.5, 90, "F")
    PLACE[p1] = (39.5, y + 6.0, 0, "F")
    PLACE[l2a] = (38.0, y + 10.5, 90, "F")
    PLACE[l2b] = (41.0, y + 10.5, 90, "F")
    PLACE[p2] = (39.5, y + 15.0, 0, "F")


# everything right of the deflection block: DX further right
for _ref, (_x, _y, _r, _s) in list(PLACE.items()):
    if _x >= 43.5 and not _ref.startswith("H"):
        PLACE[_ref] = (_x + DX, _y, _r, _s)
# the boost's L1, its SW_HT pin at 56.15, and the gate and sense resistors, close to Q2 (final positions)
PLACE.update({"L1": (51.15, 8.5, 0, "F"), "TP5": (43.0, 5.0, 0, "F"),
              "R5": (46.5, 15.7, 0, "F"), "R9": (50.0, 15.7, 0, "F"),
              "R6": (43.5, 21.5, 90, "F"), "R7": (46.3, 21.5, 90, "F"), "R8": (49.1, 21.5, 90, "F")})
# plates connector, right of the deflection block: turned so pin 1 (D3, Y) is at the bottom, by
# the Y band, and D1 / D2 (X) at the top; 3.5 mm right of where it was, for a column of the X
# followers' resistors between it and the loads
PLACE["J4"] = (52.0, 54.0, 90, "F")

_axis("X", ("U7", "C70", [f"R{n}" for n in range(37, 52)]), 41.0)
_axis("Y", ("U8", "C80", [f"R{n}" for n in range(52, 67)]), 60.0)
# pair and sinks: X Q6/Q7 (pair), Q8/Q9 (sinks); Y Q10/Q11, Q12/Q13
for (qa, qb, sa, sb), y in ((("Q6", "Q7", "Q8", "Q9"), 41.0), (("Q10", "Q11", "Q12", "Q13"), 60.0)):
    PLACE[qa] = (30.0, y + 4.0, 0, "F")
    PLACE[qb] = (30.0, y + 14.0, 0, "F")
    PLACE[sa] = (21.5, y + 7.0, 0, "F")
    PLACE[sb] = (21.5, y + 17.0, 0, "F")

# the emitter followers (#14): each right under its loads, where the 1k to the plate was, so the
# 50k collector node stays short. Turned so the collector (HT) faces the loads' HT pads, the base
# the PZTA42's collector tab on the left, and the output the column on the right.
# Their 1k and 2 x 240k in series to GND hang on the follower's output: one column of them per axis between
# the loads and J4 (X) and below J4 (Y), all lying down, the output on the left, plate or GND on
# the right (3 mm apart where a plate pad meets a GND pad: up to 190 V). Each follower's three sit
# next to it (its two 240k side by side, the outer one turned round: their middle pads on the
# right, linked; its GND pad on the left 3 mm from the output pad above or below), so the outputs don't cross; the two 1k of an axis are neighbours in the middle, and
# one plate track per axis crosses the other at J4 instead (on B.Cu into its THT pin). The lower
# follower's group ends low enough that its output track keeps clear of the loads' HT pads.
for q, y in (("Q19", 41.0), ("Q20", 50.0), ("Q21", 60.0), ("Q22", 69.0)):
    PLACE[q] = (39.5, y + 6.0, 90, "F")
for refs, y0, low in ((("R89", "R88", "R48", "R51", "R90", "R91"), 46.4, 13.0),   # X1: 240k to GND, 240k,
                      (("R93", "R92", "R63", "R66", "R94", "R95"), 64.5, 11.6)):  # 1k; X2: 1k, 240k, 240k to GND
    for k, (ref, dy) in enumerate(zip(refs, (-3.0, 0.0, 3.0, 5.5, 8.5, low))):
        PLACE[ref] = (45.6, y0 + dy, 180, "F") if k == 0 else \
            (49.5, y0 + dy, 270, "F") if k == 5 else (45.6, y0 + dy, 0, "F")
# (the lower follower's outer 240k stands right of the column, below J4's courtyard (X), its middle pad by the inner
# one's: below the column its GND pad would sit by the follower's output track)

# the bottom row: everything below y 42 moves down into place, leaving the corridor free
for _ref, (_x, _y, _r, _s) in list(PLACE.items()):
    if _y >= 41.9 and not _ref.startswith("H"):
        PLACE[_ref] = (_x, _y + ROW2, _r, _s)
PLACE["H3"] = (3.5, BOARD_H - 3.5, 0, "F")
PLACE["H4"] = (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F")
# PS1 (B1509S-3WR2, pins 1 2 | 4 6): the gap between pins 2 and 4 on the slot line, the body
# (6.1 mm below the pin row) over the slot's lower end; the heater buck and LDO make room
PLACE["PS1"] = ((SLOT[0] + SLOT[2]) / 2 - 2 * 2.54, 81.0, 0, "F")
for _ref in ("U4", "C23", "L2", "C24", "R21", "R22", "U5", "C25", "C26"):
    _x, _y, _r, _s = PLACE[_ref]
    PLACE[_ref] = (_x + 4.0, _y, _r, _s)
PLACE["C19"] = (69.0 + DX, 46.0, 180, "F")      # cathode filter: K pad in the K area, GND pad in the corridor

# the a2 band: everything right of it moves E to the right
for _ref, (_x, _y, _r, _s) in list(PLACE.items()):
    if _x >= 67.5 and not _ref.startswith("H") and _ref != "PS1":     # PS1 follows SLOT, already moved
        PLACE[_ref] = (_x + E, _y, _r, _s)
PLACE.update({
    # a2 pumps (top): stage 1 by the HT boost, stage 2 to its right; bleeders below
    "C30": (72.0, 8.0, 270, "F"), "D11": (72.0, 17.0, 270, "F"), "D12": (77.5, 17.0, 90, "F"), "C32": (77.5, 27.0, 270, "F"),
    "C31": (85.0, 8.0, 270, "F"), "D13": (85.0, 17.0, 270, "F"), "D14": (90.5, 17.0, 90, "F"), "C33": (90.5, 27.0, 90, "F"),
    "R67": (72.0, 33.0, 270, "F"), "R68": (72.0, 38.5, 270, "F"),     # H500 bleeder, to HT
    "R70": (85.0, 33.0, 90, "F"), "R69": (85.0, 38.5, 90, "F"),       # H750 bleeder, to H500: H750 at the bottom
    # a2 out (bottom): zener and its current, arc limit and filter, the HV wire
    "D15": (85.0, 52.5, 270, "F"),     # straight below R69's H750 pad: H750 crosses the corridor here
    "D16": (82.5, 52.5, 90, "F"),      # in series, left of it and turned: A2Z_M across the bottom, A2Z up to R71
    "R75": (72.0, 61.0, 270, "F"), "R76": (72.0, 67.0, 270, "F"), "R77": (72.0, 73.0, 270, "F"),
    "R71": (80.0, 54.0, 270, "F"), "R72": (80.0, 60.0, 270, "F"), "R73": (80.0, 66.0, 270, "F"), "R74": (80.0, 72.0, 270, "F"),
    "C34": (80.0, 80.0, 270, "F"),     # its a2 pad up, to R74; the HT pad away from the a2 track
    "J6": (88.0, 62.0, 0, "F"),
    # the N1 bleeder, turned: R17's GND pad at the bottom, a straight track down to C19's GND pad
    # (its old way to the GND pour, to the left, is now the keepout)
    "R16": (102.0, 26.0, 270, "F"), "R17": (102.0, 31.5, 270, "F"),
    "R78": (154.5, 24.0, 90, "F"),     # grid rail feed, second half: right of R19
})
# brightness over I2C: the isolator U9 across the slot between the 6N137 and PS1 (C21 left, C22 and
# R20 right of it make room), its side 2, the pull-ups and the DAC to its right; J7 in the free
# corner right of C34 (no a2 copper within 8 mm); the current source by RV1 (now 10k, the
# maximum) and Q4's base (DRV)
_sx = (SLOT[0] + SLOT[2]) / 2
PLACE.update({
    "U9": (_sx, 73.6, 0, "F"),          # SOIC-16W: pins 1-8 (side 1) left of the slot, 9-16 right
    "C39": (_sx - 7.5, 72.0, 90, "F"),  # VCC1, by pin 3
    "C21": (_sx - 7.5, 77.8, 270, "F"), # PS1's input cap, moved left; GND pad down, to J7
    "J7": (82.88, 85.4, 90, "F"),       # 1x4 along the bottom edge: GND, VI2C, SDA, SCL from the left
    # side 2, drawn in (customize): SDA_K and SCL_K straight from U9 into U10 (turned), a pull-up on
    # each, a V5K rail above them for U9, C38, C36, C37, U10 and R81, and R82 fed through two vias
    "U10": (_sx + 12.3, 75.19, 180, "F"),
    "R81": (_sx + 7.2, 73.42, 270, "F"), "R82": (_sx + 9.1, 76.33, 90, "F"),
    "C38": (_sx + 8.2, 69.3, 0, "F"), "C36": (_sx + 11.5, 69.3, 0, "F"), "C37": (_sx + 14.8, 69.3, 0, "F"),
    "R20": (_sx + 17.4, 73.9, 0, "F"),  # heater buck enable, moved right
    "C22": (130.0, 73.0, 0, "F"),       # PS1's V9K output cap, moved to the free space below Q4
    "Q14": (140.3, 57.2, 0, "F"), "R79": (144.0, 55.2, 90, "F"),
    "R80": (145.0, 59.6, 0, "F"), "C35": (147.0, 55.2, 90, "F"),
    "D17": (126.3, 68.0, 270, "F"),    # beside Q17's emitter, its K pad onto Q4's K via
    # the push-pull grid driver: the pull-up by Q3 and Q4 (R83, C40, C41 above Q3, Q17 between R26
    # and Q4), the clamp and the pulsed pull-down in the free space between Q5 / R29 and J3, the
    # beam-on level REF (R84, R85, C43) right of R28, by Q14
    "R83": (119.0, 61.3, 90, "F"), "C40": (121.0, 61.3, 90, "F"), "C41": (123.0, 61.3, 90, "F"),
    "Q17": (129.0, 64.5, 0, "F"),
    "Q15": (137.2, 73.5, 180, "F"), "D18": (140.35, 73.5, 270, "F"), "R86": (143.6, 73.5, 270, "F"),
    "C42": (147.1, 73.5, 270, "F"),
    "Q16": (140.35, 78.6, 90, "F"), "R87": (140.35, 81.3, 0, "F"), "Q18": (144.2, 78.5, 180, "F"),
    "D19": (147.1, 78.5, 270, "F"),
    "R85": (145.0, 63.2, 90, "F"), "R84": (147.2, 62.8, 90, "F"), "C43": (146.0, 67.5, 0, "F"),
})
# the 5 V LDO and its caps into the free corner by H4, out from under the pull-down (room for its
# grid rail and PD_B links on B.Cu)
for _ref in ("U5", "C25", "C26"):
    _x, _y, _r, _s = PLACE[_ref]
    PLACE[_ref] = (_x + 7.0, _y, _r, _s)
# resistor chains (bleeders, zener current, arc limit) are turned 270: pad 1 on top, so each
# one's pad 2 meets the next one's pad 1

# render_placement.py colours
NET_COLORS = [
    ("HT", "#d7191c", "HT +251 V"), ("SW_HT", "#d7191c", "HT +251 V"),
    ("K", "#2c7bb6", "cathode side (K, -490 V)"), ("G_NEG", "#2c7bb6", "cathode side (K, -490 V)"),
    ("N1", "#7b3294", "pumps"), ("N2", "#7b3294", "pumps"), ("N3", "#7b3294", "pumps"),
    ("H500", "#e66101", "a2 supply"), ("H750", "#e66101", "a2 supply"), ("A2", "#e66101", "a2 supply"),
    ("X_IN", "#1a9850", "X / Y in"), ("Y_IN", "#1a9850", "X / Y in"),
]

# CPL corrections on top of export_fab's footprint table, from JLC's preview:
# the 6N137 (SMDIP-8) and TPS54202H (TSOT-23-6) models sit a quarter turn clockwise short, the
# HT7550 (SOT-23) and MCP4725 (SOT-23-6) a quarter turn the other way. The STD7N60M2 needs none
# (the first board's FQD2N60C needed 270)
JLC_ROTATION = {"U6": 270, "U4": 270, "U5": 90, "U10": 90}
# and shifted models (mm): Q2's legs didn't reach their pads, U2's only just
JLC_OFFSET = {"Q2": (-1.8, 0), "U2": (-0.4, 0)}

# the name, in the free area below the negative pumps, and next to it a unicorn (unicorn.py)
SILK = [("tube-board-74a v0.2", 22.0, 69.0, 1.0, "B"),
        ("ARCADE SCOPE CLOCK", 123.6, 34.0, 1.3, "F"), ("tube-board-74a", 123.6, 37.3, 2.0, "F"),
        ("v0.2", 123.6, 40.6, 1.3, "F"), ("GND", 43.0, 2.7, 1.0, "F"), ("Claude", 142.6, 41.8, 1.0, "F")]
UNICORN_AT = (136.2, 31.9)


def customize(board, ctx):
    """The isolation slot (Edge.Cuts), a K pour under the cathode side, and the GND pours
    cut back to leave the charge-pump and a2 areas without copper (both layers)."""
    pcbnew = ctx.pcbnew
    # VPD leaves the CH224D's 0.4 mm-pitch pin 2 on a pre-drawn 0.2 mm stub (no router neck-down)
    px, py = ctx.pad("U1", "2")
    cx, cy = ctx.pad("C3", "1")
    ctx.track("/VPD", [(px, py), (px - 1.2, py), (px - 1.2, cy), (cx, cy)], 0.2)
    ctx.track("/VPD", [(px - 1.2, cy), (cx, cy)], 0.4)
    # and on from the polyfuse (F1) to that stub: the DG7-32 board's route, which the router
    # doesn't find again here (F.Cu to a via, B.Cu down the left, a via by the stub)
    fx, fy = ctx.pad("F1", "2")
    ctx.track("/VPD", [(fx, fy), (fx - 0.45, fy), (12.77, 13.64)], 0.4)
    ctx.via(12.77, 13.64, "/VPD")
    ctx.track("/VPD", [(12.77, 13.64), (12.77, 19.59), (11.22, 21.14), (11.22, 24.92)], 0.4, pcbnew.B_Cu)
    ctx.via(11.22, 24.92, "/VPD")
    ctx.track("/VPD", [(11.22, 24.92), (11.22, 25.47), (px - 1.2, py)], 0.4)
    # SW_HT from the a2 pumps' C31 over the keepout to the negative pumps' C13
    ax, ay = ctx.pad("C31", "1")
    bx, by = ctx.pad("C13", "1")
    ctx.track("/SW_HT", [(ax, ay), (ax, SW_HT_Y), (bx - 2.0, SW_HT_Y), (bx, by)], 0.4)
    # BLANK_IN from J2 up into the corridor and along it to R23, clear of the a2 band and J6
    jx, jy = ctx.pad("J2", "5")
    rx, ry = ctx.pad("R23", "1")
    ctx.track("/BLANK_IN", [(jx, jy), (jx + 1.27, jy - 1.27), (jx + 1.27, 46.5), (95.8, 46.5), (95.8, ry)], 0.25, pcbnew.B_Cu)
    ctx.via(95.8, ry, "/BLANK_IN")
    ctx.track("/BLANK_IN", [(95.8, ry), (rx, ry)], 0.25)
    # focus: the trimmer's wiper to R32, and g3 on to J3 pin 5 (RV2's pins sit too close
    # together for the router's 1.3 mm)
    wx, wy = ctx.pad("RV2", "2")
    ax, ay = ctx.pad("R32", "1")
    ctx.track("/F_WIP", [(wx, wy), (wx, ay), (ax, ay)], 0.3)
    # The a2 ladder, drawn in: every stage's diodes and caps face so that each node joins its
    # pads straight across, without a pad of another node in between (D11, D13 and C32 turned)
    P = ctx.pad
    ctx.track("/HP1", [P("C30", "2"), P("D11", "1"), P("D12", "2")], 0.4)
    ctx.track("/HP2", [P("C31", "2"), P("D13", "1"), P("D14", "2")], 0.4)
    ctx.track("/H500", [P("D12", "1"), P("D13", "2")], 0.4)
    ctx.track("/H500", [P("D12", "1"), P("C32", "1")], 0.4)
    ax, ay = P("D13", "2")
    rx, ry = P("R70", "2")
    cx, cy = P("C33", "2")
    ctx.track("/H500", [(ax, ay), (rx, ry)], 0.4)
    ctx.track("/H500", [(ax, cy), (cx, cy)], 0.4)
    cx, cy = P("C32", "1")
    rx, ry = P("R67", "1")
    ctx.track("/H500", [(cx, cy), (rx + 1.5, cy), (rx, cy + 1.5), (rx, ry)], 0.4)
    cx, cy = P("C32", "2")
    rx, ry = P("R68", "2")
    ctx.track("/HT", [(cx, cy), (cx, ry - 1.5), (cx - 1.5, ry), (rx, ry)], 0.4)
    # H750 from D14 round the right of C33 (its H500 pad faces up) into C33's lower pad, and on
    # down the right of the bleeder column to R69's lower pad
    dx, dy = P("D14", "1")
    cx, cy = P("C33", "1")
    hx, hy = P("R69", "1")
    ctx.track("/H750", [(dx, dy), (dx + 3.4, dy + 3.4), (dx + 3.4, cy), (cx, cy)], 0.4)
    ctx.track("/H750", [(cx, cy), (hx + 3.5, cy + 2.0), (hx + 3.5, hy), (hx, hy)], 0.4)
    # the cathode side's pads join the K pour solid: spokes get starved among the HV clearances
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if p.GetNetname() == "/K":
                p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
    # H750 from R69 straight down across the corridor to the zener D15
    hx, hy = ctx.pad("R69", "1")
    dx, dy = ctx.pad("D15", "1")
    ctx.track("/H750", [(hx, hy), (dx, dy)], 0.4)
    # J6 (a2, a through-hole pad) keeps every bottom-side track 3.2 mm away; its own a2 track is on F.Cu
    jx, jy = ctx.pad("J6", "1")
    ctx.add_track_keepout(ctx.rect_poly(jx - 5.3, jy - 5.3, jx + 5.3, jy + 5.3), pcbnew.B_Cu, "around J6")
    for x0, y0, x1, y1 in CORRIDOR_F_KEEPOUTS:
        ctx.add_track_keepout(ctx.rect_poly(x0, y0, x1, y1), pcbnew.F_Cu, "corridor: H750 crossing")
    bx, by = ctx.pad("R32", "2")
    jx, jy = ctx.pad("J3", "5")
    ctx.track("/G3_OUT", [(bx, by), (bx + 2.5, by + 1.2)], 0.3)
    ctx.via(bx + 2.5, by + 1.2, "/G3_OUT")
    # on B.Cu along the top of the grid driver and down beside J3, so it doesn't cut the driver in two
    gx = jx - 3.0
    ctx.track("/G3_OUT", [(bx + 2.5, by + 1.2), (gx - 1.0, by + 1.2), (gx, by + 2.2), (gx, jy), (jx, jy)], 0.3, pcbnew.B_Cu)
    # the N1 bleeder's middle (R17's GND pad keeps the router 2.6 mm away from it)
    ctx.track("/N1_BL", [ctx.pad("R16", "2"), ctx.pad("R17", "1")], 0.4)
    # the first negative stage, drawn in (D5 turned: P1 across the top, N1 across the bottom):
    # P1 from D4 to D5, N1 from D5 to D6, down to C14 and over to the bleeder R16; D4's GND end
    # is boxed in by them, so it goes down on B.Cu to C14's GND, which joins R17's
    ctx.track("/P1", [ctx.pad("D4", "2"), ctx.pad("D5", "1")], 0.4)
    ctx.track("/N1", [ctx.pad("D6", "1"), ctx.pad("D5", "2"), ctx.pad("C14", "2")], 0.4)
    ctx.track("/N1", [ctx.pad("C14", "2"), ctx.pad("R16", "1")], 0.4)
    dx, dy = ctx.pad("D4", "1")
    cx, cy = ctx.pad("C14", "1")
    gx, gy = ctx.pad("R17", "2")
    ctx.track("GND", [(dx, dy), (dx, dy + 3.0)], 0.4)
    ctx.via(dx, dy + 3.0, "GND")
    ctx.track("GND", [(dx, dy + 3.0), (dx, gy)], 0.4, pcbnew.B_Cu)
    ctx.via(dx, gy, "GND")
    ctx.track("GND", [(cx, cy), (cx - 3.0, gy), (gx, gy)], 0.4)
    gx, gy = ctx.pad("R17", "2")
    cx, cy = ctx.pad("C19", "2")
    ctx.track("GND", [(gx, gy), (cx, cy)], 0.4)
    # the corridor's GND pour, cut off from the rest by the tracks down to the a2 band: a via.
    # Not at the cathode end (x 130) any more: the router keeps only 1.6 mm from GND for the grid
    # nets (HVG), and G1_OUT or G_NEG, ~480-610 V below GND, came within 2 mm of it. stitch.py's
    # vias there keep the full spacing.
    ctx.via(97.0, 46.0, "GND")
    # C4's GND end gets boxed in by the CH224D's tracks: its own via, just below it
    px, py = ctx.pad("C4", "2")
    ctx.track("GND", [(px, py), (px + 0.8, py + 2.0)], 0.4)
    ctx.via(px + 0.8, py + 2.0, "GND")
    # PLATE_X1 from R48 into J4 pin 4 from the left, between the anode and D2 pins; its
    # vertical leg 2.5 mm left of the pins: 1.7 mm from R88's middle pad, 1.5 mm from the anode pin
    rx, ry = ctx.pad("R48", "2")
    jx, jy = ctx.pad("J4", "4")
    ctx.track("/PLATE_X1", [(rx, ry), (jx - 2.5, ry), (jx - 2.5, jy), (jx, jy)], 0.3)
    # The other plates too: the router took them past a GND pad (1.06 mm, 1.25 needed).
    # PLATE_X2 on B.Cu from J4 pin 5 down past PLATE_X1, a via level with R51, straight in.
    rx, ry = ctx.pad("R51", "2")
    jx, jy = ctx.pad("J4", "5")
    ctx.track("/PLATE_X2", [(jx, jy), (jx - 1.83, jy), (jx - 2.5, jy + 0.67), (jx - 2.5, ry)], 0.3, pcbnew.B_Cu)
    ctx.via(jx - 2.5, ry, "/PLATE_X2")
    ctx.track("/PLATE_X2", [(jx - 2.5, ry), (rx, ry)], 0.3)
    # PLATE_Y1 down from J4 pin 1, 45 deg into R63 (2 mm from R92's middle pad); PLATE_Y2 outside it,
    # between it and the Y trunk's HT via, into R66.
    rx, ry = ctx.pad("R63", "2")
    jx, jy = ctx.pad("J4", "1")
    ctx.track("/PLATE_Y1", [(jx, jy), (jx, ry - 3.5), (rx + 1.44, ry), (rx, ry)], 0.3)
    rx, ry = ctx.pad("R66", "2")
    jx, jy = ctx.pad("J4", "2")
    ctx.track("/PLATE_Y2", [(jx, jy), (jx + 1.92, jy), (jx + 1.92, ry - 2.4), (jx - 0.48, ry), (rx, ry)], 0.3)
    # The deflection followers (SOT-23): the collector pad is ~0.5 mm from the base and output
    # pads. DRC allows it (HV_PARTS: the MMBTA42 is rated for it), the router doesn't, and then
    # reaches none of the three. So each pin gets a stub, from its pad's far end: the collector straight up into an HT
    # link between its two loads' HT pads, the base 2 mm left (to the PZTA42's collector tab),
    # the output 1.7 mm right (to its column). The router goes on from the stubs' ends.
    # HT reaches the links on B.Cu under the loads (on F.Cu the followers and the column leave no
    # way between the pairs), a via at each link: one trunk per axis, so signals (X_IN, Y_IN, VB)
    # can still cross between the X and Y bands. The router feeds each from HT.
    # The followers' base and output connections are drawn whole: the router didn't finish them.
    # So are the trunks' HT feeds: X's from R14's HT pad and C10, down on B.Cu (as the router had it before
    # the followers); Y's from C34's HT via along y 74.9 below J2 to x 56, then on B.Cu along the bottom
    # edge into the trunk's lower end (the Y column and its plate tracks are in the way above).
    # Base: from its stub at 45 deg up into the PZTA42's collector tab. Output: from its stub up
    # to the nearest pad of its group (clear of the HT pads and the other group), and the group's two output pads (1k, 240k) linked on the left, and the two 240k's middle pads on the right.
    trunks = {"X": [], "Y": []}
    for q, (la, lb), net, pair, group, mid in (
            ("Q19", ("R46", "R47"), "X_%s1", "Q6", ("R88", "R48"), ("R88", "R89")),
            ("Q20", ("R49", "R50"), "X_%s2", "Q7", ("R51", "R90"), ("R90", "R91")),
            ("Q21", ("R61", "R62"), "Y_%s1", "Q10", ("R92", "R63"), ("R92", "R93")),
            ("Q22", ("R64", "R65"), "Y_%s2", "Q11", ("R66", "R94"), ("R94", "R95"))):
        ax_, ay_ = ctx.pad(la, "1")
        bx_, by_ = ctx.pad(lb, "1")
        cx, cy = ctx.pad(q, "3")
        ctx.track("/HT", [(ax_, ay_), (cx, ay_), (bx_, by_)], 0.4)  # Freerouting joins tracks only
        ctx.via(cx, ay_, "/HT", 0.8, 0.3)                             # at end points: one at the stub
        trunks[net[0]].append((cx, ay_))
        ctx.track("/HT", [(cx, cy - 0.5), (cx, ay_)], 0.4)          # from the pad's far end:
        bx, by = ctx.pad(q, "1")                                      # ~1.5 mm from the other pins
        sx, sy = bx - 2.0, by + 0.5
        fp = board.FindFootprintByReference(pair)
        tab = max((p for p in fp.Pads() if p.GetNumber() == "2"), key=lambda p: p.GetPosition().x)
        p1 = fp.FindPadByNumber("1").GetPosition()                    # board coordinates, as ctx.pad
        ox, oy = pcbnew.ToMM(p1.x) - ctx.pad(pair, "1")[0], pcbnew.ToMM(p1.y) - ctx.pad(pair, "1")[1]
        tx, ty = pcbnew.ToMM(tab.GetPosition().x) - ox, pcbnew.ToMM(tab.GetPosition().y) - oy + 1.0
        ctx.track("/" + net % "C", [(bx, sy), (sx, sy), (sx - (sy - ty), ty), (tx, ty), (tx, ty - 1.0)], 0.3)
        # the PZTA42's collector pin straight under its body to the tab (1.4 mm from base and
        # emitter): left to the router, it went round and came within 0.76 mm of the base
        pin = min((p for p in fp.Pads() if p.GetNumber() == "2"), key=lambda p: p.GetPosition().x)
        ctx.track("/" + net % "C", [(pcbnew.ToMM(pin.GetPosition().x) - ox, ty - 1.0), (tx, ty - 1.0)], 0.3)
        ex, ey = ctx.pad(q, "2")
        g = [ctx.pad(r, "1") for r in group]                         # the 1k is the one nearest the stub
        near = min(g, key=lambda p: abs(p[1] - ey))
        vx = ex + 2.2                                                 # up, then 45 deg into the pad
        if abs(near[1] - (ey + 0.5)) < 1.2:                           # (or straight, if level)
            pts = [(ex, ey + 0.5), (vx, ey + 0.5), near]
        else:
            pts = [(ex, ey + 0.5), (vx, ey + 0.5), (vx, near[1] + 1.0), (vx + 1.0, near[1]), near]
        ctx.track("/" + net % "F", [p for i, p in enumerate(pts) if i == 0 or p != pts[i - 1]], 0.3)
        ctx.track("/" + net % "F", sorted(g, key=lambda p: p[1]), 0.3)
        ctx.track("/" + net % "M", [ctx.pad(mid[0], "2"), ctx.pad(mid[1], "1")], 0.3)
    for t in trunks.values():
        ctx.track("/HT", t, 0.4, pcbnew.B_Cu)
    hx, hy = ctx.pad("R14", "1")
    tx, ty = trunks["X"][0]
    ctx.track("/HT", [(hx, hy), (hx - 0.8, hy - 0.8), (hx - 4.3, hy - 0.8)], 0.4)
    ctx.via(hx - 4.3, hy - 0.8, "/HT", 0.8, 0.3)
    ctx.track("/HT", [(hx - 4.3, hy - 0.8), (hx - 6.3, hy - 0.8), (hx - 6.3, ty - 4.7), (tx, ty)], 0.4, pcbnew.B_Cu)
    cx, cy = ctx.pad("C10", "1")                                    # and on to C10, at 45 deg (the router
    ctx.track("/HT", [(cx, cy), (cx + 5.7, cy + 5.7), (hx - 6.3, hy - 0.8)], 0.4, pcbnew.B_Cu)  # didn't always)
    cx, cy = ctx.pad("C34", "2")
    vx, vy = cx - 12.94, cy - 7.18                                  # C34's HT via (below)
    bx, by = trunks["Y"][-1]
    ex_ = vx - 11.06                                                # x 56: the plates pass on its left
    ctx.track("/HT", [(vx, vy), (ex_, vy)], 0.4)
    ctx.via(ex_, vy, "/HT", 0.8, 0.3)
    ctx.track("/HT", [(ex_, vy), (ex_, by + 2.0), (ex_ - 2.5, by + 4.5), (bx + 2.5, by + 4.5), (bx, by + 2.0), (bx, by)],
              0.4, pcbnew.B_Cu)
    # a2 from C34 straight to J6 on F.Cu: no a2 via near the corridor's low-voltage tracks
    ax, ay = ctx.pad("C34", "1")
    jx, jy = ctx.pad("J6", "1")
    ctx.track("/A2", [(ax, ay), (jx, jy)], 0.4)
    # A2Z from the zener to the arc-limit chain and the zener-current chain
    ctx.track("/A2Z_M", [ctx.pad("D15", "2"), ctx.pad("D16", "1")], 0.4)
    ctx.track("/A2Z", [ctx.pad("D16", "2"), ctx.pad("R71", "1"), ctx.pad("R75", "1")], 0.4)
    # and the end of the arc-limit chain, R73 -> R74 -> C34, straight down
    for (r1, p1), (r2, p2), net in ((("R73", "2"), ("R74", "1"), "/A2_3"), (("R74", "2"), ("C34", "1"), "/A2")):
        ctx.track(net, [ctx.pad(r1, p1), ctx.pad(r2, p2)], 0.4)
    # R15's GND end sits in the corridor, where the F.Cu pour is thin: its own via
    px, py = ctx.pad("R15", "2")
    ctx.track("GND", [(px, py), (px + 0.8, py + 1.6)], 0.4)
    ctx.via(px + 0.8, py + 1.6, "GND")
    # The pours around the isolator and the DAC get cut into islands by their tracks. The K pour
    # on B.Cu covers the whole cathode side, so a K via from each F.Cu piece ties it in; on side 1
    # a B.Cu link under U9's body joins its GND pins 4 and 7 (C21, PS1 and J7 below, the rest above)
    def outward_via(ref, pad, net, d):
        px, py = ctx.pad(ref, pad)
        cx, cy = PLACE[ref][:2]
        n = max(math.hypot(px - cx, py - cy), 1e-6)
        vx, vy = px + (px - cx) / n * d, py + (py - cy) / n * d
        ctx.track(net, [(px, py), (vx, vy)], 0.4)
        ctx.via(vx, vy, net)
    for pad in ("16", "9"):
        outward_via("U9", pad, "/K", -1.9)        # inward: under the body, K side of the slot
    outward_via("C37", "2", "/K", 1.4)
    outward_via("Q4", "3", "/K", 1.3)
    outward_via("R22", "2", "/K", 1.3)
    # the grid driver's K pads (Q17's and Q18's bases, the recharge diodes, REF's cap) and the
    # LDO's corner sit among the driver's tracks: each its own via into the B.Cu K pour
    for ref, pad, d in (("Q17", "1", 1.2), ("Q18", "1", 1.2), ("D19", "2", 1.2),
                        ("C43", "2", 1.2), ("U5", "1", 1.2), ("C26", "2", 1.2), ("C25", "2", 1.2), ("C35", "2", 1.2),
                        ("U4", "1", 1.2), ("C22", "2", 1.2), ("C24", "2", 1.2)):
        outward_via(ref, pad, "/K", d)
    # the grid driver's clamp and pull-down, drawn: too tight for the router. Row 1: Q15, D18, R86,
    # C42 (CL_E along the top); D18's DRV pad straight down to Q16's collector; R87 under Q16
    P = ctx.pad
    ctx.track("/CL_E", [P("Q15", "2"), P("D18", "1"), P("R86", "1")], 0.4)
    ctx.track("/DRV", [P("D18", "2"), P("Q16", "3")], 0.4)
    (ax, ay), (bx, by) = P("Q15", "1"), P("R86", "2")
    va, vb = (ax + 0.1, ay + 1.4), (bx, by + 1.2)            # REF under the DRV link, on B.Cu
    ctx.track("/REF", [(ax, ay), va], 0.4)
    ctx.track("/REF", [(bx, by), vb], 0.4)
    ctx.via(*va, "/REF")
    ctx.via(*vb, "/REF")
    ctx.track("/REF", [va, vb], 0.4, pcbnew.B_Cu)
    cx, cy = P("C43", "1")                                    # and up to C43, right of R86
    ctx.track("/REF", [(bx, by), (bx + 1.7, by - 1.7), (bx + 1.7, cy + 1.0), (cx, cy + 1.0 + (bx + 1.7 - cx)), (cx, cy)], 0.4)
    ctx.track("/PD_E", [P("C42", "2"), P("D19", "1"), P("Q18", "2")], 0.4)
    # Q16 over R87: base over PD_B, emitter over G_NEG. Q18's PD_B and the grid rail reach them on B.Cu
    ctx.track("/PD_B", [P("Q16", "1"), P("R87", "1")], 0.4)
    ctx.track("/G_NEG", [P("Q16", "2"), P("R87", "2")], 0.4)
    (qx, qy), (rx, ry) = P("Q18", "3"), P("R87", "1")
    va, vb = (qx, qy + 1.25), (rx - 1.15, ry)
    ctx.track("/PD_B", [(qx, qy), va], 0.4)
    ctx.track("/PD_B", [(rx, ry), vb], 0.4)
    ctx.via(*va, "/PD_B")
    ctx.via(*vb, "/PD_B")
    ctx.track("/PD_B", [va, vb], 0.4, pcbnew.B_Cu)
    (gx, gy), (fx, fy) = P("R87", "2"), P("Q15", "3")
    va, vb = (gx, gy + 1.2), (fx - 0.55, fy + 1.1)
    ctx.track("/G_NEG", [(gx, gy), va], 0.4)
    ctx.track("/G_NEG", [(fx, fy), vb], 0.4)
    ctx.via(*va, "/G_NEG")
    ctx.via(*vb, "/G_NEG")
    ctx.track("/G_NEG", [va, (vb[0], va[1]), vb], 0.4, pcbnew.B_Cu)
    # the clamp Q15's collector to Q5's (both on the grid rail)
    (ax, ay), (bx, by) = ctx.pad("Q15", "3"), ctx.pad("Q5", "3")
    ctx.track("/G_NEG", [(ax, ay), (bx, ay - (ax - bx)), (bx, by)], 0.4)
    # C22's K pad: around Q4's DRV pin to Q4's K pin (its via alone lands in a B.Cu island)
    (kx, ky), (qx, qy) = ctx.pad("C22", "2"), ctx.pad("Q4", "3")
    ctx.track("/K", [(kx, ky), (qx, ky - 1.5), (qx, qy)], 0.4)
    # the router's tracks along the right edge come out 2 um inside the 0.3 mm edge clearance
    ctx.add_track_keepout(ctx.rect_poly(BOARD_W - 0.5, 0.0, BOARD_W, BOARD_H), pcbnew.B_Cu, "right edge")
    ctx.add_track_keepout(ctx.rect_poly(BOARD_W - 0.5, 0.0, BOARD_W, BOARD_H), pcbnew.F_Cu, "right edge")
    ctx.track("/PU_E", [ctx.pad("D17", "1"), ctx.pad("Q17", "2")], 0.4)
    ctx.track("/K", [ctx.pad("D17", "2"), (ctx.pad("Q4", "3")[0] - 1.3, ctx.pad("Q4", "3")[1])], 0.4)
    # TP3 (K) gets boxed in by the REF and G_NEG tracks around Q14: its own via into the B.Cu pour
    tx, ty = ctx.pad("TP3", "1")
    ctx.track("/K", [(tx, ty), (tx - 1.4, ty)], 0.4)
    ctx.via(tx - 1.4, ty, "/K")
    # C70 (the X op-amp's decoupling) can get its GND pad boxed in by the deflection tracks
    outward_via("C70", "2", "GND", 1.2)
    # C19 and C20 have their K pads in the GND corridor: on B.Cu straight down into the K pour
    for ref in ("C19", "C20"):
        kx, ky = ctx.pad(ref, "1")
        ctx.track("/K", [(kx, ky), (kx, K_AREA[1] + 1.6)], 0.4, pcbnew.B_Cu)
    # HT from C34 away from its a2 pad: down, then on B.Cu to the left of R77 (the router went
    # diagonally past the a2 pad)
    hx, hy = ctx.pad("C34", "2")
    rx, ry = ctx.pad("R77", "2")
    ctx.track("/HT", [(hx, hy), (hx - 1.64, hy + 1.64), (hx - 4.12, hy + 1.64)], 0.4)
    ctx.via(hx - 4.12, hy + 1.64, "/HT")
    ctx.track("/HT", [(hx - 4.12, hy + 1.64), (hx - 12.94, hy - 7.18)], 0.4, pcbnew.B_Cu)
    ctx.via(hx - 12.94, hy - 7.18, "/HT")
    ctx.track("/HT", [(hx - 12.94, hy - 7.18), (rx - 0.41, hy - 7.18), (rx, ry)], 0.4)
    (ax, ay), (bx, by) = ctx.pad("U9", "4"), ctx.pad("U9", "7")
    gx = ax + 2.2
    ctx.track("GND", [(ax, ay), (gx, ay)], 0.4)
    ctx.track("GND", [(bx, by), (gx, by)], 0.4)
    ctx.via(gx, ay, "GND")
    ctx.via(gx, by, "GND")
    ctx.track("GND", [(gx, ay), (gx, by)], 0.4, pcbnew.B_Cu)
    # I2C, side 2 (see PLACE): the V5K rail at y = rail, its stubs, the pull-ups, the via pair to R82
    P = ctx.pad
    ux, uy = P("U9", "14")
    rail = 70.7
    rx1 = P("C37", "1")[0] + 1.2
    ctx.track("/V5K", [(ux, uy), (P("C38", "1")[0] - 0.9, uy), (P("C38", "1")[0], rail), (rx1, rail)], 0.4)
    for ref, pad in (("C38", "1"), ("C36", "1"), ("C37", "1"), ("U10", "3"), ("R81", "1")):
        x, y = P(ref, pad)
        ctx.track("/V5K", [(x, y), (x, rail)], 0.4)
    lo = P("R82", "1")[1] - 0.15
    ctx.track("/V5K", [(P("R82", "1")[0], lo), (rx1, lo)], 0.4)
    ctx.via(rx1, rail, "/V5K")
    ctx.via(rx1, lo, "/V5K")
    ctx.track("/V5K", [(rx1, rail), (rx1, lo)], 0.4, pcbnew.B_Cu)
    # R24 (the 6N137's pull-up) to Q3's emitter: under R25 on B.Cu (the router leaves U6's V5K an island)
    ax, ay = P("R24", "1")
    qx, qy = P("Q3", "2")
    va, vb = (ax + 0.8, ay + 0.7), (qx, qy + 1.15)
    ctx.track("/V5K", [(ax, ay), va], 0.4)
    ctx.track("/V5K", [(qx, qy), vb], 0.4)
    ctx.via(*va, "/V5K")
    ctx.via(*vb, "/V5K")
    ctx.track("/V5K", [va, vb], 0.4, pcbnew.B_Cu)
    ctx.track("/V5K", [vb, (rx1, vb[1] + (vb[0] - rx1)), (rx1, rail)], 0.4, pcbnew.B_Cu)   # on to the rail's via
    ctx.track("/SDA_K", [P("U9", "12"), P("U10", "4")], 0.3)
    sx, sy = P("U9", "11")
    cx, cy = P("U10", "5")
    ctx.track("/SCL_K", [(sx, sy), (cx - 0.7, sy), (cx, cy)], 0.3)
    ax, ay = P("U10", "6")                 # A0 to K (address 0x60): under the body to pin 2
    kx, ky = P("U10", "2")
    ctx.track("/K", [(ax, ay), (ax + 0.75, ay), (ax + 1.45, ay - 0.7), (kx, ky)], 0.25)
    # I2C, side 1: VI2C, SDA, SCL fan out to J7 (no crossings); J7's GND sits in the a2 band (no
    # GND pour): along the bottom edge, under J7's other pins, to C21's GND pad
    jx = {n: P("J7", n)[0] for n in "1234"}
    jy = P("J7", "1")[1]
    x5, y5 = P("U9", "5")
    x6, y6 = P("U9", "6")
    x3, y3 = P("U9", "3")
    c1x, c1y = P("C39", "1")
    def fan(net, pts, xj):
        (x0, y0) = pts[-1]
        d = x0 - xj                          # 45 degrees down to J7's column, then straight down
        ctx.track(net, pts + [(xj, y0 + d), (xj, jy)], 0.3)
    fan("/SCL", [(x6, y6), (95.6, y6)], jx["4"])
    fan("/SDA", [(x5, y5), (95.0, y5)], jx["3"])
    ctx.track("/VI2C", [(x3, y3), (c1x + 1.6, y3), (c1x + 0.5, c1y), (c1x, c1y)], 0.3)
    fan("/VI2C", [(c1x, c1y), (94.4, c1y)], jx["2"])
    gx, gy = P("C21", "2")
    ctx.track("GND", [(jx["1"], jy), (jx["1"], 87.2), (gx - 0.9, 87.2), (gx, 86.3), (gx, gy)], 0.4)
    x0, y0, x1, y1 = SLOT
    slot = pcbnew.PCB_SHAPE(board)
    slot.SetShape(pcbnew.SHAPE_T_RECT)
    slot.SetStart(ctx.mm(x0, y0))
    slot.SetEnd(ctx.mm(x1, y1))
    slot.SetLayer(pcbnew.Edge_Cuts)
    slot.SetWidth(pcbnew.FromMM(0.05))
    board.Add(slot)
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        ctx.add_zone(layer, "/K", ctx.rect_poly(*K_AREA), priority=1, name="K")
    gnd = pcbnew.SHAPE_POLY_SET()
    gnd.AddOutline(ctx.rect_poly(0, 0, BOARD_W, BOARD_H))
    for area in [PUMP_AREA] + HVA_AREAS:
        cut = pcbnew.SHAPE_POLY_SET()
        cut.AddOutline(ctx.rect_poly(*area))
        gnd.BooleanSubtract(cut)
    for z in board.Zones():
        if z.GetNetname() == "GND":
            z.Outline().RemoveAllContours()
            for i in range(gnd.OutlineCount()):
                z.Outline().AddOutline(gnd.Outline(i))
    # VIN15 from L1 to the taken-over track to PS1, U2 and the rest: B.Cu, round L1's SW_HT pin.
    # That pin is where the first board's L1 had its SW_HT pad, so the SW_HT tracks fit
    lx, ly = ctx.pad("L1", "1")
    ctx.track("/VIN15", [(lx, ly), (lx, 9.6), (lx + 2.05, 11.65), (60.74, 11.65), (62.2, 10.19)], 0.4, pcbnew.B_Cu)
    ctx.track("/VIN15", [(lx, ly), (46.49, ly)], 0.4)
    reuse_routing(board, ctx)
    draw_unicorn(board, ctx)


# ---------------------------------------------------------------- the tube-board-74a-old's routing
# Everything but the boost keeps that board's tracks, as fixed wiring: its HV layout is checked,
# and Freerouting only has the boost to do. Left out: the MC34063's nets, whatever touches the
# boost's new area on the nets it uses, and tracks too near a new pad. stitch.py sets its own vias.
BOOST_BOX = (23.5, 0.0, 52.5, 26.5)
BOOST_NETS = ("VIN15", "GND")
OLD_NETS = ("VSENSE", "SWE", "DRVC", "TC", "GATE", "FB_HT")


def reuse_routing(board, ctx):
    import os
    pcbnew = ctx.pcbnew
    here = os.path.dirname(os.path.abspath(__file__))
    old = pcbnew.LoadBoard(os.path.join(here, "..", "..", "tube-board-74a-old", "tube-board-74a-old.kicad_pcb"))
    a, b = (next(p for p in bd.FindFootprintByReference("Q2").Pads() if p.GetNumber() == "1").GetPosition() for bd in (old, board))
    if a != b:
        raise SystemExit("reuse_routing: the two boards' origins differ")
    q = PLACE["Q2"]
    fp = board.FindFootprintByReference("Q2").GetPosition()
    ox, oy = pcbnew.ToMM(fp.x) - q[0], pcbnew.ToMM(fp.y) - q[1]
    x0, y0, x1, y1 = BOOST_BOX
    nets = board.GetNetsByName()
    pads = [p for f in board.GetFootprints() for p in f.Pads()]

    def key(t):
        e = sorted(((t.GetStart().x, t.GetStart().y), (t.GetEnd().x, t.GetEnd().y)))
        return t.GetClass(), t.GetNetname(), t.GetLayer() if t.GetClass() != "PCB_VIA" else -1, tuple(e)

    def in_box(t):
        r = t.GetBoundingBox()
        return (pcbnew.ToMM(r.GetRight()) - ox > x0 and pcbnew.ToMM(r.GetLeft()) - ox < x1
                and pcbnew.ToMM(r.GetBottom()) - oy > y0 and pcbnew.ToMM(r.GetTop()) - oy < y1)

    have = {key(t) for t in board.GetTracks()}
    ends = {(t.GetNetname(), e.x, e.y) for t in old.GetTracks() if t.GetClass() != "PCB_VIA" for e in (t.GetStart(), t.GetEnd())}
    kept = dropped = 0
    for t in old.GetTracks():
        name, via = t.GetNetname(), t.GetClass() == "PCB_VIA"
        short = name.lstrip("/")
        if short in OLD_NETS or key(t) in have:
            continue
        if via and short in ("GND", "K") and (name, t.GetPosition().x, t.GetPosition().y) not in ends:
            continue                                    # a stitching via
        near = any(p.GetNetname() != name and any(
            p.IsOnLayer(l) and p.GetEffectiveShape(l).Collide(t.GetEffectiveShape(l), pcbnew.FromMM(0.2))
            for l in ((pcbnew.F_Cu, pcbnew.B_Cu) if via else (t.GetLayer(),))) for p in pads)
        stub = short == "VIN15" and 5.5e6 < t.GetLength() < 5.7e6    # by C4: ends nowhere on this board
        if near or stub or (short in BOOST_NETS and in_box(t)):
            dropped += 1
            continue
        n = t.Duplicate().Cast() if hasattr(t.Duplicate(), "Cast") else t.Duplicate()
        n.SetParent(board)
        n.SetNet(nets[name])
        n.SetLocked(True)
        board.Add(n)
        kept += 1
    print(f"{kept} tracks and vias taken over from tube-board-74a-old, {dropped} in the boost's way left out")


def draw_unicorn(board, ctx):
    import unicorn
    pcbnew, (ux, uy) = ctx.pcbnew, UNICORN_AT

    def shape(kind, a, b, width):
        g = pcbnew.PCB_SHAPE(board, kind)
        g.SetLayer(pcbnew.F_SilkS)
        g.SetStart(ctx.mm(ux + a[0], uy + a[1]))
        g.SetEnd(ctx.mm(ux + b[0], uy + b[1]))
        g.SetWidth(pcbnew.FromMM(width))
        board.Add(g)
        return g
    for pts in unicorn.lines():
        for a, b in zip(pts, pts[1:]):
            shape(pcbnew.SHAPE_T_SEGMENT, a, b, unicorn.WIDTH)
    for x, y, r in unicorn.DOTS:
        shape(pcbnew.SHAPE_T_CIRCLE, (x, y), (x + r / 2, y), r)      # a ring as wide as its radius: a dot
