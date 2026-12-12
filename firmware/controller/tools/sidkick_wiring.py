#!/usr/bin/env python3
"""The SIDKick pico's pins on a photo, with the Pico 2 W pin each one goes to.

Writes docs/sidkick-wiring.svg (the photo, docs/sidkick-photo.png, referenced,
not embedded) and renders docs/sidkick-wiring.png with rsvg-convert.
Hole positions are in the photo's pixels, read off by eye.

Pin numbers: the left row has no pins at its top end. The SIDKick needs no
filter caps, so those are SID pins 1-4 (any other four would include VCC,
GND or the bus), and the line-out header sits there. So the left row is
pins 5-14 from the top, the right row 28-15.
"""
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, '..', 'docs')

PW, PH = 1271, 2034          # the photo
OX, OY = 660, 150            # where it sits on the canvas
W, H = OX + PW + 640, OY + PH + 300

BUS, PWR, GND, OFF = '#e07a00', '#d0202a', '#2050c0', '#888888'

# SID pin: (signal, to, colour)
PINS = {
    5: ('RES#', 'open', OFF),
    6: ('PHI2', 'GP20 (Pico pin 26)', BUS),
    7: ('R/W', 'GND', GND),
    8: ('CS#', 'GP21 (Pico pin 27)', BUS),
    9: ('A0', 'GP15 (Pico pin 20)', BUS),
    10: ('A1', 'GP22 (Pico pin 29)', BUS),
    11: ('A2', 'GP26 (Pico pin 31)', BUS),
    12: ('A3', 'GP27 (Pico pin 32)', BUS),
    13: ('A4', 'GP28 (Pico pin 34)', BUS),
    14: ('GND', 'GND (Pico pin 38)', GND),
    15: ('D0', 'GP0 (Pico pin 1)', BUS),
    16: ('D1', 'GP1 (Pico pin 2)', BUS),
    17: ('D2', 'GP9 (Pico pin 12)', BUS),
    18: ('D3', 'GP10 (Pico pin 14)', BUS),
    19: ('D4', 'GP11 (Pico pin 15)', BUS),
    20: ('D5', 'GP12 (Pico pin 16)', BUS),
    21: ('D6', 'GP13 (Pico pin 17)', BUS),
    22: ('D7', 'GP14 (Pico pin 19)', BUS),
    23: ('POTY', '–', OFF),
    24: ('POTX', '–', OFF),
    25: ('VCC 5 V', 'VBUS (Pico pin 40)', PWR),
    26: ('EXT IN', '–', OFF),
    27: ('AUDIO (PWM)', '– (line out instead)', OFF),
    28: ('VDD', '– (not needed)', OFF),
}

# Hole centres in the photo: left row pins 5..14, right row 28..15 (top to bottom)
LEFT_Y = [630, 722, 826, 930, 1032, 1136, 1240, 1344, 1450, 1558]
RIGHT_Y = [205, 302, 402, 502, 606, 710, 810, 912, 1016, 1124, 1230, 1336, 1442, 1546]


def left_x(y):
    return 450 + (y - 630) * 12 / 930


def right_x(y):
    return 1040 + (y - 205) * 28 / 1340


LINE_OUT = [(95, 'R', '#7a3db8'), (195, 'GND', GND), (295, 'L', '#7a3db8')]   # header, top to bottom
LINE_OUT_X = 300

out = []
add = out.append
add(f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
    f'width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Helvetica, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
add(f'<image xlink:href="sidkick-photo.png" x="{OX}" y="{OY}" width="{PW}" height="{PH}"/>')
add(f'<text x="{W / 2}" y="70" font-size="52" font-weight="bold" text-anchor="middle">'
    f'SIDKick pico 2350 → bare Pico 2 W (make flash-sidkick)</text>')
add(f'<text x="{W / 2}" y="120" font-size="32" text-anchor="middle" fill="#444">'
    f'SID pin, signal, and where it goes. Orange: bus. Red: 5 V. Blue: GND. Grey: leave open.</text>')


def label(hx, hy, ty, side, num, sig, to, col):
    hx, hy, ty = hx + OX, hy + OY, ty + OY
    tx = OX - 30 if side == 'L' else OX + PW + 30
    add(f'<line x1="{hx}" y1="{hy}" x2="{tx}" y2="{ty}" stroke="#000" stroke-width="7" opacity="0.55"/>')
    add(f'<line x1="{hx}" y1="{hy}" x2="{tx}" y2="{ty}" stroke="{col}" stroke-width="3.5"/>')
    add(f'<circle cx="{hx}" cy="{hy}" r="24" fill="none" stroke="#000" stroke-width="8" opacity="0.55"/>')
    add(f'<circle cx="{hx}" cy="{hy}" r="24" fill="none" stroke="{col}" stroke-width="5"/>')
    anchor, x = ('end', tx - 10) if side == 'L' else ('start', tx + 10)
    head = f'{num}  ' if num else ''
    if side == 'L':
        text = (f'<tspan fill="{col}" font-weight="bold">{sig}</tspan>'
                f'<tspan fill="#222"> → {to}</tspan><tspan fill="#666" font-weight="bold">  {num}</tspan>'
                if num else f'<tspan fill="{col}" font-weight="bold">{sig}</tspan><tspan fill="#222"> {to}</tspan>')
    else:
        text = (f'<tspan fill="#666" font-weight="bold">{head}</tspan>'
                f'<tspan fill="{col}" font-weight="bold">{sig}</tspan><tspan fill="#222"> → {to}</tspan>')
    add(f'<text x="{x}" y="{ty + 11}" font-size="31" text-anchor="{anchor}" xml:space="preserve">{text}</text>')


for i, y in enumerate(LEFT_Y):
    n = 5 + i
    label(left_x(y), y, y, 'L', n, *PINS[n])
for i, y in enumerate(RIGHT_Y):
    n = 28 - i
    label(right_x(y), y, y, 'R', n, *PINS[n])
for y, sig, col in LINE_OUT:
    label(LINE_OUT_X, y, y, 'L', None, 'line out ' + sig, '→ amp' if sig != 'GND' else '→ amp GND', col)

notes = [
    'Pins 1–4 (the filter caps) aren\'t fitted: the line-out header sits there. That gives the numbering.',
    'Check before wiring (unpowered): pin 14 and the line-out\'s middle pin beep to each other.',
    'Line out R / GND / L from the top, as the SIDKick README says. About 2 V RMS: amp gain down.',
    'Not used: the 2-pin header at the bottom, the four inner holes, the two holes left of them, the square pads.',
    'Keep the SIDKick\'s USB unplugged while VBUS feeds pin 25.',
]
for i, t in enumerate(notes):
    add(f'<text x="60" y="{OY + PH + 70 + i * 46}" font-size="31" fill="#222">{t}</text>')
add('</svg>')

svg = os.path.join(DOCS, 'sidkick-wiring.svg')
with open(svg, 'w') as f:
    f.write('\n'.join(out) + '\n')
png = os.path.join(DOCS, 'sidkick-wiring.png')
subprocess.run(['rsvg-convert', '-w', '1600', '-o', png, svg], check=True, cwd=DOCS)
print('wrote', svg, 'and', png)
