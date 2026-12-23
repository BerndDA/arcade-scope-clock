#!/usr/bin/env python3
"""Our firmware and the loader into the SIDKick's flash, beside its own, or out again:
  flash.py install|remove BACKUP FLASH.bin SERIAL
The chip is in its boot mode. First its whole flash is read: it must be what the backup has, or what an install left;
anything else (settings changed since?) and nothing is written. The start address, which leads to the loader, comes last
on the way in and first on the way out: cut off at any point, the original still starts. At the end all is read again."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

FLASH, HALF, LOADER, SECTOR = 0x10000000, 0x100000, 0x1F0000, 4096
what, backup, new, serial = sys.argv[1], Path(sys.argv[2]).read_bytes(), Path(sys.argv[3]).read_bytes(), sys.argv[4]
if what not in ("install", "remove") or len(backup) != 2 * HALF or len(new) != 2 * HALF: sys.exit(__doc__)
if new[SECTOR:HALF] != backup[SECTOR:HALF]: sys.exit("flash.bin isn't of this backup")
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


have = read()
if have[:SECTOR] not in (backup[:SECTOR], new[:SECTOR]): sys.exit("its first 4 KB are neither the original's nor ours: nothing written")
if have[SECTOR:HALF] != backup[SECTOR:HALF]:
    n = [i for i in range(SECTOR, HALF) if have[i] != backup[i]]
    sys.exit(f"the original's part isn't as in the backup ({len(n)} bytes, from {FLASH + n[0]:#x} on; its settings?): nothing written")
if have[HALF:] != backup[HALF:] and have[LOADER:LOADER + 8] not in (b"SKLOADER", b"\xff" * 8): sys.exit("something else is in the upper half: nothing written")
print("the chip is as expected; writing:", flush=True)
want = new if what == "install" else backup
end = HALF + (len(new[HALF:LOADER].rstrip(b"\xff")) + SECTOR - 1) // SECTOR * SECTOR
if what == "install":
    if have[:SECTOR] != backup[:SECTOR]: write(backup, 0, SECTOR)       # while ours changes, only the original starts
    write(want, HALF, end)
    write(want, LOADER, LOADER + SECTOR)
    write(want, 0, SECTOR)
else:
    write(want, 0, SECTOR)
    last = max((i for i in range(HALF, LOADER) if have[i] != 0xFF), default=HALF - 1) + 1
    if last > HALF: write(want, HALF, (last + SECTOR - 1) // SECTOR * SECTOR)
    write(want, LOADER, LOADER + SECTOR)
have = read()
part = [i for i in range(2 * HALF) if have[i] != want[i]]
# (a former, longer one of ours may have left something between ours and the loader)
part = [i for i in part if what == "remove" or not end <= i < LOADER]
if part: sys.exit(f"{len(part)} bytes are wrong, from {FLASH + part[0]:#x} on: leave it in the boot mode")
print("done, read again and right")
