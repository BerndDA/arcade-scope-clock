"""The deflection amplifiers in ngspice: X and Y as design.py has them, into the tube's plates.

    python3 hardware/tube-board-74a-old/tools/xy_spice.py [--wire pF] [--pcb pF] [--follower 330k]
        [--set RL=25k RS=510 REE_X=1.95k REE_Y=3.4k] [--ref MHz] [--jumps V ...] [--keep]

--follower: an MMBTA42 emitter follower between each collector and its 1k, its emitter resistor
to GND, so the 50k loads see only the follower and the board. --set RL=...: other loads (RS keeps
the collectors near 124 V, REE the gain, which is 2 RL / REE).

Needs ngspice (brew install ngspice). Models: spice/models.lib (NXP's MMBTA42 for the PZTA42, the
same die; a generic 2N3904 for the MMBT3904 sinks). The OPA1678 is a behavioural op-amp:
16 MHz GBW, 9 V/us, 120 dB, rail to rail on 0-12 V. HT (+251 V) and +12 V are ideal.

Per axis: unit A makes VB + IN for one base, unit B buffers VB (7.95 V) for the other, each
through 100R; the PZTA42 pair with REE between the emitters, a 2N3904 sink (VBIAS 3.24 V, RS) under
each emitter, RL (2 x 100k) from HT to each collector, 1k to the plate. The plates' capacitances
from the 3ARP1 sheet (Telefunken, 1959): D1-D2 2.0 pF, D3-D4 1.8 pF; each plate to all other
electrodes 5.7 / 5.7 / 4.6 / 3.8 pF (this includes its partner, so the rest goes to AC ground).
Each plate also gets --wire (its socket wire, ~10-15 cm in the bundle) and each collector --pcb.

Two tests:
- A circle: X = 2.44 sin, Y = 2.44 cos at 31.25 kHz (the largest circle). Gain and phase lag of
  each axis, their difference (what the circle generator's trimmers and Y/X in @cal take up) and
  the distortion.
- Jumps: both inputs move by J volts at J6 at the position DAC's slew (MCP4922 0.55 V/us, x2 in
  the summer: 1.1 V/us), from LDAC. The firmware lights the beam SETTLE later (2 us now, 4 at most)
  and puts a dark orbit first only for jumps over (SETTLE/0.5 us + 1) x 450 codes (2.75 V at 2 us).
  For each J: how far the spot still is from where it goes, in mm, at 2, 3 and 4 us, on the tube
  and through a reference amplifier with one pole at --ref MHz (1: what the HM 412's XY is assumed
  to have; SETTLE was tuned on it); and when it stays within 0.1 mm.
"""
import argparse
import math
import os
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument("--wire", type=float, default=4.0, help="each socket wire, pF")
ap.add_argument("--pcb", type=float, default=2.0, help="each collector node on the board, pF")
ap.add_argument("--set", nargs="*", default=[], help="override, e.g. RL=25k RS=510 (load and sink resistor)")
ap.add_argument("--jumps", type=float, nargs="*", default=[0.1, 0.5, 1.0, 2.0, 2.75], help="jumps at J6, V")
ap.add_argument("--ref", type=float, default=1.0, help="the reference amplifier's bandwidth, MHz (the HM 412's XY, assumed)")
ap.add_argument("--follower", help="an emitter follower after each collector, its emitter resistor to GND (e.g. 120k)")
ap.add_argument("--keep", action="store_true", help="print the netlists")
A = ap.parse_args()

F = 31250.0
SLEW = 1.1            # V/us at J6
MM_PER_V = {"X": 10 / 16.6, "Y": 10 / 9.8}   # plate volts -> mm (design.py: 16.6 and 9.8 V/cm)
P = dict(RL="50k", RS="1k", REE_X="3.9k", REE_Y="6.8k")
for kv in A.set:
    k, v = kv.split("=")
    P[k] = v
# plate pairs: (partner, to all other electrodes of each plate), pF
PLATES = {"X": (2.0, 5.7, 5.7), "Y": (1.8, 4.6, 3.8)}

OPAMP = """.subckt OPA1678 inp inn out vcc vee
B1 0 n1 I=9m*tanh(0.1005*(v(inp)-v(inn))/9m)
C1 n1 0 1n
R1 n1 0 10Meg
B2 o2 0 V=max(min(v(n1), v(vcc)-0.05), v(vee)+0.05)
RO o2 out 20
.ends
"""


def out_stage(ax):
    """collector -> 1k -> plate, or with --follower: an MMBTA42 emitter follower in between"""
    if not A.follower:
        return f"RP1{ax} {ax}c1 {ax}p1 1k\nRP2{ax} {ax}c2 {ax}p2 1k\n"
    s = ""
    for n in (1, 2):
        s += (f"XF{n}{ax} ht {ax}c{n} {ax}f{n} MMBTA42_PH\nRF{n}{ax} {ax}f{n} 0 {A.follower}\n"
              f"RP{n}{ax} {ax}f{n} {ax}p{n} 1k\n")
    return s


