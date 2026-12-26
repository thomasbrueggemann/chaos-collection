// City place (Neon Night Market): shops with flats above, neon signs, market stalls, lantern strings across the street, the tram
// with its rails, crossings, barriers and overhead wire, and the lights of it all. See render/place_props.hpp.
#include "render/place_props.hpp"

namespace cc {

using namespace city;

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static float r01(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return (hs(a * 2654435761u ^ hs(b + 0x9e3779b9u ^ hs(c * 40503u + 7u))) & 0xffffff) / 16777216.f; }

static const Color kNeon[] = {{255, 70, 170, 255}, {60, 230, 255, 255}, {255, 225, 60, 255}, {120, 255, 120, 255}, {255, 120, 40, 255}, {190, 110, 255, 255}};
static constexpr int NEONS = 6;

// a neon sign that buzzes: now and then (flaky ones more often) it blinks off for a moment
static bool neonOn(int seed, float t, bool flaky) {
  const int slot = (int)(t * 9.f);
  const float r = r01((uint32_t)seed, (uint32_t)slot, 77);
  if (flaky) return !(r < 0.16f || (r < 0.3f && std::fmod(t * 0.37f + seed * 0.13f, 1.f) < 0.12f));
  return r > 0.015f;
}
static Color dimmed(Color c, bool on) { return on ? c : mulc(c, 0.18f); }

// neon tube between two points of a frame
static void tube(Gfx& g, const Xf& f, V3 a, V3 b, float w, Color col) { g.add(P_CYL, f * between(a, b, w), col, Mode::Lit, exOf(0, MAT_EMIT)); }
static void tubeArc(Gfx& g, const Xf& f, V3 c0, float r, float a0, float a1, int n, float w, Color col) {   // arc in the frame's XY plane
  V3 prev{c0.x + std::cos(a0) * r, c0.y + std::sin(a0) * r, c0.z};
  for (int i = 1; i <= n; i++) { const float a = a0 + (a1 - a0) * i / n; V3 q{c0.x + std::cos(a) * r, c0.y + std::sin(a) * r, c0.z}; tube(g, f, prev, q, w, col); prev = q; }
}

// ---------------------------------------------------------------------------------------------------- shop signs
// The shop's picture (no words: a donut, a noodle bowl, a teddy, a fish in a crown, a washing machine, a cat, an apple, a tulip, a note),
// in the frame's XY plane facing +z, about `s` tall, with a neon outline. Used on the fascia, the blade sign and the rooftop billboard.
static void shopIcon(DrawCtx& c, const Xf& f0, int kind, float s, Color neon, bool on, int seed) {
  Gfx& g = c.g;
  const Xf f = f0 * Xf::S(s);
  M m{g, f, 0, Mode::Toon};
  const float t = c.time;
  const Color nc = dimmed(neon, on);
  const float w = 0.045f;
  switch (kind) {
    case Bakery: {   // a donut with sprinkles
      m.tor(0, 0, 0, 0.9f, 0.9f, 0.9f, C(214, 160, 96), PI_F * 0.5f);
      m.tor(0, 0.02f, 0.07f, 0.84f, 0.6f, 0.84f, C(255, 140, 190), PI_F * 0.5f);
      for (int i = 0; i < 9; i++) { const float a = i * 0.7f; m.box(std::cos(a) * 0.32f, std::sin(a) * 0.32f, 0.17f, 0.1f, 0.03f, 0.03f, i % 3 == 0 ? C(255, 240, 90) : (i % 3 == 1 ? C(90, 200, 255) : C(255, 255, 255)), 0, 0, a * 2.f); }
      tubeArc(g, f, V3{0, 0, 0.22f}, 0.53f, 0, TAU_F, 18, w, nc);
      break; }
    case Noodles: {  // a steaming bowl with chopsticks
      m.dome(0, -0.05f, 0, 0.95f, 0.62f, 0.5f, C(230, 60, 60), PI_F);
      m.box(0, -0.2f, 0.25f, 0.8f, 0.07f, 0.02f, C(255, 240, 230));
      m.cyl(0, 0.0f, 0, 0.92f, 0.06f, 0.46f, C(250, 220, 140));
      m.cyl(0.25f, 0.32f, 0.1f, 0.04f, 0.8f, 0.04f, C(200, 150, 90), 0, -0.45f); m.cyl(0.36f, 0.3f, 0.1f, 0.04f, 0.8f, 0.04f, C(200, 150, 90), 0, -0.6f);
      for (int k = 0; k < 3; k++) {   // steam squiggles
        const float x = -0.3f + k * 0.24f, ph = t * 3.f + k * 1.7f;
        for (int j = 0; j < 4; j++) tube(g, f, V3{x + std::sin(ph + j) * 0.06f, 0.12f + j * 0.12f, 0.22f}, V3{x + std::sin(ph + j + 1) * 0.06f, 0.24f + j * 0.12f, 0.22f}, w, nc);
      }
      tubeArc(g, f, V3{0, -0.05f, 0.27f}, 0.47f, PI_F, TAU_F, 10, w, nc);
      tube(g, f, V3{-0.47f, -0.05f, 0.27f}, V3{0.47f, -0.05f, 0.27f}, w, nc);
      break; }
    case Toys: {     // a teddy bear head
      m.sph(0, -0.05f, 0, 0.78f, 0.72f, 0.4f, C(176, 116, 70));
      for (int s2 = -1; s2 <= 1; s2 += 2) { m.sph(s2 * 0.32f, 0.3f, 0, 0.3f, 0.3f, 0.2f, C(176, 116, 70)); m.sph(s2 * 0.32f, 0.3f, 0.06f, 0.16f, 0.16f, 0.12f, C(240, 190, 150)); }
      m.sph(0, -0.17f, 0.15f, 0.34f, 0.26f, 0.2f, C(240, 200, 160));
      m.sph(0, -0.11f, 0.26f, 0.12f, 0.08f, 0.06f, C(50, 30, 30));
      m.eyes(0, 0.05f, 0.2f, 0.06f, 0.1f, std::sin(t * 0.7f + seed) * 0.6f, 0);
      tubeArc(g, f, V3{0, -0.03f, 0.22f}, 0.52f, -PI_F * 0.15f, PI_F * 1.15f, 14, w, nc);
      break; }
    case Fish: {     // a fish wearing a crown, flapping its tail
      const float flap = std::sin(t * 4.f + seed) * 0.35f;
      m.sph(0.05f, 0, 0, 0.82f, 0.5f, 0.3f, C(90, 170, 230));
      m.sph(0.1f, -0.08f, 0.06f, 0.55f, 0.24f, 0.2f, C(200, 235, 255));
      { M tl{g, f * Xf::T(-0.38f, 0, 0) * Xf::RZ(flap), 0, Mode::Toon}; tl.prism(-0.18f, 0, 0, 0.36f, 0.5f, 0.12f, C(70, 140, 220)); }
      m.eyes(0.28f, 0.06f, 0.12f, 0.06f, 0.0f, 0.4f, 0.f);
      for (int i = 0; i < 3; i++) m.cone(-0.05f + i * 0.12f, 0.32f, 0, 0.1f, 0.18f, 0.06f, C(255, 210, 50));
      m.box(0.07f, 0.24f, 0, 0.36f, 0.06f, 0.06f, C(255, 210, 50));
      tube(g, f, V3{-0.42f, 0, 0.2f}, V3{0.05f, 0.3f, 0.2f}, w, nc); tube(g, f, V3{0.05f, 0.3f, 0.2f}, V3{0.46f, 0, 0.2f}, w, nc);
      tube(g, f, V3{-0.42f, 0, 0.2f}, V3{0.05f, -0.28f, 0.2f}, w, nc); tube(g, f, V3{0.05f, -0.28f, 0.2f}, V3{0.46f, 0, 0.2f}, w, nc);
      break; }
    case Laundry: {  // a washing machine with a sock sneaking out
      m.rbox(0, 0, 0, 0.8f, 0.86f, 0.3f, 0.08f, C(240, 244, 248));
      m.box(0, 0.33f, 0.16f, 0.66f, 0.1f, 0.02f, C(120, 130, 150));
      m.tor(0, -0.06f, 0.16f, 0.56f, 0.4f, 0.56f, C(170, 176, 190), PI_F * 0.5f);
      { const Xf d = f * Xf::T(0, -0.06f, 0.17f) * Xf::RZ(t * 5.f); g.add(P_CYL, d * Xf::RX(PI_F * 0.5f) * Xf::S(0.42f, 0.02f, 0.42f), on ? C(80, 160, 255) : C(40, 70, 120), Mode::Lit, exOf(0, MAT_EMIT));
        for (int i = 0; i < 3; i++) g.add(P_SPHERE, d * Xf::T(std::cos(i * 2.1f) * 0.12f, std::sin(i * 2.1f) * 0.12f, 0.02f) * Xf::S(0.1f, 0.1f, 0.03f), i == 0 ? C(255, 90, 120) : (i == 1 ? C(255, 230, 80) : C(255, 255, 255)), Mode::Toon); }
      m.rbox(0.2f, -0.35f, 0.18f, 0.12f, 0.24f, 0.05f, 0.03f, C(255, 90, 120), 0, 0, 0.3f + std::sin(t * 2.f) * 0.2f);
      tube(g, f, V3{-0.45f, -0.48f, 0.2f}, V3{-0.45f, 0.48f, 0.2f}, w, nc); tube(g, f, V3{0.45f, -0.48f, 0.2f}, V3{0.45f, 0.48f, 0.2f}, w, nc);
      tube(g, f, V3{-0.45f, 0.48f, 0.2f}, V3{0.45f, 0.48f, 0.2f}, w, nc); tube(g, f, V3{-0.45f, -0.48f, 0.2f}, V3{0.45f, -0.48f, 0.2f}, w, nc);
      break; }
    case Pets: {     // a cat face that winks
      m.sph(0, -0.06f, 0, 0.8f, 0.66f, 0.36f, C(255, 170, 70));
      for (int s2 = -1; s2 <= 1; s2 += 2) { m.cone(s2 * 0.25f, 0.3f, 0, 0.26f, 0.3f, 0.14f, C(255, 170, 70), 0, -s2 * 0.25f); m.cone(s2 * 0.24f, 0.28f, 0.05f, 0.13f, 0.17f, 0.05f, C(255, 200, 200), 0, -s2 * 0.25f); }
      for (int s2 = -1; s2 <= 1; s2 += 2) for (int k = -1; k <= 1; k++) m.box(s2 * 0.34f, -0.13f + k * 0.05f, 0.2f, 0.26f, 0.015f, 0.015f, C(60, 40, 30), 0, 0, k * 0.15f * s2);
      m.sph(0, -0.1f, 0.18f, 0.08f, 0.06f, 0.05f, C(255, 120, 150));
      { const bool wink = std::fmod(t * 0.5f + seed * 0.3f, 3.f) < 0.3f; m.eyes(-0.13f, 0.04f, 0.16f, 0.055f, 0, 0.2f, 0); if (!wink) m.eyes(0.13f, 0.04f, 0.16f, 0.055f, 0, 0.2f, 0); else m.box(0.13f, 0.04f, 0.18f, 0.12f, 0.025f, 0.02f, C(60, 40, 30)); }
      tubeArc(g, f, V3{0, -0.08f, 0.2f}, 0.46f, -PI_F * 0.05f, PI_F * 1.05f, 14, w, nc);
      tube(g, f, V3{-0.46f, -0.1f, 0.2f}, V3{0.46f, -0.1f, 0.2f}, w, mulc(nc, 0.9f));
      break; }
    case Grocer: {   // an apple and a pear, best friends
      m.sph(-0.18f, -0.05f, 0, 0.6f, 0.56f, 0.36f, C(230, 50, 50)); m.cyl(-0.18f, 0.28f, 0.02f, 0.04f, 0.16f, 0.04f, C(110, 70, 40)); m.sph(-0.06f, 0.3f, 0.02f, 0.18f, 0.06f, 0.08f, C(90, 190, 70));
      m.sph(0.25f, -0.12f, 0, 0.42f, 0.42f, 0.3f, C(190, 220, 70)); m.sph(0.25f, 0.1f, 0, 0.26f, 0.34f, 0.24f, C(190, 220, 70));
      m.eyes(-0.18f, 0, 0.17f, 0.045f, 0, 0.4f, 0); m.eyes(0.25f, -0.07f, 0.15f, 0.04f, 0, -0.4f, 0);
      tubeArc(g, f, V3{0, -0.03f, 0.22f}, 0.55f, 0, TAU_F, 18, w, nc);
      break; }
    case Flowers: {  // a tulip that sways
      const float sw = std::sin(t * 1.5f + seed) * 0.12f;
      M fl{g, f * Xf::T(0, -0.5f, 0) * Xf::RZ(sw), 0, Mode::Toon};
      fl.cyl(0, 0.35f, 0, 0.05f, 0.7f, 0.05f, C(70, 160, 70));
      fl.sph(-0.15f, 0.3f, 0, 0.3f, 0.12f, 0.06f, C(90, 190, 80)); fl.sph(0.15f, 0.42f, 0, 0.3f, 0.12f, 0.06f, C(90, 190, 80));
      fl.sph(0, 0.86f, 0, 0.38f, 0.42f, 0.3f, C(255, 90, 140));
      for (int s2 = -1; s2 <= 1; s2 += 2) fl.cone(s2 * 0.12f, 1.06f, 0, 0.16f, 0.22f, 0.14f, C(255, 90, 140));
      tube(g, f, V3{-0.3f, -0.5f, 0.2f}, V3{0.3f, -0.5f, 0.2f}, w, nc);
      tubeArc(g, f * Xf::T(0, -0.5f, 0) * Xf::RZ(sw), V3{0, 0.86f, 0.2f}, 0.26f, -PI_F * 0.2f, PI_F * 1.2f, 10, w, nc);
      break; }
    default: {       // music: a bouncing eighth note
      const float b = std::fabs(std::sin(t * 3.f + seed)) * 0.06f;
      m.sph(-0.18f, -0.32f + b, 0, 0.34f, 0.26f, 0.18f, C(40, 40, 60));
      m.box(-0.03f, 0.08f + b, 0, 0.06f, 0.78f, 0.06f, C(40, 40, 60));
      m.box(0.12f, 0.36f + b, 0, 0.28f, 0.1f, 0.05f, C(40, 40, 60), 0, 0, -0.5f);
      tube(g, f, V3{0.02f, -0.3f + b, 0.15f}, V3{0.02f, 0.46f + b, 0.15f}, w, nc);
      tube(g, f, V3{0.02f, 0.46f + b, 0.15f}, V3{0.3f, 0.24f + b, 0.15f}, w, nc);
      tubeArc(g, f, V3{-0.18f, -0.32f + b, 0.15f}, 0.18f, 0, TAU_F, 10, w, nc);
      break; }
  }
}

// ---------------------------------------------------------------------------------------------------- the shops
// goods in a shop window: on a shelf between x0 and x1, the shelf at height y, depth z (the glass is a little in front)
static void windowGoods(DrawCtx& c, M& m, int kind, float x0, float x1, float y, float z, int seed) {
  const float t = c.time;
  const int n = std::max(2, (int)((x1 - x0) / 0.62f));
  m.rboxm(MAT_WOOD, (x0 + x1) * 0.5f, y - 0.05f, z, x1 - x0, 0.08f, 0.55f, 0.02f, C(150, 106, 70));
  for (int i = 0; i < n; i++) {
    const float x = x0 + (i + 0.5f) * (x1 - x0) / n;
    const float r = r01(seed, i, 3);
    switch (kind) {
      case Bakery:
        if (i % 3 == 0) { m.cyl(x, y + 0.2f, z, 0.06f, 0.36f, 0.06f, C(230, 230, 236)); m.cyl(x, y + 0.4f, z, 0.5f, 0.04f, 0.5f, C(235, 235, 240)); m.cyl(x, y + 0.55f, z, 0.42f, 0.26f, 0.42f, r > 0.5f ? C(255, 170, 200) : C(120, 70, 50)); m.sph(x, y + 0.72f, z, 0.12f, C(230, 40, 50)); }
        else if (i % 3 == 1) { m.sph(x, y + 0.12f, z, 0.5f, 0.24f, 0.26f, C(214, 150, 80)); for (int k = 0; k < 3; k++) m.box(x - 0.12f + k * 0.12f, y + 0.22f, z + 0.08f, 0.04f, 0.05f, 0.14f, C(240, 210, 160), 0, 0, 0.5f); }
        else { for (int k = 0; k < 2; k++) m.tor(x + (k - 0.5f) * 0.24f, y + 0.08f, z, 0.24f, 0.24f, 0.24f, k ? C(255, 140, 190) : C(130, 80, 50)); }
        break;
      case Noodles:
        if (i % 2 == 0) { m.dome(x, y + 0.14f, z, 0.42f, 0.3f, 0.42f, C(240, 240, 240), PI_F); m.cyl(x, y + 0.14f, z, 0.38f, 0.03f, 0.38f, C(240, 200, 120)); float sm = std::fmod(t * 0.5f + r, 1.f); drawBillboard(c, m.base.apply(V3{x, y + 0.4f + sm * 0.5f, z}), 0.25f + sm * 0.3f, C(250, 250, 255), Mode::Alpha, 0.35f * (1.f - sm)); }
        else { m.sph(x, y + 0.42f, z - 0.1f, 0.26f, 0.32f, 0.26f, C(230, 50, 40)); m.cyl(x, y + 0.62f, z - 0.1f, 0.12f, 0.06f, 0.12f, C(250, 200, 70)); }
        break;
      case Toys:
        if (i % 3 == 0) { m.sph(x, y + 0.2f, z, 0.3f, 0.32f, 0.26f, C(176, 116, 70)); m.sph(x, y + 0.45f, z, 0.24f, C(176, 116, 70)); m.eyes(x, y + 0.47f, z + 0.12f, 0.03f, 0.05f, 0, 0); }
        else if (i % 3 == 1) { m.cone(x, y + 0.4f, z, 0.2f, 0.7f, 0.2f, C(240, 240, 250)); m.cone(x, y + 0.85f, z, 0.2f, 0.22f, 0.2f, C(230, 50, 60)); }
        else { m.rbox(x - 0.1f, y + 0.1f, z, 0.2f, 0.2f, 0.2f, 0.03f, C(255, 210, 60)); m.rbox(x + 0.1f, y + 0.1f, z, 0.2f, 0.2f, 0.2f, 0.03f, C(80, 150, 240)); m.rbox(x, y + 0.3f, z, 0.2f, 0.2f, 0.2f, 0.03f, C(240, 80, 90)); }
        break;
      case Fish:
        m.rbox(x, y + 0.04f, z, 0.56f, 0.08f, 0.4f, 0.03f, C(220, 240, 255));
        m.sph(x, y + 0.14f, z, 0.46f, 0.14f, 0.18f, r > 0.5f ? C(150, 170, 190) : C(240, 140, 110));
        m.eyes(x + 0.17f, y + 0.17f, z + 0.08f, 0.025f, 0, 0.5f, 0);
        break;
      case Laundry: {
        m.rbox(x, y + 0.3f, z, 0.54f, 0.6f, 0.4f, 0.04f, C(240, 244, 248));
        const Xf d = m.base * Xf::T(x, y + 0.27f, z + 0.21f) * Xf::RZ(t * (3.f + r * 4.f));
        c.g.add(P_CYL, d * Xf::RX(PI_F * 0.5f) * Xf::S(0.34f, 0.02f, 0.34f), C(70, 150, 240), Mode::Lit, exOf(0, MAT_EMIT));
        c.g.add(P_SPHERE, d * Xf::T(0.08f, 0, 0.02f) * Xf::S(0.1f, 0.1f, 0.03f), r > 0.5f ? C(255, 90, 120) : C(255, 230, 80), Mode::Toon);
        break; }
      case Pets:
        if (i % 2 == 0) { m.sph(x, y + 0.2f, z, 0.36f, 0.3f, 0.3f, C(250, 160, 70)); m.sph(x + 0.12f, y + 0.36f, z + 0.05f, 0.22f, C(250, 160, 70)); for (int s2 = -1; s2 <= 1; s2 += 2) m.cone(x + 0.12f + s2 * 0.07f, y + 0.5f, z + 0.05f, 0.07f, 0.1f, 0.05f, C(250, 160, 70)); m.eyes(x + 0.12f, y + 0.38f, z + 0.15f, 0.025f, 0.04f, 0, 0); m.cyl(x - 0.17f, y + 0.28f, z, 0.05f, 0.3f, 0.05f, C(250, 160, 70), 0, std::sin(t * 3.f + r * 6.f) * 0.5f); }
        else { c.g.add(P_SPHERE, m.base * Xf::T(x, y + 0.24f, z) * Xf::S(0.42f), C(150, 210, 255), Mode::Glass, 0.35f); m.sph(x + std::sin(t * 1.3f + r * 5.f) * 0.08f, y + 0.22f, z, 0.12f, 0.08f, 0.06f, C(255, 140, 30)); }
        break;
      case Grocer:
        m.rboxm(MAT_WOOD, x, y + 0.1f, z, 0.52f, 0.2f, 0.4f, 0.02f, C(170, 120, 70));
        for (int k = 0; k < 4; k++) m.sph(x - 0.12f + (k % 2) * 0.24f, y + 0.24f + (k / 2) * 0.12f, z + (k / 2 ? 0.f : 0.06f), 0.2f, (i % 3 == 0) ? C(255, 150, 30) : (i % 3 == 1 ? C(230, 50, 50) : C(150, 210, 60)));
        break;
      case Flowers:
        m.cyl(x, y + 0.15f, z, 0.28f, 0.3f, 0.28f, C(120, 140, 170));
        for (int k = 0; k < 4; k++) { const float a = k * 1.6f + r * 3.f; m.cyl(x + std::cos(a) * 0.06f, y + 0.4f, z + std::sin(a) * 0.06f, 0.025f, 0.4f, 0.025f, C(70, 150, 70)); m.sph(x + std::cos(a) * 0.1f, y + 0.62f, z + std::sin(a) * 0.1f, 0.15f, (k + i) % 3 == 0 ? C(255, 90, 140) : ((k + i) % 3 == 1 ? C(255, 220, 70) : C(200, 120, 255))); }
        break;
      default:   // music
        if (i % 3 == 0) { m.sph(x, y + 0.25f, z, 0.36f, 0.42f, 0.12f, C(220, 120, 50)); m.box(x, y + 0.65f, z, 0.07f, 0.5f, 0.05f, C(80, 50, 30)); m.cyl(x, y + 0.25f, z + 0.07f, 0.1f, 0.01f, 0.1f, C(40, 30, 20), PI_F * 0.5f); }
        else if (i % 3 == 1) { m.cyl(x, y + 0.18f, z, 0.4f, 0.36f, 0.4f, C(230, 60, 70)); m.cyl(x, y + 0.37f, z, 0.38f, 0.02f, 0.38f, C(240, 240, 240)); }
        else { m.mat = MAT_METAL; m.tor(x, y + 0.3f, z, 0.4f, 0.4f, 0.4f, C(240, 200, 80), PI_F * 0.5f); m.cone(x + 0.15f, y + 0.55f, z, 0.24f, 0.3f, 0.24f, C(240, 200, 80)); m.mat = 0; }
        break;
    }
  }
}

// a window of the flats above: frame, glass (lit or dark), curtains, sometimes a silhouette, a cat, a plant or a telly glow
static void flatWindow(DrawCtx& c, M& m, float x, float y, float z, float w, float h, const Lot& l, int seed, bool lit, bool near) {
  const Color trim = l.trim;
  m.rbox(x, y, z, w + 0.24f, h + 0.24f, 0.1f, 0.04f, trim);
  m.rbox(x, y + h * 0.5f + 0.2f, z + 0.02f, w + 0.5f, 0.2f, 0.16f, 0.04f, l.roof);     // lintel
  m.rbox(x, y - h * 0.5f - 0.1f, z + 0.1f, w + 0.4f, 0.1f, 0.28f, 0.03f, mulc(l.roof, 0.92f));   // sill
  const int kind = (int)(r01(seed, 5) * 6.f);
  const Color warm[4] = {C(255, 206, 120), C(255, 170, 110), C(255, 150, 190), C(150, 230, 255)};
  Color gc = lit ? warm[seed % 4] : C(38, 46, 74);
  if (lit && kind == 3) gc = mixcol(C(110, 170, 255), C(190, 220, 255), 0.5f + 0.5f * std::sin(c.time * 7.f + seed) * std::sin(c.time * 3.1f));   // the telly is on
  if (lit) m.rboxm(MAT_EMIT, x, y, z + 0.04f, w, h, 0.04f, 0.02f, mulc(gc, 0.75f));
  else { m.rboxm(MAT_GLASS, x, y, z + 0.04f, w, h, 0.04f, 0.02f, gc); m.box(x - w * 0.2f, y + h * 0.1f, z + 0.07f, w * 0.1f, h * 0.7f, 0.01f, C(90, 110, 160), 0, 0, 0.35f); }
  m.rbox(x, y, z + 0.08f, 0.05f, h, 0.04f, 0.02f, trim);
  m.rbox(x, y + h * 0.15f, z + 0.08f, w, 0.05f, 0.04f, 0.02f, trim);
  if (!near) return;
  if (lit && kind <= 1) {   // curtains
    const Color cc = seed % 3 == 0 ? C(230, 90, 110) : (seed % 3 == 1 ? C(250, 200, 90) : C(110, 170, 220));
    m.rbox(x - w * 0.5f + 0.15f, y, z + 0.1f, 0.3f, h * 0.96f, 0.04f, 0.02f, cc);
    m.rbox(x + w * 0.5f - 0.15f, y, z + 0.1f, 0.3f, h * 0.96f, 0.04f, 0.02f, cc);
  }
  if (lit && kind == 1) {   // somebody dancing
    const float b = std::sin(c.time * 5.f + seed) * 0.08f;
    m.sph(x + b, y - 0.1f, z + 0.07f, 0.42f, 0.5f, 0.04f, C(40, 26, 50));
    m.sph(x + b * 1.4f, y + 0.32f, z + 0.07f, 0.28f, 0.3f, 0.04f, C(40, 26, 50));
    m.box(x + b + 0.26f, y + 0.12f, z + 0.07f, 0.08f, 0.42f, 0.03f, C(40, 26, 50), 0, 0, -0.6f + std::sin(c.time * 5.f + seed) * 0.5f);
  }
  if (lit && kind == 2 && !c.nobody) {   // somebody peeking at the truck
    drawEyes(c.g, m.base * Xf::T(x, y - 0.05f, z + 0.1f), 0.17f, 0.2f, V2{std::sin(c.time * 0.8f + seed) * 0.8f, 0}, V2{std::sin(c.time * 0.8f + seed) * 0.8f, 0}, std::fmod(c.time + seed, 4.f) > 3.85f ? 1.f : 0.f);
  }
  if (kind == 4) {          // a cat on the sill
    const float tw = std::sin(c.time * 2.f + seed) * 0.4f;
    m.sph(x + 0.25f, y - h * 0.5f + 0.1f, z + 0.18f, 0.36f, 0.24f, 0.22f, seed % 2 ? C(60, 60, 66) : C(240, 150, 60));
    m.sph(x + 0.42f, y - h * 0.5f + 0.28f, z + 0.2f, 0.2f, seed % 2 ? C(60, 60, 66) : C(240, 150, 60));
    for (int s2 = -1; s2 <= 1; s2 += 2) m.cone(x + 0.42f + s2 * 0.06f, y - h * 0.5f + 0.42f, z + 0.2f, 0.06f, 0.1f, 0.05f, seed % 2 ? C(60, 60, 66) : C(240, 150, 60));
    m.eyes(x + 0.42f, y - h * 0.5f + 0.3f, z + 0.3f, 0.025f, 0.04f, 0, 0);
    m.cyl(x + 0.05f, y - h * 0.5f - 0.05f, z + 0.25f, 0.05f, 0.4f, 0.05f, seed % 2 ? C(60, 60, 66) : C(240, 150, 60), 0, tw);
  }
  if (kind == 5) {          // a window box of flowers
    m.rbox(x, y - h * 0.5f - 0.28f, z + 0.25f, w + 0.1f, 0.26f, 0.3f, 0.05f, C(120, 84, 56));
    for (int i = 0; i < 4; i++) { const float fx = x - w * 0.4f + i * w * 0.27f; m.sph(fx, y - h * 0.5f - 0.1f, z + 0.25f, 0.2f, 0.16f, 0.2f, C(70, 150, 66)); m.sph(fx, y - h * 0.5f, z + 0.25f, 0.12f, (seed + i) % 2 ? C(255, 100, 140) : C(255, 215, 70)); }
  }
}

bool drawCityBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) {
  if (l.kind != LotKind::Shop) return false;
  (void)md;
  Gfx& g = c.g;
  const Xf base = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
  M m{g, base, 0, Mode::Toon};
  const float hw = l.hw, hd = l.hd, hh = l.hh;
  const int kind = ((l.style % SHOPS) + SHOPS) % SHOPS;
  const bool night = c.night;
  const float dc = distXZ(l.center, c.cam);
  const bool near = dc < 52.f, mid = dc < 75.f;
  const float t = c.time;
  const Color wall = l.wall, cornice = l.roof, accent = l.door, trim = l.trim;
  const bool brick = (idx % 3) != 1;
  const int wallMat = brick ? MAT_BRICK : MAT_STUCCO;
  const Color wallc = brick ? mixcol(wall, C(170, 90, 70), 0.25f) : wall;
  const Color neon = kNeon[(idx * 7 + kind) % NEONS];
  const bool flaky = idx % 5 == 2;
  const bool on = neonOn(idx * 13 + 1, t, flaky);
  g.add(P_DISC, Xf::T(l.center.x, 0.03f, l.center.z) * Xf::RY(l.yaw) * Xf::S(hw * 2.5f, 1, hd * 2.7f), C(0, 0, 0), Mode::Shadow, 0.5f);

  // ---- the body: flats above, the shop's back room below (the shopfront is open: real depth behind the glass) ----
  const float GF = 3.7f;
  const float inset = 0.85f;
  m.rboxm(wallMat, 0, GF + (hh - GF) * 0.5f, 0, hw * 2.f, hh - GF, hd * 2.f, 0.08f, wallc);
  m.rboxm(wallMat, 0, GF * 0.5f, -inset * 0.5f, hw * 2.f, GF, hd * 2.f - inset, 0.06f, mulc(wallc, 0.9f));
  m.rboxm(MAT_CONCRETE, 0, 0.12f, 0, hw * 2.f + 0.2f, 0.24f, hd * 2.f + 0.2f, 0.04f, C(120, 118, 124));   // plinth
  for (int s = -1; s <= 1; s += 2) m.rbox(s * (hw - 0.06f), GF + (hh - GF) * 0.5f, hd - 0.06f, 0.24f, hh - GF, 0.24f, 0.04f, mulc(cornice, 0.95f));   // quoins
  // floor bands between the flats
  const int nFl = std::max(1, (int)((hh - GF - 0.6f) / 2.75f));
  const float fh = (hh - GF - 0.6f) / nFl;
  for (int f = 0; f <= nFl; f += 1) m.rbox(0, GF + f * fh, hd + 0.02f, hw * 2.f + 0.04f, 0.14f, 0.12f, 0.03f, mulc(cornice, 0.9f));

  // ---- the shopfront ----
  const float doorSide = (idx % 2) ? 1.f : -1.f;
  const float doorX = doorSide * (hw - 1.35f);
  const float wx0 = doorSide > 0 ? -hw + 0.45f : doorX + 0.75f, wx1 = doorSide > 0 ? doorX - 0.75f : hw - 0.45f;
  const float wcx = (wx0 + wx1) * 0.5f, ww = wx1 - wx0;
  const Color frame = mixcol(trim, C(40, 40, 50), 0.35f);
  for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_WOOD, s * (hw - 0.22f), GF * 0.5f, hd - 0.05f, 0.44f, GF, 0.3f, 0.04f, frame);   // pilasters
  m.rboxm(MAT_WOOD, doorX + doorSide * -0.66f, GF * 0.5f, hd - 0.05f, 0.18f, GF, 0.26f, 0.03f, frame);                           // between door and window
  m.rboxm(MAT_WOOD, wcx, 0.33f, hd - 0.08f, ww, 0.66f, 0.22f, 0.04f, mulc(accent, 0.75f));                                       // stall riser
  m.rbox(wcx, 0.33f, hd + 0.04f, ww - 0.3f, 0.36f, 0.03f, 0.02f, mulc(accent, 0.6f));
  m.rboxm(MAT_WOOD, 0, GF - 0.42f, hd + 0.02f, hw * 2.f, 0.84f, 0.3f, 0.04f, mulc(accent, 0.55f));                              // fascia
  m.rbox(0, GF - 0.42f, hd + 0.18f, hw * 2.f - 0.5f, 0.6f, 0.04f, 0.03f, mixcol(accent, C(30, 30, 40), 0.55f));
  // the shop's picture on the fascia, with neon strips
  shopIcon(c, base * Xf::T(0, GF - 0.42f, hd + 0.22f), kind, 0.62f, neon, on, idx);
  for (int s = -1; s <= 1; s += 2) tube(g, base, V3{s * 0.75f, GF - 0.68f, hd + 0.24f}, V3{s * (hw - 0.55f), GF - 0.68f, hd + 0.24f}, 0.05f, dimmed(neon, on));
  // the window: lit back room, goods on the shelves, glass in front
  const float glassZ = hd + 0.02f, backZ = hd - inset;
  const Color room = night ? C(130, 104, 70) : C(200, 190, 170);
  m.rboxm(night ? MAT_EMIT : 0, wcx, 0.66f + (GF - 1.5f) * 0.5f, backZ + 0.02f, ww, GF - 1.5f, 0.04f, 0.01f, room);
  m.rbox(wcx, GF - 0.82f, backZ + inset * 0.5f, ww, 0.06f, inset, 0.02f, mulc(wallc, 0.7f));          // window head
  if (near) {
    windowGoods(c, m, kind, wx0 + 0.15f, wx1 - 0.15f, 0.72f, hd - 0.35f, idx * 11);
    windowGoods(c, m, kind, wx0 + 0.35f, wx1 - 0.35f, 1.62f, hd - 0.6f, idx * 11 + 5);
    // the shopkeeper, waving now and then
    if (!c.nobody) {
      const float kx = wcx + (r01(idx, 2) - 0.5f) * ww * 0.5f, wave = std::max(0.f, std::sin(t * 0.7f + idx)) ;
      m.sph(kx, 1.75f, backZ + 0.25f, 0.6f, 0.75f, 0.36f, mixcol(accent, C(255, 255, 255), 0.5f));
      m.sph(kx, 2.3f, backZ + 0.28f, 0.42f, C(240, 196, 160));
      m.eyes(kx, 2.33f, backZ + 0.45f, 0.05f, 0.07f, 0, -0.2f);
      if (kind == Bakery || kind == Noodles) m.cyl(kx, 2.62f, backZ + 0.28f, 0.36f, 0.3f, 0.36f, C(250, 250, 250));
      m.box(kx + 0.32f, 2.05f, backZ + 0.3f, 0.12f, 0.5f, 0.1f, C(240, 196, 160), 0, 0, -0.3f - wave * 1.6f * std::fabs(std::sin(t * 7.f)));
    }
  }
  g.add(g.rbox(0.05f, 0.05f, 0.5f), base * Xf::T(wcx, 0.66f + (GF - 1.5f) * 0.5f, glassZ) * Xf::S(ww, GF - 1.5f, 0.04f), C(170, 210, 240), Mode::Glass, 0.22f);
  m.rbox(wcx, 0.68f, glassZ + 0.02f, ww, 0.06f, 0.08f, 0.02f, frame);
  m.rbox(wcx, GF - 0.83f, glassZ + 0.02f, ww, 0.06f, 0.08f, 0.02f, frame);
  if (ww > 3.f) m.rbox(wcx, 0.66f + (GF - 1.5f) * 0.5f, glassZ + 0.02f, 0.07f, GF - 1.5f, 0.08f, 0.02f, frame);
  // the door: glass with a warm light behind, a bell, a little OPEN light
  m.rboxm(night ? MAT_EMIT : 0, doorX, 1.2f, backZ + 0.02f, 1.1f, 2.4f, 0.04f, 0.01f, mulc(room, 0.85f));
  m.rboxm(MAT_WOOD, doorX, 1.15f, hd - 0.1f, 1.08f, 2.3f, 0.08f, 0.03f, mulc(accent, 0.8f));
  m.rboxm(night ? MAT_EMIT : MAT_GLASS, doorX, 1.45f, hd - 0.04f, 0.76f, 1.3f, 0.04f, 0.02f, night ? C(150, 120, 80) : C(160, 200, 230));
  m.sph(doorX - doorSide * 0.38f, 1.1f, hd, 0.1f, C(240, 200, 80));
  { const bool open = neonOn(idx * 5 + 3, t, false); m.rboxm(MAT_EMIT, doorX, 1.9f, hd + 0.0f, 0.5f, 0.2f, 0.03f, 0.03f, open ? C(255, 60, 70) : C(90, 30, 30)); }
  m.rboxm(MAT_CONCRETE, doorX, 0.08f, hd + 0.3f, 1.4f, 0.16f, 0.6f, 0.03f, C(150, 148, 152));     // step
  m.rbox(doorX, 0.18f, hd + 0.75f, 1.0f, 0.03f, 0.6f, 0.02f, mulc(accent, 0.7f));                  // mat
  // the striped awning over the window, with a scalloped edge
  {
    const float aw = ww + 0.5f, depth = 1.75f, drop = 0.6f, ang = std::atan2(drop, depth), len = std::sqrt(depth * depth + drop * drop);
    const int ns = std::max(4, (int)(aw / 0.5f));
    M a{g, base * Xf::T(wcx, GF - 0.92f, hd + 0.05f) * Xf::RX(ang), 0, Mode::Toon};
    for (int i = 0; i < ns; i++) { const float x = -aw * 0.5f + (i + 0.5f) * aw / ns; a.rbox(x, 0, len * 0.5f, aw / ns + 0.01f, 0.07f, len, 0.02f, i % 2 ? C(250, 246, 236) : accent); }
    M v{g, base * Xf::T(wcx, GF - 0.92f - drop, hd + 0.05f + depth), 0, Mode::Toon};
    for (int i = 0; i < ns; i++) { const float x = -aw * 0.5f + (i + 0.5f) * aw / ns; v.rbox(x, -0.12f, 0, aw / ns + 0.01f, 0.26f, 0.05f, 0.02f, i % 2 ? C(250, 246, 236) : accent); v.sph(x, -0.25f, 0, aw / ns * 0.98f, 0.2f, 0.05f, i % 2 ? C(250, 246, 236) : accent); }
    for (int s = -1; s <= 1; s += 2) v.rbox(s * aw * 0.5f, 0.0f, -depth * 0.5f, 0.06f, 0.06f, depth + 0.1f, 0.02f, C(60, 60, 70), 0, -ang);   // side arms
  }
  // fairy lights along the awning's edge (little bulbs that twinkle)
  if (night && near) {
    const float aw = ww + 0.5f; const int nb = (int)(aw / 0.36f);
    for (int i = 0; i <= nb; i++) {
      const float x = wcx - aw * 0.5f + i * aw / nb; const bool tw = r01(idx, i, (uint32_t)(t * 2.f)) > 0.12f;
      m.rboxm(MAT_EMIT, x, GF - 0.92f - 0.6f - 0.46f - 0.06f * std::sin(i * 1.3f), hd + 1.82f, 0.09f, 0.11f, 0.09f, 0.04f, tw ? kNeon[(i + idx) % NEONS] : C(60, 50, 40));
    }
  }

  // ---- the blade sign: sticks out over the pavement, readable from up and down the street ----
  {
    const float bx = -doorSide * (hw - 0.15f), by = GF + std::min(2.2f, fh * 0.7f) + 0.2f;
    m.rboxm(MAT_METAL, bx, by + 1.0f, hd + 0.5f, 0.08f, 0.08f, 1.1f, 0.02f, C(50, 50, 60));
    m.rboxm(MAT_METAL, bx, by - 1.0f, hd + 0.5f, 0.08f, 0.08f, 1.1f, 0.02f, C(50, 50, 60));
    const Xf bs = base * Xf::T(bx, by, hd + 1.05f) * Xf::RY(PI_F * 0.5f * doorSide);
    M b{g, bs, 0, Mode::Toon};
    b.rbox(0, 0, 0, 1.5f, 2.0f, 0.16f, 0.12f, mixcol(accent, C(30, 26, 40), 0.65f));
    const V3 bn = bs.apply(V3{0, 0, 1}) - bs.apply(V3{0, 0, 0}), bp = bs.apply(V3{0, 0, 0});
    const float camSide = (c.cam.x - bp.x) * bn.x + (c.cam.z - bp.z) * bn.z;
    for (int s = -1; s <= 1; s += 2) {   // both faces (far away: only the one we can see)
      if (!near && (camSide > 0) != (s > 0)) continue;
      const Xf face = bs * Xf::RY(s > 0 ? 0.f : PI_F) * Xf::T(0, 0, 0.09f);
      shopIcon(c, face * Xf::T(0, 0.15f, 0), kind, 1.05f, neon, on, idx + 3);
      tube(g, face, V3{-0.66f, -0.92f, 0.02f}, V3{0.66f, -0.92f, 0.02f}, 0.05f, dimmed(kNeon[(idx + 2) % NEONS], on));
      tube(g, face, V3{-0.66f, 0.92f, 0.02f}, V3{0.66f, 0.92f, 0.02f}, 0.05f, dimmed(kNeon[(idx + 2) % NEONS], on));
      tube(g, face, V3{-0.7f, -0.9f, 0.02f}, V3{-0.7f, 0.9f, 0.02f}, 0.05f, dimmed(kNeon[(idx + 2) % NEONS], on));
      tube(g, face, V3{0.7f, -0.9f, 0.02f}, V3{0.7f, 0.9f, 0.02f}, 0.05f, dimmed(kNeon[(idx + 2) % NEONS], on));
    }
  }

  // ---- the flats: windows, balconies, a fire escape on some ----
  const int nw = hw * 2.f > 9.8f ? 3 : 2;
  const bool escape = idx % 4 == 1 && nFl >= 2;
  const float escX = doorSide * (hw * 0.62f);
  for (int f = 0; f < nFl; f++) {
    const float fy = GF + f * fh;
    const float wy = fy + fh * 0.52f;
    const bool balcony = nw == 3 && ((idx + f) % 3 == 0) && !escape;
    for (int i = 0; i < nw; i++) {
      const float wx = nw == 3 ? (i - 1) * hw * 0.62f : (i ? 1.f : -1.f) * hw * 0.45f;
      const int seed = idx * 31 + f * 7 + i;
      const bool lit = night ? r01(seed, 9) < 0.62f : false;
      if (balcony && i == 1) {   // french door and a little balcony with plants and a washing line
        const float dh = fh * 0.78f;
        m.rbox(wx, fy + dh * 0.5f + 0.1f, hd + 0.02f, 1.5f, dh + 0.2f, 0.1f, 0.04f, trim);
        m.rboxm(lit ? MAT_EMIT : MAT_GLASS, wx, fy + dh * 0.5f + 0.1f, hd + 0.06f, 1.2f, dh, 0.04f, 0.02f, lit ? C(200, 160, 110) : C(38, 46, 74));
        m.rbox(wx, fy + dh * 0.5f + 0.1f, hd + 0.1f, 0.05f, dh, 0.04f, 0.02f, trim);
        m.rboxm(MAT_CONCRETE, wx, fy + 0.08f, hd + 0.55f, 2.6f, 0.16f, 1.1f, 0.04f, mulc(cornice, 0.85f));
        m.rboxm(MAT_METAL, wx, fy + 1.05f, hd + 1.06f, 2.6f, 0.06f, 0.06f, 0.02f, C(40, 44, 52));
        for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_METAL, wx + s * 1.28f, fy + 1.05f, hd + 0.55f, 0.06f, 0.06f, 1.05f, 0.02f, C(40, 44, 52));
        if (near) {
          for (int k = 0; k < 9; k++) m.box(wx - 1.2f + k * 0.3f, fy + 0.6f, hd + 1.06f, 0.035f, 0.9f, 0.035f, C(40, 44, 52));
          for (int s = -1; s <= 1; s += 2) { m.cyl(wx + s * 0.9f, fy + 0.36f, hd + 0.6f, 0.36f, 0.4f, 0.36f, C(200, 100, 60)); m.sph(wx + s * 0.9f, fy + 0.74f, hd + 0.6f, 0.55f, 0.5f, 0.55f, C(70, 150, 70)); m.sph(wx + s * 0.9f + 0.1f, fy + 0.95f, hd + 0.7f, 0.14f, s > 0 ? C(255, 100, 140) : C(255, 220, 70)); }
          if ((idx + f) % 2 == 0) {   // washing on a line
            for (int s = -1; s <= 1; s += 2) m.cyl(wx + s * 1.25f, fy + 1.5f, hd + 1.0f, 0.04f, 0.9f, 0.04f, C(90, 90, 100));
            m.box(wx, fy + 1.92f, hd + 1.0f, 2.5f, 0.02f, 0.02f, C(220, 220, 220));
            for (int k = 0; k < 4; k++) { const float sw = std::sin(t * 2.f + k + idx) * 0.12f; m.rbox(wx - 0.9f + k * 0.6f, fy + 1.66f, hd + 1.0f, 0.4f, 0.5f, 0.03f, 0.02f, k % 2 ? C(255, 140, 170) : C(120, 190, 240), 0, sw, 0); }
          }
        }
      } else {
        flatWindow(c, m, wx, wy, hd + 0.02f, 1.2f, std::min(1.7f, fh * 0.58f), l, seed, lit, near);
        if (near && !lit && (seed % 5) == 0 && !(escape && std::fabs(wx - escX) < 0.5f)) {   // an air conditioner with a drip
          m.rboxm(MAT_METAL, wx + 0.2f, wy - fh * 0.42f, hd + 0.3f, 0.8f, 0.5f, 0.5f, 0.05f, C(210, 212, 218));
          m.cyl(wx + 0.2f, wy - fh * 0.42f, hd + 0.56f, 0.36f, 0.02f, 0.36f, C(90, 90, 100), PI_F * 0.5f);
        }
      }
    }
    if (escape && near) {   // fire escape: a landing at each floor, stairs between them
      const Color fe = C(36, 38, 44);
      m.rboxm(MAT_METAL, escX, fy + 0.05f, hd + 0.62f, 2.8f, 0.07f, 1.15f, 0.02f, fe);
      m.rboxm(MAT_METAL, escX, fy + 1.0f, hd + 1.18f, 2.8f, 0.05f, 0.05f, 0.02f, fe);
      for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_METAL, escX + s * 1.38f, fy + 0.5f, hd + 1.18f, 0.05f, 1.0f, 0.05f, 0.02f, fe);
      for (int k = 0; k < 7; k++) m.box(escX - 1.2f + k * 0.4f, fy + 0.5f, hd + 1.18f, 0.03f, 0.9f, 0.03f, fe);
      if (f + 1 < nFl) {
        const float rise = fh, run = 2.2f, ang = std::atan2(rise, run), len = std::sqrt(rise * rise + run * run);
        M st{g, base * Xf::T(escX, fy + rise * 0.5f + 0.05f, hd + 0.5f) * Xf::RZ(ang * doorSide), 0, Mode::Toon};
        for (int s = -1; s <= 1; s += 2) st.rboxm(MAT_METAL, 0, 0, s * 0.3f, len, 0.06f, 0.05f, 0.02f, fe);
        for (int k = 0; k < 7; k++) st.box(-len * 0.45f + k * len * 0.15f, 0.02f, 0, 0.08f, 0.03f, 0.6f, fe);
      } else {
        m.rboxm(MAT_METAL, escX + doorSide * 1.1f, fy - 1.0f, hd + 1.0f, 0.05f, 2.0f, 0.05f, 0.02f, fe);   // the drop ladder
        m.rboxm(MAT_METAL, escX + doorSide * 0.7f, fy - 1.0f, hd + 1.0f, 0.05f, 2.0f, 0.05f, 0.02f, fe);
        for (int k = 0; k < 5; k++) m.box(escX + doorSide * 0.9f, fy - 1.8f + k * 0.4f, hd + 1.0f, 0.4f, 0.03f, 0.03f, fe);
      }
    }
  }
  // side walls: a column of windows (seen when the street opens up beside the shop)
  if (near) for (int s = -1; s <= 1; s += 2) {
    M sm{g, base * Xf::T(s * hw, 0, 0) * Xf::RY(s * PI_F * 0.5f), 0, Mode::Toon};
    for (int f = 0; f < nFl; f++) {
      const int seed = idx * 17 + f * 3 + (s > 0 ? 1 : 0);
      const bool lit = night && r01(seed, 4) < 0.5f;
      const float wy = GF + f * fh + fh * 0.52f;
      sm.rbox(0, wy, 0.02f, 1.1f, 1.45f, 0.08f, 0.03f, trim);
      sm.rboxm(lit ? MAT_EMIT : MAT_GLASS, 0, wy, 0.06f, 0.9f, 1.2f, 0.04f, 0.02f, lit ? C(190, 150, 100) : C(38, 46, 74));
    }
  }

  // ---- the roof: cornice with dentils, parapet, and on top a water tank, aerials, a dish, a rooftop sign, pigeons ----
  m.rbox(0, hh - 0.15f, 0.1f, hw * 2.f + 0.5f, 0.4f, hd * 2.f + 0.3f, 0.06f, cornice);
  m.rbox(0, hh + 0.12f, 0.0f, hw * 2.f + 0.2f, 0.24f, hd * 2.f + 0.1f, 0.05f, mulc(cornice, 0.9f));
  if (near) for (int i = 0; i < 12; i++) m.box(-hw + 0.2f + i * (hw * 2.f - 0.4f) / 11.f, hh - 0.45f, hd + 0.12f, 0.16f, 0.16f, 0.16f, mulc(cornice, 0.82f));
  m.rboxm(MAT_ROOF, 0, hh + 0.05f, -0.1f, hw * 2.f - 0.4f, 0.1f, hd * 2.f - 0.5f, 0.03f, C(80, 78, 88));
  const float rr = r01(idx, 33);
  if (rr < 0.45f) {   // wooden water tank on legs
    const float tx = -doorSide * hw * 0.45f, tz = -hd * 0.3f;
    for (int i = 0; i < 4; i++) m.rboxm(MAT_METAL, tx + (i % 2 ? 0.7f : -0.7f), hh + 0.7f, tz + (i / 2 ? 0.7f : -0.7f), 0.12f, 1.4f, 0.12f, 0.02f, C(50, 50, 56));
    m.mat = MAT_WOOD; m.cyl(tx, hh + 2.4f, tz, 2.1f, 2.0f, 2.1f, C(150, 100, 64)); m.mat = 0;
    for (int k = 0; k < 3; k++) m.tor(tx, hh + 1.7f + k * 0.65f, tz, 2.2f, 0.4f, 2.2f, C(60, 60, 66));
    m.mat = MAT_ROOF; m.cone(tx, hh + 3.8f, tz, 2.4f, 0.9f, 2.4f, C(110, 80, 60)); m.mat = 0;
    m.sph(tx, hh + 4.3f, tz, 0.18f, C(60, 60, 66));
  } else if (rr < 0.75f && hh > 9.f) {   // a rooftop billboard with a giant neon picture
    const float bx = doorSide * hw * 0.2f;
    for (int s = -1; s <= 1; s += 2) { m.rboxm(MAT_METAL, bx + s * 1.6f, hh + 1.3f, 0.6f, 0.14f, 2.6f, 0.14f, 0.03f, C(50, 50, 56)); m.rboxm(MAT_METAL, bx + s * 1.6f, hh + 1.0f, -0.2f, 0.1f, 2.2f, 0.1f, 0.03f, C(50, 50, 56), 0, 0.5f); }
    m.rbox(bx, hh + 3.2f, 0.6f, 4.2f, 2.8f, 0.2f, 0.06f, C(30, 28, 44));
    const int bigKind = (kind + 3 + idx) % SHOPS;
    shopIcon(c, base * Xf::T(bx, hh + 3.2f, 0.72f), bigKind, 2.4f, kNeon[(idx + 4) % NEONS], neonOn(idx * 3 + 7, t, idx % 3 == 0), idx + 9);
    for (int i = 0; i < 10; i++) { const bool b = ((int)(t * 4.f) + i) % 3 == 0; m.rboxm(MAT_EMIT, bx - 2.0f + i * 4.f / 9.f, hh + 1.88f, 0.74f, 0.12f, 0.12f, 0.06f, 0.05f, b ? C(255, 240, 160) : C(110, 90, 50)); m.rboxm(MAT_EMIT, bx - 2.0f + i * 4.f / 9.f, hh + 4.52f, 0.74f, 0.12f, 0.12f, 0.06f, 0.05f, !b ? C(255, 240, 160) : C(110, 90, 50)); }
  }
  if (mid) {   // aerial and dish
    const float ax = doorSide * hw * 0.6f, az = -hd * 0.45f;
    m.mat = MAT_METAL; m.cyl(ax, hh + 1.3f, az, 0.07f, 2.6f, 0.07f, C(150, 150, 160));
    for (int k = 0; k < 3; k++) m.box(ax, hh + 2.0f + k * 0.4f, az, 1.4f - k * 0.3f, 0.04f, 0.04f, C(150, 150, 160));
    if (idx % 2) { m.cyl(ax - doorSide * 1.6f, hh + 0.5f, az + 1.f, 0.06f, 0.8f, 0.06f, C(150, 150, 160)); m.mat = 0; m.sph(ax - doorSide * 1.6f, hh + 1.0f, az + 1.15f, 0.8f, 0.8f, 0.25f, C(225, 225, 230)); }
    m.mat = 0;
    if (night) m.rboxm(MAT_EMIT, ax, hh + 2.65f, az, 0.12f, 0.12f, 0.12f, 0.05f, std::fmod(t * 0.8f + idx * 0.37f, 1.f) < 0.5f ? C(255, 50, 50) : C(80, 20, 20));
  }
  if (near && idx % 3 == 0) for (int i = 0; i < 3; i++) {   // pigeons on the cornice, judging
    const float px = -hw * 0.5f + i * 0.7f + r01(idx, i) * 0.3f, bob = std::fabs(std::sin(t * 2.f + i * 1.3f + idx)) * 0.04f;
    m.sph(px, hh + 0.42f + bob, hd + 0.25f, 0.32f, 0.3f, 0.4f, C(140, 140, 160));
    m.sph(px, hh + 0.66f + bob, hd + 0.38f, 0.2f, C(150, 150, 170));
    m.cone(px, hh + 0.64f + bob, hd + 0.52f, 0.06f, 0.1f, 0.06f, C(250, 180, 60), PI_F * 0.5f);
    m.eyes(px, hh + 0.7f + bob, hd + 0.46f, 0.03f, 0.06f, 0, -0.3f);
  }
  return true;
}

