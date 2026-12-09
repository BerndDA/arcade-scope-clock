#!/usr/bin/env python3
"""The test clip for @digi (src/digi.c): digi/clip.raw, 16 kHz mono, 16-bit little-endian.

  python3 tools/make_clip.py        (make clip)

Speech from macOS's `say`, then plucked chords (Karplus-Strong) over a bass,
then a sine sweep from 100 Hz to 7.5 kHz: speech shows how clear it is,
the chords how the noise sounds under music, the sweep where it aliases or
hisses. Each part is normalised and gently compressed, as the web radio will
do it live: with about 6 bits, loud and even is what can be heard.
"""
import math
import os
import random
import struct
import subprocess
import sys
import tempfile
import wave

HZ = 16000
TEXT = ("This is the arcade scope clock, talking through the SID chip. "
        "One register, written thirty two thousand times a second.")
OUT = os.path.join(os.path.dirname(__file__), '..', 'digi', 'clip.raw')


def speech():
    with tempfile.TemporaryDirectory() as d:
        aiff, wav = os.path.join(d, 's.aiff'), os.path.join(d, 's.wav')
        subprocess.run(['say', '-o', aiff, TEXT], check=True)
        subprocess.run(['afconvert', '-f', 'WAVE', '-d', f'LEI16@{HZ}', '-c', '1', aiff, wav], check=True)
        with wave.open(wav) as w:
            raw = w.readframes(w.getnframes())
    return [v / 32768 for v in struct.unpack(f'<{len(raw) // 2}h', raw)]


def pluck(freq, n, rnd):
    """Karplus-Strong: a plucked string, n samples"""
    period = max(2, round(HZ / freq))
    buf = [rnd.uniform(-1, 1) for _ in range(period)]
    out = []
    for i in range(n):
        j = i % period
        out.append(buf[j])
        buf[j] = 0.996 * 0.5 * (buf[j] + buf[(j + 1) % period])
    return out


def chords():
    rnd = random.Random(64)
    beat = HZ // 4
    # C, A minor, F, G: a strum of four notes per chord, the bass on the beat
    prog = [(130.8, [261.6, 329.6, 392.0, 523.3]), (110.0, [220.0, 261.6, 329.6, 440.0]),
            (87.3, [174.6, 220.0, 261.6, 349.2]), (98.0, [196.0, 246.9, 293.7, 392.0])]
    out = [0.0] * (len(prog) * 4 * beat + HZ // 2)
    for c, (bass, notes) in enumerate(prog):
        t0 = c * 4 * beat
        for k, f in enumerate(notes):
            for b in (0, 2):
                s = t0 + b * beat + k * HZ // 50
                for i, v in enumerate(pluck(f, 2 * beat, rnd)):
                    out[s + i] += 0.25 * v
        for i in range(4 * beat):
            out[t0 + i] += 0.35 * math.sin(2 * math.pi * bass * i / HZ) * math.exp(-i / (2.5 * beat))
    return out


def sweep(seconds=2.5, f0=100.0, f1=7500.0):
    n, ph, out = int(seconds * HZ), 0.0, []
    for i in range(n):
        f = f0 * (f1 / f0) ** (i / n)
        ph += 2 * math.pi * f / HZ
        out.append(0.7 * math.sin(ph))
    return out


def even(x):
    """Peak to 0.95, then a soft knee: loud and even"""
    p = max(abs(v) for v in x) or 1
    y = [math.tanh(2.0 * v / p) / math.tanh(2.0) for v in x]
    p = max(abs(v) for v in y) or 1
    return [0.95 * v / p for v in y]


def main():
    gap = [0.0] * (HZ // 3)
    clip = even(speech()) + gap + even(chords()) + gap + sweep() + gap
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'wb') as f:
        f.write(struct.pack(f'<{len(clip)}h', *(max(-32767, min(32767, round(v * 32767))) for v in clip)))
    print(f'{os.path.relpath(OUT)}: {len(clip) / HZ:.1f} s, {2 * len(clip) // 1024} KB')


if __name__ == '__main__':
    sys.exit(main())
