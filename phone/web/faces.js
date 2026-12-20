// The cast, drawn the way the game builds them: pear-shaped body, two big eyes that don't match, heavy lids,
// tiny pupils, and a mouth like a ruler until they talk. Everything is SVG made of a few parts.
const INK = '#1b1433';
let serial = 0;

const shade = (hex, f) => '#' + [1, 3, 5].map((i) => Math.round(Math.max(0, Math.min(255, parseInt(hex.slice(i, i + 2), 16) * f))).toString(16).padStart(2, '0')).join('');

// body: skin, top: clothes, girth/height: silhouette, eyes: [left radius, right radius], hat/hair/extra: part names
const CAST = {
  barb:     { body: '#e8473c', top: 'vest', c: '#ffcd1e', girth: 1.18, eyes: [35, 31], hat: 'cap', hatC: '#dd3c32', bobble: '#8b4a26', glove: '#e8473c' },
  pete:     { body: '#6ecd55', top: 'vest', c: '#ff8c19', girth: 0.78, eyes: [41, 31], hat: 'cap', hatC: '#ffd728', glove: '#ffd728' },
  nana:     { body: '#f5cdaa', top: 'vest', c: '#ff78a0', girth: 1.0, eyes: [39, 37], hat: 'curls', hatC: '#f4f2fb', glove: '#8f4fd8' },
  reeks:    { body: '#b4b9c8', top: 'armour', c: '#8d98a8', girth: 1.02, eyes: [41, 37], hat: 'bucket', hatC: '#c3c9d4', glove: '#ff8c1e', extra: 'flies' },
  gus:      { body: '#9a9aac', top: 'vest', c: '#ffeb28', girth: 0.95, eyes: [43, 32], hat: 'beanie', hatC: '#4b4b5c', bobble: '#ff6a2a', glove: '#f5f5fa', extra: 'coon' },
  dave:     { body: '#80573d', top: 'vest', c: '#c04be8', girth: 0.86, eyes: [39, 30], hat: 'afro', hatC: '#33201f', glove: '#eb3c32' },
  grandma:  { body: '#f7d7bd', top: 'robe', c: '#ff96be', girth: 1.0, eyes: [36, 38], hat: 'curls', hatC: '#ebe6f5', glove: '#f7d7bd', extra: 'glasses' },
  bob:      { body: '#fad7b4', top: 'robe', c: '#fafaf5', girth: 1.1, eyes: [40, 34], hat: 'tuft', hatC: '#5a3c28', glove: '#fad7b4', extra: 'stubble' },
  gladys:   { body: '#e6af82', top: 'robe', c: '#965ac8', girth: 1.06, eyes: [36, 40], hat: 'gnome', hatC: '#e8473c', glove: '#e6af82', extra: 'curlside' },
  pool:     { body: '#a5714f', top: 'ring', c: '#ff783c', girth: 1.2, eyes: [37, 35], hat: 'none', glove: '#a5714f', extra: 'goggles' },
  yvonne:   { body: '#f5c896', top: 'robe', c: '#ff5aa0', girth: 0.84, eyes: [38, 33], hat: 'bun', hatC: '#28203a', glove: '#f5c896' },
  griller:  { body: '#f2b7a0', top: 'apron', c: '#fafafa', girth: 1.24, eyes: [34, 38], hat: 'chef', hatC: '#fafafa', glove: '#eb3c32', extra: 'moustache' },
  kite:     { body: '#78c8eb', top: 'shirt', c: '#ffdc28', girth: 0.9, eyes: [44, 37], hat: 'spikes', hatC: '#ffaa28', glove: '#78c8eb' },
  binoc:    { body: '#f0b4c8', top: 'shirt', c: '#78a050', girth: 0.84, eyes: [33, 40], hat: 'cap', hatC: '#3c6e46', glove: '#f0b4c8', extra: 'strap' },
  boss:     { body: '#d98a5a', top: 'suit', c: '#3d4a78', girth: 1.26, eyes: [33, 38], hat: 'hard', hatC: '#ffd728', glove: '#d98a5a', extra: 'moustache' },
  donut:    { body: '#96684c', top: 'suit', c: '#3a5ccd', girth: 1.16, eyes: [38, 33], hat: 'cap', hatC: '#263e8c', bobble: '#ff82b9', glove: '#fafaff' },
  zelda:    { body: '#f6d0ac', top: 'vest', c: '#5caa54', girth: 0.95, eyes: [39, 35], hat: 'curls', hatC: '#e2602e', glove: '#f6d0ac' },
  flash:    { body: '#fad696', top: 'suit', c: '#b08a5a', girth: 0.78, eyes: [44, 38], hat: 'bucket', hatC: '#a07a4c', glove: '#fafafa' },
  harry:    { body: '#f4b08c', top: 'apron', c: '#e84238', girth: 1.26, eyes: [34, 38], hat: 'chef', hatC: '#fafafa', glove: '#f4b08c' },
  raccoon:  { body: '#8e8e9e', top: 'none', c: '#8e8e9e', girth: 0.96, eyes: [40, 33], hat: 'none', glove: '#4b4b5c', extra: 'coon' },
  gary:     { robot: 'truck' },
  buddy:    { robot: 'bot' },
};
const ALIAS = [
  [/donut|police/, 'donut'], [/zelda|zoo/, 'zelda'], [/flash|news/, 'flash'], [/hungry|harry/, 'harry'],
  [/grill|bbq/, 'griller'], [/gary|9000|truck/, 'gary'], [/buddy|robot/, 'buddy'], [/boss|dump_?b|mayor/, 'boss'], [/gus/, 'gus'],
  [/raccoon|racoon/, 'raccoon'], [/grandma|granny|oma/, 'grandma'], [/nana|compost/, 'nana'], [/barb/, 'barb'],
  [/pool/, 'pool'], [/pete|moss/, 'pete'], [/reek|knight/, 'reeks'], [/dave|disco/, 'dave'], [/gladys|gnome/, 'gladys'],
  [/yvonne|yoga/, 'yvonne'], [/kite|kid/, 'kite'], [/binoc/, 'binoc'], [/bob|bathrobe|morning/, 'bob'],
];
const STRANGERS = ['bob', 'yvonne', 'binoc', 'griller', 'kite', 'gladys'];

