#!/usr/bin/env python3
"""A song of our own for the .xm player: `xm_song.py OUT.xm OUT.xmc`: 12 channels, all effects, envelopes, loops forward and
to and fro, vibrato of the instrument; linear periods, or with `--amiga` the Amiga's"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "controller", "tools"))
import xm  # noqa: E402


def sample(data, kind=0, loop=0, wide=False, volume=64, fine=0, note=0):
    a = xm.Sample()
    a.data, a.wide, a.kind, a.loop, a.loop_len = data, wide, kind, loop, len(data) - loop if kind else 0
    a.volume, a.fine, a.pan, a.note = volume, fine, 128, note
    return a


def instrument(samples, points=(), sustain=0, loop=(0, 0), kind=0, vibrato=(0, 0, 0, 0), fade=0):
    i = xm.Instrument()
    i.samples, i.map = samples, bytes(k // 48 % len(samples) for k in range(96))
    env = b"".join(struct.pack("<HH", *p) for p in points).ljust(48, b"\0")
    i.rest = env + bytes(48) + bytes([len(points), 0, sustain, *loop, 0, 0, 0, kind, 0, *vibrato]) + struct.pack("<H", fade)
    i.rest = i.rest.ljust(112, b"\0")
    return i


CHANNELS, ROWS = 12, 96
s = xm.Song()
s.name, s.tracker = b"TWELVE CHANNELS".ljust(20), b"FastTracker v2.00   "
s.channels, s.restart, s.flags, s.speed, s.tempo = CHANNELS, 0, 0 if "--amiga" in sys.argv else 1, 6, 125
sine = [round(100 * math.sin(2 * math.pi * k / 32)) for k in range(32)]
saw = [k * 6 - 96 for k in range(33)]
ring = [round(25000 * math.sin(k * 0.11) * math.exp(-k / 6000)) for k in range(16000)]
s.instruments = [
    instrument([sample(sine, 1), sample(saw, 1, volume=40, fine=20)]),
    instrument([sample(ring, wide=True, fine=-30)]),
    instrument([sample(saw, 2, volume=50)], [(0, 64), (10, 30), (40, 20), (60, 0)], 1, kind=3, fade=600),
    instrument([sample(sine, 2, 8)], [(0, 10), (4, 64), (10, 20), (30, 0)], 0, (1, 2), 5, (0, 20, 8, 20), 1500),
    instrument([sample(sine, 1, note=12)], vibrato=(0, 0, 6, 30)),
    instrument([sample([v >> 8 for v in ring[:3000]], 2, 1100)]),       # long loops, for samples in 4 bits
    instrument([sample(ring[:5001], 1, 4100, wide=True)]),
]
A, B = [[[(0,) * 5] * CHANNELS for _ in range(ROWS)] for _ in range(2)]


def put(p, c, r, note=0, ins=0, vol=0, e=0, x=0):
    p[r][c] = (note, ins, vol, e, x)


def many(c, a, b, e=0, x=0, vol=0, each=False):
    """An effect over rows of A; its parameter in the first only, unless each"""
    for r in range(a, b):
        put(A, c, r, vol=vol, e=e, x=x if each or r == a else 0)


# arpeggio; slides; a glide; the note's end
put(A, 0, 0, 49, 1)
many(0, 4, 12, 0, 0x47, each=True)
put(A, 0, 16, 49, 1, e=1, x=4)
many(0, 17, 20, 1)
many(0, 24, 28, 2, 6)
put(A, 0, 32, 56, 1)
put(A, 0, 36, 61, 1, e=3, x=8)
many(0, 37, 46, 3)
put(A, 0, 48, 97)
# vibrato, tremolo, both slides
put(A, 1, 0, 53, 1)
many(1, 4, 14, 4, 0x46)
many(1, 14, 18, 6, 0x02)
put(A, 1, 20, 53, 1, e=7, x=0x4A)
many(1, 21, 30, 7)
put(A, 1, 32, 57, 1)
put(A, 1, 34, 53, e=3, x=10)
many(1, 35, 42, 5, 0x02)
# further on in the sample; again; late; cut; again with another volume
put(A, 2, 0, 49, 2)
put(A, 2, 8, 49, 2, e=9, x=8)
put(A, 2, 16, 52, 2, e=14, x=0x93)
put(A, 2, 20, 52, 2, e=14, x=0xD3)
put(A, 2, 24, 52, 2, e=14, x=0xC2)
put(A, 2, 28, 52, 2, 0x40, e=27, x=0x12)
many(2, 29, 34, 27)
# the envelope waits, then goes on; an instrument without a note
put(A, 3, 0, 49, 3)
put(A, 3, 16, 97)
put(A, 3, 32, 56, 3)
put(A, 3, 48, 0, 3)
put(A, 3, 56, 97)
# the envelope's loop; the instrument's vibrato
put(A, 4, 0, 61, 4)
put(A, 4, 40, 97)
put(A, 4, 52, 49, 4)
put(A, 5, 0, 49, 5)
put(A, 5, 20, 52)
put(A, 5, 30, 0, 5)
put(A, 5, 40, 56, 5, 0x30)
# the volume column: slides, fine ones, a glide
put(A, 6, 0, 37, 1, 0x20)
many(6, 4, 8, vol=0x72)
many(6, 8, 14, vol=0x61)
put(A, 6, 16, vol=0x94)
put(A, 6, 18, vol=0x82)
put(A, 6, 20, 44, vol=0xF4)
many(6, 21, 30, vol=0xF0)
# volume slides, fine ones, fine and extra fine pitch, a set volume, the note's end by an effect
put(A, 7, 0, 49, 1, 0x30)
for at, e, x in ((4, 10, 0x20), (8, 10, 0x04), (12, 14, 0xA5), (14, 14, 0xB3), (16, 14, 0x14), (18, 14, 0x24), (20, 33, 0x18), (22, 33, 0x28), (24, 12, 0x20)):
    put(A, 7, at, e=e, x=x)
put(A, 7, 30, 49, 1, e=20, x=3)
# tremor
put(A, 8, 0, 44, 1)
put(A, 8, 10, 44, 1, e=29, x=0x21)
many(8, 11, 20, 29)
# speed, tempo, a row that lasts, everyone's volume
for at, e, x in ((40, 15, 5), (44, 15, 140), (50, 14, 0xE2), (60, 16, 0x30)):
    put(A, 9, at, e=e, x=x)
many(9, 62, 66, 17, 0x10)
# a loop of rows; to row 8 of the next pattern
put(A, 10, 70, e=14, x=0x60)
put(A, 10, 71, 49, 5)
put(A, 10, 73, e=14, x=0x62)
put(A, 11, 80, e=13, x=0x08)
# the envelope's place; from here back to the start
put(B, 0, 8, 49, 1)
put(B, 5, 12, 56, 3, e=21, x=20)
put(B, 9, 8, e=16, x=0x40)
put(B, 7, 90, e=11, x=0)
for k in range(CHANNELS):
    put(B, k, 20 + 2 * k, 37 + 2 * k, 1 + k % len(s.instruments))
s.orders, s.patterns = [0, 1], [A, B]
f = xm.to_xm(s)
with open(sys.argv[1], "wb") as out:
    out.write(f)
with open(sys.argv[2], "wb") as out:
    out.write(xm.convert(f)[0])
