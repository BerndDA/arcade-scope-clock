"""Board outline and part placement for tube-board-d14-362.kicad_pcb, from the D13-621GH board's. New: ACC's follower
between the plug J4 and U11, and the rotation coil's current sink at the bottom edge, beside J8.

mm from the top-left corner, y down; rotation counter-clockwise (KiCad).

  +------------------+-----------------+--------------------------------------------------------+
  | 15 V in, +12 V   | HT boost        | ladder: seven equal cells, ACC -> N7, 14 mm each      |
  | (0-15 V)         | (0..+252 V)     |----------+-------------------------------+--------------|
  +------------------+-----+-----------+ ACC,   | K filter, focus (N4 .. K)     | grid rail    |
  | op-amps and pairs, X   | plate     | J4       +------+----+-------------------+--------------+
  | op-amps and pairs, Y   | loads: 4  |  free    | side | :: | cathode side at K: blanking, grid |
  | (0-15 V)               | equal rows|          | 1    | :: | driver, brightness, J3            |
  +------------------------+-----------+----------+------+----+-----------------------------------+
  | J2, +5 V               |  free     |  PS1 across the barrier   | heater supply                 |
  +------------------------+-----------+---------------------------+-------------------------------+

The voltage falls from left to right, so neighbours are never far apart in voltage. BARRIER_X is the middle of the
isolators (U6, U9: 8.1 mm between their pads, a slot under them) and of PS1 (22.8 mm free of copper).

High voltage is drawn here, not left to the router: ladder(), the plate loads (LOAD_Y), the cathode filter, focus,
grid rail and ACC. The blocks that are the DG7-74A board's (15 V in, boost, op-amps, grid driver, brightness)
keep its places and take over its tracks (REUSE).

Clearances: V() has every high-voltage net as a function of ACC, HT and the switch node; the DRC rules follow from
the largest difference two nets can have at the same moment, by IPC-2221B B2 (external, uncoated).
"""
import itertools
import os

BOARD_W, BOARD_H, CORNER_R = 190.0, 128.0, 2.0
BARRIER_X = 109.8
SLOT = (BARRIER_X - 0.5, 52.0, BARRIER_X + 0.5, 93.0)

# ---------------------------------------------------------------- voltages
H_MAX, ACC_MAX = 264, 180          # HT at its highest; ACC: 158 V with RV6 at its end, and some to spare
PLATES = ("X1", "X2", "Y1", "Y2")
LADDER_N = {f"N{n}": n for n in range(1, 8)}

# net -> list of (ACC share, HT share, switch node share, offset): V = u * ACC + h * HT + s * HT * switch + o.
# More than one entry: it can be anywhere between them
V = {
    "ACC": [(1, 0, 0, 0)], "HT": [(0, 1, 0, 0)], "FB_M": [(0, .5, 0, 0)],
    "G5_T": [(0, 1, 0, 0), (0, .5, 0, 0)], **{n: [(0, 0, 0, 0), (0, .75, 0, 0)] for n in ("G5_W", "G5_Q", "G5_E", "G5")}, "G5_B": [(0, .5, 0, 0), (0, 0, 0, 0)],
    "ACC_T": [(0, 1, 0, 0), (0, .5, 0, 0)], "ACC_W": [(0, 0, 0, 0), (0, .75, 0, 0)], "ACC_Q": [(0, 0, 0, 0), (0, .75, 0, 0)],
    "ACC_B": [(0, .5, 0, 0), (0, 0, 0, 0)], "ACC_C": [(0, 1, 0, 0), (0, 0, 0, 0)],
    "HT_D": [(0, 1, 0, 0)], "SEN_B": [(0, 1, 0, 0)], "MON_C": [(0, 1, 0, 0), (0, 0, 0, 0)], "MON_Z": [(0, .57, 0, 0), (0, 0, 0, 0)],
    "SW_HT": [(0, 0, 1, 0)], "SW_L": [(0, 0, 1, 0)],
    "KF_M": [(1, -3, 0, 0)], "GN_M": [(1, -6.5, 0, -60)],
    "F_TOP": [(1, -4.6, 0, 0)], "F_BOT": [(1, -5.45, 0, 0)], "F_MID": [(1, -5.73, 0, 0)],
    **{n: [(1, -4.6, 0, 0), (1, -5.45, 0, 0)] for n in ("F_WIP", "G3_F", "G3_OUT")},
    "G_NEG": [(1, -6, 0, -125)], "PD_B": [(1, -6, 0, -125)],
}
for _n in range(1, 8):
    V[f"N{_n}"] = [(1, -_n, 0, 0)]
    V[f"BL{_n}"] = [(1, .5 - _n, 0, 0)]
    V[f"P{_n}"] = [(1, -_n, 1, 0)]             # from N(n) up to N(n-1), with the switch node
K_LOGIC = ("K", "V20K", "V5K", "V5K_IN", "HTR", "HSW", "HBST", "HFB", "HEN", "SS", "SS_E", "BLK_O", "Q3B", "Q3C", "PU_E", "PD_E",
           "SDA_K", "SCL_K", "BRT_DAC", "BRT_B", "QS_R", "QS_E")
GRID = ("DRV", "DRV_M", "GRID", "G1_OUT", "REF", "REF_M", "CL_E")
for _n in K_LOGIC:
    V[_n] = [(1, -6, 0, 0), (1, -6, 0, 23 if _n in ("V20K", "HSW", "HBST", "HEN", "V5K_IN") else 6)]
for _n in GRID:
    V[_n] = [(1, -6, 0, -125), (1, -6, 0, 6)]
# a plate's nets: anywhere from 0 to HT, but the string's taps follow its collector: (plate, share of HT - collector)
PLATE_NET = {}
for _p in PLATES:
    ax, s = _p
    for _n in (f"{ax}_C{s}", f"{ax}_F{s}", f"PLATE_{_p}"):
        PLATE_NET[_n] = (_p, 1.0)
    for _k in "AB":
        for _i in (1, 2, 3):
            PLATE_NET[f"{ax}_L{s}{_k}{_i}"] = (_p, _i / 4)
for _n in PLATE_NET:
    V[_n] = [(0, 0, 0, 0), (0, 1, 0, 0)]
LV = [(0, 0, 0, 0), (0, 0, 0, 15)]
# ACC 0 with HT up: the start, when everything on the ladder is at its lowest
STATES = [(u, h, s) for u in (0, ACC_MAX) for h in (0, H_MAX) for s in (0, 1)]


def delta_v(a, b):
    """The largest voltage between two nets at the same moment (None: a low-voltage net)."""
    if {a, b} <= {"ACC", "ACC_W", "ACC_Q"}:            # Q30's emitter and base with D37 between them, and 10k: a few volts
        return 30
    if a in PLATE_NET and b in PLATE_NET and PLATE_NET[a][0] == PLATE_NET[b][0]:
        return abs(PLATE_NET[a][1] - PLATE_NET[b][1]) * H_MAX
    if {a, b} <= {"HT", "HT_D", *PLATE_NET}:
        return max((PLATE_NET[n][1] for n in (a, b) if n in PLATE_NET), default=0) * H_MAX
    return max(abs((x[0] - y[0]) * u + (x[1] - y[1]) * h + (x[2] - y[2]) * h * s + x[3] - y[3])
               for x in V.get(a, LV) for y in V.get(b, LV) for u, h, s in STATES)


def ipc_b2(v):
    """IPC-2221B, external conductors, uncoated, up to 3050 m (B2), in mm."""
    for top, mm in ((30, 0.2), (150, 0.6), (300, 1.25), (500, 2.5)):
        if v <= top:
            return mm
    return round(2.5 + 0.005 * (v - 500), 2)


