"""The arcade scope clock tube board for the Telefunken DG7-74A, as data: every part, its
pin -> net map and its place on the A3 sheet. hardware/tools/gen_schematic.py turns this into
tube-board-74a.kicad_sch.

Version 2 of hardware/tube-board-74a-old/: the same board with another HT boost, a UCC28C53
peak-current controller in place of the MC34063, a 120 uH L1 and US1M pump diodes (see "HT").
Everything else is that board's, and so are its simulations of the deflection (xy_spice.py)
and the grid driver (blank_spice.py).

A copy of the DG7-32 board (hardware/tube-board/), changed where the DG7-74A needs it. It
drives the DG7-74A (7.6 cm, electrostatic, post-deflection acceleration: a1 500 V, a2 1000 V
typical) from the circle generator's 2x5 display header (X, Y, BLANK, SYNC: the same signals
the scope gets). The plan is in scope-clock-design.md, "Later: the raw tube board".

What differs from the DG7-32 board:
- a2, the post-deflection anode (a side contact on the bulb, 41 mm behind the face): two
  positive pump stages on top of HT give about +750 V; two 62 V zeners in series take it down
  to about +630 V (see the limits below), filtered, on J6 (a soldered HV wire).
- Lower deflection gains: the DG7-74A needs about 1/2 of the DG7-32's plate voltage. The
  firmware's +-1 is larger than the screen, so the beam reaches all of it and the firmware
  cuts the picture at the round edge.
- Brightness over I2C: the controller sets it (a DAC at cathode potential behind an I2C
  isolator), with a trimmer as the hard maximum; see "Brightness" below.
- J3 is a JST VH (3.96 mm), J4 a JST XH (2.5 mm): the tube's two plugs can't be swapped.
- J4: the DG7-74A's plate pins (D1/D2 are X, D3/D4 are Y; see "Tube connections").
Everything else (supply, HT, cathode, heater, focus, blanking) is the DG7-32 board's.

DG7-74A datasheet (Telefunken sheets 217 and 220): heater 6.3 V / 0.3 A; Ua1 500 V, Ua2
1000 V, focus g3 50-110 V, cut-off g1 -25 to -36 V; D3D4 (Y, nearer the cathode) 7.2-8.8
V/cm, D1D2 (X) 12.5-14.5 V/cm; minimum useful screen diameter 68 mm.

Limits, from the same tube's export data sheet (Telefunken 3ARP1, JEDEC release 2539, 1959;
frank.pocnet.net/sheets/201/3/3ARP1.pdf), design-centre maximum values, against this board:
- Ua2 (post-accelerator) 2000 V                  board ~1120 V to the cathode
- Ua1 (anode) 1000 V                             ~615 V
- Ua2 / Ua1 2 max                                ~1.81 (the 2 x 62 V zeners; see below)
- Ug3 (focus) 500 V                              0-163 V
- Ug1 -250 to 0 V (positive peak 0 V)            -5 (-1 worst case) to -120 V
- Heater to cathode 180 V                        0 V (tied)
- Anode to any deflection plate, peak, 500 V     +-32 V (X), +-19 V (Y); 125 V at most
- Anode input 1 W                                ~0.07 W (beam ~100 uA at 615 V)
- g1 circuit 10 Mohm, deflection circuits 5 Mohm 1k, 51k
- Heater 6.3 V, 0.3 A +-10 %                     6.1 V
Why the zeners: every HV rail comes from the same switch node, so without them a2 = 3 HT and
K = -2 HT give Ua2 / Ua1 = 5 HT / 2.5 HT = 2.0, exactly the limit, whatever HT is. With a
fixed drop Vz (D15 + D16, 2 x 62 V) the ratio is 2 - Vz / (2.5 HT) = 1.81, below 2 for any
HT, and beam current hardly moves it (a zener is stiff, unlike a divider). Two in series, so
that one shorting (a zener's usual failure) still leaves 1.90.

Worst case of the ratio. Ua2 - 2 Ua1 = (a2 - K) - 2 (a1 - K) = a2 - HT - K (a1 = HT / 2),
so the margin below 2 is (Vz - dN + dP) / Ua1, where dN and dP are how far the negative and
positive pumps fall short of their ideal -2 HT and +3 HT. The ratio stays below 2 whenever
Vz > dN - dP.
- Vz: the BZT52C62 is 58-66 V at its test current (a few mA); D15 and D16 run at ~0.13 mA, where
  a zener of this voltage sits a few per cent lower. tools/hv_sim.py: 124 V gives 1.81, 100 V
  1.83-1.84 over the parts' tolerances, 60 V (one zener shorted, or both half their voltage)
  1.90; only both shorted gives 2.0. Not measured yet: check D15 + D16 at bring-up.
- dN - dP: each chain loses about two diode drops per stage and its load times the pumps'
  output impedance (~1/(f C) = 140 ohm per stage, at < 1 mA): a few volts. The ratio would
  reach 2 only if the negative side fell ~120 V further short than the positive side.
- D15 or D16 open: a2 = HT through 3M, ratio ~1.2.
Start, switch-off and hot restart: tools/hv_sim.py (the HV network as a transient model:
pumps, zeners, bleeders, loads; the boost a 5.2 W source, ideal diodes; no beam current).
- Start: a2 is the slowest rail (400k x 100 nF = 40 ms), so the ratio climbs to its final
  value from below. The heater is cold for the first seconds: no beam.
- Switch-off: the boost stops, and within milliseconds so does the deflection's 12 mA load
  (+12 V and the current sinks come from the same 15 V), so HT falls slowly (~0.9 s, its
  dividers). a2 can't stay up on C34: once it is above H750, the zeners conduct forward
  and a2 follows H750 down, and H750 rides on HT. The model: the ratio falls from 1.81 to
  ~1.35 within 0.7 s, also with the 12 mA left on HT (worst case) and over the parts'
  tolerances (caps +-20 %, resistors +-5 %), never above its running value.
- Beam off: blanked (no BLANK, or V5K gone: Q3 off), g1 sits at G_NEG, held ~115 V below K
  by C20. The model: K - g1 stays >= 2.5 x the worst-case cut-off (7.2 % of Ua1, scaled
  as Ua1 falls) through switch-off and restart. Between the deflection stopping and V5K
  going (VIN15 from ~13 to ~8.5 V, about 1 ms) a beam that was on rests at the centre:
  too short to mark the screen.
- Hot restart (heater still hot, off 0.05-1.5 s): as a cold start, ratio <= 1.81, beam-off
  margin >= 2.5 (BLANK comes from the controller, after the rails are up).
- To measure at the first switch-off and a quick restart: K, a1 and a2 on a scope through
  HV probes (a 10 Mohm meter on a2 pulls it down through the 400k).

At this board's voltages (a1 to cathode ~615 V) everything scales by 615 / 500 = 1.23 (the
3ARP1 sheet: focus 10-22 % and cut-off 5-7.2 % of Ua1; deflection 63.6-73.6 (D1D2) and
36-44.4 (D3D4) V per inch per kV of Ua1): focus 62-135 V, cut-off -31 to -44 V,
deflection about 16.6 V/cm (X) and 9.8 V/cm (Y). A ratio below 2 gives a little less
post-deflection acceleration: slightly more deflection and slightly less light than the
sheet's figures; the firmware calibrates the size.

THIS BOARD CARRIES UP TO ABOUT 760 V, AND 1500 V BETWEEN H750 AND N3. Treat every net below as
lethal until measured.

Power: own USB-C socket, CH224D asks a PD charger for 15 V (Rset 56k at DRV + CFG1,
datasheet 6.1; CFG2 and CFG3 stay open: tied to DRV as well, their pull-downs hold it at 0 V and
the chip asks for 9 V, measured on two tube-board-74a v0.2, 2026-12-28). 5.1k on CC1/CC2 as in WCH's reference. Polyfuse 1.1 A / 33 V, TVS SMF15A (the SMF16A had no stock at JLC, 2026-12-18; 15 V standoff, 16.7 V breakdown min, clamps at 24.4 V).
L78L12 makes +12 V for the deflection op-amps.
J5 (2-pin, 2.54 mm) is the power switch, after the fuse (VPD -> VIN15): a jumper for use
without the case; in the case, two wires to one pole of the front panel's 2-pole switch (the
other pole switches the power board's J3). The CH224D stays on VPD, so the charger keeps
its 15 V while the board is off; D2 shows VIN15.

HT, +252 V (deflection amplifiers), boost with a UCC28C53 (U3, peak-current control at a fixed
frequency) and an external 600 V MOSFET. The MC34063 it replaces spreads too much: its current
limit 250-350 mV, its oscillator 24-42 kHz, and no part around it can narrow that. The UCC28C53:
limit 0.9-1.1 V, oscillator +-5 % (at 25 C) plus RT and CT, an output that pulls the gate both ways.
Runs from VIN15 directly (30 V max; the UCC28C43 has the same pins, but only 20 V max).
- R10 18k, C7 1 nF (C0G): ~96 kHz. L1 120 uH: Wuerth 7687480121, 400 V operating
  voltage (it sees ~240 V), 2.7 A at 10 % less inductance, hand-fitted. Discontinuous mode in
  regulation, ~1.0 A peak.
- Current limit: R6-R8, 3 x 2.2R from Q2's source to GND: 1.36 A, 1.58 A with every tolerance the
  bad way, far below L1's 2.7 A.
- The sense resistor carries the pumps' charging pulses too, when Q2 turns on: R96 + C71 (220 ns)
  hide them from the current sense.
- Gate: R5 22R, both ways; R9 keeps Q2 off while U3 has no supply.
- Loop: R97 + C73, C74 between COMP and FB. A large R97, so COMP leaves its upper end fast when HT
  arrives: at most ~259 V (start-up without load; load steps 255 V), below the PZTA42s' 300 V.
- Pump diodes US1M (75 ns), not RS1M (500 ns): the slow ones pull so much charge back in every
  cycle that the pumps can take all of the boost's power (tools/boost_spice.py).
- Vout = 2.5 V x (1 + 2M / 20k) = 252 V, at most 264 V. 2 x 1M in 1206 (200 V each).
- a1 (pin 8) and the plates' centre: HT / 2 = 125.5 V (2 x 100k, also the bleeder).
Negative pumps from the MOSFET drain (a 0 -> ~255 V square wave): three stages give about
-255 (N1), -505 (N2) and -760 V (N3). 100 nF / 1 kV caps, US1M diodes (1 kV); the holding
caps are stacked (N1-GND, N2-N1, N3-N2), so each sees ~255 V.
- Cathode K = N2 through 4.7k / 100 nF: about -490 V, so anode to cathode ~615 V (DG7-32:
  500 V typical, 800 V max; a little brighter and ~20 % less deflection than at 500 V).
- Grid rail G_NEG = K - 120 V: 120 V zener from K, fed from N3 through 2 x 100k: ~0.75 mA
  (N3 - G_NEG ~150 V). The grid driver takes ~0.1 mA from it with the beam off and ~0.25 mA
  with it on, plus the grid's charge at each edge (see Blanking), so the zener keeps its
  current and the rail holds. (The DG7-32 board's 1M feed gives 150 uA against its 50k
  pull-down's 2.4 mA: there G_NEG rises to ~15 V below K whenever the beam is on.) Cost:
  ~0.6 mA more from N3, ~0.2 W more from HT (~3.7 W in all).
- Focus g3: divider GND - 2 x 1M - 1M trimmer - K: 0 to ~160 V above the cathode
  (needed: 62-135 V).
Positive pumps for a2, from the same switch node, stacked on HT: stage n has a pump cap from
SW_HT to HPn, a clamp diode from the rail below (HT, then H500) and a diode to its rail
(H500 ~ +500 V, H750 ~ +750 V). The holding caps are stacked again (H500-HT, H750-H500),
so each cap and diode sees ~255 V, and the pump caps up to ~500 V. The caps are 100 nF 1 kV
in 1812 (SMD, placed by JLCPCB), smaller than the negative pumps' discs.
- Bleeders 2 x 1M per stage (~125 uA, ~0.1 W from HT): discharge both rails with the board.
- D15 + D16, two 62 V zeners in series (BZT52C62), from H750 to A2Z: a2 ~ +630 V, Ua2 / Ua1
  ~1.81 (limit 2; one shorted: 1.90). 3 x 1M from A2Z to HT keep ~125 uA in them (and bleed
  a2); ~8 mW each.
- a2 = A2Z through 4 x 100k (arc limit ~1.6 mA, ~160 V on each 1206) into 100 nF to HT:
  4 Hz corner, so no switching ripple reaches a2 (ripple on a2 would make the picture size
  breathe). A beam current of 10 uA drops 4 V there: 0.4 % of Ua2.
- Creepage: H750 to N3 is ~1510 V, a2 to N3 ~1390 V. The DRC rules keep at least 8 mm
  between any two nets more than 1300 V apart (IPC-2221B B2 would ask 6.5-7.6 mm).

Cathode side (everything referenced to K, about -490 V): EVISUN B1509S-3WR2 isolated module
(LCSC C22388247: 15 V in, 9 V / 333 mA out, 3 W unregulated, 1500 V DC isolation for 1 min,
SIP pins 1 / 2 | 4 / 6, hand-fitted) makes V9K.
- Heater 6.1 V / 0.3 A: TPS54202H buck from V9K, 15 uH, FB 47k / 5.1k (0.596 V x 10.2).
  Heater at cathode potential (heater-cathode max 125 V).
- +5 V (V5K): HT7550 LDO for the opto and the grid driver.
- Blanking: BLANK (high = beam on, from the circle generator through its spot killer) lights
  the 6N137's LED; its output BLK_O (at K) goes low and turns on Q3 (MMBTA92). A push-pull
  driver moves the driver node DRV between the beam-on level (brightness, below) and G_NEG
  (-120 V; the DG7-74A's cut-off here: -31 to -44 V), and a complementary emitter follower
  (Q4 MMBTA42 / Q5 MMBTA92) drives the grid's capacitance from DRV. No BLANK signal (cable
  unplugged, controller off): LED off, beam off. Edges ~0.1-0.2 us at every brightness
  (tools/blank_spice.py, ngspice with NXP's transistor models):
  - Pull-up: Q3's collector Q3C swings 0 / +5 V (R26 4.7k to K). Q17 (MMBTA92, base at K)
    is a common-base current source from it into DRV: R83 33k gives the steady ~0.13 mA,
    C40 + C41 (2 x 220p) the edge, ~1.9 nC; D17 recharges them when Q3C falls. Only the
    300 V transistor bridges the ~120 V, so DRV can sit anywhere below K.
  - Clamp: DRV stops at REF + ~1.2 V (D18 BAS21 and Q15 MMBTA92, collector to G_NEG): the
    current from Q17 that DRV doesn't need goes into the rail. R86 1M keeps D18's cathode at
    REF while DRV is low (Q15's emitter-base would otherwise break down).
  - Pull-down: when BLK_O rises (beam off), C42 220p and Q18 (MMBTA92, base at K, the same
    trick) push a pulse into Q16's base (MMBTA42 from DRV to G_NEG), D19 recharges C42.
    R87 1k holds Q16 off: without it, DRV's fast rise coupled into Q16's base through its
    collector-base capacitance and turned it on. R27 + R28 2 x 1M hold DRV down after the
    pulse (also with V5K gone).
  - Why: the routed first version drove DRV through resistors only (R26 91k from Q3C, 200k
    to G_NEG): the on edge an RC of ~6 pF, the off edge waiting for Q3's storage time
    (~0.9 us, it is hard saturated): both ~1.3 us late, fading in and out over 0.6-1 us
    (3-5 mm at the end of an arc on a large circle), and the off edge depending on Q3's
    spread and temperature. Smaller resistors can't help: everything into the grid rail
    must stay below ~0.6 mA. Here the edges come from transistors that conduct only during
    the edge; arcs come on ~0.15 us late at every brightness, a 1-octant arc gets 91-98 %
    of its light, 0.25 us pulses 68-85 %.
  - The grid's own charge: each off edge moves g1's ~20 pF (tube and wire) and DRV through
    ~115 V into the rail; with the driver's own pulses ~4.6 nC per on/off pair. About 100,000
    pairs per second (3 per orbit on average) fit in the feed; more lets the rail sag: ~92 V
    with 6 per orbit (tools/boost_spice.py --step), a picture with many more (VIDEO) further.

Brightness: the controller sets it over I2C, one level for the whole picture (the per-shape
brightness stays in the firmware). It sets REF, the clamp's base, a DC level with C43 100 nF
to K (30 ms: a change fades in), not switched with the beam:
- R84 510k from V5K, R85 1M to G_NEG: the dimmest level, REF = 5 V - 125 V x 510 / 1510 =
  -37 V, the beam on at about -36 V, at the tube's cut-off (dimmest visible).
- Q14 (MMBTA92), a current source from V5K through RV1 and R79, its base at the DAC (U10,
  MCP4725 at V5K) through 1k with 100 nF: I = (4.35 V - V_DAC) / (R79 + RV1), into
  R84 || R85 = 338k. DAC at 0 V and RV1 at 0: 93 uA, +31 V: the beam on at -5 V, the
  brightest (~-1 V with the rail 5 % low, V5K 2 % high and the resistors' tolerance: g1
  stays below 0 V; Q4's base-collector junction clamps DRV at +0.6 V anyway). V_DAC >= 4.35 V
  (code ~3560 and up): no current, the dimmest level. RV1 (50k, a rheostat) lowers the
  maximum: at 50k, about -21 V. No I2C value can make it brighter than RV1 allows.
- Current into the grid rail: R85 ~0.09 mA, and with the beam on Q17's ~0.13 mA through the
  clamp: at most ~0.25 mA (the first version: 0.57 mA), so the rail feed and hv_sim.py stay
  as they are. Beam off: Q3 and Q17 off, Q16 pulsed, then R27 + R28: -120 V as before.
- Failure: DAC dead, unpowered or in power-down (VOUT at K): RV1's maximum, as with a
  trimmer alone. DAC stuck high: dimmest. Q14 shorted: REF near V5K, DRV at Q4's clamp
  (~0 V) while the beam is on, still blanked. Q15 or D18 open: the same, the brightest,
  still blanked. Q16 or Q18 open: the beam goes off slowly (R27 + R28, tens of us): smeared
  arc ends, still dark between frames. Q17 or Q3 shorted (C-E): the beam stays on at the
  set level whatever BLANK says (as a shorted Q3 did before): the spot killer can't help.
- I2C: an ISO1640DWR (SOIC-16 wide: 2121 V peak, 8 mm creepage, across the slot like the
  6N137) from J7 (the controller's J3: GND, +3V3, SDA, SCL; it has the 4.7k pull-ups on its
  side) to SDA_K / SCL_K with 4.7k to V5K. The isolator pulls side 1 down to only
  0.57-0.71 V; the Pico 2 W reads that as low. Its side 1 needs others to pull below 0.48 V
  (the Pico and a DS3231 do). MCP4725A0 at 0x60 (A0 to K): its EEPROM holds the level it
  powers up with, so without the cable or before the controller talks to it the tube comes
  up at the stored level. Code = 4096 x V_DAC / 5 V: 0 is brightest, ~3560 and up dimmest.

Deflection amplifiers (X and Y the same, gain set by one resistor): long-tailed pair of
300 V NPNs (PZTA42) with a current sink under each emitter (MMBT3904, 2.5 mA from a 3.24 V
base bias and 1k) and the gain resistor REE between the emitters. Loads 2 x 100k in
parallel (50k) from HT, so the collectors sit at 251 - 2.54 mA x 50k = 124 V, right at the
final anode: no astigmatism from a plate offset.
- Differential gain 2 x 50k / REE: X 25.6 (REE 3.9k), Y 14.7 (REE 6.8k). +-2.5 V in (the
  firmware's +-1) gives +-64 V across the X plates (16.6 V/cm: 77 mm) and +-37 V across the Y
  plates (9.8 V/cm: 75 mm). The useful screen is a 68 mm circle: the +-1 square is larger than
  it, even on a tube 8 % less sensitive than typical (71 x 69 mm), so the beam reaches every
  point of the screen. The firmware shrinks the picture to fit and cuts it at the round edge
  (SCOPE_TUBE_R about 0.9 for this tube). No trimmers.
- One OPA1678 per axis: unit A makes VB + X (sum, gain 2) for one base, unit B buffers VB
  (8 V) for the other. Collectors -> 1k -> plates (limits an arc).
- Emitter followers (MMBTA42, collector at HT) between each collector and its 1k, each with
  2 x 240k in series (480k) to GND, ~0.26 mA (issue #14). Without them the 50k loads drive
  the plates and their wires directly (~14 pF: 0.7 us), and after a jump between shapes the
  spot is still 1.9 mm off (a 15 mm jump) when the beam comes on 2 us later. With them the
  50k sees only the follower and the board: ~2 deg lag at 31.25 kHz on both axes, 0.07 deg
  apart, and jumps settle as on the HM 412 (tools/xy_spice.py). A single 1M is too weak: X's
  falling edges become slew-limited. In series, not in parallel: when the current sinks stop
  before HT (switch-off: +12 V goes with the 15 V; or +12 V failing alone) the 50k loads pull
  the collectors to HT and each emitter follows, ~250 V, past a 1206's 200 V. Two in series
  see at most ~125 V each (tools/hv_sim.py); in normal use at most ~95 V.
- PZTA42 at ~120 V x 2.5-3.2 mA = 0.3-0.4 W (SOT-223, 1.5 W); followers ~124 V x 0.26 mA.
  HT total ~13 mA, ~3.3 W.

Tube connections (the socket sits on the tube, its wires come down through the case's
grommet): J3 cathode group (JST VH: g1, k, h, h/k, g3), J4 deflection group (JST XH),
kept apart (their potentials differ by ~600 V). Different connector series, so the plugs
can't be swapped; on J3, g1 and g3 sit at the ends, with the cathode pins between them
(next-pin voltages <= ~165 V, the VH's rating is 250 V). DG7-74A Duodecal pins (verify on the socket): 1 f, 2 g1, 3 k, 4 g3, 6 D2, 7 D1,
8 a1, 9 D3, 10 D4, 12 f. D3/D4 (pins 9/10) are the Y pair, to J4 pins 1/2; D1/D2 (7/6) the
X pair, to J4 pins 4/5. Swap a pair's wires to mirror that axis. a2 is the side contact on
the bulb, on D2's side (right, seen from the front): J6, its own HV wire with a clip.
The 3ARP1 sheet lists pin 6 as D1 and 7 as D2 (the DG7-74A sheet the other way round): it
only mirrors X, so check on the tube. Positive D1 moves the beam toward pin 3 (the a2
contact's side), positive D3 toward pin 6. Pins 5 and 11 are internal: leave them free.
"""
from parts import *

