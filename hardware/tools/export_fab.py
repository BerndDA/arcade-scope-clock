#!/usr/bin/env python3
"""Fabrication outputs for JLCPCB in fab/: Gerbers + drill (zipped), BOM and CPL for assembly.

    python3 hardware/tools/export_fab.py hardware/<board>

Copper layers from placement.COPPER_LAYERS (default 2). Gerbers follow JLC's KiCad
recommendations (no X2, Protel extensions, solder mask subtracted from silkscreen);
drill is one Excellon file in mm. The BOM and CPL list only the parts JLC assembles:
everything with an LCSC number that isn't DNP. The rest is listed as hand-soldered, and
order_list.py writes fab/<board>-order.md: what to order besides the JLC assembly.
"""
import collections
import csv
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

import board
import order_list

B, _ = board.parse()
design = B.design
NAME, PCB, CLI = B.name, B.pcb, board.CLI
FAB = B.path("fab")
INNER = [f"In{i}.Cu" for i in range(1, B.opt("COPPER_LAYERS", 2) - 1)]
LAYERS = ",".join(["F.Cu", *INNER, "B.Cu", "F.Paste", "B.Paste", "F.Silkscreen", "B.Silkscreen",
                   "F.Mask", "B.Mask", "Edge.Cuts"])


# JLC's assembly models don't all share KiCad's zero orientation. CPL rotation =
# KiCad rotation + offset, by footprint name (first match wins). Offsets as in the
# kicad-jlcpcb-tools rotation table; SOIC (270) and SOT-89 (0) are confirmed by JLC's
# preview of the circle generator. Per-board fixes for single parts:
# placement.JLC_ROTATION = {ref: extra degrees}, and placement.JLC_OFFSET = {ref: (dx, dy)} in mm on
# the board (y down) where JLC's model has another origin. Check every board in JLC's preview.
JLC_ROTATIONS = [
    (r"^SOT-89", 0),      # JLC preview: 180 put the tab on the wrong side (KiCad: pins left, tab right)
    (r"^SOT-223", 180), (r"^SOT-23", 180), (r"^SOT-353", 180),
    (r"^SOIC-", 270), (r"^SOP-", 270), (r"^TSSOP-", 270), (r"^SSOP-", 270), (r"^MSOP-", 270),
    (r"^VSSOP-", 270), (r"^(V|W)?QFN-", 270), (r"^DFN-", 270), (r"^(L|T)QFP-", 270),
    (r"^CP_Elec_", 180), (r"^CP_EIA-", 180),
]


def jlc_rotation(ref, footprint, rot):
    name = footprint.split(":")[-1]
    offset = next((o for pat, o in JLC_ROTATIONS if re.match(pat, name)), 0)
    offset += B.opt("JLC_ROTATION", {}).get(ref, 0)
    return (rot + offset) % 360


def cli(*args):
    r = subprocess.run([CLI, *args], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        sys.exit(f"kicad-cli {' '.join(args[:3])} failed:\n{r.stdout}")


def main():
    shutil.rmtree(FAB, ignore_errors=True)
    gdir = os.path.join(FAB, "gerbers")
    os.makedirs(gdir)

    cli("pcb", "export", "gerbers", "-o", gdir + "/", "-l", LAYERS, "--no-x2", "--no-netlist",
        "--subtract-soldermask", "--check-zones", "--precision", "6", PCB)
    cli("pcb", "export", "drill", "-o", gdir + "/", "--format", "excellon", "--excellon-units", "mm",
        "--excellon-zeros-format", "decimal", "--drill-origin", "absolute", PCB)
    zpath = os.path.join(FAB, f"{NAME}-gerbers.zip")
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(os.listdir(gdir)):
            z.write(os.path.join(gdir, f), f)

    # parts JLC places: an LCSC number and not DNP
    placed = {p["ref"]: p for p in design.PARTS if p["lcsc"] and not p["dnp"]}

    # one line per LCSC part (e.g. both buttons), values joined
    groups = collections.OrderedDict()
    for p in sorted(placed.values(), key=lambda p: (p["lcsc"], p["ref"])):
        g = groups.setdefault((p["footprint"].split(":")[1], p["lcsc"]), {"values": [], "refs": []})
        if p["value"] not in g["values"]:
            g["values"].append(p["value"])
        g["refs"].append(p["ref"])
    with open(os.path.join(FAB, f"{NAME}-bom.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
        for (fp, lcsc), g in groups.items():
            w.writerow(["/".join(g["values"]), ",".join(g["refs"]), fp, lcsc])

    with tempfile.TemporaryDirectory() as d:
        pos = os.path.join(d, "pos.csv")
        cli("pcb", "export", "pos", "-o", pos, "--format", "csv", "--units", "mm", "--side", "both",
            "--exclude-dnp", PCB)
        rows = list(csv.DictReader(open(pos)))
    with open(os.path.join(FAB, f"{NAME}-cpl.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        found = set()
        for r in rows:
            if r["Ref"] in placed:
                found.add(r["Ref"])
                layer = "Top" if r["Side"].lower().startswith("top") else "Bottom"
                rot = jlc_rotation(r["Ref"], placed[r["Ref"]]["footprint"], float(r["Rot"]))
                dx, dy = B.opt("JLC_OFFSET", {}).get(r["Ref"], (0, 0))
                w.writerow([r["Ref"], f'{float(r["PosX"]) + dx:.4f}mm', f'{float(r["PosY"]) - dy:.4f}mm',
                            layer, f'{rot:.1f}'])
    missing = set(placed) - found
    if missing:
        sys.exit(f"not in the position file: {sorted(missing)}")

    print(f"fab/{NAME}-gerbers.zip ({len(os.listdir(gdir))} files)")
    print(f"fab/{NAME}-bom.csv ({len(groups)} lines, {len(placed)} parts)")
    print(f"fab/{NAME}-cpl.csv ({len(found)} parts)")
    print("hand-soldered:", ", ".join(p["ref"] for p in design.PARTS
                                      if p["ref"] not in placed and p["in_bom"] and not p["dnp"]
                                      and any(p["nets"].values())))      # not mounting holes
    order_list.write(B)


if __name__ == "__main__":
    main()
