#!/usr/bin/env python3
"""Ground stitching for <board>.kicad_pcb, run after routing.

Runs under KiCad's bundled Python:  $KPY hardware/tools/stitch.py hardware/<board>

1. Reports signal vias DRC calls dangling (it doesn't remove them).
2. Places GND vias on a grid (keeping placement.STITCH_CLEAR {net: mm} from those nets) (placement.STITCH_STEP, default 2.5 mm) wherever they keep clear of other nets,
   the keepouts (placement.KEEPOUTS, plus placement.STITCH_EXCLUDE: areas without a GND
   pour) and the board edge, so the pieces of the
   top and bottom GND pours are tied together (and to an inner GND plane, if any).
3. Refills the zones, runs DRC and removes stitching vias DRC reports as
   dangling or in conflict, then saves.

placement.STITCH_NETS {net: area or None} stitches other pours too (a K pour on the cathode
side): the same grid and islands, inside the area (x0, y0, x1, y1). Default {"GND": None}.
placement.STITCH_CLEAR_NET {net: {other net: mm}}: that net's own STITCH_CLEAR.

Earlier stitching vias (marked by the STITCH_VIA size and an unlocked GND via
not touching a track) are removed and placed again, so the script can be rerun.
"""
import json
import math
import os
import subprocess
import sys
import tempfile

import pcbnew

import board as boardlib

B, _ = boardlib.parse()
placement = B.placement
PCB, CLI, ORIGIN = B.pcb, boardlib.CLI, boardlib.ORIGIN
# placement.STITCH_VIA (diameter, drill): JLC 2-layer minimum hole is 0.3 mm
VIA_D, VIA_DRILL = B.opt("STITCH_VIA", (0.6, 0.3))
STEP = B.opt("STITCH_STEP", 2.5)
CLEAR = 0.25                      # copper clearance to other nets
# placement.STITCH_CLEAR {net: mm}: larger clearances for some nets (high voltage)
NET_CLEAR = B.opt("STITCH_CLEAR", {})
EDGE = 0.6
NETS = B.opt("STITCH_NETS", {"GND": None})


def to_mm(v):
    return pcbnew.ToMM(v.x) - ORIGIN[0], pcbnew.ToMM(v.y) - ORIGIN[1]


def seg_dist(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    L = dx * dx + dy * dy
    t = 0.0 if L == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / L))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def box_dist(px, py, x0, y0, x1, y1):
    dx = max(x0 - px, 0, px - x1)
    dy = max(y0 - py, 0, py - y1)
    return math.hypot(dx, dy)


def is_stitch(v):
    return (v.GetNetname() in NETS and not v.IsLocked()
            and abs(pcbnew.ToMM(v.GetWidth(pcbnew.F_Cu)) - VIA_D) < 1e-3
            and abs(pcbnew.ToMM(v.GetDrillValue()) - VIA_DRILL) < 1e-3)


