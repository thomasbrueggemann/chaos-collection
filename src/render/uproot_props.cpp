// Drawing for "lift anything" (src/sim/uproot.cpp). The lifted things are the very same models as the standing ones: drawProp() is
// called unchanged and Gfx::pre moves everything it submits.
#include "render/uproot_props.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static float h01(int i) { uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (h & 0xFFFFFF) / 16777216.f; }
static const Color kDirt = C(104, 70, 46), kDirt2 = C(128, 88, 56), kHole = C(44, 30, 24);

Xf inverse(const Xf& a) {
  const V3 r0 = Vector3CrossProduct(a.y, a.z), r1 = Vector3CrossProduct(a.z, a.x), r2 = Vector3CrossProduct(a.x, a.y);
  float det = Vector3DotProduct(a.x, r0); if (std::fabs(det) < 1e-9f) det = 1e-9f;
  const float k = 1.f / det; Xf o;
  o.x = V3{r0.x, r1.x, r2.x} * k; o.y = V3{r0.y, r1.y, r2.y} * k; o.z = V3{r0.z, r1.z, r2.z} * k; o.t = v3();
  o.t = o.dir(a.t) * -1.f; return o;
}

static bool leafy(UpKind k) { return upLeafy(k); }
// how it is carried: size, sideways tilt (to the right), backward tilt, height of the hands, quarter turn (a car goes crosswise)
struct Hold { float s, side, back, hand, turn; };
static Hold hold(UpKind k) {
  switch (k) {
    case UpKind::Tree: case UpKind::Pine: return {0.78f, 1.08f, 0, 2.02f, 0};
    case UpKind::Lamp: return {0.9f, 1.5f, 0, 1.86f, 0};
    case UpKind::Sign: return {1.0f, 0.28f, 0, 1.35f, 0};
    case UpKind::Bush: return {0.9f, 0.1f, 0, 2.0f, 0};
    case UpKind::Car: return {0.85f, 0, -0.16f, 1.95f, 1.5708f};
    case UpKind::Shed: return {0.85f, 0, -0.06f, 1.98f, 0};
    default: return {0.46f, 0, -0.05f, 2.0f, 3.1416f};      // a house, front door towards whoever looks from behind
  }
}
constexpr float kSwallow = -1.12f;
static bool flatEater(UpKind k) { return upBig(k) || k == UpKind::Bush; }            // goes in upright instead of roots first
static Xf toward(float yaw, float ang) { return Xf::RY(yaw) * Xf::RX(ang) * Xf::RY(-yaw); }   // leans the top towards `yaw`
static float restTilt(UpKind k) { return k == UpKind::Tree || k == UpKind::Pine ? 1.02f : (k == UpKind::Lamp || k == UpKind::Sign ? 1.5f : (k == UpKind::House ? 0.05f : 0.f)); }

// foot of the thing -> world, upright = identity rotation in its own frame
static Xf thingXf(const Game& g, const UpThing& u, float time) {
  const Hold h = hold(u.k); const bool big = upBig(u.k), house = u.k == UpKind::House;
  switch (u.st) {
    case UpSt::Strain: {
      const float pr = sat(u.prog), jerk = std::fabs(std::sin(time * (7.f + pr * 6.f))), tr = std::sin(time * 41.f) * (house ? 0.004f : 0.012f) * (0.3f + pr), m = house ? 0.22f : (big ? 0.5f : 1.f);
      float yaw = 0; if (u.h >= 0) { const V3 d = g.pl[u.h].pos - u.root; yaw = yawFromDir(d.x, d.z); }
      if (house) {   // stretches, hops from foot to foot and shakes the curtains
        const float sway = std::sin(time * 8.f) * 0.035f * pr;
        return Xf::T(u.root + V3{0, pr * 0.35f + std::fabs(std::sin(time * 8.f)) * 0.22f * pr, 0}) * Xf::RY(u.yaw0) * Xf::RZ(sway + u.wob * 0.06f) * Xf::RX(tr) * Xf::S(1.f - 0.03f * pr * jerk, 1.f + 0.1f * pr * jerk, 1.f - 0.03f * pr * jerk);
      }
      return Xf::T(u.root + V3{0, pr * pr * 0.5f + jerk * 0.06f * pr, 0}) * toward(yaw + 1.2f, u.wob * 0.55f * m) * toward(yaw, (-0.06f - 0.12f * pr + jerk * 0.1f * pr) * m + tr) * Xf::RY(u.yaw0) * Xf::S(1.f - 0.07f * pr * jerk, 1.f + 0.14f * pr * jerk, 1.f - 0.07f * pr * jerk);
    }
    case UpSt::Carry: {
      const Player* pl = u.h >= 0 ? &g.pl[u.h] : nullptr; const Player* p2 = u.h2 >= 0 ? &g.pl[u.h2] : nullptr;
      const float k = smooth(u.t / (house ? 0.7f : 0.42f)), bob = pl ? std::fabs(std::sin(pl->walkPh)) * 0.1f * std::min(1.f, pl->speedVis * 0.4f) : 0.f;
      V3 at = pl ? pl->pos : u.pos; if (p2) at = (at + p2->pos) * 0.5f;
      const V3 hand = at + V3{0, h.hand + bob, 0}; const float way = pl ? std::sin(pl->walkPh) * (big ? 0.07f : 0.05f) : 0.f;
      // out of the ground: a hop straight up, then it swings over onto the shoulders
      const float s = lerpf(1.f, h.s, k), hop = std::sin(k * PI_F);
      return Xf::T(Vector3Lerp(u.from, hand, k) + V3{0, (house ? 3.f : 1.5f) * hop, 0}) * Xf::RY(lerpAngle(u.yaw0, u.yaw + h.turn, k)) * Xf::RX(h.back * k * (u.k == UpKind::House ? -1.f : 1.f) + (big ? u.wob * 0.12f : 0.f)) * Xf::RZ(h.side * k + u.wob * (big ? 0.22f : 0.45f) + way) * Xf::T(0, -upDef(u.k).grip * s * k, 0) * Xf::S(s, s * (1.f + 0.25f * hop), s);
    }
    case UpSt::Fly: {
      const float k = sat(u.t / u.T);
      if (u.feed) {
        if (flatEater(u.k)) return Xf::T(u.pos) * Xf::RY(lerpAngle(u.yaw + h.turn, g.tr.yaw + h.turn, k)) * Xf::RX(-TAU_F * smooth(k)) * Xf::S(h.s);
        return Xf::T(u.pos) * Xf::RY(lerpAngle(u.yaw, g.tr.yaw, k)) * Xf::RX(kSwallow * smooth(k * 1.6f - 0.6f)) * Xf::RZ(h.side * (1.f - k) - TAU_F * smooth(k)) * Xf::S(h.s);
      }
      return Xf::T(u.pos) * Xf::RY(u.lie) * Xf::RX(lerpf(0.2f, restTilt(u.k), k * k)) * Xf::RY(u.yaw0 + (big ? h.turn : 0.f)) * Xf::S(h.s);
    }
    case UpSt::Rest: return Xf::T(u.pos + V3{0, leafy(u.k) ? 0.1f : (big ? 0.f : 0.2f), 0}) * Xf::RY(u.lie) * Xf::RX(restTilt(u.k) + u.wob * 0.1f) * Xf::RY(u.yaw0 + (big ? h.turn : 0.f)) * Xf::S(h.s);
    default: {   // in the mouth: three bites make it shorter and thinner
      const float gt = u.t / upDef(u.k).gulp; float eat = 0; for (float at : {0.24f, 0.5f, 0.76f}) eat += smooth((gt - at) / 0.08f) / 3.f;
      const float chew = std::sin(time * 26.f) * 0.06f; const V3 m = g.hopperMouth(), f = fwdFromYaw(g.tr.yaw);
      if (flatEater(u.k)) {      // stands in the wide open mouth and is stuffed in, a third at a time
        const float w = h.s * lerpf(1.f, u.k == UpKind::House ? 0.42f : 0.6f, eat), tall = h.s * lerpf(1.f, 0.16f, eat);
        return Xf::T(m + f * (eat * 1.6f - 0.9f) + V3{0, -0.75f + 0.12f * std::fabs(std::sin(time * 13.f)), 0}) * Xf::RY(g.tr.yaw + h.turn) * Xf::RZ(chew) * Xf::S(w, tall * (1.f + chew), w);
      }
      const float thin = h.s * lerpf(0.9f, 0.42f, eat);      // roots first, the top sticks out towards whoever threw it
      return Xf::T(m - V3{0, 0.35f, 0} + f * (eat * 1.2f - 0.5f)) * Xf::RY(g.tr.yaw) * Xf::RX(kSwallow + chew * 0.6f) * Xf::RZ(chew) * Xf::S(thin, h.s * lerpf(1.f, 0.12f, eat) * (1.f + chew), thin);
    }
  }
}