NET_CLASSES = [
    ("Default", 0.25, 0.2, 0.6, 0.3), ("Power", 0.5, 0.2, 0.8, 0.4),
    ("HT", 0.4, 1.3, 0.8, 0.4),          # HT, switch node, ACC, plates
    ("LADDER", 0.4, 1.3, 0.8, 0.4),      # all drawn
    ("FOCUS", 0.4, 1.3, 0.8, 0.4),       # all drawn
    ("KSIDE", 0.3, 0.2, 0.6, 0.3), ("GRID", 0.3, 0.65, 0.6, 0.3),
]
_CLASS = {
    "HT": ["HT", "HT_D", "SEN_B", "MON_C", "MON_Z", "FB_M", "G5_T", "G5_B", "G5_W", "G5_Q", "G5_E", "G5", "SW_HT", "SW_L", "ACC", "ACC_T", "ACC_W", "ACC_Q", "ACC_B", "ACC_C", *PLATE_NET],
    "LADDER": [f"{c}{n}" for c in ("N", "P", "BL") for n in range(1, 8)] + ["KF_M", "GN_M"],
    "FOCUS": ["F_TOP", "F_WIP", "F_BOT", "F_MID", "G3_F", "G3_OUT"],
    "KSIDE": list(K_LOGIC), "GRID": [*GRID, "G_NEG", "PD_B"],
}
NETCLASS_PATTERNS = ([("Power", f"/{n}") for n in ("VBUS", "VPD", "SRC", "VIN15")] + [("Power", "+12V")]
                     + [(c, f"/{n}") for c, nets in _CLASS.items() for n in nets]
                     + [("KSIDE", "unconnected-(PS1*")])     # its unused pins, or the router keeps 8 mm from them
ROUTER_CLASS_CLEARANCE = [(c, lv, 8.0) for c in ("KSIDE", "GRID") for lv in ("Default", "Power")] + [
    (a, b, 4.0) for a in ("LADDER", "FOCUS") for b in ("KSIDE", "GRID", "Default", "Power")]
FULL_GND_PREFIXES = ("U", "J", "C")
FULL_GND_REFS = ("R3",)


def _dru():
    import design
    rules = ["(version 1)", "# Generated by placement.py: IPC-2221B B2 (uncoated) for the largest voltage two nets can have between them"]
    names = sorted(V)
    lv = "(B.NetClass == 'Default' || B.NetClass == 'Power')"
    for i, a in enumerate(names):
        need = {}
        for b in names[i + 1:]:
            need.setdefault(ipc_b2(delta_v(a, b)), []).append(f"B.NetName == '/{b}'")
        need.setdefault(ipc_b2(delta_v(a, None)), []).append(lv)
        for mm, terms in sorted(need.items()):
            rules.append(f'(rule "{a} {mm}"\n  (constraint clearance (min {mm}mm))\n  (condition "A.NetName == \'/{a}\' && ({" || ".join(terms)})"))')
    # a part is rated for the voltage on it: between its own pads, and from its own tracks to its pads, its own
    # spacing is enough. (Two capacitors of 1 kV carry 750 V each at 2.7 mm; the isolators and PS1 are not exempt.)
    own = {"C_1812_4532Metric": 2.6, "D_SMA": 1.4, "R_1206_3216Metric": 1.5}
    for p in design.PARTS:
        nets = sorted({n for n in p["nets"].values() if n})
        if not set(nets) & set(V) or p["ref"] in ("U6", "U9", "PS1"):
            continue
        most = max((ipc_b2(delta_v(a if a in V else None, b if b in V else None)) for a, b in itertools.combinations(nets, 2)), default=0.2)
        mm = min(own.get(p["footprint"].split(":")[1], 0.2), most)
        rules.append(f'(rule "pads of {p["ref"]}"\n  (constraint clearance (min 0.2mm))\n'
                     f'  (condition "A.memberOfFootprint(\'{p["ref"]}\') && B.memberOfFootprint(\'{p["ref"]}\')"))')
        if len(nets) > 1:
            t = " || ".join(f"B.NetName == '{'' if n in ('GND', '+12V', '+5V') else '/'}{n}'" for n in nets)
            rules.append(f'(rule "{p["ref"]} and its own tracks"\n  (constraint clearance (min {mm}mm))\n'
                         f'  (condition "A.memberOfFootprint(\'{p["ref"]}\') && B.Type == \'Track\' && ({t})"))')
    # PS1's unused pins sit among its output's
    rules.append('(rule "PS1, not connected"\n  (constraint clearance (min 0.4mm))\n'
                 '  (condition "A.NetName == \'unconnected-(PS1*\' && B.NetClass == \'KSIDE\'"))')
    return "\n".join(rules) + "\n"


# ---------------------------------------------------------------- places
K_DX, K_DY = 5.0, 4.0                    # the cathode side's blocks, from their place on the 74A board
Y_DY = 11.0                              # the Y amplifier's
PLACE = {
    # 15 V in, as on the 74A board
    "J1": (4.2, 14.0, 270), "R1": (11.0, 9.0, 90), "R2": (11.0, 19.0, 90), "F1": (15.0, 14.0, 90), "D1": (19.0, 8.0, 90),
    "J5": (22.0, 3.8, 0), "C1": (19.0, 19.0, 90), "C2": (22.0, 19.0, 90), "U1": (14.0, 26.0, 0), "C3": (10.0, 26.0, 90),
    "C4": (18.0, 29.5, 0), "R3": (18.0, 23.5, 0), "D2": (4.0, 32.0, 0), "R4": (8.0, 32.0, 0), "U2": (15.0, 35.0, 0),
    "C5": (9.5, 37.0, 0), "C6": (20.0, 36.0, 90),
    # HT boost, as on the 74A board
    "U3": (31.0, 11.0, 0), "R10": (32.4, 16.0, 0), "C7": (28.6, 16.0, 180), "C72": (32.6, 4.9, 0), "C8": (36.6, 10.0, 0),
    "C9": (36.6, 5.2, 90), "R97": (25.4, 7.7, 180), "C73": (25.4, 9.3, 180), "C74": (28.0, 4.9, 0), "L1": (51.15, 8.5, 0),
    "TP5": (43.0, 5.0, 0), "R5": (46.5, 15.7, 0), "R9": (50.0, 15.7, 0), "R6": (43.5, 21.5, 90), "R7": (46.3, 21.5, 90),
    "R8": (49.1, 21.5, 90), "R96": (25.4, 14.4, 0), "C71": (25.4, 12.7, 180), "Q2": (58.0, 19.0, 0), "D3": (65.0, 19.0, 90),
    "C10": (38.0, 31.0, 0), "C11": (55.0, 33.0, 0), "R11": (28.0, 30.5, 90), "R12": (31.0, 30.5, 90), "R13": (25.4, 11.0, 180),
    "TP2": (66.0, 29.0, 0),
    # the shield's divider, ACC's capacitors, the plug
    "R14": (63.6, 37.7, 270), "RV3": (62.5, 42.9, 180), "R15": (72.5, 42.9, 0), 
    "C46": (75.0, 32.5, 180), "C12": (81.0, 43.5, 270), "TP6": (84.0, 37.0, 0), "J4": (66.6, 81.85, 90),
    # ACC's follower, between the plug and the isolators' side 1
    "R99": (75.9, 53.2, 270), "RV6": (75.9, 59.46, 90), "R100": (75.9, 69.9, 270), "R161": (80.2, 55.2, 270), "R160": (84.5, 53.8, 0),
    "Q30": (83.2, 60.5, 0), "D37": (83.0, 66.5, 180), "R162": (82.6, 70.0, 0),
    # the rotation coil's current
    "R163": (47.5, 113.0, 0), "RV7": (51.5, 116.0, 180), "Q31": (65.0, 117.0, 0), "R164": (60.0, 122.0, 180), "J8": (70.5, 122.8, 90),
    "D38": (71.77, 119.9, 0),
    # the shield's follower
    "Q29": (53.5, 38.0, 90), "R157": (50.2, 37.4, 270), "R158": (57.6, 41.0, 0), "R159": (58.0, 37.6, 0), "C81": (61.0, 56.2, 270),
    # bias, op-amps and pairs
    "R33": (3.5, 41.0, 0), "R34": (7.5, 41.0, 0), "C68": (11.5, 41.0, 0), "R35": (15.5, 41.0, 0), "R36": (19.5, 41.0, 0), "C29": (23.5, 41.0, 0),
    "U7": (8.0, 57.0, 0), "C70": (8.0, 51.5, 0), "R37": (3.0, 54.0, 90), "R38": (3.0, 58.0, 90), "R39": (13.0, 53.0, 0),
    "R40": (13.0, 61.0, 0), "R41": (17.5, 50.7, 0), "R42": (17.5, 60.7, 0), "Q6": (30.0, 53.0, 0), "Q7": (30.0, 63.0, 0),
    "R43": (24.2, 60.0, 90), "Q8": (21.5, 56.0, 0), "Q9": (21.5, 66.0, 0), "R44": (17.5, 55.0, 0), "R45": (17.5, 65.0, 0),
    # inputs, bottom left
    "J2": (12.0, 118.5, 90), "TP1": (30.5, 116.0, 0), "U12": (40.0, 116.0, 0), "C44": (44.0, 116.0, 90),
    # side 1 of the isolators, and room for a monitor (OPEN.md) left of it
    "R149": (36.3, 38.5, 270), "Q28": (31.5, 38.5, 180), "R150": (33.3, 41.05, 180), "D36": (27.15, 38.5, 180), "R151": (28.4, 41.5, 0),
    "R152": (89.8, 68.9, 180), "C78": (89.8, 70.5, 180),
    "U11": (94.0, 66.0, 0), "R23": (89.0, 65.0, 90), "C45": (94.0, 62.0, 180), "C28": (100.5, 64.0, 90),
    "J7": (94.0, 122.8, 90), "C39": (100.5, 76.0, 90),
    "U6": (BARRIER_X, 66.0, 0), "U9": (BARRIER_X, 77.6, 0),
    "PS1": (BARRIER_X - 20.3, 103.0, 0), "C21": (83.0, 102.0, 270),
    # heater supply and +5 V at K
    "C22": (141.0, 110.0, 0), "C79": (141.0, 107.2, 0), "U4": (141.0, 104.05, 0), "R20": (136.3, 105.4, 0), "R109": (136.3, 103.6, 180),
    "C23": (143.6, 101.7, 0), "L2": (147.4, 104.05, 0), "C24": (151.6, 105.5, 270), "C82": (154.4, 105.5, 270),
    "C83": (139.12, 99.9, 0), "R21": (139.08, 98.4, 0), "R22": (139.08, 101.4, 180),
    "C49": (131.0, 115.0, 180), "R107": (136.0, 113.0, 90), "D20": (139.0, 113.0, 90), "Q23": (143.0, 113.0, 0), "R108": (140.72, 96.9, 180),
    "R148": (141.0, 91.5, 0),
    # ladder's customers
    "R18": (160.5, 23.5, 270), "C19": (90.0, 34.0, 0), "C47": (99.5, 38.5, 270), "R101": (99.5, 31.5, 90),
    "R30": (132.5, 31.5, 270), "RV2": (130.0, 39.0, 180), "R31": (141.5, 39.0, 0), "R155": (147.0, 39.0, 0), "R32": (132.54, 44.4, 270),
    "C48": (132.54, 49.9, 270), "R102": (139.0, 45.86, 0), "J6": (150.0, 45.86, 180),
    "R78": (176.0, 26.0, 90), "R19": (176.0, 32.0, 90), "C20": (168.0, 41.0, 0), "D10": (168.0, 46.0, 0),
    "TP4": (177.0, 40.0, 0),
    # measuring points: the grid and K side by side right of J3, the shield above J4, the monitor's two between U11 and the slot
    "TP7": (167.5, 60.0, 0), "TP3": (174.0, 60.0, 0), "TP8": (66.5, 55.5, 0), "TP9": (90.6, 74.0, 0), "TP10": (98.0, 70.0, 0),
    "H1": (3.5, 3.5, 0), "H2": (BOARD_W - 3.5, 3.5, 0), "H3": (3.5, BOARD_H - 3.5, 0), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0),
}
# the Y amplifier: the X one, 19 mm + Y_DY further down
_X = "U7 C70 R37 R38 R39 R40 R41 R42 Q6 Q7 R43 Q8 Q9 R44 R45".split()
_Y = "U8 C80 R52 R53 R54 R55 R56 R57 Q10 Q11 R58 Q12 Q13 R59 R60".split()
for _a, _b in zip(_X, _Y):
    _x, _y, _r = PLACE[_a]
    PLACE[_b] = (_x, _y + 19.0 + Y_DY, _r)
