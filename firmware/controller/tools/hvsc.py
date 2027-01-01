#!/usr/bin/env python3
"""All tunes of the High Voltage SID Collection that the clock plays, for its random order (make hvsc):

    hvsc.py FOLDER      a local copy (its C64Music, from hvsc.c64.org)

Each tune runs for 10 s in the clock's C64 emulator on the Mac (../common/c64, build-host/sid_test); those that stay silent,
hang or aren't for it (BASIC) are left out. The others go straight into server/www, in LISTS lists with a folder each,
tunesaa.txt, tunesab.txt ...: the clock has room for one list of 1,024, and a folder on the USB stick shouldn't hold 60,000.
Which list a tune is in comes from its crc32, so each is a mixture, and a new HVSC changes only what is new in it.
serve.py leaves them alone and writes their number into tunes.txt: run it afterwards (make serve, make stick).
"""
import concurrent.futures
import os
import re
import subprocess
import sys
import zlib

from serve import FURTHER, MAGIC, OUT, TUNE_MAX, replace

TEST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../common/c64/build-host/sid_test")
LISTS, LIST_MAX = 128, 1024        # REMOTE_MAX in src/system/remote.h


def plays(path):
    r = subprocess.run([TEST, path], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    return r.stdout.startswith(b"OK ")


def main():
    if len(sys.argv) != 2 or not os.path.isdir(sys.argv[1]):
        sys.exit(__doc__)
    paths = sorted(os.path.join(d, f) for d, _, fs in os.walk(sys.argv[1]) for f in fs if f.lower().endswith(".sid"))
    if not paths:
        sys.exit(f"{sys.argv[1]}: no tunes in it")
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        good = [p for p, ok in zip(paths, pool.map(plays, paths)) if ok]
    print(f"{len(good)} of {len(paths)} tunes play")

    lists, size = [{} for _ in range(LISTS)], 0
    for path in good:
        with open(path, "rb") as f:
            data = f.read()
        crc = zlib.crc32(data)
        its = lists[crc % LISTS]
        if crc not in its:                          # (the same tune twice, or, once in a blue moon, another with its crc32)
            its[crc] = (path, len(data))
            size += len(data)
    if max(map(len, lists)) > LIST_MAX:
        sys.exit(f"a list of {max(map(len, lists))} tunes, the clock takes {LIST_MAX}: more LISTS")

    names = []
    for i, its in enumerate(lists):
        kind = f"tunes{chr(97 + i // 26)}{chr(97 + i % 26)}"
        folder = os.path.join(OUT, kind)
        os.makedirs(folder, exist_ok=True)
        there, text = set(os.listdir(folder)), f"{MAGIC} {len(its)}\n"
        for crc, (path, n) in its.items():
            name = f"{crc:08x}"
            if name not in there:
                with open(path, "rb") as f:
                    replace(os.path.join(folder, name), f.read())
            text += f"{n} {name} {os.path.basename(path).encode('ascii', 'replace').decode()[:TUNE_MAX]}\n"
        replace(os.path.join(OUT, kind + ".txt"), text.encode())
        for old in there - {f"{c:08x}" for c in its}:
            if re.fullmatch(r"[0-9a-f]{8}", old):
                os.remove(os.path.join(folder, old))
        names.append(kind + ".txt")
    for f in os.listdir(OUT):                       # of a run with more lists
        if re.fullmatch(FURTHER + r"\.txt", f) and f not in names:
            os.remove(os.path.join(OUT, f))
    print(f"{sum(map(len, lists))} different ones, {size // 1000000} MB, in {LISTS} lists of {min(map(len, lists))} to {max(map(len, lists))}")


if __name__ == "__main__":
    main()
