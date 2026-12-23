#!/usr/bin/env python3
"""The clock's files from a server in the home network (docs/network-files-plan.md): writes them with an index for
each kind into a folder, then serves it over HTTP until Ctrl+C.

    serve.py [FILE or FOLDER ...]   without any: tunes/ and build/comics.bin
    --out DIR      the folder (default: build/www at the repo's root, not in git)
    --port N       default 8766
    --write        only write the folder: any web server can serve it, on a NAS for example

What the clock asks for:
    /tunes.txt           "SCOPE1 <files>", then a line for each: bytes, crc32 (8 hex digits), name
    /tunes/<crc32>       the file; a changed file has another address, so an old index never gets a wrong one
The kinds and names are tools/store.py's. The comics come one by one, each as a pack of its own (comic.c reads it
like the whole). SNES songs aren't served yet. No login: whoever is in the network can read it all. Standard
library only.
"""
import argparse
import functools
import http.server
import os
import re
import socket
import struct
import sys
import zlib

import store

HERE = os.path.dirname(os.path.abspath(__file__))
CONTROLLER = os.path.dirname(HERE)
OUT = os.path.join(CONTROLLER, "..", "..", "build", "www")
DEFAULT = [os.path.join(CONTROLLER, "tunes"), os.path.join(CONTROLLER, "build", "comics.bin")]
MAGIC = "SCOPE1"


def split_comics(pack):
    """{label: a pack with this comic alone} (the format: ../common/scope/comic.c)"""
    if len(pack) < 8 or pack[:4] != b"CMX2":
        raise store.Failed("an old comics pack: make comics again")
    count = struct.unpack_from("<H", pack, 4)[0]
    if len(pack) < 8 + 4 * count:
        raise store.Failed("the comics pack is cut off")
    at = list(struct.unpack_from(f"<{count}I", pack, 8)) + [len(pack)]
    out = {}
    for a, b in zip(at, at[1:]):
        if not 8 + 4 * count <= a < b - 3 or b > len(pack):
            raise store.Failed("the comics pack is damaged")
        num, n = struct.unpack_from("<HB", pack, a)
        title = pack[a + 3:a + 3 + n].decode("utf-8", "replace")
        out[f"{num} {title}".strip()] = b"CMX2" + struct.pack("<HHI", 1, 0, 12) + pack[a:b]
    return out


def collect(paths):
    """{kind: {label: data}}, and how many files were left out"""
    files, bad = store.read_files(paths)
    kinds = {}
    for name, data in files.items():
        kind, label = name.split("/", 1)
        if kind == "spc":
            print(f"{name}: SNES songs aren't served yet, left out")
            bad += 1
        elif name == "comics/comics":
            kinds.setdefault(kind, {}).update(split_comics(data))
        else:
            kinds.setdefault(kind, {})[label] = data
    return kinds, bad


def replace(path, data):
    """Whole or not at all: the clock may be reading"""
    with open(path + ".new", "wb") as f:
        f.write(data)
    os.replace(path + ".new", path)


def order(label):
    """By name; comics by number"""
    return [(0, int(p), "") if p.isdigit() else (1, 0, p.lower()) for p in re.findall(r"\d+|\D+", label)]


def write(out, kinds):
    """The files first, then the index, then away with what no index names any more"""
    os.makedirs(out, exist_ok=True)
    for kind, files in kinds.items():
        folder = os.path.join(out, kind)
        os.makedirs(folder, exist_ok=True)
        lines, crcs = [], {}
        for label in sorted(files, key=order):
            data = files[label]
            crc = f"{zlib.crc32(data):08x}"
            if crcs.setdefault(crc, data) != data:
                raise store.Failed(f"{kind}/{label}: the same crc32 as another file")
            replace(os.path.join(folder, crc), data)
            plain = "".join(c if " " <= c <= "~" else "?" for c in label)
            lines.append(f"{len(data)} {crc} {plain}\n")
        replace(os.path.join(out, kind + ".txt"), (f"{MAGIC} {len(lines)}\n" + "".join(lines)).encode("ascii"))
        for old in os.listdir(folder):
            if re.fullmatch(r"[0-9a-f]{8}", old) and old not in crcs:
                os.remove(os.path.join(folder, old))
        print(f"  {kind}: {len(files)} files, {sum(map(len, files.values())) // 1024} KB, "
              f"the largest {max(map(len, files.values()))} bytes")
    # a kind that isn't served any more: only what this script wrote
    for name in os.listdir(out):
        kind, ext = os.path.splitext(name)
        if ext != ".txt" or kind in kinds:
            continue
        with open(os.path.join(out, name), "rb") as f:
            if not f.read(len(MAGIC) + 1) == MAGIC.encode() + b" ":
                continue
        os.remove(os.path.join(out, name))
        folder = os.path.join(out, kind)
        for old in os.listdir(folder) if os.path.isdir(folder) else ():
            if re.fullmatch(r"[0-9a-f]{8}", old):
                os.remove(os.path.join(folder, old))


def address():
    """This computer's in the home network; nothing is sent"""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(("192.0.2.1", 9))
            return s.getsockname()[0]
        except OSError:
            return "127.0.0.1"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("files", nargs="*")
    p.add_argument("--out", default=OUT)
    p.add_argument("--port", type=int, default=8766)
    p.add_argument("--write", action="store_true")
    a = p.parse_args()

    paths = a.files or [f for f in DEFAULT if os.path.exists(f)]
    if not paths:
        raise store.Failed("no files: .sid files in tunes/, make comics, or name some")
    kinds, _ = collect(paths)
    if not kinds:
        raise store.Failed("no file to serve")
    out = os.path.realpath(a.out)
    print(out)
    write(out, kinds)
    if a.write:
        return
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=out)
    with http.server.ThreadingHTTPServer(("", a.port), handler) as server:
        print(f"http://{address()}:{server.server_port}/ (Ctrl+C stops); on the clock, once: "
              f"@server {address()}{'' if server.server_port == 8766 else f':{server.server_port}'}", flush=True)
        server.serve_forever()


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (store.Failed, OSError) as e:
        sys.exit(f"serve: {e}")
    except KeyboardInterrupt:
        print()