TITLE = "Arcade scope clock tube board"
REV = "0.3"
PAPER = "A2"
COMMENTS = ["DG7-74A CRT: HV supplies, a2 +630 V, deflection amplifiers, blanking. UP TO 760 V",
            "Values and decisions: hardware/tube-board-74a-old/tools/design.py"]

POWER_NETS = {"GND", "+12V"}

FP_R1206 = "Resistor_SMD:R_1206_3216Metric"
FP_USBC = "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12"
FP_FUSE = "Fuse:Fuse_1812_4532Metric"
FP_SOD123F = "Diode_SMD:D_SOD-123F"
FP_SOD123 = "Diode_SMD:D_SOD-123"
FP_SMA = "Diode_SMD:D_SMA"
FP_SOD523 = "Diode_SMD:D_SOD-523"
FP_SOT23 = "Package_TO_SOT_SMD:SOT-23"
FP_SOT89 = "Package_TO_SOT_SMD:SOT-89-3"
FP_SOT223 = "Package_TO_SOT_SMD:SOT-223-3_TabPin2"
FP_DPAK = "Package_TO_SOT_SMD:TO-252-2"
FP_TSOT6 = "Package_TO_SOT_SMD:TSOT-23-6"
FP_L1 = "ScopeClock:L_Radial_D10.5mm_P5.00mm_Wuerth_WE-TI-HV_1014"
FP_L15 = "Inductor_SMD:L_APV_ANR4020"
FP_C1KV = "Capacitor_THT:C_Disc_D7.5mm_W5.0mm_P5.00mm"
FP_CP400 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
FP_OPTO = "Package_DIP:SMDIP-8_W9.53mm"
FP_IDC10 = "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical"
FP_HDR2 = "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical"
FP_JST5 = "Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical"
FP_VH5 = "Connector_JST:JST_VH_B5P-VH_1x05_P3.96mm_Vertical"     # J3 only: keyed apart from J4
FP_QFN20 = "Package_DFN_QFN:QFN-20-1EP_3x3mm_P0.4mm_EP1.65x1.65mm"
FP_C1812 = "Capacitor_SMD:C_1812_4532Metric"                  # 100 nF 1 kV for the a2 pumps
FP_HDR4 = "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical"
FP_SOIC16W = "Package_SO:SOIC-16W_7.5x10.3mm_P1.27mm"         # the I2C isolator, across the slot
FP_SOT23_6 = "Package_TO_SOT_SMD:SOT-23-6"
FP_HVWIRE = "Connector_Wire:SolderWire-1sqmm_1x01_D1.4mm_OD3.9mm"   # 3 mm HV wire, soldered in (held at the case grommet)

