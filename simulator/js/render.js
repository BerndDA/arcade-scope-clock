// WebGL2 phosphor renderer, layout and faceplate
'use strict';

// ---------------------------------------------------------------------------
// Beam colour: per-channel tone-map weights. Bright lines saturate towards white,
// as on a real screen. Green differs between the scope (P31) and the tubes.
const PHOSPHORS = {
  green: { scope: { col: [.28, 1, .55], name: 'P31 green phosphor' }, tube: { col: [.42, 1, .32], name: 'green phosphor' } },
  blue: { col: [.25, .6, 1], name: 'P11 blue phosphor' },
  amber: { col: [1, .5, .1], name: 'P134 amber phosphor' },
  white: { col: [.85, .92, 1], name: 'P4 white phosphor' },
};
function phosphor() { const p = PHOSPHORS[S.phos] || PHOSPHORS.green; return p.col ? p : p[isTube() ? 'tube' : 'scope']; }

// The screens: S.display 'scope' (XY mode, 8 × 10 div), or a tube. A tube's screen fills the canvas:
// r_mm its radius, x_mm / y_mm what ±1 at the outputs becomes (the picture code's gain fits the
// picture to it: firmware/common/scope/scope.h).
const TUBES = {
  tube: { gain: 0, r_mm: 35, x_mm: 25, y_mm: 25, caption: 'Philips DG7-32 · 7 cm screen · 50 mm picture · ' },
  tube74: { gain: 1, r_mm: 34, x_mm: 38.5, y_mm: 37.5, caption: 'Telefunken DG7-74A · 68 mm screen · full-screen deflection (option C) · ' },
};
const isTube = () => S.display in TUBES;

// ---------------------------------------------------------------------------
// WebGL2: phosphor accumulation, glow, tone mapping
// ---------------------------------------------------------------------------
const glCanvas = document.getElementById('gl'), ovCanvas = document.getElementById('overlay');
const gl = glCanvas.getContext('webgl2', { antialias: false, alpha: false, premultipliedAlpha: false, preserveDrawingBuffer: true });
if (!gl) document.getElementById('caption').textContent = 'This simulator needs WebGL2.';
const floatOK = !!gl.getExtension('EXT_color_buffer_float');
const FMT = floatOK ? { i: gl.RGBA16F, t: gl.HALF_FLOAT, k: 1 } : { i: gl.RGBA8, t: gl.UNSIGNED_BYTE, k: 1 / 16 };

function compile(vs, fs) {
  const p = gl.createProgram();
  for (const [type, src] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
    const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
    gl.attachShader(p, s);
  }
  gl.linkProgram(p);
  if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
  const u = {}, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
  for (let i = 0; i < n; i++) { const name = gl.getActiveUniform(p, i).name; u[name] = gl.getUniformLocation(p, name); }
  return { p, u };
}
const FS_VS = `#version 300 es
const vec2 P[3] = vec2[3](vec2(-1,-1), vec2(3,-1), vec2(-1,3));
out vec2 uv;
void main(){ vec2 p = P[gl_VertexID]; uv = p*0.5+0.5; gl_Position = vec4(p,0,1); }`;

