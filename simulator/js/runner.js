// Game 2: BEAM RUNNER, the firmware's (firmware/common/scope/runner.c, levels in runner_levels.c), as WebAssembly
'use strict';

const runner = {
  reset(attract) { SW.br_reset(attract ? 1 : 0); game.takeEvents(); },
  update(dt, input) { SW.br_update(dt, input.left ? 1 : 0, input.right ? 1 : 0, input.fire ? 1 : 0); game.takeEvents(); },
  draw(dl) { dl.scene('runner'); },
  get state() { return ['attract', 'play', 'dead', 'over', 'clear'][SW.br_state()]; },   // audio.js: music plays during a game
  get tune() { return SW.br_tune(); },   // the level's
};
