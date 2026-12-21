"""The HT boost (UCC28C53, Q2, L1) with the pump stages in ngspice: power, L1's peak, start-up.

    <venv>/bin/python hardware/tube-board-74a/tools/boost_spice.py [--start | --step] [--set RT=20e3 RS=0.667 ...]

Needs ngspice (brew install ngspice) and numpy. About half a minute; --start and --step a minute or two.
The values are design.py's.

1. Without pumps, HT held: the most power the boost can deliver at its current limit, and L1's
   peak, over the tolerances (L1 +-20 %, frequency +-10 %, the limit 0.9-1.1 V, RS +-2 %,
   VIN15, Q2 warm). L1 saturates smoothly: 30 % less inductance at ISAT (the curve is assumed).
2. With the three negative and two positive pump stages and every load, HT held by a source: the
   power left over once the pumps have settled is the real margin. (Smaller pump caps, 33 nF,
   to settle sooner: 100 nF gave the same.) The pump diodes' reverse recovery counts here: a
   transit time of 180 ns stands for 75 ns recovery (US1M), 1.2 us for 500 ns (RS1M).
   The grid driver's current into G_NEG (blank_spice.py, at 120 V): 0.11 mA dark, 0.25 mA with
   the beam on, 0.94 mA with 6 on/off pairs in every orbit; it falls as the rail sags.
3. --start: from 0 V with the loop closed; then without the deflection's sinks (light load).
4. --step: from regulation, the sinks and the beam (or only the beam) off and on again.

UCC28C53 (SLUSER8C): a latch set by the clock, reset by the current sense (35-70 ns) or the
maximum duty; the threshold (COMP - 1.15 V) / 3, at most 1 V +-10 %; error amplifier 1.5 MHz;
output 10 ohm up, 5.5 ohm down. Not modelled: supply ramp and UVLO, layout inductance, the
bulk of the cathode side. So L1's current in the first 0.3 ms (HT charging to 15 V through D3
from a perfect 15 V) is too high.
"""
import argparse
import os
import re
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

import numpy as np

P = dict(RT=18e3, CT=1e-9, RS=2.2 / 3, L=120e-6, ISAT=3.2, DCR=0.18, VIN=14.8, CSW=40e-12, RG=22.0, RF=1e3,
         CF=220e-12, R=0.86 * 1.5, VCS=1.0, TD=35e-9, KF=1.0, RZ=510e3, CZ=10e-9, CP=220e-12, DEAD=0.05,
         RBOT=20e3, VFB=2.5, TT3=180e-9, TTP=180e-9, IFB=1e-7, CHT=4.7e-6, ESR=1.0, SINK=1.0,
         RFOL=251 / (4 * 126 / 480e3), CPU=100e-9, HT=251.0, LD="0 1", LB="0 1", IGD=0.11e-3, IGB=0.25e-3,
         IC="", TEND="9m")
ap = argparse.ArgumentParser()
ap.add_argument("--start", action="store_true", help="cold start and light load with the loop closed")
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
Cz cz1 fb {CZ}
Cp comp fb {CP}
Rb1 ht fbm 1Meg
Rb2 fbm fb 1Meg
Rbo fb 0 {RBOT}
Bib 0 fb I={IFB}
* HT
Cht ht htc {CHT}
Rht htc 0 {ESR}
Cht2 ht 0 100n
Ran1 ht an 100k
Ran2 an 0 100k
Can an 0 100n
Bsink ht 0 I=v(ld)*10.24m*{SINK}*max(0,tanh(v(ht)/60))
Rfol ht 0 {RFOL}
Vld ld 0 pwl({LD})
.model drs d(is=1e-9 n=1.9 rs=0.1 cjo=20p tt={TTP})
"""


def cap(a, b, n):
    """A pump capacitor with its ESR."""
    return f"C{n} {a} x{n} {{CPU}}\nR{n}e x{n} {b} 0.3\n"


PUMPS = ""
prev = "0"
for n in (1,2,3):
    PUMPS += cap("sw",f"p{n}",f"cp{n}")+f"Dp{n}a p{n} {prev} drs\nDp{n}b n{n} p{n} drs\n"+cap(prev,f"n{n}",f"cn{n}"); prev=f"n{n}"
PUMPS += """Rn1 n1 0 2Meg
Rk n2 k 4.7k
Ck k 0 100n
Rfoc k 0 3Meg
Vlb lb 0 pwl({LB})
Bbeam 0 k I=100u*v(lb)*(v(k)<-300 ? 1 : 0)
Rg1 n3 gneg 200k
Dz gneg k dz
.model dz d(is=1e-12 n=1 bv=118 ibv=1m rs=100)
Cg k gneg 100n
Bgd k gneg I=({IGD}+({IGB}-{IGD})*v(lb))*(0.2+0.8*v(k,gneg)/120)*max(0,tanh(v(k,gneg)/5))
"""
prev="ht"
for n,h in ((1,"h5"),(2,"h7")):
    PUMPS += cap("sw",f"hp{n}",f"ch{n}")+f"Dh{n}a {prev} hp{n} drs\nDh{n}b hp{n} {h} drs\n"+cap(h,prev,f"chh{n}")+f"Rh{n} {h} {prev} 2Meg\n"; prev=h
PUMPS += """Dz2 a2z h7 dz2
.model dz2 d(is=1e-12 n=1 bv=120 ibv=0.1m rs=200)
Ra2z a2z ht 3Meg
"""
TAIL=""".options method=gear reltol=3e-3 abstol=1e-9 vntol=1e-4 itl4=60
{IC}
.tran 100n {TEND} 0 100n uic
.save v(ht) v(comp) v(n1) v(n2) v(n3) v(k) v(gneg) v(h5) v(h7) v(sw) v(src) v(cs) v(o) i(Vil) v(an)
.control
run
set wr_singlescale
wrdata o.txt v(ht) v(comp) v(n1) v(n2) v(n3) v(k) v(gneg) v(h5) v(h7) i(Vil) v(src) v(cs) v(o) v(sw) v(an)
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
        r = subprocess.run(["ngspice", "-b", "boost.cir"], capture_output=True, text=True, cwd=tmp)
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