bool uprootLampPos(const Game& g, const UpThing& u, V3& out) {
  if (u.k != UpKind::Lamp || u.st == UpSt::Done || u.st == UpSt::Gulp) return false;
  out = thingXf(g, u, g.t).apply(V3{1.05f, 4.0f, 0}); out.y = std::max(out.y, 0.6f); return true;
}

void stretchHopper(Gfx& g, const Xf& root, float gape) {
  if (gape < 0.01f) return;
  const float k = gape * (1.f + 0.06f * std::sin(gape * 20.f));
  const Xf about = Xf::T(0, 0.95f, -3.6f);
  g.pre = Gfx::Pre{}; g.pre.on = true;
  g.pre.xf = root * about * Xf::RX(-0.1f * k) * Xf::S(1.f + 0.55f * k, 1.f + 0.75f * k, 1.f + 0.7f * k) * inverse(about) * inverse(root);
}

// ---------------------------------------------------------------------------------------------------------------- little things
static void drawBird(DrawCtx& c, const Xf& f, int seed, bool cross) {
  const float hop = std::max(0.f, std::sin(c.time * 7.f + seed)) * (cross ? 0.12f : 0.03f), turn = std::sin(c.time * 1.7f + seed) * 0.7f;
  const Xf b = f * Xf::T(0, 0.16f + hop, 0) * Xf::RY(turn); const Color col = seed % 2 ? C(90, 150, 235) : C(240, 130, 70);
  c.g.add(P_SPHERE, b * Xf::S(0.42f, 0.38f, 0.5f), col, Mode::Toon);
  c.g.add(P_SPHERE, b * Xf::T(0, 0.02f, 0.1f) * Xf::S(0.32f, 0.28f, 0.38f), C(255, 236, 200), Mode::Toon);
  c.g.add(P_SPHERE, b * Xf::T(0, 0.27f, 0.14f) * Xf::S(0.32f), col, Mode::Toon);
  c.g.add(P_CONE, b * Xf::T(0, 0.25f, 0.36f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.11f, 0.2f, 0.11f), C(255, 190, 50), Mode::Toon);
  const float flap = cross ? std::sin(c.time * 24.f) * 0.9f : 0.2f;
  for (int s = -1; s <= 1; s += 2) c.g.add(P_SPHERE, b * Xf::T(s * 0.2f, 0.06f, -0.02f) * Xf::RZ(s * (0.5f + flap)) * Xf::T(s * 0.12f, 0, 0) * Xf::S(0.3f, 0.07f, 0.26f), mulc(col, 0.8f), Mode::Toon);
  drawEyes(c.g, b * Xf::T(0, 0.32f, 0.27f), 0.085f, 0.085f, V2{0, cross ? -0.2f : 0.1f}, V2{0, cross ? -0.2f : 0.1f}, 0.f);
}
static void drawNest(DrawCtx& c, const Xf& f) {
  c.g.add(P_TORUS, f * Xf::T(0, 0.14f, 0) * Xf::S(0.95f, 0.6f, 0.95f), C(150, 104, 58), Mode::Toon, exOf(0, MAT_WOOD));
  c.g.add(P_TORUS, f * Xf::T(0.02f, 0.25f, 0) * Xf::RY(0.6f) * Xf::S(0.86f, 0.5f, 0.86f), C(178, 130, 74), Mode::Toon, exOf(0, MAT_WOOD));
  c.g.add(P_SPHERE, f * Xf::T(0, 0.1f, 0) * Xf::S(0.7f, 0.2f, 0.7f), C(120, 82, 48), Mode::Toon);
  for (int i = 0; i < 7; i++) c.g.add(P_CAPSULE, f * Xf::RY(i * 0.9f) * Xf::T(0.36f, 0.2f, 0) * Xf::RZ(0.5f) * Xf::RX(0.9f) * Xf::S(0.035f, 0.5f, 0.035f), C(196, 150, 92), Mode::Toon);
}

// earth, roots or concrete and cable hanging under a lifted thing (prop frame, foot at the origin)
static void drawUnderside(DrawCtx& c, const Xf& f, UpKind k, float sc, int seed) {
  if (k == UpKind::Car) {      // oil drips, a bent exhaust
    for (int i = 0; i < 3; i++) { const float t = std::fmod(c.time * 1.3f + i * 0.33f, 1.f); const V3 p = f.apply(V3{0.3f - i * 0.3f, 0.2f, 0.6f - i * 0.8f}); c.g.add(P_SPHERE, Xf::T(p.x, p.y - t * t * 1.9f, p.z) * Xf::S(0.11f, 0.18f, 0.11f), C(40, 34, 38), Mode::Toon); }
    return;
  }
  if (k == UpKind::Shed) { for (int i = 0; i < 4; i++) c.g.add(P_BOX, f * Xf::T(-0.9f + i * 0.6f, -0.06f, 0) * Xf::S(0.3f, 0.1f, 2.2f), C(140, 96, 60), Mode::Toon, exOf(0, MAT_WOOD)); return; }
  if (k == UpKind::House) {    // the floor, with pipes that still drip and a dangling shower
    c.g.add(P_BOX, f * Xf::T(0, -0.1f, 0) * Xf::S(10.2f, 0.3f, 7.2f), C(132, 112, 96), Mode::Toon, exOf(0, MAT_CONCRETE));
    for (int i = 0; i < 4; i++) {
      const float x = -3.6f + i * 2.4f, w = std::sin(c.time * 5.f + i) * 0.22f; const Xf p = f * Xf::T(x, -0.2f, (i % 2 ? 1.4f : -1.f)) * Xf::RZ(w);
      c.g.add(P_CAPSULE, p * Xf::T(0, -0.7f, 0) * Xf::S(0.34f, 1.6f, 0.34f), i % 2 ? C(210, 120, 70) : C(150, 160, 172), Mode::Toon, exOf(0, MAT_METAL));
      const float t = std::fmod(c.time * 1.5f + i * 0.4f, 1.f); const V3 q = p.apply(V3{0, -1.5f, 0}); c.g.add(P_SPHERE, Xf::T(q.x, std::max(0.1f, q.y - t * t * 1.4f), q.z) * Xf::S(0.12f, 0.2f, 0.12f), C(120, 190, 250), Mode::Toon);
    }
    return;
  }
  if (leafy(k)) {
    c.g.add(P_SPHERE, f * Xf::T(0, -0.12f, 0) * Xf::S(1.25f * sc, 0.8f * sc, 1.25f * sc), kDirt, Mode::Toon);
    for (int i = 0; i < 6; i++) {
      const float a = i * 1.047f + seed, w = std::sin(c.time * 9.f + i * 1.3f) * 0.16f;
      const Xf r = f * Xf::RY(a) * Xf::T(0.3f * sc, -0.3f * sc, 0) * Xf::RZ(0.75f + w);
      c.g.add(P_CAPSULE, r * Xf::T(0, -0.38f * sc, 0) * Xf::S(0.17f * sc, 0.9f * sc, 0.17f * sc), C(146, 104, 68), Mode::Toon, exOf(0, MAT_WOOD));
      c.g.add(P_CAPSULE, r * Xf::T(0, -0.78f * sc, 0) * Xf::RZ(0.6f + w) * Xf::T(0, -0.2f * sc, 0) * Xf::S(0.1f * sc, 0.5f * sc, 0.1f * sc), C(166, 122, 82), Mode::Toon);
      c.g.add(P_SPHERE, f * Xf::RY(a + 0.5f) * Xf::T(0.45f * sc, -0.1f * sc, 0) * Xf::S(0.36f * sc), i % 2 ? kDirt2 : kDirt, Mode::Toon);
    }
  } else {
    c.g.add(c.g.rbox(0.2f, 0.2f, 0.2f), f * Xf::T(0, -0.2f, 0) * Xf::RY(0.4f) * Xf::S(0.72f, 0.5f, 0.72f), C(168, 164, 158), Mode::Toon, exOf(0, MAT_CONCRETE));
    Xf w = f * Xf::T(0.05f, -0.42f, 0);
    for (int i = 0; i < 5; i++) {
      w = w * Xf::RZ(std::sin(c.time * 5.f + i * 1.1f) * 0.35f) * Xf::RX(std::cos(c.time * 4.f + i) * 0.25f);
      c.g.add(P_CAPSULE, w * Xf::T(0, -0.12f, 0) * Xf::S(0.085f, 0.32f, 0.085f), i % 2 ? C(236, 80, 60) : C(50, 50, 60), Mode::Toon); w = w * Xf::T(0, -0.24f, 0);
    }
    if (std::sin(c.time * 13.f + seed) > 0.3f) drawBillboard(c, w.t, 0.7f, C(255, 235, 120), Mode::Add, 0.9f, c.time * 9.f);
  }
}

