#!/usr/bin/env python3
"""lean.py SOURCE_DIR OUT_DIR: the engine's files as ../engine.txt has them, functions cut out and lines changed, and its headers."""
import glob, os, re, sys

src, out = sys.argv[1:3]
here = os.path.dirname(os.path.abspath(__file__))
os.makedirs(out, exist_ok=True)

def blank(s):
    """The same text with comments, strings and characters blanked, so braces count."""
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', lambda m: re.sub(r'[^\n]', ' ', m.group()), s, flags=re.S)

files, old = {os.path.basename(f): ([], []) for f in glob.glob(os.path.join(src, '*.h')) if not f.endswith('/config.h')}, None
for line in open(os.path.join(here, '..', 'engine.txt')):
    line = line.rstrip('\n')
    if line.startswith('#') or not line.strip(): continue
    if line.startswith('- '): old = line[2:]
    elif line[0] == '+': now[1].append((old, line[2:]))
    else:
        name, *cut = line.split()
        now = files.setdefault(name, ([], []))
        now[0].extend(cut)

for name, (cut, changed) in files.items():
    s = open(os.path.join(src, name), encoding='latin-1').read()
    for f in cut:
        b = blank(s)
        m = re.search(r'^[A-Za-z][\w \t*&:]*\n?[\w \t*&:]*\b' + f.lstrip('~') + r'\s*\([^;{}]*?\)\s*\{', b, re.M)
        if not m: sys.exit(f'{name}: {f} not found')
        end, deep = m.end(), 1
        while deep:
            deep += {'{': 1, '}': -1}.get(b[end], 0)
            end += 1
        # the lines stay where they were, for the compiler's messages; a cut function's declaration stays
        s = s[:m.end() - 1] + ('{}' if f[0] == '~' else ';') + '\n' * s[m.end() - 1:end].count('\n') + s[end:]
    for a, b in changed:
        if s.count(a) != 1: sys.exit(f'{name}: {s.count(a)} times "{a}"')
        s = s.replace(a, b)
    if name.endswith('.cpp'): s = f'#line 1 "{name}"\n' + s
    path = os.path.join(out, name)
    if not os.path.exists(path) or open(path, encoding='latin-1').read() != s: open(path, 'w', encoding='latin-1').write(s)
