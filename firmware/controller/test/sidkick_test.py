"""An update of the SIDKick from the Mac's tool to its flash, all of it as it is but the hardware (sidkick_host.c): all goes
right, on a bad bus, too, and after every cut; what the Mac does wrong does no harm. sidkick_test.py LIB FLASH.bin BASE.bin OTHER.bin"""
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
OFF, FETCHES, CALLS, READY, WRITES, DONE, FAILED = range(7)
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
# The SIDKick's own firmware: another version on the chip, with settings it saved
from image import note, start_sector                            # noqa: E402
base, other = (Path(a).read_bytes() for a in sys.argv[3:5])
saved = (b"\0\x0c\1" + rnd.randbytes(253)).ljust(4096, b"\xff")
def with_settings(b, s): return b[:0x3000] + s + b[0x4000:]
old = start_sector(other) + other[0x1000:0x100000] + flash[0x100000:0x1F1000] + note(struct.unpack_from("<I", other, 4)[0]).ljust(4096, b"\xff") + flash[0x1F2000:]
known = [base, other]
p = start(with_settings(old, saved)); told = []
assert bus.run(p, "sid", flash, told.append, known) and chip() == with_settings(flash, saved), "another version"
print(f"its own firmware: {told}"); assert look(1) == look(2); ends("another version")
assert not bus.run(p, "sid", flash, quiet, known); ends("the same version")
bus.run(p, "sid", old, quiet, known); assert chip() == with_settings(old, saved), "and back"; ends("and back")
bus.run(p, "sid", flash, quiet, known, True); assert chip() == flash, "the file's settings"; ends("the file's settings")
bad = with_settings(old, saved[:300] + b"x" + saved[301:]); p = start(bad); bus.run(p, "sid", flash, quiet, known); assert chip() == flash, "what isn't settings was kept"
strange = bytearray(old); strange[0x19005] ^= 1; p = start(bytes(strange))
try: bus.run(p, "sid", flash, quiet, known); sys.exit("an unknown firmware was replaced")
except bus.Failed as e: assert "nothing was written" in str(e), e
assert chip() == strange; wait(20)
p = start(with_settings(old, saved), lose=20000); bus.run(p, "sid", flash, quiet, known); assert chip() == with_settings(flash, saved) and look(6), "on a bad bus"
for cut in (1, 2, 30, 200, 380):
    p = start(with_settings(old, saved), cut)
    try: bus.run(p, "sid", flash, quiet, known); sys.exit("no cut")
    except bus.Failed: pass
    half = chip(); assert half[0x1F1000:0x1F2000] == b"\xff" * 4096 or cut == 1, f"cut at {cut}: it says it is whole"
    bus.run(start(half), "sid", flash, quiet, known); assert chip() == with_settings(flash, saved), f"once more after a cut at {cut}"