GROUPS = [
    ("15 V in: USB-C PD (CH224D asks for 15 V), +12 V", 4, 6, 46, 58),
    ("From the circle generator, to the tube; a2 +630 V", 4, 60, 46, 112),
    ("HT boost +251 V, final anode +125 V; negative pumps: cathode -490 V, grid rail -610 V", 48, 6, 120, 58),
    ("Cathode side (isolated, at -490 V): heater, +5 V, blanking and grid driver, focus, brightness", 48, 60, 120, 112),
    ("Deflection amplifiers (long-tailed pairs, emitter followers)", 122, 6, 180, 112),
    ("Brightness over I2C: isolator, DAC and current source at the cathode (-490 V)", 48, 116, 120, 160),
]
NOTES = [("UP TO 760 V: power off and discharge before touching", 50, 58),
         ("U9, U10, Q14 at the cathode (-490 V); only J7 and U9's side 1 at ground", 50, 158),
         ("Plates: +-32 V (X), +-19 V (Y) around the +125 V a1", 124, 110),
         ("H750 to N3: 1510 V, keep 8 mm apart", 6, 110),
         ("Beam on = BLANK high; no signal = dark", 50, 110)]

# ================================================================ 15 V in
part("J1", "Connector:USB_C_Receptacle_USB2.0_16P", "USB-C (15 V PD)", FP_USBC, 12, 26, {
    "A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS",
    "A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND", "SH": "GND",
    "A5": "CC1", "B5": "CC2", "A6": None, "B6": None, "A7": None, "B7": None,   # no data: power only
    "A8": None, "B8": None,
})
R("R1", "5.1k", 22, 44, "CC1", "GND")
R("R2", "5.1k", 26, 44, "CC2", "GND")
part("F1", "Device:Polyfuse", "1.1A 33V", FP_FUSE, 24, 10, {"1": "VBUS", "2": "VPD"}, rot=90)
part("D1", "Device:D_Zener", "SMF15A", FP_SOD123F, 30, 16, {"1": "VPD", "2": "GND"})
# power switch: a jumper, or two wires to one pole of the case's switch
part("J5", "Connector_Generic:Conn_01x02", "Power switch", FP_HDR2, 42, 10, {"1": "VPD", "2": "VIN15"})
C("C1", "22uF 25V", 34, 16, "VIN15", fp=FP_C1206)
C("C2", "100nF", 38, 16, "VIN15")
part("U1", "ScopeClock:CH224D", "CH224D", FP_QFN20, 34, 34, {
    "2": "VPD", "11": "CC1", "10": "CC2", "8": None, "9": None,
    "1": "PD_CFG", "19": "PD_CFG", "13": None, "12": None,      # CFG2, CFG3 stay open: tied to DRV, they pull it to 0 V = 9 V
    "7": "PD_VDD", "5": None, "6": "GND", "14": "GND", "15": "GND", "21": "GND",
    "3": None, "4": None, "16": None, "17": None, "18": None, "20": None,
})
C("C3", "1uF 50V", 20, 32, "VPD")
C("C4", "1uF 50V", 44, 26, "PD_VDD")
R("R3", "56k", 44, 40, "PD_CFG", "GND")                     # 15 V
part("D2", "Device:LED", "red", FP_LED, 8, 50, {"1": "LED_K", "2": "VIN15"})
R("R4", "33k", 14, 50, "LED_K", "GND")                      # ~0.4 mA: the red KT-0603R is bright
part("U2", "Regulator_Linear:L78L12_SOT89", "L78L12", FP_SOT89, 26, 52,
     {"3": "VIN15", "2": "GND", "1": "+12V"})
