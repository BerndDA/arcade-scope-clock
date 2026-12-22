// sound_test's OUT.sid played on the simulator's SID, and the Game Boy's own sound beside it: OUT-sid.wav, OUT-gb.wav,
// and OUT-ab.wav, which changes from one to the other every 4 s (the Game Boy first).  node sound.js OUT [6581|8580]
const fs = require('fs'), path = require('path');
const [out, model = '6581'] = process.argv.slice(2), RATE = 48000;
const src = fs.readFileSync(path.join(__dirname, '../../../../simulator/js/sid-worklet.js'), 'utf8').replace(/if \(typeof registerProcessor[^\n]*\n?$/, '');
const { SID } = new Function('sampleRate', 'AudioWorkletProcessor', 'registerProcessor',
  src + '\nreturn sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor);')(RATE, class {}, () => {});
const raw = fs.readFileSync(out + '.raw'), n = raw.length >> 1, gb = Float32Array.from({ length: n }, (_, i) => raw.readInt16LE(2 * i) / 32768);
const w = fs.readFileSync(out + '.sid', 'utf8').trim().split('\n').map(l => l.split(' ').map(Number));
const sid = new SID(RATE), s = new Float32Array(n);
sid.model = +model; sid.cps = 1e6 / RATE;
for (let i = 0, k = 0; i < n; i++) {
  while (k < w.length && w[k][0] * RATE / 1e6 <= i) { sid.write(w[k][1], w[k][2]); k++; }
  s[i] = sid.sample();
}
const rms = a => Math.sqrt(a.reduce((t, v) => t + v * v, 0) / a.length);
const level = a => { const g = .12 / rms(a); return a.map(v => Math.max(-1, Math.min(1, v * g))); };   // equally loud
const wav = (name, a) => {
  const b = Buffer.alloc(44 + 2 * a.length);
  b.write('RIFF', 0); b.writeUInt32LE(36 + 2 * a.length, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(RATE, 24); b.writeUInt32LE(2 * RATE, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(2 * a.length, 40);
  a.forEach((v, i) => b.writeInt16LE(Math.round(v * 32767), 44 + 2 * i));
  fs.writeFileSync(name, b);
};
const G = level(gb), S = level(s);
wav(out + '-gb.wav', G); wav(out + '-sid.wav', S);
wav(out + '-ab.wav', G.map((v, i) => Math.floor(i / RATE / 4) & 1 ? S[i] : v));
