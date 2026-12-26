#!/usr/bin/env python3
"""The key the clock and its gamepad share (padlink.h): build/pad/pad_key.h at the repo's root, made once and then kept.
Never in the repo. Without it (another Mac) a new one is made, and the clock, Doom and the pad have to be flashed again."""
import os
import re
import secrets

FILE = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../build/pad/pad_key.h"))


def key():
    if not os.path.exists(FILE):
        os.makedirs(os.path.dirname(FILE), exist_ok=True)
        with os.fdopen(os.open(FILE, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "w") as f:
            f.write("/* the clock's and its gamepad's, by firmware/common/pad/key.py: keep it, and keep it out of the repo */\n"
                    "#define PAD_KEY {%s}\n" % ", ".join(f"0x{b:02x}" for b in secrets.token_bytes(32)))
        print("made", FILE)
    with open(FILE) as f:
        k = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", f.read()))
    if len(k) != 32:
        raise SystemExit(f"{FILE}: not 32 bytes")
    return k


if __name__ == "__main__":
    key()