C("C5", "1uF 50V", 20, 54, "VIN15")
C("C6", "1uF 50V", 32, 54, "+12V")

# ================================================================ interface, tube connectors
part("J2", "Connector_Generic:Conn_02x05_Odd_Even", "From circle generator J6", FP_IDC10, 14, 72, {
    "1": "X_IN", "3": "Y_IN", "5": "BLANK_IN", "7": "SYNC_IN",
    "2": "GND", "4": "GND", "6": "GND", "8": "GND", "9": "GND", "10": None})
TP("TP1", "SYNC_IN", 21, 79)
# cathode group (all within ~130 V of each other, ~-490 V to ground)
# JST VH (3.96 mm), not XH like J4: the two plugs can't be swapped. g1 and g3 (up to ~300 V
# apart) sit at the ends, with the cathode pins between them
part("J3", "Connector_Generic:Conn_01x05", "Tube: g1, k, h, h/k, g3", FP_VH5, 14, 86,
     {"1": "G1_OUT", "2": "K", "3": "HTR", "4": "K", "5": "G3_OUT"})
# deflection group (+75 to +175 V)
part("J4", "Connector_Generic:Conn_01x05", "Tube: D3, D4, a1, D1, D2", FP_JST5, 14, 98,
     {"1": "PLATE_Y1", "2": "PLATE_Y2", "3": "ANODE", "4": "PLATE_X1", "5": "PLATE_X2"})
