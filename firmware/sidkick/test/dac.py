"""The DAC mode of the SIDKick's own firmware, its own code in an emulated processor: from a sample ($D418) to the word
for the DAC. dac.py 0.30.bin 0.31-as-it-came.bin 0.31-changed.bin: the changed one as loud as 0.30, each of the 256 values."""
import struct
import sys

from unicorn import UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_R1, UC_ARM_REG_R9, UC_ARM_REG_SP, UC_CPU_ARM_CORTEX_M33

SP = 0x20040000
# where the sample is taken and where it goes to the buffer: (from, to), (from, to), the buffer on the stack, bits
OLD = (0x10019ACC, 0x10019AD6), (0x10019CB6, 0x10019CC8), None, 16
NEW = (0x10019A60, 0x10019A6A), (0x100197FE, 0x1001988E), 200, 32


def levels(path, how):
    (a, b), (c, d), buffer, bits = how
    u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M33)
    u.mem_map(0x10000000, 0x200000); u.mem_write(0x10000000, open(path, "rb").read())
    u.mem_map(0x20000000, 0x82000)
    out = []
    for x in range(256):
        u.mem_write(0x20000000, bytes(0x82000))
        u.reg_write(UC_ARM_REG_SP, SP); u.reg_write(UC_ARM_REG_R9, 0); u.reg_write(UC_ARM_REG_R1, 0x1800 | x)
        u.emu_start(a | 1, b)
        u.emu_start(c | 1, d)
        at = SP + (buffer if buffer else 88)
        left, right = struct.unpack("<ii", u.mem_read(at, 8)) if bits == 32 else struct.unpack("<hh", u.mem_read(at, 4))
        if left != right: sys.exit(f"dac.py: sample {x}: left {left}, right {right}")
        out.append(left / 2 ** (bits - 1))
    return out


old, came, changed = levels(sys.argv[1], OLD), levels(sys.argv[2], NEW), levels(sys.argv[3], NEW)
print(f"the DAC mode, loudest sample: 0.30 {max(map(abs, old)):.6f} of full scale, 0.31 as it came {max(map(abs, came)):.6f}, changed {max(map(abs, changed)):.6f}")
if changed != old or old[0] != -0.5 or old[128]: sys.exit("dac.py: WRONG, not as loud as 0.30")
