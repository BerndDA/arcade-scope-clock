#!/usr/bin/env python3
"""Doom's console over USB: say.py SECONDS [TEXT | +SECONDS ...]: sends each text (or waits), prints what comes back,
for SECONDS in all"""
import glob
import os
import select
import subprocess
import sys
import termios
import time


def port():
    io = subprocess.run(["ioreg", "-p", "IOUSB", "-l", "-w0"], capture_output=True, text=True).stdout
    if '"Arcade Scope Doom"' not in io: sys.exit("no Pico with Doom on USB: make flash")
    f = os.open(next(p for p in sorted(glob.glob("/dev/cu.usbmodem*")) if "ABC1234" not in p), os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)  # (the monitor's own port)
    a = termios.tcgetattr(f)
    a[0] = a[1] = a[3] = 0
    a[2] |= termios.CLOCAL | termios.CREAD
    termios.tcsetattr(f, termios.TCSANOW, a)
    return f


if __name__ == "__main__":
    f, end = port(), time.time() + float(sys.argv[1])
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