// Each segment is the exact integral of a Gaussian spot moving along it, so
// chains of segments join without seams and slow beam = bright trace.
const progSeg = compile(`#version 300 es
layout(location=0) in vec2 corner;
layout(location=1) in vec4 seg;
layout(location=2) in float energy;
uniform vec2 res; uniform float sigma;
out vec2 local; out float vE; out float vL;
void main(){
  vec2 d = seg.zw - seg.xy; float L = length(d);
  vec2 t = L > 1e-4 ? d / L : vec2(1.0, 0.0), n = vec2(-t.y, t.x);
  float ext = 3.0 * sigma;
  float s = -ext + corner.x * (L + 2.0 * ext), q = corner.y * ext;
  vec2 p = seg.xy + t * s + n * q;
  local = vec2(s, q); vE = energy; vL = L;
  vec2 c = p / res * 2.0 - 1.0;
  gl_Position = vec4(c.x, -c.y, 0, 1);
}`, `#version 300 es
precision highp float;
in vec2 local; in float vE; in float vL;
uniform float sigma, kStore;
out vec4 o;
float erf1(float x){ float x2 = x*x, a = 0.147; return sign(x) * sqrt(1.0 - exp(-x2 * (1.2732395 + a*x2) / (1.0 + a*x2))); }
void main(){
  float g = 2.5066283 * sigma;
  float across = exp(-local.y*local.y / (2.0*sigma*sigma)) / g;
  float along;
  if (vL < 0.05 * sigma) along = exp(-local.x*local.x / (2.0*sigma*sigma)) / g;
  else { float k = 1.4142136 * sigma; along = 0.5 * (erf1(local.x / k) - erf1((local.x - vL) / k)) / vL; }
  o = vec4(vE * across * along * kStore, 0, 0, 1);
}`);
const progDecay = compile(FS_VS, `#version 300 es
precision mediump float; out vec4 o; void main(){ o = vec4(0); }`);
const progDown = compile(FS_VS, `#version 300 es
precision highp float; in vec2 uv; uniform sampler2D src; uniform vec2 texel; out vec4 o;
void main(){
  float s = texture(src, uv + texel*vec2(-1,-1)).r + texture(src, uv + texel*vec2(1,-1)).r
          + texture(src, uv + texel*vec2(-1,1)).r + texture(src, uv + texel*vec2(1,1)).r;
  o = vec4(s * 0.25, 0, 0, 1);
}`);
const progBlur = compile(FS_VS, `#version 300 es
precision highp float; in vec2 uv; uniform sampler2D src; uniform vec2 dir; out vec4 o;
const float W[5] = float[5](0.2270270, 0.1945946, 0.1216216, 0.0540541, 0.0162162);
void main(){
  float s = texture(src, uv).r * W[0];
  for (int i = 1; i < 5; i++) s += (texture(src, uv + dir*float(i)).r + texture(src, uv - dir*float(i)).r) * W[i];
  o = vec4(s, 0, 0, 1);
}`);
const progOut = compile(FS_VS, `#version 300 es
precision highp float; in vec2 uv;
uniform sampler2D accum, bloom; uniform float G, bloomAmt, tube; uniform vec3 col, glass; uniform vec2 res;
uniform vec4 head;   // x, y (px), intensity, sigma
out vec4 o;
void main(){
  vec2 p = vec2(uv.x * res.x, (1.0 - uv.y) * res.y);
  float v = texture(accum, uv).r * G;
  float b = texture(bloom, uv).r * G * bloomAmt;
  float hd = length(p - head.xy); v += head.z * exp(-hd*hd / (2.0*head.w*head.w));
  vec3 c = 1.0 - exp(-(v + b) * col);
  c += glass;
  if (tube > 0.5) {
    float r = length(p - res*0.5) / (res.x*0.5);
    c *= mix(1.0, 0.7, smoothstep(0.55, 1.0, r));
    c *= smoothstep(1.0, 0.99, r);
  }
  o = vec4(c, 1);
}`);

const emptyVAO = gl.createVertexArray();
const segVAO = gl.createVertexArray();
gl.bindVertexArray(segVAO);
const cornerBuf = gl.createBuffer();
gl.bindBuffer(gl.ARRAY_BUFFER, cornerBuf);
gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, -1, 1, -1, 0, 1, 1, 1]), gl.STATIC_DRAW);
gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
const instBuf = gl.createBuffer();
gl.bindBuffer(gl.ARRAY_BUFFER, instBuf);
gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 4, gl.FLOAT, false, 20, 0); gl.vertexAttribDivisor(1, 1);
gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 1, gl.FLOAT, false, 20, 16); gl.vertexAttribDivisor(2, 1);
gl.bindVertexArray(null);

