// Small drawings: buttons, toys, and the bigger scenes of the setup screens.
const I = '#1b1433';
const s = (w = 6) => `stroke="${I}" stroke-width="${w}" stroke-linejoin="round" stroke-linecap="round"`;
const svg = (box, inner, more = '') => `<svg viewBox="${box}" aria-hidden="true" ${more}>${inner}</svg>`;
const W = 'fill="none" stroke="#fff" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"';
const HANDSET = 'M22 14 L38 10 L46 34 L35 42 C39 54 47 62 58 66 L66 55 L90 63 L86 79 C84 89 73 92 62 89 C34 81 18 64 11 37 C8 26 12 16 22 14Z';
const eyes = (x, y, r = 11) => `<g ${s(4)}><circle cx="${x}" cy="${y}" r="${r}" fill="#fff"/><circle cx="${x + r * 1.9}" cy="${y + 1}" r="${r * 0.8}" fill="#fff"/></g><circle cx="${x + 2}" cy="${y + 2}" r="${r * 0.36}" fill="${I}"/><circle cx="${x + r * 1.9 + 1}" cy="${y + 2}" r="${r * 0.32}" fill="${I}"/>`;

export const ICONS = {
  pickup: svg('0 0 100 100', `<path d="${HANDSET}" fill="#fff"/><path d="M62 12 C78 16 88 26 91 40 M60 29 C68 31 73 36 75 43" ${W}/>`),
  hangup: svg('0 0 100 100', `<path d="M8 60 C10 34 90 34 92 60 L90 73 L68 69 L66 55 C56 51 44 51 34 55 L32 69 L10 73Z" fill="#fff"/>`),
  camera: svg('0 0 100 100', `<path d="M10 30 H30 L38 16 H62 L70 30 H90 V82 H10Z" fill="#fff" ${W}/><circle cx="50" cy="55" r="16" fill="#8fe6ff" ${W}/>`),
  mic: svg('0 0 100 100', `<rect x="35" y="8" width="30" height="52" rx="15" fill="#fff"/><path d="M20 44 C20 84 80 84 80 44 M50 74 V92 M34 92 H66" ${W}/>`),
  micoff: svg('0 0 100 100', `<rect x="35" y="8" width="30" height="52" rx="15" fill="#fff"/><path d="M20 44 C20 84 80 84 80 44 M50 74 V92 M34 92 H66" ${W}/><path d="M14 14 L86 88" stroke="${I}" stroke-width="20" stroke-linecap="round"/><path d="M14 14 L86 88" stroke="#ff5560" stroke-width="10" stroke-linecap="round"/>`),
  sound: svg('0 0 100 100', `<path d="M10 37 H28 L52 16 V84 L28 63 H10Z" fill="#fff"/><path d="M66 34 C75 44 75 56 66 66 M78 22 C95 40 95 60 78 78" ${W}/>`),
  sun: svg('0 0 100 100', `<circle cx="50" cy="50" r="19" fill="#fff"/><path d="M50 8 V18 M50 82 V92 M8 50 H18 M82 50 H92 M20 20 L27 27 M73 73 L80 80 M20 80 L27 73 M73 27 L80 20" ${W}/>`),
  finger: svg('0 0 100 100', `<path d="M38 90 C24 74 14 62 12 54 C18 46 28 50 34 58 V18 C34 6 50 6 50 18 V44 C60 38 88 44 88 56 C88 72 84 82 78 90Z" fill="#fff"/>`),
  again: svg('0 0 100 100', `<path d="M80 34 A36 36 0 1 0 86 58" ${W} stroke-width="11"/><path d="M88 12 V40 H60Z" fill="#fff"/>`),
  thumb: svg('0 0 100 100', `<path d="M10 46 H28 V88 H10Z M34 46 L52 10 C66 8 66 24 60 38 H86 C94 42 92 54 88 58 C92 66 88 72 84 74 C84 84 78 88 70 88 H34Z" fill="#fff"/>`),
  seek: svg('0 0 100 100', `<circle cx="42" cy="42" r="28" fill="#bfe9ff" stroke="#fff" stroke-width="10"/><path d="M63 63 L90 90" ${W} stroke-width="14"/>${eyes(34, 42, 8)}`),
  turn: svg('0 0 100 100', `<rect x="32" y="14" width="36" height="66" rx="8" fill="#fdf6e6" ${s(5)}/>${eyes(43, 40, 6)}<path d="M44 58 H56" ${s(4)}/><path d="M12 70 C10 40 14 26 24 18 M24 18 L10 20 M24 18 L26 32" fill="none" ${s(6)}/>`),
  awake: svg('0 0 100 100', `<rect x="26" y="6" width="48" height="88" rx="11" fill="#ffdf3f" ${s(6)}/>${eyes(42, 40, 9)}<path d="M42 66 H58" ${s(6)}/>`),
  fish: svg('0 0 64 40', `<g ${s(9)}><path d="M8 34 V29 M22 34 V23 M36 34 V16 M50 34 V10"/></g><g stroke="#fff" stroke-width="4.500" stroke-linecap="round"><path d="M8 34 V29 M22 34 V23 M36 34 V16 M50 34 V10"/></g><circle cx="50" cy="9" r="8" fill="#ffdf3f" ${s(3)}/><circle cx="52" cy="8" r="2.200" fill="${I}"/>`),
};

