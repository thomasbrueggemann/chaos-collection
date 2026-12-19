// Presentation effects: layered cartoon fire, the truck explosion (fireball, shockwave, debris, flying eye),
// scorch marks and tyre tracks. Render-side only: never feeds back into the sim.
#include "render/scene.hpp"
#include "render/models.hpp"
#include <algorithm>

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

void drawFlames(DrawCtx& c, V3 pos, float radius, float height, float intensity, float seed) {
  Gfx& g = c.g;
  int n = 4 + (int)(intensity * 4.f);
  float t = c.time;
  for (int layer = 0; layer < 3; layer++) {
    Color col = layer == 0 ? C(255, 96, 18) : (layer == 1 ? C(255, 184, 36) : C(255, 244, 175));
    float lk = layer == 0 ? 1.f : (layer == 1 ? 0.72f : 0.42f);
    for (int k = 0; k < n; k++) {
      float a = k * 2.4f + seed * 1.7f + layer * 0.6f;
      float r = radius * (0.12f + 0.55f * std::fabs(std::sin(a * 1.3f))) * (layer == 2 ? 0.45f : 1.f);
      float flick = 0.55f + 0.45f * std::pow(std::sin(t * (6.f + k * 1.3f) + k * 1.9f + seed) * 0.5f + 0.5f, 1.4f);
      float h = height * lk * flick * (0.7f + 0.3f * intensity) * 1.15f;
      float w = radius * (0.38f - 0.07f * layer) * (0.65f + 0.35f * flick);
      float lx = std::sin(t * 4.f + k + seed) * 0.18f, lz = std::cos(t * 3.3f + k * 1.4f) * 0.18f;
      V3 base{pos.x + std::cos(a) * r, pos.y, pos.z + std::sin(a) * r};
      Xf lean = Xf::RX(lz) * Xf::RZ(lx);
      // a teardrop: a fat rounded belly with a curling tip, so the fire reads as soft cartoon flame rather than spikes
      g.add(P_SPHERE, Xf::T(base.x, base.y + h * 0.32f, base.z) * lean * Xf::S(w * 1.7f, h * 0.7f, w * 1.7f), col, Mode::Toon, exOf(0, MAT_EMIT));
      g.add(P_CONE, Xf::T(base.x, base.y + h * 0.5f, base.z) * lean * Xf::S(w * 1.1f, h * 0.62f, w * 1.1f), col, Mode::Toon, exOf(0, MAT_EMIT));
    }
  }
}

void drawPreciousMarker(DrawCtx& c, V3 pos, float height, float seed) {
  Gfx& g = c.g;
  float t = c.time;
  for (int i = 0; i < 4; i++) {   // four-point sparkles orbiting the item, twinkling out of phase
    float a = t * 1.7f + i * 1.5708f + seed, tw = 0.5f + 0.5f * std::sin(t * 6.f + i * 2.1f + seed * 3.f);
    V3 p = pos + V3{std::cos(a) * 0.55f, height * (0.35f + 0.25f * i / 3.f) + std::sin(t * 2.f + i) * 0.1f, std::sin(a) * 0.55f};
    float sz = 0.16f + 0.2f * tw;
    for (int arm = 0; arm < 2; arm++) {
      Xf x; V3 ax = arm ? c.camUp : c.camRight, ay = arm ? c.camRight : c.camUp;
      x.x = ax * (sz * 0.18f); x.y = ay * sz; x.z = c.camFwd * sz; x.t = p;
      g.add(P_QUAD, x, C(255, 244, 170), Mode::Add, 0.85f * tw);
    }
  }
  // the heart: two lobes and a point, bobbing above
  float hy = height + 0.55f + std::sin(t * 3.f + seed) * 0.08f;
  V3 hp = pos + V3{0, hy, 0};
  Xf f = Xf::T(hp) * Xf::RY(t * 1.5f) * Xf::S(1.f + 0.08f * std::sin(t * 8.f));
  Color pk = C(255, 80, 140);
  g.add(P_SPHERE, f * Xf::T(-0.07f, 0.05f, 0) * Xf::S(0.14f), pk, Mode::Toon, exOf(0, MAT_EMIT));
  g.add(P_SPHERE, f * Xf::T(0.07f, 0.05f, 0) * Xf::S(0.14f), pk, Mode::Toon, exOf(0, MAT_EMIT));
  g.add(P_CONE, f * Xf::T(0, -0.02f, 0) * Xf::RZ(PI_F) * Xf::S(0.2f, 0.2f, 0.12f), pk, Mode::Toon, exOf(0, MAT_EMIT));
}

