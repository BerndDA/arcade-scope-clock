"""The blanking driver in ngspice, for the D14-362: tube-board-74a-old's push-pull driver, now behind a digital isolator.

    python3 hardware/tube-board-d14-362/tools/blank_spice.py [--dac V] [--cg1 pF] [--rail V] [--keep]
    python3 hardware/tube-board-d14-362/tools/blank_spice.py --trim [R79 ...]      the brightness range over RV1, with tolerances

Needs ngspice. Models: tube-board-74a-old's spice/models.lib. Voltages against the cathode K. What differs
from that board's script: BLK_O is the ISO7710's push-pull output (5 V behind 40 ohm, 20 ns late) in place of
the 6N137's open collector and its 1k; R84 + R156 are 1.24M, so the dimmest level is lower; the cut-offs are the D14-362's at
1500 V: -16.5 and -49 V (the sheet's range x 0.75) and the middle.

For each lit arc of 1 and 2 octants: when the beam reaches half its steady current, when it falls below half and
5 %, the light against ideal edges and its centre against the ideal one. The beam current is (g1 - V_co)^2.5.
Then the currents from V5K and into G_NEG (dark; an edge every 4 us; beam on).
"""
import argparse
import os
import re
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(HERE, "..", "..", "tube-board-74a-old", "tools", "spice", "models.lib")
ap = argparse.ArgumentParser()
ap.add_argument("--rail", type=float, default=-118.0, help="G_NEG against K, V")
ap.add_argument("--dac", type=float, nargs="*", help="DAC volts (default: brightest and two dimmer levels)")
ap.add_argument("--cg1", type=float, default=20.0, help="g1 and its wire, pF")
ap.add_argument("--set", nargs="*", default=[], help="override a value, e.g. CS=100p RDN=2.2Meg")
ap.add_argument("--unit", type=float, default=4.0, help="the short arcs' length and the busy pattern's period / 2, us (4: an octant)")
ap.add_argument("--trim", nargs="*", help="only g1's level with the beam on, over RV1 and the DAC, for these values of R79")
ap.add_argument("--keep", action="store_true", help="print the netlist")
A = ap.parse_args()

# BLANK: (start, length) in us
U = A.unit
PULSES = [(20, U), (36, 2 * U), (56, 30)] + [(100 + 2 * U * i, U) for i in range(int(64 / (2 * U)))]
T_END = 170
BUSY = (100, 164)

NEW = dict(R24="10k", R25="2.2k", CB="0", RQ3="4.7k", RH="33k", CP="440p", RDN="2Meg", RA="1.24Meg",
           RB="1Meg", CREF="100n", RV1="1m", R79="100k", CPD="220p", RPD="1k", RCL="1Meg", V5="5")


def pwl():
    pts = ["0 0"]
    for s, n in PULSES:
        a, b = s + 0.02, s + n + 0.02   # the inverter's and the isolator's delay
        pts += [f"{a}u 0", f"{a + 0.015}u 1", f"{b}u 1", f"{b + 0.015}u 0"]
    return " ".join(pts)


def netlist(vdac, p):
    common = f"""* blanking driver
.include {MODELS}
.model SW6N SW(VT=0.5 VH=0.05 RON=25 ROFF=1e9)
V5K v5k 0 {p['V5']}
VGN gneg 0 {p.get('RAIL', A.rail)}
VBL bl 0 PWL({pwl()})
BISO isoo 0 V=5*(1-v(bl))
RISO isoo blko 40
C6 blko 0 5p
R24 v5k blko {p['R24']}
R25 blko q3b {p['R25']}
XQ3 q3c q3b v5k MMBTA92_PH
VDAC brtb 0 {vdac}
XQ4 0 drv grid MMBTA42_PH
XQ5 gneg drv grid MMBTA92_PH
R29 grid g1 1k
CG1 g1 0 {A.cg1}p
CPCB drv 0 2p
"""
    if True:
        body = f"""RQ3 q3c 0 {p['RQ3']}
RH q3c cbe {p['RH']}
CP q3c cbe {p['CP']}
DR 0 cbe BAS21
XQ17 drv 0 cbe MMBTA92_PH
RDN1 drv drvm {_half(p['RDN'])}
RDN2 drvm gneg {_half(p['RDN'])}
RA v5k ref {p['RA']}
RB ref gneg {p['RB']}
CREF ref 0 {p['CREF']}
RRV1 v5k qsr {p['RV1']}
R79 qsr qse {p['R79']}
XQ14 ref brtb qse MMBTA92_PH
DCL drv cle BAS21
RCL cle ref {p['RCL']}
XQ15 gneg ref cle MMBTA92_PH
CPD blko pde {p['CPD']}
DPD 0 pde BAS21
XQ18 pdb 0 pde MMBTA92_PH
RPD pdb gneg {p['RPD']}
XQ16 drv pdb gneg MMBTA42_PH
"""
        if p["CB"] != "0":
            body += f"CB blko q3b {p['CB']}\n"
    return common + body


