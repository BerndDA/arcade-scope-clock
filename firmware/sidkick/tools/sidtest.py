#!/usr/bin/env python3
"""The SID's speed on the SIDKick (src/sidtest.c in its RAM), and whether it calculates as the Mac does.
  sidtest.py [--mhz 150] [--flash 0,1] [--step 4] [--seconds 3] [--model 0,1] FILE.reg ...    pieces of tunes, side by side
      (--flash 1: the combined waveforms' tables from the flash, at 67 to 75 MHz)
  sidtest.py --dry FILE.reg ...    only the Mac
  sidtest.py --say "l 1 4" [--say s]    a line to it, its answer
A .reg file: 6 bytes a write, the cycle (4, little-endian), the register, the value."""
import argparse, ctypes, glob, os, select, struct, subprocess, termios, time, tty

HERE = os.path.dirname(os.path.abspath(__file__)) + "/.."
PART, RATE, WRITES, PARTS = 441, 44100, 30000, 1000

def mac():
    fork, out = HERE + "/../sidkick-pico/Source", HERE + "/build/sidbench.so"
    cc = ["-O2", "-w", "-fPIC", "-I" + HERE + "/test/shim", "-I" + HERE + "/src", "-I" + fork, "-I" + fork + "/reSID16"]
    subprocess.run(["clang", "-c", *cc, HERE + "/src/sidbench.c", "-o", HERE + "/build/sidbench.o"], check=True)
    subprocess.run(["clang++", "-std=gnu++17", "-shared", *cc, "-DVERSION=\"0.16\"", HERE + "/src/sidchip.cc", HERE + "/build/sidbench.o",
                    *[f"{fork}/reSID16/{n}.cc" for n in ("sid", "voice", "wave", "envelope", "filter", "extfilt", "pot", "version")], "-o", out], check=True)
    lib = ctypes.CDLL(out)
    def run(piece, n, parts, model, step):
        sums = (ctypes.c_int32 * parts)()
        lib.sidbench(piece, n, parts, ctypes.c_bool(bool(model)), step, sums, None)
        return list(sums)
    return run

def piece(name, seconds):
    out, last, end = bytearray(), 0, int(seconds * 1000000)
    data = open(name, "rb").read()
    for at, reg, val in struct.iter_unpack("<IBB", data[:len(data) // 6 * 6]):
        if at >= end or len(out) // 4 >= WRITES - 64: break
        while at - last > 65535: out += struct.pack("<HBB", 65535, 255, 0); last += 65535
        out += struct.pack("<HBB", at - last, reg, val)
        last = at
    # as far as the writes fit
    if at < end and len(out) // 4 >= WRITES - 64: end = at
    return bytes(out), max(1, min(PARTS, end * RATE // 1000000 // PART))

class Chip:
    def __init__(self):
        out = subprocess.run(["ioreg", "-r", "-c", "IOUSBHostDevice", "-l", "-w", "0"], capture_output=True, text=True).stdout
        name = port = None
        for line in out.splitlines():
            if '"USB Product Name"' in line: name = line.split('"')[3]
            if '"IOCalloutDevice"' in line and name == "SIDKick sidtest": port = line.split('"')[3]
        if not port: raise SystemExit("no SIDKick with sidtest on USB")
        self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY)
        tty.setraw(self.fd); termios.tcflush(self.fd, termios.TCIOFLUSH)
        self.rest = b""
    def ask(self, text, data=b"", wait=60):
        os.write(self.fd, text.encode() + b"\n")
        for i in range(0, len(data), 1024): os.write(self.fd, data[i:i + 1024])
        end = time.time() + wait
        while time.time() < end:
            while b"\n" in self.rest:
                line, self.rest = self.rest.split(b"\n", 1)
                if line[:1] == text[:1].encode(): return line.decode().strip()
            if select.select([self.fd], [], [], 0.5)[0]: self.rest += os.read(self.fd, 65536)
        raise SystemExit(f"no answer to {text!r}")

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ints = lambda s: [int(x) for x in s.split(",")]
p.add_argument("--mhz", type=ints, default=[150]); p.add_argument("--flash", type=ints, default=[0]); p.add_argument("--step", type=ints, default=[4])
p.add_argument("--model", type=ints, default=[0, 1]); p.add_argument("--seconds", type=float, default=3)
p.add_argument("--say", action="append"); p.add_argument("--dry", action="store_true"); p.add_argument("files", nargs="*")
a = p.parse_args()
chip = None if a.dry else Chip()
for s in a.say or []: print(chip.ask(s))
if a.files:
    run, todo = mac(), [(os.path.basename(f)[:-4], *piece(f, a.seconds)) for f in a.files]
    theirs = {(n, m, s): run(w, len(w) // 4, parts, m, s) for n, w, parts in todo for m in a.model for s in a.step}
    if a.dry: print(len(theirs), "pieces;", ", ".join(f"{n} {len(w) // 4} writes, {parts / 100} s" for n, w, parts in todo))
    for mhz in a.mhz if chip else []:
        print(chip.ask(f"c {mhz}"))
        for flash in a.flash:
            if flash: flash = {150: 2, 200: 3, 250: 4, 300: 4}[mhz]
            print(chip.ask(f"f {flash}"))
            for step in a.step:
                rows, off = [], 0
                for name, w, parts in todo:
                    for model in a.model:
                        r = chip.ask(f"r {model} {step} {parts} {len(w) // 4}", w).split()[1:]
                        if r[0] in ("no", "only"): raise SystemExit(" ".join(r))
                        us, most, sums = int(r[0]), int(r[1]), list(map(int, r[2:]))
                        d = max(abs(x - y) for x, y in zip(sums, theirs[name, model, step])) / PART
                        off = max(off, d)
                        rows.append((us / (parts * 100), most / 100, name, ("6581", "8580")[model], d))
                rows.sort(reverse=True)
                print(f"{mhz} MHz, tables {'flash / %d' % flash if flash else 'RAM'}, steps of {step}: {sum(r[0] for r in rows) / len(rows):.1f} % of the time on average, "
                      f"{rows[0][0]:.1f} at most, 10 ms of it {max(r[1] for r in rows):.1f} %; beside the Mac {off:.2f} of 32768 off")
                for load, most, name, model, d in rows[:3]: print(f"   {name} {model}: {load:.1f} %, worst 10 ms {most:.1f} %, {d:.2f} off")
