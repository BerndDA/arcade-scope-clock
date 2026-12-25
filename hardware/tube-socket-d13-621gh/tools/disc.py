#!/usr/bin/env python3
"""The D13-621GH's home-made socket: a bare FR4 disc that holds separate 1 mm spring contacts.

    python3 hardware/tube-socket-d13-621gh/tools/disc.py

Writes fab/ (Gerbers, drill, zip for JLCPCB) and the drawing as SVG, 1:1 in mm. No KiCad: the disc has no
copper. Everything is seen from the wire side (the sheet's bottom view), x right, y up, mm, tube axis at 0,0.
"""
import math
import os
import zipfile

NAME = "tube-socket-d13-621gh"
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

PIN_CIRCLE = 25.0     # ASSUMED from the base's name, 14-25 DIN 44438: the sheet doesn't give it. Measure the tube
PITCH = 24.0          # degrees, 15 places, the one between 14 and 1 empty: read off the sheet's drawing
PIN1 = 84.0           # degrees, pin 1 in the sheet's bottom view
CONTACT_HOLE = 1.7    # for the contacts' 1.55 mm barrels; their 1.9 mm collars stop on the wire side
DISC_D = 45.0         # the case assumes a socket of up to 52 mm
TIP_HOLE = 12.0       # the glass tip is at most 10.1 mm
NOTCH_W = 1.6         # between pins 5 (focus, about -1070 V) and 6 (astigmatism, about +126 V), open to the rim
NOTCH_R = 8.0         # how near the axis it reaches
TIE_HOLE, TIE_R, TIE_HALF = 3.0, 19.0, 9.0    # pairs of cable tie holes, +- degrees round:
TIES = (48.0, -96.0)                          # the cathode group (1-5), the deflection group (6-13)
LABELS = {1: "H", 2: "H", 3: "G1", 4: "K", 5: "FOC", 6: "AST", 7: "D2", 8: "D1", 10: "ACC", 11: "D3", 13: "D4"}
OFF = 30.0            # Gerber origin: keeps all coordinates positive
STROKE = 0.16

# letters as strokes on a 4 x 6 grid
FONT = {
    "0": ["0040460600"], "1": ["152620"], "2": ["064643030040"], "3": ["06464000", "0343"], "4": ["060343", "4640"],
    "5": ["460603434000"], "6": ["460600404303"], "7": ["064610"], "8": ["0040460600", "0343"], "9": ["430306464000"],
    "-": ["0343"], "A": ["0004264440", "0242"], "B": ["000636453303", "33424000"], "C": ["46060040"],
    "D": ["00062644422000"], "E": ["46060040", "0333"], "F": ["000646", "0333"], "G": ["460600404323"],
    "H": ["0006", "4046", "0343"], "I": ["2026"], "K": ["0006", "4603", "0340"], "O": ["0040460600"],
    "R": ["0006464303", "2340"], "S": ["460603434000"], "T": ["0646", "2620"], "U": ["06004046"], "W": ["0610233046"],
}


def polar(r, deg):
    return r * math.cos(math.radians(deg)), r * math.sin(math.radians(deg))


def angle(pin):
    return PIN1 - PITCH * (pin - 1)


def text(s, x, y, h, rot=0.0, mirror=False):
    """Centred text as polylines."""
    k, out = h / 6, []
    width = (len(s) * 5.6 - 1.6) * k
    c, n = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    for i, ch in enumerate(s):
        for line in FONT.get(ch, []):
            pts = []
            for a, b in zip(line[::2], line[1::2]):
                u, v = (i * 5.6 + int(a)) * k - width / 2, int(b) * k - h / 2
                u = -u if mirror else u
                pts.append((x + u * c - v * n, y + u * n + v * c))
            out.append(pts)
    return out


def geometry():
    holes = [(*polar(PIN_CIRCLE / 2, angle(p)), CONTACT_HOLE) for p in range(1, 15)]
    holes += [(*polar(TIE_R, t + s * TIE_HALF), TIE_HOLE) for t in TIES for s in (-1, 1)]
    top, bottom = [], []
    for p in range(1, 15):
        top += text(str(p), *polar(9.2, angle(p)), 1.3)
        if p in LABELS:
            top += text(LABELS[p], *polar(15.7, angle(p)), 1.1)
        bottom += text(str(p), *polar(9.2, angle(p)), 1.3, mirror=True)
    top += text("WIRE SIDE", -19, 0, 1.1, 90) + text("D13-621GH", 19, 1.5, 1.1, 90)
    bottom += text("TUBE SIDE", -19, 0, 1.1, 90, mirror=True)
    # outline: the rim's circle, broken by the notch, whose inner end is round
    na, w, r = math.radians((angle(5) + angle(6)) / 2), NOTCH_W / 2, DISC_D / 2
    def at(along, across):
        return (along * math.cos(na) - across * math.sin(na), along * math.sin(na) + across * math.cos(na))
    rim, end = math.sqrt(r * r - w * w), NOTCH_R + w
    return holes, top, bottom, dict(a=at(rim, w), b=at(end, w), c=at(end, -w), d=at(rim, -w), mid=at(end, 0))


def creepage():
    """Over the FR4 round the notch's end, between the edges of contact holes 5 and 6."""
    half = math.radians(PITCH / 2)
    x, y = PIN_CIRCLE / 2 * math.cos(half) - (NOTCH_R + NOTCH_W / 2), PIN_CIRCLE / 2 * math.sin(half)
    d, r = math.hypot(x, y), NOTCH_W / 2
    wrap = 2 * (math.pi - math.atan2(y, x) - math.acos(r / d))
    return 2 * (math.sqrt(d * d - r * r) - CONTACT_HOLE / 2) + wrap * r


def n(v):
    return str(round(v * 1e6))


