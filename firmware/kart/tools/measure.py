#!/usr/bin/env python3
"""The Pico's times over USB, one whole run of 3000 frames, its checksums beside the Mac's: measure.py run rom ipl"""
import os
import select
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "doom", "tools"))
from say import port

mac = dict(l.split() for l in subprocess.run(sys.argv[1:] + ["3000"], capture_output=True, text=True, check=True).stdout.splitlines())
fd, line, on, bad, seen, last = port(os.environ.get("PRODUCT", "Arcade Scope Kart")), b"", False, 0, 0, time.time()
while time.time() - last < 60:
    if not select.select([fd], [], [], 1)[0]: continue
    b = os.read(fd, 4096)
    if not b: sys.exit("the Pico is gone")
    last = time.time()
    line += b
    while b"\n" in line:
        s, line = line.split(b"\n", 1)
        s = s.decode(errors="replace").strip()
        if s.startswith("start"): on = True
        if not on: continue
        w = s.split()
        if w and w[0] in mac:
            same = mac[w[0]] == w[1]
            seen += 1
            bad += not same
            s += "  as on the Mac" if same else "  on the Mac " + mac[w[0]]
        print(s, flush=True)
        if s == "end": sys.exit("%d checksums differ" % bad if bad else None if seen == len(mac) else "only %d of %d" % (seen, len(mac)))
sys.exit("nothing for a minute")
