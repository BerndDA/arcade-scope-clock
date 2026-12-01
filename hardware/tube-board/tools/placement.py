"""Board outline and part placement for tube-board.kicad_pcb.

Board coordinates in mm, origin at the top-left board corner, y down; rotation in
degrees counter-clockwise (KiCad convention); side "F" (top) or "B" (bottom).

Three voltage worlds, kept apart:

  +-------------------+-------------------------+----------------------------------+
  | USB-C, CH224D,    | HT boost (MC34063, FET, | charge pumps, N1 -> N2 -> N3     |
  | +12 V   (0-15 V)  | L, HT caps) 0..+251 V   | (-255 / -505 / -760 V), K filter,|
  |                   |                         | grid zener                        |
  +-------------------+------+--------+--+------+----------------------------------+
  | deflection X, Y (op-amps, PZTA42  | J4 | J2, PS1 in | slot | cathode side at K   |
  | pairs, loads) +60..+251 V         |    | opto in    |      | (-490 V): heater,   |
  |                                   |    |            |      | opto out, grid, J3  |
  +-----------------------------------+----+------------+------+---------------------+

The slot runs between the 6N137's input and output pads and on past the isolated
module, so the cathode side's creepage to ground is the slot, not the board surface.
USB-C on the left edge: in the case, that edge goes to a wall.

Clearances come from net classes and custom rules (DRU below): PUMP nets (the charge-pump
nodes, up to 760 V to ground) 1 mm to anything; HVN (the cathode side, ~490 V below
ground) 1.5 mm to anything not HVN; HVP (HT, anode, plates, collectors) 1 mm to low-voltage
nets. Footprints whose own pins are closer (transistor pinouts, the module's 2.54 mm SIP)
are exempt, the parts are rated for it. The cathode side gets a K pour instead of GND,
the pump area no pour.
"""
BOARD_W = 120.0
BOARD_H = 80.0
CORNER_R = 2.0

NET_CLASSES = [
    ("Default", 0.25, 0.2, 0.6, 0.3),
    ("Power", 0.4, 0.2, 0.6, 0.3),
    ("HVP", 0.3, 0.3, 0.6, 0.3),
    ("HVN", 0.3, 0.3, 0.6, 0.3),
    ("PUMP", 0.4, 1.0, 0.8, 0.4),
]
HVP = ["HT", "SW_HT", "ANODE", "FB_M", "X_C1", "X_C2", "Y_C1", "Y_C2",
       "PLATE_X1", "PLATE_X2", "PLATE_Y1", "PLATE_Y2"]
PUMP = ["P1", "P2", "P3", "N1", "N2", "N3", "N1_BL"]
HVN = ["K", "G_NEG", "V9K", "V5K", "HTR", "HSW", "HBST", "HFB", "HEN", "BLK_O", "Q3B", "Q3C",
       "BRT", "DRV", "GRID", "G1_OUT", "F_M", "F_TOP", "F_WIP", "G3_OUT"]
NETCLASS_PATTERNS = ([("Power", f"/{n}") for n in ("VBUS", "VIN15", "VSENSE")] + [("Power", "+12V")]
                     + [("HVP", f"/{n}") for n in HVP] + [("PUMP", f"/{n}") for n in PUMP]
                     + [("HVN", f"/{n}") for n in HVN])
FULL_GND_PREFIXES = ("U", "J", "C")

DRU = """(version 1)
(rule "cathode side to everything else"
  (constraint clearance (min 1.5mm))
  (condition "A.NetClass == 'HVN' && B.NetClass != 'HVN' && !A.memberOfFootprint('PS1') && !B.memberOfFootprint('PS1')"))
(rule "HT side to low voltage"
  (constraint clearance (min 1.0mm))
  (condition "A.NetClass == 'HVP' && (B.NetClass == 'Default' || B.NetClass == 'Power') && !A.memberOfFootprint('Q2') && !A.memberOfFootprint('Q6') && !A.memberOfFootprint('Q7') && !A.memberOfFootprint('Q10') && !A.memberOfFootprint('Q11')"))
"""

