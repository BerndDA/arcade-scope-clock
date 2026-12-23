#!/usr/bin/env python3
"""The clock's files (tunes, ROMs, games, comics) over USB, while it runs.

    store.py ls
    store.py put FILE [FILE ...]        the kind from the file: .sid, .gb, .vec, bios.bin, comics.bin, giana.c64, bubble.c64,
                                        .spc (the songs of a game together are one file, which replaces the old one),
                                        frogger.c64, boulder.c64, thrust.c64
    store.py put --as KIND/NAME FILE    or said so
    store.py rm NAME [NAME ...]         as ls shows it; "tunes/*" for all of a kind
    store.py sync KINDS [FILE ...]      exactly these files of these kinds ("vectrex,bios"): new ones there, others gone;
                                        a folder stands for the .sid, .gb, .vec and .spc files in it and below;
                                        --list NAMES.txt: only those a line in there names
    --port /dev/cu.usbmodem...          if more than one is connected (or PORT=...)

A file that is there already isn't sent again. The clock's side: firmware/common/store (store_link.h has the
protocol). Close make monitor and the viewer first: they would take the answers. Standard library only.
"""
import argparse
import fnmatch
import glob
import os
import re
import select
import struct
import sys
import termios
import time
import tty
import zlib

import spc_album
from port_loan import Loan

SECTOR = 4096
LABEL_MAX = 23      # what the menu shows of a cartridge
TUNE_MAX = 45


class Failed(Exception):
    pass


def clean(s):
    return re.sub(r"[^A-Z0-9 !?.:'-]", " ", s.replace("_", " ").upper()).strip()


def stem(path):
    return os.path.splitext(os.path.basename(path))[0]


def gameboy_name(rom, path):
    """The title in its header, or else the file's name; Failed if it isn't a cartridge"""
    if len(rom) < 0x8000:
        raise Failed("too short for a Game Boy ROM")
    x = 0
    for b in rom[0x134:0x14D]:
        x = (x - b - 1) & 255
    if x != rom[0x14D]:
        raise Failed("not a Game Boy ROM (its header's checksum)")
    if rom[0x143] == 0xC0:
        print(f"{path}: for the Game Boy Color only, it won't play")
    raw = rom[0x134:0x144].split(b"\0")[0]
    name = clean("".join(chr(c) for c in raw if 32 <= c < 96))
    return name if len(name) >= 2 else clean(stem(path))


def vectrex_name(rom, path):
    """The title in its header: 'g GCE yyyy' and $80, the music, height, width, y, x, then text to $80"""
    if len(rom) > 0x10000:
        raise Failed("more than 64 KB, too large for the Vectrex")
    if rom[:5] == b"g GCE" and len(rom) > 20:
        end = rom.find(b"\x80", 5)    # (the copyright: "g GCE 1982" and $80 at 10)
        if 0 < end < 20:
            t = rom[end + 7:end + 7 + 40]
            stop = t.find(b"\x80")
            if stop > 0:
                name = re.sub(r"[^A-Z0-9 !?.:'-]", "", t[:stop].decode("latin-1").upper()).strip()
                if len(name) >= 2:
                    return name
    return clean(stem(path))


def name_of(path, data, kinds=()):
    """KIND/NAME in the store"""
    base, ext = os.path.basename(path).lower(), os.path.splitext(path)[1].lower()
    if not data:
        raise Failed("empty")
    if ext == ".sid":
        if data[:4] not in (b"PSID", b"RSID"):
            raise Failed("not a SID tune")
        return "tunes/" + os.path.basename(path).encode("ascii", "replace").decode()[:TUNE_MAX]
    if ext == ".spc":
        if not spc_album.is_spc(data):
            raise Failed("not a song of the SNES")
        return "spc/" + (clean(spc_album.game(data)) or "SONGS")[:TUNE_MAX]
    if ext in (".gb", ".gbc"):
        return "gameboy/" + gameboy_name(data, path)[:LABEL_MAX]
    if base == "comics.bin":
        if data[:3] != b"CMX":
            raise Failed("not a comics pack")
        return "comics/comics"
    if ext == ".c64":
        for game in ("giana", "bubble", "frogger", "boulder", "thrust"):
            if base.startswith(game):
                if data[:8] != b"C64GAME2":
                    raise Failed("not a C64's state")
                return "games/" + game
    if base == "bios.bin":
        if len(data) != 8192:
            raise Failed(f"{len(data)} bytes, a Vectrex BIOS has 8192")
        return "bios/vectrex"
    if ext == ".vec" or "vectrex" in kinds:
        return "vectrex/" + vectrex_name(data, path)[:LABEL_MAX]
    raise Failed("what kind of file? (--as KIND/NAME)")