for _refs, _y in ((("RV4", "R90", "R91", "R92", "C66"), 73.5), (("RV5", "R95", "R105", "R106", "C67"), 103.5)):   # centring
    for _ref, _x, _r in zip(_refs, (6.0, 16.0, 20.5, 25.0, 29.5), (180, 0, 0, 0, 0)):
        PLACE[_ref] = (_x, _y, _r)
# the cathode side's logic, as on the 74A board
_K = {
    "U5": (146.0, 84.0, 0), "C25": (142.5, 85.0, 90), "C26": (149.5, 84.0, 90), "R24": (114.5, 62.0, 90), "R25": (117.5, 65.5, 0),
    "Q3": (121.5, 65.5, 0), "R26": (125.5, 64.0, 90), "R83": (119.0, 61.3, 90), "C40": (121.0, 61.3, 90), "C41": (123.0, 61.3, 90),
    "D17": (126.3, 68.0, 270), "Q17": (129.0, 64.5, 0), "R27": (139.0, 63.0, 90), "R28": (142.0, 63.0, 90), "C42": (147.1, 73.5, 270),
    "D19": (147.1, 78.5, 270), "Q18": (144.2, 78.5, 180), "R87": (140.35, 81.3, 0), "Q16": (140.35, 78.6, 90), "Q4": (130.0, 69.0, 180),
    "Q5": (134.5, 69.0, 0), "R29": (139.0, 69.5, 0), "C38": (113.0, 69.3, 0), "R81": (112.0, 73.42, 270), "R82": (113.9, 76.33, 90),
    "U10": (117.1, 75.19, 180), "C36": (116.3, 69.3, 0), "C37": (119.6, 69.3, 0), "R80": (145.0, 59.6, 0), "C35": (147.0, 55.2, 90),
    "RV1": (135.0, 56.5, 0), "R79": (144.0, 55.2, 90), "Q14": (140.3, 57.2, 0), "R84": (147.2, 62.8, 90), "R156": (149.5, 78.5, 90), "R85": (145.0, 63.2, 90),
    "C43": (146.0, 67.5, 0), "D18": (140.35, 73.5, 270), "Q15": (137.2, 73.5, 180), "R86": (143.6, 73.5, 270), "J3": (153.5, 60.0, 270),
    "C27": (112.0, 58.0, 90),
}
PLACE.update({r: (x + K_DX, y + K_DY, a) for r, (x, y, a) in _K.items()})

# ---------------------------------------------------------------- the ladder: one cell, seven times
#   pump cap --P-- Da -- Db --P-- pump cap        Da and Db stand; the pump caps bridge the gaps between two cells on
#   ----N(n-1)-- hold cap --N(n)------            top, the holding caps the gap inside a cell below; the bleeders
#              Ra  \__BL__/  Rb                   hang under it. Every track is straight
LX, CELL, LY = 80.0, 14.0, 8.0           # Da of stage 1, pitch, the pump caps' row
LN = LY + 11.4                           # the holding caps' row (the N nodes)


def node_x(n):
    """Where N(n) can be tapped: between Db(n) and Da(n + 1)."""
    return LX + CELL * n - CELL / 4


for _n in range(1, 8):
    _x = LX + CELL * (_n - 1)
    PLACE.update({
        f"C{48 + 2 * _n}": (_x - CELL / 4, LY, 0), f"D{20 + 2 * _n}": (_x, LY + 5.7, 90), f"D{21 + 2 * _n}": (_x + CELL / 2, LY + 5.7, 270),
        f"C{49 + 2 * _n}": (_x + CELL / 4, LN, 0), f"R{108 + 2 * _n}": (_x, LN + 4.4, 270), f"R{109 + 2 * _n}": (_x + CELL / 2, LN + 4.4, 90)})
PLACE["R98"] = (LX - CELL / 4 - 7.5, LY, 0)

# ---------------------------------------------------------------- the plate loads: one row, four times
# from the pair's tab: two strings to HT on the right, below them the follower, its 1k, the sink and its resistor
LOAD_Y = {"X1": 51.0, "X2": 66.0, "Y1": 81.0, "Y2": 96.0}
LOAD_REFS = {   # string A and B from HT to the collector, follower, sink, sink's resistor, 1k to the plate, PZTA42
    "X1": (("R46", "R124", "R125", "R126"), ("R47", "R127", "R128", "R129"), "Q19", "Q24", "R88", "R48", "Q6"),
    "X2": (("R49", "R130", "R131", "R132"), ("R50", "R133", "R134", "R135"), "Q20", "Q25", "R89", "R51", "Q7"),
    "Y1": (("R61", "R136", "R137", "R138"), ("R62", "R139", "R140", "R141"), "Q21", "Q26", "R93", "R63", "Q10"),
    "Y2": (("R64", "R142", "R143", "R144"), ("R65", "R145", "R146", "R147"), "Q22", "Q27", "R94", "R66", "Q11"),
}
ROW_A, ROW_B = -6.2, -3.6
HT_L, HT_R, VBIAS_X = 36.3, 58.5, 46.9    # B.Cu: HT comes down at HT_L, its trunk for the strings, the sinks' bias
VBIAS_L, VBIAS_Y = 32.0, 105.2            # the sinks' bias on its way round the HT copper
# copper that cools the followers (HT_D, both sides, tied by vias) and the sinks (the output F, top side only): x0, x1 and y0, y1 from LOAD_Y
HT_POUR, F_POUR = (33.5, 44.5), (50.2, 59.2)
for _p, (_a, _b, _qf, _qs, _rs, _r1, _) in LOAD_REFS.items():
    _y = LOAD_Y[_p]
    for _row, _dy in ((_a, ROW_A), (_b, ROW_B)):
        for _i, _ref in enumerate(_row):
            PLACE[_ref] = (53.8 - 4.9 * _i, _y + _dy, 180)
    PLACE.update({_qf: (39.8, _y + 2.6, 0), _r1: (60.0, _y + 0.3, 0), _qs: (52.0, _y + 2.6, 0), _rs: (46.1, _y + 3.3, 90)})
