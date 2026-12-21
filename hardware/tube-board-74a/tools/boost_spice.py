"""The HT boost (MC34063, Q2, L1) in ngspice: how much power it can deliver, and where HT settles.

    python3 hardware/tube-board-74a/tools/boost_spice.py [--set CT=220p RON=3.6 RONMAX=4.7 CSW=60p]
        [--keep]

Needs ngspice (brew install ngspice). A few seconds. The values are design.py's; the --set above is
the first version (Ct 220 pF, an FQD2N60C), which was too weak: ~3.0 W, HT ~220 V.

The question is only the boost's largest power, the oscillator running without skipping a cycle,
against what the board takes. If the first is larger, the MC34063 skips cycles and HT is
251 V; if not, HT sinks until both are equal, and nothing regulates it any more.

The boost: HT is held at a voltage and the current into it measured, so no slow settling.
- On / off times over Ct: TI's data sheet (SLLS636N), figure 1, read by eye, +-10 %. At a
  small Ct they are longer than Ct x 0.5 V / 35 uA, because of the comparator's delay.
- The current limit: the on-time ends when L1's current reaches Vsense / RSC (300 mV typical,
  250-350 mV), without the delay that lets it go a little higher in reality.
- Q2: its on-resistance (--set RON, at 25 C), times THOT for a warm chip, and CSW at the switch
  node (115 pF: ~75 pF of the STD7N60M2, ~40 pF of L1, the diodes and tracks). L1's 0.76 ohm, RSC, a damped ring in the off-time. The gate
  drive is ideal and the switching losses are left out, so the real boost gives a little less.
- The ring decides at which current the next cycle starts, so each case runs at five
  off-times 0.2 us apart, and the lowest and the mean count.

The load: design.py's values. The current sinks draw a constant current; everything else goes
with HT squared. The pumps only move charge, so their loads count with the voltage across them.
"""
import argparse
import math
import os
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

ap = argparse.ArgumentParser()
ap.add_argument("--set", nargs="*", default=[], help="override, e.g. CT=470p RON=1.3 RONMAX=1.5 CSW=60p RSC=0.25 L=150u")
ap.add_argument("--keep", action="store_true", help="print one netlist")
A = ap.parse_args()

SUFFIX = {"p": 1e-12, "n": 1e-9, "u": 1e-6, "m": 1e-3}


def num(s):
    return float(s[:-1]) * SUFFIX[s[-1]] if s[-1] in SUFFIX else float(s)


P = dict(CT=680e-12, RON=0.86, RONMAX=0.95, THOT=1.5, RSC=1 / 3, L=220e-6, DCR=0.756, VIN=14.8, CSW=115e-12)
for kv in A.set:
    k, v = kv.split("=")
    if k not in P:
        ap.error(f"unknown value {k}: one of {', '.join(P)}")
    P[k] = num(v)
    if k == "RON" and not any(x.startswith("RONMAX=") for x in A.set):
        P["RONMAX"] = P[k] * 1.15

HT = 251.0
FIG1 = [(0.1, 7.3, 2.05), (0.2, 10.2, 2.35), (0.3, 12.0, 2.7), (0.5, 14.5, 3.2), (1.0, 21.0, 4.4)]   # nF, us, us


def times(ct):
    """On and off time (us) at Ct, along figure 1's log-log curves."""
    x = math.log(ct * 1e9)
    pts = [(math.log(c), math.log(a), math.log(b)) for c, a, b in FIG1]
    if not pts[0][0] <= x <= pts[-1][0]:
        ap.error("CT outside 100 pF - 1 nF")
    for p, q in zip(pts, pts[1:]):
        if x <= q[0]:
            f = (x - p[0]) / (q[0] - p[0])
            return math.exp(p[1] + f * (q[1] - p[1])), math.exp(p[2] + f * (q[2] - p[2]))


def load(ht):
    """What the board takes from HT, W."""
    k = (ht / HT) ** 2
    fixed = 4 * 2.56e-3 * ht                       # the deflection's four current sinks
    rest = (4 * 126 ** 2 / 480e3 * 251 / 126       # followers' emitter resistors, from HT
            + 251 ** 2 / 200e3 + 251 ** 2 / 2.01e6   # HT / 2 divider, feedback
            + 255 ** 2 / 2e6                       # N1 bleeder
            + 0.75e-3 * 270                        # grid rail: K to N3
            + 490 ** 2 / 3e6                       # focus divider
            + 100e-6 * 615                         # beam
            + 2 * 255 ** 2 / 2e6 + 0.126e-3 * 505)   # H500, H750 bleeders, D15 + D16's current
    return fixed + rest * k


NET = """HT boost
Vin vin 0 {VIN}
Rsc vin s {RSC}
L1 s a {L}
Rdcr a sw {DCR}
Rdamp s sw 15k
S1 sw 0 g 0 fet
.model fet sw(vt=0.5 vh=0.1 ron={R} roff=1e9)
Dbody 0 sw d
Csw sw 0 {CSW}
D3 sw ht d
.model d d(is=1e-9 n=1.8 rs=0.3 cjo=20p)
Vg g 0 pulse(0 1 0 50n 50n {TON}u {T}u)
Vht ht 0 {HT}
.tran 20n 700u 400u 20n
.control
run
meas tran io avg i(Vht) from=400u to=700u
meas tran ip min i(Vin) from=400u to=700u
meas tran isq rms i(Vin) from=400u to=700u
quit
.endc
.end
"""


