# SID sound board

An add-on for the arcade scope clock: a Commodore 64 SID (MOS 6581 or 8580) for clock chimes and game sounds. It works with the controller as built: a 16-way ribbon plugs onto the controller's J4 expansion header. +5 V comes either on two wires from the power board or from the board's own USB-C socket. Nothing on the other boards changes.

The circuit as data, with every value and the reason for it: [tools/design.py](tools/design.py). Placement: [tools/placement.py](tools/placement.py).

**Size and place in the case:** 80 × 72 mm, 2 layers. It fits in the base behind the controller, in the free area of about 85 × 87 mm left of the tube board. It is turned so its right edge, with the line-out jack and the USB-C, faces the case's left wall.

## What's on the board

| Block | Parts | Notes |
| --- | --- | --- |
| Ribbon from the controller | J1 (2×8 box header) | Same pinout as the controller's J4, pin 1 to pin 1 |
| Address and data | 2× 74HC595 at 3.3 V | Loaded over SPI1, write-only |
| SID | 28-pin ZIF socket (or a plain DIP-28 socket) | 6581, 8580 or a replacement (ARMSID, SwinSID, FPGASID) |
| SID supply (VDD) | MT3608 boost to 14.7 V, LC filter, L78L12 and 78L09 | JP1 picks 12 V (6581) or 9 V (8580) |
| 5 V input | J2 (JST, from the power board) or J6 (USB-C, 5.1 kΩ on CC1/CC2, 1.1 A polyfuse, TVS) | JP4 picks one: 1–2 = J2, 2–3 = USB-C |
| SID logic supply (VCC) | +5 V behind ferrite FB1 | 100 mA max |
| Filter capacitors | 470 pF C0G; 22 nF more through JP2 and JP3 | Fit JP2 and JP3 for an 8580 |
| Audio | 1 kΩ source resistor, 10 µF coupling | Line out on a 3.5 mm jack (J3), mono on both channels |
| Speaker amplifier | PAM8302 class-D, about 1 W into 8 Ω | Speaker on J4, off with the clock's SPEAKER setting (AMP_EN) for the line out; RV1 sets the maximum level (or, with RV1 left out, the [I/O board](../io-board/README.md)'s PT2259 volume controller through a header in its holes) |
| Free GPIOs | J5 | GP0, GP1, GP9 and GP13 passed through: the ribbon covers the controller's whole J4, so they come out here |

## Connections

Every connector and jumper on the board. "Controller J4" is the pin at the other end of the ribbon, pin 1 to pin 1.

| On this board | Pin | Signal | Goes to / setting |
| --- | --- | --- | --- |
| **J1** ribbon, 2×8 box header | 1, 15 | +3V3 | Controller J4 pins 1, 15: the Pico's 3.3 V, for the 595s and J5 |
| | 2, 10, 14, 16 | GND | Controller J4: the logic ground (also for the 5 V from J6) |
| | 3, 4, 5, 6 | GP0, GP1, GP9, GP13 | Not used here: passed through to J5 |
| | 7 | PHI2 (GP20) | SID clock, 1 MHz from a PWM slice (150 MHz ÷ 150), through 33 Ω |
| | 8 | CS# (GP21) | SID chip select, through 33 Ω, pulled high on the board |
| | 9 | OE# (GP22) | Output enable of both 595s, pulled high on the board |
| | 11 | SCK (GP26) | SPI1 clock to both 595s |
| | 12 | SER (GP27) | SPI1 TX into U2, the first 595 in the chain |
| | 13 | RCLK (GP28) | Latch of both 595s |
| **J5** free GPIOs, 1×6 pin header | 1 | +3V3 | For buttons or pull-ups |
| | 2 | GP0 | A button, or the Pico's debug UART's TX (UART0) |
| | 3 | GP1 | The wire back from a SIDKick's `A8/IO` ([firmware/sidkick](../../firmware/sidkick/README.md#the-way-back)), UART0 RX; it can go to the controller's J4 pin 4 instead |
| | 4, 5 | GP9, GP13 | Buttons |
| | 6 | GND | |
| **J2** +5 V in, JST XH 2-pin | 1 | +5 V | Wire to the underside of the power board's J2 pin 1, or to its J3 pin 2, or from the [I/O board](../io-board/README.md)'s J7 (used with JP4 on 1–2) |
| | 2 | GND | Wire to the power board's J2 pin 2 |
| **J6** +5 V in, USB-C | VBUS, GND | +5 V | Any 5 V USB port (used with JP4 on 2–3); 5.1 kΩ on CC1/CC2, 1.1 A polyfuse, TVS |
| **J3** line out, 3.5 mm jack | tip, ring | LINE | The SID's audio, mono on both channels, AC-coupled |
| | sleeve | GND | |
| **J4** speaker, JST XH 2-pin | 1, 2 | SPK+, SPK− | 8 Ω, 1–2 W speaker (bridged output: neither wire is GND) |
| **JP4** 5 V source, 1×3 | 1–2 / 2–3 | +5 V | 1–2: from J2 (power board). 2–3: from J6 (USB-C). Never both |
| **JP1** VDD, 1×3 | 1–2 / 2–3 | VDD | 1–2: 12 V (6581). 2–3: 9 V (8580). Open: no VDD |
| **JP2**, **JP3** 8580 filter, 1×2 | 1–2 | CAP1, CAP2 | Fitted: 22 nF more on the filter caps, for an 8580. Open for a 6581 |
| **TP1**, **TP2**, **TP3** test pads | | PHI2, VDD, AUDIO | Clock, SID supply and audio, for a scope or meter |