function lookFor(id, name, color) {
  for (const text of [id, name]) {
    const t = String(text || '').toLowerCase();
    if (CAST[t]) return CAST[t];
    for (const [pattern, key] of ALIAS) if (pattern.test(t)) return CAST[key];
  }
  let h = 0;
  for (const c of String(id)) h = (h * 31 + c.charCodeAt(0)) >>> 0;
  const look = { ...CAST[STRANGERS[h % STRANGERS.length]] };
  if (color) { look.c = color; if (look.hat === 'cap') look.hatC = color; }
  return look;
}

const at = (x, y, inner, more = '') => `<g transform="translate(${x} ${y})" ${more}>${inner}</g>`;
const ink = (w = 6) => `stroke="${INK}" stroke-width="${w}" stroke-linejoin="round" stroke-linecap="round"`;

function eye(x, y, r, skin, look, uid, big) {
  const lid = shade(skin, 0.86), droop = big ? 0.34 : 0.42;
  return at(x, y, `
    <clipPath id="e${uid}${big ? 'a' : 'b'}"><circle r="${r}"/></clipPath>
    <circle r="${r}" fill="#fff" ${ink()}/>
    <g clip-path="url(#e${uid}${big ? 'a' : 'b'})">
      <circle cx="${r * 0.2}" cy="${r * 0.3}" r="${r * 1.02}" fill="#fff"/><path d="M${-r} ${r * 0.35} Q0 ${r * 1.35} ${r} ${r * 0.1} V${r} H${-r}Z" fill="#dfe3f2"/>
      <g class="pupil"><circle cx="${big ? 5 : 3}" cy="${r * 0.18}" r="${big ? r * 0.33 : r * 0.36}" fill="#17112b"/><circle cx="${(big ? 5 : 3) + r * 0.11}" cy="${r * 0.06}" r="${r * 0.11}" fill="#fff"/></g>
      <g class="lid"><rect x="${-r - 4}" y="${-r - 6}" width="${2 * r + 8}" height="${r * (2 - 2 * droop) - r + 10 + r * 0.12}" fill="${lid}" ${ink(5)} transform="rotate(${big ? -5 : 6})"/></g>
      <rect class="blink" x="${-r - 4}" y="${-r - 4}" width="${2 * r + 8}" height="${2 * r + 8}" fill="${lid}"/>
    </g>
    <circle r="${r}" fill="none" ${ink()}/>`, 'class="eye"');
}

