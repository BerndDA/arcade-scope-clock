#!/usr/bin/env python3
"""song.py ORIGINAL OURS HZ [WAV]: the game's song by the original engine's exact chip (test/song.cpp) beside ours (lean_host ...
song): the same length, each second's loudness, and that of three bands over all. Standard library only."""
import array, math, sys, wave

def bands(s, hz):
    """Loudness (sums of squares) below 300 Hz, up to 1500, above, second by second: two one-pole filters each, twice"""
    out, k = [], [1 - math.exp(-2 * math.pi * f / hz) for f in (300, 1500)]
    a = b = c = d = 0.0
    for at in range(0, len(s) - hz + 1, hz):
        e = [0.0, 0.0, 0.0]
        for x in s[at:at + hz]:
            a += k[0] * (x - a); b += k[0] * (a - b)
            c += k[1] * (x - c); d += k[1] * (c - d)
            e[0] += b * b; e[1] += (d - b) ** 2; e[2] += (x - d) ** 2
        out.append([x / hz for x in e])
    return out
db = lambda a, b: 10 * math.log10((a + 1e-9) / (b + 1e-9))

raw = array.array('h', open(sys.argv[1], 'rb').read())
ours, hz = open(sys.argv[2], 'rb').read(), int(sys.argv[3])
# theirs as ours: a low pass at half our rate, then our rate
k, a, b, low = 1 - math.exp(-2 * math.pi * 6000 / 44100), 0.0, 0.0, []
for x in raw: a += k * (x - a); b += k * (a - b); low.append(b)
n = int(len(low) * hz / 44100)
theirs = [low[int(i * 44100 / hz)] for i in range(n)]
mine = [x - 128.0 for x in ours]
if len(sys.argv) > 4:
    w = wave.open(sys.argv[4], 'wb'); w.setnchannels(1); w.setsampwidth(1); w.setframerate(hz); w.writeframes(ours); w.close()
t, o = bands(theirs, hz), bands(mine, hz)
end = lambda b: max([i for i, e in enumerate(b) if sum(e) > 1e-3 * max(map(sum, b))], default=0) + 1
m = min(end(t), end(o))
whole = db(sum(map(sum, o[:m])), sum(map(sum, t[:m])))
diff = [db(sum(e[i] for e in o[:m]), sum(e[i] for e in t[:m])) - whole for i in range(3)]
sec = [abs(db(sum(o[i]), sum(t[i])) - whole) for i in range(m)]
print(f"song: {end(o)} s, the original's {end(t)}; bands {', '.join(f'{d:+.1f}' for d in diff)} dB, a second {sorted(sec)[len(sec) // 2]:.1f} dB, "
      f"95 % within {sorted(sec)[int(.95 * len(sec))]:.1f}; loudest {max(map(abs, mine)):.0f} of 127, cut off {sum(x in (0, 255) for x in ours)} samples")
sys.exit(0 if abs(end(o) - end(t)) <= 2 and max(map(abs, diff)) < 3 and sorted(sec)[int(.95 * len(sec))] < 4 else 1)
