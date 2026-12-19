// Every sound of the page: the ringtone, the toys, and the two directions of a call.
// Nothing is loaded, everything is calculated here.

let ctx = null, master = null, workletReady = null;
const ringer = document.getElementById('ringer');
const rand = (a, b) => a + Math.random() * (b - a);

// iOS: tells the system what the sound is for. "playback" ignores the silent switch.
function session(type) {
  try { if (navigator.audioSession) navigator.audioSession.type = type; } catch { /* older Safari */ }
}

function wav(samples, rate) {
  const bytes = new DataView(new ArrayBuffer(44 + samples.length * 2));
  const text = (at, s) => [...s].forEach((c, i) => bytes.setUint8(at + i, c.charCodeAt(0)));
  text(0, 'RIFF'); bytes.setUint32(4, 36 + samples.length * 2, true); text(8, 'WAVEfmt ');
  bytes.setUint32(16, 16, true); bytes.setUint16(20, 1, true); bytes.setUint16(22, 1, true);
  bytes.setUint32(24, rate, true); bytes.setUint32(28, rate * 2, true); bytes.setUint16(32, 2, true);
  bytes.setUint16(34, 16, true); text(36, 'data'); bytes.setUint32(40, samples.length * 2, true);
  samples.forEach((v, i) => bytes.setInt16(44 + i * 2, Math.max(-1, Math.min(1, v)) * 32767, true));
  return new Blob([bytes], { type: 'audio/wav' });
}

// An old telephone: a clapper hammering between two small brass bells, ring-ring, pause.
export function ringSamples(rate = 32000) {
  const gong = (base, seed) => {
    const modes = [[1, 1, 7], [2.006, 0.55, 9], [2.71, 0.8, 11], [3.93, 0.42, 15], [5.18, 0.5, 19], [6.62, 0.22, 26], [8.2, 0.12, 34]];
    const hit = new Float32Array(Math.round(rate * 0.75));
    modes.forEach(([ratio, loud, decay], m) => {
      const f = base * ratio, beat = 1 + 0.0016 * (m + 1);
      if (f * beat > rate * 0.47) return;
      for (let i = 0; i < hit.length; i++) {
        const t = i / rate, e = loud * Math.exp(-decay * t);
        hit[i] += e * (Math.sin(6.28318 * f * t + seed + m) + 0.6 * Math.sin(6.28318 * f * beat * t));
      }
    });
    for (let i = 0; i < rate * 0.004; i++) hit[i] += (Math.sin(i * 12.9898 * (seed + 1)) * 43758.5453 % 1) * 1.4 * (1 - i / (rate * 0.004));
    return hit;
  };
  const bells = [gong(1180, 0.3), gong(1425, 1.7)];
  const out = new Float32Array(Math.round(rate * 2.8));
  let strike = 0;
  for (const start of [0.01, 0.62]) {
    for (let t = 0; t < 0.42; t += 0.0225) {
      const hit = bells[strike & 1], at = Math.round((start + t + 0.0012 * Math.sin(strike * 5.1)) * rate);
      const loud = (0.85 + 0.15 * Math.sin(strike * 2.3)) * Math.min(1, 0.55 + t * 6);
      for (let i = 0; i < hit.length && at + i < out.length; i++) out[at + i] += hit[i] * loud;
      strike++;
    }
  }
  let top = 0;
  for (const v of out) top = Math.max(top, Math.abs(v));
  const edge = Math.round(rate * 0.03);
  for (let i = 0; i < out.length; i++) {
    out[i] = Math.tanh(out[i] / top * 2.6) * 0.92;                  // loud on a tiny speaker
    if (out.length - i < edge) out[i] *= (out.length - i) / edge;    // loops without a click
  }
  return out;
}

let ringUrl = null, silentUrl = null, spare = null;

// Must run inside a tap. Wakes up both ways of making sound.
export async function unlock() {
  session('playback');
  if (!ctx) {
    ctx = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: 'interactive' });
    master = ctx.createDynamicsCompressor();
    master.threshold.value = -10;
    master.connect(ctx.destination);
    // iOS suspends the context after a real phone call, Siri or a lock; any touch brings it back
    document.addEventListener('pointerdown', wake, true);
    document.addEventListener('visibilitychange', wake);
  }
  const running = ctx.resume();
  silentUrl = silentUrl || URL.createObjectURL(wav(new Float32Array(800), 8000));
  ringer.src = silentUrl;                                            // the same element may ring later without a tap
  ringer.loop = false;
  const playing = ringer.play().catch(() => {});
  if (!ringUrl) setTimeout(() => { ringUrl = URL.createObjectURL(wav(ringSamples(), 32000)); }, 60);
  await Promise.race([Promise.allSettled([running, playing]), new Promise((r) => setTimeout(r, 1500))]);
}

function wake() {
  if (ctx && ctx.state !== 'running' && ctx.state !== 'closed' && document.visibilityState === 'visible') ctx.resume().catch(() => {});
}

