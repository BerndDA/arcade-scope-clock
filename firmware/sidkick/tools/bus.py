#!/usr/bin/env python3
"""New firmware for the SIDKick over the SID's bus: the clock on USB passes it on (../../controller/src/sound/sidkick.h):
  bus.py snes FLASH.bin     ours, from the whole flash as it shall be (image.py)
  bus.py sid FLASH.bin KNOWN.bin... [--defaults]    the SIDKick's own; KNOWN: other versions which may be on the chip (whole
                            flashes, as flash.py takes them). Its settings stay as it saved them, or --defaults: the file's
  bus.py look FLASH.bin     only compares; nothing is written
Only the sectors that differ are sent. The SIDKick reads each again after writing it, and a part that isn't whole isn't
started; at the end all is compared once more. Cut off: the same again. Only while the SID's first sector is replaced,
the last one, the power must stay: cut off there, the chip comes up in its boot mode, and make flash goes on over its USB."""
import os
import re
import select
import struct
import subprocess
import sys
import time
import tty
import zlib
from pathlib import Path

from image import start_sector

SECTOR, SNES, LOADER, NOTES, UPDATER, SETTINGS, SIZE = 4096, 0x100000, 0x1F0000, 0x1F1000, 0x1F3000, 0x3000, 0x200000
PARTS = {0: (0, SNES), 1: (SNES, LOADER)}
RESULTS = ["ok", "it doesn't know that", "not there", "the part isn't open", "the chip wouldn't start with that", "the flash isn't as written"]


class Failed(Exception):
    pass


def sums(k, at, n):
    """The chip's crc32 of n sectors from sector at on"""
    r = b""
    while n:
        m = min(n, 64)          # (what the clock keeps of an answer)
        r += k.ask("S", struct.pack("<HH", at, m))
        at, n = at + m, n - m
    return struct.unpack(f"<{len(r) // 4}I", r)


