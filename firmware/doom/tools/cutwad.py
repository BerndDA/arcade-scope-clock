#!/usr/bin/env python3
"""The shareware WAD, smaller: cutwad.py doom1.wad out.bin [packed address pool pool_size | sounds]
Every lump keeps its number and name, but what the strokes never need loses its data: the floors' pictures, full-screen
pictures, the walls' pictures except those of switches, sampled sounds, music. The directory is laid out as Doom's own
lumpinfo_t on the Pico (28 bytes, names, position, size), with a hash table, so neither takes RAM.
Without the last arguments (sounds: with the sampled sounds and the music): for the lean engine on the Mac, which traces the sprites and switches (tools/pack.c). With
them, for the flash at address: tools/pack.c's sprites and switches as polylines instead of pictures, the levels' fixed
parts as the engine has them in memory (engine/lite.h, lite_level_t), pointing into lite_pool at pool; the sampled
sounds, and the songs, slimmer."""
import struct
import sys

d = open(sys.argv[1], "rb").read()
SOUNDS = sys.argv[3:] == ["sounds"]     # for the film on the Mac (test/film_host.c)
FLASH = len(sys.argv) > 4
packed = {}
if FLASH:
    base, pool, pool_size = (int(a, 0) for a in sys.argv[4:7])
    p = open(sys.argv[3], "rb").read()
    at = 0
    while at < len(p):
        kind, number, size = struct.unpack_from("<iii", p, at)
        packed[chr(kind), number] = p[at + 12:at + 12 + size]
        at += 12 + size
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



def slim(b):
    """A song without what engine/lite_music.c doesn't hear (the place, reverb ...), its volume in steps of 4: E1M8 has
    15,000 of them"""
    out, p, wait, last, at_last = bytearray(), struct.unpack_from("<H", b, 6)[0], 0, {}, None
    head = b[:6] + struct.pack("<H", 16) + b[8:16]

    def flush():            # the ticks since the last event kept, behind it
        nonlocal wait
        if not wait: return
        if at_last is None: out.extend(b"\x30\x00")           # none yet: a system event without effect
        out[at_last or 0] |= 128
        v = [wait & 127]
        while wait := wait >> 7: v.append(wait & 127 | 128)
        out.extend(reversed(v))
        wait = 0
    while True:
        e, a = b[p], p + 1
        kind, ch = e >> 4 & 7, e & 15
        size = {0: 1, 1: 2 if b[a:a + 1] >= b"\x80" else 1, 2: 1, 3: 1, 4: 2}.get(kind, 0)
        body = bytes(b[a:a + size])
        p = a + size
        keep = kind in (0, 1, 2, 6) or kind == 3 and body[0] in (10, 11) or kind == 4 and body[0] in (0, 3)
        if kind == 4 and body[0] == 3:
            v = body[1] // 4 * 4 if body[1] != 127 else 127
            keep, last[ch], body = last.get(ch) != v, v, bytes((3, v))
        if keep:
            flush()
            at_last = len(out)
            out.append(e & 127)
            out += body
        if kind == 6: return head + bytes(out)
        if e & 128:
            t = 0
            while True:
                t = t << 7 | b[p] & 127
                p += 1
                if not b[p - 1] & 128: break
            wait += t


def level(m, at):
    """lite_level_t and its parts, at address at"""
    v = struct.unpack("<%di" % (len(packed["L", m]) // 4), packed["L", m])
    nv, ns, nss, nn, nl, nsd, nse = v[:7]
    p = 7

    def take(n, each):
        nonlocal p
        r = [v[p + i * each:p + (i + 1) * each] for i in range(n)]
        p += n * each
        return r
    vertexes, segs, subsectors, nodes = take(nv, 2), take(ns, 8), take(nss, 3), take(nn, 14)
    first, link = v[p:p + nv + 1], v[p + nv + 1:p + nv + 1 + 2 * nl]
    p += nv + 1 + 2 * nl
    sectors = []
    for i in range(nse):
        n = v[p + 6]
        sectors.append((v[p:p + 6], v[p + 7:p + 7 + n]))
        p += 7 + n
    assert p == len(v)
    # the pool, in lite_level.c's order
    sector, side = lambda i: pool + 88 * i, lambda i: pool + 88 * nse + 20 * i
    line = lambda i: pool + 88 * nse + 20 * nsd + 64 * i
    need = 88 * nse + 20 * nsd + 64 * nl
    assert need <= pool_size, "E1M%d needs a pool of %d bytes, not %d" % (m, need, pool_size)
    head = 4 * 16
    body, where = b"", []

    def part(b):
        nonlocal body
        where.append(head + len(body))
        body += b + bytes(-len(b) % 4)
    part(b"".join(struct.pack("<2i", *x) for x in vertexes))
    corner = lambda i: at + where[0] + 8 * i
    part(b"".join(struct.pack("<IIiiIIII", corner(a), corner(b), off, ang, side(sd), line(li), sector(f), 0 if k < 0 else sector(k)) for a, b, off, ang, sd, li, f, k in segs))
    part(b"".join(struct.pack("<Ihh", sector(s), n, f) for s, n, f in subsectors))
    part(b"".join(struct.pack("<12i2H", *x) for x in nodes))
    part(struct.pack("<%dH" % len(first), *first))
    part(struct.pack("<%dH" % len(link), *link))
    lists, starts = b"", []
    for _, li in sectors:
        starts.append(len(lists))
        lists += struct.pack("<%dI" % len(li), *map(line, li))
    lists_at = at + head + len(body) + 32 * nse
    part(b"".join(struct.pack("<Ii6i", lists_at + a, len(li), *x) for a, (x, li) in zip(starts, sectors)) + lists)
    return struct.pack("<16I", 0x4c564c31, pool, nv, ns, nss, nn, nl, nsd, nse, *where) + body


def panels():
    t = {k[1]: b for k, b in packed.items() if k[0] == "P"}
    n = struct.unpack_from("<i", t1)[0]
    body, at = b"", []
    for i in range(n):
        at.append(4 * n + len(body) if i in t else 0)
        body += t.get(i, b"") + bytes(-len(t.get(i, b"")) % 4)
    return struct.pack("<%dI" % n, *at) + body


if FLASH: lumps.append(("PANELS", panels()))
n = len(lumps)
section, out, dropped = "", [], {}
for number, (name, b) in enumerate(lumps):
    if name.endswith("_START"): section = name[0]
    why = None
    if section == "F": why = "floors"
    elif section == "P" and (FLASH or name not in keep): why = "walls"
    elif not section and name[:2] == "DS" and not FLASH and not SOUNDS: why = "sampled sounds"
    elif not section and name[:2] == "DP": why = "the PC speaker's sounds"
    elif FLASH and name in ("VERTEXES", "SEGS", "SSECTORS", "NODES"): why = "levels"
    elif not section and name[:2] == "D_" and (not (FLASH or SOUNDS) or name == "D_INTROA"): why = "music"     # (INTROA: for other sound cards)
    elif not section and len(b) > 30000 and struct.unpack_from("<hh", b) == (320, 200): why = "full screens"
    if name in ("F_END", "P_END", "S_END"): section = ""
    if why:
        dropped[why] = dropped.get(why, 0) + len(b)
        b = b""
    if name[:2] == "D_" and b: b = slim(b)
    if FLASH and ("S", number) in packed: b = packed["S", number]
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
    if FLASH and name[:3] == "E1M": b = level(int(name[3]), base + pos)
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
