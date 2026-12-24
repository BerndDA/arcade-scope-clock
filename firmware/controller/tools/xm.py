#!/usr/bin/env python3
"""FastTracker 2's songs (.xm) made small for the clock, for MOD TUNES: only what is heard stays.

    xm.py FILE.xm ...            how large each gets, and whether the clock has room for it
    --out DIR                    writes them there as .xmc, the format below
    --xm DIR                     writes them there as .xm again, with 16 bits left, to compare them with the original
                                 (../test/xm_same.c)

What goes, without a difference to be heard: patterns and rows the song never comes to, samples and instruments it never
plays, of a sample what lies behind its loop or later than any note lasts. The song is played through for that, its notes
and times only. Then 16-bit samples become 8-bit ones (the clock's output has 8), and the patterns are packed.
If it is still too large, samples get 4 bits (ADPCM), first those that lose least by it, until the song fits.

The format, little-endian. "XMC2", then u16: channels, orders, restart, tracks, instruments, samples, flags (1: linear
periods), speed, tempo, the number of sounding instruments, of envelopes; the length in ms (u32); the title (20). The orders: a pattern's number each (u8). u16 the number of patterns, their rows
(u16 each) and their tracks (u16 for each channel). For each track its place behind the first (u16); for each instrument which of the
sounding ones it is (u8, 255: none), then those, 112 bytes each (its map of 96 notes to samples, 255: none; 16 bytes as in
the .xm: how many points and so on, vibrato, fadeout, but the tenth is its volume envelope's number), the envelopes, 48
bytes each; for each sample its place, length, loop, loop length (u32),
volume, finetune, type (bits 0-1: the loop, 1 forward, 2 to and fro; 4: in 4 bits), panning, note (u8); the tracks; the samples.
A track is one channel of a pattern: 1 to 127: so many empty rows; else 0x80 | what follows (1 note, 2 instrument, 4 volume,
8 effect, 16 its parameter) | 32 * (so many more rows with the same, 0 to 3), and that. The same track is there once.
A sample in 4 bits is ADPCM, IMA's but for the rounding (a step * (2 * half + 1) / 8), in blocks of 256 values, 131 bytes: the first value (i16), the step's index (u8), then the
other 255, the low half of a byte first. The last block is as long as it has to be. 8 bits of the 16 are played.
"""
import argparse
import math
import os
import struct
import sys

ROOM = 162 * 1024           # MOD_ROOM in src/scenes/mod_tunes.c
BLOCK = 256
STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173,
         190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
         2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
         18500, 20350, 22385, 24623, 27086, 29794, 32767]
NEXT = (-1, -1, -1, -1, 2, 4, 6, 8)


class Failed(Exception):
    pass


class Sample:
    """data: a list of values, 8 or 16 bits; four: the same in 4 bits, if it goes into the file so"""
    four = None


class Instrument:
    samples, map, rest = (), bytes(96), bytes(112)


class Song:
    pass


def undelta(raw, wide):
    out, v = [], 0
    if wide:
        for d in struct.unpack(f"<{len(raw) // 2}h", raw[:len(raw) & ~1]):
            v = (v + d + 0x8000 & 0xFFFF) - 0x8000
            out.append(v)
    else:
        for d in raw:
            v = (v + d + 0x80 & 0xFF) - 0x80
            out.append(v)
    return out


