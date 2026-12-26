// Pumpkin Farm Lane: farmhouses, barns and the fixed scenery of the farm. See farm_art.hpp.
// A windy autumn evening: everything that can swing, rock, turn or flap does so with the wind (DrawCtx windX/windZ).
#include "render/places/farm_art.hpp"
#include <cstring>
#include <unordered_map>

namespace cc {

namespace {

Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
float r01(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return (hs(a * 2654435761u ^ hs(b + 0x9e3779b9u ^ hs(c * 40503u + 7u))) & 0xffffff) / 16777216.f; }
uint32_t posKey(V3 p) { return hs((uint32_t)(int)std::floor(p.x * 4.f) * 73856093u ^ (uint32_t)(int)std::floor(p.z * 4.f) * 19349663u); }

const Color kWood = C(156, 116, 80), kWoodDk = C(112, 80, 56), kWoodGrey = C(150, 138, 122);
const Color kHay = C(236, 198, 100), kHayDk = C(198, 154, 68), kIron = C(58, 56, 64), kRope = C(196, 170, 120);
const Color kGlow = C(255, 196, 96), kLeaf = C(84, 138, 60);

// ---------------------------------------------------------------------------------------------------------------- wind
// One smoothed wind for all the farm's moving bits: the direction (vanes), the strength (sails, chimes, rocking chairs)
// and the windmills' sail angle, integrated so a gust speeds the sails up instead of jumping them.
struct WindSt { float last = -1.f, dir = 0.f, mag = 1.5f, sail = 0.f; };
WindSt& windSt(const DrawCtx& c) {
  static WindSt w;
  if (c.time != w.last) {
    float dt = w.last < 0.f ? 0.f : clampf(c.time - w.last, 0.f, 0.1f);
    if (w.last < 0.f || c.time < w.last) { w.dir = std::atan2(c.windX, c.windZ); w.mag = std::sqrt(c.windX * c.windX + c.windZ * c.windZ); }
    w.last = c.time;
    const float mag = std::sqrt(c.windX * c.windX + c.windZ * c.windZ);
    if (mag > 0.05f) w.dir = lerpAngle(w.dir, std::atan2(c.windX, c.windZ), dampT(1.2f, dt));
    w.mag = lerpf(w.mag, mag, dampT(0.8f, dt));
    w.sail += dt * (0.45f + 0.16f * std::min(w.mag, 9.f));
  }
  return w;
}
// the wind as seen in a frame turned by `yaw` (x right, z forward), and its strength 0..1ish
V3 windIn(const DrawCtx& c, float yaw) { const WindSt& w = windSt(c); return rotY(V3{std::sin(w.dir) * w.mag, 0, std::cos(w.dir) * w.mag}, -yaw); }
float windK(const DrawCtx& c) { return clampf(windSt(c).mag / 4.f, 0.3f, 2.2f); }

void shadow(Gfx& g, V3 at, float yaw, float sx, float sz, float a = 0.5f) { g.add(P_DISC, Xf::T(at.x, 0.03f, at.z) * Xf::RY(yaw) * Xf::S(sx, 1, sz), C(0, 0, 0), Mode::Shadow, a); }

// gable roof with real thickness (as on Maple Street): ridge along local x, depth z.
void gableRoof(M& m, float cx, float cy, float cz, float W, float D, float rh, Color roof, Color wallc, int wallMat, float over = 0.55f) {
  float half = D * 0.5f + over;
  float slope = std::sqrt(half * half + rh * rh);
  float ang = std::atan2(rh, half);
  m.mat = wallMat;
  m.prism(cx, cy + rh * 0.5f - 0.02f, cz, D, rh, W - 0.02f, wallc, PI_F * 0.5f);
  m.mat = MAT_ROOF;
  for (int s = -1; s <= 1; s += 2) m.rbox(cx, cy + rh * 0.5f + 0.09f, cz + s * half * 0.5f, W + over * 2.f, 0.17f, slope, 0.06f, roof, 0, s * ang, 0.f);
  m.mat = 0;
}
// a slab in the local x-y plane from (x0,y0) to (x1,y1), `depth` deep along z, lifted half its thickness to the outside (+n)
void slabXY(M& m, float x0, float y0, float x1, float y1, float zc, float depth, float thick, Color col, int mat, float r = 0.05f) {
  float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
  float nx = -dy / len, ny = dx / len;
  if (ny < 0) { nx = -nx; ny = -ny; }
  m.rboxm(mat, (x0 + x1) * 0.5f + nx * thick * 0.5f, (y0 + y1) * 0.5f + ny * thick * 0.5f, zc, len, thick, depth, r, col, 0, 0, std::atan2(dy, dx));
}

void farmWindow(DrawCtx& c, M& m, float x, float y, float z, float w, float h, Color trim, bool lit, int seed, bool curtains, bool peek, bool shutters, Color shutC, bool flowerBox, int lvl) {
  m.rbox(x, y, z, w + 0.26f, h + 0.26f, 0.12f, 0.05f, trim);
  if (lit) m.rboxm(MAT_EMIT, x, y, z + 0.05f, w, h, 0.05f, 0.03f, C(255, 206, 122));
  else {
    m.rboxm(MAT_GLASS, x, y, z + 0.05f, w, h, 0.05f, 0.03f, C(150, 178, 210));
    if (lvl < 2) m.box(x - w * 0.2f, y + h * 0.08f, z + 0.085f, w * 0.12f, h * 0.7f, 0.01f, C(255, 226, 190), 0, 0, 0.35f);   // the evening sky in the glass
  }
  if (curtains && lvl < 2) {
    static const Color cc[4] = {{226, 92, 80, 255}, {246, 214, 120, 255}, {120, 170, 120, 255}, {236, 236, 226, 255}};
    Color cu = cc[seed & 3];
    float cw = w * 0.28f;
    m.rbox(x - w * 0.5f + cw * 0.5f, y, z + 0.08f, cw, h * 0.98f, 0.06f, 0.03f, cu);
    m.rbox(x + w * 0.5f - cw * 0.5f, y, z + 0.08f, cw, h * 0.98f, 0.06f, 0.03f, cu);
    m.rbox(x, y + h * 0.5f - 0.05f, z + 0.09f, w, 0.09f, 0.05f, 0.02f, mulc(cu, 0.8f));
  }
  if (peek && lvl < 2 && !c.nobody) {
    float t = c.time * 0.7f + seed * 1.7f;
    float on = std::fmod(t, 9.f);
    if (on < 5.f) {   // pops up for a few seconds, looks about, ducks away
      float up = smooth(on / 0.4f) * smooth((5.f - on) / 0.4f);
      float lx = std::sin(c.time * 0.9f + seed) * 0.8f;
      drawEyes(c.g, m.base * Xf::T(x, y - h * 0.32f + h * 0.28f * up, z + 0.1f), 0.17f, 0.2f, V2{lx, -0.1f}, V2{lx, -0.1f}, std::fmod(c.time + seed, 3.7f) > 3.55f ? 1.f : 0.f);
    }
  }
  m.rbox(x, y, z + 0.1f, 0.06f, h, 0.05f, 0.02f, trim);
  m.rbox(x, y, z + 0.1f, w, 0.06f, 0.05f, 0.02f, trim);
  m.rbox(x, y - h * 0.5f - 0.1f, z + 0.2f, w + 0.44f, 0.1f, 0.3f, 0.04f, mulc(trim, 0.92f));                       // sill
  if (lvl < 2) m.rbox(x, y + h * 0.5f + 0.18f, z + 0.1f, w + 0.5f, 0.12f, 0.2f, 0.04f, trim);                       // head casing
  if (shutters) for (int s = -1; s <= 1; s += 2) {
    m.rboxm(MAT_WOOD, x + s * (w * 0.5f + 0.36f), y, z + 0.05f, 0.36f, h + 0.18f, 0.07f, 0.03f, shutC);
    if (lvl == 0) for (int k = 0; k < 3; k++) m.box(x + s * (w * 0.5f + 0.36f), y - h * 0.3f + k * h * 0.3f, z + 0.1f, 0.26f, 0.04f, 0.02f, mulc(shutC, 0.78f));
  }
  if (flowerBox) {
    m.rboxm(MAT_WOOD, x, y - h * 0.5f - 0.3f, z + 0.26f, w + 0.2f, 0.28f, 0.32f, 0.05f, kWoodDk);
    if (lvl == 0) for (int i = 0; i < 4; i++) {
      float fx = x - w * 0.42f + i * w * 0.28f;
      m.sph(fx, y - h * 0.5f - 0.12f, z + 0.28f, 0.24f, 0.18f, 0.22f, kLeaf);
      m.sph(fx, y - h * 0.5f - 0.03f, z + 0.3f, 0.14f, (seed + i) % 3 == 0 ? C(250, 170, 50) : ((seed + i) % 3 == 1 ? C(214, 60, 52) : C(250, 220, 90)));   // marigolds and mums
    }
  }
}

// a pumpkin standing at the frame's origin (local +z = its face). Three overlapping lobes read as ribs with the outlines.
void pumpkin(Gfx& g, const Xf& f, float r, Color col, bool carved, bool detail = true) {
  const float cy = r * 0.72f;
  g.add(P_SPHERE, f * Xf::T(0, cy, 0) * Xf::S(r * 2.f, r * 1.46f, r * 2.f), col, Mode::Toon);
  if (detail) {
    g.add(P_SPHERE, f * Xf::T(0, cy, 0) * Xf::S(r * 2.1f, r * 1.4f, r * 1.2f), mulc(col, 0.9f), Mode::Toon);
    g.add(P_SPHERE, f * Xf::T(0, cy, 0) * Xf::S(r * 1.2f, r * 1.4f, r * 2.1f), mulc(col, 0.95f), Mode::Toon);
  }
  g.add(P_CYL, f * Xf::T(r * 0.04f, cy + r * 0.76f, 0) * Xf::RZ(-0.3f) * Xf::S(r * 0.2f, r * 0.42f, r * 0.2f), C(104, 110, 50), Mode::Toon);
  if (carved) {   // a friendly jack-o'-lantern: triangle eyes and a big grin, candle-lit
    const float e = exOf(0, MAT_EMIT); const Color gl = C(255, 200, 84);
    for (int s = -1; s <= 1; s += 2) g.add(P_PRISM, f * Xf::T(s * 0.36f * r, cy + 0.2f * r, 0.92f * r) * Xf::S(0.32f * r, 0.3f * r, 0.16f * r), gl, Mode::Toon, e);
    g.add(P_BOX, f * Xf::T(0, cy - 0.3f * r, 0.9f * r) * Xf::S(0.62f * r, 0.15f * r, 0.16f * r), gl, Mode::Toon, e);
    for (int s = -1; s <= 1; s += 2) g.add(P_BOX, f * Xf::T(s * 0.4f * r, cy - 0.2f * r, 0.88f * r) * Xf::RZ(s * 0.7f) * Xf::S(0.3f * r, 0.13f * r, 0.16f * r), gl, Mode::Toon, e);
    g.add(P_BOX, f * Xf::T(0.06f * r, cy - 0.25f * r, 0.97f * r) * Xf::S(0.12f * r, 0.1f * r, 0.06f * r), col, Mode::Toon);   // one tooth
  }
}

// a weather vane on a spindle: fixed compass arms, an arrow and a rooster that point into the wind
void weatherVane(DrawCtx& c, const Xf& at, float frameYaw, float s, bool rooster, Color metal, bool det) {
  Gfx& g = c.g; const float em = exOf(0, MAT_METAL);
  g.add(P_CYL, at * Xf::T(0, 0.65f * s, 0) * Xf::S(0.06f * s, 1.3f * s, 0.06f * s), kIron, Mode::Toon, em);
  if (det) {
  for (int k = 0; k < 2; k++) g.add(P_BOX, at * Xf::T(0, 0.85f * s, 0) * Xf::RY(k * PI_F * 0.5f + 0.785f) * Xf::S(0.03f * s, 0.03f * s, 0.9f * s), kIron, Mode::Toon, em);
  for (int k = 0; k < 4; k++) g.add(P_SPHERE, at * Xf::T(std::sin(k * PI_F * 0.5f + 0.785f) * 0.46f * s, 0.85f * s, std::cos(k * PI_F * 0.5f + 0.785f) * 0.46f * s) * Xf::S(0.09f * s), metal, Mode::Toon, em);
  g.add(P_SPHERE, at * Xf::T(0, 1.18f * s, 0) * Xf::S(0.13f * s), metal, Mode::Toon, em);
  }
  const WindSt& w = windSt(c);
  const float yaw = w.dir + PI_F - frameYaw + std::sin(c.time * 2.3f + frameYaw) * 0.05f * windK(c);   // the arrow points to where the wind comes from
  const Xf r = at * Xf::T(0, 1.32f * s, 0) * Xf::RY(yaw);
  g.add(P_BOX, r * Xf::S(0.05f * s, 0.05f * s, 1.3f * s), kIron, Mode::Toon, em);
  g.add(P_CONE, r * Xf::T(0, 0, 0.72f * s) * Xf::RX(PI_F * 0.5f) * Xf::S(0.16f * s, 0.24f * s, 0.1f * s), metal, Mode::Toon, em);
  g.add(P_BOX, r * Xf::T(0, 0, -0.62f * s) * Xf::S(0.03f * s, 0.32f * s, 0.32f * s) * Xf::id(), metal, Mode::Toon, em);
  if (!rooster) {   // a little running horse instead
    g.add(P_SPHERE, r * Xf::T(0, 0.3f * s, 0) * Xf::S(0.12f * s, 0.2f * s, 0.5f * s), metal, Mode::Toon, em);
    g.add(P_SPHERE, r * Xf::T(0, 0.48f * s, 0.3f * s) * Xf::S(0.1f * s, 0.18f * s, 0.24f * s), metal, Mode::Toon, em);
    for (int k = 0; k < 2; k++) g.add(P_BOX, r * Xf::T(0, 0.14f * s, (k ? 0.16f : -0.16f) * s) * Xf::RX(k ? 0.5f : -0.5f) * Xf::S(0.04f * s, 0.26f * s, 0.04f * s), metal, Mode::Toon, em);
    return;
  }
  g.add(P_CYL, r * Xf::T(0, 0.12f * s, 0) * Xf::S(0.03f * s, 0.24f * s, 0.03f * s), kIron, Mode::Toon, em);
  g.add(P_SPHERE, r * Xf::T(0, 0.38f * s, -0.02f * s) * Xf::S(0.2f * s, 0.28f * s, 0.4f * s), metal, Mode::Toon, em);   // body
  g.add(P_SPHERE, r * Xf::T(0, 0.6f * s, 0.18f * s) * Xf::S(0.14f * s, 0.18f * s, 0.16f * s), metal, Mode::Toon, em);   // head
  for (int k = 0; k < 3; k++) g.add(P_SPHERE, r * Xf::T(0, 0.71f * s, (0.12f + k * 0.05f) * s) * Xf::S(0.05f * s, 0.09f * s, 0.06f * s), C(214, 52, 44), Mode::Toon);   // comb
  g.add(P_CONE, r * Xf::T(0, 0.6f * s, 0.29f * s) * Xf::RX(PI_F * 0.5f) * Xf::S(0.06f * s, 0.1f * s, 0.05f * s), C(240, 180, 60), Mode::Toon);
  g.add(P_SPHERE, r * Xf::T(0, 0.5f * s, 0.24f * s) * Xf::S(0.04f * s, 0.08f * s, 0.04f * s), C(214, 52, 44), Mode::Toon);   // wattle
  for (int k = 0; k < 3; k++) g.add(P_BOX, r * Xf::T(0, (0.5f + k * 0.04f) * s, -0.28f * s) * Xf::RX(-0.5f - k * 0.45f) * Xf::S(0.04f * s, 0.42f * s, 0.12f * s), metal, Mode::Toon, em);   // tail fan
}

// a hanging lantern (origin = the hook it hangs from), swinging in the wind
void lantern(DrawCtx& c, const Xf& hook, float chain, float s, float seed, bool det = true) {
  Gfx& g = c.g; const float k = windK(c);
  const Xf sw = hook * Xf::RX(std::sin(c.time * 2.1f + seed) * 0.07f * k) * Xf::RZ(std::sin(c.time * 1.7f + seed * 2.f) * 0.06f * k);
  g.add(P_CYL, sw * Xf::T(0, -chain * 0.5f, 0) * Xf::S(0.03f, chain, 0.03f), kIron, Mode::Toon, exOf(0, MAT_METAL));
  const Xf b = sw * Xf::T(0, -chain, 0);
  if (det) g.add(P_HOOP, b * Xf::T(0, -0.05f * s, 0) * Xf::RX(PI_F * 0.5f) * Xf::S(0.2f * s, 0.2f * s, 0.2f * s), kIron, Mode::Toon, exOf(0, MAT_METAL));
  g.add(P_CONE, b * Xf::T(0, -0.18f * s, 0) * Xf::S(0.3f * s, 0.16f * s, 0.3f * s), kIron, Mode::Toon, exOf(0, MAT_METAL));
  g.add(g.rbox(0.2f, 0.1f, 0.2f), b * Xf::T(0, -0.4f * s, 0) * Xf::S(0.2f * s, 0.3f * s, 0.2f * s), kGlow, Mode::Toon, exOf(0, MAT_EMIT));
  if (det) for (int i = 0; i < 4; i++) g.add(P_BOX, b * Xf::T(std::sin(i * 1.571f + 0.785f) * 0.11f * s, -0.4f * s, std::cos(i * 1.571f + 0.785f) * 0.11f * s) * Xf::S(0.03f * s, 0.32f * s, 0.03f * s), kIron, Mode::Toon);
  g.add(P_CYL, b * Xf::T(0, -0.58f * s, 0) * Xf::S(0.26f * s, 0.06f * s, 0.26f * s), kIron, Mode::Toon, exOf(0, MAT_METAL));
  drawBillboard(c, b.apply(V3{0, -0.4f * s, 0}), 1.5f * s, C(255, 190, 110), Mode::Add, c.night ? 0.5f : 0.28f);
}

// ---------------------------------------------------------------------------------------------------------------- farmhouse
// rocking chair on the porch, rocking with the wind (frame origin = floor under its middle, facing +z)
void rockingChair(DrawCtx& c, const Xf& f, Color wood, int seed, bool detail) {
  Gfx& g = c.g; const float k = windK(c);
  const float rock = std::sin(c.time * (1.5f + 0.3f * k) + seed) * (0.05f + 0.06f * k);
  const Xf r = f * Xf::RX(rock);
  M m{g, r, 0, Mode::Toon, MAT_WOOD};
  for (int s = -1; s <= 1; s += 2) {   // curved rockers
    m.rbox(s * 0.26f, 0.05f, 0.f, 0.06f, 0.06f, 0.62f, 0.02f, mulc(wood, 0.85f));
    m.rbox(s * 0.26f, 0.09f, 0.4f, 0.06f, 0.06f, 0.26f, 0.02f, mulc(wood, 0.85f), 0, -0.35f);
    m.rbox(s * 0.26f, 0.09f, -0.4f, 0.06f, 0.06f, 0.26f, 0.02f, mulc(wood, 0.85f), 0, 0.35f);
    for (int z = -1; z <= 1; z += 2) m.rbox(s * 0.26f, 0.28f, z * 0.2f, 0.05f, 0.42f, 0.05f, 0.02f, wood);   // legs
    m.rbox(s * 0.3f, 0.72f, 0.02f, 0.08f, 0.05f, 0.5f, 0.02f, wood);                                     // arms
    m.rbox(s * 0.3f, 0.6f, 0.2f, 0.04f, 0.22f, 0.04f, 0.015f, wood);
  }
  m.rbox(0, 0.5f, 0.f, 0.6f, 0.06f, 0.48f, 0.02f, wood);                                                    // seat
  const Xf bk = r * Xf::T(0, 0.5f, -0.24f) * Xf::RX(-0.22f);
  M b{g, bk, 0, Mode::Toon, MAT_WOOD};
  for (int s = -1; s <= 1; s += 2) b.rbox(s * 0.27f, 0.36f, 0, 0.06f, 0.74f, 0.06f, 0.02f, wood);
  b.rbox(0, 0.72f, 0, 0.62f, 0.1f, 0.06f, 0.03f, wood);
  if (detail) for (int i = 0; i < 4; i++) b.rbox(-0.18f + i * 0.12f, 0.36f, 0, 0.05f, 0.66f, 0.04f, 0.015f, mulc(wood, 0.95f));
  m.mat = 0;
  if (!detail) return;
  if (seed % 2 == 0) {   // a knitted blanket over the back and a cushion
    b.rbox(0.02f, 0.5f, 0.06f, 0.5f, 0.5f, 0.05f, 0.03f, C(196, 64, 52));
    for (int i = 0; i < 3; i++) b.box(0.02f, 0.32f + i * 0.14f, 0.09f, 0.5f, 0.04f, 0.02f, C(246, 214, 120));
    m.rbox(0, 0.57f, 0.02f, 0.5f, 0.09f, 0.42f, 0.05f, C(236, 220, 190));
  }
  if (seed % 3 == 0) {   // a ginger cat asleep on the seat, rocking along
    const Color cat = C(232, 146, 62);
    m.sph(0, 0.66f, 0.04f, 0.42f, 0.24f, 0.36f, cat);
    m.sph(0.15f, 0.72f, 0.12f, 0.2f, 0.18f, 0.2f, cat);
    for (int s = -1; s <= 1; s += 2) m.cone(0.15f + s * 0.06f, 0.83f, 0.12f, 0.07f, 0.09f, 0.06f, cat);
    m.tor(-0.05f, 0.6f, 0.08f, 0.36f, 0.1f, 0.3f, mulc(cat, 0.85f));
    drawEyes(g, r * Xf::T(0.17f, 0.74f, 0.21f), 0.045f, 0.06f, V2{0, 0}, V2{0, 0}, 1.f);
  }
}

void windChime(DrawCtx& c, const Xf& hook, int seed) {
  Gfx& g = c.g; const float k = windK(c);
  g.add(P_CYL, hook * Xf::T(0, -0.15f, 0) * Xf::S(0.015f, 0.3f, 0.015f), kIron, Mode::Toon);
  const Xf top = hook * Xf::T(0, -0.3f, 0) * Xf::RZ(std::sin(c.time * 1.9f + seed) * 0.05f * k);
  g.add(P_CYL, top * Xf::S(0.3f, 0.04f, 0.3f), kWood, Mode::Toon, exOf(0, MAT_WOOD));
  for (int i = 0; i < 5; i++) {
    const float a = i * TAU_F / 5.f, len = 0.32f + 0.07f * i;
    const Xf t = top * Xf::T(std::cos(a) * 0.11f, -0.03f, std::sin(a) * 0.11f) * Xf::RX(std::sin(c.time * (3.1f + i * 0.37f) + i * 2.f) * 0.18f * k) * Xf::RZ(std::sin(c.time * (2.7f + i * 0.41f) + i) * 0.18f * k);
    g.add(P_CYL, t * Xf::T(0, -0.06f, 0) * Xf::S(0.008f, 0.12f, 0.008f), kIron, Mode::Toon);
    g.add(P_CYL, t * Xf::T(0, -0.12f - len * 0.5f, 0) * Xf::S(0.045f, len, 0.045f), i % 2 ? C(196, 202, 214) : C(210, 150, 96), Mode::Toon, exOf(0, MAT_METAL));
  }
  const Xf cl = top * Xf::RX(std::sin(c.time * 2.3f + seed) * 0.25f * k);
  g.add(P_CYL, cl * Xf::T(0, -0.3f, 0) * Xf::S(0.008f, 0.6f, 0.008f), kIron, Mode::Toon);
  g.add(P_SPHERE, cl * Xf::T(0, -0.32f, 0) * Xf::S(0.08f), kWood, Mode::Toon);
  g.add(P_BOX, cl * Xf::T(0, -0.66f, 0) * Xf::S(0.14f, 0.2f, 0.02f), C(220, 120, 60), Mode::Toon);   // the wind catcher
}

// dried corn bundle tied to a porch post (frame on the post's front face)
void cornBundle(Gfx& g, const Xf& f) {
  for (int i = 0; i < 5; i++) {
    const float a = (i - 2) * 0.13f;
    g.add(P_CONE, f * Xf::T(std::sin(a) * 0.5f, 0.55f, 0.04f) * Xf::RZ(-a) * Xf::S(0.14f, 1.2f, 0.06f), i % 2 ? C(214, 178, 96) : C(190, 150, 76), Mode::Toon);
  }
  for (int i = 0; i < 3; i++) {
    static const Color cob[3] = {{184, 64, 44, 255}, {226, 150, 48, 255}, {120, 64, 96, 255}};
    const float a = (i - 1) * 0.28f;
    g.add(P_SPHERE, f * Xf::T(std::sin(a) * 0.12f, -0.2f, 0.1f) * Xf::RZ(a) * Xf::S(0.12f, 0.36f, 0.12f), cob[i], Mode::Toon);
    g.add(P_CONE, f * Xf::T(std::sin(a) * 0.12f, 0.0f, 0.06f) * Xf::RZ(a) * Xf::S(0.16f, 0.3f, 0.06f), C(226, 206, 150), Mode::Toon);
  }
  g.add(P_TORUS, f * Xf::T(0, 0.06f, 0.06f) * Xf::S(0.24f, 0.12f, 0.16f), C(214, 70, 52), Mode::Toon);   // ribbon
}

void farmhouse(DrawCtx& c, const Lot& l, int idx) {
  Gfx& g = c.g;
  const Xf base = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
  M m{g, base, 0, Mode::Toon};
  const float hw = l.hw, hd = l.hd;
  const uint32_t hv = hs((uint32_t)idx * 7919u + 13u);
  const int roofType = (int)(hv % 3);
  const float chimS = (hv >> 3) & 1 ? 1.f : -1.f;
  const bool shut = ((hv >> 5) % 3) != 0;
  const float dist = distXZ(l.center, c.cam);
  const bool det = dist < 58.f, near = dist < 34.f;
  const int lvl = near ? 0 : (det ? 1 : 2);
  const Color wall = l.wall, roof = l.roof, door = l.door, trim = l.trim;
  const Color shutC = mixcol(door, C(50, 60, 54), 0.25f);
  const float pd = 1.9f;                          // the porch sits inside the footprint (everything stays in the lift box)
  const float fz = hd - pd;                       // front wall of the house body
  const float bz = (-hd + fz) * 0.5f, bhd = (fz + hd) * 0.5f;
  const float wallH = clampf(l.hh + 1.0f, 5.0f, 6.0f);
  const float deck = 0.45f;
  shadow(g, l.center, l.yaw, hw * 2.6f, hd * 2.6f);
  // ---- body ----
  m.rboxm(MAT_CONCRETE, 0, 0.3f, bz, hw * 2.f + 0.2f, 0.6f, bhd * 2.f + 0.2f, 0.06f, C(150, 140, 128));
  m.rboxm(MAT_SIDING, 0, 0.6f + (wallH - 0.6f) * 0.5f, bz, hw * 2.f, wallH - 0.6f, bhd * 2.f, 0.08f, wall);
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rbox(sx * hw, wallH * 0.5f + 0.3f, bz + sz * bhd, 0.24f, wallH - 0.5f, 0.24f, 0.05f, trim);
  m.rbox(0, wallH - 0.1f, bz, hw * 2.f + 0.16f, 0.2f, bhd * 2.f + 0.16f, 0.05f, trim);   // frieze under the eaves
  // ---- steep gable roof ----
  const float rh = bhd * 1.15f, over = 0.5f;
  gableRoof(m, 0, wallH + 0.02f, bz, hw * 2.f, bhd * 2.f, rh, roof, wall, MAT_SIDING, over);
  m.rboxm(MAT_ROOF, 0, wallH + rh + 0.12f, bz, hw * 2.f + 1.1f, 0.2f, 0.36f, 0.06f, mulc(roof, 0.82f));
  {   // bargeboards on the gable ends
    const float half = bhd + over, len = std::sqrt(half * half + rh * rh), ang = std::atan2(half, rh);
    for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2)
      m.rbox(sx * (hw + over + 0.03f), wallH + rh * 0.5f + 0.05f, bz + sz * half * 0.5f, 0.1f, len, 0.24f, 0.03f, trim, 0, -sz * ang);
    // a round attic vent in each gable
    if (near) for (int sx = -1; sx <= 1; sx += 2) { m.cyl(sx * (hw + 0.02f), wallH + rh * 0.42f, bz, 0.1f, 0.62f, 0.62f, trim, 0, PI_F * 0.5f); m.cyl(sx * (hw + 0.06f), wallH + rh * 0.42f, bz, 0.06f, 0.44f, 0.44f, C(70, 60, 56), 0, PI_F * 0.5f); }
  }
  // ---- roof variety: a front cross gable or two dormers ----
  if (roofType == 1) {
    M r{g, base * Xf::RY(PI_F * 0.5f), 0, Mode::Toon};
    const float gw = std::min(3.6f, hw * 0.7f), grh = gw * 0.62f;
    gableRoof(r, -(fz - 1.0f), wallH - 0.15f, 0, 2.4f, gw, grh, roof, wall, MAT_SIDING, 0.32f);
    m.rboxm(MAT_SIDING, 0, wallH - 0.3f, fz - 1.0f, gw, 0.5f, 2.38f, 0.04f, wall);
    const float half = gw * 0.5f + 0.32f, len = std::sqrt(half * half + grh * grh), ang = std::atan2(grh, half);
    for (int s = -1; s <= 1; s += 2) m.rbox(s * half * 0.5f, wallH - 0.15f + grh * 0.5f + 0.06f, fz + 0.24f, len, 0.24f, 0.1f, 0.03f, trim, 0, 0, -s * ang);
    farmWindow(c, m, 0, wallH + grh * 0.32f, fz + 0.2f, 0.7f, 0.9f, trim, (hv >> 9) & 1, idx + 3, false, false, false, shutC, false, lvl);
  } else if (roofType == 2) {
    for (int s = -1; s <= 1; s += 2) {
      const float dx = s * hw * 0.48f, dz = fz - 0.9f;
      const float ys = wallH + rh * (bz + bhd + over - dz) / (bhd + over);
      m.rboxm(MAT_SIDING, dx, ys - 0.1f, dz - 0.5f, 1.6f, 1.5f, 1.6f, 0.06f, wall);
      M dm{g, base * Xf::T(dx, ys + 0.62f, dz - 0.5f) * Xf::RY(PI_F * 0.5f), 0, Mode::Toon};
      gableRoof(dm, 0, 0, 0, 1.8f, 1.7f, 0.85f, roof, wall, MAT_SIDING, 0.22f);
      farmWindow(c, m, dx, ys - 0.12f, dz + 0.32f, 0.72f, 0.72f, trim, ((hv >> (10 + s + 1)) & 3) != 0, idx + 7 + s, true, false, false, shutC, false, lvl);
    }
  }
  // ---- chimney with smoke drifting downwind ----
  {
    const float chx = chimS * hw * 0.6f, chz = bz - bhd * 0.25f, top = wallH + rh + 0.9f;
    m.rboxm(MAT_BRICK, chx, (wallH + top) * 0.5f, chz, 0.9f, top - wallH, 0.9f, 0.06f, C(168, 86, 66));
    m.rbox(chx, top + 0.08f, chz, 1.1f, 0.18f, 1.1f, 0.05f, C(120, 108, 100));
    m.rbox(chx, top + 0.28f, chz, 0.5f, 0.24f, 0.5f, 0.04f, C(90, 84, 82));
    const V3 wl = windIn(c, 0.f);
    for (int i = 0; i < 3; i++) {
      const float sm = std::fmod(c.time * 0.45f + idx * 0.37f + i / 3.f, 1.f);
      const V3 p = base.apply(V3{chx, top + 0.5f, chz}) + V3{wl.x * sm * 0.45f, sm * 2.2f, wl.z * sm * 0.45f};
      drawBillboard(c, p, 0.5f + sm * 1.3f, C(232, 226, 226), Mode::Alpha, 0.55f * (1.f - sm) * smooth(sm * 6.f), sm * 2.f + i);
    }
  }
  // ---- weather vane (rooster) on the ridge ----
  weatherVane(c, base * Xf::T(-chimS * hw * 0.42f, wallH + rh + 0.2f, bz), l.yaw, 1.05f, true, C(214, 158, 70), det);
  // ---- upper windows above the porch roof ----
  for (int s = -1; s <= 1; s += 2) {
    const int k = (s + 1) / 2;
    farmWindow(c, m, s * hw * 0.5f, wallH - 0.95f, fz + 0.02f, 1.0f, 1.15f, trim, ((hv >> (14 + k)) & 3) != 0, idx * 3 + k, true, k == (int)(hv & 1) && det, shut, shutC, (hv >> 18) & 1, lvl);
  }
  // ---- the porch: deck, roof on posts, railing, steps ----
  const float pz0 = fz, pz1 = hd + 0.2f;
  m.rboxm(MAT_WOOD, 0, deck - 0.06f, (pz0 + pz1) * 0.5f, hw * 2.f - 0.1f, 0.12f, pz1 - pz0, 0.03f, mixcol(kWood, C(150, 140, 130), 0.3f));
  m.rbox(0, (deck - 0.1f) * 0.5f, pz1 - 0.04f, hw * 2.f - 0.2f, deck - 0.1f, 0.06f, 0.02f, mulc(trim, 0.82f));   // skirt
  if (near) for (int i = 0; i < 10; i++) m.box(-hw + 0.5f + i * (hw * 2.f - 1.f) / 9.f, (deck - 0.1f) * 0.5f, pz1, 0.07f, deck - 0.14f, 0.03f, mulc(trim, 0.7f));
  const float prY0 = 3.1f, prY1 = 2.8f, prz1 = hd + 0.5f;
  m.rboxm(MAT_ROOF, 0, (prY0 + prY1) * 0.5f + 0.1f, (fz + prz1) * 0.5f, hw * 2.f + 0.3f, 0.16f, prz1 - fz + 0.06f, 0.05f, roof, 0, std::atan2(prY0 - prY1, prz1 - fz));
  m.rbox(0, prY1 - 0.04f, prz1 - 0.04f, hw * 2.f + 0.34f, 0.24f, 0.08f, 0.03f, trim);   // fascia
  const float postZ = hd + 0.08f, beamY = 2.6f;
  m.rbox(0, beamY, postZ, hw * 2.f - 0.2f, 0.24f, 0.22f, 0.04f, trim);                  // header beam
  const float px[3] = {1.55f, (1.55f + hw - 0.3f) * 0.5f, hw - 0.3f};
  for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) {
    const float x = s * px[i];
    m.rbox(x, (deck + beamY) * 0.5f, postZ, 0.2f, beamY - deck, 0.2f, 0.05f, trim);
    m.rbox(x, deck + 0.08f, postZ, 0.3f, 0.16f, 0.3f, 0.04f, trim);
    if (near) for (int b = -1; b <= 1; b += 2) m.rbox(x + b * 0.2f, beamY - 0.26f, postZ, 0.4f, 0.07f, 0.07f, 0.02f, trim, 0, 0, b * 0.75f);   // brackets
  }
  for (int s = -1; s <= 1; s += 2) {   // railings: a gap in the middle for the steps
    const float x0 = 1.65f, x1 = hw - 0.4f, cx = s * (x0 + x1) * 0.5f;
    m.rbox(cx, deck + 0.82f, postZ, x1 - x0, 0.08f, 0.14f, 0.03f, trim);
    m.rbox(cx, deck + 0.14f, postZ, x1 - x0, 0.06f, 0.08f, 0.02f, trim);
    if (near) { const int nb = (int)((x1 - x0) / 0.26f); for (int b = 1; b < nb; b++) m.box(s * (x0 + b * (x1 - x0) / nb), deck + 0.48f, postZ, 0.05f, 0.66f, 0.05f, trim); }
    else if (det) m.box(cx, deck + 0.48f, postZ, x1 - x0, 0.62f, 0.03f, mulc(trim, 0.9f));
    // and along the porch ends
    const float sx = s * (hw - 0.3f), z0 = fz + 0.1f, z1 = postZ - 0.12f;
    m.rbox(sx, deck + 0.82f, (z0 + z1) * 0.5f, 0.14f, 0.08f, z1 - z0, 0.03f, trim);
    if (near) for (int b = 1; b < 7; b++) m.box(sx, deck + 0.48f, z0 + b * (z1 - z0) / 7.f, 0.05f, 0.66f, 0.05f, trim);
    else if (det) m.box(sx, deck + 0.48f, (z0 + z1) * 0.5f, 0.03f, 0.62f, z1 - z0, mulc(trim, 0.9f));
  }
  m.rboxm(MAT_WOOD, 0, 0.3f * 0.5f, hd + 0.34f, 2.9f, 0.3f, 0.3f, 0.03f, kWood);    // two low steps (the neighbour stands just past them)
  m.rboxm(MAT_WOOD, 0, 0.15f * 0.5f, hd + 0.62f, 2.9f, 0.15f, 0.28f, 0.03f, mulc(kWood, 0.94f));
  // pumpkins on the steps and the porch edge, one of them carved
  {
    const Color pc[3] = {C(240, 128, 30), C(250, 150, 50), C(226, 110, 26)};
    pumpkin(g, base * Xf::T(1.15f, 0.3f, hd + 0.36f) * Xf::RY(0.2f), 0.26f, pc[0], true, near);
    pumpkin(g, base * Xf::T(-1.2f, 0.3f, hd + 0.36f) * Xf::RY(-0.4f), 0.22f, pc[1], (hv >> 20) & 1, near);
    pumpkin(g, base * Xf::T(1.25f, deck, hd - 0.05f) * Xf::RY(1.f), 0.17f, pc[2], false, near);
    if (near) { pumpkin(g, base * Xf::T(-1.05f, 0.15f, hd + 0.62f), 0.12f, C(236, 226, 206), false, det); pumpkin(g, base * Xf::T(1.4f, 0.15f, hd + 0.66f) * Xf::RY(2.f), 0.13f, pc[2], false, det); }
  }
  // ---- door with a screen door that the wind tugs at ----
  m.rbox(0, deck + 1.12f, fz + 0.05f, 1.36f, 2.3f, 0.14f, 0.05f, trim);
  m.rboxm(MAT_WOOD, 0, deck + 1.04f, fz + 0.1f, 1.04f, 2.04f, 0.1f, 0.04f, door);
  m.rboxm(MAT_EMIT, 0, deck + 1.62f, fz + 0.16f, 0.64f, 0.56f, 0.04f, 0.02f, C(255, 210, 130));
  if (near) for (int j = 0; j < 2; j++) m.rbox(0, deck + 0.36f + j * 0.46f, fz + 0.17f, 0.74f, 0.34f, 0.04f, 0.03f, mulc(door, 0.82f));
  m.rbox(0, deck + 2.36f, fz + 0.12f, 1.2f, 0.16f, 0.18f, 0.04f, trim);
  if (det) {
    const float k = windK(c);
    const float swing = 0.12f + 0.1f * k + std::sin(c.time * 1.4f + idx) * 0.08f * k + std::max(0.f, std::sin(c.time * 0.31f + idx)) * 0.25f * k;
    M sd{g, base * Xf::T(-0.54f, deck, fz + 0.2f) * Xf::RY(-swing), 0, Mode::Toon};
    const Color sc = mulc(trim, 0.95f);
    sd.rbox(0.03f, 1.0f, 0, 0.07f, 2.0f, 0.05f, 0.02f, sc); sd.rbox(1.05f, 1.0f, 0, 0.07f, 2.0f, 0.05f, 0.02f, sc);
    sd.rbox(0.54f, 1.98f, 0, 1.08f, 0.07f, 0.05f, 0.02f, sc); sd.rbox(0.54f, 0.06f, 0, 1.08f, 0.1f, 0.05f, 0.02f, sc);
    sd.rbox(0.54f, 0.95f, 0, 1.08f, 0.07f, 0.05f, 0.02f, sc);
    g.add(P_BOX, sd.base * Xf::T(0.54f, 1.0f, 0) * Xf::S(1.0f, 1.9f, 0.01f), C(60, 66, 72), Mode::Glass, 0.35f);
    sd.sph(0.95f, 1.0f, 0.06f, 0.06f, kIron);
  }
  // ---- ground floor windows under the porch, the rocking chair, a milk churn, lanterns, chime, corn, name board ----
  for (int s = -1; s <= 1; s += 2) {
    const int k = (s + 1) / 2;
    farmWindow(c, m, s * hw * 0.55f, deck + 1.35f, fz + 0.02f, 1.15f, 1.4f, trim, ((hv >> (22 + k)) & 3) != 0, idx * 5 + k, true, false, false, shutC, false, lvl);
  }
  const float chairX = (hv & 2 ? 1.f : -1.f) * (hw * 0.55f);
  if (dist < 46.f) rockingChair(c, base * Xf::T(chairX, deck, fz + 0.75f) * Xf::RY(-chairX * 0.06f), mixcol(kWood, trim, 0.25f), idx, near);
  if (near) {
    m.mat = MAT_METAL;
    m.cyl(-chairX * 0.3f, deck + 0.34f, fz + 0.38f, 0.38f, 0.6f, 0.38f, C(190, 196, 204));
    m.cyl(-chairX * 0.3f, deck + 0.72f, fz + 0.38f, 0.26f, 0.2f, 0.26f, C(176, 182, 190));
    m.mat = 0;
    m.tor(-chairX * 0.3f, deck + 0.86f, fz + 0.38f, 0.2f, 0.06f, 0.2f, kIron);
  }
  for (int s = -1; s <= 1; s += 2) lantern(c, base * Xf::T(s * 0.95f, beamY - 0.12f, postZ), 0.24f, 1.f, idx + s, near);
  if (near) windChime(c, base * Xf::T(-chairX / std::fabs(chairX) * (hw - 1.1f), beamY - 0.12f, postZ), idx);
  if (det) for (int s = -1; s <= 1; s += 2) cornBundle(g, base * Xf::T(s * 1.55f, deck + 1.05f, postZ + 0.12f) * Xf::RZ(s * 0.06f));
  if (det) {   // the family name board hanging under the porch roof (pictures, nothing to read)
    const Xf nb = base * Xf::T(0, beamY - 0.12f, postZ + 0.02f) * Xf::RX(std::sin(c.time * 1.8f + idx) * 0.06f * windK(c));
    for (int s = -1; s <= 1; s += 2) g.add(P_CYL, nb * Xf::T(s * 0.32f, -0.08f, 0) * Xf::S(0.015f, 0.16f, 0.015f), kIron, Mode::Toon);
    g.add(g.rbox(0.1f, 0.2f, 0.3f), nb * Xf::T(0, -0.3f, 0) * Xf::S(0.96f, 0.3f, 0.06f), C(236, 220, 184), Mode::Toon, exOf(0, MAT_WOOD));
    g.add(P_SPHERE, nb * Xf::T(-0.3f, -0.3f, 0.04f) * Xf::S(0.18f, 0.15f, 0.04f), C(240, 128, 30), Mode::Toon);
    for (int i = 0; i < 3; i++) g.add(P_BOX, nb * Xf::T(-0.02f + i * 0.14f, -0.3f + (i % 2) * 0.03f, 0.04f) * Xf::S(0.11f, 0.04f, 0.02f), C(96, 60, 44), Mode::Toon);
  }
  // ---- side windows (seen when driving past at an angle) ----
  for (int s = -1; s <= 1; s += 2) {
    M sm{g, base * Xf::T(s * hw, 0, bz) * Xf::RY(s * PI_F * 0.5f), 0, Mode::Toon};
    farmWindow(c, sm, 0, 1.9f, 0.03f, 1.0f, 1.25f, trim, ((hv >> (26 + (s + 1) / 2)) & 1) != 0, idx + 11 + s, near, false, shut, shutC, false, lvl);
    if (near) farmWindow(c, sm, 0, wallH - 1.0f, 0.03f, 0.9f, 1.0f, trim, false, idx + 13 + s, true, false, false, shutC, false, lvl);
  }
}

