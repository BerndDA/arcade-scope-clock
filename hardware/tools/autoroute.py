#!/usr/bin/env python3
"""Autoroute <board>.kicad_pcb with Freerouting.

Runs under KiCad's bundled Python (needs pcbnew):

    $KPY hardware/tools/autoroute.py hardware/<board> [--passes 100]

Exports the board as Specctra DSN, runs Freerouting headless (the jar is
downloaded once to ~/.cache/freerouting), imports the session, refills the
zones and saves. Tracks and vias that are locked (paths drawn by gen_pcb.py or
the board's customize() hook) are passed as fixed wiring, so Freerouting routes
around them. Freerouting joins a track to a pad only where the track ends at the pad's
centre, to the 0.1 um; so each fixed wire end that lies in a pad of its net (drawn to the
centre, which the DSN rounds, or elsewhere in the pad, for example a stub kept away from a
high-voltage pad next to it) gets a short fixed wire to the exact centre, in the DSN only:
the session brings back only new wiring. The board is backed up to <board>.kicad_pcb.pre-autoroute first.

Board options (placement.py): PLANE_LAYERS, inner layers kept free of signal tracks
(e.g. "In1|In2"; default none, env PLANE_LAYERS overrides); ROUTER_SKIP_VIAS, via
sizes the router must not use, as "<diameter um>:<drill um>" (default 250:150, the
via-in-pad size); ROUTER_CLASS_CLEARANCE, [(class, class, mm)]: clearances between two net
classes ("Default" is KiCad's default class), written into the DSN as class_class rules, so
the router keeps them although each class has only one clearance of its own.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import urllib.request

import pcbnew

import board as boardlib

VERSION = "2.5.0"
JAR = os.path.expanduser(f"~/.cache/freerouting/freerouting-{VERSION}.jar")
URL = f"https://github.com/freerouting/freerouting/releases/download/v{VERSION}/freerouting-{VERSION}.jar"


def fmt(v):
    """A DSN coordinate in um, to 0.1 um (KiCad writes pins to 0.5 um)."""
    return f"{v:.1f}".rstrip("0").rstrip(".")


def pad_links(board, text):
    """Short fixed wires, for the DSN only, from each fixed wire end that lies in a pad of
    its net to that pad's exact centre. Freerouting joins a wire to a pad only at the centre,
    and KiCad writes wire ends to 1 um but pin positions to 0.5 um, so even a track drawn to
    the centre misses it by half a micron in the DSN."""
    pads = {}
    for fp in board.GetFootprints():
        for p in fp.Pads():
            pads.setdefault(p.GetNetname(), []).append(p)
    out, seen = [], set()
    wire = re.compile(r'\(wire \(path (\S+) (\S+)((?:\s+-?[\d.]+)+)\)\(net ("[^"]*"|[^\s()]+)\)\(type fix\)\)')
    for m in wire.finditer(text):
        layer, width, net = m.group(1), m.group(2), m.group(4).strip('"')
        lid = board.GetLayerID(layer)
        c = [float(v) for v in m.group(3).split()]
        for x, y in ((c[0], c[1]), (c[-2], c[-1])):
            pt = pcbnew.VECTOR2I(int(round(x * 1000)), int(round(-y * 1000)))
            for p in pads.get(net, ()):
                if not p.IsOnLayer(lid) or not p.HitTest(pt):
                    continue
                cx, cy = p.GetPosition().x / 1000, -p.GetPosition().y / 1000
                if (cx, cy) == (x, y) or (layer, x, y, cx, cy) in seen:
                    continue
                seen.add((layer, x, y, cx, cy))
                out.append(f"\n    (wire (path {layer} {width}  {fmt(x)} {fmt(y)}  {fmt(cx)} {fmt(cy)})"
                           f"(net {m.group(4)})(type fix))")
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--passes", type=int, default=100)
    ap.add_argument("--fr", default="", help="extra Freerouting options, e.g. \"-is random -us global\"")
    B, args = boardlib.parse(ap)
    PROJ, PCB = B.dir, B.pcb
    plane_layers = os.environ.get("PLANE_LAYERS", B.opt("PLANE_LAYERS", ""))
    skip_vias = B.opt("ROUTER_SKIP_VIAS", ("250:150",))

    if not os.path.exists(JAR):
        os.makedirs(os.path.dirname(JAR), exist_ok=True)
        print("downloading", URL)
        urllib.request.urlretrieve(URL, JAR)

    work = os.path.join(PROJ, "autoroute")
    os.makedirs(work, exist_ok=True)
    dsn = os.path.join(work, "board.dsn")
    ses = os.path.join(work, "board.ses")
    if os.path.exists(ses):
        os.remove(ses)

    shutil.copy(PCB, PCB + ".pre-autoroute")
    board = pcbnew.LoadBoard(PCB)
    before = len(board.GetTracks())
    if not pcbnew.ExportSpecctraDSN(board, dsn):
        sys.exit("DSN export failed")

    # Offer the router only the normal vias. KiCad lists every via size on the board,
    # including small via-in-pad sizes, which must stay where gen_pcb.py put them.
    text = open(dsn).read()
    def keep_normal(m):
        names = re.findall(r'"[^"]*"|\S+', m.group(1))
        normal = [n for n in names if not any(v in n for v in skip_vias)]
        return "(via " + " ".join(normal) + ")"
    text = re.sub(r"\(via ((?:\s*\"?Via[^()]*?)+)\)", keep_normal, text, count=1)
    # clearances between pairs of net classes
    pairs = B.opt("ROUTER_CLASS_CLEARANCE", ())
    if pairs:
        name = lambda c: "kicad_default" if c == "Default" else c
        rules = "".join(f"\n    (class_class (classes {name(a)} {name(b)})\n      (rule (clearance {round(mm * 1000)})))"
                        for a, b, mm in pairs)
        last = text.rfind("(class ")
        depth, i = 0, last
        while True:
            depth += {"(": 1, ")": -1}.get(text[i], 0)
            i += 1
            if depth == 0:
                break
        text = text[:i] + rules + text[i:]
    # locked track ends inside a pad of their net but off its centre: link them to the
    # centre for Freerouting (see above)
    links = pad_links(board, text)
    if links:
        text = text.replace("(wiring", "(wiring" + "".join(links), 1)
        print(f"{len(links)} links from fixed wire ends to pad centres (DSN only)")
    # plane layers become "power" layers in the DSN: Freerouting puts no tracks there
    if plane_layers:
        text = re.sub(r"(\(layer (?:%s)\.Cu\s*\(type )signal\)" % plane_layers, r"\1power)", text)
    open(dsn, "w").write(text)

    cmd = ["java", "-jar", JAR, "-de", dsn, "-do", ses, "-mp", str(args.passes),
           "--gui.enabled=false"] + args.fr.split()
    print(" ".join(cmd))
    r = subprocess.run(cmd, cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    with open(os.path.join(work, "freerouting.log"), "w") as f:
        f.write(r.stdout)
    tail = [l for l in r.stdout.splitlines() if "INFO" in l or "WARN" in l or "ERROR" in l][-12:]
    print("\n".join(tail))
    if not os.path.exists(ses):
        sys.exit(f"Freerouting wrote no session (exit {r.returncode}); see autoroute/freerouting.log")

    if not pcbnew.ImportSpecctraSES(board, ses):
        sys.exit("SES import failed")
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    # the router's leftovers under 1 um (it bridges half-micron gaps): DRC calls them
    # dangling. Last: after board.Remove(), the board's track list can't be read again here
    tracks = list(board.GetTracks())
    tiny = [t for t in tracks if t.GetClass() == "PCB_TRACK" and not t.IsLocked() and t.GetLength() < 1000]
    for t in tiny:
        board.Remove(t)
    pcbnew.SaveBoard(PCB, board)
    print(f"tracks/vias: {before} -> {len(tracks) - len(tiny)} ({len(tiny)} under 1 um dropped); saved {os.path.basename(PCB)}")


if __name__ == "__main__":
    main()