const HATS = {
  none: () => '',
  cap: (c, b) => `<path d="M-58 8 C-60 -52 60 -52 58 8 Z" fill="${c}" ${ink()}/><path d="M-66 6 C-40 -14 40 -14 68 4 C76 18 50 20 0 16 C-50 20 -76 20 -66 6Z" fill="${shade(c, 0.88)}" ${ink()}/><ellipse cx="4" cy="-16" rx="15" ry="11" fill="#fff8e8" opacity=".9"/><circle cy="-42" r="${b ? 15 : 8}" fill="${b || shade(c, 0.8)}" ${ink(5)}/>`,
  beanie: (c, b) => `<path d="M-56 12 C-60 -44 60 -44 56 12 Z" fill="${c}" ${ink()}/><path d="M-60 2 H60 V18 H-60Z" fill="${shade(c, 1.35)}" ${ink()}/><circle cy="-38" r="17" fill="${b}" ${ink(5)}/>`,
  curls: (c) => `<g fill="${c}" ${ink()}><circle cx="-54" cy="14" r="21"/><circle cx="54" cy="14" r="21"/><circle cx="-38" cy="-14" r="24"/><circle cx="38" cy="-14" r="24"/><circle cy="-28" r="28"/></g><circle cx="-4" cy="-4" r="30" fill="${c}"/><path d="M-12 -34 a11 11 0 1 1 9 15 M28 -16 a9 9 0 1 1 8 11 M-42 -14 a9 9 0 1 1 8 11" fill="none" stroke="#b9b3cf" stroke-width="4" stroke-linecap="round"/>`,
  bucket: (c) => `<path d="M-50 12 L-42 -54 H42 L50 12 Z" fill="${c}" ${ink()}/><path d="M18 -52 H42 L50 12 H28Z" fill="${shade(c, 0.82)}"/><path d="M-50 12 L-42 -54 H42 L50 12 Z M-54 12 H54 M-46 -26 H46" fill="none" ${ink()}/><path d="M-16 -54 C-16 -78 16 -78 16 -54" fill="none" ${ink(7)}/>`,
  afro: () => '',
  tuft: (c) => `<path d="M-30 4 C-44 -18 -22 -26 -16 -10 C-22 -44 2 -46 2 -14 C10 -42 30 -34 18 -8 C38 -20 42 0 28 6Z" fill="${c}" ${ink()}/>`,
  gnome: (c) => `<path d="M-52 12 C-34 -30 -14 -60 18 -92 C20 -50 40 -24 54 12 C20 24 -20 24 -52 12Z" fill="${c}" ${ink()}/><path d="M6 -56 C18 -30 30 -10 34 14" fill="none" stroke="${shade(c, 0.72)}" stroke-width="7" stroke-linecap="round"/>`,
  bun: (c) => `<circle cy="-44" r="25" fill="${c}" ${ink()}/><path d="M-56 20 C-62 -46 62 -46 56 20 C30 -10 -30 -10 -56 20Z" fill="${c}" ${ink()}/><path d="M-18 -26 L22 -58" stroke="#ffd728" stroke-width="7" stroke-linecap="round"/>`,
  chef: (c) => `<g fill="${c}" ${ink()}><circle cx="-34" cy="-34" r="26"/><circle cx="34" cy="-34" r="26"/><circle cy="-50" r="30"/><path d="M-44 12 V-30 H44 V12Z"/></g><path d="M-40 -32 H40 V-20 H-40Z" fill="${c}"/><path d="M-16 8 V-12 M14 8 V-14" stroke="#cfd2e2" stroke-width="5" stroke-linecap="round"/>`,
  spikes: (c) => `<path d="M-56 18 L-70 -20 L-42 -14 L-44 -56 L-16 -30 L0 -70 L16 -30 L44 -56 L42 -14 L70 -20 L56 18 C30 -2 -30 -2 -56 18Z" fill="${c}" ${ink()}/>`,
  hard: (c) => `<path d="M-60 6 C-60 -62 60 -62 60 6Z" fill="${c}" ${ink()}/><path d="M-14 -46 C-10 -54 10 -54 14 -46 V4 H-14Z" fill="${shade(c, 1.08)}" ${ink(5)}/><path d="M-76 4 H76 C80 18 60 20 0 20 S-80 18 -76 4Z" fill="${shade(c, 0.9)}" ${ink()}/>`,
};