// ---------------------------------------------------------------------------------------------------------------- barn
// sliding barn door leaf: board panel with a white frame and X brace. Frame origin at the leaf's bottom centre.
void barnLeaf(M& m, float w, float h, Color panel, Color trim, bool det) {
  m.rboxm(MAT_WOOD, 0, h * 0.5f, 0, w, h, 0.12f, 0.03f, panel);
  if (det) for (int i = 1; i < 5; i++) m.box(-w * 0.5f + i * w / 5.f, h * 0.5f, 0.065f, 0.04f, h - 0.1f, 0.01f, mulc(panel, 0.8f));
  m.rbox(-w * 0.5f + 0.08f, h * 0.5f, 0.08f, 0.16f, h, 0.06f, 0.02f, trim);
  m.rbox(w * 0.5f - 0.08f, h * 0.5f, 0.08f, 0.16f, h, 0.06f, 0.02f, trim);
  m.rbox(0, h - 0.08f, 0.08f, w, 0.16f, 0.06f, 0.02f, trim);
  m.rbox(0, 0.08f, 0.08f, w, 0.16f, 0.06f, 0.02f, trim);
  m.rbox(0, h * 0.5f, 0.08f, w, 0.14f, 0.06f, 0.02f, trim);
  const float iw = w - 0.3f, ih = h * 0.5f - 0.2f, dl = std::sqrt(iw * iw + ih * ih), a = std::atan2(ih, iw);
  for (int half = 0; half < 2; half++) {
    const float cy = half ? h * 0.75f - 0.02f : h * 0.25f + 0.02f;
    for (int s = -1; s <= 1; s += 2) m.rbox(0, cy, 0.085f, dl, 0.13f, 0.05f, 0.02f, trim, 0, 0, s * a);
  }
}

