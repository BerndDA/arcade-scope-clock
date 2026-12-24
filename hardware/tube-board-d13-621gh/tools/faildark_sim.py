"""Does the D13-621GH board go dark when something fails? The whole beam-off chain, fault by fault.

    python3 hardware/tube-board-d13-621gh/tools/faildark_sim.py [--none] [--late | --early]

Needs ngspice. A tube with 1500 V on it and no deflection burns a spot, and the ladder holds its voltage for ~0.3 s
after HT has gone. So BLANK is held high all the time (the worst case: the circle generator has its own supply and
notices nothing), a fault comes at t = 0, and the question is whether the beam is off before the deflection is.

The monitor: the deflection draws a constant 13.5 mA from HT, but only with both HT and +12 V (the sinks' bias) there. Q28, a
PNP across R149 in that line, conducts while it flows, and passes HT through D36 (120 V) and R151 / R152 to U11's second
input: beam on only with current AND enough HT.

Two steps. The supplies and the logic, in steps of 0.5 us: VIN15 with its 43 uF and the loads as constant power; L78L12 and both
HT7550 as current-limited regulators; the sinks' bias (C29); HT with 4.8 uF and its loads, the boost at most 7.5 W, off below 7.6 V
in; the monitor (Q28 on above VBE / R149, C78 on its output), U11; U6 (high without side 1, nothing
without side 2); PS1 off below 7.5 V in, its 25 V on 10 uF (C22 + C79
at their bias) with the heater as constant power until R20 / R109 stop it at 13 V, its 10 V tap on C25; without PS1 the tap empties through the
module's 15 V rectifier as the 25 V falls. Then the grid driver transistor by transistor in ngspice (NXP's models), fed
with that V5K and U6 output; g1 with 20 pF. Not modelled: the ladder (hv_sim.py: slow), the supplies' own dynamics.

--none: without the monitor. --late, --early: its tolerances so that it trips as late, as early as it can (U11's threshold 0.8 or 2.0 V,
D36 +-5 %, VBE of a hot or a cold Q28).

"Lit": g1 above -56 V, the highest cut-off. "Deflection gone": the sinks below a third of their current, +12 V below 6 V, or HT below
100 V. "Still spot": both at once.
"""
import argparse
import os
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(HERE, "..", "..", "tube-board-74a-old", "tools", "spice", "models.lib")
ap = argparse.ArgumentParser()
ap.add_argument("--none", action="store_true", help="without the monitor")
ap.add_argument("--late", action="store_true", help="trips as late as it can")
ap.add_argument("--early", action="store_true", help="trips as early as it can")
A = ap.parse_args()
R149, R151, R152, C78, ITOT = 62.0, 1e6, 20e3, 1e-9, 13.5e-3
VBE, VZ, VTH = (0.42, 114.0, 0.8) if A.late else (0.66, 126.0, 2.0) if A.early else (0.58, 120.0, 1.5)     # VBE at 100, 0, 25 C: MMBTA92 in ngspice

# name, what fails, how long to look (ms)
CASES = [("15 V gone (power switch)", {"src"}, 12), ("+12 V regulator dead", {"u2"}, 12), ("+5 V shorted", {"s5"}, 1),
         ("boost dead", {"bst"}, 80), ("HT shorted (100 ohm)", {"bst", "sht"}, 5), ("PS1 dead (heater's supply)", {"ps"}, 60),
         ("V5K shorted", {"s5k"}, 1), ("BLANK's cable pulled", {"bl"}, 1), ("power on, heater still hot", {"cold"}, 90)]
clip = lambda x, a, b: max(a, min(b, x))


