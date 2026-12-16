// BUBBLE BOBBLE, level 1: the C64 game from the user's own disk image on the firmware's C64 emulator, drawn with the
// clock's own strokes and circles (firmware/common/bubble as WebAssembly: js/bubble-wasm.js). Its loading, timing and
// sound are giana.js's; only what differs is here.
'use strict';

const bubble = Object.assign(Object.create(giana), {
  W: null, loaded: false, demo: true, acc: 0, due: 0, streams: false,
  ready: (() => {
    const bin = atob(BUBBLE_WASM), bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    return WebAssembly.instantiate(bytes, {}).then(r => { bubble.W = r.instance.exports; });
  })(),
  scene: 'bubble', why: 'did not get to level 1: another game, or a version that loads more from the disk while it runs.',
  say(text) { document.getElementById('bubbleinfo').textContent = text; },
  step(i) { return this.W.play(+i.left, +i.right, +i.jump, +i.act); },
  draw(dl) {
    if (this.loaded) dl.run(() => this.W.scene(this.demo ? 1 : 0), 1, this.W);
    else { dl.text('BUBBLE BOBBLE', 0, .2, .13); dl.text('LOAD YOUR D64', 0, -.12, .09); }
  },
});
document.getElementById('bubblefile').onchange = e => { bubble.load(e.target.files[0]); e.target.value = ''; };