export const TOYS = [
  ['fart', '#a3dd78', svg('0 0 100 100', `<path d="M30 78 C10 78 6 56 22 50 C16 30 40 20 50 32 C62 16 88 28 82 48 C98 54 92 80 72 78 C64 90 40 90 30 78Z" fill="#d9f28a" ${s(5)}/>${eyes(41, 50, 9)}<path d="M42 68 H58" ${s(5)}/><path d="M12 22 c8 -8 8 6 16 -2 M74 14 c8 -8 8 6 16 -2" fill="none" ${s(5)}/>`)],
  ['honk', '#ffdf3f', svg('0 0 100 100', `<path d="M30 92 C34 70 28 58 28 42 C28 16 72 16 70 42 C69 56 74 72 78 92Z" fill="#fff" ${s(5)}/><path d="M34 54 C18 50 8 54 6 60 C16 70 32 68 42 62Z" fill="#ff8c1e" ${s(5)}/><path d="M8 60 L38 60" ${s(4)}/>${eyes(42, 38, 10)}`)],
  ['boing', '#ff8fae', svg('0 0 100 100', `<g fill="none" stroke="${I}" stroke-width="13" stroke-linecap="round"><path d="M28 88 C96 92 96 72 28 74 C96 78 96 58 28 60 C96 64 96 46 30 48"/></g><g fill="none" stroke="#dfe6f2" stroke-width="5" stroke-linecap="round"><path d="M28 88 C96 92 96 72 28 74 C96 78 96 58 28 60 C96 64 96 46 30 48"/></g><circle cx="50" cy="28" r="22" fill="#ea474d" ${s(5)}/>${eyes(42, 25, 8)}<path d="M42 40 H56" ${s(4)}/>`)],
  ['burp', '#b592f2', svg('0 0 100 100', `<path d="M20 34 H80 L73 92 H27Z" fill="#33a868" ${s(5)}/><path d="M14 26 C30 4 70 4 86 22 L88 32 H12Z" fill="#45c97e" ${s(5)} transform="rotate(-9 50 28)"/>${eyes(40, 52, 10)}<ellipse cx="50" cy="76" rx="13" ry="9" fill="#5d1330" ${s(4)}/><ellipse cx="50" cy="80" rx="7" ry="3.500" fill="#ff6b8b"/>`)],
  ['splat', '#7cc9f4', svg('0 0 100 100', `<path d="M50 12 L60 28 L82 16 L78 38 L96 48 L78 60 L88 82 L64 76 L52 94 L42 76 L18 86 L24 64 L4 52 L24 40 L16 18 L38 28Z" fill="#ff8c1e" ${s(5)}/>${eyes(42, 46, 10)}<path d="M42 64 H60" ${s(5)}/>`)],
  ['bell', '#fdf6e6', svg('0 0 100 100', `<g transform="rotate(-10 50 50)"><path d="M50 12 C74 12 76 40 78 58 L88 72 H12 L22 58 C24 40 26 12 50 12Z" fill="#ffc42e" ${s(5)}/><circle cx="50" cy="82" r="9" fill="#ea474d" ${s(5)}/>${eyes(42, 42, 9)}<path d="M42 60 H58" ${s(5)}/></g><path d="M6 34 C4 26 6 18 12 12 M94 34 C96 26 94 18 88 12" fill="none" ${s(5)}/>`)],
];

export const TRUCK = svg('0 0 150 100', `<g transform="translate(150 0) scale(-1 1)">
  <path d="M44 16 H136 C144 16 146 24 146 34 V78 H44Z" fill="#8a45cf" ${s(5)}/><path d="M46 50 H144" stroke="#55b4f0" stroke-width="9"/><path d="M64 19 V46 M88 19 V46 M112 19 V46" stroke="#6b33a8" stroke-width="5"/>
  <path d="M8 78 V52 C8 36 20 28 40 28 H48 V78Z" fill="#3b8de8" ${s(5)}/><circle cx="21" cy="45" r="10" fill="#fff" ${s(4)}/><circle cx="38" cy="44" r="8" fill="#fff" ${s(4)}/><circle cx="19" cy="46" r="3.500" fill="${I}"/><circle cx="36" cy="45" r="3" fill="${I}"/><path d="M14 65 H30" ${s(4)}/>
  <g fill="#2a2440" ${s(4)}><circle cx="32" cy="82" r="14"/><circle cx="92" cy="82" r="14"/><circle cx="124" cy="82" r="14"/></g><g fill="#dfe4ee"><circle cx="32" cy="82" r="6"/><circle cx="92" cy="82" r="6"/><circle cx="124" cy="82" r="6"/></g></g>`);
