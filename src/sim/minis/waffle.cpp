// WOBBLY WAFFLES: the floor is breakfast. Every tile takes two bites: the first when somebody steps on it, the second when they come back
// or stay too long; then it wobbles and drops. Hopping costs fewer tiles than running. The toaster sends a few new ones, but from the
// (Butter on a tile throws whoever steps on it high into the air, and a giant fork helps itself to three at a time.) From the
// rim inwards everything crumbles in the end, so there is always a last one standing.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, SKY{130, 215, 255, 255}, MINT{150, 255, 190, 255}, CRUMB{235, 175, 90, 255};
static constexpr float CALM = 1.2f, STAY = 0.8f, WOBBLE = 0.75f;      // nothing breaks in the first moment; a bite for staying that long; wobbling before the drop
static constexpr float TOAST[3] = {8.f, 14.f, 20.f};                  // new waffles
static constexpr float CRUMBLE = 11.f;                                 // from here on they go by themselves

static bool solidAt(const MiniWaffleState& s, V3 p) { const int k = waffleOf(p); return k >= 0 && s.tile[k].solid(); }
// what holds somebody at p: the tile under them, or, just over an edge, the one they came from (a big foot is kind)
static int under(const MiniWaffleState& s, V3 p) {
  if (solidAt(s, p)) return waffleOf(p);
  for (int e = 0; e < 4; e++) { const V3 q = p + v3(e == 0 ? 0.32f : e == 1 ? -0.32f : 0, 0, e == 2 ? 0.32f : e == 3 ? -0.32f : 0); if (solidAt(s, q)) return waffleOf(q); }
  return -1;
}

static void start(Game& g) {
  MiniWaffleState& s = g.mini.waffle; for (int k = 0; k < WAFFLES; k++) if (waffleIn(k)) { s.tile[k].hp = g.mini.rng.chance(0.3f) ? 1 : 2; s.left++; }      // somebody has nibbled at a few already: both kinds are there to see from the start
  for (const MiniRunner& r : g.mini.r) if (const int k = waffleOf(r.p); k >= 0) s.tile[k].hp = 2;
  for (int n = 0, tries = 0; n < 4 && tries < 99; tries++) { const int k = g.mini.rng.i(WAFFLES); bool ok = waffleIn(k) && !s.tile[k].butter; for (const MiniRunner& r : g.mini.r) ok &= distXZ(r.p, waffleAt(k)) > 2.6f; if (ok) { s.tile[k].butter = true; s.tile[k].hp = 2; n++; } }
}

static void bite(Game& g, int k, float wobble) {
  WaffleTile& t = g.mini.waffle.tile[k]; if (t.hp <= 0 || t.rest > 0 || t.born > 0) return;
  const V3 at = g.mini.at + waffleAt(k); t.hp--; t.rest = 0.3f;
  if (t.hp > 0) { g.sfx(Sfx::Chomp, at, 1.3f + 0.3f * g.mini.rng.f(), 0.35f); g.fx(FxKind::Dust, at + v3(0, 0.2f, 0), 2, v3(0, 1.2f, 0), CRUMB); }
  else { t.wob = wobble; g.sfx(Sfx::Rattle, at, 1.5f, 0.35f); }
}

