"""The D14-362's heater on its isolated supply: cold start, with and without the slow start.

    python3 hardware/tube-board-d14-362/tools/heater_sim.py

A cold heater is nearly a short: 6.3 V / 0.24 A hot (26 ohm), about a seventh of that cold (assumed). The model:
one thermal mass that radiates (P ~ T^4), resistance ~ T^1.5, about 8 s to 90 % of its power at 6.3 V (assumed: a
quick-heating cathode, 10 % of its emission after 5 s). AP63200 at 20 V: 87 % efficient (assumed).
PS1 (MGJ6D121505SC): 6 W; Murata gives no short-time overload, so none is counted on. The slow start (C49, R107, Q23, R108): Q23 pushes a current into the feedback pin that dies away
with C49 x R107; the output follows 0.8 V + 100k x (0.8 V / 14.7k - I).
"""
import math

RT, RB, VFB = 100e3, 14.7e3, 0.8
EFF, REST = 0.87, 0.24                  # the buck; W for V5K and what hangs on it
C, RSS, RI, V5, VBE, HFE = 10e-6, 1e6, 47e3, 5.0, 0.6, 60
RHOT, THOT, T0 = 6.3 / 0.24, 1050.0, 293.0
EXP = math.log(7) / math.log(THOT / T0)
PHOT = 6.3 * 0.24
CTH = PHOT * 3.7 / (THOT - T0)          # J/K, gives ~8 s to 90 % at a stiff 6.3 V


def run(soft, c=C, stiff=None):
    T, t, dt = T0, 0.0, 1e-3
    ipk = ppk = 0.0
    t90, ss = None, V5
    while t < 60:
        i = max(0.0, (ss - VBE - VFB) / RI) if soft else 0.0
        ss -= dt * (ss / RSS + i / HFE) / c           # Q23's base current empties C49 too
        v = max(0.0, VFB + RT * (VFB / RB - i)) if stiff is None else stiff
        r = RHOT * (T / THOT) ** EXP
        cur = v / r
        ipk, ppk = max(ipk, cur), max(ppk, v * cur / EFF + REST)
        p = v * cur
        T += dt * (p - PHOT * (T ** 4 - T0 ** 4) / (THOT ** 4 - T0 ** 4)) / CTH
        t += dt
        if t90 is None and T > 0.97 * THOT * (0.985 if stiff is None else 1):
            t90 = t
    return ipk, ppk, t90, v, cur


for name, a in (("6.3 V from a stiff source", (False, C, 6.3)), ("buck, no slow start", (False,)), ("slow start", (True,)),
                ("slow start, C49 -40 %", (True, 0.6 * C))):
    ipk, ppk, t90, v, cur = run(*a)
    print(f"{name:26s} heater peak {ipk:4.2f} A, PS1 peak {ppk:5.1f} W (rated 6)   warm after {t90:4.1f} s   then {v:.2f} V {cur:.2f} A, "
          f"PS1 {v * cur / EFF + REST:.1f} W")
