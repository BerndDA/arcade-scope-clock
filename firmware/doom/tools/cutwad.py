#!/usr/bin/env python3
"""The shareware WAD for the Pico's flash: cutwad.py doom1.wad out.bin
Every lump keeps its number and name, but what the strokes never need loses its data: the floors' pictures, full-screen
pictures, the walls' pictures except those of switches, sampled sounds, music. The directory is laid out as Doom's own
lumpinfo_t on the Pico (28 bytes, names, position, size), with a hash table, so neither takes RAM."""
import struct
import sys

d = open(sys.argv[1], "rb").read()
magic, n, at = struct.unpack_from("<4sii", d)
assert magic == b"IWAD"
lumps = []
for i in range(n):
    p, size, name = struct.unpack_from("<ii8s", d, at + 16 * i)
    lumps.append((name.rstrip(b"\0").decode(), d[p:p + size]))
data = dict(lumps)

# the switches' textures and the patches in them
pn = data["PNAMES"]
pnames = [pn[4 + 8 * i:12 + 8 * i].rstrip(b"\0").decode().upper() for i in range(struct.unpack_from("<i", pn)[0])]
t1 = data["TEXTURE1"]
keep = set()
for i in range(struct.unpack_from("<i", t1)[0]):
    o = struct.unpack_from("<i", t1, 4 + 4 * i)[0]
    name = t1[o:o + 8].rstrip(b"\0").decode()
    if name[:3] in ("SW1", "SW2"):
        for k in range(struct.unpack_from("<h", t1, o + 20)[0]):
            keep.add(pnames[struct.unpack_from("<h", t1, o + 22 + 10 * k + 4)[0]])

section, out, dropped = "", [], {}
for name, b in lumps:
    if name.endswith("_START"): section = name[0]
    why = None
    if section == "F": why = "floors"
    elif section == "P" and name not in keep: why = "walls"
    elif not section and name[:2] == "DS": why = "sampled sounds"
    elif not section and name[:2] == "D_": why = "music"
    elif not section and len(b) > 30000 and struct.unpack_from("<hh", b) == (320, 200): why = "full screens"
    if name in ("F_END", "P_END", "S_END"): section = ""
    if why:
        dropped[why] = dropped.get(why, 0) + len(b)
        b = b""
    out.append((name, b))


def fold(name):     # W_LumpNameHash
    h = 5381
    for c in name.upper().encode(): h = ((h << 5) ^ h ^ c) & 0xffffffff
    return h


BUCKETS = 1024
bucket, chain = [0xffff] * BUCKETS, [0xffff] * n
for i, (name, _) in enumerate(out):         # a later lump of the same name comes first, as in Doom
    h = fold(name) % BUCKETS
    chain[i], bucket[h] = bucket[h], i
HEAD = 32
hash_at = HEAD + 28 * n
chain_at = hash_at + 2 * BUCKETS
pos = (chain_at + 2 * n + 3) & ~3
directory, body, seen = b"", b"", {}
for name, b in out:
    if b in seen: p = seen[b]
    else:
        p = seen[b] = pos
        body += b + bytes(-len(b) % 4)
        pos += len(b) + -len(b) % 4
    directory += struct.pack("<8sIiiII", name.encode(), 0, p, len(b), 0, 0)
head = b"DOOMCUT1" + struct.pack("<6I", n, BUCKETS, HEAD, hash_at, chain_at, pos)
f = head + directory + struct.pack("<%dH" % BUCKETS, *bucket) + struct.pack("<%dH" % n, *chain)
f += bytes(-len(f) % 4) + body
assert len(f) == pos
open(sys.argv[2], "wb").write(f)
print("%s: %d of %d bytes; without %s" % (sys.argv[2], len(f), len(d), ", ".join("%s (%d)" % x for x in dropped.items())))