static void step(Game& g, float dt) {
  MiniGame& m = g.mini; MiniWaffleState& s = m.waffle;
  for (int i = 0; i < MINI_RUNNERS; i++) {
    MiniRunner& r = m.r[i]; s.phew[i] = std::max(0.f, s.phew[i] - dt); if (!r.on || r.out || r.fall > 0) continue;
    if (r.p.y > 0.01f) { s.on[i] = -1; s.air[i] = 0; continue; }
    const int k = under(s, r.p);
    if (k < 0) {      // nothing there: whoever ran over the edge has a blink of an eye to jump anyway, like in every good cartoon
      if (s.on[i] >= 0 && (s.air[i] += dt) < 0.1f) continue;
      const V3 at = miniAt(g, i);
      if (s.saved[i] < (miniKid(g, i) ? 2 : 1) && m.T < (miniKid(g, i) ? 22.f : 14.f)) {      // early on the first fall is free, so nobody sits and watches after three seconds; kid mode: two, and for longer
        s.saved[i]++; s.air[i] = 0; r.v = normXZ(r.p * -1.f) * 2.5f; r.v.y = 13.f; r.p.y = 0.05f; r.squash = -0.5f; g.sfx(Sfx::Sproing, at, 1.f, 1.f); g.pop("BOING! LUCKY!", at + v3(0, 2.4f, 0), MINT, 1.5f); g.fx(FxKind::Star, at, 12, v3(0, 4, 0)); continue; }
      static const char* w[4] = {"SYRUP DIVE!", "OH CRUMBS!", "BYE, BREAKFAST!", "WAFFLED!"}; g.pop(w[m.rng.i(4)], at + v3(0, 2.4f, 0), SKY, 1.6f); g.doShake(0.2f); g.fx(FxKind::Dust, at, 10, v3(0, 2, 0), CRUMB); r.v.x *= 0.4f; r.v.z *= 0.4f; miniFall(g, i); continue; }
    s.air[i] = 0;
    if (WaffleTile& b = s.tile[k]; b.butter && b.hp > 0) {
      b.butter = false; s.on[i] = -1; r.v.y = 11.f; r.p.y = 0.05f; r.squash = -0.6f; r.v.x *= 1.25f; r.v.z *= 1.25f; const V3 at = miniAt(g, i); g.pop("BUTTER BOUNCE!", at + v3(0, 2.6f, 0), YEL, 1.4f); g.sfx(Sfx::Sproing, at, 1.3f, 0.9f); g.sfx(Sfx::Squelch, at, 1.2f, 0.6f); g.fx(FxKind::Goo, at, 12, v3(0, 4, 0), Color{255, 236, 120, 255}); bite(g, k, WOBBLE); continue; }
    if (m.T < CALM) { s.on[i] = k; continue; }
    const bool kid = miniKid(g, i); const float wob = kid ? WOBBLE + 0.3f : WOBBLE;
    if (k != s.on[i]) { s.on[i] = k; s.stay[i] = 0; bite(g, k, wob); }
    else if ((s.stay[i] += dt) > (kid ? STAY + 0.4f : STAY)) { s.stay[i] = 0; bite(g, k, wob); }
  }
  // tiles: wobble, drop, arrive
  s.left = 0; for (int k = 0; k < WAFFLES; k++) {
    WaffleTile& t = s.tile[k]; t.rest = std::max(0.f, t.rest - dt); if (t.gone > 0) t.gone += dt;
    if (t.born > 0 && (t.born -= dt) <= 0) { t.born = 0; g.sfx(Sfx::Drop, m.at + waffleAt(k), 1.4f, 0.5f); g.fx(FxKind::Dust, m.at + waffleAt(k) + v3(0, 0.2f, 0), 4, v3(0, 1.5f, 0), CRUMB); }
    if (t.wob > 0 && (t.wob -= dt) <= 0) {
      t.wob = 0; t.gone = 0.001f; g.sfx(Sfx::Pop, m.at + waffleAt(k), 0.7f, 0.4f);
      for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = m.r[i]; r.on && !r.out && r.fall <= 0 && s.phew[i] <= 0 && s.on[i] != k && r.p.y > 0.05f && r.v.y > 0 && distXZ(r.p, waffleAt(k)) < 1.9f) { s.phew[i] = 4.f; g.pop("PHEW!", miniAt(g, i) + v3(0, 2.6f, 0), YEL, 1.f); }
    }
    s.left += t.hp > 0 || t.wob > 0;
  }
  // the toaster: new ones into the holes
  if (s.fresh < 3 && m.T > TOAST[s.fresh]) {
    s.fresh++; int n = 0; for (int tries = 0; tries < 200 && n < 6; tries++) { const int k = m.rng.i(WAFFLES); WaffleTile& t = s.tile[k]; if (!waffleIn(k) || t.solid() || t.born > 0 || lenXZ(waffleAt(k)) > 8.f) continue; t = WaffleTile{}; t.hp = 2; t.butter = n < 2; t.born = 0.8f + n * 0.12f; n++; }
    if (n) { g.pop("FRESH WAFFLES!", m.at + v3(0, 3.f, 0), YEL, 2.f); g.sfx(Sfx::Ding, m.at, 1.5f, 1.f); g.sfx(Sfx::Whistle, m.at, 0.8f, 0.4f); }
  }
  // the fork: somebody up there is having breakfast
  if (s.fork < 0) {
    if ((s.forkNext -= dt) <= 0) {
      std::vector<int> c; for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = m.r[i]; r.on && !r.out && r.fall <= 0) if (const int k = waffleOf(r.p); k >= 0 && s.tile[k].solid()) c.push_back(k);
      s.forkNext = 0.5f; if (!c.empty()) { s.fork = m.rng.pick(c); s.forkT = 1.15f; s.forks++; const V3 at = m.at + waffleAt(s.fork); g.pop("FORK!", at + v3(0, 3.4f, 0), Color{255, 150, 60, 255}, 1.9f); g.sfx(Sfx::SlideDown, at, 1.3f, 0.8f); }
    }
  } else {
    const float was = s.forkT; s.forkT -= dt;
    if (was > 0 && s.forkT <= 0) {
      const V3 at = m.at + waffleAt(s.fork); g.sfx(Sfx::Clang, at, 0.8f, 1.f); g.sfx(Sfx::Chomp, at, 0.7f, 1.f); g.doShake(0.3f); g.fx(FxKind::Dust, at, 16, v3(0, 3, 0), CRUMB);
      for (int e = -1; e <= 1; e++) { const int k = s.fork + e; if (k < 0 || k >= WAFFLES || k / WAFFLE_N != s.fork / WAFFLE_N || !waffleIn(k)) continue; WaffleTile& t = s.tile[k]; if (t.solid()) { t.hp = 0; t.butter = false; t.wob = 0.32f; } }
      for (int i = 0; i < MINI_RUNNERS; i++) if (MiniRunner& r = m.r[i]; r.on && !r.out && r.fall <= 0 && r.p.y < 0.5f && std::fabs(r.p.z - waffleAt(s.fork).z) < 1.f && std::fabs(r.p.x - waffleAt(s.fork).x) < 3.f) { r.v.y = 7.4f; r.p.y = std::max(r.p.y, 0.05f); r.squash = 0.4f; g.pop("YIKES!", miniAt(g, i) + v3(0, 2.6f, 0), YEL, 1.2f); miniYelp(g, i, 1.6f); }      // it shakes the table: one hop to get away
    }
    if (s.forkT < -0.7f) { s.fork = -1; s.forkNext = lerpf(4.6f, 2.8f, sat(m.T / 25.f)); }
  }
  // and the end: they go by themselves, the rim first, faster and faster
  if (m.T > CRUMBLE) {
    if (s.crumble == 0) { g.pop("IT'S CRUMBLING!", m.at + v3(0, 3.f, 0), Color{255, 150, 60, 255}, 2.f); g.sfx(Sfx::Rumble, m.at, 1.2f, 0.9f); g.doShake(0.35f); }
    if ((s.crumble -= dt) <= 0) {
      s.crumble = lerpf(0.6f, 0.13f, sat((m.T - CRUMBLE) / 18.f)); int best = -1; float bd = -1;
      for (int tries = 0; tries < 12; tries++) { const int k = m.rng.i(WAFFLES); const WaffleTile& t = s.tile[k]; if (!t.solid() || t.hp <= 0) continue; const float d = lenXZ(waffleAt(k)) + m.rng.range(0.f, 5.f); if (d > bd) { bd = d; best = k; } }
      if (best < 0) for (int k = 0; k < WAFFLES && best < 0; k++) if (s.tile[k].solid() && s.tile[k].hp > 0) best = k;
      if (best >= 0) { WaffleTile& t = s.tile[best]; t.hp = 0; t.wob = 0.95f; g.sfx(Sfx::Rattle, m.at + waffleAt(best), 1.1f, 0.3f); }
    }
  }
}

