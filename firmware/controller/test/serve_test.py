#!/usr/bin/env python3
"""tools/serve.py: what it writes and serves, on files of its own"""
import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request
import zlib

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "serve.py")


def comic(num, title, body):
    return struct.pack("<HB", num, len(title)) + title + body


def pack(comics):
    at, offsets = 8 + 4 * len(comics), []
    for c in comics:
        offsets.append(at)
        at += len(c)
    return b"CMX2" + struct.pack(f"<HH{len(comics)}I", len(comics), 0, *offsets) + b"".join(comics)


with tempfile.TemporaryDirectory() as d:
    out = os.path.join(d, "www")
    os.mkdir(os.path.join(d, "in"))

    def file(name, data):
        p = os.path.join(d, "in", name)
        with open(p, "wb") as f:
            f.write(data)
        return p

    def write(*args, code=0):
        r = subprocess.run([sys.executable, TOOL, "--write", "--out", out, *args], capture_output=True, text=True, timeout=60)
        assert r.returncode == code, r.stdout + r.stderr
        return r.stdout + r.stderr

    def index(get, kind):
        lines = get(kind + ".txt").decode("ascii").splitlines()
        assert lines[0] == f"SCOPE1 {len(lines) - 1}"
        files = {}
        for line in lines[1:]:
            size, crc, name = line.split(" ", 2)
            data = get(f"{kind}/{crc}")
            assert len(data) == int(size) and f"{zlib.crc32(data):08x}" == crc
            files[name] = data
        return files

    def disk(path):
        with open(os.path.join(out, path), "rb") as f:
            return f.read()

    a, b = b"PSID" + bytes(500), b"RSID" + bytes(range(256)) * 200
    one, two = comic(1000, b"Ten", b"pic" * 50), comic(327, "Exploits é".encode(), b"other" * 30)
    file("B tune.sid", b)
    file("a.sid", a)
    file("no.sid", b"nothing")
    comics = file("comics.bin", pack([one, two]))
    tunes = os.path.join(d, "in")

    assert "no.sid: not a SID tune, left out" in write(tunes, comics)
    for line in disk("lists.txt").decode().splitlines()[1:]:
        size, crc, kind = line.split()
        assert len(disk(kind + ".txt")) == int(size) and f"{zlib.crc32(disk(kind + '.txt')):08x}" == crc
    assert disk("lists.txt").startswith(b"SCOPE1 2\n")
    # the SIDKick's firmware: a list of its own, not for the stick
    ours = struct.pack("<II", 0x20081000, 0x10100101) + b"SIDKick SNES" + bytes(8192 - 20)
    with open(os.path.join(d, "sidkick.bin"), "wb") as f: f.write(ours)
    write(tunes, comics, f.name)
    assert index(disk, "sidkick") == {"OURS": ours} and disk("lists.txt").startswith(b"SCOPE1 2\n") and b"sidkick" not in disk("lists.txt")
    with open(f.name, "wb") as f: f.write(ours[:-1])
    assert "sidkick.bin: not our firmware" in write(tunes, comics, f.name) and not os.path.exists(os.path.join(out, "sidkick.txt"))
    got = index(disk, "tunes")
    assert list(got) == ["a.sid", "B tune.sid"] and got["a.sid"] == a and got["B tune.sid"] == b
    got = index(disk, "comics")
    assert list(got) == ["327 Exploits ?", "1000 Ten"]
    assert got["1000 Ten"] == pack([one]) and got["327 Exploits ?"] == pack([two])

    file("a.sid", a + b"new")                         # changed: a new address, the old one gone
    write(tunes)
    assert index(disk, "tunes")["a.sid"] == a + b"new"
    assert len(os.listdir(os.path.join(out, "tunes"))) == 2
    assert not os.path.exists(os.path.join(out, "comics.txt")) and not os.listdir(os.path.join(out, "comics"))
    assert "damaged" in write(file("comics.bin", pack([one])[:8] + b"\xff" * 40), code=1)

    # HVSC's lists (hvsc.py): left alone, and tunes.txt says how many
    for kind in ("tunesaa", "tunesab"):
        os.mkdir(os.path.join(out, kind))
        with open(os.path.join(out, kind, f"{zlib.crc32(a):08x}"), "wb") as f:
            f.write(a)
        with open(os.path.join(out, kind + ".txt"), "w") as f:
            f.write(f"SCOPE1 1\n{len(a)} {zlib.crc32(a):08x} a.sid\n")
    write(tunes)
    assert disk("tunes.txt").startswith(b"SCOPE1 2 2\n") and index(disk, "tunesab") == {"a.sid": a}
    for kind in ("tunesaa", "tunesab"):
        os.remove(os.path.join(out, kind + ".txt"))
    write(tunes)
    assert disk("tunes.txt").startswith(b"SCOPE1 2\n")

    def spc(game, title, size):
        d = bytearray(os.urandom(size))
        d[:0x100] = b"SNES-SPC700 Sound File Data v0.30\x1a\x1a\x1a\x1e".ljust(0x100, b"\0")
        d[0x2E:0x2E + len(title)], d[0x4E:0x4E + len(game)] = title, game
        return bytes(d)

    long, short = spc(b"GAME B", b"Z first", 0x10250), spc(b"GAME A", b"one", 0x10180)
    write(file("1.spc", long), file("2.spc", short), file("3.spc", spc(b"GAME B", b"A last", 0x10200)))
    got = index(disk, "spc")
    assert list(got) == ["GAME B/Z first", "GAME B/A last", "GAME A/one"]        # the order given, a game together
    assert got["GAME B/Z first"] == long[:0x10200]
    assert got["GAME A/one"] == short + bytes(64) + short[0x100C0:0x10100]

    # the crazy clock's acts
    act = b"-- me\nfunction update(dt) end\nfunction draw() end\n"
    said = write(file("me.lua", act), file("other.lua", b"print(1)"), file("long.lua", act + b"-" * 24 * 1024))
    assert "other.lua: not an act" in said and "long.lua: not an act" in said
    assert index(disk, "acts") == {"me": act}
    for n in ("me.lua", "other.lua", "long.lua"):
        os.remove(os.path.join(d, "in", n))

    # the Amiga's songs, both ways to name them; what the clock can't play stays away
    def mod(tag, size):
        return (bytes(1080) + tag).ljust(size, b"x")

    song = os.path.join(d, "in", "a song.xm")
    subprocess.run([sys.executable, os.path.join(os.path.dirname(TOOL), "..", "..", "common", "mod", "test", "xm_song.py"), song, song + "c"], check=True)
    with open(song + "c", "rb") as f:
        packed = f.read()
    said = write(file("b.mod", mod(b"M.K.", 5000)), file("mod.Axel", mod(b"8CHN", 162 * 1024)), file("big.mod", mod(b"M.K.", 162 * 1024 + 1)),
                 file("old.mod", mod(b"\0\0\0\0", 5000)), file("packed.mod", b"PP20" + bytes(5000)),
                 song, file("bad.xm", b"Extended Module: " + bytes(1000)))
    assert "big.mod: 163 KB, the clock has room for 162" in said and "old.mod: not a" in said and "packed.mod: packed" in said and "bad.xm: version 0" in said
    got = index(disk, "mod")
    assert list(got) == ["a song", "Axel", "b"] and got["a song"] == packed       # FastTracker's as xm.py makes it
    for n in ("b.mod", "mod.Axel", "big.mod", "old.mod", "packed.mod", "a song.xm", "a song.xmc", "bad.xm"):
        os.remove(os.path.join(d, "in", n))

    # the games: the Vectrex's BIOS first, the Game Boy's names from their headers, nothing the clock has no room for
    def gb(title, size, fill):
        d = bytearray(bytes([fill]) * size)
        d[0x134:0x144] = title.ljust(16, b"\0")
        x = 0
        for v in d[0x134:0x14D]:
            x = (x - v - 1) & 255
        d[0x14D] = x
        return bytes(d)

    state, bios, cart = b"C64GAME2" + bytes(66684), bytes(range(256)) * 32, b"g GCE 1982\x80" + bytes(6) + b"RIP-OFF\x80" + bytes(4072)
    games = [file("giana.c64", state), file("bios.bin", bios), file("x.vec", cart), file("a.gb", gb(b"TETRIS", 0x8000, 1)),
             file("b.gb", gb(b"TETRIS", 0x10000, 2)), file("large.gb", gb(b"LARGE", 0x40000, 3)), file("bad.gb", bytes(0x8000))]
    said = write(*games)
    assert "large.gb: 256 KB, the clock has room for 128, left out" in said and "bad.gb: not a Game Boy ROM" in said
    got = index(disk, "games")
    assert list(got) == ["vectrex/MINE STORM", "c64/GIANA", "gameboy/TETRIS", "gameboy/TETRIS 2", "vectrex/RIP-OFF"], list(got)
    assert got["c64/GIANA"] == state and got["vectrex/MINE STORM"] == bios
    assert "no bios.bin" in write(games[0], games[2]) and list(index(disk, "games")) == ["c64/GIANA"]
    os.mkdir(os.path.join(d, "many"))
    for i in range(70):
        file(f"../many/{i}.gb", gb(b"A LONG NAME", 0x8000, i))
    assert "room for 64 games" in write(os.path.join(d, "many"))
    got = index(disk, "games")
    assert len(got) == 64 and max(len(n.split("/")[1]) for n in got) <= 23
    for n in range(7):
        os.remove(games[n])

    # the programs for the boot loader, each with its SHA-256 and its title: all there are in the folder
    prog = struct.pack("<II", 0x20082000, 0x10000101) + bytes(5000)

    def titled(text):
        p = bytearray(prog)
        struct.pack_into("<5I", p, 0x124, 0x7188EBF2, 0x10000400, 0x10000408, 0, 0xE71AA390)
        struct.pack_into("<2I", p, 0x400, 0x10000420, 0x10000410)
        struct.pack_into("<3I", p, 0x410, 0x50520006, 0xB6A07C19, 0x10000430)
        struct.pack_into("<3I", p, 0x420, 0x50520006, 0x02031C86, 0x10000450)
        p[0x430:0x430 + len(text)] = text
        return bytes(p)
    folder = os.path.join(d, "firmware")
    os.mkdir(folder)
    programs = {"doom": prog, "fzero": prog + b"F", "jack": titled(b"Jack in the Dark"), "newgame8": titled(b"A NEW GAME WITH A LONG NAME"), "clock": prog + b"C"}
    for n, p in {**programs, "kart": bytes(5000), "too-long-a-name": prog}.items():
        file(f"../firmware/{n}.bin", p)
    file("../firmware/half.bin.new", prog)
    said = write(folder)
    assert "kart.bin: not a program" in said and "too-long-a-name.bin: a program's name" in said and "half" not in said, said
    titles = {"fzero": " F-ZERO", "jack": " JACK IN THE DARK", "newgame8": " A NEW GAME WIT"}
    assert index(disk, "games") == {f"firmware/{n.upper()} {hashlib.sha256(p).hexdigest()}{titles.get(n, '')}": p for n, p in programs.items()}, list(index(disk, "games"))

    # the weather: what the clock reads, and an answer kept for a while; no network here
    sys.path.insert(0, os.path.dirname(TOOL))
    import weather
    answer = {"current": {"temperature_2m": -0.6, "weather_code": 80, "is_day": 0},
              "daily": {"time": ["2027-01-01", "2027-01-02", "2027-01-03", "2027-01-04"], "weather_code": [80, 80, 3, 71],
                        "temperature_2m_max": [6.0, 4.5, 3.6, -2.5], "temperature_2m_min": [1.4, 1.0, -0.4, -10.7]}}
    good = "WEATHER1\nnow -1 80 1\nday 6 80 5 1\nday 0 3 4 0\nday 1 71 -2 -11\n"
    assert weather.text(answer) == good, weather.text(answer)
    assert weather.find("52.52, 13.41")[:2] == (52.52, 13.41) and weather.stored(os.path.join(d, "none")) == ""
    asked = []

    def ask(url, **query):
        asked.append(query)
        if answer is None:
            raise weather.Failed("off")
        return answer
    weather.ask = ask
    w = weather.Weather("52.52 13.41")
    assert w.get() == w.get() == good and len(asked) == 1 and asked[0]["latitude"] == 52.52
    answer = None                                     # the service is off: the old one, for two hours
    w.came, w.tried = w.came - weather.FRESH - 1, w.tried - weather.FRESH - 1
    assert w.get() == w.get() == good and len(asked) == 2
    w.came, w.tried = w.came - weather.OLD, w.tried - weather.AGAIN - 1
    try:
        w.get()
        raise AssertionError("an old forecast")
    except weather.Failed:
        pass

    server = subprocess.Popen([sys.executable, TOOL, "--out", out, "--port", "0", tunes + "/a.sid"], stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, text=True)
    try:
        port = next(m[1] for m in (re.search(r"http://[\d.]+:(\d+)/", s) for s in server.stdout) if m)
        url = f"http://127.0.0.1:{port}/"

        def web(path):
            with urllib.request.urlopen(url + path, timeout=10) as r:
                data = r.read()
                assert int(r.headers["Content-Length"]) == len(data)      # the clock needs it
                return data
        assert index(web, "tunes") == {"a.sid": a + b"new"}
        try:
            web("../in/a.sid")
            raise AssertionError("a file outside its folder")
        except urllib.error.HTTPError as e:
            assert e.code == 404

        def put(path, data, want):
            r = urllib.request.Request(url + path, data=data, method="PUT")
            try:
                with urllib.request.urlopen(r, timeout=10) as a:
                    code = a.status
            except urllib.error.HTTPError as e:
                code = e.code
            assert code == want, f"PUT {path}: {code}"
        put("state/clock", b"scene COMICS\n", 204)
        put("state/clock", b"scene SID TUNES\n", 204)
        put("state/clock", b"scene SID TUNES\n", 204)
        assert web("state/clock-old") == b"scene COMICS\n"      # the one before, not written over by the same again
        assert web("state/clock") == b"scene SID TUNES\n"
        for bad in ("tunes.txt", "state/../tunes.txt", "state/", "state/a/b", "state/UP", "state/a.txt", "state/" + "a" * 33):
            put(bad, b"x", 403)
        put("state/large", bytes(4097), 413)
        for i in range(31):
            put(f"state/n{i}", b"", 204)
        put("state/one-more", b"", 507)
        put("state/clock", bytes(4096), 204)
    finally:
        server.terminate()
        server.wait()
    m3u = file("my radio.m3u", b"\xef\xbb\xbf#EXTM3U\r\n# a note\r\n#EXTINF:-1 x=\"y\", K\xc3\xb6ln\r\nhttp://a.de/1\r\n\r\nhttps://b.de/\n#EXTINF:-1,C\nhttp://c.de:80/2\nhttp://d.de/")
    said = write(tunes, m3u)
    assert "b.de: https://b.de/: the clock plays only http://" in said and "radio: 3 stations" in said, said
    assert disk("radio.txt").decode() == "#EXTM3U\n#EXTINF:-1,Köln\nhttp://a.de/1\n#EXTINF:-1,C\nhttp://c.de:80/2\n#EXTINF:-1,d.de\nhttp://d.de/\n"
    said = write(tunes, file("many.m3u", b"".join(b"http://s.de/%d\n" % i for i in range(40))))
    assert "radio: 32 stations" in said and said.count("has room for 32 stations") == 8
    assert len(disk("radio.txt")) < 3840
    assert "no station in it" in write(file("none.m3u", b"#EXTM3U\n"), code=1)
    write(tunes)
    assert not os.path.exists(os.path.join(out, "radio.txt"))
    write(tunes)                                      # the notes outlast a new start
    assert disk("state/clock") == bytes(4096)
print("serve.py: ok")
