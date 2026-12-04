#!/usr/bin/env python3
"""What to order besides the JLCPCB assembly, as fab/<board>-order.md.

    python3 hardware/tools/order_list.py hardware/<board>

Also written by export_fab.py. Two tables, both from the board's tools/design.py:
- hand-fitted parts on the board: every part with nets, in the BOM, that JLC doesn't place
  (no LCSC number, or DNP). The order text is the part's MPN; design.ORDER_NOTES = {ref: text}
  gives one for a part without (not written into the schematic); else it is read off the
  footprint name.
- design.ORDER_EXTRAS = [(qty, part, order, what for)]: things off the board (cables,
  housings, jumpers, the tube). A cable between two boards is listed once, at one of them.
"LCSC Cxxxx" in any text becomes a link. The case's own hardware is in case/ORDERING.md.
No KiCad needed.
"""
import collections
import os
import re

import board


def lcsc_links(text):
    return re.sub(r"\bLCSC (C\d+)", r"[LCSC \1](https://www.lcsc.com/product-detail/\1.html)", text)


def from_footprint(fp):
    name = fp.split(":")[-1]
    m = re.match(r"PinHeader_(\d+)x(\d+)_P([\d.]+)mm", name)
    if m:
        return f"Pin header {int(m[1])}×{int(m[2])}, {m[3]} mm"
    m = re.match(r"IDC-Header_(\d+)x(\d+)_P([\d.]+)mm", name)
    if m:
        return f"Box header {int(m[1])}×{int(m[2])}, {m[3]} mm"
    return name


def write(B):
    design = B.design
    notes = getattr(design, "ORDER_NOTES", {})
    extras = getattr(design, "ORDER_EXTRAS", [])
    placed = [p for p in design.PARTS if p["lcsc"] and not p["dnp"]]
    hand = [p for p in design.PARTS if p["in_bom"] and any(p["nets"].values())
            and not (p["lcsc"] and not p["dnp"])]

    groups = collections.OrderedDict()
    for p in hand:
        order = notes.get(p["ref"]) or p["mpn"] or from_footprint(p["footprint"])
        g = groups.setdefault(order, {"refs": [], "uses": []})
        g["refs"].append(p["ref"])
        if p["value"] not in g["uses"]:
            g["uses"].append(p["value"])

    n = B.name
    out = [f"# Order list: {n}", "",
           f"Written by `hardware/tools/order_list.py` from `tools/design.py`; don't edit, change the design and rerun.", "",
           f"**JLCPCB** makes the board and places {len(placed)} parts: upload `{n}-gerbers.zip`, "
           f"`{n}-bom.csv` and `{n}-cpl.csv` from this folder. Everything below is ordered separately.", ""]
    out += ["## Hand-fitted parts on the board", ""]
    if groups:
        out += ["| Qty | Part / order number | Refs | What for |", "| --- | --- | --- | --- |"]
        for order, g in groups.items():
            out.append(f"| {len(g['refs'])} | {lcsc_links(order)} | {', '.join(g['refs'])} | {', '.join(g['uses'])} |")
    else:
        out.append("None: JLC places everything.")
    out.append("")
    if extras:
        out += ["## Also needed", "", "| Qty | Part | Order number / note | What for |", "| --- | --- | --- | --- |"]
        for qty, part, order, use in extras:
            out.append(f"| {qty} | {part} | {lcsc_links(order)} | {use} |")
        out.append("")
    out += ["Case hardware (standoffs, screws, switch, ...): [case/ORDERING.md](../../../case/ORDERING.md).", ""]

    os.makedirs(B.path("fab"), exist_ok=True)
    path = B.path("fab", f"{n}-order.md")
    with open(path, "w") as f:
        f.write("\n".join(out))
    print(f"fab/{n}-order.md ({sum(len(g['refs']) for g in groups.values())} hand-fitted parts, {len(extras)} extras)")


if __name__ == "__main__":
    B, _ = board.parse()
    write(B)
