#!/usr/bin/env python3
"""tools/xm.py: a small song of our own, with things in it that nobody hears; and damaged files, which it has to refuse"""
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import xm  # noqa: E402


def sample(data, wide=False, loop=0, loop_len=0):
    a = xm.Sample()
    a.data, a.wide, a.loop, a.loop_len, a.kind = data, wide, loop, loop_len, 1 if loop_len else 0
    a.volume, a.fine, a.pan, a.note = 64, 0, 128, 0
    return a


def instrument(*samples):
    i = xm.Instrument()
    i.samples, i.map, i.rest = list(samples), bytes(k // 48 % len(samples) for k in range(96)), bytes(112)
    return i


s = xm.Song()
s.name, s.tracker = b"a test".ljust(20), b"FastTracker v2.00   "
s.channels, s.restart, s.flags, s.speed, s.tempo = 4, 0, 1, 6, 125
rows = [[[(0,) * 5] * 4 for _ in range(64)] for _ in range(3)]
rows[0][0][0] = (49, 1, 0, 0, 0)        # the looped one, for long
rows[0][0][1] = (49, 2, 0, 0, 0)        # the long one; cut by the next note, 4 rows later: 0.48 s
rows[0][4][1] = (49, 1, 0, 0, 0)
rows[0][8][3] = (0, 0, 0, 13, 0)        # to the next pattern: what follows isn't heard
rows[0][20][2] = (49, 3, 0, 0, 0)
rows[1][0][2] = (0, 0, 0x40, 0, 0)
rows[2][0][0] = (49, 3, 0, 0, 0)        # not in the order
s.orders, s.patterns = [0, 1], rows
noise = random.Random(1)
s.instruments = [instrument(sample([noise.randrange(-128, 128) for _ in range(5000)], loop=100, loop_len=900)),
                 instrument(sample([noise.randrange(-32768, 32768) for _ in range(40000)], True), sample([1] * 7000)), instrument(sample([5] * 9000))]
f = xm.to_xm(s)
again = xm.read(f)
assert again.patterns == rows and [[a.data for a in i.samples] for i in again.instruments] == [[a.data for a in i.samples] for i in s.instruments]
assert xm.to_xm(again) == f
out, samples, r = xm.convert(f)
assert r.orders == [0, 1] and len(r.patterns) == 2 and r.patterns[0][20][2] == (0,) * 5 and r.patterns[0][:9] == rows[0][:9]
assert len(r.instruments) == 2, "an instrument nobody hears"
assert r.instruments[0].samples[0].data == s.instruments[0].samples[0].data[:1000], "behind the loop"
n = len(r.instruments[1].samples[0].data)
assert len(r.instruments[1].samples) <= 2 and 0.48 * 8363 < n < 0.8 * 8363, n
assert len(out) < 1000 + samples and samples == sum(len(a.data) for i in r.instruments for a in i.samples)

# too large: samples in 4 bits, as many as it takes
small, _, r4 = xm.convert(f, len(out) - 1000)
assert r4.fours == 1 and len(small) <= len(out) - 1000 and xm.convert(f, len(out))[2].fours == 0

# damaged: refused or converted, nothing else
refused = 0
for k in range(400):
    bad = bytearray(f[:noise.randrange(len(f))] if k % 4 == 0 else f)
    for _ in range(noise.randrange(1, 12)):
        if bad:
            bad[noise.randrange(min(len(bad), 5000 if k % 2 else 400))] = noise.randrange(256)
    try:
        xm.convert(bytes(bad))
    except xm.Failed:
        refused += 1
print(f"xm.py: ok ({refused} of 400 damaged files refused)")
