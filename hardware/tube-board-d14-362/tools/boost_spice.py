"""The D14-362 board's HT boost (UCC28C53, Q2, L1) with its HV ladder in ngspice: power, L1's peak, start-up, load steps.

    <venv>/bin/python hardware/tube-board-d14-362/tools/boost_spice.py [--margin | --start | --step] [--set RS=0.6 IBEAM=5e-4 ...]

Needs ngspice and numpy. The boost model is tube-board-74a's (its docstring has the details and what isn't modelled). New: the
ladder of seven stages hung from ACC, and this board's loads. Its 100 nF 1 kV X7Rs have what is left at their voltage
(mlcc.py; --set BIAS=0: all of it; CHV=75e-9: 25 % low besides). In --start they are still whole in the first
24 ms, and C19 + C47 are one 50 nF: ngspice stalls on their middle node (hv_sim.py has it).

1. Without the ladder, HT held: the most the boost delivers at its current limit, L1's peak, over the tolerances.
2. With the ladder (charged at the start) and every load, HT held by a source: the power left over, ACC-cathode voltage.
   RBOT is 15k there, so that the loop asks for full power.
3. --start: from 0 V with the loop closed; also the pulses in R160 and Q30, which charge C12 (0.5 ms averages). --step: the load, or only the beam, off and on again.
"""
import argparse
import os
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

import numpy as np

from mlcc import left

P = dict(RT=18e3, CT=1e-9, RS=1.8 / 3, L=120e-6, ISAT=3.2, DCR=0.18, VIN=14.8, CSW=40e-12, RG=22.0, RF=1e3,
         CF=220e-12, R=0.86 * 1.5, VCS=1.0, TD=35e-9, KF=1.0, RZ=510e3, CZ=10e-9, CP=220e-12, DEAD=0.05,
         RBOT=20e3, VFB=2.5, TT3=180e-9, TTP=180e-9, IFB=1e-7, CHT=4.7e-6, ESR=1.0, SINK=1.0,
         IBEAM=200e-6, RPU=10.0, CAN=4.7e-6, ICAN=0, ICHT=0, ICZ=0, CHV=100e-9, BIAS=1, CK=0, HT=252.0, LD="0 1", LB="0 1", IGD=0.11e-3, IGB=0.25e-3,
         IC="", TEND="9m")
ap = argparse.ArgumentParser()
ap.add_argument("--start", action="store_true", help="cold start and light load with the loop closed")
ap.add_argument("--margin", action="store_true", help="only the power left over with the ladder")
ap.add_argument("--step", action="store_true", help="the load off and on again, from regulation")
ap.add_argument("--set", nargs="*", default=[], help="override values, e.g. RT=20e3 RS=0.667 L=80e-6")
A = ap.parse_args()
for kv in A.set:
    k, v = kv.split("=")
    if k not in P:
        ap.error(f"unknown value {k}: one of {', '.join(P)}")
    P[k] = float(v)

