// The camera for calls that ask for a photo of the TV. The picture is looked at right here and stays here: nothing of
// it is ever sent. Only the choice it stands for goes out, as if the picture's button had been tapped.
const SIDE = 48;            // the middle of the view, shrunk to this many pixels, is all that gets looked at
const HUES = [[338, 382], [85, 172], [192, 262]];       // red, green, blue: wide, because every TV and every camera is different

// Which of the three colours fills the middle of the picture? -1: none of them clearly does.
export function whichColour(pixels) {
  const votes = [0, 0, 0];
  let count = 0;
  for (let i = 0; i < pixels.length; i += 4) {
    const r = pixels[i], g = pixels[i + 1], b = pixels[i + 2], top = Math.max(r, g, b), low = Math.min(r, g, b);
    count++;
    if (top < 50 || (top - low) / top < 0.42) continue;         // dark, grey or white
    const d = top - low, hue = 60 * (top === r ? (g - b) / d : top === g ? 2 + (b - r) / d : 4 + (r - g) / d);
    HUES.forEach(([from, to], k) => { const h = (hue + 360) % 360; if ((h >= from && h <= to) || (h + 360 >= from && h + 360 <= to)) votes[k]++; });
  }
  const order = [0, 1, 2].sort((a, b) => votes[b] - votes[a]);
  return votes[order[0]] > count * 0.28 && votes[order[0]] > votes[order[1]] * 1.6 ? order[0] : -1;
}

export class Camera {
  constructor(video, onSee) {
    this.video = video; this.onSee = onSee; this.seen = -1; this.last = -1; this.times = 0;
    this.small = document.createElement('canvas');
    this.small.width = this.small.height = SIDE;
    this.pen = this.small.getContext('2d', { willReadFrequently: true });
  }
  // Throws if there is no camera or it may not be used.
  async start() {
    const stream = await navigator.mediaDevices.getUserMedia({ audio: false, video: { facingMode: { ideal: 'environment' }, width: { ideal: 1280 } } });
    if (this.closed) { stream.getTracks().forEach((t) => t.stop()); return; }
    this.stream = stream;
    this.video.srcObject = stream;
    await this.video.play();
    this.timer = setInterval(() => this.look(), 140);
  }
  look() {
    const w = this.video.videoWidth, h = this.video.videoHeight;
    if (!w) return;
    const side = Math.min(w, h) * 0.42;
    this.pen.drawImage(this.video, (w - side) / 2, (h - side) / 2, side, side, 0, 0, SIDE, SIDE);
    const now = whichColour(this.pen.getImageData(0, 0, SIDE, SIDE).data);
    this.times = now === this.last ? this.times + 1 : 1;
    this.last = now;
    if (this.times >= 2 && now !== this.seen) { this.seen = now; this.onSee(now); }     // twice the same: no flicker
  }
  // The photo itself, as a canvas for the front page.
  snap() {
    const w = this.video.videoWidth, h = this.video.videoHeight, out = document.createElement('canvas');
    const wide = Math.min(w, h * 1.4), high = wide / 1.4;
    out.width = 700; out.height = 500;
    out.getContext('2d').drawImage(this.video, (w - wide) / 2, (h - high) / 2, wide, high, 0, 0, 700, 500);
    return out;
  }
  stop() {
    this.closed = true;
    clearInterval(this.timer);
    if (this.stream) this.stream.getTracks().forEach((t) => t.stop());
    this.stream = null;
    this.video.srcObject = null;
  }
}
