// TRAILER: ORBY SURROUND 1.0, a cinema's sound trailer: the firmware's (firmware/common/scope/trailer.c),
// as WebAssembly. Its sound is one long effect of the clock's driver, started with the picture.
'use strict';

const trailer = {
  reset() {   // also when the scene is left
    if (this.on) sidCmd({ cmd: 'stop' });
    this.on = S.scene === 'trailer';
    if (this.on) SW.tr_reset();
  },
  update(dt, input) { SW.tr_update(dt, 0, 0, input.fire ? 1 : 0); game.takeEvents(); },
  draw(dl) { dl.scene('trailer'); },
};
