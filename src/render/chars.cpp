#include "render/chars.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <map>
#include <thread>

namespace cc {

static float smin(float a, float b, float k) { float h = std::max(k - std::fabs(a - b), 0.f) / k; return std::min(a, b) - h * h * k * 0.25f; }
static float ell(V3 p, V3 c, V3 r) {
  V3 q{(p.x - c.x) / r.x, (p.y - c.y) / r.y, (p.z - c.z) / r.z};
  float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
  return (l - 1.f) * std::min(r.x, std::min(r.y, r.z));
}
static float capsuleSdf(V3 p, V3 a, V3 b, float r0, float r1) {
  V3 pa{p.x - a.x, p.y - a.y, p.z - a.z}, ba{b.x - a.x, b.y - a.y, b.z - a.z};
  float h = clampf((pa.x * ba.x + pa.y * ba.y + pa.z * ba.z) / (ba.x * ba.x + ba.y * ba.y + ba.z * ba.z), 0.f, 1.f);
  V3 d{pa.x - ba.x * h, pa.y - ba.y * h, pa.z - ba.z * h};
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) - lerpf(r0, r1, h);
}

Color mul(Color c, float f) { return Color{(unsigned char)clampf(c.r * f, 0, 255), (unsigned char)clampf(c.g * f, 0, 255), (unsigned char)clampf(c.b * f, 0, 255), c.a}; }
static Color mixc(Color a, Color b, float t) { return Color{(unsigned char)lerpf(a.r, b.r, t), (unsigned char)lerpf(a.g, b.g, t), (unsigned char)lerpf(a.b, b.b, t), 255}; }

// ---------------------------------------------------------------- looks
Look lookForCrew(int ch, int ci) {
  const CharDef& d = charDef(ch);
  Look l;
  l.height = d.height; l.girth = d.girth; l.head = d.headSize; l.belly = d.belly;
  l.body = d.skin; l.hair = d.hair; l.hairCol = d.hairCol; l.mismatch = d.eyesMismatch;
  l.key = ch + 1;
  l.vest = Color{255, 150, 20, 255};
  Color shirt = kPaints[ci % PAINT_COUNT].c;
  l.capCol = shirt; l.gloves = mul(shirt, 0.9f);
  l.pants = Color{(unsigned char)(shirt.r * 0.3f + 20), (unsigned char)(shirt.g * 0.3f + 25), (unsigned char)(shirt.b * 0.3f + 45), 255};
  l.boots = Color{70, 52, 38, 255};
  l.stripe = Color{235, 245, 250, 255};
  l.eyeScale = 1.f;
  if (ch == 0) { l.body = Color{235, 70, 60, 255}; l.vest = Color{255, 205, 30, 255}; }                // Barb: tomato red
  if (ch == 1) { l.body = Color{110, 205, 85, 255}; l.vest = Color{255, 140, 25, 255}; l.eyeScale = 1.1f; }   // Pete: slime green noodle
  if (ch == 2) { l.eyeScale = 1.12f; l.body = Color{245, 205, 170, 255}; l.vest = Color{255, 120, 160, 255}; l.wearsCap = false; l.stripe = Color{255, 255, 255, 255}; }
  if (ch == 3) { l.eyeScale = 1.2f; l.body = Color{175, 180, 195, 255}; l.vest = Color{130, 140, 155, 255}; l.armor = true; l.stripe = Color{210, 215, 225, 255}; l.wearsCap = false; }
  if (ch == 4) { l.body = Color{150, 150, 165, 255}; l.vest = Color{255, 235, 40, 255}; l.raccoon = true; l.eyeScale = 1.15f; l.wearsCap = false; }
  if (ch == 5) { l.body = Color{125, 85, 60, 255}; l.vest = Color{190, 70, 230, 255}; l.stripe = Color{255, 245, 140, 255}; l.wearsCap = true; }
  l.key = 100 + ch * 10 + 0;
  return l;
}

Look lookForResident(ResKind k, int v) {
  Look l; l.vestOn = false; l.wearsCap = false; l.armor = false;
  static const Color skins[] = {{250, 215, 180, 255}, {230, 175, 130, 255}, {160, 110, 80, 255}, {245, 200, 150, 255}, {120, 200, 235, 255}, {240, 180, 200, 255}};
  l.body = skins[(v + (int)k) % 6];
  l.eyeScale = 1.05f;
  switch (k) {
    case ResKind::Bathrobe: l.height = 1.1f; l.girth = 1.15f; l.robe = true; l.robeCol = Color{250, 250, 245, 255}; l.hair = HairKind::Tuft; l.hairCol = Color{90, 60, 40, 255}; l.pants = l.body; l.boots = Color{210, 90, 150, 255}; break;
    case ResKind::GnomeFan: l.height = 0.85f; l.girth = 1.1f; l.hair = HairKind::Curly; l.hairCol = Color{225, 225, 235, 255}; l.robe = true; l.robeCol = Color{150, 90, 200, 255}; break;
    case ResKind::PoolSleeper: l.height = 1.0f; l.girth = 1.3f; l.hair = HairKind::None; l.swim = true; l.pants = Color{255, 120, 60, 255}; break;
    case ResKind::Yoga: l.height = 1.1f; l.girth = 0.8f; l.hair = HairKind::Bun; l.hairCol = Color{40, 30, 50, 255}; l.pants = Color{150, 70, 220, 255}; l.robe = true; l.robeCol = Color{255, 90, 160, 255}; break;
    case ResKind::Griller: l.height = 1.0f; l.girth = 1.4f; l.hair = HairKind::None; l.robe = true; l.robeCol = Color{250, 250, 250, 255}; l.capCol = Color{250, 250, 250, 255}; l.wearsCap = true; break;
    case ResKind::Kite: l.height = 0.6f; l.girth = 0.9f; l.head = 1.25f; l.hair = HairKind::Spiky; l.hairCol = Color{255, 170, 40, 255}; l.pants = Color{60, 110, 200, 255}; l.robe = true; l.robeCol = Color{255, 220, 40, 255}; break;
    case ResKind::Binocular: l.height = 1.2f; l.girth = 0.85f; l.hair = HairKind::None; l.wearsCap = true; l.capCol = Color{60, 110, 70, 255}; l.robe = true; l.robeCol = Color{120, 140, 80, 255}; break;
    case ResKind::Grandma: l.height = 0.8f; l.girth = 1.0f; l.hair = HairKind::Curly; l.hairCol = Color{235, 230, 245, 255}; l.robe = true; l.robeCol = Color{255, 150, 190, 255}; l.head = 1.1f; break;
    default: break;
  }
  l.key = 1000 + (int)k * 10 + (v % 10);
  return l;
}

// ---------------------------------------------------------------- meshes
static Mb limbMesh(float len, float r0, float r1, int seg = 14) {
  Mb b;
  struct P { float y, r; };
  std::vector<P> prof;
  int cap = 6;
  for (int i = 0; i <= cap; i++) { float a = (float)i / cap * PI_F * 0.5f; prof.push_back({std::sin(a) * r0, std::cos(a) * r0}); }          // top cap: y=+r0 .. 0
  for (int i = 0; i <= cap; i++) { float a = (float)i / cap * PI_F * 0.5f; prof.push_back({-len - std::sin(a) * 0.f, 0}); }
  prof.clear();
  for (int i = 0; i <= cap; i++) { float a = (float)i / cap * PI_F * 0.5f; prof.push_back({std::sin(a) * r0, std::cos(a) * r0}); }
  // body: rings from y=0 to y=-len
  prof.push_back({0.f, r0});   // duplicate, ok
  for (int i = 1; i < 3; i++) { float t = (float)i / 3; prof.push_back({-len * t, lerpf(r0, r1, t) * (1.f + 0.04f * std::sin(t * PI_F))}); }
  for (int i = 0; i <= cap; i++) { float a = (float)i / cap * PI_F * 0.5f; prof.push_back({-len - std::sin(a) * r1, std::cos(a) * r1}); }
  int rings = (int)prof.size();
  for (int i = 0; i < rings; i++) {
    for (int j = 0; j <= seg; j++) {
      float ph = (float)j / seg * TAU_F, c = std::cos(ph), s = std::sin(ph);
      V3 p{c * prof[i].r, prof[i].y, s * prof[i].r};
      V3 ctr{0, clampf(prof[i].y, -len, 0.f), 0};
      V3 n{p.x - ctr.x, p.y - ctr.y, p.z - ctr.z};
      float l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
      if (l < 1e-5f) n = V3{0, prof[i].y >= 0 ? 1.f : -1.f, 0}; else n = V3{n.x / l, n.y / l, n.z / l};
      b.vert(p, n, n, (float)j / seg, (float)i / rings);
    }
  }
  for (int i = 0; i + 1 < rings; i++) for (int j = 0; j < seg; j++) {
    int a = i * (seg + 1) + j, c = a + seg + 1;
    b.tri(a, a + 1, c); b.tri(a + 1, c + 1, c);
  }
  return b;
}

static Mb handMesh(float s) {   // chunky mitten: palm + 4 finger lobes + thumb, pointing down -y from the wrist
  auto f = [s](V3 p) {
    float palm = ell(p, {0, -0.07f * s, 0}, {0.075f * s, 0.075f * s, 0.045f * s});
    float d = palm;
    for (int i = 0; i < 4; i++) {
      float x = (-1.5f + i) * 0.034f * s;
      float len = (i == 0 || i == 3 ? 0.07f : 0.09f) * s;
      d = smin(d, capsuleSdf(p, {x, -0.1f * s, 0}, {x, -0.1f * s - len, 0.002f * s}, 0.0185f * s, 0.017f * s), 0.03f * s);
    }
    d = smin(d, capsuleSdf(p, {0.065f * s, -0.07f * s, 0.0f}, {0.115f * s, -0.12f * s, 0.01f * s}, 0.025f * s, 0.02f * s), 0.03f * s);
    return d;
  };
  return sdfMesh(f, {-0.16f * s, -0.28f * s, -0.09f * s}, {0.19f * s, 0.05f * s, 0.09f * s}, 0.0085f * s, 0.03f * s, 3);
}