def _half(v):
    """'2.2Meg' -> '1.1Meg' (two resistors in series)"""
    units = {"Meg": 1e6, "k": 1e3}
    for u, f in units.items():
        if v.endswith(u):
            return f"{float(v[:-len(u)]) * f / 2:g}"
    return f"{float(v) / 2:g}"


def run(vdac, p):
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, "out.txt")
        cir = netlist(vdac, p) + f"""
.options reltol=1e-3
.control
tran 2n {T_END}u 0 2n
wrdata {out} v(g1) v(drv) i(V5K) i(VGN)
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
        rows = []
        for line in open(out):
            f = line.split()
            # wrdata: t v(g1) t v(drv) t i(V5K) t i(VGN)
            rows.append((float(f[0]) * 1e6, float(f[1]), float(f[3]), float(f[5]), float(f[7])))
    if rows[-1][0] < T_END - 1:
        raise SystemExit(f"ngspice stopped at {rows[-1][0]:.2f} us:\n" + r.stdout[-2000:])
    return rows


def first(rows, cond, after):
    return next((t for t, *v in rows if t >= after and cond(v)), float("nan"))


def analyse(rows, v_co):
    beam = lambda g: max(0.0, g - v_co) ** 2.5
    s, n = PULSES[2]
    g_on = next(g for t, g, *_ in rows if t >= s + n - 0.5)
    full = beam(g_on)
    if full == 0:
        return g_on, None
    res = []
    for s, n in PULSES[:2]:
        on50 = first(rows, lambda v: beam(v[0]) >= 0.5 * full, s) - s
        off50 = first(rows, lambda v: beam(v[0]) < 0.5 * full, s + n) - (s + n)
        off5 = first(rows, lambda v: beam(v[0]) < 0.05 * full, s + n) - (s + n)
        seg = [(t, beam(g)) for t, g, *_ in rows if s - 2 <= t < s + n + 10]
        light = sum((seg[i + 1][0] - seg[i][0]) * seg[i][1] for i in range(len(seg) - 1)) / full
        centre = sum((seg[i + 1][0] - seg[i][0]) * seg[i][1] * seg[i][0] for i in range(len(seg) - 1)) / full / light if light else float("nan")
        res.append((on50, off50, off5, light / n, centre - (s + n / 2)))
    return g_on, res


def avg(rows, col, a, b):
    seg = [(x[0], x[col]) for x in rows if a <= x[0] < b]
    tot = sum((seg[i + 1][0] - seg[i][0]) * seg[i][1] for i in range(len(seg) - 1))
    return tot / (seg[-1][0] - seg[0][0])


def level(vdac, p):
    """g1 with the beam on, steady"""
    with tempfile.TemporaryDirectory() as d:
        cir = netlist(vdac, p).replace(f"PWL({pwl()})", "1") + "\n.control\nop\nprint v(g1)\n.endc\n.end\n"
        path = os.path.join(d, "c.cir")
        open(path, "w").write(cir)
        r = subprocess.run(["ngspice", "-b", path], capture_output=True, text=True)
    m = re.search(r"v\(g1\) = (\S+)", r.stdout)
    if not m:
        raise SystemExit(r.stdout[-2000:] + r.stderr[-2000:])
    return float(m.group(1))


def trim(values):
    """The sheet's limits: g1 at most 20 V above the tube's cut-off (averaged over 1 ms) and never above 0 V. The tolerances the bad way: the
    grid rail's zener 114 V in place of 120 V, V5K +3 %, the resistors 1 %; "low": all of them the other way"""
    k = lambda v, f: f"{float(v.rstrip('Megk')) * f:g}{v.lstrip('0123456789.')}"
    print("g1 with the beam on, V against K. High, low: the tolerances. 20 V: the deepest cut-off that DAC 0 V, high, may meet")
    print(f"{'R79':>5} {'RV1':>4}  {'DAC 0 V':>8} {'high':>6} {'low':>6}   {'4.5 V':>6}   {'20 V':>6}")
    for r in values:
        for rv in ("1m", "25k", "50k"):
            q = dict(p, R79=r, RV1=rv)
            hi = dict(q, R79=k(r, 0.99), RA=k(q["RA"], 0.99), RB=k(q["RB"], 1.01), V5="5.15", RAIL=A.rail + 6)
            lo = dict(q, R79=k(r, 1.01), RA=k(q["RA"], 1.01), RB=k(q["RB"], 0.99), V5="4.85", RAIL=A.rail - 6)
            a, b, c, d = level(0, q), level(0, hi), level(0, lo), level(4.5, q)
            print(f"{r:>5} {'0' if rv == '1m' else rv:>4}  {a:8.1f} {b:6.1f} {c:6.1f}   {d:6.1f}   {b - 20:6.1f}")
    q = dict(p, R79=values[0], RV1="1m")
    print(f"R79 {values[0]}, RV1 at 0: " + ", ".join(f"DAC {v:g} V {level(v, q):.1f}" for v in (0, 0.5, 1, 1.5, 2, 2.5, 3, 3.5, 4)))


