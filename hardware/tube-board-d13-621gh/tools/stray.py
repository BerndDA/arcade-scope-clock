"""The stray capacitances of the deflection outputs, from the finished copper, with a 3D field solver (stray.c).

    $KPY hardware/tube-board-d13-621gh/tools/stray.py [--h 0.2] [--plate X1] [--test]        KPY: KiCad's Python; needs a C compiler

For each plate: the collector (transistor's tab, two resistor ends, follower's base), the six taps between the load
resistors, the follower's output and the track to J4. Everything else (GND, HT, bias) counts as standing still.
Taken into account: 1.6 mm FR4 (4.4), the resistors' ceramic (9.8), their end caps and their film (its voltage falls
evenly from end to end), the PZTA42's collector plate inside its package. Left out: solder mask, the copper's
thickness, the parts' leads, the plug on J4. The transistors' own capacitances are in xy_spice.py's models.
Writes stray.json (pF between each two nets, "0" = still); xy_spice.py --stray uses it.
--test: a plate and a track over a ground plane, against the known formulas.
"""
import argparse
import json
import math
import os
import struct
import subprocess
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument("--h", type=float, default=0.2, help="grid, mm")
ap.add_argument("--plate", help="only this one (X1 ...), without its track to J4: quick, for a finer grid")
ap.add_argument("--test", action="store_true")
ap.add_argument("--board", default=os.path.join(HERE, "..", "tube-board-d13-621gh.kicad_pcb"))
ap.add_argument("--out", default=os.path.join(HERE, "stray.json"))
A = ap.parse_args()
H = A.h
FR4, CERAMIC, MOLD, T = 4.4, 9.8, 4.0, 1.6


def zgrid():
    """Node heights: air below, the board, parts up to 1.8 mm, air above. Returns z, layers' eps, index of B.Cu, F.Cu."""
    nb = max(4, round(T / H))
    grow, s, d = [], 0.0, H
    while s < 12:
        d *= 1.35
        s += d
        grow.append(s)
    below = [-T - g for g in reversed(grow)]
    z = below + [-T + T * i / nb for i in range(nb + 1)]
    kf = len(z) - 1
    up = max(1, round(1.8 / H))
    z += [1.8 * (i + 1) / up for i in range(up)]
    z += [1.8 + g for g in grow]
    kb = len(below)
    return z, [FR4 if kb <= k < kf else 1.0 for k in range(len(z) - 1)], kb, kf


def solve(nx, ny, z, eps, nets, fixed, boxes):
    """fixed: node -> [(net index, weight), ...]; net 0 stands still."""
    exe = os.path.join(tempfile.gettempdir(), f"stray-{os.getpid()}")
    subprocess.run(["cc", "-O3", "-ffast-math", "-o", exe, os.path.join(HERE, "stray.c"), "-lm", "-lpthread"], check=True)
    data = [struct.pack("6if", nx, ny, len(z), len(nets), len(fixed), len(boxes), H), struct.pack(f"{len(z)}f", *z),
            struct.pack(f"{len(eps)}f", *eps)]
    data += [struct.pack("6if", *b) for b in boxes]
    for n, w in fixed.items():
        (a, wa), (b, wb) = (w + [(-1, 0.0)])[:2]
        data.append(struct.pack("iifif", n, a, wa, b, wb))
    r = subprocess.run([exe, str(os.cpu_count() or 4)], input=b"".join(data), stdout=subprocess.PIPE, check=True)
    os.unlink(exe)
    rows = [[float(x) for x in ln.split()] for ln in r.stdout.decode().splitlines()]
    assert max(rows[-1]) < 1e-5, "not converged"
    return rows[:-1]


def test():
    z, eps, kb, kf = zgrid()
    nx = ny = round(40 / H) + 1
    for name, w, ln in (("10 x 10 mm plate", 10, 10), ("0.4 mm track, 20 mm", 0.4, 20)):
        fx = {}
        for j in range(ny):
            for i in range(nx):
                fx[(kb * ny + j) * nx + i] = [(0, 1.0)]
                x, y = i * H - 20, j * H - 20
                if -w / 2 <= x + H / 2 < w / 2 - 1e-6 and -ln / 2 <= y + H / 2 < ln / 2 - 1e-6:       # w / H nodes wide
                    fx[(kf * ny + j) * nx + i] = [(1, 1.0)]
        c = solve(nx, ny, z, eps, ["a"], fx, [])[0][0]
        # Hammerstad's microstrip per length; a plate's other two edges get the same fringe
        def strip(w):
            u = w / T
            ee = (FR4 + 1) / 2 + (FR4 - 1) / 2 * (1 / math.sqrt(1 + 12 / u) + (0.04 * (1 - u) ** 2 if u < 1 else 0))
            z0 = (60 / math.sqrt(ee) * math.log(8 / u + u / 4) if u <= 1
                  else 376.73 / math.sqrt(ee) / (u + 1.393 + 0.667 * math.log(u + 1.444)))
            return math.sqrt(ee) / (299.792 * z0) * 1e3          # pF/mm
        plate = 8.854e-3 * FR4 / T
        fringe = lambda w: (strip(w) - plate * w) / 2
        ref = strip(w) * ln + 2 * fringe(ln) * w
        print(f"{name}: {c:.3f} pF, formula {ref:.3f} pF ({(c / ref - 1) * 100:+.1f} %)")


