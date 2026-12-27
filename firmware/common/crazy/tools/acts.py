#!/usr/bin/env python3
"""The built-in acts (../acts, in the order of crazy.h's enum) as C, for the flash: acts.py > ../acts.c"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(HERE, "../crazy.h")) as f:
    names = [n.strip()[len("CRAZY_"):].lower() for n in re.search(r"enum \{ (CRAZY_KART.*?), CRAZY_ACTS \}", f.read())[1].split(",")]
print("/* Written by tools/acts.py from acts/: change those */\n#include \"script.h\"\n\nconst struct crazy_script crazy_acts[] = {")
for name in names:
    with open(os.path.join(HERE, "../acts", name + ".lua")) as f:
        text = f.read()
    lines = "\n".join('\t "' + line.replace("\\", "\\\\").replace('"', '\\"') + '\\n"' for line in text.splitlines())
    print(f'\t{{"{name}",\n{lines}, {len(text.encode())}}},')
print("};")
