"""The D13-621GH's deflection amplifiers in ngspice: X and Y as design.py has them, into the tube's plates.

    python3 hardware/tube-board-d13-621gh/tools/xy_spice.py [--tube stiff] [--center 0.33] [--amp 2.5] [--wire pF]
        [--stray] [--follower 200k | sink:2.7k] [--set REE_X=1.2k HT=240] [--jumps V ...] [--keep]

From tube-board-74a-old's script (its docstring has the method), with its transistor models. Here: the D13-621GH's plate
capacitances (D1-D2 2.1 pF, D3-D4 1.1 pF; each plate to the rest 5 and 4 pF) and deflection factors at 1500 V (typ: the middle
of the range, 16.9 and 9.4 V/cm; stiff: its upper end, 18.75 and 10.3); the followers on current sinks (a PZTA42, the MMBTA42's chip in a SOT-223, with its base at
VBIAS and the given emitter resistor), or on a plain resistor; the centring as an offset at the second base.

A circle: gain, lag, distortion. Jumps at the position DAC's slew: how far the spot still is from its place when the beam
comes on, against an amplifier with one pole at 1 MHz (the HM 412, assumed).
"""
import argparse
import json
import math
import os
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(HERE, "..", "..", "tube-board-74a-old", "tools", "spice", "models.lib")
ap = argparse.ArgumentParser()
ap.add_argument("--wire", type=float, default=4.0, help="each socket wire, pF")
ap.add_argument("--pcb", type=float, default=4.0, help="each collector node on the board, pF")
ap.add_argument("--stray", action="store_true", help="the finished layout's capacitances (stray.json, by stray.py) in place of --pcb")
ap.add_argument("--set", nargs="*", default=[], help="override, e.g. RL=25k RS=510 (load and sink resistor)")
ap.add_argument("--jumps", type=float, nargs="*", default=[0.1, 0.5, 1.0, 2.0, 2.75], help="jumps at J6, V")
ap.add_argument("--ref", type=float, default=1.0, help="the reference amplifier's bandwidth, MHz (the HM 412's XY, assumed)")
ap.add_argument("--center", type=float, default=0.0, help="centring offset at the second base, V (6 mm: X 0.25, Y 0.25)")
ap.add_argument("--tube", choices=("typ", "stiff"), default="typ", help="deflection factor: middle or upper end of the sheet's range")
ap.add_argument("--follower", default="sink:2.7k", help="an emitter follower after each collector, its emitter resistor to GND (e.g. 120k)")
ap.add_argument("--amp", type=float, default=2.44, help="the circle's amplitude at J6, V")
ap.add_argument("--keep", action="store_true", help="print the netlists")
A = ap.parse_args()

F = 31250.0
SLEW = 1.1            # V/us at J6
VPI = {"typ": (16.875, 9.375), "stiff": (18.75, 10.275)}[A.tube]     # V per cm at 1500 V (the sheet's x 0.75)
MM_PER_V = {"X": 10 / VPI[0], "Y": 10 / VPI[1]}
STRAY = json.load(open(os.path.join(HERE, "stray.json")))["pF"] if A.stray else []
P = dict(RL="49.8k", RS="1k", REE_X="2.4k", REE_Y="4.3k", HT="252")
for kv in A.set:
    k, v = kv.split("=")
    P[k] = v
# plate pairs: (partner, to all other electrodes of each plate), pF
PLATES = {"X": (2.1, 7.1, 7.0), "Y": (1.1, 5.1, 4.9)}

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
        s += f"XF{n}{ax} ht {ax}c{n} {ax}f{n} MMBTA42_PH\n"
        if A.follower.startswith("sink:"):     # an MMBTA42 sink, its base at VBIAS
            s += f"XS{n}{ax} {ax}f{n} vbias {ax}g{n} MMBTA42_PH\nRF{n}{ax} {ax}g{n} 0 {A.follower[5:]}\n"
        else:
            s += f"RF{n}{ax} {ax}f{n} 0 {A.follower}\n"
        s += f"RP{n}{ax} {ax}f{n} {ax}p{n} 1k\n"
    return s


def node(n):
    """a net of the board -> its node here"""
    if n == "0":
        return n
    if n.startswith("PLATE_"):
        return f"{n[6]}p{n[7]}"
    ax, m = n.split("_")
    return ax + m.lower()


