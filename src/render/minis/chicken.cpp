// CHICKEN CHASE: a lawn full of round white panic, and wobbling chicken towers on the heads.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static void drawFox(DrawCtx& c, const Game& g, float t);
static float frac(float x) { return x - std::floor(x); }

// one chicken; m: its feet, looking along +z. flap 0..1, run: legs (radians), peck 0..1; sits: on a head, no legs and simple eyes
static void hen(M m, bool gold, float t, float flap, float run, float stride, float peck, bool sits) {
  const Color body = gold ? C(255, 206, 40) : C(255, 253, 246), wing = gold ? C(240, 160, 20) : C(214, 220, 236), red = C(236, 48, 48), leg = C(255, 150, 30);
  if (gold) m.m_(MAT_GLOSS);
  m.sph(0, 0.4f, -0.02f, 0.62f, 0.54f, 0.72f, body); m.cone(0, 0.62f, -0.36f, 0.34f, 0.42f, 0.2f, wing, -0.7f);
  for (int s = -1; s <= 1; s += 2) { const float a = 0.25f + flap * (0.9f + 0.7f * std::sin(t * 42.f + s)); M w{m.g, m.base * Xf::T(s * 0.27f, 0.5f, 0) * Xf::RZ(s * a), 0, Mode::Toon}; w.sph(s * 0.08f, -0.06f, -0.02f, 0.16f, 0.36f, 0.5f, wing); }
  if (!sits) for (int s = -1; s <= 1; s += 2) { const float k = std::sin(run + (s > 0 ? PI_F : 0.f)) * stride; m.cyl(s * 0.13f, 0.12f, k * 0.12f, 0.07f, 0.26f, 0.07f, leg, k * 0.7f); m.box(s * 0.13f, 0.03f, 0.07f + k * 0.2f, 0.18f, 0.05f, 0.22f, leg); }
  M h{m.g, m.base * Xf::T(0, 0.78f - peck * 0.42f, 0.26f + peck * 0.16f) * Xf::RX(peck * 0.9f), 0, Mode::Toon};
  h.sph(0, 0.04f, 0, 0.4f, 0.42f, 0.4f, body); h.cone(0, 0.0f, 0.27f, 0.15f, 0.24f, 0.13f, C(255, 160, 30), PI_F * 0.5f);
  for (int i = 0; i < 2; i++) h.sph(0, 0.27f + (i ? 0.f : 0.04f), -0.08f + i * 0.13f, 0.1f, 0.18f, 0.15f, red);
  h.sph(0, -0.15f, 0.17f, 0.1f, 0.15f, 0.08f, red);
  for (int s = -1; s <= 1; s += 2) { h.sph(s * 0.115f, 0.11f, 0.13f, sits ? 0.14f : 0.2f, C(255, 255, 255)); h.sph(s * 0.125f, 0.13f, sits ? 0.18f : 0.2f, sits ? 0.09f : 0.11f, C(24, 18, 40)); }      // wide open: this is all very sudden
}