// ---------------------------------------------------------------------------------------------------- people (stall keepers, tram passengers)
static void littlePerson(M& m, float x, float y, float z, int seed, float t, bool wave, float scale = 1.f) {
  static const Color tops[] = {{240, 90, 90, 255}, {90, 160, 240, 255}, {250, 200, 60, 255}, {120, 200, 110, 255}, {200, 120, 230, 255}, {255, 150, 80, 255}};
  static const Color skins[] = {{250, 214, 180, 255}, {224, 172, 130, 255}, {170, 112, 76, 255}, {120, 80, 56, 255}};
  static const Color hairs[] = {{60, 40, 30, 255}, {230, 200, 120, 255}, {30, 30, 36, 255}, {180, 80, 40, 255}, {220, 220, 230, 255}};
  const Color top = tops[seed % 6], skin = skins[(seed / 6) % 4], hair = hairs[(seed / 3) % 5];
  const float s = scale, b = std::sin(t * 2.f + seed) * 0.02f;
  m.sph(x, y + 0.38f * s + b, z, 0.62f * s, 0.7f * s, 0.46f * s, top);
  m.sph(x, y + 0.92f * s + b, z, 0.46f * s, skin);
  m.dome(x, y + 1.02f * s + b, z - 0.02f, 0.5f * s, 0.36f * s, 0.5f * s, hair);
  m.eyes(x, y + 0.95f * s + b, z + 0.2f * s, 0.045f * s, 0.07f * s, std::sin(t * 0.6f + seed) * 0.5f, 0);
  if (wave) { const float a = -2.4f + std::sin(t * 9.f + seed) * 0.45f; M w{m.g, m.base * Xf::T(x + 0.28f * s, y + 0.62f * s + b, z) * Xf::RZ(a), 0, Mode::Toon}; w.box(0, 0.22f * s, 0, 0.12f * s, 0.44f * s, 0.12f * s, top); w.sph(0, 0.46f * s, 0, 0.14f * s, skin); }
  else m.box(x + 0.3f * s, y + 0.42f * s, z + 0.05f, 0.12f * s, 0.4f * s, 0.12f * s, top, 0, 0, 0.3f);
}

