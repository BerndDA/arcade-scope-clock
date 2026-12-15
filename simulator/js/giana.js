// GIANA SISTERS: the C64 game itself, from the user's own disk image, on the firmware's C64 emulator, drawn as
// on the clock (firmware/common/giana and VICE's scopegame.c, as WebAssembly: js/giana-wasm.js). The image is
// read here in the page and goes nowhere. Its sound: the game's SID writes, timed, to the SID worklet.
'use strict';

const GIANA_WHY = [, 'is not a D64 disk image.', 'has no program on it that RUN could start.',
  'did not get to stage 1: another game, or a version that loads more from the disk while it runs.'];
const giana = {
  W: null, loaded: false, demo: true, acc: 0, idle: 0, due: 0, streams: false,
  ready: (() => {
    const bin = atob(GIANA_WASM), bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    return WebAssembly.instantiate(bytes, {}).then(r => { giana.W = r.instance.exports; });
  })(),
  say(text) { document.getElementById('gianainfo').textContent = text; },
  async load(file) {
    if (!file) return;
    setScene('giana');
    const data = new Uint8Array(await file.arrayBuffer());
    await this.ready;
    const W = this.W;
    let r = 1;
    this.hush();
    if (data.length <= W.disk_max()) {
      new Uint8Array(W.memory.buffer, W.disk_buf(), data.length).set(data);
      r = W.boot(data.length);   // a fraction of a second: 25 s of the C64's time
    }
    this.loaded = r === 0;
    this.say(this.loaded ? `${file.name} loaded` : `${file.name} ${GIANA_WHY[r]}`);
    this.reset(false);
  },
  // The title: with its music, until a key starts the game; demo: silent, then it plays itself. go: straight to stage 1
  reset(demo, go = false) {
    this.demo = demo; this.acc = this.idle = 0;
    if (demo) this.hush();
    if (this.loaded) this.loaded = !!this.W.start(+go);
  },
  // The SID back from the game
  hush() { if (this.streams) { this.streams = false; sidCmd({ cmd: 'stop' }); } },
  get playing() { return S.scene === 'giana' && this.loaded && !this.demo; },
  update(dt, input) {
    if (!this.loaded) return;
    this.acc = Math.min(this.acc + dt, .06);
    for (; this.acc >= .02 && this.loaded; this.acc -= .02) this.frame(input);
  },
  frame(i) {
    const W = this.W, any = i.left || i.right || i.down || i.jump || i.act;
    if (this.demo && (i.jump || i.act)) this.reset(false, true);
    else if (this.demo && W.demo_over()) this.reset(true);
    this.idle = any ? 0 : this.idle + 1;
    if (!this.demo && this.idle > 3000) this.reset(true);   // a minute without a key, as on the clock
    const ok = this.demo ? W.demo(Math.random() * 2 ** 32 >>> 0) : W.play(+i.left, +i.right, +i.down, +i.jump, +i.act);
    if (!ok) { this.reset(this.demo); return; }
    if (!this.demo) this.sound();
  },
  // The frame's SID writes with their times in microseconds, as pico.html gets them from the clock
  sound() {
    const W = this.W;
    if (!audio.on || !S.gameSnd || S.speed < 1) { this.hush(); return; }
    const now = Math.round(performance.now() * 1000), n = W.sid_count();
    this.due += 20000;
    if (this.due < now || this.due > now + 60000) this.due = now + 20000;
    const w = [];
    if (!this.streams) {   // what it wrote before: the volume above all
      this.streams = true;
      new Uint8Array(W.memory.buffer, W.sid_state(), 25).forEach((v, r) => w.push(this.due >>> 0, r << 8 | v));
    }
    const m = new Uint32Array(W.memory.buffer, W.sid_writes(), 2 * n);
    for (let k = 0; k < 2 * n; k += 2) w.push(this.due + Math.round(m[k] * 20000 / 19656) >>> 0, m[k + 1]);
    sidCmd({ cmd: 'streamWrites', now: now >>> 0, clock: 985248, w });
  },
  draw(dl) {
    if (this.loaded) dl.run(() => this.W.scene(this.demo ? 1 : 0), 1, this.W);
    else { dl.text('GIANA SISTERS', 0, .2, .13); dl.text('LOAD YOUR D64', 0, -.12, .09); }
  },
};
document.getElementById('gianafile').onchange = e => { giana.load(e.target.files[0]); e.target.value = ''; };