SLOT = (66.4, 47.5, 67.2, 70.0)        # isolation slot: opto input | output, on towards PS1
K_AREA = (67.6, 42.0, BOARD_W, BOARD_H)        # cathode side: K pour
PUMP_AREA = (62.0, 0.0, BOARD_W, 42.0)         # charge pumps: no pour

PLACE = {
    # ---- 15 V in (top left)
    "J1": (4.2, 14.0, 270, "F"),
    "R1": (11.0, 9.0, 90, "F"), "R2": (11.0, 19.0, 90, "F"),
    "F1": (15.0, 14.0, 90, "F"),
    "D1": (19.0, 8.0, 90, "F"), "C1": (19.0, 19.0, 90, "F"), "C2": (22.0, 19.0, 90, "F"),
    "U1": (14.0, 26.0, 0, "F"), "C3": (10.0, 26.0, 90, "F"), "C4": (18.0, 29.5, 0, "F"),
    "R3": (18.0, 23.5, 0, "F"),
    "D2": (4.0, 32.0, 0, "F"), "R4": (8.0, 32.0, 0, "F"),
    "U2": (15.0, 35.0, 0, "F"), "C5": (9.5, 37.0, 0, "F"), "C6": (20.0, 36.0, 90, "F"),
    # ---- HT boost (top middle)
    "U3": (30.0, 10.0, 0, "F"),
    "R5": (26.0, 4.5, 0, "F"),
    "R6": (25.0, 17.0, 90, "F"), "R7": (28.0, 17.0, 90, "F"), "R8": (31.0, 17.0, 90, "F"),
    "C7": (35.5, 15.0, 90, "F"), "C8": (25.0, 22.5, 0, "F"), "C9": (29.5, 22.5, 0, "F"),
    "R13": (35.5, 10.5, 90, "F"),
    "L1": (44.0, 8.5, 0, "F"),
    "Q2": (50.0, 19.0, 0, "F"),
    "Q1": (40.0, 24.0, 0, "F"), "R9": (36.0, 23.0, 90, "F"), "R10": (40.0, 19.5, 90, "F"),
    "D3": (57.0, 19.0, 90, "F"),
    "C10": (38.0, 31.0, 0, "F"), "C11": (47.0, 33.0, 0, "F"),
    "R11": (28.0, 30.5, 90, "F"), "R12": (31.0, 30.5, 90, "F"),
    "R14": (44.0, 37.5, 0, "F"), "R15": (44.0, 40.5, 0, "F"), "C12": (30.0, 38.5, 0, "F"),
    "TP2": (58.0, 29.0, 0, "F"),
    # ---- charge pumps (top right): stage n at x = 68 / 84 / 100
    "C13": (68.0, 9.0, 90, "F"), "D4": (68.0, 17.0, 90, "F"), "D5": (73.5, 17.0, 90, "F"), "C14": (73.5, 30.0, 90, "F"),
    "C15": (84.0, 9.0, 90, "F"), "D6": (84.0, 17.0, 90, "F"), "D7": (89.5, 17.0, 90, "F"), "C16": (89.5, 30.0, 90, "F"),
    "C17": (100.0, 9.0, 90, "F"), "D8": (100.0, 17.0, 90, "F"), "D9": (105.5, 17.0, 90, "F"), "C18": (105.5, 30.0, 90, "F"),
    "R16": (79.0, 25.0, 90, "F"), "R17": (79.0, 30.5, 90, "F"),
    "R18": (95.0, 25.0, 90, "F"), "C19": (95.0, 36.5, 0, "F"),
    "D10": (112.0, 20.0, 90, "F"), "R19": (112.0, 26.5, 90, "F"), "C20": (112.0, 36.0, 90, "F"),
    "TP3": (100.0, 41.0, 0, "F"), "TP4": (116.5, 31.0, 0, "F"),
    # ---- deflection (bottom left): X at y 42-60, Y at y 62-80
    "R33": (3.5, 60.0, 0, "F"), "R34": (7.5, 60.0, 0, "F"), "C28": (11.5, 60.0, 0, "F"),
    "R35": (15.5, 60.0, 0, "F"), "R36": (19.5, 60.0, 0, "F"), "C29": (23.5, 60.0, 0, "F"),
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
    "Q4": (92.0, 61.0, 0, "F"), "Q5": (96.5, 61.0, 0, "F"), "R29": (101.0, 61.5, 0, "F"),
    "R31": (73.0, 44.5, 0, "F"), "RV2": (86.0, 45.0, 0, "F"), "R32": (88.0, 51.0, 90, "F"),
    "J3": (115.5, 52.0, 270, "F"),
    # ---- mounting holes
    "H1": (3.5, 3.5, 0, "F"), "H2": (BOARD_W - 3.5, 3.5, 0, "F"),
    "H3": (3.5, BOARD_H - 3.5, 0, "F"), "H4": (BOARD_W - 3.5, BOARD_H - 3.5, 0, "F"),
}