// ---------------------------------------------------------------------------------------------------- props
static void lanternAt(M& m, float x, float y, float z, Color col, bool lit, float sway, float s = 1.f) {
  M l{m.g, m.base * Xf::T(x, y, z) * Xf::RZ(sway), 0, Mode::Toon};
  l.box(0, 0.1f * s, 0, 0.02f, 0.2f * s, 0.02f, C(40, 30, 30));
  l.cyl(0, -0.02f * s, 0, 0.16f * s, 0.06f * s, 0.16f * s, C(230, 180, 60));
  l.rboxm(lit ? MAT_EMIT : 0, 0, -0.28f * s, 0, 0.42f * s, 0.48f * s, 0.42f * s, 0.2f * s, lit ? mulc(col, 0.95f) : col);
  l.cyl(0, -0.54f * s, 0, 0.16f * s, 0.06f * s, 0.16f * s, C(230, 180, 60));
  l.box(0, -0.66f * s, 0, 0.04f * s, 0.18f * s, 0.04f * s, C(250, 200, 60));
}

// a market stall: counter with a skirt, striped canopy with a scalloped edge, lanterns, goods, a smiling keeper; food stalls steam
// who is at a stall, a café or a tram stop: where (in the prop's own frame) and which little person
struct Keeper { V3 at; int seed; float scale; };
static bool keeperOf(const Prop& p, Keeper& k) {
  const int seed = (int)(p.sway * 1000.f);
  if (p.kind == PropKind::Stall) { k = {V3{0.4f * (p.variant % 2 ? 1.f : -1.f), 0.95f, -0.25f}, seed, 1.f}; return true; }   // the keeper behind the counter
  if (p.kind == PropKind::Awning && seed % 3 == 0) { k = {V3{-0.85f, 0.45f, -0.75f}, seed, 0.9f}; return true; }             // somebody having a late noodle
  if (p.kind == PropKind::TramPole && p.variant == 1 && (int)(p.sway * 10.f) % 2 == 0) { k = {V3{0.2f, 0.5f, -0.35f}, (int)(p.sway * 100.f), 0.95f}; return true; }   // waiting for the tram
  return false;
}

