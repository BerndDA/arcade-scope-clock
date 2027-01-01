#!/usr/bin/env python3
"""Fills the gamepad's SD card (its folder /scope-clock) over Wi-Fi with what serve.py serves, so that the clock gets its
files from the pad and needs no server:

    pad_files.py             what is new in server/www (written afresh first, as serve.py --write does); away with what
                             no list there names any more. The clock switches the pad's Wi-Fi on (@pad files over USB)
    pad_files.py --at HOST   without the clock on USB: the pad's address, as its serial log says it
    pad_files.py --stick DIR the USB stick for the SIDKick (/Volumes/NAME), its folder scope-clock; what is kept in state/
                             as the clock has it there (src/system/keep.h), and never over what is there already
    pad_files.py --only games   only this list (with --stick or --card, or over Wi-Fi)
    pad_files.py --card DIR  the card in this Mac's reader (/Volumes/NAME): much quicker for HVSC's 60,000 files
    --check                  only say what is missing

The files first, the lists last: a list never names a file that isn't there. The clock's saves (state/) are copied only if the pad
has none; the clock itself keeps them the same in both places. What is stored is signed with the key of
../../common/pad/key.py: it may end up in the clock's flash. Standard library only.
"""
import argparse
import errno
import hashlib
import hmac
import http.client
import io
import os
import re
import struct
import subprocess
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "../../common/pad"), os.path.join(HERE, "../../doom/tools")]
import key
WWW = os.path.join(HERE, "../../../server/www")
PORT = 8766


def address():
    """The clock asks the pad"""
    import select
    import say
    f, end, got = say.port("Arcade Scope Clock"), time.time() + 20, b""
    os.write(f, b"@pad files\r")
    while time.time() < end:
        if select.select([f], [], [], 0.1)[0]:
            got += os.read(f, 4096)
        if m := re.search(rb"pad files: (?:http://([0-9.]+):\d+/|(none[^\r\n]*))\r?\n", got):
            if m[1]:
                return m[1].decode()
            sys.exit(f"the clock: {m[2].decode()}")
    sys.exit("the clock doesn't answer (@pad files)")


def over_wifi(host, what, path, data=None):
    """(status, answer)"""
    head = {}
    if data is not None or what == "DELETE":
        crc = f"{zlib.crc32(data or b''):08x}"
        text = f"{what} {path} {len(data or b'')} {crc}"
        head = {"Content-Length": str(len(data or b"")), "X-Crc32": crc, "X-Sign": hmac.new(key.key(), text.encode(), hashlib.sha256).hexdigest()[:32]}
    for more in (True, True, False):
        c = http.client.HTTPConnection(host, PORT, timeout=15)
        try:
            c.request(what, path, data and io.BytesIO(data), head)      # piece by piece: the timeout is for one, not for all
            r = c.getresponse()
            return r.status, r.read()
        except (OSError, http.client.HTTPException) as e:
            if not more:
                sys.exit(f"the pad at {host} doesn't answer: {e}")
            time.sleep(1)
        finally:
            c.close()


def there(host, path, size):
    """A large file already stored whole, from a run that broke off before its list: only the answer's head is read. (The pad
    checks the crc32 before it gives a file its name)"""
    c = http.client.HTTPConnection(host, PORT, timeout=15)
    try:
        c.request("GET", path)
        r = c.getresponse()
        return r.status == 200 and r.getheader("Content-Length") == str(size)
    except (OSError, http.client.HTTPException):
        return False
    finally:
        c.close()


def on_card(root, what, path, data=None):
    """The same for the card in the Mac"""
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
    if status == 403:
        sys.exit(f"{path}: refused: the pad has another key (build/pad/pad_key.h): flash it from this Mac")
    if status == 507:
        sys.exit(f"{path}: the card is full")
    if status != 204:
        sys.exit(f"{path}: the pad answered {status}{': no SD card?' if status == 503 else ''}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--at")
    p.add_argument("--card")
    p.add_argument("--stick")
    p.add_argument("--only")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    a.card = a.stick or a.card
    if subprocess.run([sys.executable, os.path.join(HERE, "serve.py"), "--write"], stdout=subprocess.DEVNULL).returncode:
        sys.exit("serve.py --write failed")
    if a.card and not os.path.isdir(a.card):
        sys.exit(f"{a.card}: no such folder")
    host = a.card or a.at or address()
    ask = on_card if a.card else over_wifi
    # tunes.txt after the further lists it speaks of (tunesaa ...)
    kinds = sorted((f[:-4] for f in os.listdir(WWW) if re.fullmatch(r"[a-z]{1,12}\.txt", f) and f != "lists.txt"), key=lambda k: ("tunes", k == "tunes", k) if k.startswith("tunes") else (k, False, k))
    if a.only:
        kinds = [k for k in kinds if k == a.only]
        if not kinds:
            sys.exit(f"{a.only}: no such list")
    sent, files, t0 = 0, 0, time.time()
    for kind in kinds:
        new = read(os.path.join(WWW, kind + ".txt"))
        status, old = ask(host, "GET", f"/{kind}.txt")
        if status not in (200, 404):
            stored(status, f"/{kind}.txt")
        ours, theirs = names(new), names(old) if status == 200 else {}
        more = [c for c in ours if c not in theirs]
        gone = [c for c in theirs if c not in ours]
        print(f"{kind}: {len(ours)} files, {len(more)} new ({sum(ours[c] for c in more) // 1024} KB), {len(gone)} gone", flush=True)
        if a.check or (status == 200 and new == old):
            continue
        for c in more:
            data = read(os.path.join(WWW, kind, c))
            if not a.card and len(data) > 500000 and there(host, f"/{kind}/{c}", len(data)):
                print(f"  {c}: {len(data) // 1024} KB, already there", flush=True)
                continue
            t = time.time()
            stored(ask(host, "PUT", f"/{kind}/{c}", data)[0], f"/{kind}/{c}")
            files, sent = files + 1, sent + len(data)
            if len(data) > 500000:
                print(f"  {c}: {len(data) // 1024} KB, {len(data) / 1024 / (time.time() - t):.0f} KB/s", flush=True)
        stored(ask(host, "PUT", f"/{kind}.txt", new)[0], f"/{kind}.txt")
        for c in gone:
            ask(host, "DELETE", f"/{kind}/{c}")
    # last of all: now the lists there are these (src/system/fill.h)
    if a.stick and not a.only and not a.check:
        stored(ask(host, "PUT", "/lists.txt", read(os.path.join(WWW, "lists.txt")))[0], "/lists.txt")
    state = os.path.join(WWW, "state")
    for name in sorted(os.listdir(state)) if os.path.isdir(state) and not a.check else ():
        if not name.endswith("-old") and re.fullmatch(r"[a-z0-9-]{1,32}", name) and ask(host, "GET", f"/state/{name}")[0] == 404:
            data = read(os.path.join(state, name))
            stored(ask(host, "PUT", f"/state/{name}", slots(data) if a.stick else data)[0], f"/state/{name}")
            print(f"state/{name}: copied")
    if files:
        s = time.time() - t0
        print(f"{files} files, {sent // 1024} KB in {s:.0f} s, {sent / 1024 / s:.0f} KB/s")


if __name__ == "__main__":
    main()
