// COLOUR PANIC: the sign shows a colour and a shape, everybody runs there, the other fields drop. Every round there is less time and less
// room; once the sign means the opposite, once it changes its mind. The last field shrinks until only one fits on it: use your elbows.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, SKY{130, 215, 255, 255}, MINT{150, 255, 190, 255}, ORA{255, 150, 60, 255};
struct Round { float mix, call; int fields; ColourRule rule; };      // fields: how many of the colour on the sign
static constexpr int ROUNDS = 8; static constexpr float HOLD = 1.05f, SHRINK = 4.5f;
static constexpr Round kRound[ROUNDS] = {{1.6f, 3.6f, 5, ColourRule::Find}, {0.9f, 2.9f, 4, ColourRule::Find}, {0.9f, 2.6f, 10, ColourRule::Not}, {0.9f, 3.1f, 3, ColourRule::Change}, {3.4f, 3.2f, 6, ColourRule::Memory}, {0.8f, 1.9f, 2, ColourRule::Find}, {0.7f, 1.7f, 1, ColourRule::Find}, {0.7f, 1.8f, 1, ColourRule::Shrink}};
static const Round& roundOf(const MiniColourState& s) { int n = std::min(s.round, ROUNDS - 1); if (s.swap && (n == 2 || n == 3)) n = 5 - n; return kRound[n]; }

// new colours for every field; the one the sign will show is decided already, but nobody knows it yet
static void deal(Game& g) {
  MiniGame& m = g.mini; MiniColourState& s = m.colour; Rng& R = m.rng; const Round& q = roundOf(s); bool had[FIELDS];
  for (int k = 0; k < FIELDS; k++) { had[k] = s.round > 0 && !s.gone[k]; s.was[k] = s.col[k]; s.gone[k] = false; }
  s.rule = q.rule; s.changed = false; s.size = 1; s.fell = 0; const int old = s.want;
  do s.want = R.i(FIELD_COLOURS); while (s.round > 0 && s.want == old);
  do s.next = R.i(FIELD_COLOURS); while (s.next == s.want);
  int bag[FIELDS], n = 0; for (int i = 0; i < q.fields; i++) bag[n++] = s.want;
  if (q.rule == ColourRule::Change) for (int i = 0; i < q.fields; i++) bag[n++] = s.next;
  for (int c = R.i(FIELD_COLOURS); n < FIELDS; c = (c + 1) % FIELD_COLOURS) if (c != s.want && (q.rule != ColourRule::Change || c != s.next)) bag[n++] = c;
  for (int tries = 0; tries < 20; tries++) {
    for (int k = FIELDS - 1; k > 0; k--) std::swap(bag[k], bag[R.i(k + 1)]);
    for (int k = 0; k < FIELDS; k++) s.col[k] = bag[k];
    bool ok = q.fields > 2 || s.col[9] != s.want; if (q.fields <= 2) for (int k = 0; k < FIELDS; k++) ok &= !(had[k] && s.col[k] == s.want); if (ok) break;      // few fields: not the middle, and not where everybody is already
  }
  s.ph = ColourPh::Mix; s.t = s.dur = q.mix; for (int i = 0; i < MINI_RUNNERS; i++) s.goal[i] = -1;
}

static void start(Game& g) { MiniColourState& s = g.mini.colour; s.swap = g.mini.rng.chance(0.5f); deal(g); }

static void look(Game& g, float more) {      // robots: the sign has changed; everybody needs a moment, some misread it
  MiniGame& m = g.mini; MiniColourState& s = m.colour;
  for (int i = 0; i < MINI_RUNNERS; i++) { s.goal[i] = -1; s.see[i] = more + m.rng.range(0.25f, 0.6f) + (1.f - m.r[i].skill) * 0.6f; s.wrong[i] = m.rng.chance((s.rule == ColourRule::Not ? 0.3f : s.rule == ColourRule::Memory ? 0.42f : 0.03f + 0.04f * s.round) * (1.6f - m.r[i].skill)); }
}

static bool held(const MiniColourState& s, V3 p) { for (int k = 0; k < FIELDS; k++) if (!s.gone[k] && fieldOut(k, p, s.size) < 0.28f) return true; return false; }      // a big foot over the edge is fine

