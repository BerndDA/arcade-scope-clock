#!/usr/bin/env python3
"""tools/store.py against the clock's own end of the line (store_test pty), on a simulated flash.  tool_test.py STORE_TEST"""
import os
import random
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "..", "..", "..", "controller", "tools", "store.py")
random.seed(1)


def gb(title, size, seed):
    r = bytearray(random.Random(seed).randbytes(size))
    r[0x134:0x144] = title.encode().ljust(16, b"\0")
    x = 0
    for b in r[0x134:0x14D]:
        x = (x - b - 1) & 255
    r[0x14D] = x
    return bytes(r)


with tempfile.TemporaryDirectory() as d:
    clock = subprocess.Popen([sys.argv[1], "pty", os.path.join(d, "flash")], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    port = clock.stdout.readline().strip()

    def run(*args, code=0):
        r = subprocess.run([sys.executable, TOOL, "--port", port, *args], capture_output=True, text=True, timeout=60)
        out = r.stdout + r.stderr
        assert r.returncode == code, f"{args}: {r.returncode}\n{out}"
        return out

    def file(name, data):
        p = os.path.join(d, name)
        with open(p, "wb") as f:
            f.write(data)
        return p

    def names():
        return [x[11:] for x in run("ls").splitlines()[:-1]]

    try:
        assert "0 files" in run("ls")
        tunes = [file(f"t{i}.sid", b"PSID" + random.randbytes(random.randrange(500, 9000))) for i in range(20)]
        assert run("sync", "tunes", *tunes).count("bytes\n") == 20
        assert "bytes\n" not in run("sync", "tunes", *tunes)                  # nothing new
        out = run("sync", "tunes", *tunes[5:])
        assert out.count("removed") == 5 and "15 files" in out
        a, b = file("a.gb", gb("TETRIS", 0x8000, 1)), file("b.gb", gb("TETRIS", 0x8000, 2))
        run("put", a, b)
        assert names()[:2] == ["gameboy/TETRIS", "gameboy/TETRIS 2"]
        assert "left out" in run("put", file("x.gb", bytes(0x8000)), code=1)
        big = file("big.gb", gb("BIG", 0x100000, 3))
        run("put", big)
        run("put", file("big.gb", gb("BIG", 0x180000, 4)))                    # no room beside the old one
        assert "no room" in run("put", file("c.gb", gb("MORE", 0x100000, 5)), code=1)
        assert "gameboy/BIG" in names() and "gameboy/MORE" not in names()
        bios, vec = file("bios.bin", random.randbytes(8192)), file("Clean_Sweep.bin", random.randbytes(4096))
        run("sync", "vectrex,bios", bios, vec)
        assert "bios/vectrex" in names() and "vectrex/CLEAN SWEEP" in names()
        run("put", "--as", "other/thing", vec)
        assert "not there" in run("rm", "tunes/none", code=1)
        def spc(i, game):
            r = bytearray(b"SNES-SPC700 Sound File Data v0.30".ljust(0x100, b"\0") + bytes(range(256)) * 256 + bytes(256))
            r[0x23], r[0x4E:0x4E + len(game)], r[0x4000] = 26, game, i
            return bytes(r)
        songs = [file(f"{i} song.spc", spc(i, b"Game One" if i < 3 else b"Game Two")) for i in range(5)]
        run("put", *songs)                                                    # a game's songs are one file, equal blocks once
        assert "spc/GAME ONE" in names() and "spc/GAME TWO" in names()
        want = file("list.txt", b"# mine\n2 song\n0 song  # good\n")
        assert "spc/GAME ONE  2560 bytes" in run("sync", "spc", "--list", want, d)
        assert "left out" in run("put", file("x.spc", bytes(70000)), code=1)
        run("rm", "spc/*")
        run("rm", "tunes/*", "gameboy/BIG")
        assert names() == ["bios/vectrex", "gameboy/TETRIS", "gameboy/TETRIS 2", "other/thing", "vectrex/CLEAN SWEEP"]
        run("sync", "tunes", code=1)                                          # an empty folder: nothing happens
        print("store.py: ok")
    finally:
        clock.kill()
