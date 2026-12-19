#!/usr/bin/env python3
"""Pack the .sid files of a folder into one block for the flash (make tunes).

The firmware reads it in place at TUNES_OFFSET (src/sound/tunes.c), little endian:
  0  "SCTUNES1"
  8  u32 count
  12 u32 total length of the block
  16 count x { u32 offset from the block's start, u32 length, char file[24] }
  .. the files, each at a multiple of 4
The folder's subfolders too (tunes/random from make random-tunes), in path order.
Usage: pack_tunes.py <folder> <out.bin> [max bytes]
"""
import os
import struct
import sys

folder, out = sys.argv[1], sys.argv[2]
limit = int(sys.argv[3], 0) if len(sys.argv) > 3 else None
paths = sorted((os.path.relpath(os.path.join(d, f), folder) for d, _, fs in os.walk(folder) for f in fs
                if f.lower().endswith('.sid')), key=str.lower) if os.path.isdir(folder) else []
files = [open(os.path.join(folder, p), 'rb').read() for p in paths]
names = [os.path.basename(p) for p in paths]

head = 16 + 32 * len(names)
offsets, pos = [], head
for data in files:
    pos = (pos + 3) & ~3
    offsets.append(pos)
    pos += len(data)
total = (pos + 3) & ~3

block = bytearray(total)
block[0:16] = struct.pack('<8sII', b'SCTUNES1', len(names), total)
for i, (n, data, off) in enumerate(zip(names, files, offsets)):
    block[16 + 32 * i:16 + 32 * (i + 1)] = struct.pack('<II24s', off, len(data), n.encode('utf-8')[:23])
    block[off:off + len(data)] = data

if limit is not None and total > limit:
    sys.exit(f'pack_tunes: {total} bytes, more than the {limit} the flash has for tunes')
open(out, 'wb').write(block)
print(f'{len(names)} tune(s), {total} bytes: {", ".join(names) if names else "none (put .sid files in " + folder + ")"}')
