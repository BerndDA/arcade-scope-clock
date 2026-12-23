"""The 7VP1's heater on its isolated supply: cold start, with and without the slow start.

    python3 hardware/tube-board-7vp1/tools/heater_sim.py

A cold heater is nearly a short: 6.3 V / 0.6 A hot (10.5 ohm), about a seventh of that cold (assumed). The model:
one thermal mass that radiates (P ~ T^4), resistance ~ T^1.5, 12 s to 90 % of its power at 6.3 V (assumed; typical
for a 0.6 A heater). TPS54202: at most ~2.5 A out, 90 % efficient. PS1 (REC6-1212SRW): 6 W, 12 V, and 140 % for a
short time. The slow start (C49, R107, Q23, R108): Q23 pushes a current into the feedback pin that dies away
with C49 x R107; the output follows 0.596 V + 47k x (0.596 V / 5.1k - I).
"""
import math

RT, RB, VFB = 47e3, 5.1e3, 0.596
C, RSS, RI, V5, VBE = 10e-6, 510e3, 22e3, 5.0, 0.6
RHOT, THOT, T0 = 6.3 / 0.6, 1050.0, 293.0
EXP = math.log(7) / math.log(THOT / T0)
PHOT = 6.3 * 0.6
CTH = PHOT * 5.5 / (THOT - T0)          # J/K, gives ~12 s to 90 % at a stiff 6.3 V


def run(soft, c=C, stiff=None):
    T, t, dt = T0, 0.0, 1e-3
    ipk = ppk = 0.0
    t90 = None
    while t < 60:
        ss = V5 * math.exp(-t / (c * RSS))
        i = max(0.0, (ss - VBE - VFB) / RI) if soft else 0.0
        v = max(0.0, VFB + RT * (VFB / RB - i)) if stiff is None else stiff
        r = RHOT * (T / THOT) ** EXP
        cur = v / r
        ipk, ppk = max(ipk, cur), max(ppk, v * cur / 0.9)
        p = v * cur
        T += dt * (p - PHOT * (T ** 4 - T0 ** 4) / (THOT ** 4 - T0 ** 4)) / CTH
        t += dt
        if t90 is None and T > 0.97 * THOT * (0.985 if stiff is None else 1):
            t90 = t
    return ipk, ppk, t90, v, cur


for name, a in (("6.3 V from a stiff source", (False, C, 6.3)), ("buck, no slow start", (False,)), ("slow start", (True,)),
                ("slow start, C49 -40 %", (True, 0.6 * C))):
    ipk, ppk, t90, v, cur = run(*a)
    print(f"{name:26s} heater peak {ipk:4.2f} A, PS1 peak {ppk:5.1f} W (rated 6, 8.4 short)   warm after {t90:4.1f} s   then {v:.2f} V {cur:.2f} A, "
          f"PS1 {v * cur / 0.9 + 0.15:.1f} W")