// A media element is the most dependable ringer: it ignores the iPhone's silent switch and plays in the background.
export async function ring(on) {
  clearTimeout(ring.again);
  if (!on) {
    ringer.pause();
    if (spare) { spare.stop(); spare = null; }
    if (navigator.vibrate) navigator.vibrate(0);
    return;
  }
  const shake = () => {
    try { navigator.vibrate && navigator.vibrate([420, 190, 420]); } catch { /* not allowed yet */ }
    ring.again = setTimeout(shake, 2800);
  };
  shake();
  session('playback');
  ringUrl = ringUrl || URL.createObjectURL(wav(ringSamples(), 32000));
  if (ringer.src !== ringUrl) ringer.src = ringUrl;
  ringer.loop = true;
  ringer.currentTime = 0;
  try { await ringer.play(); } catch (problem) {
    if (problem.name === 'AbortError' || !ctx || spare) return;      // stopped again meanwhile
    const samples = ringSamples(), buffer = ctx.createBuffer(1, samples.length, 32000);
    buffer.copyToChannel(samples, 0);
    spare = ctx.createBufferSource();
    spare.buffer = buffer; spare.loop = true;
    spare.connect(master); spare.start();
  }
}

// ---------------------------------------------------------------- toys
function tone(type, f0, at, length, volume, shape) {
  const o = ctx.createOscillator(), g = ctx.createGain();
  o.type = type; o.frequency.setValueAtTime(f0, at);
  g.gain.setValueAtTime(0, at);
  g.gain.linearRampToValueAtTime(volume, at + 0.012);
  g.gain.setValueAtTime(volume, at + length * 0.7);
  g.gain.linearRampToValueAtTime(0, at + length);
  o.connect(g); o.start(at); o.stop(at + length + 0.02);
  if (shape) shape(o, g);
  return g;
}
function filter(type, f, q) { const b = ctx.createBiquadFilter(); b.type = type; b.frequency.value = f; b.Q.value = q; return b; }
function noise(at, length, volume) {
  const buffer = ctx.createBuffer(1, Math.ceil(ctx.sampleRate * length), ctx.sampleRate), d = buffer.getChannelData(0);
  for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
  const s = ctx.createBufferSource(), g = ctx.createGain();
  s.buffer = buffer; g.gain.setValueAtTime(volume, at); g.gain.exponentialRampToValueAtTime(0.001, at + length);
  s.connect(g); s.start(at);
  return g;
}

const TOYS = {
  fart(at) {
    const length = rand(0.45, 1.1), low = rand(62, 95), f = filter('lowpass', 700, 4);
    tone('sawtooth', low * 1.5, at, length, 0.9, (o) => {
      for (let t = 0; t < length; t += 0.05) o.frequency.linearRampToValueAtTime(low * rand(0.8, 1.5) * (1 + 0.35 * t / length), at + t);
    }).connect(f);
    f.frequency.linearRampToValueAtTime(rand(260, 900), at + length);
    const flap = ctx.createGain(), lfo = ctx.createOscillator(), depth = ctx.createGain();
    flap.gain.value = 0.55; depth.gain.value = 0.5; lfo.type = 'square';
    lfo.frequency.setValueAtTime(rand(22, 34), at); lfo.frequency.linearRampToValueAtTime(rand(9, 16), at + length);
    lfo.connect(depth).connect(flap.gain); lfo.start(at); lfo.stop(at + length);
    f.connect(flap).connect(master);
  },
  honk(at) {
    for (const [late, p] of Math.random() < 0.5 ? [[0, 1]] : [[0, 1], [0.24, 0.92]]) {
      const base = rand(290, 350) * p, mix = ctx.createGain();
      tone('sawtooth', base * 0.8, at + late, 0.2, 0.8, (o) => { o.frequency.linearRampToValueAtTime(base * 1.15, at + late + 0.05); o.frequency.linearRampToValueAtTime(base * 0.85, at + late + 0.2); }).connect(mix);
      tone('square', base * 0.81, at + late, 0.2, 0.3).connect(mix);
      for (const [f, g] of [[950, 1.6], [1750, 1.2], [2900, 0.5]]) { const b = filter('bandpass', f, 5), v = ctx.createGain(); v.gain.value = g; mix.connect(b).connect(v).connect(master); }
    }
  },
  boing(at) {
    const base = rand(150, 260);
    tone('triangle', base, at, 0.95, 0.9, (o, g) => {
      for (let t = 0; t < 0.95; t += 0.02) o.frequency.linearRampToValueAtTime(base * (1 + 0.9 * Math.exp(-2.4 * t) * Math.sin(t * 44) + 0.5 * t), at + t);
      g.gain.cancelScheduledValues(at); g.gain.setValueAtTime(0.9, at + 0.01); g.gain.exponentialRampToValueAtTime(0.01, at + 0.95);
    }).connect(master);
  },
  burp(at) {
    const length = rand(0.4, 0.8), mix = ctx.createGain();
    tone('sawtooth', 105, at, length, 1, (o) => { for (let t = 0; t < length; t += 0.03) o.frequency.linearRampToValueAtTime(rand(85, 125) - 30 * t, at + t); }).connect(mix);
    for (const [a, b, g] of [[420, 760, 1.8], [1150, 900, 1]]) {
      const f = filter('bandpass', a, 4), v = ctx.createGain(); v.gain.value = g;
      f.frequency.linearRampToValueAtTime(b, at + length * 0.6); f.frequency.linearRampToValueAtTime(a * 0.8, at + length);
      mix.connect(f).connect(v).connect(master);
    }
  },
  splat(at) {
    const f = filter('lowpass', 2600, 2);
    noise(at, 0.22, 1).connect(f); f.frequency.exponentialRampToValueAtTime(200, at + 0.2); f.connect(master);
    tone('sine', 420, at, 0.22, 0.9, (o) => o.frequency.exponentialRampToValueAtTime(60, at + 0.18)).connect(master);
    tone('sine', 900, at + 0.28, 0.07, 0.35, (o) => o.frequency.exponentialRampToValueAtTime(1900, at + 0.34)).connect(master);
  },
  pickup(at) { tone('square', 520, at, 0.07, 0.25).connect(master); tone('square', 780, at + 0.08, 0.1, 0.25).connect(master); },
  hangup(at) { for (const i of [0, 1, 2]) tone('square', 400 - i * 60, at + i * 0.16, 0.1, 0.22).connect(master); },
  yay(at) { [523, 659, 784, 1047].forEach((f, i) => tone('triangle', f, at + i * 0.08, 0.16, 0.5).connect(master)); },
};
export function toy(name) {
  if (!ctx) return;
  wake();
  TOYS[name](ctx.currentTime + 0.01);
}

