#!/usr/bin/env python3
"""The tests' run on the Pico over USB, its checksums beside the Mac's, and its times: measure.py run rom"""
import os
import select
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "doom", "tools"))
from say import port

mac = dict(l.split() for l in subprocess.run(sys.argv[1:], capture_output=True, text=True, check=True).stdout.splitlines())
fd, line, bad, seen, last = port("Arcade Scope MWorld"), b"", 0, 0, time.time()
os.write(fd, b"m")
while time.time() - last < 30:
    if not select.select([fd], [], [], 1)[0]: continue
    b = os.read(fd, 4096)
    if not b: sys.exit("the Pico is gone")
    last = time.time()
    line += b
    while b"\n" in line:
        s, line = line.split(b"\n", 1)
        s = s.decode(errors="replace").strip()
        w = s.split()
        if len(w) == 2 and w[0] in mac:
            same = mac[w[0]] == w[1]
            seen += 1
            bad += not same
            s += "  as on the Mac" if same else "  on the Mac " + mac[w[0]]
        print(s, flush=True)
        if s == "end": sys.exit("%d checksums differ" % bad if bad else None if seen == len(mac) else "only %d of %d" % (seen, len(mac)))
sys.exit("nothing for half a minute")
