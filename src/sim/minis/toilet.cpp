// MUSICAL TOILETS: musical chairs with one toilet too few. While the tune plays a ring of fountains keeps everybody out and a giant brush
// chases dawdlers round the ring; when it stops the lids fly open and everybody needs to go. Now and then the music only stutters. From the
// second round on one of them has teeth.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, SKY{130, 215, 255, 255}, ORA{255, 170, 60, 255}, MINT{140, 255, 160, 255};
static constexpr float FOUNTAIN = 5.0f;      // nobody gets further in than the fountains while they play

static int alive(const Game& g) { int n = 0; for (const MiniRunner& r : g.mini.r) n += r.on && !r.out; return n; }
static V3 onRing(float a, float r) { return v3(std::sin(a) * r, 0, std::cos(a) * r); }

static void music(Game& g, bool first) {
  MiniGame& m = g.mini; MiniToiletState& s = m.toilet; Rng& R = m.rng;
  s.ph = LooPh::Music; s.t = 0; s.round += first ? 0 : 1; s.n = std::clamp(alive(g) - 1, 1, 3); s.done = false; s.mimic = !first; s.snap = 0; s.dir = R.sign(); s.note = 0; s.beat = 0.5f; s.brushW = 0;
  s.len = R.range(4.4f, 7.6f); s.fakeAt = R.chance(s.round == 0 ? 0.4f : 0.7f) ? R.range(1.9f, s.len - 1.7f) : -1.f; s.fakeT = 0; s.sinceFake = 9;
  for (int k = 0; k < 3; k++) s.by[k] = -1;
  for (int i = 0; i < 4; i++) { s.seat[i] = -1; s.told[i] = s.fooled[i] = false; }
  // the brush starts in the widest gap, so that nobody is swept off their feet at once
  float best = -1; for (int k = 0; k < 24; k++) { const float a = k * TAU_F / 24; float d = 9; for (const MiniRunner& r : m.r) if (r.on && !r.out) d = std::min(d, std::fabs(angDiff(a, std::atan2(r.p.x, r.p.z)))); if (d > best) { best = d; s.brush = a; } }
  if (!first) { g.pop(s.n == 1 ? "FINAL: THE GOLDEN THRONE!" : std::to_string(s.n) + " TOILETS LEFT!", m.at + v3(0, 4.f, 0), YEL, 1.9f); if (!first) g.pop("AND ONE THAT BITES!", m.at + v3(0, 2.6f, -1.5f), ORA, 1.5f); g.sfx(Sfx::PianoGliss, m.at, 1.f + 0.12f * s.round, 0.9f); }
}

static void start(Game& g) {
  for (int i = 0; i < MINI_RUNNERS; i++) { MiniRunner& r = g.mini.r[i]; r.p = r.pp = r.p * (6.6f / 5.f); }
  music(g, true); for (int k = 0; k < 3; k++) g.mini.toilet.p[k] = onRing(k * TAU_F / 3 + PI_F, 2.3f);
}