def _axis(prefix_u, refs, y):
    """One deflection axis (refs in design.py order) in a 20 mm band starting at y."""
    u, c, r = refs
    PLACE[u] = (8.0, y + 8.0, 0, "F")
    PLACE[c] = (8.0, y + 2.5, 0, "F")
    (rin, rvb, rf, rg, rb1, rb2, ree, rs1, rs2, l1a, l1b, p1, l2a, l2b, p2) = r
    PLACE[rin] = (3.0, y + 5.0, 90, "F")
    PLACE[rvb] = (3.0, y + 9.0, 90, "F")
    PLACE[rf] = (13.0, y + 4.0, 0, "F")
    PLACE[rg] = (13.0, y + 12.0, 0, "F")
    PLACE[rb1] = (17.0, y + 6.0, 0, "F")
    PLACE[rb2] = (17.0, y + 10.0, 0, "F")
    PLACE[ree] = (30.0, y + 8.0, 90, "F")
    PLACE[rs1] = (34.0, y + 3.0, 90, "F")
    PLACE[rs2] = (34.0, y + 14.0, 90, "F")
    PLACE[l1a] = (37.0, y + 2.0, 90, "F")
    PLACE[l1b] = (40.0, y + 2.0, 90, "F")
    PLACE[p1] = (37.0, y + 7.0, 0, "F")
    PLACE[l2a] = (37.0, y + 11.0, 90, "F")
    PLACE[l2b] = (40.0, y + 11.0, 90, "F")
    PLACE[p2] = (37.0, y + 16.0, 0, "F")


_axis("X", ("U7", "C70", [f"R{n}" for n in range(37, 52)]), 42.0)
_axis("Y", ("U8", "C80", [f"R{n}" for n in range(52, 67)]), 62.0)
# pair and sinks: X Q6/Q7 (pair), Q8/Q9 (sinks); Y Q10/Q11, Q12/Q13
for (qa, qb, sa, sb), y in ((("Q6", "Q7", "Q8", "Q9"), 42.0), (("Q10", "Q11", "Q12", "Q13"), 62.0)):
    PLACE[qa] = (24.0, y + 4.0, 0, "F")
    PLACE[qb] = (24.0, y + 13.0, 0, "F")
    PLACE[sa] = (31.0, y + 3.0, 0, "F")
    PLACE[sb] = (31.0, y + 14.0, 0, "F")

# render_placement.py colours
NET_COLORS = [
    ("HT", "#d7191c", "HT +251 V"), ("SW_HT", "#d7191c", "HT +251 V"),
    ("K", "#2c7bb6", "cathode side (K, -490 V)"), ("G_NEG", "#2c7bb6", "cathode side (K, -490 V)"),
    ("N1", "#7b3294", "pumps"), ("N2", "#7b3294", "pumps"), ("N3", "#7b3294", "pumps"),
    ("X_IN", "#1a9850", "X / Y in"), ("Y_IN", "#1a9850", "X / Y in"),
]

LABEL = (55.0, 41.5, 1.0)
TITLE_AT = (22.0, 61.0)


def customize(board, ctx):
    """The isolation slot (Edge.Cuts), a K pour under the cathode side and no pour in the
    charge-pump area (both layers)."""
    pcbnew = ctx.pcbnew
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
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    z.SetLayerSet(pcbnew.LSET.AllCuMask())
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowTracks(False)
    z.SetDoNotAllowVias(False)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    z.Outline().AddOutline(ctx.rect_poly(*PUMP_AREA))
    z.SetZoneName("no pour: charge pumps")
    board.Add(z)