def in_folders(paths):
    for p in paths:
        if os.path.isdir(p):
            yield from sorted((os.path.join(d, f) for d, _, fs in os.walk(p) for f in fs
                               if f.lower().endswith((".sid", ".gb", ".gbc", ".vec", ".spc"))), key=str.lower)
        else:
            yield p


def read_files(paths, kinds=(), name=None):
    """{name: data}; a file that is none of these is left out, with the reason"""
    files, bad, albums = {}, 0, {}
    for path in in_folders(paths):
        try:
            with open(path, "rb") as f:
                data = f.read()
            n = name or name_of(path, data, kinds)
        except (Failed, OSError) as e:
            print(f"{path}: {e.strerror if isinstance(e, OSError) else e}, left out")
            bad += 1
            continue
        if n.startswith("spc/") and spc_album.is_spc(data):
            albums.setdefault(n, []).append(data)
            continue
        if n in files and files[n] != data:      # two of one title
            k = 2
            while f"{n[:44]} {k}" in files:
                k += 1
            n = f"{n[:44]} {k}"
        files[n] = data
    for n, songs in albums.items():              # a game's songs are one file
        files[n] = spc_album.pack(songs)
    return files, bad


def listed(paths, names):
    """Of these files the ones named in the list, a line each: a part of the path; # a comment. In the list's order"""
    paths, out = list(in_folders(paths)), []
    with open(names) as f:
        for want in (line.split("#")[0].strip() for line in f):
            hit = [p for p in paths if want and want.lower() in p.lower() and p not in out]
            if want and not hit:
                print(f"{want}: no such file")
            out += hit
    return out


def find_port(want):
    if want:
        return want
    ports = sorted(glob.glob("/dev/cu.usbmodem*"))
    if not ports:
        raise Failed("no clock on USB (/dev/cu.usbmodem*)")
    if len(ports) > 1:
        print(f"{ports[0]} (also there: {', '.join(ports[1:])}; PORT=... picks another)")
    return ports[0]


class Clock:
    def __init__(self, port):
        self.loan = Loan(port)                     # from the viewer, until this program ends
        if self.loan.taken:
            raise Failed(f"{port} is in use by {', '.join(self.loan.taken)}: close make monitor, VICE or the viewer")
        self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        tty.setraw(self.fd)
        self.buf = b""
        self.open = False
        self.drain(0.2)
        self.write(b"\x03")                        # the viewer's stream off, as make monitor does
        self.drain(0.2)
        self.write(b"@upload\r")
        a = self.answer(5, "the clock doesn't answer: is it another port (PORT=...), is make monitor or the viewer "
                           "connected, or VICE; does its firmware know @upload (make flash)?")
        if a != "ok store 1":
            raise Failed(f"another version of the store: {a}")
        self.open = True

    def drain(self, seconds):
        end = time.time() + seconds
        while select.select([self.fd], [], [], max(0, end - time.time()))[0]:
            if not os.read(self.fd, 4096) or time.time() > end:
                break
        self.buf = b""

    def write(self, data):
        while data:
            if not select.select([], [self.fd], [], 10)[1]:
                raise Failed("the clock takes nothing more")
            data = data[os.write(self.fd, data):]

    def line(self, seconds, why):
        """The next line that begins with '='; the log's others are passed over"""
        end = time.time() + seconds
        while True:
            while b"\n" in self.buf:
                s, self.buf = self.buf.split(b"\n", 1)
                s = s.strip(b"\r")
                if s.startswith(b"="):
                    return s[1:].decode("ascii", "replace")
            if not select.select([self.fd], [], [], max(0, end - time.time()))[0]:
                raise Failed(why)
            got = os.read(self.fd, 4096)
            if not got:
                raise Failed("the clock is gone")
            self.buf += got

    def answer(self, seconds=20, why="no answer from the clock"):
        s = self.line(seconds, why)
        if s.startswith("err"):
            raise Failed(s[4:])
        return s

    def ask(self, cmd, data=b"", seconds=20):
        self.write(struct.pack("<cc HI".replace(" ", ""), b"S", cmd, len(data), zlib.crc32(data)) + data)
        return self.answer(seconds)

    def list(self):
        """{name: (size, crc)}, and the free bytes"""
        self.write(struct.pack("<ccHI", b"S", b"L", 0, 0))
        files = {}
        while True:
            s = self.line(20, "no answer from the clock")
            if not s.startswith("file "):
                break
            size, crc, name = s[5:].split(" ", 2)
            files[name] = (int(size), int(crc, 16))
        if not s.startswith("ok "):
            raise Failed(s)
        return files, int(s[3:])

    def remove(self, name):
        self.ask(b"R", name.encode() + b"\0")

    def commit(self):
        self.ask(b"C")

    def put(self, name, data):
        head = struct.pack("<II", len(data), zlib.crc32(data)) + name.encode() + b"\0"
        try:
            self.ask(b"P", head, 180)               # it may move files together first
        except Failed as e:
            if str(e) != "no room" or name not in self.list()[0]:
                raise
            self.remove(name)                       # no room for the old and the new one at once
            self.commit()
            self.ask(b"P", head, 180)
        for i in range(0, len(data), SECTOR):
            self.ask(b"D", data[i:i + SECTOR])
            if sys.stdout.isatty():
                print(f"\r  {name}  {min(100, (i + SECTOR) * 100 // len(data)):3} %", end="", flush=True)
        print(f"\r  {name}  {len(data)} bytes")

    def close(self):
        try:
            if self.open:
                self.ask(b"Q")
        finally:
            os.close(self.fd)