VREF = 2.5
STAGE = """HT boost, UCC28C53
.subckt FET d g s
M1 d g s mos
.model mos VDMOS(nchan Vto=3.6 Kp=5 Rd={RD} Rs=0.01 Rg=7.2 Cgs=265p Cgdmax=700p Cgdmin=0.68p a=0.3
+ Cjo=1p Is=1e-12 Rb=0.05 TT=100n)
Coss d s Q='11p*v(d,s) + 30n*(1-exp(-max(v(d,s),-0.9)/30))'
.ends
Vin vin 0 {VIN}
Bphi 0 phi I=v(vin,a)
Cphi phi 0 1u
Rphi phi 0 1G
BL1 vin a I=v(phi)/{LU}*(1+0.1455*(abs(v(phi))/({LU}*{ISAT}))^3)
Vil a a1 0
Rdcr a1 sw {DCR}
Rcore vin sw 15k
Vq sw dq 0
X2 dq gate src FET
Rs src 0 {RS}
Csw sw 0 {CSW}
D3 sw ht dus
.model dus d(is=1e-9 n=1.8 rs=0.3 cjo=20p tt={TT3})
Vclk clk 0 pulse(0 5 0 5n 5n 60n {T}u)
Vdead dead 0 pulse(0 5 {TON}u 5n 5n {TDEAD}u {T}u)
Rf src cs {RF}
Cf cs 0 {CF}
Blim lim 0 V=max(0,min({VCS},(v(comp)-1.15)/3))
Bcmp trip0 0 V=2.5+2.5*tanh((v(cs)-v(lim)+2m)*1000)
Rtd trip0 trip 1k
Ctd trip 0 {CTD}
Bset set 0 V=v(clk)*(v(trip)<2.5 ? 1 : 0)
Bres res 0 V=max(v(trip),v(dead))
aa [set res] [ds dr] adcm
.model adcm adc_bridge(in_low=2.5 in_high=2.5)
apu dhi dpu
.model dpu d_pullup
apd dlo dpd
.model dpd d_pulldown
al ds dr dhi dlo dlo q nq lat
.model lat d_srlatch(ic=0)
ad [q] [o] dac
.model dac dac_bridge(out_low=0 out_high=1 t_rise=20n t_fall=20n)
Bout o1 0 V=v(o)*{VIN}
Bro o1 out I=v(o1,out)/(v(o)>0.5 ? 10 : 5.5)
Rg out gate {RG}
Rgs gate 0 10k
"""
POWER = """Vcomp comp 0 5
Vht ht 0 {HT}
.options method=gear reltol=2e-3
.tran 20n {STOP}u {FROM}u 20n
.control
run
let pq = v(dq,src)*i(Vq)
meas tran io avg i(Vht) from={FROM}u to={STOP}u
meas tran ip max i(Vil) from={FROM}u to={STOP}u
meas tran ii avg i(Vin) from={FROM}u to={STOP}u
meas tran pfet avg pq from={FROM}u to={STOP}u
meas tran imin min i(Vil) from={FROM}u to={STOP}u
quit
.endc
.end
"""
FULL = """* error amplifier: 1.5 MHz, 0.1 .. 4.8 V, sources 0.5-1 mA
Bea 0 ea I=50u*tanh(({VFB}-v(fb))*10)*0.1
Rea ea 0 60Meg
Cea ea 0 5.3p
Dh ea vh dcl
Dl vl ea dcl
Vh vh 0 4.4
Vl vl 0 0.5
.model dcl d(is=1e-12 n=0.5)
Bco 0 comp I=max(-5m,min(0.7m,(v(ea)-v(comp))*20m))
Cco comp 0 5p
Rz comp cz1 {RZ}
Cz cz1 fb {CZ} ic={ICZ}
Cp comp fb {CP}
Rb1 ht fbm 1Meg
Rb2 fbm fb 1Meg
Rbo fb 0 {RBOT}
Bib 0 fb I={IFB}
* HT
Cht ht htc {CHT} ic={ICHT}
Rht htc 0 {ESR}
Cht2 ht 0 100n ic={ICHT}
* ACC: the divider, Q30 with R160, its load; D37
Ran1 ht acb 125k
Ran2 acb 0 125k
Ran3 acb acq 10k
Ran4 ht acc 4.7k
Qan acc acq an qa42
Dan an acq dcl
Ran5 an 0 510k
.model qa42 npn(is=5e-15 bf=60 vaf=300 cje=60p cjc=8p tf=1n)
Rast ht 0 192k
Can an 0 {CAN} ic={ICAN}
Bsink ht 0 I=v(ld)*13.5m*{SINK}*max(0,tanh(v(ht)/60))
Vld ld 0 pwl({LD})
.model drs d(is=1e-9 n=1.9 rs=0.1 cjo=20p tt={TTP})
"""


def cap(a, b, n, ic=0):
    """A 100 nF 1 kV X7R with its ESR, charged to ic: with BIAS, what it has left at that voltage."""
    return f"C{n} {a} x{n} {{{{{{CHV}}*(1-{{BIAS}}*{1 - left(ic):.4f})}}}} ic={ic}\nR{n}e x{n} {b} 0.3\n"