void barn(DrawCtx& c, const Lot& l, int idx) {
  Gfx& g = c.g;
  const Xf base = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
  M m{g, base, 0, Mode::Toon};
  const float hw = l.hw, hd = l.hd;
  const uint32_t hv = hs((uint32_t)idx * 104729u + 7u);
  const float dist = distXZ(l.center, c.cam);
  const bool det = dist < 75.f, near = dist < 40.f;
  const Color wall = l.wall, roof = l.roof;
  const bool white = wall.r > 200 && wall.g > 200;
  const Color trim = white ? C(176, 52, 44) : l.trim;
  const Color inside = C(54, 38, 30);
  const float wallTop = l.hh * 0.66f;                    // side walls: the gambrel does the rest
  const float k = 0.5f, kx = k * hw, lr = (1.f - k) * hw * 1.1f, ur = kx * 0.52f;
  const float peak = wallTop + lr + ur, over = 0.45f;
  shadow(g, l.center, l.yaw, hw * 2.6f, hd * 2.6f);
  // ---- body and the gambrel ends ----
  m.rboxm(MAT_CONCRETE, 0, 0.25f, 0, hw * 2.f + 0.2f, 0.5f, hd * 2.f + 0.2f, 0.06f, C(146, 140, 132));
  m.rboxm(MAT_WOOD, 0, 0.5f + (wallTop - 0.5f) * 0.5f, 0, hw * 2.f, wallTop - 0.5f, hd * 2.f, 0.08f, wall);
  m.rboxm(MAT_WOOD, 0, wallTop + lr * 0.5f - 0.01f, 0, kx * 2.f, lr, hd * 2.f - 0.02f, 0.02f, wall);
  for (int s = -1; s <= 1; s += 2) { m.mat = MAT_WOOD; m.wedge(s * (hw + kx) * 0.5f, wallTop + lr * 0.5f - 0.01f, 0, hd * 2.f - 0.02f, lr, hw - kx, wall, -s * PI_F * 0.5f); }
  m.mat = MAT_WOOD; m.prism(0, wallTop + lr + ur * 0.5f - 0.02f, 0, kx * 2.f, ur, hd * 2.f - 0.02f, wall); m.mat = 0;
  // roof slabs (lower steep, upper shallow), white trim along the front and back edges, ridge cap
  const float ox = (hw - kx), oy = lr, ol = std::sqrt(ox * ox + oy * oy);
  const float ex = hw + ox / ol * over, ey = wallTop - oy / ol * over;
  for (int s = -1; s <= 1; s += 2) {
    slabXY(m, s * ex, ey, s * kx, wallTop + lr, 0, hd * 2.f + over * 2.f, 0.2f, roof, MAT_ROOF);
    slabXY(m, s * (kx + 0.06f), wallTop + lr - 0.03f, 0, peak + 0.05f, 0, hd * 2.f + over * 2.f, 0.2f, roof, MAT_ROOF);
    for (int e = -1; e <= 1; e += 2) {
      if (e < 0 && !near) continue;
      slabXY(m, s * ex, ey, s * kx, wallTop + lr, e * (hd + over - 0.03f), 0.12f, 0.3f, trim, 0, 0.03f);
      slabXY(m, s * (kx + 0.06f), wallTop + lr - 0.03f, 0, peak + 0.05f, e * (hd + over - 0.03f), 0.12f, 0.3f, trim, 0, 0.03f);
    }
  }
  m.rboxm(MAT_ROOF, 0, peak + 0.2f, 0, 0.4f, 0.16f, hd * 2.f + over * 2.f + 0.1f, 0.05f, mulc(roof, 0.8f));
  // corner trim
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rbox(sx * hw, wallTop * 0.5f + 0.25f, sz * hd, 0.26f, wallTop - 0.5f, 0.26f, 0.05f, trim);
  m.rbox(0, wallTop + 0.02f, hd + 0.02f, hw * 2.f, 0.2f, 0.1f, 0.03f, trim);   // band where the gambrel starts
  // board-and-batten on the front
  if (near) for (int i = 0; i < 14; i++) { const float x = -hw + (i + 0.5f) * hw * 2.f / 14.f; m.box(x, wallTop * 0.5f + 0.25f, hd + 0.02f, 0.07f, wallTop - 0.55f, 0.04f, mulc(wall, 0.84f)); }
  // ---- big sliding doors ----
  const float dw = std::min(5.0f, hw * 0.72f), dh = std::min(wallTop - 0.25f, 3.9f);
  const float open = ((hv >> 2) & 3) == 0 ? 0.55f + 0.08f * std::sin(c.time * 0.7f + idx) : 0.f;   // some barns stand a little open
  m.rbox(0, 0.5f + (dh - 0.5f) * 0.5f, hd + 0.01f, dw, dh - 0.5f, 0.06f, 0.02f, inside);
  m.rbox(0, dh + 0.42f, hd + 0.12f, dw * 2.f + 0.6f, 0.12f, 0.12f, 0.02f, kIron);       // the track
  for (int s = -1; s <= 1; s += 2) {
    const float lx = s * (dw * 0.25f + (s > 0 ? open : 0.f));
    M lf{g, base * Xf::T(lx, 0.5f, hd + 0.18f), 0, Mode::Toon};
    barnLeaf(lf, dw * 0.5f, dh - 0.5f + 0.25f, mulc(wall, 0.92f), trim, near);
    for (int r = -1; r <= 1; r += 2) lf.sph(r * dw * 0.18f, dh - 0.07f, -0.02f, 0.14f, kIron);
  }
  if (open > 0.f && det && !c.nobody) {   // somebody in there is watching you
    const float t = c.time * 0.8f + idx;
    drawEyes(g, base * Xf::T(dw * 0.25f - 0.2f + open * 0.5f, 1.9f, hd + 0.08f), 0.17f, 0.22f, V2{std::sin(t) * 0.7f, 0}, V2{std::sin(t) * 0.7f, 0}, std::fmod(t, 4.1f) > 3.95f ? 1.f : 0.f);
  }
  m.rbox(0, dh + 0.75f, hd + 0.1f, dw + 0.5f, 0.24f, 0.14f, 0.03f, trim);   // header over the doors
  lantern(c, base * Xf::T(0, dh + 1.3f, hd + 0.62f), 0.12f, 1.1f, idx * 1.3f, near);
  m.rbox(0, dh + 1.24f, hd + 0.32f, 0.08f, 0.08f, 0.66f, 0.02f, kIron);   // its bracket
  m.rbox(0, dh + 1.15f, hd + 0.05f, 0.24f, 0.36f, 0.06f, 0.02f, kIron);
  // ---- hay loft door with hay poking out, an owl or a cat, the pulley beam with a swinging bale ----
  const float ly = wallTop + lr * 0.48f, lw = std::min(2.2f, kx * 0.75f), lh = std::min(2.0f, lr * 0.7f);
  m.rbox(0, ly, hd + 0.04f, lw + 0.3f, lh + 0.3f, 0.1f, 0.03f, trim);
  m.rbox(0, ly, hd + 0.07f, lw, lh, 0.06f, 0.02f, inside);
  {
    const float sway = std::sin(c.time * 1.1f + idx) * 0.06f * windK(c);
    for (int s = -1; s <= 1; s += 2) {
      M dl{g, base * Xf::T(s * lw * 0.5f, ly - lh * 0.5f, hd + 0.12f) * Xf::RY(s * (1.25f + sway * s)), 0, Mode::Toon};
      dl.rboxm(MAT_WOOD, -s * lw * 0.25f, lh * 0.5f, 0, lw * 0.5f, lh, 0.08f, 0.02f, mulc(wall, 0.92f));
      dl.rbox(-s * lw * 0.25f, lh * 0.5f, s * 0.05f, std::sqrt(lw * lw * 0.25f + lh * lh) - 0.2f, 0.1f, 0.04f, 0.02f, trim, 0, 0, s * std::atan2(lh, lw * 0.5f));
      dl.rbox(-s * lw * 0.25f, lh * 0.5f, s * 0.05f, lw * 0.5f, lh, 0.03f, 0.02f, trim);
    }
  }
  for (int i = 0; i < 7; i++) {   // hay spilling over the sill
    const float x = -lw * 0.4f + i * lw * 0.8f / 6.f, yy = ly - lh * 0.5f + 0.12f + 0.06f * (i % 3);
    m.sph(x, yy, hd + 0.2f + 0.05f * (i % 2), 0.5f, 0.3f, 0.36f, i % 2 ? kHay : kHayDk);
    if (near) m.box(x + 0.08f, yy + 0.06f, hd + 0.4f, 0.03f, 0.03f, 0.5f, kHay, 0.3f * (i - 3), -0.2f);
  }
  if (det) {
    const int who = (int)((hv >> 6) % 3);
    const Xf a = base * Xf::T(lw * 0.18f, ly - lh * 0.5f + 0.22f, hd + 0.14f);
    if (who == 0) {   // an owl, blinking slowly
      const Color ow = C(150, 112, 76);
      g.add(P_SPHERE, a * Xf::T(0, 0.38f, 0) * Xf::S(0.5f, 0.66f, 0.44f), ow, Mode::Toon);
      g.add(P_SPHERE, a * Xf::T(0, 0.42f, 0.14f) * Xf::S(0.36f, 0.42f, 0.2f), C(232, 214, 180), Mode::Toon);
      for (int s = -1; s <= 1; s += 2) g.add(P_CONE, a * Xf::T(s * 0.15f, 0.76f, 0) * Xf::RZ(-s * 0.4f) * Xf::S(0.1f, 0.18f, 0.08f), ow, Mode::Toon);
      g.add(P_CONE, a * Xf::T(0, 0.46f, 0.26f) * Xf::RX(PI_F) * Xf::S(0.06f, 0.08f, 0.05f), C(236, 180, 60), Mode::Toon);
      drawEyes(g, a * Xf::T(0, 0.58f, 0.21f), 0.1f, 0.12f, V2{std::sin(c.time * 0.5f + idx) * 0.6f, 0}, V2{std::sin(c.time * 0.5f + idx) * 0.6f, 0}, std::fmod(c.time * 0.6f + idx, 5.f) > 4.5f ? 1.f : 0.2f);
    } else if (who == 1) {   // a black cat with big eyes
      const Color ct = C(46, 44, 54);
      g.add(P_SPHERE, a * Xf::T(0, 0.26f, 0) * Xf::S(0.4f, 0.46f, 0.36f), ct, Mode::Toon);
      g.add(P_SPHERE, a * Xf::T(0, 0.58f, 0.06f) * Xf::S(0.32f, 0.28f, 0.28f), ct, Mode::Toon);
      for (int s = -1; s <= 1; s += 2) g.add(P_CONE, a * Xf::T(s * 0.1f, 0.75f, 0.04f) * Xf::S(0.1f, 0.14f, 0.08f), ct, Mode::Toon);
      g.add(P_TORUS, a * Xf::T(0.22f, 0.1f, 0.1f) * Xf::RZ(1.2f + std::sin(c.time * 2.f + idx) * 0.3f) * Xf::S(0.3f, 0.12f, 0.3f), ct, Mode::Toon);
      drawEyes(g, a * Xf::T(0, 0.6f, 0.2f), 0.09f, 0.12f, V2{std::sin(c.time * 0.7f + idx) * 0.7f, 0}, V2{std::sin(c.time * 0.7f + idx) * 0.7f, 0}, std::fmod(c.time * 0.5f + idx, 3.3f) > 3.15f ? 1.f : 0.f);
    }
  }
  {   // the hay hood and pulley beam up at the peak
    const float by = peak - 0.5f;
    m.rboxm(MAT_WOOD, 0, by, hd + 0.7f, 0.24f, 0.24f, 1.8f, 0.03f, kWoodDk);
    m.mat = MAT_ROOF; m.prism(0, by + 0.38f, hd + 0.75f, 0.9f, 0.5f, 1.9f, roof); m.mat = 0;
    m.tor(0, by - 0.22f, hd + 1.45f, 0.36f, 0.36f, 0.12f, kIron, 0, PI_F * 0.5f);
    const float k = windK(c);
    const Xf rp = base * Xf::T(0, by - 0.25f, hd + 1.45f) * Xf::RX(std::sin(c.time * 1.3f + idx) * 0.08f * k) * Xf::RZ(std::sin(c.time * 0.9f + idx * 2.f) * 0.07f * k);
    const float rl = std::max(1.2f, by - ly - 0.5f);
    g.add(P_CYL, rp * Xf::T(0, -rl * 0.5f, 0) * Xf::S(0.04f, rl, 0.04f), kRope, Mode::Toon);
    g.add(P_TORUS, rp * Xf::T(0, -rl - 0.08f, 0) * Xf::RX(PI_F * 0.5f) * Xf::S(0.18f, 0.18f, 0.18f), kIron, Mode::Toon, exOf(0, MAT_METAL));
    if ((hv >> 9) & 1) {   // a bale on the hook
      g.add(g.rbox(0.1f, 0.12f, 0.1f), rp * Xf::T(0, -rl - 0.5f, 0) * Xf::S(0.9f, 0.5f, 0.55f), kHay, Mode::Toon);
      for (int s = -1; s <= 1; s += 2) g.add(P_BOX, rp * Xf::T(s * 0.22f, -rl - 0.5f, 0) * Xf::S(0.03f, 0.52f, 0.57f), C(150, 100, 60), Mode::Toon);
    }
  }
  if ((hv >> 11) & 1) {   // a barn star above the doors
    const Xf st = base * Xf::T(0, wallTop - 0.65f, hd + 0.1f);
    for (int i = 0; i < 5; i++) g.add(P_CONE, st * Xf::RZ(i * TAU_F / 5.f) * Xf::T(0, 0.26f, 0) * Xf::S(0.3f, 0.5f, 0.06f), C(236, 202, 90), Mode::Toon, exOf(0, MAT_METAL));
    g.add(P_CYL, st * Xf::RX(PI_F * 0.5f) * Xf::S(0.34f, 0.08f, 0.34f), C(236, 202, 90), Mode::Toon, exOf(0, MAT_METAL));
  } else if (det) {   // or a round vent
    m.cyl(0, peak - 1.5f, hd + 0.04f, 0.9f, 0.1f, 0.9f, trim, PI_F * 0.5f);
    m.cyl(0, peak - 1.5f, hd + 0.08f, 0.68f, 0.08f, 0.68f, inside, PI_F * 0.5f);
    for (int i = 0; i < 3; i++) m.box(0, peak - 1.68f + i * 0.18f, hd + 0.12f, 0.6f, 0.06f, 0.04f, mulc(wall, 0.9f));
  }
  // ---- cupola with a little weather vane ----
  {
    const float cy = peak + 0.15f;
    m.rboxm(MAT_WOOD, 0, cy + 0.6f, 0, 1.5f, 1.2f, 1.5f, 0.04f, mulc(wall, 1.02f));
    if (near) for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; i++) {
      m.box(0, cy + 0.36f + i * 0.17f, s * 0.77f, 1.0f, 0.06f, 0.04f, C(236, 232, 222), 0, s * 0.4f);
      m.box(s * 0.77f, cy + 0.36f + i * 0.17f, 0, 0.04f, 0.06f, 1.0f, C(236, 232, 222), 0, 0, -s * 0.4f);
    }
    for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rbox(sx * 0.72f, cy + 0.6f, sz * 0.72f, 0.14f, 1.2f, 0.14f, 0.03f, trim);
    m.mat = MAT_ROOF;
    m.prism(0, cy + 1.55f, 0, 2.0f, 0.75f, 2.0f, roof);
    m.prism(0, cy + 1.55f, 0, 2.0f, 0.75f, 2.0f, roof, PI_F * 0.5f);
    m.mat = 0;
    weatherVane(c, base * Xf::T(0, cy + 1.9f, 0), l.yaw, 1.1f, (hv >> 13) & 1, C(60, 60, 66), det);
  }
  // ---- side windows and a lean-to shed on some ----
  for (int s = -1; s <= 1; s += 2) for (int i = -1; i <= 1; i += 2) {
    M sm{g, base * Xf::T(s * hw, 0, i * hd * 0.45f) * Xf::RY(s * PI_F * 0.5f), 0, Mode::Toon};
    farmWindow(c, sm, 0, wallTop * 0.62f, 0.04f, 0.8f, 0.8f, trim, ((hv >> (14 + i + s + 2)) & 3) == 0, idx + i, false, false, false, trim, false, near ? 0 : (det ? 1 : 2));
  }
  if ((hv >> 18) & 1) {
    const float sx = ((hv >> 19) & 1) ? 1.f : -1.f, sw = 3.2f, shd = hd * 0.7f, h0 = wallTop - 0.3f, h1 = 2.5f;
    const float cx = sx * (hw + sw * 0.5f);
    m.rboxm(MAT_WOOD, sx * (hw + sw - 0.12f), h1 * 0.5f, 0, 0.24f, h1, shd * 2.f, 0.04f, mulc(wall, 0.95f));
    m.rboxm(MAT_WOOD, cx, (h1 + h0) * 0.25f, -shd + 0.12f, sw, (h1 + h0) * 0.5f, 0.24f, 0.04f, mulc(wall, 0.95f));
    m.rbox(cx, 0.06f + 0.02f, 0, sw, 0.04f, shd * 2.f, 0.02f, C(90, 70, 52));
    slabXY(m, sx * (hw - 0.1f), h0 + 0.05f, sx * (hw + sw + 0.4f), h1 - 0.12f, 0, shd * 2.f + 0.5f, 0.16f, roof, MAT_ROOF);
    m.rbox(sx * (hw + sw - 0.12f), h1 * 0.5f, shd - 0.12f, 0.2f, h1, 0.2f, 0.04f, trim);
    m.rbox(cx, h1 + 0.1f + (h0 - h1) * 0.08f, shd + 0.12f, sw, 0.16f, 0.12f, 0.03f, trim);
    m.rbox(cx, (h1 + h0) * 0.25f, shd - 0.3f, sw - 0.3f, (h1 + h0) * 0.5f - 0.2f, 0.04f, 0.02f, inside, 0, 0);
    if (near) for (int i = 0; i < 9; i++) {   // stacked firewood
      const float x = cx - sx * 0.6f + (i % 3) * 0.34f * sx, y = 0.2f + (i / 3) * 0.33f;
      m.cyl(x, y, shd - 0.6f, 0.32f, 1.1f, 0.32f, i % 2 ? C(150, 104, 70) : C(170, 124, 84), PI_F * 0.5f);
    }
  }
  // ---- hay on the ground in front of the doors, a bale against the wall ----
  for (int i = 0; i < 8; i++) {   // loose hay, wisps lifting in the wind
    const float x = -1.5f + r01(idx, i) * 3.f, z = hd + 0.6f + r01(idx, i, 2) * 1.5f;
    m.sph(x, 0.07f, z, 0.7f + 0.5f * r01(idx, i, 3), 0.16f, 0.5f + 0.4f * r01(idx, i, 4), i % 2 ? C(242, 212, 124) : C(228, 190, 100));
    if (near) for (int k = 0; k < 2; k++) m.box(x + (k - 0.5f) * 0.3f, 0.14f, z, 0.03f, 0.03f, 0.55f, C(246, 222, 140), r01(idx, i, 5 + k) * 6.f, std::sin(c.time * 5.f + i + k) * 0.15f * windK(c) - 0.1f);
  }
  for (int s = -1; s <= 1; s += 2) if (((hv >> (20 + s + 1)) & 1) && det) {
    const float x = s * (dw * 0.5f + 1.1f);
    m.rbox(x, 0.32f, hd + 0.3f, 1.1f, 0.56f, 0.55f, 0.08f, kHay);
    for (int b = -1; b <= 1; b += 2) m.box(x + b * 0.28f, 0.32f, hd + 0.3f, 0.03f, 0.58f, 0.57f, C(150, 100, 60));
  }
}