// the pieces of drawHouse() that belong to the building (the rest is the garden, which stays)
static bool ofHouse(const Lot& l, V3 p) {
  const V3 q = toLocal(p, V3{l.center.x, 0, l.center.z}, l.yaw);
  if (std::fabs(q.x) > l.hw + 4.6f || std::fabs(q.z) > l.hd + 2.4f || q.y < 0.06f) return false;
  return !(q.z > l.hd + 0.35f && q.y < 0.95f && std::fabs(q.x) > 1.75f);       // flower beds at the wall
}

static void drawLiftedHouse(DrawCtx& c, const Lot& l, int li, const Mood& m, const Xf& f) {
  const Xf base = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
  c.g.pre = Gfx::Pre{}; c.g.pre.on = true; c.g.pre.flat = true; c.g.pre.xf = f * inverse(base); c.g.pre.keep = [&l](V3 p) { return ofHouse(l, p); };
  drawHouse(c, l, li, m);
  // somebody is at home: waving out of the window, quite relaxed about it
  c.g.pre.keep = nullptr; c.g.pre.xf = f;
  const float wx = -l.hw * 0.62f, wy = std::min(l.hh * 0.58f, 2.5f), z = l.hd + 0.2f, wave = std::sin(c.time * 9.f) * 0.5f;
  c.g.add(P_CAPSULE, Xf::T(wx, wy - 0.12f, z) * Xf::S(0.85f, 1.05f, 0.5f), C(255, 205, 165), Mode::Toon);
  c.g.add(P_DOME, Xf::T(wx, wy + 0.28f, z) * Xf::S(1.0f, 0.5f, 0.7f), C(250, 120, 170), Mode::Toon);       // shower cap
  drawEyes(c.g, Xf::T(wx, wy + 0.12f, z + 0.24f), 0.16f, 0.18f, V2{std::sin(c.time) * 0.5f, 0}, V2{std::sin(c.time) * 0.5f, 0}, 0.f);
  const Xf arm = Xf::T(wx + 0.5f, wy - 0.25f, z + 0.15f) * Xf::RZ(-0.35f + wave);
  c.g.add(P_CAPSULE, arm * Xf::T(0, 0.42f, 0) * Xf::S(0.24f, 0.95f, 0.24f), C(255, 205, 165), Mode::Toon); c.g.add(P_SPHERE, arm * Xf::T(0, 0.92f, 0) * Xf::S(0.42f), C(255, 205, 165), Mode::Toon);
  c.g.pre.on = false;
}

static void drawThing(DrawCtx& c, const Game& g, const UpThing& u, const Mood& m) {
  const Xf f = thingXf(g, u, c.time); UpSpot q; if (!upSpot(g.world, u.idx, q)) return; const float sc = q.scale;
  if (u.k == UpKind::House) drawLiftedHouse(c, g.world.lots[u.idx - UP_LOT], u.idx - UP_LOT, m, f);
  else {
    const Prop& p = g.world.props[u.idx];
    c.g.pre = Gfx::Pre{}; c.g.pre.on = true; c.g.pre.flat = u.st != UpSt::Strain; c.g.pre.xf = f * inverse(Xf::T(p.pos) * Xf::RY(p.yaw));
    drawProp(c, p, m);
    c.g.pre.on = false;
  }
  const int seed = u.idx % 1000;
  if (u.st == UpSt::Strain) {      // the ground bulges and cracks around it
    const float pr = sat(u.prog); const int n = q.box ? (u.k == UpKind::House ? 34 : 16) : 9;
    for (int i = 0; i < n; i++) {
      V3 at; float big = 1.f;
      if (q.box) { const float a = i * TAU_F / n, cx = std::cos(a), cz = std::sin(a), k = 1.f / std::max(std::fabs(cx), std::fabs(cz)); at = toWorld(V3{cx * k * (q.hx + 0.2f), 0, cz * k * (q.hz + 0.2f)}, u.root, u.yaw0); big = u.k == UpKind::House ? 2.2f : 1.f; }
      else { const float a = i * 0.7f + seed, r = (leafy(u.k) && u.k != UpKind::Bush ? 0.75f * sc : 0.45f) + 0.25f * pr; at = u.root + V3{std::cos(a) * r, 0, std::sin(a) * r}; }
      c.g.add(P_SPHERE, Xf::T(at.x, -0.05f + 0.16f * pr * big, at.z) * Xf::S((0.3f + 0.3f * h01(i + seed)) * (0.4f + pr) * big), i % 2 ? kDirt : kDirt2, Mode::Toon);
    }
    if (pr > 0.35f && !upBig(u.k)) drawUnderside(c, f, u.k, sc * 0.9f, seed);
  } else if (u.st != UpSt::Gulp) {
    if (u.st != UpSt::Rest || !upBig(u.k)) drawUnderside(c, f, u.k, sc, seed);
    const float w = u.k == UpKind::House ? 5.5f : (upBig(u.k) ? 3.f : 1.6f);
    c.g.add(P_DISC, Xf::T(f.t.x, 0.035f, f.t.z) * Xf::S(w, 1, w), C(0, 0, 0), Mode::Shadow, 0.35f);
  }
  if ((u.k == UpKind::Tree || u.k == UpKind::Pine) && u.st != UpSt::Gulp) {      // somebody lives up there
    const V3 top = f.apply(V3{0, (u.k == UpKind::Pine ? 7.3f : 5.9f) * sc, 0});
    const Xf n = Xf::T(top) * Xf::RY(u.yaw + seed) * Xf::RZ(u.wob * 0.4f); drawNest(c, n); drawBird(c, n * Xf::T(0, 0.15f, 0), seed, true);
  }
  if (u.k == UpKind::Car && u.st != UpSt::Strain && std::fmod(c.time, 0.8f) < 0.4f) for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) {     // hazard lights
    const V3 l = f.apply(V3{s * 0.75f, 0.85f, e * 2.2f}); drawBillboard(c, l, 1.5f, C(255, 170, 40), Mode::Add, 0.9f);
  }
  if (u.k == UpKind::Lamp && c.night) { V3 l; if (uprootLampPos(g, u, l)) drawBillboard(c, l, 7.f, C(255, 220, 130), Mode::Add, 0.35f + 0.08f * std::sin(c.time * 31.f)); }
}