PLACE = {r: (*p, "F") for r, p in PLACE.items()}

# ---------------------------------------------------------------- areas
K_AREA = (BARRIER_X + 4.1, 51.5, 178.0, 119.0)
K_CUT = 3.0                         # its corner at H4 cut off: 8 mm to the screw and its standoff
KEEPOUTS = [(BARRIER_X - 4.0, 51.0, BARRIER_X + 4.0, 97.0, "isolators"),
            (BARRIER_X - 11.4, 97.0, BARRIER_X + 11.4, 112.0, "under PS1: no copper on any layer")]
# GND: under the low-voltage and HT blocks only; none under the ladder, the focus and the cathode side
GND_AREA = [(0, 0), (71, 0), (71, 26), (78, 26), (78, 42), (86, 42), (86, 51), (BARRIER_X - 4.05, 51), (BARRIER_X - 4.05, BOARD_H), (0, BOARD_H)]
STITCH_NETS = {"/K": K_AREA, "GND": None}
STITCH_EXCLUDE = [(71, 0, BOARD_W, 26), (78, 26, BOARD_W, 42), (86, 42, BOARD_W, 51), (BARRIER_X - 4.05, 51, BOARD_W, BOARD_H)]
STITCH_CLEAR = {f"/{n}": ipc_b2(delta_v(n, None)) + 0.1 for n in V}
STITCH_CLEAR_NET = {"/K": {f"/{n}": ipc_b2(delta_v(n, "K")) + 0.1 for n in V if n != "K"}}
NET_COLORS = [("HT", "#d7191c", "HT +252 V"), ("X_", "#1a9850", "deflection"), ("Y_", "#1a9850", "deflection"),
              ("K", "#7b3294", "cathode side"), ("V5K", "#7b3294", "cathode side"), ("V20K", "#7b3294", "cathode side"),
              ("G_NEG", "#7b3294", "cathode side"), ("VIN15", "#e66101", "VIN15")]
LABEL = (85.0, 115.5, 1.3)
SILK = [("tube-board-d14-362 v0.1", 60.0, 119.0, 1.0, "B"), ("1650 V", 125.0, 3.0, 2.0, "F"), ("1500 V", 168.0, 113.0, 2.0, "F")]


# ---------------------------------------------------------------- tracks
def ladder(ctx):
    P, t = ctx.pad, ctx.track
    t("/SW_L", [P("R98", "2"), P("C50", "1")], 0.6)
    for n in range(1, 8):
        cp, ch, da, db, ra, rb = (f"C{48 + 2 * n}", f"C{49 + 2 * n}", f"D{20 + 2 * n}", f"D{21 + 2 * n}", f"R{108 + 2 * n}", f"R{109 + 2 * n}")
        prev = "/ACC" if n == 1 else f"/N{n - 1}"
        (xa, ya), (xb, yb) = P(da, "2"), P(db, "1")
        t(f"/P{n}", [P(cp, "2"), (xa, LY), (xb, LY), (xb, yb)], 0.6)
        t(f"/P{n}", [(xa, LY), (xa, ya)], 0.6)
        if n < 7:
            t(f"/P{n}", [(xb, LY), P(f"C{50 + 2 * n}", "1")], 0.6)
        t(prev, [P(da, "1"), (xa, LN), P(ch, "1")], 0.6)
        t(prev, [(xa, LN), P(ra, "1")], 0.6)
        t(f"/N{n}", [P(db, "2"), (xb, LN), P(ch, "2")], 0.6)
        t(f"/N{n}", [(xb, LN), P(rb, "2")], 0.6)
        if n < 7:
            t(f"/N{n}", [(xb, LN), (xa + CELL, LN)], 0.6)
        t(f"/BL{n}", [P(ra, "2"), P(rb, "1")], 0.4)


def cool(ctx, net, layer, x0, y0, x1, y1):
    z = ctx.add_zone(layer, net, ctx.rect_poly(x0, y0, x1, y1), priority=2, name="cooling")
    z.SetPadConnection(ctx.pcbnew.ZONE_CONNECTION_FULL)


def loads(board, ctx):
    P, t, B_Cu = ctx.pad, ctx.track, ctx.pcbnew.B_Cu
    for p, (a, b, qf, qs, rs, r1, qp) in LOAD_REFS.items():
        ax, s = p
        y = LOAD_Y[p]
        c, f = f"/{ax}_C{s}", f"/{ax}_F{s}"
        for k, row in zip("AB", (a, b)):
            for i in range(3):
                t(f"/{ax}_L{s}{k}{i + 1}", [P(row[i], "2"), P(row[i + 1], "1")], 0.4)
        # HT, right: both strings, down to the trunk
        t("/HT_D", [P(a[0], "1"), (57.0, y + ROW_A), (57.0, y + ROW_B), P(b[0], "1")], 0.4)
        t("/HT_D", [(57.0, y - 4.9), (HT_R, y - 4.9)], 0.4)
        ctx.via(HT_R, y - 4.9, "/HT_D", 0.8, 0.4)
        # the collector: pin and tab, both strings, the follower's base
        tx, ty = PLACE[qp][0] + 3.15, PLACE[qp][1]
        t(c, [(PLACE[qp][0] - 3.15, ty), (tx, ty)], 0.3)
        cx, cy = P(a[3], "2")
        t(c, [(tx, ty), (34.2, ty), (34.2, y - 4.9), (cx, y - 4.9)], 0.3)
        t(c, [P(a[3], "2"), P(b[3], "2")], 0.3)
        bx, by = P(qf, "1")
        t(c, [(34.2, ty), (34.2, by), (bx, by)], 0.3)
        # the follower: its tab on the HT copper; its output along the bottom to the sink's tab and the 1k
        ex, ey = P(qf, "3")
        sx, sy = P(qs, "2")
        rx, ry = P(r1, "1")
        fx = PLACE[qf][0] + 3.15
        t("/HT_D", [P(qf, "2"), (fx, PLACE[qf][1])], 0.3)
        for vx, vy in [(x, y + d) for x in (39.6, 40.8) for d in (-0.6, 0.9, 2.4, 3.9)] + [(42.3, y - 0.5), (43.6, y - 0.5)]:
            ctx.via(vx, vy, "/HT_D")
        tx = PLACE[qs][0] + 3.15
        t(f, [(ex, ey), (ex, y + 6.1), (tx - 1.5, y + 6.1), (tx, y + 4.6), (tx, sy)], 0.3)
        t(f, [(sx, sy), (tx, sy)], 0.3)
        t(f, [(tx, sy), (tx, ry + 1.2), (rx - 1.2, ry + 1.2), (rx, ry)], 0.4)
        # the sink: its base bias on the left (a via to the trunk), its resistor below that
        gx, gy = P(qs, "1")
        t("/VBIAS", [(gx, gy), (VBIAS_X, gy)], 0.25)
        ctx.via(VBIAS_X, gy, "/VBIAS")
        (qx, qy), (rx, ry) = P(qs, "3"), P(rs, "1")
        t(f"/{ax}_FE{s}", [(qx, qy - 0.5), (rx, ry)], 0.25)
        qx, qy = P(rs, "2")
        t("GND", [(qx, qy), (qx, y + 1.3)], 0.4)
        ctx.via(qx, y + 1.3)
        cool(ctx, "/HT_D", ctx.pcbnew.F_Cu, HT_POUR[0], y - 2.0, HT_POUR[1], y + 6.6)
        cool(ctx, f, ctx.pcbnew.F_Cu, F_POUR[0], y - 2.0, F_POUR[1], y + 6.6)
    ys = sorted(LOAD_Y.values())
    cool(ctx, "/HT_D", B_Cu, HT_POUR[0], 41.0, HT_POUR[1], VBIAS_Y - 1.5)
    ctx.add_track_keepout(ctx.rect_poly(HT_POUR[0], 44.0, HT_POUR[1], VBIAS_Y - 1.5), B_Cu, "HT copper: no tracks")
    t("/VBIAS", [(VBIAS_X, ys[0] + 0.3), (VBIAS_X, VBIAS_Y), (VBIAS_L, VBIAS_Y), (VBIAS_L, LOAD_Y["X2"] + 5.64)], 0.25, B_Cu)
    ctx.via(VBIAS_L, LOAD_Y["X2"] + 5.64, "/VBIAS")
    hx, hy = P("C10", "1")
    # HT through the monitor's R149 (Q28 beside it), then the trunk
    (sx, sy), (dx, dy) = P("R149", "1"), P("R149", "2")
    t("/HT", [(hx, hy), (HT_L, hy + 1.7), (sx, sy)], 0.6)
    ctx.via(HT_L, 41.8, "/HT_D", 0.8, 0.4)
    t("/HT_D", [(dx, dy), (HT_L, 41.8)], 0.6)
    ex, ey = P("Q28", "2")
    t("/HT", [(sx, sy), (ex + 0.5, sy), (ex, ey)], 0.4)
    (bx, by), (rx, ry), (cx, cy) = P("Q28", "1"), P("R150", "2"), P("R150", "1")
    t("/SEN_B", [(bx, by), (bx, ry), (rx, ry)], 0.3)
    t("/HT_D", [(cx, cy), (HT_L, cy)], 0.3)
    t("/MON_C", [P("Q28", "3"), P("D36", "1")], 0.3)
    (zx, zy), (rx, ry) = P("D36", "2"), P("R151", "1")
    t("/MON_Z", [(zx, zy), (rx, zy + rx - zx), (rx, ry)], 0.3)
    t("/HT_D", [(HT_L, 43.3), (HT_R, 43.3), (HT_R, ys[-1] - 4.9)], 0.6, B_Cu)
    # to the plug: the outer rows round the right of it, the inner ones straight in from the left
    for p, r1, pin, side in (("X1", "R48", "5", 1), ("X2", "R51", "6", 0), ("Y1", "R63", "1", 0), ("Y2", "R66", "2", 1)):
        (rx, ry), (jx, jy) = P(r1, "2"), P("J4", pin)
        d = abs(jy - ry)
        t(f"/PLATE_{p}", [(rx, ry), (70.0, ry), (70.0, jy), (jx, jy)] if side else [(rx, ry), (jx - d, ry), (jx, jy)], 0.3)


