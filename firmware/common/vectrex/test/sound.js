// The AY's own sound (OUT.raw, 22,050 Hz) and its writes on the simulator's SID (OUT.sid: cycles at 1.5 MHz): OUT-ay.wav,
// OUT-sid.wav, and OUT-ab.wav: the same 4 s by the AY, then by the SID, then the next 4 s (without silent ones).
// OLD.sid: other writes, between the two (AY, old, new).  node sound.js OUT [6581|8580] [OLD.sid]
const fs = require('fs'), path = require('path');
const [out, model = '6581', old] = process.argv.slice(2), RATE = 48000, AY_HZ = 1.5e6, TURN = 4;
const src = fs.readFileSync(path.join(__dirname, '../../../../simulator/js/sid-worklet.js'), 'utf8').replace(/if \(typeof registerProcessor[^\n]*\n?$/, '');
const { SID } = new Function('sampleRate', 'AudioWorkletProcessor', 'registerProcessor',
  src + '\nreturn sidWorklet(sampleRate, AudioWorkletProcessor, registerProcessor);')(RATE, class {}, () => {});
const raw = fs.readFileSync(out + '.raw'), rn = raw.length >> 1, n = Math.floor(rn * RATE / 22050);
const at = i => i < rn ? raw.readInt16LE(2 * i) / 32768 : 0;
const ay = Float32Array.from({ length: n }, (_, i) => { const p = i * 22050 / RATE, k = Math.floor(p); return at(k) + (at(k + 1) - at(k)) * (p - k); });
function play (file) {
  const w = fs.readFileSync(file, 'utf8').trim().split('\n').map(l => { const [c, r, v] = l.split(' '); return [+c, parseInt(r, 16), parseInt(v, 16)]; });
  const sid = new SID(RATE), s = new Float32Array(n), c0 = w[0][0];
  sid.model = +model; sid.cps = 985248 / RATE;
  for (let i = 0, k = 0; i < n; i++) {
    while (k < w.length && (w[k][0] - c0) * RATE / AY_HZ <= i) { sid.write(w[k][1], w[k][2]); k++; }
    s[i] = sid.sample();
  }
  return s;
}
const mean = a => a.reduce((t, v) => t + v, 0) / a.length;
const level = a => {   // equally loud, without DC
  const m = mean(a), g = .12 / Math.sqrt(a.reduce((t, v) => t + (v - m) ** 2, 0) / a.length);
  return a.map(v => Math.max(-1, Math.min(1, (v - m) * g)));
};
const wav = (name, a) => {
  const b = Buffer.alloc(44 + 2 * a.length);
  b.write('RIFF', 0); b.writeUInt32LE(36 + 2 * a.length, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22);
  b.writeUInt32LE(RATE, 24); b.writeUInt32LE(2 * RATE, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(2 * a.length, 40);
  a.forEach((v, i) => b.writeInt16LE(Math.round(v * 32767), 44 + 2 * i));
  fs.writeFileSync(name, b);
};
const all = [ay, ...(old ? [play(old)] : []), play(out + '.sid')].map(level);
wav(out + '-ay.wav', all[0]); wav(out + '-sid.wav', all[all.length - 1]);
if (old) wav(out + '-old.wav', all[1]);
const T = TURN * RATE, ab = [];
for (let i = 0; i + T <= n; i += T) if (all[0].slice(i, i + T).some(v => Math.abs(v) > .1)) for (const a of all) ab.push(a.slice(i, i + T));
wav(out + '-ab.wav', Float32Array.from({ length: ab.length * T }, (_, i) => ab[Math.floor(i / T)][i % T]));
