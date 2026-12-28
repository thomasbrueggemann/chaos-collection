// GNOME ALONE: red light, green light with a giant garden gnome. Sneak to his cookie jar while he hums; when he whips round, freeze and pretend
// to be a garden gnome (or wear a cardboard box: that fools him once). Runners slide a little, so stopping takes nerve; a dash is quick and hard to stop. Every cookie is heard.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, SKY{130, 215, 255, 255}, ORA{255, 170, 60, 255};
static constexpr float SPEED = 2.65f, ACCEL = 10.f, DASH = 5.2f, REACH = 1.9f; static constexpr int GOAL = 3;

static V3 bed(int i) { const float x = 4.2f - i * 2.8f; return v3(x, 0, GNOME_JAR - std::sqrt(sqr(GNOME_JAR - GNOME_START) - x * x)); }      // everybody's place at the start: all of them equally far from the jar
static float way(V3 p) { return sat(1.f - (distXZ(p, v3(0, 0, GNOME_JAR)) - REACH) / (GNOME_JAR - GNOME_START - REACH)); }

static void hum(Game& g) { MiniGame& m = g.mini; MiniGnomeState& s = m.gnome; s.ph = GnomePh::Hum; s.t = 0; const float u = sat(m.T / 30.f); s.len = m.rng.range(lerpf(1.7f, 1.1f, u), lerpf(3.3f, 2.5f, u)); for (int i = 0; i < 4; i++) { s.react[i] = m.rng.range(0.12f, 0.5f); s.brake[i] = s.daft[i] = false; } }

static void start(Game& g) {
  for (int i = 0; i < MINI_RUNNERS; i++) { MiniRunner& r = g.mini.r[i]; r.p = r.pp = bed(i); r.yaw = r.pyaw = 0; }
  hum(g); g.mini.gnome.len = 1.9f;
}

static void home(Game& g, int i, bool won) {
  MiniGnomeState& s = g.mini.gnome; MiniRunner& r = g.mini.r[i]; s.boxed[i] = s.peek[i] = false; s.fly[i] = 0.001f; s.from[i] = r.p; s.won[i] = won; s.own[i] = 0; r.v = v3(); r.dashT = 0;
}

static void move(Game& g, int i, MiniIn& in, float dt) {
  MiniGnomeState& s = g.mini.gnome; MiniRunner& r = g.mini.r[i]; if (s.fly[i] > 0) { in = MiniIn{}; r.v = v3(); return; }
  const bool stun = r.stun > 0; if (in.hit && !stun && r.dashCd <= 0) {
    const V3 d = std::hypot(in.x, in.y) > 0.2f ? normXZ(v3(in.x, 0, in.y)) : fwdFromYaw(r.yaw); r.v = r.v + d * DASH; s.own[i] += DASH; r.dashT = 0.35f; r.dashCd = 2.f; r.squash = -0.5f; g.sfx(Sfx::Whoosh, miniAt(g, i), 1.3f, 0.6f); g.fx(FxKind::Dust, miniAt(g, i), 6);
  }
  const float want = stun ? 0.f : std::min(1.f, std::hypot(in.x, in.y)) * SPEED * (i < 2 && g.pl[i].kid ? 1.08f : 1.f);
  s.own[i] = approach(s.own[i], want, (stun ? 9.f : r.dashT > 0 ? ACCEL * 0.3f : ACCEL) * dt);      // the same sums as in arenaMove, without the shoves
}

