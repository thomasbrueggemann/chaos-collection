// (And a fox helps himself from the tallest tower: catch him and the chicken is yours.)
// CHICKEN CHASE: they flee from whoever comes near, zigzag, trip and run out of breath. Touch one and it moves in on your head.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, MINT{140, 255, 160, 255}, SKY{130, 215, 255, 255}, ORA{255, 170, 60, 255}, FLUFF{255, 252, 240, 255}, GILT{255, 214, 60, 255};
static constexpr float SECS = 30.f, RUSH = 9.f, EDGE = MINI_R - 0.8f;      // RUSH: the last seconds, when they all come at once
static constexpr int GOLDEN = MINI_HENS - 1, FEW = 7;

static V3 spot(Rng& R, float r) { const float a = R.f() * TAU_F, d = std::sqrt(R.f()) * r; return v3(std::sin(a) * d, 0, std::cos(a) * d); }

static void drop(Game& g, int k, float y) {      // a new one comes down on a parachute, where it is not under somebody's nose
  MiniGame& m = g.mini; MiniHen& h = m.chicken.hen[k]; V3 best{}; float bd = -1;
  for (int n = 0; n < 4; n++) { const V3 p = spot(m.rng, EDGE - 1.f); float d = 99.f; for (const MiniRunner& r : m.r) if (r.on) d = std::min(d, distXZ(r.p, p)); if (d > bd) { bd = d; best = p; } }
  h = MiniHen{}; h.on = true; h.p = best; h.p.y = y; h.pp = h.p; h.yaw = m.rng.f() * TAU_F;
}

static void start(Game& g) { for (int k = 0; k < FEW; k++) drop(g, k, 0.f); for (int k = FEW; k < MINI_HENS; k++) g.mini.chicken.hen[k].off = 99.f; g.mini.chicken.golden = 5.f; }

static void caught(Game& g, int k, int i) {
  MiniGame& m = g.mini; MiniChickenState& s = m.chicken; MiniHen& h = s.hen[k]; MiniRunner& r = m.r[i]; const bool gold = k == GOLDEN; const V3 at = m.at + h.p;
  if (gold && s.n[i] < 64) s.gold[i] |= 1ull << s.n[i];
  s.n[i]++; s.from[i] = h.p; s.land[i] = 0; r.score += gold ? 3.f : 1.f; r.squash = 0.4f; h.on = false; h.off = s.rush ? 0.3f : 0.9f;
  if (gold) { s.golden = s.rush ? 1.5f : 6.f; h.off = 99.f; }
  static const char* w[6] = {"+1 BAWK!", "+1", "+1", "+1 GOTCHA!", "+1", "+1"};
  g.pop(gold ? "GOLDEN! +3" : w[m.rng.i(6)], at + v3(0, 2.2f, 0), gold ? YEL : MINT, gold ? 2.f : 1.15f);
  g.sfx(Sfx::Cluck, at, gold ? 1.5f : m.rng.range(0.9f, 1.3f), 1.f); g.sfx(gold ? Sfx::Kaching : Sfx::Pop, at, 0.9f + 0.04f * std::min(s.n[i], 15), 0.8f);      // every catch sounds a bit higher
  g.fx(FxKind::Feather, at + v3(0, 0.8f, 0), gold ? 26 : 14, v3(0, 2.4f, 0), gold ? GILT : FLUFF, 1.5f); if (gold) { g.fx(FxKind::Coin, at, 14, v3(0, 4, 0)); g.fx(FxKind::Confetti, at + v3(0, 1, 0), 24, v3(0, 5, 0)); miniYelp(g, i, 1.6f); g.doShake(0.2f); }
  if (s.n[i] == 8) { g.pop("CHICKEN TOWER!", miniAt(g, i) + v3(0, 5.f, 0), YEL, 1.7f); g.sfx(Sfx::Cheer, at, 1.2f, 0.7f); }
}

