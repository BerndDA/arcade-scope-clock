// Game 4: KIWI DES SCHICKSALS: the firmware's (firmware/common/scope/kiwi.c), as WebAssembly.
// A kiwi (traced from an icon); fire spins its seeds, then shows one of kiwidesschicksals.de's answers.
'use strict';

const kiwi = {
  reset(attract) { SW.kw_reset(attract ? 1 : 0); game.takeEvents(); },
  update(dt, input) { SW.kw_update(dt, input.left ? 1 : 0, input.right ? 1 : 0, input.fire ? 1 : 0); game.takeEvents(); },
  draw(dl) { dl.scene('kiwi'); },
};
