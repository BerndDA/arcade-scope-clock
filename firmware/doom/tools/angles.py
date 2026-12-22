#!/usr/bin/env python3
"""r_main.c's two tables between columns and angles, for the one view we have (320 wide): angles.py tables.c out.h
As R_InitTextureMapping makes them at each start, but in the flash (17 KB)."""
import re
import sys

s = open(sys.argv[1]).read()
tan = [int(v) for v in re.findall(r"-?\d+", re.search(r"finetangent\[4096\]\s*=\s*\{(.*?)\}", s, re.S)[1])]
assert len(tan) == 4096
ONE, WIDTH, MID = 65536, 320, 160 << 16
a, b = MID, tan[2048 + 1024]
focal = (a << 16) // b
to_x = []
for t in tan:
    if t > 2 * ONE: x = -1
    elif t < -2 * ONE: x = WIDTH + 1
    else: x = max(-1, min(WIDTH + 1, (MID - (t * focal >> 16) + ONE - 1) >> 16))
    to_x.append(x)
to_angle = [((next(i for i, v in enumerate(to_x) if v <= x) << 19) - 0x40000000) & 0xffffffff for x in range(WIDTH + 1)]
to_x = [0 if x == -1 else WIDTH if x == WIDTH + 1 else x for x in to_x]


def table(v, f): return ",\n".join(",".join(f % x for x in v[i:i + 16]) for i in range(0, len(v), 16))


open(sys.argv[2], "w").write("/* tools/angles.py */\n#define VIEWANGLETOX " + table(to_x, "%d").replace("\n", "\\\n")
                             + "\n#define XTOVIEWANGLE " + table(to_angle, "0x%xu").replace("\n", "\\\n") + "\n")