// the stall, table or shelter has been carried off: whoever was there stays behind on the spot and waves after it
void cityStaysBehind(DrawCtx& c, const Prop& p) {
  Keeper k; if (!keeperOf(p, k)) return;
  M m{c.g, Xf::T(p.pos) * Xf::RY(p.yaw), 0, Mode::Toon};
  littlePerson(m, k.at.x, 0.f, k.at.z, k.seed, c.time, true, k.scale);
}

static void drawStall(DrawCtx& c, const Prop& p, int v) {
  Gfx& g = c.g;
  const Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  const Color acc = p.col;
  const float t = c.time;
  const int seed = (int)(p.sway * 1000.f);
  g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(4.2f, 1, 3.2f), C(0, 0, 0), Mode::Shadow, 0.45f);
  // posts and counter
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rboxm(MAT_WOOD, sx * 1.4f, 1.25f, sz * 0.8f, 0.12f, 2.5f, 0.12f, 0.03f, C(120, 84, 56));
  m.rboxm(MAT_WOOD, 0, 0.5f, 0.5f, 2.9f, 1.0f, 0.75f, 0.05f, C(150, 106, 70));
  m.rboxm(MAT_WOOD, 0, 1.03f, 0.55f, 3.05f, 0.08f, 0.9f, 0.03f, C(180, 130, 86));
  for (int i = 0; i < 7; i++) m.rbox(-1.35f + i * 0.45f, 0.55f, 0.9f, 0.44f, 0.8f, 0.04f, 0.02f, i % 2 ? C(250, 246, 236) : acc);   // skirt
  // canopy (pitched, striped) and its scalloped edge
  for (int s = -1; s <= 1; s += 2) {
    M cn{g, base * Xf::T(0, 2.7f, s * 0.55f) * Xf::RX(-s * 0.32f), 0, Mode::Toon};
    for (int i = 0; i < 7; i++) cn.rbox(-1.5f + (i + 0.5f) * 3.0f / 7.f, 0, 0, 3.0f / 7.f + 0.01f, 0.06f, 1.25f, 0.02f, i % 2 ? C(250, 246, 236) : acc);
  }
  m.rbox(0, 2.9f, 0, 3.1f, 0.12f, 0.12f, 0.04f, mulc(acc, 0.8f));
  for (int i = 0; i < 7; i++) m.sph(-1.5f + (i + 0.5f) * 3.0f / 7.f, 2.42f, 1.15f, 0.43f, 0.24f, 0.05f, i % 2 ? C(250, 246, 236) : acc);
  // the sign on top: the stall's picture
  m.rboxm(MAT_WOOD, 0, 3.35f, 0, 1.3f, 0.7f, 0.1f, 0.05f, C(250, 236, 200));
  static const int pics[6] = {Grocer, Noodles, Toys, Toys, Flowers, Bakery};
  shopIcon(c, base * Xf::T(0, 3.35f, 0.07f), pics[v % 6], 0.5f, kNeon[(v + 1) % NEONS], neonOn(seed, t, false), seed);
  // lanterns along the front edge
  for (int i = 0; i < 4; i++) lanternAt(m, -1.2f + i * 0.8f, 2.35f, 1.2f, i % 2 ? C(255, 80, 60) : C(255, 170, 50), c.night, std::sin(t * 1.6f + i + seed) * 0.08f, 0.7f);
  // the keeper behind the counter
  if (Keeper k; !c.nobody && keeperOf(p, k)) littlePerson(m, k.at.x, k.at.y, k.at.z, k.seed, t, std::fmod(t * 0.4f + seed * 0.1f, 3.f) < 0.8f, k.scale);
  // goods
  switch (v % 6) {
    case 0:   // fruit and veg in slanted crates
      for (int k = 0; k < 3; k++) { const float x = -0.95f + k * 0.95f; m.rboxm(MAT_WOOD, x, 1.18f, 0.6f, 0.85f, 0.22f, 0.6f, 0.02f, C(170, 120, 70));
        for (int j = 0; j < 6; j++) m.sph(x - 0.25f + (j % 3) * 0.25f, 1.36f + (j / 3) * 0.06f, 0.45f + (j / 3) * 0.25f, 0.24f, k == 0 ? C(255, 150, 30) : (k == 1 ? C(230, 50, 50) : C(150, 210, 60))); }
      m.sph(0.95f, 1.62f, 0.55f, 0.3f, 0.4f, 0.3f, C(200, 170, 60)); m.cone(0.95f, 1.9f, 0.55f, 0.2f, 0.26f, 0.2f, C(80, 160, 70));   // a pineapple
      break;
    case 1: {  // noodle and dumpling stall: a big pot and steamers, lots of steam
      m.mat = MAT_METAL; m.cyl(-0.7f, 1.35f, 0.45f, 0.8f, 0.55f, 0.8f, C(180, 180, 190)); m.mat = 0;
      for (int k = 0; k < 3; k++) { m.cyl(0.55f, 1.17f + k * 0.2f, 0.45f, 0.75f, 0.18f, 0.75f, C(210, 170, 110)); }
      m.cyl(0.55f, 1.8f, 0.45f, 0.8f, 0.05f, 0.8f, C(200, 160, 100));
      for (int k = 0; k < 6; k++) { const float sm = std::fmod(t * 0.45f + k / 6.f, 1.f); drawBillboard(c, base.apply(V3{(k % 2 ? -0.7f : 0.55f) + std::sin(t + k) * 0.15f, 1.7f + sm * 2.2f, 0.45f}), 0.45f + sm * 0.9f, C(245, 245, 250), Mode::Alpha, 0.4f * (1.f - sm)); }
      break; }
    case 2:    // paper lanterns for sale, hanging in rows
      for (int k = 0; k < 5; k++) lanternAt(m, -1.1f + k * 0.55f, 2.0f, 0.2f, kNeon[(k + seed) % NEONS], c.night, std::sin(t * 1.2f + k) * 0.06f, 0.85f);
      for (int k = 0; k < 3; k++) m.sph(-0.8f + k * 0.8f, 1.28f, 0.6f, 0.4f, 0.36f, 0.4f, kNeon[(k + 2) % NEONS]);
      break;
    case 3:    // toys and balloons
      for (int k = 0; k < 4; k++) { const float bx = -1.0f + k * 0.65f, by = 3.6f + std::sin(t * 1.3f + k) * 0.1f; m.box(bx, (1.1f + by) * 0.5f, 0.7f, 0.015f, by - 1.1f, 0.015f, C(240, 240, 240)); m.sph(bx, by + 0.3f, 0.7f, 0.5f, 0.6f, 0.5f, kNeon[(k + 1) % NEONS]); }
      m.sph(-0.4f, 1.3f, 0.5f, 0.32f, C(176, 116, 70)); m.sph(-0.4f, 1.55f, 0.5f, 0.24f, C(176, 116, 70)); m.eyes(-0.4f, 1.57f, 0.62f, 0.03f, 0.05f, 0, 0);
      m.rbox(0.5f, 1.2f, 0.5f, 0.3f, 0.3f, 0.3f, 0.04f, C(80, 150, 240));
      break;
    case 4:    // flowers in buckets
      for (int k = 0; k < 4; k++) { const float x = -1.0f + k * 0.65f; m.cyl(x, 1.25f, 0.55f, 0.4f, 0.4f, 0.4f, C(130, 150, 180));
        for (int j = 0; j < 5; j++) { const float a = j * 1.3f; m.sph(x + std::cos(a) * 0.12f, 1.65f + (j % 2) * 0.1f, 0.55f + std::sin(a) * 0.12f, 0.2f, kNeon[(k + j) % NEONS]); } }
      break;
    default: { // candy floss and sweets
      for (int k = 0; k < 3; k++) { const float x = -0.8f + k * 0.8f; m.cyl(x, 1.35f, 0.55f, 0.05f, 0.5f, 0.05f, C(240, 240, 240)); m.sph(x, 1.75f, 0.55f, 0.5f, 0.55f, 0.5f, k == 1 ? C(160, 220, 255) : C(255, 160, 210)); }
      for (int k = 0; k < 6; k++) m.sph(-1.1f + k * 0.44f, 1.15f, 0.85f, 0.18f, kNeon[k % NEONS]);
      break; }
  }
  // a bare bulb hanging in the middle
  m.box(0, 2.55f, 0.1f, 0.02f, 0.4f, 0.02f, C(30, 30, 30));
  m.rboxm(MAT_EMIT, 0, 2.3f, 0.1f, 0.16f, 0.2f, 0.16f, 0.07f, c.night ? C(255, 230, 160) : C(240, 235, 220));
}