static void move(Game& g, int i, MiniIn& in, float dt) {
  MiniGame& m = g.mini; MiniToiletState& s = m.toilet; MiniRunner& r = m.r[i]; const V3 at = miniAt(g, i); const float l = lenXZ(r.p);
  s.scrub[i] = std::max(0.f, s.scrub[i] - dt); s.wet[i] = std::max(0.f, s.wet[i] - dt);
  if (s.seat[i] >= 0) { in = MiniIn{}; r.v = v3(); return; }
  if (s.ph != LooPh::Music) return;
  const V3 n = l > 0.05f ? r.p * (1.f / l) : onRing(i * 1.6f, 1.f);
  if (l < FOUNTAIN - 0.6f) { r.v.x = n.x * 8.f; r.v.z = n.z * 8.f; in = MiniIn{}; }       // still in the middle from the last round: out with you
  else if (l < FOUNTAIN && s.t > 0.8f) {
    r.v.x = n.x * 6.f; r.v.z = n.z * 6.f; in = MiniIn{};
    if (s.wet[i] <= 0) {
      s.wet[i] = 1.2f; if (!miniKid(g, i)) r.stun = 0.4f; r.squash = 0.4f; const bool fooled = s.fakeT > 0 || s.sinceFake < 0.8f;
      g.pop(fooled ? "FOOLED YOU!" : "SPLASH! NOT YET!", at + v3(0, 2.6f, 0), SKY, fooled ? 1.5f : 1.1f); g.sfx(Sfx::Splash, at, 1.3f, 0.8f); g.fx(FxKind::Water, at + v3(0, 1, 0), 22, v3(0, 4, 0)); miniYelp(g, i, 1.5f);
    }
  }
  // the brush: whoever dawdles is scrubbed along, nobody runs through it from behind either
  const float a = std::atan2(r.p.x, r.p.z), d = angDiff(s.brush, a) * s.dir * std::max(l, 1.f), w = s.brushW * std::max(l, 1.f);
  if (l > FOUNTAIN - 0.3f && s.t > 0.8f && std::fabs(d) < 1.35f && r.stun < 0.1f) {
    const V3 tan = v3(std::cos(a), 0, -std::sin(a)) * s.dir;
    if (d < -0.3f) { const float vt = r.v.x * tan.x + r.v.z * tan.z; if (vt > w) { r.v.x += tan.x * (w * 0.5f - vt); r.v.z += tan.z * (w * 0.5f - vt); in.hit = false; } return; }
    r.v.x = tan.x * (w + 3.6f); r.v.z = tan.z * (w + 3.6f); in.hit = false;
    if (s.scrub[i] <= 0) { s.scrub[i] = 1.f; r.squash = 0.45f; g.pop(m.rng.chance(0.5f) ? "SCRUB SCRUB!" : "KEEP RUNNING!", at + v3(0, 2.6f, 0), MINT, 1.1f); g.sfx(Sfx::Squeak, at, 0.8f, 0.8f); g.fx(FxKind::Bubble, at + v3(0, 1, 0), 14, v3(0, 2.5f, 0)); }
  }
}

static void weasel(Game& g, float dt) {      // Pop goes the weasel, faster every round; it stops wherever it likes, not only at the pop
  static const signed char tn[48] = {0, -1, 0, 2, -1, 2, 4, 7, 4, 0, -1, -1, 0, -1, 0, 2, -1, 2, 4, -1, -1, 0, -1, -1, 0, -1, 0, 2, -1, 2, 4, 7, 4, 0, -1, -1, 9, -1, -1, 2, -1, 5, 4, -1, -1, 0, -1, -1};
  MiniGame& m = g.mini; MiniToiletState& s = m.toilet; if ((s.beat -= dt) > 0) return;
  s.beat += 0.165f - 0.017f * s.round; const int k = s.note++ % 48, v = tn[k];
  if (v >= 0) { g.sfx(Sfx::Ding, m.at, 0.6f * std::pow(2.f, v / 12.f), 0.85f); g.sfx(Sfx::Squeak, m.at, 0.75f * std::pow(2.f, v / 12.f), 0.3f); }
  if (k % 6 == 0) { g.sfx(Sfx::Bongo, m.at, 1.f + 0.1f * s.round, 0.45f); g.fx(FxKind::Note, m.at + s.p[(k / 6) % s.n] + v3(0, 2.2f, 0), 2, v3(0, 2.5f, 0)); }
}

static void sitDown(Game& g, int i, int k) {
  MiniGame& m = g.mini; MiniToiletState& s = m.toilet; MiniRunner& r = m.r[i]; s.by[k] = i; s.seat[i] = k; r.v = v3(); r.squash = 0.5f; r.dashT = 0;
  const V3 at = m.at + s.p[k]; static const char* w[5] = {"AAAH!", "PFFFFT!", "MINE!", "PHEW!", "TOOOOT!"};
  g.pop(s.n == 1 ? "THE THRONE!" : w[(i + s.round * 2 + k) % 5], at + v3(0, 3.f, 0), s.n == 1 ? YEL : MINT, s.n == 1 ? 2.f : 1.4f);
  g.sfx(i % 2 ? Sfx::FartA : Sfx::FartB, at, 0.85f + 0.13f * i, 1.f); g.fx(FxKind::Star, at + v3(0, 1.2f, 0), 8, v3(0, 3, 0)); g.fx(FxKind::Gas, at, 6, v3(0, 1, 0), Color{170, 220, 90, 255}); g.doShake(0.12f);
}

