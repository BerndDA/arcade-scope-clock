# Open points

Kept here for now instead of as GitHub issues, as for the [D13-621GH board](../tube-board-d13-621gh/OPEN.md). Its points on PS1 and on Q2's heat, and the [7VP1 board's](../tube-board-7vp1/OPEN.md) on scarce parts, the monitor and the first power-on hold here too; for the monitor's test there are TP9 (DEFL_OK) and TP10 (U11's output).

- [ ] **Confirm 1500 V.** The data sheet has only 2000 V. Brightness, focus range, geometry and line width have to be judged on the tube; this layout has no way up to 2000 V. The tube has a magnetic lens system inside (sheet), presumably permanent magnets set for 2000 V. A magnet bends a slower beam by the root of the voltage, plates by the voltage itself, so at 1500 V its correction (vertical magnification, orthogonality, astigmatism, centring) is probably off, and "0.75 times" holds less strictly for Y than for the D13-621GH.
- [ ] **At the first picture:** measure the tube's cut-off in volts and choose R79 by it (README, "Brightness"); that it is 0.75 times the sheet's is only assumed. As built, many good tubes stay dark.
- [ ] **g5's and ACC's currents** at full brightness: G5 (TP8) and ACC (TP6) should move by less than a volt between beam on and off.
- [ ] **Rotation:** check the coil (185 ± 25 Ω) and that RV7's range is enough with the donor's shield fitted.
- [ ] **Socket** for the B12-246 base (Philips 55594): not searched for yet; take the donor oscilloscope's.
- [ ] **The tube's own label:** the pinout and limits here are the D14-362's. The D14-363, -364, -372 and so on are other tubes.
- [ ] **Case:** [drawn](../../case/d14-362/README.md) from the data sheet. Before ordering, measure the tube (cone at the front saddle, neck, socket) and the donor's shield, set `SHIELD` and export again.