static void step(Game& g, float dt) {
  MiniGame& m = g.mini; MiniColourState& s = m.colour; const float was = s.t; s.t -= dt; const V3 mid = m.at + v3(0, 3.f, 0);
  if (s.ph == ColourPh::Mix && s.t <= 0) {
    s.ph = ColourPh::Call; s.t = s.dur = roundOf(s).call; look(g, 0.f); g.sfx(Sfx::Ding, m.at, 1.2f, 1.f);
    if (s.rule == ColourRule::Not) { g.pop("NOT THIS ONE!", mid, ORA, 2.f); g.sfx(Sfx::HornClown, m.at, 1.1f, 0.6f); } else if (s.rule == ColourRule::Memory) { g.pop("LIGHTS OUT! WHERE WAS IT?", mid, SKY, 2.f); g.sfx(Sfx::Zap, m.at, 0.7f, 0.9f); } else if (s.rule == ColourRule::Shrink) { g.pop("LAST FIELD!", mid, ORA, 2.2f); g.sfx(Sfx::Alarm, m.at, 1.2f, 0.5f); }
  } else if (s.ph == ColourPh::Call) {
    const float beep = s.t < 1.f ? 0.25f : 0.5f; if (s.t > 0 && std::floor(was / beep) != std::floor(s.t / beep)) g.sfx(Sfx::Tick, m.at, 1.f + 0.9f * (1.f - s.t / s.dur), 0.9f);
    if (s.rule == ColourRule::Change && !s.changed && s.t < 1.9f) { s.changed = true; std::swap(s.want, s.next); look(g, 0.f); g.pop("OOPS! THIS ONE!", mid, ORA, 2.2f); g.sfx(Sfx::RecordScratch, m.at, 1.1f, 1.f); g.doShake(0.15f); }
    if (s.t <= 0) {
      s.ph = ColourPh::Drop; s.fell = 0.001f; s.t = s.dur = s.rule == ColourRule::Shrink ? SHRINK : HOLD; for (int k = 0; k < FIELDS; k++) s.gone[k] = !s.safe(k);
      int near = -1; float bd = 1e9f; for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = m.r[i]; r.on && !r.out && r.fall <= 0) for (int k = 0; k < FIELDS; k++) if (!s.gone[k]) if (const float d = fieldOut(k, r.p); d < bd) { bd = d; near = i; }
      if (near >= 0 && bd >= 0.28f && s.round > 0) {      // nobody made it: the field under whoever came closest stays, so there is somebody left to cheer for
        int at = 0; for (int k = 0; k < FIELDS; k++) if (fieldOut(k, m.r[near].p) < fieldOut(at, m.r[near].p)) at = k;
        s.gone[at] = false; g.pop("CLOSE ENOUGH!", miniAt(g, near) + v3(0, 3.2f, 0), YEL, 1.7f); g.sfx(Sfx::Boing, miniAt(g, near), 1.2f, 0.8f); }
      g.sfx(Sfx::Whoosh, m.at, 0.7f, 1.f); g.sfx(Sfx::Pop, m.at, 0.6f, 0.9f); g.doShake(0.25f); for (int k = 0; k < FIELDS; k += 2) if (s.gone[k]) g.fx(FxKind::Dust, m.at + fieldAt(k), 3, v3(0, 2, 0));
    }
  } else if (s.ph == ColourPh::Drop) {
    s.fell += dt; if (s.rule == ColourRule::Shrink) { s.size = 1.f - smooth(s.fell / SHRINK) * 1.15f; if (std::floor(was / 0.5f) != std::floor(s.t / 0.5f)) g.sfx(Sfx::Squeak, m.at, 0.8f + s.fell * 0.2f, 0.6f); if (s.size < 0) for (bool& x : s.gone) x = true; }
    if (s.t <= 0 && s.rule != ColourRule::Shrink) {
      int in = 0; for (const MiniRunner& r : m.r) in += r.on && !r.out; s.round++; deal(g); if (s.rule == ColourRule::Memory) { g.pop("REMEMBER THE COLOURS!", mid + v3(0, 1.5f, 0), YEL, 2.3f); g.sfx(Sfx::Bongo, m.at, 0.7f, 1.f); } g.sfx(Sfx::SlideUp, m.at, 1.3f, 0.5f); g.sfx(Sfx::Bongo, m.at, 1.f, 0.7f);
      if (s.round == ROUNDS - 1 && in > 1) g.sfx(Sfx::Cheer, m.at, 1.2f, 0.5f);
    }
  }
  if (s.ph != ColourPh::Drop) return;
  for (int i = 0; i < MINI_RUNNERS; i++) {
    MiniRunner& r = m.r[i]; if (!r.on || r.out || r.fall > 0 || r.p.y > 0.01f || held(s, r.p)) continue; const V3 at = miniAt(g, i);
    const bool first = s.round == 0;      // the first round is for learning: everybody gets a trampoline and flies until the floor is back. Kid mode: one more, later
    if (first || (miniKid(g, i) && !s.saved[i] && s.rule != ColourRule::Shrink)) {
      if (!first) s.saved[i] = 1;
      r.v = normXZ(r.p * -1.f) * 1.5f; r.v.y = 14.f; r.p.y = 0.05f; r.squash = -0.5f; g.sfx(Sfx::Sproing, at, 1.f, 1.f); g.pop(first ? "FREE BOUNCE!" : "BOING! SAVED!", at + v3(0, 2.4f, 0), MINT, 1.5f); g.fx(FxKind::Star, at, 12, v3(0, 4, 0)); continue; }
    static const char* w[4] = {"WRONG COLOUR!", "WHOOPSIE!", "SO CLOSE!", "MIND THE GAP!"}; float near = 9.f; for (int k = 0; k < FIELDS; k++) if (!s.gone[k]) near = std::min(near, fieldOut(k, r.p, s.size));
    g.pop(near < 0.9f ? w[2 + m.rng.i(2)] : w[m.rng.i(2)], at + v3(0, 2.4f, 0), SKY, 1.5f); g.fx(FxKind::Star, at + v3(0, 1, 0), 6, v3(0, 3, 0)); r.v.x *= 0.5f; r.v.z *= 0.5f; miniFall(g, i); r.score -= 0.01f * std::min(near, 9.f);      // several at once: whoever was closest comes out ahead
  }
}