// ---------------------------------------------------------------- microphone and call
const WANT = { audio: { echoCancellation: true, noiseSuppression: true, autoGainControl: true, channelCount: 1 }, video: false };

// Asks for the microphone once, at the start, and lets go of it again: it is only on during calls.
export async function askMic() {
  if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) throw new DOMException('no microphone here', 'NotSupportedError');
  session('play-and-record');           // with "playback" Safari may refuse the microphone
  try {
    const stream = await navigator.mediaDevices.getUserMedia(WANT);
    stream.getTracks().forEach((t) => t.stop());
  } finally { session('playback'); }
}

export class CallAudio {
  constructor({ onPcm, onLevel, onMouth, onMic }) {
    this.on = { onPcm, onLevel, onMouth, onMic };
    this.delay = 100;                   // ms between arriving here and being heard
    this.early = [];
    this.open = true;
  }
  async start(withMic) {
    if (!ctx) return;
    wake();
    if (!workletReady) workletReady = ctx.audioWorklet.addModule('worklet.js').catch((e) => { workletReady = null; throw e; });
    const loading = workletReady;
    const mic = withMic ? this.startMic(loading) : Promise.resolve();
    await loading;
    if (!this.open) return;
    this.player = new AudioWorkletNode(ctx, 'playback', { numberOfInputs: 0, outputChannelCount: [1] });
    this.player.port.onmessage = ({ data }) => {
      this.delay = data.waiting * 1000 + ((ctx.outputLatency || ctx.baseLatency || 0.02) * 1000);
      this.dry = data.dry;
      this.on.onMouth(data.level);
    };
    this.player.connect(ctx.destination);
    this.early.forEach((b) => this.play(b));
    this.early = [];
    await mic;
  }
  async startMic(loading) {
    session('play-and-record');
    let stream;
    try { stream = await navigator.mediaDevices.getUserMedia(WANT); } catch { this.on.onMic(false); return; }
    await loading;
    if (!this.open) { stream.getTracks().forEach((t) => t.stop()); return; }
    this.stream = stream;
    const track = stream.getAudioTracks()[0];
    track.onended = () => this.on.onMic(false);         // a real phone call took it, or it was switched off
    this.source = ctx.createMediaStreamSource(stream);
    this.capture = new AudioWorkletNode(ctx, 'capture', { numberOfInputs: 1, numberOfOutputs: 1, channelCount: 1, channelCountMode: 'explicit' });
    this.capture.port.onmessage = ({ data }) => { if (this.open && !this.muted) { this.on.onPcm(data.pcm); this.on.onLevel(data.level); } };
    this.source.connect(this.capture);
    this.hush = ctx.createGain(); this.hush.gain.value = 0;             // keeps the node running, stays silent
    this.capture.connect(this.hush).connect(ctx.destination);
    wake();                                             // switching the route can pause the context on iOS
    this.on.onMic(true);
  }
  async retryMic() { this.stopMic(); await this.startMic(workletReady); }
  play(buffer) {
    if (!this.open) return;
    if (!this.player) { if (this.early.length < 80) this.early.push(buffer); return; }
    this.player.port.postMessage(buffer, [buffer]);
  }
  stopMic() {
    if (this.capture) { this.capture.port.postMessage('stop'); this.capture.disconnect(); this.source.disconnect(); this.hush.disconnect(); this.capture = null; }
    if (this.stream) { this.stream.getTracks().forEach((t) => { t.onended = null; t.stop(); }); this.stream = null; }
  }
  stop() {
    this.open = false;
    this.stopMic();
    if (this.player) { this.player.port.postMessage('stop'); this.player.disconnect(); this.player = null; }
    session('playback');
  }
}
