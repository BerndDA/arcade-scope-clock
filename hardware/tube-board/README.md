# Tube board (later)

CRT, HV supply, X/Y deflection amplifiers and opto-isolated blanking. It reads the same 2×5 interface (X, Y, BLANK, SYNC) as the scope does. Start this board only after the clock runs reliably on the scope: see "Later: the raw tube board" in [../../scope-clock-design.md](../../scope-clock-design.md).

Tube: Philips/Valvo DG7-32 (500 V final anode, X plates 0.22–0.30 mm/V, Y plates 0.35–0.43 mm/V). Its full data is in the design doc.

Power: its own USB-C socket with a CH224D PD trigger requesting 15 V (a two-port PD charger feeds both this board and the power board). HV supplies, deflection amplifiers and blanking follow Oscilloscope Clock II; the plan is in the design doc.