static void step(Game& g, float dt) {
  MiniGame& m = g.mini; MiniGnomeState& s = m.gnome; Rng& R = m.rng; s.t += dt; s.huff = std::max(0.f, s.huff - dt); const V3 G = m.at + v3(0, 2.4f, GNOME_Z);
  const float warn = lerpf(0.85f, 0.6f, sat(m.T / 25.f));
  if (s.ph == GnomePh::Hum) {
    s.turn = approach(s.turn, 0.f, dt * 5.f);
    if ((s.beat -= dt) <= 0) { static const signed char tn[8] = {0, 4, 7, 4, 5, 2, 0, -5}; s.beat = 0.3f; g.sfx(Sfx::Voice5, G, 0.62f * std::pow(2.f, tn[s.note++ % 8] / 12.f), 0.5f); if (s.note % 2) g.fx(FxKind::Note, G + v3(1.6f, 1.2f, -1.f), 1, v3(0, 2, 0)); }
    if (s.t >= s.len) {
      s.ph = GnomePh::Warn; s.t = 0; s.len = warn; s.fake = s.looks > 0 && s.fakes == 0 && R.chance(0.3f); s.fakes = s.fake ? 1 : 0; g.sfx(Sfx::Slurp, G, 1.8f, 0.8f); g.sfx(Sfx::Alarm, G, 1.4f, 0.25f); g.pop("HUH?", G + v3(-2.8f, 0.6f, -1.f), ORA, 1.5f);
      for (int i = 0; i < 4; i++) { s.react[i] = R.range(0.1f, 0.42f) + (1.f - m.r[i].skill) * 0.15f; s.daft[i] = R.chance(0.14f + (1.f - m.r[i].skill) * 0.2f); }
    }
  } else if (s.ph == GnomePh::Warn) {
    if (s.t >= s.len) {
      if (s.fake) { g.pop("...NAH.", G + v3(-2.8f, 0.6f, -1.f), SKY, 1.3f); g.sfx(Sfx::Hiccup, G, 0.8f, 0.7f); hum(g); s.len *= 0.8f; }
      else { s.ph = GnomePh::Look; s.t = 0; s.looks++; s.len = R.range(1.1f, 2.f); g.sfx(Sfx::RecordScratch, G, 1.3f, 0.9f); g.sfx(Sfx::Bonk, G, 0.5f, 0.8f); g.doShake(0.22f); }
    }
  } else {
    s.turn = approach(s.turn, 1.f, dt * 8.f);
    if (s.t >= s.len) { hum(g); g.sfx(Sfx::GrannyBlah, G, 0.6f, 0.5f); g.pop(R.chance(0.5f) ? "HMPF." : "JUST GNOMES.", G + v3(-2.8f, 0.6f, -1.f), SKY, 1.1f); }
  }
  const bool look = s.ph == GnomePh::Look;
  if (!s.boxOn && (s.boxNext -= dt) <= 0) { s.boxOn = true; s.boxNext = 8.f; s.box = v3(R.range(-3.6f, 3.6f), 0, R.range(-3.8f, -1.2f)); g.pop("A BOX!", m.at + s.box + v3(0, 2.4f, 0), YEL, 1.5f); g.sfx(Sfx::Drop, m.at + s.box, 1.f, 0.9f); g.fx(FxKind::Dust, m.at + s.box, 10); }
  for (int i = 0; i < 4 && s.boxOn; i++) if (const MiniRunner& r = m.r[i]; r.on && !s.boxed[i] && s.fly[i] <= 0 && r.stun <= 0 && distXZ(r.p, s.box) < 1.35f) { s.boxed[i] = true; s.peek[i] = false; s.boxOn = false; g.pop("SNEAKY BOX!", miniAt(g, i) + v3(0, 3.f, 0), YEL, 1.6f); g.sfx(Sfx::Grab, miniAt(g, i), 1.f, 1.f); }
  if (!look) for (int i = 0; i < 4; i++) if (s.peek[i]) { s.peek[i] = s.boxed[i] = false; const V3 at = miniAt(g, i); g.fx(FxKind::Dust, at + v3(0, 1, 0), 14); g.sfx(Sfx::Pop, at, 0.8f, 0.7f); }      // it falls to pieces
  for (int i = 0; i < 4; i++) {
    MiniRunner& r = m.r[i]; if (!r.on) continue; const V3 at = miniAt(g, i); s.seen[i] = std::max(0.f, s.seen[i] - dt);
    if (s.fly[i] > 0) {      // head over heels back to the flower bed
      s.fly[i] += dt; const float u = sat(s.fly[i] / GNOME_FLY); const V3 to = bed(i); r.p = s.from[i] + (to - s.from[i]) * u; r.p.y = 4.2f * 4.f * u * (1.f - u) * (0.5f + 0.5f * way(s.from[i])); r.v = v3(); r.yaw = lerpAngle(r.yaw, 0, dampT(6.f, dt));
      if (u >= 1.f) { s.fly[i] = 0; r.p = to; r.squash = 0.5f; r.stun = s.won[i] || miniKid(g, i) ? 0.f : 0.5f; g.sfx(Sfx::Boing, m.at + to, 1.1f + 0.1f * i, 0.6f); g.fx(FxKind::Dust, m.at + to, 7); }
      s.statue[i] = 0; continue;
    }
    if (look && s.t > (miniKid(g, i) ? 0.45f : 0.17f) && s.own[i] > (miniKid(g, i) ? 1.6f : 0.9f) && r.stun <= 0 && s.boxed[i]) { if (!s.peek[i]) { s.peek[i] = true; g.pop(R.chance(0.5f) ? "JUST A BOX." : "HM. A BOX.", G + v3(-2.8f, 0.6f, -1.f), SKY, 1.3f); g.sfx(Sfx::Hiccup, G, 0.7f, 0.6f); } }
    else if (look && s.t > (miniKid(g, i) ? 0.45f : 0.17f) && s.own[i] > (miniKid(g, i) ? 1.6f : 0.9f) && r.stun <= 0) {
      static const char* w[5] = {"GOTCHA!", "I SEE YOU!", "SHOO!", "MY COOKIES!", "NICE TRY!"}; s.seen[i] = 0.7f; s.huff = 0.8f; home(g, i, false);
      g.pop(w[R.i(5)], at + v3(0, 2.8f, 0), ORA, 1.6f); g.sfx(Sfx::AngryGibber, G, 1.1f, 0.8f); g.sfx(Sfx::Sproing, at, 1.f, 1.f); g.sfx(Sfx::SlideUp, at, 1.2f, 0.6f); miniYelp(g, i, 1.6f); g.fx(FxKind::Star, at + v3(0, 1, 0), 12, v3(0, 4, 0)); g.fx(FxKind::Dust, at, 10); g.doShake(0.25f); continue;
    }
    s.statue[i] = approach(s.statue[i], look && s.own[i] < 0.9f ? 1.f : 0.f, dt * 8.f);
    if (distXZ(r.p, v3(0, 0, GNOME_JAR)) < REACH && r.stun <= 0) {
      s.cookies[i]++; const bool last = s.cookies[i] >= GOAL; g.pop(last ? "COOKIE KING!" : "COOKIE!", at + v3(0, 2.8f, 0), YEL, last ? 2.2f : 1.6f); g.sfx(Sfx::Chomp, at, 1.f, 1.f); g.sfx(Sfx::Kaching, at, 1.f + 0.15f * s.cookies[i], 0.8f); g.fx(FxKind::Confetti, at + v3(0, 1.5f, 0), last ? 60 : 24, v3(0, 5, 0));
      if (!last) home(g, i, true);
      if (s.ph == GnomePh::Hum && !last) s.len = std::min(s.len, s.t + 0.55f);        // CRUNCH: he has heard that
    }
  }
  for (int i = 0; i < 4; i++) if (m.r[i].on) m.r[i].score = s.cookies[i] + (s.cookies[i] >= GOAL ? 0.f : 0.9f * (s.fly[i] > 0 ? 0.f : way(m.r[i].p)));     // with the same number of cookies, whoever is closer to the next one
}