export const FLAG = svg('0 0 40 60', `<path d="M8 58 V4" ${s(6)}/><path d="M8 6 H36 L28 17 L36 28 H8Z" fill="#ea474d" ${s(5)}/>`);

// The garbage battery: a bin that gets emptier.
export function battery(level) {
  const bits = ['#ea474d', '#ffc42e', '#33c168', '#3b8de8', '#ff8fae'].slice(0, Math.max(1, Math.ceil(level * 5)));
  return svg('0 0 190 60', `<rect x="4" y="8" width="168" height="46" rx="13" fill="#2f2450" ${s(5)}/><rect x="172" y="20" width="13" height="22" rx="5" fill="#8c98ab" ${s(5)}/>
    ${bits.map((c, i) => {
    const x = 24 + i * 31;
    return [
      `<g transform="translate(${x} 31) rotate(-14)"><path d="M-9 -14 H9 L7 15 H-7Z" fill="${c}" ${s(4)}/><path d="M-12 -14 H12" ${s(5)}/></g>`,
      `<path d="M${x - 10} 21 C${x - 8} 48 ${x + 10} 48 ${x + 12} 38 C${x} 40 ${x - 4} 32 ${x - 4} 19Z" fill="${c}" ${s(4)}/>`,
      `<g transform="translate(${x} 31)"><path d="M-10 12 C-14 -6 -4 -8 0 -14 C6 -8 14 -4 10 12 C4 18 -4 18 -10 12Z" fill="${c}" ${s(4)}/><circle cx="-3" cy="3" r="2.500" fill="${I}"/><circle cx="5" cy="3" r="2.500" fill="${I}"/></g>`,
      `<g transform="translate(${x} 31) rotate(10)"><rect x="-9" y="-13" width="18" height="27" rx="4" fill="${c}" ${s(4)}/><path d="M-8 -3 H8 M-8 5 H8" stroke="#fff" stroke-width="4"/></g>`,
      `<g transform="translate(${x} 31)"><path d="M-12 0 C-6 -14 8 -12 10 0 L17 -9 V9 L10 0 C8 12 -6 14 -12 0Z" fill="${c}" ${s(4)}/><circle cx="-4" cy="-2" r="2.500" fill="${I}"/></g>`,
    ][i];
  }).join('')}`);
}

export const SPLAT = svg('0 0 100 100', `<path d="M50 4 C60 22 72 8 78 20 C84 32 70 34 92 44 C100 54 84 58 80 64 C90 84 76 88 66 78 C60 98 46 98 44 80 C30 94 14 88 22 70 C2 70 4 54 18 48 C6 34 14 18 32 26 C34 10 44 0 50 4Z" fill="#9bdc3c" ${s(4)}/><ellipse cx="38" cy="36" rx="10" ry="6" fill="#d9f7a0"/>`);

// A wall of noise for "do you see the Allow button?"
export const ALLOW = svg('0 0 300 260', `
  <g><rect x="44" y="20" width="212" height="150" rx="24" fill="#fffdf6" ${s(7)}/>
  <circle cx="150" cy="66" r="30" fill="#3b8de8" ${s(5)}/><g transform="translate(127 43) scale(.46)"><rect x="35" y="8" width="30" height="52" rx="15" fill="#fff"/><path d="M20 44 C20 84 80 84 80 44 M50 74 V92 M34 92 H66" ${W}/></g>
  <rect x="60" y="112" width="84" height="42" rx="14" fill="#dcd7e6" ${s(5)}/><path d="M92 123 L112 143 M112 123 L92 143" stroke="#8c86a0" stroke-width="8" stroke-linecap="round"/>
  <rect x="156" y="112" width="84" height="42" rx="14" fill="#33c168" ${s(5)}/><path d="M184 133 L195 143 L213 122" ${W}/></g>
  <g><g transform="translate(176 150)"><path d="M38 100 C24 78 4 66 6 56 C14 48 26 54 34 62 V18 C34 4 52 4 52 18 V48 C62 42 96 46 94 62 C94 80 88 92 84 102Z" fill="#ff8c1e" ${s(6)}/><animateTransform attributeName="transform" type="translate" values="176 154;172 142;176 154" dur="0.9s" repeatCount="indefinite"/></g></g>`);