void Scene::boom(const Game& game, V3 at) {
  (void)game;
  Rng& R = fxRng;
  at.y = std::max(at.y - 1.5f, 0.f);
  // fireball: layered additive puffs that rise and swell, then dark smoke columns
  for (int i = 0; i < 46; i++) {
    Particle p{};
    float a = R.f() * 6.283f, rr = R.range(0.f, 2.6f);
    p.p = at + V3{std::cos(a) * rr, R.range(0.5f, 2.5f), std::sin(a) * rr};
    p.v = V3{std::cos(a) * R.range(1.f, 5.f), R.range(2.f, 8.f), std::sin(a) * R.range(1.f, 5.f)};
    p.drag = 2.2f; p.grav = -1.5f; p.max = R.range(0.55f, 1.0f); p.life = p.max;
    p.s0 = R.range(1.2f, 2.0f); p.s1 = R.range(2.8f, 4.4f); p.mode = Mode::Glow; p.alpha = 1.0f; p.flutter = -1.f;   // flutter < 0 marks a solid cartoon fireball blob
    p.c = i % 3 == 0 ? C(255, 235, 150) : (i % 3 == 1 ? C(255, 150, 40) : C(255, 90, 25));
    p.kind = (int)FxKind::Boom; p.rot = R.f() * 6.28f; p.spin = R.range(-1.f, 1.f);
    parts.push_back(p);
  }
  for (int i = 0; i < 46; i++) {   // soot and smoke puffs towering up
    Particle p{};
    float a = R.f() * 6.283f, rr = R.range(0.f, 3.f);
    p.p = at + V3{std::cos(a) * rr, R.range(3.5f, 5.5f), std::sin(a) * rr};
    p.v = V3{std::cos(a) * R.range(0.5f, 4.f), R.range(3.f, 9.f), std::sin(a) * R.range(0.5f, 4.f)};
    p.drag = 0.9f; p.grav = 0; p.max = R.range(2.2f, 4.2f); p.life = p.max;
    p.s0 = R.range(1.4f, 2.4f); p.s1 = R.range(4.5f, 7.5f); p.mode = Mode::Alpha; p.alpha = 0.75f;
    int g = R.i(3); p.c = g == 0 ? C(34, 30, 32) : (g == 1 ? C(64, 58, 60) : C(96, 88, 90));
    p.kind = (int)FxKind::Smoke; p.rot = R.f() * 6.28f; p.spin = R.range(-0.8f, 0.8f);
    parts.push_back(p);
  }
  for (int i = 0; i < 60; i++) {   // sparks
    Particle p{};
    float a = R.f() * 6.283f;
    p.p = at + V3{0, 2.f, 0};
    float sp = R.range(5.f, 17.f);
    p.v = V3{std::cos(a) * sp, R.range(4.f, 15.f), std::sin(a) * sp};
    p.drag = 0.4f; p.grav = 14.f; p.max = R.range(0.7f, 1.6f); p.life = p.max;
    p.s0 = R.range(0.2f, 0.4f); p.s1 = 0.02f; p.mode = Mode::Add; p.alpha = 1.f;
    p.c = R.chance(0.5f) ? C(255, 225, 110) : C(255, 140, 50);
    p.kind = (int)FxKind::Spark; p.rot = 0; p.spin = 0;
    parts.push_back(p);
  }
  shocks.push_back(Shock{at, 0.f, 0.85f, 26.f});
  shocks.push_back(Shock{at, -0.12f, 0.95f, 17.f});
  Mark m; m.p = at; m.yaw = 0; m.life = 90.f; m.len = 7.5f; scorch.push_back(m);
  m.yaw = 1.7f; m.len = 4.5f; m.life = 90.f; scorch.push_back(m);
  // debris: panels, wheels, the hopper's teeth, a bumper, and the googly eye that bounces away
  const Truck& T = game.tr;
  Color pa = kPaints[T.style.paint % PAINT_COUNT].c, pb = kPaints[T.style.paint2 % PAINT_COUNT].c;
  struct Spec { int kind; V3 size; Color c; };
  Spec specs[] = {
    {0, {1.8f, 0.2f, 1.2f}, pa}, {0, {1.4f, 0.2f, 1.6f}, pa}, {0, {2.2f, 0.2f, 1.f}, pb}, {0, {1.f, 0.2f, 2.f}, pb}, {0, {1.6f, 0.2f, 1.3f}, C(60, 60, 70)},
    {1, {1.1f, 0.5f, 1.1f}, C(34, 34, 40)}, {1, {1.1f, 0.5f, 1.1f}, C(34, 34, 40)}, {1, {1.1f, 0.5f, 1.1f}, C(34, 34, 40)},
    {0, {2.4f, 0.28f, 0.4f}, C(220, 225, 235)}, {0, {0.5f, 1.1f, 0.5f}, C(180, 60, 50)}, {2, {0.5f, 0.5f, 0.5f}, C(250, 250, 250)}, {2, {0.45f, 0.45f, 0.45f}, C(250, 250, 250)},
    {0, {0.4f, 0.4f, 1.2f}, C(255, 214, 60)}, {0, {0.6f, 0.2f, 1.8f}, C(255, 214, 60)}, {3, {0.4f, 0.8f, 0.4f}, C(250, 250, 238)},
  };
  for (const Spec& sp : specs) {
    Debris d{};
    float a = R.f() * 6.283f, v = R.range(6.f, 15.f);
    d.p = at + V3{R.range(-1.5f, 1.5f), R.range(1.5f, 3.f), R.range(-2.5f, 2.5f)};
    d.v = V3{std::cos(a) * v, R.range(9.f, 19.f), std::sin(a) * v};
    d.rot = V3{R.f() * 6.f, R.f() * 6.f, R.f() * 6.f};
    d.spin = V3{R.range(-9.f, 9.f), R.range(-9.f, 9.f), R.range(-9.f, 9.f)};
    d.size = sp.size; d.c = mixcol(sp.c, C(40, 36, 36), 0.25f); d.kind = sp.kind; d.life = d.max = sp.kind == 2 ? 9.f : 6.5f;
    if (sp.kind == 2) d.v = d.v * 0.85f;
    debris.push_back(d);
  }
}