def ultor(ctx):
    P, t = ctx.pad, ctx.track
    u = "/ACC"
    x = P("C46", "1")[0]                                         # the bus down from the ladder's foot
    t(u, [(LX, LN), (x + 1.0, LN), (x, LN + 1.0), (x, 45.6)], 0.6)
    t(u, [(x, P("C12", "1")[1]), P("C12", "1")], 0.6)
    jx, jy = P("J4", "3")
    t(u, [(x, 45.6), (73.0, 45.6), (73.0, jy), (jx, jy)], 0.4)
    cx, cy = P("C19", "1")
    t(u, [(x, cy), (cx - 0.35, cy)], 0.4)        # both ends of C19 and C47 a bit off centre, away from each other
    t(u, [P("TP6", "1"), (P("TP6", "1")[0], cy)], 0.4)
    # HT from TP2 to the shield's divider, and on B.Cu under ACC's bus to the follower
    B_Cu = ctx.pcbnew.B_Cu
    hx, hy = P("TP2", "1")
    t("/HT", [(hx, hy), (hx, P("R14", "1")[1] - hx + P("R14", "1")[0]), P("R14", "1")], 0.4)
    t("/HT", [(hx, hy), (70.0, hy)], 0.4)
    ctx.via(70.0, hy, "/HT", 0.8, 0.4)
    (ax, ay), (bx, by) = P("R99", "1"), P("R160", "1")
    t("/HT", [(70.0, hy), (71.3, hy + 1.3), (71.3, 46.7), (75.2, 50.6)], 0.4, B_Cu)
    ctx.via(75.2, 50.6, "/HT", 0.8, 0.4)
    t("/HT", [(75.2, 50.6), (ax, 50.6), (ax, ay)], 0.4)
    t("/HT", [(ax, 50.6), (bx - 1.5, 50.6), (bx, 52.1), (bx, by)], 0.4)
    t("/ACC_T", [P("R99", "2"), P("RV6", "1")], 0.4)
    t("/ACC_B", [P("RV6", "3"), P("R100", "1")], 0.4)
    (cx, cy), (rx, ry) = P("Q30", "2"), P("R160", "2")
    t("/ACC_C", [(rx, ry), (rx, cy - 1.0)], 0.4)                 # onto the tab
    t("/ACC_C", [(cx, cy), (PLACE["Q30"][0] + 3.15, cy)], 0.4)
    (wx, wy), (rx, ry) = P("RV6", "2"), P("R161", "1")
    t("/ACC_W", [(wx, wy), (77.6, wy), (78.6, wy - 1.0), (78.6, ry)], 0.3, B_Cu)
    ctx.via(78.6, ry, "/ACC_W")
    t("/ACC_W", [(78.6, ry), (rx, ry)], 0.3)
    (bx, by), (kx, ky) = P("Q30", "1"), P("D37", "1")
    t("/ACC_Q", [P("R161", "2"), (bx, by)], 0.3)
    t("/ACC_Q", [(bx, by), (82.2, by), (82.2, 57.8)], 0.3)
    ctx.via(82.2, 57.8, "/ACC_Q")
    t("/ACC_Q", [(82.2, 57.8), (82.2, 65.0 - kx + 82.2), (kx, 65.0)], 0.3, B_Cu)
    ctx.via(kx, 65.0, "/ACC_Q")
    t("/ACC_Q", [(kx, 65.0), (kx, ky)], 0.3)
    # its output round the trimmer to the bus
    ex, ey = P("Q30", "3")
    t(u, [(73.0, 73.4), (ex - 0.6, 73.4), (ex, 72.8), (ex, ey)], 0.4)
    t(u, [(ex, P("D37", "2")[1]), P("D37", "2")], 0.4)
    t(u, [(ex, P("R162", "1")[1]), P("R162", "1")], 0.4)
    t("/G5_T", [P("R14", "2"), (P("RV3", "1")[0], P("R14", "2")[1] + 1.1), P("RV3", "1")], 0.4)
    t("/G5_B", [P("RV3", "3"), P("R15", "1")], 0.4)
    # the shield: the wiper on B.Cu to Q29's base, its output on B.Cu down to the plug
    (wx, wy), (bx, by) = P("RV3", "2"), P("R157", "1")
    t("/G5_W", [(wx, wy), (wx, 37.0), (wx - 1.6, 35.4), (bx, 35.4)], 0.3, B_Cu)
    ctx.via(bx, 35.4, "/G5_W")
    t("/G5_W", [(bx, 35.4), (bx, by)], 0.3)
    (bx, by), (qx, qy) = P("R157", "2"), P("Q29", "1")
    t("/G5_Q", [(bx, by), (bx + 0.7, qy), (qx, qy)], 0.3)
    (hx, hy), (qx, qy) = P("C11", "1"), P("Q29", "3")
    t("/HT", [(hx, hy), (qx, hy + hx - qx), (qx, qy)], 0.4)
    (ex, ey), (rx, ry), (sx, sy) = P("Q29", "2"), P("R158", "1"), P("R159", "1")
    t("/G5_E", [(ex, ey), (rx, ry)], 0.3)
    t("/G5_E", [(ex, ey), (sx, sy)], 0.3)
    (ax, ay), (cx, cy), (jx, jy) = P("R159", "2"), P("C81", "1"), P("J4", "4")
    vx = 60.35                                                   # between HT_D's trunk and RV3's first pin
    t("/G5", [(ax, ay), (vx, ay)], 0.4)
    ctx.via(vx, ay, "/G5", 0.8, 0.4)
    t("/G5", [(vx, ay), (vx, jy - 1.5), (vx + 1.5, jy), (jx, jy)], 0.3, B_Cu)
    ctx.via(vx + 0.1, cy, "/G5")
    px, py = P("TP8", "1")
    t("/G5", [(cx, cy), (px - 1.3, cy), (px, py)], 0.3)


