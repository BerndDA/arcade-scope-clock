"""The loader's own code (build/flash.bin) in an emulated Cortex-M33, the chip's registers as plain memory with what it
waits for: which firmware starts, and that the pins and clocks are as the boot ROM left them."""
import struct
import sys

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_MSP, UC_ARM_REG_PC, UC_CPU_ARM_CORTEX_M33

flash, backup = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
FLASH, OURS = 0x10000000, 0x100000
RESETS, CLOCKS, XOSC, WATCHDOG, TIMER, SIO = 0x40020000, 0x40010000, 0x40048000, 0x400D8000, 0x400B0000, 0xD0000000
IO, PADS, TICKS = 0x40028000, 0x40038000, 0x40108000
UPDATER, NOTES = 0x1F3000, 0x1F1000
original, ours, updater = (struct.unpack_from("<II", *a) for a in ((backup,), (flash, OURS), (flash, UPDATER)))
NAMES = {ours[1]: "ours", original[1]: "the original", updater[1]: "the updater"}


def run(reason, bus, image=flash):
    """bus(us): (address, value) on the lines. Returns (stack, start, vtor, us, registers that differ, outputs)"""
    u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M33)
    u.mem_map(FLASH, 0x200000); u.mem_write(FLASH, image)
    u.mem_map(0x20000000, 0x82000)
    u.mem_map(0x40000000, 0x200000); u.mem_map(0xD0000000, 0x10000); u.mem_map(0xE0000000, 0x100000)
    put = lambda a, v: u.mem_write(a, struct.pack("<I", v & 0xFFFFFFFF))
    get = lambda a: struct.unpack("<I", u.mem_read(a, 4))[0]
    put(RESETS, 0x1FFFFFFF); put(WATCHDOG + 8, reason); put(CLOCKS + 0x30, 0)
    for p in range(48): put(IO + 4 + 8 * p, 0x1F); put(PADS + 4 + 4 * p, 0x116)
    t, end, driven = [0], [None], []

    def on_read(uc, kind, a, size, v, d):
        if a == RESETS + 8: put(a, ~get(RESETS))
        elif a == XOSC + 4: put(a, 1 << 31 if get(XOSC) & 0xFFF000 == 0xFAB000 else 0)
        elif a == CLOCKS + 0x38: put(a, 1 << (get(CLOCKS + 0x30) & 3))
        elif a == TIMER + 0x28:
            if get(TICKS + 0x18) & 1 and not get(RESETS) >> 23 & 1: t[0] += 1       # (a read a us: rough, but it goes on)
            put(a, t[0])
        elif a == SIO + 4:
            adr, val = bus(t[0])
            pins = adr << 14 | val
            put(a, sum(1 << p for p in range(30) if pins >> p & 1 and get(PADS + 4 + 4 * p) & 0x140 == 0x40))       # input on, not isolated

    def on_write(uc, kind, a, size, v, d):
        if 0x40000000 <= a < 0x50000000 and a & 0x3000:
            base, how = a & ~0x3000, a >> 12 & 3
            put(base, get(base) | v if how == 2 else get(base) & ~v if how == 3 else get(base) ^ v)
        if 0xD0000000 <= a < 0xD0000100: driven.append(a)

    def on_code(uc, a, size, d):
        if a | 1 in (struct.unpack_from("<I", image, NOTES + 4)[0], original[1], ours[1], updater[1]): end[0] = a | 1; uc.emu_stop()

    u.hook_add(UC_HOOK_MEM_READ, on_read); u.hook_add(UC_HOOK_MEM_WRITE, on_write); u.hook_add(UC_HOOK_CODE, on_code)
    regs = lambda: {a: get(a) for a in [RESETS, CLOCKS + 0x30] + [IO + 4 + 8 * p for p in range(48)] + [PADS + 4 + 4 * p for p in range(48)]}
    before = regs()
    stack, start = struct.unpack_from("<II", image)
    u.reg_write(UC_ARM_REG_MSP, stack)
    u.emu_start(start, 0, count=20_000_000)
    after = regs()
    return u.reg_read(UC_ARM_REG_MSP), end[0], get(0xE000ED08), t[0], [hex(a) for a in before if before[a] != after[a]], driven


fail = 0
def must(name, got, start, vtor):
    global fail
    ok = got[0] == start[0] and got[1] == start[1] and got[2] == vtor and not got[4] and not got[5]
    print(f"{name}: {NAMES.get(got[1], got[1])} after {got[3]} us" + ("" if ok else f"  WRONG: {got}"))
    fail |= not ok


say = lambda us: (0x19 + us // 500 % 4, b"SNES"[us // 500 % 4])
owns = lambda us: (0x19 + us // 500 % 4, b"OWNS"[us // 500 % 4])
updt = lambda us: (0x19 + us // 500 % 4, b"UPDT"[us // 500 % 4])
blank = lambda at, b=flash: b[:at] + b"\xff" * 4096 + b[at + 4096:]


def main():
    snes = FLASH + OURS
    must("power on, the bus says nothing", run(0, lambda us: (0, 0)), ours, snes)
    must("power on, ours isn't whole", run(0, say, blank(NOTES + 4096)), original, 0)
    must("ours hung", run(1, lambda us: (0x18, 15)), original, 0)
    must("ours hung, SNES", run(1, say), ours, snes)
    must("started anew, OWNS", run(2, owns), original, 0)
    must("started anew, OWNS, but the SID isn't whole", run(2, owns, blank(NOTES)), updater, FLASH + UPDATER)
    must("started anew, SNES", run(1, say), ours, snes)
    must("started anew, SNES from the third letter on", run(2, lambda us: say(us + 1200)), ours, snes)
    must("started anew, SNES only after 40 ms", run(1, lambda us: say(us) if us > 40000 else (0x18, 0)), ours, snes)
    must("started anew, nothing", run(2, lambda us: (0x1F, 0xF9)), ours, snes)
    must("started anew, a SID's notes", run(2, lambda us: (us // 7 % 25, us * 37 % 251)), ours, snes)
    must("started anew, SNES, but ours isn't whole", run(1, say, blank(NOTES + 4096)), original, 0)
    upd = FLASH + UPDATER
    must("started anew, UPDT", run(1, updt), updater, upd)
    must("power on, the bus says UPDT", run(0, updt), ours, snes)
    must("started anew, UPDT, and nothing is whole", run(1, updt, blank(NOTES, blank(NOTES + 4096))), updater, upd)
    must("power on, the SID isn't whole", run(0, lambda us: (0, 0), blank(NOTES)), ours, snes)
    must("power on, nothing is whole", run(0, lambda us: (0, 0), blank(NOTES, blank(NOTES + 4096))), updater, upd)
    must("ours hung, the SID isn't whole", run(1, lambda us: (0, 0), blank(NOTES)), updater, upd)
    must("started anew, the SID isn't whole, SNES", run(1, say, blank(NOTES)), ours, snes)
    for i in range(16):
        torn = bytearray(flash); torn[NOTES + i:NOTES + 16] = b"\xff" * (16 - i)
        got = run(0, lambda us: (0, 0), blank(NOTES + 4096, bytes(torn)))
        if got[1] != updater[1]: must(f"the SID's note cut off after {i} bytes", got, updater, upd)
    sys.exit(fail)


if __name__ == "__main__": main()