// Robots look two tiles around them for somewhere better, go there and jump where the floor ends. They hurry more than they need to,
// see things late, and now and then forget the jump, more often the longer it goes on.
static MiniIn robot(Game& g, int i, float dt) {
  (void)dt; MiniGame& m = g.mini; MiniWaffleState& s = m.waffle; MiniRunner& r = m.r[i]; MiniIn in; Rng& R = m.rng;
  const int here = waffleOf(r.p); const bool ground = r.p.y <= 0.01f;
  if (ground && s.fork >= 0 && s.forkT > 0.3f && s.forkT < 0.8f && here >= 0 && here / WAFFLE_N == s.fork / WAFFLE_N && std::abs(here - s.fork) <= 1) r.think = std::min(r.think, 0.f);
  if (ground && (r.think <= 0 || !solidAt(s, r.want))) {
    r.think = R.range(0.15f, 0.4f) + (1.f - r.skill) * 0.35f; float best = -1e9f; V3 to = r.want;
    for (int k = 0; k < WAFFLES; k++) {
      const WaffleTile& t = s.tile[k]; if (!t.solid()) continue; const V3 q = waffleAt(k); const float d = distXZ(q, r.p); if (d > 5.6f || (d > 4.4f && best > -50.f)) continue;
      if (s.fork >= 0 && s.forkT > 0 && k / WAFFLE_N == s.fork / WAFFLE_N && std::abs(k - s.fork) <= 1 && R.chance(r.skill)) continue;
      float w = t.hp == 2 ? 3.f : t.hp == 1 ? 1.2f : -4.f; w -= std::fabs(d - 2.4f) * 0.5f; if (k == here) w -= 2.f + s.stay[i] * 2.f;
      for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) if (dx || dz) w += solidAt(s, q + v3(dx * WAFFLE_W, 0, dz * WAFFLE_W)) ? 0.22f : 0.f;      // not onto an island
      if (!solidAt(s, (q + r.p) * 0.5f)) w -= 1.2f;
      for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && !m.r[j].out && distXZ(m.r[j].p, q) < 2.8f) w -= 1.2f;
      w -= lenXZ(q) * 0.08f; w += R.range(-1.f, 1.f) * (2.2f - 1.6f * r.skill); if (w > best) { best = w; to = q; }
    }
    r.want = to; r.lane = R.range(0.3f, 0.75f); s.slip[i] = R.chance((0.05f + 0.009f * m.T) * (1.6f - r.skill)); r.jump = R.chance(0.25f);     // jump: hop there for fun, floor or not
  }
  const V3 d = normXZ(r.want - r.p); const float l = distXZ(r.want, r.p);
  miniGo(r, in, r.want, 0.35f);
  if (!ground) return in;
  const bool hole = l > r.lane && !solidAt(s, r.p + d * r.lane), late = here >= 0 && !s.tile[here].solid(), up = here >= 0 && s.tile[here].wob > 0 && s.tile[here].wob < 0.2f;
  if ((hole || late || up) && !s.slip[i]) in.hit = true; else if (r.jump && l > 1.8f && m.T > 1.f) { in.hit = true; r.jump = false; }
  return in;
}

const MiniExt miniWaffle = {.id = "waffle", .def = {"WOBBLY WAFFLES", "Every waffle drops! Keep moving!", "Butter makes you fly. Beware of the fork!", "JUMP!", 40.f}, .a = MiniBtn::Jump, .speed = 5.6f,
                            .points = false, .clock = false, .knockout = true, .start = start, .step = step, .robot = robot};

}  // namespace cc
