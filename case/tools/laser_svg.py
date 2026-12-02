#!/usr/bin/env python3
"""Merge OpenSCAD's cut and engrave SVGs of one laser sheet into one file for the laser shop.

    python3 case/tools/laser_svg.py cut.svg engrave.svg out.svg

Cut lines: thin red strokes, no fill (#FF0000, 0.01 mm). Engraving: black fill (#000000), no
stroke. That is the most common convention; check the shop's own colour rules and change the
two constants if they differ. Both inputs use OpenSCAD's absolute coordinates, so the engrave
paths land exactly on the cut parts; the cut file's size and viewBox are kept.
"""
import re
import sys

CUT = 'fill="none" stroke="#FF0000" stroke-width="0.01"'
ENGRAVE = 'fill="#000000" stroke="none"'


def paths(svg):
    return re.findall(r'<path d="([^"]*)"', svg, re.S)


def main():
    cut, eng, out = sys.argv[1:4]
    c = open(cut).read()
    header = re.search(r"<svg [^>]*>", c).group(0)
    body = [f'<g id="engrave">'] + [f'<path d="{d}" {ENGRAVE} fill-rule="evenodd"/>' for d in paths(open(eng).read())]
    body += ["</g>", '<g id="cut">'] + [f'<path d="{d}" {CUT}/>' for d in paths(c)] + ["</g>"]
    with open(out, "w") as f:
        f.write('<?xml version="1.0" standalone="no"?>\n' + header + "\n<title>laser sheet: red = cut, black = engrave</title>\n"
                + "\n".join(body) + "\n</svg>\n")


if __name__ == "__main__":
    main()
