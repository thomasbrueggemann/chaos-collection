// The practice yard, played by scripted input that goes through real pad mappings or keyboard keys.
#include "sim/practice.hpp"

// 0: buttons and stick axes  1: D-pad hat as the stick, C buttons on an axis pair, triggers as axes  2: everything on buttons
static PadProfile practiceMapping(int kind) {
  PadProfile p; p.known = true;
  auto set = [&](Logical l, BindKind k, int i, int dir = 1, float rest = 0.f) { p.b[(int)l] = Binding{k, i, dir, rest, rest < 0 ? 2.f : 1.f}; };
  for (int l = 0; l < LOGICAL_COUNT; l++) set((Logical)l, BindKind::Button, LOGICAL_COUNT - 1 - l);
  if (kind == 2) return p;
  if (kind == 0) { set(Logical::StickLeft, BindKind::Axis, 0, -1); set(Logical::StickRight, BindKind::Axis, 0, 1); set(Logical::StickUp, BindKind::Axis, 1, -1); set(Logical::StickDown, BindKind::Axis, 1, 1); return p; }
  set(Logical::StickUp, BindKind::Hat, 0, 1); set(Logical::StickRight, BindKind::Hat, 0, 2); set(Logical::StickDown, BindKind::Hat, 0, 4); set(Logical::StickLeft, BindKind::Hat, 0, 8);
  set(Logical::CUp, BindKind::Axis, 3, -1); set(Logical::CDown, BindKind::Axis, 3, 1); set(Logical::CLeft, BindKind::Axis, 2, -1); set(Logical::CRight, BindKind::Axis, 2, 1);
  set(Logical::Z, BindKind::Axis, 4, 1, -1.f); set(Logical::R, BindKind::Axis, 5, 1, -1.f);
  return p;
}

static PadFrame throughPad(const PadProfile& p, const PadFrame& f) {
  RawPad raw = mkRaw(6, LOGICAL_COUNT, 1); raw.axes[4] = raw.axes[5] = -1.f;
  float want[LOGICAL_COUNT] = {};
  auto w = [&](Logical l, float v) { want[(int)l] = std::max(0.f, v); };
  w(Logical::StickUp, f.sy); w(Logical::StickDown, -f.sy); w(Logical::StickLeft, -f.sx); w(Logical::StickRight, f.sx);
  w(Logical::A, f.a); w(Logical::B, f.b); w(Logical::Z, f.z); w(Logical::L, f.l); w(Logical::R, f.r); w(Logical::CUp, f.cu); w(Logical::CDown, f.cd); w(Logical::CLeft, f.cl); w(Logical::CRight, f.cr); w(Logical::Start, f.start);
  for (int l = 0; l < LOGICAL_COUNT; l++) {
    const Binding& b = p.b[l];
    if (b.kind == BindKind::Axis && want[l] > 0) raw.axes[(size_t)b.index] = b.rest + (float)b.dir * want[l] * b.range;
    if (b.kind == BindKind::Button) raw.buttons[(size_t)b.index] = want[l] > 0.4f;
    if (b.kind == BindKind::Hat && want[l] > 0.4f) raw.hats[(size_t)b.index] |= (unsigned char)b.dir;
  }
  return evalProfile(p, raw);
}

static PadFrame throughKeys(int dev, const PadFrame& f) {
  // find the keys by trying them: whatever the game says a key does is what the player would press
  std::set<int> down;
  for (int key = 32; key < 349; key++) {
    const PadFrame k = keyboardFrame(dev, [&](int x) { return x == key; });
    if ((k.sx > 0 && f.sx > 0.4f) || (k.sx < 0 && f.sx < -0.4f) || (k.sy > 0 && f.sy > 0.4f) || (k.sy < 0 && f.sy < -0.4f)) down.insert(key);
    for (int b = 0; b < (int)Btn::COUNT; b++) if (btnOf(k, (Btn)b) && btnOf(f, (Btn)b)) down.insert(key);
  }
  return keyboardFrame(dev, [&](int x) { return down.count(x) > 0; });
}

struct PracticeRun { float t = 0; uint32_t done[2] = {0, 0}; bool over = false; };
static PracticeRun practiceRun(int n, int how, float skip0 = -1, float skip1 = -1, bool idle = false) {
  std::array<Player, 2> ps; for (int i = 0; i < n; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Human; ps[i].ch = i * 3; ps[i].col = i; }
  Game g; Practice pr; pr.start(g, GameCfg{}, ps);
  while (!pr.over && pr.t < 100.f) {
    if (skip0 >= 0 && pr.t >= skip0) pr.leave(0);
    if (skip1 >= 0 && pr.t >= skip1) pr.leave(1);
    for (int i = 0; i < n; i++) { const PadFrame f = idle ? PadFrame{} : pr.bot(g, i); g.setInput(i, how < 3 ? throughPad(practiceMapping(how), f) : throughKeys(how == 3 ? DEV_KB0 : DEV_KB1, f)); }
    pr.step(g, tune::SIM_DT); g.events.clear();
    if (!std::isfinite(g.tr.pos.x) || g.tr.exploded || g.outcome != Outcome::Running) break;
  }
  CHECK(!g.tr.exploded && g.outcome == Outcome::Running && g.phone.st == PhSt::Idle && g.tr.stab == tune::STAB_MAX);
  return {pr.t, {pr.p[0].done, pr.p[1].done}, pr.over};
}

static void testPractice() {
  const uint32_t all = (1u << PCMDS) - 1;
  for (int n = 1; n <= 2; n++) for (int how = 0; how < 5; how++) {
    const PracticeRun r = practiceRun(n, how);
    std::printf("practice: %d player(s), %s: %.0f s, done %x %x\n", n, how == 0 ? "pad with axes" : how == 1 ? "pad with hat" : how == 2 ? "pad with buttons only" : how == 3 ? "WASD keys" : "arrow keys", r.t, r.done[0], r.done[1]);
    CHECK(r.over && r.t < 75.f && r.done[0] == all && (n == 1 || r.done[1] == all));
  }
  for (float s : {0.f, 3.f, 9.f, 15.f, 22.f}) {                                // START at any moment, alone and one of two; the other one can still do everything
    CHECK(practiceRun(1, 0, s).t < s + 1.5f);
    PracticeRun a = practiceRun(2, 0, s), b = practiceRun(2, 0, -1, s), c = practiceRun(2, 0, s, s);
    CHECK(a.over && a.done[1] == all && a.t < 85.f); CHECK(b.over && b.done[0] == all && b.t < 85.f); CHECK(c.over && c.t < s + 1.5f);
  }
  { const PracticeRun r = practiceRun(2, 0, -1, -1, true); CHECK(r.over && r.t < Practice::LIMIT + 2.f); }   // nobody does anything: on to the game after 90 s
  { Config a; a.practiced = {"keyboard", "030000aa#2"}; Config b; b.parse(a.serialize()); CHECK(b.practiced == a.practiced); }
}
