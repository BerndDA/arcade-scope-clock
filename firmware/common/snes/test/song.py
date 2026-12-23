#!/usr/bin/env python3
"""A small song of our own as an .spc file, `song.py OUT.spc`: a program that strikes a note, waits until the sound chip
says that its sample came to the end (ENDX), and goes on to the next pitch: if the answer is wrong, it plays at a
wrong pace (test/stune.c)."""
import math
import struct
import sys

ram, dsp = bytearray(65536), bytearray(128)
at = 0x2000             # the sample: 60 blocks of a sine wave, no loop
for b in range(60):
    ram[at] = 0xB0 | (b == 59)
    for k in range(8):
        hi, lo = (int(6 * math.sin(2 * math.pi * (2 * k + j) / 16)) & 15 for j in (0, 1))
        ram[at + 1 + k] = hi << 4 | lo
    at += 9
ram[0x1000:0x1004] = struct.pack("<HH", 0x2000, 0x2000)
ram[0x600:0x608] = bytes([4, 5, 6, 8, 10, 8, 6, 5])     # pitches
c = []


def reg(r, v):
    c.extend([0x8F, r, 0xF2, 0x8F, v, 0xF3])            # mov $F2,#r; mov $F3,#v


for r, v in ((0x6C, 0x20), (0x0C, 100), (0x1C, 100), (0x5D, 0x10), (0x04, 0), (0x05, 0), (0x07, 0x7F), (0x00, 80), (0x01, 80), (0x5C, 0), (0x02, 0)):
    reg(r, v)
c += [0xCD, 0]                                          # mov x,#0
again = 0x400 + len(c)
c += [0x8F, 0x03, 0xF2, 0xF5, 0x00, 0x06, 0xC4, 0xF3]   # its pitch: mov a,$600+x
reg(0x4C, 1)
reg(0x7C, 0)
wait = len(c)
c += [0x8F, 0x7C, 0xF2, 0xE4, 0xF3, 0x28, 0x01, 0xF0, 0]        # until ENDX has bit 0
c[-1] = wait - len(c) & 255
c += [0x3D, 0xC8, 8, 0xD0, 2, 0xCD, 0, 0x5F, again & 255, again >> 8]   # x = (x + 1) % 8
ram[0x400:0x400 + len(c)] = bytes(c)
dsp[0x6C] = 0xE0
f = bytearray(b"SNES-SPC700 Sound File Data v0.30\x1a\x1a\x1a\x1e".ljust(256, b"\0"))
f[0x25:0x2C] = bytes([0, 4, 0, 0, 0, 0, 0xEF])
for p, t in ((0x2E, b"asks ENDX"), (0x4E, b"test"), (0xA9, b"030"), (0xAC, b"10000"), (0xB1, b"nobody")):
    f[p:p + len(t)] = t
open(sys.argv[1], "wb").write(f + ram + dsp + bytes(128))