// the fox: comes over the rim, makes for whoever has the most, takes the top one and runs
static void fox(Game& g, float dt) {
  MiniGame& m = g.mini; MiniChickenState& s = m.chicken; MiniFox& f = s.fox; Rng& R = m.rng; f.pp = f.p;
  if (f.ph == FoxPh::Away) {
    if ((f.next -= dt) > 0 || m.T > SECS - 5.f) return; int who = -1; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on && !miniKid(g, i) && s.n[i] >= 2 && (who < 0 || s.n[i] > s.n[who])) who = i; if (who < 0) { f.next = 1.f; return; }
    const float a = std::atan2(-m.r[who].p.x, -m.r[who].p.z); const float next = f.next; f = MiniFox{}; f.next = next; f.ph = FoxPh::Hunt; f.who = who; f.p = f.pp = v3(std::sin(a), 0, std::cos(a)) * EDGE; f.p.y = f.pp.y = 0; g.pop("A FOX!", m.at + f.p + v3(0, 2.6f, 0), ORA, 2.2f); g.sfx(Sfx::Yip, m.at + f.p, 0.8f, 1.f); g.sfx(Sfx::Alarm, m.at, 1.1f, 0.4f); return;
  }
  f.t += dt; V3 dir; float sp; const V3 at = m.at + f.p;
  if (f.ph == FoxPh::Hunt) {
    MiniRunner& r = m.r[f.who]; dir = normXZ(r.p + r.v * 0.15f - f.p); sp = 5.9f + 0.25f * f.t;
    int hit = -1; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on && m.r[i].dashT > 0 && distXZ(m.r[i].p, f.p) < 1.7f) hit = i;
    if (hit >= 0 || f.t > 7.f) { f.ph = FoxPh::Run; f.t = 0; f.from = -1; if (hit >= 0) { g.pop("SHOO!", at + v3(0, 2.4f, 0), SKY, 1.5f); g.sfx(Sfx::Yip, at, 1.6f, 0.9f); g.fx(FxKind::Star, at + v3(0, 1, 0), 8, v3(0, 3, 0)); } }
    else if (distXZ(r.p, f.p) < 1.25f && s.n[f.who] > 0 && r.fall <= 0) {
      const int k = --s.n[f.who]; f.gold = k < 64 && (s.gold[f.who] >> k & 1); if (f.gold) s.gold[f.who] &= ~(1ull << k); r.score -= f.gold ? 3.f : 1.f; f.has = true; f.ph = FoxPh::Run; f.t = 0; f.from = f.who; s.robbed++; r.squash = 0.4f;
      g.pop(f.gold ? "NOT THE GOLDEN ONE!" : "YOINK!", at + v3(0, 3.f, 0), ORA, 1.8f); g.sfx(Sfx::Cluck, at, 1.6f, 1.f); g.sfx(Sfx::Yip, at, 1.1f, 0.9f); g.fx(FxKind::Feather, at + v3(0, 1.5f, 0), 20, v3(0, 3, 0), f.gold ? GILT : FLUFF, 1.4f); miniYelp(g, f.who, 1.5f);
    }
  } else {
    V3 away{}; for (const MiniRunner& r : m.r) if (r.on) { const float d = distXZ(r.p, f.p); if (d < 6.f) away = away + normXZ(f.p - r.p + v3(0.01f, 0, 0)) * sqr((6.f - d) / 6.f); }
    const float l = lenXZ(f.p); const V3 n = l > 0.1f ? f.p * (1.f / l) : v3(0, 0, 1); const bool leave = !f.has || f.t > 4.6f; dir = leave ? n + away * 0.4f : rotY(normXZ(away + normXZ(f.v) * 0.3f), 0.5f * std::sin(f.t * 5.f)); sp = f.has && !leave ? 5.6f - 0.25f * f.t : 6.4f;
    if (!leave && l > EDGE - 2.2f) { const float q = (l - EDGE + 2.2f) / 2.2f, side = dir.x * n.z - dir.z * n.x < 0 ? -1.f : 1.f; dir = dir - n * (q * 1.2f) + v3(n.z, 0, -n.x) * (side * q); }
    int by = -1; if (f.has && f.t > 0.5f) for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = m.r[i]; r.on && r.fall <= 0 && lenXZ(r.v) > 1.f && distXZ(r.p, f.p) < (r.dashT > 0 ? 1.7f : 1.3f) && (by < 0 || distXZ(r.p, f.p) < distXZ(m.r[by].p, f.p))) by = i;
    if (by >= 0) {
      f.has = false; f.t = 0; s.saved++; if (f.gold && s.n[by] < 64) s.gold[by] |= 1ull << s.n[by]; const bool gold = f.gold && s.n[by] < 64; s.n[by]++; m.r[by].score += gold ? 3.f : 1.f; s.from[by] = f.p; s.land[by] = 0;
      g.pop(by == f.from ? "GOT IT BACK!" : "MINE NOW!", at + v3(0, 2.8f, 0), YEL, 1.8f); g.sfx(Sfx::Kaching, at, 1.2f, 0.9f); g.sfx(Sfx::Yip, at, 1.7f, 0.9f); g.fx(FxKind::Feather, at + v3(0, 1, 0), 14, v3(0, 3, 0), gold ? GILT : FLUFF, 1.4f);
    }
    if (leave && l > EDGE - 0.4f) { if (f.has) { g.pop("BYE, CHICKEN!", at + v3(0, 2.4f, 0), SKY, 1.4f); g.sfx(Sfx::SlideDown, at, 1.2f, 0.7f); } f.ph = FoxPh::Away; f.has = false; f.next = R.range(5.f, 7.f); return; }
  }
  if (lenXZ(dir) > 1.f) dir = normXZ(dir); f.v = f.v + (dir * sp - f.v) * dampT(8.f, dt); f.p = f.p + f.v * dt; if (const float l = lenXZ(f.p); l > EDGE) { f.p.x *= EDGE / l; f.p.z *= EDGE / l; } f.run += lenXZ(f.v) * dt * 3.f; if (lenXZ(f.v) > 0.5f) f.yaw = lerpAngle(f.yaw, yawFromDir(f.v.x, f.v.z), dampT(12.f, dt));
}