def kfilter(v):
    """The cathode filter: C19 and C47 in series, their middle at N3 through R101; or, with CK, one film capacitor."""
    return ("Ckf an k {CK} ic=%g\n" % (v["an"] - v["k"]) if P["CK"] else
            cap("an", "kfm", "19", v["an"] - v["n3"]) + cap("kfm", "k", "47", v["n3"] - v["k"]) + "Rkfm kfm n3 100k\n")


# the ladder: seven stages hung from the ACC node (an), pump caps in series (P1 to the switch node,
# Pn to Pn-1), holding caps stacked: every cap and diode sees one HT. ic: charged, for the power runs
def ladder(v):
    """v: the voltages to start from, {ht, an, n1..n7, k, gneg}."""
    n_ = [v["an"]] + [v[f"n{n}"] for n in range(1, 8)]
    s, prev = "Rpu sw swp {RPU}\n", "an"
    for n in range(1, 8):
        a = "swp" if n == 1 else f"p{n - 1}"
        s += cap(a, f"p{n}", f"cp{n}", v["ht"] - v["an"] if n == 1 else n_[n - 2] - n_[n - 1])
        s += f"Dp{n}a p{n} {prev} drs\nDp{n}b n{n} p{n} drs\n" + cap(prev, f"n{n}", f"cn{n}", n_[n - 1] - n_[n])
        s += f"Rbl{n} {prev} n{n} 2Meg\n"
        prev = f"n{n}"
    return s + f"""Rfoc n4 k 2.48Meg
Rk n6 k 4.7k
""" + kfilter(v) + f"""Vlb lb 0 pwl({{LB}})
Bbeam an k I={{IBEAM}}*v(lb)*(v(an,k)>600 ? 1 : 0)
Rg1 n7 gneg 200k
Dz gneg k dz
.model dz d(is=1e-12 n=1 bv=118 ibv=1m rs=100)
""" + cap("k", "gneg", "g", v["k"] - v["gneg"]) + f"""Bgd k gneg I=({{IGD}}+({{IGB}}-{{IGD}})*v(lb))*(0.2+0.8*v(k,gneg)/120)*max(0,tanh(v(k,gneg)/5))
"""


TAIL=""".options method=gear reltol=3e-3 abstol=1e-9 vntol=1e-4 itl4=60
{IC}
.tran 100n {TEND} 0 100n uic
.save v(acc) v(ht) v(comp) v(n1) v(n2) v(n3) v(k) v(gneg) v(n6) v(n7) v(sw) v(src) v(cs) v(o) i(Vil) v(an) v(n4) v(n5) v(cz1) v(fb)
.control
run
set wr_singlescale
wrdata o.txt v(ht) v(comp) v(n1) v(n2) v(n3) v(k) v(gneg) v(n6) v(n7) i(Vil) v(src) v(cs) v(o) v(sw) v(an) v(n4) v(n5) v(cz1) v(fb) v(acc)
let done=1
print done
quit
.endc
.end
"""


def period(c):
    return c["RT"] * c["CT"] / 1.72 * 1e6 / c["KF"]          # us; f = 1.72 / (RT CT), SLUSER8C


def ngspice(c, body, names=()):
    """Run the circuit: the measured values, and what wrdata wrote (time, then the nodes)."""
    t = period(c)
    ton = t * (1 - c["DEAD"])
    d = dict(c, T=round(t, 4), TON=round(ton, 4), TDEAD=round(t - ton, 4), CTD=c["TD"] / 0.69 / 1e3, LU=round(c["L"] * 1e6, 3),
             RD=round(c["R"] - 1 / (5 * 6.4), 4), FROM=round(8 * t, 3), STOP=round(18 * t, 3))
    with tempfile.TemporaryDirectory() as tmp:
        with open(os.path.join(tmp, "boost.cir"), "w") as fh:
            fh.write((STAGE + body).format(**d))
        r = subprocess.run(["ngspice", "-b", "boost.cir"], capture_output=True, text=True, cwd=tmp, timeout=240)
        out = os.path.join(tmp, "o.txt")
        data = np.loadtxt(out) if os.path.exists(out) else None
    vals = []
    for n in names:
        m = re.search(rf"^{n}\s*=\s*(\S+)", r.stdout, re.M)
        if not m:
            raise SystemExit(f"ngspice gave no {n}:\n{r.stdout[-2000:]}\n{r.stderr[-2000:]}")
        vals.append(float(m.group(1)))
    if not names and data is None:
        raise SystemExit(f"ngspice failed:\n{r.stdout[-2000:]}\n{r.stderr[-2000:]}")
    return vals, data


