#!/usr/bin/env python3
"""The best times as src/saves.c keeps them, 16 KB from 0x103F8000 on: times.py FILE [SRAM]: the newest save's number, its
2 KB to SRAM; an error if there is none"""
import struct
import sys

data, best = open(sys.argv[1], "rb").read(), None
for at in range(0, len(data) - 2059, 4096):
    magic, number = struct.unpack_from("<II", data, at)
    h = 2166136261
    for b in data[at:at + 2056]: h = (h ^ b) * 16777619 & 0xFFFFFFFF
    if magic == 0x54524B53 and h == struct.unpack_from("<I", data, at + 2056)[0] and (best is None or number > best[0]): best = number, at
if best is None: sys.exit(1)
print(f"best times: save {best[0]}")
if len(sys.argv) > 2: open(sys.argv[2], "wb").write(data[best[1] + 8:best[1] + 2056])
