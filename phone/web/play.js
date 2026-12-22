// Between calls the phone helps out: four gadgets for the street, and a stick when a mini game is on.
const $ = (id) => document.getElementById(id);
const K = 'stroke="#1b1433" stroke-width="6" stroke-linejoin="round" stroke-linecap="round"';
const svg = (art) => `<svg viewBox="0 0 100 100" aria-hidden="true">${art}</svg>`;
const STAR = svg(`<path d="M50 6 L63 36 L95 39 L71 60 L79 92 L50 75 L21 92 L29 60 L5 39 L37 36Z" ${K}/>`);
const GADGETS = [
  ['honk', 1, '#ff6b8b', svg(`<path d="M12 40 H30 L70 14 V86 L30 60 H12Z" fill="#ffdf3f" ${K}/><path d="M82 34 L94 26 M84 50 H97 M82 66 L94 74" fill="none" ${K}/>`)],
  ['rain', 2, '#3b8de8', svg(`<path d="M24 58 C4 56 6 32 26 34 C30 12 62 10 68 30 C92 26 98 56 76 58Z" fill="#fff" ${K}/><path d="M28 72 L22 88 M50 72 L44 92 M72 72 L66 88" fill="none" ${K}/>`)],
  ['drop', 2, '#33c168', svg(`<path d="M10 42 C12 2 88 2 90 42 C78 34 66 34 60 42 C54 34 46 34 40 42 C32 34 22 34 10 42Z" fill="#ff6b8b" ${K}/><path d="M10 42 L38 68 M90 42 L62 68 M50 40 V66" fill="none" ${K}/><rect x="33" y="66" width="34" height="28" rx="4" fill="#d8a05c" ${K}/>`)],
  ['disco', 3, '#8f62e0', svg(`<path d="M50 2 V18" ${K}/><circle cx="50" cy="54" r="35" fill="#dfe6ff" ${K}/><path d="M16 46 H84 M16 64 H84 M50 19 C30 34 30 74 50 89 M50 19 C70 34 70 74 50 89" fill="none" ${K}/><path d="M88 8 V24 M80 16 H96" ${K}/>`)],
];
const ITEMS = { turbo: '🥫', banana: '🍌', horn: '📯' };

export class Play {
  constructor(send, { toy, word, buzz }) {
    this.send = send; this.toy = toy; this.word = word; this.buzz = buzz;
    this.now = { mode: 'off' };
    this.x = this.y = 0; this.a = false; this.joined = -1; this.touched = 0; this.sentAt = 0; this.finger = null;
    $('stars').innerHTML = `<i>${STAR}</i>`.repeat(5);
    $('gadgets').append(...GADGETS.map(([id, cost, color, art]) => {
      const b = document.createElement('button');
      b.type = 'button'; b.className = 'gadget'; b.dataset.id = id; b.style.background = color; b.innerHTML = art;
      const label = document.createElement('span'), price = document.createElement('em');
      label.textContent = word('gadgets')[id]; price.textContent = '★'.repeat(cost); price.setAttribute('aria-label', `${cost} stars`);
      b.append(label, price);
      b.onclick = () => this.use(id, cost);
      return b;
    }));
    this.hint('helpHint');
    this.controls();
    setInterval(() => this.beat(), 50);
  }

  home() { return this.now.mode === 'street' ? 'street' : this.now.mode === 'mini' ? 'mini' : 'idle'; }

  shown(state) { this.state = state; if (state !== 'mini') this.release(); }

  hint(key) { $('gadget-hint').textContent = this.word(key); }