static void step(Game& g, float dt) {
  MiniGame& m = g.mini; MiniChickenState& s = m.chicken; Rng& R = m.rng; const float u = sat(m.T / SECS);
  for (float& l : s.land) l += dt;
  fox(g, dt);
  if (!s.rush && m.T > SECS - RUSH) {      // everybody out of the henhouse
    s.rush = true; for (int k = FEW; k < GOLDEN; k++) s.hen[k].off = 0.12f * (k - FEW); s.golden = std::min(s.golden, 1.f);
    g.pop("STAMPEDE!", m.at + v3(0, 4.5f, 1.f), ORA, 2.5f); g.sfx(Sfx::Alarm, m.at, 1.3f, 0.6f); g.sfx(Sfx::Cluck, m.at, 0.7f, 1.f); g.doShake(0.35f);
  }
  if (!s.hen[GOLDEN].on && (s.golden -= dt) <= 0 && m.T < SECS - 1.5f) { drop(g, GOLDEN, 7.f); g.pop("GOLDEN CHICKEN!", m.at + s.hen[GOLDEN].p + v3(0, 2.f, 0), YEL, 1.7f); g.sfx(Sfx::Ding, m.at, 1.5f, 1.f); g.sfx(Sfx::Whistle, m.at, 1.2f, 0.6f); }
  for (int k = 0; k < MINI_HENS; k++) {
    MiniHen& h = s.hen[k]; h.pp = h.p; const bool gold = k == GOLDEN;
    if (!h.on) { if (!gold && (h.off -= dt) <= 0) drop(g, k, 6.5f); continue; }
    if (h.p.y > 0) {      // floating down, kicking
      h.p.y -= (s.rush ? 9.f : 7.f) * dt; h.run += dt * 20.f; h.yaw += dt * 1.5f; if (h.p.y <= 0) { h.p.y = 0; g.fx(FxKind::Dust, m.at + h.p, 4); g.sfx(Sfx::Cluck, m.at + h.p, R.range(1.1f, 1.5f), 0.35f); }
    } else {
      V3 away{}; float near = 99.f; for (const MiniRunner& r : m.r) if (r.on && r.fall <= 0) { const float d = distXZ(r.p, h.p); near = std::min(near, d); if (d < 5.f) away = away + normXZ(h.p - r.p + v3(0.01f, 0, 0)) * sqr((5.f - d) / 5.f); }
      const bool was = h.scared; h.scared = near < (was ? 5.f : 3.9f); h.think -= dt; h.trip = std::max(0.f, h.trip - dt);
      if (h.scared && !was && R.chance(0.3f)) g.sfx(Sfx::Cluck, m.at + h.p, R.range(1.2f, 1.7f), 0.4f);
      h.puff = sat(h.puff + dt * (h.scared ? 0.22f : -0.4f));      // nobody can chase one in vain for ever: it runs out of breath
      if (h.think <= 0) { h.think = h.scared ? R.range(0.25f, 0.6f) : R.range(0.6f, 1.6f); h.zig = h.scared ? (h.zig > 0 ? -1.f : 1.f) * R.range(0.4f, 1.f) : R.chance(0.45f) ? 9.f : R.range(-2.f, 2.f); }
      V3 dir; float sp;
      if (h.scared) {
        dir = rotY(normXZ(away), h.zig * 0.75f); sp = lerpf(4.9f, 6.2f, u) * (gold ? 1.13f : 1.f) * (1.f - 0.45f * h.puff);
        if (h.trip <= 0 && R.chance(dt * (gold ? 0.09f : 0.12f))) { h.trip = 0.9f; g.pop(R.chance(0.5f) ? "OOPS!" : "FLOP!", m.at + h.p + v3(0, 1.8f, 0), SKY, 0.9f); g.sfx(Sfx::Bonk, m.at + h.p, 1.7f, 0.4f); g.fx(FxKind::Feather, m.at + h.p, 4, v3(0, 1.5f, 0), FLUFF); }
      } else { dir = h.zig > 5.f ? v3() : fwdFromYaw(h.yaw + h.zig * dt * 3.f); sp = gold ? 2.6f : 1.5f; }      // 9: stands and pecks
      for (int j = 0; j < MINI_HENS; j++) if (j != k && s.hen[j].on && s.hen[j].p.y <= 0) { const float d = distXZ(s.hen[j].p, h.p); if (d < 1.2f) dir = dir + normXZ(h.p - s.hen[j].p + v3(0.01f * (k - j), 0, 0)) * (1.2f - d); }
      const float l = lenXZ(h.p); if (l > EDGE - 2.f) { const V3 n = h.p * (1.f / l); const float q = (l - EDGE + 2.f) * 0.5f, side = dir.x * n.z - dir.z * n.x < 0 ? -1.f : 1.f; dir = dir - n * (q * 1.1f) + v3(n.z, 0, -n.x) * (side * q * 0.9f); }      // along the rim, not into it
      if (lenXZ(dir) > 1.f) dir = normXZ(dir);
      const bool lies = h.trip > 0; h.v = h.v + (dir * (lies ? 0.f : sp) - h.v) * dampT(lies ? 3.f : h.scared ? 9.f : 5.f, dt);
      h.p = h.p + h.v * dt; if (const float q = lenXZ(h.p); q > EDGE) { h.p.x *= EDGE / q; h.p.z *= EDGE / q; }
      const float v = lenXZ(h.v); h.run += v * dt * 5.f; if (v > 0.4f && !lies) h.yaw = lerpAngle(h.yaw, yawFromDir(h.v.x, h.v.z), dampT(14.f, dt));
    }
    if (h.p.y > 0.9f) continue;
    int by = -1; float bd = 9.f; for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = m.r[i]; r.on && r.fall <= 0) { const float d = distXZ(r.p, h.p) - (r.dashT > 0 ? 1.6f : 1.2f) - (miniKid(g, i) ? 0.5f : 0.f); if (d < 0 && d < bd) { bd = d; by = i; } }
    if (by >= 0) caught(g, k, by);
  }
  if (R.chance(dt * (s.rush ? 5.f : 1.6f))) { const MiniHen& h = s.hen[R.i(MINI_HENS)]; if (h.on) g.sfx(Sfx::Cluck, m.at + h.p, R.range(0.8f, 1.6f), 0.3f); }
}

