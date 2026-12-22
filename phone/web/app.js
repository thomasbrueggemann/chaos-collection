import { unlock, ring, toy, askMic, CallAudio } from './audio.js';
import { draw, CREW } from './faces.js';
import { ICONS, TOYS, TRUCK, FLAG, SPLAT, ALLOW, battery } from './icons.js';
import { WORDS } from './words.js';
import { Line } from './line.js';
import { Camera } from './camera.js';
import { Play } from './play.js';

const $ = (id) => document.getElementById(id);
const body = document.body;
let armed = false;              // tapped: sound works
let mic = false;                // microphone allowed
let state = 'start';
let ready = false, tested = false, setup = null, trouble = null;
let call = null;                // { id, name, character, color, options, state, ... }
let after = 0, hintMissed = false;
const word = (key) => WORDS[key];

// ---------------------------------------------------------------- what is on the screen
function show(next) {
  if (state === next) return;
  state = next;
  body.dataset.state = next;
  clearTimeout(after);
  $('pops').replaceChildren();
  ring(next === 'ring' || next === 'test');
  if (next === 'setup') joke();
  if (next === 'idle') { paintIdle(); hint(); }
  if (next === 'test') after = setTimeout(() => settle(), 7000);
  play.shown(next);
  if (next === 'gone' || next === 'start') dropWake(); else keepAwake();
}

// Where the page belongs when nothing special is going on.
function settle() {
  if (!armed) { show('start'); return; }
  if (call) { show(call.state === 'live' ? 'call' : 'ring'); return; }
  if (trouble) { paintTrouble(); show('trouble'); return; }
  if (!ready) { show('setup'); return; }
  if (!tested) { tested = true; show('test'); return; }
  show(play.home());
}

function writeWords() {
  for (const node of document.querySelectorAll('[data-t]')) node.textContent = word(node.dataset.t);
  $('nomic-how').textContent = word('micHow');
  hint();
  paintTrouble();
}

function hint() {
  $('idle-hint').innerHTML = ICONS.awake + '<span></span>';
  $('idle-hint').firstElementChild.classList.add('ico');
  $('idle-hint').lastElementChild.textContent = word(hintMissed ? 'hintMissed' : 'hint');
}