def load(ht, sinks=1.0):
    """What the board takes from HT, W (as in tube-board-74a-old's boost_spice.py)."""
    k = (ht / 251) ** 2
    return 4 * 2.56e-3 * sinks * ht + k * (4 * 126 / 480e3 * 251 + 251 ** 2 / 200e3 + 251 ** 2 / 2.01e6 + 255 ** 2 / 2e6
                                           + .75e-3 * 270 + 490 ** 2 / 3e6 + 100e-6 * 615 + 2 * 255 ** 2 / 2e6 + .126e-3 * 505)


def power(c):
    io, ip, q2 = ngspice(c, POWER, ("io", "ip", "pfet"))[0]
    return io * c["HT"], ip, q2


def margin(c):
    """W left over at HT, the pumps settled."""
    h = c["HT"]
    c = dict(c, RBOT=15e3, CPU=33e-9, TEND="14m", IC=f"Vfix hx 0 pwl(0 0 0.5m {h})\nRfix hx ht 0.5")
    a = ngspice(c, FULL + PUMPS + TAIL)[1]
    t, ht = a[:, 0], a[:, 1]
    m = t > t[-1] - 1.5e-3
    return -np.trapezoid(h - ht[m], t[m]) / (t[m][-1] - t[m][0]) / 0.5 * h, a[m, 10].max(), a[m, 5].mean(), a[m, 9].mean()


def start(c):
    a = ngspice(c, FULL + PUMPS + TAIL)[1]
    t, ht, comp, k, gneg, h7, il, an = a[:, 0] * 1e3, *(a[:, i] for i in (1, 2, 6, 7, 9, 10, 15))
    end, late, on = t > t[-1] - 3, t > 0.3, an - k > 50
    at = f"{t[np.argmax(ht > 245)]:.0f} ms" if ht.max() > 245 else f"after {t[-1]:.0f} ms"
    return (f"245 V at {at}; highest {ht.max():.0f} V, at the end {ht[end].mean():.0f} V; COMP {comp[end].mean():.1f} V; "
            f"L1 {il[late].max():.2f} A; N3 {a[end, 5].mean():.0f} V, H750 {h7[end].mean():.0f} V, "
            f"G_NEG - K {(gneg - k)[end].mean():.0f} V, a2 / a1 at most {((h7 - 120 - k)[on] / (an - k)[on]).max():.2f}")


T0, T1, T2 = 40, 58, 75      # ms: the load goes, comes back, the end


def step(c):
    """A source keeps HT within 3 V of its set value until 24 ms (only upwards: the loop takes over by itself);
    then the load off at T0 and on again at T1."""
    h = VREF * (1 + 2e6 / c["RBOT"]) + c["IFB"] * 2e6
    pwl = f"0 1 {T0}m 1 {T0 + .01}m 0 {T1}m 0 {T1 + .01}m 1"
    c = dict(c, TEND=f"{T2}m", LB=pwl, LD=c["LD"] if c["LD"] == "0 1" and c.get("BEAM") else pwl,
             IC=f"Vfix hx 0 pwl(0 0 0.5m {h - 3})\nVrel rel 0 pwl(0 1 24m 1 24.01m 0)\nBfix hx ht I=max(0,v(hx,ht))*2*v(rel)")
    a = ngspice(c, FULL + PUMPS + TAIL)[1]
    t, ht, comp, n3, k, gneg, h7, il, sw, an = a[:, 0] * 1e3, *(a[:, i] for i in (1, 2, 5, 6, 7, 9, 10, 14, 15))
    reg, off, on = (t > T0 - 3) & (t < T0), (t > T0) & (t < T1), t > T1
    if t[-1] < T2 - 0.1:
        return f"ngspice stopped at {t[-1]:.1f} ms: change a value slightly (KF)"
    late, cut, rat = t > 26, k - gneg, (h7 - 120 - k) / (an - k)
    return (f"HT {ht[reg].mean():.0f} V, off: up to {ht[off].max():.0f}, on: down to {ht[on].min():.0f}, up to {ht[on].max():.0f}, end {ht[t > T2 - 2].mean():.0f} V; "
            f"COMP {comp[reg].mean():.1f} V; K - G_NEG {cut[reg].mean():.0f} V, off at least {cut[off].min():.0f}, on at least {cut[on].min():.0f} V; "
            f"K {k[reg].mean():.0f} V, off up to {k[off].max():.0f}; a2 / a1 at most {rat[late].max():.2f}; "
            f"L1 {il[late].max():.2f} A, across it {(sw[late] - c['VIN']).max():.0f} / {(sw[late] - c['VIN']).min():.0f} V")


