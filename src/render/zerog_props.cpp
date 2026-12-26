#include "render/zerog_props.hpp"
#include "sim/game.hpp"
#include <cmath>

namespace cc {
namespace {
inline Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
float frac01(uint32_t key, float k) { const float v = std::sin((float)(key % 9973) * 12.9898f + k) * 43758.5453f; return v - std::floor(v); }

// a great big arcade button: a plate with warning stripes and a fat shiny dome; `tip` leans its face towards the camera
void bigButton(DrawCtx& c, V3 at, float s, Color dome, Color stripe, float press, float tip) {
  Gfx& g = c.g;
  const V3 to = c.cam - at;
  const Xf b = Xf::T(at) * Xf::RY(yawFromDir(to.x, to.z)) * Xf::RX(tip);
  g.add(P_CYL, b * Xf::T(0, 0.14f * s, 0) * Xf::S(2.3f * s, 0.28f * s, 2.3f * s), C(70, 66, 92), Mode::Toon);
  for (int i = 0; i < 14; i++) {
    const float a = i * TAU_F / 14.f;
    g.add(P_BOX, b * Xf::T(std::sin(a) * 1.05f * s, 0.31f * s, std::cos(a) * 1.05f * s) * Xf::RY(a) * Xf::S(0.3f * s, 0.07f * s, 0.2f * s), i % 2 ? stripe : C(40, 36, 52), Mode::Toon);
  }
  g.add(P_CYL, b * Xf::T(0, 0.36f * s, 0) * Xf::S(1.7f * s, 0.18f * s, 1.7f * s), C(220, 220, 232), Mode::Toon);
  g.add(P_DOME, b * Xf::T(0, 0.42f * s, 0) * Xf::S(1.45f * s, (1.15f - 0.25f * press) * s, 1.45f * s), dome, Mode::Toon, exOf(0, MAT_EMIT));
  drawBillboard(c, at + V3{0, 0.8f * s, 0}, 3.6f * s, dome, Mode::Add, 0.28f + 0.12f * press);
}
}  // namespace

Floating::Floating(DrawCtx& c, const Game& g, uint32_t key, V3 pivot, float lo, float hi, float tilt, float shadow) : c_(c) {
  const float l = smooth(g.zg.lift);
  if (l <= 0.001f) return;
  on_ = true; was_ = c.g.pre;
  if (shadow > 0 && !was_.on) c.g.add(P_DISC, Xf::T(pivot.x, 0.04f, pivot.z) * Xf::S(shadow, 1, shadow), C(0, 0, 0), Mode::Shadow, 0.3f);
  const float ph = frac01(key, 1.f) * TAU_F;
  const float h = l * (lo + (hi - lo) * frac01(key, 2.f) + std::sin(c.time * 0.9f + ph) * 0.3f);
  const float roll = l * tilt * std::sin(c.time * 0.6f + ph), pitch = l * tilt * std::cos(c.time * 0.5f + ph * 1.7f);
  const Xf m = Xf::T(pivot + V3{0, h, 0}) * Xf::RZ(roll) * Xf::RX(pitch) * Xf::T(V3{-pivot.x, -pivot.y, -pivot.z});
  c.g.pre.on = true; c.g.pre.flat = true; c.g.pre.xf = was_.on ? m * was_.xf : m;
}

Floating::~Floating() {
  if (on_) c_.g.pre = was_;
}

void drawZeroG(DrawCtx& c, const Game& g) {
  const ZeroG& Z = g.zg;
  Gfx& gf = c.g;
  if (Z.shown) {
    const float pulse = 0.5f + 0.5f * std::sin(c.time * 4.f);
    bigButton(c, Z.button, 0.85f + 0.06f * pulse, C(178, 90, 235), C(255, 214, 40), pulse, 0.f);
    // a little "no!" sign behind it
    const V3 to = c.cam - Z.button; const float yaw = yawFromDir(to.x, to.z);
    const Xf f = Xf::T(Z.button) * Xf::RY(yaw) * Xf::T(0, 0, -1.35f);
    gf.add(P_CYL, f * Xf::T(0, 0.8f, 0) * Xf::S(0.12f, 1.6f, 0.12f), C(150, 150, 165), Mode::Toon);
    gf.add(P_CYL, f * Xf::T(0, 1.75f, 0) * Xf::RX(PI_F * 0.5f) * Xf::S(1.0f, 0.08f, 1.0f), C(232, 52, 58), Mode::Toon);
    gf.add(P_CYL, f * Xf::T(0, 1.75f, 0.03f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.74f, 0.08f, 0.74f), C(255, 250, 240), Mode::Toon);
    gf.add(P_BOX, f * Xf::T(0, 1.75f, 0.09f) * Xf::RZ(PI_F * 0.25f) * Xf::S(0.82f, 0.14f, 0.04f), C(232, 52, 58), Mode::Toon);
  }
  if (Z.on) {
    const V3 at = Z.back + V3{0, std::sin(c.time * 1.6f) * 0.2f - 0.6f, 0};
    // a beam from the street, so it can be found from anywhere
    gf.add(P_CYL, Xf::T(at.x, 7.f, at.z) * Xf::S(1.1f, 14.f, 1.1f), C(90, 255, 140), Mode::Add, 0.10f);
    gf.add(P_DISC, Xf::T(at.x, 0.05f, at.z) * Xf::S(3.4f, 1, 3.4f), C(90, 255, 140), Mode::Add, 0.22f);
    const bool locked = Z.t <= zg_rules::LOCK;
    bigButton(c, at, 1.15f, locked ? C(60, 160, 95) : C(70, 235, 110), C(255, 255, 255), 0.5f + 0.5f * std::sin(c.time * 3.f), 0.95f);
    gf.add(P_TORUS, Xf::T(at.x, at.y + 0.5f, at.z) * Xf::RY(c.time) * Xf::RX(std::sin(c.time * 0.8f) * 0.5f) * Xf::S(3.6f, 1.6f, 3.6f), C(255, 232, 90), Mode::Toon);
    // an arrow pointing down at it
    const float bob = std::fabs(std::sin(c.time * 3.f)) * 0.5f;
    gf.add(P_BOX, Xf::T(at.x, at.y + 3.4f + bob, at.z) * Xf::RY(c.time * 2.f) * Xf::S(0.45f, 0.9f, 0.45f), C(255, 232, 90), Mode::Toon);
    gf.add(P_CONE, Xf::T(at.x, at.y + 2.55f + bob, at.z) * Xf::RX(PI_F) * Xf::S(1.1f, 0.8f, 1.1f), C(255, 232, 90), Mode::Toon);
  }
  if (Z.lift > 0.01f)      // stars in broad daylight
    for (uint32_t i = 0; i < 40; i++) {
      const float tw = 0.5f + 0.5f * std::sin(c.time * 3.f + (float)i);
      const V3 p = g.tr.pos + V3{(frac01(i, 3.f) - 0.5f) * 46.f, 2.f + frac01(i, 4.f) * 10.f + std::sin(c.time * 0.5f + (float)i) * 0.6f, (frac01(i, 5.f) - 0.5f) * 46.f};
      drawBillboard(c, p, 0.25f + 0.3f * tw, i % 3 ? C(255, 245, 170) : C(205, 150, 255), Mode::Add, 0.85f * Z.lift, c.time + (float)i);
    }
}

}  // namespace cc
