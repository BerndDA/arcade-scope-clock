"""The tube board's HV network as a transient model: start, switch-off, hot restart.

    python3 hardware/tube-board-74a/tools/hv_sim.py [--vz 120] [--restart 0.5] [--load-after] [--seed N]

Needs numpy (python3 -m venv <dir> && <dir>/bin/pip install numpy). About half a minute.

What it models (values from design.py): the HT reservoir and its dividers, the three negative
pump stages and the two positive ones (pump caps on the switch node, stacked holding caps,
clamp and transfer diodes, bleeders), the cathode filter and focus divider, the grid rail
(D10, its 200k feed from N3, C20), and a2 (D15 + D16 as one zener of --vz volts, the 3M zener
current chain, the 400k arc limit, C34). Backward Euler, Newton per step; diodes and zeners
piecewise linear (0.6 V, 20 / 200 ohm).
- The switch node: a 96 kHz square wave from 0 to HT + 0.7 V while running, 0 when off.
- The boost: a source into HT, regulated to 251 V, at most 5.8 W (boost_spice.py: typical, with the pumps). While running, the deflection
  amplifiers take 12 mA from HT; they stop with the 15 V (+12 V and their current sinks come
  from it), unless --load-after keeps them on (worst case for HT falling fast).
- The deflection's emitter followers (#14): once the sinks stop, the 50k loads pull the
  collectors to HT and each follower's emitter follows (HT - 0.7 V) into its 2 x 240k in
  series to GND, four of them: a load on HT until it has gone, and the voltage on those
  1206 resistors (200 V each) that the summary prints.
- Not modelled: beam current, diode leakage, the zeners' soft knee, the cathode-side module.

It prints, while blanked (g1 = G_NEG through Q5): Ua2 / Ua1 = (a2 - K) / (a1 - K), the limit
2, and the beam-off margin (K - g1) / (0.072 Ua1): the worst-case cut-off is 7.2 % of Ua1
(the 3ARP1 sheet), so > 1 is beam off on any tube. The summary takes the worst of both
while Ua1 > 50 V. --seed spreads the parts: caps +-20 %, resistors +-5 %.
"""
import argparse

import numpy as np

ap = argparse.ArgumentParser()
ap.add_argument("--vz", type=float, default=120.0, help="D15 + D16 at ~0.13 mA (2 x 62 V, a little low)")
ap.add_argument("--restart", type=float, default=0.0, help="hot restart after this many seconds off")
ap.add_argument("--load-after", action="store_true", help="keep the 12 mA deflection load on HT after switch-off")
ap.add_argument("--seed", type=int, help="spread the parts' values")
ap.add_argument("-v", action="store_true", help="print the traces, not only the summary")
A = ap.parse_args()

N = ["HT", "ANODE", "P1", "P2", "P3", "N1", "N2", "N3", "K", "GNEG", "HP1", "HP2", "H500", "H750", "A2Z", "A2"]
ix = {n: i for i, n in enumerate(N)}
GND, SW = "GND", "SW"
u, n_ = 1e-6, 1e-9
RF, NF = 240e3, 2          # each follower's emitter resistors: NF x RF in series, four followers
R = [("N1", GND, 2e6), ("H500", "HT", 2e6), ("H750", "H500", 2e6), ("A2Z", "HT", 3e6), ("A2Z", "A2", 4e5),
     ("N2", "K", 4.7e3), ("K", GND, 3e6), ("N3", "GNEG", 2e5), ("HT", GND, 2.01e6), ("HT", "ANODE", 1e5),
     ("ANODE", GND, 1e5)]
C = [("HT", GND, 4.8 * u), ("ANODE", GND, 100 * n_), ("P1", SW, 100 * n_), ("P2", SW, 100 * n_),
     ("P3", SW, 100 * n_), ("N1", GND, 100 * n_), ("N2", "N1", 100 * n_), ("N3", "N2", 100 * n_),
     ("K", GND, 100 * n_), ("K", "GNEG", 100 * n_), ("HP1", SW, 100 * n_), ("HP2", SW, 100 * n_),
     ("H500", "HT", 100 * n_), ("H750", "H500", 100 * n_), ("A2", "HT", 100 * n_)]
C += [(x, GND, 20e-12) for x in N]                       # strays: every node has some capacitance
D = [("P1", GND), ("N1", "P1"), ("P2", "N1"), ("N2", "P2"), ("P3", "N2"), ("N3", "P3"),   # (anode, cathode)
     ("HT", "HP1"), ("HP1", "H500"), ("H500", "HP2"), ("HP2", "H750")]
Z = [("A2Z", "H750", A.vz), ("GNEG", "K", 115.0)]       # (anode, cathode, Vz): D15 + D16, D10
RD, RZ, VF = 20.0, 200.0, 0.6
if A.seed is not None:
    rng = np.random.default_rng(A.seed)
    R = [(a, b, r * rng.uniform(0.95, 1.05)) for a, b, r in R]
    C = [(a, b, c * rng.uniform(0.8, 1.2)) for a, b, c in C]

nn = len(N)
Cm = np.zeros((nn, nn))
Csw = np.zeros(nn)
for a, b, c in C:
    for p, q in ((a, b), (b, a)):
        if p in ix:
            Cm[ix[p], ix[p]] += c
            if q in ix:
                Cm[ix[p], ix[q]] -= c
            elif q == SW:
                Csw[ix[p]] += c