def board():
    import pcbnew
    b = pcbnew.LoadBoard(A.board)
    mm = pcbnew.ToMM
    plates = (A.plate,) if A.plate else ("X1", "X2", "Y1", "Y2")
    nets = []
    for p in plates:
        ax, s = p
        nets += [f"{ax}_C{s}"] + [f"{ax}_L{s}{k}{i}" for k in "AB" for i in (1, 2, 3)] + [f"{ax}_F{s}", f"PLATE_{p}"]
    idx = {"/" + n: i + 1 for i, n in enumerate(nets)}
    pads = [(fp, p) for fp in b.GetFootprints() for p in fp.Pads()]
    pos = [p.GetPosition() for fp, p in pads if p.GetNetname() in idx and not (A.plate and fp.GetReference() == "J4")]
    x0, x1 = min(mm(q.x) for q in pos) - 6, max(mm(q.x) for q in pos) + 9
    y0, y1 = min(mm(q.y) for q in pos) - 6, max(mm(q.y) for q in pos) + 6
    nx, ny = round((x1 - x0) / H) + 1, round((y1 - y0) / H) + 1
    z, eps, kb, kf = zgrid()
    fixed = {}

    def fill(poly, k, net):
        """Scan lines, even-odd, over KiCad's polygons (holes cut in or separate)."""
        for o in range(poly.OutlineCount()):
            chains = [poly.Outline(o)] + [poly.Hole(o, i) for i in range(poly.HoleCount(o))]
            edges = []
            for ch in chains:
                pts = [(mm(ch.CPoint(i).x) - x0, mm(ch.CPoint(i).y) - y0) for i in range(ch.PointCount())]
                edges += list(zip(pts, pts[1:] + pts[:1]))
            rows = {}
            for (ax, ay), (bx, by) in edges:
                if ay == by:
                    continue
                lo, hi = sorted((ay, by))
                for j in range(max(0, math.ceil(lo / H)), min(ny, math.floor(hi / H) + 1)):
                    y = j * H
                    if lo <= y < hi:
                        rows.setdefault(j, []).append(ax + (bx - ax) * (y - ay) / (by - ay))
            for j, xs in rows.items():
                xs.sort()
                for a, c in zip(xs[::2], xs[1::2]):
                    for i in range(max(0, math.ceil(a / H)), min(nx, math.ceil(c / H))):
                        n = (k * ny + j) * nx + i
                        if net or n not in fixed:
                            fixed[n] = [(net, 1.0)]

    layers = ((pcbnew.B_Cu, kb), (pcbnew.F_Cu, kf))
    for zone in b.Zones():
        for lay, k in layers:
            if not zone.GetIsRuleArea() and zone.IsOnLayer(lay):
                fill(zone.GetFilledPolysList(lay), k, idx.get(zone.GetNetname(), 0))      # the sinks' cooling copper is a plate's net
    for item in [p for _, p in pads] + list(b.GetTracks()):
        for lay, k in layers:
            if item.IsOnLayer(lay):
                ps = pcbnew.SHAPE_POLY_SET()
                # a node stands for the cell around it: a track of width w gets w / H nodes on average, so no shrinking
                item.TransformShapeToPolygon(ps, lay, 0, pcbnew.FromMM(0.005), pcbnew.ERROR_INSIDE)
                fill(ps, k, idx.get(item.GetNetname(), 0))
    # the parts above the board
    boxes = []
    kz = lambda v: min(range(len(z)), key=lambda k: abs(z[k] - v))
    ij = lambda x, y: (round((x - x0) / H), round((y - y0) / H))

    def block(xa, xb, ya, yb, ka, kb_, w):
        (ia, ja), (ib, jb) = ij(xa, ya), ij(xb, yb)
        for k in range(ka, kb_ + 1):
            for j in range(ja, jb + 1):
                for i in range(ia, ib + 1):
                    if 0 <= i < nx and 0 <= j < ny:
                        n = (k * ny + j) * nx + i
                        fixed[n] = w(i)

    def dielectric(xa, xb, ya, yb, top, e):
        (ia, ja), (ib, jb) = ij(xa, ya), ij(xb, yb)
        boxes.append((max(ia, 0), min(ib, nx - 1), max(ja, 0), min(jb, ny - 1), kf, kz(top), e))

    for fp in b.GetFootprints():
        ps = list(fp.Pads())
        ns = [p.GetNetname() for p in ps]
        if not any(n in idx for n in ns):
            continue
        name = str(fp.GetFPID().GetLibItemName())
        if name == "R_1206_3216Metric":
            l, r = sorted(ps, key=lambda p: p.GetPosition().x)
            cx, cy = (mm(l.GetPosition().x) + mm(r.GetPosition().x)) / 2, mm(l.GetPosition().y)
            assert abs(cy - mm(r.GetPosition().y)) < 0.01, "only horizontal resistors here"
            nl, nr, top = idx.get(l.GetNetname(), 0), idx.get(r.GetNetname(), 0), kz(0.55)
            ya, yb = cy - 0.8 + H / 2, cy + 0.8 - H / 2
            dielectric(cx - 1.6, cx + 1.6, cy - 0.8, cy + 0.8, 0.55, CERAMIC)
            ia, ib = ij(cx - 1.1, 0)[0], ij(cx + 1.1, 0)[0]
            block(cx - 1.1, cx + 1.1, ya, yb, top, top,
                  lambda i: [(nl, (ib - i) / (ib - ia)), (nr, (i - ia) / (ib - ia))])
            block(cx - 1.6, cx - 1.1, ya, yb, kf, top, lambda i: [(nl, 1.0)])
            block(cx + 1.1, cx + 1.6, ya, yb, kf, top, lambda i: [(nr, 1.0)])
        elif name.startswith("SOT-223"):
            tab = max((p for p in ps if p.GetNumber() == "2"), key=lambda p: p.GetBoundingBox().GetHeight())
            n, cy, cx = idx.get(tab.GetNetname(), 0), mm(tab.GetPosition().y), mm(fp.GetPosition().x)
            tx = mm(tab.GetPosition().x)
            assert tx > cx, "the tab points right here"
            dielectric(cx - 1.75, cx + 1.75, cy - 3.25, cy + 3.25, 1.6, MOLD)
            block(cx - 1.3, cx + 1.75, cy - 1.5, cy + 1.5, kz(0.8), kz(0.8), lambda i: [(n, 1.0)])      # the die's plate
            block(cx + 1.75, cx + 2.2, cy - 1.5, cy + 1.5, kf, kz(0.8), lambda i: [(n, 1.0)])            # and the tab down to the board
    print(f"{nx} x {ny} x {len(z)} nodes of {H} mm, {len(nets)} nets", flush=True)
    t = time.time()
    m = solve(nx, ny, z, eps, nets, fixed, boxes)
    print(f"{time.time() - t:.0f} s")
    n = len(nets)
    asym = max(abs(m[i][j] - m[j][i]) for i in range(n) for j in range(n))
    caps = []
    for i in range(n):
        caps.append((nets[i], "0", sum(m[i])))
        caps += [(nets[i], nets[j], -(m[i][j] + m[j][i]) / 2) for j in range(i + 1, n) if -(m[i][j] + m[j][i]) / 2 > 0.002]
    print(f"largest asymmetry of the matrix {asym:.4f} pF (0 = exact)")
    print(f"\n{'pF':>4}  {'collector':>9} {'to still':>9} {'six taps to still':>18} {'follower out':>13} {'plate track':>12}")
    g = {a: c for a, o, c in caps if o == "0"}
    d = {nets[i]: m[i][i] for i in range(n)}
    for p in plates:
        ax, s = p
        taps = [f"{ax}_L{s}{k}{i}" for k in "AB" for i in (1, 2, 3)]
        print(f"{p:>4}  {d[f'{ax}_C{s}']:9.2f} {g[f'{ax}_C{s}']:9.2f} {sum(g[q] for q in taps):18.2f} {d[f'{ax}_F{s}']:13.2f} {d['PLATE_' + p]:12.2f}")
    far = sorted(((c, a, o) for a, o, c in caps if o != "0" and a.split("_")[-1][:1] + a[-1] != o.split("_")[-1][:1] + o[-1]
                  and not ({a[0], a.replace("PLATE_", "")[0]} & {o.replace("PLATE_", "")[0]})), reverse=True)[:3]
    print("largest between X and Y:", ", ".join(f"{a}-{o} {c:.3f} pF" for c, a, o in far))
    if not A.plate:
        json.dump({"grid_mm": H, "pF": [[a, o, round(c, 4)] for a, o, c in caps]}, open(A.out, "w"), indent=0)


test() if A.test else board()