const PHONE = (glove) => `
  <g class="hold"><g transform="translate(244 168) rotate(12)">
    <rect x="-21" y="-62" width="42" height="112" rx="13" fill="#2f2450" ${ink()}/><rect x="-12" y="-52" width="14" height="5" rx="2.5" fill="#8d80c0"/>
    <path d="M-13 -34 H13 V30 H-13Z" fill="#8cffdc" opacity=".85"/>
    <path d="M-34 10 C-40 -6 -22 -14 -12 -4 C0 -22 26 -16 32 2 C44 24 36 56 12 62 C-14 68 -30 44 -34 10Z" fill="${glove}" ${ink()}/>
    <path d="M-10 12 C0 6 10 6 18 12 M-10 28 C0 22 12 22 20 28 M-6 44 C2 39 10 39 16 43" fill="none" stroke="${shade(glove, 0.72)}" stroke-width="5" stroke-linecap="round"/>
  </g></g>`;

const mouth = (x, y, wide = 1) => `<g class="mouth" transform="translate(${x} ${y}) scale(${wide} 1)"><path class="line" d="M-19 1 H17" ${ink(7)}/><g class="open" visibility="hidden"><ellipse rx="20" ry="10" fill="#5d1330" ${ink()}/><ellipse class="tongue" cy="6" rx="11" ry="5" fill="#ff6b8b"/></g></g>`;