static Mb bootMesh(float s) {
  auto f = [s](V3 p) {
    float sole = ell(p, {0, 0.05f * s, 0.03f * s}, {0.075f * s, 0.06f * s, 0.12f * s});
    float toe = ell(p, {0, 0.045f * s, 0.085f * s}, {0.07f * s, 0.05f * s, 0.07f * s});
    float ank = ell(p, {0, 0.1f * s, -0.01f * s}, {0.065f * s, 0.09f * s, 0.07f * s});
    return smin(smin(sole, toe, 0.04f * s), ank, 0.05f * s);
  };
  return sdfMesh(f, {-0.12f * s, -0.01f * s, -0.12f * s}, {0.12f * s, 0.2f * s, 0.22f * s}, 0.01f * s, 0.03f * s, 3);
}

struct BodyDims {
  float H, g, hs, bl;
  V3 belly, chest, head, headR;
  float k;
};
static BodyDims dims(const Look& l) {
  BodyDims d; d.H = l.height; d.g = l.girth; d.hs = l.head; d.bl = l.belly;
  d.belly = {0, 0.62f * d.H, 0.0f};
  d.chest = {0, 0.9f * d.H, 0};
  d.head = {0, 1.17f * d.H, 0.0f};
  d.headR = {0.2f * d.hs, 0.26f * d.hs, 0.205f * d.hs};
  d.k = 0.14f;
  return d;
}
static float bodySdf(const BodyDims& d, V3 p) {
  float belly = ell(p, d.belly, {0.26f * d.g * (0.9f + 0.1f * d.bl), 0.27f * d.H * d.bl, 0.24f * d.g * (0.9f + 0.1f * d.bl)});
  float chest = ell(p, d.chest, {0.19f * d.g * 0.92f, 0.2f * d.H, 0.17f * d.g * 0.9f});
  float head = ell(p, d.head, d.headR);
  float b = smin(belly, chest, 0.2f);
  return smin(b, head, d.k);
}

// The shape of a body takes some 15 ms to work out, so it is done on all cores while the game loads (prepareRigs); only looks nobody
// announced are made on the spot. Characters with the same measurements share one set of meshes, whatever their colours.
using RigKey = std::array<float, 5>;
static RigKey rigKey(const Look& l) { return {l.height, l.girth, l.head, l.belly, l.robe ? 1.f : 0.f}; }
static std::map<RigKey, Rig>& rigs() { static std::map<RigKey, Rig> cache; return cache; }
struct RigParts { Rig r; Mb body, vest, stripe, robe, robeHem, thigh, shin; };

static RigParts shapeRig(const Look& l) {
  RigParts m; Rig& r = m.r; BodyDims d = dims(l);
  r.H = l.height; r.g = l.girth; r.hs = l.head;
  r.hipY = 0.44f * l.height; r.shoulderY = 0.9f * l.height; r.shoulderX = 0.14f * l.girth + 0.075f; r.hipX = 0.075f * l.girth + 0.035f;
  r.headY = d.head.y; r.headRx = d.headR.x; r.headRy = d.headR.y;
  for (int i = 0; i < 5; i++) {   // the head is blended into the chest, so find the true surface at the mouth by marching the body sdf
    float x = (i - 2) * 0.5f * 0.075f * l.head, y = d.head.y - 0.1f * l.head, z = 0.5f;
    while (z > 0.05f && bodySdf(d, {x, y, z}) > 0.f) z -= 0.002f;
    r.mouthZ[i] = z;
  }
  float hi = (d.head.y + d.headR.y) + 0.05f;
  float wx = 0.34f * l.girth + 0.08f;
  m.body = sdfMesh([d](V3 p) { return bodySdf(d, p); }, {-wx, 0.2f * l.height, -wx}, {wx, hi, wx}, 0.016f, 0.09f, 3);
  // vest = inflated torso slice
  float yLo = 0.56f * l.height, yHi = 0.93f * l.height;
  m.vest = sdfMesh([d, yLo, yHi](V3 p) { float b = bodySdf(d, p) - 0.02f; return std::max(b, std::max(yLo - p.y, p.y - yHi)); }, {-wx - 0.04f, yLo - 0.04f, -wx - 0.04f}, {wx + 0.04f, yHi + 0.04f, wx + 0.04f}, 0.016f, 0.05f, 3);
  float s0 = 0.64f * l.height, s1 = 0.675f * l.height, t0 = 0.8f * l.height, t1 = 0.835f * l.height;
  m.stripe = sdfMesh([d, s0, s1, t0, t1](V3 p) { float b = bodySdf(d, p) - 0.028f; float band = std::min(std::max(s0 - p.y, p.y - s1), std::max(t0 - p.y, p.y - t1)); return std::max(b, band); },
                               {-wx - 0.05f, s0 - 0.04f, -wx - 0.05f}, {wx + 0.05f, t1 + 0.04f, wx + 0.05f}, 0.012f, 0.0f, 2);
  if (l.robe) {   // bathrobe / smock: the belly inflated, flaring toward the hem; plus a contrasting hem band and a collar
    float y0 = 0.3f * l.height, y1 = 0.97f * l.height;
    auto robeF = [d, y0, y1](V3 p) { float t = clampf((p.y - y0) / (y1 - y0), 0.f, 1.f); float flare = 0.085f * (1.f - t) * (1.f - t) + 0.03f; float b = bodySdf(d, p) - flare; return std::max(b, std::max(y0 - p.y, p.y - y1)); };
    m.robe = sdfMesh(robeF, {-wx - 0.12f, y0 - 0.03f, -wx - 0.12f}, {wx + 0.12f, y1 + 0.03f, wx + 0.12f}, 0.016f, 0.06f, 3);
    m.robeHem = sdfMesh([robeF, y0](V3 p) { return std::max(robeF(p), p.y - (y0 + 0.055f)); }, {-wx - 0.12f, y0 - 0.03f, -wx - 0.12f}, {wx + 0.12f, y0 + 0.09f, wx + 0.12f}, 0.014f, 0.f, 2);
  }
  r.L1 = r.L2 = 0.17f * l.height; r.A1 = 0.19f; r.A2 = 0.18f;
  float lr = 0.07f * (0.85f + 0.15f * l.girth);
  m.thigh = limbMesh(r.L1, lr, lr * 0.92f);
  m.shin = limbMesh(r.L2, lr * 0.92f, lr * 0.8f);
  return m;
}

static const Rig& finishRig(Gfx& g, const Look& l, RigParts& m) {   // the part that needs the graphics card
  static const std::array<int, 5> same = {g.addMesh(handMesh(1.f)), g.addMesh(bootMesh(1.f)), g.addMesh(limbMesh(0.19f, 0.058f, 0.05f)),
                                          g.addMesh(limbMesh(0.18f, 0.05f, 0.046f)), g.addMesh(limbMesh(0.2f, 0.07f, 0.05f))};   // hands, boots, arms and tails are the same for all
  Rig& r = m.r; r.hand = same[0]; r.boot = same[1]; r.upper = same[2]; r.lower = same[3]; r.tail = same[4];
  r.body = g.addMesh(m.body); r.vest = g.addMesh(m.vest); r.stripe = g.addMesh(m.stripe); r.thigh = g.addMesh(m.thigh); r.shin = g.addMesh(m.shin);
  if (l.robe) { r.robe = g.addMesh(m.robe); r.robeHem = g.addMesh(m.robeHem); }
  r.ok = true;
  return rigs()[rigKey(l)] = r;
}

const Rig& rigFor(Gfx& g, const Look& l) {
  if (auto it = rigs().find(rigKey(l)); it != rigs().end()) return it->second;
  RigParts m = shapeRig(l);
  return finishRig(g, l, m);
}

void prepareRigs(Gfx& g, const std::vector<Look>& all) {
  std::vector<Look> todo; for (const Look& l : all) if (!rigs().count(rigKey(l)) && std::none_of(todo.begin(), todo.end(), [&](const Look& o) { return rigKey(o) == rigKey(l); })) todo.push_back(l);
  std::vector<RigParts> made(todo.size()); std::atomic<size_t> at{0}; std::vector<std::thread> pool;
  for (int k = 0; k < 8; k++) pool.emplace_back([&] { for (size_t i; (i = at++) < todo.size();) made[i] = shapeRig(todo[i]); });
  for (std::thread& t : pool) t.join();
  for (size_t i = 0; i < todo.size(); i++) { finishRig(g, todo[i], made[i]); made[i] = RigParts{}; }
}

