"""The HT boost (MC34063, Q2, L1) in ngspice: how much power it can deliver, and where HT settles.

    python3 hardware/tube-board-74a-old/tools/boost_spice.py [--fet FQD2N60C] [--set CT=220p RSC=0.333 R9=1k R10=22]
        [--check-fet] [--keep]

Needs ngspice (brew install ngspice). Under a minute. The values are design.py's;
--fet FQD2N60C --set CT=220p RSC=0.333 R9=1k R10=22 is the first version, which couldn't work.

The question is only the boost's largest power, the oscillator running without skipping a cycle,
against what the board takes. If the first is larger, the MC34063 skips cycles and HT is
regulated; if not, HT sinks until both are equal, and nothing regulates it any more.

The boost: HT is held at a voltage and the current into it averaged over whole cycles.
- On / off times over Ct: TI's data sheet (SLLS636N), figure 1, read by eye, +-10 %. At a
  small Ct they are longer than Ct x 0.5 V / 35 uA, because of the comparator's delay.
- The current limit: the on-time ends TDEL after L1's current crosses Vsense / RSC (300 mV typical,
  250-350 mV); Q2's own turn-off comes on top. The data sheet gives no delay. Figure 1's
  shortest on-time, ~2.3 us at 10 pF, is taken as the most it can be. The power cases have no
  delay (the least power), the PEAK cases the full 2.3 us.
- L1 saturates: its inductance is 30 % down at ISAT, which is how its maker defines the 1.19 A.
  The curve beyond that is assumed (it goes on falling smoothly), and so is ISAT -20 % when hot.
- Q2 with its switching losses: a VDMOS with the data sheet's on-resistance (times THOT for a warm
  chip), gate charge and output charge (--check-fet compares them). Its drive as on the board:
  the MC34063's follower (~1.5 V below VSENSE, only pulls up, TFALL to turn off: not in the data
  sheet, 0.2 us assumed, 0.5 us as the bad case), R9, D20 and Q1 for the
  turn-off (--set R10=22: a resistor in D20's place). Q1's reverse base-emitter breakdown isn't
  modelled, only its voltage printed.
- D3 with a recovery time, L1's 0.76 ohm and 15k across it (~0.15 W: its core, and the damping of
  the ring in the off-time), 40 pF of strays at the switch node.
- The ring decides at which current the next cycle starts, so each case runs at five
  off-times 0.2 us apart, and the lowest counts.

The load: design.py's values. The current sinks draw a constant current; everything else goes
with HT squared. The pumps only move charge, so their loads count with the voltage across them.
HT's set point: 1.25 V x (1 + 2M / 10k) = 251 V; at most 264 V (1.29 V over temperature, 1 %
resistors). A higher set point takes more power, so the bad case has it too, and the sinks
5 % high (+12 V 4 % high, a warm Vbe). RSC is 2 % off in the bad cases (1 %, and its drift). The oscillator is
taken as +-10 % and C7 (X7R) as +-15 %; the chip's data sheet allows 24-42 kHz at 1 nF, more than that.

The PEAK cases combine what raises L1's current and only show the peak. Normal running reaches it
too: the MC34063 regulates by leaving cycles out, not by shortening them.
"""
import argparse
import math
import os
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

# RON, RONMAX at 25 C; RG; Cgs; Cgd at 0 V and at high voltage; output charge as a constant
# capacitance CO plus QO coulombs that fill below ~VO volts (superjunction)
FETS = {
    "STD7N60M2": dict(RON=0.86, RONMAX=0.95, RG=7.2, VTO=3.6, KP=5, CGS="265p", CGX="700p", CGN="0.68p", CGA=0.3,
                      CO=11e-12, QO=30e-9, VO=30),
    "FQD2N60C": dict(RON=3.6, RONMAX=4.7, RG=5, VTO=3.6, KP=2, CGS="175p", CGX="450p", CGN="4p", CGA=0.3,
                     CO=8e-12, QO=1.5e-9, VO=30),
}
ap = argparse.ArgumentParser()
ap.add_argument("--fet", choices=FETS, default="STD7N60M2")
ap.add_argument("--set", nargs="*", default=[], help="override, e.g. CT=470p RSC=0.25 L=150u")
ap.add_argument("--check-fet", action="store_true", help="the FET model's charges, to compare with the data sheet")
ap.add_argument("--keep", action="store_true", help="print one netlist")
A = ap.parse_args()

SUFFIX = {"p": 1e-12, "n": 1e-9, "u": 1e-6, "m": 1e-3, "k": 1e3}


def num(s):
    return float(s[:-1]) * SUFFIX[s[-1]] if s[-1] in SUFFIX else float(s)


