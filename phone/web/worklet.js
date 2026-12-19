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

// Plays what arrives. The safety distance to running dry (`margin`, `floor`) grows when the Wi-Fi
// stutters and shrinks again later. Too much waiting audio is played 4 % faster, which nobody hears on a cartoon voice.
class Playback extends AudioWorkletProcessor {
  constructor() {
    super();
    this.sampler = new Resampler(WIRE, sampleRate);
    this.ring = new Float32Array(1 << 19);      // 21 s
    this.written = this.sampler.half;
    this.at = 0;
    this.playing = false;
    this.wait = 0;
    this.margin = 0.05;                         // wait this long before (re)starting
    this.floor = 0.04;                          // and keep at least this much at the lowest moment
    this.low = Infinity;
    this.window = 0;
    this.speed = 1;
    this.fade = 0;
    this.dry = 0;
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
  process(_, outputs) {
    const out = outputs[0], first = out[0], n = first.length, mask = this.ring.length - 1;
    if (this.stopped) { speaker.level = 0; return false; }
    if (!this.playing && this.left() >= 1) {
      this.wait -= n / sampleRate;
      if (this.wait <= 0) { this.playing = true; this.low = Infinity; this.window = 0; }
    }
    let sum = 0;
    for (let i = 0; i < n; i++) {
      let v = 0;
      if (this.playing) {
        if (this.left() < 1) {                  // ran dry: start again with more distance
          this.playing = false;
          this.dry++;
          this.margin = Math.min(0.25, this.margin + 0.03);
          this.floor = Math.min(0.14, this.floor + 0.02);
          this.fade = 0;
        } else {
          this.fade = Math.min(1, this.fade + 1 / 128);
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
      this.low = Math.min(this.low, this.left() / WIRE);
      this.window += n / sampleRate;
      if (this.window > 1.5) {
        this.speed = this.low > this.floor + 0.015 ? 1.04 : 1;
        this.margin = Math.max(0.05, this.margin - 0.002);
        this.floor = Math.max(0.04, this.floor - 0.001);
        this.window = 0;
        this.low = Infinity;
      }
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