def read(f):
    if f[:17] != b"Extended Module: " or len(f) < 336:
        raise Failed("not an .xm file")
    s = Song()
    s.name, s.tracker = f[17:37], f[38:58]
    version, head, n, s.restart, s.channels, patterns, instruments, s.flags, s.speed, s.tempo = struct.unpack_from("<HIHHHHHHHH", f, 58)
    if version != 0x104:
        raise Failed(f"version {version:x}, only 104")
    if not 1 <= s.channels <= 32 or not 1 <= n <= 256 or not s.speed or s.tempo < 32:
        raise Failed("a damaged header")
    s.orders = list(f[80:80 + n])
    if s.restart >= n:
        s.restart = 0
    at = 60 + head
    s.patterns = []
    try:
        for _ in range(patterns):
            size, _, rows, packed = struct.unpack_from("<IBHH", f, at)
            if not 1 <= rows <= 256:
                raise Failed("a pattern with no rows, or too many")
            p = f[at + size:at + size + packed]
            at += size + packed
            k, cells = 0, []
            for _ in range(rows):
                row = []
                for _ in range(s.channels):
                    c = [0] * 5
                    if packed:
                        what = 0x1F
                        if p[k] & 0x80:
                            what = p[k]
                            k += 1
                        for i in range(5):
                            if what >> i & 1:
                                c[i] = p[k]
                                k += 1
                    row.append(tuple(c))
                cells.append(row)
            s.patterns.append(cells)
        while len(s.patterns) <= max(s.orders):         # one that isn't there is 64 empty rows
            s.patterns.append([[(0,) * 5] * s.channels for _ in range(64)])
        s.instruments = []
        for _ in range(instruments):
            size, samples = struct.unpack_from("<I23xH", f, at)
            i = Instrument()
            s.instruments.append(i)
            if not samples:
                at += size
                continue
            i.map = f[at + 33:at + 129]
            i.rest = f[at + 129:at + 241]
            each = struct.unpack_from("<I", f, at + 29)[0]
            at += size
            heads = []
            for _ in range(samples):
                heads.append(struct.unpack_from("<IIIBbBBbB", f, at))
                at += each
            i.samples = []
            for size, loop, loop_len, vol, fine, kind, pan, note, packing in heads:
                if packing == 0xAD:
                    raise Failed("samples as ADPCM")
                a = Sample()
                a.wide = bool(kind & 16)
                a.data = undelta(f[at:at + size], a.wide)
                at += size
                a.loop, a.loop_len = loop >> a.wide, loop_len >> a.wide
                a.kind = kind & 3 if a.loop_len and a.loop < len(a.data) else 0
                if a.kind:
                    a.loop_len = min(a.loop_len, len(a.data) - a.loop)
                else:
                    a.loop = a.loop_len = 0
                a.volume, a.fine, a.pan, a.note = vol, fine, pan, note
                i.samples.append(a)
    except (struct.error, IndexError):
        raise Failed("the file is cut off or damaged")
    return s


def walk(s):
    """Through the song twice, as it goes on after its end. {(pattern, row)} it comes to; {id(sample): so many values of it
    are heard at most}; the most channels with a sample at a time isn't told: that depends on the envelopes"""
    came, reach = set(), {}
    order = row = 0
    speed, tempo = s.speed, s.tempo
    chans = [dict(ins=0, note=0, now=None, off=0, loop=0, loops=0) for _ in range(s.channels)]
    been, passes, steps, time = set(), 0, 0, 0.0

    def over(c):
        if c["now"]:
            a, start, rate, t, sure = c["now"]
            need = len(a.data) if not sure else min(len(a.data), int(start + rate * (t + 0.1)) + 32)
            reach[id(a)] = max(reach.get(id(a), 0), need)
        c["now"] = None

    while True:
        steps += 1
        if steps > 200000:
            raise Failed("it never ends")
        if (order, row) in been:
            passes += 1                 # what still sounds then goes on as it did into the second time
            been = set()
            if passes == 2:
                break
            s.length = time
        been.add((order, row))
        cells = s.patterns[s.orders[order]]
        came.add((s.orders[order], row))
        jump = brk = back = None
        hold = 0
        for c, (note, ins, vol, e, x) in zip(chans, cells[row]):
            if ins:
                c["ins"] = ins
            if 1 <= note <= 96:
                c["note"] = note
            slide = e in (3, 5) or vol >> 4 == 15
            i = s.instruments[c["ins"] - 1] if 1 <= c["ins"] <= len(s.instruments) else None
            a = None
            if i and i.samples and c["note"] and (ins or 1 <= note <= 96):
                k = i.map[c["note"] - 1]
                if k < len(i.samples):
                    a = i.samples[k]
                    reach.setdefault(id(a), 0)      # at least its volume counts
            if e == 9 and x:
                c["off"] = x
            if 1 <= note <= 96 and not slide:
                over(c)
                if a:
                    rate = 8363 * 2 ** ((note - 1 + a.note - 48) / 12 + a.fine / 1536) * 1.2         # vibrato, and to be sure
                    c["now"] = [a, c["off"] * 256 if e == 9 else 0, rate, 0.0, True]
            elif (ins or slide and note) and c["now"]:      # who knows whether it starts anew, or with which sample
                c["now"][4] = False
                if a:
                    reach[id(a)] = len(a.data)
            if c["now"]:
                if e == 0 and x:
                    c["now"][2] = max(c["now"][2], c["now"][2] * 2 ** (max(x >> 4, x & 15) / 12))
                if slide or e in (1, 33) or e == 14 and x >> 4 in (1, 5):
                    c["now"][4] = False
            if e == 11:
                jump = x
            elif e == 13:
                brk = (x >> 4) * 10 + (x & 15)
            elif e == 15 and x:
                if x < 32:
                    speed = x
                else:
                    tempo = x
            elif e == 14 and x >> 4 == 14:
                hold = x & 15
            elif e == 14 and x >> 4 == 6:
                if not x & 15:
                    c["loop"] = row
                else:
                    c["loops"] = c["loops"] - 1 if c["loops"] else x & 15
                    if c["loops"]:
                        back = c["loop"]
        lasts = speed * (1 + hold) * 2.5 / tempo
        time += lasts
        for c in chans:
            if c["now"]:
                c["now"][3] += lasts
        if back is not None:
            for r in range(back, row + 1):
                been.discard((order, r))
            row = back
            continue
        if jump is None and brk is None and row + 1 < len(cells):
            row += 1
            continue
        row = brk or 0
        order = jump if jump is not None else order + 1
        if order >= len(s.orders):
            order = s.restart
        if row >= len(s.patterns[s.orders[order]]):
            row = 0
        for c in chans:
            c["loop"] = 0
    return came, reach


