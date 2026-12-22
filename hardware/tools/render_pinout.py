#!/usr/bin/env python3
"""A connector's pinout as a picture, from the board as built.

    $KPY hardware/tools/render_pinout.py hardware/<board> J1 [J2 ...]
    $KPY hardware/tools/render_pinout.py hardware/<board> J4 --out wiring.png --title "..." --note GP26="SCK to ..." ...

Writes hardware/<board>/<board>-<ref>.svg and .png (needs rsvg-convert): the
connector seen from the top of the board, each pin with its net. Pins and nets
come from the .kicad_pcb, so the picture shows what the board has. On a board
with a Pico, each signal also shows the GPIO it comes from: the Pico pad on the
same net, or on the net's buffered twin (SIN_SQ_3V3 for SIN_SQ). A connector
of one or two rows; one lying across the board is drawn turned 90 degrees
clockwise (turned, not mirrored). For a wiring: --note NET=text beside a net's
pins (--note '#10=text': one pin), --out and --title for one connector's picture elsewhere.
"""
import os
import subprocess
import sys

import pcbnew

# Pico (2) W pin -> GPIO
PICO_GP = {1: 0, 2: 1, 4: 2, 5: 3, 6: 4, 7: 5, 9: 6, 10: 7, 11: 8, 12: 9, 14: 10, 15: 11, 16: 12,
           17: 13, 19: 14, 20: 15, 21: 16, 22: 17, 24: 18, 25: 19, 26: 20, 27: 21, 29: 22, 31: 26,
           32: 27, 34: 28}
GREY, RED, BLUE, PAD = "#8a8a8a", "#d0021b", "#1f6fd1", "#e8b04a"
SUPPLIES = ("VSYS", "VBUS", "VCC", "VDD", "VIN", "VFUSE", "VPD", "VIN15", "VI2C")


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def kind(net):
    if not net or net.startswith("unconnected-"):
        return "nc"
    if net == "GND" or net.startswith("GND"):
        return "gnd"
    if net.startswith("+") or net.startswith("-") or net in SUPPLIES:
        return "supply"
    return "signal"


def pico_gpios(board):
    """net -> 'GPn' for the Pico's pads, if there is a Pico"""
    out = {}
    for f in board.GetFootprints():
        if "RaspberryPi_Pico" not in f.GetFPIDAsString():
            continue
        for p in f.Pads():
            n = p.GetNumber()
            if n.isdigit() and int(n) in PICO_GP and p.GetNetname():
                out[p.GetNetname().lstrip("/")] = f"GP{PICO_GP[int(n)]}"
    return out


def gpio_for(net, gpios):
    if net in gpios:
        return gpios[net]
    for pnet, gp in gpios.items():   # the Pico's side of a buffer: NET_3V3
        if pnet.startswith(net + "_"):
            return gp
    return None


