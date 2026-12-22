#!/usr/bin/env python3
"""The Game Boy's cartridges for the clock's flash (GAME BOY, src/scenes/gameboy_scene.h) in one image, its header
first. A cartridge's name is the title from its own header, or else its file name.

    gameboy_pack.py OUT CART [CART ...]
"""
import os
import re
import struct
import sys

MAGIC = b"GAMEBOY1"
CARTS_MAX = 31
STORE_SIZE = 0x10C000
HEAD = 16 + CARTS_MAX * 32


def clean(s):
    return re.sub(r"[^A-Z0-9 !?.:'-]", " ", s.replace("_", " ").upper()).strip()


def title(rom, path):
    raw = rom[0x134:0x144].split(b"\0")[0]
    name = clean("".join(chr(c) for c in raw if 32 <= c < 96))
    return name if len(name) >= 2 else clean(os.path.splitext(os.path.basename(path))[0])


def wrong(rom):
    """Why it isn't a cartridge, or None"""
    if len(rom) < 0x8000:
        return "too short for a Game Boy ROM"
    x = 0
    for b in rom[0x134:0x14D]:
        x = (x - b - 1) & 255
    if x != rom[0x14D]:
        return "not a Game Boy ROM (its header's checksum)"
    return None


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out, carts = sys.argv[1], sys.argv[2:]
    entries, blob = [], bytearray()
    for path in carts:
        with open(path, "rb") as f:
            rom = f.read()
        bad = wrong(rom)
        if not bad and len(entries) == CARTS_MAX:
            bad = f"only {CARTS_MAX} cartridges"
        if not bad and HEAD + len(blob) + len(rom) > STORE_SIZE:
            bad = f"no room left in the {STORE_SIZE // 1024} KB"
        if bad:
            print(f"{path}: {bad}, left out")
            continue
        if rom[0x143] == 0xC0:
            print(f"{path}: for the Game Boy Color only, it won't play")
        entries.append((title(rom, path)[:23], HEAD + len(blob), len(rom)))
        blob += rom + bytes(-len(rom) % 4)
    if not entries:
        sys.exit("gameboy_pack: no cartridge to pack")
    total = HEAD + len(blob)
    head = MAGIC + struct.pack("<II", len(entries), total)
    for name, off, size in entries:
        head += name.encode("ascii").ljust(24, b"\0") + struct.pack("<II", off, size)
    with open(out, "wb") as f:
        f.write(head.ljust(HEAD, b"\0") + blob)
    for name, _, size in entries:
        print(f"  {name:24} {size:7} bytes")
    print(f"{out}: {total} bytes of {STORE_SIZE}")


if __name__ == "__main__":
    main()