P = dict(CT=820e-12, THOT=1.5, RSC=0.91 / 3, L=220e-6, ISAT=1.19, DCR=0.756, VIN=14.8, CSW=40e-12, TFALL=0.2e-6, R9=2.2e3, R10=0.0)
for kv in A.set:
    k, v = kv.split("=")
    if k not in P:
        ap.error(f"unknown value {k}: one of {', '.join(P)}")
    P[k] = num(v)
FET = FETS[A.fet]

HT, HT_MAX = 251.0, 264.0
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


def load(ht, sinks=1.0):
    """What the board takes from HT, W."""
    k = (ht / 251) ** 2
    fixed = 4 * 2.56e-3 * sinks * ht               # the deflection's four current sinks
    rest = (4 * 126 / 480e3 * 251                  # followers' emitter resistors, from HT
            + 251 ** 2 / 200e3 + 251 ** 2 / 2.01e6   # HT / 2 divider, feedback
            + 255 ** 2 / 2e6                       # N1 bleeder
            + 0.75e-3 * 270                        # grid rail: K to N3
            + 490 ** 2 / 3e6                       # focus divider
            + 100e-6 * 615                         # beam
            + 2 * 255 ** 2 / 2e6 + 0.126e-3 * 505)   # H500, H750 bleeders, D15 + D16's current
    return fixed + rest * k


SUBCKT = """.subckt FET d g s
M1 d g s mos
.model mos VDMOS(nchan Vto={VTO} Kp={KP} Rd={RD} Rs=0.01 Rg={RG} Cgs={CGS} Cgdmax={CGX} Cgdmin={CGN} a={CGA}
+ Cjo=1p Is=1e-12 Rb=0.05 TT=100n)
Coss d s Q='{CO}*v(d,s) + {QO}*(1-exp(-max(v(d,s),-0.9)/{VO}))'
.ends
"""


def fet(r):
    """The FET with r ohm on-resistance: the channel's share comes from KP at ~10 V."""
    return SUBCKT.format(**dict(FET, RD=round(r - 1 / (FET["KP"] * (10 - FET["VTO"])), 4)))


NET = """HT boost
{FET}Vin vin 0 {VIN}
Rsc vin s {RSC}
* L1 from its flux (v(phi), uVs): the differential inductance is 30 % down at ISAT
Bphi 0 phi I=v(s,a)
Cphi phi 0 1u
Rphi phi 0 1G
BL1 s a I=v(phi)/{LU}*(1+0.1455*(abs(v(phi))/({LU}*{ISAT}))^3)
Rdcr a sw {DCR}
Rcore s sw 15k
* the MC34063's follower: pulls SWE up to ~1.5 V below VSENSE, never down
Vb b 0 pulse(0 1 0 50n {TFALL} {TON}u {T}u)
Bsw c 0 V=v(b)*(v(s)-0.8)
Rsw c c1 4
Dsw c1 swe dj
.model dj d(is=1e-14 cjo=5p)
R9 swe 0 {R9}
Cswe swe 0 10p
{DRIVE}
.model d4148 d(is=2.5n n=1.75 rs=0.6 cjo=2p tt=5n)
Q1 0 swe gate q3906
.model q3906 PNP(IS=1.41f BF=180 VAF=18.7 IKF=80m BR=5 RC=2.5 RB=10 CJE=8p CJC=9.7p TR=33n TF=0.18n)
Vq sw dq 0
X2 dq gate 0 FET
Csw sw 0 {CSW}
D3 sw ht d
.model d d(is=1e-9 n=1.8 rs=0.3 cjo=20p tt=75n)
Vht ht 0 {HT}
.options method=gear reltol=2e-3
.tran 20n {STOP}u 0 20n
.control
run
let pq = v(dq)*i(Vq)
meas tran io avg i(Vht) from={FROM}u to={STOP}u
meas tran ip min i(Vin) from={FROM}u to={STOP}u
meas tran ii avg i(Vin) from={FROM}u to={STOP}u
meas tran pfet avg pq from={FROM}u to={STOP}u
meas tran vg max v(gate) from={FROM}u to={STOP}u
let veb = v(swe)-v(gate)
meas tran vr max veb from={FROM}u to={STOP}u
let il = -i(Vin)
meas tran tlim when il={LIM} rise=1 td={FROM}u
quit
.endc
.end
"""


def ngspice(net, names, maybe=()):
    with tempfile.TemporaryDirectory() as d:
        f = os.path.join(d, "boost.cir")
        with open(f, "w") as fh:
            fh.write(net)
        r = subprocess.run(["ngspice", "-b", f], capture_output=True, text=True)
    vals = []
    for n in names:
        m = re.search(rf"^{n}\s*=\s*(\S+)", r.stdout, re.M)
        if not m:
            raise SystemExit(f"ngspice gave no {n}:\n{r.stdout}\n{r.stderr}")
        vals.append(float(m.group(1)))
    for n in maybe:
        m = re.search(rf"^{n}\s*=\s*([-+.\deE]+)", r.stdout, re.M)
        vals.append(float(m.group(1)) if m else None)
    return vals