for i in range(4):
    part(f"H{i + 1}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3",
         8 + 5 * i, 106, {})

# ---------------------------------------------------------------- a2: positive pumps, filter
# stage n: Cp from the switch node to HPn; Da clamps HPn to the rail below when the switch is
# low; Db hands the positive peak to its rail, held by a cap to the rail below (stacked)
prev = "HT"
for n, rail in ((1, "H500"), (2, "H750")):
    x = 24 + 9 * (n - 1)
    C(f"C{29 + n}", "100nF 1kV", x, 66, "SW_HT", f"HP{n}", fp=FP_C1812)
    part(f"D{9 + 2 * n}", "Device:D", "US1M", FP_SMA, x + 4, 71, {"1": f"HP{n}", "2": prev})
    part(f"D{10 + 2 * n}", "Device:D", "US1M", FP_SMA, x + 4, 76, {"1": rail, "2": f"HP{n}"})
    C(f"C{31 + n}", "100nF 1kV", x + 4, 81, rail, prev, fp=FP_C1812)
    R(f"R{65 + 2 * n}", "1M", 41 + 4 * (n - 1), 68, rail, f"{rail}_BL", fp=FP_R1206)   # bleeders
    R(f"R{66 + 2 * n}", "1M", 41 + 4 * (n - 1), 78, f"{rail}_BL", prev, fp=FP_R1206)
    prev = rail
part("D15", "Device:D_Zener", "BZT52C62", FP_SOD123, 24, 89, {"1": "H750", "2": "A2Z_M"})   # 2 x 62 V:
part("D16", "Device:D_Zener", "BZT52C62", FP_SOD123, 24, 94, {"1": "A2Z_M", "2": "A2Z"})   # one short leaves 1.90
for i, (a, b) in enumerate((("A2Z", "A2Z_1"), ("A2Z_1", "A2Z_2"), ("A2Z_2", "HT"))):
    R(f"R{75 + i}", "1M", 32 + 4 * i, 90, a, b, fp=FP_R1206)   # zener current, a2 bleeder
for i, (a, b) in enumerate((("A2Z", "A2_1"), ("A2_1", "A2_2"), ("A2_2", "A2_3"), ("A2_3", "A2"))):
    R(f"R{71 + i}", "100k", 26 + 4 * i, 99, a, b, fp=FP_R1206)   # arc limit and filter
C("C34", "100nF 1kV", 43, 99, "A2", "HT", fp=FP_C1812)
part("J6", "Connector_Generic:Conn_01x01", "Tube: a2 (HV wire)", FP_HVWIRE, 40, 107, {"1": "A2"})

# ================================================================ HT boost
part("U3", "Regulator_Controller:UC3843_SOIC8", "UCC28C53", FP_SOIC8, 62, 20, {
    "1": "COMP", "2": "FB_HT", "3": "CS", "4": "RTCT", "5": "GND", "6": "OUT", "7": "VIN15", "8": "VREF"})
R("R10", "18k", 52, 30, "VREF", "RTCT")                    # ~96 kHz with C7
C("C7", "1nF C0G", 58, 34, "RTCT")
C("C72", "100nF", 62, 34, "VREF")
C("C8", "100nF", 66, 34, "VIN15")
C("C9", "10uF 50V", 70, 34, "VIN15", fp=FP_C1206)
R("R97", "510k", 48, 12, "COMP", "COMP_Z")                 # loop: type 2
C("C73", "10nF", 52, 12, "COMP_Z", "FB_HT")
C("C74", "220pF", 56, 12, "COMP", "FB_HT")
L("L1", "120uH 400V", 76, 12, "VIN15", "SW_HT", fp=FP_L1)
# a hole for the wire of a shield over L1, if it needs one (and a scope's ground clip)
TP("TP5", "GND", 86, 12, fp="TestPoint:TestPoint_THTPad_D2.5mm_Drill1.2mm", value="GND / shield")
R("R5", "22R", 70, 20, "OUT", "GATE")
R("R9", "10k", 74, 24, "GATE", "GND")
for i in range(3):                                          # 0.73 R: Ipk limit 1.36 A +-10 %
    R(f"R{6 + i}", "2.2R", 78 + 4 * i, 32, "SRC", "GND", fp=FP_R1206)
R("R96", "1k", 74, 30, "SRC", "CS")                        # 220 ns: hides the pumps' charging pulse at turn-on
C("C71", "220pF", 70, 28, "CS")
part("Q2", "Transistor_FET:Q_NMOS_GDS", "STD7N60M2", FP_DPAK, 84, 22, {"1": "GATE", "2": "SW_HT", "3": "SRC"})
part("D3", "Device:D", "US1M", FP_SMA, 90, 12, {"1": "HT", "2": "SW_HT"})
part("C10", "Device:C_Polarized", "4.7uF 400V", FP_CP400, 98, 16, {"1": "HT", "2": "GND"})
C("C11", "100nF 1kV", 102, 16, "HT", fp=FP_C1KV)
R("R11", "1M", 108, 10, "HT", "FB_M", fp=FP_R1206)
R("R12", "1M", 108, 16, "FB_M", "FB_HT", fp=FP_R1206)
R("R13", "20k", 108, 22, "FB_HT", "GND")
R("R14", "100k", 114, 10, "HT", "ANODE", fp=FP_R1206)
R("R15", "100k", 114, 16, "ANODE", "GND", fp=FP_R1206)
C("C12", "100nF 1kV", 116, 24, "ANODE", fp=FP_C1KV)

# ---------------------------------------------------------------- negative pumps
# stage n: Cp from the switch node to Pn; Da clamps Pn to the previous rail when the switch
# is high; Db hands the negative peak to Nn, held by Cn to ground
# The holding caps are stacked (Cockcroft-Walton): each sits between Nn and N(n-1), so it
# sees only ~255 V and only the first one touches ground.
prev = "GND"
for n in (1, 2, 3):
    x = 54 + 20 * (n - 1)
    C(f"C{12 + 2 * n - 1}", "100nF 1kV", x, 40, "SW_HT", f"P{n}", fp=FP_C1KV)
    part(f"D{3 + 2 * n - 1}", "Device:D", "US1M", FP_SMA, x + 6, 44, {"1": prev, "2": f"P{n}"})
    part(f"D{3 + 2 * n}", "Device:D", "US1M", FP_SMA, x + 6, 50, {"1": f"P{n}", "2": f"N{n}"})
    C(f"C{12 + 2 * n}", "100nF 1kV", x + 12, 50, prev, f"N{n}", fp=FP_C1KV)
    prev = f"N{n}"
R("R16", "1M", 112, 40, "N1", "N1_BL", fp=FP_R1206)          # bleeders for N1
R("R17", "1M", 112, 46, "N1_BL", "GND", fp=FP_R1206)
R("R18", "4.7k", 112, 52, "N2", "K", fp=FP_R1206)             # cathode filter
C("C19", "100nF 1kV", 116, 56, "K", fp=FP_C1KV)
part("D10", "Device:D_Zener", "BZD27C120P", FP_SOD123F, 104, 52, {"1": "K", "2": "G_NEG"})
R("R19", "100k", 98, 52, "G_NEG", "GN_M", fp=FP_R1206)      # grid rail feed, 2 x 100k: ~0.75 mA
R("R78", "100k", 98, 56, "GN_M", "N3", fp=FP_R1206)
C("C20", "100nF 1kV", 104, 46, "K", "G_NEG", fp=FP_C1KV)