// what stays behind: a hole with a curious mole, or a little crater with a dancing cable
static void drawCat(DrawCtx& c, const Xf& f, float seed) {
  const Color col = C(240, 160, 80), lo = C(255, 235, 205); const float tail = std::sin(c.time * 3.f + seed) * 0.5f;
  c.g.add(P_SPHERE, f * Xf::T(0, 0.3f, 0) * Xf::S(0.62f, 0.6f, 0.85f), col, Mode::Toon);
  c.g.add(P_SPHERE, f * Xf::T(0, 0.28f, 0.2f) * Xf::S(0.42f, 0.46f, 0.55f), lo, Mode::Toon);
  c.g.add(P_SPHERE, f * Xf::T(0, 0.72f, 0.3f) * Xf::S(0.6f, 0.5f, 0.5f), col, Mode::Toon);
  for (int s = -1; s <= 1; s += 2) c.g.add(P_CONE, f * Xf::T(s * 0.19f, 1.0f, 0.28f) * Xf::RZ(-s * 0.2f) * Xf::S(0.2f, 0.26f, 0.14f), col, Mode::Toon);
  c.g.add(P_SPHERE, f * Xf::T(0, 0.66f, 0.55f) * Xf::S(0.09f, 0.07f, 0.06f), C(255, 120, 140), Mode::Toon);
  c.g.add(P_CAPSULE, f * Xf::T(0, 0.35f, -0.38f) * Xf::RX(-0.5f) * Xf::RZ(tail) * Xf::T(0, 0.4f, 0) * Xf::S(0.14f, 0.95f, 0.14f), col, Mode::Toon);
  drawEyes(c.g, f * Xf::T(0, 0.8f, 0.5f), 0.12f, 0.13f, V2{0, 0.1f}, V2{0, 0.1f}, std::fmod(c.time + seed, 3.f) > 2.8f ? 1.f : 0.f);
}

// under the car: a clean dry patch and the cat that slept there. Under the shed: the gnomes' card club.
static void drawUnderBig(DrawCtx& c, const Prop& p, int idx, bool bare) {
  const Xf f = Xf::T(p.pos) * Xf::RY(p.yaw);
  c.g.add(P_BOX, f * Xf::T(0, 0.03f, 0) * Xf::S(p.hx * 2.1f, 0.05f, p.hz * 2.1f), p.kind == PropKind::Car ? C(122, 112, 100) : kDirt2, Mode::Lit);
  if (bare) return;           // a secret scene stands here (render/secrets_props.cpp)
  if (p.kind == PropKind::Car) {
    for (int i = 0; i < 3; i++) c.g.add(P_DISC, f * Xf::T(0.2f - i * 0.25f, 0.07f, 0.5f - i * 0.7f) * Xf::S(0.7f - i * 0.15f, 1, 0.55f), C(44, 38, 42), Mode::Lit);
    const V3 to = c.cam - p.pos; drawCat(c, Xf::T(p.pos + V3{0, 0.04f, 0}) * Xf::RY(yawFromDir(to.x, to.z) + 0.3f), (float)idx);
    return;
  }
  c.g.add(P_CYL, f * Xf::T(0, 0.28f, 0) * Xf::S(0.75f, 0.5f, 0.75f), C(150, 104, 62), Mode::Toon, exOf(0, MAT_WOOD));
  for (int i = 0; i < 5; i++) c.g.add(P_BOX, f * Xf::T(-0.2f + i * 0.1f, 0.55f + i * 0.004f, (i % 2) * 0.16f - 0.08f) * Xf::RY(i * 0.8f) * Xf::S(0.13f, 0.015f, 0.18f), C(255, 252, 240), Mode::Toon);
  for (int i = 0; i < 3; i++) {
    const float a = i * 2.094f + 0.5f, nod = std::sin(c.time * 2.3f + i * 2.f) * 0.08f; const Xf n = f * Xf::T(std::sin(a) * 0.85f, 0.05f, std::cos(a) * 0.85f) * Xf::RY(a + PI_F) * Xf::RZ(nod);
    const Color coat = i == 0 ? C(70, 130, 220) : (i == 1 ? C(90, 180, 90) : C(230, 170, 60));
    c.g.add(P_CONE, n * Xf::T(0, 0.3f, 0) * Xf::S(0.6f, 0.75f, 0.6f), coat, Mode::Toon); c.g.add(P_SPHERE, n * Xf::T(0, 0.66f, 0) * Xf::S(0.4f), C(255, 206, 170), Mode::Toon);
    c.g.add(P_SPHERE, n * Xf::T(0, 0.54f, 0.12f) * Xf::S(0.38f, 0.42f, 0.28f), C(250, 250, 250), Mode::Toon); c.g.add(P_CONE, n * Xf::T(0, 1.06f, -0.02f) * Xf::S(0.44f, 0.7f, 0.44f), C(230, 60, 60), Mode::Toon);
    c.g.add(P_SPHERE, n * Xf::T(0, 0.65f, 0.22f) * Xf::S(0.12f), C(255, 150, 130), Mode::Toon); drawEyes(c.g, n * Xf::T(0, 0.74f, 0.17f), 0.06f, 0.07f, V2{0, 0.2f}, V2{0, 0.2f}, 0.f);
  }
}