// cafe tables under a striped canopy, candles on the tables
static void drawCafe(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  const float t = c.time;
  const int seed = (int)(p.sway * 1000.f);
  g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(4.4f, 1, 3.4f), C(0, 0, 0), Mode::Shadow, 0.4f);
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rboxm(MAT_METAL, sx * 1.6f, 1.25f, sz * 1.1f, 0.09f, 2.5f, 0.09f, 0.03f, C(60, 64, 72));
  for (int i = 0; i < 8; i++) m.rbox(-1.7f + (i + 0.5f) * 3.4f / 8.f, 2.55f, 0, 3.4f / 8.f + 0.01f, 0.08f, 2.6f, 0.02f, i % 2 ? C(250, 246, 236) : p.col);
  for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 8; i++) m.sph(-1.7f + (i + 0.5f) * 3.4f / 8.f, 2.4f, s * 1.3f, 0.42f, 0.24f, 0.05f, i % 2 ? C(250, 246, 236) : p.col);
  for (int k = -1; k <= 1; k += 2) {
    const float tx = k * 0.85f;
    m.mat = MAT_METAL; m.cyl(tx, 0.4f, 0, 0.08f, 0.8f, 0.08f, C(60, 64, 72)); m.cyl(tx, 0.03f, 0, 0.5f, 0.05f, 0.5f, C(60, 64, 72)); m.mat = 0;
    m.cyl(tx, 0.82f, 0, 0.95f, 0.06f, 0.95f, C(250, 248, 240));
    m.cyl(tx, 0.93f, 0, 0.08f, 0.16f, 0.08f, C(250, 240, 220)); m.rboxm(MAT_EMIT, tx, 1.05f, 0, 0.05f, 0.09f, 0.05f, 0.02f, C(255, 190, 90));
    m.cyl(tx + 0.25f, 0.9f, 0.15f, 0.16f, 0.12f, 0.16f, C(255, 255, 255)); m.cyl(tx + 0.25f, 0.95f, 0.15f, 0.12f, 0.02f, 0.12f, C(120, 70, 40));
    for (int s = -1; s <= 1; s += 2) {   // chairs
      m.rboxm(MAT_WOOD, tx, 0.48f, s * 0.75f, 0.5f, 0.06f, 0.5f, 0.02f, C(180, 120, 70));
      m.rboxm(MAT_WOOD, tx, 0.8f, s * 1.0f, 0.5f, 0.6f, 0.06f, 0.02f, C(180, 120, 70));
      for (int q = -1; q <= 1; q += 2) for (int r = -1; r <= 1; r += 2) m.box(tx + q * 0.2f, 0.24f, s * 0.75f + r * 0.2f, 0.04f, 0.48f, 0.04f, C(60, 64, 72));
    }
  }
  if (Keeper k; !c.nobody && keeperOf(p, k)) littlePerson(m, k.at.x, k.at.y, k.at.z, k.seed, t, false, k.scale);   // somebody having a late noodle
  for (int i = 0; i < 6; i++) { const bool tw = r01(seed, i, (uint32_t)(t * 2.f)) > 0.1f; m.rboxm(MAT_EMIT, -1.5f + i * 0.6f, 2.18f - 0.08f * std::sin(i * 1.7f), 1.32f, 0.09f, 0.11f, 0.09f, 0.04f, tw ? kNeon[(i + seed) % NEONS] : C(60, 50, 40)); }
}

// tram pole with an arm holding the wire, or a tram stop shelter
static void drawTramPole(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  const Color green = C(44, 86, 74);
  if (p.variant == 0) {
    m.rboxm(MAT_METAL, 0, 0.4f, 0, 0.42f, 0.8f, 0.42f, 0.08f, green);
    m.mat = MAT_METAL;
    m.cyl(0, 0.85f, 0, 0.5f, 0.14f, 0.5f, mulc(green, 1.2f));
    m.cyl(0, WIRE_Y * 0.5f + 0.4f, 0, 0.2f, WIRE_Y + 0.8f, 0.2f, green);
    m.sph(0, WIRE_Y + 0.85f, 0, 0.3f, C(200, 170, 70));
    m.mat = 0;
    m.rboxm(MAT_METAL, 0, WIRE_Y + 0.35f, 1.3f, 0.1f, 0.1f, 2.7f, 0.03f, green);              // the arm out over the rails
    M br{g, base * Xf::T(0, WIRE_Y - 0.3f, 0.55f) * Xf::RX(-0.9f), 0, Mode::Toon};
    br.rboxm(MAT_METAL, 0, 0, 0, 0.07f, 0.07f, 1.4f, 0.02f, green);
    m.box(0, WIRE_Y + 0.12f, 2.5f, 0.05f, 0.42f, 0.05f, C(60, 60, 66));                      // hanger
    m.cyl(0, WIRE_Y + 0.02f, 2.5f, 0.12f, 0.1f, 0.12f, C(210, 200, 180));                     // insulator
    for (int k = 0; k < 4; k++) m.box(0, 2.2f + k * 0.04f, 0, 0.26f, 0.02f, 0.26f, C(200, 170, 70));
  } else {   // the tram stop: shelter with a bench, a glowing map and a round sign with a little tram on it
    g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(3.8f, 1, 2.2f), C(0, 0, 0), Mode::Shadow, 0.4f);
    for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_METAL, s * 1.6f, 1.2f, -0.7f, 0.1f, 2.4f, 0.1f, 0.03f, green);
    for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_METAL, s * 1.6f, 1.2f, 0.6f, 0.1f, 2.4f, 0.1f, 0.03f, green);
    m.rboxm(MAT_METAL, 0, 2.45f, 0, 3.6f, 0.14f, 1.8f, 0.05f, green);
    g.add(g.rbox(0.05f, 0.05f, 0.5f), base * Xf::T(0, 1.3f, -0.72f) * Xf::S(3.1f, 1.9f, 0.04f), C(170, 210, 240), Mode::Glass, 0.25f);
    for (int s = -1; s <= 1; s += 2) g.add(g.rbox(0.05f, 0.05f, 0.5f), base * Xf::T(s * 1.6f, 1.3f, -0.05f) * Xf::S(0.04f, 1.9f, 1.2f), C(170, 210, 240), Mode::Glass, 0.25f);
    m.rboxm(MAT_EMIT, 1.1f, 1.4f, -0.66f, 0.8f, 1.2f, 0.04f, 0.03f, c.night ? C(200, 220, 255) : C(230, 235, 240));   // the glowing map
    for (int k = 0; k < 3; k++) m.box(1.1f, 1.1f + k * 0.3f, -0.63f, 0.6f, 0.04f, 0.01f, k == 1 ? C(230, 60, 60) : C(60, 140, 220));
    m.rboxm(MAT_WOOD, -0.4f, 0.48f, -0.4f, 2.0f, 0.08f, 0.5f, 0.02f, C(180, 120, 70));
    for (int s = -1; s <= 1; s += 2) m.box(-0.4f + s * 0.85f, 0.24f, -0.4f, 0.06f, 0.48f, 0.4f, C(60, 64, 72));
    m.mat = MAT_METAL; m.cyl(-2.2f, 1.4f, 0.4f, 0.1f, 2.8f, 0.1f, C(160, 162, 172)); m.mat = 0;
    m.cyl(-2.2f, 2.9f, 0.4f, 0.8f, 0.06f, 0.8f, C(250, 200, 40), PI_F * 0.5f);
    m.cyl(-2.2f, 2.9f, 0.44f, 0.62f, 0.02f, 0.62f, C(40, 110, 90), PI_F * 0.5f);
    m.rbox(-2.2f, 2.9f, 0.47f, 0.4f, 0.22f, 0.03f, 0.08f, C(250, 246, 236));
    if (Keeper k; !c.nobody && keeperOf(p, k)) littlePerson(m, k.at.x, k.at.y, k.at.z, k.seed, c.time, false, k.scale);   // waiting for the tram
  }
}

