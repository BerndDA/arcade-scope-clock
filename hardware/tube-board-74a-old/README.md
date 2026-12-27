# Tube board for the DG7-74A, first version (v0.1)

**Replaced by [../tube-board-74a/](../tube-board-74a/): don't order this one.** U1 gets only 9 V from the charger here (CFG2 and CFG3 tied to DRV, [fixed there](../tube-board-74a/README.md)). Its HT boost (MC34063) has too little margin, and with the slow RS1M pump diodes it may not reach 251 V at all; the figures in "The HT boost in ngspice" below leave out the pumps' losses. The new board takes its other circuits and its track layout from here, so this folder stays. The board's silkscreen and Gerbers still say tube-board-74a v0.1.

**This board carries up to about 760 V, and about 1500 V between its positive and negative rails.** Measure only with the power off and the capacitors discharged.

The driver for the Telefunken DG7-74A (3", post-deflection acceleration), next to the DG7-32 board in [../tube-board/](../tube-board/), which stays unchanged. It is a copy of that board with the changes the DG7-74A needs. Like that board, it reads the 2×5 interface (X, Y, BLANK, SYNC) from the circle generator's J6. The case for it is the DG7-74A variant in [../../case/](../../case/).

**Status:** routed again with emitter followers in the deflection amplifiers ([#14](https://github.com/BerndDA/arcade-scope-clock/issues/14), see "The deflection amplifiers in ngspice"): 2 layers, still 158 × 88 mm with the mounting holes and J1 where they were, DRC clean with refilled pours and matching the schematic (silkscreen warnings only, as before). Fab files are in [fab/](fab/): JLCPCB places 184 parts, and the rest is in [fab/tube-board-74a-old-order.md](fab/tube-board-74a-old-order.md). Before that: routed again with the push-pull grid driver ([#11](https://github.com/BerndDA/arcade-scope-clock/issues/11), see "The grid driver" below) and brightness over I2C (isolator, DAC and current source), after an earlier review (new grid-rail feed, J3 a JST VH, IPC-2221B B2 clearance rules for every pair of high-voltage nets, 8 mm above 1300 V, a2 through two 62 V zeners): 2 layers, still 158 × 88 mm with the mounting holes and J1 where they were, DRC clean with refilled pours and matching the schematic (silkscreen warnings only, at the board edge, the slot, U10 and the grid driver's labels). Before ordering, see "Before ordering" below. Not built yet.

The circuit as data, with every value and the reason for it: [tools/design.py](tools/design.py). Placement, the HV areas and the isolation slot: [tools/placement.py](tools/placement.py).

![The board, top](tube-board-74a-old-top.png)

## Layout

The DG7-32 board's layout with a 30 mm wide band added for a2, between the HT boost and the negative pumps:

- **Top:** the two positive pump stages (H500, H750) and their bleeders.
- **Bottom:** the a2 output: the two zeners, the 4 × 100k, the filter capacitor and J6, the pad for the HV wire.
- **No ground pour** in the band.
- **The strip:** 6 mm without copper between the band and the negative pumps (the nearest pair across it, H750 to N1, is 1005 V apart: IPC asks 5.0 mm). SW_HT, the switch node that drives both pump blocks, crosses the strip on a track drawn in `placement.py`.

**Clearances.** `placement.py` lists every high-voltage net with its voltage to ground and writes a DRC rule for every pair of nets: the IPC-2221B spacing for external, uncoated conductors (B2). For example, 1.25 mm up to 300 V, 2.5 mm up to 500 V, 3.8 mm at 760 V and 5.1 mm at 1020 V. Nets more than 1300 V apart (H750 and a2 against N3 and P3) get at least 8 mm, more than IPC's 6.5–7.6 mm; on the board they are more than 40 mm apart. The switch node and the pump nodes ride on the same square wave, so they're compared at the same instant. Only pads within one part rated for the voltage (the HV capacitors, diodes, transistors, resistor chains, connectors and the isolated module) are exempt from each other. The GND and K pours keep the same spacing.

![Placement and connections](tube-board-74a-old-placement.png)

## What differs from the DG7-32 board

| Block | Change | Why |
| --- | --- | --- |
| a2 (post-deflection anode) | Two positive pump stages on HT (about +750 V), then two 62 V zeners in series, 4 × 100k and 100 nF: about +630 V on J6, a soldered HV wire to the bulb's side contact | The zeners keep a2 / a1 at about 1.81; the limit is 2. Two in series, so one shorting still leaves 1.90 The filter keeps switching ripple off a2, so the picture size doesn't breathe |
| Deflection | Gain resistors 3.9k (X) and 6.8k (Y): gains 25.6 and 14.7 | The firmware's ±1 (±2.5 V) becomes about 77 × 75 mm, larger than the 68 mm screen, so the beam can reach all of it. The firmware shrinks the picture to fit and cuts it at the round edge |
| Brightness | Set by the controller over I2C: isolator, DAC and current source at the cathode, a 50k trimmer as the maximum; grid −36 V (dimmest) to −5 V (brightest) | Cut-off is −31 to −44 V here; g1 must never go above 0 V. See "Brightness over I2C" below |
| Grid driver | Push-pull: a switched current source up, a clamp at the brightness level, a pulsed transistor down | Edges of ~0.1–0.2 µs at every brightness, instead of ~1.3 µs late and fading over 0.6–1 µs. See "The grid driver" below |
| Grid rail | Fed from N3 through 2 × 100k (~0.75 mA) instead of 1M | The DG7-32 board's 1M gives 150 µA, but its 50k pull-down draws 2.4 mA while the beam is on, so the rail rises to ~15 V below the cathode and doesn't blank. Here the grid driver takes at most ~0.25 mA, plus the grid's charge at each edge |
| Tube wiring | J3 (JST VH, 3.96 mm): g1, k, h, h/k, g3; J4 (JST XH, 2.5 mm): D3, D4 (Y), a1, D1, D2 (X); J6: a2 | Different connector series, so the plugs can't be swapped. On J3, g1 and g3 sit at the ends, with the cathode pins between them. DG7-74A pins: 1 f, 2 g1, 3 k, 4 g3, 6/7 D1/D2, 8 a1, 9/10 D3/D4, 12 f |

Why the deflection gain is that high: the firmware draws from −1 to +1, and the gain decides how many millimetres that becomes. The firmware can shrink the picture but not enlarge it, so ±1 has to cover the whole screen, even on a less sensitive tube. In option C (the controller's default build; `make build TUBE=DG7-32` for the DG7-32), the firmware scales the picture by 0.679 in X and 0.697 in Y before the DACs, so the faces fill the 68 mm screen as they fill the DG7-32's, and the round edge lands at 0.88 of the outputs ([firmware/common/scope](../../firmware/common/scope/README.md)). The simulator shows it: the DG7-74A tube in [index.html](../../simulator/index.html) and in `pico.html`.

![From firmware coordinates to the screen: three choices of deflection gain](deflection-gain.png)

Everything else (power in, HT +251 V, cathode −490 V, heater, focus) is the DG7-32 board's, except the HT boost's gate drive and values (see "The HT boost in ngspice"). The DG7-32 board has the same grid-rail fault and the same boost, and needs both fixed before it's built.

## Brightness over I2C

The controller sets the overall brightness, one level for the whole picture, for example from a menu setting or later from a light sensor at night. The brightness of single shapes stays in the firmware. The trimmer RV1 sets the maximum: no I2C value, firmware bug or failed part makes the beam brighter than RV1 allows.

- **I2C across the slot:** J7 (1 GND, 2 +3V3, 3 SDA, 4 SCL, the pin order of the controller's J3) and a 4-wire Dupont cable from the controller's J3. U9, an ISO1640DWR (SOIC-16 wide: 2121 V peak, 8 mm creepage), sits across the isolation slot between the 6N137 and PS1. On the cathode side: 4.7k pull-ups to V5K, and U10, an MCP4725 DAC at address 0x60. Its EEPROM holds the level it powers up with, so the tube comes up at the stored brightness, with or without the cable.
- **The level:** the DAC sets REF, a DC level that doesn't switch with the beam (C43, 100 nF). The grid driver's clamp stops the grid there while the beam is on. R84 510k and R85 1M give the dimmest level, about the cut-off. Q14, a current source run by the DAC (RV1 50k, R79 47k), lifts it: grid −36 V (DAC code ~3560 and up) to −5 V (code 0, RV1 at 0). RV1 at 50k caps it at about −21 V. With the grid rail 5 % low, V5K 2 % high and the resistor tolerances, the brightest is about −1 V, so g1 stays below 0 V.
- **Grid rail:** R85 takes ~0.09 mA, and the clamp up to ~0.13 mA while the beam is on: at most ~0.25 mA, less than the first version's 0.57 mA. The rail feed and [tools/hv_sim.py](tools/hv_sim.py) stay as they are. Beam off is −120 V as before.
- **Faults:** DAC dead or unpowered: RV1's maximum, as with a trimmer alone. DAC stuck high: the dimmest level. No cable: the stored level.
- **Bring-up:** RV1 to the middle, DAC code 3560 (dimmest) from the controller, then step it down. With the DAC at 0, set RV1 for the brightest picture you want.

Values and reasons: the "Brightness" paragraph in [tools/design.py](tools/design.py). The plan this came from: [../tube-board/i2c-brightness.md](../tube-board/i2c-brightness.md).

## The grid driver

BLANK reaches the cathode side through the 6N137 (U6); Q3 switches with it. The driver node DRV feeds the emitter followers Q4 / Q5, which drive the grid. DRV has to swing ~115 V, from the grid rail (−120 V) to the brightness level, and everything flowing into the grid rail has to stay below ~0.6 mA. With resistors alone (the first version: R26 91k and 200k), the beam came on ~1.3 µs late and faded in and out over 0.6–1 µs: 3–5 mm at the end of an arc on a large circle. The off edge also waited for Q3's storage time, which varies between parts and with temperature. Now transistors pull DRV, each only during its edge ([issue #11](https://github.com/BerndDA/arcade-scope-clock/issues/11)):

- **Up:** Q17, with its base at K, is a current source from Q3's collector into DRV: R83 for the steady current, C40 + C41 for the edge. Only the 300 V transistor bridges the ~120 V.
- **At the level:** D18 and Q15 clamp DRV at the brightness level REF. The rest of Q17's current goes into the grid rail. R86 holds D18's cathode at REF while the beam is off.
- **Down:** when the 6N137's output rises (beam off), C42 and Q18 (the same trick) give Q16 a pulse, and Q16 pulls DRV to the grid rail. R87 keeps Q16 off while DRV rises. R27 + R28 (2 × 1M) hold DRV down afterwards, and also when V5K is gone.

In ngspice with NXP's transistor models ([tools/blank_spice.py](tools/blank_spice.py), `--old` for the first version):

| | First version | Push-pull |
| --- | --- | --- |
| Beam at 50 % after BLANK rises | 1.0–1.5 µs | 0.2 µs |
| Beam below 50 % / 5 % after BLANK falls | 1.4 / 1.7 µs | 0.1 / 0.1 µs |
| Changes with the brightness | yes | no (+0.15 µs at every level) |
| Light of a 0.25 µs pulse | — | 68–85 % |
| Into the grid rail, beam on / off | 0.57 / 0 mA | 0.25 / 0.1 mA |

The `@cal` PHASE takes up the 0.15 µs. **The grid's own charge:** every off edge moves g1's capacitance (~20 pF, tube and wire) through ~115 V into the grid rail, ~3 nC, in both versions. About 200,000 on/off pairs per second (6 per orbit on average) fit in the rail's ~0.6 mA. A picture with many more, such as a busy VIDEO frame, lets the rail sag, and the beam-off level comes up toward the cut-off. Keep the g1 wire short.

## The deflection amplifiers in ngspice

[tools/xy_spice.py](tools/xy_spice.py) simulates both axes as `design.py` has them. It uses NXP's model for the PZTA42 (the MMBTA42, the same die) and the plate capacitances from the 3ARP1 sheet: D1–D2 2.0 pF and D3–D4 1.8 pF; each plate to all other electrodes 5.7, 5.7, 4.6 and 3.8 pF. Each socket wire adds an assumed 4 pF (`--wire`), and each collector 2 pF of board. Two tests: the largest circle, and jumps at the position DAC's slew (1.1 V/µs at J6), when the beam comes on after SETTLE.

**The circle is fine.** X lags 8.2°, Y 7.2° (the Y plates have less capacitance); the distortion is 0.02 %. The 1° between the axes would make a circle 1.7 % flat at 45°: the circle generator's filter trimmers take that up. The common lag moves the blanking about 1.4 PHASE steps later than on the HM 412; `@cal` sets it.

**Jumps are slow.** 50k into about 14 pF is a 0.7 µs time constant. On the HM 412 (assumed: one pole at 1 MHz), SETTLE 2 µs was enough. On this board, the spot is still this far (mm) from where it is going when the beam comes on:

| Jump at J6 (on X) | SETTLE 2 µs | 3 µs | 4 µs | Within 0.1 mm after | HM 412 (assumed) |
| --- | --- | --- | --- | --- | --- |
| 0.1 V (1.5 mm) | 0.10 | 0.03 | 0.01 | 2.0 µs | 0.5 µs |
| 0.5 V (7.5 mm) | 0.66 | 0.16 | 0.04 | 3.4 µs | 0.9 µs |
| 1 V (15 mm) | 1.92 | 0.47 | 0.12 | 4.1 µs | 1.4 µs |
| 2 V (30 mm) | 8.8 | 2.2 | 0.54 | 5.2 µs | 2.3 µs |

So, after every jump, each letter and shape would begin with a hook. With 8 pF wires it is worse (1 V: 3.0 mm at 2 µs). A longer SETTLE costs drawing time on every shape, and SETTLE ends at 4 µs.

**Emitter followers fix it** (`--follower 480k`), now in `design.py`: Q19–Q22, MMBTA42s between each collector and its 1k, each with two 240k in series from its emitter to GND (R88–R95). The 50k loads then see only the follower and the board. Jumps settle as fast as on the HM 412 (1 V: 1.2 µs to 0.1 mm), and the lag falls to 2° on both axes, 0.07° apart. The gain and the collectors' 127 V stay as they are. The cost is +1.0 mA on HT (+0.25 W), one new JLC extended part (240k 1206, Yageo RC1206FR-07240KL, C137351) and cents for the parts. Why in series: when the current sinks stop before HT has gone (every switch-off, as +12 V goes with the 15 V; or +12 V failing alone) the 50k loads pull the collectors to HT and each emitter follows to ~250 V. Two resistors in parallel would each see all of it, past a 1206's 200 V; in series each sees ~125 V (see "Start, switch-off, hot restart"). A single 1M is too weak: X's falling edges become slew-limited (2 V: 2.4 mm at 2 µs); 2 × 100k in series (200k, no new part) works too but takes 1.5 mA more from HT. On the board each follower sits under its loads, where the 1k used to be, so the 50k collector node stays short. Its collector faces the loads' HT pads, its base the PZTA42's collector tab; those short links are drawn in `placement.py`, as are the HT feeds to a B.Cu trunk per axis along the followers. The 1k and the 240k lie in one column per axis: X's between the loads and J4, Y's below J4. The upper follower's two 240k sit side by side above its 1k, the outer one turned round (the middles linked on the right, its GND pad 3 mm from the output pad below); the lower follower's outer 240k stands upright right of the column, by the inner one's middle pad, because below the column its GND pad would come within 0.8 mm of the follower's output track. To make room, J4 moved 3.5 mm right and is turned round (the Y pins now face the Y band); the plug is keyed, so the socket wires don't change. Where a plate pad meets a GND pad, the rows are 3 mm apart (up to 190 V in use, ~250 V with the sinks off: 1.25 mm either way). The clearance rules take the deflection nets up to 250 V against everything else (+0.3 mm to the cathode side and the negative pumps), and at most 130 V apart among themselves, since they rise together. The plate tracks into J4 are drawn too (the router took two of them 1.06 mm past a GND pad), and so is each PZTA42's collector pin straight under its body to the tab. The board was routed with 2 × 1M in parallel and a single 330k before; Freerouting joins a track to a pad only at its exact centre (see `customize` in [the hardware README](../README.md)). Lower loads also help, but they cost much more HT current: RL 25k (with RS and REE halved) about doubles the deflection's 10 mA, past the boost.

## The HT boost in ngspice

[tools/boost_spice.py](tools/boost_spice.py) compares the most power the MC34063 boost can deliver, with Q2's switching losses, with the ~3.7 W the board takes from HT (4.1 W with HT set at its highest, 264 V, and the current sinks 5 % high). The first version had two faults:

- **Q2 didn't switch off.** The MC34063's output only pulls the gate up, so Q1 has to switch Q2 off. With 22 Ω between Q1's base and emitter, the 13 mA through R9 gave only 0.3 V there, and Q1 needs 0.65 V. Q2 stayed half on for over 1 µs in every cycle and turned most of the power into heat. Now a diode, D20 (1N4148WT), sits in place of the 22 Ω, and R9 is 2.2k (1k would take ~0.14 W, too much for an 0603).
- **Too little power,** even with a clean switch-off. Now C7 is 820 pF, Q2 an STD7N60M2 (0.86 Ω), and R6–R8 are 0.91 Ω (Rsc 0.30 Ω).

| | Power, lowest | Margin |
| --- | --- | --- |
| Typical | 5.2 W | +41 % |
| Current limit at its lowest (250 mV) | 4.2 W | +14 % |
| HT set at 264 V, sinks 5 % high | 5.2 W | +27 % |
| The same, current limit at its lowest | 4.2 W | +3 % |
| Every tolerance the bad way, HT 251 V | 3.1 W | −17 % |
| Every tolerance the bad way, HT 264 V | 3.1 W | −25 % |

With every tolerance the bad way (current limit 250 mV, L1 20 % low, a slow oscillator) the power isn't enough, and HT sinks to ~220 V, which changes the picture's size and brightness. That all of them meet on one board is unlikely. Parts with tighter tolerances hardly help, because most of the spread is the MC34063's own (current limit 250–350 mV, oscillator 24–42 kHz): C7 as C0G 5 % gains 2 %, an exact Rsc 3 %, L1 at ±10 % 4 %. So the board is measured and Rsc adjusted if needed, see below.

**L1's peak current** goes above its 1.19 A rating with the tolerances the bad way. The current limit acts late, by a time the data sheet doesn't give; TI's shortest on-time, 2.3 µs, is taken as the most it can be:

| | L1 peak |
| --- | --- |
| Typical, no delay | 1.0 A |
| Typical, 2.3 µs delay | 1.2 A |
| Limit at its highest (350 mV), with the delay | 1.35 A |
| And L1 20 % low | 1.4 A |
| And on-time 10 % long, Rsc 2 % low, 15.75 V in | 1.5 A |
| And L1 hot (saturation current 20 % lower, assumed) | 1.55 A |

The 1.19 A is where L1's inductance is 30 % down, not a cliff, and the oscillator ends every on-time, so the current can't run away; Q2 takes 5 A. How L1 behaves beyond 1.19 A is assumed, though: with a much sharper knee the hot case reaches ~2 A. A larger Rsc would lower the peak but leave too little power; a smaller one (0.82 Ω each) puts the typical peak with the delay at 1.3 A. R6–R8 are Yageo's ±200 ppm/°C type, because UNI-ROYAL's drifts up to 800 ppm/°C. Q2 takes 0.4 W, up to ~0.7 W.

This is a model: the MC34063's on and off times are read from TI's data sheet, and how fast its output lets go is assumed (0.2–0.5 µs). **To measure at the first power-on,** before the tube is connected: HT steady at 251 V with the deflection running, Q2's gate falling in well under 0.5 µs, L1's current (the voltage across R6–R8 ÷ 0.30 Ω) at ~1.0–1.2 A with a straight ramp that doesn't bend up at its end, Q2 and L1 only warm. **If HT sinks below 251 V under the full deflection load,** solder a 2.7 Ω 1206 on top of one of R6–R8: Rsc is then 0.27 Ω, as with 3 × 0.82 Ω, and L1's peak ~0.1 A higher.

## The tube's limits

From Telefunken's export data sheet for the same tube, the [3ARP1](https://frank.pocnet.net/sheets/201/3/3ARP1.pdf) (1959). These are design-centre maximum values:

| Limit | Max | This board |
| --- | --- | --- |
| a2 to cathode | 2000 V | about 1120 V |
| a1 to cathode | 1000 V | about 615 V |
| a2 / a1 | 2 | about 1.81 (up to 1.84 with the parts' spread; 1.90 with one zener shorted; see below) |
| Focus g3 | 500 V | 0 to 163 V |
| Grid g1 | −250 to 0 V | −5 V (−1 V worst case) to −120 V |
| Heater to cathode | 180 V | 0 V (tied) |
| a1 to any deflection plate | 500 V | ±32 V (X), ±19 V (Y) |
| Heater | 6.3 V, 0.3 A | 6.1 V |

`design.py` explains each value.

**a2 / a1, worst case.** The margin below 2 is (V<sub>Z</sub> − ΔN + ΔP) / U<sub>a1</sub>. V<sub>Z</sub> is the drop across D15 + D16 (2 × 62 V). ΔN and ΔP are how far the negative and positive pumps fall short of their ideal voltages, a few volts each. The zeners run at ~0.13 mA, below their test current, so they drop a little less than 124 V: 100 V still gives 1.83–1.84, 60 V (one of them shorted) 1.90. Only both shorted give 2.0.

**Start, switch-off, hot restart.** [tools/hv_sim.py](tools/hv_sim.py) models the HV network over time (pumps, zeners, bleeders, loads; no beam current) and reports the highest a2 / a1 and how far the blanked grid sits beyond the worst-case cut-off (7.2 % of U<sub>a1</sub>):

| Case | Highest a2 / a1 | Beam-off margin |
| --- | --- | --- |
| Cold start | 1.81 | 2.5× |
| Switch-off | 1.80, then falling to ~1.35 within 0.6 s | 2.5× |
| Switch-off, 12 mA deflection load left on HT (worst case) | 1.80 | 2.5× |
| Hot restart after 0.05–1.5 s off | 1.81 | 2.5× |
| Parts' spread (caps ±20 %, resistors ±5 %, 8 sets) | 1.84 | 2.5× |

At switch-off the deflection's current sinks stop with the 15 V, and the emitter followers then load HT (each emitter at HT − 0.7 V into its 480k): HT is down to half in ~0.35 s. Their emitter resistors are two 240k in series, so each sees at most ~125 V then (`hv_sim.py` prints it), also for good if +12 V fails alone while HT runs on; in use at most 95 V. In parallel, each 1206 would see the full ~250 V, past its 200 V.

At switch-off a2 can't stay up on C34: once it is above H750, the zeners conduct forward and a2 follows H750 down with HT. The deflection stops about 1 ms before the grid driver loses its supply, so a beam that was on rests at the centre for that moment, too short to mark the screen. All of this is a model: check it at the first switch-off and a quick restart (K, a1 and a2 on a scope through HV probes).

## Before ordering and building

The open steps (a review of the high-voltage layout by someone else, U9's stock, the measurements at the first power-on) are in [#9](https://github.com/BerndDA/arcade-scope-clock/issues/9).

- The 3ARP1 sheet has pin 6 = D1 and 7 = D2; the DG7-74A sheet has them the other way round. This only mirrors X: check it on the tube, and swap the X pair's wires if needed.
- The DRC rules check every pair of HV nets, the 8 mm between the +750 V and −760 V sides included (see Clearances).
- From the socket to J3 and J4, use HV wire rated for at least 1 kV. For a2, use 3 mm silicone wire rated for 3 kV or more.