def rotation(ctx):
    """The coil's plug with its flyback diode right at it."""
    P, t = ctx.pad, ctx.track
    (jx, jy), (kx, ky) = P("J8", "1"), P("D38", "1")
    t("/VIN15", [(jx, jy), (jx, ky + 0.3), (kx, ky)], 0.4)
    (jx, jy), (ax, ay), y = P("J8", "2"), P("D38", "2"), PLACE["Q31"][1]
    t("/COIL", [(jx, jy), (jx, ay + 0.3), (ax, ay)], 0.4)
    t("/COIL", [(ax, ay), (ax, ay - 1.2), (ax - 1.0, ay - 2.2), (PLACE["Q31"][0] + 3.15, ay - 2.2)], 0.4)
    t("/COIL", [(PLACE["Q31"][0] - 3.15, y), (PLACE["Q31"][0] + 3.15, y)], 0.4)


def cathode_hv(ctx):
    """Cathode filter, focus and grid rail."""
    P, t = ctx.pad, ctx.track
    n3, n4, n6 = node_x(3), node_x(4), node_x(6)
    t("/N3", [(n3, LN), (n3, P("R101", "2")[1]), P("R101", "2")], 0.4)
    t("/N4", [(n4, LN), P("R30", "1")], 0.4)
    t("/N6", [(n6, LN), P("R18", "1")], 0.4)
    x47, y47 = P("C47", "1")
    t("/KF_M", [(P("C19", "2")[0] + 0.35, P("C19", "2")[1]), (x47, P("C19", "2")[1]), (x47, y47 - 0.35)], 0.4)
    t("/KF_M", [P("R101", "1"), (x47, P("C19", "2")[1])], 0.4)
    kx, ky = P("C47", "2")
    t("/K", [(kx, ky + 0.35), (kx + 2.0, ky + 2.35), (117.0, ky + 2.35), (117.0, 54.0)], 0.6)
    kx, ky = P("R18", "2")
    t("/K", [(kx, ky), (kx, 54.0)], 0.6)
    for ref in ("C20", "D10"):
        t("/K", [P(ref, "1"), (kx, P(ref, "1")[1])], 0.4)
    ax, ay = P("R30", "2")
    wx, wy = P("RV2", "1")
    t("/F_TOP", [(ax, ay), (ax, ay + 1.0), (wx, ay + 1.0 + ax - wx), (wx, wy)], 0.4)
    t("/F_BOT", [P("RV2", "3"), P("R31", "1")], 0.4)
    t("/F_MID", [P("R31", "2"), P("R155", "1")], 0.4)
    t("/K", [P("R155", "2"), (kx, P("R155", "2")[1])], 0.4)
    t("/F_WIP", [P("RV2", "2"), P("R32", "1")], 0.4)
    t("/G3_F", [P("R32", "2"), P("C48", "1")], 0.4)
    t("/G3_F", [P("R32", "2"), P("R102", "1")], 0.4)
    t("/G3_OUT", [P("R102", "2"), P("J6", "1")], 0.4)
    (jx, jy), (px, py) = P("J3", "1"), P("TP7", "1")
    t("/G1_OUT", [(jx, jy), (px - jy + py, jy), (px, py)], 0.3, ctx.pcbnew.B_Cu)     # under V5K's track
    # grid rail: from the last cell round to the zener and its capacitor
    nx = LX + 6.5 * CELL
    t("/N7", [(nx, LN), (P("R78", "2")[0], LN), P("R78", "2")], 0.4)
    t("/GN_M", [P("R78", "1"), P("R19", "2")], 0.4)
    gx, gy = P("R19", "1")
    cx, cy = P("C20", "2")
    t("/G_NEG", [(gx, gy), (gx, cy - 1.0), (gx - 1.0, cy), (cx, cy)], 0.4)
    t("/G_NEG", [(gx, cy - 1.0), P("TP4", "1")], 0.4)
    dx, dy = P("D10", "2")
    t("/G_NEG", [(cx, cy), (cx, dy), (dx, dy)], 0.4)
    vy = dy + 2.2                                                # and on B.Cu to the driver, where the 74A board's rail came in
    t("/G_NEG", [(cx, dy), (cx, vy)], 0.4)
    ctx.via(cx, vy, "/G_NEG", 0.8, 0.4)
    t("/G_NEG", [(cx, vy), (157.5, vy), (157.5, 56.77), (151.36, 62.91), (146.7384, 62.9125)], 0.4, ctx.pcbnew.B_Cu)


def heater(ctx):
    """The heater's buck. The router had made a poor one: its input capacitor 10 mm away, the feedback under the coil.
    Here C79 sits right at U4's pins 3 and 4, the switch node is only as long as its parts, and the feedback's parts are on
    the other side of U4, with the output's voltage taken at the capacitors and led round the top."""
    P, t = ctx.pad, ctx.track
    # 20 V in: PS1 -> C22, C79 -> pin 3
    (x, y), (cx, cy) = P("PS1", "3"), P("C79", "1")
    my = 108.6
    t("/V20K", [(x, y), (x + my - y, my), (cx, my)], 0.8)
    t("/V20K", [P("C22", "1"), (cx, my), (cx, cy)], 1.0)
    t("/V20K", [(cx, cy), (cx, cy - 1.2), P("U4", "3")], 0.6)
    t("/K", [P("C79", "2"), (P("C79", "2")[0], cy - 1.2), P("U4", "4")], 0.6)
    for vy in (106.6, 107.4, 109.4, 110.2):
        ctx.via(143.7, vy, "/K")
    # to the enable divider and V5K's regulator
    rx, ry = P("R20", "1")
    t("/V20K", [(rx, my), (rx, ry), (134.3, ry - rx + 134.3), (134.3, 93.0), (135.8, 91.5), P("R148", "1")], 0.4)
    ex, ey = P("U4", "2")
    t("/HEN", [P("R20", "2"), (P("R20", "2")[0], ey), P("R109", "1")], 0.3)
    t("/HEN", [(P("R20", "2")[0], ey), (ex, ey)], 0.3)
    # switch node
    sx, sy = P("U4", "5")
    t("/HSW", [(sx, sy), P("L2", "1")], 0.8)
    t("/HSW", [(P("C23", "2")[0], sy), P("C23", "2")], 0.6)
    (bx, by), (cx, cy) = P("U4", "6"), P("C23", "1")
    t("/HBST", [(bx, by), (bx, cy + cx - bx), (cx, cy)], 0.4)
    # 6.24 V out, 0.24 A: over the capacitors, then on B.Cu to J3
    (lx, ly), (ox, oy), (cx, cy) = P("L2", "2"), P("C24", "1"), P("C82", "1")
    t("/HTR", [(lx, oy), (ox, oy), (cx, cy), (157.3, cy)], 1.0)
    hx, hy = P("J3", "3")
    ctx.via(157.3, cy, "/HTR", 0.8, 0.4)
    ctx.via(156.2, cy, "/HTR", 0.8, 0.4)
    t("/HTR", [(156.2, cy), (157.3, cy), (161.0, cy - 3.7), (161.0, hy + 161.0 - hx), (hx, hy)], 1.0, ctx.pcbnew.B_Cu)
    # feedback
    fx, fy = P("U4", "1")
    t("/HFB", [(fx, fy), P("R22", "1"), P("C83", "2"), P("R21", "2"), P("R108", "2")], 0.3)
    (rx, ry), (cx, cy) = P("R21", "1"), P("C83", "1")
    t("/HTR", [(ox, oy), (ox, 96.9), (ox - 1.5, 95.4), (138.0, 95.4), (136.9, 96.5), (136.9, ry), (rx, ry), (cx, cy)], 0.3)
    # slow start: Q23's emitter to R108, on B.Cu round the left
    (rx, ry), (qx, qy) = P("R108", "1"), P("Q23", "2")
    ctx.via(rx + 1.2, ry, "/SS_E")
    t("/SS_E", [(rx, ry), (rx + 1.2, ry)], 0.3)
    t("/SS_E", [(rx + 1.2, ry), (rx + 1.2, 95.2), (rx + 0.2, 94.2), (134.0, 94.2), (133.0, 95.2), (133.0, 111.0), (137.2, 115.2), (qx - 1.25, 115.2)],
      0.3, ctx.pcbnew.B_Cu)
    ctx.via(qx - 1.25, 115.2, "/SS_E")
    t("/SS_E", [(qx - 1.25, 115.2), (qx, qy)], 0.3)