def spice(c, ton, toff, lim):
    """(W into HT, peak A, Q1's reverse V(EB), Q2's W, gate V, netlist, when
    L1's current reaches lim, us into the cycle, or None) over cycles 5-14."""
    t = round(ton + toff, 3)
    drive = f"R10 swe gate {c['R10']}" if c["R10"] else "D20 swe gate d4148"
    net = NET.format(**dict(c, DRIVE=drive, FET=fet(c["R"]), TON=round(ton, 3), T=t, FROM=round(4 * t, 3), STOP=round(14 * t, 3), LIM=lim, LU=round(c["L"] * 1e6, 2)))
    io, ip, ii, pq, vg, vr, tl = ngspice(net, ("io", "ip", "ii", "pfet", "vg", "vr"), ("tlim",))
    tl = None if tl is None else (tl * 1e6) % t
    return io * c["HT"], -ip, vr, pq, vg, net, tl


def point(c, dt):
    """The current limit ends the on-time TDEL after L1's current reaches it (Q2's own turn-off
    time comes on top, in the simulation)."""
    ton, toff = c["TON"], c["TOFF"] + dt
    lim = c["VSENSE"] / c["RSC"]
    w = spice(c, ton, toff, lim)
    for _ in range(3):
        if w[6] is None:                           # the limit isn't reached: the oscillator ends it
            break
        new = min(c["TON"], w[6] + c["TDEL"])
        done = abs(new - ton) < 0.05
        ton = new
        if done:
            break
        w = spice(c, ton, toff, lim)
    return w[:6] + (ton,)


if A.check_fet:
    net = f"""charges
{fet(FET['RON'])}Vd p 0 480
Id 0 d 5
D1 d p di
.model di d(is=1e-9)
Ig 0 g pulse(0 1m 100n 1n 1n 1 2)
Rg g 0 1G
X1 d g 0 FET
.tran 5n 30u
.control
run
meas tran t10 when v(g)=10 rise=1
meas tran ta when v(d)=470 fall=1
meas tran tb when v(d)=20 fall=1
quit
.endc
.end
"""
    t10, ta, tb = ngspice(net, ("t10", "ta", "tb"))
    q = lambda v: (FET["CO"] + 0) * v + FET["QO"] * (1 - math.exp(-v / FET["VO"]))
    print(f"{A.fet}: gate charge to 10 V at 480 V, 5 A: {(t10 - 1e-7) * 1e6:.1f} nC, {(tb - ta) * 1e6:.1f} nC of it while the drain falls; "
          f"output charge 0-480 V {q(480) * 1e9:.1f} nC = {q(480) / 480 * 1e12:.0f} pF equivalent; "
          f"at 100 V {(FET['CO'] + FET['QO'] / FET['VO'] * math.exp(-100 / FET['VO'])) * 1e12 + num(FET['CGN']) * 1e12:.0f} pF")
    raise SystemExit

ton0, toff0 = times(P["CT"])
BASE = dict(VIN=P["VIN"], RSC=P["RSC"], L=P["L"], ISAT=P["ISAT"], DCR=P["DCR"], CSW=P["CSW"], TFALL=P["TFALL"], R9=P["R9"], R10=P["R10"], HT=HT,
            R=FET["RON"] * P["THOT"], TON=ton0, TOFF=toff0, VSENSE=0.300, TDEL=0.0)