static void step(Game& g, float dt) {
  MiniGame& m = g.mini; MiniToiletState& s = m.toilet; Rng& R = m.rng; s.t += dt; s.sinceFake += dt;
  const bool waltz = s.ph == LooPh::Music && s.fakeT <= 0;
  s.jets = approach(s.jets, s.ph != LooPh::Music ? 0.f : s.fakeT > 0 ? 0.45f : 1.f, dt * (s.ph == LooPh::Music ? 3.f : 6.f));
  for (int k = 0; k < 3; k++) { s.lid[k] = approach(s.lid[k], s.ph != LooPh::Music ? 1.f : s.fakeT > 0 ? 0.3f + 0.2f * std::sin(s.t * 40.f + k) : 0.f, dt * 9.f); s.flush[k] = std::max(0.f, s.flush[k] - dt); }
  if (s.ph == LooPh::Music) {
    if (waltz) {
      s.turn += dt * (1.1f + 0.35f * s.round) * -s.dir;       // the toilets waltz the other way round, to and fro
      const int all = s.n + (s.mimic ? 1 : 0); for (int k = 0; k < all; k++) { const float a = s.turn + k * TAU_F / all, r = all == 1 ? 1.7f + 1.1f * std::sin(s.turn * 1.7f) : 2.45f + 0.5f * std::sin(s.turn * 1.9f + k * 2.f); const V3 q = onRing(a, r); s.p[k] = s.p[k] + (q - s.p[k]) * dampT(5.f, dt); s.hop[k] += dt * 9.f; }
      s.brushW = approach(s.brushW, 0.6f + 0.09f * s.round, dt * 0.35f); s.brush = std::remainder(s.brush + s.brushW * s.dir * dt, TAU_F); weasel(g, dt);
    }
    if (s.fakeT > 0 && (s.fakeT -= dt) <= 0) { s.sinceFake = 0; g.sfx(Sfx::HornBoing, m.at, 1.2f, 0.6f); }
    if (s.fakeAt > 0 && s.t >= s.fakeAt) {      // the record jumps: whoever jumps too gets wet
      s.fakeAt = -1; s.fakeT = 0.6f; s.len += 0.6f; g.pop("HIC!", m.at + v3(0, 3.6f, 0), ORA, 1.5f); g.sfx(Sfx::Hiccup, m.at, 1.f, 1.f); for (int k = 0; k < s.n; k++) g.sfx(Sfx::Rattle, m.at + s.p[k], 1.3f, 0.4f);
      for (int i = 0; i < 4; i++) { s.react[i] = R.range(0.2f, 0.45f); s.fooled[i] = R.chance(0.62f - 0.5f * m.r[i].skill); }
    }
    if (s.t >= s.len && s.fakeT <= 0) {
      s.ph = LooPh::Dash; s.t = 0; g.sfx(Sfx::RecordScratch, m.at, 1.f, 1.f); g.sfx(Sfx::HornClown, m.at, 1.f, 0.9f); g.doShake(0.35f); g.pop("SIT!", m.at + v3(0, 3.8f, 0), YEL, 2.6f);
      for (int k = 0; k < s.n; k++) { g.sfx(Sfx::Clang, m.at + s.p[k], 1.2f + 0.2f * k, 0.5f); g.fx(FxKind::Ring, m.at + s.p[k] + v3(0, 0.3f, 0), 1); }
      for (int i = 0; i < 4; i++) { s.react[i] = R.range(0.32f, 0.78f) + (1.f - m.r[i].skill) * 0.12f; s.fooled[i] = false; s.trick[i] = s.mimic && R.chance(0.42f - 0.3f * m.r[i].skill); }
    }
  } else if (s.ph == LooPh::Dash) {
    if (s.snap > 0) s.snap += dt;
    if (s.mimic) for (int i = 0; i < 4; i++) if (MiniRunner& r = m.r[i]; r.on && !r.out && s.seat[i] < 0 && r.stun <= 0 && distXZ(r.p, s.p[s.n]) < 1.05f) {      // wrong one
      const V3 q = s.p[s.n], at = m.at + q, n = normXZ(r.p - q + normXZ(q) * 0.5f + v3(0.01f, 0, 0)); s.snap = 0.001f; s.bites++; s.trick[i] = false; r.v = n * 9.f; r.v.y = 6.5f; r.p.y = std::max(r.p.y, 0.05f); r.stun = miniKid(g, i) ? 0.25f : 0.75f; r.squash = 0.5f;
      g.pop(R.chance(0.5f) ? "CHOMP!" : "THAT ONE BITES!", at + v3(0, 3.f, 0), ORA, 1.9f); g.sfx(Sfx::Chomp, at, 0.7f, 1.f); g.sfx(Sfx::Ow, at, 1.2f, 0.8f); g.fx(FxKind::Star, at + v3(0, 1, 0), 10, v3(0, 4, 0)); g.doShake(0.25f); miniYelp(g, i, 1.6f);
    }
    for (;;) {      // whoever is closest gets it, not whoever has the lower number
      int bi = -1, bk = -1; float bd = 9; for (int i = 0; i < 4; i++) if (const MiniRunner& r = m.r[i]; r.on && !r.out && s.seat[i] < 0 && r.stun <= 0) for (int k = 0; k < s.n; k++) if (const float d = distXZ(r.p, s.p[k]) - (miniKid(g, i) ? 0.55f : 0.f); s.by[k] < 0 && d < 1.1f && d < bd) { bd = d; bi = i; bk = k; }
      if (bi < 0) break;
      sitDown(g, bi, bk);
    }
    int free = 0; for (int k = 0; k < s.n; k++) free += s.by[k] < 0;
    for (int i = 0; i < 4; i++) if (MiniRunner& r = m.r[i]; r.on && !r.out && s.seat[i] < 0 && !s.told[i]) for (int k = 0; k < s.n; k++) if (s.by[k] >= 0 && distXZ(r.p, s.p[k]) < 1.35f) { s.told[i] = true; r.squash = 0.4f; g.pop("OCCUPIED!", miniAt(g, i) + v3(0, 1.8f, 0), ORA, 0.8f); g.sfx(Sfx::Bonk, miniAt(g, i), 1.4f, 0.7f); break; }
    if (free == 0 || s.t > 4.5f) { s.ph = LooPh::Flush; s.t = 0; }
  } else {
    if (!s.done && s.t > 0.55f) {
      s.done = true; g.sfx(Sfx::Flush, m.at, 1.f, 1.f); static const char* w[4] = {"FLUSHED AWAY!", "TOO LATE!", "HOLD IT IN!", "NO SEAT, NO FUN!"};
      for (int i = 0; i < 4; i++) if (MiniRunner& r = m.r[i]; r.on && !r.out && s.seat[i] < 0) { const V3 at = miniAt(g, i), n = normXZ(r.p + v3(0.01f, 0, 0.01f)); g.fx(FxKind::Water, at, 45, v3(0, 7, 0)); g.fx(FxKind::Bubble, at, 16, v3(0, 4, 0)); miniKnock(g, i, n * 8.f + v3(0, 11.f, 0), w[(i + s.round + m.rng.i(3)) % 4]); }
      for (int k = 0; k < s.n; k++) s.flush[k] = 1.4f;
      if (alive(g) == 1) for (int i = 0; i < 4; i++) if (MiniRunner& r = m.r[i]; r.on && !r.out && s.seat[i] >= 0) { const V3 q = s.p[s.seat[i]]; s.by[s.seat[i]] = -1; s.seat[i] = -1; r.p = r.pp = q + normXZ(q + v3(0, 0, -0.01f)) * 1.9f; r.v = v3(0, 5.f, 0); r.yaw = r.pyaw = PI_F; }     // the winner hops off the throne to cheer in front of it
    }
    if (s.t > 2.f && alive(g) > 1) {      // up you get, one toilet less
      const int was = s.n; for (int i = 0; i < 4; i++) if (s.seat[i] >= 0) { MiniRunner& r = m.r[i]; r.v.y = 5.f; r.squash = -0.5f; g.sfx(Sfx::Boing, miniAt(g, i), 1.f + 0.1f * i, 0.7f); }
      music(g, false); for (int k = s.n + 1; k < was; k++) { const V3 at = m.at + s.p[k] + v3(0, 1, 0); g.fx(FxKind::Confetti, at, 24, v3(0, 5, 0)); g.fx(FxKind::Dust, at, 12); g.sfx(Sfx::Pop, at, 0.7f, 1.f); }
    }
  }
  for (int i = 0; i < 4; i++) if (s.seat[i] >= 0) { MiniRunner& r = m.r[i]; const V3 q = s.p[s.seat[i]]; r.p.x = q.x; r.p.z = q.z; r.v = v3(); r.yaw = lerpAngle(r.yaw, PI_F - 0.12f * q.x, dampT(14.f, dt)); }
}

