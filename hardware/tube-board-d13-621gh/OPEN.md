# Open points

Kept here for now instead of as GitHub issues, as for the [7VP1 board](../tube-board-7vp1/OPEN.md). Its points on scarce parts, the monitor and the first power-on hold here too.

- [ ] **Confirm 1500 V.** The data sheet has only 2000 V. If the picture is too dim, this layout has no way up to 2000 V.
- [ ] **Socket.** 14-25 DIN 44438 (Telefunken ident no. 003509): none found yet. The way without it: [a home-made one](../tube-socket-d13-621gh/), drawn, not built. Its 25 mm pin circle is assumed from the base's name: check it on the tube with the printed gauge.
- [ ] **The current into AST** isn't in the data sheet. Q29 can give several mA and R158 takes 0.25 mA back: measure AST with the beam on and off, it should move by less than a volt.
- [ ] **Buy PS1 early.** First choice stays Murata's MGJ6D121505SC. Second source: MGJ6D122005SC, 4.8 W between the pins used here (3: +20 V, 5: 0 V), which fits without any change. RS no longer stocks it. Checked and left out (2026-12-25):
  - EVISUN B1509S-3WR2, the 74A board's: isolation tested at 1500 V for a minute, no continuous rating, and the cathode is at -1375 V, about -1560 V at worst while starting. Its 9 V doesn't start U4 either (on at ~13 V).
  - Murata MGJ3T12150505MC (3 W, 3000 V continuous): 2.4 W at 20 V; all three outputs in series give 25 V and 3 W, for a peak of 2.8 W. Creepage 7 mm, new footprint, no cheaper.
  - Murata MGJ2 (2400 V continuous): only 2 W.
- [ ] **At the first picture:** measure the tube's cut-off and choose R79 by it: 82k as built, 62k or 56k for a shallow cut-off (README, "Brightness").
- [ ] **Heat, on the first board:** measure Q2 (82 K above the air is calculated, from an assumed 0.9 W).
- [ ] **Case.** Drawn from the sheet ([case/d13-621gh](../../case/d13-621gh/README.md)). Before ordering it: measure the tube, the band round its neck and the socket.
- [ ] **Mu-metal shield:** Telefunken sold one for this tube (ident no. 005295). The coil L1 is unshielded.
