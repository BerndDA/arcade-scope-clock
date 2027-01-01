#!/usr/bin/env python3
"""sidtest's SID as the SIDKick has it, in an emulated processor, beside the Mac's: the same samples? And how many
instructions a step takes (the SIDKick's cycles are more: memory, branches). sidtest.py build/pico/sidtest.elf FILE.reg ..."""
import os, struct, subprocess, sys
from unicorn import *
from unicorn.arm_const import *
sys.argv, args = sys.argv[:1] + ["--dry"], sys.argv[1:]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) + "/../tools")
import importlib.util
spec = importlib.util.spec_from_file_location("tool", os.path.dirname(os.path.abspath(__file__)) + "/../tools/sidtest.py")
tool = importlib.util.module_from_spec(spec); spec.loader.exec_module(tool)

elf = open(args[0], "rb").read()
nm = os.environ.get("NM", "arm-none-eabi-nm")
sym = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run([nm, args[0]], capture_output=True, text=True, check=True).stdout.splitlines() if len(l.split()) == 3}
u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS); u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M33)
u.mem_map(0x20000000, 0x82000); u.mem_map(0x30000000, 0x100000); u.mem_map(0xe0000000, 0x100000)
off, size, n = struct.unpack_from("<I", elf, 28)[0], *struct.unpack_from("<HH", elf, 42)
for i in range(n):
    kind, at, v, p, filesz, memsz = struct.unpack_from("<6I", elf, off + i * size)
    if kind == 1 and filesz: u.mem_write(p, elf[at:at + filesz])
u.mem_write(0xe000ed88, struct.pack("<I", 0xf00000))

d = lambda a, b: struct.unpack("<d", struct.pack("<II", a, b))[0]
def dret(x): a, b = struct.unpack("<II", struct.pack("<d", x)); u.reg_write(UC_ARM_REG_R0, a); u.reg_write(UC_ARM_REG_R1, b)
def iret(x): u.reg_write(UC_ARM_REG_R0, int(x) & 0xffffffff)
# the chip's double coprocessor, which the emulator doesn't have
ops = {"dadd": lambda a, b: dret(a + b), "dsub": lambda a, b: dret(a - b), "dmul": lambda a, b: dret(a * b), "ddiv": lambda a, b: dret(a / b),
       "d2f": lambda a, b: iret(struct.unpack("<I", struct.pack("<f", a))[0]), "d2iz": lambda a, b: iret(a), "d2uiz": lambda a, b: iret(max(0, a)),
       "dcmpge": lambda a, b: iret(a >= b), "dcmpgt": lambda a, b: iret(a > b), "dcmple": lambda a, b: iret(a <= b), "dcmplt": lambda a, b: iret(a < b), "dcmpun": lambda a, b: iret(a != a or b != b)}
REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3]
def double(uc, at, size, op):
    r = [uc.reg_read(x) for x in REGS]
    if op in ("i2d", "ui2d"): dret(float(r[0] - (r[0] >> 31 << 32) if op == "i2d" else r[0]))
    else: ops[op](d(r[0], r[1]), d(r[2], r[3]))
    uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
for op in (*ops, "i2d", "ui2d"):
    at = sym.get("__wrap___aeabi_" + op)
    if at: u.hook_add(UC_HOOK_CODE, double, op, begin=at & ~1, end=at & ~1)

END = 0x300ffff0
def call(at, regs, more=()):
    for reg, x in zip(REGS, regs): u.reg_write(reg, x)
    sp = 0x300f0000
    u.mem_write(sp, b"".join(struct.pack("<I", x) for x in more))
    u.reg_write(UC_ARM_REG_SP, sp); u.reg_write(UC_ARM_REG_LR, END | 1)
    try: u.emu_start(at | 1, END, timeout=100 * 1000000)
    except UcError as e: raise SystemExit(f"{e} at {u.reg_read(UC_ARM_REG_PC):#x}")
    if u.reg_read(UC_ARM_REG_PC) & ~1 != END: raise SystemExit(f"stopped at {u.reg_read(UC_ARM_REG_PC):#x}")
call(sym["_GLOBAL__sub_I_sidchip_start"], [])

blocks, sizes = {}, {}
def block(uc, at, size, _): blocks[at] = blocks.get(at, 0) + 1; sizes[at] = size
def count():
    import functools
    def instructions(at):
        b, i, k = bytes(u.mem_read(at, sizes[at])), 0, 0
        while i < len(b): i += 4 if b[i + 1] >> 3 in (0x1d, 0x1e, 0x1f) else 2; k += 1
        return k
    return sum(c * instructions(at) for at, c in blocks.items())
mac, bad = tool.mac(), 0
u.hook_add(UC_HOOK_BLOCK, block)
for f in args[1:]:
    w, parts = tool.piece(f, 0.3)
    for model in (0, 1):
        for step in (2, 4, 8):
            u.mem_write(0x30000000, w); blocks.clear()
            call(sym["sidbench"], [0x30000000, len(w) // 4, parts, model], [step, 0x30080000, 0])
            sums = struct.unpack(f"<{parts}i", bytes(u.mem_read(0x30080000, 4 * parts)))
            off = max(abs(a - b) for a, b in zip(sums, mac(w, len(w) // 4, parts, model, step))) / tool.PART
            bad += off > 1
            print(f"{os.path.basename(f)} {('6581', '8580')[model]}, steps of {step}: {off:.2f} of 32768 off, {count() / parts / 10000:.0f} instructions a us")
print("the same" if not bad else f"{bad} are wrong"); sys.exit(bool(bad))