# (box on the 74A board, shift, nets left out): its tracks with both ends in the box
REUSE = [
    ((0.0, 0.0, 66.5, 42.2), (0.0, 0.0), ("ANODE", "X_IN", "Y_IN", "BLANK_IN")),
    ((0.0, 43.0, 34.4, 68.5), (0.0, 0.0), ("Y_IN", "X_C1", "X_C2", "X_IN")),
    ((0.0, 68.6, 34.4, 87.5), (0.0, Y_DY), ("X_IN", "Y_C1", "Y_C2", "Y_IN")),
    ((108.6, 51.0, 154.5, 88.0), (K_DX, K_DY), ("G3_OUT", "F_WIP", "F_TOP", "HTR", "V9K", "HEN", "HFB", "HSW", "HBST", "GND")),
]


def reuse(board, ctx):
    """Take over the DG7-74A board's routing where this board has the same parts at the same places. A track goes
    in only if it keeps clear of every other net's pads and tracks here; pieces that then lead nowhere are dropped."""
    pcbnew = ctx.pcbnew
    here = os.path.dirname(os.path.abspath(__file__))
    old = pcbnew.LoadBoard(os.path.join(here, "..", "..", "tube-board-74a", "tube-board-74a.kicad_pcb"))
    o = ctx.mm(0, 0)
    nets = board.GetNetsByName()
    pads = [p for f in board.GetFootprints() for p in f.Pads()]
    layers = (pcbnew.F_Cu, pcbnew.B_Cu)

    def on(t):
        return layers if t.GetClass() == "PCB_VIA" else (t.GetLayer(),)

    def clash(t, others):
        near = t.GetBoundingBox()
        near.Inflate(pcbnew.FromMM(0.7))
        for p in others:
            if not near.Intersects(p.GetBoundingBox()):
                continue
            if p.GetNetname() == t.GetNetname() and p.GetNetname():
                continue
            a, b = p.GetNetname().lstrip("/"), t.GetNetname().lstrip("/")
            gap = 0.2 if (a not in V and b not in V) else max(0.2, min(ipc_b2(delta_v(a if a in V else None, b if b in V else None)), 0.6))
            for l in on(t):
                if p.IsOnLayer(l) and p.GetEffectiveShape(l).Collide(t.GetEffectiveShape(l), pcbnew.FromMM(gap) - 2000):
                    return True
        return False

    new = []
    for (x0, y0, x1, y1), (dx, dy), out in REUSE:
        for t in old.GetTracks():
            net = t.GetNetname()
            if net.lstrip("/") in out or net not in nets:
                continue
            pts = [((q.x - o.x) / 1e6, (q.y - o.y) / 1e6) for q in (t.GetStart(), t.GetEnd())]
            if not all(x0 <= x <= x1 and y0 <= y <= y1 for x, y in pts):
                continue
            n = t.Duplicate()
            n = n.Cast() if hasattr(n, "Cast") else n
            n.SetParent(board)
            n.SetNet(nets[net])
            n.Move(pcbnew.VECTOR2I(pcbnew.FromMM(dx), pcbnew.FromMM(dy)))
            new.append(n)
    drawn = list(board.GetTracks())
    total = len(new)
    new = [t for t in new if not clash(t, pads) and not clash(t, drawn)]
    holes = [v.GetPosition() for v in drawn if v.GetClass() == "PCB_VIA"]
    new = [t for t in new if t.GetClass() != "PCB_VIA" or all((t.GetPosition() - h).EuclideanNorm() > 50000 for h in holes)]
    # drop what hangs in the air: an end needs a pad or another track of its net
    by_net = {}
    for p in pads:
        by_net.setdefault(p.GetNetname(), []).append(p)
    while True:
        wires = {}
        for u in itertools.chain(new, drawn):
            wires.setdefault(u.GetNetname(), []).append(u)

        def held(t, q, ls=None):
            ls = ls or on(t)
            for p in by_net.get(t.GetNetname(), ()):
                if any(p.IsOnLayer(l) for l in ls) and p.HitTest(q):
                    return True
            for u in wires[t.GetNetname()]:
                if u is not t and set(on(u)) & set(ls) and u.HitTest(q, 1000):
                    return True
            return False
        plane = ("GND", "/K")                                     # their vias go to a pour
        keep = [t for t in new if (all(held(t, t.GetPosition(), (l,)) for l in layers) or t.GetNetname() in plane and held(t, t.GetPosition())
                                   if t.GetClass() == "PCB_VIA" else held(t, t.GetStart()) and held(t, t.GetEnd()))]
        if len(keep) == len(new):
            break
        new = keep
    for t in new:
        t.SetLocked(True)
        board.Add(t)
    print(f"{len(new)} of {total} tracks and vias taken over from tube-board-74a")


# ---------------------------------------------------------------- the empty places: what this board taught, and the unicorn
# Silkscreen only, all on the front: nobody sees the back. None of it in the barrier or on the ladder: no ink where the voltage could creep
UNICORN = (71.2, 82.6, 1.75)                # its corner and its size, against the DG7-74A board's (whose drawing it is)
ART = [   # text, x, y, size, side, angle
    ("Claude", 76.5, 100.9, 1.5, "F", 0),
    ("PINS 8 AND 10 DO NOT EXIST. DO NOT LOOK FOR THEM.", 50.0, 107.6, 1.2, "F", 0),
    ("1 um TOO CLOSE\nIS TOO CLOSE", 11.5, 110.2, 1.1, "F", 0),
    ("TURNS THE PICTURE,\nNOT THE TUBE", 83.5, 121.5, 1.0, "F", 0),
    ("DRAW THE\nHIGH VOLTAGE\nYOURSELF.\nLEAVE THE REST\nTO THE ROUTER.", 96.6, 55.6, 1.1, "F", 0),
    ("A TRIMMER IS NOT\nA SAFETY FEATURE.\nA RESISTOR IS.", 124.0, 89.5, 1.3, "F", 0),
    ("8 MM OF NOTHING: THE BEST INSULATOR ON THIS BOARD", 148.0, 121.8, 1.3, "F", 0),
    ("EVERYTHING HERE WAS SIMULATED. REALITY IS NEXT.", 148.0, 125.0, 1.3, "F", 0),
    # the measuring points
    ("GND", 43.0, 7.7, 1.0, "F", 0), ("SYNC", 30.5, 118.2, 1.0, "F", 0), ("HT", 69.0, 29.0, 1.0, "F", 0), ("ACC", 84.0, 34.8, 1.0, "F", 0),
    ("G_NEG", 181.0, 40.0, 1.0, "F", 0), ("G1", 167.5, 57.5, 1.0, "F", 0), ("K", 174.0, 57.5, 1.0, "F", 0), ("G5", 66.5, 57.9, 1.0, "F", 0),
    ("DEFL_OK", 90.6, 75.9, 1.0, "F", 0), ("ISO_IN", 98.0, 71.9, 1.0, "F", 0),
    ("-1375 V", 165.6, 70.0, 1.3, "F", 90),
    ("-1090 V", 148.0, 53.6, 1.3, "F", 0),
    ("NOT A TOUCH SCREEN", 170.5, 85.0, 2.0, "F", 90),
    ("STEEL SCREWS CONDUCT. KEEP YOUR DISTANCE.", 184.0, 82.0, 1.5, "F", 90),
]


def art(board, ctx):
    import importlib.util
    pcbnew = ctx.pcbnew
    spec = importlib.util.spec_from_file_location("unicorn", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tube-board-74a", "tools", "unicorn.py"))
    unicorn = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(unicorn)
    ux, uy, k = UNICORN

    def shape(kind, a, b, width):
        g = pcbnew.PCB_SHAPE(board, kind)
        g.SetLayer(pcbnew.F_SilkS)
        g.SetStart(ctx.mm(ux + k * a[0], uy + k * a[1]))
        g.SetEnd(ctx.mm(ux + k * b[0], uy + k * b[1]))
        g.SetWidth(pcbnew.FromMM(k * width))
        board.Add(g)
    for pts in unicorn.lines():
        for a, b in zip(pts, pts[1:]):
            shape(pcbnew.SHAPE_T_SEGMENT, a, b, unicorn.WIDTH)
    for x, y, r in unicorn.DOTS:
        shape(pcbnew.SHAPE_T_CIRCLE, (x, y), (x + r / 2, y), r)      # a ring as wide as its radius: a dot
    for s, x, y, size, side, angle in ART:
        t = pcbnew.PCB_TEXT(board)
        t.SetText(s)
        t.SetPosition(ctx.mm(x, y))
        t.SetLayer(pcbnew.B_SilkS if side == "B" else pcbnew.F_SilkS)
        t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(size), pcbnew.FromMM(size)))
        t.SetTextThickness(pcbnew.FromMM(size * 0.15))
        t.SetMirrored(side == "B")
        t.SetTextAngleDegrees(angle)
        board.Add(t)


