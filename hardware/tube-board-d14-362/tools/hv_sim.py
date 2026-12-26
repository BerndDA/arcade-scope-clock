"""The D14-362 board's HV network as a transient model: start, switch-off, hot restart, failures.

    python3 hardware/tube-board-d14-362/tools/hv_sim.py [--seeds N]

Needs numpy. Values from design.py: HT's reservoir and dividers, ACC's follower Q30 with D37, the ladder (seven stages hung from ACC), the
cathode filter (C19 and C47 in series, their middle at N3 through R101), the focus chain, the grid rail (D10, 2 x 100k from N7, C20). Backward Euler, Newton per step; diodes
and zeners piecewise linear (0.6 V, 20 / 200 ohm). The 100 nF 1 kV X7Rs lose capacitance with their voltage (mlcc.py). The switch node: a 96 kHz square wave from 0 to HT + 0.7 V while
running. The boost: a source into HT, 252 V, at most 7.5 W (boost_spice.py: typical, with the ladder). The deflection
takes 13.5 mA while running and stops with the 15 V. No beam (blanked), no leakage.

Printed: ACC-cathode voltage Eu and its highest value; the beam-off margin (K - G_NEG) / (3.25 % of Eu), the D14-362's
highest cut-off, while Eu > 100 V (> 1: dark on any tube); the highest |K| to ground, which the isolation sees; the highest
voltage between ACC and a plate (limit 750 V: the plates stay between 0 and HT); and how long after switch-off
the worst node takes to fall below 60 V. "C19 <=": the highest voltages on C19 and C47 (1 kV parts), and
their last ones. Cases: C19 and C47 at opposite ends of their tolerance; --seeds sets of spread parts (caps +-20 %, resistors +-5 %).
"""
import argparse
from concurrent.futures import ProcessPoolExecutor

import numpy as np

from mlcc import left

STAGES = 7
NAMES = ["HT", "ULT", "K", "GNEG", "KFM", "ACB", "ACQ"] + [f"P{i}" for i in range(1, 8)] + [f"N{i}" for i in range(1, 8)]
ix = {n: i for i, n in enumerate(NAMES)}
nn = len(NAMES)
u, n_ = 1e-6, 1e-9
HFE = 50                                     # Q30 (PZTA42)


def network(seed, fault):
    R = [("HT", None, 2.01e6), ("HT", "ACB", 125e3), ("ACB", None, 125e3), ("ACB", "ACQ", 1e4), ("ULT", None, 510e3), ("HT", None, 236e3), ("HT", None, 510e3), ("N6", "K", 4.7e3), ("N4", "K", 2.48e6),
         ("N7", "GNEG", 2e5), ("KFM", "N3", 1e5)]                                   # ACB, ACQ: Q30's divider and base; 236k: RV3's divider, 510k: Q29
    C = [("HT", None, 4.8 * u), ("ULT", None, 4.8 * u), ("KFM", "ULT", 100 * n_), ("K", "KFM", 100 * n_), ("K", "GNEG", 100 * n_)]
    D, prev, pp = [], "ULT", "SW"
    for i in range(1, STAGES + 1):
        C += [(f"P{i}", pp, 100 * n_), (f"N{i}", prev, 100 * n_)]
        D += [(f"P{i}", prev), (f"N{i}", f"P{i}")]              # (anode, cathode)
        R += [(prev, f"N{i}", 2e6)]
        prev, pp = f"N{i}", f"P{i}"
    if fault.startswith("C19"):                                 # the two at their tolerances, opposite ways
        up = 1.1 if "+" in fault.split(",")[0] else 0.9
        C[2:4] = [("KFM", "ULT", up * 100 * n_), ("K", "KFM", (2 - up) * 100 * n_)]
    if fault == "no bleeders":
        R = [r for r in R if r[2] != 2e6]
    C += [(x, None, 20e-12) for x in NAMES]
    if seed is not None:
        g = np.random.default_rng(seed)
        R = [(a, b, r * g.uniform(.95, 1.05)) for a, b, r in R]
        C = [(a, b, c * g.uniform(.8, 1.2)) for a, b, c in C]
    return R, C, D