function tick() {
  const now = new Date(), text = `${now.getHours()}:${String(now.getMinutes()).padStart(2, '0')}`;
  $('clock').textContent = $('bar-clock').textContent = text;
  if (call && call.state === 'live') {
    const s = Math.max(0, Math.floor((performance.now() - call.began) / 1000));
    $('timer').textContent = `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
  }
}

let level = 0.85;
function paintIdle() { $('battery').innerHTML = battery(level); }
if (navigator.getBattery) navigator.getBattery().then((b) => { const f = () => { level = b.level; paintIdle(); }; f(); b.addEventListener('levelchange', f); }).catch(() => {});

let jokeTimer = 0, jokeAt = Math.floor(Math.random() * 12);
function joke() {
  clearTimeout(jokeTimer);
  if (state !== 'setup') return;
  const all = word('jokes');
  $('joke').textContent = all[jokeAt++ % all.length];
  setupFace = draw($('setup-art'), CREW[jokeAt % CREW.length]);
  jokeTimer = setTimeout(joke, 5000);
}
let setupFace = null;

function paintSetup() {
  const part = setup ? (setup.overall ?? setup.fraction ?? 0) : 0, p = Math.round(part * 100);
  $('road-fill').style.width = $('road-truck').style.left = `${6 + p * 0.86}%`;
  $('road').setAttribute('aria-valuenow', p);
  $('percent').textContent = `${p} %`;
  $('setup-detail').textContent = setup && setup.stage === 'download' ? setup.detail : '';
}

function paintTrouble() {
  const texts = { disk_full: 'disk', install_failed: 'net', download: 'net', checksum: 'net' };
  $('trouble-text').textContent = word((trouble && texts[trouble.code]) || 'trouble');
}

function pop(text, x, y, node) {
  const d = document.createElement('div');
  d.className = node ? 'splat' : 'pop';
  if (node) d.innerHTML = node; else d.textContent = text;
  const box = $('screen').getBoundingClientRect();
  d.style.left = `${Math.max(90, Math.min(box.width - 90, x - box.left))}px`;
  d.style.top = `${Math.max(60, y - box.top)}px`;
  $('pops').append(d);
  setTimeout(() => d.remove(), node ? 2600 : 950);
}

// ---------------------------------------------------------------- staying awake
let lock = null;
async function keepAwake() {
  if (lock || !navigator.wakeLock || document.visibilityState !== 'visible') return;
  try { lock = await navigator.wakeLock.request('screen'); lock.addEventListener('release', () => { lock = null; }); } catch { lock = null; }
}
function dropWake() { if (lock) lock.release().catch(() => {}); }
document.addEventListener('visibilitychange', () => {
  if (document.visibilityState === 'visible' && armed && state !== 'gone') keepAwake();
});

// ---------------------------------------------------------------- calls
let face = () => {}, bubble = '', bubbleAt = 0;

function paintOptions() {
  const box = $('options');
  box.replaceChildren(...call.options.map((o) => {
    const b = document.createElement('button'), icon = document.createElement('b'), label = document.createElement('span');
    b.type = 'button'; b.className = 'option'; b.dataset.id = o.id;
    icon.textContent = o.icon; label.textContent = o.label;
    b.append(icon, label);
    b.onclick = () => { if (call && !call.picked) { toy('pickup'); picked(o.id); line.json({ t: 'choose', id: call.id, option: o.id }); } };
    return b;
  }));
  $('snap-open').hidden = !call.photo || !!call.picked;
  body.classList.toggle('snap', !$('snap-open').hidden);
  if (call.picked) picked(call.picked);
}
function picked(id) {
  if (!call) return;
  call.picked = id;
  $('snap-open').hidden = true;
  body.classList.remove('snap');
  closeFinder();
  $('options').classList.add('done');
  for (const b of $('options').children) b.classList.toggle('picked', b.dataset.id === id);
}

// ---------------------------------------------------------------- the photo of the TV
let camera = null, photo = null;
async function openFinder() {
  if (camera || !call || call.picked) return;
  const option = (k) => (call && call.options[k]) || null;
  const mine = camera = new Camera($('finder-view'), (k) => {
    $('finder').dataset.sees = k;
    $('finder-icon').textContent = option(k) ? option(k).icon : '';
    $('finder-hint').textContent = word(k < 0 ? 'snapAim' : 'snapGot');
  });
  $('finder').dataset.sees = -1; $('finder-icon').textContent = ''; $('finder-hint').textContent = word('snapAim');
  $('finder').hidden = false;
  try { await mine.start(); } catch {
    if (camera === mine) closeFinder();
    $('snap-open').hidden = true;
    body.classList.remove('snap');
    $('bubble').textContent = word('snapNo');
  }
}
function closeFinder() {
  $('finder').hidden = true;
  if (camera) { camera.stop(); camera = null; }
}
function shoot() {
  if (!camera || !call || call.picked) return;
  const option = call.options[camera.seen];
  toy('pickup');
  if (!option) { $('finder-hint').textContent = word('snapNone'); $('finder').classList.remove('no'); void $('finder').offsetWidth; $('finder').classList.add('no'); return; }
  photo = { id: call.id, picture: camera.snap() };
  navigator.vibrate && navigator.vibrate(40);
  line.json({ t: 'choose', id: call.id, option: option.id });
  picked(option.id);
}
$('snap-open').onclick = openFinder;
$('finder-close').onclick = closeFinder;
$('shutter').onclick = shoot;

function incoming(message) {
  photo = null; $('paper-photo').replaceChildren();
  call = { ...message, state: 'ringing' };
  body.style.setProperty('--caller', message.color);
  $('ring-name').textContent = message.name;
  draw($('ring-face'), message.character, message);
  settle();
}

let audio = null, stats = 0;
function pickUp(elapsed = 0) {
  if (!call || call.state === 'live') return;
  call.state = 'live';
  call.began = performance.now() - elapsed * 1000;
  $('call-name').textContent = call.name;
  face = draw($('call-face'), call.character, { ...call, hedge: false });
  $('options').classList.remove('done');
  $('hangup').classList.remove('wiggle');
  $('mic').classList.toggle('off', !mic);
  bubble = ''; $('bubble').textContent = '…'; $('ear').textContent = ''; $('ear').dataset.s = '';
  paintOptions();
  tick();
  show('call');
  audio = new CallAudio({
    onPcm: (pcm) => line.audio(pcm),
    onLevel: meter,
    onMouth: (v) => face(Math.min(1, v * 5.5)),
    onMic: (works) => { $('mic').classList.toggle('off', !works); if (works) mic = true; $('mic').querySelector('.ico').innerHTML = works ? ICONS.mic : ICONS.micoff; },
  });
  audio.start(mic).catch(() => {});
  clearInterval(stats);
  stats = setInterval(() => { if (audio) line.json({ t: 'stats', buffer: Math.round(audio.delay) }); }, 1000);
}

const bars = [...$('meter').children];
function meter(v) {
  const loud = Math.min(1, Math.sqrt(v) * 2.4);
  bars.forEach((b, i) => { b.style.transform = `scaleY(${(0.18 + 0.82 * Math.max(0, loud - Math.abs(i - 2) * 0.14)).toFixed(2)})`; });
}

function closeAudio() {
  clearInterval(stats);
  if (audio) { audio.stop(); audio = null; }
  face(0);
}

function ended(why) {
  if (!call) return;
  closeFinder();
  closeAudio();
  const was = call;
  call = null;
  if (why === 'cancelled') { last = null; settle(); return; }
  last = { id: was.id, options: was.options };
  if (why !== 'declined') toy('hangup');
  const missed = was.state !== 'live' && why !== 'declined';
  if (missed && !awake()) { hintMissed = true; hint(); }
  $('ended-title').textContent = word(missed ? 'missed' : why === 'lost' || why === 'error' ? 'lostCall' : 'ended');
  draw($('ended-face'), was.character, { ...was, phone: !missed });
  $('ended-pick').textContent = missed || why === 'declined' ? '🤷' : was.picked ? iconOf(was, was.picked) : '💭';
  $('paper').hidden = true;
  $('ended-ok').hidden = true;
  show('ended');
  after = setTimeout(settle, missed || why === 'declined' ? 4000 : 14000);
}
let last = null;
const awake = () => document.visibilityState === 'visible';
const iconOf = (c, id) => (c.options.find((o) => o.id === id) || { icon: '🤷' }).icon;

function say(text) {
  const now = performance.now();
  if (now - bubbleAt > 2600) bubble = '';
  bubbleAt = now;
  bubble = (bubble + text).replace(/\s+/g, ' ');
  if (bubble.length > 95) {                         // start a new bubble at a sentence or word
    const cut = Math.max(bubble.lastIndexOf('. ', bubble.length - 8), bubble.lastIndexOf('! ', bubble.length - 8), bubble.lastIndexOf('? ', bubble.length - 8));
    bubble = bubble.slice(cut > 0 ? cut + 2 : bubble.indexOf(' ', bubble.length - 60) + 1);
  }
  $('bubble').textContent = bubble.trim() || '…';
}

// Whether the character is listening: the children must see that their voice arrives.
function ear(s, v) {
  const el = $('ear');
  el.dataset.s = s;
  el.textContent = word('ear' + s[0].toUpperCase() + s.slice(1));
  if (s === 'hear') meter(Math.max(0.05, v * v));
}

// ---------------------------------------------------------------- messages
const HANDLERS = {
  welcome(m) {
    ready = m.ready; setup = m.setup; trouble = m.error; play.set(m.play);
    paintSetup();
    if (call && (!m.call || m.call.id !== call.id)) { closeFinder(); closeAudio(); call = null; }
    if (m.call && !call) {
      incoming(m.call);
      if (m.call.state === 'live' && armed) pickUp(m.call.elapsed);
      else call.resume = m.call.state === 'live' ? m.call.elapsed : null;
    }
    if (armed) line.json({ t: 'armed', mic });
    if (['start', 'asking', 'nomic', 'ended', 'test'].includes(state)) return;
    settle();
  },
  setup(m) { setup = m; trouble = null; paintSetup(); if (state === 'trouble') settle(); },
  ready() { ready = true; trouble = null; if (setup) setup.overall = 1; paintSetup(); if (state === 'setup' || state === 'trouble') settle(); },
  error(m) { trouble = m; if (state === 'setup') settle(); },
  ring(m) { incoming(m); },
  play(m) { play.set(m); if (['idle', 'street', 'mini'].includes(state) || (m.mode === 'mini' && state === 'ended')) settle(); },
  ringstop(m) { if (call && call.id === m.id) ended(m.why); },
  call(m) { if (call && call.id === m.id) pickUp(); },
  say(m) { if (call) say(m.text); },
  ear(m) { if (call) ear(m.s, m.v); },
  decision(m) { if (call) picked(m.option); },
  wrapup() { $('hangup').classList.add('wiggle'); },
  ended(m) { if (call && call.id === m.id) ended(m.why); },
  result(m) { if (last && last.id === m.id && state === 'ended') $('ended-pick').textContent = m.option ? iconOf(last, m.option) : '🤷'; },
  outcome(m) {
    if (call || !armed || !['ended', 'idle', 'street'].includes(state)) return;
    $('paper-text').textContent = m.text || word('noNews');
    if (photo && photo.id === m.id) $('paper-photo').replaceChildren(photo.picture);      // their own picture on the front page
    $('paper').hidden = $('ended-ok').hidden = false;
    show('ended');
    toy('yay');
    clearTimeout(after);
    after = setTimeout(settle, photo && photo.id === m.id ? 20000 : 9000);
  },
  busy() { goodbye('busy', 'busySmall', 'seek'); line.live && line.live.close(); },
  bye() { line.stop(); closeFinder(); closeAudio(); call = null; goodbye('gone', 'goneSmall', 'phone'); },
};
function goodbye(text, small, art) {
  $('gone-text').textContent = word(text);
  $('gone-small').textContent = word(small);
  if (art === 'phone') draw($('gone-art'), 'gus', { phone: false }); else draw($('gone-art'), 'binoc', { phone: true });
  $('lost').hidden = true;
  show('gone');
}

const play = new Play((message) => line.json(message), { toy, word, buzz: (ms) => navigator.vibrate && navigator.vibrate(ms) });
let seekTimer = 0;
const line = new Line(() => ({ armed }), {
  message(m) { if (HANDLERS[m.t]) { if (state === 'gone' && m.t === 'welcome') { state = ''; settle(); } HANDLERS[m.t](m); } },
  audio(b) { if (audio) audio.play(b); },
  up() { clearTimeout(seekTimer); seekTimer = 0; $('lost').hidden = true; },
  down() { if (!seekTimer && state !== 'gone') seekTimer = setTimeout(() => { $('lost').hidden = false; }, 1200); },
  expired() { closeAudio(); call = null; goodbye('expired', 'expiredSmall', 'phone'); },
});

// ---------------------------------------------------------------- touches
async function begin() {
  if (!window.AudioWorkletNode || !navigator.mediaDevices) { goodbye('old', 'goneSmall', 'phone'); return; }
  const sound = unlock();                          // first thing inside the tap, or iOS stays silent
  const asking = setTimeout(() => show('asking'), 350);
  keepAwake();
  try { await askMic(); mic = true; } catch { mic = false; }
  clearTimeout(asking);
  await sound;
  if (!mic) { show('nomic'); return; }
  go();
}
function go() {
  armed = true;
  line.json({ t: 'armed', mic });
  if (call && call.resume != null) { const t = call.resume; call.resume = null; pickUp(t); return; }
  toy('boing');
  state = '';
  settle();
}
$('go').onclick = begin;
$('mic-again').onclick = begin;
$('mic-skip').onclick = () => { unlock(); go(); };
$('retry').onclick = () => { trouble = null; line.json({ t: 'retry' }); settle(); };
$('test-ok').onclick = () => { ring(false); toy('yay'); settle(); };
$('answer').onclick = () => { if (!call) return; ring(false); unlock(); armed = true; line.json({ t: 'answer', id: call.id }); pickUp(); };
$('decline').onclick = () => { if (!call) return; line.json({ t: 'decline', id: call.id }); };
$('hangup').onclick = () => { if (!call) return; line.json({ t: 'hangup', id: call.id }); ended('end'); };
$('ended-ok').onclick = () => settle();
$('mic').onclick = () => { if (audio && $('mic').classList.contains('off')) { mic = true; audio.retryMic(); } };

$('toys').append(...TOYS.map(([name, color, art]) => {
  const b = document.createElement('button');
  b.type = 'button'; b.className = 'toy'; b.style.background = color; b.innerHTML = art; b.setAttribute('aria-label', name);
  b.onpointerdown = (e) => {
    const box = b.getBoundingClientRect(), all = WORDS.toys[name];
    pop(all[Math.floor(Math.random() * all.length)], box.left + box.width / 2, box.top + 20);
    if (name === 'bell') { ring(true); clearTimeout(b.off); b.off = setTimeout(() => { if (state === 'idle') ring(false); }, 2700); return; }
    toy(name);
    if (name === 'splat') { const s = $('screen').getBoundingClientRect(); pop('', s.left + s.width * (0.25 + Math.random() * 0.5), s.top + s.height * (0.2 + Math.random() * 0.4), SPLAT); }
    peek(Math.random()); setTimeout(() => peek(0), 260);
    navigator.vibrate && navigator.vibrate(25);
    e.preventDefault();
  };
  return b;
}));

// ---------------------------------------------------------------- pictures that never change
for (const node of document.querySelectorAll('[data-icon]')) node.innerHTML = ICONS[node.dataset.icon];
$('bar-signal').innerHTML = ICONS.fish;
$('bar-bin').innerHTML = TOYS.find(([name]) => name === 'burp')[2];
$('start-chips').innerHTML = ['sound', 'mic', 'sun'].map((k) => `<span class="ico">${ICONS[k]}</span>`).join('');
$('ask-art').innerHTML = ALLOW;
$('road-truck').innerHTML = TRUCK;
$('road-flag').innerHTML = FLAG;
draw($('start-art'), 'gus');
draw($('nomic-art'), 'grandma', { phone: true });
draw($('trouble-art'), 'buddy', { phone: false });
draw($('test-art'), 'barb');
const peek = draw($('peek'), 'gus', { phone: false, hedge: false });
addEventListener('contextmenu', (e) => e.preventDefault());
addEventListener('pagehide', () => { if (!audio) ring(false); });
writeWords(); paintSetup(); tick(); setInterval(tick, 500);