function person(look, uid, phone) {
  const g = look.girth, w = 68 * Math.min(1.12, 0.45 + g * 0.55), wide = 112 * g, c = look.c, b = look.body;
  const path = `M${150 - wide} 350 C${150 - wide} 280 ${150 - w - 10} 250 ${150 - w} 160 C${150 - w - 2} 84 ${150 - 46} 66 150 66 C${150 + 46} 66 ${150 + w + 2} 84 ${150 + w} 160 C${150 + w + 10} 250 ${150 + wide} 280 ${150 + wide} 350Z`;
  const stripes = `<path d="M0 262 Q150 286 300 262 V278 Q150 302 0 278Z M0 306 Q150 330 300 306 V322 Q150 346 0 322Z" fill="#f4f8fb"/>`;
  const line = `<path d="M0 238 Q150 262 300 238" fill="none" ${ink()}/>`;
  const cloth = `<path d="M0 238 Q150 262 300 238 V360 H0Z" fill="${c}"/>`;
  const tops = {
    none: `<ellipse cx="150" cy="330" rx="62" ry="74" fill="${shade(b, 1.28)}"/>`,
    vest: cloth + stripes + line,
    armour: cloth + `<path d="M0 262 Q150 286 300 262 V278 Q150 302 0 278Z" fill="${shade(c, 1.3)}"/><g fill="#e9edf5" ${ink(4)}><circle cx="110" cy="318" r="7"/><circle cx="150" cy="322" r="7"/><circle cx="190" cy="318" r="7"/></g>` + line,
    robe: cloth + `<path d="M104 246 L150 330 L196 246 Q150 258 104 246Z" fill="${b}" ${ink()}/><path d="M92 242 L150 352 L208 242" fill="none" stroke="${shade(c, 0.82)}" stroke-width="15"/><path d="M84 241 L150 366 L216 241 M100 245 L150 336 L200 245" fill="none" ${ink(5)}/>` + line,
    shirt: cloth + `<path d="M118 250 Q150 284 182 250" fill="${shade(c, 0.8)}" ${ink()}/>` + line,
    apron: cloth + `<path d="M96 246 V360 H204 V246 Q150 262 96 246Z" fill="#eb3c32" ${ink()}/><path d="M132 292 c-12 -16 8 -28 18 -12 c10 -16 30 -4 18 12 l-18 20z" fill="#fff"/>` + line,
    suit: cloth + `<path d="M108 246 L150 326 L192 246 Q150 262 108 246Z" fill="#fff" ${ink()}/><path d="M140 262 H160 L168 324 L150 344 L132 324Z" fill="#eb3c32" ${ink(5)}/><path d="M92 244 L140 350 M208 244 L160 350" ${ink()} fill="none"/>` + line,
    ring: `<g transform="translate(150 300)"><ellipse rx="${wide * 0.98}" ry="38" fill="${c}" ${ink()}/><path d="M-62 -29 L-50 34 M62 -29 L50 34 M0 -38 V38" stroke="#fff" stroke-width="22"/><ellipse rx="${wide * 0.98}" ry="38" fill="none" ${ink()}/></g>`,
  };
  const ex = look.extra, [r1, r2] = look.eyes, ey = 124;
  const skinLid = ex === 'coon' ? '#4f4f62' : b;
  const back = {
    afro: `<ellipse cx="150" cy="88" rx="108" ry="84" fill="${look.hatC}" ${ink()}/><path d="M72 58 C92 28 126 18 152 20" fill="none" stroke="#6b4a44" stroke-width="10" stroke-linecap="round"/>`,
  }[look.hat] || '';
  const ears = ex === 'coon' ? `<g ${ink()}><path d="M92 92 L80 30 L132 66Z" fill="${b}"/><path d="M208 92 L220 30 L168 66Z" fill="${b}"/></g><path d="M98 78 L92 48 L116 66Z M202 78 L208 48 L184 66Z" fill="#ffb3c4"/>` : '';
  const side = ex === 'curlside' ? `<g fill="#e1e1eb" ${ink()}><circle cx="88" cy="112" r="20"/><circle cx="212" cy="112" r="20"/><circle cx="84" cy="142" r="17"/><circle cx="216" cy="142" r="17"/></g>` : '';
  const face = {
    coon: `<path d="M78 112 C100 88 200 88 222 112 C226 152 196 164 168 150 H132 C104 164 74 152 78 112Z" fill="#4f4f62"/><ellipse cx="150" cy="186" rx="44" ry="31" fill="#e9e9f2" ${ink()}/><ellipse cx="150" cy="168" rx="13" ry="10" fill="#17112b"/>`,
    stubble: `<g fill="${shade(b, 0.72)}">${[[116, 200], [128, 212], [144, 217], [160, 217], [176, 212], [186, 199], [122, 186], [182, 185]].map(([x, y]) => `<circle cx="${x}" cy="${y}" r="3"/>`).join('')}</g>`,
    strap: `<path d="M96 232 L140 296 H162 L204 232" fill="none" ${ink(7)}/><g ${ink()} fill="#4a4460"><rect x="116" y="284" width="32" height="42" rx="9"/><rect x="154" y="284" width="32" height="42" rx="9"/></g>`,
  }[ex] || '';
  const front = {
    glasses: `<g fill="none" stroke="#8f4fd8" stroke-width="8"><circle cx="112" cy="${ey}" r="${r1 + 6}"/><circle cx="190" cy="${ey + 2}" r="${r2 + 5}"/></g>`,
    goggles: `<path d="M74 84 Q150 58 226 84 L222 100 Q150 76 78 100Z" fill="#3b8de8" ${ink(5)}/><g fill="#8fe6ff" ${ink(5)}><ellipse cx="124" cy="80" rx="25" ry="16"/><ellipse cx="178" cy="80" rx="25" ry="16"/></g>`,
    moustache: `<path d="M150 178 C136 164 104 166 96 190 C112 202 138 200 150 190 C162 200 188 202 204 190 C196 166 164 164 150 178Z" fill="${look === CAST.boss ? '#6b3f22' : '#f0ede4'}" ${ink()}/>`,
    flies: `<g class="flies">${[[38, 70], [262, 44], [60, 26]].map(([x, y], i) => `<g class="fly f${i}"><g transform="translate(${x} ${y})"><ellipse cx="-6" cy="-6" rx="7" ry="4" fill="#fff" opacity=".85" transform="rotate(30)"/><ellipse cx="6" cy="-6" rx="7" ry="4" fill="#fff" opacity=".85" transform="rotate(-30)"/><circle r="5" fill="${INK}"/></g></g>`).join('')}</g>`,
  }[ex] || '';
  const my = ex === 'coon' ? 200 : ex === 'moustache' ? 214 : 194;
  return `
    ${back}${ears}
    <g class="bob">
      <clipPath id="b${uid}"><path d="${path}"/></clipPath>
      ${side}
      <path d="${path}" fill="${b}"/>
      <g clip-path="url(#b${uid})">
        ${tops[look.top]}
        <path d="M${150 + w * 0.62} 40 C${150 + w * 0.7} 180 ${150 + wide * 0.6} 260 ${150 + wide * 0.66} 360 H330 V40Z" fill="${INK}" opacity=".16"/>
        <path d="M${150 - w * 0.72} 176 C${150 - w * 0.8} 214 ${150 - wide * 0.62} 226 ${150 - wide * 0.7} 250" fill="none" stroke="#fff" stroke-width="9" stroke-linecap="round" opacity=".35"/>
      </g>
      <path d="${path}" fill="none" ${ink(7)}/>
      ${face}
      ${eye(190, ey + 2, r2, skinLid, look, uid, false)}${eye(112, ey, r1, skinLid, look, uid, true)}
      ${front}
      ${mouth(150, my)}
      ${at(150, ex === 'coon' ? 74 : 80, HATS[look.hat](look.hatC, look.bobble), 'class="hat"')}
      ${phone ? PHONE(look.glove) : ''}
    </g>`;
}