def load(ht, sinks=1.0, beam=200e-6):
    """What the board takes from HT, W: deflection with its followers, dividers, ladder bleeders, focus,
    the grid rail (its current circulates in stage 7 only) and the beam."""
    k = (ht / 252) ** 2
    return 13.5e-3 * sinks * ht + k * (252 ** 2 / 236e3 + 252 ** 2 / 250e3 + 252 * 126 / 510e3 + 252 * 126 / 510e3 + 252 ** 2 / 2.01e6 + 7 * 252 ** 2 / 2e6 + 504 ** 2 / 2.48e6
                                       + .66e-3 * 252 + beam * 1490)


def charged(h):
    v = dict(ht=h, an=h / 2, **{f"n{n}": h / 2 - 250 * n for n in range(1, 8)})
    return dict(v, k=v["n6"] + 6, gneg=v["n6"] - 112)


EMPTY = dict.fromkeys(["ht", "an", "k", "gneg"] + [f"n{n}" for n in range(1, 8)], 0.0)


def power(c):
    io, ip, q2 = ngspice(c, POWER, ("io", "ip", "pfet"))[0]
    return io * c["HT"], ip, q2


# wrdata's columns: 0 t, 1 ht, 2 comp, 3 n1, 4 n2, 5 n3, 6 k, 7 gneg, 8 n6, 9 n7, 10 L1, 14 sw, 15 an
def margin(c):
    """W left over at HT, held by a source, the ladder settled; ACC voltage, N7 and the grid rail there."""
    h = c["HT"]
    c = dict(c, RBOT=15e3, TEND="9m", ICAN=h / 2, IC=f"Vfix hx 0 pwl(0 0 0.2m {h})\nRfix hx ht 0.5")
    a = ngspice(c, FULL + ladder(charged(h)) + TAIL)[1]
    t, ht = a[:, 0], a[:, 1]
    mean = lambda y, m: np.trapezoid(y[m], t[m]) / (t[m][-1] - t[m][0])
    m, b = t > t[-1] - 1.5e-3, (t > t[-1] - 4.5e-3) & (t < t[-1] - 3e-3)
    eu = a[:, 15] - a[:, 6]
    ripple = np.ptp(eu[t > t[-1] - 50e-6])
    return ((mean(ht, m) - h) / 0.5 * h, a[m, 10].max(), mean(eu, m), mean(eu, m) - mean(eu, b), mean(a[:, 9], m),
            mean(a[:, 6] - a[:, 7], m), ripple)