static void world(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniChickenState& s = mg.chicken; M w{c.g, Xf::T(mg.at), 0, Mode::Toon}; drawFox(c, g, t);
  for (int i = 0; i < 26; i++) {      // daisies and tufts
    const float a = i * 2.4f, r = 3.4f + 5.2f * frac(i * 0.618f), x = std::sin(a) * r, z = std::cos(a) * r;
    if (i % 2) { w.cyl(x, 0.05f, z, 0.34f, 0.05f, 0.34f, C(255, 255, 255)); w.cyl(x, 0.07f, z, 0.14f, 0.05f, 0.14f, C(255, 200, 40)); } else for (int k = -1; k <= 1; k++) w.cone(x + k * 0.13f, 0.12f, z, 0.13f, 0.32f, 0.13f, C(84, 160, 62), 0, -k * 0.4f);
  }
  for (int k = 0; k < MINI_HENS; k++) {
    const MiniHen& h = s.hen[k]; if (!h.on) continue; const bool gold = k == MINI_HENS - 1, air = h.p.y > 0; const float a = mg.ph == MiniPh::Play ? mg.alpha : 1.f;
    const V3 q{lerpf(h.pp.x, h.p.x, a), lerpf(h.pp.y, h.p.y, a), lerpf(h.pp.z, h.p.z, a)}, p = mg.at + q; const float v = lenXZ(h.v), size = gold ? 2.1f : 1.75f, idle = frac(t * 0.6f + k * 0.37f);
    const bool happy = mg.ph == MiniPh::Finish || mg.ph == MiniPh::Result;
    c.g.add(P_DISC, Xf::T(p.x, mg.at.y + 0.065f, p.z) * Xf::S(size * (air ? 0.45f : 0.75f), 1, size * (air ? 0.45f : 0.75f)), C(0, 0, 0), Mode::Shadow, 0.5f);
    if (gold) { c.g.add(P_HOOP, Xf::T(p.x, mg.at.y + 0.1f, p.z) * Xf::S(2.6f + 0.4f * std::sin(t * 9.f), 1, 2.6f + 0.4f * std::sin(t * 9.f)), C(255, 236, 90), Mode::Toon, exOf(0, MAT_EMIT)); for (int e = 0; e < 4; e++) { const float b = t * 3.f + e * PI_F * 0.5f; drawBillboard(c, p + V3{std::sin(b) * 1.3f, 1.f + 0.5f * std::sin(t * 4.f + e), std::cos(b) * 1.3f}, 0.45f, C(255, 240, 130), Mode::Glow, 0.9f, b); } }
    const float hop = happy ? std::fabs(std::sin(t * 8.f + k)) * 0.4f : h.scared ? std::fabs(std::sin(h.run)) * 0.16f : 0.f, lie = h.trip > 0 ? std::min(1.f, std::min(h.trip * 5.f, (0.9f - h.trip) * 9.f)) : 0.f;
    M m{c.g, Xf::T(p.x, p.y + hop, p.z) * Xf::RY(h.yaw) * Xf::RZ(h.scared && !air ? std::sin(h.run) * 0.16f : 0.f) * Xf::RX(lie * 1.35f + (h.scared && !air ? 0.15f : 0.f)) * Xf::S(size), 0, Mode::Toon};
    hen(m, gold, t, air || h.scared || happy ? 1.f : 0.f, h.run, sat(v / 2.f) + (air ? 1.f : 0.f), !air && !h.scared && !happy && v < 0.5f && idle < 0.5f ? std::fabs(std::sin(idle * TAU_F * 2.f)) : 0.f, false);
    if (air) {      // the parachute: striped, always red and white so it says "a new one"
      M b{c.g, Xf::T(p.x, p.y, p.z) * Xf::RZ(std::sin(t * 4.f + k) * 0.12f), 0, Mode::Toon}; b.dome(0, 2.3f, 0, 1.8f, 1.1f, 1.8f, gold ? C(255, 214, 60) : C(255, 96, 120)); b.dome(0, 2.35f, 0, 0.95f, 1.12f, 0.95f, C(255, 255, 255));
      for (int e = 0; e < 4; e++) { const float q2 = e * PI_F * 0.5f + 0.8f; c.g.add(P_CYL, b.base * between(V3{0, 1.2f, 0}, V3{std::sin(q2) * 0.85f, 2.3f, std::cos(q2) * 0.85f}, 0.05f), C(250, 250, 250), Mode::Toon); }
    }
    if (h.trip > 0 && !air) for (int e = 0; e < 3; e++) { const float b = t * 6.f + e * TAU_F / 3.f; drawBillboard(c, p + V3{std::sin(b) * 0.6f, 1.3f, std::cos(b) * 0.6f}, 0.4f, C(255, 236, 90), Mode::Glow, 1.f, b); }
  }
}

