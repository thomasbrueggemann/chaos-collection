// PUMP IT UP: everybody has a pump and two balloons. Hammer A until they go bang. Now and then every push counts double, and now and
// then a hedgehog lands on the balloon: whoever goes on pumping then loses air.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, SKY{130, 215, 255, 255}, ORA{255, 150, 60, 255}, MINT{140, 255, 160, 255};
static float whole(const MiniPumpState& s, int i) { return s.popped[i] + s.air[i]; }

static void start(Game& g) {
  for (int i = 0; i < MINI_RUNNERS; i++) { MiniRunner& r = g.mini.r[i]; r.p = r.pp = v3(6.3f - i * 4.2f, 0, -1.5f); r.yaw = r.pyaw = PI_F; r.lane = g.mini.rng.range(0.86f, 1.14f); }     // side by side, faces to the camera; lane: how a robot feels today
}

static void move(Game& g, int i, MiniIn& in, float dt) {
  MiniGame& m = g.mini; MiniPumpState& s = m.pump; MiniRunner& r = m.r[i]; in.x = in.y = 0;
  s.kick[i] = std::max(0.f, s.kick[i] - dt * 7.f); s.air[i] = std::max(0.f, s.air[i] - dt * 0.012f);        // it leaks a little
  if (!in.hit || s.bang >= 0) return;
  if (s.mood == PumpMood::Hedgehog && s.moodT > (miniKid(g, i) ? 0.9f : 0.5f)) {      // ouch
    s.kick[i] = 1.f; r.squash = 0.35f; if (s.ouch[i] > 0) return; s.ouch[i] = 0.35f; s.air[i] = std::max(0.f, s.air[i] - (miniKid(g, i) ? 0.03f : 0.08f)); const V3 at = miniAt(g, i) + v3(0, 3.2f, 0); g.pop(m.rng.chance(0.5f) ? "OUCH!" : "PRICKLY!", at, ORA, 1.3f); g.sfx(Sfx::Ow, at, 1.2f, 0.7f); g.fx(FxKind::Gas, at, 6, v3(0, 2, 0)); return;
  }
  float lead = 0; for (int j = 0; j < MINI_RUNNERS; j++) if (m.r[j].on) lead = std::max(lead, whole(s, j));
  s.air[i] += 0.0235f * (s.mood == PumpMood::Turbo ? 2.f : 1.f) * (miniKid(g, i) ? 1.35f : 1.f) * (1.f + 0.4f * (lead - whole(s, i)));      // whoever is behind catches up a little
  s.kick[i] = 1.f; r.squash = 0.35f;
  g.sfx(Sfx::Squeak, miniAt(g, i), 0.7f + s.air[i] * 0.9f, 0.45f);
  const int part = (int)(s.air[i] * 4.f);
  if (part > s.said[i]) { s.said[i] = part; static const char* w[4] = {"", "PFFT!", "BIGGER!", "UH-OH!"}; if (part < 4) g.pop(w[part], miniAt(g, i) + v3(0, 3.2f, 0), part == 3 ? YEL : SKY, 1.f); }
  if (s.air[i] >= 1.f && s.popped[i] + 1 < PUMP_BALLOONS) {
    s.popped[i]++; s.pop[i] = 0; s.air[i] = 0; s.said[i] = 0; const V3 at = miniAt(g, i) + v3(0, 3.f, 1.6f);
    g.pop("BANG! NEXT ONE!", at + v3(0, 1.f, 0), MINT, 1.6f); g.sfx(Sfx::BoomSmall, at, 1.5f, 0.8f); g.sfx(Sfx::Pop, at, 0.8f, 1.f); g.fx(FxKind::Confetti, at, 30, v3(0, 5, 0)); g.doShake(0.2f);
  } else if (s.air[i] >= 1.f) {
    s.bang = i; s.popped[i]++; s.pop[i] = 0; r.score = 100.f * PUMP_BALLOONS; const V3 at = miniAt(g, i) + v3(0, 3.f, 1.6f);
    g.pop("KA-BANG!", at + v3(0, 1.5f, 0), YEL, 2.4f); g.sfx(Sfx::BoomSmall, at, 1.3f, 1.f); g.sfx(Sfx::Pop, at, 0.6f, 1.f); g.fx(FxKind::Confetti, at, 70, v3(0, 6, 0)); g.fx(FxKind::Star, at, 16, v3(0, 4, 0)); g.doShake(0.45f); miniYelp(g, i, 1.6f);
  }
}

static void step(Game& g, float dt) {
  MiniGame& m = g.mini; MiniPumpState& s = m.pump; for (int i = 0; i < 4; i++) { s.pop[i] += dt; s.ouch[i] = std::max(0.f, s.ouch[i] - dt); s.react[i] -= dt; }
  if (s.mood == PumpMood::Plain) {
    if ((s.next -= dt) <= 0 && s.bang < 0) {
      s.last = m.beats++ == 0 ? false : s.last ? false : m.rng.chance(0.75f); s.mood = s.last ? PumpMood::Hedgehog : PumpMood::Turbo; s.moodT = 0; s.len = s.last ? m.rng.range(1.5f, 2.3f) : 2.f;
      for (int i = 0; i < 4; i++) { s.react[i] = m.rng.range(0.25f, 0.65f) + (1.f - m.r[i].skill) * 0.3f; s.daft[i] = m.rng.chance(0.3f); }
      g.sfx(s.last ? Sfx::RecordScratch : Sfx::FireWhoosh, m.at, 1.1f, 1.f); if (!s.last) g.sfx(Sfx::Whistle, m.at, 1.4f, 0.6f);
    }
  } else if ((s.moodT += dt) > s.len) { if (s.last) { g.pop("GO ON!", m.at + v3(0, 5.6f, 1.f), MINT, 1.8f); g.sfx(Sfx::Ding, m.at, 1.4f, 1.f); } s.mood = PumpMood::Plain; s.moodT = 0; s.next = m.rng.range(1.6f, 2.8f); }
  for (int i = 0; i < MINI_RUNNERS; i++) if (g.mini.r[i].on && i != s.bang) g.mini.r[i].score = std::floor((s.popped[i] + std::min(0.99f, s.air[i])) * 100.f);
}

static MiniIn robot(Game& g, int i, float dt) {
  MiniIn in; MiniPumpState& s = g.mini.pump; if (s.mood == PumpMood::Hedgehog && s.react[i] <= 0 && !(s.daft[i] && s.moodT < 1.2f)) return in;
  if ((s.beat[i] -= dt) > 0) return in;
  const float rate = (5.4f + 0.9f * g.mini.r[i].skill) * g.mini.r[i].lane * g.mini.rng.range(0.7f, 1.3f); s.beat[i] = 1.f / rate; in.hit = true; return in;
}

static bool over(const Game& g) { return g.mini.pump.bang >= 0; }

const MiniExt miniPump = {.id = "pump", .def = {"PUMP IT UP", "Hammer the button! Two bangs win!", "Hedgehog on your balloon? HANDS OFF!", "PUMP!", 40.f}, .a = MiniBtn::Own,
                          .clock = false, .bump = false, .stick = false, .start = start, .move = move, .step = step, .robot = robot, .over = over};

}  // namespace cc