static MiniIn robot(Game& g, int i, float dt) {
  MiniIn in; MiniGame& m = g.mini; MiniToiletState& s = m.toilet; MiniRunner& r = m.r[i]; if (r.out || s.seat[i] >= 0) return in;
  s.react[i] -= dt;
  if (s.ph == LooPh::Music) {
    if (s.fooled[i] && s.react[i] <= 0 && s.wet[i] <= 0) { if (s.sinceFake > 0.35f && s.fakeT <= 0) s.fooled[i] = false; else { miniGo(r, in, v3()); return in; } }
    const float a = std::atan2(r.p.x, r.p.z); if (r.think <= 0) { r.think = m.rng.range(0.5f, 1.2f); r.lane = m.rng.range(5.8f, 7.6f); r.want.x = m.rng.range(0.62f, 1.f); }
    float ahead = -angDiff(a, s.brush) * s.dir * 6.5f, pace = r.want.x;           // metres in front of the brush: it had better not get closer
    if (ahead > 0 && ahead < 5.f) pace = 1.f; else if (ahead < 0 && ahead > -4.f) pace = 0.45f;
    miniGo(r, in, onRing(a + s.dir * 0.35f, r.lane), 0.f); in.x *= pace; in.y *= pace; return in;
  }
  if (s.ph == LooPh::Dash) {
    if (s.react[i] > 0) { const float a = std::atan2(r.p.x, r.p.z); miniGo(r, in, onRing(a + s.dir * 0.35f, 6.5f)); in.x *= 0.6f; in.y *= 0.6f; return in; }      // hasn't noticed yet
    if (s.trick[i]) { miniGo(r, in, s.p[s.n], 0.f); return in; }
    int bk = -1; float bd = 1e9f; for (int k = 0; k < s.n; k++) if (s.by[k] < 0) { const float d = distXZ(r.p, s.p[k]); if (d < bd) { bd = d; bk = k; } }
    if (bk < 0) { miniGo(r, in, r.p * 2.f); return in; }
    miniGo(r, in, s.p[bk], 0.f); if (r.dashCd <= 0 && bd > 2.2f && m.rng.chance(dt * (1.f + 2.f * r.skill))) in.hit = true;
  }
  return in;
}

const MiniExt miniToilet = {.id = "toilet", .def = {"MUSICAL TOILETS", "Music stops? Grab a toilet!", "One too few, and one of them has teeth!", "DASH", 60.f}, .points = false, .clock = false, .knockout = true,
                            .start = start, .move = move, .step = step, .robot = robot};

}  // namespace cc