  set(play) {
    if (!play || typeof play.mode !== 'string') return;
    const was = this.now; this.now = play;
    if (play.mode === 'street') {
      [...$('stars').children].forEach((s, i) => s.classList.toggle('on', i < play.energy));
      $('stars').setAttribute('aria-label', `${play.energy} / 5`);
      GADGETS.forEach(([, cost], i) => $('gadgets').children[i].classList.toggle('poor', play.wait || play.energy < cost));
      if (was.mode !== 'street' || was.wait !== play.wait) this.hint(play.wait ? 'helpWait' : 'helpHint');
    } else if (play.mode === 'mini') {
      const fresh = was.mode !== 'mini' || was.game !== play.game;
      if (fresh) { this.release(); this.joined = -1; this.buzz([60, 40, 60]); this.toy('boing'); }
      $('mini-name').textContent = play.name;
      $('mini-rule').textContent = play.phase === 'intro' ? play.rule : this.joined === play.game ? '' : this.word('stick');
      $('mini-place').textContent = play.phase === 'intro' || play.phase === 'count' ? this.word('watch') : play.score >= 0 && play.phase !== 'result' ? `★ ${play.score}` : this.word('places')[play.place];
      $('action-word').textContent = play.button; $('action-icon').textContent = ITEMS[play.item] || '';
      document.querySelector('[data-s=mini]').classList.toggle('hot', play.hot);
      if (play.hot && !was.hot) this.buzz(200);
      if (play.oops && !was.oops) this.buzz([40, 30, 80]);
      if (play.item && !was.item) this.buzz(40);
    }
  }

  use(id, cost) {
    if (this.now.mode !== 'street' || this.now.wait || this.now.energy < cost) {
      const s = $('stars'); s.classList.remove('poor'); void s.offsetWidth; s.classList.add('poor');
      this.hint(this.now.wait ? 'helpWait' : 'helpPoor');
      return;
    }
    this.send({ t: 'gadget', id });
    this.hint('watch');
    this.toy({ honk: 'honk', rain: 'splat', drop: 'boing', disco: 'yay' }[id]); this.buzz(40);
  }

  // ---- the stick follows the finger, wherever it goes after the first touch
  controls() {
    const stick = $('stick'), knob = stick.querySelector('b'), action = $('action');
    const move = (e) => {
      const r = stick.getBoundingClientRect(), R = r.width * 0.38;
      let x = (e.clientX - r.left - r.width / 2) / R, y = (r.top + r.height / 2 - e.clientY) / R;
      const l = Math.hypot(x, y); if (l > 1) { x /= l; y /= l; }
      this.x = x; this.y = y; knob.style.transform = `translate(${x * R}px, ${-y * R}px)`; this.touch();
    };
    stick.addEventListener('pointerdown', (e) => { this.finger = e.pointerId; try { stick.setPointerCapture(e.pointerId); } catch { /* a made-up finger */ } move(e); e.preventDefault(); });
    stick.addEventListener('pointermove', (e) => { if (e.pointerId === this.finger) move(e); });
    const up = (e) => { if (e.pointerId === this.finger) this.centre(); };
    stick.addEventListener('pointerup', up); stick.addEventListener('pointercancel', up);
    action.addEventListener('pointerdown', (e) => { this.a = true; action.classList.add('down'); this.touch(true); this.buzz(20); e.preventDefault(); });
    for (const kind of ['pointerup', 'pointercancel', 'pointerleave']) action.addEventListener(kind, () => { if (!this.a) return; this.a = false; action.classList.remove('down'); this.touch(true); });
    addEventListener('blur', () => this.release());
  }
  centre() { this.finger = null; this.x = this.y = 0; $('stick').querySelector('b').style.transform = ''; if (this.now.mode === 'mini') this.touch(true); }
  release() { this.a = false; $('action').classList.remove('down'); this.finger = null; this.x = this.y = 0; $('stick').querySelector('b').style.transform = ''; }

  touch(at_once = false) {
    this.touched = performance.now();
    if (this.now.mode === 'mini' && this.joined !== this.now.game) { this.joined = this.now.game; $('mini-rule').textContent = this.now.phase === 'intro' ? this.now.rule : ''; }
    if (at_once) this.pad();
  }
  pad() { this.sentAt = performance.now(); this.send({ t: 'pad', x: +this.x.toFixed(2), y: +this.y.toFixed(2), a: this.a }); }
  // While somebody plays, the game hears from us all the time; after six quiet seconds the robot takes over again.
  beat() {
    if (this.state !== 'mini' || this.now.mode !== 'mini' || this.joined !== this.now.game) return;
    const held = this.finger !== null || this.a, now = performance.now();
    if (!held && now - this.touched > 6000) return;
    if (now - this.sentAt >= (held ? 50 : 500)) this.pad();
  }
}