// ---------------------------------------------------------------------------------------------------------------- props
void hayStack(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g; const float sc = p.scale;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw) * Xf::S(sc);
  M m{g, b, 0, Mode::Toon};
  const Color hay = p.col, dk = mulc(p.col, 0.82f), lt = mixcol(p.col, C(255, 240, 180), 0.3f);
  const bool det = distXZ(p.pos, c.cam) < 50.f;
  const V3 wl = windIn(c, p.yaw);
  switch (p.variant % 3) {
    case 0: {   // a big domed haystack with a pitchfork stuck in it
      shadow(g, p.pos, p.yaw, 4.6f * sc, 4.6f * sc);
      m.cyl(0, 0.7f, 0, 3.9f, 1.4f, 3.9f, dk);
      m.dome(0, 1.38f, 0, 3.9f, 3.6f, 3.9f, mixcol(hay, lt, 0.4f));
      m.sph(0, 2.9f, 0, 1.2f, 0.7f, 1.2f, lt);
      m.sph(0.1f, 3.25f, 0, 0.5f, 0.4f, 0.5f, hay);
      m.tor(0, 1.4f, 0, 4.1f, 0.6f, 4.1f, dk);    // the skirt where the dome sits on the base
      if (det) for (int i = 0; i < 10; i++) {   // loose straws fluttering
        const float a = i * 0.63f + p.sway, y = 0.6f + (i % 4) * 0.6f, rr = 1.95f - (y > 1.4f ? (y - 1.4f) * 0.45f : 0.f);
        const float fl = std::sin(c.time * 6.f + i) * 0.25f;
        m.box(std::cos(a) * rr, y, std::sin(a) * rr, 0.04f, 0.04f, 0.7f, lt, -a + PI_F * 0.5f + fl, 0.3f);
      }
      // the pitchfork
      const Xf pf = b * Xf::T(1.1f, 2.2f, 0.9f) * Xf::RY(0.7f) * Xf::RX(0.5f);
      g.add(P_CYL, pf * Xf::T(0, 0.9f, 0) * Xf::S(0.07f, 2.0f, 0.07f), kWood, Mode::Toon, exOf(0, MAT_WOOD));
      g.add(P_CYL, pf * Xf::T(0, -0.1f, 0) * Xf::S(0.11f, 0.2f, 0.11f), kIron, Mode::Toon, exOf(0, MAT_METAL));
      g.add(P_BOX, pf * Xf::T(0, -0.22f, 0) * Xf::S(0.42f, 0.06f, 0.06f), kIron, Mode::Toon, exOf(0, MAT_METAL));
      break; }
    case 1: {   // a little pyramid of square bales tied with twine
      shadow(g, p.pos, p.yaw, 4.2f * sc, 2.4f * sc);
      int n = 0;
      for (int row = 0; row < 3; row++) for (int i = 0; i < 3 - row; i++, n++) {
        const float x = (i - (2 - row) * 0.5f) * 1.24f + (r01(n, (uint32_t)(int)(p.sway * 10.f)) - 0.5f) * 0.1f, y = 0.32f + row * 0.62f;
        const float yaw = (r01(n, 3) - 0.5f) * 0.12f;
        m.rbox(x, y, 0, 1.2f, 0.62f, 0.7f, 0.1f, n % 2 ? hay : mixcol(hay, dk, 0.4f), yaw);
        for (int t = -1; t <= 1; t += 2) m.box(x + t * 0.3f, y, 0, 0.04f, 0.64f, 0.72f, C(150, 100, 60), yaw);
        if (det) m.box(x - 0.45f, y + 0.31f, 0.3f, 0.03f, 0.03f, 0.5f, lt, 0.8f + n, 0.2f);
      }
      break; }
    default: {   // three round bales in a row, one wrapped
      shadow(g, p.pos, p.yaw, 5.4f * sc, 2.2f * sc);
      for (int i = 0; i < 3; i++) {
        const float x = (i - 1) * 1.55f, z = (r01(i, (uint32_t)(int)(p.sway * 100.f)) - 0.5f) * 0.4f;
        const bool wrap = i == ((int)(p.sway * 7.f) % 3 + 3) % 3;
        const Color bc = wrap ? (i % 2 ? C(236, 236, 230) : C(84, 120, 76)) : hay;
        m.mat = wrap ? MAT_GLOSS : 0;
        m.cyl(x, 0.78f, z, 1.4f, 1.56f, 1.56f, bc, PI_F * 0.5f, 0.f);
        m.mat = 0;
        // the faces of the roll face +-z: spirals as rings
        for (int f = -1; f <= 1; f += 2) {
          if (wrap) { m.cyl(x, 0.78f, z + f * 0.71f, 1.2f, 0.04f, 1.2f, mulc(bc, 0.9f), PI_F * 0.5f, 0.f); continue; }
          if (!det) continue;
          for (int r = 0; r < 2; r++) m.tor(x, 0.78f, z + f * 0.7f, 1.05f - r * 0.45f, 0.05f, 1.05f - r * 0.45f, dk, PI_F * 0.5f, 0.f);
        }
        if (!wrap && det) m.box(x, 1.55f, z, 1.4f, 0.04f, 0.06f, C(150, 100, 60));
      }
      break; }
  }
  (void)wl;
}

