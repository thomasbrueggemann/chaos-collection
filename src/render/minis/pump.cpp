// PUMP IT UP: a foot pump, a hose and a balloon with a face that gets more and more worried.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

static void world(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniPumpState& s = mg.pump;
  for (int i = 0; i < MINI_RUNNERS; i++) {
    const MiniRunner& r = mg.r[i]; if (!r.on) continue;
    const V3 at = mg.at + r.p; const Color col = miniColor(g, i); M m{c.g, Xf::T(at), 0, Mode::Toon};
    const float k = s.kick[i] * 0.45f;      // the handle goes down
    m.rbox(1.05f, 0.1f, 0, 0.9f, 0.18f, 0.7f, 0.06f, C(60, 58, 80)); m.cyl(1.05f, 0.62f, 0, 0.42f, 1.0f, 0.42f, C(235, 90, 90)); m.cyl(1.05f, 1.42f - k, 0, 0.12f, 0.8f, 0.12f, C(210, 214, 226)); m.rbox(1.05f, 1.84f - k, 0, 0.85f, 0.16f, 0.2f, 0.07f, C(60, 58, 80));
    for (int e = 0; e < PUMP_BALLOONS; e++) { m.m_(e < s.popped[i] ? MAT_EMIT : MAT_NONE); m.sph(1.05f - 0.28f + e * 0.56f, 0.62f, -0.4f, 0.36f, e < s.popped[i] ? C(255, 226, 80) : C(120, 60, 90)); m.m_(MAT_NONE); }      // done and to do
    if (s.bang == i) continue;
    const bool bunny = s.popped[i] > 0; const float a = sat(s.air[i]), size = 0.7f + 2.5f * a, sh = a > 0.7f ? 0.05f * std::sin(t * 45.f + i) * (a - 0.7f) * 6.f : 0.f; const V3 b{sh, 0.35f + size * 0.55f, 2.3f};
    for (int e = 0; e < 5; e++) { const float u = e / 5.f, v = (e + 1) / 5.f; auto q = [&](float w) { return at + V3{lerpf(1.05f, 0.f, w), 0.14f + 0.05f * std::sin(w * 9.f + t * 20.f * s.kick[i]), lerpf(0.3f, 2.3f, w)}; }; c.g.add(P_CYL, between(q(u), q(v), 0.13f), C(60, 58, 80), Mode::Toon); }
    m.cone(0, 0.28f, 2.3f, 0.34f, 0.4f, 0.34f, mulc(col, 0.75f)); m.m_(MAT_GLOSS); m.sph(b.x, b.y + 0.1f, b.z, size, size * (1.08f - 0.05f * s.kick[i]), size, col); m.m_(MAT_NONE);
    M f{c.g, Xf::T(at.x + b.x, at.y + b.y + 0.1f, at.z + b.z) * Xf::RY(PI_F) * Xf::RX(-0.35f), 0, Mode::Toon};      // the face looks up at the camera
    if (bunny) { m.m_(MAT_GLOSS); for (int e = -1; e <= 1; e += 2) { const float w = std::sin(t * 5.f + e + i) * 0.1f; M q{c.g, Xf::T(at.x + b.x + e * size * 0.24f, at.y + b.y + size * 0.52f, at.z + b.z) * Xf::RZ(-e * 0.22f + w), 0, Mode::Toon}; q.m_(MAT_GLOSS); q.sph(0, size * 0.28f, 0, size * 0.26f, size * 0.8f, size * 0.24f, col); q.sph(0, size * 0.28f, -size * 0.09f, size * 0.13f, size * 0.55f, size * 0.12f, C(255, 214, 226)); } m.m_(MAT_NONE); }      // the second one is a rabbit
    if (s.mood == PumpMood::Hedgehog) {
      const float u = s.moodT, y = u < 0.35f ? 6.f * (1.f - u / 0.35f) : 0.18f * std::fabs(std::sin(t * 9.f + i)) * (s.ouch[i] > 0 ? 3.f : 0.6f); M h{c.g, Xf::T(at.x + b.x, at.y + b.y + size * 0.54f + y, at.z + b.z - (bunny ? size * 0.2f : 0.f)) * Xf::RY(PI_F) * Xf::S(1.15f), 0, Mode::Toon};
      h.sph(0, 0.42f, 0, 1.0f, 0.85f, 1.05f, C(120, 78, 52)); for (int e = 0; e < 22; e++) { const float q = e * 2.4f, v = 0.15f + 0.8f * (e + 0.5f) / 22.f, w = std::sqrt(1.f - v * v); const V3 d{std::sin(q) * w, v, std::cos(q) * w - 0.12f}; h.g.add(P_CONE, h.base * Xf::T(0, 0.4f, 0) * between(d * 0.36f, d * 0.8f, 0.2f) * Xf::T(0, 0.5f, 0), e & 1 ? C(84, 52, 38) : C(214, 176, 130), Mode::Toon); }
      h.sph(0, 0.34f, 0.42f, 0.55f, 0.5f, 0.5f, C(240, 206, 170)); h.sph(0, 0.36f, 0.7f, 0.16f, C(30, 22, 36)); h.eyes(0, 0.5f, 0.56f, 0.08f, 0.13f, 0, 0); for (int e = -1; e <= 1; e += 2) h.sph(e * 0.26f, 0.0f, 0.22f, 0.2f, 0.14f, 0.28f, C(240, 206, 170));
    }
    if (s.mood == PumpMood::Turbo) { for (int e = 0; e < 3; e++) { const float u = std::fmod(t * 1.8f + e / 3.f, 1.f); c.g.add(P_HOOP, Xf::T(at.x + 1.05f, at.y + 0.2f + u * 2.f, at.z) * Xf::S(1.9f - u * 0.6f, 2.f, 1.9f - u * 0.6f), C(120, 255, 140), Mode::Toon, exOf(0, MAT_EMIT)); } }
    f.eyes(0, size * 0.12f, size * 0.46f, 0.09f * size + 0.04f, 0.13f * size + 0.04f, std::sin(t * (2.f + a * 14.f)) * 0.35f * a, 0.1f); f.sph(0, -size * 0.14f, size * 0.47f, size * 0.16f, size * (0.04f + 0.2f * a * a), size * 0.06f, C(80, 30, 60));
  }
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {
  (void)t; const float k = g.mini.pump.kick[i]; P.arms = k > 0.3f ? Arms::Carry : Arms::Up; P.lean = 0.35f * k; P.mouth = 0.3f + 0.5f * k; root = root * Xf::T(0.f, 0.f, 0.f);
}

static void hud(const Game& g, Rectangle F, float t) {      // what counts right now, big enough for the last row of the sofa
  const MiniPumpState& s = g.mini.pump; if (g.mini.ph != MiniPh::Play || s.mood == PumpMood::Plain) return; const bool stop = s.mood == PumpMood::Hedgehog; const float u = F.height / 1080.f, fs = (150.f + 12.f * std::sin(t * 18.f)) * u * std::min(1.f, 0.4f + s.moodT * 5.f), y = F.y + F.height * 0.62f;
  const Color a = stop ? C(235, 45, 60) : C(70, 200, 100); const float w = ui::textWidth(stop ? "HANDS OFF!" : "TURBO x2!", fs) + 90 * u; DrawRectangleRounded(Rectangle{F.x + F.width / 2 - w / 2 - 8 * u, y - 22 * u, w + 16 * u, fs + 44 * u}, 0.35f, 8, C(20, 15, 40)); DrawRectangleRounded(Rectangle{F.x + F.width / 2 - w / 2, y - 14 * u, w, fs + 28 * u}, 0.35f, 8, a);
  ui::text(stop ? "HANDS OFF!" : "TURBO x2!", F.x + F.width / 2, y, fs, WHITE, ui::Center, C(20, 15, 40), fs * 0.07f);
}

static void art(float x, float y, float r, float t) {
  const Color ink = C(20, 15, 40); const float u = std::fmod(t * 0.5f, 1.f), q = r * (0.25f + 0.35f * u), sh = u > 0.7f ? std::sin(t * 50.f) * r * 0.03f : 0.f;
  DrawCircle((int)(x + sh), (int)(y - r * 0.15f), q + r * 0.05f, ink); DrawCircle((int)(x + sh), (int)(y - r * 0.15f), q, C(255, 90, 120)); DrawCircle((int)(x + sh - q * 0.35f), (int)(y - r * 0.15f - q * 0.35f), q * 0.18f, WHITE);
  for (int s = -1; s <= 1; s += 2) { DrawCircle((int)(x + sh + s * q * 0.3f), (int)(y - r * 0.15f), q * 0.2f, WHITE); DrawCircle((int)(x + sh + s * q * 0.3f), (int)(y - r * 0.15f), q * 0.09f, ink); }
  DrawRectangleRounded(Rectangle{x - r * 0.4f, y + r * 0.6f, r * 0.8f, r * 0.14f}, 0.5f, 6, ink);
}

const MiniLook lookPump = {.deck = {{255, 160, 190, 255}, {250, 136, 170, 255}}, .nameY = 2.7f, .world = world, .pose = pose, .art = art, .hud = hud};

}  // namespace cc