static void drawFox(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniFox& f = mg.chicken.fox; if (f.ph == FoxPh::Away) return; const float a = mg.ph == MiniPh::Play ? mg.alpha : 1.f; const V3 p = mg.at + V3{lerpf(f.pp.x, f.p.x, a), 0, lerpf(f.pp.z, f.p.z, a)};
  const Color red = C(240, 120, 44), white = C(255, 246, 234), dark = C(70, 40, 40); const float hop = std::fabs(std::sin(f.run)) * 0.22f; c.g.add(P_DISC, Xf::T(p.x, mg.at.y + 0.07f, p.z) * Xf::RY(f.yaw) * Xf::S(1.5f, 1, 2.8f), C(0, 0, 0), Mode::Shadow, 0.5f); if (f.has) c.g.add(P_HOOP, Xf::T(p.x, mg.at.y + 0.12f, p.z) * Xf::S(3.2f + 0.4f * std::sin(t * 12.f)), C(255, 120, 50), Mode::Toon, exOf(0, MAT_EMIT));
  M m{c.g, Xf::T(p.x, p.y + hop, p.z) * Xf::RY(f.yaw) * Xf::RX(std::sin(f.run) * 0.12f) * Xf::S(1.45f), 0, Mode::Toon};
  m.sph(0, 0.62f, -0.05f, 0.62f, 0.6f, 1.25f, red); m.sph(0, 0.5f, 0.2f, 0.46f, 0.46f, 0.7f, white); for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) { const float k = std::sin(f.run * 1.f + (e > 0 ? 0.6f : PI_F)) * 0.3f; m.cyl(s * 0.2f, 0.22f, e * 0.36f + k * 0.4f, 0.14f, 0.46f, 0.14f, dark, k); }
  M h{c.g, m.base * Xf::T(0, 0.98f, 0.62f), 0, Mode::Toon}; h.sph(0, 0, 0, 0.62f, 0.54f, 0.56f, red); h.cone(0, -0.07f, 0.38f, 0.36f, 0.5f, 0.3f, white, PI_F * 0.5f); h.sph(0, -0.05f, 0.64f, 0.13f, dark); for (int s = -1; s <= 1; s += 2) { h.cone(s * 0.2f, 0.36f, -0.04f, 0.24f, 0.4f, 0.14f, red, 0, -s * 0.2f); h.cone(s * 0.2f, 0.33f, 0.02f, 0.13f, 0.26f, 0.1f, dark, 0, -s * 0.2f); } h.eyes(0, 0.1f, 0.24f, 0.09f, 0.13f, 0, 0);
  const float w = std::sin(t * 9.f) * 0.35f; M q{c.g, m.base * Xf::T(0, 0.7f, -0.6f) * Xf::RY(w) * Xf::RX(0.5f), 0, Mode::Toon}; q.sph(0, 0, -0.42f, 0.44f, 0.44f, 1.05f, red); q.sph(0, 0, -0.86f, 0.32f, 0.32f, 0.42f, white);
  if (f.has) hen(M{c.g, h.base * Xf::T(0, -0.42f, 0.62f) * Xf::RY(PI_F * 0.5f) * Xf::S(0.9f), 0, Mode::Toon}, f.gold, t, 1.f, 0, 0, 0, true);
}

