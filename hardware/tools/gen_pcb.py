#!/usr/bin/env python3
"""Create <board>.kicad_pcb from the board's design.py (parts) and placement.py (places).

Runs under KiCad's bundled Python (it needs the pcbnew module):

    $KPY hardware/tools/gen_pcb.py hardware/<board> [--force]

What it sets up: copper layers, board outline, footprints with nets and the link to
their schematic symbol (so "Update PCB from Schematic" keeps working), zones,
keepouts, silkscreen text, and the design rules and net classes in the project file.
It does no routing. Nets come from KiCad's own netlist of the schematic, so run
gen_schematic.py first.

It refuses to overwrite a board that already has tracks: once routing has started,
the board is edited in KiCad. --force overrides that.

placement.py provides BOARD_W, BOARD_H and PLACE {ref: (x, y, rot, side)}, mm from the
top-left board corner, y down, rotation CCW, side "F" or "B". Optional options
(defaults suit a 2-layer JLCPCB board):

    COPPER_LAYERS      2 or 4
    BOARD_THICKNESS    mm, 1.6
    CORNER_R           outline corner radius, mm (0: square corners)
    ZONES              [(layer, net)], default GND on F.Cu and B.Cu
    KEEPOUTS           [(x0, y0, x1, y1, name)]: no copper, tracks or vias on any layer
    BLOCKS             {group title: (x0, y0, x1, y1) or [boxes]}: each part of a schematic
                       group (design.GROUPS) must sit in its block's area
    SILK               [(text, x, y, size, side)]; default: the title on the bottom (under LABEL)
    TITLE_AT           (x, y) of the bottom title, if the LABEL spot is too small for it
    LABEL              (x, y, size[, angle]): "ARCADE SCOPE CLOCK" and board name + revision on the top
                       silkscreen, centred at x, y (pick a free spot)
    FULL_GND_PREFIXES  references whose GND pads connect to the pour solid, not by spokes
    FULL_GND_REFS      the same for single parts (exact references)
    NET_CLASSES        [(name, track, clearance, via_d, via_drill)]; "Default" first
    NETCLASS_PATTERNS  [(netclass, pattern)]; default: power nets other than GND -> Power
    RULES              dict merged over the default board rules
    DRU                text of a <board>.kicad_dru custom rules file
    customize(board, ctx)  called after placement and zones, before the fill: for paths
                       that must be drawn by hand (ctx.track, ctx.via, ctx.pad ...)
"""
import json
import math
import os
import subprocess
import sys
import tempfile
import types

import pcbnew

import board as boardlib
import sexp
from sexp import find, find1

B, ARGS = None, None
ORIGIN = boardlib.ORIGIN

# JLCPCB 1-2 layer standard capabilities, with some margin. Check their current
# capabilities page before ordering anything near these limits.
RULES_2L = {
    "allow_blind_buried_vias": False,
    "allow_microvias": False,
    "max_error": 0.005,
    "min_clearance": 0.127,
    "min_connection": 0.0,
    "min_copper_edge_clearance": 0.3,
    "min_groove_width": 0.0,
    "min_hole_clearance": 0.25,
    "min_hole_to_hole": 0.5,
    "min_microvia_diameter": 0.2,
    "min_microvia_drill": 0.1,
    "min_resolved_spokes": 2,
    "min_silk_clearance": 0.0,
    "min_text_height": 0.8,
    "min_text_thickness": 0.15,
    "min_through_hole_diameter": 0.3,
    "min_track_width": 0.127,
    "min_via_annular_width": 0.13,
    "min_via_diameter": 0.6,
    "solder_mask_to_copper_clearance": 0.0,
    "use_height_for_length_calcs": True,
}
# JLCPCB 4/6-layer: finer track, spacing and vias
RULES_4L = dict(RULES_2L, min_clearance=0.1, min_track_width=0.09, min_hole_clearance=0.2,
                min_hole_to_hole=0.25, min_through_hole_diameter=0.2, min_via_annular_width=0.1,
                min_via_diameter=0.4, min_text_thickness=0.12)

DEFAULT_CLASSES = [
    ("Default", 0.25, 0.2, 0.6, 0.3),
    ("Power", 0.5, 0.2, 0.8, 0.4),
]


def mm(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(ORIGIN[0] + x), pcbnew.FromMM(ORIGIN[1] + y))


def fp_lib_path(nick):
    local = os.path.join(boardlib.LIB, nick + ".pretty")
    if os.path.isdir(local):
        return local
    return os.path.join(boardlib.KICAD_FP, nick + ".pretty")


