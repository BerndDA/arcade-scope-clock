#!/usr/bin/env python3
"""What the viewer page gets over USB, checked: viewer.py SECONDS MAC.sid: the game switched on anew, its packets read,
the SID's writes beside the Mac's (test/sound.c, from frame 1)"""
import collections
import os
import select
import struct
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "doom", "tools"))
from say import port

fd, data, end = port("Arcade Scope Kart"), bytearray(), time.time() + float(sys.argv[1])
os.write(fd, b"n\x02")
while time.time() < end:
    if select.select([fd], [], [], 0.05)[0]: data += os.read(fd, 65536)
os.write(fd, b"\x03")
seen, bad, writes, ahead, i = collections.Counter(), 0, [], [], 0
while (i := data.find(b"\xfeV", i)) >= 0:
    kind, at, body = chr(data[i + 2]) if i + 2 < len(data) else "", i + 3, bytearray()
    size = None
    while at < len(data) and (size is None or len(body) < size + 3):
        b = data[at]
        at += 1
        if b == 0xFD and at < len(data):
            b += data[at]
            at += 1
        body.append(b)
        if len(body) == 2: size = body[0] | body[1] << 8
    i += 2
    if size is None or len(body) < size + 3: break
    pay = body[2:-1]
    if sum(pay) & 255 != body[-1]:
        bad += 1
        continue
    seen[kind] += 1
    if kind == "R": writes = []
    if kind == "S":
        now, hz, n = struct.unpack_from("<IIH", pay)
        for k in range(n):
            due, r, v = struct.unpack_from("<IBB", pay, 10 + 6 * k)
            writes.append((due, r, v))
            ahead.append((due - now + (1 << 31)) % (1 << 32) - (1 << 31))
back = sum((b[0] - a[0]) & 0x80000000 != 0 for a, b in zip(writes, writes[1:]))
print(f"packets {dict(seen)}, broken {bad}; {len(writes)} SID writes, {back} back in time; sent before due: {min(ahead) / 1000:.1f} to {max(ahead) / 1000:.1f} ms")
mac = [tuple(map(int, l.split()))[1:] for l in open(sys.argv[2])]
ours = [w[1:] for w in writes[25:]]  # (the first are the registers as they are)
# (the viewer is on a frame after the console: where ours begin in the Mac's)
def alike(at): return next((k for k, (a, b) in enumerate(zip(ours, mac[at:])) if a != b), min(len(ours), len(mac) - at))
at = max(range(200), key=alike)
same, late = alike(at), sum(a < 0 for a in ahead[25:])
print(f"{same} of {len(ours)} writes in a row are the Mac's; {late} sent after they were due")
sys.exit(bad or back or same < len(ours) * 0.95)