def xy(p):
    return f"X{n(p[0] + OFF)}Y{n(p[1] + OFF)}"


def gerber(width, body):
    return "\n".join(["%FSLAX46Y46*%", "%MOMM*%", "%LPD*%", f"%ADD10C,{width:.3f}*%", "D10*", "G01*", *body, "M02*", ""])


def strokes(lines):
    return [f"{xy(p)}D0{1 if i else 2}*" for pts in lines for i, p in enumerate(pts)]


def main():
    holes, top, bottom, o = geometry()
    t = TIP_HOLE / 2
    ij = lambda c, s: f"I{n(c[0] - s[0])}J{n(c[1] - s[1])}"
    edge = [f"{xy(o['a'])}D02*", f"{xy(o['b'])}D01*", "G75*",
            "G03*", f"{xy(o['c'])}{ij(o['mid'], o['b'])}D01*", "G01*", f"{xy(o['d'])}D01*",
            "G02*"]
    # circles in short arcs: some readers get one of almost 360 degrees wrong
    a0 = math.degrees(math.atan2(o["d"][1], o["d"][0]))
    span = 360 - 2 * math.degrees(math.asin(NOTCH_W / DISC_D))
    rim = [o["d"]] + [polar(DISC_D / 2, a0 - span * i / 4) for i in (1, 2, 3)] + [o["a"]]
    tip = [polar(t, -90 * i) for i in range(5)]
    for pts in (rim, tip):
        if pts is tip:
            edge.append(f"{xy(tip[0])}D02*")
        edge += [f"{xy(q)}{ij((0, 0), q0)}D01*" for q0, q in zip(pts, pts[1:])]
    edge.append("G01*")
    drill = ["M48", "METRIC,TZ"]
    sizes = sorted({h[2] for h in holes})
    drill += [f"T{i}C{d:.3f}" for i, d in enumerate(sizes, 1)] + ["%", "G90", "G05"]
    for i, d in enumerate(sizes, 1):
        drill += [f"T{i}"] + [f"X{x + OFF:.3f}Y{y + OFF:.3f}" for x, y, dd in holes if dd == d]
    drill += ["T0", "M30", ""]
    files = {"F_Cu.gtl": gerber(.1, []), "B_Cu.gbl": gerber(.1, []), "F_Mask.gts": gerber(.1, []),
             "B_Mask.gbs": gerber(.1, []), "F_Silkscreen.gto": gerber(STROKE, strokes(top)),
             "B_Silkscreen.gbo": gerber(STROKE, strokes(bottom)), "Edge_Cuts.gm1": gerber(.1, edge),
             "NPTH.drl": "\n".join(drill)}
    gdir = os.path.join(HERE, "fab", "gerbers")
    os.makedirs(gdir, exist_ok=True)
    with zipfile.ZipFile(os.path.join(HERE, "fab", f"{NAME}-gerbers.zip"), "w", zipfile.ZIP_DEFLATED) as z:
        for f, s in files.items():
            with open(os.path.join(gdir, f"{NAME}-{f}"), "w") as fh:
                fh.write(s)
            z.writestr(zipfile.ZipInfo(f"{NAME}-{f}", (2026, 1, 1, 0, 0, 0)), s)

    # the drawing, 1:1: print it at 100 % and hold it against the tube
    p = lambda q: f"{q[0]:.3f} {-q[1]:.3f}"
    R, w = DISC_D / 2, NOTCH_W / 2
    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="60mm" height="64mm" viewBox="-30 -26 60 64">',
           '<rect x="-30" y="-26" width="60" height="64" fill="#fff"/>',
           f'<path d="M{p(o["a"])}L{p(o["b"])}A{w} {w} 0 0 0 {p(o["c"])}L{p(o["d"])}A{R} {R} 0 1 1 {p(o["a"])}Z'
           f'M{t} 0A{t} {t} 0 1 0 {-t} 0A{t} {t} 0 1 0 {t} 0Z" fill="#dfeadf" fill-rule="evenodd" stroke="#000" stroke-width=".12"/>']
    svg += [f'<circle cx="{x:.3f}" cy="{-y:.3f}" r="{d / 2}" fill="#fff" stroke="#000" stroke-width=".12"/>' for x, y, d in holes]
    svg += [f'<circle cx="{x:.3f}" cy="{-y:.3f}" r=".5" fill="#c00"/>' for x, y, d in holes[:14]]
    svg += [f'<polyline points="{" ".join(p(q).replace(" ", ",") for q in s)}" fill="none" stroke="#000" '
            f'stroke-width="{STROKE}" stroke-linecap="round" stroke-linejoin="round"/>' for s in top]
    svg += ['<path d="M-20 28.5H20M-20 27.5V29.5M20 27.5V29.5" stroke="#000" stroke-width=".15"/>',
            '<g font-family="Helvetica,Arial,sans-serif" font-size="1.9" text-anchor="middle">',
            '<text y="27">40 mm: measure it after printing</text>',
            f'<text y="32.5">Wire side. Red: the pins, on a {PIN_CIRCLE:g} mm circle (assumed)</text>',
            f'<text y="35.5">Disc {DISC_D:g}, middle {TIP_HOLE:g}, contacts {CONTACT_HOLE:g}, ties {TIE_HOLE:g}, notch {NOTCH_W:g} mm</text></g></svg>']
    with open(os.path.join(HERE, f"{NAME}.svg"), "w") as fh:
        fh.write("\n".join(svg) + "\n")
    print(f"pins 5-6: {creepage():.1f} mm over the disc round the notch, "
          f"{PIN_CIRCLE * math.sin(math.radians(PITCH / 2)) - CONTACT_HOLE:.1f} mm straight between the holes")


if __name__ == "__main__":
    main()
