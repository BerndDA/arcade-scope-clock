// Game 1: CORE GUARD, the firmware's (firmware/common/scope/core_guard.c, as WebAssembly).
// Also the keyboard state and the sound-event queue all games use.
'use strict';

const keys = new Set();
const rnd = (a, b) => a + Math.random() * (b - a);

const game = {
  events: [],   // sound effects by name, for main.js; the games still in JS push here too
  takeEvents() { for (let e; (e = SW.sfx_take()) >= 0;) this.events.push(wasmString(SW.sfx_name(e))); },
  reset(attract) { SW.cg_reset(attract ? 1 : 0); this.takeEvents(); },
  update(dt, input) { SW.cg_update(dt, input.left ? 1 : 0, input.right ? 1 : 0, input.fire ? 1 : 0); this.takeEvents(); },
  draw(dl) { dl.scene('core_guard'); },
};
