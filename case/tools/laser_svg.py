#!/usr/bin/env python3
"""Recolour OpenSCAD's laser SVGs for the laser shop, and merge a cut and an engrave layer.

    python3 case/tools/laser_svg.py out.svg --cut cut.svg [--engrave engrave.svg]
    python3 case/tools/laser_svg.py out.svg --engrave engrave.svg --frame cut.svg

Colours as Formulor wants them (and most shops): cut = blue hairline (RGB 0,0,255, 0.01 mm), no
fill; engrave = black filled areas, no stroke (black and grey areas are engraved, red/green/magenta
would be vector engraving, white stays blank). Another shop: change the two constants. Both
inputs use OpenSCAD's absolute coordinates, so the engrave paths land exactly on the cut parts;
the size and viewBox of the cut file (or of --frame) are kept, so a separate engrave file lines up
with its cut file. out.svg may be one of the inputs.
"""
import argparse
import re

CUT = 'fill="none" stroke="#0000FF" stroke-width="0.01"'
ENGRAVE = 'fill="#000000" stroke="none" fill-rule="evenodd"'


def paths(svg):
    return re.findall(r'<path d="([^"]*)"', svg, re.S)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--cut")
    ap.add_argument("--engrave")
    ap.add_argument("--frame", help="take the page size and viewBox from this SVG")
    a = ap.parse_args()
    cut = open(a.cut).read() if a.cut else ""
    eng = open(a.engrave).read() if a.engrave else ""
    header = re.search(r"<svg [^>]*>", open(a.frame).read() if a.frame else (cut or eng)).group(0)
    body, title = [], []
    if eng:
        body += ['<g id="engrave">'] + [f'<path d="{d}" {ENGRAVE}/>' for d in paths(eng)] + ["</g>"]
        title.append("black = engrave")
    if cut:
        body += ['<g id="cut">'] + [f'<path d="{d}" {CUT}/>' for d in paths(cut)] + ["</g>"]
        title.insert(0, "blue = cut")
    with open(a.out, "w") as f:
        f.write('<?xml version="1.0" standalone="no"?>\n' + header + f"\n<title>laser sheet: {', '.join(title)}</title>\n"
                + "\n".join(body) + "\n</svg>\n")


if __name__ == "__main__":
    main()