def customize(board, ctx):
    pcbnew = ctx.pcbnew
    art(board, ctx)
    ladder(ctx)
    loads(board, ctx)
    ultor(ctx)
    cathode_hv(ctx)
    rotation(ctx)
    # the switch node: from D3's track up to the ladder's first resistor
    x, y = ctx.pad("L1", "2")
    ctx.track("/SW_HT", [(x, y), (x + 1.5, LY), ctx.pad("R98", "1")], 0.6)
    ctx.track("/HT", [ctx.pad("D3", "1"), (66.0, 22.0), ctx.pad("TP2", "1")], 0.6)
    # 15 V for the heater supply: from the boost's coil round the right of ACC's bus and its follower to PS1
    px, py = ctx.pad("PS1", "1")
    ctx.track("/VIN15", [ctx.pad("L1", "1"), (51.15, 9.6), (53.2, 11.65), (63.65, 11.65), (78.4, 26.4), (78.4, 49.0), (87.5, 58.1), (87.5, py - px + 87.5), (px, py)],
              0.6, pcbnew.B_Cu)
    ctx.track("/VIN15", [(px, py), ctx.pad("PS1", "2")], 0.6)
    # the whole board's 0.85 A, and the coil's peaks: over the 74A board's narrow tracks
    ctx.track("/VIN15", [ctx.pad("J5", "2"), (24.27, 3.85), (34.2, 3.85), (36.6, 6.25), (36.6, 8.5), ctx.pad("L1", "1")], 0.6)
    (x, y), (cx, cy) = ctx.pad("L1", "2"), ctx.pad("Q2", "2")
    ctx.track("/SW_HT", [(x, y), (59.0, y), (59.0, 16.74), (cx, 17.0), (cx, cy)], 0.8)
    ctx.track("/SW_HT", [(cx, 17.0), ctx.pad("D3", "2")], 0.8)
    # U6's side 2, at the barrier: the router doesn't start there
    P = ctx.pad
    (x, y), (cx, cy) = P("U6", "14"), P("C27", "1")
    ctx.track("/V5K", [(x, y), (cx - (y - cy), y), (cx, cy)], 0.3)
    (x, y), (cx, cy) = P("U6", "13"), P("R24", "2")
    ctx.track("/BLK_O", [(x, y), (cx - abs(cy - y), y), (cx, cy)], 0.3)
    # +5 V from its regulator to the grid driver and the brightness block: round the right of J3
    cx, cy = P("C26", "1")
    ctx.track("/V5K", [(cx, cy), (163.0, cy), (163.0, 58.7), (161.0, 56.7), (156.0, 56.7), (154.7, 57.98)], 0.4)
    # BLK_O to the pull-down's capacitor: the 74A board's way below the driver, but on B.Cu throughout
    (x, y), (cx, cy) = P("R25", "1"), P("C42", "1")
    ctx.track("/BLK_O", [(x, y), (120.08, 69.79)], 0.3)
    ctx.via(120.08, 69.79, "/BLK_O")
    ctx.track("/BLK_O", [(120.08, 69.79), (120.08, 81.65), (129.12, 90.69), (145.85, 90.69), (150.83, 85.71), (151.99, 85.71)], 0.3, pcbnew.B_Cu)
    ctx.via(151.99, 85.71, "/BLK_O")
    ctx.track("/BLK_O", [(151.99, 85.71), (153.08, 84.62), (153.08, cy + 0.98), (cx, cy)], 0.3)
    # the four links the router left open
    cx, cy = P("Q23", "3")
    ctx.track("/V5K", [(cx, cy), (cx, cy - 1.0), (cx + 1.5, cy - 2.5), (163.0, cy - 2.5), (163.0, P("C26", "1")[1])], 0.4)
    # and two more since the followers' copper: V5K up to R156, the sinks' bias to the Y pair's
    (x, y), (cx, cy) = P("R156", "1"), P("C26", "1")
    ctx.track("/V5K", [(x, y), (153.72, y + 0.8), (153.72, 86.44), (153.62, 86.54), (153.62, cy - 0.88), (cx, cy)], 0.3)
    x, y = P("Q12", "1")
    ctx.track("/VBIAS", [(x, y), (20.368, 85.342), (22.926, 87.9), (26.34, 87.9), (26.69, 87.55), (VBIAS_L, 87.55)], 0.24)
    ctx.via(VBIAS_L, 87.55, "/VBIAS")
    heater(ctx)
    cx, cy = P("C29", "1")
    ctx.track("/VBIAS", [(cx, cy), (cx, cy + 1.6)], 0.25)
    ctx.via(cx, cy + 1.6, "/VBIAS")
    ctx.track("/VBIAS", [(cx, cy + 1.6), (22.29, cy + 2.1), (22.29, 55.45)], 0.25, pcbnew.B_Cu)
    # VB from its divider down the left edge to the X op-amp
    (x, y), (cx, cy) = P("R33", "2"), P("R38", "1")
    ctx.track("/VB", [(x, y), (x, 42.6)], 0.3)
    ctx.via(x, 42.6, "/VB")
    ctx.track("/VB", [(x, 42.6), (x, 49.2), (2.6, 49.2 + x - 2.6), (2.6, 60.0), (cx, 60.4)], 0.3, pcbnew.B_Cu)
    ctx.via(cx, 60.4, "/VB")
    ctx.track("/VB", [(cx, 60.4), (cx, cy)], 0.3)
    (x, y), (cx, cy) = P("R84", "2"), P("R85", "1")
    ctx.track("/REF", [(x, y), (x, y - 1.4)], 0.3)
    ctx.via(x, y - 1.4, "/REF")
    ctx.track("/REF", [(x, y - 1.4), (x, cy - 0.7), (cx + 0.2, cy + 1.3)], 0.3, pcbnew.B_Cu)
    ctx.via(cx + 0.2, cy + 1.3, "/REF")
    ctx.track("/REF", [(cx + 0.2, cy + 1.3), (cx, cy)], 0.3)
    # +12 V down the left edge: bias, X op-amp, centring; and the sinks' bias from Q9 between the X and Y rows
    (x, y), (cx, cy), (rx, ry) = P("R33", "1"), P("C70", "1"), P("RV4", "1")
    ctx.track("+12V", [(x, y), (1.3, y + 1.4), (1.3, ry - 2.0), (3.3, ry), (rx, ry)], 0.4)
    ctx.track("+12V", [(1.3, 49.5), (1.3 + cy - 49.5, cy), (cx, cy)], 0.4)
    (x, y), vy = P("Q9", "1"), LOAD_Y["X2"] + 5.64
    ctx.track("/VBIAS", [(x, y), (19.85, y), (19.3, y + 0.55), (19.3, vy - 1.2), (20.5, vy), (VBIAS_L, vy)], 0.25)
    for ref in ("U6", "U9"):                                     # their names, off the slot
        board.FindFootprintByReference(ref).Reference().SetPosition(ctx.mm(102.4, PLACE[ref][1]))
    reuse(board, ctx)
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if p.GetNetname() == "/K":
                p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_THERMAL if fp.GetReference() == "TP3" else pcbnew.ZONE_CONNECTION_FULL)
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_RECT)
    s.SetStart(ctx.mm(*SLOT[:2]))
    s.SetEnd(ctx.mm(*SLOT[2:]))
    s.SetLayer(pcbnew.Edge_Cuts)
    s.SetWidth(pcbnew.FromMM(0.05))
    board.Add(s)
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        x0, y0, x1, y1 = K_AREA
        area = pcbnew.SHAPE_LINE_CHAIN()
        for x, y in ((x0, y0), (x1, y0), (x1, y1 - K_CUT), (x1 - K_CUT, y1), (x0, y1)):
            area.Append(ctx.mm(x, y))
        area.SetClosed(True)
        ctx.add_zone(layer, "/K", area, priority=1, name="K")
    chain = pcbnew.SHAPE_LINE_CHAIN()
    for x, y in GND_AREA:
        chain.Append(ctx.mm(x, y))
    chain.SetClosed(True)
    for z in board.Zones():
        if z.GetNetname() == "GND":
            z.Outline().RemoveAllContours()
            z.Outline().AddOutline(chain)


DRU = _dru()