function robot(kind, uid, phone) {
  if (kind === 'truck') {            // GARY-9000 is the truck: windscreen eyes, grille mouth
    return `<g class="bob">
      <g ${ink()}><rect x="30" y="190" width="30" height="60" rx="10" fill="#ffd728"/><rect x="240" y="190" width="30" height="60" rx="10" fill="#ffd728"/></g>
      <path d="M52 350 V96 C52 60 76 44 110 44 H190 C224 44 248 60 248 96 V350Z" fill="#9550d7" ${ink(7)}/>
      <path d="M214 50 C238 58 245 76 245 98 V350 H208Z" fill="${INK}" opacity=".18"/>
      <rect x="70" y="70" width="160" height="106" rx="20" fill="#4d8fd0" ${ink()}/><path d="M86 160 L122 80 H146 L108 168Z" fill="#fff" opacity=".28"/>
      <rect x="114" y="22" width="72" height="26" rx="9" fill="#ff8c1e" ${ink()}/><path d="M128 35 H172" stroke="#fff3c9" stroke-width="7" stroke-linecap="round"/>
      ${eye(187, 124, 32, '#7a3fbb', null, uid, false)}${eye(113, 122, 40, '#7a3fbb', null, uid, true)}
      <rect x="84" y="196" width="132" height="62" rx="14" fill="#d9dee9" ${ink()}/><path d="M106 200 V254 M194 200 V254" stroke="#aab2c6" stroke-width="7"/>
      ${mouth(150, 227, 1.35)}
      <path d="M54 276 H246 V300 H54Z" fill="#ffd728" ${ink()}/><path d="M74 300 L90 276 H112 L96 300Z M124 300 L140 276 H162 L146 300Z M174 300 L190 276 H212 L196 300Z" fill="${INK}"/>
      <g ${ink()} fill="#fff3a8"><circle cx="84" cy="326" r="15"/><circle cx="216" cy="326" r="15"/></g>
      ${phone ? PHONE('#8c98ab') : ''}</g>`;
  }
  return `<g class="bob">
    <path d="M150 66 V34" ${ink(8)}/><circle class="lamp" cx="150" cy="26" r="14" fill="#ff6b8b" ${ink()}/>
    <path d="M70 350 V264 H230 V350Z" fill="#35b8a6" ${ink(7)}/><path d="M70 286 H230 M70 320 H230" stroke="#f4f8fb" stroke-width="14"/><path d="M70 350 V264 H230 V350Z" fill="none" ${ink(7)}/>
    <rect x="126" y="236" width="48" height="32" fill="#8c98ab" ${ink()}/>
    <g fill="#ffd728" ${ink()}><rect x="38" y="124" width="26" height="52" rx="9"/><rect x="236" y="124" width="26" height="52" rx="9"/></g>
    <rect x="56" y="66" width="188" height="176" rx="32" fill="#50d2bc" ${ink(7)}/><path d="M212 69 C236 70 241 84 241 98 V210 C241 230 232 238 212 239Z" fill="${INK}" opacity=".16"/>
    ${eye(188, 126, 30, '#2f9d8c', null, uid, false)}${eye(112, 124, 41, '#2f9d8c', null, uid, true)}
    <rect x="96" y="182" width="108" height="42" rx="13" fill="#d9fff7" ${ink()}/>${mouth(150, 203, 1.2)}
    <g fill="#2f9d8c"><circle cx="74" cy="84" r="5"/><circle cx="226" cy="84" r="5"/><circle cx="74" cy="224" r="5"/><circle cx="226" cy="224" r="5"/></g>
    ${phone ? PHONE('#ffd728') : ''}</g>`;
}

