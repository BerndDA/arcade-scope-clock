#!/usr/bin/env python3
"""tools/serve.py: what it writes and serves, on files of its own"""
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
    finally:
        server.terminate()
        server.wait()
print("serve.py: ok")