// a smock windmill; lod 0 near, 1 mid, 2 far (skyline)
void windmill(DrawCtx& c, const Prop& p, int lod) {
  Gfx& g = c.g; const float sc = p.scale;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw) * Xf::S(sc);
  M m{g, b, 0, Mode::Toon};
  const bool v1 = p.variant % 2 == 1;
  const Color body = v1 ? C(176, 132, 94) : p.col, cap = v1 ? C(78, 112, 78) : C(78, 86, 104), trim = C(246, 242, 232);
  const Color sail = v1 ? C(236, 226, 206) : C(248, 246, 240), stone = C(164, 150, 134);
  if (lod < 2) shadow(g, p.pos, p.yaw, 9.f * sc, 9.f * sc);
  // stone base and the stage
  m.mat = MAT_BRICK; m.cyl(0, 1.25f, 0, 6.0f, 2.5f, 6.0f, stone); m.mat = 0;
  m.rboxm(MAT_WOOD, 0, 1.0f, 2.95f, 1.2f, 2.0f, 0.2f, 0.06f, C(120, 76, 50));   // ground door
  m.rbox(0, 1.0f, 2.92f, 1.5f, 2.2f, 0.12f, 0.06f, trim);
  const float y0 = 2.5f, y1 = 10.0f, r0 = 2.5f, r1 = 1.55f, H = y1 - y0;
  m.mat = MAT_WOOD; m.cyl(0, y0 + 0.08f, 0, 8.0f, 0.18f, 8.0f, kWood); m.mat = 0;
  if (lod == 0) {
    for (int i = 0; i < 16; i++) {   // the stage railing
      const float a = i * TAU_F / 16.f, a2 = (i + 1) * TAU_F / 16.f, rr = 3.85f;
      m.box(std::sin(a) * rr, y0 + 0.55f, std::cos(a) * rr, 0.08f, 0.9f, 0.08f, kWoodDk);
      const V3 pa{std::sin(a) * rr, y0 + 1.0f, std::cos(a) * rr}, pb{std::sin(a2) * rr, y0 + 1.0f, std::cos(a2) * rr};
      g.add(P_BOX, b * between(pa, pb, 1.f) * Xf::S(0.07f, 1.f, 0.07f), kWoodDk, Mode::Toon);
    }
    for (int i = 0; i < 8; i++) {   // struts under the stage
      const float a = (i + 0.5f) * TAU_F / 8.f;
      g.add(P_BOX, b * between(V3{std::sin(a) * 2.9f, 1.2f, std::cos(a) * 2.9f}, V3{std::sin(a) * 3.8f, y0, std::cos(a) * 3.8f}, 1.f) * Xf::S(0.1f, 1.f, 0.1f), kWoodDk, Mode::Toon);
    }
  }
  // the smock: eight tapering boarded faces, with cores to fill the corners
  const float tilt = std::atan2(r0 - r1, H), rm = (r0 + r1) * 0.5f, slant = std::sqrt(H * H + (r0 - r1) * (r0 - r1));
  const float pw = 2.f * rm * 0.4142f * 1.1f;
  for (int i = 0; i < 8; i++) {
    const float a = i * TAU_F / 8.f;
    m.rboxm(MAT_SIDING, std::sin(a) * rm, y0 + H * 0.5f, std::cos(a) * rm, pw, slant, 0.2f, 0.04f, body, a, -tilt);
    if (lod == 0) {
      const float ca = a + TAU_F / 16.f, cr = rm / 0.9239f;
      m.rbox(std::sin(ca) * cr, y0 + H * 0.5f, std::cos(ca) * cr, 0.14f, slant, 0.14f, 0.03f, trim, ca, -tilt);
    }
  }
  for (int i = 0; i < 4; i++) { const float yb = y0 + i * H / 4.f, rr = r0 - (r0 - r1) * (i + 1) / 4.f - 0.1f; m.cyl(0, yb + H / 8.f, 0, rr * 2.f, H / 4.f, rr * 2.f, mulc(body, 0.92f)); }
  // stage door and little windows on the front face (local +z = the road side)
  const Xf face = b * Xf::T(0, y0, 0) * Xf::T(0, 0, r0) * Xf::RX(-tilt);
  M f{g, face, 0, Mode::Toon};
  f.rboxm(MAT_WOOD, 0, 1.0f, 0.1f, 1.0f, 1.9f, 0.1f, 0.04f, C(150, 70, 52));
  f.rbox(0, 1.0f, 0.06f, 1.24f, 2.1f, 0.08f, 0.04f, trim);
  if (lod < 2) for (int i = 0; i < 2; i++) {
    const float y = 3.6f + i * 2.4f;
    f.rbox(0, y, 0.08f - y * std::sin(tilt) * 0.f, 0.76f, 0.86f, 0.1f, 0.04f, trim);
    f.rboxm(MAT_EMIT, 0, y, 0.12f, 0.54f, 0.64f, 0.05f, 0.02f, i == 0 ? C(255, 204, 120) : C(240, 190, 120));
    f.box(0, y, 0.16f, 0.05f, 0.64f, 0.03f, trim); f.box(0, y, 0.16f, 0.54f, 0.05f, 0.03f, trim);
  }
  // cap
  m.cyl(0, y1 + 0.12f, 0, r1 * 2.f + 0.5f, 0.3f, r1 * 2.f + 0.5f, trim);
  m.mat = MAT_ROOF; m.dome(0, y1 + 0.25f, 0, 4.0f, 3.6f, 4.4f, cap); m.mat = 0;
  m.sph(0, y1 + 2.1f, 0, 0.36f, C(236, 196, 80));
  m.rboxm(MAT_ROOF, 0, y1 + 0.9f, 1.55f, 1.0f, 0.9f, 1.4f, 0.1f, cap);                        // hood over the windshaft
  // the windshaft and the four lattice sails
  const float ang = windSt(c).sail + p.sway * 3.f;
  const Xf hub = b * Xf::T(0, y1 + 0.95f, 2.45f) * Xf::RX(-0.12f) * Xf::RZ(-ang);
  g.add(P_CYL, b * Xf::T(0, y1 + 0.9f, 1.9f) * Xf::RX(PI_F * 0.5f - 0.12f) * Xf::S(0.5f, 1.4f, 0.5f), kWoodDk, Mode::Toon, exOf(0, MAT_WOOD));
  g.add(P_SPHERE, hub * Xf::T(0, 0, 0.25f) * Xf::S(0.7f), kIron, Mode::Toon, exOf(0, MAT_METAL));
  const float L = 6.3f;
  for (int k = 0; k < 4; k++) {
    const Xf arm = hub * Xf::RZ(k * PI_F * 0.5f);
    g.add(g.rbox(0.2f, 0.05f, 0.2f), arm * Xf::T(0, L * 0.5f, 0.35f) * Xf::S(0.24f, L, 0.22f), kWoodDk, Mode::Toon, exOf(0, MAT_WOOD));
    const float sx0 = 0.16f, sx1 = 1.45f, sy0 = 1.3f;
    for (int r = 0; r < 2; r++) g.add(P_BOX, arm * Xf::T(r ? sx1 : sx0, (sy0 + L) * 0.5f, 0.38f) * Xf::S(0.08f, L - sy0, 0.08f), sail, Mode::Toon);
    g.add(P_BOX, arm * Xf::T(-0.3f, (sy0 + L) * 0.5f, 0.38f) * Xf::S(0.06f, L - sy0, 0.06f), sail, Mode::Toon);   // the narrow leading board
    const bool cloth = v1 ? (k % 2 == 0) : (k == 1);
    if (cloth || lod == 2) g.add(P_BOX, arm * Xf::T((sx0 + sx1) * 0.5f, (sy0 + L) * 0.5f + (lod == 2 ? 0.f : 0.6f), 0.42f) * Xf::S(sx1 - sx0, (L - sy0) - (lod == 2 ? 0.f : 1.2f), 0.03f), lod == 2 ? mulc(sail, 0.9f) : C(236, 214, 180), Mode::Toon);
    if (lod < 2) for (int i = 0; i <= 8; i++) g.add(P_BOX, arm * Xf::T((sx0 + sx1) * 0.5f - 0.07f, sy0 + i * (L - sy0) / 8.f, 0.36f) * Xf::S(sx1 - sx0 + 0.46f, 0.06f, 0.06f), sail, Mode::Toon);
  }
  if (lod == 0) {   // the fantail keeps the sails turned into the wind
    const Xf ft = b * Xf::T(0, y1 + 1.0f, -2.9f);
    g.add(P_BOX, b * between(V3{0, y1 + 0.4f, -1.6f}, V3{0, y1 + 1.0f, -2.9f}, 1.f) * Xf::S(0.1f, 1.f, 0.1f), kWoodDk, Mode::Toon);
    const Xf w = ft * Xf::RY(PI_F * 0.5f) * Xf::RZ(windSt(c).sail * 3.f + p.sway);
    for (int i = 0; i < 6; i++) g.add(P_BOX, w * Xf::RZ(i * TAU_F / 6.f) * Xf::T(0, 0.5f, 0) * Xf::RY(0.5f) * Xf::S(0.3f, 0.8f, 0.03f), sail, Mode::Toon);
    g.add(P_SPHERE, ft * Xf::S(0.2f), kIron, Mode::Toon);
  }
}