def spice(c, ton, toff):
    net = NET.format(**dict(c, TON=round(ton, 3), T=round(ton + toff, 3)))
    with tempfile.TemporaryDirectory() as d:
        f = os.path.join(d, "boost.cir")
        with open(f, "w") as fh:
            fh.write(net)
        out = subprocess.run(["ngspice", "-b", f], capture_output=True, text=True).stdout

    def get(n):
        m = re.search(rf"^{n}\s*=\s*(\S+)", out, re.M)
        if not m:
            raise SystemExit(f"ngspice gave no {n}:\n{out}")
        return float(m.group(1))
    return get("io") * c["HT"], -get("ip"), get("isq"), net


def point(c, dt):
    """Power into HT with the current limit ending the on-time."""
    ton, toff = c["TON"], c["TOFF"] + dt
    lim = c["VSENSE"] / c["RSC"]
    w = spice(c, ton, toff)
    for _ in range(4):
        if w[1] <= lim * 1.02:
            break
        ton *= lim / w[1]
        w = spice(c, ton, toff)
    return w[0], w[1], w[2], ton, w[3]


ton0, toff0 = times(P["CT"])
BASE = dict(VIN=P["VIN"], RSC=P["RSC"], L=P["L"], DCR=P["DCR"], CSW=P["CSW"], R=P["RON"] * P["THOT"], HT=HT,
            TON=ton0, TOFF=toff0, VSENSE=0.300)
CASES = [("typical, Q2 warm", {}),
         ("Q2 at 25 C", dict(R=P["RON"])),
         ("Q2 the worst, warm", dict(R=P["RONMAX"] * P["THOT"])),
         ("on-time -10 %", dict(TON=ton0 * 0.9)),
         ("on-time +10 %", dict(TON=ton0 * 1.1)),
         ("L1 -20 %", dict(L=P["L"] * 0.8)),
         ("L1 +20 %", dict(L=P["L"] * 1.2)),
         ("current limit at 250 mV", dict(VSENSE=0.250)),
         ("VIN15 14.25 V (charger -5 %)", dict(VIN=14.05)),
         ("all of them, the bad way", dict(R=P["RONMAX"] * P["THOT"], TON=ton0 * 0.9, L=P["L"] * 1.2,
                                           VSENSE=0.250, VIN=14.05))]
SAG = [(f"at HT {v}", dict(HT=float(v))) for v in (150, 170, 190, 210, 230)]
DT = (-0.4, -0.2, 0.0, 0.2, 0.4)

jobs = [(dict(BASE, **over), dt) for _, over in CASES + SAG for dt in DT]
with ThreadPoolExecutor(min(8, os.cpu_count() or 4)) as pool:
    res = list(pool.map(lambda j: point(*j), jobs))
if A.keep:
    print(res[2][4])

need = load(HT)
print(f"Ct {P['CT'] * 1e12:.0f} pF: on {ton0:.1f} us, off {toff0:.1f} us, {1000 / (ton0 + toff0):.0f} kHz; "
      f"L1 {P['L'] * 1e6:.0f} uH, Rsc {P['RSC']:.3f} ohm, Q2 {P['RON']:.2f} ohm typical, {P['RONMAX']:.2f} at most (25 C)")
print(f"The board takes {need:.2f} W from HT at {HT:.0f} V\n")
print(f"{'':32s}{'power, W':>14s}{'margin':>9s}{'peak':>8s}{'on-time':>10s}")
print(f"{'':32s}{'lowest / mean':>14s}")
for i, (name, _) in enumerate(CASES):
    q = res[i * len(DT):(i + 1) * len(DT)]
    lo, mean = min(x[0] for x in q), sum(x[0] for x in q) / len(q)
    print(f"{name:32s}{lo:7.2f} /{mean:5.2f}{(mean / need - 1) * 100:+8.0f} %{max(x[1] for x in q):6.2f} A"
          f"{q[2][3]:7.1f} us" + ("" if mean > need else "   too little"))

pts = []
for i, (_, over) in enumerate(SAG):
    q = res[(len(CASES) + i) * len(DT):(len(CASES) + i + 1) * len(DT)]
    pts.append((over["HT"], sum(x[0] for x in q) / len(q)))
pts.append((HT, sum(x[0] for x in res[:len(DT)]) / len(DT)))
print()
if pts[-1][1] >= need:
    print(f"Typical: HT is regulated at {HT:.0f} V.")
else:
    for (v0, p0), (v1, p1) in reversed(list(zip(pts, pts[1:]))):
        d0, d1 = p0 - load(v0), p1 - load(v1)
        if d0 >= 0 > d1:
            v = v0 + (v1 - v0) * d0 / (d0 - d1)
            print(f"Typical: HT sinks to about {v:.0f} V, unregulated; the collectors at {v - 128:.0f} V, a1 at {v / 2:.0f} V.")
            break
    else:
        print(f"Typical: HT sinks below {pts[0][0]:.0f} V.")
r = BASE["R"]
irms = res[2][2]
print(f"Q2 dissipates about {irms ** 2 * r:.2f} W (conduction, warm; L1's RMS current {irms:.2f} A).")