def simulate(job):
    name, seed, fault, restart = job[:4]
    fault, bias = fault or "", len(job) < 5
    R, C, D = network(seed, fault)
    Z = [("GNEG", "K", 118.0)]
    Cm, G = np.zeros((nn, nn)), np.zeros((nn, nn))

    def stamp(M, a, b, g):
        for p, q in ((a, b), (b, a)):
            if p in ix:
                M[ix[p], ix[p]] += g
                if q in ix:
                    M[ix[p], ix[q]] -= g
    # 50-120 nF: the 1 kV X7Rs, less C the more voltage (mlcc.py); the rest is fixed
    x7r = [(a, b, c) for a, b, c in C if 50e-9 < c < 200e-9]
    for a, b, c in C:
        if (a, b, c) not in x7r:
            stamp(Cm, a, b, c)
    inc, isw, cx = np.zeros((len(x7r), nn)), np.zeros(len(x7r)), np.array([c for _, _, c in x7r])
    for k, (a, b, _) in enumerate(x7r):
        inc[k, ix[a]] = 1
        if b == "SW":
            isw[k] = 1
        else:
            inc[k, ix[b]] = -1
    for a, b, r in R:
        stamp(G, a, b, 1 / r)
    elems = [(ix[a], ix[b], 0.6, 20.0) for a, b in D]
    for a, b, vz in Z:
        elems += [(ix[a], ix[b], 0.6, 200.0), (ix[b], ix[a], vz, 200.0)]
    elems += [(ix["ACQ"], ix["ULT"], 0.6, 100.0), (ix["ULT"], ix["ACQ"], 0.6, 20.0)]      # Q30's base, D37
    A = np.zeros((len(elems), nn))
    for k, (a, b, _, _) in enumerate(elems):
        A[k, a], A[k, b] = 1, -1
    B = A.copy()                                                # the currents: Q30's collector takes HFE x its base current from HT
    B[-2, ix["HT"]] += HFE
    B[-2, ix["ULT"]] -= HFE
    vf = np.array([e[2] for e in elems])
    ge = np.array([1 / e[3] for e in elems])
    state = dict(vsw=0.0)

    def run(V, t, t1, dt, on, every, log):
        k = 0
        while t < t1 - 1e-12:
            t += dt
            k += 1
            vsw = V[0] + 0.7 if on and (t * 96e3) % 1.0 < 0.5 else 0.0
            cv = cx * (left(inc @ V - isw * state["vsw"]) if bias else 1)
            Cn, Csw = Cm + (inc.T * cv) @ inc, inc.T @ (isw * cv)
            X = V.copy()
            act = None
            for _ in range(40):
                d = A @ X - vf
                new = d > 0
                if act is not None and np.array_equal(new, act) and conv:
                    break
                act = new
                gg = ge * act
                J = G + (B.T * gg) @ A
                I = -B.T @ (gg * vf)
                ht = X[0]
                if on:
                    J[0, 0] += 0.0135 / 252
                    reg, cap = (252 - ht) * 0.05, 7.5 / max(ht, 15)
                    if 0 < reg < cap:
                        J[0, 0] += 0.05
                        I[0] -= 252 * 0.05
                    elif reg > 0:
                        I[0] -= cap
                Xn = np.linalg.solve(Cn / dt + J, Cn @ V / dt + Csw * (vsw - state["vsw"]) / dt - I)
                conv = np.max(np.abs(Xn - X)) < 1e-3
                X = Xn
            V, state["vsw"] = X, vsw
            if k % every == 0:
                log.append((t, V.copy(), on))
        return V, t

    V, log = np.zeros(nn), []
    V, t = run(V, 0.0, 0.25, 2.6e-6, True, 500, log)
    t_off = t
    if restart:
        V, t = run(V, t, t + 0.01, 1e-5, False, 50, log)
        V, t = run(V, t, t_off + restart, 2e-4, False, 20, log)
        t_on = t
        V, t = run(V, t, t + 0.12, 2.6e-6, True, 500, log)
        end = log[-1][1]
    else:
        end = log[-1][1]
        V, t = run(V, t, t + 0.01, 1e-5, False, 20, log)
        V, t = run(V, t, t + 0.5, 2e-4, False, 10, log)
        V, t = run(V, t, t + 20, 5e-3, False, 5, log)
    eu = [v[1] - v[2] for _, v, _ in log]
    c19, c47 = max((v[1] - v[4], t) for t, v, _ in log), max((v[4] - v[2], t) for t, v, _ in log)
    m = [((v[2] - v[3]) / (0.0325 * (v[1] - v[2])), t, v[1] - v[2]) for t, v, _ in log if v[1] - v[2] > 100]
    cold, hot = min(x for x in m if x[1] <= t_off), min(x for x in m if x[1] > t_off)
    plate = max(max(v[1], abs(v[0] - v[1])) for _, v, _ in log)
    late = [t for t, v, _ in log if np.max(np.abs(v)) > 60]
    s = (f"{name:28s} Eu {end[1] - end[2]:5.0f} V (highest {max(eu):.0f})  ACC {end[1]:4.0f}  K {end[2]:6.0f}  N7 {end[-1]:6.0f}  "
         f"beam-off margin: cold start {cold[0]:.2f} (at {cold[1] * 1e3:.0f} ms, Eu {cold[2]:.0f}), "
         f"then >= {hot[0]:.2f} ({(hot[1] - t_off) * 1e3:.0f} ms after off, Eu {hot[2]:.0f})  |K| <= {max(-v[2] for _, v, _ in log):.0f}  ACC-plate <= {plate:.0f}"
         f"  C19 <= {c19[0]:.0f} V ({c19[1] * 1e3:.0f} ms), C47 <= {c47[0]:.0f} V ({c47[1] * 1e3:.0f} ms), end {end[1] - end[4]:.0f} / {end[4] - end[2]:.0f}")
    if not restart:
        s += f"  < 60 V {late[-1] - t_off:.1f} s after off" if late[-1] < t - 0.1 else "  still > 60 V 20 s after off"
    return s


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--seeds", type=int, default=4)
    a = ap.parse_args()
    jobs = [("start, then switch-off", None, None, 0), ("hot restart after 0.05 s", None, None, 0.05),
            ("hot restart after 0.5 s", None, None, 0.5),
            ("no bleeders", None, "no bleeders", 0), ("C19 +10 %, C47 -10 %", None, "C19 +10", 0),
            ("C19 -10 %, C47 +10 %", None, "C19 -10", 0), ("the same, no bias loss", None, "C19 -10", 0, "ideal"),
            ("the same, restart after 0.5 s", None, "C19 -10", 0.5)]
    jobs += [(f"spread parts {i}", i, None, 0) for i in range(a.seeds)]
    with ProcessPoolExecutor(9) as ex:
        for s in ex.map(simulate, jobs):
            print(s)
