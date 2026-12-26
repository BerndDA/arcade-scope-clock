"""How warm the board gets: the losses of its parts spread by the finished copper, both faces cooled by still air.

    $KPY hardware/tube-board-d14-362/tools/heat.py [--air 10] [--held]        KPY: KiCad's Python; needs a C compiler

--held: the spot stands at the edge of X and Y (the worst for two plates' loads); else the largest circle.
A grid of 0.5 mm, two sheets of 35 um copper as they are on the board (nets are islands), FR4 between and beside them, vias.
Each part's heat goes into its pads. Losses: deflection from xy_spice.py; the rest from the simulations or estimated, see P.
--air: heat transfer of each face, W/m2K, radiation included (10: a free board in still air; in a small case the
air around it is warmer, and that adds to all of this).
Prints K above the air at each part's pads. The part itself is warmer: + its own thermal resistance x its power.
"""
import argparse
import math
import os
import struct
import subprocess
import tempfile

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument("--air", type=float, default=10.0)
ap.add_argument("--held", action="store_true")
ap.add_argument("--top", type=int, default=12, help="how many of the warmest parts to print")
ap.add_argument("--board", default=os.path.join(HERE, "..", "tube-board-d14-362.kicad_pcb"))
A = ap.parse_args()
H, CU, T = 0.5, 35e-6, 1.6e-3

# ---------------------------------------------------------------- losses, W
P = {"Q2": 0.9, "D3": 0.15, "L1": 0.3, "R6": 0.07, "R7": 0.07, "R8": 0.07, "U3": 0.06,      # boost: estimated for ~7 W in
     "U2": 0.09, "U12": 0.04, "R14": 0.07, "R15": 0.07, "R99": 0.10, "R100": 0.10, "RV6": 0.05, "Q30": 0.03, "R162": 0.03, "Q31": 0.23, "R164": 0.08, "Q29": 0.03, "R158": 0.03, "RV3": 0.1, "R11": 0.02, "R12": 0.02,
     "PS1": 0.6, "U4": 0.25, "L2": 0.03, "U5": 0.11, "R148": 0.07,                             # 2.4 W out of PS1 at ~80 %; buck 87 %
     "D10": 0.08, "R18": 0.02, "R19": 0.04, "R78": 0.04, "Q15": 0.05,
     **{f"R{n}": 0.016 for n in range(110, 124)}}                                            # bleeders: 126 V on 1M
OWN = {"R_1206": 25, "SOT-223": 12, "SOT-23": 150, "TSOT-23-6": 40, "TO-252": 3, "SOT-89": 40}      # K/W, part to pads, typical
I0, IF, HT, RL = 2.47e-3, 0.95e-3, 252.0, 49.8e3


def side(ax, s, drop, mean_i, pr):
    """One plate: the mean voltage across its load, the collector's mean current, the load's power"""
    names = {"X1": ("Q6", "Q19", "Q24"), "X2": ("Q7", "Q20", "Q25"), "Y1": ("Q10", "Q21", "Q26"), "Y2": ("Q11", "Q22", "Q27")}[ax + s]
    q, f, k = names
    P[q] = HT * mean_i - pr - 3 * mean_i
    P[f], P[k] = drop * IF, (HT - drop - 3) * IF
    return pr / 8


import sys
sys.path[:0] = [HERE, os.path.join(HERE, "..", "..", "tools")]
import design
loads = {p: [q["ref"] for q in design.PARTS if q["value"] == "24.9k" and any(n and n.startswith((f"{p[0]}_L{p[1]}")) for n in q["nets"].values())]
         for p in ("X1", "X2", "Y1", "Y2")}
for p, refs in loads.items():
    assert len(refs) == 8, (p, refs)
    hi = {"X": 166.0, "Y": 149.0}[p[0]]                 # xy_spice.py, "at most"
    if A.held:
        drop = hi if p[1] == "1" else 2 * I0 * RL - hi
        each = side(p[0], p[1], drop, drop / RL, drop ** 2 / RL)
    else:
        each = side(p[0], p[1], I0 * RL, I0, {"X": 0.33, "Y": 0.31}[p[0]])
    for r in refs:
        P[r] = each

# ---------------------------------------------------------------- the copper
b = pcbnew.LoadBoard(A.board)
mm = pcbnew.ToMM
bb = b.GetBoardEdgesBoundingBox()
x0, y0 = mm(bb.GetLeft()), mm(bb.GetTop())
nx, ny = round(mm(bb.GetWidth()) / H), round(mm(bb.GetHeight()) / H)
net = [[0] * (nx * ny), [0] * (nx * ny)]


