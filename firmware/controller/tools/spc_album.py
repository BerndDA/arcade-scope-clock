#!/usr/bin/env python3
"""Songs of the SNES (.spc) of one game as one file, each block of 256 bytes only once (../../common/snes/salbum.h).

    spc_album.py ALBUM FILE.spc [FILE.spc ...]     (store.py does it by itself)
"""
import struct
import sys


def is_spc(data):
    return len(data) >= 0x10180 and data.startswith(b"SNES-SPC700 Sound File Data")


def game(data):
    """The game's name in its tag, "" if it has none"""
    raw = data[0x4E:0x6E].split(b"\0")[0] if data[0x23] == 26 else b""
    return "".join(chr(c) if 32 <= c < 127 else " " for c in raw).strip()


def pack(songs):
    number, blocks, heads = {}, [], []
    for d in songs:
        index = []
        for at in range(0x100, 0x10100, 256):
            b = bytes(d[at:at + 256])
            if b not in number:
                number[b] = len(blocks)
                blocks.append(b)
            index.append(number[b])
        under = d[0x101C0:0x10200] if len(d) >= 0x10200 else d[0x100C0:0x10100]
        heads.append(d[:0x100] + d[0x10100:0x10180] + under + struct.pack("<256H", *index))
    at = (16 + 960 * len(heads) + 255) & ~255
    head = b"SNESALB1" + struct.pack("<HHI", len(heads), len(blocks), at) + b"".join(heads)
    return head.ljust(at, b"\0") + b"".join(blocks)


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    songs = [open(p, "rb").read() for p in sys.argv[2:]]
    if not all(map(is_spc, songs)):
        sys.exit("not all of them are .spc files")
    data = pack(songs)
    open(sys.argv[1], "wb").write(data)
    print(f"{sys.argv[1]}: {len(songs)} songs, {len(data)} bytes")