def drc_dangling(any_net=False):
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, "drc.json")
        subprocess.run([CLI, "pcb", "drc", "--format", "json", "--severity-all", "-o", out, PCB],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        rep = json.load(open(out))
    bad = set()
    for v in rep.get("violations", []):
        for it in v.get("items", []):
            desc = it.get("description", "")
            if any_net and v["type"] == "via_dangling" and desc.startswith("Via ["):
                p = it["pos"]
                bad.add((round(p["x"], 3), round(p["y"], 3)))
            elif any(desc.startswith(f"Via [{n}]") for n in NETS) and v["type"] in (
                    "via_dangling", "clearance", "hole_clearance", "hole_to_hole", "starved_thermal",
                    "shorting_items", "copper_edge_clearance"):
                p = it["pos"]
                bad.add((round(p["x"], 3), round(p["y"], 3)))
    return bad


def main():
    board = pcbnew.LoadBoard(PCB)
    tracks = list(board.GetTracks())

    # 1. vias DRC reports as dangling (unlocked, not GND); 2. old stitching vias
    dangling = drc_dangling(any_net=True)
    removed = restitched = 0
    ends = {}
    for t in tracks:
        if t.GetClass() == "PCB_TRACK":
            for p in (t.GetStart(), t.GetEnd()):
                ends.setdefault((p.x, p.y, t.GetNetCode()), set()).add(t.GetLayer())
    for v in [t for t in tracks if t.GetClass() == "PCB_VIA"]:
        if v.IsLocked():
            continue
        key = (round(pcbnew.ToMM(v.GetPosition().x), 3), round(pcbnew.ToMM(v.GetPosition().y), 3))
        if v.GetNetname() not in NETS and key in dangling:
            layers = ends.get((v.GetPosition().x, v.GetPosition().y, v.GetNetCode()), set())
            in_pad = any(p.HitTest(v.GetPosition()) for fp in board.GetFootprints() for p in fp.Pads())
            if len(layers) == 1 and not in_pad:
                # tracks on one layer only meet here: the via is a router leftover, drop it
                board.Remove(v)
                removed += 1
            else:
                # report only: DRC can call a via in a pad "dangling" although it connects
                print(f"note: DRC calls the {v.GetNetname()} via at ({key[0] - ORIGIN[0]:.2f}, {key[1] - ORIGIN[1]:.2f}) dangling")
        elif is_stitch(v) and not ends.get((v.GetPosition().x, v.GetPosition().y, v.GetNetCode())):
            board.Remove(v)
            restitched += 1

    def stitch_net(NET, AREA):
        """Grid vias of NET inside AREA, then one in each of its pour islands; returns the count."""
        # obstacles: everything not on the net; clearances for this net's vias (STITCH_CLEAR is GND's)
        net_clear = B.opt("STITCH_CLEAR_NET", {}).get(NET, NET_CLEAR)
        segs, boxes, holes, vias = [], [], [], []
        for t in board.GetTracks():
            if t.GetClass() == "PCB_VIA":
                vias.append(to_mm(t.GetPosition()))
            elif t.GetNetname() != NET:
                (ax, ay), (bx, by) = to_mm(t.GetStart()), to_mm(t.GetEnd())
                extra = max(0.0, net_clear.get(t.GetNetname(), CLEAR) - CLEAR)
                segs.append((ax, ay, bx, by, pcbnew.ToMM(t.GetWidth()) / 2 + extra))
        for fp in board.GetFootprints():
            for p in fp.Pads():
                bb = p.GetBoundingBox()
                x0, y0 = to_mm(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop()))
                x1, y1 = to_mm(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()))
                gnd = p.GetNetname() == NET
                # GND pads: no via inside them (paste), other pads: full clearance
                boxes.append((x0, y0, x1, y1, 0.05 if gnd else max(CLEAR, net_clear.get(p.GetNetname(), CLEAR))))
                if p.HasHole():
                    holes.append(to_mm(p.GetPosition()))
        # STITCH_EXCLUDE: areas without a GND pour, only for GND's grid
        keepouts = [k[:4] for k in B.opt("KEEPOUTS", [])] + \
            ([tuple(a) for a in B.opt("STITCH_EXCLUDE", [])] if AREA is None else [])
        rule_areas = [z for z in board.Zones() if z.GetIsRuleArea() and z.GetDoNotAllowVias()]
        for fp in board.GetFootprints():
            rule_areas += [z for z in fp.Zones() if z.GetIsRuleArea() and z.GetDoNotAllowVias()]

        def in_rule_area(x, y):
            p = pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + x), pcbnew.FromMM(ORIGIN[1] + y))
            m = pcbnew.FromMM(r + 0.1)
            return any(z.Outline().Collide(p, m) for z in rule_areas)

        gnd = board.FindNet(NET)
        r = VIA_D / 2
        added = 0
        ax0, ay0, ax1, ay1 = AREA or (0.0, 0.0, placement.BOARD_W, placement.BOARD_H)
        y = max(EDGE, ay0) + r
        while y < min(placement.BOARD_H - EDGE, ay1) - r:
            x = max(EDGE, ax0) + r
            while x < min(placement.BOARD_W - EDGE, ax1) - r:
                ok = not any(kx0 - 0.6 < x < kx1 + 0.6 and ky0 - 0.6 < y < ky1 + 0.6
                             for kx0, ky0, kx1, ky1 in keepouts)
                ok = ok and not in_rule_area(x, y)
                ok = ok and all(seg_dist(x, y, *s[:4]) >= s[4] + r + CLEAR for s in segs)
                ok = ok and all(box_dist(x, y, *b[:4]) >= r + b[4] for b in boxes)
                ok = ok and all(math.hypot(x - hx, y - hy) >= 1.3 for hx, hy in holes)
                ok = ok and all(math.hypot(x - vx, y - vy) >= VIA_D + 0.3 for vx, vy in vias)
                if ok:
                    v = pcbnew.PCB_VIA(board)
                    v.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + x), pcbnew.FromMM(ORIGIN[1] + y)))
                    v.SetWidth(pcbnew.FromMM(VIA_D))
                    v.SetDrill(pcbnew.FromMM(VIA_DRILL))
                    v.SetNet(gnd)
                    board.Add(v)
                    vias.append((x, y))
                    added += 1
                x += STEP
            y += STEP

        pcbnew.ZONE_FILLER(board).Fill(board.Zones())

        # pour pieces the grid missed (small islands around pads): one via inside each
        def unstitched():
            gvias = [t.GetPosition() for t in board.GetTracks() if t.GetClass() == "PCB_VIA" and t.GetNetname() == NET]
            gvias += [p.GetPosition() for fp in board.GetFootprints() for p in fp.Pads()
                      if p.GetNetname() == NET and p.HasHole()]
            out = []
            for z in board.Zones():
                if z.GetIsRuleArea() or z.GetNetname() != NET:
                    continue
                for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
                    if not z.IsOnLayer(layer):
                        continue
                    ps = z.GetFilledPolysList(layer)
                    for i in range(ps.OutlineCount()):
                        ol = ps.Outline(i)
                        if not any(ol.PointInside(v) for v in gvias):
                            out.append(ol)
            return out

        def fits(x, y):
            return (not in_rule_area(x, y)
                    and all(seg_dist(x, y, *s[:4]) >= s[4] + r + CLEAR for s in segs)
                    and all(box_dist(x, y, *b[:4]) >= r + b[4] for b in boxes)
                    and all(math.hypot(x - hx, y - hy) >= 1.3 for hx, hy in holes)
                    and all(math.hypot(x - vx, y - vy) >= VIA_D + 0.25 for vx, vy in vias))

        def fan_out(x0, y0, x1, y1, w=0.3):
            """An island too small for a via (a GND pad between an IC's pins): via outside the
            part, on a short track straight out from each SMD GND pad in the island."""
            nonlocal islands
            found = False
            for fp in board.GetFootprints():
                cx, cy = to_mm(fp.GetPosition())
                for p in fp.Pads():
                    if p.GetNetname() != NET or p.HasHole() or not p.IsOnLayer(pcbnew.F_Cu):
                        continue
                    px, py = to_mm(p.GetPosition())
                    if not (x0 - 0.5 <= px <= x1 + 0.5 and y0 - 0.5 <= py <= y1 + 0.5):
                        continue
                    # out of the part first (along the axis where the pad is farther from its centre),
                    # then in under its body, then sideways
                    dx, dy = px - cx, py - cy
                    out_ = ((1 if dx > 0 else -1), 0) if abs(dx) >= abs(dy) else (0, (1 if dy > 0 else -1))
                    dirs = [out_, (-out_[0], -out_[1]), (out_[1], out_[0]), (-out_[1], -out_[0])]
                    bb = p.GetBoundingBox()
                    others = [b for b in boxes if b[4] != 0.05]     # pads of other nets
                    for ux, uy in dirs:
                        half = pcbnew.ToMM(bb.GetWidth() if ux else bb.GetHeight()) / 2
                        if place_via(fp, p, px, py, ux, uy, half, others, w):
                            found = True
                            break
                    else:
                        print(f"{fp.GetReference()} pad {p.GetNumber()}: no free spot for a {NET} via within 3 mm")
            return found

        def place_via(fp, p, px, py, ux, uy, half, others, w):
            """A GND via on a straight track from pad p in direction (ux, uy), if one fits."""
            nonlocal islands
            d = half + r + 0.25
            while d < half + 3.0:
                vx, vy = px + ux * d, py + uy * d
                pts = [(px + ux * t, py + uy * t) for t in [half + 0.05 * k for k in range(int((d - half) / 0.05) + 1)]]
                clear = all(seg_dist(sx, sy, *sg[:4]) >= sg[4] + w / 2 + CLEAR for sx, sy in pts for sg in segs) \
                    and all(box_dist(sx, sy, *b[:4]) >= w / 2 + b[4] for sx, sy in pts for b in others)
                if clear and fits(vx, vy):
                    t = pcbnew.PCB_TRACK(board)
                    t.SetStart(p.GetPosition())
                    t.SetEnd(pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + vx), pcbnew.FromMM(ORIGIN[1] + vy)))
                    t.SetWidth(pcbnew.FromMM(w))
                    t.SetLayer(pcbnew.F_Cu)
                    t.SetNet(gnd)
                    board.Add(t)
                    v = pcbnew.PCB_VIA(board)
                    v.SetPosition(t.GetEnd())
                    v.SetWidth(pcbnew.FromMM(VIA_D))
                    v.SetDrill(pcbnew.FromMM(VIA_DRILL))
                    v.SetNet(gnd)
                    board.Add(v)
                    vias.append((vx, vy))
                    islands += 1
                    print(f"fanned out {fp.GetReference()} pad {p.GetNumber()} to a {NET} via at ({vx:.2f}, {vy:.2f})")
                    return True
                d += 0.1
            return False

        islands = 0
        for ol in unstitched():
            bb = ol.BBox()
            x0, y0 = to_mm(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop()))
            x1, y1 = to_mm(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()))
            done = False
            yy = y0 + r
            while yy <= y1 - r and not done:
                xx = x0 + r
                while xx <= x1 - r and not done:
                    p = pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + xx), pcbnew.FromMM(ORIGIN[1] + yy))
                    # the whole via pad must sit inside the island
                    if ol.PointInside(p) and all(ol.PointInside(pcbnew.VECTOR2I(p.x + int(dx), p.y + int(dy)))
                                                 for dx, dy in ((pcbnew.FromMM(r), 0), (-pcbnew.FromMM(r), 0),
                                                                (0, pcbnew.FromMM(r)), (0, -pcbnew.FromMM(r)))) \
                            and fits(xx, yy):
                        v = pcbnew.PCB_VIA(board)
                        v.SetPosition(p)
                        v.SetWidth(pcbnew.FromMM(VIA_D))
                        v.SetDrill(pcbnew.FromMM(VIA_DRILL))
                        v.SetNet(gnd)
                        board.Add(v)
                        vias.append((xx, yy))
                        islands += 1
                        done = True
                    xx += 0.1
                yy += 0.1
            if not done:
                done = fan_out(x0, y0, x1, y1)
            if not done:
                print(f"no room for a via in the {NET} island at x {x0:.2f}..{x1:.2f}, y {y0:.2f}..{y1:.2f}")

        return added + islands
    # nets with an area first: the GND grid then keeps clear of their vias
    added = sum(stitch_net(n, a) for n, a in sorted(NETS.items(), key=lambda na: na[1] is None))
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    pcbnew.SaveBoard(PCB, board)

    # 3. drop stitching vias that DRC doesn't like
    bad = drc_dangling()
    dropped = 0
    if bad:
        board = pcbnew.LoadBoard(PCB)
        for v in [t for t in board.GetTracks() if t.GetClass() == "PCB_VIA" and is_stitch(t)]:
            key = (round(pcbnew.ToMM(v.GetPosition().x), 3), round(pcbnew.ToMM(v.GetPosition().y), 3))
            if key in bad:
                board.Remove(v)
                dropped += 1
        pcbnew.ZONE_FILLER(board).Fill(board.Zones())
        pcbnew.SaveBoard(PCB, board)
    print(f"removed {removed} dangling signal vias, {restitched} old stitching vias; "
          f"added {added} stitching vias ({', '.join(NETS)}), dropped {dropped} after DRC")


if __name__ == "__main__":
    main()