def differ(k, at, end, want):
    has = sums(k, at // SECTOR, (end - at) // SECTOR)
    return [s for s in range(at, end, SECTOR) if has[(s - at) // SECTOR] != zlib.crc32(want[s:s + SECTOR])]


def update(k, part, want, start, keep=(), begins=lambda n: None):
    """A part as in want: only what differs, the first sector last. Returns how many were written; None: it was there already"""
    todo = [s for s in differ(k, *PARTS[part], want) if s not in keep]
    i = k.ask("I")
    if not todo and i[1] >> part & 1 and struct.unpack_from("<I", i, 4 + 4 * part)[0] == start: return None
    begins(len(todo))
    k.ask("O", bytes([part]))
    for s in todo[1:] + todo[:1]: k.ask("W", struct.pack("<I", s) + want[s:s + SECTOR])
    if [s for s in differ(k, *PARTS[part], want) if s not in keep]: raise Failed("it isn't as sent")
    k.ask("C", struct.pack("<BI", part, start))
    return len(todo)


def version(b):
    """Of the SIDKick's own firmware"""
    m = re.search(rb"(\d\.\d+)/U?(?:DAC|PWM)64\0", b[:SNES])
    return m[1].decode() if m else "?"


def before_sid(k, want, known, defaults):
    """What is there now? Only what we know is replaced, or what an update left half done. Returns the sectors that stay"""
    has, whole = sums(k, 0, SNES // SECTOR), k.ask("I")[1] & 1
    is_it = lambda b: all(has[s // SECTOR] == zlib.crc32(b[s:s + SECTOR]) for s in range(0, SNES, SECTOR) if s != SETTINGS)
    if whole and not any(is_it(b) for b in [want[:SNES]] + [start_sector(b) + b[SECTOR:SNES] for b in known]):
        raise Failed("the SIDKick's own firmware is none we know: nothing was written")
    page = k.ask("R", struct.pack("<IH", SETTINGS, 256))
    saved = page[0] != 0xFF and has[SETTINGS // SECTOR] == zlib.crc32(page.ljust(SECTOR, b"\xff"))     # as it saves them itself
    return (SETTINGS,) if saved and not defaults else ()


class Port:
    """The clock's USB"""
    def __init__(self):
        out = subprocess.run(["ioreg", "-r", "-c", "IOUSBHostDevice", "-l", "-w", "0"], capture_output=True, text=True).stdout
        name, at = None, None
        for line in out.splitlines():
            if '"USB Product Name"' in line: name = line.split('"')[3]
            if '"IOCalloutDevice"' in line and name == "Arcade Scope Clock": at = line.split('"')[3]
        if not at: raise Failed("no clock on USB (the clock's own firmware has to run, not a game)")
        who = subprocess.run(["lsof", "-t", at], capture_output=True, text=True).stdout.split()
        if who: raise Failed(f"{at} is in use (make monitor or the viewer page?): process {', '.join(who)}")
        self.fd = os.open(at, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        tty.setraw(self.fd)

    def write(self, b):
        end = time.monotonic() + 3
        while b:
            if not select.select([], [self.fd], [], 0.5)[1]:
                if time.monotonic() > end: raise Failed("the clock doesn't take anything over USB")
                continue
            b = b[os.write(self.fd, b[:1024]):]

    def read(self, seconds):
        if not select.select([self.fd], [], [], seconds)[0]: return b""
        try: return os.read(self.fd, 4096)
        except BlockingIOError: return b""

    def now(self): return time.monotonic()


class Clock:
    def __init__(self, port):
        self.port, self.rest, self.n, self.again = port, b"", 0, 0
        for _ in range(5): port.read(0.05)      # what was printed before, perhaps how the last one ended
        port.write(b"\x03\r@sidkick\r")         # (the viewer off; a line that was begun ended)
        self.ready = self.line(8, "sidkick: ")
        if not self.ready: raise Failed("the clock doesn't know @sidkick: flash it first (make flash in firmware/controller)")
        if "ready" not in self.ready: raise Failed(self.ready.replace("sidkick: failed, ", ""))

    def line(self, seconds, *begin):
        end = self.port.now() + seconds
        while True:
            while b"\n" in self.rest:
                one, self.rest = self.rest.split(b"\n", 1)
                text = one.decode("latin-1").strip()
                if text.startswith(begin): return text
            left = end - self.port.now()
            if left <= 0: return None
            self.rest += self.port.read(min(left, 0.1))

    def packet(self, command, data):
        b = bytes([ord(command), self.n]) + struct.pack("<H", len(data)) + data
        self.port.write(b"\x10" + b + struct.pack("<I", zlib.crc32(b)))

    def ask(self, command, data=b""):
        """Until it answers: to hear the same again harms none of them"""
        for _ in range(10):
            self.n = self.n + 1 & 255
            self.packet(command, data)
            end = self.port.now() + 4
            while (left := end - self.port.now()) > 0:
                a = self.line(left, "sidkick> ", "sidkick: failed")
                if a and a.startswith("sidkick: "): raise Failed(a.replace("sidkick: failed, ", ""))
                if not a or a == "sidkick> none": break
                try: b = bytes.fromhex(a[9:])
                except ValueError: break
                if len(b) < 10 or b[2] != self.n: continue      # the one before, late
                if zlib.crc32(b[1:-4]) != struct.unpack("<I", b[-4:])[0]: break
                if b[5]: raise Failed(RESULTS[b[5]] if b[5] < len(RESULTS) else f"result {b[5]}")
                return b[6:-4]
            self.again += 1
        raise Failed("the SIDKick doesn't answer any more")

    def say(self, n, text):
        self.n = self.n + 1 & 255
        self.packet("M", struct.pack("<H", n) + text.encode()[:23])

    def close(self): self.ask("L")


def run(port, what, want, tell=print, known=(), defaults=False):
    """True: something was written"""
    k = Clock(port)
    tell(k.ready.replace("sidkick: ready", "the updater answers"))
    try:
        if differ(k, LOADER, NOTES, want): tell("its loader is another one: only make flash changes it")
        if what == "look":
            d = {"its own firmware": [s for s in differ(k, 0, SNES, want) if s != 0x3000], "ours": differ(k, SNES, LOADER, want), "the updater": differ(k, UPDATER, SIZE, want)}
            for name, s in d.items(): tell(f"  {name}: " + (f"{len(s)} sectors differ, from {s[0]:#x} on" if s else "the same"))
            k.close()
            return False
        def begins(n):
            tell(f"{n} sectors to write, {4 * n} KB")
            k.say(n, name)
        part = 0 if what == "sid" else 1
        name = f"SID {version(want)}" if what == "sid" else "SNES"
        keep = before_sid(k, want, known, defaults) if what == "sid" else ()
        if what == "sid": tell(f"{name}, " + ("the SIDKick's settings stay" if keep else "with the file's settings"))
        t = port.now()
        n = update(k, part, want, struct.unpack_from("<I", want, NOTES + part * SECTOR + 4)[0], keep, begins)
        took = port.now() - t
        k.close()
    except Failed as e:
        try: k.say(0xFFFF, "SEE THE MAC")
        except Failed: pass
        raise Failed(str(e) + ("" if "nothing was written" in str(e) else ". Nothing half written starts: the same once more")) from e
    tell("it has that already: nothing written" if n is None else f"written and compared in {took:.1f} s" + (f", {k.again} packets said again" if k.again else ""))
    return n is not None


def main():
    args = [a for a in sys.argv[1:] if a != "--defaults"]
    if len(args) < 2 or args[0] not in ("snes", "sid", "look") or (len(args) > 2 and args[0] != "sid"): sys.exit(__doc__)
    want, known = Path(args[1]).read_bytes(), [Path(p).read_bytes() for p in args[2:]]
    if len(want) != SIZE or want[LOADER:LOADER + 8] != b"SKLOADER" or b"SIDKick SNES" not in want[SNES:LOADER]: sys.exit("not a whole flash with our firmware: make image")
    if any(len(b) != SIZE for b in known): sys.exit("KNOWN: a whole flash each")
    try: run(Port(), args[0], want, known=known, defaults="--defaults" in sys.argv)
    except Failed as e: sys.exit(f"bus.py: {e}")


if __name__ == "__main__":
    main()
