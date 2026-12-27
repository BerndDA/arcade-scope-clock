"""The LED of the SIDKick's own firmware, its own code in an emulated processor: led.py 0.31.bin SID_BUS.C. What the
clock's send_led writes to the bus changes the config's byte 51 and no other, and then the LED gets black, or its colours."""
import re
import struct
import sys

from unicorn import UC_ARCH_ARM, UC_HOOK_MEM_WRITE, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import *

CONFIG, SP, PIO = 0x2001B77C, 0x20040000, 0x50200000
WRITE, LOOP = 0x1001AE40, 0x1001AB5C             # config mode: a write's value has been read; the end of its turn
DEFAULTS, LED, LED_END = 0x1001B968, 0x100198DE, 0x10019930
NAMES = 0x100199C4                                # where the address of the samples' counter stands

u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M33)
image = open(sys.argv[1], "rb").read()
u.mem_map(0x10000000, 0x200000); u.mem_write(0x10000000, image)
u.mem_map(0x20000000, 0x82000); u.mem_map(PIO, 0x1000)
u.reg_write(UC_ARM_REG_SP, SP)
u.reg_write(UC_ARM_REG_LR, 0x10000101)
# its memcpy and memset lie in the flash, too
u.emu_start(DEFAULTS | 1, 0x10000100)
before = bytes(u.mem_read(CONFIG, 64))
assert before[:4] == b"\x01\x0c\x01\x0e" and before[51] == 1, before.hex(" ")

src = open(sys.argv[2]).read()
known = [int(x, 0) for x in re.search(r"led_config\[\] = \{(.*?)\}", src).group(1).split(",")]
first = int(re.search(r"#define LED_FROM (\d+)", src).group(1))


def config(a, v):
    """One write in the config mode; still in it afterwards?"""
    u.reg_write(UC_ARM_REG_SP, SP)
    u.reg_write(UC_ARM_REG_R1, a); u.reg_write(UC_ARM_REG_R3, v)
    u.emu_start(WRITE | 1, LOOP)
    left = u.reg_read(UC_ARM_REG_R2)
    return 0 < left < 0x8000


def send(value):
    ok = config(0x1E, 224 + first) and all(config(0x1D, v) for v in known) and config(0x1D, value)
    if not ok or config(0x1F, 0): sys.exit("led.py: WRONG, not in the config mode, or not out of it")


def lit():
    """What the LED gets at the end of 1024 samples in the DAC mode"""
    sent = []
    h = u.hook_add(UC_HOOK_MEM_WRITE, lambda uc, t, at, n, v, _: sent.append(v) if at == PIO + 20 else None, begin=PIO, end=PIO + 0xFFF)
    u.mem_write(struct.unpack("<I", u.mem_read(NAMES, 4))[0], struct.pack("<I", 1023))
    u.reg_write(UC_ARM_REG_SP, SP)
    u.mem_write(SP + 36, struct.pack("<3I", 0x20 << 24, 0x20 << 24, 0x20 << 24))
    u.emu_start(LED | 1, LED_END)
    u.hook_del(h)
    if len(sent) != 1: sys.exit(f"led.py: WRONG, {len(sent)} words to the LED")
    return sent[0]


for value in 0, 1, 0:
    send(value)
    now = bytes(u.mem_read(CONFIG, 64))
    changed = [i for i in range(64) if now[i] != before[i]]
    if changed != ([] if value else [51]): sys.exit(f"led.py: WRONG, changed: {changed}")
    colour = lit()
    if colour != (0x20202000 if value else 0): sys.exit(f"led.py: WRONG, the LED gets {colour:#x} with {value}")
print("the LED: dark, on and dark again over the bus, no other setting changed")
