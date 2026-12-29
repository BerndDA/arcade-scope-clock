# SID sound board with an SD card (version 0.2)

The [SID sound board](../sid/README.md) with a microSD socket, so that the clock can have its files (tunes, games, saved games) on a card of its own. Routed, with fab files, not built yet. The board in the clock is [../sid](../sid/) (0.1), and its README holds for everything not named here: supply, jumpers, SID socket, audio, first power-on.

The circuit as data, with the reasons: [tools/design.py](tools/design.py). Placement: [tools/placement.py](tools/placement.py).

## What's different from 0.1

| | 0.1 | 0.2 |
| --- | --- | --- |
| J7, microSD socket | none | Molex 104031-0811 (push-pull, LCSC C585350), at the left edge between J1 and J5; pull-ups R17–R20 and R23, R21, R22, C25, C26 |
| D3, activity LED (yellow, marked SD) | none | between J7 and J5, with R24 |
| J1 pins 3, 5, 6 ([picture](sid-sd-J1.png)) (GP0, GP9, GP13) | passed on to J5 | the card |
| J5 ([picture](sid-sd-J5.png)) | 1×6: +3V3, GP0, GP1, GP9, GP13, GND | 1×3: +3V3, GP1, GND. GP1, the SIDKick's wire back, is **pin 2** now (pin 3 on 0.1), at the same place on the board |
| U3's spare output (bit 15) | not connected | the card's chip select |
| C2 | beside U2 | about 7 mm further up, to make room |

Outline (80 × 72 mm), holes and all other connectors are where they were, so the board fits the case the same way. The controller doesn't change either.

## The card

| J7 | Signal | From |
| --- | --- | --- |
| 5 | CLK | GP0 (J1 pin 3) |
| 3 | CMD, the data to the card | GP13 (J1 pin 6) |
| 7 | DAT0, the data from the card | GP9 (J1 pin 5), through 33 Ω at the card |
| 2 | DAT3, chip select, low = selected | bit 15 of the 595s' word, 10 kΩ pull-up |
| 1, 8 | DAT2, DAT1 | 10 kΩ pull-ups only |
| 4, 6 | +3V3, GND | the Pico's 3.3 V over the ribbon |

- **In and out:** from the left edge, which faces the inside of the case: with the top plate off. The card stands out about 3.5 mm from the board. No card detect.
- **D3 lights while the card is selected**, by its chip select line alone. A read of a few milliseconds is only a short flash.
- **Firmware** (none yet):
  - SPI by PIO: SPI1 is the SID bus', and SPI0 has no clock on these pins.
  - Chip select goes out with a shift and a latch, in turn with the SID's timed writes. Every word needs bit 15 high unless the card is selected: **today's firmware leaves it low**, so a card would stay selected and D3 lit. Nothing else uses these lines, so that does no harm until the card is read. That goes for every program that writes to the SID bus (`sid_bus.c`): the clock and the games.
  - The card needs OE# low. Switching the SID board's 5 V off with the [I/O board](../io-board/README.md) would need another order than planned there, as that sets OE# high.
  - The controller has no series resistors for these lines, and there are about 11 cm of ribbon: low drive strength, slow edges, about 10 MHz to begin with.
  - A card can take 100 ms and more, mostly for a write: never wait for it in the main loop.
- **To try it on 0.1:** a plain 3.3 V microSD breakout on J5 (3.3 V, GND, GP0, GP9, GP13), its chip select on a wire to U3 pin 7, with 10 kΩ to 3.3 V.

![The board from the top, J7 at the left edge](sid-sd-top.png)

## Before ordering

- In JLCPCB's assembly preview, check that J7 lies with its opening to the board's edge and its contacts on their pads.
- After a new routing run, look at the DRC: Freerouting may leave short pieces of track under the 0.127 mm rule and pieces of the GND pour without a via. In this board file they were put right after routing.
