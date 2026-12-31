# Tube board for the Philips D14-362 (v0.1)

**This board carries up to about 1650 V (1750 V while it starts), at currents that can kill.** Measure only with the power off and the capacitors discharged: 10 s after switch-off, and check.

The driver for a D14-362, a 14 cm (diagonal) oscilloscope tube with a rectangular flat face. It is the [D13-621GH board](../tube-board-d13-621gh/), changed only where this tube needs it: same outline, holes, high-voltage ladder, isolation, blanking and monitor. Those are explained in the [7VP1 board's README](../tube-board-7vp1/README.md); here is what differs.

**Status:** schematic, simulations and a routed PCB (no DRC errors, no open connections). `fab/` is a first export, good for a quote; the part rotations aren't checked in JLCPCB's preview. Nothing built or measured. Open points: [OPEN.md](OPEN.md).

![Schematic](tube-board-d14-362.png)

## The tube

From [Philips' data sheet](https://frank.pocnet.net/other/CRT_Heerlen/D14-362xx_D14362xx-93.pdf) (October 1983; D14-362GH, GY, GM, and /93 with a graticule inside). It gives its values at 2000 V. This board runs the tube at 1500 V, where voltages and deflection factors are taken as 0.75 times as large.

| | Sheet, 2000 V | At 1500 V | This board |
| --- | --- | --- | --- |
| g2, g4 (accelerator) to cathode | 2000 V, 2200 V at most | | 1500 V (1585 V at most) |
| g2, g4 against the mean Y plate | equal, ±4 V has no visible effect; from less than 10 kΩ | the same | ±25 V (RV6), from about 0.7 kΩ, 3 kΩ at worst |
| g5 (shield, with the screen on it) against the mean X plate | equal, ±50 V to correct the geometry | the same | ±50 V (RV3) |
| Focus g3, above the cathode | 220–370 V | 165–278 V | 133–335 V |
| Grid g1, cut-off | −22 to −65 V | −16.5 to −49 V | −37 to −61 V lit as built, −118 V dark |
| Grid, limits | −200 to 0 V, **20 V above cut-off** (averaged over 1 ms) | the same | see [Brightness](#brightness-r79-sets-the-ceiling) |
| Deflection X (x1–x2) | 19 V/cm, 21 at most | 14.25, 15.75 V/cm | ±85 V |
| Deflection Y (y1–y2) | 11.5 V/cm, 12 at most | 8.6, 9.0 V/cm | ±52 V |
| Useful scan | 100 mm (X) × 80 mm (Y) | | see [Picture size](#picture-size) |
| Spot without deflection | within 4 mm (X), 2 mm (Y) of the centre | | centring about ±9 mm (RV4, RV5) |
| Trace rotation | coil on the tube, 185 Ω, 5 mA per degree, up to 7° | | 0–35 mA (RV7, J8) |
| Heater | 6.3 V, 0.24 A; **6.0–6.6 V** | | 6.24 V (6.04–6.44 V), at cathode potential |

**Why 1500 V and not 2000 V:** the reasons are the [D13-621GH board's](../tube-board-d13-621gh/README.md#the-tube). The sheet has no data below 2000 V: brightness, focus and geometry at 1500 V have to be seen on a real tube.

## What differs from the D13-621GH board

| Block | Change | Why |
| --- | --- | --- |
| ACC (g2, g4) | A follower, Q30, behind a divider with a trimmer: R99, RV6, R100, R161. R160 (0.75 W) in its collector, D37 across its base, R162 to ground | The old fixed divider had 50 kΩ; the sheet wants less than 10 kΩ. And it sat at HT / 2, while the plates' mean can be 15 V away with tolerances: too far for ±4 V. So RV6 is this tube's astigmatism |
| g5 | The D13-621GH's astigmatism output, net G5: RV3 → Q29 → R159, C81 → J4 | The same range as the sheet's ±50 V. The screen is connected to g5, so its current (up to about 0.1 mA) comes in here: Q29 supplies it |
| Trace rotation | New: J8, RV7, Q31, R163, R164: a current sink from 15 V, D38 across the coil | A rectangular face can't be turned to straighten the picture, and the sheet allows up to 5° of tilt, plus 2° from the earth's field. A current, because the coil's resistance rises 0.4 % per K |
| Deflection | R43 2.87k (gain 34), R58 4.75k (gain 20.7), were 2.4k and 4.3k | A more sensitive tube; the same size in X and Y |
| Focus | R30 820k, R31 and R155 330k, were 510k each | A lower focus voltage |
| Brightness ceiling | R79 100k, was 82k | At most 20 V above the cut-off, where the D13-621GH allows 30 V: [Brightness](#brightness-r79-sets-the-ceiling) |
| Heater | R22 14.7k, was 15k: 6.24 V, was 6.13 V | With 15k the lowest output with tolerances is 5.94 V, below the sheet's 6.0 V |
| J4, J3 | The same nets on the same pins, other tube pins | [Connections](#connections) |
| J4, J6 | J4 a JST VH, was an XH; J6 a 2-pin JST VH, was a solder pad | One kind of wire for the whole tube, and nothing soldered to the board: [The wire](#the-wire) |

PS1 (6 W), the slow start, fast blanking, the dimming over I2C and the monitor are unchanged.

**ACC at start and switch-off.** Q30 charges C12 along with HT, with up to 22 mA; R160 takes most of the first pulse, Q30 the rest ([simulated](#simulations)). At switch-off C12 stays up longer than HT: D37 lets it empty through the divider, not backwards through Q30's base. The beam's current comes back to ACC through the ladder; the part that went to the screen is left over and flows off through R162.

## Connections

**Don't use a D13-621GH's cable:** J3's plug fits, the tube pins are different.

| Connector | Pin | Net | Tube pin (base B12-246) |
| --- | --- | --- | --- |
| **J3** JST VH, about −1375 V | 1 | G1_OUT | 3 (g1) |
| | 2 | K | 2 (k) |
| | 3 | HTR | 1 (heater) |
| | 4 | K | 14 (heater) |
| **J6** JST VH, 2-pin, about −1090 V | 1 or 2 | G3_OUT | 4 (g3, focus) |
| **J4** JST VH, 6-pin, about +40 to +210 V | 1 | PLATE_Y1 | **7 (y2)** |
| | 2 | PLATE_Y2 | **9 (y1)** |
| | 3 | ACC | 12 (g2, g4) |
| | 4 | G5 | 6 (g5) |
| | 5, 6 | PLATE_X1, PLATE_X2 | 13 (x1), 11 (x2) |
| **J8** 2.54 mm header, up to 15 V | 1, 2 | VIN15, COIL | the rotation coil's two wires |

- The sheet counts the pins **from below** (seen from the socket side). Positions 8 and 10 have no pin. **Pin 5 is connected inside the tube: leave it free.**
- Y1 and Y2 are crossed on purpose: a positive input takes PLATE_X1 and PLATE_Y1 down, so the spot moves to PLATE_X2 and PLATE_Y2. On this tube right is x2 and top is y1.
- **J6** has the focus on both pins: one wire, in either place of the plug; the other place stays empty.
- **J8** may be plugged either way: turned round, the trace turns the other way.
- J1, J2, J5 and J7 are as on the [DG7-74A board](../tube-board-74a/README.md#connections).
- Socket: Philips 55594 (solder tags) or the one from the oscilloscope the tube comes from. Keep that oscilloscope's mu-metal shield and the tube's rotation coil (its leads are at least 35 cm long).

### The wire

All 11 wires to the socket are the same: **silicone HV wire, AWG 22 (0.35 mm²), rated for 3 kV DC or more, 1.7 to 3.0 mm over the insulation**, several colours. For example Letronic's UL 3239, 10 kV, 2.79 mm, 778310 + colour. Wires of J3 and J4 are up to 1.75 kV apart, so 1 kV wire isn't enough, not even for J4 in the same bundle.

J3, J4 and J6 are all JST VH and take the same contact, SVH-21T-P1.1 (AWG 22–18, 1.7–3.0 mm). An XH contact takes 1.9 mm at most, too little for most 3 kV wire. The plugs have 4, 6 and 2 places, so they can't be mixed up unnoticed. Focus has its own plug because it is up to 335 V above the cathode, and VH is rated for 250 V.

### Measuring points

Named on the board. The ones at high voltage are holes: with the power off and everything discharged, solder in a short insulated wire end and put the clip on that. Never hold a probe on them.

| Point | Net | For |
| --- | --- | --- |
| TP5 GND | ground | the meter's black lead, the ground clip of the HV probe and of the scope |
| TP2 HT, TP6 ACC, TP8 G5 | +252 V, about +126 V each | the supplies; ACC and G5 with the tube connected, too |
| TP3 K, TP7 G1 | about −1375 V, down to −1500 V | the cathode, and the grid against it: the tube's cut-off ([below](#brightness-r79-sets-the-ceiling)) |
| TP4 G_NEG | about −1500 V | the grid rail |
| TP1 SYNC, TP9 DEFL_OK, TP10 ISO_IN | 0–5 V | the scope's trigger; the monitor and what it does to the blanking (ISO_IN low: beam on) |

Everything else is reached on J3, J4 and J6 while their plugs are off, and on the parts' own pads.

**Checklists to print,** with these and the other points on the board's picture (written by [tools/bringup.py](tools/bringup.py); their expected values are calculated, nothing is measured yet): [1, as delivered](tube-board-d14-362-bringup-1.pdf), without L1 and so without high voltage; [2, all parts but no tube](tube-board-d14-362-bringup-2.pdf), low voltage first, then L1. The second needs an HV probe, 1000:1 for a meter with a 10 MΩ input, for at least 2 kV DC: every high voltage is measured through it and to ground, 1 mV on the meter being 1 V. So a small meter will do (the VC130-1 ends at 250 V and must not touch even HT without the probe), and it never floats at the cathode's voltage.

### Picture size

±2.5 V at J2 moves the spot 60 mm from the centre on a typical tube, 54 mm (X) and 57 mm (Y) on the least sensitive one. The screen ends at 50 mm in X and 40 mm in Y: a round clock face can be 80 mm across, which is about ±1.7 V at J2, set in the firmware. More than that puts the beam on the tube's inside wall.

### Adjusting astigmatism, geometry, rotation

1. Before the tube is connected: RV6 so that ACC (TP6) is at the mean of PLATE_Y1 and PLATE_Y2, RV3 so that G5 (TP8) is at the mean of PLATE_X1 and PLATE_X2, each about 126 V, with no input signal.
2. RV7 for a level horizontal line; if it gets worse, turn J8's plug round (power off).
3. RV6 with RV2 (focus) for a round spot, RV3 for straight edges. RV3 shifts the best RV6 a little: go back and forth. RV6 also moves the cathode by the same few volts, so the picture's size stays.

### Brightness: R79 sets the ceiling

The sheet allows the grid 20 V above the cut-off, averaged over 1 ms, and never above 0 V. R79 sees to that, wherever RV1 stands. g1 with the DAC at 0 V (brightest) and RV1 at 0, from `blank_spice.py --trim`; "worst" has every tolerance the bad way:

| R79 | Typical | Worst | For a measured cut-off of |
| --- | --- | --- | --- |
| 47k | −10 V | −3.5 V | −25 V |
| 51k | −14 V | −8 V | −29 V |
| 56k | −18 V | −12 V | −33 V |
| 62k | −22 V | −16 V | −37 V |
| 75k | −29 V | −23.5 V | −44 V |
| **100k** | **−37 V** | **−32 V** | **−52 V** |
| 120k | −41 V | −36 V | −56 V |

**100k is only for measuring the tube.** It keeps the 20 V only if the cut-off follows the voltage: the sheet gives −22 to −65 V at 2000 V, which times 0.75 is −49 V, −51.5 V at the highest 1585 V, with just 0.5 V to spare. That scaling is an assumption; the sheet says nothing about 1500 V. And the tubes spread so widely that one in the middle of the range (−33 V) stays dark with 100k. So measure the cut-off in volts, then choose:

1. G1 and K (TP7 and TP3, beside J3, whose pins are under the plug) are measured one after the other, each to ground, through the HV probe: its ground clip on TP5, never on K, the meter on its 2 V range for both. G1 minus K is the grid's voltage, 1 mV for 1 V. Move the probe only with the power off and everything discharged. The meter's and the probe's errors mostly cancel; about 3 V remain.
2. Draw a slow circle with the beam never blanked, start at the dimmest setting (DAC at its highest, about −61 V) and turn the brightness up only until the circle just appears. Leave it there and read G1, then K: the difference is the cut-off. Measure ACC too: the cut-off belongs to these voltages.
3. Nothing visible up to DAC 0 V: fit 62k and start again at 2, then 47k. Each step adds at most 15 V, so a tube that was still dark stays within the 20 V, whatever its cut-off.
4. Fit the R79 whose line in the table is nearest to the measured cut-off, on the deeper side. That puts the ceiling 15 V above it. The other 5 V are for the eye (a circle appears a little above the cut-off), the meter and drift.
5. Measure once more: at DAC 0 V and RV1 at 0 the grid may be at most 15 V above the measured cut-off. Go there from the dimmest setting in small steps and read G1 and K at each: the beam's current moves K by some volts, so an older reading of K won't do. Stop if the difference gets there first; then R79 has to be larger. This also takes out the board's own tolerances, about ±6 V.

No picture at all can also mean a fault: check focus, heater and the voltages before changing R79. R79 is at the cathode's −1375 V: change it only with the power off and the capacitors discharged.

## Simulations

All of these are models. The scripts are the D13-621GH board's, with this board's values and ACC's follower, in [tools/](tools/).

**Boost and ladder** (`boost_spice.py`). Power left over at HT 252 V:

| | Left over | ACC to cathode |
| --- | --- | --- |
| Typical, 0.2 mA of cathode current | +2.9 W (+59 % of the load) | 1481 V |
| Typical, 0.5 mA, the most the sheet mentions | +2.6 W (+49 %) | 1466 V |
| Every tolerance the bad way, L1 20 % low, 0.2 mA | +1.2 W (+24 %) | 1482 V |
| The same, HT set to 264 V | +0.6 W (+11 %) | 1553 V |

Start-up (`--start`): HT reaches 245 V in 61 ms, 98 ms with every tolerance the bad way, at most 258 V; L1 peaks at 1.9 A. It is slower than the D13-621GH board (48 and 80 ms), because C12 now charges with HT instead of long after it.

**R160 and Q30 while C12 charges** (`--start`):

| | R160, peak | Over half of that for | Energy | Q30, peak |
| --- | --- | --- | --- | --- |
| Typical | 1.7 W | 14 ms | 31 mJ | 0.5 W (70 V, 7 mA) |
| Light load, boost at its strongest | 2.3 W | 15 ms | 42 mJ | 0.8 W (88 V, 9 mA) |

At first Q30 is fully on and R160 alone limits the current. A plain 1206 has no margin there: Vishay's [single-pulse curve](https://www.vishay.com/docs/20035/dcrcwe3.pdf) for the CRCW1206 gives about 2 to 2.5 W for such a pulse. So **R160 is the pulse-proof CRCW12064K70FKEAHP** (LCSC C4273930, 0.75 W), whose [curve](https://www.vishay.com/docs/20043/crcwhpe3.pdf) gives about 8 W. Don't let a plain 4.7k 1206 take its place, as R18 is. Q30 stays at half of what its [data sheet](https://www.onsemi.com/pdf/datasheet/pzta42t1-d.pdf) allows for a whole second (about 19 mA at 88 V).

**ACC's follower** (ngspice, one transistor model): 0.1 mA in or out moves ACC by 0.07 V, so about 0.7 kΩ. With the PZTA42's lowest current gain (25) it is about 3 kΩ.

**Deflection** (`xy_spice.py`). Distortion 0.02 %, lag 2.5°, the same on both axes within 0.2°. A 48 mm jump is within 0.1 mm of its place after 2.5 µs, 0.13 µs later than on the HM 412 (assumed). That is with the board's own capacitances from the finished copper (`stray.py`, `--stray`): 2.1–2.3 pF at each collector, 3.4–3.6 pF at each follower's output. With the least sensitive tube, HT at 240 V and the spot 4 mm off centre, the largest circle is still undistorted.

**Grid driver** (`blank_spice.py`). The beam comes on about 0.16 µs late and goes off within 0.04 µs. The dimmest level, −61 V, is past the highest cut-off.

**Heater** (`heater_sim.py`). PS1 gives at most 2.1 W while it warms up, then 2.0 W, of 6 W. Warm after about 10 s.

**Switch-off and hot restart** (`hv_sim.py`). The dark grid stays at least 2.4 times past the highest cut-off after switch-off and at a restart. Everything is below 60 V about 2 s after switch-off, 2.7 s with ideal capacitors.

**When a supply fails** (`faildark_sim.py`), how long a still spot stays lit with BLANK high all the time:

| Fault | Typical | Tolerances the bad way |
| --- | --- | --- |
| 15 V gone, also every normal switch-off | 0.03 ms | 0.6 ms |
| +12 V regulator dead | none | 0.4 ms |
| Boost dead, HT shorted | none | none |

At power-on with the heater still hot, g1 is above the cut-off for 2.1 ms, before the grid rail is up.

**Trace rotation** (ngspice): 36 mA through a warm coil (230 Ω) with RV7 at its end, 6.5 V left across Q31. With Q31's lowest current gain about 30 mA, 6°. D38 takes over the coil's current when Q31 stops it (RV7's wiper lifts, +12 V goes before 15 V). It doesn't help when the plug is pulled with the power on, so don't.

## PCB

![Top](tube-board-d14-362-top.png)

190 × 128 mm, 2 layers, the D13-621GH board's layout. New: ACC's follower between J4 and U11, the rotation sink beside J8 at the front edge, D38 right at the plug.

- **Clearances on the finished copper** (`gaps.py`): all as IPC-2221B asks. 8.0 mm between ground and the cathode side, where 1.58 kV needs 7.9.
- **Heat** (`heat.py`, still air): 7.6 W in all. The warmest part is Q2, 80 K above the air with 0.9 W assumed for it; the deflection transistors stay at or below 66 K, the plate loads at 60 K, 66 K with the spot held at the edge.
- **15 V for PS1** goes round the right of ACC's follower, on the back.

![Placement and drawn tracks](tube-board-d14-362-placement.png)

## The tube in a case

The [D14-362's case](../../case/d14-362/README.md): the D13-621GH's base, which this board fits with the same outline, holes and connector places, with a flat saddle for the rectangular face, a mask in front of it and holes for the rotation coil's leads through the rear saddle and the top plate to J8. It is drawn for the bare tube; the donor's shield has to be measured first.
