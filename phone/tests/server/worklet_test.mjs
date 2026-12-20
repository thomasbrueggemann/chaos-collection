// Runs the audio-thread code in node: node worklet_test.mjs
// Checks pitch, loudness and cleanliness of both resamplers at every sample rate a phone may have, and the jitter buffer.
import { readFileSync } from 'node:fs';
const source = readFileSync(new URL('../../web/worklet.js', import.meta.url), 'utf8');
let failed = 0;
const check = (ok, text) => { if (!ok) failed++; console.log(ok ? 'ok  ' : 'FAIL', text); };

function load(sampleRate) {
  const classes = {};
  class Base { constructor() { this.port = { sent: [], postMessage: (m) => this.port.sent.push(m) }; } }
  new Function('sampleRate', 'AudioWorkletProcessor', 'registerProcessor', source)(sampleRate, Base, (n, c) => { classes[n] = c; });
  return classes;
}
// signal to everything-else ratio for a sine of known frequency, and its amplitude
function quality(x, f, rate) {
  let a = 0, b = 0, p = 0;
  const n = Math.floor(Math.floor(x.length * f / rate) * rate / f);
  for (let i = 0; i < n; i++) { const w = 2 * Math.PI * f * i / rate; a += x[i] * Math.cos(w); b += x[i] * Math.sin(w); p += x[i] * x[i]; }
  const amplitude = 2 * Math.hypot(a, b) / n, signal = amplitude ** 2 / 2, noise = Math.max(1e-12, p / n - signal);
  return { amplitude, snr: 10 * Math.log10(signal / noise) };
}

for (const rate of [48000, 44100, 24000, 16000]) {
  const { capture, playback } = load(rate);
  for (const f of [300, 3000]) {
    const c = new capture(), got = [];
    for (let k = 0; k < rate; k += 128) c.process([[Float32Array.from({ length: 128 }, (_, i) => 0.5 * Math.sin(2 * Math.PI * f * (k + i) / rate))]]);
    c.port.sent.forEach((m) => got.push(...new Int16Array(m.pcm)));
    const q = quality(got.slice(2400).map((v) => v / 32767), f, 24000);
    check(Math.abs(got.length - 24000) < 600 && q.snr > 40 && Math.abs(q.amplitude - 0.5) < 0.03, `microphone ${rate} Hz, ${f} Hz tone: ${got.length} samples, ${q.snr.toFixed(0)} dB clean, level ${q.amplitude.toFixed(3)}`);

    const p = new playback(), out = [];
    const frame = 3200, send = (n) => p.port.onmessage({ data: Int16Array.from({ length: frame }, (_, i) => 16000 * Math.sin(2 * Math.PI * f * (n * frame + i) / 24000)).buffer });
    for (let k = 0, sent = 0; k < rate * 2; k += 128) {
      if (k / rate >= sent * frame / 24000) send(sent++);
      const o = [new Float32Array(128)];
      p.process([], [o]); out.push(...o[0]);
    }
    const r = quality(out.slice(Math.round(rate * 0.5), Math.round(rate * 1.5)), f, rate);
    check(p.dry === 0 && r.snr > 38 && Math.abs(r.amplitude - 0.488) < 0.03, `speaker    ${rate} Hz, ${f} Hz tone: ran dry ${p.dry}x, ${r.snr.toFixed(0)} dB clean, level ${r.amplitude.toFixed(3)}`);
  }
}

// frames that come up to 60 ms late: the buffer has to learn, and the delay must stay small
{
  const { playback } = load(48000);
  const p = new playback();
  let seed = 7; const random = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  const due = Array.from({ length: 300 }, (_, n) => n * 3200 / 24000 + random() * 0.06);
  let late = 0;
  for (let t = 0, n = 0; t < 40; t += 128 / 48000) {
    while (n < 300 && due[n] <= t) { p.port.onmessage({ data: new Int16Array(3200).buffer }); n++; }
    const before = p.dry;
    p.process([], [[new Float32Array(128)]]);
    if (t > 10 && t < 39) late += p.dry - before;
  }
  check(late <= 2, `stuttering line: ran dry ${late}x in 29 s after settling, safety margin ${(p.margin * 1000).toFixed(0)} ms`);
}
// home Wi-Fi: every few seconds nothing arrives for 200 ms, then everything at once
{
  const { playback } = load(48000);
  const p = new playback();
  let dry = 0;
  for (let t = 0, n = 0; t < 39; t += 128 / 48000) {
    const stalled = t % 3 > 1 && t % 3 < 1.2;
    while (!stalled && n < 300 && n * 3200 / 24000 <= t) { p.port.onmessage({ data: new Int16Array(3200).buffer }); n++; }
    p.process([], [[new Float32Array(128)]]);
    dry = p.dry;
  }
  check(dry === 0, `pauses of 200 ms in the Wi-Fi: ran dry ${dry}x`);
}
// a pile of audio must shrink by itself
{
  const { playback } = load(48000);
  const p = new playback();
  for (let i = 0; i < 12; i++) p.port.onmessage({ data: new Int16Array(3200).buffer });
  let sent = 12;
  for (let t = 0; t < 40; t += 128 / 48000) {
    if (t > (sent - 12) * 3200 / 24000) { p.port.onmessage({ data: new Int16Array(3200).buffer }); sent++; }
    p.process([], [[new Float32Array(128)]]);
  }
  check(p.left() / 24000 < 0.35 && p.dry === 0, `1.6 s of backlog went down to ${(p.left() / 24).toFixed(0)} ms`);
}
// a line that stops short: the sound fades out over a few milliseconds instead of being cut, and comes back softly
{
  const { playback } = load(48000);
  const p = new playback(), out = [];
  const frame = (n) => Int16Array.from({ length: 3200 }, (_, i) => 20000 * Math.sin(2 * Math.PI * 300 * (n * 3200 + i) / 24000)).buffer;
  p.port.onmessage({ data: frame(0) }); p.port.onmessage({ data: frame(1) });
  for (let t = 0; t < 0.6; t += 128 / 48000) { const o = [new Float32Array(128)]; p.process([], [o]); out.push(...o[0]); }
  p.port.onmessage({ data: frame(2) });          // 0.3 s late
  for (let t = 0; t < 0.6; t += 128 / 48000) { const o = [new Float32Array(128)]; p.process([], [o]); out.push(...o[0]); }
  let biggest = 0;
  for (let i = 1; i < out.length; i++) biggest = Math.max(biggest, Math.abs(out[i] - out[i - 1]));
  const slope = 2 * Math.PI * 300 / 48000 * 0.61;          // the steepest a 300 Hz tone of this level can be
  check(p.dry >= 1 && biggest < slope * 1.5, `underrun: largest step between samples ${biggest.toFixed(3)} (a plain tone: ${slope.toFixed(3)}), no click`);
}
process.exit(failed ? 1 : 0);
