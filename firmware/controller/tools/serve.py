#!/usr/bin/env python3
"""The clock's files from a server in the home network (docs/network-files-plan.md): writes them with an index for
each kind into a folder, then serves it over HTTP until Ctrl+C.

    serve.py [FILE or FOLDER ...]   without any, from server/ at the repo's root (not in git): tunes/, comics.bin, c64/ (the
                                    games' states), vectrex/ (bios.bin, carts/*), gameboy/, firmware/ (the programs as last
                                    flashed), the Amiga's and FastTracker's songs in mod/, and the SNES songs in spc/ that tools/snes_songs.txt names, in its order
    --out DIR      the folder (default: server/www); only this one is served
    --port N       default 8766
    --write        only write the folder: any web server can serve it, on a NAS for example

What the clock asks for:
    /tunes.txt           "SCOPE1 <files>", then a line for each: bytes, crc32 (8 hex digits), name
                         HVSC's tunes are in further lists, tunesaa.txt ... (hvsc.py makes them); tunes.txt then begins "SCOPE1 <files> <lists>"
    /tunes/<crc32>       the file; a changed file has another address, so an old index never gets a wrong one
    /games.txt           all games: c64/GIANA, vectrex/MINE STORM (the BIOS, first), vectrex/..., gameboy/...,
                         firmware/CLOCK <sha256>, firmware/JACK <sha256> JACK IN THE DARK, ...: every program in firmware/, for the clock's
                         menu and the boot loader (../../boot): its file's name, and the title from its description in CMake
    /spc/<crc32>         a song of the SNES by itself; its name in the index: GAME/TITLE, a game's one after the other
    /mod/<crc32>         an Amiga module (.mod), or FastTracker's (.xm) as xm.py packs it, up to MOD_MAX bytes
    /sidkick/<crc32>     the SIDKick's firmware, one file (make server in ../sidkick), for SIDKICK in the menu (src/sound/sidkick_server.h)
    /lists.txt           all these lists but the SIDKick's, as files in a list: bytes, crc32, the kind. For @fill (src/system/fill.h)
    /radio.txt           the web radio's stations, an M3U playlist: tools/radio.m3u (or a .m3u FILE), without what the clock can't play
    /weather             now and the next three days (weather.py), for the place in server/weather.txt; 404 without one
    /state/<name>        what the clock wants to find again (its scene, ...): PUT stores up to 4 KB, GET reads it. It
                         is in the folder's state/, the one before as <name>-old; a server without PUT does, the clock then starts with its clock face
What a file is it tells from its ending and its head, a cartridge's name from its header. The comics come one by one, each as a pack of its own (comic.c reads it
like the whole). No login: whoever is in the network can read it all, and store a few KB. Standard library only.
"""
import argparse
import functools
import hashlib
import http.server
import os
import re
import socket
import struct
import sys
import zlib

import weather
import xm

HERE = os.path.dirname(os.path.abspath(__file__))
CONTROLLER = os.path.dirname(HERE)
SERVER = os.path.join(CONTROLLER, "..", "..", "server")
OUT = os.path.join(SERVER, "www")
C64_GAMES = ("giana", "bubble", "frogger", "boulder", "thrust")
DEFAULT = [os.path.join(SERVER, "tunes"), os.path.join(SERVER, "comics.bin"),
           *(os.path.join(SERVER, "c64", g + ".c64") for g in C64_GAMES),
           os.path.join(SERVER, "firmware"), os.path.join(SERVER, "sidkick.bin"),
           os.path.join(SERVER, "vectrex", "bios.bin"), os.path.join(SERVER, "vectrex", "carts"), os.path.join(SERVER, "gameboy"), os.path.join(SERVER, "mod"),
           os.path.join(CONTROLLER, "..", "common", "crazy", "more"), os.path.join(SERVER, "acts")]
