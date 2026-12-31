"""The updater's rules (src/update.c, built for the Mac) with a flash that can be cut off at each step, half an erase or half
a page done: after every cut the boot ROM finds its way, the loader (its own code, emulated: loader.py) starts something
whole or the updater, and the same update once more ends right. And that it refuses what it must.
  update.py update.so FLASH.bin BASE OTHER..."""
import ctypes as c
import random
import struct
import sys
import zlib

SO, flash_bin, base_bin, others = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
sys.argv = [sys.argv[0], flash_bin, base_bin]
sys.path[:0] = [__file__.rsplit("/", 1)[0], __file__.rsplit("/", 1)[0] + "/../tools"]
import loader                                                   # noqa: E402
from image import LOADER, FLASH, blocks, note, start_sector     # noqa: E402

SECTOR, SNES, LOAD, NOTES, UPDATER = 4096, 0x100000, 0x1F0000, 0x1F1000, 0x1F3000
OK, UNKNOWN, PLACE, CLOSED, WRONG, BROKEN = range(6)
lib = c.CDLL(SO)
ERASE, PROGRAM = c.CFUNCTYPE(None, c.c_uint32), c.CFUNCTYPE(None, c.c_uint32, c.POINTER(c.c_uint8))
SAY = c.CFUNCTYPE(None, c.POINTER(c.c_uint8), c.c_uint32)


class Chip(c.Structure):
    _fields_ = [("flash", c.c_void_p), ("erase", ERASE), ("program", PROGRAM), ("say", SAY)]


lib.update_heard.argtypes = [c.c_void_p, c.c_uint8, c.c_uint8]
lib.update_heard.restype = c.c_bool
lib.update_start.argtypes = [c.c_void_p, c.c_void_p]
WAITS, WRITES, DONE, FAILED = range(4)
lib.light_of.argtypes = [c.c_void_p]
rnd = random.Random(27)
faults = []             # found in the calls from C, where an exception would only be printed


