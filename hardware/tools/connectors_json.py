#!/usr/bin/env python3
"""Board outlines and connector pad positions as JSON, for render_system.py.

    $KPY hardware/tools/connectors_json.py out.json hardware/<board> [hardware/<board> ...]

Per board: KiCad's board origin (left, bottom of the outline, for kicad-cli's --user-origin),
size, and for every J* footprint its pads in board coordinates (mm from the left edge, y
down from the top edge, as in placement.py).
"""
import json
import os
import sys

import pcbnew

out = {}
for folder in sys.argv[2:]:
    name = os.path.basename(os.path.normpath(folder))
    board = pcbnew.LoadBoard(os.path.join(folder, name + ".kicad_pcb"))
    bb = board.GetBoardEdgesBoundingBox()
    left, top = pcbnew.ToMM(bb.GetLeft()), pcbnew.ToMM(bb.GetTop())
    w, h = pcbnew.ToMM(bb.GetWidth()), pcbnew.ToMM(bb.GetHeight())
    conns = {}
    for f in board.GetFootprints():
        ref = f.GetReference()
        if not ref.startswith("J"):
            continue
        conns[ref] = {
            "footprint": f.GetFPIDAsString(),
            "rot": f.GetOrientationDegrees(),
            "pads": {p.GetNumber(): [round(pcbnew.ToMM(p.GetPosition().x) - left, 3),
                                     round(pcbnew.ToMM(p.GetPosition().y) - top, 3)]
                     for p in f.Pads() if p.GetNumber()},
        }
    out[name] = {"origin": [left, top + h], "w": w, "h": h, "connectors": conns}
with open(sys.argv[1], "w") as f:
    json.dump(out, f, indent=1)
