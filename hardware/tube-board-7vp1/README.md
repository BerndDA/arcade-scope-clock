# Tube board for the RCA 7VP1 (v0.1, circuit only)

**This board carries up to about 1650 V (1750 V while it starts), at currents that can kill.** Measure only with the power off and the capacitors discharged: 10 s after switch-off, and check.

The driver for a 7-inch 7VP1 (or 7VP31), for a future version of the clock. It starts from [../tube-board-74a/](../tube-board-74a/) and takes the same signals from the circle generator and the same I2C from the controller.

**Status:** schematic and simulations. It matches `design.py`. No placement, no PCB, no case, nothing built or measured. Open points: [OPEN.md](OPEN.md).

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
| Heater | Murata MGJ6D121510SC (6 W), its outputs in series for 25 V; an AP63200 buck; a slow start (Q23) | Twice the current, three times the voltage across the isolation. Cold, the heater would ask for ~29 W |
| Blanking | ISO7710 isolator in place of the 6N137, behind a gate (U11, U13) that lights the beam only while +12 V and HT are good | The 6N137 isn't rated for this voltage. Without +12 V or HT the deflection stops, but the ladder keeps more than 1 kV on the tube for ~0.3 s: a still spot. See "Fail-dark" |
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
| Typical, 0.2 mA beam | +3.2 W (+72 % of the load) | 1492 V |
| Typical, 0.5 mA beam | +2.7 W (+54 %) | 1482 V |
| Every tolerance the bad way, L1 20 % low | +1.5 W (+32 %) | 1495 V |
| The same, HT set to 264 V | +0.7 W (+15 %) | 1562 V |

- From dark to 0.5 mA of beam the accelerating voltage falls by 17 V: the picture grows by about 1 %.
- L1 peaks at 1.7 A, 1.9 A with the tolerances the bad way. The Würth coil takes 2.7 A; the 74a board's Fastron alternative (1.45 A) doesn't fit here.
- Start-up (`--start`): HT reaches 245 V in 47 ms, with every tolerance the bad way in 76 ms, and then holds 252 V. It goes to 259 V at most, without load. The ultor takes about a second; until then the cathode sits near −1480 V.

**Deflection** (`xy_spice.py`). The largest circle reaches 90 mm from the centre on a middling tube. With the least sensitive tube, the spot 10 mm off and HT at 240 V it still reaches 80 mm (the screen needs 76). Distortion 0.4 % at most, 0.2 % typical; lag 3.2–3.3° on both axes, 0.1° apart. A 37 mm jump is within 0.12 mm when the beam comes on after 2 µs; a 75 mm jump needs 3 µs (the HM 412, assumed: 2.45 µs).

This takes 4 pF of board capacitance at each collector, a guess for the eight load resistors and their tracks. With 2 pF the same jumps take 1.5 and 2.4 µs, so on the PCB the collector nodes have to stay small: the strings' HT ends may spread out, their collector ends not.

**Grid driver** (`blank_spice.py`). The beam comes on 0.15–0.2 µs late and goes off within 0.04 µs, at every brightness.

**Heater** (`heater_sim.py`). With the slow start the 6 W supply gives at most 4.7 W, 5.3 W with C49 40 % low, and 4.3 W once warm. The tube is warm after ~12 s. The heater's cold resistance and warm-up time and the buck's efficiency (87 %) are assumed.

**Switch-off and hot restart** (`hv_sim.py`). The dark grid stays at least 2.6 times past the highest cut-off, with RV3's wiper open too. Everything is below 60 V about 2.5 s after switch-off, 7 s with RV3 open. Without the bleeders the ladder still holds more than 60 V after 20 s.

**Fail-dark** (`faildark_sim.py`). BLANK stays high the whole time, as it does when the fault is on this board and the circle generator notices nothing:

| Fault | Beam dark after | Deflection gone after |
| --- | --- | --- |
| 15 V gone (power switch) | 0.28 ms | 0.9 ms |
| +12 V regulator dead | 0.38 ms | 1.2 ms |
| +5 V shorted | 1 µs | stays |
| Boost dead | 12 ms, HT at 205 V | 40 ms |
| HT shorted (100 Ω) | 0.12 ms | 0.44 ms |
| Heater supply (PS1) dead | 12 ms | stays |
| V5K shorted | 8 µs | stays |
| BLANK's cable pulled | < 1 µs | stays |

With the gate's tolerances the bad way it trips up to 25 % later, still well before the deflection goes. A gate on +12 V alone (`--zener`, this board's first version) stays lit with the boost dead or HT shorted.

At power-on with the heater still hot, the beam stays off until HT is good. Only in the first ~2 ms, while the grid rail comes up, g1 is above cut-off; the tube has less than ~300 V then.

Not covered, as on the DG7-74A board: a shorted Q3 or Q17, or the loss of the grid rail. The beam then can't be blanked, but it is still deflected. A picture that stands still is the circle generator's spot killer's job.

## Isolation

Three parts cross from GND to the cathode. U6 (ISO7710DW) and U9 (ISO1640DW) are rated for 2121 V DC continuously. PS1 (Murata MGJ6) is rated for 3000 V DC continuously, established by measuring partial discharge; the cathode sits at −1375 V, at worst about −1560 V while starting. Murata gives that figure for functional isolation, not for a safety barrier: as a safety barrier the module counts for 250 V AC only. So this board's ground must never be the only thing between a person and the high voltage; the case has to be.

The first choice, RECOM's REC6 (10 kV DC for 1 s), has no continuous rating in its data sheet.

PS1 has three outputs, 15, 5 and 5 V. In series they give V25K, 25 V at 0.24 A, for the heater's buck (U4); V5K's regulator (U5) runs from the 10 V tap. Below a tenth of the load the outputs rise to 17, 6 and 6 V, 29 V together, which is why U4 is a 32 V part. U4 starts at about 16 V and stops at about 13 V (R20, R109).