class Sidkick:
    """The chip: what it has in its flash. cut: the power goes in the cut-th change; from then on nothing changes"""
    def __init__(self, image, cut=0):
        self.b = (c.c_uint8 * len(image)).from_buffer_copy(image)
        self.cut, self.ops, self.dead, self.said, self.touched, self.stuck = cut, 0, False, b"", set(), False
        self.chip = Chip(c.addressof(self.b), ERASE(self.erase), PROGRAM(self.program), SAY(self.say))
        self.u = c.create_string_buffer(16384)
        lib.update_start(self.u, c.byref(self.chip))
        self.n = 0

    def light(self): return lib.light_of(self.u)

    def image(self): return bytes(self.b)

    def change(self, at, n, new):
        if self.dead: return
        self.ops += 1
        self.touched.add(at // SECTOR)
        if self.ops == self.cut:
            self.dead = True
            n = rnd.randrange(n + 1)
        if self.stuck: return
        for i in range(n): self.b[at + i] = new(i)

    def erase(self, at):
        if at % SECTOR: faults.append(f"erased at {at:#x}")
        self.change(at, SECTOR, lambda i: 0xFF)

    def program(self, at, page):
        if at % 256: faults.append(f"a page at {at:#x}")
        was = [self.b[at + i] for i in range(256)]
        if not self.dead and not self.stuck and was != [0xFF] * 256: faults.append(f"a page written twice: {at:#x}")
        self.change(at, 256, lambda i: page[i] & was[i])

    def say(self, p, n): self.said += bytes(p[:n])

    def hear(self, bs):
        for a, v in bs: lib.update_heard(self.u, a, v)

    def packet(self, command, data):
        self.n = self.n + 1 & 255
        b = bytes([ord(command), self.n]) + struct.pack("<H", len(data)) + data
        b += struct.pack("<I", zlib.crc32(b))
        return [(0x10, b[0])] + [(0, x) for x in b[1:]]

    def answer(self):
        a, self.said = self.said, b""
        if not a: return None
        n = struct.unpack_from("<H", a, 3)[0]
        assert a[0] == 0xC3 and a[2] == self.n and len(a) == 5 + n + 4 and zlib.crc32(a[1:-4]) == struct.unpack("<I", a[-4:])[0], "a wrong answer"
        return a[5], a[6:-4]

    def ask(self, command, data=b"", want=OK):
        self.hear(self.packet(command, data))
        r = self.answer()
        if self.dead: raise EOFError
        assert r and r[0] == want, f"{command} {data[:8].hex()}: {r}, not {want}"
        return r[1]


def sums(k, at, n):
    r = b""
    while n:
        m = min(n, 256)
        r += k.ask("S", struct.pack("<HH", at, m))
        at, n = at + m, n - m
    return struct.unpack(f"<{len(r) // 4}I", r)


def update(k, part, want, start, keep=()):
    """As the clock will do it: only what differs, the first sector last"""
    at, end = (0, SNES) if part == 0 else (SNES, LOAD)
    has = sums(k, at // SECTOR, (end - at) // SECTOR)
    todo = [s for s in range(at, end, SECTOR) if s not in keep and has[(s - at) // SECTOR] != zlib.crc32(want[s:s + SECTOR])]
    i = k.ask("I")
    if not todo and i[1] >> part & 1 and struct.unpack_from("<I", i, 4 + 4 * part)[0] == start: return
    k.ask("O", bytes([part]))
    for s in todo[1:] + todo[:1]: k.ask("W", struct.pack("<I", s) + want[s:s + SECTOR])
    k.ask("C", struct.pack("<BI", part, start))


tried = {}
def starts(image, want, where):
    """Power on: the boot ROM, then the loader. want: what may start, by name"""
    head = image[:SECTOR]
    # no block: the ROM's boot mode over USB, as on an empty chip. A whole one must lead to the loader
    at = head.find(struct.pack("<I", 0xFFFFDED3))
    whole = at >= 0 and head[at:at + 20].hex() == "d3deffff42012110ff01000000000000793512ab"
    if not whole:
        assert "boot mode" in want, f"{where}: the boot ROM finds nothing to start"
        return "boot mode"
    assert struct.unpack_from("<I", head, 4)[0] == LOADER + 17, f"{where}: it starts into nothing"
    key = (head[:8], image[LOAD:])
    if key not in tried: tried[key] = loader.run(0, lambda us: (0, 0), image)[1]
    sid = struct.unpack_from("<I", image, NOTES + 4)[0]
    got = "the updater" if tried[key] == loader.updater[1] else "the SID" if tried[key] == sid else hex(tried[key] or 0)
    assert got in want, f"{where}: {got} starts"
    return got


flash, base = open(flash_bin, "rb").read(), open(base_bin, "rb").read()
sid_start = lambda b: struct.unpack_from("<I", b, 4)[0]
assert blocks(flash) == [(0x138, [0x42])] and flash[NOTES:NOTES + 16] == note(sid_start(base))
new_snes = bytearray(flash); new_snes[SNES + 0x3000:SNES + 0xB000] = rnd.randbytes(0x8000)
snes_start = struct.unpack_from("<I", flash, SNES + 4)[0]


def cuts(name, part, have, want, start, may):
    k = Sidkick(have); update(k, part, want, start)
    assert k.image() == want, f"{name}: not as it shall be"
    assert all(s * SECTOR < LOAD or s * SECTOR == NOTES + part * SECTOR for s in k.touched), "the loader or the updater was written"
    n, seen = k.ops, {}
    for cut in range(1, n + 1):
        k = Sidkick(have, cut)
        try: update(k, part, want, start); assert False, "no cut"
        except EOFError: pass
        half = k.image()
        got = starts(half, may, f"{name}, cut off at {cut} of {n}")
        seen[got] = seen.get(got, 0) + 1
        if got == "the SID" and part == 0: assert half[:SNES] in (have[:SNES], want[:SNES]), f"{name}, cut at {cut}: half a SID starts"
        if loader_snes(half): assert half[SNES:LOAD] in (have[SNES:LOAD], want[SNES:LOAD]), f"{name}, cut at {cut}: half of ours would start"
        if got == "boot mode": continue         # over USB only: flash.py
        k = Sidkick(half); update(k, part, want, start)
        assert k.image() == want, f"{name}: once more after a cut at {cut}: not as it shall be"
    print(f"{name}: right, also after each of {n} cuts; then starts: " + ", ".join(f"{a} {b}" for a, b in seen.items()))


def loader_snes(b): return struct.unpack_from("<I", b, NOTES + SECTOR)[0] == 0x45544F4E and b[NOTES + SECTOR:NOTES + SECTOR + 16] == note(struct.unpack_from("<I", b, NOTES + SECTOR + 4)[0])


cuts("our firmware anew", 1, flash, bytes(new_snes), snes_start, ("the SID",))
for path in others[:1]:
    o = open(path, "rb").read()
    other = start_sector(o) + o[SECTOR:SNES] + flash[SNES:NOTES] + note(sid_start(o)).ljust(SECTOR, b"\xff") + flash[NOTES + SECTOR:]
    cuts("another version of its own", 0, other, flash, sid_start(base), ("the SID", "the updater", "boot mode"))
    k = Sidkick(flash); update(k, 0, other, sid_start(o), keep=(0x3000,))
    assert k.image()[0x3000:0x4000] == flash[0x3000:0x4000] and k.image()[0x4000:] == other[0x4000:], "its settings weren't kept"

# what it must refuse
k = Sidkick(flash)
W = lambda at, d: struct.pack("<I", at) + d
for at in (0, 0x5000, SNES): k.ask("W", W(at, flash[at:at + SECTOR]), CLOSED)
k.ask("O", b"\0"); k.ask("O", b"\1")
for at in (LOAD, NOTES, NOTES + SECTOR, UPDATER, 0x1FF000, 0x200000, 0xFFFFF000, 0x10000000, 0x5001, 0x5100): k.ask("W", W(at, bytes(SECTOR)), PLACE)
k.ask("W", W(0, base[:SECTOR]), WRONG)                                  # leads past the loader
k.ask("W", W(0, flash[:0x144] + base[0x144:SECTOR]), WRONG)             # its block leads on
k.ask("W", W(0, b"\xff" * SECTOR), WRONG)
k.ask("C", struct.pack("<BI", 0, LOADER + 17), WRONG)
k.ask("C", struct.pack("<BI", 0, sid_start(base) - 1), WRONG)
k.ask("C", struct.pack("<BI", 1, snes_start + 2), WRONG)
k.ask("C", struct.pack("<BI", 2, snes_start), PLACE); k.ask("O", b"\2", PLACE)
k.ask("S", struct.pack("<HH", 0, 257), PLACE); k.ask("S", struct.pack("<HH", 511, 2), PLACE)
k.ask("R", struct.pack("<IH", 0x1FFFFF, 2), PLACE); k.ask("R", struct.pack("<IH", 0, 1025), PLACE); k.ask("R", struct.pack("<IH", 0xFFFFFFFF, 1), PLACE)
k.ask("Q", b"", UNKNOWN); k.ask("W", b"1234", UNKNOWN); k.ask("I", b"1", UNKNOWN)
assert k.ask("R", struct.pack("<IH", 0x1FFC00, 1024)) == flash[0x1FFC00:]
assert k.ask("I")[:2] == b"\1\0" and k.touched == {NOTES // SECTOR, NOTES // SECTOR + 1}
k.stuck = True; k.ask("W", W(0x5000, bytes(SECTOR)), BROKEN)            # a flash that doesn't take it
assert k.light() == FAILED
# the LED: questions leave it, green only when there is a SID to start
k = Sidkick(flash); k.ask("I"); k.ask("S", struct.pack("<HH", 0, 256)); assert k.light() == WAITS
k.ask("O", b"\1"); assert k.light() == WRITES
k.ask("W", W(0, flash[:SECTOR]), CLOSED); assert k.light() == FAILED
k.ask("W", W(SNES, flash[SNES:SNES + SECTOR])); assert k.light() == WRITES
k.ask("C", struct.pack("<BI", 1, snes_start)); assert k.light() == DONE
k.ask("O", b"\0"); k.ask("C", struct.pack("<BI", 1, snes_start)); assert k.light() == WRITES
# a bad bus: one write lost, doubled or wrong: never an answer, nothing changed, and the next packet is heard
for _ in range(400):
    k = Sidkick(flash[:NOTES] + b"\xff" * SECTOR + flash[NOTES + SECTOR:])
    p = k.packet("W", W(0x5000, rnd.randbytes(SECTOR))) if rnd.random() < .5 else k.packet("O", b"\1")
    i, how = rnd.randrange(len(p)), rnd.randrange(3)
    if how == 0: del p[i]
    elif how == 1: p.insert(i, p[i])
    else: p[i] = (p[i][0], p[i][1] ^ 1 << rnd.randrange(8))
    k.hear(p)
    if k.ops: assert how == 1 and i in (0, len(p) - 2), "a broken packet was obeyed"     # (its first or last write twice: it is whole)
    k.said = b""; k.ask("I")
# the SNES' sound, a SID's notes and noise on all addresses but its two do nothing; $FC, $F9 start it anew
k = Sidkick(flash)
for _ in range(300000): k.hear([(rnd.randrange(31), rnd.randrange(256))])
assert not k.ops, "noise changed the flash"
assert not faults, faults[:5]
print("refused: what leads past the loader, the loader, notes and updater, closed parts; broken packets, noise")
