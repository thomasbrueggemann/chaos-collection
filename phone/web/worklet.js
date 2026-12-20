// Both directions of a call, on the audio thread. The wire is always 24 kHz mono s16; the phone's own rate can be
// anything (48000 and 44100 are usual, a Bluetooth headset may bring 16000 or 24000).
const WIRE = 24000;

// Windowed-sinc interpolation: works for any pair of rates and for slightly changing speed.
class Resampler {
  constructor(from, to) {
    this.step = from / to;
    const cut = Math.min(1, to / from) * 0.94;
    this.half = Math.ceil(10 / Math.min(1, to / from));
    this.phases = 64;
    const taps = this.half * 2;
    this.table = new Float32Array((this.phases + 1) * taps);
    for (let p = 0; p <= this.phases; p++) {
      let sum = 0;
      for (let i = 0; i < taps; i++) {
        const x = i - this.half + 1 - p / this.phases;
        const w = Math.abs(x) >= this.half ? 0 : 0.5 + 0.5 * Math.cos(Math.PI * x / this.half);
        const s = x === 0 ? cut : Math.sin(Math.PI * x * cut) / (Math.PI * x);
        sum += this.table[p * taps + i] = s * w;
      }
      for (let i = 0; i < taps; i++) this.table[p * taps + i] /= sum;
    }
  }
  // value at position `at` (samples) of a ring buffer whose length is a power of two
  read(ring, mask, at) {
    const whole = Math.floor(at), taps = this.half * 2;
    const row = Math.round((at - whole) * this.phases) * taps;
    let out = 0;
    for (let i = 0; i < taps; i++) out += ring[(whole - this.half + 1 + i) & mask] * this.table[row + i];
    return out;
  }
}

// What the loudspeaker plays right now; the microphone side uses it to push its own echo down.
const speaker = { level: 0 };

class Capture extends AudioWorkletProcessor {
  constructor() {
    super();
    this.sampler = new Resampler(sampleRate, WIRE);
    this.ring = new Float32Array(8192);
    this.written = 0;
    this.at = this.sampler.half;
    this.out = new Int16Array(480);             // 20 ms
    this.filled = 0;
    this.power = 0;
    this.gain = 1;
    this.port.onmessage = (e) => { if (e.data === 'stop') this.stopped = true; };
  }
  process(inputs) {
    const input = inputs[0][0];
    if (this.stopped) return false;
    if (!input) return true;
    const mask = this.ring.length - 1;
    let sum = 0;
    for (let i = 0; i < input.length; i++) {
      this.ring[this.written++ & mask] = input[i];
      sum += input[i] * input[i];
    }
    // The browser's echo canceller does the real work. This only lowers what is clearly weaker than the
    // loudspeaker, gently enough that a child talking over the character still gets through.
    const rms = Math.sqrt(sum / input.length);
    const echo = speaker.level > 0.02 && rms < speaker.level * 0.25;
    const goal = echo ? 0.35 : 1;
    this.gain += (goal - this.gain) * (goal > this.gain ? 0.5 : 0.08);
    while (this.at + this.sampler.half < this.written) {
      const v = this.sampler.read(this.ring, mask, this.at) * this.gain;
      this.at += this.sampler.step;
      this.power += v * v;
      this.out[this.filled++] = Math.max(-32768, Math.min(32767, Math.round(v * 32767)));
      if (this.filled === this.out.length) {
        const pcm = this.out.buffer;
        this.port.postMessage({ pcm, level: Math.sqrt(this.power / this.filled) }, [pcm]);
        this.out = new Int16Array(480);
        this.filled = 0;
        this.power = 0;
      }
    }
    return true;
  }
}

// Plays what arrives. `margin` is the reserve kept between arriving and playing: it is also the delay this adds. It
// grows when the Wi-Fi stutters (never above MOST) and shrinks again later. A phone on home Wi-Fi
// regularly gets nothing for 100 to 200 ms, so a quarter of a second is the least; nobody notices that in a chat. If the line still
// runs dry, the sound fades out and in over a few milliseconds instead of being cut. Too much waiting audio is
// removed where nobody hears it: from silence between words first, then by a very slow, tiny speed-up (2 %, which
// takes half a second to reach, so that no pitch step can be heard on a cartoon voice).
const MOST = 0.5, LEAST = 0.25, FADE = 0.006, SKIP = 0.02;