// ---------------------------------------------------------------- animation
void updateAnim(CharAnim& a, const Pose& p, V3 wp, float dt, const Rig& rig) {
  dt = std::min(dt, 0.05f);
  if (!a.init) { a.lastPos = wp; a.init = true; a.blinkNext = 1.5f + (std::fabs(wp.x * 7.3f) - std::floor(std::fabs(wp.x * 7.3f))) * 3.f; }
  V3 vel = (wp - a.lastPos) * (1.f / std::max(dt, 0.0001f));
  V3 acc = (vel - a.lastVel) * (1.f / std::max(dt, 0.0001f));
  a.lastPos = wp; a.lastVel = vel;
  // rotate acceleration into body space
  V3 loc = rotY(acc, -std::atan2(p.root.z.x, p.root.z.z));
  float lim = 40.f;
  loc.x = clampf(loc.x, -lim, lim); loc.z = clampf(loc.z, -lim, lim); loc.y = clampf(loc.y, -lim, lim);
  auto spring = [&](float& x, float& v, float target, float k, float c, float f) { v += ((target - x) * k - v * c + f) * dt; x += v * dt; };
  // pupils: lag behind body acceleration (inertia) and aim at the look target
  V2 tgtL{0, 0}, tgtR{0, 0};
  if (p.hasLook) {
    V3 d = toLocal(p.lookWorld, p.root.t, std::atan2(p.root.z.x, p.root.z.z));
    float l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) + 1e-4f;
    tgtL = tgtR = V2{clampf(d.x / l * 1.4f, -1.f, 1.f), clampf((d.y - 1.4f) / l * 1.4f, -1.f, 1.f)};
  }
  if (p.dizzy > 0) {
    float t = a.phase * 9.f;
    tgtL = V2{std::cos(t) * 0.8f, std::sin(t) * 0.8f}; tgtR = V2{std::cos(-t * 1.3f + 1.f) * 0.8f, std::sin(-t * 1.3f + 1.f) * 0.8f};
  }
  a.phase += dt;
  float kick = 0.012f + a.jiggle * 0.03f;
  spring(a.pL.x, a.vL.x, tgtL.x, 260.f, 11.f, -loc.x * kick * 40.f);
  spring(a.pL.y, a.vL.y, tgtL.y, 260.f, 11.f, -loc.y * kick * 40.f + 0);
  spring(a.pR.x, a.vR.x, tgtR.x, 210.f, 9.f, -loc.x * kick * 40.f * 1.1f);
  spring(a.pR.y, a.vR.y, tgtR.y, 210.f, 9.f, -loc.y * kick * 40.f * 0.9f);
  a.pL.x = clampf(a.pL.x, -1.f, 1.f); a.pL.y = clampf(a.pL.y, -1.f, 1.f); a.pR.x = clampf(a.pR.x, -1.f, 1.f); a.pR.y = clampf(a.pR.y, -1.f, 1.f);
  a.jiggle = std::max(0.f, a.jiggle - dt * 3.f);
  // head lag (secondary motion)
  spring(a.lagX, a.lagXv, 0.f, 90.f, 7.f, loc.z * 0.08f);
  spring(a.lagZ, a.lagZv, 0.f, 90.f, 7.f, -loc.x * 0.08f);
  a.lagX = clampf(a.lagX, -0.5f, 0.5f); a.lagZ = clampf(a.lagZ, -0.5f, 0.5f);
  spring(a.armLagL, a.armLagLv, 0.f, 70.f, 5.f, loc.z * 0.5f);
  spring(a.armLagR, a.armLagRv, 0.f, 70.f, 5.f, loc.z * 0.45f);
  a.armLagL = clampf(a.armLagL, -1.f, 1.f); a.armLagR = clampf(a.armLagR, -1.f, 1.f);
  // squash and stretch, floppy hats, belly: all springs on the body's acceleration
  spring(a.sq, a.sqv, 0.f, 120.f, 6.5f, loc.y * 0.010f - std::fabs(loc.z) * 0.004f);
  a.sq = clampf(a.sq, -0.28f, 0.3f);
  spring(a.hatX, a.hatXv, 0.f, 55.f, 3.4f, loc.z * 0.07f);
  spring(a.hatZ, a.hatZv, 0.f, 55.f, 3.4f, -loc.x * 0.07f);
  a.hatX = clampf(a.hatX, -0.7f, 0.7f); a.hatZ = clampf(a.hatZ, -0.7f, 0.7f);
  spring(a.bellyJ, a.bellyV, 0.f, 150.f, 4.2f, loc.y * 0.006f);
  a.bellyJ = clampf(a.bellyJ, -0.2f, 0.2f);
  // blinks: slow, with one eye late
  a.blinkNext -= dt;
  if (a.blinkNext < 0) { a.blinkT = 0.0001f; a.blinkNext = 2.f + std::fabs(std::sin(a.phase * 12.9898f)) * 4.f; a.blinkLate = 0.06f + std::fabs(std::sin(a.phase * 78.233f)) * 0.1f; }
  if (a.blinkT > 0) { a.blinkT += dt; if (a.blinkT > 0.45f) a.blinkT = 0; }
  (void)rig;
}

static float blinkAmt(float t, float late) {  // 0 open .. 1 closed
  t -= late; if (t < 0 || t > 0.4f) return 0.f;
  float u = t / 0.4f;
  return u < 0.3f ? u / 0.3f : 1.f - (u - 0.3f) / 0.7f;
}

// One googly eyeball: huge glossy white sphere, a heavy deadpan lid, and a small irregular pupil that jiggles.
static void eyeball(Gfx& g, const Xf& e, float r, float blink, V2 pp, float pupilScale, float lid, Color lidCol, float seed, float time, bool glossy, float flash) {
  float open = 1.f - 0.9f * blink;
  g.add(P_SPHERE, e * Xf::S(r * 2.f, r * 2.f * open, r * 2.f), Color{252, 252, 255, 255}, Mode::Soft, flash);
  if (blink < 0.75f) {
    float jx = std::sin(time * 31.f + seed * 5.f) * 0.025f, jy = std::sin(time * 27.f + seed * 3.f) * 0.025f;
    float pr = r * pupilScale;
    V3 dir{(pp.x + jx) * 0.78f, (pp.y + jy) * 0.62f, 1.f};
    float dl = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z); dir = {dir.x / dl, dir.y / dl, dir.z / dl};
    V3 pc{dir.x * r * 0.94f, dir.y * r * 0.94f * open, dir.z * r * 0.94f};
    float oval = 1.f + 0.18f * std::sin(seed * 7.f);
    g.add(P_SPHERE, e * Xf::T(pc) * Xf::S(pr * 2.f * oval, pr * 2.f / oval, pr * 1.1f), Color{12, 10, 16, 255}, Mode::Soft);
    if (glossy) g.add(P_SPHERE, e * Xf::T(pc.x - pr * 0.45f, pc.y + pr * 0.6f, pc.z + pr * 0.7f) * Xf::S(pr * 0.7f), Color{255, 255, 255, 255}, Mode::Soft, 1.f);
    g.add(P_SPHERE, e * Xf::T(-r * 0.38f, r * 0.42f, r * 0.62f) * Xf::S(r * 0.34f, r * 0.24f, r * 0.2f), Color{255, 255, 255, 255}, Mode::Soft, 1.f);   // big window highlight on the white
  }
  float c = std::min(0.5f, lid + 0.35f * blink);
  if (c > 0.04f) {   // eyelid: a squashed dome hugging the top of the eye
    float y0 = r * (1.f - 2.f * c);
    float rx = 1.045f * std::sqrt(std::max(0.f, r * r - y0 * y0)) + 0.002f;
    g.add(P_DOME, e * Xf::T(0, y0 * open, 0) * Xf::S(rx * 2.f, (1.045f * r - y0) * 2.f * open, rx * 2.f * 1.02f), lidCol, Mode::Soft, flash * 0.5f);
  }
}

void drawEyes(Gfx& g, Xf f, float R, float spacing, V2 pL, V2 pR, float blink, float pupilScale, bool mismatch, bool glossy, float blinkR, float lid, Color lidCol, float seed, float time) {
  float rL = R * (mismatch ? 1.12f : 1.f), rR = R * (mismatch ? 0.9f : 1.f);
  float yR = mismatch ? R * 0.2f : 0.f;
  if (blinkR < 0.f) blinkR = blink;
  for (int side = 0; side < 2; side++) {
    float sgn = side == 0 ? -1.f : 1.f;
    Xf e = f * Xf::T(sgn * spacing, side == 1 ? yR : 0.f, 0.f);
    eyeball(g, e, side == 0 ? rL : rR, side == 0 ? blink : blinkR, side == 0 ? pL : pR, pupilScale * (side == 0 ? 1.f : 0.85f), lid, lidCol, seed + side, time, glossy, 0.f);
  }
}