// a string of paper lanterns (or fairy lights and flags) across the street between two poles
static void drawBunting(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const V3 rt = rightOf(p.yaw);
  const V3 a = p.pos + rt * -6.75f, b = p.pos + rt * 6.75f;
  for (const V3& q : {a, b}) {
    g.add(P_CYL, Xf::T(q.x, 3.5f, q.z) * Xf::S(0.14f, 7.0f, 0.14f), C(60, 64, 72), Mode::Toon, exOf(0, MAT_METAL));
    g.add(P_SPHERE, Xf::T(q.x, 7.05f, q.z) * Xf::S(0.24f), C(200, 170, 70), Mode::Toon, exOf(0, MAT_METAL));
    g.add(P_CYL, Xf::T(q.x, 0.15f, q.z) * Xf::S(0.36f, 0.3f, 0.36f), C(60, 64, 72), Mode::Toon, exOf(0, MAT_METAL));
  }
  // where the string hangs: skip it when the camera is right underneath (a wire across the lens reads as a giant stick)
  const V3 mid = (a + b) * 0.5f;
  {
    const V3 d = c.cam - a; const V3 ab = b - a; const float tq = clampf((d.x * ab.x + d.z * ab.z) / (ab.x * ab.x + ab.z * ab.z), 0.f, 1.f);
    const V3 q = a + ab * tq; if (distXZ(q, c.cam) < 5.5f && c.cam.y < 9.f) return;
  }
  (void)mid;
  const bool farB = distXZ(p.pos, c.cam) > 48.f;
  const int n = farB ? 10 : 16;
  V3 prev{a.x, 6.9f, a.z};
  const float sw = std::sin(c.time * 1.3f + p.sway) * 0.06f;
  for (int k = 1; k <= n; k++) {
    const float f = (float)k / n;
    V3 q{lerpf(a.x, b.x, f), 6.9f - std::sin(f * PI_F) * 1.1f, lerpf(a.z, b.z, f)};
    g.add(P_CYL, between(prev, q, 0.03f), C(30, 30, 36), Mode::Lit);
    if (k < n) {
      const V3 at{q.x, q.y, q.z};
      const Xf f2 = Xf::T(at) * Xf::RY(p.yaw);
      M m{g, f2, 0, Mode::Toon};
      if (farB) { m.rboxm(MAT_EMIT, 0, -0.2f, 0, 0.3f, 0.34f, 0.3f, 0.14f, p.variant == 1 ? kNeon[k % NEONS] : (k % 3 == 0 ? C(255, 70, 50) : (k % 3 == 1 ? C(255, 160, 40) : C(255, 100, 160)))); }
      else if (p.variant == 0) lanternAt(m, 0, 0, 0, k % 3 == 0 ? C(255, 70, 50) : (k % 3 == 1 ? C(255, 160, 40) : C(255, 100, 160)), c.night, sw * std::sin(k * 1.7f) + sw, 0.75f);
      else if (p.variant == 1) { const bool tw = r01((uint32_t)(p.sway * 100.f), k, (uint32_t)(c.time * 3.f)) > 0.1f; m.rboxm(MAT_EMIT, 0, -0.12f, 0, 0.14f, 0.18f, 0.14f, 0.06f, tw ? kNeon[k % NEONS] : C(60, 50, 40)); }
      else { m.prism(0, -0.28f, 0, 0.42f, 0.5f, 0.02f, kNeon[(k + 2) % NEONS], 0); g.add(P_BOX, f2 * Xf::T(0, -0.25f, 0) * Xf::RZ(PI_F) * Xf::S(0.01f, 0.01f, 0.01f), C(0, 0, 0), Mode::Lit); if (k % 2) m.rboxm(MAT_EMIT, 0, -0.08f, 0, 0.12f, 0.14f, 0.12f, 0.05f, C(255, 230, 160)); }
    }
    prev = q;
  }
}

// a neon sign on a post: an arrow with chaser bulbs, a heart, a star, a cat, a cup, an ice cream
static void drawNeonPost(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  const int seed = (int)(p.sway * 1000.f);
  const bool on = neonOn(seed, c.time, seed % 4 == 0);
  const Color nc = dimmed(kNeon[p.variant % NEONS], on), nc2 = dimmed(kNeon[(p.variant + 2) % NEONS], on);
  m.rboxm(MAT_METAL, 0, 0.3f, 0, 0.4f, 0.6f, 0.4f, 0.08f, C(50, 50, 60));
  m.mat = MAT_METAL; m.cyl(0, 2.2f, 0, 0.14f, 4.4f, 0.14f, C(50, 50, 60)); m.mat = 0;
  const Xf f = base * Xf::T(0, 4.3f, 0.12f);
  m.rbox(0, 4.3f, 0, 2.2f, 1.7f, 0.14f, 0.1f, C(28, 24, 40));
  const Xf fr = f * Xf::T(0, 0, 0.09f);
  switch (p.variant % 6) {
    case 0: {   // arrow pointing at the shops, chaser bulbs running along it
      tube(g, fr, V3{-0.8f, 0, 0}, V3{0.5f, 0, 0}, 0.07f, nc); tube(g, fr, V3{0.5f, 0, 0}, V3{0.15f, 0.4f, 0}, 0.07f, nc); tube(g, fr, V3{0.5f, 0, 0}, V3{0.15f, -0.4f, 0}, 0.07f, nc);
      for (int i = 0; i < 8; i++) { const bool b = ((int)(c.time * 8.f) - i) % 4 == 0; M q{g, fr, 0, Mode::Toon}; q.rboxm(MAT_EMIT, -0.95f + i * 0.27f, 0.6f, 0, 0.1f, 0.1f, 0.05f, 0.04f, b ? C(255, 240, 150) : C(90, 70, 40)); q.rboxm(MAT_EMIT, -0.95f + i * 0.27f, -0.6f, 0, 0.1f, 0.1f, 0.05f, 0.04f, b ? C(255, 240, 150) : C(90, 70, 40)); }
      break; }
    case 1: {   // heart that beats
      const float s = 1.f + 0.06f * std::sin(c.time * 6.f);
      tubeArc(g, fr * Xf::S(s), V3{-0.27f, 0.15f, 0}, 0.28f, 0, PI_F, 8, 0.07f, nc); tubeArc(g, fr * Xf::S(s), V3{0.27f, 0.15f, 0}, 0.28f, 0, PI_F, 8, 0.07f, nc);
      tube(g, fr * Xf::S(s), V3{-0.55f, 0.15f, 0}, V3{0, -0.55f, 0}, 0.07f, nc); tube(g, fr * Xf::S(s), V3{0.55f, 0.15f, 0}, V3{0, -0.55f, 0}, 0.07f, nc);
      break; }
    case 2: {   // star
      V3 pts[10]; for (int i = 0; i < 10; i++) { const float a = PI_F * 0.5f + i * PI_F / 5.f, r = i % 2 ? 0.28f : 0.68f; pts[i] = V3{std::cos(a) * r, std::sin(a) * r, 0}; }
      for (int i = 0; i < 10; i++) tube(g, fr, pts[i], pts[(i + 1) % 10], 0.07f, i % 2 ? nc : nc2);
      break; }
    case 3: shopIcon(c, fr, Pets, 1.3f, kNeon[p.variant % NEONS], on, seed); break;
    case 4: {   // a cup of tea, steaming
      tubeArc(g, fr, V3{-0.05f, -0.05f, 0}, 0.42f, PI_F, TAU_F, 8, 0.07f, nc); tube(g, fr, V3{-0.47f, -0.05f, 0}, V3{0.37f, -0.05f, 0}, 0.07f, nc);
      tubeArc(g, fr, V3{0.42f, -0.15f, 0}, 0.14f, -PI_F * 0.5f, PI_F * 0.5f, 5, 0.06f, nc);
      for (int k = 0; k < 2; k++) { const float x = -0.2f + k * 0.3f, ph = c.time * 3.f + k; for (int j = 0; j < 3; j++) tube(g, fr, V3{x + std::sin(ph + j) * 0.06f, 0.1f + j * 0.14f, 0}, V3{x + std::sin(ph + j + 1) * 0.06f, 0.24f + j * 0.14f, 0}, 0.05f, nc2); }
      break; }
    default: {  // ice cream cone
      tube(g, fr, V3{-0.3f, 0.05f, 0}, V3{0, -0.65f, 0}, 0.07f, nc2); tube(g, fr, V3{0.3f, 0.05f, 0}, V3{0, -0.65f, 0}, 0.07f, nc2);
      tubeArc(g, fr, V3{0, 0.1f, 0}, 0.32f, 0, PI_F, 8, 0.07f, nc); tubeArc(g, fr, V3{0, 0.45f, 0}, 0.2f, 0, PI_F, 6, 0.07f, nc);
      break; }
  }
}

// the small street furniture: planter, bench, bike rack, sandwich board, fountain, vending machine
static void drawCityBit(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  const float sc = p.scale, t = c.time;
  const int seed = (int)(p.sway * 1000.f);
  switch (p.variant) {
    case 0: {   // planter: a concrete box with a round shrub and flowers
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(1.8f * sc, 1, 1.8f * sc), C(0, 0, 0), Mode::Shadow, 0.4f);
      m.rboxm(MAT_CONCRETE, 0, 0.35f * sc, 0, 1.1f * sc, 0.7f * sc, 1.1f * sc, 0.08f, C(170, 166, 160));
      m.rbox(0, 0.68f * sc, 0, 0.96f * sc, 0.06f, 0.96f * sc, 0.03f, C(90, 66, 50));
      g.add(P_SPHERE, base * Xf::T(0, 1.15f * sc, 0) * Xf::S(1.0f * sc, 0.9f * sc, 1.0f * sc), C(70, 150, 70), Mode::Toon, exOf(0, MAT_HEDGE));
      for (int i = 0; i < 5; i++) { const float a = i * 1.26f + p.sway; m.sph(std::cos(a) * 0.42f * sc, (1.2f + 0.15f * (i % 2)) * sc, std::sin(a) * 0.42f * sc, 0.16f * sc, i % 2 ? C(255, 110, 150) : C(255, 225, 90)); }
      break; }
    case 1: {   // bench: wooden slats on curly iron legs
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(2.2f, 1, 1.0f), C(0, 0, 0), Mode::Shadow, 0.35f);
      for (int i = 0; i < 3; i++) m.rboxm(MAT_WOOD, 0, 0.48f, -0.05f + i * 0.16f, 1.8f, 0.06f, 0.13f, 0.02f, C(176, 120, 72));
      for (int i = 0; i < 2; i++) m.rboxm(MAT_WOOD, 0, 0.72f + i * 0.18f, -0.22f, 1.8f, 0.12f, 0.05f, 0.02f, C(176, 120, 72), 0, -0.15f);
      for (int s = -1; s <= 1; s += 2) { m.rboxm(MAT_METAL, s * 0.75f, 0.24f, 0.1f, 0.08f, 0.48f, 0.4f, 0.03f, C(40, 44, 52)); m.rboxm(MAT_METAL, s * 0.75f, 0.7f, -0.22f, 0.08f, 0.5f, 0.08f, 0.03f, C(40, 44, 52)); m.mat = MAT_METAL; m.tor(s * 0.75f, 0.3f, 0.3f, 0.2f, 0.2f, 0.2f, C(40, 44, 52), 0, PI_F * 0.5f); m.mat = 0; }
      if (seed % 4 == 0) { m.sph(0.5f, 0.62f, 0.05f, 0.34f, 0.24f, 0.3f, C(60, 60, 66)); m.sph(0.66f, 0.76f, 0.1f, 0.2f, C(60, 60, 66)); m.eyes(0.66f, 0.78f, 0.2f, 0.025f, 0.04f, 0, 0); }   // a cat asleep on it
      break; }
    case 2: {   // bike rack with a bike or two
      for (int k = 0; k < 3; k++) { m.mat = MAT_METAL; m.tor(-0.8f + k * 0.8f, 0.45f, 0, 0.7f, 0.7f, 0.12f, C(150, 152, 162), PI_F * 0.5f); m.mat = 0; }
      for (int b = 0; b < 1 + seed % 2; b++) {
        const float bx = -0.8f + b * 1.6f;
        M bk{g, base * Xf::T(bx, 0, 0.25f) * Xf::RY(PI_F * 0.5f), 0, Mode::Toon};
        const Color fc = kNeon[(seed + b) % NEONS];
        for (int s = -1; s <= 1; s += 2) { bk.tor(s * 0.52f, 0.34f, 0, 0.66f, 0.66f, 0.66f, C(30, 30, 36), PI_F * 0.5f); bk.tor(s * 0.52f, 0.34f, 0, 0.2f, 0.2f, 0.2f, C(190, 190, 200), PI_F * 0.5f); }
        bk.box(0, 0.5f, 0, 0.9f, 0.05f, 0.05f, fc, 0, 0, -0.15f); bk.box(-0.15f, 0.42f, 0, 0.6f, 0.05f, 0.05f, fc, 0, 0, 0.9f); bk.box(0.4f, 0.55f, 0, 0.05f, 0.5f, 0.05f, fc, 0, 0, -0.3f);
        bk.rbox(-0.24f, 0.78f, 0, 0.26f, 0.06f, 0.12f, 0.03f, C(40, 30, 30)); bk.box(0.45f, 0.82f, 0, 0.05f, 0.05f, 0.5f, C(60, 60, 66));
        bk.cyl(0.6f, 0.62f, 0, 0.26f, 0.2f, 0.3f, C(180, 120, 70), PI_F * 0.5f);   // a basket
      }
      break; }
    case 3: {   // sandwich board with today's special (a picture: a steaming bowl, a fish, an arrow...)
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(0.9f, 1, 1.0f), C(0, 0, 0), Mode::Shadow, 0.35f);
      for (int s = -1; s <= 1; s += 2) {
        M f{g, base * Xf::T(0, 0.55f, s * 0.2f) * Xf::RX(s * 0.24f), 0, Mode::Toon};
        f.rboxm(MAT_WOOD, 0, 0, 0, 0.74f, 1.1f, 0.05f, 0.02f, C(170, 120, 70));
        f.rbox(0, 0, s * 0.03f, 0.6f, 0.9f, 0.02f, 0.02f, C(40, 48, 44));
        if (s > 0) {
          f.box(0, 0.3f, 0.05f, 0.4f, 0.04f, 0.01f, p.col); f.box(0, 0.22f, 0.05f, 0.3f, 0.03f, 0.01f, C(240, 240, 230));
          shopIcon(c, base * Xf::T(0, 0.45f, 0.2f) * Xf::RX(0.24f) * Xf::T(0, -0.05f, 0.06f), seed % SHOPS, 0.34f, C(240, 240, 230), true, seed);
          f.box(-0.15f, -0.32f, 0.05f, 0.2f, 0.03f, 0.01f, C(255, 220, 90)); f.box(0.12f, -0.32f, 0.05f, 0.24f, 0.03f, 0.01f, C(240, 240, 230));
        }
      }
      break; }
    case 4: {   // fountain: round basin, tiers, splashing water, coins, lights under the water
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(6.0f, 1, 6.0f), C(0, 0, 0), Mode::Shadow, 0.35f);
      m.mat = MAT_CONCRETE; m.cyl(0, 0.35f, 0, 4.4f, 0.7f, 4.4f, C(190, 184, 176)); m.mat = 0;
      m.cyl(0, 0.6f, 0, 4.0f, 0.12f, 4.0f, C(70, 140, 190));
      m.mat = MAT_CONCRETE; m.tor(0, 0.72f, 0, 4.5f, 0.6f, 4.5f, C(205, 198, 190)); m.cyl(0, 1.3f, 0, 0.5f, 1.4f, 0.5f, C(190, 184, 176)); m.cyl(0, 2.0f, 0, 1.8f, 0.2f, 1.8f, C(200, 194, 186)); m.cyl(0, 2.6f, 0, 0.3f, 1.0f, 0.3f, C(190, 184, 176)); m.cyl(0, 3.1f, 0, 0.9f, 0.15f, 0.9f, C(200, 194, 186)); m.mat = 0;
      if (c.night) for (int k = 0; k < 6; k++) { const float a = k * TAU_F / 6.f; m.rboxm(MAT_EMIT, std::cos(a) * 1.5f, 0.62f, std::sin(a) * 1.5f, 0.2f, 0.05f, 0.2f, 0.02f, kNeon[k % NEONS]); }
      for (int k = 0; k < 7; k++) m.sph(std::cos(k * 2.3f) * 1.2f, 0.67f, std::sin(k * 2.3f) * 1.2f, 0.1f, 0.02f, 0.1f, C(240, 200, 70));
      for (int i = 0; i < 18; i++) {   // water arcs from the top and the middle tier
        const float u = std::fmod(t * 0.9f + i / 18.f, 1.f), a = i * 2.4f;
        const float r0 = i % 2 ? 0.45f : 0.9f, y0 = i % 2 ? 3.3f : 2.1f;
        g.add(P_SPHERE, base * Xf::T(std::cos(a) * (r0 + u * 0.8f), y0 + 1.2f * u - 2.4f * u * u, std::sin(a) * (r0 + u * 0.8f)) * Xf::S(0.14f), C(170, 220, 255), Mode::Soft);
      }
      g.add(P_SPHERE, base * Xf::T(0, 3.5f + 0.1f * std::sin(t * 6.f), 0) * Xf::S(0.3f, 0.5f, 0.3f), C(190, 230, 255), Mode::Soft);
      break; }
    default: {  // vending machine: glowing front, bottles, a coin slot
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(1.4f, 1, 1.1f), C(0, 0, 0), Mode::Shadow, 0.4f);
      m.rboxm(MAT_GLOSS, 0, 0.95f, 0, 1.0f, 1.9f, 0.75f, 0.08f, p.col);
      m.rboxm(MAT_EMIT, -0.12f, 1.15f, 0.38f, 0.62f, 1.2f, 0.02f, 0.02f, c.night ? C(200, 225, 255) : C(220, 230, 240));
      for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) { m.cyl(-0.34f + k * 0.15f, 0.75f + r * 0.38f, 0.38f, 0.08f, 0.24f, 0.08f, kNeon[(k + r) % NEONS]); }
      m.rbox(0.32f, 1.3f, 0.39f, 0.14f, 0.3f, 0.02f, 0.02f, C(60, 60, 70)); m.rbox(0, 0.25f, 0.39f, 0.6f, 0.2f, 0.03f, 0.02f, C(30, 30, 36));
      m.eyes(-0.12f, 1.82f, 0.4f, 0.06f, 0.1f, std::sin(t * 0.5f + seed) * 0.6f, 0);   // it is watching you choose
      break; }
  }
}