# ================================================================ cathode side (at K)
part("PS1", "ScopeClock:ISO_DCDC_SIP6", "B1509S-3WR2", "ScopeClock:Converter_DCDC_EVISUN_B_S-3WR2_SIP",
     58, 68, {"1": "VIN15", "2": "GND", "6": "V9K", "4": "K"})
C("C21", "1uF 50V", 50, 74, "VIN15")
C("C22", "10uF 50V", 66, 74, "V9K", "K", fp=FP_C1206)
# heater buck, 9 V -> 6.1 V
part("U4", "Regulator_Switching:TPS54202DDC", "TPS54202H", FP_TSOT6, 80, 68,
     {"3": "V9K", "1": "K", "2": "HSW", "6": "HBST", "4": "HFB", "5": "HEN"})
R("R20", "510k", 72, 66, "V9K", "HEN")
C("C23", "100nF", 88, 64, "HBST", "HSW")
L("L2", "15uH", 92, 68, "HSW", "HTR", fp=FP_L15)
C("C24", "22uF 25V", 96, 72, "HTR", "K", fp=FP_C1206)
R("R21", "47k", 88, 74, "HTR", "HFB")
R("R22", "5.1k", 88, 78, "HFB", "K")
# +5 V at K for the opto and the grid driver
part("U5", "Regulator_Linear:XC6206PxxxMR", "HT7550", FP_SOT23, 108, 68,
     {"3": "V9K", "1": "K", "2": "V5K"})
C("C25", "1uF 50V", 102, 72, "V9K", "K")
C("C26", "1uF 50V", 114, 72, "V5K", "K")
# blanking: opto, PNP switch, push-pull driver for DRV (current source up, clamp, pulse down),
# emitter followers to the grid
R("R23", "150R", 52, 86, "BLANK_IN", "BLK_A")
part("U6", "Isolator:6N137", "6N137", FP_OPTO, 62, 92, {
    "2": "BLK_A", "3": "GND", "5": "K", "6": "BLK_O", "7": "V5K", "8": "V5K", "1": None, "4": None})
