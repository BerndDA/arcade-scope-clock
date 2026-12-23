#!/usr/bin/env python3
"""The clock's files from a server in the home network (docs/network-files-plan.md): writes them with an index for
each kind into a folder, then serves it over HTTP until Ctrl+C.

    serve.py [FILE or FOLDER ...]   without any: tunes/, build/comics.bin and the SNES songs in build/spc (at the repo's
                                    root) that tools/snes_songs.txt names, in its order
    --out DIR      the folder (default: build/www at the repo's root, not in git)
    --port N       default 8766
    --write        only write the folder: any web server can serve it, on a NAS for example

What the clock asks for:
    /tunes.txt           "SCOPE1 <files>", then a line for each: bytes, crc32 (8 hex digits), name
    /tunes/<crc32>       the file; a changed file has another address, so an old index never gets a wrong one
    /spc/<crc32>         a song of the SNES by itself; its name in the index: GAME/TITLE, a game's one after the other
    /state/<name>        what the clock wants to find again (its scene, ...): PUT stores up to 4 KB, GET reads it. It
                         is in the folder's state/; a server without PUT does, the clock then starts with its clock face
The kinds and names are tools/store.py's. The comics come one by one, each as a pack of its own (comic.c reads it
like the whole). No login: whoever is in the network can read it all, and store a few KB. Standard library only.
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

import spc_album
import store

HERE = os.path.dirname(os.path.abspath(__file__))
CONTROLLER = os.path.dirname(HERE)
OUT = os.path.join(CONTROLLER, "..", "..", "build", "www")
DEFAULT = [os.path.join(CONTROLLER, "tunes"), os.path.join(CONTROLLER, "build", "comics.bin")]
SPC = os.path.join(CONTROLLER, "..", "..", "build", "spc")
SONGS = os.path.join(HERE, "snes_songs.txt")
STATE_MAX, STATES = 4096, 32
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


def song(data):
    """A .spc as the clock wants it, 0x10200 bytes: without what may follow, with the RAM under the boot ROM"""
    if len(data) < 0x10200:
        data = data[:0x10180] + bytes(64) + data[0x100C0:0x10100]
    return data[:0x10200]


def collect(paths):
    """{kind: {label: data}}, and how many files were left out"""
    paths = list(store.in_folders(paths))
    songs = [p for p in paths if p.lower().endswith(".spc")]
    files, bad = store.read_files([p for p in paths if p not in songs])
    kinds, games = {}, {}
    for name, data in files.items():
        kind, label = name.split("/", 1)
        if name == "comics/comics":
            kinds.setdefault(kind, {}).update(split_comics(data))
        else:
            kinds.setdefault(kind, {})[label] = data
    for path in songs:
        with open(path, "rb") as f:
            data = f.read()
        if not spc_album.is_spc(data):
            print(f"{path}: not a song of the SNES, left out")
            bad += 1
            continue
        title = data[0x2E:0x4E].split(b"\0")[0].decode("latin-1").strip() if data[0x23] == 26 else ""
        game = (spc_album.game(data) or "Songs").replace("/", "-")
        games.setdefault(game, []).append((title or store.stem(path), song(data)))
    for game, its in games.items():
        for title, data in its:
            label, k = f"{game}/{title}", 2
            while label in kinds.setdefault("spc", {}):
                label, k = f"{game}/{title} {k}", k + 1
            kinds["spc"][label] = data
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
        for label in files if kind == "spc" else sorted(files, key=order):   # the songs as in their list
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


class Handler(http.server.SimpleHTTPRequestHandler):
    """The folder, and PUT for /state/<name>"""
    def refuse(self, code):
        self.close_connection = True
        self.send_error(code)

    def do_PUT(self):
        name = re.fullmatch(r"/state/([a-z0-9-]{1,32})", self.path)
        size = self.headers.get("Content-Length", "")
        if not name:
            return self.refuse(403)
        if not re.fullmatch(r"\d{1,9}", size) or int(size) > STATE_MAX:
            return self.refuse(413)
        folder = os.path.join(self.directory, "state")
        path = os.path.join(folder, name[1])
        os.makedirs(folder, exist_ok=True)
        if not os.path.exists(path) and len(os.listdir(folder)) >= STATES:
            return self.refuse(507)
        self.connection.settimeout(10)
        data = self.rfile.read(int(size))
        if len(data) != int(size):
            return self.refuse(400)
        replace(path, data)
        self.send_response(204)
        self.end_headers()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("files", nargs="*")
    p.add_argument("--out", default=OUT)
    p.add_argument("--port", type=int, default=8766)
    p.add_argument("--write", action="store_true")
    a = p.parse_args()

    paths = a.files or [f for f in DEFAULT if os.path.exists(f)]
    if not a.files and os.path.isdir(SPC):
        paths += store.listed([SPC], SONGS)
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
    handler = functools.partial(Handler, directory=out)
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