p = dict(NEW)
for kv in A.set:
    k, v = kv.split("=")
    p[k] = v
if A.trim is not None:
    trim(A.trim or [p["R79"]])
    raise SystemExit
dacs = A.dac if A.dac is not None else [0.0, 2.5, 3.6, 4.5]
print("push-pull driver" + f", g1 load {A.cg1:g} pF"
      + ", " + " ".join(f"{k}={v}" for k, v in p.items()))
print(f"{'DAC':>5} {'g1 on':>6} {'cut-off':>7}   {'on50':>5} {'off50':>5} {'off5':>5} {'1 oct':>5} {'shift':>6}"
      f"   {'on50':>5} {'off50':>5} {'off5':>5} {'2 oct':>5} {'shift':>6}   {'I(V5K)':>7} {'I(GNEG) dark/busy/on':>21}")
for vdac in dacs:
    rows = run(vdac, p)
    i5 = -avg(rows, 3, BUSY[0], BUSY[1]) * 1e3
    ig_dark = avg(rows, 4, 2, 19) * 1e3
    ig_busy = avg(rows, 4, BUSY[0], BUSY[1]) * 1e3
    ig_on = avg(rows, 4, 70, 85) * 1e3
    for v_co in (-49.0, -44.0, -38.0):
        g_on, res = analyse(rows, v_co)
        if res is None:
            print(f"{vdac:5.2f} {g_on:6.1f} {v_co:7.0f}   beam stays below cut-off{'':58}{i5:6.2f}m  {ig_dark:5.2f} {ig_busy:5.2f} {ig_on:5.2f} mA")
            continue
        (a1, b1, c1, l1, s1), (a2, b2, c2, l2, s2) = res
        print(f"{vdac:5.2f} {g_on:6.1f} {v_co:7.0f}   {a1:5.2f} {b1:5.2f} {c1:5.2f} {l1:5.0%} {s1:+6.2f}"
              f"   {a2:5.2f} {b2:5.2f} {c2:5.2f} {l2:5.0%} {s2:+6.2f}   {i5:6.2f}m  {ig_dark:5.2f} {ig_busy:5.2f} {ig_on:5.2f} mA")