def send(clock, files, there):
    """The new and changed ones; how many didn't fit"""
    failed = 0
    for name, data in files.items():
        if there.get(name) == (len(data), zlib.crc32(data)):
            continue
        try:
            clock.put(name, data)
        except Failed as e:
            if str(e) not in ("no room", "too many files"):
                raise
            print(f"  {name}: {e} for its {len(data)} bytes, left out")
            failed += 1
    clock.commit()
    return failed


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--port", default=os.environ.get("PORT") or None)
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("ls")
    q = sub.add_parser("put")
    q.add_argument("--as", dest="name")
    q.add_argument("files", nargs="+")
    q = sub.add_parser("rm")
    q.add_argument("names", nargs="+")
    q = sub.add_parser("sync")
    q.add_argument("kinds")
    q.add_argument("files", nargs="*")
    q.add_argument("--list", dest="names")
    a = p.parse_args()

    files, bad = {}, 0
    kinds = a.kinds.split(",") if a.cmd == "sync" else []
    if a.cmd == "put":
        if a.name and (len(a.files) > 1 or not re.fullmatch(r"[a-z]+/[ -~]{1,40}", a.name)):
            raise Failed("--as KIND/NAME is for one file, the kind in small letters")
        files, bad = read_files(a.files, name=a.name)
    elif a.cmd == "sync":
        files, bad = read_files(listed(a.files, a.names) if a.names else a.files, kinds)
        other = [n for n in files if n.split("/")[0] not in kinds]
        if other:
            raise Failed(f"{other[0]} isn't one of {a.kinds}")
    if a.cmd in ("put", "sync") and not files:
        raise Failed("no file to send")             # sync: an empty folder doesn't empty the clock

    clock = Clock(find_port(a.port))
    failed = 0
    try:
        there, free = clock.list()
        if a.cmd == "rm":
            for want in a.names:
                hit = [n for n in there if n == want or fnmatch.fnmatchcase(n, want)]
                if not hit:
                    print(f"{want}: not there")
                    failed += 1
                for n in hit:
                    clock.remove(n)
                    del there[n]
                    print(f"  {n}  removed")
        if a.cmd == "sync":
            for n in [n for n in there if n.split("/")[0] in kinds and n not in files]:
                clock.remove(n)
                print(f"  {n}  removed")
            clock.commit()                          # their room is free for the new ones
        if files:
            failed += send(clock, files, there)
        there, free = clock.list()
        if a.cmd == "ls":
            for n, (size, _) in there.items():
                print(f"  {size:8} {n}")
        print(f"{len(there)} files on the clock, {free // 1024} KB free")
    finally:
        clock.close()
    return 1 if failed or bad else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failed, OSError, termios.error) as e:
        sys.exit(f"store: {e}")
    except KeyboardInterrupt:
        sys.exit("\nstore: stopped; the clock keeps what was finished before")