// where a house stood: foundations, ragged wall stubs, floor, pipes with a fountain and the bath tub (with whoever was in it)
static void drawFoundations(DrawCtx& c, const Game& g, const Lot& l, int li, const Mood& m) {
  c.g.pre = Gfx::Pre{}; c.g.pre.on = true; c.g.pre.flat = true; c.g.pre.keep = [&l](V3 p) { return !ofHouse(l, p); };
  drawHouse(c, l, li, m); c.g.pre.on = false; c.g.pre.keep = nullptr;      // the garden stays as it was
  const Xf f = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw); const float hw = l.hw, hd = l.hd; const Color stone = C(158, 152, 145);
  c.g.add(P_BOX, f * Xf::T(0, 0.06f, 0) * Xf::S(hw * 2.f, 0.12f, hd * 2.f), C(120, 92, 70), Mode::Toon, exOf(0, MAT_WOOD));
  for (int x = 0; x < 4; x++) for (int z = 0; z < 3; z++) if (((x + z) % 2) == 0) c.g.add(P_BOX, f * Xf::T(-hw + 1.2f + x * 0.8f, 0.13f, -1.f + z * 0.8f) * Xf::S(0.8f, 0.03f, 0.8f), C(205, 232, 236), Mode::Lit);   // bathroom tiles
  for (int s = -1; s <= 1; s += 2) {
    for (int i = 0; i < 12; i++) { const float u = (i + 0.5f) / 12.f * 2.f - 1.f, hgt = 0.28f + 0.4f * h01(li * 31 + i + (s > 0 ? 50 : 0)); if (s > 0 && std::fabs(u) < 0.2f) continue; c.g.add(P_BOX, f * Xf::T(u * hw, hgt * 0.5f, s * hd) * Xf::S(hw / 6.f, hgt, 0.3f), i % 3 ? mulc(l.wall, 0.95f) : stone, Mode::Toon); }
    for (int i = 0; i < 8; i++) { const float u = (i + 0.5f) / 8.f * 2.f - 1.f, hgt = 0.28f + 0.4f * h01(li * 17 + i + (s > 0 ? 90 : 0)); c.g.add(P_BOX, f * Xf::T(s * hw, hgt * 0.5f, u * hd) * Xf::S(0.3f, hgt, hd / 4.f), i % 3 ? mulc(l.wall, 0.95f) : stone, Mode::Toon); }
  }
  // water pipe with a little fountain
  c.g.add(P_CYL, f * Xf::T(hw * 0.1f, 0.5f, -hd * 0.55f) * Xf::S(0.2f, 0.9f, 0.2f), C(210, 120, 70), Mode::Toon, exOf(0, MAT_METAL));
  for (int i = 0; i < 12; i++) { const float t = std::fmod(c.time * 1.1f + i / 12.f, 1.f), a = i * 2.4f; c.g.add(P_SPHERE, f * Xf::T(hw * 0.1f + std::cos(a) * t * 0.9f, 0.95f + 2.8f * t - 3.6f * t * t, -hd * 0.55f + std::sin(a) * t * 0.9f) * Xf::S(0.16f), C(140, 200, 255), Mode::Soft); }
  // things nobody took along: sofa, lamp, a picture still on its piece of wall
  c.g.add(c.g.rbox(0.2f, 0.2f, 0.2f), f * Xf::T(hw * 0.45f, 0.4f, -hd * 0.5f) * Xf::S(2.1f, 0.5f, 0.9f), C(220, 90, 90), Mode::Toon); c.g.add(c.g.rbox(0.2f, 0.2f, 0.2f), f * Xf::T(hw * 0.45f, 0.75f, -hd * 0.5f - 0.4f) * Xf::S(2.1f, 0.9f, 0.3f), C(220, 90, 90), Mode::Toon);
  // the tub: enamel, feet, foam, a rubber duck
  const Xf tub = f * Xf::T(-hw * 0.45f, 0.12f, 0.2f);
  c.g.add(P_SPHERE, tub * Xf::T(0, 0.5f, 0) * Xf::S(2.3f, 1.1f, 1.45f), C(250, 250, 252), Mode::Toon, exOf(0, MAT_GLOSS));
  c.g.add(P_TORUS, tub * Xf::T(0, 0.86f, 0) * Xf::S(2.2f, 0.8f, 1.4f), C(255, 255, 255), Mode::Toon, exOf(0, MAT_GLOSS));
  for (int i = 0; i < 4; i++) c.g.add(P_SPHERE, tub * Xf::T(i % 2 ? 0.75f : -0.75f, 0.08f, i / 2 ? 0.42f : -0.42f) * Xf::S(0.26f), C(236, 190, 70), Mode::Toon);
  for (int i = 0; i < 16; i++) { const float a = i * 2.4f, r = std::sqrt(h01(i + li)); c.g.add(P_SPHERE, tub * Xf::T(std::cos(a) * r * 0.9f, 0.95f + 0.04f * std::sin(c.time * 2.f + i), std::sin(a) * r * 0.5f) * Xf::S(0.3f + 0.25f * h01(i * 3)), i % 4 ? C(250, 252, 255) : C(205, 235, 255), Mode::Soft); }
  const Xf duck = tub * Xf::T(0.75f, 1.12f + 0.03f * std::sin(c.time * 3.f), 0.25f) * Xf::RY(c.time * 0.4f);
  c.g.add(P_SPHERE, duck * Xf::S(0.36f, 0.26f, 0.42f), C(255, 214, 50), Mode::Toon); c.g.add(P_SPHERE, duck * Xf::T(0, 0.2f, 0.12f) * Xf::S(0.25f), C(255, 214, 50), Mode::Toon); c.g.add(P_CONE, duck * Xf::T(0, 0.19f, 0.28f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.1f, 0.14f, 0.07f), C(250, 130, 40), Mode::Toon);
  (void)g;
}

static void drawTent(DrawCtx& c, const UpTent& t) {
  if (t.t < 7.f) return;
  const float k = std::min(1.f, (t.t - 7.f) * 4.f), b = k < 1.f ? k : 1.f + 0.12f * std::exp(-(t.t - 7.25f) * 5.f) * std::sin((t.t - 7.25f) * 24.f);
  const Xf f = Xf::T(t.pos) * Xf::RY(t.yaw) * Xf::S(2.f - b, b, 2.f - b);
  c.g.add(P_PRISM, f * Xf::T(0, 1.0f, 0) * Xf::S(2.7f, 1.9f, 3.0f), C(255, 160, 60), Mode::Toon);
  c.g.add(P_PRISM, f * Xf::T(0, 0.98f, 0.06f) * Xf::S(2.2f, 1.6f, 3.0f), C(255, 206, 120), Mode::Toon);
  c.g.add(P_PRISM, f * Xf::T(0, 0.72f, 0.12f) * Xf::S(1.0f, 1.2f, 3.0f), C(70, 46, 60), Mode::Toon);
  for (int s = -1; s <= 1; s += 2) c.g.add(P_CAPSULE, f * Xf::T(s * 0.28f, 1.9f, 1.5f) * Xf::RZ(s * 0.55f) * Xf::S(0.07f, 1.1f, 0.07f), C(120, 86, 56), Mode::Toon);
  // camp fire with marshmallow, a string of lights
  const Xf cf = f * Xf::T(0.2f, 0, 2.9f); for (int i = 0; i < 4; i++) c.g.add(P_CAPSULE, cf * Xf::RY(i * 0.8f) * Xf::T(0, 0.1f, 0) * Xf::RZ(1.45f) * Xf::S(0.14f, 0.8f, 0.14f), C(110, 76, 50), Mode::Toon);
  for (int i = 0; i < 3; i++) { const float w = std::sin(c.time * (9.f + i) + i) * 0.08f; c.g.add(P_CONE, cf * Xf::T(w, 0.42f + i * 0.05f, 0) * Xf::S(0.45f - i * 0.12f, 0.75f - i * 0.16f + w, 0.45f - i * 0.12f), i == 0 ? C(255, 120, 40) : (i == 1 ? C(255, 190, 50) : C(255, 245, 160)), Mode::Toon, exOf(0, MAT_EMIT)); }
}