bool drawCityProp(DrawCtx& c, const Prop& p, const Mood& md) {
  (void)md;
  switch (p.kind) {
    case PropKind::Stall: drawStall(c, p, p.variant); return true;
    case PropKind::Awning: drawCafe(c, p); return true;
    case PropKind::TramPole: drawTramPole(c, p); return true;
    case PropKind::Bunting: drawBunting(c, p); return true;
    case PropKind::Neon: drawNeonPost(c, p); return true;
    case PropKind::CityBit: drawCityBit(c, p); return true;
    default: return false;
  }
}

// ---------------------------------------------------------------------------------------------------- items
bool drawCityItem(DrawCtx& c, M& m, const Item& it, int idx) {
  switch (it.id) {
    case ItemId::FruitCrate: {   // a slatted crate heaped with fruit; one orange has opinions
      for (int s = -1; s <= 1; s += 2) { m.rboxm(MAT_WOOD, 0, 0.22f, s * 0.42f, 1.0f, 0.4f, 0.06f, 0.02f, C(180, 130, 80)); m.rboxm(MAT_WOOD, s * 0.48f, 0.22f, 0, 0.06f, 0.4f, 0.84f, 0.02f, C(170, 120, 72)); }
      for (int s = -1; s <= 1; s += 2) m.rbox(0, 0.3f, s * 0.43f, 1.02f, 0.05f, 0.04f, 0.01f, C(140, 96, 60));
      m.rboxm(MAT_WOOD, 0, 0.05f, 0, 0.96f, 0.06f, 0.82f, 0.02f, C(150, 104, 64));
      static const Color fruit[] = {{255, 150, 30, 255}, {230, 50, 50, 255}, {150, 210, 60, 255}, {255, 220, 60, 255}};
      for (int i = 0; i < 9; i++) { const float x = -0.3f + (i % 3) * 0.3f, z = -0.26f + (i / 3) * 0.26f; m.sph(x, 0.46f + 0.05f * ((i * 7) % 3), z, 0.3f, fruit[(i + it.tint) % 4]); }
      m.sph(0, 0.66f, 0, 0.32f, fruit[it.tint % 4]);
      m.eyes(0, 0.7f, 0.14f, 0.045f, 0.06f, std::sin(c.time + idx) * 0.5f, 0.2f);
      m.cyl(0.0f, 0.84f, 0, 0.03f, 0.08f, 0.03f, C(110, 70, 40)); m.sph(0.06f, 0.86f, 0, 0.12f, 0.04f, 0.06f, C(90, 190, 70));
      return true; }
    case ItemId::Lantern: {      // a red paper lantern with a happy face; it glows at night
      const bool lit = c.night && it.fire <= 0;
      m.cyl(0, 0.06f, 0, 0.36f, 0.1f, 0.36f, C(230, 180, 60));
      m.rboxm(lit ? MAT_EMIT : 0, 0, 0.32f, 0, 0.66f, 0.46f, 0.66f, 0.3f, lit ? C(240, 70, 50) : C(225, 50, 45));
      for (int k = 0; k < 3; k++) m.tor(0, 0.17f + k * 0.15f, 0, 0.7f - std::fabs(k - 1.f) * 0.08f, 0.2f, 0.7f - std::fabs(k - 1.f) * 0.08f, C(150, 30, 30));
      m.cyl(0, 0.58f, 0, 0.36f, 0.08f, 0.36f, C(230, 180, 60));
      m.tor(0, 0.7f, 0, 0.2f, 0.3f, 0.2f, C(230, 180, 60), PI_F * 0.5f);
      m.eyes(0, 0.36f, 0.3f, 0.05f, 0.08f, 0, 0.f);
      m.box(0, 0.25f, 0.33f, 0.14f, 0.03f, 0.02f, C(120, 20, 20));
      m.box(0, -0.06f, 0, 0.05f, 0.14f, 0.05f, C(250, 200, 60));
      return true; }
    default: return false;
  }
}

// ---------------------------------------------------------------------------------------------------- the tram and its crossings
static void drawRails(DrawCtx& c, const CityCross& x, float y0) {
  Gfx& g = c.g;
  const float ry = yawFromDir(x.r.x, x.r.z);   // frame: +z along the rails
  // the paved band the rails sit in, broken into the road, the kerbs and the plaza beyond
  const float segs[6] = {-TRACK_END, -7.2f, -4.6f, 4.6f, 7.2f, TRACK_END};
  for (int k = 0; k < 5; k++) {
    const float u0 = segs[k], u1 = segs[k + 1], um = (u0 + u1) * 0.5f, len = u1 - u0;
    const bool pave = (k == 1 || k == 3);
    const float y = pave ? 0.135f : 0.012f;
    if (distXZ(x.o + x.r * clampf(c.cam.x * 0 + um, u0, u1), c.cam) > 120.f && std::fabs(um) > 10.f) continue;
    const Xf f = Xf::T(x.o + x.r * um) * Xf::RY(ry);
    g.add(P_BOX, f * Xf::T(0, y + y0, 0) * Xf::S(2.7f, 0.02f, len), k == 2 ? C(84, 84, 96) : C(120, 112, 116), Mode::Lit, exOf(0, k == 2 ? MAT_ASPHALT : MAT_CONCRETE));
    for (int s = -1; s <= 1; s += 2) {
      g.add(P_BOX, f * Xf::T(s * GAUGE, y + 0.03f, 0) * Xf::S(0.1f, 0.03f, len), C(200, 204, 214), Mode::Lit, exOf(0, MAT_METAL));
      g.add(P_BOX, f * Xf::T(s * (GAUGE - 0.1f), y + 0.02f, 0) * Xf::S(0.05f, 0.02f, len), C(40, 40, 46), Mode::Lit);
    }
    if (!pave && k != 2) {   // sleepers peeking through the cobbles out in the plaza
      const int n = (int)(len / 1.4f);
      for (int i = 0; i < n; i++) {
        const float u = u0 + (i + 0.5f) * len / n;
        const V3 at = x.o + x.r * u; if (distXZ(at, c.cam) > 60.f) continue;
        g.add(P_BOX, Xf::T(at) * Xf::RY(ry) * Xf::T(0, 0.02f, 0) * Xf::S(2.2f, 0.02f, 0.3f), C(96, 80, 70), Mode::Lit, exOf(0, MAT_WOOD));
      }
    }
  }
  // the yellow box on the road (keep clear!) and the stop lines
  const Xf f = Xf::T(x.o) * Xf::RY(ry);
  for (int i = -3; i <= 3; i++) for (int s = -1; s <= 1; s += 2) g.add(P_BOX, f * Xf::T(0, 0.024f, i * 1.25f) * Xf::RY(s * 0.6f) * Xf::S(0.12f, 0.01f, 5.6f), C(240, 205, 70), Mode::Lit);
  for (int s = -1; s <= 1; s += 2) g.add(P_BOX, f * Xf::T(s * (BAR_A + 0.65f), 0.024f, s * -2.3f) * Xf::S(0.35f, 0.01f, 4.4f), C(236, 236, 230), Mode::Lit);
}

// the crossing's barriers and signals: a red-and-white arm on each side, flashing red lights, a bell, a cross sign
static void drawCrossingGear(DrawCtx& c, const CityCross& x, float barrier, bool flashing, int ci) {
  Gfx& g = c.g;
  const float ry = yawFromDir(x.r.x, x.r.z);
  for (int s = -1; s <= 1; s += 2) {
    // traffic on the route's right (+u) comes from -a; its barrier stands at a = -BAR_A on the right kerb, and the other one mirrored
    const float a = -s * BAR_A, u = s * 5.75f;
    const V3 at = x.o + x.f * a + x.r * u;
    const Xf f = Xf::T(at.x, 0.12f, at.z) * Xf::RY(ry + (s > 0 ? PI_F : 0.f));   // local +z points to the road centre
    M m{g, f, 0, Mode::Toon};
    m.rboxm(MAT_METAL, 0, 0.55f, 0, 0.6f, 1.1f, 0.5f, 0.08f, C(236, 236, 230));
    m.rbox(0, 1.12f, 0, 0.66f, 0.06f, 0.56f, 0.03f, C(230, 60, 50));
    // the arm, pivoting about the a-axis: up when open, flat across the lane when closed
    const float ang = (1.f - barrier) * 1.48f;
    M arm{g, f * Xf::T(0, 1.0f, 0.32f) * Xf::RX(-ang), 0, Mode::Toon};
    arm.rbox(0, 0, -0.5f, 0.28f, 0.28f, 1.1f, 0.06f, C(60, 60, 66));             // counterweight
    for (int i = 0; i < 6; i++) arm.rbox(0, 0, 0.45f + i * 0.85f, 0.14f, 0.16f, 0.85f, 0.04f, i % 2 ? C(250, 250, 250) : C(230, 50, 45));
    const bool blink = flashing && std::fmod(c.time * 1.7f, 1.f) < 0.5f;
    for (int i = 0; i < 3; i++) arm.rboxm(MAT_EMIT, 0, 0.12f, 1.0f + i * 1.8f, 0.12f, 0.1f, 0.12f, 0.04f, (blink ^ (i % 2 == 1)) && flashing ? C(255, 50, 40) : C(90, 30, 30));
    arm.rbox(0, -0.05f, 5.2f, 0.12f, 0.4f, 0.06f, 0.03f, C(250, 250, 250));    // the little skirt at the tip
    // the signal mast beside it: cross sign, two lamps flashing in turn, the bell on top
    const Xf sm = f * Xf::T(0.75f * (s > 0 ? 1.f : 1.f), 0, -0.2f);
    M q{g, sm, 0, Mode::Toon};
    q.mat = MAT_METAL; q.cyl(0, 1.7f, 0, 0.14f, 3.4f, 0.14f, C(236, 236, 230)); q.mat = 0;
    for (int k = 0; k < 6; k++) q.box(0, 0.4f + k * 0.5f, 0, 0.16f, 0.25f, 0.16f, k % 2 ? C(230, 50, 45) : C(240, 240, 240));
    for (int k = -1; k <= 1; k += 2) { q.rbox(0, 3.1f, 0.1f, 1.3f, 0.22f, 0.04f, 0.04f, C(250, 250, 250), PI_F * 0.5f * 0, 0, k * 0.6f); q.rbox(0, 3.1f, 0.12f, 1.2f, 0.12f, 0.03f, 0.03f, C(230, 50, 45), 0, 0, k * 0.6f); }
    q.rbox(0, 2.35f, 0.08f, 1.15f, 0.12f, 0.1f, 0.04f, C(30, 30, 36));
    for (int k = -1; k <= 1; k += 2) {
      const bool lit = flashing && ((std::fmod(c.time * 1.7f, 1.f) < 0.5f) == (k < 0));
      q.mat = 0; q.cyl(k * 0.45f, 2.35f, 0.12f, 0.44f, 0.12f, 0.44f, C(30, 30, 36), PI_F * 0.5f);
      q.rboxm(MAT_EMIT, k * 0.45f, 2.35f, 0.2f, 0.3f, 0.3f, 0.04f, 0.14f, lit ? C(255, 40, 30) : C(70, 22, 22));
      q.box(k * 0.45f, 2.55f, 0.25f, 0.42f, 0.04f, 0.2f, C(30, 30, 36), 0, -0.3f);
    }
    q.mat = MAT_METAL; q.dome(0, 3.45f, 0, 0.42f, 0.36f, 0.42f, C(240, 200, 70)); q.mat = 0;
    if (flashing) { const float wob = std::sin(c.time * 30.f) * 0.15f; q.sph(wob * 0.3f, 3.42f, 0, 0.1f, C(80, 70, 50)); }
    (void)ci;
  }
}

// the overhead wire along the rails, sagging a little between the poles; the pantograph slides along it
static void drawWire(DrawCtx& c, const CityCross& x) {
  Gfx& g = c.g;
  const float span = 17.f;
  for (float u0 = -TRACK_END; u0 < TRACK_END - 0.5f; u0 += span) {
    const float u1 = std::min(TRACK_END, u0 + span);
    const V3 a = x.o + x.r * u0, b = x.o + x.r * u1;
    if (distXZ((a + b) * 0.5f, c.cam) > 90.f) continue;
    V3 prev{a.x, WIRE_Y, a.z};
    for (int k = 1; k <= 4; k++) {
      const float f = k / 4.f;
      V3 q{lerpf(a.x, b.x, f), WIRE_Y - std::sin(f * PI_F) * 0.12f, lerpf(a.z, b.z, f)};
      g.add(P_CYL, between(prev, q, 0.035f), C(40, 40, 46), Mode::Lit);
      g.add(P_CYL, between(prev + V3{0, 0.6f, 0}, q + V3{0, 0.7f - std::sin(f * PI_F) * 0.3f, 0}, 0.025f), C(40, 40, 46), Mode::Lit);   // the messenger wire above
      prev = q;
    }
  }
}

