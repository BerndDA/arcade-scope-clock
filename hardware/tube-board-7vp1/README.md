# Tube board for the RCA 7VP1 (v0.1)

**This board carries up to about 1650 V (1750 V while it starts), at currents that can kill.** Measure only with the power off and the capacitors discharged: 10 s after switch-off, and check.

The driver for a 7-inch 7VP1 (or 7VP31), for a future version of the clock. It starts from [../tube-board-74a/](../tube-board-74a/) and takes the same signals from the circle generator and the same I2C from the controller.

**Status:** schematic, simulations and a first PCB layout (fully routed, the DRC reports no errors and no open connections). No fab files, no case, nothing built or measured. Open points: [OPEN.md](OPEN.md).

![Schematic](tube-board-7vp1.png)

## The tube

From [RCA's data sheet](https://frank.pocnet.net/sheets/049/7/7VP1.pdf) (1952), at 1500 V between cathode and ultor. The ultor is g2, g4 and the collector, all on one pin.

| | 7VP1 | This board |
| --- | --- | --- |
| Ultor to cathode | 1000–4000 V | 1500 V (1585 V at most) |
| Focus g3, above the cathode | 400–600 V, −15 to +10 µA | 380–630 V |
| Grid g1 | cut-off at most −42 V; limits −200 and 0 V | −6 to −41 V lit, −118 V dark |
| Deflection, DJ1–DJ2 (X) | 47–62 V/inch | ±200 V |
| Deflection, DJ3–DJ4 (Y) | 38–51 V/inch | ±161 V |
| Spot without deflection | within 10 mm of the centre | centring ±11 mm (RV4, RV5) |
| Ultor to any plate | 750 V at most | about 240 V |
| Heater | 6.3 V, 0.6 A | 6.1 V, at cathode potential |

## What differs from the DG7-74A board

| Block | Change | Why |
| --- | --- | --- |
| High voltage | A ladder of seven 252 V stages, its foot on the ultor (+126 V) instead of GND. Stage 6 is the cathode, about −1375 V, stage 7 feeds the grid rail. The a2 supply is gone | Counted from GND, no stage lands on −1375 V; from the ultor, six give 1500 V. Every capacitor and diode sees only 252 V |
| Boost | R6–R8 3 × 1.8 Ω (limit 1.7 A) | More load: 4.5 W in place of 3.7 W |
| Input fuse F1 | 1.5 A (Littelfuse 1812L150/24) instead of 1.1 A | The board takes about 0.85 A at 15 V (estimated). A 1.1 A fuse of that series holds 0.83 A at 50 °C and 0.73 A at 60 °C, this one 1.08 and 0.95 A. It trips at 3 A |
| Ultor | A divider with RV3, 76–176 V | Astigmatism. The beam current returns through the ladder, so the divider carries almost none of it, and the accelerating voltage stays the same when RV3 turns |
| Deflection | Gains 80 (X) and 64 (Y); followers on 0.95 mA current sinks (Q24–Q27) instead of 480k | Three times the swing. With a resistor, a plate that is already low falls too slowly |
| Plate loads | Two strings of four 24.9 kΩ (1206) per plate, 49.8 kΩ, instead of 2 × 100 kΩ | A plate held low puts up to ~236 V and 1.1 W on its load. That is 59 V and 0.14 W per resistor, of 200 V and 0.25 W; the two 100 kΩ would each see all of the voltage and ~0.55 W |
| Focus | Trimmer between stages 3 and 5 | 400–600 V above the cathode, from a source of ~0.5 MΩ: g3's own current moves it by ~7 V at most |
| Heater | Murata MGJ6D121505SC (6 W), its outputs in series for 20 V; an AP63200 buck; a slow start (Q23) | Twice the current, three times the voltage across the isolation. Cold, the heater would ask for ~29 W |
| Blanking | ISO7710 isolator in place of the 6N137, behind an inverter (U11) | The 6N137 isn't rated for this voltage. The ISO7710's output goes high (dark) when its input side has no power, so the signal is inverted. U11 also takes the monitor's signal: no deflection, no beam |
| Brightness | R84 620k | The dimmest level reaches this tube's cut-off |
| Tube wiring | J3 (4-pin JST VH) g1, k, h, h; J4 (JST XH) plates and ultor; J6, a soldered HV wire, g3 | g3 is up to 630 V above its neighbours, too much for the VH |

HT stays at 252 V: it is enough for the full screen, and the PZTA42 (300 V) can stay.

## Connections

| Connector | Pin | Net | Socket pin (B12-37) |
| --- | --- | --- | --- |
| **J3** JST VH, about −1375 V | 1 | G1_OUT | 3 (g1) |
| | 2 | K | 2 (k) |
| | 3 | HTR | 1 (heater) |
| | 4 | K | 14 (heater) |
| **J6** solder pad, about −870 V | 1 | G3_OUT | 5 (g3) |
| **J4** JST XH, about +25 to +230 V | 1, 2 | PLATE_Y1, PLATE_Y2 | 7 (DJ3), 8 (DJ4) |
| | 3 | ULTOR | 9 |
| | 4, 5 | PLATE_X1, PLATE_X2 | 11 (DJ1), 10 (DJ2) |

Leave socket pins 4 and 12 free: 12 is connected inside the tube. J1, J2, J5 and J7 are as on the [DG7-74A board](../tube-board-74a/README.md#connections).

## Simulations

All of these are models. The scripts are in [tools/](tools/), and each says what it assumes.

**Boost and ladder** (`boost_spice.py`). Power left over at HT 252 V:

| | Left over | Ultor to cathode |
| --- | --- | --- |
| Typical, 0.2 mA beam | +3.2 W (+72 % of the load) | 1481 V |
| Typical, 0.5 mA beam | +3.1 W (+63 %) | 1466 V |
| Every tolerance the bad way, L1 20 % low | +1.5 W (+32 %) | 1483 V |
| The same, HT set to 264 V | +0.9 W (+19 %) | 1553 V |

- From dark to 0.5 mA of beam the accelerating voltage falls by 25 V: the picture grows by about 1.7 %.
- **The 1 kV ceramics lose capacitance under voltage** (`mlcc.py`): about 53 % at the ladder's 252 V and 84 % at C19's and C47's 750 V, so those two in series are 8 nF, not 50. That is from KEMET's simulated curve for its equivalent part; Holy Stone publishes none for ours. It costs ~11 V of accelerating voltage and leaves 0.3 V of ripple, so the 1812 parts can stay. With all of them another 25 % low: 1455 V at 0.5 mA, 0.6 V ripple.
- **C19 and C47 share the 1500 V through R101** (100 kΩ to stage 3): 740–747 V each, about 760 V at most at a start or hot restart, with ±10 % parts too (1 kV parts). With the first value, 1 MΩ, C19 went up to 905 V.
- L1 peaks at 1.7 A, 1.9 A with the tolerances the bad way. The Würth coil takes 2.7 A; the 74a board's Fastron alternative (1.45 A) doesn't fit here.
- Start-up (`--start`): HT reaches 245 V in 45 ms, with every tolerance the bad way in 73 ms, and then holds 252 V. It goes to 259 V at most, without load. The ultor takes about a second; until then the cathode sits near −1480 V.

**Deflection** (`xy_spice.py --stray`). The largest circle reaches 91 mm from the centre on a middling tube. With the least sensitive tube, the spot 10 mm off and HT at 240 V it still reaches 80 mm (the screen needs 76). Distortion 0.4 % at most, 0.2 % typical; lag 2.5° on both axes, less than 0.1° apart. A 37 mm jump is within 0.01 mm when the beam comes on after 2 µs, a 75 mm jump within 0.1 mm after 2.6 µs (the HM 412, assumed: 2.45 µs).

This has the board's own capacitances in it, calculated from the copper with a field solver (`stray.py`): 2.2 pF at each collector, another 2.1 pF spread along its resistors, 1.5 to 2.9 pF on the track to J4. The earlier assumption, 4 pF at each collector, was slower (3.0 µs for the large jump). The socket wires are assumed at 4 pF each; with 8 pF the large jump takes 3.1 µs in X.

**Grid driver** (`blank_spice.py`). The beam comes on 0.15–0.2 µs late and goes off within 0.04 µs, at every brightness.

**Heater** (`heater_sim.py`). With the slow start the 6 W supply gives at most 4.8 W, 5.4 W with C49 40 % low, and 4.4 W once warm. The tube is warm after ~12 s. The heater's cold resistance and warm-up time and the buck's efficiency (87 %) are assumed.

**Switch-off and hot restart** (`hv_sim.py`). The dark grid stays at least 2.7 times past the highest cut-off, with RV3's wiper open too. Everything is below 60 V about 2 s after switch-off, 7 s with RV3 open. Without the bleeders the ladder still holds more than 60 V after 20 s.

**When a supply fails** (`faildark_sim.py`). The ladder keeps more than 1 kV on the tube for ~0.3 s after HT is gone, so a beam without deflection would burn a spot. The deflection draws a constant 13.5 mA from HT (13.4–13.6 mA, in the largest jumps too), but only while HT and +12 V are both there. Q28, a PNP across R149 in that line, conducts just then, and U11 lets the beam on only with its signal. D36 makes it demand enough HT besides, ~196 V. How long a still spot stays lit, with BLANK high all the time:

| Fault | Without | With the monitor | Its tolerances the bad way |
| --- | --- | --- | --- |
| 15 V gone, also every normal switch-off | > 11 ms | 0.04 ms | 0.6 ms |
| +12 V regulator dead | 1.9 ms | none | 0.4 ms |
| Boost dead | > 40 ms (until the ladder is empty, ~0.3 s) | none | none |
| HT shorted | > 4 ms (the same) | none | none |

With +5 V, the cathode side's supply or BLANK's cable gone it was dark already. It doesn't see the grid rail: [OPEN.md](OPEN.md).

## PCB

![Top](tube-board-7vp1-top.png)

Before the router, with everything the script draws:

![Placement and drawn tracks](tube-board-7vp1-placement.png)

190 × 128 mm, 2 layers, on purpose larger than it has to be. The voltage falls from left to right, so neighbours are never far apart in voltage. Everything is in [tools/placement.py](tools/placement.py).

- **Drawn by script, not by the router:** all high voltage. The ladder is one cell repeated seven times, the plate loads one row repeated four times; then the cathode filter, focus, grid rail and ultor. Also the heater's buck (`heater()`): its input capacitor sits right at U4, the feedback on the side away from the coil, and the 0.6 A run on 1 mm wide tracks.
- **Taken over from the DG7-74A board:** the tracks of the 15 V input, the boost, the op-amps, the grid driver and the brightness circuit (~670 tracks and vias). A piece goes in only if it keeps clear of everything here.
- **Left to the router:** the rest of the low-voltage nets and the cathode side's logic.
- **Clearances:** `V` in `placement.py` gives every high-voltage net as a function of the ultor, HT and the switch node. The DRC rules follow from the largest voltage two nets can have at the same moment, by IPC-2221B (B2, uncoated). A part's own pads are exempt: it is rated for its voltage.
- **The barrier:** 8.1 mm between ground and the cathode side, where 1.58 kV needs 7.9. The isolators have TI's high-voltage pads for it (KiCad's standard ones leave 7.3 mm) and a slot under them; PS1 has 22.8 mm without copper. `tools/gaps.py` measures the gaps on the finished copper, without using the DRC's rules.

- **Heat** (`heat.py`, a model of the copper with still air on both faces, 10 W/m²K): 7.6 W in all, the board on average 16 K above the air around it. With the largest circle the plate loads' resistors reach 58 K at 0.05 W each, the followers and their sinks (SOT-23) 75 K, Q2 77 K. With the spot held at the edge: the resistors 84 K at 0.12 W, a follower 104 K. Q2's, PS1's and U4's losses are estimates, and the air in a closed case is warmer than the room.

`gen_pcb.py`, then `route.py --first` (about 4 minutes); see [../README.md](../README.md#pipeline).

## Isolation

Three parts cross from GND to the cathode. U6 (ISO7710DW) and U9 (ISO1640DW) are rated for 2121 V DC continuously. PS1 (Murata MGJ6) is rated for 3000 V DC continuously, established by measuring partial discharge; the cathode sits at −1375 V, at worst about −1560 V while starting. Murata gives that figure for functional isolation, not for a safety barrier: as a safety barrier the module counts for 250 V AC only. So this board's ground must never be the only thing between a person and the high voltage; the case has to be.

The first choice, RECOM's REC6 (10 kV DC for 1 s), has no continuous rating in its data sheet.

PS1's 15 V and 5 V outputs in series give V20K, 20 V at 0.3 A, for the heater's buck (U4) and, through R148, for V5K's regulator (U5). Below a tenth of the load they rise to 17 and 6 V, 23 V together. U4 starts at about 13 V and stops at about 10 V (R20, R109).