static constexpr int SHOWN = 7;      // of a taller tower only the top is counted on the score board
static void extra(DrawCtx& c, const Game& g, int i, M m, float t, Color col) {
  (void)col; const MiniGame& mg = g.mini; const MiniChickenState& s = mg.chicken; const MiniRunner& r = mg.r[i]; const int n = std::min(s.n[i], SHOWN), low = s.n[i] - n; if (!n) return;
  const float sp = lenXZ(r.v), top = i == 2 ? 1.6f : 1.72f, lean = std::min(0.16f, sp * 0.02f); Xf f = m.base * Xf::T(0, top, i == 2 ? -0.1f : 0.f);
  for (int k = 0; k < n; k++) {      // every one sits a bit crooked on the one below: a tower that bends backwards when its owner runs
    const bool gold = s.gold[i] >> std::min(63, low + k) & 1; const float fresh = s.land[i], w = std::sin(t * 5.f + k * 0.7f + i) * (0.03f + 0.05f * sat(sp / 5.f)) + std::exp(-fresh * 4.f) * std::sin(fresh * 26.f - k) * 0.12f;
    f = f * Xf::RX(-lean * (k ? 0.6f : 0.3f)) * Xf::RZ(w); Xf q = f * Xf::RY(std::sin(k * 2.4f + i) * 0.5f);
    if (k == n - 1 && fresh < 0.38f) { const float u = fresh / 0.38f; const V3 a = mg.at + s.from[i], b = q.t; q = Xf::T(lerpf(a.x, b.x, u), lerpf(a.y, b.y, u) + std::sin(u * PI_F) * 2.2f, lerpf(a.z, b.z, u)) * Xf::RY(u * 9.f) * Xf::S(1.4f); }
    hen(M{c.g, q * Xf::S(gold ? 0.98f : 0.86f), 0, Mode::Toon}, gold, t + k, k == n - 1 ? 0.8f : 0.15f + 0.4f * sat(sp / 8.f), 0, 0, 0, true); f = f * Xf::T(0, 0.4f, 0);
  }
}

static void art(float x, float y, float r, float t) {
  const Color ink = C(20, 15, 40), red = C(236, 48, 48); const float b = std::fabs(std::sin(t * 7.f)) * r * 0.1f, q = r * 0.5f; y += r * 0.1f - b;
  auto blob = [&](float dx, float dy, float s, Color c) { DrawCircle((int)(x + dx * r), (int)(y + dy * r), s * r + r * 0.035f, ink); DrawCircle((int)(x + dx * r), (int)(y + dy * r), s * r, c); };
  for (int s = -1; s <= 1; s += 2) { const float k = std::sin(t * 14.f + (s > 0 ? PI_F : 0.f)) * r * 0.12f; DrawLineEx(Vector2{x + s * r * 0.15f, y + q}, Vector2{x + s * r * 0.15f + k, y + r * 0.74f}, r * 0.07f, C(255, 140, 30)); }
  blob(-0.42f, -0.02f, 0.2f, C(214, 220, 236)); for (int i = -1; i <= 1; i++) blob(0.22f + i * 0.12f, -0.64f + (i ? 0.05f : 0.f), 0.1f, red);
  blob(-0.05f, 0.2f, 0.4f, WHITE); blob(0.22f, -0.3f, 0.29f, WHITE); DrawCircle((int)(x - r * 0.05f), (int)(y + r * 0.2f), r * 0.39f, WHITE);
  const float fl = std::sin(t * 20.f) * r * 0.08f; DrawEllipse((int)(x - r * 0.12f), (int)(y + r * 0.2f + fl), r * 0.24f, r * 0.15f, C(200, 208, 230));
  DrawTriangle(Vector2{x + r * 0.46f, y - r * 0.38f}, Vector2{x + r * 0.46f, y - r * 0.14f}, Vector2{x + r * 0.78f, y - r * 0.25f}, C(255, 150, 30)); DrawCircle((int)(x + r * 0.43f), (int)(y - r * 0.06f), r * 0.08f, red);
  DrawCircle((int)(x + r * 0.28f), (int)(y - r * 0.36f), r * 0.12f, ink); DrawCircle((int)(x + r * 0.28f), (int)(y - r * 0.36f), r * 0.095f, WHITE); DrawCircle((int)(x + r * 0.31f), (int)(y - r * 0.35f), r * 0.05f, ink);
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {      // hands out, ready to grab
  (void)root; (void)t; const MiniRunner& r = g.mini.r[i]; if (r.fall > 0 || r.stun > 0) return; P.arms = r.dashT > 0 ? Arms::Up : Arms::Carry; P.mouth = r.dashT > 0 ? 0.8f : g.mini.chicken.land[i] < 0.7f ? 0.9f : 0.25f;
}

const MiniLook lookChicken = {.deck = {{150, 214, 104, 255}, {126, 194, 84, 255}}, .nameY = -0.9f, .world = world, .pose = pose, .extra = extra, .art = art};

}  // namespace cc
