#!/usr/bin/env python3
"""The Vectrex's ROMs for the clock's flash (VECTREX, src/scenes/vectrex_scene.h): the BIOS and cartridges in
one image, its header first. The first entry is the BIOS alone (Mine Storm); a cartridge's name is its title
from its own header, or else its file name.

    vectrex_pack.py OUT BIOS [CART ...]
"""
import os
import re
import struct
import sys

MAGIC = b"VECTREX1"
CARTS_MAX = 31
STORE_SIZE = 0x3F000
HEAD = 16 + CARTS_MAX * 32


def title(rom, path):
    """The title in a cartridge's header: 'g GCE yyyy' and $80, the music, height, width, y, x, then text to $80"""
    if rom[:5] == b"g GCE" and len(rom) > 20:
        end = rom.find(b"\x80", 5)    # (the copyright: "g GCE 1982" and $80 at 10)
        if 0 < end < 20:
            t = rom[end + 7:end + 7 + 40]
            stop = t.find(b"\x80")
            if stop > 0:
                name = re.sub(r"[^A-Z0-9 !?.:'-]", "", t[:stop].decode("latin-1").upper()).strip()
                if len(name) >= 2:
                    return name
    name = os.path.splitext(os.path.basename(path))[0]
    return re.sub(r"[^A-Z0-9 !?.:'-]", " ", name.replace("_", " ").upper()).strip()


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out, bios_path, carts = sys.argv[1], sys.argv[2], sys.argv[3:]
    bios = open(bios_path, "rb").read()
    if len(bios) != 8192:
        sys.exit(f"{bios_path}: {len(bios)} bytes, a Vectrex BIOS has 8192")
    entries, blob = [("MINE STORM", 0, 0)], bytearray()
    at = HEAD + len(bios)
    for path in carts[:CARTS_MAX - 1]:
        rom = open(path, "rb").read()
        if not 0 < len(rom) <= 0x10000:
            print(f"{path}: {len(rom)} bytes, left out (up to 64 KB)")
            continue
        if at + len(blob) + len(rom) > STORE_SIZE:
            print(f"{path}: no room left in the {STORE_SIZE // 1024} KB, left out")
            continue
        entries.append((title(rom, path)[:23], at + len(blob), len(rom)))
        blob += rom
    if len(carts) > CARTS_MAX - 1:
        print(f"only the first {CARTS_MAX - 1} cartridges")
    head = MAGIC + struct.pack("<II", len(entries), HEAD)
    for name, off, size in entries:
        head += name.encode("ascii").ljust(24, b"\0") + struct.pack("<II", off, size)
    head = head.ljust(HEAD, b"\0")
    with open(out, "wb") as f:
        f.write(head + bios + blob)
    for name, off, size in entries:
        print(f"  {name:24} {size:6} bytes")
    print(f"{out}: {len(head) + len(bios) + len(blob)} bytes of {STORE_SIZE}")


if __name__ == "__main__":
    main()
