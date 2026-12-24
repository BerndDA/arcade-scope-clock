#!/usr/bin/env python3
"""Another version of the SIDKick's own firmware, as it would lie in this chip's flash:
  version.py BACKUP FIRMWARE.uf2 OUT.bin [PLAIN.bin]
The release's file with its default settings, all beyond it empty. Only files known to be this chip's are taken (KNOWN):
the name in the code (UDAC64) is the same for other boards. What is broken in it is made good (CHANGES); PLAIN.bin:
without that. Nothing is sent."""
import hashlib
import re
import struct
import sys
from pathlib import Path

FLASH, SIZE, SECTOR, SETTINGS = 0x10000000, 0x200000, 4096, 0x3000
# U64_C64U/UF2/SKpico2350_DAC_RGB.uf2 of a release. The one of 0.30 is what the chip came with: all but the settings
# is the same as in the backup, and in no other of its 28 files for the RP2350
KNOWN = {"416b8ecb7c7a4b528e95018ffc73ac943c4e3a0ee29992aa9c0327d22c3bb12b": "0.31 beta"}
# 0.31's sound has 32 bits, but its DAC mode still makes 16-bit samples, (x - 128) << 7: 90 dB too quiet, the radio silent.
# << 22 is as loud as 0.30 (test/dac.py). Mono, stereo left, stereo right: uxtb r1, r1; subs r1, #128; lsls r1, r1, #7
SAMPLE, LOUDER = bytes.fromhex("c9b28039c901"), bytes.fromhex("c9b280398905")
CHANGES = {"0.31 beta": [(at, SAMPLE, LOUDER) for at in (0x19A60, 0x19C3E, 0x19E0E)]}


def must(what, text):
    if not what:
        sys.exit("version.py: " + text)


def pages(uf2):
    must(len(uf2) and not len(uf2) % 512, "not a UF2 file")
    m = {}
    for i in range(0, len(uf2), 512):
        magic, magic2, flags, at, n, _, _, family = struct.unpack_from("<8I", uf2, i)
        must(magic == 0x0A324655 and magic2 == 0x9E5D5157 and struct.unpack_from("<I", uf2, i + 508)[0] == 0x0AB16F30, "not a UF2 file")
        if family == 0xE48BFF57:        # a block outside the flash, for the boot ROM (RP2350-E10)
            continue
        must(family == 0xE48BFF59 and flags == 0x2000 and n == 256 and not at % 256, f"a block for another chip: {family:#x}")
        must(FLASH <= at < FLASH + SIZE // 2 and at not in m, f"a block at {at:#x}")
        m[at] = uf2[i + 32:i + 32 + n]
    return m


def names(b):
    return set(re.findall(rb"(\d\.\d+)/(U?(?:DAC|PWM)64)\0", b))


def main():
    must(len(sys.argv) in (4, 5), __doc__)
    backup, uf2 = Path(sys.argv[1]).read_bytes(), Path(sys.argv[2]).read_bytes()
    must(len(backup) == SIZE, "the backup isn't 2 MB")
    version = KNOWN.get(hashlib.sha256(uf2).hexdigest())
    must(version, "not a file known to be this chip's: see KNOWN")
    b = bytearray(b"\xff" * SIZE)
    for at, page in pages(uf2).items():
        b[at - FLASH:at - FLASH + 256] = page
    old, new = names(backup), names(b)
    must(len(old) == 1 and len(new) == 1, f"no version found: {old}, {new}")
    (v0, kind0), (v1, kind1) = *old, *new
    must(kind0 == kind1, f"the chip has {kind0.decode()}, the file is {kind1.decode()}")
    must(b[SETTINGS] == 0xFF and not any(b[SETTINGS + 1:SETTINGS + 256]), "its settings aren't where the backup has them")
    must(b[0x1000:0x3000] == backup[0x1000:0x3000], "its bus timings or programs aren't where the backup has them")
    if len(sys.argv) == 5:
        Path(sys.argv[4]).write_bytes(b)
    changes = CHANGES.get(version, [])
    for at, was, now in changes:
        must(b[at:at + len(was)] == was and len(was) == len(now), f"not the code to be changed at {at:#x}")
        b[at:at + len(now)] = now
    must(not changes or b.count(SAMPLE) == 0, "one more place like those changed")
    Path(sys.argv[3]).write_bytes(b)
    print(f"{v0.decode()} -> {v1.decode()}, {kind1.decode()}, its default settings, {len(changes)} places changed")


if __name__ == "__main__":
    main()
