#!/usr/bin/env python3
"""The SIDKick into its boot mode, if a firmware of ours runs in it (its key b). Never another Pico: by its name over USB."""
import glob
import os
import subprocess
import time

out = subprocess.run(["ioreg", "-r", "-c", "IOUSBHostDevice", "-l", "-w", "0"], capture_output=True, text=True).stdout
name, port = None, None
for line in out.splitlines():
    if '"USB Product Name"' in line: name = line.split('"')[3]
    if '"IOCalloutDevice"' in line and name and name.startswith("SIDKick"): port = line.split('"')[3]
if port:
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    os.write(fd, b"b")
    try: os.close(fd)
    except OSError: pass
    for _ in range(50):
        time.sleep(0.1)
        if not glob.glob(port): break
    time.sleep(1.5)
    print("into the boot mode:", port)