// Robots wait near the middle, need a moment to read the sign, sometimes run to the wrong field first, and like to shove
static MiniIn robot(Game& g, int i, float dt) {
  MiniGame& m = g.mini; MiniColourState& s = m.colour; MiniRunner& r = m.r[i]; MiniIn in; Rng& R = m.rng;
  if (s.ph == ColourPh::Mix) { if (r.think <= 0) { r.think = R.range(0.4f, 0.9f); const float a = R.f() * TAU_F, d = R.range(0.5f, 4.f); r.want = v3(std::sin(a) * d, 0, std::cos(a) * d); } miniGo(r, in, r.want, 0.5f); in.x *= 0.7f; in.y *= 0.7f; return in; }
  if (s.ph == ColourPh::Call && (s.see[i] -= dt) > 0) { if (s.rule == ColourRule::Change && s.changed) miniGo(r, in, r.want, 0.3f); return in; }
  if (s.goal[i] < 0 && s.ph == ColourPh::Call) {
    float best = 1e9f; for (int k = 0; k < FIELDS; k++) if (s.safe(k) != s.wrong[i]) { const float d = distXZ(fieldAt(k), r.p) + R.range(0.f, 2.5f); if (d < best) { best = d; s.goal[i] = k; } }
    const float w = s.rule == ColourRule::Shrink ? 0.3f : 1.1f; s.off[i][0] = R.range(-w, w); s.off[i][1] = R.range(-w, w);
    if (s.wrong[i]) { s.wrong[i] = false; r.think = R.range(0.5f, 1.f); } else r.think = 99.f;
  }
  if (s.goal[i] < 0) return in;
  if (r.think <= 0 && s.ph == ColourPh::Call) { s.goal[i] = -1; return in; }      // oh, THAT colour
  const V3 to = fieldAt(s.goal[i]) + v3(s.off[i][0], 0, s.off[i][1]) * s.size; r.want = to; const float d = distXZ(to, r.p); miniGo(r, in, to, 0.25f);
  if (d > 3.2f && r.dashCd <= 0 && R.chance(dt * 3.f)) in.hit = true;
  if (d < 1.5f) for (int j = 0; j < MINI_RUNNERS; j++) if (const MiniRunner& o = m.r[j]; j != i && o.on && !o.out && o.fall <= 0 && distXZ(o.p, r.p) < 1.9f && lenXZ(o.p - to) > lenXZ(r.p - to) && r.dashCd <= 0 && R.chance(dt * 1.6f * r.skill)) { const V3 n = normXZ(o.p - r.p); in.x = n.x; in.y = n.z; in.hit = true; }      // off with you
  return in;
}

const MiniExt miniColour = {.id = "colour", .def = {"COLOUR PANIC", "Run to the colour on the sign!", "All the others drop. Shoving is fine!", "DASH!", 50.f}, .a = MiniBtn::Dash,
                            .points = false, .clock = false, .knockout = true, .start = start, .step = step, .robot = robot};

}  // namespace cc
