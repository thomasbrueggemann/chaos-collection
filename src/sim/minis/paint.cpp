// SPLAT THE MAT: everybody rolls their colour over the floor, over the others' too. What counts is what is yours when the clock runs out.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, ORA{255, 170, 60, 255};
static constexpr float SECS = 30.f, RUSH = 8.f;

static Color inkOf(const Game& g, int i) { return i < 2 ? kPaints[g.pl[i].col % PAINT_COUNT].c : i == 2 ? Color{96, 205, 110, 255} : Color{255, 140, 205, 255}; }     // as miniColor, for the drops

// paints every square whose middle is that near; wave: seconds per metre for the picture. How many are new?
static int paint(MiniPaintState& s, float T, int i, V3 p, float r, float wave) {
  int fresh = 0; const int cx = (int)std::lround(p.x / MINI_CELL) + MINI_MAT / 2, cz = (int)std::lround(p.z / MINI_CELL) + MINI_MAT / 2, w = (int)(r / MINI_CELL) + 1;
  for (int z = std::max(0, cz - w); z <= std::min(MINI_MAT - 1, cz + w); z++) for (int x = std::max(0, cx - w); x <= std::min(MINI_MAT - 1, cx + w); x++) {
    const int k = z * MINI_MAT + x; const float d = distXZ(miniCell(k), p); if (d > r || !miniCellOn(k) || s.own[k] == i + 1) continue;
    if (s.own[k]) s.n[s.own[k] - 1]--; s.own[k] = (unsigned char)(i + 1); s.n[i]++; s.when[k] = T + d * wave; fresh++;
  }
  return fresh;
}

static void wipe(MiniPaintState& s, V3 p, float r) { for (int k = 0; k < MINI_MAT * MINI_MAT; k++) if (s.own[k] && distXZ(miniCell(k), p) < r) { s.n[s.own[k] - 1]--; s.own[k] = 0; s.wiped++; } }

// the cleaning robot: hums straight on, turns at the rim and leaves nothing but clean floor behind, unless somebody gives it a push
static void mop(Game& g, float dt) {
  MiniGame& m = g.mini; MiniPaintState& s = m.paint; MiniMop& q = s.mop; Rng& R = m.rng;
  if (!q.on) { if (m.T < 6.f || m.T > SECS - 3.f) return; q.on = true; const float a = R.f() * TAU_F; q.p = q.pp = v3(std::sin(a) * 8.2f, 0, std::cos(a) * 8.2f); q.yaw = a + PI_F + R.range(-0.4f, 0.4f); g.pop("CLEANING TIME!", m.at + q.p + v3(0, 2.6f, 0), Color{130, 215, 255, 255}, 2.f); g.sfx(Sfx::Beeper, m.at + q.p, 1.4f, 0.9f); return; }
  q.pp = q.p; q.cd = std::max(0.f, q.cd - dt); if (q.by >= 0 && (q.t -= dt) <= 0) { q.by = -1; g.pop("BEEP. BACK TO WORK.", m.at + q.p + v3(0, 2.4f, 0), Color{130, 215, 255, 255}, 1.1f); g.sfx(Sfx::Beeper, m.at + q.p, 1.f, 0.6f); }
  const V3 d = fwdFromYaw(q.yaw); q.p = q.p + d * ((q.by >= 0 ? 6.f : 3.6f) * dt); if (const float l = lenXZ(q.p); l > 8.3f) { q.p = q.p * (8.3f / l); const V3 n = q.p * (-1.f / 8.3f); q.yaw = yawFromDir(n.x, n.z) + R.range(-0.95f, 0.95f); g.sfx(Sfx::Bonk, m.at + q.p, 1.8f, 0.25f); }
  if (q.by >= 0) paint(s, m.T, q.by, q.p, 1.35f, 0.05f); else wipe(s, q.p, 1.15f);
  if (q.cd > 0) return;
  int by = -1; float bd = 1.6f; for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = m.r[i]; r.on && i != q.by && r.fall <= 0 && r.stun <= 0 && distXZ(r.p, q.p) < bd) { bd = distXZ(r.p, q.p); by = i; }
  if (by < 0) return;
  q.by = by; q.t = 5.f; q.cd = 0.9f; const V3 at = m.at + q.p, v = normXZ(q.p - m.r[by].p + v3(0.01f, 0, 0)); q.yaw = yawFromDir(v.x, v.z); m.r[by].squash = 0.35f; g.pop("HIJACKED!", at + v3(0, 2.6f, 0), YEL, 1.7f); g.sfx(Sfx::Zap, at, 1.3f, 0.8f); g.sfx(Sfx::Boing, at, 1.2f, 0.7f); g.fx(FxKind::Star, at + v3(0, 1, 0), 10, v3(0, 3, 0)); g.fx(FxKind::Goo, at, 10, v3(0, 3, 0), inkOf(g, by), 1.f);
}

