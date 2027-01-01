#!/usr/bin/env python3
"""Our firmware and the loader into the SIDKick's flash, beside its own, or out again:
  flash.py install|remove BASE FLASH.bin SERIAL [OTHER...]
BASE: the whole flash with the SIDKick's own firmware alone; FLASH.bin: the same with ours and the loader (image.py).
OTHER: more such BASEs, other versions, which may be on the chip instead: then BASE's takes its place.
The chip is in its boot mode. First its whole flash is read: it must be what one of them has, or what an install left;
anything else and nothing is written. Only its settings may be others, which it saves itself: they stay. The start address, which leads to the loader, comes last
on the way in and first on the way out: cut off at any point, the original still starts. If an update over the bus was cut
off (the SID's note is missing, sload.h), its own firmware is put there anew, with its default settings. While another version is written
the first sector is empty: cut off there, the chip comes up in its boot mode, and the same again goes on with it. At the
end all is read again."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from image import ENTRY, start_sector

FLASH, HALF, LOADER, NOTES, SETTINGS, SECTOR = 0x10000000, 0x100000, 0x1F0000, 0x1F1000, 0x3000, 4096
BLANK = b"\xff" * SECTOR
if len(sys.argv) < 5: sys.exit(__doc__)
what, base, new, serial = sys.argv[1], Path(sys.argv[2]).read_bytes(), Path(sys.argv[3]).read_bytes(), sys.argv[4]
others = [Path(p).read_bytes() for p in sys.argv[5:]]
if what not in ("install", "remove") or any(len(b) != 2 * HALF for b in [base, new, *others]): sys.exit(__doc__)
if new[SECTOR:HALF] != base[SECTOR:HALF]: sys.exit("flash.bin isn't of this firmware")
tmp = tempfile.TemporaryDirectory()


def tool(*args):
    r = subprocess.run([os.environ.get("PICOTOOL", "picotool"), *args, "--ser", serial], capture_output=True, text=True)
    if r.returncode: sys.exit(f"picotool {args[0]}: {r.stdout[-300:]}{r.stderr[-300:]}\nstopped")


def read():
    f = Path(tmp.name) / "read.bin"
    tool("save", "-r", hex(FLASH), hex(FLASH + 2 * HALF), str(f), "-t", "bin")
    b = f.read_bytes()
    if len(b) != 2 * HALF: sys.exit("not the whole flash was read: stopped")
    return b


def write(want, at, end):
    f = Path(tmp.name) / "part.bin"
    f.write_bytes(want[at:end])
    print(f"  {FLASH + at:#x} to {FLASH + end:#x}", flush=True)
    tool("load", "-v", str(f), "-t", "bin", "-o", hex(FLASH + at))


def is_start(b):
    """The first sector is b's, as it was or leading to the loader, the first version's (only the address changed) or this one"""
    return have[:SECTOR] in (b[:SECTOR], b[:4] + ENTRY.to_bytes(4, "little") + b[8:SECTOR], start_sector(b))


def is_it(b): return is_start(b) and have[SECTOR:HALF] == b[SECTOR:HALF]


have = read()
if have[HALF:] != base[HALF:] and have[LOADER:LOADER + 8] not in (b"SKLOADER", b"\xff" * 8): sys.exit("something else is in the upper half: nothing written")
# Its settings, saved by itself as it does it: a page, the sector's rest empty. All else has to be BASE's; then they stay
saved = have[SETTINGS:SETTINGS + SECTOR]
if saved != base[SETTINGS:SETTINGS + SECTOR] and saved[0] != 0xFF and saved[256:] == BLANK[256:]:
    kept = [b[:SETTINGS] + saved + b[SETTINGS + SECTOR:] for b in (base, new)]
    if is_it(kept[0]):
        base, new = kept
        print("its own settings stay")
swap = have[:SECTOR] == BLANK       # another version was being written, and cut off
# an update over the bus, cut off: its loader is there, the SID's note isn't
cut = have[LOADER:LOADER + 12] in (b"SKLOADER" + bytes([v, 0, 0, 0]) for v in (2, 3)) and have[NOTES:NOTES + SECTOR] == BLANK
if cut and not is_it(base): swap = True
elif swap:
    if have[SECTOR:3 * SECTOR] != base[SECTOR:3 * SECTOR]: sys.exit("its first 4 KB are empty, and the rest isn't a SIDKick's: nothing written")
elif not is_it(base):
    swap = any(is_it(b) for b in others)
    if not swap and is_start(base):
        n = [i for i in range(SECTOR, HALF) if have[i] != base[i]]
        sys.exit(f"the original's part isn't as in the backup ({len(n)} bytes, from {FLASH + n[0]:#x} on; its settings?): nothing written")
    if not swap: sys.exit("its own firmware is none of those known, or its settings were changed: nothing written")
print("the chip is as expected" + (", with another version" if swap else "") + "; writing:", flush=True)
want = new if what == "install" else base
end = HALF + (len(new[HALF:LOADER].rstrip(b"\xff")) + SECTOR - 1) // SECTOR * SECTOR
if swap:
    if have[:SECTOR] != BLANK: write(BLANK, 0, SECTOR)
    at = SECTOR
    while at < HALF:                # what differs, a run of sectors at a time
        run = at
        while run < HALF and have[run:run + SECTOR] != want[run:run + SECTOR]: run += SECTOR
        if run > at: write(want, at, run)
        at = run + SECTOR
if what == "install":
    ours, loader = have[HALF:end] != want[HALF:end], have[LOADER:] != want[LOADER:]
    if (ours or loader) and not swap and have[:SECTOR] != base[:SECTOR]: write(base, 0, SECTOR)       # while ours changes, only the original starts
    if ours: write(want, HALF, end)
    if loader: write(want, LOADER, 2 * HALF)       # with the notes and the updater
    write(want, 0, SECTOR)
else:
    write(want, 0, SECTOR)
    last = max((i for i in range(HALF, LOADER) if have[i] != 0xFF), default=HALF - 1) + 1
    if last > HALF: write(want, HALF, (last + SECTOR - 1) // SECTOR * SECTOR)
    write(want, LOADER, 2 * HALF)
have = read()
part = [i for i in range(2 * HALF) if have[i] != want[i]]
# (a former, longer one of ours may have left something between ours and the loader)
part = [i for i in part if what == "remove" or not end <= i < LOADER]
if part: sys.exit(f"{len(part)} bytes are wrong, from {FLASH + part[0]:#x} on: leave it in the boot mode")
print("done, read again and right")
