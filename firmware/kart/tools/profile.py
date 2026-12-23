#!/usr/bin/env python3
"""The console's answer to h (src/profile.c) by function: say.py 20 tN +9 h +8 h | profile.py build/scope_kart.elf"""
import bisect
import collections
import subprocess
import sys

names = [l.split() for l in subprocess.run(["arm-none-eabi-nm", "-n", sys.argv[1]], capture_output=True, text=True, check=True).stdout.splitlines()]
names = [(int(w[0], 16), w[2]) for w in names if len(w) == 3 and w[1] in "tTwW"]
at, sums = [a for a, _ in names], collections.Counter()
for l in sys.stdin:
    w = l.split()
    if len(w) == 3 and w[0] == "h": sums[names[bisect.bisect(at, int(w[1], 16) + 32) - 1][1]] += int(w[2])
    else: print(l, end="")
for name, n in sums.most_common(20): print(f"{100 * n / sum(sums.values()):5.1f} % {name}")
