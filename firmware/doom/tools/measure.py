#!/usr/bin/env python3
"""Doom's numbers from the Pico over USB, its checksums beside the Mac's: measure.py measure_host cut.bin"""
import glob
import os
import re
import select
import subprocess
import sys
import termios
import time

mac = dict(re.findall(r"^(\w+ \d) .*sum (\w+)", subprocess.run(sys.argv[1:3], capture_output=True, text=True, check=True).stdout, re.M))
io = subprocess.run(["ioreg", "-p", "IOUSB", "-l", "-w0"], capture_output=True, text=True).stdout
if '"Arcade Scope Doom"' not in io: sys.exit("no Pico with Doom on USB: make flash")
port = next(p for p in sorted(glob.glob("/dev/cu.usbmodem*")) if "ABC1234" not in p)     # (the monitor's own port)
fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
a = termios.tcgetattr(fd)
a[0] = a[1] = a[3] = 0
a[2] |= termios.CLOCAL | termios.CREAD
termios.tcsetattr(fd, termios.TCSANOW, a)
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
        m = re.match(r"(\w+ \d) .*sum (\w+)", s)
        if m:
            seen += 1
            same = mac.get(m[1]) == m[2]
            bad += not same
            s += " (as on the Mac)" if same else " (on the Mac %s!)" % mac.get(m[1])
        print(s, flush=True)
        if s == "done": sys.exit("%d runs differ" % bad if bad else None if seen == len(mac) else "only %d of %d runs" % (seen, len(mac)))
sys.exit("nothing for a minute")
