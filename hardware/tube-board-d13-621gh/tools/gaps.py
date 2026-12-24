"""The smallest real gaps between voltage groups on the finished board, measured on its copper (tracks, vias, pads and
filled pours, per layer) and to the mounting screws, independent of the DRC rules in placement.py. Not measured: HT to 0-15 V, which meet inside
parts (a 300 V transistor's pins are 0.6 mm apart); the DRC has a rule per part for those.

    $KPY hardware/tube-board-d13-621gh/tools/gaps.py        (KiCad's Python, see ../../README.md)
"""
import math
import multiprocessing
import os

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
b = pcbnew.LoadBoard(os.path.join(HERE, "..", "tube-board-d13-621gh.kicad_pcb"))


def group(net):
    n = net.lstrip("/")
    cls = b.GetNetsByName()[net].GetNetClassName() if net else ""
    if net.startswith("unconnected-(PS1"):
        return None
    for c in ("KSIDE", "GRID", "LADDER", "FOCUS", "HT"):
        if c in cls:
            return "cathode side" if c in ("KSIDE", "GRID") else f"{n}" if c in ("LADDER", "FOCUS") else "HT, ACC, plates"
    return "GND and 0-15 V"


copper = {}
for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
    for t in list(b.GetTracks()) + [p for f in b.GetFootprints() for p in f.Pads()]:
        if t.IsOnLayer(layer):
            ps = copper.setdefault((group(t.GetNetname()), layer), pcbnew.SHAPE_POLY_SET())
            t.TransformShapeToPolygon(ps, layer, 0, 5000, pcbnew.ERROR_INSIDE)
    for z in b.Zones():
        if not z.GetIsRuleArea() and z.IsOnLayer(layer):
            copper.setdefault((group(z.GetNetname()), layer), pcbnew.SHAPE_POLY_SET()).Append(z.GetFilledPolysList(layer))
    for f in b.GetFootprints():             # the screws and metal standoffs, 7 mm across
        if f.GetReference() in ("H1", "H2", "H3", "H4"):
            q, ch = f.GetPosition(), pcbnew.SHAPE_LINE_CHAIN()
            for i in range(48):
                a = math.radians(7.5 * i)
                ch.Append(q.x + int(3.5e6 * math.cos(a)), q.y + int(3.5e6 * math.sin(a)))
            ch.SetClosed(True)
            copper.setdefault(("screws", layer), pcbnew.SHAPE_POLY_SET()).AddOutline(ch)
for ps in copper.values():
    ps.Simplify()


def gap(a, c, top=20.0):
    """The smallest distance on one layer, mm (bisection with Collide)."""
    best = top
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        x, y = copper.get((a, layer)), copper.get((c, layer))
        if not x or not y or not x.OutlineCount() or not y.OutlineCount():
            continue
        lo, hi = 0.0, best
        shapes = [y.Outline(i) for i in range(y.OutlineCount())]
        while hi - lo > 0.02:
            m = (lo + hi) / 2
            if any(x.Collide(s, pcbnew.FromMM(m)) for s in shapes):
                hi = m
            else:
                lo = m
        best = hi
    return best


LV, KS, HT = "GND and 0-15 V", "cathode side", "HT, ACC, plates"
PAIRS = ((LV, KS, 1584), (HT, KS, 1848), (LV, "KF_M", 792), (LV, "N7", 1848), (LV, "N3", 792), (LV, "N1", 264),
         (LV, "G3_OUT", 1388), (LV, "F_TOP", 1177), (KS, "G3_OUT", 422), (KS, "N3", 792), (KS, "N4", 528), (KS, "F_TOP", 422), (KS, "N1", 1320),
         ("screws", KS, 1584), ("screws", "P7", 1848), ("screws", "N7", 1848))


def line(p):
    a, c, volts = p
    need = 1.25 if volts <= 300 else 2.5 + 0.005 * max(0, volts - 500)
    g = gap(a, c)
    return (f"{a:18} | {c:14} up to {volts:5} V: {g:5.2f} mm{'+' if g >= 19.9 else ' '} (IPC-2221B B2: {need:.2f})  "
            f"{'ok' if g >= need - 0.02 else 'TOO CLOSE'}")


with multiprocessing.get_context("fork").Pool(4) as pool:
    print("\n".join(pool.map(line, PAIRS, 1)))