static void drawHole(DrawCtx& c, const Prop& p, int idx, bool bare) {
  if (p.kind == PropKind::Car || p.kind == PropKind::Shed) { drawUnderBig(c, p, idx, bare); return; }
  const bool sign = p.kind == PropKind::Sign, bush = p.kind == PropKind::Bush;
  const V3 o = p.pos; const bool lamp = p.kind == PropKind::Lamp; const float R = lamp ? 0.62f : (sign ? 0.36f : (bush ? 0.7f : 0.95f) * p.scale);
  c.g.add(P_DISC, Xf::T(o.x, 0.05f, o.z) * Xf::S(R * 2.5f, 1, R * 2.5f), kDirt2, Mode::Lit);
  c.g.add(P_DISC, Xf::T(o.x, 0.075f, o.z) * Xf::S(R * 1.6f, 1, R * 1.6f), kHole, Mode::Lit);
  for (int i = 0; i < 11; i++) {
    const float a = i * 0.571f + idx, r = R * (0.92f + 0.22f * h01(idx * 13 + i)), s = R * (0.28f + 0.26f * h01(idx * 7 + i));
    c.g.add(P_SPHERE, Xf::T(o.x + std::cos(a) * r, s * 0.2f, o.z + std::sin(a) * r) * Xf::S(s * 1.2f, s * 0.8f, s), lamp && i % 3 == 0 ? C(168, 164, 158) : (i % 2 ? kDirt : kDirt2), Mode::Toon);
  }
  if (bare) return;
  if (lamp) {
    Xf w = Xf::T(o.x, 0.f, o.z);
    for (int i = 0; i < 7; i++) {      // a cable that dances like a snake and spits sparks
      w = w * Xf::RZ(std::sin(c.time * 3.1f + i * 0.8f + idx) * 0.34f) * Xf::RX(std::cos(c.time * 2.3f + i * 0.7f) * 0.3f);
      c.g.add(P_CAPSULE, w * Xf::T(0, 0.12f, 0) * Xf::S(0.11f, 0.34f, 0.11f), i % 2 ? C(236, 80, 60) : C(60, 60, 72), Mode::Toon); w = w * Xf::T(0, 0.23f, 0);
    }
    c.g.add(P_SPHERE, Xf::T(w.t) * Xf::S(0.16f), C(240, 180, 70), Mode::Toon, exOf(0, MAT_METAL));
    const float z = std::sin(c.time * 4.7f + idx) + std::sin(c.time * 11.f); if (z > 0.6f) drawBillboard(c, w.t, 0.5f + 0.5f * h01((int)(c.time * 20.f)), C(255, 240, 140), Mode::Add, 0.95f, c.time * 12.f);
  } else if (!sign) {
    for (int i = 0; i < 4; i++) { const float a = i * 1.6f + idx; c.g.add(P_CAPSULE, Xf::T(o.x + std::cos(a) * R * 0.62f, 0.12f, o.z + std::sin(a) * R * 0.62f) * Xf::RY(-a) * Xf::RZ(0.9f) * Xf::S(0.1f, 0.55f, 0.1f), C(146, 104, 68), Mode::Toon); }
    const float ph = std::fmod(c.time * 0.16f + h01(idx), 1.f), up = smooth(sat((ph - 0.3f) * 12.f)) * (1.f - smooth(sat((ph - 0.78f) * 14.f)));
    if (up > 0.02f) {     // "excuse me, my ceiling is gone"
      const V3 to = c.cam - o; const Xf b = Xf::T(o.x, -0.75f + 0.85f * up, o.z) * Xf::RY(yawFromDir(to.x, to.z) + std::sin(c.time * 1.3f + idx) * 0.8f);
      c.g.add(P_CAPSULE, b * Xf::T(0, 0.2f, 0) * Xf::S(0.72f, 1.1f, 0.66f), C(96, 78, 84), Mode::Toon);
      c.g.add(P_SPHERE, b * Xf::T(0, 0.44f, 0.36f) * Xf::S(0.34f, 0.26f, 0.34f), C(214, 170, 150), Mode::Toon);
      c.g.add(P_SPHERE, b * Xf::T(0, 0.5f, 0.54f) * Xf::S(0.17f), C(255, 120, 140), Mode::Toon);
      for (int s = -1; s <= 1; s += 2) c.g.add(P_SPHERE, b * Xf::T(s * 0.34f, 0.12f, 0.34f) * Xf::S(0.24f, 0.14f, 0.26f), C(236, 170, 160), Mode::Toon);
      drawEyes(c.g, b * Xf::T(0, 0.66f, 0.25f), 0.13f, 0.14f, V2{0, 0.2f}, V2{0, 0.2f}, 0.f);
      c.g.add(P_DOME, b * Xf::T(0, 0.74f, -0.02f) * Xf::S(0.74f, 0.5f, 0.7f), C(255, 206, 50), Mode::Toon, exOf(0, MAT_GLOSS));    // hard hat
      c.g.add(P_CYL, b * Xf::T(0, 0.73f, 0.06f) * Xf::S(0.86f, 0.06f, 0.86f), C(255, 206, 50), Mode::Toon, exOf(0, MAT_GLOSS));
    }
  }
}

// the swallowed thing travels through the tummy: the side panels and the roof bulge out in its shape
static void drawLump(DrawCtx& c, const Game& g) {
  if (g.up.lump < 0) return;
  const Truck& T = g.tr; const float t = g.up.lumpT, in = smooth(t / 0.35f), out = 1.f - smooth((t - 2.2f) / 0.3f), k = in * out * (1.f + 0.12f * std::sin(t * 17.f));
  if (k < 0.02f) return;
  const Color col = mulc(kPaints[T.style.paint2 % PAINT_COUNT].c, 1.04f); const float z = lerpf(-2.6f, -1.1f, smooth(t / 1.2f)); const Mode md = Mode::Toon; const float ex = exOf(0, MAT_GLOSS);
  const Xf root = Xf::T(T.pos) * Xf::RY(T.yaw) * Xf::RZ(T.tilt);
  {     // on the roof, seen from behind: the whole back humps up
    const Xf f = root * Xf::T(0, 3.0f, z) * Xf::S(1, k, 1);
    if (upBig((UpKind)g.up.lump)) {
      const bool car = g.up.lump == (int)UpKind::Car; const float q = g.up.lump == (int)UpKind::House ? 1.f : 0.7f;
      if (car) { c.g.add(c.g.rbox(0.3f, 0.3f, 0.3f), f * Xf::T(0, 0.1f, 0) * Xf::S(1.9f, 0.9f, 3.3f), col, md, ex); c.g.add(c.g.rbox(0.3f, 0.3f, 0.3f), f * Xf::T(0, 0.65f, -0.2f) * Xf::S(1.6f, 0.8f, 1.7f), col, md, ex); }
      else { c.g.add(c.g.rbox(0.1f, 0.1f, 0.1f), f * Xf::T(0, 0.3f * q, 0) * Xf::S(2.5f * q, 1.6f * q, 2.6f * q), col, md, ex); c.g.add(P_PRISM, f * Xf::T(0, 1.65f * q, 0) * Xf::S(2.9f * q, 1.3f * q, 2.8f * q), col, md, ex); if (q == 1.f) c.g.add(P_BOX, f * Xf::T(0.75f, 1.9f, 0.2f) * Xf::S(0.45f, 1.1f, 0.45f), col, md, ex); }
    }
    else if (leafy((UpKind)g.up.lump)) { c.g.add(P_SPHERE, f * Xf::S(2.2f, 1.5f, 2.3f), col, md, ex); for (int i = -1; i <= 1; i += 2) c.g.add(P_SPHERE, f * Xf::T(i * 0.7f, -0.05f, 0.3f) * Xf::S(1.4f, 1.1f, 1.6f), col, md, ex); }
    else { c.g.add(P_CAPSULE, f * Xf::T(0, 0.05f, 0) * Xf::RZ(1.2f) * Xf::S(0.55f, 2.5f, 0.6f), col, md, ex); c.g.add(P_SPHERE, f * Xf::T(-0.75f, 0.55f, 0) * Xf::S(0.8f, 0.7f, 0.8f), col, md, ex); }
  }
  for (int s = -1; s <= 1; s += 2) {
    const Xf f = root * Xf::T(s * 1.24f, 1.1f, z) * Xf::S(k, 1, 1);        // y up the panel, z along the truck
    if (upBig((UpKind)g.up.lump)) {
      if (g.up.lump == (int)UpKind::Car) { c.g.add(c.g.rbox(0.3f, 0.3f, 0.3f), f * Xf::T(0, 0.75f, 0) * Xf::S(0.7f, 0.75f, 3.0f), col, md, ex); for (int i = -1; i <= 1; i += 2) c.g.add(P_SPHERE, f * Xf::T(0.05f * s, 0.35f, i * 0.9f) * Xf::S(0.85f, 0.75f, 0.75f), col, md, ex); }
      else { c.g.add(c.g.rbox(0.1f, 0.1f, 0.1f), f * Xf::T(0, 0.7f, 0) * Xf::S(0.7f, 1.3f, 2.1f), col, md, ex); c.g.add(P_PRISM, f * Xf::T(0, 1.75f, 0) * Xf::RY(PI_F * 0.5f) * Xf::S(2.6f, 0.95f, 0.7f), col, md, ex); for (int i = -1; i <= 1; i += 2) c.g.add(c.g.rbox(0.1f, 0.1f, 0.1f), f * Xf::T(s * 0.3f, 0.85f, i * 0.55f) * Xf::S(0.25f, 0.45f, 0.45f), mulc(col, 1.08f), md, ex); }
    } else if (leafy((UpKind)g.up.lump)) {      // trunk and crown
      c.g.add(P_CAPSULE, f * Xf::T(0, 0.35f, 0) * Xf::S(0.5f, 1.0f, 0.42f), col, md, ex);
      if (g.up.lump == (int)UpKind::Pine) for (int i = 0; i < 3; i++) c.g.add(P_SPHERE, f * Xf::T(0, 0.75f + i * 0.5f, 0) * Xf::S(0.95f - i * 0.2f, 0.6f, 1.9f - i * 0.5f), col, md, ex);
      else { c.g.add(P_SPHERE, f * Xf::T(0, 1.35f, 0) * Xf::S(1.1f, 1.25f, 1.5f), col, md, ex); for (int i = -1; i <= 1; i += 2) c.g.add(P_SPHERE, f * Xf::T(0, 1.1f, i * 0.62f) * Xf::S(0.9f, 0.9f, 1.0f), col, md, ex); }
    } else {                             // pole, arm and head
      const Xf q = f * Xf::RX(0.5f);
      c.g.add(P_CAPSULE, q * Xf::T(0, 0.75f, 0) * Xf::S(0.5f, 2.4f, 0.3f), col, md, ex);
      c.g.add(P_CAPSULE, q * Xf::T(0, 1.8f, 0.35f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.45f, 1.1f, 0.28f), col, md, ex);
      c.g.add(P_SPHERE, q * Xf::T(0, 1.62f, 0.85f) * Xf::S(0.62f, 0.5f, 0.55f), col, md, ex);
      drawBillboard(c, q.apply(V3{s * 0.35f, 1.62f, 0.85f}), 1.5f, C(255, 230, 130), Mode::Add, 0.55f * k * (0.6f + 0.4f * std::sin(t * 29.f)));   // still on
    }
  }
}

