#!/usr/bin/env python3
"""The Pico 2 W's pins seen from the top, for the SIDKick on a breadboard.

The Pico has its GP names only on the underside. This draws them as seen from
the top (USB up), with the SIDKick signal each pin takes, twice on one A4 page:
a card at 1:1 to cut out and lay on the Pico between its pin rows, and the
same at 3x to read. Writes docs/pico-top-label.svg (in mm), .pdf (print at
100 %) and .png with rsvg-convert. The wiring is the one in sidkick_wiring.py.
"""
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, '..', 'docs')

BUS, PWR, GND, OFF, CIR = '#e07a00', '#d0202a', '#2050c0', '#888888', '#aaaaaa'

# Top view, USB up: left row pins 1-20 top to bottom, right row 40-21.
LEFT = ['GP0', 'GP1', 'GND', 'GP2', 'GP3', 'GP4', 'GP5', 'GND', 'GP6', 'GP7',
        'GP8', 'GP9', 'GND', 'GP10', 'GP11', 'GP12', 'GP13', 'GND', 'GP14', 'GP15']
RIGHT = ['VBUS', 'VSYS', 'GND', '3V3_EN', '3V3', 'VREF', 'GP28', 'AGND', 'GP27', 'GP26',
         'RUN', 'GP22', 'GND', 'GP21', 'GP20', 'GP19', 'GP18', 'GND', 'GP17', 'GP16']

# Pico pin: (SIDKick signal, its SID pin, colour)
SIDKICK = {
    1: ('D0', 15, BUS), 2: ('D1', 16, BUS), 12: ('D2', 17, BUS), 14: ('D3', 18, BUS),
    15: ('D4', 19, BUS), 16: ('D5', 20, BUS), 17: ('D6', 21, BUS), 19: ('D7', 22, BUS),
    20: ('A0', 9, BUS), 29: ('A1', 10, BUS), 31: ('A2', 11, BUS), 32: ('A3', 12, BUS),
    34: ('A4', 13, BUS), 26: ('PHI2', 6, BUS), 27: ('CS#', 8, BUS),
    40: ('VCC', 25, PWR), 38: ('GND', 14, GND), 3: ('R/W', 7, GND),
}
CIRCLE = {f'GP{n}' for n in (2, 3, 4, 5, 6, 7, 8, 16, 17, 18, 19)}

PITCH, ROWS, BW, BH = 2.54, 17.78, 21.0, 51.0     # Pico: pin pitch, row spacing, board
Y0 = (BH - 19 * PITCH) / 2                         # first pin from the board's top edge


def pins():
    """(pin number, side, index from the top, name) for all 40."""
    for i, name in enumerate(LEFT):
        yield i + 1, 'L', i, name
    for i, name in enumerate(RIGHT):
        yield 40 - i, 'R', i, name


def colour(n, name):
    if n in SIDKICK:
        return SIDKICK[n][2]
    return CIR if name in CIRCLE else '#000'