def nodes(poly):
    for o in range(poly.OutlineCount()):
        rows = {}
        for ch in [poly.Outline(o)] + [poly.Hole(o, i) for i in range(poly.HoleCount(o))]:
            pts = [(mm(ch.CPoint(i).x) - x0 - H / 2, mm(ch.CPoint(i).y) - y0 - H / 2) for i in range(ch.PointCount())]
            for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
                lo, hi = min(ay, by), max(ay, by)
                for j in range(max(0, math.ceil(lo / H)), min(ny, math.floor(hi / H) + 1)):
                    if lo <= j * H < hi:
                        rows.setdefault(j, []).append(ax + (bx - ax) * (j * H - ay) / (by - ay))
        for j, xs in rows.items():
            xs.sort()
            for a, c in zip(xs[::2], xs[1::2]):
                yield from (j * nx + i for i in range(max(0, math.ceil(a / H)), min(nx, math.ceil(c / H))))


def shape(item, lay):
    ps = pcbnew.SHAPE_POLY_SET()
    item.TransformShapeToPolygon(ps, lay, 0, pcbnew.FromMM(0.01), pcbnew.ERROR_INSIDE)
    return ps


LAYERS = (pcbnew.F_Cu, pcbnew.B_Cu)
for z in b.Zones():
    for l, lay in enumerate(LAYERS):
        if not z.GetIsRuleArea() and z.IsOnLayer(lay):
            for n in nodes(z.GetFilledPolysList(lay)):
                net[l][n] = z.GetNetCode()
pads = [p for f in b.GetFootprints() for p in f.Pads()]
vias = []
for it in list(b.GetTracks()) + pads:
    for l, lay in enumerate(LAYERS):
        if it.IsOnLayer(lay):
            for n in nodes(shape(it, lay)):
                net[l][n] = it.GetNetCode() or 100000
    if it.GetClass() == "PCB_VIA" or (it.GetClass() == "PAD" and it.GetAttribute() == pcbnew.PAD_ATTRIB_PTH):
        q = it.GetPosition()
        vias.append(int((mm(q.y) - y0) / H) * nx + int((mm(q.x) - x0) / H))
power = [[0.0] * (nx * ny), [0.0] * (nx * ny)]
where = {}
for f in b.GetFootprints():
    ref = f.GetReference()
    if ref not in P:
        continue
    # a SOT-223's heat leaves by its collector: tab and middle pin
    ps = [n for p in f.Pads() if p.GetNumber() and ("SOT-223" not in str(f.GetFPID().GetLibItemName()) or p.GetNumber() == "2") for n in nodes(shape(p, LAYERS[0]))]
    assert ps, ref
    where[ref] = (ps, str(f.GetFPID().GetLibItemName()))
    for n in ps:
        power[0][n] += P[ref] / len(ps)
missing = set(P) - set(where)
assert not missing, missing
exe = os.path.join(tempfile.gettempdir(), f"heat-{os.getpid()}")
subprocess.run(["cc", "-O3", "-ffast-math", "-o", exe, os.path.join(HERE, "heat.c"), "-lm"], check=True)
a = (H * 1e-3) ** 2
data = struct.pack("3i6f", nx, ny, len(vias), 0.0, 390 * CU, 0.8 * T / 2, 0.3 * a / T, A.air * a, 390 * math.pi * 0.3e-3 * 25e-6 / T)
n = nx * ny
data += struct.pack(f"{2 * n}i", *net[0], *net[1]) + struct.pack(f"{2 * n}f", *power[0], *power[1]) + struct.pack(f"{len(vias)}i", *vias)
out = subprocess.run([exe], input=data, stdout=subprocess.PIPE, check=True).stdout
os.unlink(exe)
t = struct.unpack(f"{2 * n}f", out)
total = sum(P.values())
lost = sum(t) * A.air * a
print(f"{'Spot held at the edge' if A.held else 'Largest circle'}: {total:.1f} W in, {lost:.1f} W to the air (must agree); "
      f"board on average {sum(t) / 2 / n:.0f} K above the air, at most {max(t):.0f} K")
rows = []
for ref, (ps, fp) in where.items():
    tp = sum(t[k] for k in ps) / len(ps)
    own = next((v for k, v in sorted(OWN.items(), key=lambda kv: -len(kv[0])) if k in fp), 0)
    rows.append((tp + own * P[ref], tp, P[ref], ref, fp, own))
rows.sort(reverse=True)
print(f"{'part':>6} {'W':>6} {'pads K':>7} {'part K':>7}")
for tot, tp, w, ref, fp, own in rows[:A.top]:
    print(f"{ref:>6} {w:6.3f} {tp:7.0f} {tot:7.0f}{'' if own else '   (own rise not counted)'}")
for p, refs in loads.items():
    r = [x for x in rows if x[3] in refs]
    print(f"  loads {p}: {8 * P[refs[0]]:.2f} W, hottest resistor {r[0][3]} {r[0][0]:.0f} K, coolest {r[-1][0]:.0f} K")