SPC = os.path.join(SERVER, "spc")
SONGS = os.path.join(HERE, "snes_songs.txt")
RADIO = os.path.join(HERE, "radio.m3u")
STATIONS_MAX, STATIONS_TEXT, STATION_NAME = 32, 3072, 40    # src/sound/stations.h
STATE_MAX, STATES = 4096, 32
MAGIC = "SCOPE1"
FURTHER = r"tunes[a-z][a-z]"    # HVSC's lists, from hvsc.py: they stay as they are, and the first of tunes.txt's lines has their number
TUNE_MAX = 45
LABEL_MAX = 23              # what the clock keeps of a game's name (ROMS_NAME in src/system/roms.h),
GAMES_MAX = 64              # and how many games
GAMEBOY_MAX = 0x20000       # it has room for a cartridge of 128 KB
MOD_MAX = 162 * 1024        # MOD_ROOM in src/scenes/mod_tunes.c
ACT_MAX = 24 * 1024         # a script for CRAZY CLOCK (../common/crazy)
PROGRAM_NAME, PROGRAM_LABEL = 8, 22     # a program's name, and that with its title (ROMS_NAME, too)
TITLES = {"KART": "MARIO KART", "FZERO": "F-ZERO", "MWORLD": "MARIO WORLD", "WOLF": "WOLFENSTEIN"}  # of builds from before they had their own
SIDKICK_AT, SIDKICK_MAX, SIDKICK_SECTOR = 0x10100000, 0xF0000, 4096     # its place in the SIDKick's flash (../common/snes/sload.h)
OFF_STICK = ("lists", "sidkick")       # lists that aren't for the stick
MINE_STORM = "vectrex/MINE STORM"      # the BIOS, with this game in it: always there, always first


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


def program_title(data):
    """Its description, by the SDK's table in the image (../common/boot/programs.h reads it, too); "" if it has none"""
    def word(at):
        return struct.unpack_from("<I", data, at)[0] if 0 <= at <= len(data) - 4 else 0
    for at in range(0, 0x400, 4):
        if word(at) == 0x7188EBF2 and word(at + 16) == 0xE71AA390:
            first, last = (word(at + k) - 0x10000000 for k in (4, 8))
            for p in range(max(first, 0), min(last, len(data)), 4):
                e = word(p) - 0x10000000
                if word(e) & 0xFFFF == 6 and word(e + 4) == 0xB6A07C19:
                    text = word(e + 8) - 0x10000000
                    return clean(data[text:text + 32].split(b"\0")[0].decode("latin-1")) if text >= 0 else ""
    return ""


def program_label(path, data):
    name = stem(path).upper()
    if len(data) < 4096 or data[3] != 0x20 or data[7] != 0x10:
        raise Failed("not a program for the Pico")
    if not re.fullmatch(r"[A-Z0-9]{1,%d}" % PROGRAM_NAME, name):
        raise Failed(f"a program's name has {PROGRAM_NAME} letters and digits at most")
    title = (program_title(data) or TITLES.get(name, ""))[:PROGRAM_LABEL - len(name)].strip()
    return f"firmware/{name} {hashlib.sha256(data).hexdigest()} {title}".strip()


def is_spc(data):
    return len(data) >= 0x10180 and data.startswith(b"SNES-SPC700 Sound File Data")


def spc_game(data):
    """The game's name in its tag, "" if it has none"""
    raw = data[0x4E:0x6E].split(b"\0")[0] if data[0x23] == 26 else b""
    return "".join(chr(c) if 32 <= c < 127 else " " for c in raw).strip()


def is_mod(path):
    """Also the Amiga's way: mod.name"""
    base = os.path.basename(path).lower()
    return base.endswith(".mod") or base.startswith("mod.")


def mod_name(data, path):
    """The file's name: the title inside is often empty, or a greeting"""
    if data[:4] == b"PP20":
        raise Failed("packed (PowerPacker), unpack it first")
    tag = data[1080:1084]
    if tag not in (b"M.K.", b"M!K!", b"FLT4", b"4CHN") and not re.fullmatch(rb"[1-8]CHN", tag):
        raise Failed("not a .mod file with 31 samples and up to 8 channels")
    if len(data) > MOD_MAX:
        raise Failed(f"{-(-len(data) // 1024)} KB, the clock has room for {MOD_MAX // 1024}")
    base = os.path.basename(path)
    return (base[4:] if base.lower().startswith("mod.") else base[:-4])[:TUNE_MAX] or base


def xm_song(data, path):
    """(name, packed)"""
    try:
        out, _, song = xm.convert(data, MOD_MAX)
    except xm.Failed as e:
        raise Failed(e)
    if len(out) > MOD_MAX:
        raise Failed(f"{-(-len(out) // 1024)} KB when packed, the clock has room for {MOD_MAX // 1024}")
    if song.fours:
        print(f"{stem(path)}: {song.fours} samples in 4 bits, so that it fits")
    if not out[30:50].strip(b" \0"):            # no title: the file's name, without "whoever - "
        out = out[:30] + stem(path).split(" - ", 1)[-1].encode("ascii", "replace")[:20].ljust(20) + out[50:]
    return stem(path)[:TUNE_MAX], out