def start(c, seg=24.0):
    """In pieces of seg ms: each takes over the last one's charges (over a long run ngspice's time step
    collapses). A piece that still stops early is taken as far as it got, up to 0.3 ms before."""
    end, t0, v, parts = float(c["TEND"][:-1]), 0.0, EMPTY, []
    icz = 0.0
    while t0 < end - 0.01:
        a = ngspice(dict(c, TEND=f"{min(seg, end - t0):.3f}m", ICAN=v["an"], ICHT=v["ht"], ICZ=icz), FULL + ladder(v) + TAIL)[1]
        ms = a[:, 0] * 1e3
        if ms[-1] < min(seg, end - t0) - 0.1:
            a = a[ms < ms[-1] - 0.3]
            if len(a) < 1000:
                return f"ngspice stopped at {t0 + ms[-1]:.1f} ms"
        tail = a[a[:, 0] > a[-1, 0] - 21e-6]                    # two periods: averages, without the switching ripple
        m = tail[:, 1:].mean(axis=0)
        v = dict(ht=m[0], n1=m[2], n2=m[3], n3=m[4], k=m[5], gneg=m[6], n6=m[7], n7=m[8], an=m[14], n4=m[15], n5=m[16])
        icz = m[17] - m[18]
        step = max(1, len(a) // 200000)
        t0, last = t0 + a[-1, 0] * 1e3, t0
        a = a[::step].copy()
        a[:, 0] += last * 1e-3
        parts.append(a)
    a = np.vstack(parts)
    t, ht, comp, k, gneg, il, an = a[:, 0] * 1e3, *(a[:, i] for i in (1, 2, 6, 7, 10, 15))
    end, late = t > t[-1] - 3, t > 0.3
    grid = np.arange(0, t[-1], 0.05)
    avg = lambda y: np.convolve(np.interp(grid, t, y), np.ones(10) / 10, "same")[10:-10]
    ir, uq = (ht - a[:, 20]) / 4.7e3, a[:, 20] - an
    pr, pq = avg(ir * ir * 4.7e3), avg(ir * uq)
    q = np.argmax(pq)
    pulse = (f"; R160 up to {pr.max():.1f} W, over half of that for {(pr > pr.max() / 2).sum() * 0.05:.0f} ms, {np.trapezoid(ir * ir * 4.7e3, t):.0f} mJ; "
             f"Q30 up to {pq[q]:.1f} W ({avg(uq)[q]:.0f} V, {avg(ir)[q] * 1e3:.0f} mA)")
    at = f"{t[np.argmax(ht > 245)]:.0f} ms" if ht.max() > 245 else f"after {t[-1]:.0f} ms"
    return (f"HT 245 V at {at}; highest {ht.max():.0f} V, at the end {ht[end].mean():.0f} V; COMP {comp[end].mean():.1f} V; "
            f"L1 {il[late].max():.2f} A; Eu {(an - k)[end].mean():.0f} V (highest {(an - k).max():.0f}), K {k[end].mean():.0f} V, "
            f"ACC {an[end].mean():.0f} V (highest {an.max():.0f}), K - G_NEG {(k - gneg)[end].mean():.0f} V" + pulse)


T0, T1, T2 = 14, 26, 38      # ms: the load goes, comes back, the end


def step(c):
    """The ladder charged, a source keeps HT within 3 V of its set value until 8 ms (only upwards: the loop takes
    over by itself); then the load (or only the beam) off at T0 and on again at T1."""
    h = VREF * (1 + 2e6 / c["RBOT"]) + c["IFB"] * 2e6
    pwl = f"0 1 {T0}m 1 {T0 + .01}m 0 {T1}m 0 {T1 + .01}m 1"
    c = dict(c, TEND=f"{T2}m", LB=pwl, LD="0 1" if c.get("BEAM") else pwl, ICAN=h / 2,
             IC=f"Vfix hx 0 pwl(0 0 0.2m {h - 3})\nVrel rel 0 pwl(0 1 8m 1 8.01m 0)\nBfix hx ht I=max(0,v(hx,ht))*2*v(rel)")
    a = ngspice(c, FULL + ladder(charged(h)) + TAIL)[1]
    t, ht, k, gneg, n7, il, an = a[:, 0] * 1e3, *(a[:, i] for i in (1, 6, 7, 9, 10, 15))
    if t[-1] < T2 - 0.1:
        return f"ngspice stopped at {t[-1]:.1f} ms: change a value slightly (KF)"
    reg, off, on, late = (t > T0 - 2) & (t < T0), (t > T0) & (t < T1), t > T1, t > 9
    eu, cut = an - k, k - gneg
    return (f"HT {ht[reg].mean():.0f} V, off: up to {ht[off].max():.0f}, on: down to {ht[on].min():.0f}, end {ht[t > T2 - 2].mean():.0f} V; "
            f"Eu {eu[reg].mean():.0f} V, off up to {eu[off].max():.0f}, on down to {eu[on].min():.0f}; "
            f"K - G_NEG {cut[reg].mean():.0f} V, at least {cut[late].min():.0f}; N7 lowest {n7[late].min():.0f} V; L1 {il[late].max():.2f} A")


def pool(fn, cases):
    with ThreadPoolExecutor(min(6, os.cpu_count() or 4)) as ex:
        return list(ex.map(lambda x: fn(dict(P, **x[1])), cases))


LOW = dict(VCS=0.9, VIN=14.05, R=0.95 * 1.5, RS=P["RS"] * 1.02)
HIGH = dict(VCS=1.1, VIN=15.75, R=0.86, RS=P["RS"] * 0.98, TD=70e-9)
LO, HI = P["L"] * 0.8, P["L"] * 1.2
print(f"{1000 / period(P):.0f} kHz, L1 {P['L'] * 1e6:.0f} uH, RS {P['RS']:.3f} ohm")
if A.start:
    P["CK"] = P["CK"] or 50e-9
    CASES = [("typical", dict(TEND="75m")), ("all bad, low power", dict(LOW, L=LO, KF=0.9, SINK=1.05, TEND="120m")),
             ("light load, high current", dict(HIGH, L=LO, KF=1.1, LD="0 0", LB="0 0", TEND="40m"))]
    for (n, _), r in zip(CASES, pool(start, CASES)):
        print(f"{n:26s} {r}")
    raise SystemExit
if A.step:
    CASES = [("typical", {}), ("typical, only the beam", dict(BEAM=1)),
             ("high current, set to 264 V", dict(HIGH, L=LO, KF=1.1, ISAT=P["ISAT"] * 0.8, CHT=P["CHT"] * 0.8, RBOT=19.1e3)),
             ("blanking 6 x per orbit, bad corner", dict(LOW, L=LO, KF=0.9, SINK=1.05, IGB=0.94e-3))]
    for (n, _), r in zip(CASES, pool(step, CASES)):
        print(f"{n}\n   {r}")
    raise SystemExit
CASES = [("typical", {})]
CASES += [(f"low, L1 {'-+'[L == HI]}20 %, f {'-+'[kf > 1]}10 %", dict(LOW, L=L, KF=kf)) for L in (LO, HI) for kf in (0.9, 1.1)]
CASES += [(f"PEAK, L1 {'-+'[L == HI]}20 % and hot", dict(HIGH, L=L, ISAT=P["ISAT"] * 0.8)) for L in (LO, HI)]
if not A.margin:
    print("\nAt the current limit, without the pumps' losses, HT 252 V:")
for (n, _), (w, ip, q2) in [] if A.margin else zip(CASES, pool(power, CASES)):
    print(f"  {n:30s} {w:5.2f} W   L1 {ip:.2f} A   Q2 {q2:.2f} W")
B = dict(LOW, L=LO, KF=0.9, SINK=1.05)
CASES = [("typical, beam 0.2 mA", {}), ("typical, dark", dict(IBEAM=0, IGB=0.11e-3)), ("typical, beam 0.5 mA", dict(IBEAM=500e-6)),
         ("all bad, L1 -20 %", B), ("all bad, L1 +20 %", dict(B, L=HI)), ("all bad, L1 -20 %", dict(B, HT=264.0))]
print("\nWith the ladder and all loads, power left over:")
for (n, o), (w, ip, eu, drift, n7, cut, rip) in zip(CASES, pool(margin, CASES)):
    h = o.get("HT", P["HT"])
    print(f"  {n:22s} HT {h:.0f} V  {w:+5.2f} W  ({w / load(h, o.get('SINK', 1), o.get('IBEAM', P['IBEAM'])) * 100:+.0f} % of the load)   L1 {ip:.2f} A   "
          f"Eu {eu:.0f} V (still {drift:+.1f}, ripple {rip:.1f})  N7 {n7:.0f} V  K - G_NEG {cut:.0f} V" + ("" if w > 0 else "   too little"))