static void drawTram(DrawCtx& c, const Game& game) {
  const CitySim& S = game.plc.city;
  if (S.st == CitySim::Idle || S.cross < 0) return;
  const CityCross x = cityCross(game.world, S.cross);
  const V3 dirv = x.r * S.dir;
  const V3 mid = x.o + x.r * (S.u - S.dir * TRAM_LEN * 0.5f);
  if (distXZ(mid, c.cam) > 110.f) return;
  Gfx& g = c.g;
  const float t = c.time;
  const float yaw = yawFromDir(dirv.x, dirv.z);
  const float braking = (S.speed < SPEED - 0.5f && S.st == CitySim::Run && S.waitT <= 0) ? 0.04f : 0.f;
  const float bob = std::sin(t * 9.f) * 0.02f * std::min(1.f, S.speed / 4.f);
  const float hopTilt = S.st == CitySim::Hop ? -0.12f * std::cos(PI_F * clampf(S.dir * (S.u - S.hopU0) / S.hopLen, 0.f, 1.f)) : 0.f;
  const Xf base = Xf::T(mid.x, S.y + bob, mid.z) * Xf::RY(yaw) * Xf::RX(braking + hopTilt);
  M m{g, base, 0, Mode::Toon};
  const float L = TRAM_LEN, hw = TRAM_HW;
  const Color body = C(232, 62, 70), cream = C(250, 238, 206), stripe = C(255, 196, 40), roof = C(70, 74, 92);
  const bool night = c.night;
  if (S.y < 1.f) g.add(P_DISC, Xf::T(mid.x, 0.04f, mid.z) * Xf::RY(yaw) * Xf::S(hw * 2.6f, 1, L * 1.05f), C(0, 0, 0), Mode::Shadow, 0.55f);
  else g.add(P_DISC, Xf::T(mid.x, 0.04f, mid.z) * Xf::RY(yaw) * Xf::S(hw * 2.0f, 1, L * 0.8f), C(0, 0, 0), Mode::Shadow, 0.35f);
  // bogies and wheels
  for (int s = -1; s <= 1; s += 2) {
    m.rboxm(MAT_METAL, 0, 0.42f, s * L * 0.3f, hw * 1.7f, 0.4f, 2.2f, 0.08f, C(40, 40, 48));
    for (int w = -1; w <= 1; w += 2) for (int q = -1; q <= 1; q += 2) {
      const Xf wf = base * Xf::T(q * (hw * 0.78f), 0.38f, s * L * 0.3f + w * 0.7f) * Xf::RX(t * S.speed * 2.5f) * Xf::RZ(PI_F * 0.5f);
      g.add(P_CYL, wf * Xf::S(0.62f, 0.14f, 0.62f), C(60, 60, 70), Mode::Toon, exOf(0, MAT_METAL));
    }
  }
  // the body: lower half red, cream above, a yellow belt line, rounded ends
  m.rboxm(MAT_GLOSS, 0, 1.15f, 0, hw * 2.f, 1.25f, L - 0.6f, 0.4f, body);
  m.rboxm(MAT_GLOSS, 0, 2.3f, 0, hw * 2.f - 0.04f, 1.2f, L - 0.7f, 0.35f, cream);
  m.rbox(0, 1.78f, 0, hw * 2.f + 0.04f, 0.14f, L - 0.55f, 0.05f, stripe);
  m.rboxm(MAT_GLOSS, 0, 3.05f, 0, hw * 2.f - 0.2f, 0.36f, L - 1.0f, 0.18f, roof);
  m.rboxm(MAT_GLOSS, 0, 0.6f, 0, hw * 2.f - 0.1f, 0.3f, L - 0.9f, 0.1f, mulc(body, 0.7f));   // skirt
  for (int s = -1; s <= 1; s += 2) {   // round noses
    m.mat = MAT_GLOSS; m.sph(0, 1.15f, s * (L * 0.5f - 0.35f), hw * 2.f, 1.25f, 0.9f, body); m.sph(0, 2.3f, s * (L * 0.5f - 0.38f), hw * 2.f - 0.04f, 1.2f, 0.8f, cream); m.mat = 0;
  }
  // windows along both sides with passengers, some waving
  const float glassY = 2.3f;
  for (int side = -1; side <= 1; side += 2) {
    const float sx = side * (hw + 0.005f);
    for (int i = 0; i < 6; i++) {
      const float z = -L * 0.5f + 1.6f + i * 1.56f;
      if (i == 2) {   // the doors (folding, two leaves)
        m.rbox(sx, 1.55f, z, 0.06f, 2.5f, 1.3f, 0.04f, mulc(body, 0.8f));
        for (int k = -1; k <= 1; k += 2) m.rboxm(night ? MAT_EMIT : MAT_GLASS, sx + side * 0.02f, 1.9f, z + k * 0.3f, 0.04f, 1.3f, 0.48f, 0.02f, night ? C(150, 130, 90) : C(150, 200, 230));
        continue;
      }
      m.rboxm(night ? MAT_EMIT : MAT_GLASS, sx, glassY, z, 0.05f, 0.85f, 1.25f, 0.04f, night ? C(185, 160, 105) : C(150, 200, 235));
      m.rbox(sx + side * 0.02f, glassY, z - 0.66f, 0.06f, 0.95f, 0.08f, 0.02f, cream);
      const int ps = S.passengers + i * 7 + (side > 0 ? 3 : 0);
      if ((ps % 5) != 0) {
        M pm{g, base * Xf::T(sx - side * 0.25f, 1.55f, z) * Xf::RY(side * PI_F * 0.5f), 0, Mode::Toon};
        littlePerson(pm, 0, 0, 0, ps, t, (ps % 3) == 0, 0.95f);
      }
    }
  }
  // the ends: big rounded windscreen, a face (round headlights for eyes, a grin of a bumper), destination light, little bell
  const float fs = S.dir;   (void)fs;
  for (int e = -1; e <= 1; e += 2) {
    const float z = e * (L * 0.5f + 0.02f);
    const bool front = e > 0;
    const Xf ef = base * Xf::T(0, 0, z) * Xf::RY(e > 0 ? 0.f : PI_F);
    M em{g, ef, 0, Mode::Toon};
    em.rboxm(night ? MAT_EMIT : MAT_GLASS, 0, 2.35f, 0.02f, hw * 1.6f, 0.95f, 0.06f, 0.2f, night ? C(150, 140, 110) : C(150, 200, 235));
    if (front) {   // the driver, in a cap
      M dm{g, ef * Xf::T(0.45f, 1.75f, -0.3f), 0, Mode::Toon};
      littlePerson(dm, 0, 0, 0, S.passengers + 99, t, S.waitT > 0.5f, 0.95f);
      dm.cyl(0, 1.1f, 0, 0.5f, 0.12f, 0.5f, C(40, 60, 120));
    }
    em.rboxm(MAT_EMIT, 0, 3.0f, 0.0f, 1.3f, 0.26f, 0.06f, 0.06f, night ? C(255, 190, 70) : C(240, 200, 120));       // destination light
    em.rbox(0, 3.0f, 0.04f, 0.3f, 0.16f, 0.03f, 0.08f, C(60, 40, 30));
    for (int s = -1; s <= 1; s += 2) {   // round headlights with chrome rims (and they blink like eyes)
      em.mat = MAT_METAL; em.cyl(s * 0.75f, 1.3f, 0.02f, 0.55f, 0.12f, 0.55f, C(220, 222, 230), PI_F * 0.5f); em.mat = 0;
      em.rboxm(MAT_EMIT, s * 0.75f, 1.3f, 0.08f, 0.42f, 0.42f, 0.05f, 0.21f, front ? C(255, 250, 220) : C(240, 50, 40));
      if (front) drawEyes(g, ef * Xf::T(s * 0.75f, 1.3f, 0.12f), 0.08f, 0.f, V2{0, 0}, V2{0, 0}, std::fmod(t + S.passengers, 5.f) > 4.85f ? 1.f : 0.f, 0.6f, false, false);
    }
    // the soft bumper: a big padded yellow cushion that smiles
    em.rbox(0, 0.72f, 0.18f, hw * 1.85f, 0.42f, 0.42f, 0.2f, front ? C(255, 214, 60) : mulc(body, 0.8f));
    if (front) { for (int k = 0; k < 5; k++) em.box(-0.6f + k * 0.3f, 0.72f, 0.4f, 0.04f, 0.3f, 0.02f, C(220, 170, 40)); em.box(0, 0.98f, 0.33f, 0.5f, 0.05f, 0.03f, C(120, 60, 40)); }
    em.sph(0, 1.72f, 0.05f, 0.5f, 0.2f, 0.12f, front ? C(250, 210, 60) : cream);   // the badge
  }
  // pantograph up to the wire (diamond frame), sparking as it runs
  {
    const float py = WIRE_Y - S.y - 3.25f;   // the frame reaches the wire even while the tram hops (it squashes)
    const float h = std::max(0.3f, py);
    M pm{g, base * Xf::T(0, 3.25f, -L * 0.15f), 0, Mode::Toon};
    pm.rboxm(MAT_METAL, 0, 0.08f, 0, 1.0f, 0.16f, 0.8f, 0.04f, C(60, 60, 70));
    for (int s = -1; s <= 1; s += 2) {
      g.add(P_CYL, base * Xf::T(0, 3.25f, -L * 0.15f) * between(V3{s * 0.4f, 0.1f, 0}, V3{0, h * 0.5f, 0.45f}, 0.06f), C(50, 50, 60), Mode::Toon, exOf(0, MAT_METAL));
      g.add(P_CYL, base * Xf::T(0, 3.25f, -L * 0.15f) * between(V3{0, h * 0.5f, 0.45f}, V3{s * 0.3f, h, 0}, 0.06f), C(50, 50, 60), Mode::Toon, exOf(0, MAT_METAL));
    }
    pm.rboxm(MAT_METAL, 0, h, 0, 1.4f, 0.08f, 0.18f, 0.03f, C(80, 80, 90));
    if (S.speed > 1.f && S.y < 0.5f && r01((uint32_t)(t * 20.f), 5) < 0.35f) {
      for (int k = 0; k < 3; k++) pm.rboxm(MAT_EMIT, (r01((uint32_t)(t * 20.f), k) - 0.5f) * 0.8f, h + 0.1f + k * 0.07f, (r01((uint32_t)(t * 20.f), k, 2) - 0.5f) * 0.3f, 0.08f, 0.08f, 0.08f, 0.03f, C(200, 230, 255));
    }
  }
  // a bell on the roof that swings while it rings
  { const bool ring = S.down[S.cross] || S.waitT > 0; M bm{g, base * Xf::T(0, 3.35f, L * 0.36f) * Xf::RZ(ring ? std::sin(t * 18.f) * 0.3f : 0.f), 0, Mode::Toon}; bm.mat = MAT_METAL; bm.dome(0, 0.1f, 0, 0.36f, 0.34f, 0.36f, C(240, 200, 70)); bm.mat = 0; }
  // number plate circle on the sides
  for (int side = -1; side <= 1; side += 2) { m.cyl(side * (hw + 0.02f), 1.2f, L * 0.3f, 0.6f, 0.04f, 0.6f, cream, 0, PI_F * 0.5f); m.cyl(side * (hw + 0.04f), 1.2f, L * 0.3f, 0.4f, 0.04f, 0.4f, stripe, 0, PI_F * 0.5f); }
  // steam puff of effort when it hops; dust when it lands is the sim's
  if (S.st == CitySim::Hop) for (int k = 0; k < 4; k++) drawBillboard(c, mid + V3{0, 0.3f + k * 0.3f, 0} - dirv * (k * 1.2f), 1.0f + k * 0.4f, C(240, 240, 250), Mode::Alpha, 0.3f);
}

void drawCityWorld(DrawCtx& c, const Game& g, const Mood& md) {
  (void)md;
  const World& w = g.world;
  const CitySim& S = g.plc.city;
  for (int i = 0; i < (int)w.crossings.size() && i < MAXX; i++) {
    const CityCross x = cityCross(w, i);
    if (distXZ(x.o, c.cam) > 160.f) continue;
    drawRails(c, x, 0.f);
    drawWire(c, x);
    if (distXZ(x.o, c.cam) < 95.f) drawCrossingGear(c, x, S.barrier[i], S.down[i] || S.barrier[i] > 0.05f, i);
  }
  drawTram(c, g);
}

// ---------------------------------------------------------------------------------------------------- lights
void CityLights(const Game& g, V3 focus, float time, const LightAdd& add) {
  const World& w = g.world;
  const CitySim& S = g.plc.city;
  const Mood& md = mood(g.cfg.shift);
  if (!md.night) return;
  // the tram's headlights and its warm inside
  if (S.st != CitySim::Idle && S.cross >= 0) {
    const CityCross x = cityCross(w, S.cross);
    const V3 nose = x.o + x.r * (S.u + S.dir * 0.8f) + V3{0, 1.3f + S.y, 0};
    add(nose, 15.f, V3{1.25f, 1.15f, 0.9f}, 150.f);
    add(x.o + x.r * (S.u - S.dir * TRAM_LEN * 0.5f) + V3{0, 2.4f + S.y, 0}, 9.f, V3{1.0f, 0.78f, 0.45f}, 90.f);
  }
  // the crossing lights while they flash
  for (int i = 0; i < (int)w.crossings.size() && i < MAXX; i++) {
    if (!(S.down[i] || S.barrier[i] > 0.05f)) continue;
    const CityCross x = cityCross(w, i);
    if (std::fmod(time * 1.7f, 1.f) < 0.5f) add(x.o + V3{0, 2.6f, 0}, 13.f, V3{1.6f, 0.15f, 0.1f}, 60.f);
  }
  // neon: each nearby shop's blade sign throws its colour on the pavement
  for (int i = 0; i < (int)w.lots.size(); i++) {
    const Lot& l = w.lots[i];
    if (l.kind != LotKind::Shop || l.gone == 2 || distXZ(l.center, focus) > 34.f) continue;
    const int kind = ((l.style % SHOPS) + SHOPS) % SHOPS;
    const Color nc = kNeon[(i * 7 + kind) % NEONS];
    if (!neonOn(i * 13 + 1, time, i % 5 == 2)) continue;
    const float doorSide = (i % 2) ? 1.f : -1.f;
    const V3 at = toWorld(V3{-doorSide * (l.hw - 0.15f), 4.6f, l.hd + 1.6f}, l.center, l.yaw);
    add(at, 9.f, V3{nc.r / 255.f, nc.g / 255.f, nc.b / 255.f} * 1.3f, 4.f);
  }
  // market stalls glow warm; fountains glow
  for (const Prop& p : w.props) {
    if (p.gone || distXZ(p.pos, focus) > 40.f) continue;
    if (p.kind == PropKind::Stall || p.kind == PropKind::Awning) add(p.pos + V3{0, 2.2f, 0} + fwdFromYaw(p.yaw) * 0.8f, 8.f, V3{1.3f, 0.8f, 0.4f}, 3.f);
    else if (p.kind == PropKind::Neon) { const Color nc = kNeon[p.variant % NEONS]; add(p.pos + V3{0, 4.2f, 0}, 8.f, V3{nc.r / 255.f, nc.g / 255.f, nc.b / 255.f} * 1.2f, 2.f); }
    else if (p.kind == PropKind::CityBit && p.variant == 4) add(p.pos + V3{0, 1.5f, 0}, 8.f, V3{0.5f, 0.8f, 1.2f}, 2.f);
  }
}

}  // namespace cc
