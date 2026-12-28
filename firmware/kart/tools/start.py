#!/usr/bin/env python3
"""Waits for the clock on USB and lets it start the game in Kart's place: start.py kart (or fzero, mworld, wolf, jack) [PORT]"""
import glob, os, sys, time, tty
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../controller/tools"))
from port_loan import Loan

SER = "46B26BC426FFEDA9"   # as CLOCK in the Makefile
def port():
    if len(sys.argv) > 2: return sys.argv[2]
    import subprocess, re
    out = subprocess.run(["ioreg", "-r", "-c", "IOUSBHostDevice", "-l", "-w0"], capture_output=True, text=True).stdout
    for part in out.split("+-o ")[1:]:   # the serial number's device, and the port below it
        if SER in part: at = out.index(part); m = re.search(r'"IOCalloutDevice" = "([^"]+)"', out[at:]); return m and m.group(1)
end = time.time() + 20
while time.time() < end:
    p = port()
    if p and os.path.exists(p): break
    time.sleep(0.3)
else: sys.exit("the clock isn't there on USB")
loan = Loan(p)
time.sleep(3)              # its start, until it listens
fd = os.open(p, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
tty.setraw(fd)
os.write(fd, b"\r@%s\r" % sys.argv[1].encode())
time.sleep(0.3)
print("started:", sys.argv[1])