function makeFBO(w, h) {
  const tex = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, tex);
  gl.texImage2D(gl.TEXTURE_2D, 0, FMT.i, w, h, 0, gl.RGBA, FMT.t, null);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  const fb = gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
  gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
  gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT);
  return { fb, tex, w, h };
}
let accum = null, bloomA = null, bloomB = null;
function clearAccum() { if (!accum) return; gl.bindFramebuffer(gl.FRAMEBUFFER, accum.fb); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT); }

function pass(prog, target) {
  gl.useProgram(prog.p);
  gl.bindFramebuffer(gl.FRAMEBUFFER, target ? target.fb : null);
  gl.viewport(0, 0, target ? target.w : view.w, target ? target.h : view.h);
}
function bindTex(prog, name, tex, unit) {
  gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, tex); gl.uniform1i(prog.u[name], unit);
}

function render(decay, G, head) {
  const sigma = S.focus * view.spot / 250;
  gl.bindVertexArray(emptyVAO);
  gl.enable(gl.BLEND);
  // 1. decay what is already on the phosphor
  pass(progDecay, accum);
  gl.blendColor(0, 0, 0, decay); gl.blendFunc(gl.ZERO, gl.CONSTANT_ALPHA);
  gl.drawArrays(gl.TRIANGLES, 0, 3);
  // 2. add the beam
  if (segCount) {
    pass(progSeg, accum);
    gl.blendFunc(gl.ONE, gl.ONE);
    gl.uniform2f(progSeg.u.res, view.w, view.h); gl.uniform1f(progSeg.u.sigma, sigma); gl.uniform1f(progSeg.u.kStore, FMT.k);
    gl.bindVertexArray(segVAO);
    gl.bindBuffer(gl.ARRAY_BUFFER, instBuf);
    gl.bufferData(gl.ARRAY_BUFFER, segData.subarray(0, segCount * 5), gl.STREAM_DRAW);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, segCount);
    gl.bindVertexArray(emptyVAO);
  }
  gl.disable(gl.BLEND);
  // 3. glow: quarter resolution, separable blur
  pass(progDown, bloomA); bindTex(progDown, 'src', accum.tex, 0);
  gl.uniform2f(progDown.u.texel, 1 / view.w, 1 / view.h); gl.drawArrays(gl.TRIANGLES, 0, 3);
  for (let i = 0; i < 2; i++) {
    pass(progBlur, bloomB); bindTex(progBlur, 'src', bloomA.tex, 0);
    gl.uniform2f(progBlur.u.dir, 1 / bloomA.w, 0); gl.drawArrays(gl.TRIANGLES, 0, 3);
    pass(progBlur, bloomA); bindTex(progBlur, 'src', bloomB.tex, 0);
    gl.uniform2f(progBlur.u.dir, 0, 1 / bloomA.h); gl.drawArrays(gl.TRIANGLES, 0, 3);
  }
  // 4. to the screen
  pass(progOut, null);
  bindTex(progOut, 'accum', accum.tex, 0); bindTex(progOut, 'bloom', bloomA.tex, 1);
  const tube = isTube();
  gl.uniform1f(progOut.u.G, G / FMT.k); gl.uniform1f(progOut.u.bloomAmt, S.bloom * 1.6);
  gl.uniform1f(progOut.u.tube, tube ? 1 : 0);
  const col = phosphor().col;
  gl.uniform3fv(progOut.u.col, col);
  gl.uniform3fv(progOut.u.glass, col.map(c => (tube ? .01 : .007) + c * (tube ? .01 : .007)));
  gl.uniform2f(progOut.u.res, view.w, view.h);
  gl.uniform4f(progOut.u.head, head ? head.x : -1e4, head ? head.y : -1e4, head ? 6 : 0, sigma * 1.4);
  gl.drawArrays(gl.TRIANGLES, 0, 3);
}