static void start(Game& g) { MiniPaintState& s = g.mini.paint; s.next = 4.f; for (int i = 0; i < MINI_RUNNERS; i++) if (g.mini.r[i].on) paint(s, -9.f, i, g.mini.r[i].p, 1.3f, 0.f); }

static void move(Game& g, int i, MiniIn& in, float dt) { (void)i; (void)dt; if (g.mini.paint.rush) { in.x *= 1.25f; in.y *= 1.25f; } }      // faster feet at the end

static void splat(Game& g, int i, const MiniBucket& b) {
  MiniGame& m = g.mini; MiniPaintState& s = m.paint; const float R = b.big ? 4.1f : 3.0f; const Color ink = inkOf(g, i); const V3 at = m.at + b.p;
  const int got = paint(s, m.T, i, b.p, R, 0.07f); s.splat = b.p; s.splatT = m.T; s.splatR = R; s.splatBy = i;
  g.pop(b.big ? "MEGA SPLAT!" : "SPLAT!!", at + v3(0, 2.6f, 0), YEL, b.big ? 2.5f : 2.f); g.pop("+" + std::to_string(got), at + v3(0, 1.2f, -1.2f), WHITE, 1.4f);
  g.sfx(Sfx::Splat, at, b.big ? 0.6f : 0.8f, 1.f); g.sfx(Sfx::Splash, at, 0.8f, 0.8f); g.fx(FxKind::Goo, at + v3(0, 1.f, 0), b.big ? 60 : 38, v3(0, 4, 0), ink, 1.6f); g.fx(FxKind::Ring, at + v3(0, 0.3f, 0), 1, v3(), ink, 1.f); g.doShake(b.big ? 0.4f : 0.25f); miniYelp(g, i, 1.5f);
  for (int j = 0; j < MINI_RUNNERS; j++) if (MiniRunner& r = m.r[j]; j != i && r.on && r.fall <= 0 && distXZ(r.p, b.p) < R) { r.v = normXZ(r.p - b.p + v3(0.01f, 0, 0)) * 9.f; r.squash = 0.45f; if (!miniKid(g, j)) r.stun = 0.35f; g.pop("SPLASHED!", miniAt(g, j) + v3(0, 2.6f, 0), ORA, 1.f); g.sfx(Sfx::Boing, miniAt(g, j), 1.1f, 0.6f); }
}

static void step(Game& g, float dt) {
  MiniGame& m = g.mini; MiniPaintState& s = m.paint; Rng& R = m.rng;
  if (!s.rush && m.T > SECS - RUSH) { s.rush = true; s.next = 0.f; g.pop("PAINT FRENZY!", m.at + v3(0, 4.5f, 1.f), ORA, 2.5f); g.sfx(Sfx::Alarm, m.at, 1.4f, 0.6f); g.sfx(Sfx::Whoosh, m.at, 0.8f, 1.f); g.doShake(0.35f); }
  mop(g, dt);
  for (int i = 0; i < MINI_RUNNERS; i++) {      // the rollers; whoever is far behind gets a slightly wider one
    MiniRunner& r = m.r[i]; if (!r.on || r.fall > 0) continue; s.squish[i] -= dt;
    const bool dash = r.dashT > 0; const int n = paint(s, m.T, i, r.p, (dash ? 1.7f : 0.85f) + (s.rush ? 0.3f : 0.f) + (miniKid(g, i) ? 0.5f : 0.f) + (s.lead >= 0 && s.n[i] < s.n[s.lead] * 0.65f ? 0.3f : 0.f), 0.05f);
    if (n && s.squish[i] <= 0) { s.squish[i] = 0.16f; g.sfx(Sfx::Squelch, miniAt(g, i), R.range(1.5f, 2.1f), dash ? 0.4f : 0.16f); g.fx(FxKind::Goo, miniAt(g, i) + v3(0, 0.3f, 0), dash ? 5.f : 2.f, v3(0, 1.4f, 0), inkOf(g, i), 0.9f); }
  }
  // buckets: rather somewhere near whoever is behind, so nobody has lost before the end
  int last = -1, first = -1; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) { m.r[i].score = (float)s.n[i]; if (last < 0 || s.n[i] < s.n[last]) last = i; if (first < 0 || s.n[i] > s.n[first]) first = i; }
  if ((s.next -= dt) <= 0 && m.T < SECS - 1.6f) for (MiniBucket& b : s.b) if (!b.on) {
    s.next = s.rush ? 1.5f : R.range(4.f, 5.5f); float bd = 1e9f; b = MiniBucket{}; b.on = true; b.big = s.rush;
    for (int n = 0; n < 3; n++) { const float a = R.f() * TAU_F, d = std::sqrt(R.f()) * 7.f; const V3 p = v3(std::sin(a) * d, s.rush ? 9.f : 11.f, std::cos(a) * d); const float q = last >= 0 ? distXZ(p, m.r[last].p) : 0.f; if (q < bd && q > 1.5f) { bd = q; b.p = p; } } if (bd > 1e8f) b.p = v3(0, 9.f, 0);
    g.sfx(Sfx::Whistle, m.at + b.p, 1.3f, 0.5f); break;
  }
  for (MiniBucket& b : s.b) if (b.on) {
    b.t += dt; const bool up = b.p.y > 0; if (up && (b.p.y -= 7.f * dt) <= 0) { b.p.y = 0; b.t = 0; g.sfx(Sfx::Clang, m.at + b.p, 1.3f, 0.6f); g.fx(FxKind::Dust, m.at + b.p, 6); }
    if (b.p.y > 1.8f) continue;
    int by = -1; float bd = 9.f; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on && m.r[i].fall <= 0) { const float d = distXZ(m.r[i].p, b.p) - (miniKid(g, i) ? 1.7f : 1.3f); if (d < 0 && d < bd) { bd = d; by = i; } }
    if (by >= 0) { b.on = false; splat(g, by, b); }
  }
  s.leadT -= dt; if (first >= 0 && first != s.lead && (s.lead < 0 || s.n[first] > s.n[s.lead] + 2)) { if (s.lead >= 0 && s.leadT <= 0 && m.T > 3.f) { g.pop("IN THE LEAD!", miniAt(g, first) + v3(0, 3.6f, 0), YEL, 1.2f); g.sfx(Sfx::Ding, miniAt(g, first), 1.5f, 0.7f); s.leadT = 2.5f; } s.lead = first; }
  for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) m.r[i].score = (float)s.n[i];
}

