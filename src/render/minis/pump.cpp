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
    if (s.bang == i) continue;
    const float a = sat(s.air[i]), size = 0.7f + 2.5f * a, sh = a > 0.7f ? 0.05f * std::sin(t * 45.f + i) * (a - 0.7f) * 6.f : 0.f; const V3 b{sh, 0.35f + size * 0.55f, 2.3f};
    for (int e = 0; e < 5; e++) { const float u = e / 5.f, v = (e + 1) / 5.f; auto q = [&](float w) { return at + V3{lerpf(1.05f, 0.f, w), 0.14f + 0.05f * std::sin(w * 9.f + t * 20.f * s.kick[i]), lerpf(0.3f, 2.3f, w)}; }; c.g.add(P_CYL, between(q(u), q(v), 0.13f), C(60, 58, 80), Mode::Toon); }
    m.cone(0, 0.28f, 2.3f, 0.34f, 0.4f, 0.34f, mulc(col, 0.75f)); m.m_(MAT_GLOSS); m.sph(b.x, b.y + 0.1f, b.z, size, size * (1.08f - 0.05f * s.kick[i]), size, col); m.m_(MAT_NONE);
    M f{c.g, Xf::T(at.x + b.x, at.y + b.y + 0.1f, at.z + b.z) * Xf::RY(PI_F) * Xf::RX(-0.35f), 0, Mode::Toon};      // the face looks up at the camera
    f.eyes(0, size * 0.12f, size * 0.46f, 0.09f * size + 0.04f, 0.13f * size + 0.04f, std::sin(t * (2.f + a * 14.f)) * 0.35f * a, 0.1f); f.sph(0, -size * 0.14f, size * 0.47f, size * 0.16f, size * (0.04f + 0.2f * a * a), size * 0.06f, C(80, 30, 60));
  }
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {
  (void)t; const float k = g.mini.pump.kick[i]; P.arms = k > 0.3f ? Arms::Carry : Arms::Up; P.lean = 0.35f * k; P.mouth = 0.3f + 0.5f * k; root = root * Xf::T(0.f, 0.f, 0.f);
}

static void art(float x, float y, float r, float t) {
  const Color ink = C(20, 15, 40); const float u = std::fmod(t * 0.5f, 1.f), q = r * (0.25f + 0.35f * u), sh = u > 0.7f ? std::sin(t * 50.f) * r * 0.03f : 0.f;
  DrawCircle((int)(x + sh), (int)(y - r * 0.15f), q + r * 0.05f, ink); DrawCircle((int)(x + sh), (int)(y - r * 0.15f), q, C(255, 90, 120)); DrawCircle((int)(x + sh - q * 0.35f), (int)(y - r * 0.15f - q * 0.35f), q * 0.18f, WHITE);
  for (int s = -1; s <= 1; s += 2) { DrawCircle((int)(x + sh + s * q * 0.3f), (int)(y - r * 0.15f), q * 0.2f, WHITE); DrawCircle((int)(x + sh + s * q * 0.3f), (int)(y - r * 0.15f), q * 0.09f, ink); }
  DrawRectangleRounded(Rectangle{x - r * 0.4f, y + r * 0.6f, r * 0.8f, r * 0.14f}, 0.5f, 6, ink);
}

const MiniLook lookPump = {.deck = {{255, 160, 190, 255}, {250, 136, 170, 255}}, .nameY = 2.7f, .world = world, .pose = pose, .art = art};

}  // namespace cc