void Scene::updateEffects(const Game& game, float dt) {
  for (Debris& d : debris) {
    d.life -= dt;
    d.v.y -= 22.f * dt;
    d.p = d.p + d.v * dt;
    d.rot = d.rot + d.spin * dt;
    if (d.p.y < (d.kind == 1 ? 0.45f : 0.2f) && d.v.y < 0) {
      d.p.y = d.kind == 1 ? 0.45f : 0.2f;
      float rest = d.kind == 2 ? 0.72f : 0.42f;
      d.v.y = -d.v.y * rest; d.v.x *= 0.72f; d.v.z *= 0.72f; d.spin = d.spin * 0.7f;
      if (std::fabs(d.v.y) < 1.2f) { d.v.y = 0; d.spin = d.spin * 0.4f; }
      d.bounced = true;
    }
  }
  debris.erase(std::remove_if(debris.begin(), debris.end(), [](const Debris& d) { return d.life <= 0; }), debris.end());
  for (Shock& s : shocks) s.t += dt;
  shocks.erase(std::remove_if(shocks.begin(), shocks.end(), [](const Shock& s) { return s.t > s.max; }), shocks.end());
  for (Mark& m : tracks) m.life -= dt;
  tracks.erase(std::remove_if(tracks.begin(), tracks.end(), [](const Mark& m) { return m.life <= 0; }), tracks.end());
  for (Mark& m : scorch) m.life -= dt;
  scorch.erase(std::remove_if(scorch.begin(), scorch.end(), [](const Mark& m) { return m.life <= 0; }), scorch.end());
  // tyre tracks: two ribbons behind the rear axle, a mark every half metre
  const Truck& T = game.tr;
  if (dt > 0 && std::fabs(T.speed) > 1.5f && !T.exploded) {
    trackAcc += std::fabs(T.speed) * dt;
    while (trackAcc > 0.55f) {
      trackAcc -= 0.55f;
      V3 rt = rightOf(T.yaw), fw = fwdFromYaw(T.yaw);
      for (int s = -1; s <= 1; s += 2) { Mark m; m.p = T.pos - fw * 2.6f + rt * (s * 1.05f); m.yaw = T.yaw; m.life = 14.f; m.len = 0.62f; if (tracks.size() > 520) tracks.erase(tracks.begin()); tracks.push_back(m); }
    }
  }
}

