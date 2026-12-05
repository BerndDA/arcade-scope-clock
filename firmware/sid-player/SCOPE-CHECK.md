# SID player on the nRF52840 DK: scope check with the Hameg HM 412

Four checks of the SID bus signals without a SID chip. Each has a picture of the HM 412 with the controls to set, in order, and the trace to expect. The pictures come from [docs/hm412](../../docs/hm412/README.md).

## Before you start

1. **DK:** plugged in with both USB cables, the SID PLAYER drive is on the Mac.
2. **Tune:** copy a *sample* tune onto the drive. It writes the SID about 12 000 times a second, so the traces are bright. Normal tunes write about 650 times a second and the trace is faint.
   - Best: `~/Downloads/C64Music/MUSICIANS/P/Pernet/Mega_Digi.sid` (62 KB, delete other files first)
   - Also good: `GAMES/A-F/Die_Pruefung.sid`
3. **Probes:** use the 10:1 probes (1:1 probes don't have the bandwidth for 8 MHz). Compensate each one on the scope's calibrator output (0,2 V, bottom right) first: adjust the trimmer until the square wave has flat tops.
4. **Ground:** both probe ground clips on a DK GND pin (the Arduino header has several).
5. **Darken the room a bit** and turn INTENS. up for checks 2 and 4.

The DK runs at 3.0 V, so all signals swing 0 to about 3 V: 3 cm at 0,1 V/cm with a 10:1 probe.

## Pins

| Signal | DK pin | Arduino label |
| --- | --- | --- |
| PHI2 | P1.10 | D8 |
| CS# | P1.11 | D9 |
| OE# | P1.12 | D10 |
| SER (data) | P1.13 | D11 |
| RCLK (latch) | P1.14 | D12 |
| SCK (clock) | P1.15 | D13 |

## Check 1: PHI2 is 1 MHz

Runs all the time, with or without a tune.

![Check 1](../../docs/hm412/02-sid-check1-phi2.svg)

## Check 2: a write, RCLK then CS#

The 595s take the new address and data when RCLK rises; right after it the firmware pulls CS# low for 1.5 µs. The SID stores on a falling PHI2 edge while CS# is low, and a pulse longer than one PHI2 period (1 µs) always contains one. You can't see that with PHI2 on a channel: PHI2 isn't synchronous to CS#, so it smears across the screen.

The trigger is RCLK (input II): an analog scope draws nothing before the trigger, so triggering on CS# would hide RCLK's edge.

![Check 2](../../docs/hm412/03-sid-check2-write.svg)

## Check 3: OE# stays low

![Check 3](../../docs/hm412/04-sid-check3-oe.svg)

## Check 4: 16 clocks per write

Optional: input II on D11 (SER) instead of SCK. The data changes from write to write, so that picture won't stand still. That's fine.

![Check 4](../../docs/hm412/05-sid-check4-clocks.svg)

## If something looks wrong

- **No trace at all in checks 2 and 4:** is a tune playing? The DK's LED1 blinks while it does. The J-Link serial log shows `new file:` and every 10 s a line with SID writes per frame. Check with LEVEL at AT: then a line is drawn even without a trigger.
- **PHI2 period not 2 cm at 0,5 µs/cm:** VARIABLE at Cal.? X-POS. pushed in (not ×5)?
- **Trace won't stand still:** trigger source on the right channel, LEVEL away from AT, then turn it slowly through the signal.
- **A button seems to do the opposite:** the pictures read the buttons from their labels (out = first word). See [docs/hm412](../../docs/hm412/README.md).