def name_of(path, data):
    """(kind, name)"""
    base, ext = os.path.basename(path).lower(), os.path.splitext(path)[1].lower()
    if not data:
        raise Failed("empty")
    if ext == ".sid":
        if data[:4] not in (b"PSID", b"RSID"):
            raise Failed("not a SID tune")
        return "tunes", os.path.basename(path).encode("ascii", "replace").decode()[:TUNE_MAX]
    if is_mod(path):
        return "mod", mod_name(data, path)
    if ext in (".gb", ".gbc"):
        name = gameboy_name(data, path)[:LABEL_MAX]
        if len(data) > GAMEBOY_MAX:
            raise Failed(f"{len(data) // 1024} KB, the clock has room for {GAMEBOY_MAX // 1024}")
        return "games", "gameboy/" + name
    if base == "comics.bin":
        return "comics", ""
    if ext == ".lua":
        if len(data) > ACT_MAX or b"function draw" not in data or b"function update" not in data:
            raise Failed(f"not an act for the crazy clock, or larger than {ACT_MAX // 1024} KB")
        return "acts", stem(path)
    if ext == ".c64":
        for game in C64_GAMES:
            if base.startswith(game):
                if data[:8] != b"C64GAME2":
                    raise Failed("not a C64's state")
                return "games", "c64/" + game.upper()
    if base == "bios.bin":
        if len(data) != 8192:
            raise Failed(f"{len(data)} bytes, a Vectrex BIOS has 8192")
        return "games", MINE_STORM
    if ext == ".vec" or os.path.basename(os.path.dirname(os.path.abspath(path))) == "carts":
        return "games", "vectrex/" + vectrex_name(data, path)[:LABEL_MAX]
    if base == "sidkick.bin":
        start = struct.unpack_from("<I", data, 4)[0] if len(data) >= SIDKICK_SECTOR else 0
        if len(data) % SIDKICK_SECTOR or len(data) > SIDKICK_MAX or b"SIDKick SNES" not in data or not start & 1 or not SIDKICK_AT < start < SIDKICK_AT + len(data):
            raise Failed("not our firmware for the SIDKick (make server in firmware/sidkick)")
        return "sidkick", "OURS"
    if ext == ".bin":
        return "games", program_label(path, data)
    raise Failed("what kind of file?")


def in_folders(paths):
    for p in paths:
        if os.path.isdir(p):
            yield from sorted((os.path.join(d, f) for d, _, fs in os.walk(p) for f in fs if not f.startswith(".")
                               and (os.path.basename(d) == "carts" or (os.path.basename(d) == "firmware" and f.endswith(".bin")) or f.lower().endswith((".sid", ".gb", ".gbc", ".vec", ".spc", ".xm", ".lua")) or is_mod(f))),
                              key=str.lower)
        else:
            yield p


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




def split_comics(pack):
    """{label: a pack with this comic alone} (the format: ../common/scope/comic.c)"""
    if len(pack) < 8 or pack[:4] != b"CMX2":
        raise Failed("an old comics pack: make comics again")
    count = struct.unpack_from("<H", pack, 4)[0]
    if len(pack) < 8 + 4 * count:
        raise Failed("the comics pack is cut off")
    at = list(struct.unpack_from(f"<{count}I", pack, 8)) + [len(pack)]
    out = {}
    for a, b in zip(at, at[1:]):
        if not 8 + 4 * count <= a < b - 3 or b > len(pack):
            raise Failed("the comics pack is damaged")
        num, n = struct.unpack_from("<HB", pack, a)
        title = pack[a + 3:a + 3 + n].decode("utf-8", "replace")
        out[f"{num} {title}".strip()] = b"CMX2" + struct.pack("<HHI", 1, 0, 12) + pack[a:b]
    return out


def song(data):
    """A .spc as the clock wants it, 0x10200 bytes: without what may follow, with the RAM under the boot ROM"""
    if len(data) < 0x10200:
        data = data[:0x10180] + bytes(64) + data[0x100C0:0x10100]
    return data[:0x10200]