def reduce(s):
    """Only what is heard"""
    came, reach = walk(s)
    empty = [(0,) * 5] * s.channels
    number, patterns = {}, []
    for o in s.orders:
        if o in number or not any((o, r) in came for r in range(len(s.patterns[o]))):
            continue
        number[o] = len(patterns)
        patterns.append([row if (o, r) in came else empty for r, row in enumerate(s.patterns[o])])
    s.orders = [number.get(o, 0) for o in s.orders]
    s.patterns = patterns
    for i in s.instruments:
        kept, new = [], {}
        for k, a in enumerate(i.samples):
            if id(a) not in reach:
                continue
            new[k] = len(kept)
            kept.append(a)
            need = reach[id(a)]
            if a.kind and need >= a.loop + a.loop_len:
                a.data = a.data[:a.loop + a.loop_len]
            elif need < len(a.data):
                a.data = a.data[:need]
                a.kind = a.loop = a.loop_len = 0
        i.map = bytes(new.get(k, 255) for k in i.map)
        i.samples = kept
        if not kept:
            i.map, i.rest = bytes([255]) * 96, bytes(112)
    while len(s.instruments) > 1 and not s.instruments[-1].samples:
        s.instruments.pop()


def to_xm(s):
    """Again an .xm file"""
    f = bytearray(b"Extended Module: " + s.name + b"\x1a" + s.tracker)
    f += struct.pack("<HIHHHHHHHH", 0x104, 276, len(s.orders), s.restart, s.channels, len(s.patterns), len(s.instruments), s.flags, s.speed, s.tempo)
    f += bytes(s.orders).ljust(256, b"\0")
    for p in s.patterns:
        raw = b"".join(bytes([0x80 | sum(1 << i for i in range(5) if c[i])]) + bytes(v for v in c if v) for row in p for c in row)
        f += struct.pack("<IBHH", 9, 0, len(p), len(raw)) + raw
    for i in s.instruments:
        if not i.samples:
            f += struct.pack("<I22xBH", 29, 0, 0)
            continue
        f += struct.pack("<I22xBHI", 263, 0, len(i.samples), 40) + bytes(k if k != 255 else len(i.samples) for k in i.map) + i.rest + bytes(22)
        datas = []
        for a in i.samples:
            was, raw = 0, bytearray()
            for v in a.data:
                raw += struct.pack("<H", v - was & 0xFFFF) if a.wide else bytes([v - was & 0xFF])
                was = v
            datas.append(raw)
            f += struct.pack("<IIIBbBBbB22x", len(raw), a.loop << a.wide, a.loop_len << a.wide, a.volume, a.fine, a.kind | a.wide << 4, a.pan, a.note, 0)
        for raw in datas:
            f += raw
    return bytes(f)


def pack_track(cells):
    out, k = bytearray(), 0
    while k < len(cells):
        n = 1
        while k + n < len(cells) and cells[k + n] == cells[k]:
            n += 1
        c = cells[k]
        if not any(c):
            n = min(n, 127)
            out.append(n)
        else:
            n = min(n, 4)
            out.append(0x80 | sum(1 << i for i in range(5) if c[i]) | (n - 1) << 5)
            out += bytes(v for v in c if v)
        k += n
    return bytes(out)


