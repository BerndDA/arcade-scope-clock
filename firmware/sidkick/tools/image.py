#!/usr/bin/env python3
"""The SIDKick's original firmware with the loader in front of it, from the backup of its whole flash (or another version in its place, version.py):
  image.py BACKUP LOADER.bin OUT_DIR [OURS.bin UPDATER.bin]
writes start.bin (the flash's first 4 KB: the original's, only the start address another, and its image block leading to
no other), original.bin (the same as it was, the way back) and loader.bin. With OURS.bin and UPDATER.bin also flash.bin,
the whole flash as it shall be (flash.py). Nothing is sent to the chip. It refuses whatever isn't as expected."""
import struct
import sys
from pathlib import Path

FLASH, SIZE, SECTOR = 0x10000000, 0x200000, 4096
# our firmware, 960 KB; the loader; the notes, a sector each: the original is whole, ours is; the updater (../../common/snes/sload.h)
OURS, LOADER, NOTES, UPDATER = 0x10100000, 0x101F0000, 0x101F1000, 0x101F3000
ENTRY = LOADER + 16 | 1


def must(what, text):
    if not what:
        sys.exit("image.py: " + text)


def blocks(b):
    """The boot ROM's blocks: (offset, item types); each points at the next, the last at the first"""
    at = b.find(struct.pack("<I", 0xFFFFDED3), 0, SECTOR)
    must(at >= 0, "no image block in the first 4 KB")
    first, found = at, []
    while True:
        must(struct.unpack_from("<I", b, at)[0] == 0xFFFFDED3, f"no block at {at:#x}")
        p, types = at + 4, []
        while True:
            kind = b[p]
            if kind == 0xFF:
                must(struct.unpack_from("<H", b, p + 1)[0] == (p - at - 4) // 4, f"the block at {at:#x} has another size")
                p += 4
                break
            types.append(kind & 0x7F)
            p += 4 * (struct.unpack_from("<H", b, p + 1)[0] if kind & 0x80 else b[p + 1])
            must(p < at + 640, f"the block at {at:#x} doesn't end")
        must(struct.unpack_from("<I", b, p + 4)[0] == 0xAB123579, f"the block at {at:#x} has no end mark")
        found.append((at, types))
        at += struct.unpack_from("<i", b, p)[0]
        if at == first:
            return found
        must(0 <= at < SIZE and len(found) < 9, "the blocks don't make a ring")


def start_sector(b):
    """A firmware's first sector, leading to the loader. Its image block points at a second one, at the firmware's end: the boot
    ROM would find nothing to start while that is being replaced. So it points at itself, as a single one does"""
    at = b.find(struct.pack("<I", 0xFFFFDED3), 0, SECTOR)
    must(at == 0x138 and b[at + 4:at + 12] == bytes.fromhex("42012110ff010000") and b[at + 16:at + 20] == bytes.fromhex("793512ab"), "another image block than known")
    return b[:4] + struct.pack("<I", ENTRY) + b[8:at + 12] + bytes(4) + b[at + 16:SECTOR]


def note(start):
    """A firmware is whole, and starts there"""
    return struct.pack("<4I", 0x45544F4E, start, start ^ 0xFFFFFFFF, 0x45544F4E ^ 0xFFFFFFFF)


def build(backup, loader):
    must(len(backup) == SIZE, f"the backup has {len(backup)} bytes, not 2 MB")
    must(b"SKpico" in backup[:0x40000], "no SKpico in the backup")
    must(all(x == 0xFF for x in backup[OURS - FLASH:]), "the backup isn't empty where our firmware goes")
    stack, start = struct.unpack_from("<II", backup)
    must(0x20000000 < stack <= 0x20082000, f"no stack: {stack:#x}")
    must(start & 1 and FLASH < start < FLASH + 0x40000, f"no start address of the original: {start:#x}")
    for at, types in blocks(backup):
        # 0x42: what kind of image; 0x7E: nothing. Others: another start address, a hash, a signature, a partition table
        must(not set(types) - {0x42, 0x7E}, f"the block at {at:#x} has items {[hex(t) for t in types]}: the start address may be protected")
    must(loader[:16] == b"SKLOADER" + struct.pack("<II", 3, 0) and len(loader) <= SECTOR, "not the loader")
    return start_sector(backup), loader.ljust(SECTOR, b"\xff"), start


def whole(backup, first, ready, ours, updater):
    must(len(ours) <= LOADER - OURS, "our firmware is too long")
    stack, start = struct.unpack_from("<II", ours)
    must(0x20000000 < stack <= 0x20082000 and start & 1 and OURS < start < OURS + len(ours), "ours isn't made for its place")
    must(b"SIDKick SNES" in ours, "that isn't our firmware")
    must(len(updater) <= FLASH + SIZE - UPDATER, "the updater is too long")
    stack2, start2 = struct.unpack_from("<II", updater)
    must(0x20000000 < stack2 <= 0x20082000 and start2 & 1 and UPDATER < start2 < UPDATER + len(updater), "the updater isn't made for its place")
    b = bytearray(backup)
    b[:SECTOR] = first
    b[OURS - FLASH:OURS - FLASH + len(ours)] = ours
    b[LOADER - FLASH:LOADER - FLASH + SECTOR] = ready
    for at, what in ((NOTES, note(struct.unpack_from("<I", backup, 4)[0])), (NOTES + SECTOR, note(start)), (UPDATER, updater)):
        b[at - FLASH:at - FLASH + len(what)] = what
    return bytes(b)


def main():
    must(len(sys.argv) in (4, 6), __doc__)
    backup, out = Path(sys.argv[1]).read_bytes(), Path(sys.argv[3])
    first, ready, start = build(backup, Path(sys.argv[2]).read_bytes())
    out.mkdir(parents=True, exist_ok=True)
    (out / "start.bin").write_bytes(first)
    (out / "original.bin").write_bytes(backup[:SECTOR])
    (out / "loader.bin").write_bytes(ready)
    if len(sys.argv) == 6:
        (out / "flash.bin").write_bytes(whole(backup, first, ready, Path(sys.argv[4]).read_bytes(), Path(sys.argv[5]).read_bytes()))
    changed = [i for i in range(SECTOR) if first[i] != backup[i]]
    print(f"original starts at {start:#x}; {len(changed)} bytes of it changed, at {[hex(i) for i in changed]}; the loader at {LOADER:#x}, ours at {OURS:#x}")


if __name__ == "__main__":
    main()