def rails(fault, tend):
    """[(ms, v5k, U6's output, ht, v12, sinks 0..1)]"""
    dt = 0.5e-6
    cold = "cold" in fault
    x = dict(vin=14.8, v12=12.0, vb=3.24, v5=5.0, ht=252.0, v25=25.0, v10=10.0, v5k=5.0)
    if cold:
        x = dict.fromkeys(x, 0.0)
    div = R152 / (R151 + R152)
    mon, out = 0.0 if cold else (252 - VZ) * div, []
    n = int((tend + 0.05) * 1e-3 / dt)
    for i in range(n):
        t = i * dt - 0.05e-3
        f = fault if t >= 0 else (fault & {"cold"})
        vin, v12, vb, v5, ht, v25, v10, v5k = x.values()
        sink = clip((vb - 0.65) / 2.59, 0, 1)
        run = vin > 7.6 and "bst" not in f
        ps = vin > 7.5 and "ps" not in f
        src = 0.0 if "src" in f or (cold and t < 0) else clip((14.8 - vin) * 20, 0, 3)
        pin = (9.0 if ht < 250 else 5.6) * run + 3.4 * ps
        i12 = 0.0 if "u2" in f else clip((min(12, vin - 1.7) - v12) * 0.5, 0, 0.14)
        back = max(0.0, v12 - vin - 0.7) * 1.0
        i5 = clip((min(5, v12 - 0.1) - v5) * 0.5, 0, 0.1)
        i5k = clip((min(5, v10 - 0.1) - v5k) * 0.5, 0, 0.1)
        ipump = clip((252 - ht) * 0.05, 0, 7.5 / max(ht, 15)) * run
        out.append((t * 1e3, v5k, 0.0, ht, v12, sink))
        # the monitor: below ~120 V of HT the sinks still pull, but through saturated transistors, less and less
        cur = ITOT * sink * clip(ht / 120, 0, 1)
        on = cur * R149 > VBE
        mon += dt * ((max(0.0, ht - VZ) * div if on else 0.0) - mon) / (R152 * C78 * (1 - div))
        good = A.none or mon > VTH
        beam = good and v5 > 2.3 and "bl" not in f
        out[-1] = (t * 1e3, v5k, 0.0 if beam and v5k > 2 else v5k, ht, v12, sink)
        # the rails
        x["vin"] += dt * (src + back - (pin / max(vin, 5) + 1e-3 * (vin > 0.1)) - i12) / 43e-6
        x["v12"] += dt * (i12 - i5 - back - v12 / 1.5e3 - (v12 - vb) / 2.7e3 - v12 / 15e3) / 2.4e-6
        x["vb"] += dt * ((v12 - vb) / 2.7e3 - vb / 1e3) / 1e-6
        x["v5"] += dt * (i5 - v5 / 1.5e3 - (v5 / 1.0 if "s5" in f else 0)) / 1.2e-6
        x["ht"] += dt * (ipump - (13.5e-3 * sink + (0 if cold else 3.5e-3) + 3e-3) * clip(ht / 20, 0, 1)
                         - (ht / 100 if "sht" in f else 0)) / 4.8e-6
        isec = clip((25 - v25) * 1, 0, 0.3) * ps
        idio = clip((v10 - v25 - 0.7) * 1, 0, 1)
        x["v25"] += dt * (isec + idio - (0 if cold else 2.4 / max(v25, 4)) * (v25 > 13) - v25 / 550e3) / 10e-6
        x["v10"] += dt * (clip((10 - v10) * 1, 0, 0.3) * ps - idio - i5k) / 1e-6
        x["v5k"] += dt * (i5k - v5k / 1e3 - (v5k / 1.0 if "s5k" in f else 0)) / 11.4e-6
        for k in x:
            x[k] = max(0.0, x[k])
    return out


def pwl(rows, k, err=0.01):
    """As few points as keep every sample within err volts of the line."""
    pts, a, p, lo, hi = [rows[0]], rows[0], rows[0], -1e99, 1e99
    for q in rows[1:]:
        dt = q[0] - a[0]
        if not lo <= (q[k] - a[k]) / dt <= hi:           # p is the last one a line from a reaches
            pts.append(p)
            a, lo, hi, dt = p, -1e99, 1e99, q[0] - p[0]
        lo, hi, p = max(lo, (q[k] - err - a[k]) / dt), min(hi, (q[k] + err - a[k]) / dt), q
    pts.append(rows[-1])
    return "PWL(" + "\n+ ".join(f"{(p[0] - rows[0][0]) * 1e-3 + 1e-9 * i * 0:.9g} {p[k]:.4g}" for i, p in enumerate(pts)) + ")"


