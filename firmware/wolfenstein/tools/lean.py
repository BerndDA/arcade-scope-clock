#!/usr/bin/env python3
"""lean.py SOURCE_DIR OUT_DIR: the engine's files of ../engine.txt with some functions cut out (their bodies: a declaration stays)."""
import os, re, sys

src, out = sys.argv[1:3]
here = os.path.dirname(os.path.abspath(__file__))
os.makedirs(out, exist_ok=True)

def blank(s):
    """The same text with comments, strings and characters blanked, so braces count."""
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', lambda m: re.sub(r'[^\n]', ' ', m.group()), s, flags=re.S)

for line in open(os.path.join(here, '..', 'engine.txt')):
    if line.startswith('#') or not line.strip(): continue
    name, *cut = line.split()
    s = open(os.path.join(src, name), encoding='latin-1').read()
    for f in cut:
        b = blank(s)
        m = re.search(r'^[A-Za-z][\w \t*]*\n?[\w \t*]*\b' + f.lstrip('~') + r'\s*\([^;{}]*?\)\s*\{', b, re.M)
        if not m: sys.exit(f'{name}: {f} not found')
        end, deep = m.end(), 1
        while deep:
            deep += {'{': 1, '}': -1}.get(b[end], 0)
            end += 1
        # the lines stay where they were, for the compiler's messages
        s = s[:m.end() - 1] + ('{}' if f[0] == '~' else ';') + '\n' * s[m.end() - 1:end].count('\n') + s[end:]
    s = f'#line 1 "{name}"\n' + s
    path = os.path.join(out, name)
    if not os.path.exists(path) or open(path, encoding='latin-1').read() != s: open(path, 'w', encoding='latin-1').write(s)
