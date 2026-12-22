#!/usr/bin/env python3
"""Doom's numbers from the Pico over USB, its checksums beside the Mac's: measure.py measure_host cut.bin [wide]
wide: the picture for a scope, else the round one, whatever the clock is set to"""
import os
import re
import select
import subprocess
import sys
import time

from say import port

LINE = re.compile(r"^(\w+ \d) .*\| (\d+) strokes \| sum (\w+)", re.M)
wide = sys.argv[3:] == ["wide"]
env = dict(os.environ, DOOMLINES_WIDE="1") if wide else os.environ
mac = {n: (int(k), s) for n, k, s in LINE.findall(subprocess.run(sys.argv[1:3], env=env, capture_output=True, text=True, check=True).stdout)}
fd = port()
os.write(fd, b"Wm" if wide else b"Rm")
line, seen, bad, last = b"", 0, 0, time.time()
while time.time() - last < 60:
    if not select.select([fd], [], [], 1)[0]: continue
    b = os.read(fd, 4096)
    if not b: sys.exit("the Pico is gone")
    last = time.time()
    line += b
    while b"\n" in line:
        s, line = line.split(b"\n", 1)
        s = s.decode(errors="replace").strip()
        m = LINE.match(s)
        if m:
            seen += 1
            k, want = mac[m[1]]
            off = int(m[2]) / k - 1                     # (its float rounds a little differently: strokes at the limits)
            same = want == m[3] and abs(off) < 0.002
            bad += not same
            s += " (as on the Mac, strokes %+.2f %%)" % (100 * off) if same else " (on the Mac %s, %d strokes!)" % (want, k)
        print(s, flush=True)
        if s == "done": sys.exit("%d runs differ" % bad if bad else None if seen == len(mac) else "only %d of %d runs" % (seen, len(mac)))
sys.exit("nothing for a minute")