// robots: r.lane is the chicken they are after, r.jump says whether they have made up their mind
static MiniIn robot(Game& g, int i, float dt) {
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; MiniIn in; Rng& R = m.rng; const MiniChickenState& s = m.chicken; const int old = (int)r.lane;
  if (s.land[i] < 0.15f && r.jump) { r.jump = false; r.think = R.range(0.5f, 1.7f - r.skill); }      // proud for a moment
  if (r.think <= 0) {
    r.think = R.range(0.3f, 0.6f) + (1.f - r.skill) * 0.4f; float best = 0; int bk = -1;
    for (int k = 0; k < MINI_HENS; k++) { const MiniHen& h = s.hen[k]; if (!h.on || h.p.y > 3.5f) continue;
      const float d = distXZ(h.p, r.p); float w = (k == GOLDEN ? 1.9f : 1.f) * (1.f + 0.5f * h.puff + (h.trip > 0 ? 0.6f : 0.f)) / (1.6f + d) * R.range(0.55f + 0.4f * r.skill, 1.1f); if (r.jump && k == old) w *= 1.35f;
      for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && distXZ(m.r[j].p, h.p) < d - 0.5f) w *= 0.6f;
      if (w > best) { best = w; bk = k; } }
    r.jump = bk >= 0; r.lane = (float)std::max(0, bk); r.want = v3(R.range(-1.f, 1.f), 0, R.range(-1.f, 1.f)) * (1.7f - r.skill);      // want: how badly it aims
  }
  if (const MiniFox& f = s.fox; f.ph == FoxPh::Run && f.has && distXZ(f.p, r.p) < (f.from == i ? 6.f : 3.5f) * (0.5f + r.skill)) { miniGo(r, in, f.p + f.v * 0.25f, 0.f); in.x *= 0.9f; in.y *= 0.9f; if (r.dashCd <= 0 && distXZ(f.p, r.p) < 3.f && R.chance(dt * 1.5f)) in.hit = true; return in; }
  if (!r.jump || !s.hen[old].on) { if (r.jump) r.think = std::min(r.think, 0.2f); miniGo(r, in, v3(), 4.f); in.x *= 0.5f; in.y *= 0.5f; return in; }
  const MiniHen& h = s.hen[old]; const float d = distXZ(h.p, r.p); miniGo(r, in, h.p + h.v * std::min(0.3f, d * 0.08f) + r.want * std::min(1.f, d * 0.35f), 0.1f); in.x *= 0.72f + 0.12f * r.skill; in.y *= 0.72f + 0.12f * r.skill;      // out of breath, like the chickens
  if (r.dashCd <= 0 && d > 1.4f && d < 3.4f && h.p.y < 1.5f && R.chance(dt * 0.8f * r.skill)) in.hit = true;
  return in;
}

const MiniExt miniChicken = {.id = "chicken", .def = {"CHICKEN CHASE", "Catch chickens! They live on your head now.", "Golden ones count triple. Beware of the fox!", "DASH", SECS}, .start = start, .step = step, .robot = robot};

}  // namespace cc