def pool(fn, cases):
    with ThreadPoolExecutor(min(6, os.cpu_count() or 4)) as ex:
        return list(ex.map(lambda x: fn(dict(P, **x[1])), cases))


LOW = dict(VCS=0.9, VIN=14.05, R=0.95 * 1.5, RS=P["RS"] * 1.02)
HIGH = dict(VCS=1.1, VIN=15.75, R=0.86, RS=P["RS"] * 0.98, TD=70e-9)
LO, HI = P["L"] * 0.8, P["L"] * 1.2
print(f"{1000 / period(P):.0f} kHz, L1 {P['L'] * 1e6:.0f} uH, RS {P['RS']:.3f} ohm")
if A.start:
    CASES = [("typical", dict(TEND="60m")), ("all bad, low power", dict(LOW, L=LO, KF=0.9, SINK=1.05, TEND="60m")),
             ("all bad, high current", dict(HIGH, L=LO, KF=1.1, ISAT=P["ISAT"] * 0.8, TEND="45m")),
             ("light load (no sinks)", dict(LD="0 0", TEND="55m")),
             ("light load, high current", dict(HIGH, L=LO, KF=1.1, LD="0 0", TEND="50m"))]
    for (n, _), r in zip(CASES, pool(start, CASES)):
        print(f"{n:26s} {r}")
    raise SystemExit
if A.step:
    CASES = [("typical", {}), ("typical, only the beam", dict(BEAM=1)),
             ("high current, HT cap -20 %", dict(HIGH, L=LO, KF=1.1, ISAT=P["ISAT"] * 0.8, CHT=P["CHT"] * 0.8)),
             ("high current, set to 264 V", dict(HIGH, L=LO, KF=1.1, ISAT=P["ISAT"] * 0.8, CHT=P["CHT"] * 0.8, RBOT=19.1e3)),
             ("all bad, low power", dict(LOW, L=LO, KF=0.905, SINK=1.05)),     # 0.9: ngspice gives up
             ("blanking 6 x per orbit, bad corner", dict(LOW, L=LO, KF=0.9, SINK=1.05, IGB=0.94e-3))]
    for (n, _), r in zip(CASES, pool(step, CASES)):
        print(f"{n}\n   {r}")
    raise SystemExit
CASES = [("typical", {})]
CASES += [(f"low, L1 {'-+'[L == HI]}20 %, f {'-+'[kf > 1]}10 %", dict(LOW, L=L, KF=kf)) for L in (LO, HI) for kf in (0.9, 1.1)]
CASES += [(f"PEAK, L1 {'-+'[L == HI]}20 % and hot", dict(HIGH, L=L, ISAT=P["ISAT"] * 0.8)) for L in (LO, HI)]
print("\nAt the current limit, without the pumps' losses, HT 251 V:")
for (n, _), (w, ip, q2) in zip(CASES, pool(power, CASES)):
    print(f"  {n:30s} {w:5.2f} W   L1 {ip:.2f} A   Q2 {q2:.2f} W")
B = dict(LOW, L=LO, KF=0.9, SINK=1.05)
CASES = [("typical", {}), ("all bad, L1 -20 %", B), ("all bad, L1 +20 %", dict(B, L=HI)), ("all bad, L1 -20 %", dict(B, HT=264.0)),
         ("typical, RS1M pump diodes", dict(TTP=1.2e-6)), ("typical, RS1M half as slow", dict(TTP=0.6e-6))]
print("\nWith the pumps and all loads, power left over:")
for (n, o), (w, ip, n3, h7) in zip(CASES, pool(margin, CASES)):
    h = o.get("HT", P["HT"])
    print(f"  {n:30s} HT {h:.0f} V  {w:+5.2f} W  ({w / load(h, o.get('SINK', 1)) * 100:+.0f} % of the load)   N3 {n3:.0f} V, H750 {h7:.0f} V"
          + ("" if w > 0 else "   too little"))
