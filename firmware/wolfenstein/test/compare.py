#!/usr/bin/env python3
"""The strokes of the original engine and the lean one, frame by frame: compare.py original lean"""
import struct
import sys

a, b = (open(f, "rb").read() for f in sys.argv[1:3])
p = frames = strokes = 0
while p < min(len(a), len(b)):
    ha, hb = struct.unpack_from("<3I", a, p), struct.unpack_from("<3I", b, p)
    if ha != hb: sys.exit("frame %d: number, strokes, wanted: original %s, lean %s" % (frames, ha, hb))
    e = p + 16 + 20 * ha[1]
    if a[p + 16:e] != b[p + 16:e]: sys.exit("frame %d: other strokes" % frames)
    p, frames, strokes = e, frames + 1, strokes + ha[1]
if len(a) != len(b): sys.exit("after %d frames one goes on: %d and %d bytes" % (frames, len(a), len(b)))
if frames < 400: sys.exit("only %d frames" % frames)
print("%d frames, %d strokes: the same" % (frames, strokes))