void Scene::drawEffects(DrawCtx& c, const Game& game) {
  Gfx& g = g_;
  (void)game;
  V3 cp = c.cam;
  // scorch marks and tyre tracks: soft dark blobs on the ground
  for (const Mark& m : scorch) { if (distXZ(m.p, cp) > 90.f) continue; g.add(P_DISC, Xf::T(m.p.x, 0.045f, m.p.z) * Xf::RY(m.yaw) * Xf::S(m.len * 2.f, 1, m.len * 1.5f), C(0, 0, 0), Mode::Shadow, 0.55f * sat(m.life / 6.f)); }
  for (const Mark& m : tracks) { if (distXZ(m.p, cp) > 60.f) continue; g.add(P_DISC, Xf::T(m.p.x, 0.04f, m.p.z) * Xf::RY(m.yaw) * Xf::S(0.34f, 1, m.len), C(0, 0, 0), Mode::Shadow, 0.3f * sat(m.life / 5.f)); }
  // shockwave rings
  for (const Shock& s : shocks) {
    if (s.t < 0) continue;
    float u = s.t / s.max, r = s.size * (1.f - std::pow(1.f - u, 2.6f));
    float a = (1.f - u);
    g.add(P_TORUS, Xf::T(s.p.x, 0.5f + u * 0.6f, s.p.z) * Xf::S(r * 2.f, 0.9f + 2.5f * (1.f - u), r * 2.f), C(255, 224, 170), Mode::Add, 0.55f * a);
    g.add(P_DISC, Xf::T(s.p.x, 0.12f, s.p.z) * Xf::S(r * 2.f, 1, r * 2.f), C(255, 200, 120), Mode::Add, 0.16f * a);
  }
  // debris
  for (const Debris& d : debris) {
    float fade = d.life < 1.f ? sat(d.life) : 1.f;
    Xf x = Xf::T(d.p) * Xf::RY(d.rot.y) * Xf::RX(d.rot.x) * Xf::RZ(d.rot.z);
    switch (d.kind) {
      case 0: g.add(g.rbox(0.1f, 0.2f, 0.1f), x * Xf::S(d.size.x * fade, d.size.y * fade, d.size.z * fade), d.c, Mode::Toon, exOf(0, MAT_RUST)); break;
      case 1: {
        g.add(P_CYL, x * Xf::RZ(PI_F * 0.5f) * Xf::S(d.size.x * fade, d.size.y * fade, d.size.z * fade), C(30, 30, 36), Mode::Toon, exOf(0, MAT_TYRE));
        g.add(P_CYL, x * Xf::RZ(PI_F * 0.5f) * Xf::T(0, 0.26f * fade, 0) * Xf::S(0.55f * fade, 0.05f * fade, 0.55f * fade), C(205, 208, 218), Mode::Toon, exOf(0, MAT_METAL));
        break; }
      case 2: {   // the googly eye, still looking around
        float s = d.size.x * 2.f * fade;
        g.add(P_SPHERE, x * Xf::S(s), C(252, 252, 255), Mode::Soft);
        g.add(P_SPHERE, x * Xf::T(0, 0, s * 0.47f) * Xf::S(s * 0.32f, s * 0.32f, s * 0.18f), C(12, 10, 16), Mode::Soft);
        break; }
      default: g.add(P_CONE, x * Xf::S(d.size.x * fade, d.size.y * fade, d.size.z * fade), d.c, Mode::Toon); break;
    }
    if (d.life > 3.f && !d.bounced) drawBillboard(c, d.p, 0.7f, C(255, 160, 50), Mode::Add, 0.5f);   // glowing trail while airborne
  }
}

}  // namespace cc
