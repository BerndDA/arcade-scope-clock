# Socket for the Telefunken D13-621GH, home-made

For when no 14-25 DIN 44438 socket (Telefunken ident no. 003509) turns up: separate spring contacts for 1 mm pins, each on its own wire, held by a **3D printed block** (the better one) or a **bare FR4 disc**. **Nothing built or tested yet.**

> **The pin circle, 25 mm, is assumed** from the base's name; the [data sheet](https://frank.pocnet.net/sheets/151/d/D13-621GH.pdf) (p. 233) doesn't give it. Check it on the tube first: print the gauge, or [the drawing](tube-socket-d13-621gh-1to1.pdf) at 100 % on paper.

![The disc, from the wire side](tube-socket-d13-621gh.png)

From the sheet: pins 1 mm thick, at most 9 mm long; glass tip at most 10.1 mm wide, 14.5 mm long. Read off its drawing: 24° pitch, 15 places, none between 14 and 1, so it goes on only one way.

**High voltage.** Pin 5 (focus, about −1070 V) is 5.2 mm from pin 6 (astigmatism, about +126 V). The other neighbours are at most about 300 V apart. Pins 9, 12 and 14 get no contact.

## The contact

Sprung, for 1 mm pins, 15 mm long, sold for Nixie tubes. From its seller's drawing: barrel 1.5–1.55 mm across and 5 mm long, collar 1.9 × 1.8 mm, body 1.5 × 3.5 mm, solder tail 0.6 × 4.7 mm. The drawing doesn't say how deep it is hollow. Measure that with a 1 mm wire: **hollow depth + 3 mm (`RECESS`) must be at least the tube's pin length** (at most 9 mm), or the pins stop before the socket is on. 11 are needed.

## 3D printed

[socket.scad](socket.scad), 45 mm across, 20 mm high plus a 5 mm wall between the wires of pins 5 and 6; a groove between the two in the face at the tube.

1. Print [print/gauge.stl](print/gauge.stl), 2 mm thin. It must slide onto the pins without force; never bend them. If it doesn't fit, change `PIN_CIRCLE` in `socket.scad` and `tools/disc.py`.
2. Print [print/test.stl](print/test.stl), one contact's place: the contact must drop in from the wide end and stop at its collar, still a little loose. If not, change `CONTACT_D`.
3. Print [print/socket.stl](print/socket.stl) as it stands: ASA or PETG, not PLA (the heater is near), natural colour rather than black (carbon), 0.15 mm layers, 100 % infill, no supports. SLA is better still (no gaps between layers): a heat-resistant resin, 80 °C or more, not black, the holes flushed with IPA, fully cured.
4. Cut the solder tails to 3 mm and solder the wires on, away from the tube, with heat-shrink over the joint (at most 3.4 mm across). The JST XH and VH contacts on the tube board's order list are for the wires' other end: XH is made for 0.64 mm square posts, VH for 1.14 mm ones, and both are too big for the holes. They also limit the wires' insulation: 0.9–1.9 mm across for XH (J4), 1.7–3.0 mm for VH (J3).
5. Push them in from the wire side until the collar stops at the step.
6. With the socket on the unpowered tube, so that the contacts line up, fill the bores with neutral-cure silicone (it keeps the contacts from sliding back) (not the acetic kind: it corrodes). None on the tube. Let it cure fully.
7. Two cable ties through the hole pairs: pins 1–5 in one, 6–13 in the other. The saddles carry the tube, not the socket.

`openscad -D 'PART="socket"' -o print/socket.stl socket.scad`, the same with `gauge` and `test`.

## FR4 disc

`python3 hardware/tube-socket-d13-621gh/tools/disc.py` writes [fab/tube-socket-d13-621gh-gerbers.zip](fab/tube-socket-d13-621gh-gerbers.zip) and the drawing (SVG; PNG and PDF by `rsvg-convert`). At JLCPCB: 2 layers, 1.6 mm, 45 × 45 mm. The copper layers are empty on purpose, all holes unplated; look at the notch and the middle hole in the preview.

A notch between pins 5 and 6 makes the way over the disc 8.4 mm. Straight through the air it is 3.5 mm between the holes, so **sleeve every contact in heat-shrink** over its whole length behind the disc. The contacts go in from the wire side up to their collars; the barrels stick out 3.4 mm towards the tube, bare. Glue the contacts with epoxy once they line up. It covers less than the printed block does.

## Before the first power-on

With the cable unplugged from the [tube board](../tube-board-d13-621gh/README.md#connections), only pins 1 and 2 may be connected to each other (the heater, a few ohms). Check every wire against its pin number.
