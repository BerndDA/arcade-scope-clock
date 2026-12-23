#!/usr/bin/env python3
"""A word with a Pico over USB: say.py PORT TEXT [SECONDS]: sends the text, prints what comes for so long (2 s)."""
import os
import select
import sys
import termios
import time
import tty

fd = os.open(sys.argv[1], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
tty.setraw(fd)
a = termios.tcgetattr(fd)
a[4] = a[5] = termios.B115200
termios.tcsetattr(fd, termios.TCSANOW, a)
os.write(fd, sys.argv[2].encode().decode("unicode_escape").encode())
end = time.time() + (float(sys.argv[3]) if len(sys.argv) > 3 else 2)
while time.time() < end:
    if select.select([fd], [], [], 0.1)[0]:
        try:
            sys.stdout.write(os.read(fd, 4096).decode("latin-1"))
        except BlockingIOError:
            pass
os.close(fd)