void railFence(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const uint32_t h = posKey(p.pos);
  const Color w = mixcol(p.col, kWoodGrey, 0.25f + 0.4f * r01(h, 1)), wd = mulc(w, 0.82f);
  const float lean = p.variant == 1 ? (r01(h, 2) - 0.5f) * 0.3f : (r01(h, 2) - 0.5f) * 0.05f;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw) * Xf::RX(lean);
  M m{g, b, 0, Mode::Toon, MAT_WOOD};
  const float ph = r01(h, 3) * 0.2f;
  for (int s = -1; s <= 1; s += 2) {
    const bool gatePost = p.variant == 2 && s < 0;
    m.rbox(s * 1.92f, 0.68f + ph * s * 0.2f, 0, gatePost ? 0.26f : 0.18f, 1.36f + ph * s, gatePost ? 0.26f : 0.18f, 0.04f, s < 0 ? w : wd, r01(h, 4 + s) * 0.6f);
  }
  if (p.variant == 2) {   // an open gate, creaking in the wind
    const float sw = 1.25f + std::sin(c.time * 0.9f + p.sway) * 0.08f * windK(c);
    M gt{g, b * Xf::T(-1.75f, 0, 0) * Xf::RY(sw), 0, Mode::Toon, MAT_WOOD};
    for (int i = 0; i < 4; i++) gt.rbox(1.6f, 0.36f + i * 0.28f, 0, 3.2f, 0.1f, 0.06f, 0.02f, w);
    gt.rbox(0.08f, 0.76f, 0, 0.12f, 1.1f, 0.08f, 0.02f, wd); gt.rbox(3.12f, 0.76f, 0, 0.12f, 1.1f, 0.08f, 0.02f, wd);
    gt.rbox(1.6f, 0.76f, 0.03f, 3.3f, 0.1f, 0.05f, 0.02f, wd, 0, 0, -0.29f);
    m.mat = 0;
    m.box(1.92f, 1.4f, 0, 0.12f, 0.05f, 0.24f, kIron);
    return;
  }
  for (int r = 0; r < 3; r++) {
    if (p.variant == 1 && r == (int)(r01(h, 6) * 3.f)) {   // a fallen rail leaning on the bottom one
      if (r != 0) m.rbox(0.3f, 0.45f, 0.1f, 3.6f, 0.13f, 0.1f, 0.04f, wd, 0.05f, 0, 0.2f);
      continue;
    }
    const float y = 0.42f + r * 0.36f, bow = (r01(h, 7 + r) - 0.5f) * 0.06f;
    m.rbox(0, y + bow, (r % 2 ? 0.07f : -0.07f), 4.15f, 0.12f + 0.03f * (r % 2), 0.1f, 0.04f, r % 2 ? wd : w, (r01(h, 9 + r) - 0.5f) * 0.03f, 0, bow * 0.5f);
  }
  m.mat = 0;
  if (r01(h, 12) < 0.3f) m.sph(1.92f, 0.12f, 0, 0.5f, 0.3f, 0.5f, C(150, 160, 72));   // a tuft at the post
}

void silo(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g; const float sc = p.scale;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw) * Xf::S(sc);
  M m{g, b, 0, Mode::Toon};
  const bool det = distXZ(p.pos, c.cam) < 60.f;
  const bool brick = p.col.r > 150 && p.col.g < 100, blue = p.col.b > p.col.r + 30;
  const int mat = brick ? MAT_BRICK : (blue ? MAT_GLOSS : MAT_METAL);
  const float R = 1.95f, H = 10.f;
  shadow(g, p.pos, p.yaw, 5.4f * sc, 5.4f * sc);
  m.rboxm(MAT_CONCRETE, 0, 0.2f, 0, R * 2.f + 0.5f, 0.4f, R * 2.f + 0.5f, 0.15f, C(160, 156, 150));
  m.mat = mat; m.cyl(0, 0.4f + H * 0.5f, 0, R * 2.f, H, R * 2.f, p.col); m.mat = 0;
  const Color band = brick ? C(236, 232, 222) : (blue ? C(236, 236, 240) : mulc(p.col, 0.78f));
  for (int i = 0; i < (det ? 8 : 3); i++) { const float y = 0.4f + (i + 0.5f) * H / (det ? 8.f : 3.f); m.mat = MAT_METAL; m.tor(0, y, 0, R * 2.f + 0.12f, 0.12f, R * 2.f + 0.12f, band); }
  m.mat = MAT_METAL;
  const Color domeC = brick ? C(206, 210, 216) : (blue ? C(236, 236, 240) : mulc(p.col, 1.08f));
  m.cyl(0, H + 0.45f, 0, R * 2.f + 0.2f, 0.12f, R * 2.f + 0.2f, band);
  m.dome(0, H + 0.4f, 0, R * 2.f + 0.12f, 2.6f, R * 2.f + 0.12f, domeC);
  m.cyl(0, H + 1.8f, 0, 0.36f, 0.4f, 0.36f, kIron); m.cone(0, H + 2.1f, 0, 0.6f, 0.3f, 0.6f, domeC);   // vent
  m.mat = 0;
  if (blue) { m.rbox(0, H - 1.0f, R + 0.02f, 1.8f, 0.6f, 0.06f, 0.05f, C(236, 236, 240)); m.sph(0, H - 1.0f, R + 0.06f, 0.4f, 0.4f, 0.06f, C(240, 128, 30)); }
  // the ladder up the front with its safety cage
  const float lz = R + 0.25f;
  for (int s = -1; s <= 1; s += 2) m.box(s * 0.25f, 0.4f + H * 0.5f + 0.3f, lz, 0.06f, H + 0.6f, 0.06f, C(150, 150, 158));
  if (det) {
    for (int i = 0; i < 16; i++) m.box(0, 0.8f + i * 0.62f, lz, 0.5f, 0.04f, 0.04f, C(150, 150, 158));
    for (int i = 0; i < 6; i++) { m.mat = MAT_METAL; m.tor(0, 3.f + i * 1.4f, lz + 0.22f, 0.9f, 0.05f, 0.7f, C(150, 150, 158)); }
    m.mat = 0;
    for (int s = -1; s <= 1; s += 2) m.box(s * 0.4f, 0.4f + (H + 3.f) * 0.5f + 0.4f, lz + 0.42f, 0.04f, H - 2.4f, 0.04f, C(150, 150, 158));
    m.rboxm(MAT_METAL, 0.9f, 0.95f, R - 0.1f, 0.9f, 1.1f, 0.3f, 0.05f, mulc(p.col, 0.8f), 0.45f);   // hatch
  }
  if (p.variant == 0 && det) {   // the chute down the side
    m.mat = MAT_METAL;
    g.add(P_CYL, b * between(V3{-R - 0.1f, H + 0.2f, 0}, V3{-R - 0.4f, 1.6f, 0.2f}, 0.32f), C(186, 190, 198), Mode::Toon, exOf(0, MAT_METAL));
    m.rbox(-R - 0.45f, 1.3f, 0.2f, 0.7f, 0.6f, 0.7f, 0.08f, C(186, 190, 198));
    m.mat = 0;
  }
}

void tractor(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, b, 0, Mode::Toon};
  const bool det = distXZ(p.pos, c.cam) < 55.f;
  const Color body = p.col, hubC = body.g > body.r ? C(246, 206, 60) : C(240, 232, 214), dark = C(52, 52, 58);
  shadow(g, p.pos, p.yaw, 2.8f, 4.0f + (p.variant == 1 ? 3.f : 0.f), 0.5f);
  auto wheel = [&](float x, float y, float z, float rad, float wid, int treads) {
    const Xf w = b * Xf::T(x, y, z) * Xf::RZ(PI_F * 0.5f);
    g.add(P_CYL, w * Xf::S(rad * 2.f, wid, rad * 2.f), C(40, 38, 42), Mode::Toon, exOf(0, MAT_TYRE));
    const float sd = x > 0 ? -1.f : 1.f;
    g.add(P_CYL, w * Xf::T(0, sd * wid * 0.52f, 0) * Xf::S(rad * 1.2f, 0.05f, rad * 1.2f), hubC, Mode::Toon, exOf(0, MAT_GLOSS));
    g.add(P_SPHERE, w * Xf::T(0, sd * wid * 0.55f, 0) * Xf::S(rad * 0.35f), mulc(hubC, 0.85f), Mode::Toon);
    for (int i = 0; i < treads; i++) {   // chevron lugs
      const float a = i * TAU_F / treads;
      for (int s = -1; s <= 1; s += 2) g.add(P_BOX, b * Xf::T(x + s * wid * 0.22f, y + std::cos(a) * rad, z + std::sin(a) * rad) * Xf::RX(-a) * Xf::RY(s * 0.5f) * Xf::S(wid * 0.55f, 0.09f, 0.14f), C(40, 38, 42), Mode::Toon, exOf(0, MAT_TYRE));
    }
  };
  wheel(-0.86f, 0.78f, -0.55f, 0.78f, 0.46f, det ? 10 : 0);
  wheel(0.86f, 0.78f, -0.55f, 0.78f, 0.46f, det ? 10 : 0);
  wheel(-0.52f, 0.38f, 1.35f, 0.38f, 0.22f, 0);
  wheel(0.52f, 0.38f, 1.35f, 0.38f, 0.22f, 0);
  m.rbox(0, 0.42f, 1.35f, 1.0f, 0.12f, 0.14f, 0.04f, dark);                       // front axle
  m.rbox(0, 0.78f, -0.55f, 1.3f, 0.16f, 0.16f, 0.05f, dark);                      // rear axle
  m.rbox(0, 0.78f, 0.35f, 0.62f, 0.4f, 2.4f, 0.08f, dark);                        // chassis
  m.rboxm(MAT_GLOSS, 0, 1.18f, 0.6f, 0.8f, 0.66f, 1.8f, 0.16f, body);             // bonnet
  m.rboxm(MAT_GLOSS, 0, 1.36f, -0.42f, 0.95f, 0.5f, 0.42f, 0.1f, body);           // dash
  m.rbox(0, 1.13f, 1.52f, 0.72f, 0.62f, 0.1f, 0.06f, C(176, 178, 186));           // grille
  if (det) for (int i = 0; i < 4; i++) m.box(0, 0.93f + i * 0.13f, 1.58f, 0.6f, 0.05f, 0.03f, dark);
  for (int s = -1; s <= 1; s += 2) {   // headlights on stalks
    m.box(s * 0.36f, 1.42f, 1.3f, 0.06f, 0.2f, 0.06f, dark);
    m.mat = MAT_METAL; m.cyl(s * 0.42f, 1.56f, 1.32f, 0.26f, 0.18f, 0.26f, C(200, 202, 210), PI_F * 0.5f); m.mat = 0;
    m.rboxm(MAT_EMIT, s * 0.42f, 1.56f, 1.42f, 0.18f, 0.18f, 0.03f, 0.08f, C(255, 236, 170));
  }
  // fenders over the big wheels
  for (int s = -1; s <= 1; s += 2) {
    m.rboxm(MAT_GLOSS, s * 0.86f, 1.66f, -0.55f, 0.56f, 0.06f, 0.7f, 0.03f, body);
    for (int e = -1; e <= 1; e += 2) m.rboxm(MAT_GLOSS, s * 0.86f, 1.44f, -0.55f + e * 0.56f, 0.56f, 0.06f, 0.52f, 0.03f, body, 0, e * 0.85f);
  }
  // seat, steering wheel, exhaust stack
  m.rbox(0, 1.3f, -1.0f, 0.16f, 0.4f, 0.16f, 0.04f, dark);
  m.mat = MAT_METAL; m.dome(0, 1.5f, -1.0f, 0.62f, 0.18f, 0.56f, C(70, 70, 76)); m.mat = 0;
  m.rbox(0, 1.72f, -1.24f, 0.52f, 0.36f, 0.08f, 0.04f, C(70, 70, 76), 0, -0.2f);
  g.add(P_CYL, b * between(V3{0, 1.55f, -0.38f}, V3{0, 2.0f, -0.62f}, 0.06f), dark, Mode::Toon);
  g.add(P_HOOP, b * Xf::T(0, 2.02f, -0.64f) * Xf::RX(-0.5f) * Xf::S(0.48f, 0.9f, 0.48f), dark, Mode::Toon);
  m.mat = MAT_METAL; m.cyl(0.2f, 1.95f, 1.0f, 0.13f, 1.0f, 0.13f, C(60, 58, 60)); m.mat = 0;
  const float flap = 0.2f + std::max(0.f, std::sin(c.time * 7.f + p.sway)) * 0.3f;
  m.rbox(0.2f, 2.47f, 1.0f, 0.15f, 0.02f, 0.15f, 0.01f, C(60, 58, 60), 0, -flap);
  m.mat = MAT_GLOSS; m.cyl(0, 1.58f, 0.15f, 0.22f, 0.1f, 0.22f, C(70, 70, 76)); m.mat = 0;     // fuel cap
  {   // a puff of smoke now and then
    const float t = std::fmod(c.time * 0.33f + p.sway, 1.f);
    if (t < 0.45f) for (int i = 0; i < 2; i++) {
      const float u = sat(t / 0.45f - i * 0.25f);
      if (u <= 0.f) continue;
      const V3 wl = windIn(c, 0.f);
      drawBillboard(c, b.apply(V3{0.2f, 2.6f + u * 1.2f, 1.0f}) + V3{wl.x * u * 0.2f, 0, wl.z * u * 0.2f}, 0.3f + u * 0.6f, C(120, 116, 116), Mode::Alpha, 0.6f * (1.f - u));
    }
  }
  if (p.variant == 1) {   // a trailer full of pumpkins
    const float tz = -3.2f;
    m.rbox(0, 0.62f, -1.6f, 0.12f, 0.1f, 1.1f, 0.03f, dark);
    m.rboxm(MAT_WOOD, 0, 0.75f, tz, 1.9f, 0.12f, 2.4f, 0.04f, kWood);
    for (int s = -1; s <= 1; s += 2) {
      m.rboxm(MAT_WOOD, s * 0.92f, 1.05f, tz, 0.08f, 0.5f, 2.4f, 0.03f, mulc(kWood, 0.9f));
      m.rboxm(MAT_WOOD, 0, 1.05f, tz + s * 1.18f, 1.9f, 0.5f, 0.08f, 0.03f, mulc(kWood, 0.9f));
      wheel(s * 1.08f, 0.42f, tz, 0.42f, 0.24f, 0);
    }
    for (int i = 0; i < 7; i++) {
      const float x = (r01(i, 1, (uint32_t)(int)(p.sway * 50.f)) - 0.5f) * 1.2f, z = tz + (i - 3) * 0.3f, r = 0.24f + 0.1f * r01(i, 2);
      pumpkin(g, b * Xf::T(x, 0.82f + (i % 3 == 1 ? 0.2f : 0.f), z) * Xf::RY(i * 1.3f), r, i % 3 ? C(240, 128, 30) : C(226, 110, 26), false, det);
    }
  }
}

