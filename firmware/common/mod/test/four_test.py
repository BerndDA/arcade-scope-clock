#!/usr/bin/env python3
"""`four_test.py IN.xm OUT4.xmc OUT8.xmc`: a song with as many samples as possible in 4 bits, and with these decoded, in 8:
the player has to make the same of both"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "controller", "tools"))
import xm  # noqa: E402

with open(sys.argv[1], "rb") as f:
    out, _, s = xm.convert(f.read(), 0)
assert s.fours, "no sample in 4 bits"
with open(sys.argv[2], "wb") as f:
    f.write(out)
for i in s.instruments:
    for a in i.samples:
        if a.four:
            a.data, a.wide, a.four = xm.from_four(a.four, len(a.data)), False, None
with open(sys.argv[3], "wb") as f:
    f.write(xm.pack(s)[0])