def v(V, n):
    return 0.0 if n == GND else V[ix[n]]


def currents(V, on):
    """The current leaving each node through everything but the caps, and its Jacobian."""
    I, J = np.zeros(nn), np.zeros((nn, nn))

    def add(a, b, i, g):
        for p, s in ((a, 1), (b, -1)):
            if p in ix:
                I[ix[p]] += s * i
                for q, t in ((a, 1), (b, -1)):
                    if q in ix:
                        J[ix[p], ix[q]] += s * t * g
    for a, b, r in R:
        add(a, b, (v(V, a) - v(V, b)) / r, 1 / r)
    for a, b in D:
        d = v(V, a) - v(V, b)
        if d > VF:
            add(a, b, (d - VF) / RD, 1 / RD)
    for a, b, vz in Z:
        d = v(V, a) - v(V, b)
        if d > VF:
            add(a, b, (d - VF) / RZ, 1 / RZ)
        elif d < -vz:
            add(a, b, (d + vz) / RZ, 1 / RZ)
    h = ix["HT"]
    ht = V[h]
    if on or A.load_after:
        I[h] += 0.012 * min(1, max(ht, 0) / 251)
        if 0 < ht < 251:
            J[h, h] += 0.012 / 251
    if not on and not A.load_after:                     # sinks off: four followers at HT - 0.7
        if ht > 0.7:
            I[h] += 4 * (ht - 0.7) / (NF * RF)
            J[h, h] += 4 / (NF * RF)
    if on:
        reg, cap = (251 - ht) * 0.05, 5.8 / max(ht, 15)
        I[h] -= min(max(reg, 0), cap)
        if 0 < reg < cap:
            J[h, h] += 0.05
    return I, J


vsw_prev = 0.0      # the switch node, carried from one run() to the next


def run(V, t0, t1, dt, on, every=None):
    global vsw_prev
    t, k, log = t0, 0, []
    while t < t1 - 1e-12:
        t += dt
        k += 1
        vsw = V[ix["HT"]] + 0.7 if on and (t * 96e3) % 1.0 < 0.5 else 0.0
        X = V.copy()
        for _ in range(30):
            I, J = currents(X, on)
            F = Cm @ (X - V) / dt - Csw * (vsw - vsw_prev) / dt + I
            dX = np.linalg.solve(Cm / dt + J, -F)
            X += dX
            if np.max(np.abs(dX)) < 1e-4:
                break
        V, vsw_prev = X, vsw
        if every and k % every == 0:
            log.append((t, V.copy()))
    return V, t, log


def report(label, log):
    worst_r, worst_m = 0.0, 1e9
    for t, V in log:
        K, a1, a2, g = V[ix["K"]], V[ix["ANODE"]], V[ix["A2"]], V[ix["GNEG"]]
        ua1 = a1 - K
        if ua1 <= 1:
            continue
        r, m = (a2 - K) / ua1, (K - g) / (0.072 * ua1)
        if ua1 > 50:
            worst_r, worst_m = max(worst_r, r), min(worst_m, m)
        if A.v:
            print(f"  {t * 1e3:7.1f} ms  HT {V[ix['HT']]:6.1f}  K {K:7.1f}  H750 {V[ix['H750']]:6.1f}  "
                  f"a2 {a2:6.1f}  Ua1 {ua1:6.1f}  a2/a1 {r:5.2f}  beam-off margin {m:5.2f}")
    print(f"{label:34s} highest Ua2/Ua1 {worst_r:4.2f}   lowest beam-off margin {worst_m:4.2f}")


V = np.zeros(nn)
V, t, log = run(V, 0.0, 0.4, 2e-6, True, 10000)
report("start (cold)", log)
V, t, _ = run(V, t, t + 0.003, 2e-6, True)
running, sw_running, t_off = V.copy(), vsw_prev, t
V, t, log1 = run(V, t, t + 0.01, 5e-6, False, 400)
V, t, log2 = run(V, t, t + 1.5, 2e-4, False, 250)
report("switch-off" + (" (12 mA left on HT)" if A.load_after else ""), log1 + log2)
# the followers' emitter resistors: in use at most 190 V on the emitter (the plates' swing);
# with the sinks off, HT - 0.7 V until HT has gone (switch-off), or for good if +12 V fails
# alone while the 15 V and HT run on
if not A.load_after:
    ht_off = [(t - t_off, V[ix["HT"]]) for t, V in log1 + log2]
    top = max(max(h for _, h in ht_off) - 0.7, 190.0) / NF
    above = [t for t, h in ht_off if (h - 0.7) / NF > 0.8 * 200]
    print(f"follower resistors ({NF} x {RF / 1e3:.0f}k)  at most {top:5.1f} V each at switch-off"
          f" ({190 / NF:.0f} V in use, {(running[ix['HT']] - 0.7) / NF:.0f} V for good if +12 V fails alone;"
          f" 1206: 200 V){'' if not above else f', above 160 V for {max(above) * 1e3:.0f} ms'}")
if A.restart:
    vsw_prev = sw_running
    V, t, _ = run(running, t_off, t_off + 0.01, 5e-6, False)
    V, t, _ = run(V, t, t_off + A.restart, 2e-4, False)
    V, t, log = run(V, t, t + 0.3, 2e-6, True, 2500)
    report(f"hot restart after {A.restart} s off", log)
