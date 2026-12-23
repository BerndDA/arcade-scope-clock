#!/usr/bin/env python3
"""Doom's console over USB: say.py SECONDS [TEXT | +SECONDS ...]: sends each text (or waits), prints what comes back,
for SECONDS in all. PRODUCT="Arcade Scope Kart": another firmware's"""
import os
import select
import subprocess
import sys
import termios
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../controller/tools"))
from port_loan import Loan


def port(product="Arcade Scope Doom"):
    io = subprocess.run(["ioreg", "-r", "-c", "IOUSBHostDevice", "-l", "-w0"], capture_output=True, text=True).stdout
    name = path = None
    for line in io.splitlines():    # (the SIDKick may be on USB, too: by the name, not the first)
        if '"USB Product Name"' in line: name = line.split('"')[3]
        if '"IOCalloutDevice"' in line and name == product: path = line.split('"')[3]
    if not path: sys.exit(f"no {product} on USB: make flash")
    port.loan = Loan(path, lambda s: print(s, file=sys.stderr))  # the viewer gives it away until this ends
    f = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(f)
    a[0] = a[1] = a[3] = 0
    a[2] |= termios.CLOCAL | termios.CREAD
    termios.tcsetattr(f, termios.TCSANOW, a)
    return f


if __name__ == "__main__":
    f, end = port(os.environ.get("PRODUCT", "Arcade Scope Doom")), time.time() + float(sys.argv[1])
    todo, at = sys.argv[2:], time.time() + 0.3
    while time.time() < end:
        if todo and time.time() >= at:
            t = todo.pop(0)
            if t[0] == "+": at = time.time() + float(t[1:])
            else: os.write(f, t.encode())
        if select.select([f], [], [], 0.05)[0]:
            b = os.read(f, 4096)
            if not b: sys.exit("the Pico is gone")
            sys.stdout.write(b.decode(errors="replace"))
            sys.stdout.flush()