// robots: the way with the most squares that aren't theirs, or a bucket if they have noticed it
static MiniIn robot(Game& g, int i, float dt) {
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; MiniIn in; Rng& R = m.rng; const MiniPaintState& s = m.paint;
  if (r.think <= 0) {
    r.think = R.range(0.35f, 0.7f) + (1.f - r.skill) * 0.4f; float best = -1e9f; const V3 at = r.p, go = normXZ(r.v);
    for (int k = 0; k < 12; k++) { const float a = (k + R.f()) * TAU_F / 12.f; const V3 d = fwdFromYaw(a); float w = (d.x * go.x + d.z * go.z) * 0.7f + R.range(0.f, 5.f) * (1.25f - r.skill);
      for (int q = 1; q <= 4; q++) { const V3 p = at + d * (q * 1.15f); if (lenXZ(p) > 8.6f) { w -= 1.f; continue; } const int c = ((int)std::lround(p.z / MINI_CELL) + MINI_MAT / 2) * MINI_MAT + (int)std::lround(p.x / MINI_CELL) + MINI_MAT / 2; w += s.own[c] == i + 1 ? 0.f : s.own[c] ? 1.1f : 1.f; }
      if (w > best) { best = w; r.want = at + d * 4.6f; } }
    if (const float l = lenXZ(r.want); l > 8.6f) r.want = r.want * (8.6f / l);
    if (s.mop.on && s.mop.by != i && distXZ(s.mop.p, r.p) < 4.f && R.chance(0.25f + 0.5f * r.skill)) r.want = s.mop.p + fwdFromYaw(s.mop.yaw) * 1.2f;
    r.jump = false; for (const MiniBucket& b : s.b) if (b.on && b.p.y < 7.f) { const float d = distXZ(b.p, r.p); bool mine = true; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && distXZ(m.r[j].p, b.p) < d - 1.5f) mine = false; if (R.chance(mine ? 0.45f + 0.4f * r.skill : 0.25f)) { r.want = flat(b.p); r.jump = true; } }
  }
  if (distXZ(r.want, r.p) < 0.5f) r.think = std::min(r.think, 0.08f);
  miniGo(r, in, r.want, 0.2f); if (r.dashCd <= 0 && distXZ(r.want, r.p) > 2.2f && R.chance(dt * 0.8f * r.skill)) in.hit = true;
  in.x *= 0.66f + 0.1f * r.skill; in.y *= 0.66f + 0.1f * r.skill;      // the roller is heavy
  return in;
}

const MiniExt miniPaint = {.id = "paint", .def = {"SPLAT THE MAT", "Run and paint the floor in your colour!", "Grab the buckets. Push the cleaning robot!", "DASH = WIDE", SECS}, .start = start, .move = move, .step = step, .robot = robot};

}  // namespace cc