static void drawBit(DrawCtx& c, const UpBit& b) {
  const float hop = b.rest ? std::max(0.f, 1.f - b.t * 2.f) * 0.15f : 0.f;
  const Xf f = Xf::T(b.pos.x, b.pos.y + hop, b.pos.z) * Xf::RY(b.yaw) * Xf::RX(b.ang);
  c.g.add(P_DISC, Xf::T(b.pos.x, 0.05f, b.pos.z) * Xf::S(1.1f, 1, 1.1f), C(0, 0, 0), Mode::Shadow, 0.4f);
  if (b.k == UpBitKind::Cone) { c.g.add(P_CONE, f * Xf::T(0, 0.45f, 0) * Xf::S(0.6f, 0.95f, 0.6f), C(255, 120, 30), Mode::Toon); c.g.add(P_CYL, f * Xf::T(0, 0.4f, 0) * Xf::S(0.42f, 0.15f, 0.42f), C(250, 250, 250), Mode::Toon); c.g.add(c.g.rbox(0.1f, 0.1f, 0.1f), f * Xf::T(0, 0.04f, 0) * Xf::S(0.8f, 0.09f, 0.8f), C(255, 120, 30), Mode::Toon); }
  else if (b.k == UpBitKind::Tyre) { const Xf q = f * (b.rest ? Xf::T(0, 0.17f, 0) : Xf::T(0, 0.45f, 0) * Xf::RZ(PI_F * 0.5f)); c.g.add(P_CYL, q * Xf::S(0.95f, 0.34f, 0.95f), C(34, 34, 40), Mode::Toon, exOf(0, MAT_TYRE)); c.g.add(P_CYL, q * Xf::S(0.52f, 0.37f, 0.52f), C(205, 208, 218), Mode::Toon, exOf(0, MAT_METAL)); }
  else if (b.k == UpBitKind::Wheel) { const Xf q = f * Xf::T(0, 0.1f, 0); c.g.add(P_TORUS, q * Xf::S(0.95f, 0.5f, 0.95f), C(40, 40, 48), Mode::Toon); for (int i = 0; i < 3; i++) c.g.add(P_BOX, q * Xf::RY(i * 2.094f) * Xf::T(0.2f, 0, 0) * Xf::S(0.4f, 0.06f, 0.12f), C(60, 60, 70), Mode::Toon); c.g.add(P_SPHERE, q * Xf::S(0.26f, 0.14f, 0.26f), C(220, 60, 60), Mode::Toon); }
  else if (b.k == UpBitKind::Rake) { const Xf q = f * Xf::T(0, 0.08f, 0); c.g.add(P_CAPSULE, q * Xf::RX(PI_F * 0.5f) * Xf::S(0.1f, 2.0f, 0.1f), C(180, 130, 78), Mode::Toon, exOf(0, MAT_WOOD)); c.g.add(P_BOX, q * Xf::T(0, 0, 1.0f) * Xf::S(0.8f, 0.08f, 0.08f), C(210, 60, 50), Mode::Toon); for (int i = 0; i < 6; i++) c.g.add(P_BOX, q * Xf::T(-0.36f + i * 0.145f, -0.02f, 1.12f) * Xf::S(0.04f, 0.05f, 0.24f), C(210, 60, 50), Mode::Toon); }
  else if (b.k == UpBitKind::Door) { const Xf q = f * (b.rest ? Xf::T(0, 0.1f, 0) * Xf::RX(PI_F * 0.5f) : Xf::T(0, 0.4f, 0)); c.g.add(c.g.rbox(0.05f, 0.05f, 0.05f), q * Xf::S(1.1f, 2.0f, 0.14f), C(230, 70, 80), Mode::Toon, exOf(0, MAT_WOOD)); for (int i = 0; i < 4; i++) c.g.add(P_BOX, q * Xf::T(i % 2 ? 0.24f : -0.24f, i / 2 ? 0.45f : -0.45f, 0) * Xf::S(0.34f, 0.68f, 0.19f), C(190, 50, 62), Mode::Toon); c.g.add(P_SPHERE, q * Xf::T(0.4f, 0, 0) * Xf::S(0.14f, 0.14f, 0.36f), C(240, 200, 70), Mode::Toon); }
  else if (b.k == UpBitKind::Tile) { for (int i = 0; i < 3; i++) c.g.add(c.g.rbox(0.2f, 0.2f, 0.2f), f * Xf::T(-0.3f + i * 0.3f, 0.08f + i * 0.06f, 0.1f * i) * Xf::RY(i * 0.5f) * Xf::S(0.6f, 0.1f, 0.8f), C(200 - i * 12, 80, 62), Mode::Toon, exOf(0, MAT_ROOF)); }
  else if (b.k == UpBitKind::Nest) { drawNest(c, f); drawBird(c, f * Xf::T(0, 0.15f, 0), (int)(b.yaw * 10.f), true); }
  else {
    const Xf q = f * Xf::T(0, 0.26f, 0) * Xf::RZ(1.1f);
    c.g.add(P_SPHERE, q * Xf::T(0, 0.2f, 0) * Xf::S(0.62f, 0.7f, 0.62f), C(255, 240, 170), Mode::Toon, exOf(0, MAT_EMIT));
    c.g.add(P_CYL, q * Xf::T(0, -0.2f, 0) * Xf::S(0.32f, 0.3f, 0.32f), C(190, 192, 200), Mode::Toon, exOf(0, MAT_METAL));
    drawBillboard(c, q.apply(V3{0, 0.2f, 0}), 2.2f, C(255, 230, 140), Mode::Add, 0.4f + 0.15f * std::sin(c.time * 23.f));
  }
}