As pictures, seen from the top of the board, drawn from the board file with [render_pinout.py](../tools/render_pinout.py): [J1](sid-J1.png), [J2](sid-J2.png), [J4](sid-J4.png), [J5](sid-J5.png), [JP1](sid-JP1.png), [JP4](sid-JP4.png) and the [SID's socket](sid-U1.png).

![J1, the ribbon from the controller](sid-J1.png)

![J2, +5 V from the power board](sid-J2.png)

## The socket

U1 is a **zero insertion force (ZIF) socket**: lift the lever, drop the chip in, lower the lever. Swapping a 6581 for an 8580 or a replacement chip then bends no pins and wears out no socket.

- **Which one:** a **Reichelt TEX 28** (Textool type, 50.4 × 22.9 mm, rows 15.24 mm apart). The footprint is drawn for the larger 3M Textool 228-1277-00-0602J, which fits too.
- **Room on the board:** 25 × 64 mm. Past pin 1, towards the board's top edge, there are 23 mm for the lever end; past the last pin at the other end only 7 mm, before J4, J5 and the edge. So mount the socket with its lever towards the top edge. Its contacts are all alike, so it fits either way round; the chip's pin 1 follows the board's pin-1 mark, not the socket.
- **TEX 28 check:** measure from the last pin to the end without the lever; it must be 7 mm or less. Its contacts are rated 100 mA. Pin 14, the SID's only ground, carries up to about 140 mA (VCC and VDD together); at its 20 mΩ that's 3 mV and under 1 mW, which is harmless.
- **Or a plain socket:** the holes are 1.0 mm on the same grid, so an ordinary 28-pin DIP socket (600 mil, turned pins or dual leaf) solders into the same pads.
- **Height in the case:** with the lever up, a ZIF stands about 30 mm above the board, and the top plate is about 37 mm above it. Change chips with the top plate off.
- KiCad has no 3D model for it, so the 3D renders show only its pads and outline.

## A SIDKick pico in the socket

- **Jumpers:** JP4 for the 5 V input used (2–3 for this board's USB-C), JP1 on 2–3 (9 V), JP2 and JP3 open. The variant with a line out (2350DAC) has a TL072 amplifier, which probably makes the sound on pin 27 from pin 28's 9 V or 12 V (its published files show the parts but not the connections; not tried with JP1 open). With these jumpers both the board's output and the SIDKick's own line-out pins work (2026-12-16).
- **Position:** the end with the LED and the line-out pins towards pin 1. Its left row has only pins 5 to 14: holes 1 to 4 stay empty, its GND goes into hole 14.
- **Its own USB** stays unplugged while it's in the socket.
- **Without a ribbon:** eight wires from the controller's J4 to J1, same number to same number: 1 (+3V3), 2 (GND), 7, 8, 9, 11, 12, 13.
- **Firmware:** `make flash SID=SIDKICK` in [firmware/controller](../../firmware/controller/README.md#a-sidkick-pico-in-the-sid-boards-socket), not the default, which is for a real SID.

## How the Pico drives it

The SID's inputs are TTL level (the datasheet's VIH is 2.0 V), so the Pico's 3.3 V logic drives it directly. R/W is tied low, so the SID never drives its data bus and no 5 V can reach the Pico.

It uses six of the Pico's pins, all on the ribbon (see J1 in [Connections](#connections)): GP20 PHI2, GP21 CS#, GP22 OE#, GP26 SPI1 SCK, GP27 SPI1 TX and GP28 the latch.

**Writing a register:**
1. Shift out 16 bits, MSB first: `SPARE AMP_EN RES# A4 A3 A2 A1 A0 D7 … D0`.
2. Pulse RCLK to latch them.
3. Pull CS# low for about 2 µs. That always spans a full PHI2 cycle, and the SID stores the value on PHI2's falling edge.

**Start-up:**
1. Start PHI2.
2. Write a word with RES# = 0, then drive OE# low.
3. After at least 10 µs, write RES# = 1.
4. Set AMP_EN = 1 about 10 ms after power-up (the PAM8302 datasheet's advice against a pop).

Until OE# goes low, the 595 outputs float. The pull-downs then keep the SID in reset and the amplifier off, so nothing sounds while the Pico boots.

**Pitch:** a PAL C64 runs at 985 kHz and an NTSC one at 1.023 MHz, so frequency tables written for those need scaling to 1.000 MHz.

**Load:** register writes are cheap. A player that updates 25 registers 50 times a second fits on core 1 next to the time and UI code. Playing real `.sid` tunes needs a small 6502 emulator, because those files are 6502 programs.

## Wiring

- **Ribbon:** a 16-way IDC ribbon from the controller's J4 to J1. The controller's J4 is a plain pin header with no key, so line up the socket's pin 1 marker with pin 1 on the board.
- **+5 V, one of two inputs, chosen with JP4.** Never fit JP4 so that both are joined: that would tie the USB charger's 5 V to the power board's. There's no diode to combine them, because its 0.3–0.4 V drop would put the 6581 below its 4.75 V minimum.
  - **JP4 on 1–2, J2:** solder two wires to the underside of the **power board's J2**: pin 1 (+5 V) and pin 2 (GND), the end nearest the board edge. They go to a 2-pin JST XH plug on this board's J2. The +5 V can also come from the **power board's J3 pin 2** (the round pad, the same net behind the power switch); never from J3 pin 1, which is live with the switch off. J3's switch or jumper stays in place.
  - **JP4 on 2–3, J6 (USB-C):** any 5 V USB port, such as a spare port on the charger. This board then has its own 1.1 A polyfuse and takes nothing from the power board's fuse. GND still joins the controller through the ribbon, as it must for the logic.
  - Don't take the power from the controller or the Pico. That current would flow through the circle generator, whose DACs run from the same +5 V behind only a ferrite, and back through its star ground. Tried on 2026-12-17 with a SIDKick on the circle generator's J2 (+5 V, GND): every shape came out about a quarter too small while the positions stayed right, so `@cal`'s square stood wide open, beyond what SIZE can correct. Without the SID board it closed again.
  - The Pico's VBUS only has power when its own USB is plugged in. VSYS sits behind the controller's D1 at about 4.7 V, which is below the 6581's 4.75 V minimum.
- **Current:** about 0.5 A at full volume (SID 0.1 A, boost 0.15 A, amplifier up to 0.3 A). On J2 this adds to the rest on the power board's 1.1 A polyfuse; if it trips, turn RV1 down or switch to USB-C.
- **Speaker:** 8 Ω, 1–2 W, about 40 mm, on J4. The case is drawn for the Visaton FRWS 4 ND (41 mm square frame, 21 mm deep, 4 × M3 on 32.2 mm). Its magnet bends the DG7-32's beam, so keep it away from the tube, and above all from the electron gun at the end of the neck.
  - **Where:** flat under the top plate in the case's left rear corner, between the power board and the left wall, just behind this board. It points up and plays through a hole pattern in the clear plate, with its magnet facing down. That's about 13 cm from the gun. The case has the grille, and the openings for the line out and the USB-C in the left wall.
  - **Never directly under the tube:** a magnet's field is twice as strong along its axis as to the side, so a speaker there would aim its field at the beam.
  - **If the picture still moves:** glue a bucking magnet to the back of the speaker magnet, with like poles facing so the two repel, or put a steel cup over it.
  - **Test before mounting:** play a loud low tone and bring the speaker slowly toward the tube while watching the circles. Twist the two speaker wires together.

## Before the first power-on

1. Remove all jumpers except JP4 (set to the 5 V input you use), then power on without the chip. Check VDD at TP2 with JP1 on 1–2 (about 12 V) and on 2–3 (about 9 V), then remove JP1 again.
2. Set the jumpers for the chip you have:
   - **6581:** JP1 on 1–2 (12 V); JP2 and JP3 open.
   - **8580:** JP1 on 2–3 (9 V); JP2 and JP3 fitted. **12 V destroys an 8580.**
   - **SIDKick pico:** [below](#a-sidkick-pico-in-the-socket).
   - **Other replacement chips:** follow their manual. Most run on either supply.
3. Lift the ZIF lever, drop the chip in with pin 1 towards the lever end (the silkscreen's pin-1 mark), and lower the lever.
4. Turn RV1 to the middle, then set the volume in firmware with the SID's 4-bit master volume (register $18).

## Building and ordering

Same pipeline as the other boards (see [../README.md](../README.md)). JLCPCB places the SMD parts. The socket, headers, JST connectors, trimmer and the chip itself are fitted by hand: see `fab/sid-order.md` once `export_fab.py` has run.

Buy SID chips from a seller who tests them: many "new" 6581s and 8580s are relabelled or dead. A replacement chip is a cheap way to bring the board up first.