C("C27", "100nF", 70, 100, "V5K", "K")
R("R24", "1k", 72, 86, "V5K", "BLK_O")
R("R25", "2.2k", 76, 92, "BLK_O", "Q3B")
part("Q3", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 82, 92, {"1": "Q3B", "2": "V5K", "3": "Q3C"})
R("R26", "4.7k", 88, 86, "Q3C", "K")                      # Q3C to K with the beam off
# pull-up: Q17, common base, a current source from Q3C into DRV (steady through R83, the edge
# through C40 + C41); D17 recharges the caps when Q3C falls
R("R83", "33k", 92, 82, "Q3C", "PU_E")
C("C40", "220pF", 96, 82, "Q3C", "PU_E")
C("C41", "220pF", 100, 82, "Q3C", "PU_E")
part("D17", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 104, 80, {"1": "PU_E", "2": "K"})
part("Q17", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 98, 90, {"1": "K", "2": "PU_E", "3": "DRV"})
R("R27", "1M", 96, 98, "DRV", "DRV_M", fp=FP_R1206)        # 2 x 1M in series: holds DRV down
R("R28", "1M", 100, 98, "DRV_M", "G_NEG", fp=FP_R1206)
# pull-down: a pulse from BLK_O's rising edge (beam off) through C42 and Q18 (common base)
# into Q16's base; R87 keeps Q16 off while DRV rises
C("C42", "220pF", 80, 98, "BLK_O", "PD_E")
part("D19", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 84, 96, {"1": "PD_E", "2": "K"})
part("Q18", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 88, 98, {"1": "K", "2": "PD_E", "3": "PD_B"})
R("R87", "1k", 92, 102, "PD_B", "G_NEG")
part("Q16", "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 112, 104, {"1": "PD_B", "2": "G_NEG", "3": "DRV"})
part("Q4", "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 106, 88, {"1": "DRV", "2": "GRID", "3": "K"})
part("Q5", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 106, 98, {"1": "DRV", "2": "GRID", "3": "G_NEG"})
R("R29", "1k", 112, 92, "GRID", "G1_OUT")
# focus: GND - 2 x 1M - 1M trimmer - K, wiper to g3
R("R30", "1M", 52, 104, "GND", "F_M", fp=FP_R1206)
R("R31", "1M", 58, 104, "F_M", "F_TOP", fp=FP_R1206)
part("RV2", "Device:R_Potentiometer_Trim", "1M focus", FP_TRIM, 66, 106,
     {"1": "F_TOP", "2": "F_WIP", "3": "K"}, mpn="Bourns 3296W-1-105LF")
R("R32", "100k", 74, 106, "F_WIP", "G3_OUT")
for i, net in enumerate(("HT", "K", "G_NEG")):
    TP(f"TP{2 + i}", net, 84 + 5 * i, 106)

# ---------------------------------------------------------------- brightness over I2C
# J7 (like the controller's J3) -> isolator across the slot -> DAC at K -> current source into REF
part("J7", "Connector_Generic:Conn_01x04", "I2C from controller J3", FP_HDR4, 52, 124,
     {"1": "GND", "2": "VI2C", "3": "SDA", "4": "SCL"})
C("C39", "100nF", 58, 120, "VI2C", "GND")
part("U9", "ScopeClock:ISO1640DW", "ISO1640DWR", FP_SOIC16W, 70, 128, {
    "3": "VI2C", "5": "SDA", "6": "SCL", "1": "GND", "7": "GND",
    "14": "V5K", "12": "SDA_K", "11": "SCL_K", "16": "K", "9": "K",
    "2": "GND", "4": "GND", "8": "GND", "10": "K", "13": "K", "15": "K"})   # NC pins: to their side's ground
C("C38", "100nF", 82, 120, "V5K", "K")
R("R81", "4.7k", 86, 124, "V5K", "SDA_K")
R("R82", "4.7k", 90, 124, "V5K", "SCL_K")
part("U10", "Analog_DAC:MCP4725xxx-xCH", "MCP4725A0", FP_SOT23_6, 70, 146, {
    "1": "BRT_DAC", "2": "K", "3": "V5K", "4": "SDA_K", "5": "SCL_K", "6": "K"})
C("C36", "100nF", 58, 142, "V5K", "K")
C("C37", "1uF 50V", 62, 142, "V5K", "K")
R("R80", "1k", 82, 146, "BRT_DAC", "BRT_B")
C("C35", "100nF", 86, 150, "BRT_B", "K")
part("RV1", "Device:R_Potentiometer_Trim", "50k max brightness", FP_TRIM, 102, 132,
     {"1": "V5K", "2": "QS_R", "3": "QS_R"}, mpn="Bourns 3296W-1-503LF")
R("R79", "47k", 102, 138, "QS_R", "QS_E")
part("Q14", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 100, 146, {"1": "BRT_B", "2": "QS_E", "3": "REF"})
# REF: the beam-on level (the clamp's base), a DC level from V5K, G_NEG and Q14's current
R("R84", "510k", 108, 124, "V5K", "REF")
R("R85", "1M", 108, 132, "REF", "G_NEG", fp=FP_R1206)
C("C43", "100nF", 112, 128, "REF", "K")
# the clamp: DRV stops at REF + ~1.2 V, the rest of Q17's current goes into the grid rail
part("D18", "Device:D", "BAS21", "Diode_SMD:D_SOD-323", 116, 136, {"1": "CL_E", "2": "DRV"})
part("Q15", "Transistor_BJT:MMBTA92", "MMBTA92", FP_SOT23, 112, 140, {"1": "REF", "2": "CL_E", "3": "G_NEG"})
R("R86", "1M", 116, 146, "CL_E", "REF", fp=FP_R1206)       # holds CL_E at REF while DRV is low

# ================================================================ deflection amplifiers
R("R33", "5.1k", 126, 10, "+12V", "VB")                      # VB = 7.95 V
R("R34", "10k", 126, 16, "VB", "GND")
C("C28", "1uF 50V", 130, 16, "VB")
R("R35", "2.7k", 136, 10, "+12V", "VBIAS")                   # sink base bias 3.24 V
R("R36", "1k", 136, 16, "VBIAS", "GND")
C("C29", "1uF 50V", 140, 16, "VBIAS")

_r = [37]


def nr():
    _r[0] += 1
    return f"R{_r[0] - 1}"


def deflection(ax, u, qa, y, ree, fol):
    """One axis: summer + buffer (OPA1678), PZTA42 pair, two current sinks, REE, loads, and an
    emitter follower per collector (fol: its two transistors and four 240k, refs after the rest)."""
    part(u, "Amplifier_Operational:OPA1678", "OPA1678", FP_SOIC8, 128, y + 6, {
        "1": f"{ax}_S", "2": f"{ax}_FB", "3": f"{ax}_SP", "7": f"{ax}_R", "6": f"{ax}_R", "5": "VB",
        "8": "+12V", "4": "GND"}, units={2: (128, y + 16, 0), 3: (124, y + 26, 0)}, mpn="OPA1678IDR")
    C(f"C{u[1:]}0", "100nF", 128, y + 28, "+12V")
    R(nr(), "10k", 122, y + 4, f"{ax}_IN", f"{ax}_SP")       # (IN + VB) / 2, gain 2
    R(nr(), "10k", 122, y + 8, "VB", f"{ax}_SP")
    R(nr(), "10k", 134, y + 2, f"{ax}_S", f"{ax}_FB")
    R(nr(), "10k", 134, y + 10, f"{ax}_FB", "GND")
    R(nr(), "100R", 140, y + 6, f"{ax}_S", f"{ax}_B1")
    R(nr(), "100R", 140, y + 16, f"{ax}_R", f"{ax}_B2")
    q1, q2, s1, s2 = qa
    part(q1, "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 146, y + 6, {"1": f"{ax}_B1", "2": f"{ax}_C1", "3": f"{ax}_E1"})
    part(q2, "Transistor_BJT:PZTA42", "PZTA42", FP_SOT223, 146, y + 16, {"1": f"{ax}_B2", "2": f"{ax}_C2", "3": f"{ax}_E2"})
    R(nr(), ree, 150, y + 11, f"{ax}_E1", f"{ax}_E2")          # gain resistor
    part(s1, "Transistor_BJT:MMBT3904", "MMBT3904", FP_SOT23, 144, y + 26, {"1": "VBIAS", "2": f"{ax}_SE1", "3": f"{ax}_E1"})
    part(s2, "Transistor_BJT:MMBT3904", "MMBT3904", FP_SOT23, 154, y + 26, {"1": "VBIAS", "2": f"{ax}_SE2", "3": f"{ax}_E2"})
    R(nr(), "1k", 146, y + 32, f"{ax}_SE1", "GND")
    R(nr(), "1k", 156, y + 32, f"{ax}_SE2", "GND")
    for side in (1, 2):                                       # 2 x 100k in parallel = 50k
        for k in range(2):
            R(nr(), "100k", 156 + 4 * k, y + 1 + 10 * (side - 1), "HT", f"{ax}_C{side}", fp=FP_R1206)
        R(nr(), "1k", 160, y + 6 + 10 * (side - 1), f"{ax}_F{side}", f"PLATE_{ax}{side}", fp=FP_R1206)
    qf, rf = fol
    for side in (1, 2):                                       # follower, 2 x 240k in series to GND
        part(qf[side - 1], "Transistor_BJT:MMBTA42", "MMBTA42", FP_SOT23, 166, y + 2 + 10 * (side - 1),
             {"1": f"{ax}_C{side}", "2": f"{ax}_F{side}", "3": "HT"})
        R(rf[2 * (side - 1)], "240k", 170, y + 6 + 10 * (side - 1), f"{ax}_F{side}", f"{ax}_M{side}", fp=FP_R1206)
        R(rf[2 * (side - 1) + 1], "240k", 174, y + 6 + 10 * (side - 1), f"{ax}_M{side}", "GND", fp=FP_R1206)


deflection("X", "U7", ("Q6", "Q7", "Q8", "Q9"), 20, "3.9k", (("Q19", "Q20"), ("R88", "R89", "R90", "R91")))
deflection("Y", "U8", ("Q10", "Q11", "Q12", "Q13"), 64, "6.8k", (("Q21", "Q22"), ("R92", "R93", "R94", "R95")))

PWR_FLAGS = {
    "GND": (10 * G, 58 * G),
    "VIN15": (40 * G, 8 * G),
    "VPD": (30 * G, 8 * G),       # through the polyfuse
    "VBUS": (18 * G, 8 * G),
}

# ---------------------------------------------------------------- JLCPCB part numbers
# Checked against jlcsearch.tscircuit.com on 2026-12-02 (stock and basic/extended change:
# check at upload). UCC28C53DR: 1,572 at LCSC on 2026-12-22. The TWGMC HT7550 (C5279053, SOT-23: 1 GND,
# 2 VOUT, 3 VIN, as the XC6206 symbol) checked on LCSC. The brightness parts (ISO1640DWR,
# MCP4725A0, BAS21, 4.7k, 8.2k, 91k) added on 2026-12-18: the ISO1640DWR had only 90 in stock.
# The push-pull grid driver's parts (220p, 33k, 47k, 510k, 1M, MMBTA42/92, BAS21) checked on
# 2026-12-21: all basic, or 178k+ in stock.
# THT parts are hand-fitted: order numbers in the MPN.
JLC = {
    ('5.1k', FP_R0603): ('C23186', '0603WAF5101T5E'),
    ('56k', FP_R0603): ('C23206', '0603WAF5602T5E'),
    ('240k', FP_R1206): ('C137351', 'RC1206FR-07240KL'),   # the deflection followers (Yageo, 200 V); extended
    ('6.8k', FP_R0603): ('C23212', '0603WAF6801T5E'),
    ('33k', FP_R0603): ('C4216', '0603WAF3302T5E'),
    ('150R', FP_R0603): ('C22808', '0603WAF1500T5E'),
    ('1k', FP_R0603): ('C21190', '0603WAF1001T5E'),
    ('10k', FP_R0603): ('C25804', '0603WAF1002T5E'),
    ('510k', FP_R0603): ('C23192', '0603WAF5103T5E'),
    ('47k', FP_R0603): ('C25819', '0603WAF4702T5E'),
    ('2.2k', FP_R0603): ('C4190', '0603WAF2201T5E'),
    ('100k', FP_R0603): ('C25803', '0603WAF1003T5E'),
    ('2.7k', FP_R0603): ('C13167', '0603WAF2701T5E'),
    ('100R', FP_R0603): ('C22775', '0603WAF1000T5E'),
    ('3.9k', FP_R0603): ('C23018', '0603WAF3901T5E'),
    ('2.2R', FP_R1206): ('C137327', 'RC1206FR-072R2L'),
    ('18k', FP_R0603): ('C25810', '0603WAF1802T5E'),
    ('20k', FP_R0603): ('C4184', '0603WAF2002T5E'),
    ('22R', FP_R0603): ('C23345', '0603WAF220JT5E'),
    ('1M', FP_R1206): ('C17927', '1206W4F1004T5E'),
    ('100k', FP_R1206): ('C17900', '1206W4F1003T5E'),
    ('4.7k', FP_R1206): ('C17936', '1206W4F4701T5E'),
    ('1k', FP_R1206): ('C4410', '1206W4F1001T5E'),
    ('100nF', FP_C0603): ('C14663', 'CC0603KRX7R9BB104'),
    ('1uF 50V', FP_C0603): ('C15849', 'CL10A105KB8NNNC'),
    ('220pF', FP_C0603): ('C1603', 'CL10B221KB8NNNC'),
    ('1nF C0G', FP_C0603): ('C1864316', 'C0603C102J5GAC7411'),   # the oscillator's CT
    ('10nF', FP_C0603): ('C57112', '0603B103K500NT'),
    ('22uF 25V', FP_C1206): ('C12891', 'CL31A226KAHNNNE'),
    ('10uF 50V', FP_C1206): ('C13585', 'CL31A106KBHNNNE'),
    ('4.7k', FP_R0603): ('C23162', '0603WAF4701T5E'),
}
BY_REF = {
    'J1': ('C165948', 'TYPE-C-31-M-12'),
    'F1': ('C21000', 'SMD1812P110TF/33'),
    'D1': ('C707471', 'SMF15A'),
    'U1': ('C3975094', 'CH224D'),
    'D2': ('C2286', 'KT-0603R'),     # red: JLC's basic 0603 LED (the green C2986011 is extended)
    'U2': ('C69601', 'L78L12ACUTR'),
    'U3': ('C20346032', 'UCC28C53DR'),
    'Q2': ('C222089', 'STD7N60M2'),   # 2,398 at LCSC on 2026-12-22
    'L1': ('', 'Würth 7687480121, WE-TI HV, 120 uH 2.7 A 400 V radial (DigiKey 732-7687480121-ND)'),
    'D3': ('C412437', 'US1M'),
    'D10': ('C362293', 'BZD27C120P'),
    'D15': ('C2993048', 'BZT52C62'),
    'D16': ('C2993048', 'BZT52C62'),
    'PS1': ('', 'EVISUN B1509S-3WR2, 15 V -> 9 V 3 W isolated, SIP (LCSC C22388247)'),
    'U4': ('C527684', 'TPS54202HDDCR'),
    'L2': ('C6364795', 'ANR4020T150M'),
    'U5': ('C5279053', 'HT7550'),
    'U6': ('C92651', '6N137S-TA1-L'),
    'Q3': ('C20069146', 'MMBTA92'),
    'Q4': ('C20069138', 'MMBTA42'),
    **{q: ('C20069138', 'MMBTA42') for q in ('Q19', 'Q20', 'Q21', 'Q22')},   # deflection followers
    'Q5': ('C20069146', 'MMBTA92'),
    'C10': ('', 'EGS2GM4R7F12OT, 4.7 uF 400 V radial (LCSC C112470)'),
    'J2': ('', '2x5 box header 2.54 (LCSC C5665)'),
    'J3': ('', 'JST B5P-VH (3.96 mm, 5-pin)'),
    'J4': ('', 'JST B5B-XH-A (LCSC C157991)'),
    'J5': ('', '2.54 mm pin header 1x02, plus a jumper (or a 2-pin Dupont housing to the switch)'),
    'J6': ('', 'Solder pad for the a2 HV wire (the wire is on the order list)'),
    'J7': ('', '2.54 mm pin header 1x04 (a 4-wire Dupont cable from the controller\'s J3)'),
    'U9': ('C5216237', 'ISO1640DWR'),
    'U10': ('C144198', 'MCP4725A0T-E/CH'),
    'D17': ('C12742', 'LBAS21HT1G'),
    'D18': ('C12742', 'LBAS21HT1G'),
    'D19': ('C12742', 'LBAS21HT1G'),
    'Q14': ('C20069146', 'MMBTA92'),
    'Q15': ('C20069146', 'MMBTA92'),
    'Q16': ('C20069138', 'MMBTA42'),
    'Q17': ('C20069146', 'MMBTA92'),
    'Q18': ('C20069146', 'MMBTA92'),
}
for n in range(3, 15):
    BY_REF[f"D{n}"] = BY_REF.get(f"D{n}") or ('C412437', 'US1M')
BY_REF["D3"] = ('C412437', 'US1M')
for ref in ("C11", "C12", "C13", "C14", "C15", "C16", "C17", "C18", "C19", "C20"):
    BY_REF[ref] = ('', 'RDER73A104K5E1H03A, 100 nF 1 kV X7R, 5 mm (LCSC C1620052)')
for ref in ("C30", "C31", "C32", "C33", "C34"):
    BY_REF[ref] = ('C106147', 'C1812X104K102T')
for ref in ("Q6", "Q7", "Q10", "Q11"):
    BY_REF[ref] = ('C82085', 'PZTA42T1G')
for ref in ("Q8", "Q9", "Q12", "Q13"):
    BY_REF[ref] = ('C20526', 'MMBT3904')
for ref in ("U7", "U8"):
    BY_REF[ref] = ('C192421', 'OPA1678IDR')
finish(jlc=JLC, by_ref=BY_REF)

# order list only (not in the schematic): L1's text with its approved alternative. The Fastron has the
# same 5 mm pitch; 1.45 A saturation, simulated with boost_spice.py --set ISAT=1.45 DCR=0.29
ORDER_NOTES = {
    "L1": BY_REF["L1"][1] + ". Approved alternative: Fastron 07HVP-121K-51, 120 uH 1.45 A 400 V, "
          "same 5 mm pitch (Reichelt)",
}
# ---------------------------------------------------------------- order list (tools/order_list.py)
ORDER_EXTRAS = [
    (1, "CRT Telefunken DG7-74A", "new old stock", "The display"),
    (1, "Duodecal (B12A) 12-pin tube socket with solder lugs", "", "On the tube's base"),
    (1, "JST XH housing, 5-pin", "JST XHP-5", "Socket wires to J4 (deflection)"),
    (5, "JST XH crimp contact", "JST SXH-001T-P0.6", "Socket wires to J4"),
    (1, "JST VH housing, 5-pin", "JST VHR-5N", "Socket wires to J3 (cathode group)"),
    (5, "JST VH crimp contact", "JST SVH-21T-P1.1", "Socket wires to J3"),
    ("10 × ~25 cm", "HV wire, stranded, silicone or PTFE, rated ≥ 1 kV, several colours", "",
     "Socket to J3/J4: up to ~600 V between the groups"),
    ("~40 cm", "HV wire, silicone, 3 mm OD, rated ≥ 3 kV DC", "", "a2: J6 to the bulb's side contact, outside along the tube"),
    (1, "Anode clip with rubber boot for the bulb's side contact (a2)", "", "Fits the DG7-74A's contact; check before ordering"),
    (2, "Cable tie, small", "", "a2 lead at the rear saddle"),
    (1, "USB-C cable", "", "15 V in, from the charger's second port"),
    (1, "Dupont cable, 4 wires, female-female, ~30 cm", "", "I2C: controller J3 to J7 (brightness)"),
]
