# SID player on the nRF52840 DK: scope check with the Hameg HM 412

Control names below describe the function. The labels on the HM 412 may differ a little.

## Before you start

1. **DK:** plugged in with both USB cables, the SID PLAYER drive is on the Mac.
2. **Tune:** copy a *sample* tune onto the drive. It writes the SID about 12 000 times a second, so the traces are bright. Normal tunes write about 650 times a second and the trace is faint.
   - Best: `~/Downloads/C64Music/MUSICIANS/P/Pernet/Mega_Digi.sid` (62 KB, delete other files first)
   - Also good: `GAMES/A-F/Die_Pruefung.sid`
3. **Probes:** use the 10:1 probes (1:1 probes don't have the bandwidth for 8 MHz). Compensate each one on the scope's calibrator output first: adjust the trimmer until the square wave has flat tops.
4. **Ground:** both probe ground clips on a DK GND pin (the Arduino header has several).
5. **Darken the room a bit** and turn intensity up for checks 2–4.

## Basic settings, for every check

| Setting | Value |
| --- | --- |
| Input coupling (both channels) | DC |
| Volts/div (both channels) | 0.1 V/div with a 10:1 probe = 1 V/div at the tip. 3 V signal = 3 divisions |
| Volts/div fine control | CAL (fully clockwise, usually clicks) |
| Time/div fine control | CAL, otherwise the time readings are wrong |
| Trigger mode | NORM (in AUTO the trace runs free when no write happens) |
| Trigger coupling | DC (or LF) |
| Trigger source | CH1 for checks 2–4: never "alternate" or "composite" |
| Y mode for two channels | DUAL, ALT (not CHOP: chop is too slow at these speeds) |

The DK runs at 3.0 V, so all signals swing 0 to about 3 V.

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

- CH1 on **D8**. Y mode CH1 only. Trigger source CH1, slope +, AUTO is fine here.
- Time/div **0.5 µs**.
- **Expect:** a square wave, one full period = **2 divisions** (1 µs), high and low each 1 division. 0 to 3 V. The edges look slightly rounded, which is the probe and the 20 MHz bandwidth, not a fault.
- It runs all the time, with or without a tune.

## Check 2: write timing, CS# against RCLK

- CH1 on **D9 (CS#)**, CH2 on **D12 (RCLK)**. DUAL, ALT.
- Trigger source CH1, slope **−** (falling edge), NORM. Turn the level knob until the trace stands still.
- Time/div **1 µs**. With the horizontal position, move the trigger point to about the 3rd division.
- **Expect:**
  - CS# (CH1): high, then low for about **1.5 divisions (1.5 µs)**, then high again.
  - RCLK (CH2): goes back **up just before** CS# goes low. Before that, a few µs earlier, it was low during the data transfer.
- This also proves the SID will store the data. It stores on a falling PHI2 edge while CS# is low. A pulse longer than 1 µs (one PHI2 period) always contains one.
- You can't see that directly with PHI2 on CH2: PHI2 isn't synchronous to CS#, so it smears across the screen. That smear is expected.

## Check 3: OE#

- CH1 on **D10**, AUTO, any time base.
- **Expect:** a flat line at **0 V** (the 595 outputs are switched on). It should be high only for a moment right after a reset.

## Check 4: 16 clocks per write

- CH1 on **D12 (RCLK)**, CH2 on **D13 (SCK)**. DUAL, ALT.
- Trigger source CH1, slope **−** (RCLK falling = start of a transfer), NORM.
- Time/div the fastest setting, about **0.5 µs**. Use the ×10 magnifier if the HM 412 has one (then 50 ns/div).
- **Expect:**
  - RCLK low for a few µs, rising at the end.
  - SCK: a burst of **16 pulses in about 2 µs**, inside the RCLK low time. At 8 MHz they look like a rounded wave on a 20 MHz scope, but countable with the magnifier.
- Optional, CH2 on **D11 (SER)**: data changes with each clock. The bits differ from write to write, so the picture won't stand still. That's fine.

## If something looks wrong

- **No CS# pulses at all:** is a tune playing? The DK's LED1 blinks while it does. The J-Link serial log shows `new file:` and every 10 s a line with SID writes per frame.
- **PHI2 period not 2 divisions at 0.5 µs/div:** check the time fine control is in CAL.
- **Trace won't stand still:** NORM mode, trigger source CH1 (not alternate), then turn the level knob slowly through the signal.
