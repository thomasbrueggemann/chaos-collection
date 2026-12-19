// The connection to the game's computer. One WebSocket; if the browser refuses it (some Safari versions don't
// extend the accepted certificate to WebSockets) the same messages go over plain requests.
const here = new URL('.', location.href);
const WS = `wss://${here.host}${here.pathname}ws`;
const randomId = () => Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) => b.toString(16).padStart(2, '0')).join('');

function remembered(store, key, make) {
  try { let v = store.getItem(key); if (!v) { v = make(); store.setItem(key, v); } return v; } catch { return make(); }
}

export class Line {
  // on: message(object), audio(ArrayBuffer), up(), down(), expired()
  constructor(hello, on) {
    this.hello = hello; this.on = on;
    this.client = remembered(sessionStorage, 'chaos-phone', randomId);
    this.way = 'ws'; this.tries = 0; this.live = null; this.over = false;
    document.addEventListener('visibilitychange', () => { if (document.visibilityState === 'visible') this.hurry(); });
    addEventListener('online', () => this.hurry());
    this.connect();
  }
  hurry() { if (!this.live && !this.over && this.timer) { clearTimeout(this.timer); this.timer = 0; this.connect(); } }
  stop() { this.over = true; clearTimeout(this.timer); if (this.live) this.live.close(); }
  greeting() { return JSON.stringify({ t: 'hello', client: this.client, ...this.hello() }); }
  json(message) { if (this.live) this.live.send(JSON.stringify(message)); }
  audio(buffer) { if (this.live) this.live.send(buffer); }

  connect() {
    this.timer = 0;
    if (this.over) return;
    if (this.way === 'ws') this.connectWs(); else this.connectHttp();
  }
  opened(live) { this.live = live; this.tries = 0; this.on.up(); }
  async lost(neverOpened) {
    const was = this.live;
    this.live = null;
    if (this.over) return;
    if (was) this.on.down();
    let known = null;
    try { known = (await fetch(new URL('ping', here), { cache: 'no-store', signal: AbortSignal.timeout ? AbortSignal.timeout(4000) : undefined })).status; } catch { /* not reachable */ }
    if (this.over) return;
    if (known === 404) { this.over = true; this.on.expired(); return; }
    // The server answers requests but the socket never opened: the browser won't have it.
    if (known === 200 && neverOpened && this.way === 'ws' && ++this.refused >= 2) this.way = 'http';
    if (known !== 200 && !was) this.on.down();
    this.tries++;
    this.timer = setTimeout(() => this.connect(), known === 200 ? 250 : Math.min(3000, 300 * 1.6 ** this.tries));
  }
  refused = 0;

  connectWs() {
    let ws, opened = false, done = false;
    const end = () => { if (done) return; done = true; clearTimeout(slow); this.lost(!opened); };
    const slow = setTimeout(() => { if (!opened) { try { ws.close(); } catch { /* fine */ } end(); } }, 5000);
    try { ws = new WebSocket(WS); } catch { end(); return; }
    ws.binaryType = 'arraybuffer';
    ws.onopen = () => {
      opened = true; clearTimeout(slow);
      ws.send(this.greeting());
      this.opened({
        // Audio that can't leave is useless later: drop it instead of piling up delay.
        send: (d) => { if (ws.readyState === 1 && (typeof d === 'string' || ws.bufferedAmount < 24000)) ws.send(d); },
        close: () => ws.close(),
      });
    };
    ws.onmessage = ({ data }) => { if (typeof data === 'string') this.on.message(JSON.parse(data)); else this.on.audio(data); };
    ws.onclose = ws.onerror = end;
  }

  async connectHttp() {
    const key = randomId(), stop = new AbortController(), text = new TextEncoder();
    let queue = [], sending = false, opened = false;
    const pump = async () => {
      if (sending) return;
      sending = true;
      try {
        while (queue.length && !stop.signal.aborted) {
          const parts = queue; queue = [];
          const body = new Uint8Array(parts.reduce((n, p) => n + 5 + p[1].byteLength, 0)), view = new DataView(body.buffer);
          let at = 0;
          for (const [kind, data] of parts) { view.setUint8(at, kind); view.setUint32(at + 1, data.byteLength, true); body.set(data, at + 5); at += 5 + data.byteLength; }
          const answer = await fetch(new URL('up?k=' + key, here), { method: 'POST', body, signal: stop.signal, headers: { 'Content-Type': 'application/octet-stream' } });
          if (!answer.ok) throw new Error('gone');
          await new Promise((r) => setTimeout(r, 15));
        }
      } catch { stop.abort(); }
      sending = false;
    };
    const send = (d) => {
      if (typeof d === 'string') queue.push([0, text.encode(d)]);
      else if (queue.length < 60) queue.push([1, new Uint8Array(d)]);
      pump();
    };
    let beat = 0;
    try {
      const answer = await fetch(new URL('down?k=' + key, here), { signal: stop.signal, cache: 'no-store', headers: { 'X-Hello': this.greeting() } });
      if (!answer.ok) throw new Error('refused');
      opened = true;
      this.opened({ send, close: () => stop.abort() });
      beat = setInterval(() => send('{"t":"beat"}'), 2500);
      const reader = answer.body.getReader();
      let rest = new Uint8Array(0);
      for (;;) {
        const { done, value } = await reader.read();
        if (done) break;
        const all = new Uint8Array(rest.length + value.length); all.set(rest); all.set(value, rest.length);
        const view = new DataView(all.buffer);
        let at = 0;
        while (all.length - at >= 5 && all.length - at - 5 >= view.getUint32(at + 1, true)) {
          const size = view.getUint32(at + 1, true), data = all.slice(at + 5, at + 5 + size);
          if (all[at]) this.on.audio(data.buffer); else this.on.message(JSON.parse(new TextDecoder().decode(data)));
          at += 5 + size;
        }
        rest = all.slice(at);
      }
    } catch { /* below */ }
    clearInterval(beat);
    stop.abort();
    this.lost(!opened);
  }
}