# the Mac goes away in the middle: there is no SID, the updater waits, and our firmware can still be sent
p = start(with_settings(old, saved)); k = bus.Clock(p); k.ask("O", b"\0"); wait(25)
assert look(0) == FAILED and look(3) == 3, "the updater doesn't wait"
bus.run(p, "snes", new, quiet); assert chip()[0x100000:0x1F0000] == new[0x100000:0x1F0000]
bus.run(p, "sid", flash, quiet, known); assert chip()[:0x100000] == with_settings(flash, saved)[:0x100000]; ends("the SID again")
print("its own firmware: settings kept, an unknown one left alone, cut off, the Mac gone: right")
# ---- From the server, without the Mac (sidkick_server.c)
def file_of(b): d = b[0x100000:0x1F0000].rstrip(b"\xff"); return d.ljust(-(-len(d) // 4096) * 4096, b"\xff")
def served(d, good=0, broken=0, line=None):
    lib.t_server((line or f"SCOPE1 1\n{len(d)} {zlib.crc32(d):08x} OURS\n").encode(), d, len(d), good, broken)
def load(phase=DONE):
    """Until it ends; what the clock says about it"""
    lib.t_said(c.create_string_buffer(1 << 20), 1 << 20)
    assert lib.t_from_server()
    t = lib.t_now()
    while look(0) not in (DONE, FAILED):
        lib.t_frame(); assert lib.t_now() - t < 120, f"it hangs in phase {look(0)}"
    b = c.create_string_buffer(1 << 20); k = lib.t_said(b, len(b)); text = b.raw[:k].decode()
    assert look(0) == phase, text
    return lib.t_now() - t, text
new = bytearray(new); new[0x100008:0x100010] = rnd.randbytes(8); new[0x127000] ^= 1; new = bytes(new)      # the first sector, too, the last that is written; and one far behind
served(file_of(new)); start(flash); took, text = load()
assert chip() == new and look(1) == look(2) == 10 and not look(5) and "written and compared" in text, text; ends("from the server")
print(f"from the server: {len(file_of(new)) // 1024} KB, {look(1)} sectors differ, {took:.1f} s, by {look(12)} fetches")
took, text = load(); assert chip() == new and "nothing written" in text and look(12) == 3 and not look(1); ends("nothing new"); print(f"  nothing new: {took:.1f} s")
start(flash, running=1); load(); assert chip() == new; ends("from the SNES")
# much longer than before, and back: what is behind it is empty again
long = bytearray(new); long[0x100000 + len(file_of(new)):0x1F0000] = rnd.randbytes(0xF0000 - len(file_of(new))); long = bytes(long)
served(file_of(long)); start(flash); took, _ = load(); assert chip() == long; ends("960 KB"); print(f"  960 KB: {took:.1f} s")
served(file_of(new)); load(); assert chip() == new; ends("shorter again")
p = start(flash, lose=5000); load(); assert chip() == new and look(6); ends("a bad bus")
# a network that breaks off, in the first time and in the second; one that stays away
for good, broken in ((0, 2), (1, 2), (0, 5)):
    served(file_of(new), good, broken); start(flash); took, text = load(); assert chip() == new, text; assert look(12) == 2 + broken, look(12); ends("a bad network"); print(f"  {broken} of the fetches after {good} broken off: {took:.1f} s")
served(file_of(new), 0, -1); start(flash); was = look(9); _, text = load(FAILED); assert chip() == flash and "THE SERVER IS GONE" in text; assert look(7) and look(3) == 0; wait(13); assert look(8)
served(file_of(new), 1, -1); start(flash); _, text = load(FAILED); assert "THE SERVER IS GONE" in text; half = chip(); ends("the server is gone", FAILED)
assert half[:0x100000] == flash[:0x100000] and half[0x1F2000:0x1F2010] == b"\xff" * 16, "half written, and called whole"
served(file_of(new)); load(); assert chip() == new; ends("and back")
# the clock has just started: no Wi-Fi yet, or nothing gets through at first; there is none
lib.t_wifi.argtypes = c.c_double, c.c_int, c.c_int
for wifi, mute in ((12, 0), (0, 2), (25, 1)):
    start(flash); lib.t_wifi(wifi, 0, mute); took, text = load(); assert chip() == new and took > wifi, text; ends("waits for the Wi-Fi"); print(f"  the Wi-Fi after {wifi} s, {mute} lists without an answer: {took:.1f} s")
for wifi, off, mute, why in ((60, 0, 0, "NO WI-FI"), (0, 1, 0, "NO WI-FI"), (0, 0, 3, "NO SERVER")):
    start(flash); lib.t_wifi(wifi, off, mute); took, text = load(FAILED); assert chip() == flash and why in text and took < 45, text; wait(70)
lib.t_wifi(0, 0, 0)
# files that aren't right: nothing is written, the SIDKick isn't even called
d = file_of(new); bad = d[:9000] + b"?" + d[9001:]
for what, line, data in (("404", "", d), ("no list", "hello", d), ("another crc32", f"SCOPE1 1\n{len(d)} {zlib.crc32(d):08x} OURS\n", bad), ("another size", f"SCOPE1 1\n{len(d) - 4096} {zlib.crc32(d):08x} OURS\n", d),
                         ("half a sector", None, d[:-100]), ("too long", f"SCOPE1 1\n{0xF1000} {zlib.crc32(d):08x} OURS\n", d), ("not for its place", None, flash[:0x8000])):
    served(data, line=line) if line != "" else lib.t_server(b"", data, len(data), 0, 0)
    start(flash); _, text = load(FAILED); assert chip() == flash and look(3) == 0 and look(7), what
    print(f"  {what}: {text.strip().splitlines()[-1]}")
# cut off at every step, then once more
served(file_of(new)); n = 0
for cut in range(1, 400):
    start(flash, cut)
    assert lib.t_from_server(); t = lib.t_now()
    while look(0) not in (DONE, FAILED) and lib.t_now() - t < 60: lib.t_frame()
    if look(0) == DONE: break
    half = chip(); assert half[:0x100000] == flash[:0x100000] and half[0x1F0000:0x1F2000] == flash[0x1F0000:0x1F2000]
    assert half[0x1F2000:0x1F2010] == b"\xff" * 16 or half == flash or half == new, f"cut at {cut}: it says it is whole"
    if cut % 10 == 1: start(half); load(); assert chip() == new, f"once more after a cut at {cut}"
    n += 1
assert n > 100 and chip() == new; print(f"  cut off at {n} places: never called whole, once more: right")
# left while it fetches; not while it writes. Packets of the Mac meanwhile go nowhere; the Mac can take over
start(flash); assert lib.t_from_server(); lib.t_frame(); lib.t_frame(); assert look(0) == FETCHES and not look(10) and look(11)
lib.t_leave(); assert not look(11) and look(0) == OFF and chip() == flash
p = start(flash); assert lib.t_from_server()
while look(0) != WRITES: lib.t_frame(); assert look(0) in (FETCHES, CALLS) or look(10)
b = b"W\1" + struct.pack("<H", 4100) + b"m" * 4100; p.write(b"\x10" + b + struct.pack("<I", zlib.crc32(b)))
while look(0) == WRITES: lib.t_frame()
assert look(0) == DONE and chip() == new; ends("the Mac meanwhile")
bus.run(p, "snes", flash, quiet); assert chip() == flash; ends("the Mac again")
print("from the server: right")
# no updater in the chip, the loader's first version: it says so, and the SID is back
p = start(flash[:0x1F0000] + b"\xff" * 0x10000)
try: bus.run(p, "snes", new, quiet); sys.exit("an answer from nobody")
except bus.Failed as e: assert "NO ANSWER" in str(e), e
ends("no updater", FAILED)
print("the clock's end of an update: right")