def sym_uuid(ref):
    return B.uid("sym", ref)     # the same UUID gen_schematic.py gives the symbol


def rect_poly(x0, y0, x1, y1):
    chain = pcbnew.SHAPE_LINE_CHAIN()
    for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
        chain.Append(mm(x, y))
    chain.SetClosed(True)
    return chain


def add_zone(board, layer, net, outline, priority=0, name=""):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNet(net)
    z.Outline().AddOutline(outline)
    z.SetAssignedPriority(priority)
    z.SetLocalClearance(pcbnew.FromMM(0.25))
    z.SetMinThickness(pcbnew.FromMM(0.2))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetThermalReliefGap(pcbnew.FromMM(0.25))
    z.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.3))
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    if name:
        z.SetZoneName(name)
    board.Add(z)
    return z


def add_keepout(board, outline, name):
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    z.SetLayerSet(pcbnew.LSET.AllCuMask())
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    z.Outline().AddOutline(outline)
    z.SetZoneName(name)
    board.Add(z)


def add_track_keepout(board, outline, layer, name):
    """Rule area: no tracks on one layer; vias and the zone fill stay allowed."""
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    z.SetLayer(layer)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(False)
    z.SetDoNotAllowZoneFills(False)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    z.Outline().AddOutline(outline)
    z.SetZoneName(name)
    board.Add(z)