def stations(path):
    """The playlist for the clock: only names and http:// addresses"""
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        lines = [line.strip() for line in f]
    out, name, n, size = "#EXTM3U\n", "", 0, 0
    for line in lines:
        if line.startswith("#EXTINF:"):
            name = line.partition(",")[2].strip().encode()[:STATION_NAME - 1].decode("utf-8", "ignore")
        if not line or line.startswith("#"):
            continue
        name = name or re.sub(r"^\w+://|[/:].*", "", line)[:STATION_NAME - 1]
        more = len(name.encode()) + len(line.encode()) + 2
        if not re.match(r"http://[^/\s]", line) or not line.isascii():
            print(f"{name}: {line}: the clock plays only http:// addresses, left out")
        elif n == STATIONS_MAX or size + more > STATIONS_TEXT:
            print(f"{name}: the clock has room for {STATIONS_MAX} stations with {STATIONS_TEXT} bytes, left out")
        else:
            out, n, size = f"{out}#EXTINF:-1,{name}\n{line}\n", n + 1, size + more
        name = ""
    if not n:
        raise Failed(f"{path}: no station in it")
    return out.encode()        # (at most 3,432 bytes: the clock fetches it into the 3,839 of its list of games, roms.c)


def another(files, label):
    """The label, or with a number if another file has it; as long as the clock's names at most"""
    out, k = label, 2
    while out in files:
        out, k = f"{label[:label.index('/') + LABEL_MAX - 1] if label.startswith(('vectrex/', 'gameboy/')) else label} {k}", k + 1
    return out


def collect(paths):
    """{kind: {label: data}}; a file that is none of these is left out, with the reason"""
    kinds, spcs = {}, {}
    for path in in_folders(paths):
        try:
            with open(path, "rb") as f:
                data = f.read()
            if path.lower().endswith(".spc"):
                if not is_spc(data):
                    raise Failed("not a song of the SNES")
                title = data[0x2E:0x4E].split(b"\0")[0].decode("latin-1").strip() if data[0x23] == 26 else ""
                game = (spc_game(data) or "Songs").replace("/", "-")
                spcs.setdefault(game, []).append((title or stem(path), song(data)))
                continue
            if path.lower().endswith(".xm"):
                kind, (label, data) = "mod", xm_song(data, path)
            else:
                kind, label = name_of(path, data)
        except (Failed, OSError) as e:
            print(f"{path}: {e.strerror if isinstance(e, OSError) else e}, left out")
            continue
        files = kinds.setdefault(kind, {})
        if kind == "comics":
            files.update(split_comics(data))
        elif data not in (files.get(label), ):
            files[another(files, label)] = data
    for game, its in spcs.items():
        for title, data in its:
            files = kinds.setdefault("spc", {})
            files[another(files, f"{game}/{title}")] = data
    games = kinds.get("games", {})
    if MINE_STORM not in games:
        for label in [n for n in games if n.startswith("vectrex/")]:
            print(f"{label}: no bios.bin for the Vectrex, left out")
            del games[label]
    for label in sorted(games, key=order)[GAMES_MAX:]:
        print(f"{label}: the clock has room for {GAMES_MAX} games, left out")
        del games[label]
    return {kind: files for kind, files in kinds.items() if files}


def replace(path, data):
    """Whole or not at all: the clock may be reading"""
    with open(path + ".new", "wb") as f:
        f.write(data)
    os.replace(path + ".new", path)