static void hairFor(Gfx& g, const Look& l, const Xf& head, const Rig& rig, float off, float time) {
  float hs = rig.hs;
  Color hc = l.hairCol;
  Xf h = head * Xf::T(0, off, 0);
  float top = rig.headRy;
  auto cone = [&](V3 p, V3 s, float rx, float rz, Color c) { g.add(P_CONE, h * Xf::T(p) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(s.x, s.y, s.z), c, Mode::Soft); };
  switch (l.hair) {
    case HairKind::Spiky:
      for (int i = 0; i < 7; i++) { float a = i / 7.f * TAU_F; cone({std::cos(a) * 0.1f * hs, top * 0.82f, std::sin(a) * 0.1f * hs}, {0.08f * hs, 0.2f * hs, 0.08f * hs}, std::sin(a) * 0.5f, -std::cos(a) * 0.5f, hc); }
      cone({0, top * 0.95f, 0}, {0.1f * hs, 0.26f * hs, 0.1f * hs}, 0, 0, hc);
      break;
    case HairKind::Bun:
      g.add(P_SPHERE, h * Xf::T(0, top * 0.92f, -0.01f * hs) * Xf::S(0.36f * hs, 0.2f * hs, 0.38f * hs), hc, Mode::Soft);
      g.add(P_SPHERE, h * Xf::T(0, top + 0.1f * hs, -0.03f * hs) * Xf::S(0.2f * hs), hc, Mode::Soft);
      break;
    case HairKind::Afro:
      g.add(P_SPHERE, h * Xf::T(0, 0.27f * hs, -0.12f * hs) * Xf::S(0.7f * hs, 0.6f * hs, 0.64f * hs), hc, Mode::Soft);
      break;
    case HairKind::Bucket:
      g.add(P_CYL, h * Xf::T(0, top * 0.62f, 0) * Xf::S(0.47f * hs, 0.3f * hs, 0.47f * hs), hc, Mode::Soft);
      g.add(P_TORUS, h * Xf::T(0, top * 0.42f, 0) * Xf::S(0.54f * hs, 0.4f * hs, 0.54f * hs), mul(hc, 0.8f), Mode::Soft);
      g.add(P_CYL, h * Xf::T(0, top * 0.62f + 0.17f * hs, 0) * Xf::S(0.1f * hs, 0.05f * hs, 0.1f * hs), mul(hc, 0.7f), Mode::Soft);
      break;
    case HairKind::Beanie:
      g.add(P_DOME, h * Xf::T(0, top * 0.35f, 0) * Xf::S(0.46f * hs, 0.38f * hs, 0.46f * hs), hc, Mode::Soft);
      g.add(P_TORUS, h * Xf::T(0, top * 0.37f, 0) * Xf::S(0.48f * hs, 0.14f * hs, 0.48f * hs), mul(hc, 1.3f), Mode::Soft);
      g.add(P_SPHERE, h * Xf::T(0, top * 0.35f + 0.2f * hs, 0) * Xf::S(0.12f * hs), Color{255, 90, 60, 255}, Mode::Soft);
      break;
    case HairKind::Mop:
      g.add(P_DOME, h * Xf::T(0, top * 0.5f, 0) * Xf::S(0.46f * hs, 0.34f * hs, 0.46f * hs), hc, Mode::Soft);
      break;
    case HairKind::Cap: case HairKind::Helmet: break;
    case HairKind::Tuft:
      for (int i = 0; i < 3; i++) { float w = std::sin(time * 3.f + i * 2.f) * 0.15f; cone({(i - 1) * 0.045f * hs, top + 0.04f * hs, 0}, {0.03f * hs, 0.2f * hs, 0.03f * hs}, 0, (i - 1) * 0.35f + w, hc); }
      break;
    case HairKind::Tophat:
      g.add(P_CYL, h * Xf::T(0, top + 0.12f * hs, 0) * Xf::S(0.3f * hs, 0.3f * hs, 0.3f * hs), hc, Mode::Soft);
      g.add(P_CYL, h * Xf::T(0, top * 0.8f, 0) * Xf::S(0.5f * hs, 0.03f * hs, 0.5f * hs), hc, Mode::Soft);
      break;
    case HairKind::Curly:
      for (int i = 0; i < 9; i++) { float a = i / 9.f * TAU_F; g.add(P_SPHERE, h * Xf::T(std::cos(a) * 0.15f * hs, top * 0.72f - (i % 2) * 0.03f, std::sin(a) * 0.15f * hs - 0.02f) * Xf::S(0.13f * hs), hc, Mode::Soft); }
      g.add(P_SPHERE, h * Xf::T(0, top * 0.95f, -0.01f) * Xf::S(0.24f * hs, 0.14f * hs, 0.24f * hs), hc, Mode::Soft);
      break;
    default: break;
  }
  // too-serious company cap (tiny on hairy heads)
  bool headgear = l.hair == HairKind::Bucket || l.hair == HairKind::Beanie || l.hair == HairKind::Tophat || l.hair == HairKind::Helmet || l.hair == HairKind::Cap;
  if (l.wearsCap && !headgear) {
    bool bigHair = l.hair == HairKind::Afro || l.hair == HairKind::Curly || l.hair == HairKind::Spiky;
    float up = bigHair ? top * 1.05f : top * 0.8f;
    float sc = bigHair ? 0.55f : 1.f;
    Color cc = l.capCol;
    g.add(P_DOME, h * Xf::T(0, up, -0.005f) * Xf::S(0.46f * hs * sc, 0.34f * hs * sc, 0.46f * hs * sc), cc, Mode::Soft);                           // crown
    g.add(P_TORUS, h * Xf::T(0, up + 0.004f, -0.005f) * Xf::S(0.46f * hs * sc, 0.1f * hs * sc, 0.46f * hs * sc), mul(cc, 0.78f), Mode::Soft);   // band
    g.add(P_SPHERE, h * Xf::T(0, up + 0.17f * hs * sc, -0.005f) * Xf::S(0.07f * hs * sc), mul(cc, 0.8f), Mode::Soft);                           // button
    g.add(P_SPHERE, h * Xf::T(0, up + 0.01f * hs * sc, 0.21f * hs * sc) * Xf::RX(0.22f) * Xf::S(0.36f * hs * sc, 0.045f * hs * sc, 0.3f * hs * sc), mul(cc, 0.86f), Mode::Soft);   // curved brim
    g.add(P_DISC, h * Xf::T(0, up + 0.11f * hs * sc, 0.2f * hs * sc) * Xf::RX(PI_F * 0.5f - 0.1f) * Xf::S(0.1f * hs * sc, 1, 0.07f * hs * sc), Color{250, 236, 190, 255}, Mode::Soft);   // company badge
  }
}