def axis(ax, vin):
    cpp, ca, cb = PLATES[ax]
    w, pcb = A.wire, A.pcb
    return f"""* ---- {ax}
VIN{ax} {ax}in 0 {vin}
RSRC{ax} {ax}in {ax}j 100
RA1{ax} {ax}j {ax}sp 10k
RA2{ax} vb {ax}sp 10k
RA3{ax} {ax}s {ax}fb 10k
RA4{ax} {ax}fb 0 10k
XA{ax} {ax}sp {ax}fb {ax}s v12 0 OPA1678
XB{ax} vb {ax}r {ax}r v12 0 OPA1678
RB1{ax} {ax}s {ax}b1 100
RB2{ax} {ax}r {ax}b2 100
XQ1{ax} {ax}c1 {ax}b1 {ax}e1 MMBTA42_PH
XQ2{ax} {ax}c2 {ax}b2 {ax}e2 MMBTA42_PH
REE{ax} {ax}e1 {ax}e2 {P['REE_' + ax]}
VM1{ax} {ax}e1 {ax}m1 0
VM2{ax} {ax}e2 {ax}m2 0
QS1{ax} {ax}m1 vbias {ax}se1 Q3904
QS2{ax} {ax}m2 vbias {ax}se2 Q3904
RS1{ax} {ax}se1 0 {P['RS']}
RS2{ax} {ax}se2 0 {P['RS']}
RL1{ax} ht {ax}c1 {P['RL']}
RL2{ax} ht {ax}c2 {P['RL']}
CC1{ax} {ax}c1 0 {pcb}p
CC2{ax} {ax}c2 0 {pcb}p
{out_stage(ax)}CPP{ax} {ax}p1 {ax}p2 {cpp}p
CG1{ax} {ax}p1 0 {ca - cpp + w}p
CG2{ax} {ax}p2 0 {cb - cpp + w}p
"""


def netlist(vx, vy):
    return f"""* deflection amplifiers
.include {os.path.join(HERE, 'spice', 'models.lib')}
{OPAMP}
VHT ht 0 251
V12 v12 0 12
R33 v12 vb 5.1k
R34 vb 0 10k
C28 vb 0 1u
R35 v12 vbias 2.7k
R36 vbias 0 1k
C29 vbias 0 1u
{axis('X', vx)}{axis('Y', vy)}"""


def run(cir, step, t_end, vecs):
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, "out.txt")
        cir += f"""
.options reltol=1e-4
.control
tran {step}u {t_end}u 0 {step}u
linearize
wrdata {out} {' '.join(vecs)}
.endc
.end
"""
        if A.keep:
            print(cir)
        path = os.path.join(d, "c.cir")
        open(path, "w").write(cir)
        r = subprocess.run(["ngspice", "-b", path], capture_output=True, text=True)
        if not os.path.exists(out):
            raise SystemExit(r.stdout[-3000:] + r.stderr[-3000:])
        rows = [[float(x) for x in line.split()] for line in open(out)]
    # wrdata: t v1 t v2 ...
    cols = [[r[0] * 1e6 for r in rows]] + [[r[2 * i + 1] for r in rows] for i in range(len(vecs))]
    if cols[0][-1] < t_end - 0.1:
        raise SystemExit(f"ngspice stopped at {cols[0][-1]:.2f} us")
    return cols


def dft(t, v, k, a, b):
    """amplitude and phase (deg) of harmonic k of F over [a, b) us"""
    re = im = 0.0
    n = 0
    for ti, vi in zip(t, v):
        if a <= ti < b:
            ph = 2 * math.pi * k * F * ti * 1e-6
            re += vi * math.cos(ph)
            im += vi * math.sin(ph)
            n += 1
    return 2 * math.hypot(re, im) / n, math.degrees(math.atan2(re, im))


# ------------------------------------------------------------------ the circle
AMP = 2.44
T0, T1 = 320.0, 576.0   # 8 orbits after 10 to settle
vecs = ["v(Xin)", "v(Yin)", "v(Xp1)-v(Xp2)", "v(Yp1)-v(Yp2)", "v(Xc1)", "v(Yc1)",
        "i(VM1X)", "i(VM2X)", "i(VM1Y)", "i(VM2Y)", "i(VHT)"]
cir = netlist(f"SIN(0 {AMP} {F:g} 0 0 0)", f"SIN(0 {AMP} {F:g} 0 0 90)")
t, xin, yin, xo, yo, xc, yc, ix1, ix2, iy1, iy2, iht = run(cir, 0.005, T1, vecs)
print(f"Deflection amplifiers, plates from the 3ARP1 sheet, wire {A.wire:g} pF per plate, board {A.pcb:g} pF "
      f"per collector, " + (f"emitter followers ({A.follower} to GND), " if A.follower else "") + " ".join(f"{k}={v}" for k, v in P.items()))
