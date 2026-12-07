// Game 3: RING DIVER, a 3D tunnel flight: the firmware's (firmware/common/scope/ring_diver.c), as WebAssembly.
// Every ring is one orbit; a gate is a ring with octant blanking, and the 8 lanes are the 8 octants.
'use strict';

const diver = {
  reset(attract) { SW.rd_reset(attract ? 1 : 0); game.takeEvents(); },
  update(dt, input) { SW.rd_update(dt, input.left ? 1 : 0, input.right ? 1 : 0, input.fire ? 1 : 0); game.takeEvents(); },
  draw(dl) { dl.scene('ring_diver'); },
};
