#!/usr/bin/env python3
"""FastTracker 2's songs (.xm) made small for the clock, for MOD TUNES: only what is heard stays.

    xm.py FILE.xm ...            how large each gets, and whether the clock has room for it
    --out DIR                    writes them there as .xmc, the format below
    --xm DIR                     writes them there as .xm again, with 16 bits left, to compare them with the original
                                 (../test/xm_same.c)

What goes, without a difference to be heard: patterns and rows the song never comes to, samples and instruments it never
plays, of a sample what lies behind its loop or later than any note lasts. The song is played through for that, its notes
and times only. Then 16-bit samples become 8-bit ones (the clock's output has 8), and the patterns are packed.

The format, little-endian. "XMC1", then u16: channels, orders, restart, tracks, instruments, samples, flags (1: linear
periods), speed, tempo; the length in ms (u32); the title (20). The orders: a pattern's number each (u8). u16 the number of patterns, their rows
(u16 each) and their tracks (u16 for each channel). For each track its place (u32), then the instruments (its map of 96
notes to samples, 255: none; both envelopes; vibrato; fadeout), for each sample its place, length, loop, loop length (u32),
volume, finetune, type (bits 0-1: the loop, 1 forward, 2 to and fro), panning, note (u8); the tracks; the samples.
A track is one channel of a pattern: 1 to 127: so many empty rows; else 0x80 | what follows (1 note, 2 instrument, 4 volume,
8 effect, 16 its parameter) | 32 * (so many more rows with the same, 0 to 3), and that. The same track is there once.
"""
import argparse
import os
import struct
import sys

ROOM = 162 * 1024           # MOD_ROOM in src/scenes/mod_tunes.c
SIDKICK = 400 * 1024


class Failed(Exception):
    pass


class Sample:
    """data: a list of values, 8 or 16 bits"""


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


def pack(s):
    """(the file, bytes of it that are samples)"""
    tracks, numbers, table = {}, [], bytearray()
    for p in s.patterns:
        for c in range(s.channels):
            t = pack_track([row[c] for row in p])
            numbers.append(tracks.setdefault(t, len(tracks)))
    samples, datas, instruments = bytearray(), bytearray(), bytearray()
    count, there = 0, {}
    for i in s.instruments:
        instruments += bytes(k if k == 255 else k + count for k in i.map) + i.rest
        count += len(i.samples)
    if count > 255:
        raise Failed("more than 255 samples")
    head = struct.pack("<4s9HI", b"XMC1", s.channels, len(s.orders), s.restart, len(tracks), len(s.instruments), count, s.flags & 1, s.speed, s.tempo, round(s.length * 1000)) + s.name
    head += bytes(s.orders) + struct.pack(f"<H{len(s.patterns)}H{len(numbers)}H", len(s.patterns), *(len(p) for p in s.patterns), *numbers)
    body = b"".join(tracks)
    first = len(head) + 4 * len(tracks) + len(instruments) + 21 * count
    at = first
    for t in tracks:
        table += struct.pack("<I", at)
        at += len(t)
    for i in s.instruments:
        for a in i.samples:
            raw = bytes(v & 255 for v in narrow(a))
            if raw not in there:                        # the same sample in two instruments
                there[raw] = at + len(datas)
                datas += raw
            samples += struct.pack("<IIIIBbBBb", there[raw], len(raw), a.loop, a.loop_len, a.volume, a.fine, a.kind, a.pan, a.note)
    return head + bytes(table) + bytes(instruments) + bytes(samples) + body + bytes(datas), len(datas)


def unpack(f):
    """What the player will read, to check it: (orders, patterns, samples)"""
    tag, channels, orders, _, tracks, instruments, samples, *_ = struct.unpack_from("<4s9HI", f)
    at = 46
    order = list(f[at:at + orders])
    at += orders
    n = struct.unpack_from("<H", f, at)[0]
    rows = struct.unpack_from(f"<{n}H", f, at + 2)
    numbers = struct.unpack_from(f"<{n * channels}H", f, at + 2 + 2 * n)
    at += 2 + 2 * n + 2 * n * channels
    place = struct.unpack_from(f"<{tracks}I", f, at)
    at += 4 * tracks + 208 * instruments
    patterns = []
    for p in range(n):
        cols = []
        for c in range(channels):
            k, cells = place[numbers[p * channels + c]], []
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
        out.append((f[a[0]:a[0] + a[1]], *a[2:]))
    return order, patterns, out


def convert(f):
    """An .xm file's bytes: (packed, bytes of samples in it, the reduced song)"""
    s = read(f)
    reduce(s)
    out, samples = pack(s)
    want = [(bytes(v & 255 for v in narrow(a)), a.loop, a.loop_len, a.volume, a.fine, a.kind, a.pan, a.note) for i in s.instruments for a in i.samples]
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
        fits = "fits" if len(out) <= ROOM else "SIDKick" if samples <= SIDKICK else "no"
        print(f"{'':5} {len(raw) / 1024:6.0f} {len(out) / 1024:6.0f} {(len(out) - samples) / 1024:6.0f} {samples / 1024:7.0f}  ({before / 1024:.0f}) {fits:8}{s.channels:2} ch  {name}")
        for folder, data, ext in ((a.out, out, ".xmc"), (a.xm, a.xm and to_xm(s), ".xm")):
            if folder:
                os.makedirs(folder, exist_ok=True)
                with open(os.path.join(folder, name + ext), "wb") as f:
                    f.write(data)


if __name__ == "__main__":
    sys.exit(main())