// ---------------------------------------------------------------- headwear and phones
void drawHat(Gfx& g, const Xf& H, float hs, float top, Hat hat, float time, Color tint) {
  auto C3 = [](int r, int gg, int b) { return Color{(unsigned char)r, (unsigned char)gg, (unsigned char)b, 255}; };
  auto put = [&](int prim, float x, float y, float z, float sx, float sy, float sz, Color c, float rx = 0, float rz = 0) { g.add(prim, H * Xf::T(x * hs, y * hs, z * hs) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx * hs, sy * hs, sz * hs), c, Mode::Soft); };
  float t = top / hs;     // head half height in head units
  switch (hat) {
    case Hat::Duck: {
      Color y = C3(255, 216, 40), o = C3(255, 140, 30);
      float w = std::sin(time * 7.f) * 0.05f;
      put(P_SPHERE, 0, t + 0.07f, -0.02f, 0.46f, 0.27f, 0.5f, y, 0, w);
      put(P_CONE, 0, t + 0.15f, -0.27f, 0.17f, 0.2f, 0.13f, y, -1.1f, w);
      for (int s = -1; s <= 1; s += 2) put(P_SPHERE, s * 0.21f, t + 0.1f + 0.02f * std::sin(time * 14.f), -0.04f, 0.09f, 0.16f, 0.27f, C3(245, 190, 25), 0, s * 0.3f);
      put(P_SPHERE, w * 0.6f, t + 0.28f, 0.11f, 0.27f, 0.26f, 0.26f, y);
      put(P_SPHERE, w * 0.6f, t + 0.26f, 0.25f, 0.18f, 0.06f, 0.15f, o); put(P_SPHERE, w * 0.6f, t + 0.225f, 0.235f, 0.14f, 0.04f, 0.11f, mul(o, 0.8f));
      for (int s = -1; s <= 1; s += 2) { put(P_SPHERE, w * 0.6f + s * 0.065f, t + 0.33f, 0.215f, 0.09f, 0.1f, 0.06f, C3(255, 255, 255)); put(P_SPHERE, w * 0.6f + s * 0.06f, t + 0.33f, 0.243f, 0.035f, 0.04f, 0.025f, C3(15, 12, 18)); }
      break; }
    case Hat::Bobble:
      put(P_DOME, 0, t * 0.42f, 0, 0.47f, 0.42f, 0.47f, tint);
      for (int i = 0; i < 3; i++) put(P_TORUS, 0, t * 0.62f + i * 0.065f, 0, 0.45f - i * 0.065f, 0.09f, 0.45f - i * 0.065f, i % 2 ? tint : C3(255, 248, 230));
      put(P_TORUS, 0, t * 0.44f, 0, 0.5f, 0.24f, 0.5f, C3(255, 248, 230));
      put(P_SPHERE, std::sin(time * 5.f) * 0.02f, t + 0.23f, 0, 0.19f, 0.19f, 0.19f, C3(255, 248, 230));
      break;
    case Hat::Nightcap: {
      float sw = std::sin(time * 2.f) * 0.1f;
      put(P_DOME, 0, t * 0.45f, 0, 0.46f, 0.36f, 0.46f, tint);
      put(P_TORUS, 0, t * 0.46f, 0, 0.49f, 0.2f, 0.49f, C3(250, 250, 255));
      Xf a = H * Xf::T(0, (t + 0.06f) * hs, -0.02f * hs) * Xf::RZ(-0.6f + sw);
      float w = 0.29f;
      for (int i = 0; i < 5; i++) { g.add(P_SPHERE, a * Xf::S(w * hs, 0.19f * hs, w * hs), i % 2 ? mul(tint, 1.15f) : C3(250, 250, 255), Mode::Soft); a = a * Xf::T(0, 0.1f * hs, 0) * Xf::RZ(-0.36f - sw * 0.5f); w *= 0.78f; }
      g.add(P_SPHERE, a * Xf::S(0.14f * hs), C3(255, 250, 200), Mode::Soft);
      break; }
    case Hat::Bandage: {
      Color w = C3(250, 246, 235), w2 = C3(228, 222, 208);
      put(P_TORUS, 0, t * 0.66f, 0, 0.43f, 0.34f, 0.44f, w, 0.12f, 0.1f); put(P_TORUS, 0, t * 0.85f, 0, 0.35f, 0.34f, 0.36f, w2, -0.1f, -0.16f);
      put(P_TORUS, 0, t * 0.98f, 0, 0.24f, 0.32f, 0.25f, w, 0.05f, 0.1f); put(P_SPHERE, 0, t + 0.0f, 0, 0.2f, 0.12f, 0.2f, w2);
      for (int s = -1; s <= 1; s += 2) put(P_SPHERE, 0.12f + s * 0.07f, t + 0.1f, 0.06f, 0.13f, 0.08f, 0.06f, w, 0, s * 0.6f);   // a big bow
      put(P_SPHERE, 0.12f, t + 0.095f, 0.07f, 0.06f, 0.06f, 0.06f, w2);
      put(P_BOX, -0.27f, -0.02f + 0.02f * std::sin(time * 6.f), -0.04f, 0.015f, 0.3f, 0.07f, w, 0, 0.2f + std::sin(time * 4.f) * 0.15f);          // loose end
      put(P_BOX, -0.1f, t * 0.6f, 0.2f, 0.13f, 0.045f, 0.02f, C3(255, 140, 160), -0.3f, 0.5f); put(P_BOX, -0.1f, t * 0.6f, 0.202f, 0.13f, 0.045f, 0.02f, C3(255, 120, 145), -0.3f, -0.6f);
      break; }
    case Hat::Crown: {
      Color gd = C3(255, 205, 50);
      put(P_CYL, 0, t + 0.02f, 0, 0.36f, 0.12f, 0.36f, gd); put(P_TORUS, 0, t - 0.03f, 0, 0.38f, 0.18f, 0.38f, C3(250, 250, 255));
      for (int i = 0; i < 7; i++) { float a = i / 7.f * TAU_F; put(P_CONE, std::sin(a) * 0.15f, t + 0.15f, std::cos(a) * 0.15f, 0.12f, 0.16f, 0.12f, gd); put(P_SPHERE, std::sin(a) * 0.15f, t + 0.24f, std::cos(a) * 0.15f, 0.05f, 0.05f, 0.05f, i % 2 ? C3(255, 70, 110) : C3(90, 200, 255)); put(P_SPHERE, std::sin(a) * 0.18f, t + 0.02f, std::cos(a) * 0.18f, 0.06f, 0.06f, 0.04f, i % 2 ? C3(90, 220, 130) : C3(255, 70, 110)); }
      break; }
    case Hat::Party: {
      Xf a = H * Xf::T(0.03f * hs, (t + 0.13f) * hs, 0) * Xf::RZ(-0.16f);
      g.add(P_CONE, a * Xf::S(0.28f * hs, 0.42f * hs, 0.28f * hs), tint, Mode::Soft);
      for (int i = 0; i < 3; i++) g.add(P_TORUS, a * Xf::T(0, (-0.13f + i * 0.1f) * hs, 0) * Xf::S((0.25f - i * 0.065f) * hs, 0.1f * hs, (0.25f - i * 0.065f) * hs), i % 2 ? C3(90, 210, 255) : C3(255, 235, 80), Mode::Soft);
      g.add(P_SPHERE, a * Xf::T(0, 0.22f * hs, 0) * Xf::S(0.12f * hs), C3(255, 235, 80), Mode::Soft);
      break; }
    case Hat::Pancake:
      for (int i = 0; i < 3; i++) { put(P_CYL, 0.02f * std::sin(i * 2.f + time * 2.f), t + 0.0f + i * 0.05f, 0.015f * i, 0.46f - i * 0.02f, 0.045f, 0.46f - i * 0.02f, i % 2 ? C3(214, 150, 70) : C3(242, 190, 105), 0.05f * std::sin(time * 3.f + i), 0.06f * std::sin(i * 3.f)); }
      put(P_SPHERE, 0, t + 0.128f, 0.03f, 0.34f, 0.03f, 0.32f, C3(165, 80, 25)); put(P_SPHERE, 0.12f, t + 0.02f, 0.2f, 0.07f, 0.24f, 0.04f, C3(165, 80, 25)); put(P_SPHERE, -0.14f, t + 0.06f, 0.17f, 0.05f, 0.15f, 0.04f, C3(165, 80, 25));
      put(P_BOX, 0, t + 0.155f, 0.03f, 0.12f, 0.06f, 0.12f, C3(255, 238, 130), 0, 0.08f);
      break;
    case Hat::Hard:
      put(P_DOME, 0, t * 0.5f, 0, 0.5f, 0.42f, 0.5f, tint); put(P_CYL, 0, t * 0.5f, 0.05f, 0.56f, 0.035f, 0.62f, tint); put(P_BOX, 0, t * 0.5f + 0.16f, 0, 0.08f, 0.34f, 0.46f, mul(tint, 1.12f));
      put(P_SPHERE, 0, t * 0.5f + 0.12f, 0.22f, 0.15f, 0.13f, 0.05f, C3(250, 250, 250)); put(P_BOX, 0, t * 0.5f + 0.12f, 0.245f, 0.07f, 0.05f, 0.01f, C3(70, 160, 90));
      break;
    case Hat::Police: {   // a flat peaked cap with a donut where the badge should be
      put(P_CYL, 0, t + 0.0f, 0, 0.42f, 0.1f, 0.42f, C3(24, 34, 74)); put(P_SPHERE, 0, t + 0.1f, 0, 0.6f, 0.17f, 0.58f, C3(38, 62, 140));
      put(P_SPHERE, 0, t - 0.03f, 0.2f, 0.36f, 0.04f, 0.22f, C3(20, 22, 34)); put(P_TORUS, 0, t + 0.09f, 0.27f, 0.14f, 0.1f, 0.14f, C3(255, 205, 60), PI_F * 0.5f);
      break;
    }
    case Hat::Marching:
      put(P_CYL, 0, t + 0.09f, 0, 0.36f, 0.34f, 0.36f, C3(220, 45, 60)); put(P_CYL, 0, t - 0.07f, 0, 0.385f, 0.06f, 0.385f, C3(255, 210, 60)); put(P_CYL, 0, t + 0.26f, 0, 0.4f, 0.05f, 0.4f, C3(255, 210, 60));
      put(P_SPHERE, 0, t - 0.06f, 0.18f, 0.34f, 0.035f, 0.2f, C3(30, 28, 36)); put(P_SPHERE, 0, t + 0.13f, 0.17f, 0.12f, 0.12f, 0.05f, C3(255, 210, 60)); put(P_SPHERE, 0, t + 0.38f, 0.12f, 0.1f, 0.26f, 0.1f, C3(250, 250, 255), 0.1f, std::sin(time * 8.f) * 0.12f);
      break;
    case Hat::Moustache: {
      Color m = tint; float w = std::sin(time * 4.f) * 0.06f;
      for (int s = -1; s <= 1; s += 2) {
        put(P_SPHERE, s * 0.055f, -0.062f, 0.2f, 0.13f, 0.062f, 0.06f, m, 0, s * (-0.2f + w)); put(P_SPHERE, s * 0.125f, -0.066f, 0.185f, 0.1f, 0.045f, 0.045f, m, 0, s * (0.35f + w));
        put(P_SPHERE, s * 0.17f, -0.035f, 0.17f, 0.035f, 0.075f, 0.035f, m, 0, s * (-0.2f + w)); put(P_SPHERE, s * 0.155f, 0.0f, 0.175f, 0.04f, 0.035f, 0.03f, m);
      }
      put(P_CYL, 0, t + 0.11f, 0, 0.27f, 0.26f, 0.27f, C3(40, 36, 52)); put(P_CYL, 0, t - 0.01f, 0, 0.46f, 0.03f, 0.46f, C3(40, 36, 52)); put(P_CYL, 0, t + 0.03f, 0, 0.28f, 0.05f, 0.28f, C3(220, 60, 80));
      break; }
    default: break;
  }
}

