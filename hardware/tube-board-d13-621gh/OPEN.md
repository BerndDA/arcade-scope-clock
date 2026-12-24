# Open points

Kept here for now instead of as GitHub issues, as for the [7VP1 board](../tube-board-7vp1/OPEN.md). Its points on scarce parts, the monitor and the first power-on hold here too.

- [ ] **Confirm 1500 V.** The data sheet has only 2000 V. If the picture is too dim, this layout has no way up to 2000 V.
- [ ] **Socket.** 14-25 DIN 44438 (Telefunken ident no. 003509): not searched for yet.
- [ ] **The current into AST** isn't in the data sheet. Q29 can give several mA and R158 takes 0.25 mA back: measure AST with the beam on and off, it should move by less than a volt.
- [ ] **PS1 may be smaller here.** It gives only 2.3 W (2.8 W while the heater warms up), so Murata's MGJ6D122005SC, with 4.8 W between these pins, would be enough too. Its pinout and stock need a check. The isolation rating must stay: 3000 V DC continuous.
- [ ] **Before the first power-on:** RV1 at 50 kΩ (README, "Brightness").
- [ ] **Case.** Drawn from the sheet ([case/d13-621gh](../../case/d13-621gh/README.md)). Before ordering it: measure the tube, the band round its neck and the socket.
- [ ] **Mu-metal shield:** Telefunken sold one for this tube (ident no. 005295). The coil L1 is unshielded.