static MiniIn robot(Game& g, int i, float dt) {
  MiniIn in; MiniGame& m = g.mini; MiniGnomeState& s = m.gnome; MiniRunner& r = m.r[i]; if (s.fly[i] > 0) return in;
  s.react[i] -= dt;
  if (r.think <= 0) { r.think = m.rng.range(0.6f, 1.4f); r.lane = bed(i).x * 0.24f + m.rng.range(-0.35f, 0.35f); r.want.x = m.rng.range(0.8f, 1.f); }
  if (s.boxed[i]) { miniGo(r, in, v3(r.lane, 0, GNOME_JAR), 0.f); in.x *= 0.9f; in.y *= 0.9f; return in; }      // nobody here but us boxes
  if (s.ph == GnomePh::Look) { if (s.daft[i] && s.t < 0.3f) in.y = 1.f; return in; }                    // too greedy: one step too many
  if (s.ph == GnomePh::Warn && s.react[i] <= 0 && !s.daft[i]) return in;
  if (s.ph == GnomePh::Hum && s.react[i] > 0) return in;
  if (s.boxOn && distXZ(r.p, s.box) < 3.6f && r.p.z < s.box.z + 0.6f) { miniGo(r, in, s.box, 0.f); in.x *= r.want.x; in.y *= r.want.x; return in; }
  const float u = way(r.p); miniGo(r, in, v3(r.lane, 0, u > 0.8f ? GNOME_JAR : GNOME_JAR - 1.f), 0.f); in.x *= r.want.x; in.y *= r.want.x;
  if (s.ph == GnomePh::Hum && r.dashCd <= 0 && s.t < 1.f && m.rng.chance(dt * 0.6f)) in.hit = true;
  return in;
}

static bool over(const Game& g) { for (int c : g.mini.gnome.cookies) if (c >= GOAL) return true; return false; }

const MiniExt miniGnome = {.id = "gnome", .def = {"GNOME ALONE", "Steal 3 cookies behind his back!", "He turns round? FREEZE! Or hide in a box.", "RISKY DASH", 45.f}, .a = MiniBtn::Own, .speed = SPEED, .accel = ACCEL,
                           .start = start, .move = move, .step = step, .robot = robot, .over = over};

}  // namespace cc