// Something to stand behind, so nobody is cut off in mid-air.
const HEDGE = `<g><path d="M8 338 C-6 330 -4 296 12 293 C18 270 54 272 60 290 C72 272 106 274 112 292 C124 272 160 274 166 290 C180 272 212 274 218 292 C232 272 264 272 270 290 C300 284 308 326 290 338 C200 346 100 346 8 338Z" fill="#4fae45" ${ink(7)}/><path d="M-4 306 q10 -12 22 -4 M70 302 q12 -12 24 -2 M128 306 q12 -12 24 -2 M184 304 q12 -12 24 -2 M244 304 q12 -12 24 -2" fill="none" stroke="#8fd96a" stroke-width="7" stroke-linecap="round"/><g fill="#fff" ${ink(3)}><circle cx="36" cy="322" r="6"/><circle cx="232" cy="326" r="6"/></g><g fill="#ff6b8b" ${ink(3)}><circle cx="110" cy="328" r="6"/><circle cx="272" cy="314" r="6"/></g></g>`;

// Puts a character into `box`; returns a function that opens the mouth (0..1).
export function draw(box, id, { name = '', color = '', phone = true, hedge = true } = {}) {
  const uid = ++serial, look = lookFor(id, name, color);
  const figure = look.robot ? robot(look.robot, uid, phone) : person(look, uid, phone);
  box.innerHTML = `<svg class="face" viewBox="0 -10 300 ${hedge ? 360 : 350}" aria-hidden="true">${hedge ? `<clipPath id="h${uid}"><path d="M-200 -200 H500 V318 H-200Z"/></clipPath><g clip-path="url(#h${uid})">${figure}</g>${HEDGE}` : figure}</svg>`;
  const line = box.querySelector('.line'), open = box.querySelector('.open'), hole = open.firstElementChild, tongue = open.lastElementChild;
  let shown = 0;
  return (v) => {
    const goal = Math.min(1, Math.max(0, v));
    shown += (goal - shown) * (goal > shown ? 0.65 : 0.4);
    const talks = shown > 0.07;
    line.setAttribute('visibility', talks ? 'hidden' : 'visible');
    open.setAttribute('visibility', talks ? 'visible' : 'hidden');
    if (talks) {
      const ry = 4 + shown * 21;
      hole.setAttribute('ry', ry.toFixed(1));
      hole.setAttribute('rx', (22 - shown * 5).toFixed(1));
      tongue.setAttribute('cy', (ry * 0.55).toFixed(1));
      tongue.setAttribute('ry', (ry * 0.36).toFixed(1));
    }
  };
}
export const CREW = ['gus', 'barb', 'pete', 'dave', 'nana', 'reeks'];