void cornField(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g; const float sc = p.scale;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw) * Xf::S(sc);
  const float d = distXZ(p.pos, c.cam);
  const int lod = d < 38.f ? 0 : (d < 62.f ? 1 : 2);
  const Color col = p.col, leaf = mixcol(col, C(118, 146, 62), 0.4f), tassel = mixcol(col, C(250, 230, 160), 0.55f);
  g.add(P_SPHERE, b * Xf::S(5.4f, 0.12f, 7.4f), C(128, 100, 70), Mode::Lit);                 // the soil, mounded
  const V3 wl = windIn(c, p.yaw);
  const float wm = std::sqrt(wl.x * wl.x + wl.z * wl.z) + 0.01f, wx = wl.x / wm, wz = wl.z / wm;
  const float lean = 0.05f + 0.025f * std::min(wm, 8.f);
  const uint32_t hk = posKey(p.pos);
  for (int row = 0; row < 5; row++) {
    const float x = -1.8f + row * 0.9f;
    {   // the leafy body of the row: makes the field look full, leans with the stalks
      const float wave = std::sin(c.time * 2.0f - x * wx * 0.7f + p.sway) * 0.5f + 0.6f, bend = lean * wave;
      g.add(P_SPHERE, b * Xf::T(x + wx * bend * 1.0f, 0.95f, wz * bend * 1.0f) * Xf::RZ(-wx * bend) * Xf::S(0.7f, 1.5f, 6.2f), row % 2 ? leaf : mulc(leaf, 0.9f), Mode::Toon, exOf(0, MAT_LEAF));
    }
    for (int i = 0; i < 6; i++) {
      const uint32_t id = row * 6 + i;
      const float z = -2.6f + i * 1.04f + (r01(hk, id) - 0.5f) * 0.3f, xx = x + (r01(hk, id, 1) - 0.5f) * 0.25f;
      const float h = 2.3f + 0.6f * r01(hk, id, 2);
      const float wave = std::sin(c.time * 2.0f - (xx * wx + z * wz) * 0.7f + p.sway) * 0.5f + 0.6f;
      const float bend = lean * wave + 0.02f * std::sin(c.time * 5.f + id);
      const V3 top{xx + wx * bend * h, h, z + wz * bend * h};
      if (lod == 2 && (id % 2)) continue;
      g.add(P_CYL, b * between(V3{xx, 0.1f, z}, top, 0.07f), mixcol(col, leaf, 0.3f), Mode::Toon);
      g.add(P_CONE, b * Xf::T(top.x, top.y + 0.18f, top.z) * Xf::S(0.2f, 0.46f, 0.2f), tassel, Mode::Toon);
      if (lod == 2) continue;
      for (int l = 0; l < (lod == 0 ? 3 : 1); l++) {   // leaves arching out, flapping
        const float f = 0.45f + l * 0.16f, ay = r01(hk, id, 3 + l) * TAU_F;
        const V3 at{xx + (top.x - xx) * f, 0.1f + (top.y - 0.1f) * f, z + (top.z - z) * f};
        const float flap = std::sin(c.time * 4.f + id + l) * 0.15f;
        g.add(P_SPHERE, b * Xf::T(at) * Xf::RY(ay) * Xf::RZ(1.05f + flap) * Xf::T(0, 0.5f, 0) * Xf::S(0.2f, 1.1f, 0.04f), l % 2 ? mulc(leaf, 1.08f) : mixcol(leaf, col, 0.4f), Mode::Toon);
      }
      if (lod == 0 && r01(hk, id, 9) < 0.35f) {   // a cob in its husk
        const V3 at{xx + (top.x - xx) * 0.62f + 0.12f, 0.1f + (top.y - 0.1f) * 0.62f, z + (top.z - z) * 0.62f};
        g.add(P_SPHERE, b * Xf::T(at) * Xf::RZ(-0.4f) * Xf::S(0.18f, 0.44f, 0.18f), C(246, 204, 72), Mode::Toon);
        g.add(P_CONE, b * Xf::T(at.x - 0.03f, at.y - 0.08f, at.z) * Xf::RZ(-0.4f) * Xf::S(0.22f, 0.5f, 0.22f), mixcol(leaf, col, 0.5f), Mode::Toon);
      }
    }
  }
}

void pumpkinPatch(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g; const float sc = p.scale;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw) * Xf::S(sc);
  M m{g, b, 0, Mode::Toon};
  const bool det = distXZ(p.pos, c.cam) < 45.f;
  const uint32_t hk = posKey(p.pos);
  g.add(P_SPHERE, b * Xf::T(0, 0.0f, 0) * Xf::S(4.6f, 0.16f, 3.6f), C(92, 66, 46), Mode::Lit);       // a dark soil mound
  const float k = windK(c);
  for (int i = 0; i < (det ? 14 : 6); i++) {   // vines, leaves and curly tendrils
    const float x = (r01(hk, i) - 0.5f) * 3.6f, z = (r01(hk, i, 1) - 0.5f) * 2.6f, s = 0.7f + 0.5f * r01(hk, i, 2);
    const float fl = std::sin(c.time * 3.f + i) * 0.12f * k;
    m.sph(x, 0.16f, z, 0.8f * s, 0.18f, 0.7f * s, i % 3 ? kLeaf : mulc(kLeaf, 1.15f));
    if (det) {
      g.add(P_SPHERE, b * Xf::T(x + 0.25f, 0.26f, z) * Xf::RY(i * 1.7f) * Xf::RZ(0.3f + fl) * Xf::S(0.5f * s, 0.06f, 0.42f * s), mulc(kLeaf, 0.9f), Mode::Toon);
      if (i % 3 == 0) m.tor(x - 0.3f, 0.2f, z + 0.3f, 0.3f, 0.05f, 0.3f, C(110, 150, 66), 0.3f, 0.2f);
    }
  }
  if (det) for (int i = 0; i < 4; i++) g.add(P_CYL, b * between(V3{-1.6f + i * 1.0f, 0.12f, -0.6f + 0.4f * (i % 2)}, V3{-1.0f + i * 1.0f, 0.12f, 0.5f - 0.3f * (i % 2)}, 0.06f), C(90, 130, 56), Mode::Toon);
  const int n = 5 + (int)(r01(hk, 40) * 3.f);
  for (int i = 0; i < n; i++) {
    const bool giant = i == 0;
    const float x = giant ? 0.6f * (p.variant % 2 ? -1.f : 1.f) : (r01(hk, i, 41) - 0.5f) * 3.2f;
    const float z = giant ? 0.1f : (r01(hk, i, 42) - 0.5f) * 2.2f;
    if (!giant && std::fabs(x - 0.6f * (p.variant % 2 ? -1.f : 1.f)) < 0.9f && std::fabs(z - 0.1f) < 0.9f) continue;
    const float r = giant ? 0.72f : 0.2f + 0.16f * r01(hk, i, 43);
    static const Color pc[4] = {{240, 128, 30, 255}, {250, 150, 46, 255}, {226, 104, 24, 255}, {242, 196, 70, 255}};
    pumpkin(g, b * Xf::T(x, 0.06f, z) * Xf::RY(r01(hk, i, 44) * TAU_F), r, giant ? C(236, 118, 26) : pc[i % 4], false, det || giant);
  }
  if (p.variant == 2 && det) {   // a hand-made sign: a pumpkin painted on a board
    m.mat = MAT_WOOD;
    m.rbox(-1.7f, 0.5f, 1.2f, 0.08f, 1.0f, 0.08f, 0.02f, kWoodDk);
    m.rbox(-1.7f, 1.0f, 1.24f, 0.8f, 0.5f, 0.05f, 0.03f, C(236, 222, 190), 0, 0, 0.08f);
    m.mat = 0;
    m.sph(-1.82f, 1.0f, 1.28f, 0.26f, 0.22f, 0.04f, C(240, 128, 30));
    m.box(-1.5f, 1.04f, 1.28f, 0.16f, 0.04f, 0.02f, C(90, 60, 44)); m.box(-1.48f, 0.94f, 1.28f, 0.2f, 0.04f, 0.02f, C(90, 60, 44));
  }
}

// a painted picture for the farm stand's sign (no letters on the farm: pictures only)
void signPicture(Gfx& g, const Xf& f, const char* text) {
  auto has = [&](const char* w) { return text && std::strstr(text, w); };
  if (has("APPLE")) {
    for (int s = -1; s <= 1; s += 2) g.add(P_SPHERE, f * Xf::T(s * 0.08f - 0.25f, 0, 0) * Xf::S(0.28f, 0.3f, 0.05f), C(214, 48, 44), Mode::Toon);
    g.add(P_SPHERE, f * Xf::T(-0.2f, 0.2f, 0.01f) * Xf::RZ(-0.6f) * Xf::S(0.14f, 0.07f, 0.03f), C(90, 150, 60), Mode::Toon);
    for (int i = 0; i < 2; i++) g.add(P_SPHERE, f * Xf::T(0.24f + i * 0.24f, -0.02f, 0) * Xf::S(0.18f, 0.24f, 0.05f), C(250, 246, 236), Mode::Toon);   // eggs
  } else if (has("PIE")) {
    g.add(P_DOME, f * Xf::T(0, -0.08f, 0) * Xf::RX(PI_F * 0.5f) * Xf::S(0.7f, 0.06f, 0.36f), C(224, 168, 92), Mode::Toon);
    g.add(P_BOX, f * Xf::T(0, -0.12f, 0.01f) * Xf::S(0.7f, 0.05f, 0.04f), C(180, 120, 66), Mode::Toon);
    for (int i = 0; i < 3; i++) g.add(P_BOX, f * Xf::T(-0.15f + i * 0.15f, 0.12f + (i % 2) * 0.03f, 0.01f) * Xf::RZ(0.3f) * Xf::S(0.04f, 0.14f, 0.02f), C(250, 250, 250), Mode::Toon);   // steam
  } else if (has("MANURE")) {   // a cartoon swirl with a fly
    for (int i = 0; i < 3; i++) g.add(P_SPHERE, f * Xf::T(0, -0.12f + i * 0.12f, 0) * Xf::S(0.46f - i * 0.12f, 0.14f, 0.04f), C(120, 82, 52), Mode::Toon);
    g.add(P_SPHERE, f * Xf::T(0.3f, 0.2f, 0.01f) * Xf::S(0.06f), C(30, 30, 36), Mode::Toon);
  } else {   // a pumpkin
    g.add(P_SPHERE, f * Xf::S(0.5f, 0.36f, 0.05f), C(240, 128, 30), Mode::Toon);
    g.add(P_SPHERE, f * Xf::S(0.26f, 0.36f, 0.055f), C(226, 110, 26), Mode::Toon);
    g.add(P_BOX, f * Xf::T(0.02f, 0.21f, 0) * Xf::S(0.06f, 0.12f, 0.04f), C(100, 110, 50), Mode::Toon);
  }
}

void farmStand(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw) * Xf::S(p.scale);
  M m{g, b, 0, Mode::Toon};
  const bool det = distXZ(p.pos, c.cam) < 50.f;
  const Color wood = p.col, wd = mulc(p.col, 0.8f);
  shadow(g, p.pos, p.yaw, 3.2f, 2.0f);
  m.mat = MAT_WOOD;
  for (int sx = -1; sx <= 1; sx += 2) {
    m.rbox(sx * 1.1f, 1.2f, -0.45f, 0.14f, 2.4f, 0.14f, 0.03f, wd);
    m.rbox(sx * 1.1f, 1.0f, 0.45f, 0.14f, 2.0f, 0.14f, 0.03f, wd);
  }
  m.rbox(0, 0.88f, 0, 2.4f, 0.1f, 1.05f, 0.03f, wood);                            // counter
  m.rbox(0, 0.46f, 0.52f, 2.36f, 0.76f, 0.06f, 0.02f, mulc(wood, 0.92f));          // front boards
  if (det) for (int i = 0; i < 3; i++) m.box(0, 0.22f + i * 0.24f, 0.56f, 2.3f, 0.025f, 0.02f, wd);
  m.rbox(0, 0.3f, 0, 2.2f, 0.06f, 0.9f, 0.02f, wd);                                 // lower shelf
  m.rbox(0, 1.6f, -0.5f, 2.3f, 1.3f, 0.05f, 0.02f, mulc(wood, 0.95f));             // back board
  m.mat = 0;
  {   // a striped awning that flaps in the wind
    const float fl = std::sin(c.time * 5.f + p.sway) * 0.03f * windK(c);
    for (int i = 0; i < 6; i++) m.rbox(-1.05f + i * 0.42f, 2.24f, 0.05f, 0.43f, 0.06f, 1.4f, 0.02f, i % 2 ? C(250, 244, 226) : C(206, 62, 54), 0, 0.28f + fl);
    for (int i = 0; i < 6; i++) m.sph(-1.05f + i * 0.42f, 2.02f, 0.72f, 0.42f, 0.18f, 0.06f, i % 2 ? C(250, 244, 226) : C(206, 62, 54));
  }
  // the sign board on top, hand-painted
  m.rboxm(MAT_WOOD, 0, 2.78f, -0.38f, 2.0f, 0.62f, 0.07f, 0.04f, C(244, 232, 200), 0, -0.1f);
  m.rbox(0, 2.78f, -0.42f, 2.12f, 0.72f, 0.05f, 0.04f, wd, 0, -0.1f);
  signPicture(g, b * Xf::T(-0.55f, 2.8f, -0.32f) * Xf::RX(-0.1f), p.text);
  if (det) for (int i = 0; i < 3; i++) m.box(0.28f + 0.1f * (i % 2), 2.92f - i * 0.14f, -0.32f + i * 0.014f, 0.7f - 0.15f * i, 0.06f, 0.02f, C(170, 50, 44), 0, -0.1f);   // squiggly "writing"
  // goods on the counter
  const int v = p.variant % 4;
  auto crate = [&](float x, float z, Color fruit, Color fruit2, bool pumpkins) {
    m.rboxm(MAT_WOOD, x, 1.07f, z, 0.7f, 0.28f, 0.5f, 0.02f, C(190, 150, 100));
    if (!det) { m.sph(x, 1.22f, z, 0.6f, 0.16f, 0.42f, fruit); return; }
    if (pumpkins) { for (int i = 0; i < 3; i++) pumpkin(g, b * Xf::T(x - 0.2f + i * 0.2f, 1.14f, z) * Xf::RY(i * 2.f), 0.11f, i % 2 ? fruit : fruit2, false, false); return; }
    for (int i = 0; i < 6; i++) m.sph(x - 0.2f + (i % 3) * 0.2f, 1.24f, z - 0.1f + (i / 3) * 0.2f, 0.2f, i % 2 ? fruit : fruit2);
  };
  crate(-0.75f, 0.1f, C(214, 48, 44), C(200, 70, 40), false);
  crate(0.05f, 0.15f, v == 0 ? C(240, 128, 30) : C(140, 190, 70), v == 0 ? C(226, 110, 26) : C(214, 48, 44), v == 0);
  if (det) {
    if (v == 2) for (int i = 0; i < 2; i++) {   // pies
      m.cyl(0.75f, 0.97f + i * 0.08f, 0.1f - i * 0.04f, 0.52f, 0.07f, 0.52f, C(224, 168, 92));
      m.tor(0.75f, 1.0f + i * 0.08f, 0.1f - i * 0.04f, 0.54f, 0.06f, 0.54f, C(200, 136, 70));
    } else for (int i = 0; i < 3; i++) {   // jars of jam with gingham lids
      m.rboxm(MAT_GLASS, 0.6f + i * 0.2f, 1.03f, 0.05f + (i % 2) * 0.16f, 0.15f, 0.2f, 0.15f, 0.05f, i % 2 ? C(170, 40, 60) : C(230, 140, 40));
      m.cyl(0.6f + i * 0.2f, 1.15f, 0.05f + (i % 2) * 0.16f, 0.17f, 0.05f, 0.17f, C(220, 70, 70));
    }
    // honesty box with a coin slot and a heart
    m.rboxm(MAT_WOOD, 0.95f, 1.1f, 0.36f, 0.36f, 0.34f, 0.28f, 0.03f, C(120, 84, 58));
    m.box(0.95f, 1.28f, 0.36f, 0.2f, 0.02f, 0.04f, C(30, 26, 26));
    for (int s = -1; s <= 1; s += 2) m.sph(0.95f + s * 0.035f, 1.13f, 0.5f, 0.08f, 0.08f, 0.02f, C(226, 60, 70));
    m.cone(0.95f, 1.08f, 0.5f, 0.12f, 0.08f, 0.02f, C(226, 60, 70), PI_F);
    // pumpkins on the ground in front and a chalkboard
    pumpkin(g, b * Xf::T(-0.9f, 0, 0.9f) * Xf::RY(0.4f), 0.3f, C(240, 128, 30), false);
    pumpkin(g, b * Xf::T(-0.4f, 0, 1.0f) * Xf::RY(1.7f), 0.2f, C(242, 196, 70), false);
    m.rbox(0.9f, 0.5f, 0.85f, 0.6f, 0.8f, 0.05f, 0.03f, C(40, 44, 40), 0, -0.25f);
    m.rbox(0.9f, 0.5f, 0.83f, 0.68f, 0.88f, 0.04f, 0.03f, wood, 0, -0.25f);
    for (int i = 0; i < 3; i++) m.box(0.9f, 0.68f - i * 0.16f, 0.9f - i * 0.04f, 0.38f - 0.08f * (i % 2), 0.04f, 0.02f, C(240, 240, 236), 0, -0.25f);
  }
}

