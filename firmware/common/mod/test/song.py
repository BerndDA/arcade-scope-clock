#!/usr/bin/env python3
"""A song of our own as a .mod file, `song.py OUT.mod [CHANNELS]`: a bass, chords, a tune and drums, each pattern with other
effects, so the test (mod_test.c, against.c) has all of them."""
import math
import random
import struct
import sys

random.seed(1)
CH = int(sys.argv[2]) if len(sys.argv) > 2 else 4
NAMES = ("C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-")
PERIODS = [856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453, 428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
           214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113]


def period(n):
    return PERIODS[NAMES.index(n[:2]) + 12 * (int(n[2]) - 1)]


def wave(n, f):
    return bytes(int(max(-128, min(127, f(i)))) & 255 for i in range(n))


# name, data, loop, loop length (bytes), volume, finetune
SAMPLES = [
    ("bass", wave(2048, lambda i: 100 * math.exp(-i / 1500) * (1 if i % 64 < 24 else -1)), 1920, 128, 56, 0),
    ("lead", wave(1024, lambda i: 60 * math.sin(i * math.tau / 32) + 40 * math.sin(i * math.tau / 16 + 1)), 512, 512, 48, 1),
    ("pluck", wave(6000, lambda i: 110 * math.exp(-i / 1200) * math.sin(i * math.tau / 32 + 2 * math.exp(-i / 500) * math.sin(i * math.tau / 16))), 0, 2, 50, -2),
    ("snare", wave(3000, lambda i: random.uniform(-120, 120) * math.exp(-i / 700)), 0, 2, 44, 0),
    ("kick", wave(3000, lambda i: 125 * math.exp(-i / 900) * math.sin(60 * math.exp(-i / 500))), 0, 2, 64, 0),
]
patterns = []


def pattern(*cells):
    p = [[(0, 0, 0, 0)] * CH for _ in range(64)]
    for row, c, note, sample, e, x in cells:
        p[row][c % CH] = (period(note) if note else 0, sample, e, x)
    patterns.append(p)


def beat(extra):
    c = []
    for r in range(0, 64, 8):
        c.append((r, 0, ("C-1", "C-1", "G#1", "A#1")[r // 16], 1, 0, 0))
        c.append((r + 4, 0, ("C-2", "C-1", "G#1", "A#1")[r // 16], 1, 0, 0))
        c.append((r, 3, "C-2", 5, 0, 0))
        c.append((r + 4, 3, "C-2", 4, 0, 0))
    return c + extra


pattern(*beat([(r, 1, n, 2, 0, x) for r, n, x in ((0, "C-2", 0x37), (16, "C-2", 0x47), (32, "G#1", 0x47), (48, "A#1", 0x47))]
              + [(r, 2, n, 3, 0xF if r == 1 else 0, 0) for r, n in ((2, "G-2"), (6, "D#2"), (10, "F-2"), (14, "G-2"), (18, "A-2"))]))
pattern(*beat([(0, 1, "C-2", 2, 4, 0x46), *((r, 1, None, 0, 4, 0) for r in range(1, 8)), (8, 1, "G-2", 0, 3, 0x08), *((r, 1, None, 0, 3, 0) for r in range(9, 16)),
               (16, 1, "D#2", 2, 1, 2), (17, 1, None, 0, 1, 3), (18, 1, None, 0, 2, 4), (20, 1, None, 0, 0xA, 0x02), (21, 1, None, 0, 6, 0x10),
               (24, 1, "C-3", 2, 5, 0x01), (28, 1, None, 0, 5, 0x20), (32, 1, "F-2", 2, 7, 0x48), *((r, 1, None, 0, 7, 0) for r in range(33, 40)),
               (40, 2, "C-2", 3, 9, 4), (44, 2, "C-2", 3, 9, 0), (48, 2, "C-3", 3, 0xC, 0x20), (52, 2, "C-3", 3, 0xE, 0x93), (56, 2, "C-3", 3, 0xE, 0xC2), (60, 2, "G-2", 3, 0xE, 0xD3)]))
pattern(*beat([(0, 1, "C-2", 2, 0xE, 0x14), (2, 1, None, 0, 0xE, 0x28), (4, 1, None, 0, 0xE, 0xA4), (6, 1, None, 0, 0xE, 0xB8), (8, 1, "D-2", 2, 0xE, 0x53),
               (12, 2, "C-2", 3, 0xE, 0x60), (15, 2, "E-2", 3, 0xE, 0x62), (20, 2, "G-2", 3, 0xE, 0xE2), (24, 2, "C-3", 3, 0xF, 4), (28, 2, None, 0, 0xF, 140),
               (30, 1, "F-2", 2, 0xE, 0x41), (31, 1, None, 0, 4, 0x64), (32, 1, None, 0, 4, 0), (40, 2, "C-2", 3, 0xD, 0x16)]))
pattern((16, 0, "C-2", 1, 0, 0), (20, 1, "G-2", 2, 0, 0), (24, 2, "C-3", 3, 0, 0), (28, 3, "C-2", 5, 0xF, 6), (30, 3, None, 0, 0xF, 125),
        (32, 1, None, 1, 0, 0), (40, 1, None, 0, 0xC, 0), (63, 0, "C-1", 1, 0, 0))
orders = [0, 1, 0, 2, 3]

f = bytearray(b"song of our own".ljust(20, b"\0"))
for i in range(31):
    name, data, loop, loop_len, vol, fine = SAMPLES[i] if i < len(SAMPLES) else ("", b"", 0, 2, 0, 0)
    f += name.encode().ljust(22, b"\0") + struct.pack(">HBBHH", len(data) // 2, fine & 15, vol, loop // 2, loop_len // 2)
f += bytes([len(orders), 127]) + bytes(orders).ljust(128, b"\0") + (b"M.K." if CH == 4 else b"%dCHN" % CH)
for p in patterns:
    for row in p:
        for per, sample, e, x in row:
            f += bytes([sample & 0xF0 | per >> 8, per & 255, (sample & 15) << 4 | e, x])
for s in SAMPLES:
    f += s[1]
open(sys.argv[1], "wb").write(f)
