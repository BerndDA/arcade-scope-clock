# Tube board for the DG7-74A (v0.2)

**This board carries up to about 760 V, and about 1500 V between its positive and negative rails.** Measure only with the power off and the capacitors discharged.

[../tube-board-74a-old/](../tube-board-74a-old/) with another HT boost: a UCC28C53 peak-current controller in place of the MC34063. Everything else (deflection, grid driver, brightness, a2, cathode side, connectors, size, holes) is that board's (v0.1) and described in [its README](../tube-board-74a-old/README.md), with the simulations of the deflection and the grid driver.

**Status:** routed, DRC clean and matching the schematic (silkscreen warnings and one 0.1 mm stub on the 15 V), fab files in [fab/](fab/). Not ordered. The boost is simulated, not built.

![The board, top](tube-board-74a-top.png)

## Why

The MC34063's own spread (current limit 250–350 mV, oscillator 24–42 kHz) leaves the first board's boost short of power with the tolerances the bad way, and no part around it narrows that. Simulating the boost together with the pump stages also showed a second problem: slow pump diodes. The RS1M (500 ns recovery) pull so much charge back in every cycle that, at the slow end of their data sheet, the pumps take all of the boost's power.

## What changed

| Part | tube-board-74a-old | Here | Why |
| --- | --- | --- | --- |
| U3 | MC34063 | UCC28C53 (C20346032) | Limit ±10 %, oscillator ±5 %, drives the gate both ways. 30 V supply maximum; the UCC28C43 has the same pins, but 20 V |
| L1 | 220 µH, 1.19 A | 100 µH, 1.66 A (C10144) | Same footprint, more current; possible at the higher frequency |
| R10, C7 | 820 pF | 18k, 1 nF C0G | ~96 kHz |
| R6–R8 | 3 × 0.91 Ω, 15 V side | 3 × 2.2 Ω, Q2's source to GND | Limit 1.36 A |
| R96, C71 | – | 1k, 220 pF | Hides the pumps' charging pulse, which now runs through the sense resistor |
| R5, R9 | Q1, D20, 2.2k | 22 Ω, 10k | Gate drive |
| R97, C73, C74 | – | 510k, 10 nF, 220 pF | Control loop |
| R13 | 10k | 20k | 2.5 V reference: HT 252 V |
| D4–D9, D11–D14 | RS1M | US1M | 75 ns; the same part as D3, a JLC basic part |

JLCPCB: 23 extended parts, one more than before.

## The HT boost in ngspice

[tools/boost_spice.py](tools/boost_spice.py) (`--start` for start-up and light load) models the controller, Q2, a saturating L1, all five pump stages and the loads. Power left over at HT, once the pumps have settled:

| | Left over |
| --- | --- |
| Typical, 251 V | +2.2 W (+60 % of the load) |
| Every tolerance the bad way, L1 20 % low, 251 V | +0.3 W (+7 %) |
| Every tolerance the bad way, L1 20 % high, 251 V | +0.8 W (+21 %) |
| Every tolerance the bad way, set to 264 V | −0.1 W: HT stays a few volts below 264 V |
| Typical, but with RS1M pump diodes at 500 ns | −3.2 W: doesn't work |

- **L1's peak** is 1.41 A at the limit, 1.62 A with every tolerance the bad way: below its 1.66 A. In regulation it is ~1.0–1.1 A.
- **Start-up:** the pumps rise with HT, and the current sense doesn't trip on their charging pulses. HT reaches 245 V in ~60 ms with the deflection's full load. In the worst case it was still rising (206 V) when the 60 ms run ended.
- **Load steps:** with the deflection's load gone, HT overshoots to ~258 V (the PZTA42 take 300 V), and the pumps keep their voltages.
- **a2 / a1** stays at 1.84 or less in all these runs, and [tools/hv_sim.py](tools/hv_sim.py) gives the same values as on the first board (1.90 with one zener shorted).

Assumed, not measured: how L1 saturates, the diodes' recovery (from the data sheets' maximum), and no layout inductance. L1's current in the first 0.3 ms, as HT charges to 15 V through D3, isn't covered by any limit, as in every boost.

**To measure at the first power-on,** before the tube is connected: HT steady at ~252 V with the deflection running; the voltage across R6–R8 (÷ 0.73 Ω is L1's current) a straight ramp, its spike at turn-on gone at U3 pin 3; N3 about −750 V and H750 about +750 V, also with the deflection's load off; Q2 and L1 only warm.

## Layout

[tools/placement.py](tools/placement.py) takes over the first board's tracks as fixed wiring (`reuse_routing`), so its checked high-voltage layout stays, and Freerouting only routes the boost. So keep the first board's folder: this one is generated from it. The unicorn on the silkscreen is [tools/unicorn.py](tools/unicorn.py).

![Placement and connections](tube-board-74a-placement.png)

What to hand-fit and order besides the assembled board: [fab/tube-board-74a-order.md](fab/tube-board-74a-order.md).