def card(out, ox, oy, s):
    """The 1:1 card (s=1) or its enlargement (with the pin numbers outside)."""
    add = out.append
    lx, rx = (BW - ROWS) / 2, (BW + ROWS) / 2
    add(f'<g transform="translate({ox} {oy}) scale({s})">')
    add(f'<path d="M{BW / 2 - 4} 0 v-2.6 h8 v2.6" fill="#ddd" stroke="#000" stroke-width="{0.15 if s == 1 else 0.08}" '
        f'stroke-dasharray="{"1 0.6" if s == 1 else "none"}"/>')
    add(f'<text x="{BW / 2}" y="-0.7" font-size="1.5" text-anchor="middle" font-weight="bold">USB</text>')
    add(f'<rect x="0" y="0" width="{BW}" height="{BH}" rx="1" fill="#fff" stroke="#000" '
        f'stroke-width="{0.15 if s == 1 else 0.08}" stroke-dasharray="{"1 0.6" if s == 1 else "none"}"/>')
    for n, side, i, name in pins():
        y = Y0 + i * PITCH
        x = lx if side == 'L' else rx
        add(f'<circle cx="{x}" cy="{y}" r="0.45" fill="none" stroke="#999" stroke-width="0.12"/>')
        sig = SIDKICK.get(n)
        nm = f'<tspan fill="{"#000" if sig else colour(n, name)}" font-weight="bold">{name}</tspan>'
        sk = f'<tspan fill="{sig[2]}" font-weight="bold">{sig[0]}</tspan>' if sig else ''
        parts = [nm, sk] if side == 'L' else [sk, nm]
        anchor, tx = ('start', x + 0.75) if side == 'L' else ('end', x - 0.75)
        text = '<tspan> </tspan>'.join(p for p in parts if p)
        add(f'<text x="{tx}" y="{y + 0.5}" font-size="1.4" text-anchor="{anchor}" '
            f'xml:space="preserve">{text}</text>')
        if s != 1:
            anchor, tx = ('end', -0.6) if side == 'L' else ('start', BW + 0.6)
            add(f'<text x="{tx}" y="{y + 0.4}" font-size="1.1" fill="#888" text-anchor="{anchor}">{n}</text>')
    if s != 1:
        add(f'<text x="{BW / 2}" y="{BH + 2.2}" font-size="1.3" text-anchor="middle" fill="#666">'
            f'Pico 2 W, top view; grey numbers: its pins</text>')
    add('</g>')


out = []
add = out.append
W, H = 210, 297
add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" viewBox="0 0 {W} {H}" '
    f'font-family="Helvetica, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#fff"/>')
add('<text x="15" y="18" font-size="6" font-weight="bold">Pico 2 W from the top, with the SIDKick pico</text>')
add('<text x="15" y="25" font-size="3.4" fill="#444">Each pin: its number, its name (printed only under the Pico), '
    'and the SIDKick signal on it.</text>')
add(f'<text x="15" y="30" font-size="3.4" fill="#444"><tspan fill="{BUS}" font-weight="bold">Orange</tspan>: bus. '
    f'<tspan fill="{PWR}" font-weight="bold">Red</tspan>: 5 V. <tspan fill="{GND}" font-weight="bold">Blue</tspan>: '
    f'GND (R/W to any GND). <tspan fill="{CIR}" font-weight="bold">Grey</tspan>: the circle generator\'s, keep free.</text>')

# The cut-out card, 1:1
add('<text x="15" y="42" font-size="3.6" font-weight="bold">1:1 card</text>')
for i, t in enumerate(['Print at 100 % (no "fit to page").',
                       'Check: the two rows of holes',
                       '17.8 mm apart, 20 holes in 48.3 mm.',
                       'Cut along the dashes, lay it on',
                       'the Pico, USB end to the USB.',
                       'Or cut it 15 mm wide, between',
                       'the rows, so it lies flat between',
                       'the solder joints.']):
    add(f'<text x="15" y="{48 + i * 4.6}" font-size="3.2" fill="#333">{t}</text>')
card(out, 15, 94, 1)
card(out, 45, 94, 1)
add('<text x="15" y="153" font-size="2.6" fill="#666">Two copies, one spare.</text>')

# The enlargement
card(out, 120 - 1.5 * BW + 25, 48, 3)
y = 48 + 3 * BH + 17
add(f'<text x="15" y="{y}" font-size="3.4" fill="#333">SID pin of each signal: D0–D7 15–22, A0–A4 9–13, '
    f'PHI2 6, R/W 7, CS# 8, GND 14, VCC 25. RES# (5) stays open.</text>')
add(f'<text x="15" y="{y + 5}" font-size="3.4" fill="#333">From firmware/controller/tools/pico_top_label.py; '
    f'the SIDKick side: docs/sidkick-wiring.png.</text>')
add('</svg>')

svg = os.path.join(DOCS, 'pico-top-label.svg')
with open(svg, 'w') as f:
    f.write('\n'.join(out) + '\n')
for fmt, name, extra in (('pdf', 'pico-top-label.pdf', []), ('png', 'pico-top-label.png', ['-w', '1600'])):
    subprocess.run(['rsvg-convert', '-f', fmt, *extra, '-o', os.path.join(DOCS, name), svg], check=True, cwd=DOCS)
print('wrote', svg, 'with .pdf and .png')