def narrow(a):
    """16 bits to 8"""
    return [min(127, (v + 128) >> 8) for v in a.data] if a.wide else a.data


def code(values, index):
    """values after the first one, in 4 bits: (the halves, the sum of the errors' squares, the step's index then)"""
    p, out, wrong = values[0], [], 0
    for v in values[1:]:
        step, d = STEPS[index], v - p
        n = min(7, 4 * abs(d) // step)
        q = step * (2 * n + 1) >> 3
        p = max(-32768, p - q) if d < 0 else min(32767, p + q)
        index = max(0, min(88, index + NEXT[n]))
        wrong += (v - p) ** 2
        out.append(n | 8 if d < 0 else n)
    return out, wrong, index


def four_bits(a):
    """(the sample in 4 bits, how far its noise lies below it in dB)"""
    d = a.data if a.wide else [v * 256 for v in a.data]
    out, wrong, index = bytearray(), 1, 0
    for at in range(0, len(d), BLOCK):
        b = d[at:at + BLOCK]
        first = min([index, *range(0, 89, 8)], key=lambda i: code(b[:33], i)[1])
        halves, e, index = code(b, first)
        wrong += e
        out += struct.pack("<hB", b[0], first) + bytes(x | y << 4 for x, y in zip(halves[::2], halves[1::2] + [0]))
    return bytes(out), 10 * math.log10((sum(v * v for v in d) + 1) / wrong)


def from_four(raw, n):
    """n values again, as the player has them: 8 bits"""
    out = []
    for at in range(0, n, BLOCK):
        k = at // BLOCK * (BLOCK // 2 + 3)
        p, index = struct.unpack_from("<hB", raw, k)
        out.append(p)
        for i in range(min(BLOCK, n - at) - 1):
            h, step = raw[k + 3 + i // 2] >> 4 * (i & 1) & 15, STEPS[index]
            q = step * (2 * (h & 7) + 1) >> 3
            p = max(-32768, p - q) if h & 8 else min(32767, p + q)
            index = max(0, min(88, index + NEXT[h & 7]))
            out.append(p)
    return [min(127, (v + 128) >> 8) for v in out]


def squeeze(s, size, room):
    """Samples in 4 bits until the song fits: how many (all, if it doesn't even then)"""
    same = {}
    for i in s.instruments:
        for a in i.samples:
            if len(a.data) >= 2 * BLOCK:
                same.setdefault(bytes(v & 255 for v in narrow(a)), []).append(a)
    ways = sorted(((*four_bits(its[0]), len(raw), its) for raw, its in same.items()), key=lambda w: -w[1])
    done = 0
    for four, _, was, its in ways:
        if size <= room:
            break
        size -= was - len(four)
        done += 1
        for a in its:
            a.four = four
    return done


def pack(s):
    """(the file, bytes of it that are samples)"""
    tracks, numbers, table = {}, [], bytearray()
    for p in s.patterns:
        for c in range(s.channels):
            t = pack_track([row[c] for row in p])
            numbers.append(tracks.setdefault(t, len(tracks)))
    samples, datas, instruments, which = bytearray(), bytearray(), [], bytearray()
    envelopes = []
    count, there = 0, {}
    for i in s.instruments:
        if not i.samples:
            which.append(255)
            continue
        which.append(len(instruments))
        points, more = i.rest[:48], bytearray(i.rest[96:112])
        more[9] = 255
        if more[8] & 1 and more[0]:
            if points not in envelopes:
                envelopes.append(points)
            more[9] = envelopes.index(points)
        instruments.append(bytes(k if k == 255 else k + count for k in i.map) + more)
        count += len(i.samples)
    if count > 255:
        raise Failed("more than 255 samples")
    head = struct.pack("<4s11HI", b"XMC2", s.channels, len(s.orders), s.restart, len(tracks), len(s.instruments), count, s.flags & 1, s.speed, s.tempo, len(instruments), len(envelopes), round(s.length * 1000)) + s.name
    head += bytes(s.orders) + struct.pack(f"<H{len(s.patterns)}H{len(numbers)}H", len(s.patterns), *(len(p) for p in s.patterns), *numbers)
    body, instruments = b"".join(tracks), bytes(which) + b"".join(instruments) + b"".join(envelopes)
    if len(body) > 0xFFFF:
        raise Failed("too many notes")
    first = len(head) + 2 * len(tracks) + len(instruments) + 21 * count
    at = 0
    for t in tracks:
        table += struct.pack("<H", at)
        at += len(t)
    at += first
    for i in s.instruments:
        for a in i.samples:
            raw = a.four or bytes(v & 255 for v in narrow(a))
            if raw not in there:                        # the same sample in two instruments
                there[raw] = at + len(datas)
                datas += raw
            samples += struct.pack("<IIIIBbBBb", there[raw], len(a.data), a.loop, a.loop_len, a.volume, a.fine, a.kind | (4 if a.four else 0), a.pan, a.note)
    return head + bytes(table) + instruments + bytes(samples) + body + bytes(datas), len(datas)


def unpack(f):
    """What the player will read, to check it: (orders, patterns, samples)"""
    tag, channels, orders, _, tracks, instruments, samples, _, _, _, sounding, envelopes, _ = struct.unpack_from("<4s11HI", f)
    at = 50
    order = list(f[at:at + orders])
    at += orders
    n = struct.unpack_from("<H", f, at)[0]
    rows = struct.unpack_from(f"<{n}H", f, at + 2)
    numbers = struct.unpack_from(f"<{n * channels}H", f, at + 2 + 2 * n)
    at += 2 + 2 * n + 2 * n * channels
    place = struct.unpack_from(f"<{tracks}H", f, at)
    at += 2 * tracks + instruments + 112 * sounding + 48 * envelopes
    body = at + 21 * samples
    patterns = []
    for p in range(n):
        cols = []
        for c in range(channels):
            k, cells = body + place[numbers[p * channels + c]], []
            while len(cells) < rows[p]:
                w = f[k]
                k += 1
                if w < 0x80:
                    cells += [(0,) * 5] * w
                    continue
                v = []
                for i in range(5):
                    v.append(f[k] if w >> i & 1 else 0)
                    k += w >> i & 1
                cells += [tuple(v)] * ((w >> 5 & 3) + 1)
            cols.append(cells)
        patterns.append([list(r) for r in zip(*cols)])
    out = []
    for i in range(samples):
        a = struct.unpack_from("<IIIIBbBBb", f, at + 21 * i)
        data = bytes(v & 255 for v in from_four(f[a[0]:], a[1])) if a[6] & 4 else f[a[0]:a[0] + a[1]]
        out.append((data, *a[2:]))
    return order, patterns, out


def convert(f, room=ROOM):
    """An .xm file's bytes: (packed, bytes of samples in it, the reduced song); .fours of it: how many samples have 4 bits"""
    s = read(f)
    reduce(s)
    out, samples = pack(s)
    s.fours = 0
    if len(out) > room:
        s.fours = squeeze(s, len(out), room)
        out, samples = pack(s)
    want = [(bytes(v & 255 for v in (from_four(a.four, len(a.data)) if a.four else narrow(a))), a.loop, a.loop_len, a.volume, a.fine,
             a.kind | (4 if a.four else 0), a.pan, a.note) for i in s.instruments for a in i.samples]
    if unpack(out) != (s.orders, s.patterns, want):
        raise Failed("a mistake in this program: packed and unpacked it is another")
    return out, samples, s


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("files", nargs="+")
    p.add_argument("--out")
    p.add_argument("--xm")
    a = p.parse_args()
    print(f"{'KB:':>5} {'before':>6} {'after':>6} {'notes':>6} {'samples':>7}  (samples before)")
    for path in a.files:
        with open(path, "rb") as f:
            raw = f.read()
        name = os.path.splitext(os.path.basename(path))[0]
        try:
            before = sum(len(x.data) << x.wide for i in read(raw).instruments for x in i.samples)
            out, samples, s = convert(raw)
        except Failed as e:
            print(f"{name}: {e}")
            continue
        fits = ("fits" if len(out) <= ROOM else "no") + (f", {s.fours} samples in 4 bits" if s.fours else "")
        print(f"{'':5} {len(raw) / 1024:6.0f} {len(out) / 1024:6.0f} {(len(out) - samples) / 1024:6.0f} {samples / 1024:7.0f}  ({before / 1024:.0f}) {s.channels:2} ch  {name}: {fits}")
        for folder, data, ext in ((a.out, out, ".xmc"), (a.xm, a.xm and to_xm(s), ".xm")):
            if folder:
                os.makedirs(folder, exist_ok=True)
                with open(os.path.join(folder, name + ext), "wb") as f:
                    f.write(data)


if __name__ == "__main__":
    sys.exit(main())