// ---------------------------------------------------------------------------------------------------------------- garden shed, street signs
void drawShed(DrawCtx& c, const Prop& p) {
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw); Gfx& g = c.g; const Color w = p.col, roof = mulc(p.col, 0.62f);
  g.add(P_BOX, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(3.1f, 0.01f, 2.7f), C(0, 0, 0), Mode::Shadow, 0.45f);
  g.add(g.rbox(0.03f, 0.03f, 0.03f), b * Xf::T(0, 1.0f, 0) * Xf::S(2.6f, 2.0f, 2.2f), w, Mode::Toon, exOf(0, MAT_SIDING));
  g.add(P_PRISM, b * Xf::T(0, 2.35f, 0) * Xf::S(2.6f, 0.75f, 2.15f), w, Mode::Toon, exOf(0, MAT_SIDING));
  for (int s = -1; s <= 1; s += 2) g.add(g.rbox(0.05f, 0.2f, 0.05f), b * Xf::T(s * 0.75f, 2.42f, 0) * Xf::RZ(-s * 0.52f) * Xf::S(1.85f, 0.12f, 2.6f), roof, Mode::Toon, exOf(0, MAT_ROOF));
  g.add(g.rbox(0.05f, 0.05f, 0.1f), b * Xf::T(-0.35f, 0.92f, 1.12f) * Xf::S(1.0f, 1.65f, 0.08f), mulc(w, 1.25f), Mode::Toon, exOf(0, MAT_WOOD));
  for (int i = -1; i <= 1; i += 2) g.add(P_BOX, b * Xf::T(-0.35f, 0.92f, 1.17f) * Xf::RZ(i * 1.02f) * Xf::S(1.7f, 0.09f, 0.03f), mulc(w, 0.7f), Mode::Toon);
  g.add(P_SPHERE, b * Xf::T(0.03f, 0.95f, 1.19f) * Xf::S(0.1f), C(240, 200, 70), Mode::Toon);
  // a heart cut out of the wall and a flower pot
  for (int s = -1; s <= 1; s += 2) g.add(P_SPHERE, b * Xf::T(0.75f + s * 0.085f, 1.46f, 1.1f) * Xf::S(0.22f, 0.22f, 0.06f), C(60, 40, 44), Mode::Toon);
  g.add(P_CONE, b * Xf::T(0.75f, 1.31f, 1.1f) * Xf::RX(PI_F) * Xf::S(0.36f, 0.3f, 0.07f), C(60, 40, 44), Mode::Toon);
  g.add(P_CYL, b * Xf::T(0.85f, 0.2f, 1.35f) * Xf::S(0.4f, 0.4f, 0.4f), C(206, 108, 70), Mode::Toon); g.add(P_SPHERE, b * Xf::T(0.85f, 0.52f, 1.35f) * Xf::S(0.46f), C(255, 110, 160), Mode::Toon);
}
// variants 1..4: stop, duck crossing, 30, no parking (pictures, nothing to read)
bool drawStreetSign(DrawCtx& c, const Prop& p) {
  if (p.variant < 1) return false;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw); Gfx& g = c.g; const Color white = C(250, 250, 250), red = C(225, 50, 50);
  g.add(P_CYL, b * Xf::T(0, 1.15f, 0) * Xf::S(0.1f, 2.3f, 0.1f), C(160, 162, 172), Mode::Toon, exOf(0, MAT_METAL));
  const Xf f = b * Xf::T(0, 2.45f, 0.07f), d = f * Xf::RX(PI_F * 0.5f); auto disc = [&](float s, float z, Color col) { g.add(P_CYL, f * Xf::T(0, 0, z) * Xf::RX(PI_F * 0.5f) * Xf::S(s, 0.05f, s), col, Mode::Toon, exOf(0, MAT_GLOSS)); }; (void)d;
  if (p.variant == 1) { for (int k = 0; k < 2; k++) g.add(g.rbox(0.1f, 0.1f, 0.2f), f * Xf::RZ(k * PI_F * 0.25f) * Xf::S(0.92f, 0.92f, 0.06f), white, Mode::Toon); for (int k = 0; k < 2; k++) g.add(g.rbox(0.1f, 0.1f, 0.2f), f * Xf::T(0, 0, 0.03f) * Xf::RZ(k * PI_F * 0.25f) * Xf::S(0.8f, 0.8f, 0.06f), red, Mode::Toon);
    g.add(P_CAPSULE, f * Xf::T(0, -0.08f, 0.07f) * Xf::S(0.36f, 0.4f, 0.06f), white, Mode::Toon); for (int i = 0; i < 4; i++) g.add(P_CAPSULE, f * Xf::T(-0.13f + i * 0.087f, 0.17f, 0.07f) * Xf::S(0.085f, 0.36f, 0.06f), white, Mode::Toon); }   // a hand
  else if (p.variant == 2) { g.add(g.rbox(0.1f, 0.1f, 0.2f), f * Xf::RZ(PI_F * 0.25f) * Xf::S(0.95f, 0.95f, 0.06f), C(255, 205, 40), Mode::Toon); g.add(P_SPHERE, f * Xf::T(-0.04f, -0.1f, 0.05f) * Xf::S(0.5f, 0.3f, 0.06f), C(30, 30, 36), Mode::Toon); g.add(P_SPHERE, f * Xf::T(0.16f, 0.12f, 0.05f) * Xf::S(0.24f, 0.24f, 0.06f), C(30, 30, 36), Mode::Toon); g.add(P_CONE, f * Xf::T(0.33f, 0.1f, 0.05f) * Xf::RZ(-PI_F * 0.5f) * Xf::S(0.1f, 0.16f, 0.05f), C(30, 30, 36), Mode::Toon); }
  else if (p.variant == 3) { disc(1.0f, 0, red); disc(0.76f, 0.02f, white); g.add(P_SPHERE, f * Xf::T(0, -0.03f, 0.06f) * Xf::S(0.46f, 0.3f, 0.05f), C(96, 150, 80), Mode::Toon); g.add(P_SPHERE, f * Xf::T(0.27f, 0, 0.06f) * Xf::S(0.16f, 0.14f, 0.05f), C(150, 190, 110), Mode::Toon); for (int i = -1; i <= 1; i += 2) g.add(P_SPHERE, f * Xf::T(i * 0.14f, -0.18f, 0.06f) * Xf::S(0.12f, 0.1f, 0.05f), C(150, 190, 110), Mode::Toon); }   // as slow as a tortoise
  else { disc(1.0f, 0, red); disc(0.78f, 0.02f, C(60, 110, 220)); g.add(P_BOX, f * Xf::T(0, 0, 0.05f) * Xf::RZ(0.78f) * Xf::S(0.85f, 0.12f, 0.04f), red, Mode::Toon); }
  return true;
}

void drawUprooted(DrawCtx& c, const Game& g, const Mood& m) {
  if (!g.up.used()) return;
  for (const UpThing& u : g.up.things) if (u.st != UpSt::Done && distXZ(u.pos, c.cam) < 85.f) drawThing(c, g, u, m);
  for (int i = 0; i < (int)g.world.props.size(); i++) if (g.world.props[i].gone == 2 && distXZ(g.world.props[i].pos, c.cam) < 70.f) drawHole(c, g.world.props[i], i, g.sec.sceneOf(i) >= 0);
  for (int i = 0; i < (int)g.world.lots.size(); i++) if (g.world.lots[i].gone == 2 && distXZ(g.world.lots[i].center, c.cam) < 100.f) drawFoundations(c, g, g.world.lots[i], i, m);
  for (const UpThing& u : g.up.things) if (u.st == UpSt::Strain && u.k == UpKind::House) {       // the garden while the house is being pulled
    const Lot& l = g.world.lots[u.idx - UP_LOT]; c.g.pre = Gfx::Pre{}; c.g.pre.on = true; c.g.pre.keep = [&l](V3 p) { return !ofHouse(l, p); }; drawHouse(c, l, u.idx - UP_LOT, m); c.g.pre.on = false; c.g.pre.keep = nullptr;
  }
  for (const UpTent& t : g.up.tents) if (distXZ(t.pos, c.cam) < 90.f) drawTent(c, t);
  for (const UpBit& b : g.up.bits) if (distXZ(b.pos, c.cam) < 60.f) drawBit(c, b);
  drawLump(c, g);
}

}  // namespace cc