LOW = dict(RSC=P["RSC"] * 1.02, R=FET["RONMAX"] * P["THOT"], VSENSE=0.250, VIN=14.05)
# With the limit low, a low L1 stores less per cycle and a slow oscillator (chip 10 %, C7 15 %) makes
# fewer of them: the worst. A high L1 needs the on-time instead, which a fast oscillator cuts short.
BAD = dict(LOW, L=P["L"] * 0.8, TON=ton0 * 1.265, TOFF=toff0 * 1.265)
BADH = dict(LOW, L=P["L"] * 1.2, TON=ton0 * 0.765, TOFF=toff0 * 0.765)
DELAY = 2.3                                             # us, the current limit's, at most
PEAK = dict(VSENSE=0.350, TDEL=DELAY)
WORST = dict(PEAK, RSC=P["RSC"] * 0.98, L=P["L"] * 0.8, TON=ton0 * 1.1, VIN=15.7, R=FET["RON"])
CASES = [("typical, Q2 warm", {}, 1),                 # name, changes, the sinks' current
         ("Q2 the worst, warm", dict(R=BAD["R"]), 1),
         ("slow turn-off, 0.5 us", dict(TFALL=0.5e-6), 1),
         ("on-time -10 %", dict(TON=ton0 * 0.9), 1),
         ("on-time +10 %", dict(TON=ton0 * 1.1), 1),
         ("L1 -20 %", dict(L=P["L"] * 0.8), 1),
         ("L1 +20 %", dict(L=P["L"] * 1.2), 1),
         ("current limit at 250 mV", dict(VSENSE=0.250), 1),
         ("current limit at 350 mV", dict(VSENSE=0.350), 1),
         ("VIN15 14.25 V (charger -5 %)", dict(VIN=BAD["VIN"]), 1),
         ("HT set at most, 264 V", dict(HT=HT_MAX), 1),
         ("HT 264 V, sinks +5 %", dict(HT=HT_MAX), 1.05),
         ("HT 264 V, sinks, limit 250 mV", dict(HT=HT_MAX, VSENSE=0.250), 1.05),
         ("L1 hot, Isat -20 %", dict(ISAT=P["ISAT"] * 0.8), 1),
         ("all bad, L1 low, HT 251 V", BAD, 1),
         ("all bad, L1 low, HT 264 V", dict(BAD, HT=HT_MAX), 1.05),
         ("all bad, L1 high, HT 251 V", BADH, 1),
         ("all bad, L1 high, HT 264 V", dict(BADH, HT=HT_MAX), 1.05),
         ("PEAK: typical, limit's delay", dict(TDEL=DELAY), 1),
         ("PEAK: 350 mV", dict(PEAK), 1),
         ("PEAK: 350 mV, L1 -20 %", dict(PEAK, L=P["L"] * 0.8), 1),
         ("PEAK: and on-time, Rsc, 15.75 V", WORST, 1),
         ("PEAK: and L1 hot, Isat -20 %", dict(WORST, ISAT=P["ISAT"] * 0.8), 1)]
SAG_V = (150, 170, 190, 210, 230, 250, 264)
SAG = [("", dict(over, HT=float(v)), 1) for over in ({}, BAD) for v in SAG_V]
DT = (-0.4, -0.2, 0.0, 0.2, 0.4)

jobs = [(dict(BASE, **over), dt) for _, over, _ in CASES + SAG for dt in DT]
with ThreadPoolExecutor(min(8, os.cpu_count() or 4)) as pool:
    res = list(pool.map(lambda j: point(*j), jobs))
if A.keep:
    print(res[2][5])
rows = [res[i:i + len(DT)] for i in range(0, len(res), len(DT))]

print(f"{A.fet}, Ct {P['CT'] * 1e12:.0f} pF: on {ton0:.1f} us, off {toff0:.1f} us, {1000 / (ton0 + toff0):.0f} kHz; "
      f"L1 {P['L'] * 1e6:.0f} uH, Rsc {P['RSC']:.3f} ohm; gate {rows[0][2][4]:.1f} V, "
      f"Q1's reverse base-emitter voltage at most {max(x[2] for q in rows for x in q):.1f} V (5 V allowed)\n")
print(f"{'':32s}{'W, lowest / mean':>17s}{'takes':>8s}{'margin':>9s}{'peak':>8s}{'on':>9s}{'Q2':>8s}")
for (name, over, sinks), q in zip(CASES, rows):
    lo, mean, need = min(x[0] for x in q), sum(x[0] for x in q) / len(q), load(over.get("HT", HT), sinks)
    if name.startswith("PEAK"):
        print(f"{name:32s}{'':34s}{max(x[1] for x in q):6.2f} A{q[2][6]:6.1f} us{max(x[3] for x in q):6.2f} W")
        continue
    print(f"{name:32s}{lo:9.2f} /{mean:5.2f} {need:7.2f} W{(lo / need - 1) * 100:+6.0f} %{max(x[1] for x in q):6.2f} A"
          f"{q[2][6]:6.1f} us{max(x[3] for x in q):6.2f} W" + ("" if lo > need else "   too little"))
print()
for k, (name, sinks) in enumerate((("Typical", 1), ("All the bad way", 1.05))):
    q = rows[len(CASES) + k * len(SAG_V):][:len(SAG_V)]
    d = [min(x[0] for x in r) - load(v, sinks) for v, r in zip(SAG_V, q)]
    if d[-1] >= 0:
        print(f"{name}: HT is regulated at any set point up to {SAG_V[-1]} V.")
    elif d[0] < 0:
        print(f"{name}: HT sinks below {SAG_V[0]} V.")
    else:
        i = max(j for j in range(len(d)) if d[j] >= 0)
        v = SAG_V[i] + (SAG_V[i + 1] - SAG_V[i]) * d[i] / (d[i] - d[i + 1])
        print(f"{name}: HT holds up to {v:.0f} V; set higher, it stays there, unregulated.")
