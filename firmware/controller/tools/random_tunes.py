#!/usr/bin/env python3
"""Random tunes from the High Voltage SID Collection (make random-tunes).

Picks N tunes at random from HVSC's list of every tune (DOCUMENTS/Songlengths.md5
on a mirror, kept in tunes/ after the first run), downloads them into
tunes/random/ (replacing the ones there), and keeps only those the simulator's
emulator plays without a problem (simulator/tools/sid-check.js: the controller
runs the same C64 emulator). Then `make tunes` puts them, with the ones in
tunes/ itself, into the flash.

Usage: random_tunes.py [N] [folder]   folder: MUSICIANS (default), GAMES, DEMOS or ALL
       HVSC_MIRROR=https://.../C64Music to use another mirror.
Standard library only. The tunes belong to their composers: they stay out of git.
"""
import os
import random
import re
import shutil
import subprocess
import sys
import urllib.request

MIRROR = os.environ.get('HVSC_MIRROR', 'https://hafnium.prg.dtu.dk/HVSC/C64Music').rstrip('/')
HERE = os.path.dirname(os.path.abspath(__file__))
TUNES = os.path.join(HERE, '..', 'tunes')
OUT = os.path.join(TUNES, 'random')
LIST = os.path.join(TUNES, 'Songlengths.md5')
CHECK = os.path.join(HERE, '..', '..', '..', 'simulator', 'tools', 'sid-check.js')
ROOM = 1_900_000   # of the 2,080,768 bytes for tunes in the flash, with some left for tunes/ itself


def fetch(path):
    req = urllib.request.Request(MIRROR + path, headers={'User-Agent': 'sid-fetch/1.0'})
    with urllib.request.urlopen(req, timeout=30) as r:
        return r.read()


def paths():
    if not os.path.exists(LIST):
        print(f'the list of tunes from {MIRROR} ...')
        data = fetch('/DOCUMENTS/Songlengths.md5')
        os.makedirs(TUNES, exist_ok=True)
        open(LIST, 'wb').write(data)
    text = open(LIST, encoding='latin-1').read()
    return re.findall(r'^; (/\S+\.sid)\s*$', text, re.M)


def check(files):
    """The files sid-check.js plays without a problem"""
    out = subprocess.run(['node', CHECK, '--seconds', '6', *files], capture_output=True, text=True).stdout
    good = set()
    for block in out.split('\n== ')[1:]:
        name = block.split('\n', 1)[0].strip()
        if 'no problems found' in block:
            good.add(name)
    return good


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 and sys.argv[1] else 20
    folder = (sys.argv[2] if len(sys.argv) > 2 and sys.argv[2] else 'MUSICIANS').upper()
    every = paths()
    pool = every if folder == 'ALL' else [p for p in every if p.startswith('/' + folder + '/')]
    if not pool:
        sys.exit(f'random_tunes: no tunes in /{folder}/ (MUSICIANS, GAMES, DEMOS or ALL)')
    print(f'{n} of {len(pool)} tunes in {"the whole collection" if folder == "ALL" else "/" + folder + "/"}')

    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    random.shuffle(pool)
    kept, size, tried = [], 0, 0
    while len(kept) < n and tried < len(pool) and tried < 4 * n:
        batch = pool[tried:tried + (n - len(kept)) + 2]
        tried += len(batch)
        files = {}
        for p in batch:
            # Composer and title, cut to fit the flash index's 23 characters
            parts = p.strip('/').split('/')
            who = parts[2] if parts[0] == 'MUSICIANS' and len(parts) > 3 else parts[-2] if len(parts) > 2 else ''
            name = (who + '-' if who else '') + parts[-1][:-4]
            name = re.sub(r'[^A-Za-z0-9_.-]', '_', name)[:19] + '.sid'
            try:
                data = fetch(p)
            except Exception as e:
                print(f'  {p}: {e}')
                continue
            if size + len(data) > ROOM:
                continue
            f = os.path.join(OUT, name)
            open(f, 'wb').write(data)
            files[f] = (p, len(data))
        good = check(list(files))
        for f, (p, length) in files.items():
            if f in good and len(kept) < n:
                kept.append(p)
                size += length
                print(f'  {p}')
            else:
                os.remove(f)
                if f not in good:
                    print(f'  {p}: skipped (the emulator has trouble with it)')
    print(f'{len(kept)} tunes, {size} bytes in tunes/random/')


main()
