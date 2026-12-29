#!/usr/bin/env python3
"""The strokes of the original engine and the lean one, frame by frame: compare.py original lean [windows]
windows: a menu may look different (the lean engine has frames instead of the windows' pictures and a shorter menu of
its own), but before and after it the frames are the same
demo: the whole game; its windows may look different, and the last pictures, traced otherwise. What goes another way stays
different for longer than any of these, and none of them has many more strokes"""
import struct
import sys


def read(name):
    b, p, frames = open(name, "rb").read(), 0, []
    while p + 16 <= len(b):
        n = struct.unpack_from("<I", b, p + 4)[0]
        frames.append(b[p + 16:p + 16 + 20 * n])
        p += 16 + 20 * n
    return frames


a, b = read(sys.argv[1]), read(sys.argv[2])
other = [i for i in range(min(len(a), len(b))) if a[i] != b[i]]
if len(a) != len(b): sys.exit("%d and %d frames" % (len(a), len(b)))
if len(a) < 1000: sys.exit("only %d frames" % len(a))
if sys.argv[3:] == ["demo"]:
    run = most = 0
    for x, y in zip(a, b):
        run = run + 1 if x != y else 0
        most = max(most, run)
    if most > 500: sys.exit("another way: %d frames in a row with other strokes" % most)
    more = max(len(y) - len(x) for x, y in zip(a, b)) // 20
    if more > 60: sys.exit("up to %d strokes more than the original: the room behind a window?" % more)
elif len(sys.argv) > 3:
    if not other or a[-60:] != b[-60:]: sys.exit("no menu, or other strokes after it: %d frames, the last %s" % (len(other), other[-1:]))
elif other: sys.exit("%d frames with other strokes, the first %d" % (len(other), other[0] + 1))
print("%d frames, %d strokes: the same%s" % (len(a), sum(map(len, a)) // 20, ", but %d with windows or last pictures" % len(other) if other else ""))