sel = [i for i, x in enumerate(t) if T0 <= x < T1]
print(f"Collectors at rest: X {sum(xc[i] for i in sel) / len(sel):.0f} V, Y {sum(yc[i] for i in sel) / len(sel):.0f} V; "
      f"HT {-sum(iht[i] for i in sel) / len(sel) * 1e3:.1f} mA for both axes; "
      f"PZTA42 emitter current {min(min(ix1[i], ix2[i]) for i in sel) * 1e3:.2f}-"
      f"{max(max(ix1[i], ix2[i]) for i in sel) * 1e3:.2f} mA (X), "
      f"{min(min(iy1[i], iy2[i]) for i in sel) * 1e3:.2f}-{max(max(iy1[i], iy2[i]) for i in sel) * 1e3:.2f} mA (Y)")
print()
print(f"The largest circle ({AMP} V at J6, 31.25 kHz):")
res = {}
for ax, vi, vo in (("X", xin, xo), ("Y", yin, yo)):
    ai, pi = dft(t, vi, 1, T0, T1)
    ao, po = dft(t, vo, 1, T0, T1)
    lag = (pi - po) % 360
    if lag > 180:
        lag -= 360
    # the plates' polarity doesn't matter here: take the lag modulo 180
    if lag > 90:
        lag -= 180
    elif lag < -90:
        lag += 180
    harm = [dft(t, vo, k, T0, T1)[0] for k in (2, 3, 4, 5)]
    thd = math.sqrt(sum(h * h for h in harm)) / ao
    res[ax] = (ao / ai, lag)
    print(f"  {ax}: gain {ao / ai:5.2f} ({ao * MM_PER_V[ax]:4.1f} mm radius), lag {lag:5.2f} deg = {lag / 360 * 32:4.2f} us, "
          f"distortion {thd * 100:.2f} % (2nd {harm[0] / ao * 100:.2f} %, 3rd {harm[1] / ao * 100:.2f} %)")
d = res["Y"][1] - res["X"][1]
flat = 1 - math.sqrt((1 - math.sin(math.radians(abs(d)))) / (1 + math.sin(math.radians(abs(d)))))
print(f"  Y lags X by {d:+.2f} deg: untrimmed, a circle becomes an ellipse at 45 deg, {flat * 100:.1f} % flat "
      f"(the filter trimmers take it up)")
print(f"  common lag {(res['X'][1] + res['Y'][1]) / 2:.1f} deg: the blanking PHASE moves "
      f"{(res['X'][1] + res['Y'][1]) / 2 / 5.625:.1f} steps (5.6 deg) later than on the HM 412")

# ------------------------------------------------------------------ the jumps
GAP = 40.0
pts = ["0 0"]
events = []
for k, j in enumerate(A.jumps):
    s = 10 + 2 * GAP * k
    r = j / SLEW
    pts += [f"{s}u 0", f"{s + r}u {j}", f"{s + GAP}u {j}", f"{s + GAP + r}u 0"]
    events.append((s, j))
t_end = 10 + 2 * GAP * len(A.jumps)
pwl = "PWL(" + " ".join(pts) + ")"
t, xin, yin, xo, yo = run(netlist(pwl, pwl), 0.01, t_end, ["v(Xin)", "v(Yin)", "v(Xp1)-v(Xp2)", "v(Yp1)-v(Yp2)"])


def at(col, tt):
    return col[int(round((tt - t[0]) / (t[1] - t[0])))]   # linearized: even steps


def lowpass(v, mhz):
    """the input through one pole at mhz: the reference amplifier"""
    a = (t[1] - t[0]) * 2 * math.pi * mhz
    y, out = v[0], []
    for x in v:
        y += (x - y) * a
        out.append(y)
    return out


print()
print(f"Jumps (both axes, at the DAC's slew from LDAC): the spot's distance from where it goes, mm, tube / reference")
print(f"(one pole at {A.ref:g} MHz, assumed for the HM 412's XY), when the beam comes on after SETTLE; and when it stays within 0.1 mm")
print(f"{'J6':>6} {'X mm':>5}   {'axis':>4}  {'at 2 us':>13} {'at 3 us':>13} {'at 4 us':>13}   {'<0.1 mm':>15}")
refs = {"X": lowpass(xin, A.ref), "Y": lowpass(yin, A.ref)}
for s, j in events:
    for ax, vo in (("X", xo), ("Y", yo)):
        vr = refs[ax]
        v0, v1 = at(vo, s - 0.5), at(vo, s + GAP - 0.5)
        mm = MM_PER_V[ax]
        g = abs(v1 - v0) / j
        err = lambda tt: abs(v1 - at(vo, s + tt)) * mm
        ref = lambda tt: abs(j - at(vr, s + tt)) * g * mm
        cells = " ".join(f"{err(x):5.2f} / {ref(x):5.2f}" for x in (2, 3, 4))
        settle_t = settle_r = 0.0
        for n, x in enumerate(t):
            if s <= x < s + GAP - 1:
                if abs(v1 - vo[n]) * mm >= 0.1:
                    settle_t = x - s
                if abs(j - vr[n]) * g * mm >= 0.1:
                    settle_r = x - s
        lab = f"{j:5.2f}V {j * res['X'][0] * MM_PER_V['X']:5.1f}" if ax == "X" else f"{'':6} {'':5}"
        print(f"{lab}   {ax:>4}  {cells}   {settle_t:5.2f} / {settle_r:5.2f} us")
