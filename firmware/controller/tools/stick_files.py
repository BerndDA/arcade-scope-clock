#!/usr/bin/env python3
"""Fills the USB stick for the SIDKick, in this Mac, with what serve.py serves, so that the clock gets its files from there
and needs no server. (It can also do that by itself, from make serve over Wi-Fi: src/system/fill.h; HVSC's 60,000 files
are much quicker here.)

    stick_files.py /Volumes/NAME   what is new in server/www (written afresh first, as serve.py --write does), into its folder
                                   scope-clock; away with what no list there names any more
    --only games                   only this list
    --check                        only say what is missing

The files first, the lists last: a list never names a file that isn't there. What is kept in state/ is written as the clock has
it there (src/system/keep.h), and never over what is there already. Standard library only.
"""
import argparse
import errno
import os
import re
import struct
import subprocess
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
WWW = os.path.join(HERE, "../../../server/www")


def ask(root, what, path, data=None):
    """(status, content), as a server would answer"""
    path = os.path.join(root, "scope-clock", path[1:])
    try:
        if what == "GET":
            return 200, read(path)
        if what == "DELETE":
            os.remove(path)
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path + ".new", "wb") as f:
                f.write(data)
            os.replace(path + ".new", path)
        return 204, b""
    except FileNotFoundError:
        return 404, b""
    except OSError as e:
        if e.errno != errno.ENOSPC:
            raise
        return 507, b""


def slots(data):
    """A file as src/system/keep.c has it on the stick: two slots, the first with this"""
    head = b"KEPT" + struct.pack("<II", 1, len(data))
    return (head + struct.pack("<I", zlib.crc32(head + data)) + data).ljust(5120, b"\0")


def names(text):
    """The crc32s in a list, with their sizes"""
    return {m[2].decode(): int(m[1]) for m in re.finditer(rb"^(\d+) ([0-9a-f]{8}) ", text, re.M)}


def read(path):
    with open(path, "rb") as f:
        return f.read()


def stored(status, path):
    if status == 507:
        sys.exit(f"{path}: the stick is full")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("stick")
    p.add_argument("--only")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    if subprocess.run([sys.executable, os.path.join(HERE, "serve.py"), "--write"], stdout=subprocess.DEVNULL).returncode:
        sys.exit("serve.py --write failed")
    if not os.path.isdir(a.stick):
        sys.exit(f"{a.stick}: no such folder")
    # tunes.txt after the further lists it speaks of (tunesaa ...)
    kinds = sorted((f[:-4] for f in os.listdir(WWW) if re.fullmatch(r"[a-z]{1,12}\.txt", f) and f not in ("lists.txt", "sidkick.txt")), key=lambda k: ("tunes", k == "tunes", k) if k.startswith("tunes") else (k, False, k))
    if a.only:
        kinds = [k for k in kinds if k == a.only]
        if not kinds:
            sys.exit(f"{a.only}: no such list")
    sent, files, t0 = 0, 0, time.time()
    for kind in kinds:
        new = read(os.path.join(WWW, kind + ".txt"))
        status, old = ask(a.stick, "GET", f"/{kind}.txt")
        ours, theirs = names(new), names(old) if status == 200 else {}
        more = [c for c in ours if c not in theirs]
        gone = [c for c in theirs if c not in ours]
        print(f"{kind}: {len(ours)} files, {len(more)} new ({sum(ours[c] for c in more) // 1024} KB), {len(gone)} gone", flush=True)
        if a.check or (status == 200 and new == old):
            continue
        for c in more:
            data = read(os.path.join(WWW, kind, c))
            t = time.time()
            stored(ask(a.stick, "PUT", f"/{kind}/{c}", data)[0], f"/{kind}/{c}")
            files, sent = files + 1, sent + len(data)
            if len(data) > 500000:
                print(f"  {c}: {len(data) // 1024} KB, {len(data) / 1024 / (time.time() - t):.0f} KB/s", flush=True)
        stored(ask(a.stick, "PUT", f"/{kind}.txt", new)[0], f"/{kind}.txt")
        for c in gone:
            ask(a.stick, "DELETE", f"/{kind}/{c}")
    # last of all: now the lists there are these (src/system/fill.h)
    if not a.only and not a.check:
        stored(ask(a.stick, "PUT", "/lists.txt", read(os.path.join(WWW, "lists.txt")))[0], "/lists.txt")
    state = os.path.join(WWW, "state")
    for name in sorted(os.listdir(state)) if os.path.isdir(state) and not a.check else ():
        if not name.endswith("-old") and re.fullmatch(r"[a-z0-9-]{1,32}", name) and ask(a.stick, "GET", f"/state/{name}")[0] == 404:
            data = read(os.path.join(state, name))
            stored(ask(a.stick, "PUT", f"/state/{name}", slots(data))[0], f"/state/{name}")
            print(f"state/{name}: copied")
    if files:
        s = time.time() - t0
        print(f"{files} files, {sent // 1024} KB in {s:.0f} s, {sent / 1024 / s:.0f} KB/s")


if __name__ == "__main__":
    main()