void drawPhoneProp(Gfx& g, const Xf& f, PhoneKind k, Color col, float time) {
  auto C3 = [](int r, int gg, int b) { return Color{(unsigned char)r, (unsigned char)gg, (unsigned char)b, 255}; };
  auto put = [&](int prim, float x, float y, float z, float sx, float sy, float sz, Color c, float rx = 0, float rz = 0) { g.add(prim, f * Xf::T(x, y, z) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), c, Mode::Soft); };
  auto curly = [&](Color c) { for (int i = 0; i < 10; i++) { float u = i / 9.f; put(P_TORUS, 0.02f + u * 0.1f, -0.42f - u * 0.5f, std::sin(u * 4.f + time * 3.f) * 0.04f, 0.09f, 0.12f, 0.09f, c, 0.5f, 0.2f); } };
  switch (k) {
    case PhoneKind::Receiver:
      for (int i = 0; i < 5; i++) { float u = (i - 2) / 2.f; put(P_SPHERE, 0.1f - u * u * 0.035f, u * 0.2f, 0, 0.13f, 0.2f, 0.14f, col, 0, u * 0.35f); }
      for (int s = -1; s <= 1; s += 2) { put(P_CYL, -0.015f, s * 0.27f, 0, 0.25f, 0.13f, 0.25f, col, 0, PI_F * 0.5f); put(P_SPHERE, 0.045f, s * 0.27f, 0, 0.16f, 0.26f, 0.26f, col); put(P_CYL, -0.075f, s * 0.27f, 0, 0.19f, 0.03f, 0.19f, mul(col, 0.6f), 0, PI_F * 0.5f); }
      curly(mul(col, 0.7f)); break;
    case PhoneKind::Banana:
      for (int i = 0; i < 9; i++) { float u = (i - 4) / 4.f; put(P_SPHERE, 0.12f - u * u * 0.14f, u * 0.32f, 0, 0.17f * (1.f - 0.45f * u * u), 0.15f, 0.17f * (1.f - 0.45f * u * u), C3(255, 222, 60), 0, u * 0.8f); }
      put(P_CYL, -0.035f, 0.38f, 0, 0.05f, 0.1f, 0.05f, C3(120, 85, 40), 0, 0.8f); put(P_SPHERE, -0.03f, -0.34f, 0, 0.06f, 0.05f, 0.06f, C3(90, 60, 35));
      put(P_SPHERE, 0.19f, 0.1f, 0.03f, 0.03f, 0.05f, 0.04f, C3(150, 105, 45)); break;
    case PhoneKind::Brick:
      g.add(g.rbox(0.18f, 0.12f, 0.18f), f * Xf::T(0.05f, -0.02f, 0) * Xf::S(0.2f, 0.66f, 0.3f), col, Mode::Soft);
      put(P_CYL, 0.06f, 0.5f, -0.07f, 0.05f, 0.42f, 0.05f, C3(40, 40, 50), 0, std::sin(time * 9.f) * 0.05f); put(P_SPHERE, 0.06f, 0.72f, -0.07f, 0.09f, 0.09f, 0.09f, C3(255, 70, 80));
      for (int i = 0; i < 9; i++) put(P_SPHERE, 0.155f, -0.02f - (i / 3) * 0.09f, (i % 3 - 1) * 0.08f, 0.03f, 0.055f, 0.06f, C3(250, 245, 230));
      put(P_BOX, 0.152f, 0.17f, 0, 0.012f, 0.15f, 0.21f, C3(150, 235, 170)); break;
    case PhoneKind::TinCan:
      put(P_CYL, 0.07f, 0.02f, 0.04f, 0.3f, 0.32f, 0.3f, C3(195, 200, 212), 0, PI_F * 0.5f); for (int i = 0; i < 3; i++) put(P_TORUS, 0.0f + i * 0.07f, 0.02f, 0.04f, 0.31f, 0.1f, 0.31f, C3(160, 166, 180), 0, PI_F * 0.5f);
      put(P_CYL, 0.07f, 0.02f, 0.04f, 0.31f, 0.14f, 0.31f, C3(230, 70, 60), 0, PI_F * 0.5f);
      g.add(P_CYL, f * Xf::T(0.75f, -0.1f + 0.02f * std::sin(time * 20.f), 0.04f) * Xf::RZ(PI_F * 0.5f + 0.2f) * Xf::S(0.018f, 1.1f, 0.018f), C3(250, 245, 230), Mode::Soft); break;
    case PhoneKind::Sausage:
      for (int i = 0; i < 9; i++) { float u = (i - 4) / 4.f; put(P_SPHERE, 0.09f - u * u * 0.08f, u * 0.32f, 0, 0.18f, 0.15f, 0.18f, C3(196, 86, 52), 0, u * 0.5f); }
      for (int i = 0; i < 4; i++) put(P_BOX, 0.17f - sqr((i - 1.5f) / 2.f) * 0.09f, (i - 1.5f) * 0.14f, 0.01f, 0.03f, 0.025f, 0.15f, C3(110, 40, 28), 0.5f);
      for (int i = 0; i < 6; i++) put(P_SPHERE, 0.1f - sqr((i - 2.5f) / 3.2f) * 0.07f, (i - 2.5f) * 0.1f, 0.09f + (i % 2) * 0.02f, 0.06f, 0.1f, 0.04f, C3(255, 210, 50), 0, (i % 2) ? 0.6f : -0.6f); break;
    case PhoneKind::Shoe:
      put(P_SPHERE, 0.08f, 0.05f, 0, 0.24f, 0.62f, 0.26f, col); put(P_SPHERE, 0.06f, -0.24f, 0, 0.27f, 0.28f, 0.3f, col); g.add(g.rbox(0.3f, 0.1f, 0.2f), f * Xf::T(0.19f, 0.02f, 0) * Xf::S(0.12f, 0.66f, 0.28f), C3(255, 230, 90), Mode::Soft);
      g.add(g.rbox(0.2f, 0.1f, 0.2f), f * Xf::T(0.29f, 0.27f, 0) * Xf::S(0.26f, 0.15f, 0.22f), C3(255, 230, 90), Mode::Soft); put(P_SPHERE, -0.02f, 0.28f, 0, 0.14f, 0.2f, 0.2f, C3(60, 20, 60));
      for (int i = 0; i < 3; i++) put(P_SPHERE, -0.02f, -0.06f - i * 0.09f, 0.11f, 0.05f, 0.03f, 0.1f, C3(255, 255, 255)); break;
    case PhoneKind::Slice:
      g.add(P_PRISM, f * Xf::T(0.07f, 0.0f, 0) * Xf::RY(PI_F * 0.5f) * Xf::S(0.42f, 0.66f, 0.09f), C3(255, 205, 80), Mode::Soft); put(P_CYL, 0.07f, -0.32f, 0, 0.13f, 0.46f, 0.13f, C3(205, 140, 70), PI_F * 0.5f);
      for (int i = 0; i < 4; i++) put(P_CYL, 0.13f, -0.2f + i * 0.12f, (i % 2 ? 0.05f : -0.06f) * (1.f - i * 0.2f), 0.11f, 0.03f, 0.11f, C3(215, 60, 45), 0, PI_F * 0.5f); break;
    case PhoneKind::Dumbbell:
      put(P_CYL, 0.08f, 0, 0, 0.09f, 0.5f, 0.09f, C3(190, 195, 205)); for (int s = -1; s <= 1; s += 2) { put(P_CYL, 0.06f, s * 0.26f, 0, 0.34f, 0.1f, 0.34f, C3(60, 62, 76)); put(P_CYL, 0.06f, s * 0.35f, 0, 0.26f, 0.08f, 0.26f, col); } break;
    case PhoneKind::Horn:
      for (int i = 0; i < 7; i++) { float u = i / 6.f; put(P_SPHERE, 0.06f + u * u * 0.22f, 0.3f - u * 0.62f, 0.1f * u, 0.1f + u * 0.16f, 0.16f, 0.1f + u * 0.16f, i % 3 == 1 ? C3(255, 205, 70) : C3(240, 226, 196), 0, 0.4f * u); } break;
    case PhoneKind::Duck:
      put(P_SPHERE, 0.09f, -0.1f, 0, 0.3f, 0.42f, 0.34f, C3(255, 216, 40)); put(P_SPHERE, 0.09f, 0.19f, 0.03f, 0.26f, 0.26f, 0.26f, C3(255, 216, 40)); put(P_SPHERE, 0.09f, 0.17f, 0.19f, 0.15f, 0.06f, 0.16f, C3(255, 140, 30)); put(P_SPHERE, 0.2f, 0.23f, 0.08f, 0.05f, 0.08f, 0.08f, C3(20, 18, 24)); break;
  }
}