class Playback extends AudioWorkletProcessor {
  constructor() {
    super();
    this.sampler = new Resampler(WIRE, sampleRate);
    this.ring = new Float32Array(1 << 19);      // 21 s
    this.written = this.sampler.half;
    this.at = 0;
    this.playing = false;
    this.wait = 0;
    this.margin = LEAST;                        // wait this long before (re)starting, and keep this much in reserve
    this.low = Infinity;
    this.window = 0;
    this.speed = 1;
    this.fade = 0;
    this.fadeLen = Math.max(32, Math.round(FADE * sampleRate));
    this.dry = 0;
    this.skipped = 0;
    this.extra = 0;                             // reserve beyond `margin` seen at the lowest moment of the last second and a half
    this.drain = false;
    this.report = 0;
    this.peak = 0;
    this.port.onmessage = (e) => {
      if (e.data === 'stop') { this.stopped = true; return; }
      if (e.data === 'clear') { this.at = this.written - this.sampler.half; this.playing = false; return; }
      const pcm = new Int16Array(e.data);
      const mask = this.ring.length - 1;
      if (this.written - this.at + pcm.length > this.ring.length - 64) return;
      const idle = !this.playing && this.left() < 1;
      for (let i = 0; i < pcm.length; i++) this.ring[this.written++ & mask] = pcm[i] / 32768;
      if (idle) this.wait = this.margin;
    };
  }
  left() { return this.written - this.sampler.half - this.at; }       // playable samples waiting
  // 20 ms ahead of the read position nearly silent? Then it is safe to jump over them.
  quietAhead() {
    const mask = this.ring.length - 1, n = Math.round(SKIP * WIRE);
    if (this.left() < n + 2 * this.sampler.half) return false;
    for (let i = 0; i < n; i += 4) if (Math.abs(this.ring[(Math.floor(this.at) + i) & mask]) > 0.006) return false;
    return true;
  }
  process(_, outputs) {
    const out = outputs[0], first = out[0], n = first.length, mask = this.ring.length - 1;
    if (this.stopped) { speaker.level = 0; return false; }
    if (!this.playing && this.left() >= 1) {
      this.wait -= n / sampleRate;
      if (this.wait <= 0) { this.playing = true; this.low = Infinity; this.window = 0; this.fade = 0; }
    }
    let sum = 0;
    for (let i = 0; i < n; i++) {
      let v = 0;
      if (this.playing) {
        const left = this.left();
        if (left < 1) {                         // ran dry (the sound has faded out by now): start again with more reserve
          this.playing = false;
          this.dry++;
          this.margin = Math.min(MOST, this.margin + 0.08);
          this.fade = 0;
        } else {
          // gets quieter by itself when the end of what is there comes close
          const want = Math.min(1, left / (this.sampler.step * this.speed * this.fadeLen));
          this.fade = this.fade < want ? Math.min(want, this.fade + 1 / this.fadeLen) : Math.max(want, this.fade - 1 / this.fadeLen);
          v = this.sampler.read(this.ring, mask, this.at) * this.fade;
          this.at += this.sampler.step * this.speed;
        }
      }
      first[i] = v;
      sum += v * v;
    }
    for (let c = 1; c < out.length; c++) out[c].set(first);
    const rms = Math.sqrt(sum / n);
    speaker.level = Math.max(rms, speaker.level * 0.985);     // falls over ~200 ms, like a room
    this.peak = Math.max(this.peak, rms);

    if (this.playing) {
      const waiting = this.left() / WIRE;
      this.low = Math.min(this.low, waiting);
      this.window += n / sampleRate;
      // more in reserve than wanted: jump over a quiet stretch (once per block at most)
      if (this.extra >= SKIP && this.quietAhead()) { this.at += Math.round(SKIP * WIRE); this.extra -= SKIP; this.skipped++; }
      if (this.window > 1.5) {
        this.margin = Math.max(LEAST, this.margin - 0.004);
        this.window = 0;
        this.extra = Math.max(0, this.low - this.margin - 0.02);
        this.drain = this.extra > 0.05;
        this.low = Infinity;
      }
      // a tiny speed-up while there is far too much, approached slowly
      const goal = this.drain ? 1.02 : 1;
      this.speed += Math.max(-1, Math.min(1, (goal - this.speed) * 40)) * 0.04 * n / sampleRate;
    }
    this.report += n;
    if (this.report > sampleRate / 30) {
      this.report = 0;
      this.port.postMessage({ level: this.peak, waiting: Math.max(0, this.left()) / WIRE, dry: this.dry, margin: this.margin });
      this.peak = 0;
    }
    return true;
  }
}

registerProcessor('capture', Capture);
registerProcessor('playback', Playback);
