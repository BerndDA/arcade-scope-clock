#!/usr/bin/env python3
"""The modes' shared RAM (link/modes.incl) from the linker's map: how much each part takes, and what sharing saves.
make build prints it."""
import re
import sys

text = open(sys.argv[1]).read()
sym = {n: int(a, 16) for a, n in re.findall(r"^\s+0x([0-9a-f]+)\s+(__mode\w+) = ", text, re.M)}
parts = {n[7:-4]: sym[n] - sym["__mode_%s_data" % n[7:-4]] for n in sym if n.startswith("__mode_") and n.endswith("_end")}
area = sym["__modes_end"] - sym["__modes_start"]
print("modes' shared RAM: %d bytes (%s); apart they would take %d" % (
    area, ", ".join("%s %d" % p for p in sorted(parts.items(), key=lambda p: -p[1])), sum(parts.values())))
