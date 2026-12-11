#!/usr/bin/env python3
"""Autoroute <board>.kicad_pcb with Freerouting.

Runs under KiCad's bundled Python (needs pcbnew):

    $KPY hardware/tools/autoroute.py hardware/<board> [--passes 100]

Exports the board as Specctra DSN, runs Freerouting headless (the jar is
downloaded once to ~/.cache/freerouting), imports the session, refills the
zones and saves. Tracks and vias that are locked (paths drawn by gen_pcb.py or
the board's customize() hook) are passed as fixed wiring, so Freerouting routes
around them. The board is backed up to <board>.kicad_pcb.pre-autoroute first.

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
    pcbnew.SaveBoard(PCB, board)
    print(f"tracks/vias: {before} -> {len(board.GetTracks())}; saved {os.path.basename(PCB)}")


if __name__ == "__main__":
    main()