def grid(rows, cold):
    """g1 over time: [(ms, V)]"""
    tend = rows[-1][0] - rows[0][0]
    cir = f"""* the grid driver
.include {MODELS}
V5K v5k 0 {pwl(rows, 1)}
Viso iso 0 {pwl(rows, 2)}
RISO iso blko 40
Vgn gneg 0 {'PWL(0 0 1m -30 6m -118)' if cold else -118}
C6 blko 0 5p
R24 v5k blko 10k
R25 blko q3b 2.2k
XQ3 q3c q3b v5k MMBTA92_PH
XQ4 0 drv grid MMBTA42_PH
XQ5 gneg drv grid MMBTA92_PH
R29 grid g1 1k
CG1 g1 0 20p
CPCB drv 0 2p
RQ3 q3c 0 4.7k
RH q3c cbe 33k
CP q3c cbe 440p
DR 0 cbe BAS21
XQ17 drv 0 cbe MMBTA92_PH
RDN1 drv drvm 1Meg
RDN2 drvm gneg 1Meg
RA v5k ref 1.24Meg
RB ref gneg 1Meg
CREF ref 0 100n
R79 v5k qse 82k
XQ14 ref 0 qse MMBTA92_PH
DCL drv cle BAS21
RCL cle ref 1Meg
XQ15 gneg ref cle MMBTA92_PH
CPD blko pde 220p
DPD 0 pde BAS21
XQ18 pdb 0 pde MMBTA92_PH
RPD pdb gneg 1k
XQ16 drv pdb gneg MMBTA42_PH
.options reltol=2e-3
.control
tran {tend / 2000:.6f}m {tend}m 0 {tend / 1500:.6f}m
"""
    with tempfile.TemporaryDirectory() as d:
        out, path = os.path.join(d, "o.txt"), os.path.join(d, "c.cir")
        open(path, "w").write(cir + f"wrdata {out} v(g1)\n.endc\n.end\n")
        r = subprocess.run(["ngspice", "-b", path], capture_output=True, text=True, timeout=60)
        g = [[float(v) for v in ln.split()] for ln in open(out)] if os.path.exists(out) else []
    if not g or g[-1][0] * 1e3 < tend * 0.99:
        raise RuntimeError(f"ngspice stopped at {g[-1][0] * 1e3 if g else 0:.2f} ms of {tend}: {r.stderr[-200:]}")
    return [(a * 1e3 + rows[0][0], b) for a, b in g]


def case(c):
    name, fault, tend = c
    cold = "cold" in fault
    rows = rails(fault, tend)
    try:
        g = grid(rows, cold)
    except (RuntimeError, subprocess.TimeoutExpired) as e:
        return f"{name:28s} no result: {e}"
    at = lambda t: rows[min(len(rows) - 1, max(0, int((t - rows[0][0]) / 0.5e-3)))]
    lit = lambda q: q[1] > -56
    gone = lambda r: r[5] < 0.33 or r[4] < 6 or r[3] < 100
    if cold:
        early = sum(b[0] - a[0] for a, b in zip(g, g[1:]) if a[0] < 6 and lit(a))
        on = next((q[0] for q in g if q[0] > 6 and lit(q)), None)
        s = f"beam on after {on:.1f} ms, HT {at(on)[3]:.0f} V" if on else "never lit"
        return f"{name:28s} {s}; before that g1 above cut-off for {early:.2f} ms, while the grid rail comes up"
    before = all(lit(q) for q in g if -0.02 < q[0] < 0)
    off = next((q[0] for q in g if q[0] > 0 and not lit(q)), None)
    dead = next((r[0] for r in rows if r[0] > 0 and gone(r)), None)
    spot = sum(b[0] - a[0] for a, b in zip(g, g[1:]) if a[0] > 0 and lit(a) and gone(at(a[0])))
    s = "" if before else "(NOT LIT BEFORE) "
    if off is None:
        s += "STAYS LIT"
    else:
        r = at(off)
        s += f"dark after {off * 1e3:7.1f} us (HT {r[3]:3.0f} V, +12 V {r[4]:4.1f} V, sinks {r[5]:4.0%})"
        if any(lit(q) for q in g if q[0] > off + 0.003):
            s += " LIT AGAIN"
    s += f", deflection gone after {dead * 1e3:.0f} us" if dead is not None else ", deflection stays"
    return f"{name:28s} {s}, still spot {spot * 1e3:.0f} us"


print("Monitor: " + ("none" if A.none else "trips as late as it can" if A.late else "trips as early as it can" if A.early else "typical")
      + ("" if A.none else f"; out below {VBE / R149 / ITOT:.0%} of the deflection's current, or HT below {VZ + VTH * (R151 + R152) / R152:.0f} V"))
with ThreadPoolExecutor(5) as ex:
    for line in ex.map(case, CASES):
        print(line)
