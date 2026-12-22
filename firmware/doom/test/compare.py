#!/usr/bin/env python3
"""The strokes of two doom_host runs ("all"), frame by frame: compare.py original lean"""
import struct
import sys

a, b = (open(f, "rb").read() for f in sys.argv[1:3])
p = frames = strokes = 0
# (each file may end in the middle of a frame: the original crashes when a demo is over)
while p + 16 <= min(len(a), len(b)):
    ta, na, wa, _ = struct.unpack_from("<4I", a, p)
    if (ta, na, wa) != struct.unpack_from("<4I", b, p)[:3]:
        sys.exit("frame %d: tic, strokes, wanted %s, lean %s" % (frames, (ta, na, wa), struct.unpack_from("<4I", b, p)[:3]))
    e = p + 16 + 20 * na
    if e > min(len(a), len(b)): break
    if a[p + 16:e] != b[p + 16:e]: sys.exit("frame %d (tic %d): other strokes" % (frames, ta))
    p, frames, strokes = e, frames + 1, strokes + na
if frames < 2000: sys.exit("only %d frames" % frames)
print("%d frames, %d strokes: the same (left over: %d and %d bytes)" % (frames, strokes, len(a) - p, len(b) - p))