def loads(ax):
    """The collectors' resistors and capacitance: a lump, or with --stray the two strings with all that hangs on them"""
    if not A.stray:
        return (f"RL1{ax} ht {ax}c1 {P['RL']}\nRL2{ax} ht {ax}c2 {P['RL']}\n"
                f"CC1{ax} {ax}c1 0 {A.pcb}p\nCC2{ax} {ax}c2 0 {A.pcb}p\n")
    s, r = "", float(P["RL"].rstrip("k")) / 2
    for n in (1, 2):
        for k in "ab":
            nodes = ["ht"] + [f"{ax}l{n}{k}{i}" for i in (1, 2, 3)] + [f"{ax}c{n}"]
            s += "".join(f"RL{ax}{n}{k}{i} {nodes[i]} {nodes[i + 1]} {r}k\n" for i in range(4))
    return s + "".join(f"CS{ax}{i} {node(a)} {node(b)} {c}p\n" for i, (a, b, c) in enumerate(STRAY)
                       if a.replace("PLATE_", "")[0] == ax and (b == "0" or b.replace("PLATE_", "")[0] == ax))


def axis(ax, vin):
    cpp, ca, cb = PLATES[ax]
    w = A.wire
    return f"""* ---- {ax}
VIN{ax} {ax}in 0 {vin}
RSRC{ax} {ax}in {ax}j 100
RA1{ax} {ax}j {ax}sp 10k
RA2{ax} vb {ax}sp 10k
RA3{ax} {ax}s {ax}fb 10k
RA4{ax} {ax}fb 0 10k
XA{ax} {ax}sp {ax}fb {ax}s v12 0 OPA1678
VCEN{ax} {ax}vbx vb {A.center}
XB{ax} {ax}vbx {ax}r {ax}r v12 0 OPA1678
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
{loads(ax)}{out_stage(ax)}CPP{ax} {ax}p1 {ax}p2 {cpp}p
CG1{ax} {ax}p1 0 {ca - cpp + w}p
CG2{ax} {ax}p2 0 {cb - cpp + w}p
"""


def netlist(vx, vy):
    return f"""* deflection amplifiers
.include {MODELS}
{OPAMP}
VHT ht 0 {P['HT']}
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
AMP = A.amp
T0, T1 = 320.0, 576.0   # 8 orbits after 10 to settle
vecs = ["v(Xin)", "v(Yin)", "v(Xp1)-v(Xp2)", "v(Yp1)-v(Yp2)", "v(Xc1)", "v(Yc1)",
        "i(VM1X)", "i(VM2X)", "i(VM1Y)", "i(VM2Y)", "i(VHT)"]
cir = netlist(f"SIN(0 {AMP} {F:g} 0 0 0)", f"SIN(0 {AMP} {F:g} 0 0 90)")
t, xin, yin, xo, yo, xc, yc, ix1, ix2, iy1, iy2, iht = run(cir, 0.005, T1, vecs)
print(f"Deflection amplifiers, plates from the D13-621GH sheet, wire {A.wire:g} pF per plate, "
      + ("the layout's capacitances, " if A.stray else f"board {A.pcb:g} pF per collector, ") + (f"emitter followers ({A.follower} to GND), " if A.follower else "") + " ".join(f"{k}={v}" for k, v in P.items()))
sel = [i for i, x in enumerate(t) if T0 <= x < T1]
print(f"Collectors at rest: X {sum(xc[i] for i in sel) / len(sel):.0f} V, Y {sum(yc[i] for i in sel) / len(sel):.0f} V; "
      f"HT {-sum(iht[i] for i in sel) / len(sel) * 1e3:.1f} mA for both axes; "
      f"PZTA42 emitter current {min(min(ix1[i], ix2[i]) for i in sel) * 1e3:.2f}-"
      f"{max(max(ix1[i], ix2[i]) for i in sel) * 1e3:.2f} mA (X), "
      f"{min(min(iy1[i], iy2[i]) for i in sel) * 1e3:.2f}-{max(max(iy1[i], iy2[i]) for i in sel) * 1e3:.2f} mA (Y)")
print()
HTV = float(P["HT"])
RLV = float(P["RL"].rstrip("k")) * 1e3
for ax, vc in (("X", xc), ("Y", yc)):
    lo = min(vc[i] for i in sel)
    mean = sum((HTV - vc[i]) ** 2 for i in sel) / len(sel) / RLV
    print(f"  {ax} load ({P['RL']}, two strings of four): at most {HTV - lo:.0f} V = {(HTV - lo) / 4:.0f} V per resistor; spot held there "
          f"{(HTV - lo) ** 2 / RLV:.2f} W = {(HTV - lo) ** 2 / RLV / 8 * 1e3:.0f} mW each; circle {mean:.2f} W = {mean / 8 * 1e3:.0f} mW each")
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