def order(label):
    """By name; comics by number; the Vectrex's BIOS first"""
    return [(-1, 0, "")] if label == MINE_STORM else [(0, int(p), "") if p.isdigit() else (1, 0, p.lower()) for p in re.findall(r"\d+|\D+", label)]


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
                raise Failed(f"{kind}/{label}: the same crc32 as another file")
            replace(os.path.join(folder, crc), data)
            plain = "".join(c if " " <= c <= "~" else "?" for c in label)
            lines.append(f"{len(data)} {crc} {plain}\n")
        further = sum(bool(re.fullmatch(FURTHER + r"\.txt", f)) for f in os.listdir(out)) if kind == "tunes" else 0
        replace(os.path.join(out, kind + ".txt"), (f"{MAGIC} {len(lines)}{f' {further}' if further else ''}\n" + "".join(lines)).encode("ascii"))
        for old in os.listdir(folder):
            if re.fullmatch(r"[0-9a-f]{8}", old) and old not in crcs:
                os.remove(os.path.join(folder, old))
        print(f"  {kind}: {len(files)} files, {sum(map(len, files.values())) // 1024} KB, "
              f"the largest {max(map(len, files.values()))} bytes")
    # a kind that isn't served any more: only what this script wrote
    for name in os.listdir(out):
        kind, ext = os.path.splitext(name)
        if ext != ".txt" or kind in kinds or re.fullmatch(FURTHER, kind):
            continue
        with open(os.path.join(out, name), "rb") as f:
            if not f.read(len(MAGIC) + 1) == MAGIC.encode() + b" ":
                continue
        os.remove(os.path.join(out, name))
        folder = os.path.join(out, kind)
        for old in os.listdir(folder) if os.path.isdir(folder) else ():
            if re.fullmatch(r"[0-9a-f]{8}", old):
                os.remove(os.path.join(folder, old))


def lists(out):
    """lists.txt, for the clock that fills the stick (src/system/fill.h): every list there, tunes.txt after the further ones"""
    names = sorted((f[:-4] for f in os.listdir(out) if re.fullmatch(r"[a-z]{1,12}\.txt", f) and f[:-4] not in OFF_STICK),
                   key=lambda k: ("tunes", k == "tunes", k) if k.startswith("tunes") else (k, False, k))
    text = f"{MAGIC} {len(names)}\n"
    for k in names:
        with open(os.path.join(out, k + ".txt"), "rb") as f:
            data = f.read()
        text += f"{len(data)} {zlib.crc32(data):08x} {k}\n"
    replace(os.path.join(out, "lists.txt"), text.encode("ascii"))


def address():
    """This computer's in the home network; nothing is sent"""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        try:
            s.connect(("192.0.2.1", 9))
            return s.getsockname()[0]
        except OSError:
            return "127.0.0.1"


class Handler(http.server.SimpleHTTPRequestHandler):
    """The folder, /weather, and PUT for /state/<name>"""
    weather = None

    def do_GET(self):
        if self.path != "/weather":
            return super().do_GET()
        if not self.weather:
            return self.refuse(404)
        try:
            data = self.weather.get().encode("ascii")
        except weather.Failed:
            return self.refuse(503)
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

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
        if not os.path.exists(path) and sum(not f.endswith("-old") for f in os.listdir(folder)) >= STATES:
            return self.refuse(507)
        self.connection.settimeout(10)
        data = self.rfile.read(int(size))
        if len(data) != int(size):
            return self.refuse(400)
        if os.path.exists(path):        # the one before stays beside it
            with open(path, "rb") as f:
                was = f.read()
            if was != data:
                replace(path + "-old", was)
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
        paths += listed([SPC], SONGS)
    if not paths:
        raise Failed("no files: .sid files in server/tunes/, make comics, make giana D64=..., or name some")
    playlists = [f for f in paths if f.lower().endswith(".m3u")] or ([] if a.files else [RADIO])
    radio = stations(playlists[0]) if playlists else None
    kinds = collect([f for f in paths if f not in playlists])
    if not kinds and not radio:
        raise Failed("no file to serve")
    out = os.path.realpath(a.out)
    print(out)
    write(out, kinds)
    path = os.path.join(out, "radio.txt")
    if radio:
        replace(path, radio)
        print(f"  radio: {radio.count(b'#EXTINF')} stations")
    elif os.path.exists(path):
        os.remove(path)
    lists(out)
    if a.write:
        return
    place = weather.stored()
    if place:
        Handler.weather = weather.Weather(place)
        try:
            print(f"  weather: {Handler.weather.where()}")
        except weather.Failed as e:
            print(f"  weather: {e}")
    else:
        print("  weather: no place yet, once: make serve PLACE=Berlin")
    handler = functools.partial(Handler, directory=out)
    with http.server.ThreadingHTTPServer(("", a.port), handler) as server:
        print(f"http://{address()}:{server.server_port}/ (Ctrl+C stops); on the clock, once: "
              f"@server {address()}{'' if server.server_port == 8766 else f':{server.server_port}'}", flush=True)
        server.serve_forever()


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failed, OSError) as e:
        sys.exit(f"serve: {e}")
    except KeyboardInterrupt:
        print()
