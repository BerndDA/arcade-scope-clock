#!/usr/bin/env python3
"""A test file for a USB stick on the SIDKick (src/stick; the clock: @stick SCOPE.BIN): stick.py FOLDER writes SCOPE.BIN there, 1 MB."""
import array
import os
import sys
import zlib

if len(sys.argv) != 2 or not os.path.isdir(sys.argv[1]): sys.exit("stick.py FOLDER, the stick's: /Volumes/NAME")
x, out = 2463534242, array.array("I")
for _ in range((1 << 20) // 4):
    x ^= x << 13 & 0xFFFFFFFF
    x ^= x >> 17
    x ^= x << 5 & 0xFFFFFFFF
    out.append(x)
path = os.path.join(sys.argv[1], "SCOPE.BIN")
with open(path, "wb") as f:
    f.write(out.tobytes())
    f.flush()
    os.fsync(f.fileno())
print(f"written: {path}, crc32 {zlib.crc32(out.tobytes()):08x}")
