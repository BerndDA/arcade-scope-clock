#!/usr/bin/env python3
"""Where to measure: numbered marks on pads of a board's top view, with a legend.

    $KPY hardware/tools/render_probes.py hardware/<board> out.png "Title" "D2.1=VPOS: 14.5 V" "J2.2=GND" ...

Each mark is REF.PAD=text. The picture is the board's own plot (kicad-cli: outline,
pads, silkscreen in black and white), so the marks sit on the pads as built; each
marked part gets its reference beside it (most are only on the fab layer). Needs
kicad-cli and rsvg-convert. On a large board it shows only the area around the marks; each
number sits on the side of its pad away from the other marks.
"""
import math
import base64
import os
import subprocess
import sys
import tempfile

import pcbnew

CLI = os.environ.get("KICAD_CLI", "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli")
RED, W = "#d0021b", 1400


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def wrap(s, n):
    out, cur = [], ""
    for w in s.split():
        if len(cur) + len(w) + 1 > n and cur:
            out.append(cur)
            cur = w
        else:
            cur = (cur + " " + w).strip()
    return out + [cur] if cur else out


def main():
    folder, out, title, marks = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
    name = os.path.basename(os.path.normpath(folder))
    pcb = os.path.join(folder, name + ".kicad_pcb")
    board = pcbnew.LoadBoard(pcb)
    bb = board.GetBoardEdgesBoundingBox()
    left, top = pcbnew.ToMM(bb.GetLeft()), pcbnew.ToMM(bb.GetTop())
    bw, bh = pcbnew.ToMM(bb.GetWidth()), pcbnew.ToMM(bb.GetHeight())
    fps = {f.GetReference(): f for f in board.GetFootprints()}

    # The marks: pad positions in mm from the board's corner
    pts = []
    for m in marks:
        spec, text = m.split("=", 1)
        ref, pad = spec.rsplit(".", 1)
        fp = fps.get(ref) or sys.exit(f"{ref}: not on {name}")
        p = next((p for p in fp.Pads() if p.GetNumber() == pad), None) or sys.exit(f"{ref} has no pad {pad}")
        pts.append((ref, pad, text, fp, pcbnew.ToMM(p.GetPosition().x) - left, pcbnew.ToMM(p.GetPosition().y) - top))
    # The area shown: the marks with a margin, at least 40 x 26 mm, or the whole board
    cx0, cx1 = min(q[4] for q in pts) - 10, max(q[4] for q in pts) + 10
    cy0, cy1 = min(q[5] for q in pts) - 10, max(q[5] for q in pts) + 10
    if cx1 - cx0 < 40:
        cx0, cx1 = (cx0 + cx1) / 2 - 20, (cx0 + cx1) / 2 + 20
    if cy1 - cy0 < 26:
        cy0, cy1 = (cy0 + cy1) / 2 - 13, (cy0 + cy1) / 2 + 13
    cx0, cy0 = max(cx0, 0), max(cy0, 0)
    cx1, cy1 = min(cx1, bw), min(cy1, bh)
    if (cx1 - cx0) * (cy1 - cy0) > 0.5 * bw * bh:
        cx0, cy0, cx1, cy1 = 0, 0, bw, bh
    k = W / (cx1 - cx0)

    with tempfile.TemporaryDirectory() as tmp:
        svg = os.path.join(tmp, "b.svg")
        subprocess.run([CLI, "pcb", "export", "svg", "--mode-single", "--page-size-mode", "2", "--exclude-drawing-sheet",
                        "--black-and-white", "--drill-shape-opt", "0", "--layers", "Edge.Cuts,F.Mask,F.Silkscreen",
                        "-o", svg, pcb], check=True, capture_output=True)
        png = os.path.join(tmp, "b.png")
        subprocess.run(["rsvg-convert", "-w", str(int(bw * k)), "-b", "white", svg, "-o", png], check=True)
        img = base64.b64encode(open(png, "rb").read()).decode()

    H = int((cy1 - cy0) * k)
    head = 70
    X = lambda mm: (mm - cx0) * k
    Y = lambda mm: (mm - cy0) * k + head
    s = [f"<svg x='0' y='{head}' width='{W}' height='{H}' viewBox='{cx0 * k:.1f} {cy0 * k:.1f} {W} {H}'>"
         f"<image x='0' y='0' width='{bw * k:.0f}' height='{bh * k:.0f}' opacity='0.55' href='data:image/png;base64,{img}'/></svg>"]
    labelled = set()
    legend = []
    marks_px = [(X(q[4]), Y(q[5])) for q in pts]
    badges = []
    for i, (ref, pad, text, fp, mx, my) in enumerate(pts, 1):
        x, y = X(mx), Y(my)
        if ref not in labelled:   # the part's reference, above its courtyard
            labelled.add(ref)
            fb = fp.GetBoundingBox(False)
            fx = X(pcbnew.ToMM(fb.GetCenter().x) - left)
            fy = Y(pcbnew.ToMM(fb.GetBottom()) - top) + 26
            s.append(f"<text x='{fx:.1f}' y='{fy:.1f}' font-size='22' font-weight='bold' text-anchor='middle' "
                     f"fill='#1f6fd1' stroke='#fff' stroke-width='5' paint-order='stroke'>{esc(ref)}</text>")
        # The badge's direction: the one of eight farthest from the other marks and the badges so far
        best, bx, by = -1, 0, 0
        for d in range(8):
            a = math.radians(-45 - 45 * d)
            tx, ty = x + 48 * math.cos(a), y + 48 * math.sin(a)
            near = min([math.hypot(tx - ox, ty - oy) for ox, oy in marks_px + badges] or [999])
            if near > best:
                best, bx, by = near, tx, ty
        badges.append((bx, by))
        ux, uy = (bx - x) / 48, (by - y) / 48
        s.append(f"<circle cx='{x:.1f}' cy='{y:.1f}' r='13' fill='none' stroke='{RED}' stroke-width='4'/>"
                 f"<line x1='{x + 13 * ux:.1f}' y1='{y + 13 * uy:.1f}' x2='{bx - 17 * ux:.1f}' y2='{by - 17 * uy:.1f}' stroke='{RED}' stroke-width='3'/>"
                 f"<circle cx='{bx:.1f}' cy='{by:.1f}' r='17' fill='{RED}'/>"
                 f"<text x='{bx:.1f}' y='{by + 7:.1f}' font-size='20' font-weight='bold' text-anchor='middle' fill='#fff'>{i}</text>")
        legend.append((i, f"{ref} pin {pad}: {text}"))

    ly = head + H + 40
    for i, text in legend:
        lines = wrap(text, 100)
        s.append(f"<circle cx='40' cy='{ly - 7}' r='15' fill='{RED}'/><text x='40' y='{ly}' font-size='18' "
                 f"font-weight='bold' text-anchor='middle' fill='#fff'>{i}</text>")
        for j, line in enumerate(lines):
            s.append(f"<text x='70' y='{ly + j * 28}' font-size='22'>{esc(line)}</text>")
        ly += 28 * len(lines) + 14
    total = ly + 10
    doc = (f"<svg xmlns='http://www.w3.org/2000/svg' width='{W}' height='{total}' font-family='Helvetica,Arial,sans-serif'>"
           f"<rect width='100%' height='100%' fill='#fff'/>"
           f"<text x='20' y='45' font-size='30' font-weight='bold'>{esc(title)}</text>" + "".join(s) + "</svg>")
    tmp_svg = out[:-4] + ".svg" if out.endswith(".png") else out + ".svg"
    with open(tmp_svg, "w") as f:
        f.write(doc)
    subprocess.run(["rsvg-convert", tmp_svg, "-o", out], check=True)
    os.remove(tmp_svg)
    print(out)


main()