// ---------------------------------------------------------------------------
// Layout and faceplate
// ---------------------------------------------------------------------------
const screenArea = document.getElementById('screenArea'), screenEl = document.getElementById('screen'), bezel = document.getElementById('bezel');
function layout() {
  const tube = isTube(), T = TUBES[S.display];
  bezel.classList.toggle('tube', tube);
  const r = screenArea.getBoundingClientRect(), pad = tube ? 50 : 42;   // bezel padding and a little air
  const aw = r.width - pad, ah = r.height - pad;
  let w, h;
  if (tube) { w = h = Math.max(200, Math.min(aw, ah)); }
  else { w = Math.max(250, Math.min(aw, ah * 1.25)); h = w / 1.25; }
  screenEl.style.width = w + 'px'; screenEl.style.height = h + 'px';
  const dpr = Math.min(2, devicePixelRatio || 1);
  view.dpr = dpr; view.w = Math.round(w * dpr); view.h = Math.round(h * dpr);
  view.cx = view.w / 2; view.cy = view.h / 2;
  // Scope: 8 × 10 divisions, ±1 (±2.5 V) = ±3.2 div, times the zoom. Tube: its millimetres (TUBES).
  if (tube) {
    const mm = view.w / 2 / T.r_mm;   // px per mm
    view.unit = T.x_mm * mm; view.unitY = T.y_mm * mm; view.spot = 25 * mm;   // the beam as wide as on the DG7-32
  } else { view.spot = view.h * .4; view.unit = view.unitY = view.spot * (view.zoom || 1); }   // zoom: the scope's V/div (pico.js: 0.5)
  for (const c of [glCanvas, ovCanvas]) { c.width = view.w; c.height = view.h; }
  accum = makeFBO(view.w, view.h);
  bloomA = makeFBO(Math.ceil(view.w / 4), Math.ceil(view.h / 4));
  bloomB = makeFBO(Math.ceil(view.w / 4), Math.ceil(view.h / 4));
  liveReset();
  drawFaceplate();
  document.getElementById('caption').textContent = (tube
    ? T.caption
    : 'Oscilloscope in XY mode · Z input for blanking · ') + phosphor().name;
}
function drawFaceplate() {
  const c = ovCanvas.getContext('2d'), W = view.w, H = view.h;
  c.clearRect(0, 0, W, H);
  if (S.display === 'scope') {
    const div = H / 8;
    c.strokeStyle = 'rgba(150,180,165,0.22)'; c.lineWidth = Math.max(1, view.dpr);
    c.beginPath();
    for (let i = 0; i <= 10; i++) { const x = Math.round(i * div) + .5; c.moveTo(x, 0); c.lineTo(x, H); }
    for (let i = 0; i <= 8; i++) { const y = Math.round(i * div) + .5; c.moveTo(0, y); c.lineTo(W, y); }
    for (let i = 0; i <= 50; i++) { const x = i * div / 5, t = i % 5 ? div * .06 : 0; c.moveTo(x, H / 2 - t); c.lineTo(x, H / 2 + t); }
    for (let i = 0; i <= 40; i++) { const y = i * div / 5, t = i % 5 ? div * .06 : 0; c.moveTo(W / 2 - t, y); c.lineTo(W / 2 + t, y); }
    c.stroke();
  } else {
    const g = c.createRadialGradient(W * .32, H * .28, 0, W * .32, H * .28, W * .55);
    g.addColorStop(0, 'rgba(255,255,255,0.06)'); g.addColorStop(1, 'rgba(255,255,255,0)');
    c.fillStyle = g; c.beginPath(); c.arc(W / 2, H / 2, W / 2, 0, TAU); c.fill();
  }
}
// Refit when the window or the area changes, e.g. when a scene's help text above the screen changes height
let layoutQueued = false;
new ResizeObserver(() => { if (!layoutQueued) { layoutQueued = true; requestAnimationFrame(() => { layoutQueued = false; layout(); }); } }).observe(screenArea);
