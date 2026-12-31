"""An update of the SIDKick from the Mac's tool to its flash, all of it as it is but the hardware (sidkick_host.c): all goes
right, on a bad bus, too, and after every cut; what the Mac does wrong does no harm. sidkick_test.py LIB FLASH.bin"""
import ctypes as c
import random
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent / "../../sidkick/tools"))
import bus                                                      # noqa: E402

lib = c.CDLL(sys.argv[1])
lib.t_now.restype = c.c_double
flash = Path(sys.argv[2]).read_bytes()
OFF, CALLS, READY, WRITES, DONE, FAILED = range(6)
rnd = random.Random(27)
new = bytearray(flash); new[0x104000:0x10C000] = rnd.randbytes(0x8000); new = bytes(new)


class Port:
    def write(self, b): lib.t_usb(b, len(b))
    def read(self, seconds):
        lib.t_frame()
        b = c.create_string_buffer(1 << 20)
        n = lib.t_said(b, len(b))
        return b.raw[:n]
    def now(self): return lib.t_now()


def start(image, cut=0, lose=0, running=0):
    lib.t_start(image, cut, lose, running)
    for _ in range(60): lib.t_frame()
    return Port()
def chip():
    b = c.create_string_buffer(len(flash)); lib.t_flash(b); return b.raw
look = lib.t_look


def wait(seconds):
    end = lib.t_now() + seconds
    while lib.t_now() < end: lib.t_frame()


def ends(name, phase=DONE):
    """The clock shows how it ended, and the SIDKick is the SID again"""
    assert look(0) == phase, f"{name}: phase {look(0)}"
    wait(3)
    assert look(3) == 0 and look(7), f"{name}: the SID isn't back ({look(3)}, {look(7)})"
    was = look(9); wait(0.5); assert look(9) > was, f"{name}: the clock's sounds don't reach it"
    wait(12); assert look(8), f"{name}: the card stays"


quiet = lambda s: None
p = start(flash); t = lib.t_now()
told = []
assert bus.run(p, "snes", new, told.append) and chip() == new
print(f"the update: {told}, in all {lib.t_now() - t:.1f} s")
assert look(1) == look(2) == 8 and not look(5), f"progress {look(1)} of {look(2)}, overrun {look(5)}"
ends("the update")
keys = look(4); assert keys == len("\x03\r@sidkick\r"), f"{keys} bytes taken for keys"
assert not bus.run(p, "snes", new, quiet) and chip() == new; ends("once more")
assert not bus.run(p, "look", flash, quiet) and chip() == new; ends("look")
p = start(flash, running=1); bus.run(p, "snes", new, quiet); assert chip() == new; ends("from the SNES")

for lose in (20000, 5000):
    p = start(flash, lose=lose); told = []
    bus.run(p, "snes", new, told.append)
    assert chip() == new and look(6), "a bad bus"
    print(f"one write of {lose} lost, {look(6)} in all: right, {told[-1]}")
    ends("a bad bus")

n = 0
for cut in [1, 2, 3, 20, 77, 130, 134, 135, 136]:         # every step: ../../sidkick/test/update.py
    p = start(flash, cut)
    try: bus.run(p, "snes", new, quiet); assert cut == 136, "no cut"
    except bus.Failed as e: n += 1; assert "once more" in str(e)
    half = chip()
    assert half[:0x100000] == flash[:0x100000] and half[0x1F0000:0x1F2000] == flash[0x1F0000:0x1F2000], "more than ours was changed"
    bus.run(start(half), "snes", new, quiet); assert chip() == new, f"once more after a cut at {cut}"
print(f"cut off at {n} places: the Mac says so, once more: right")

# the Mac goes away: in the middle of a packet, or after one
p = start(flash); k = bus.Clock(p); k.ask("O", b"\1")
b = b"W\1" + struct.pack("<H", 4100) + bytes(1000); p.write(b"\x10" + b); wait(9)
assert look(0) == FAILED; ends("the Mac is gone", FAILED)
assert chip()[0x1F2000:0x1F2010] == b"\xff" * 16
bus.run(p, "snes", new, quiet); assert chip() == new; ends("and again")
# packets when nobody waits for them: no keys
k0 = look(4); b = b"W\1" + struct.pack("<H", 4100) + b"m" * 4100; p.write(b"\x10" + b + struct.pack("<I", zlib.crc32(b))); wait(1)
assert look(4) == k0 and chip() == new, "a packet was taken for keys"
# no updater in the chip, the loader's first version: it says so, and the SID is back
p = start(flash[:0x1F0000] + b"\xff" * 0x10000)
try: bus.run(p, "snes", new, quiet); sys.exit("an answer from nobody")
except bus.Failed as e: assert "NO ANSWER" in str(e), e
ends("no updater", FAILED)
print("the clock's end of an update: right")