def render(folder, ref, notes=None, out=None, title=None):
    name = os.path.basename(os.path.normpath(folder))
    board = pcbnew.LoadBoard(os.path.join(folder, name + ".kicad_pcb"))
    fp = next((f for f in board.GetFootprints() if f.GetReference() == ref), None)
    if fp is None:
        sys.exit(f"{ref}: not on {name}")
    gpios = pico_gpios(board)
    pads = [(p.GetNumber(), p.GetNetname().lstrip("/"), pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y))
            for p in fp.Pads() if p.GetNumber()]
    xs = sorted({round(x, 2) for _, _, x, _ in pads})
    ys = sorted({round(y, 2) for _, _, _, y in pads})
    across = len(xs) > len(ys)   # rows along X: draw it turned upright
    turned = " (turned 90° clockwise)" if across else ""
    if across:   # a turn, not a mirror: (x, y) -> (-y, x) with y down
        pads = [(n, net, -y, x) for n, net, x, y in pads]
        xs = sorted({round(x, 2) for _, _, x, _ in pads})
        ys = sorted({round(y, 2) for _, _, _, y in pads})
    if len(xs) > 2:
        sys.exit(f"{ref}: {len(xs)} rows, only one or two are drawn")
    if fp.IsFlipped():
        turned += ", on the bottom side"

    package = fp.GetFPID().GetLibItemName().wx_str()
    if len(package) > 45:   # a socket's name with all its sizes: too long for the line
        package = package.split("_W")[0]
    W = 1100 if notes else 760   # notes: room for them beside the labels
    p, x0, y0 = 36, W // 2 - 50, 110
    H = y0 + (len(ys) - 1) * p + 170
    title = title or f"{name.replace('-', ' ').title()} {ref}: {fp.GetValue()}"
    s = [f"<svg xmlns='http://www.w3.org/2000/svg' width='{W}' height='{H}' font-family='Helvetica,Arial,sans-serif'>"
         "<rect width='100%' height='100%' fill='#fff'/>",
         f"<text x='{W // 2}' y='38' font-size='24' font-weight='bold' text-anchor='middle'>{esc(title)}</text>",
         f"<text x='{W // 2}' y='66' font-size='16' text-anchor='middle' fill='#444'>{esc(package)}, "
         f"seen from the top{turned}: pin 1 is the square pad</text>"]
    w = (len(xs) - 1) * p
    s.append(f"<rect x='{x0 - 22}' y='{y0 - 22}' width='{w + 44}' height='{(len(ys) - 1) * p + 44}' rx='4' fill='#2b2b2b'/>")
    seen = set()
    for n, net, x, y in pads:
        cx, cy = x0 + xs.index(round(x, 2)) * p, y0 + ys.index(round(y, 2)) * p
        left = len(xs) == 2 and cx == x0
        k = kind(net)
        seen.add(k)
        gp = gpio_for(net, gpios) if k == "signal" else None
        label = ("n.c." if k == "nc" else net) + (f"  ({gp})" if gp and gp != net else "")
        note = (notes or {}).get("#" + n) or (notes or {}).get(net)   # by pin (#10) or by net
        if note:
            label = f"{note}  {label}" if left else f"{label}  {note}"
        col = {"gnd": GREY, "nc": GREY, "supply": RED, "signal": BLUE}[k]
        s.append(f"<rect x='{cx - 10}' y='{cy - 10}' width='20' height='20' fill='{PAD}'/>" if n == "1"
                 else f"<circle cx='{cx}' cy='{cy}' r='10' fill='{PAD}'/>")
        if left:
            s.append(f"<text x='{cx - 30}' y='{cy + 5}' font-size='14' text-anchor='end' fill='#555'>{n}</text>"
                     f"<text x='{cx - 62}' y='{cy + 6}' font-size='17' font-weight='bold' text-anchor='end' fill='{col}'>{esc(label)}</text>")
        else:
            s.append(f"<text x='{cx + 30}' y='{cy + 5}' font-size='14' fill='#555'>{n}</text>"
                     f"<text x='{cx + 62}' y='{cy + 6}' font-size='17' font-weight='bold' fill='{col}'>{esc(label)}</text>")
    legend = [("signal", BLUE, "signal" + (", the Pico's GPIO in brackets" if gpios else "")),
              ("supply", RED, "supply"), ("gnd", GREY, "ground"), ("nc", GREY, "not connected")]
    ly = y0 + (len(ys) - 1) * p + 70
    for k, col, text in legend:
        if k in seen:
            s.append(f"<rect x='60' y='{ly - 13}' width='16' height='16' fill='{col}'/><text x='86' y='{ly}' font-size='16'>{text}</text>")
            ly += 28
    s.append("</svg>")
    svg = out[:-4] + ".svg" if out else os.path.join(folder, f"{name}-{ref}.svg")
    with open(svg, "w") as f:
        f.write("".join(s))
    subprocess.run(["rsvg-convert", svg, "-o", svg[:-4] + ".png"], check=True)
    print(svg[:-4] + ".png")


refs, notes, out, title, args = [], {}, None, None, sys.argv[2:]
while args:
    a = args.pop(0)
    if a == "--note":
        net, text = args.pop(0).split("=", 1)
        notes[net] = text
    elif a == "--out":
        out = args.pop(0)
    elif a == "--title":
        title = args.pop(0)
    else:
        refs.append(a)
if out and len(refs) != 1:
    sys.exit("--out: one connector")
for r in refs:
    render(sys.argv[1], r, notes, out, title)