void farmPole(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  const Xf b = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, b, 0, Mode::Toon};
  const bool det = distXZ(p.pos, c.cam) < 50.f;
  const Color wood = mixcol(p.col, kWoodGrey, 0.3f);
  shadow(g, p.pos, 0, 1.0f, 1.0f, 0.4f);
  m.mat = MAT_WOOD;
  m.cyl(0, 3.6f, 0, 0.32f, 7.2f, 0.32f, wood);
  m.rbox(0, 6.6f, 0, 2.2f, 0.16f, 0.18f, 0.03f, mulc(wood, 0.9f));
  m.mat = 0;
  if (det) for (int s = -1; s <= 1; s += 2) g.add(P_BOX, b * between(V3{0, 6.0f, 0.12f}, V3{s * 0.7f, 6.55f, 0.12f}, 1.f) * Xf::S(0.06f, 1.f, 0.04f), kIron, Mode::Toon);
  for (int i = 0; i < 3; i++) {   // glass insulators on pins
    const float x = i == 2 ? 0.f : (i ? 0.88f : -0.88f), y = i == 2 ? 7.25f : 6.68f;
    m.box(x, y + 0.08f, 0, 0.03f, 0.16f, 0.03f, kIron);
    m.mat = MAT_GLASS; m.cyl(x, y + 0.2f, 0, 0.16f, 0.16f, 0.16f, C(120, 196, 190)); m.dome(x, y + 0.27f, 0, 0.16f, 0.14f, 0.16f, C(120, 196, 190)); m.mat = 0;
  }
  if (det) {
    for (int i = 0; i < 4; i++) m.cyl(0.16f * (i % 2 ? 1.f : -1.f), 2.4f + i * 0.5f, 0, 0.18f, 0.03f, 0.03f, kIron, 0, PI_F * 0.5f);   // step bolts
    m.rbox(0, 2.0f, 0.17f, 0.16f, 0.1f, 0.02f, 0.01f, C(230, 220, 120));                                                              // tag
    m.sph(0, 0.06f, 0, 0.9f, 0.16f, 0.9f, C(110, 86, 62));
  }
  if (p.variant == 1) {   // a little lantern on a bracket, facing the lane
    float side = 1.f;
    if (c.game) {
      const Route& R = c.game->world.route; const float s = R.project(p.pos);
      const V3 toRoad = rightOf(R.yawAt(s)) * (R.latOf(p.pos, s) > 0 ? -1.f : 1.f);
      side = toRoad.x * std::cos(p.yaw) - toRoad.z * std::sin(p.yaw) >= 0.f ? 1.f : -1.f;
    }
    m.rbox(side * 0.42f, 3.4f, 0, 0.7f, 0.07f, 0.07f, 0.02f, kIron);
    m.rbox(side * 0.2f, 3.2f, 0, 0.06f, 0.4f, 0.06f, 0.02f, kIron, 0, 0, side * 0.8f);
    lantern(c, b * Xf::T(side * 0.72f, 3.4f, 0), 0.1f, 0.9f, p.sway);
  }
}

// ---------------------------------------------------------------------------------------------------------------- crows
// a crow: frame at its feet, facing +z. flap < 0: sitting.
void crow(DrawCtx& c, const Xf& f, float flap, float seed) {
  Gfx& g = c.g; const Color bk = C(40, 40, 50), bk2 = C(58, 58, 72);
  const bool sit = flap < 0.f;
  const float bob = sit ? std::max(0.f, std::sin(c.time * 1.3f + seed)) * 0.04f : 0.f;
  const Xf body = f * Xf::T(0, 0.24f + bob, 0) * Xf::RX(sit ? -0.15f : 0.15f);
  g.add(P_SPHERE, body * Xf::S(0.3f, 0.3f, 0.46f), bk, Mode::Toon);
  g.add(P_BOX, body * Xf::T(0, 0.02f, -0.3f) * Xf::RX(sit ? 0.4f : 0.f) * Xf::S(0.18f, 0.04f, 0.3f), bk2, Mode::Toon);   // tail
  const float look = sit ? std::sin(c.time * 0.8f + seed) * 0.8f * (std::fmod(c.time + seed, 5.f) < 2.5f ? 1.f : -0.3f) : 0.f;
  const Xf head = body * Xf::T(0, 0.16f, 0.18f) * Xf::RY(look);
  g.add(P_SPHERE, head * Xf::S(0.22f), bk, Mode::Toon);
  const float caw = sit && std::fmod(c.time * 0.7f + seed, 6.f) > 5.6f ? 0.3f : 0.f;
  g.add(P_CONE, head * Xf::T(0, 0.0f + caw * 0.05f, 0.16f) * Xf::RX(PI_F * 0.5f - caw) * Xf::S(0.08f, 0.16f, 0.07f), C(70, 66, 70), Mode::Toon);
  if (caw > 0.f) g.add(P_CONE, head * Xf::T(0, -0.04f, 0.15f) * Xf::RX(PI_F * 0.5f + caw) * Xf::S(0.07f, 0.13f, 0.05f), C(70, 66, 70), Mode::Toon);
  drawEyes(g, head * Xf::T(0, 0.04f, 0.08f), 0.05f, 0.075f, V2{0, 0}, V2{0, 0}, std::fmod(c.time + seed * 3.f, 4.3f) > 4.15f ? 1.f : 0.f);
  if (sit) {
    for (int s = -1; s <= 1; s += 2) {
      g.add(P_SPHERE, body * Xf::T(s * 0.13f, 0.02f, -0.04f) * Xf::S(0.08f, 0.22f, 0.42f), bk2, Mode::Toon);
      g.add(P_CYL, f * Xf::T(s * 0.05f, 0.06f, 0.02f) * Xf::S(0.025f, 0.12f, 0.025f), C(90, 80, 70), Mode::Toon);
    }
    return;
  }
  const float a = std::sin(flap) * 0.9f;
  for (int s = -1; s <= 1; s += 2) {
    const Xf w = body * Xf::T(s * 0.1f, 0.06f, 0) * Xf::RZ(s * a);
    g.add(P_SPHERE, w * Xf::T(s * 0.28f, 0, 0) * Xf::S(0.6f, 0.05f, 0.28f), bk2, Mode::Toon);
  }
}

struct CrowSt { float fly = 0.f, last = -1.f; V3 away{1, 0, 0}; float side = 1.f; };
// where a crow that left its seat `u` seconds ago is: out in a loop and back to the seat after 7 s
V3 crowPath(V3 seat, const CrowSt& s, float u) {
  const float k = sat(u / 7.f), out = std::sin(k * PI_F), loop = (1.f - std::cos(k * TAU_F)) * 0.5f;
  const V3 side{-s.away.z * s.side, 0, s.away.x * s.side};
  return seat + s.away * (out * 14.f) + side * (loop * 7.f) + V3{0, out * 7.f, 0};
}
void crowAt(DrawCtx& c, const Game& game, uint32_t key, V3 seat, float yaw0) {
  static std::unordered_map<uint32_t, CrowSt> st;
  CrowSt& s = st[key];
  const float dt = s.last < 0.f ? 0.f : clampf(c.time - s.last, 0.f, 0.1f);
  s.last = c.time;
  float nd = 1e9f; V3 np{};
  for (const Player& pl : game.pl) if (pl.joined) { const float d = distXZ(pl.pos, seat); if (d < nd) { nd = d; np = pl.pos; } }
  if (s.fly <= 0.f && nd < 4.f) { s.fly = 0.001f; s.away = normXZ(seat - np); if (lenXZ(s.away) < 0.5f) s.away = V3{1, 0, 0}; s.side = (key & 1) ? 1.f : -1.f; }
  if (s.fly > 0.f) {
    s.fly += dt;
    if (s.fly >= 6.f && nd < 6.f) s.fly -= 5.f;            // still somebody there: round again
    if (s.fly >= 7.f) s.fly = 0.f;
  }
  if (s.fly <= 0.f) { crow(c, Xf::T(seat) * Xf::RY(yaw0), -1.f, (float)(key % 97)); return; }
  const V3 p = crowPath(seat, s, s.fly), q = crowPath(seat, s, s.fly + 0.05f);
  crow(c, Xf::T(p) * Xf::RY(yawFromDir(q.x - p.x, q.z - p.z)), c.time * 16.f + key, (float)(key % 97));
}

}  // namespace

// ================================================================================================================ entry points
bool farmArtBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) {
  if (l.kind == LotKind::Farmhouse) { farmhouse(c, l, idx); return true; }
  if (l.kind == LotKind::Barn) { barn(c, l, idx); return true; }
  (void)md;
  return false;
}

bool farmArtProp(DrawCtx& c, const Prop& p, const Mood& md) {
  (void)md;
  switch (p.kind) {
    case PropKind::HayStack: hayStack(c, p); return true;
    case PropKind::Windmill: windmill(c, p, distXZ(p.pos, c.cam) < 60.f ? 0 : 1); return true;
    case PropKind::Rail: railFence(c, p); return true;
    case PropKind::Silo: silo(c, p); return true;
    case PropKind::Tractor: tractor(c, p); return true;
    case PropKind::Corn: cornField(c, p); return true;
    case PropKind::PumpkinPatch: pumpkinPatch(c, p); return true;
    case PropKind::FarmStand: farmStand(c, p); return true;
    case PropKind::FarmPole: farmPole(c, p); return true;
    default: return false;
  }
}

void farmArtWorld(DrawCtx& c, const Game& g, const Mood& md) {
  const World& w = g.world;
  windSt(c);
  // ---- wires between the telegraph poles (they stand in order along one side of the lane), crows on some spans ----
  const Prop* prev = nullptr;
  int span = 0;
  for (const Prop& p : w.props) {
    if (p.kind != PropKind::FarmPole) continue;
    span++;
    if (p.gone) { prev = nullptr; continue; }
    if (distXZ(p.pos, c.cam) > 110.f) { prev = &p; continue; }
    if (prev && distXZ(prev->pos, p.pos) < 40.f) {
      const bool nearCam = distXZ(prev->pos, c.cam) < 13.f || distXZ(p.pos, c.cam) < 13.f || distXZ((prev->pos + p.pos) * 0.5f, c.cam) < 13.f;
      const Xf fa = Xf::T(prev->pos) * Xf::RY(prev->yaw), fb = Xf::T(p.pos) * Xf::RY(p.yaw);
      for (int wi = 0; wi < 3; wi++) {
        const V3 lp = wi == 2 ? V3{0, 7.47f, 0} : V3{wi ? 0.88f : -0.88f, 6.9f, 0};
        const V3 a = fa.apply(lp), bb = fb.apply(lp);
        const float sag = 0.75f + 0.1f * wi;
        if (!nearCam) {
          V3 q0 = a;
          for (int k = 1; k <= 6; k++) {
            const float f = k / 6.f;
            const V3 q = V3{lerpf(a.x, bb.x, f), lerpf(a.y, bb.y, f) - std::sin(f * PI_F) * sag, lerpf(a.z, bb.z, f)};
            c.g.add(P_CYL, between(q0, q, 0.035f), C(30, 28, 32), Mode::Lit);
            q0 = q;
          }
        }
        if (wi == 0 && r01((uint32_t)span, 17) < 0.45f) {   // a crow (or two) on the wire
          for (int k = 0; k < (r01((uint32_t)span, 18) < 0.3f ? 2 : 1); k++) {
            const float f = 0.35f + 0.25f * k + 0.1f * r01((uint32_t)span, 19);
            const V3 q = V3{lerpf(a.x, bb.x, f), lerpf(a.y, bb.y, f) - std::sin(f * PI_F) * sag, lerpf(a.z, bb.z, f)};
            if (distXZ(q, c.cam) < 85.f) crowAt(c, g, hs((uint32_t)span * 31u + k), q, yawFromDir(bb.x - a.x, bb.z - a.z) + PI_F * 0.5f);
          }
        }
      }
    }
    prev = &p;
  }
  // ---- crows on fence posts; windmills on the skyline beyond the props' draw distance ----
  for (const Prop& p : w.props) {
    if (p.gone) continue;
    const float d = distXZ(p.pos, c.cam);
    if (p.kind == PropKind::Rail && d < 85.f && p.variant == 0) {
      const uint32_t h = posKey(p.pos);
      if (r01(h, 77) < 0.1f) crowAt(c, g, h, Xf::T(p.pos).apply(rotY(V3{1.92f, 1.36f + 0.14f * r01(h, 3), 0}, p.yaw)) + V3{0, 0.02f, 0}, p.yaw + PI_F * (r01(h, 78) < 0.5f ? 0.5f : -0.5f));
    } else if (p.kind == PropKind::Windmill && d >= 85.f && d < 260.f) windmill(c, p, 2);
  }
  (void)md;
}

}  // namespace cc
