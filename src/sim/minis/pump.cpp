// PUMP IT UP: everybody has a pump and a balloon. Hammer A until yours goes bang. Ten seconds of pure thumb.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, SKY{130, 215, 255, 255};

static void start(Game& g) {
  for (int i = 0; i < MINI_RUNNERS; i++) { MiniRunner& r = g.mini.r[i]; r.p = r.pp = v3(6.3f - i * 4.2f, 0, -1.5f); r.yaw = r.pyaw = PI_F; r.lane = g.mini.rng.range(0.86f, 1.14f); }     // side by side, faces to the camera; lane: how a robot feels today
}

static void move(Game& g, int i, MiniIn& in, float dt) {
  MiniGame& m = g.mini; MiniPumpState& s = m.pump; MiniRunner& r = m.r[i]; in.x = in.y = 0;
  s.kick[i] = std::max(0.f, s.kick[i] - dt * 7.f); s.air[i] = std::max(0.f, s.air[i] - dt * 0.012f);        // it leaks a little
  if (!in.hit || s.bang >= 0) return;
  float lead = 0; for (float a : s.air) lead = std::max(lead, a);
  s.air[i] += 0.0155f * (miniKid(g, i) ? 1.35f : 1.f) * (1.f + 0.5f * (lead - s.air[i]));      // whoever is behind catches up a little
  s.kick[i] = 1.f; r.squash = 0.35f;
  g.sfx(Sfx::Squeak, miniAt(g, i), 0.7f + s.air[i] * 0.9f, 0.45f);
  const int part = (int)(s.air[i] * 4.f);
  if (part > s.said[i]) { s.said[i] = part; static const char* w[4] = {"", "PFFT!", "BIGGER!", "UH-OH!"}; if (part < 4) g.pop(w[part], miniAt(g, i) + v3(0, 3.2f, 0), part == 3 ? YEL : SKY, 1.f); }
  if (s.air[i] >= 1.f) {
    s.bang = i; r.score = 100.f; const V3 at = miniAt(g, i) + v3(0, 3.f, 1.6f);
    g.pop("KA-BANG!", at + v3(0, 1.5f, 0), YEL, 2.4f); g.sfx(Sfx::BoomSmall, at, 1.3f, 1.f); g.sfx(Sfx::Pop, at, 0.6f, 1.f); g.fx(FxKind::Confetti, at, 70, v3(0, 6, 0)); g.fx(FxKind::Star, at, 16, v3(0, 4, 0)); g.doShake(0.45f); miniYelp(g, i, 1.6f);
  }
}

static void step(Game& g, float dt) {
  (void)dt; MiniPumpState& s = g.mini.pump;
  for (int i = 0; i < MINI_RUNNERS; i++) if (g.mini.r[i].on && i != s.bang) g.mini.r[i].score = std::floor(std::min(0.99f, s.air[i]) * 100.f);
}

static MiniIn robot(Game& g, int i, float dt) {
  MiniIn in; MiniPumpState& s = g.mini.pump; if ((s.beat[i] -= dt) > 0) return in;
  const float rate = (5.4f + 0.9f * g.mini.r[i].skill) * g.mini.r[i].lane * g.mini.rng.range(0.7f, 1.3f); s.beat[i] = 1.f / rate; in.hit = true; return in;
}

static bool over(const Game& g) { return g.mini.pump.bang >= 0; }

const MiniExt miniPump = {.id = "pump", .def = {"PUMP IT UP", "Hammer the button! First bang wins!", "Faster! FASTER!", "PUMP!", 25.f}, .a = MiniBtn::Own,
                          .clock = false, .bump = false, .stick = false, .start = start, .move = move, .step = step, .robot = robot, .over = over};

}  // namespace cc