def load_netlist():
    """{'pins': {(ref, pad): net}, 'fields': {ref: {name: value}}} from kicad-cli's netlist."""
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, "n.net")
        subprocess.run([boardlib.CLI, "sch", "export", "netlist", "--format", "kicadsexpr", "-o", out, B.sch],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        t = sexp.parse(open(out).read())
    pins = {}
    for n in find(find1(t, "nets"), "net"):
        name = str(find1(n, "name")[1])
        for node in find(n, "node"):
            pins[(str(find1(node, "ref")[1]), str(find1(node, "pin")[1]))] = name
    fields = {}
    for c in find(find1(t, "components"), "comp"):
        ref = str(find1(c, "ref")[1])
        fl = {}
        for k in ("datasheet", "description"):
            v = find1(c, k)
            if v and len(v) > 1:
                fl[k.capitalize()] = str(v[1])
        fs = find1(c, "fields")
        for fld in (find(fs, "field") if fs else []):
            name = str(find1(fld, "name")[1])
            val = str(fld[2]) if len(fld) > 2 and not isinstance(fld[2], list) else ""
            if name not in ("Reference", "Value", "Footprint"):
                fl[name] = val
        fields[ref] = fl
    return {"pins": pins, "fields": fields}


def context(board, nets):
    """Helpers for placement.customize(): pads, locked tracks and vias, zones, keepouts."""
    def pad(ref, num):
        p = board.FindFootprintByReference(ref).FindPadByNumber(num)
        v = p.GetPosition()
        return (round(pcbnew.ToMM(v.x) - ORIGIN[0], 4), round(pcbnew.ToMM(v.y) - ORIGIN[1], 4))

    def track(net, pts, width, layer=pcbnew.F_Cu):
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            t = pcbnew.PCB_TRACK(board)
            t.SetStart(mm(x0, y0))
            t.SetEnd(mm(x1, y1))
            t.SetWidth(pcbnew.FromMM(width))
            t.SetLayer(layer)
            t.SetNet(nets[net])
            t.SetLocked(True)           # the autorouter must route around these
            board.Add(t)

    def via(x, y, net="GND", d=0.6, drill=0.3):
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(mm(x, y))
        v.SetWidth(pcbnew.FromMM(d))
        v.SetDrill(pcbnew.FromMM(drill))
        v.SetNet(nets[net])
        v.SetLocked(True)
        board.Add(v)

    return types.SimpleNamespace(
        pcbnew=pcbnew, nets=nets, mm=mm, pad=pad, track=track, via=via, rect_poly=rect_poly,
        add_zone=lambda layer, net, outline, **kw: add_zone(board, layer, nets[net], outline, **kw),
        add_keepout=lambda outline, name: add_keepout(board, outline, name),
        add_track_keepout=lambda outline, layer, name: add_track_keepout(board, outline, layer, name),
        W=B.placement.BOARD_W, H=B.placement.BOARD_H)


def check_blocks():
    """Every part sits in the board area of its schematic block (design.GROUPS)."""
    blocks = B.opt("BLOCKS", {})
    design, placement = B.design, B.placement
    bad = []
    for title, gx0, gy0, gx1, gy1 in getattr(design, "GROUPS", []):
        if title not in blocks:
            continue
        areas = blocks[title]
        if isinstance(areas, tuple):
            areas = [areas]
        for p in design.PARTS:
            if not any(p["nets"].values()):
                continue                # parts without pins
            if not (gx0 * design.G <= p["x"] <= gx1 * design.G and gy0 * design.G <= p["y"] <= gy1 * design.G):
                continue
            x, y = placement.PLACE[p["ref"]][:2]
            if not any(a[0] <= x <= a[2] and a[1] <= y <= a[3] for a in areas):
                bad.append(f"{p['ref']} at ({x}, {y}) is outside '{title}' {areas}")
    if bad:
        sys.exit("placement outside its block:\n  " + "\n  ".join(bad))


def write_project_rules():
    """Net classes and fab limits into the .kicad_pro (KiCad keeps them there)."""
    pro = json.load(open(B.pro)) if os.path.exists(B.pro) else {}

    def cls(name, track, clearance, via_d, via_drill, prio):
        return {"name": name, "track_width": track, "clearance": clearance,
                "via_diameter": via_d, "via_drill": via_drill,
                "microvia_diameter": 0.3, "microvia_drill": 0.1,
                "diff_pair_width": 0.2, "diff_pair_gap": 0.2, "diff_pair_via_gap": 0.25,
                "bus_width": 12, "wire_width": 6, "line_style": 0, "priority": prio,
                "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)"}

    classes = B.opt("NET_CLASSES", DEFAULT_CLASSES)
    patterns = B.opt("NETCLASS_PATTERNS",
                     [("Power", n) for n in sorted(B.design.POWER_NETS) if n != "GND"])
    pro["net_settings"] = {
        "classes": [cls(*c, 2147483647 if c[0] == "Default" else i) for i, c in enumerate(classes)],
        "meta": {"version": 4},
        "net_colors": None,
        "netclass_assignments": None,
        "netclass_patterns": [{"netclass": c, "pattern": p} for c, p in patterns],
    }
    ds = pro.setdefault("board", {}).setdefault("design_settings", {})
    rules = dict(RULES_4L if B.opt("COPPER_LAYERS", 2) >= 4 else RULES_2L)
    rules.update(B.opt("RULES", {}))
    ds["rules"] = rules
    ds["track_widths"] = [0.0] + sorted({c[1] for c in classes} | {0.2, 0.3, 0.5, 1.0})
    ds["via_dimensions"] = [{"diameter": 0.0, "drill": 0.0}] + [
        {"diameter": d, "drill": dr} for d, dr in sorted({(c[3], c[4]) for c in classes})]
    pro.setdefault("meta", {"filename": B.name + ".kicad_pro", "version": 3})
    with open(B.pro, "w") as f:
        json.dump(pro, f, indent=2)
        f.write("\n")


def main():
    global B, ARGS
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("--force", action="store_true", help="overwrite a board that has tracks")
    B, ARGS = boardlib.parse(ap)
    design, placement = B.design, B.placement

    if os.path.exists(B.pcb) and not ARGS.force:
        old = pcbnew.LoadBoard(B.pcb)
        if len(old.GetTracks()) > 0:
            sys.exit(f"{B.pcb} has {len(old.GetTracks())} tracks/vias; not overwriting (use --force)")
    if not os.path.exists(B.sch):
        sys.exit(f"{B.sch} missing: run gen_schematic.py first")

    board = pcbnew.BOARD()
    layers = B.opt("COPPER_LAYERS", 2)
    board.SetCopperLayerCount(layers)
    board.GetDesignSettings().SetBoardThickness(pcbnew.FromMM(B.opt("BOARD_THICKNESS", 1.6)))

    # nets and fields come from KiCad's own netlist of the schematic, exactly what
    # "Update PCB from Schematic" would use (label nets "/X", "unconnected-(...)" pins)
    sch = load_netlist()
    nets = {}
    for (_ref, _pin), n in sch["pins"].items():
        if n not in nets:
            ni = pcbnew.NETINFO_ITEM(board, n)
            board.Add(ni)
            nets[n] = ni

    # outline
    W, H = placement.BOARD_W, placement.BOARD_H
    r = B.opt("CORNER_R", 0.0)
    edge = pcbnew.PCB_SHAPE(board)
    edge.SetShape(pcbnew.SHAPE_T_RECT)
    edge.SetStart(mm(0, 0))
    edge.SetEnd(mm(W, H))
    edge.SetLayer(pcbnew.Edge_Cuts)
    edge.SetWidth(pcbnew.FromMM(0.1))
    if r:
        edge.SetCornerRadius(pcbnew.FromMM(r))
    board.Add(edge)

    full_gnd = tuple(B.opt("FULL_GND_PREFIXES", ("U", "J")))
    full_gnd_refs = set(B.opt("FULL_GND_REFS", ()))
    missing = []
    for p in design.PARTS:
        ref = p["ref"]
        if ref not in placement.PLACE:
            missing.append(ref)
            continue
        nick, fpname = p["footprint"].split(":")
        fp = pcbnew.FootprintLoad(fp_lib_path(nick), fpname)
        if fp is None:
            sys.exit(f"{ref}: footprint {p['footprint']} not found")
        fp.SetFPID(pcbnew.LIB_ID(nick, fpname))
        fp.SetReference(ref)
        fp.SetValue(p["value"])
        fp.SetPath(pcbnew.KIID_PATH("/" + sym_uuid(ref)))
        fp.SetDNP(bool(p["dnp"]))
        fp.SetExcludedFromBOM(not p.get("in_bom", True))
        for fname, fval in sch["fields"].get(ref, {}).items():
            fp.SetField(fname, fval)
            if fname not in ("Reference", "Value"):
                fp.GetField(fname).SetVisible(False)
        # small passives and test pads: reference only on the fab layer
        if ref.rstrip("0123456789") in ("C", "R", "L", "FB", "TP", "Y", "H", "F", "D"):
            fp.Reference().SetVisible(False)
        else:
            fp.Reference().SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.0), pcbnew.FromMM(1.0)))
            fp.Reference().SetTextThickness(pcbnew.FromMM(0.15))
        x, y, rot, side = placement.PLACE[ref]
        board.Add(fp)
        fp.SetPosition(mm(x, y))
        if side == "B":
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        fp.SetOrientationDegrees(rot)
        for pad in fp.Pads():
            net = sch["pins"].get((ref, pad.GetNumber()))
            # ICs and connectors: solid pour connection on GND (spokes get starved between tracks)
            if net == "GND" and (ref.startswith(full_gnd) or ref in full_gnd_refs):
                pad.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
            if net:
                pad.SetNet(nets[net])
    if missing:
        sys.exit("no placement for: " + " ".join(missing))
    check_blocks()

    # zones and keepouts
    for layer, net in B.opt("ZONES", [("F.Cu", "GND"), ("B.Cu", "GND")]):
        if net not in nets:
            sys.exit(f"zone on {layer}: no net {net} in the schematic")
        add_zone(board, board.GetLayerID(layer), nets[net], rect_poly(0, 0, W, H), name=net)
    for x0, y0, x1, y1, name in B.opt("KEEPOUTS", []):
        add_keepout(board, rect_poly(x0, y0, x1, y1), name)

    # silkscreen
    def text(s, x, y, size=1.0, side="F", angle=0):
        layer = pcbnew.B_SilkS if side == "B" else pcbnew.F_SilkS
        t = pcbnew.PCB_TEXT(board)
        t.SetText(s)
        t.SetPosition(mm(x, y))
        t.SetLayer(layer)
        t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(size), pcbnew.FromMM(size)))
        t.SetTextThickness(pcbnew.FromMM(size * 0.15))
        t.SetMirrored(side == "B")
        t.SetTextAngleDegrees(angle)
        board.Add(t)
    title = f"{getattr(design, 'TITLE', B.name)} v{getattr(design, 'REV', '0.1')}"
    label = B.opt("LABEL")
    # the title goes on the bottom, under the top label's spot (free of THT pads there)
    tx, ty = B.opt("TITLE_AT", label[:2] if label else (W / 2, H / 2))
    for s, x, y, size, side in B.opt("SILK", [(title, tx, ty, 1.0, "B")]):
        text(s, x, y, size, side)
    if label:
        x, y, size, *angle = label
        text(f"ARCADE SCOPE CLOCK\n{B.name} v{getattr(design, 'REV', '0.1')}", x, y, size, "F", *angle)

    hook = getattr(placement, "customize", None)
    if hook:
        hook(board, context(board, nets))

    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    pcbnew.SaveBoard(B.pcb, board)
    write_project_rules()
    dru = B.opt("DRU")
    if dru:
        with open(B.dru, "w") as f:
            f.write(dru)
    print(f"{len(design.PARTS)} footprints, {len(nets)} nets, {layers} layers -> {os.path.basename(B.pcb)}")


if __name__ == "__main__":
    main()