void drawBean(Gfx& g, const Look& l, const Pose& P, CharAnim& A, float time) {
  const Rig& rig = rigFor(g, l);
  float H = rig.H;
  Color body = mixc(l.body, Color{40, 30, 30, 255}, P.soot);
  const float ang = std::max(0.f, std::min(3.f, P.anger));
  if (ang > 0.01f) body = mixc(body, Color{235, 50, 45, 255}, ang / 3.f * 0.62f);   // the face goes red
  Color pants = mixc(l.pants, Color{30, 25, 25, 255}, P.soot);
  float fl = P.flash;
  float stepB = P.legAmp > 0.15f ? std::fabs(std::sin(P.legPh)) : 0.f;
  Xf R = P.root * Xf::T(ang > 1.5f ? std::sin(time * 53.f) * 0.012f * (ang - 1.5f) : 0.f, 0, ang > 1.5f ? std::cos(time * 47.f) * 0.008f : 0.f) * Xf::T(0, stepB * 0.075f * P.legAmp * H, 0) * Xf::S(P.sx * (1.f - A.sq * 0.55f + stepB * 0.03f), P.sy * (1.f + A.sq - stepB * 0.05f * P.legAmp), P.sz * (1.f - A.sq * 0.55f + stepB * 0.03f));
  // blob shadow
  g.add(P_DISC, Xf::T(P.root.t.x, 0.03f, P.root.t.z) * Xf::S(0.95f * rig.g * P.shadowScale + 0.3f, 1, 0.95f * rig.g * P.shadowScale + 0.3f), Color{0, 0, 0, 255}, Mode::Shadow, 0.9f);
  // body frame: lean/roll about the hips; lowered when seated
  Xf B = R * Xf::T(0, rig.hipY - (P.sit > 0.5f ? 0.12f : 0.f), 0) * Xf::RX(P.lean + A.lagX * 0.45f) * Xf::RZ(P.roll + A.lagZ * 0.45f) * Xf::T(0, -rig.hipY, 0);
  g.add(rig.body, B, body, Mode::Soft, fl);
  if (l.vestOn) {
    g.add(rig.vest, B, mixc(l.vest, Color{30, 25, 25, 255}, P.soot), Mode::Soft, fl);
    g.add(rig.stripe, B, l.stripe, Mode::Soft, fl * 0.5f + 0.15f);
    g.add(P_SPHERE, B * Xf::T(0.085f * l.girth, 0.77f * H, 0.178f * l.girth) * Xf::S(0.062f, 0.062f, 0.02f), Color{255, 214, 70, 255}, Mode::Soft, fl);        // badge
    g.add(P_SPHERE, B * Xf::T(0.085f * l.girth, 0.77f * H, 0.19f * l.girth) * Xf::S(0.032f, 0.032f, 0.012f), Color{210, 60, 50, 255}, Mode::Soft, fl);
  }
  if (l.robe && rig.robe >= 0) {
    g.add(rig.robe, B, l.robeCol, Mode::Soft, fl * 0.5f);
    g.add(rig.robeHem, B, mul(l.robeCol, 0.62f), Mode::Soft, fl * 0.3f);
    g.add(P_TORUS, B * Xf::T(0, 0.9f * H, 0.02f) * Xf::RX(0.25f) * Xf::S(0.24f * l.girth, 0.2f, 0.2f * l.girth), mul(l.robeCol, 0.8f), Mode::Soft);   // collar
  }
  if (l.armor) {
    for (int s = -1; s <= 1; s += 2) g.add(P_DOME, B * Xf::T(s * rig.shoulderX * 1.05f, rig.shoulderY + 0.03f, 0) * Xf::S(0.2f, 0.13f, 0.2f), Color{190, 195, 205, 255}, Mode::Soft);
    g.add(P_CYL, B * Xf::T(0, 0.35f * H, 0.0f) * Xf::S(0.62f * l.girth, 0.08f, 0.54f * l.girth), Color{150, 155, 165, 255}, Mode::Soft);
  }
  // ---- head parts ----
  float hs = rig.hs;
  Xf Hd = B * Xf::T(0, rig.headY, 0) * Xf::RZ(A.lagZ * 0.5f) * Xf::RX(A.lagX * 0.5f);
  if (!P.headCovered) {
    float bl = P.blink >= 0 ? P.blink : std::max(blinkAmt(A.blinkT, 0.f), 0.f);
    float blR = P.blink >= 0 ? P.blink : blinkAmt(A.blinkT, A.blinkLate);
    float ER = 0.118f * hs * l.eyeScale;
    float spacing = 0.108f * hs * l.eyeScale;
    float seed = (float)(l.key % 17);
    float rL = ER * (l.mismatch ? 1.16f : 1.f), rR = ER * (l.mismatch ? 0.86f : 1.f);
    float yR = l.mismatch ? ER * 0.3f : 0.f;
    float panicS = 1.f - 0.45f * P.panic;
    float lid = P.panic > 0.3f ? 0.f : (P.dizzy > 0.3f ? 0.12f : 0.27f + 0.05f * std::sin(seed));
    if (ang > 0.01f) lid = std::max(lid, 0.3f + 0.1f * ang);   // narrowed eyes
    Color lidCol = mixc(l.body, Color{30, 20, 25, 255}, 0.12f + P.soot * 0.5f);
    if (l.raccoon) lidCol = Color{55, 52, 66, 255};
    Xf EF = Hd * Xf::T(0, 0.062f * hs, 0.142f * hs);
    for (int side = 0; side < 2; side++) {
      float sgn = side == 0 ? -1.f : 1.f, r = side == 0 ? rL : rR; V2 pp = side == 0 ? A.pL : A.pR; float b2 = side == 0 ? bl : blR;
      Xf e = EF * Xf::T(sgn * spacing, side == 1 ? yR : 0.f, side == 1 ? 0.012f * hs : 0.f) * Xf::RZ(-sgn * 0.08f);
      eyeball(g, e, r, b2, pp, (side == 0 ? 0.3f : 0.25f) * panicS, lid, lidCol, seed + side * 2.f, time, true, fl);
      if (P.glasses.a) g.add(P_HOOP, e * Xf::T(0, 0, r * 0.45f) * Xf::RX(PI_F * 0.5f) * Xf::S(r * 2.42f, r * 1.3f, r * 2.42f), P.glasses, Mode::Soft, fl);
    }
    if (ang > 0.2f) {   // thick angry brows pointing down at the nose
      for (int sd = -1; sd <= 1; sd += 2)
        g.add(P_BOX, EF * Xf::T(sd * spacing * 0.92f, ER * (1.28f - 0.12f * ang), ER * 0.55f) * Xf::RZ(sd * (0.35f + 0.12f * ang)) * Xf::S(ER * 2.1f, ER * 0.42f, ER * 0.5f), mixc(l.hairCol, Color{30, 20, 20, 255}, 0.55f), Mode::Soft, fl);
    }
    if (ang > 1.7f) {   // steam from the ears: three puffs rising and swelling out of each side
      for (int sd = -1; sd <= 1; sd += 2)
        for (int k = 0; k < 3; k++) {
          float u = std::fmod(time * 1.3f + k * 0.34f + (sd > 0 ? 0.17f : 0.f), 1.f);
          float sz = (0.05f + 0.13f * u) * hs;
          g.add(P_SPHERE, Hd * Xf::T(sd * (0.2f + 0.04f * u) * hs, (0.02f + 0.36f * u) * hs, 0.f) * Xf::S(sz), Color{245, 245, 250, 255}, Mode::Alpha, (1.f - u) * 0.9f);
        }
    }
    // mouth: a thin deadpan line; huge only for screams
    float my = -0.1f * hs, mz = rig.mouthZ[2];
    float mouthAmt = P.mouth;
    if (ang > 2.2f) mouthAmt = std::max(mouthAmt, 0.55f + 0.25f * std::sin(time * 18.f));   // shouting
    if (P.closeup) {
      // the close-up mouth: wide and rubbery, big teeth, a tongue, and it never quite shuts up
      float o = sat(mouthAmt), w = (0.115f + 0.05f * std::sin(time * 7.3f) * o - 0.025f * o) * hs, hgt = (0.012f + 0.085f * o) * hs;
      Xf mf = Hd * Xf::T(-0.012f * hs, my - 0.035f * hs - hgt * 0.35f, mz - 0.012f * hs) * Xf::RZ(0.05f * std::sin(time * 3.1f) - 0.04f);
      g.add(P_SPHERE, mf * Xf::S((w + 0.016f * hs) * 2.f, (hgt + 0.016f * hs) * 2.f, 0.07f * hs), mixc(l.body, Color{190, 60, 70, 255}, 0.55f), Mode::Soft);
      g.add(P_SPHERE, mf * Xf::T(0, 0, 0.006f * hs) * Xf::S(w * 2.f, hgt * 2.f, 0.075f * hs), Color{70, 10, 28, 255}, Mode::Soft);
      if (o > 0.1f) {
        g.add(P_SPHERE, mf * Xf::T(0.01f * hs, -hgt * 0.62f, 0.02f * hs) * Xf::RZ(std::sin(time * 9.f) * 0.2f) * Xf::S(w * 1.25f, hgt * 0.95f, 0.07f * hs), Color{240, 105, 125, 255}, Mode::Soft);
        for (int k = -1; k <= 0; k++) g.add(g.rbox(0.25f, 0.25f, 0.3f), mf * Xf::T((k + 0.5f) * 0.042f * hs, hgt * 0.72f, 0.034f * hs) * Xf::RZ(k ? 0.06f : -0.05f) * Xf::S(0.039f * hs, 0.05f * hs, 0.018f * hs), Color{252, 250, 238, 255}, Mode::Soft);
      }
    } else if (mouthAmt > 0.12f) {
      float o = mouthAmt;
      g.add(P_SPHERE, Hd * Xf::T(0, my - o * 0.04f * hs, mz - 0.01f * hs) * Xf::S((0.11f + o * 0.15f) * hs, (0.03f + o * 0.2f) * hs, 0.06f * hs), Color{70, 12, 25, 255}, Mode::Soft);
      g.add(P_SPHERE, Hd * Xf::T(0, my - o * 0.09f * hs, mz - 0.0f * hs) * Xf::S((0.08f + o * 0.08f) * hs, (0.02f + o * 0.08f) * hs, 0.045f * hs), Color{235, 100, 120, 255}, Mode::Soft);
    } else {
      // a deadpan line drawn as five short pieces that each sit on the real face surface, so it can never sink into the head
      float tilt = P.smile * 0.2f - 0.04f;
      for (int k = 0; k < 4; k++) {
        float x0 = (k - 2) * 0.5f * 0.075f * hs, x1 = (k - 1) * 0.5f * 0.075f * hs;
        float z0 = rig.mouthZ[k], z1 = rig.mouthZ[k + 1];
        float xm = (x0 + x1) * 0.5f, zm = (z0 + z1) * 0.5f + 0.006f * hs;
        float yaw = std::atan2(z1 - z0, x1 - x0);
        g.add(P_BOX, Hd * Xf::T(xm + 0.004f * hs, my + tilt * xm, zm) * Xf::RY(-yaw) * Xf::RZ(tilt) * Xf::S((0.15f + 0.03f * ang) * 0.27f * hs, (0.02f + 0.012f * ang) * hs, 0.02f * hs), Color{58, 26, 32, 255}, Mode::Soft);
      }
    }
    if (l.raccoon) {   // mask band + ears
      g.add(P_SPHERE, EF * Xf::T(0, -0.005f * hs, -0.035f * hs) * Xf::S(0.5f * hs, 0.14f * hs, 0.25f * hs), Color{45, 42, 55, 255}, Mode::Soft);
      for (int s = -1; s <= 1; s += 2) {
        g.add(P_CONE, Hd * Xf::T(s * 0.14f * hs, rig.headRy * 0.95f, -0.02f * hs) * Xf::RZ(-s * 0.35f) * Xf::S(0.12f * hs, 0.14f * hs, 0.08f * hs), Color{150, 150, 165, 255}, Mode::Soft);
        g.add(P_CONE, Hd * Xf::T(s * 0.14f * hs, rig.headRy * 0.93f, 0.0f) * Xf::RZ(-s * 0.35f) * Xf::S(0.07f * hs, 0.09f * hs, 0.05f * hs), Color{240, 160, 190, 255}, Mode::Soft);
      }
      g.add(P_SPHERE, Hd * Xf::T(0, -0.05f * hs, 0.205f * hs) * Xf::S(0.04f * hs), Color{20, 18, 25, 255}, Mode::Soft);
    }
    Xf hatF = Hd * Xf::RZ(A.hatZ * 0.6f) * Xf::RX(A.hatX * 0.6f);
    bool covers = P.hat != Hat::None && P.hat != Hat::Moustache && P.hat != Hat::Straw && P.hat != Hat::Crown && P.hat != Hat::Bandage;
    if (!covers || l.hair == HairKind::Curly || l.hair == HairKind::Afro) { Look lh = l; if (P.hat != Hat::None && P.hat != Hat::Moustache) lh.wearsCap = false; hairFor(g, lh, hatF, rig, P.hatOff, time); }
    if (P.hat != Hat::None) {
      float up = l.hair == HairKind::Afro && covers ? 0.2f * hs : 0.f, pp = P.hatPop < 1.f ? P.hatPop * (1.f + 0.5f * std::sin(P.hatPop * PI_F)) : 1.f;
      Xf base = hatF * Xf::T(0, up, 0) * (P.hat == Hat::Moustache || P.hat == Hat::Bandage ? Xf::id() : Xf::T(0, rig.headRy * 0.6f * (1.f - pp), 0) * Xf::S(std::max(0.05f, pp)));
      drawHat(g, base, hs, rig.headRy, P.hat, time, P.hatCol);
    }
  }
  // ---- legs ----
  float walk = P.legPh;
  for (int side = 0; side < 2; side++) {
    float sg = side == 0 ? -1.f : 1.f;
    float ph = walk + (side == 0 ? 0.f : PI_F);
    float swing = std::sin(ph) * 0.95f * P.legAmp + P.legKick * std::sin(time * 30.f + side * 2.f) * 1.1f;
    float kn = (std::max(0.f, std::sin(ph + 1.2f)) * 1.9f * P.legAmp + 0.12f) * P.knee + (P.legKick != 0 ? std::fabs(std::sin(time * 30.f + side * 2.f)) : 0.f);
    if (P.sit > 0.5f) { swing = -1.45f; kn = 1.45f; }
    Xf hip = R * Xf::T(sg * rig.hipX * (P.sit > 0.5f ? 1.f : 1.f), rig.hipY + (P.sit > 0.5f ? -0.12f : 0.f), 0) * Xf::RX(swing * 0.9f + P.lean * 0.4f) * Xf::RZ(sg * 0.08f);
    g.add(rig.thigh, hip, pants, Mode::Soft, fl);
    Xf knee = hip * Xf::T(0, -rig.L1, 0) * Xf::RX(kn);
    g.add(rig.shin, knee, pants, Mode::Soft, fl);
    Xf ank = knee * Xf::T(0, -rig.L2 - 0.02f, 0) * Xf::RX(-kn * 0.5f - swing * 0.2f);
    g.add(rig.boot, ank * Xf::T(0, -0.085f, 0.02f) * Xf::S(1.18f + 0.1f * (l.girth - 1.f)), l.boots, Mode::Soft, fl * 0.5f);
  }
  // ---- arms ----
  for (int side = 0; side < 2; side++) {
    float sg = side == 0 ? -1.f : 1.f;
    float ph = walk + (side == 0 ? PI_F : 0.f);
    float a1 = 0, a2 = 0, z1 = 0.22f * sg;
    float lag = side == 0 ? A.armLagL : A.armLagR;
    switch (P.arms) {
      case Arms::Hang: a1 = std::sin(ph) * (0.9f + 0.7f * P.legAmp) * P.legAmp + lag * 0.5f; a2 = -0.25f - std::max(0.f, std::sin(ph)) * 1.1f * P.legAmp; z1 = (0.16f + 0.22f * l.girth + 0.3f * P.legAmp * (0.6f + 0.4f * std::sin(ph * 0.5f + side))) * sg + std::fabs(std::sin(time * 1.3f + side)) * 0.02f; break;
      case Arms::Carry: a1 = -1.55f + lag * 0.15f; a2 = -0.35f; z1 = -0.12f * sg; break;
      case Arms::Flail: a1 = std::sin(time * 17.f + side * 2.5f) * 1.8f - 1.3f; a2 = -0.6f + std::sin(time * 23.f + side) * 0.6f; z1 = (0.6f + std::sin(time * 13.f + side) * 0.5f) * sg; break;
      case Arms::Swim: a1 = -(P.armPh + (side ? PI_F : 0.f)); a2 = -0.15f; z1 = 0.22f * sg; break;   // front crawl: round and round
      case Arms::Up: a1 = -2.9f + std::sin(time * 9.f + side) * 0.2f; a2 = -0.2f; z1 = 0.3f * sg; break;
      case Arms::Spread: a1 = -0.4f + lag * 0.3f; a2 = -0.2f; z1 = 1.35f * sg; break;
      case Arms::Slap: a1 = side == 1 ? -1.6f + std::sin(P.armPh * 14.f) * 0.9f : 0.3f; a2 = -0.3f; z1 = 0.2f * sg; break;
      case Arms::Point: a1 = side == 1 ? -1.5f : 0.1f; a2 = -0.1f; z1 = 0.1f * sg; break;
      case Arms::Spray: a1 = -1.45f; a2 = -0.1f; z1 = -0.15f * sg; break;
      case Arms::Fist: a1 = side == 1 ? -0.2f : 0.05f; a2 = side == 1 ? -0.45f + std::sin(time * 24.f) * 0.3f : -0.9f; z1 = side == 1 ? (2.45f + std::sin(time * 24.f + 1.f) * 0.14f) * sg : 0.95f * sg; break;   // one fist shaking high beside the head, the other hand on the hip
      case Arms::Throw: a1 = side == 1 ? -2.7f + std::sin(P.armPh * 6.f) * 0.5f : -0.9f; a2 = side == 1 ? -0.2f : -0.2f; z1 = side == 1 ? 0.2f : 0.4f * sg; break;
      case Arms::Flex: { float pu = 0.5f + 0.5f * std::sin(P.armPh * 5.f + (side ? 0.f : PI_F)); a1 = -0.35f - pu * 0.3f; a2 = -1.75f - pu * 0.25f; z1 = (1.05f + pu * 0.25f) * sg; break; }   // biceps pose, the two arms pumping in turn
      case Arms::Scratch: if (side == 1) { a1 = -2.35f; a2 = -1.95f + std::sin(P.armPh * 15.f) * 0.3f; z1 = 0.3f; } else { a1 = 0.1f; a2 = -0.3f; z1 = 0.25f * sg; } break;   // one hand scratching the head
      case Arms::Limp: a1 = std::sin(time * 1.7f + side * 2.f) * 0.12f - 0.15f; a2 = -0.25f; z1 = (1.15f + std::sin(time * 1.3f + side) * 0.08f) * sg; break;   // arms flopped out, lifeless
      case Arms::Tug: a1 = -1.25f + std::sin(time * 14.f + side) * 0.18f; a2 = -0.25f; z1 = -0.05f * sg; break;
    }
    if (P.sit > 0.5f) { a1 = -1.2f; a2 = -0.2f; z1 = 0.1f * sg; }
    if (P.phone > 0.5f && side == 1) {   // phone arm: two-bone reach from the shoulder to the ear, elbow out
      float hs2 = rig.hs, sh2 = P.closeup ? 1.35f : 1.25f;
      Xf HB = Xf::T(0, rig.headY, 0) * Xf::RZ(A.lagZ * 0.5f) * Xf::RX(A.lagX * 0.5f);
      float jit = P.closeup ? std::sin(time * 2.3f) * 0.006f : std::sin(time * 40.f) * 0.012f;
      Xf pf = HB * Xf::T(rig.headRx + (P.closeup ? 0.10f : 0.045f) * hs2, (P.closeup ? 0.03f : -0.035f) * hs2 + jit, (P.closeup ? 0.15f : 0.055f) * hs2) * Xf::RZ(0.16f) * Xf::RX(-0.12f);
      drawPhoneProp(g, B * pf * Xf::S(0.5f * hs2 * sh2), P.phoneKind, P.phoneCol, time);
      V3 s0{rig.shoulderX, rig.shoulderY, 0}, h0 = pf.apply(P.closeup ? V3{0.06f, -0.2f * hs2, -0.02f} : V3{0.05f, -0.13f * hs2, -0.02f});
      V3 d = h0 - s0; float D = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), L1 = rig.A1, L2 = rig.A2;
      float Dc = std::min(D, (L1 + L2) * 0.98f), a = (L1 * L1 - L2 * L2 + Dc * Dc) / (2.f * Dc), hh = std::sqrt(std::max(0.f, L1 * L1 - a * a));
      V3 u = d * (1.f / std::max(D, 1e-4f)), pole{1.f, -0.5f, 0.1f}; float pu = pole.x * u.x + pole.y * u.y + pole.z * u.z; pole = pole - u * pu;
      pole = pole * (1.f / std::max(1e-4f, std::sqrt(pole.x * pole.x + pole.y * pole.y + pole.z * pole.z)));
      V3 el0 = s0 + u * a + pole * hh, hnd = s0 + u * Dc;
      auto limb = [](V3 from, V3 to) {       // frame at `from` whose -y points at `to`
        V3 y = from - to; float n = std::sqrt(y.x * y.x + y.y * y.y + y.z * y.z); y = y * (1.f / std::max(n, 1e-4f));
        V3 zz = std::fabs(y.z) > 0.95f ? V3{1, 0, 0} : V3{0, 0, 1};
        V3 x{y.y * zz.z - y.z * zz.y, y.z * zz.x - y.x * zz.z, y.x * zz.y - y.y * zz.x}; float xl = std::sqrt(x.x * x.x + x.y * x.y + x.z * x.z); x = x * (1.f / xl);
        V3 z{x.y * y.z - x.z * y.y, x.z * y.x - x.x * y.z, x.x * y.y - x.y * y.x};
        Xf f; f.x = x; f.y = y; f.z = z; f.t = from; return f; };
      g.add(rig.upper, B * limb(s0, el0), body, Mode::Soft, fl);
      g.add(rig.lower, B * limb(el0, hnd), body, Mode::Soft, fl);
      g.add(rig.hand, B * limb(hnd, hnd + V3{-0.10f, 0.13f, 0.04f}) * Xf::RY(-0.6f) * Xf::S(1.25f + 0.1f * (l.girth - 1.f)), l.gloves, Mode::Soft, fl);
      continue;
    }
    Xf sh = B * Xf::T(sg * rig.shoulderX, rig.shoulderY, 0) * Xf::RZ(z1) * Xf::RX(a1);
    g.add(rig.upper, sh, body, Mode::Soft, fl);
    Xf el = sh * Xf::T(0, -rig.A1, 0) * Xf::RX(a2);
    g.add(rig.lower, el, body, Mode::Soft, fl);
    Xf wr = el * Xf::T(0, -rig.A2 - 0.01f, 0);
    g.add(rig.hand, wr * Xf::S(1.3f + 0.1f * (l.girth - 1.f)), l.gloves, Mode::Soft, fl);
  }
  if (l.raccoon) {   // ringed tail
    for (int i = 0; i < 3; i++) {
      float sw = std::sin(time * 3.f + i * 0.9f) * 0.25f;
      Xf t = B * Xf::T(0, 0.45f * H, -0.18f * l.girth) * Xf::RX(2.2f - i * 0.25f) * Xf::RZ(sw);
      for (int k = 0; k < i; k++) t = t * Xf::T(0, -0.2f, 0) * Xf::RX(-0.3f);
      g.add(rig.tail, t, i == 1 ? Color{45, 42, 55, 255} : Color{150, 150, 165, 255}, Mode::Soft);
    }
  }
  if (l.swim) {
    g.add(P_TORUS, B * Xf::T(0, 0.5f * H, 0) * Xf::S(0.78f * l.girth, 0.4f, 0.7f * l.girth), Color{255, 90, 40, 255}, Mode::Soft);
  }
}

}  // namespace cc
