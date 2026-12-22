// Beach place (Seagull Bay): buildings, props, items and moving things. See render/place_props.hpp.
// Striped bathing huts, palms, parasols and towels, a lifeguard tower, rowing boats, an ice-cream kiosk, the pier, gulls everywhere,
// sailboats and a little steamer out at sea, and THE TIDE: the swell building offshore, the surge sheet with its foamy front,
// wet sand, puddles and footprints.
#include "render/place_props.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static float r01(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return (hs(a * 2654435761u ^ hs(b + 0x9e3779b9u ^ hs(c * 40503u + 7u))) & 0xffffff) / 16777216.f; }
static const Color kWhite{250, 250, 246, 255}, kSand{236, 214, 166, 255}, kSkin{246, 196, 160, 255}, kWood{160, 118, 80, 255}, kDrift{196, 180, 156, 255};
static const Color kStripe[] = {{226, 60, 60, 255}, {50, 120, 210, 255}, {40, 170, 160, 255}, {250, 190, 40, 255}, {240, 110, 160, 255}, {90, 180, 90, 255}, {255, 140, 50, 255}};

static void shadow(DrawCtx& c, V3 p, float sx, float sz, float yaw = 0, float a = 0.5f) {
  c.g.add(P_DISC, Xf::T(p.x, 0.035f, p.z) * Xf::RY(yaw) * Xf::S(sx, 1, sz), C(0, 0, 0), Mode::Shadow, a);
}

// ====================================================================== gulls
// flying: wings out in a soft V, flapping when `flap` > 0; standing: folded wings, orange legs, a beady look
static void drawGull(DrawCtx& c, V3 p, float yaw, float flap, bool flying, float seed, float scale = 1.f, float lookX = 0.f) {
  Xf b = Xf::T(p) * Xf::RY(yaw) * Xf::S(scale);
  Color wh = C(250, 250, 252), gr = C(176, 186, 198), yl = C(255, 196, 40);
  if (flying) {
    float w = std::sin(c.time * 11.f + seed) * 0.55f * flap + 0.22f;
    c.g.add(P_SPHERE, b * Xf::S(0.36f, 0.32f, 0.82f), wh, Mode::Soft);
    c.g.add(P_SPHERE, b * Xf::T(0, 0.12f, 0.38f) * Xf::S(0.27f), wh, Mode::Soft);
    for (int s = -1; s <= 1; s += 2) {
      Xf wb = b * Xf::T(s * 0.14f, 0.08f, 0.02f) * Xf::RZ(s * w);
      c.g.add(P_BOX, wb * Xf::T(s * 0.42f, 0, 0) * Xf::S(0.84f, 0.04f, 0.36f), gr, Mode::Soft);
      Xf tip = wb * Xf::T(s * 0.84f, 0, 0) * Xf::RZ(s * w * 0.8f);
      c.g.add(P_BOX, tip * Xf::T(s * 0.3f, 0, -0.04f) * Xf::S(0.6f, 0.035f, 0.26f), mulc(gr, 0.82f), Mode::Soft);
      c.g.add(P_BOX, tip * Xf::T(s * 0.56f, 0, -0.06f) * Xf::S(0.16f, 0.036f, 0.2f), C(40, 40, 46), Mode::Soft);
    }
    c.g.add(P_BOX, b * Xf::T(0, 0.02f, -0.46f) * Xf::S(0.26f, 0.04f, 0.24f), wh, Mode::Soft);
    c.g.add(P_CONE, b * Xf::T(0, 0.1f, 0.58f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.08f, 0.2f, 0.08f), yl, Mode::Soft);
    drawEyes(c.g, b * Xf::T(0, 0.2f, 0.47f), 0.06f, 0.08f, V2{lookX, 0}, V2{lookX, 0}, 0.f);
  } else {
    c.g.add(P_SPHERE, b * Xf::T(0, 0.38f, 0) * Xf::S(0.36f, 0.36f, 0.62f), wh, Mode::Toon);
    for (int s = -1; s <= 1; s += 2) c.g.add(P_SPHERE, b * Xf::T(s * 0.13f, 0.43f, -0.08f) * Xf::S(0.14f, 0.24f, 0.56f), gr, Mode::Toon);
    c.g.add(P_BOX, b * Xf::T(0, 0.44f, -0.36f) * Xf::RX(-0.4f) * Xf::S(0.18f, 0.05f, 0.24f), C(40, 40, 46), Mode::Toon);
    float bob = std::sin(c.time * 2.3f + seed) * 0.03f;
    Xf hd = b * Xf::T(0, 0.66f + bob, 0.22f) * Xf::RY(std::sin(c.time * 0.9f + seed * 3.f) * 0.7f);
    c.g.add(P_SPHERE, hd * Xf::S(0.26f), wh, Mode::Toon);
    c.g.add(P_CONE, hd * Xf::T(0, -0.02f, 0.18f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.07f, 0.18f, 0.06f), yl, Mode::Toon);
    c.g.add(P_SPHERE, hd * Xf::T(0, -0.05f, 0.21f) * Xf::S(0.04f), C(230, 60, 40), Mode::Toon);
    drawEyes(c.g, hd * Xf::T(0, 0.05f, 0.1f), 0.055f, 0.08f, V2{lookX, 0}, V2{lookX, 0}, std::fmod(c.time + seed, 5.f) > 4.85f ? 1.f : 0.f);
    for (int s = -1; s <= 1; s += 2) { c.g.add(P_CYL, b * Xf::T(s * 0.08f, 0.1f, 0.02f) * Xf::S(0.04f, 0.2f, 0.04f), C(255, 170, 60), Mode::Toon); c.g.add(P_BOX, b * Xf::T(s * 0.08f, 0.01f, 0.07f) * Xf::S(0.1f, 0.02f, 0.14f), C(255, 170, 60), Mode::Toon); }
  }
}

// ====================================================================== items
bool drawBeachItem(DrawCtx& c, M& m, const Item& it, int idx) {
  switch (it.id) {
    case ItemId::BeachBall: {
      // an over-inflated ball: three coloured lenses through the middle make six gores, white seams between them, white caps
      float r = 0.55f;
      Xf ball = m.base * Xf::T(0, r, 0) * Xf::RZ(it.st == IState::Rest ? 0.f : c.time * 3.f) * Xf::RY(idx * 0.7f);
      m.g.add(P_SPHERE, ball * Xf::S(r * 1.86f), C(250, 250, 250), m.mode, m.ex());
      static const Color cols[3] = {{235, 60, 60, 255}, {60, 130, 230, 255}, {255, 210, 50, 255}};
      for (int i = 0; i < 3; i++) m.g.add(P_SPHERE, ball * Xf::RY(i * PI_F / 3.f) * Xf::S(r * 1.42f, r * 1.96f, r * 2.f), cols[i], m.mode, m.ex());
      for (int s2 = -1; s2 <= 1; s2 += 2) m.g.add(P_SPHERE, ball * Xf::T(0, s2 * r * 0.86f, 0) * Xf::S(r * 0.62f, r * 0.3f, r * 0.62f), C(250, 250, 250), m.mode, m.ex());
      m.g.add(P_SPHERE, ball * Xf::T(-0.2f, r * 0.5f, 0.32f) * Xf::S(0.16f, 0.1f, 0.06f), C(255, 255, 255), Mode::Lit);   // shine
      m.eyes(0, r * 1.15f, r * 0.97f, 0.07f, 0.09f, std::sin(c.time + idx) * 0.5f, 0.f);
      return true; }
    case ItemId::Sandcastle: {
      Color s0 = C(226, 196, 136), s1 = C(240, 214, 160), s2 = C(206, 174, 116);
      m.cyl(0, 0.1f, 0, 1.4f, 0.2f, 1.4f, s2);                         // base mound
      m.rbox(0, 0.36f, 0, 0.9f, 0.36f, 0.9f, 0.08f, s0);               // keep
      for (int i = 0; i < 4; i++) {                                    // four bucket towers with crenellations
        float x = (i & 1 ? 1.f : -1.f) * 0.5f, z = (i & 2 ? 1.f : -1.f) * 0.5f;
        m.cyl(x, 0.42f, z, 0.42f, 0.64f, 0.42f, i % 2 ? s1 : s0, 0, 0);
        for (int k = 0; k < 4; k++) m.box(x + std::cos(k * 1.57f) * 0.15f, 0.78f, z + std::sin(k * 1.57f) * 0.15f, 0.1f, 0.1f, 0.1f, s1);
      }
      m.cyl(0, 0.72f, 0, 0.5f, 0.3f, 0.5f, s1);                        // central tower
      m.cone(0, 0.98f, 0, 0.46f, 0.26f, 0.46f, s0);
      m.cyl(0, 1.15f, 0, 0.02f, 0.4f, 0.02f, C(120, 90, 60));          // lolly-stick flagpole and a paper flag
      m.box(0.09f, 1.3f, 0, 0.18f, 0.12f, 0.01f, C(235, 60, 60), 0, 0, std::sin(c.time * 6.f + idx) * 0.15f);
      m.rbox(0, 0.22f, 0.46f, 0.26f, 0.3f, 0.06f, 0.05f, C(120, 90, 60));   // door (a shell)
      for (int i = 0; i < 5; i++) m.sph(std::cos(i * 1.3f) * 0.7f, 0.12f, std::sin(i * 1.3f) * 0.7f, 0.12f, 0.06f, 0.1f, i % 2 ? C(255, 190, 200) : C(250, 245, 235));   // shells round the moat
      m.cyl(0, 0.03f, 0, 1.6f, 0.03f, 1.6f, C(90, 170, 200));          // moat water
      m.eyes(0, 0.42f, 0.47f, 0.05f, 0.08f, 0.f, 0.2f);
      return true; }
    case ItemId::Surfboard: {
      // lying on its back, fin up; a racing stripe and a little wax sheen
      Color bc = it.tint % 3 == 0 ? C(250, 120, 60) : (it.tint % 3 == 1 ? C(70, 190, 210) : C(250, 230, 90));
      m.mat = MAT_GLOSS;
      m.sph(0, 0.12f, 0, 0.62f, 0.12f, 2.3f, bc);
      m.sph(0, 0.125f, 0.95f, 0.36f, 0.1f, 0.7f, bc);
      m.mat = 0;
      m.box(0, 0.185f, 0, 0.08f, 0.01f, 2.0f, C(250, 250, 250));
      m.box(0, 0.19f, 0, 0.62f, 0.01f, 0.08f, C(40, 40, 60));
      m.wedge(0, 0.28f, -0.86f, 0.04f, 0.2f, 0.26f, C(40, 40, 50));
      m.cyl(0, 0.19f, -0.4f, 0.24f, 0.01f, 0.24f, C(255, 90, 140));     // a hibiscus sticker
      m.eyes(0, 0.2f, 0.55f, 0.06f, 0.08f, 0.f, 0.9f);
      return true; }
    case ItemId::Bottle: {
      // a green glass bottle with a cork and a rolled-up letter inside, lying on its side
      Xf b = m.base * Xf::T(0, 0.17f, 0) * Xf::RZ(PI_F * 0.5f);
      m.g.add(P_CYL, b * Xf::S(0.3f, 0.6f, 0.3f), C(70, 170, 110), Mode::Glass, 0.7f);
      m.g.add(P_SPHERE, b * Xf::T(0, 0.3f, 0) * Xf::S(0.3f, 0.2f, 0.3f), C(70, 170, 110), Mode::Glass, 0.7f);
      m.g.add(P_CYL, b * Xf::T(0, 0.46f, 0) * Xf::S(0.13f, 0.22f, 0.13f), C(70, 170, 110), Mode::Glass, 0.7f);
      m.g.add(P_CYL, b * Xf::T(0, 0.6f, 0) * Xf::S(0.12f, 0.1f, 0.12f), C(170, 120, 80), Mode::Toon);
      m.g.add(P_CYL, b * Xf::T(0, 0.02f, 0) * Xf::S(0.17f, 0.42f, 0.17f), C(250, 240, 200), Mode::Toon);   // the letter
      m.g.add(P_CYL, b * Xf::T(0, 0.02f, 0) * Xf::S(0.18f, 0.06f, 0.18f), C(220, 50, 50), Mode::Toon);     // its ribbon
      float tw = 0.5f + 0.5f * std::sin(c.time * 3.f + idx);
      drawBillboard(c, m.base.apply(V3{0.1f, 0.4f, 0}), 0.35f + 0.2f * tw, C(255, 250, 200), Mode::Add, 0.5f * tw);
      return true; }
    case ItemId::Crab: {
      Color sh = C(235, 85, 55), dk = C(200, 60, 40);
      float t = c.time * 6.f + idx;
      m.sph(0, 0.22f, 0, 0.78f, 0.34f, 0.56f, sh);
      m.sph(0, 0.3f, -0.02f, 0.6f, 0.2f, 0.42f, mulc(sh, 1.08f));
      for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 3; k++) { float a = std::sin(t + k * 1.3f + s) * 0.25f; m.cyl(s * (0.36f + 0.06f * k), 0.12f, -0.15f + k * 0.15f, 0.06f, 0.32f, 0.06f, dk, 0, s * (1.1f + a)); }
        float snip = std::fabs(std::sin(t * 0.7f + s)) * 0.5f;
        Xf arm = m.base * Xf::T(s * 0.32f, 0.28f, 0.22f) * Xf::RY(-s * 0.5f) * Xf::RX(-0.3f);
        m.g.add(P_CYL, arm * Xf::T(0, 0, 0.14f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.08f, 0.28f, 0.08f), dk, m.mode, m.ex());
        Xf cl = arm * Xf::T(0, 0, 0.36f);
        m.g.add(P_SPHERE, cl * Xf::S(0.22f, 0.16f, 0.26f), sh, m.mode, m.ex());
        m.g.add(P_SPHERE, cl * Xf::T(s * 0.05f, 0.05f, 0.14f) * Xf::RX(-snip) * Xf::S(0.08f, 0.06f, 0.2f), sh, m.mode, m.ex());
        m.g.add(P_SPHERE, cl * Xf::T(s * 0.05f, -0.04f, 0.14f) * Xf::RX(snip) * Xf::S(0.08f, 0.05f, 0.18f), dk, m.mode, m.ex());
        m.cyl(s * 0.1f, 0.42f, 0.14f, 0.03f, 0.2f, 0.03f, dk);
      }
      drawEyes(c.g, m.base * Xf::T(0, 0.55f, 0.16f), 0.07f, 0.1f, V2{std::sin(t * 0.3f) * 0.6f, 0}, V2{std::sin(t * 0.3f) * 0.6f, 0}, 0.f, 0.3f, true, true, -1.f, 0.5f);   // grumpy lids
      m.box(0, 0.3f, 0.29f, 0.14f, 0.02f, 0.02f, C(90, 30, 20), 0, 0, 0.3f);
      return true; }
    default: return false;
  }
}

// ====================================================================== bathing huts
static void ridgeRoofZ(M& m, float hw, float hd, float y, float rh, float over, Color roof, Color fascia) {
  // a gable roof whose ridge runs front to back (the gable faces the road), with white bargeboards
  float run = hw + over;
  float slope = std::sqrt(run * run + rh * rh), ang = std::atan2(rh, run);
  for (int s = -1; s <= 1; s += 2) {
    m.rboxm(MAT_ROOF, s * run * 0.5f, y + rh * 0.5f + 0.06f, 0, slope + 0.05f, 0.14f, hd * 2.f + over * 2.f, 0.05f, roof, 0, 0, -s * ang);
    m.rbox(s * run * 0.5f, y + rh * 0.5f + 0.02f, hd + over + 0.02f, slope + 0.1f, 0.2f, 0.06f, 0.03f, fascia, 0, 0, -s * ang);
  }
  m.rbox(0, y + rh + 0.13f, 0, 0.18f, 0.12f, hd * 2.f + over * 2.f + 0.04f, 0.04f, fascia);
}

static bool drawHut(DrawCtx& c, const Lot& l, int idx) {
  Gfx& g = c.g;
  Xf base = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
  M m{g, base, 0, Mode::Toon};
  const float hw = l.hw, hd = l.hd, hh = l.hh, lift = 0.38f;
  const Color wall = l.wall, door = l.door, trim = l.trim, roof = l.roof;
  shadow(c, l.center, hw * 2.6f, hd * 2.8f, l.yaw, 0.55f);
  // stilts and a raised floor, a front deck with two steps
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rboxm(MAT_WOOD, sx * (hw - 0.12f), lift * 0.5f, sz * (hd - 0.12f), 0.2f, lift, 0.2f, 0.04f, kDrift);
  m.rboxm(MAT_WOOD, 0, lift - 0.06f, 0.45f, hw * 2.f + 0.1f, 0.12f, hd * 2.f + 0.9f, 0.03f, C(178, 140, 100));
  for (int i = 0; i < 2; i++) m.rboxm(MAT_WOOD, 0, 0.1f + i * 0.13f - 0.06f, hd + 0.95f + (1 - i) * 0.3f - 0.15f, 1.4f, 0.1f, 0.3f, 0.03f, C(170, 132, 94));
  // the box: wall colour with bold white stripes on every face
  float wy = lift, wh = hh - lift;
  m.rboxm(MAT_WOOD, 0, wy + wh * 0.5f, 0, hw * 2.f, wh, hd * 2.f, 0.06f, wall);
  const float sw = 0.3f;
  int nf = (int)(hw * 2.f / sw);
  for (int i = 0; i < nf; i += 2) {
    float x = -hw + (i + 0.5f) * (hw * 2.f / nf) + (hw * 2.f / nf) * 1.f;
    if (x > hw - 0.05f) continue;
    if (std::fabs(x) > 0.72f) m.rbox(x, wy + wh * 0.5f, hd + 0.015f, hw * 2.f / nf, wh - 0.04f, 0.03f, 0.01f, trim);   // front (the doors sit in the middle)
    m.rbox(x, wy + wh * 0.5f, -hd - 0.015f, hw * 2.f / nf, wh - 0.04f, 0.03f, 0.01f, trim);
  }
  int ns = (int)(hd * 2.f / sw);
  for (int i = 0; i < ns; i += 2) {
    float z = -hd + (i + 1.5f) * (hd * 2.f / ns);
    if (z > hd - 0.05f) continue;
    for (int s = -1; s <= 1; s += 2) m.rbox(s * (hw + 0.015f), wy + wh * 0.5f, z, 0.03f, wh - 0.04f, hd * 2.f / ns, 0.01f, trim);
  }
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rbox(sx * hw, wy + wh * 0.5f, sz * hd, 0.14f, wh, 0.14f, 0.04f, trim);   // corner boards
  // gable front: wall coloured triangle, a round porthole window with the hut's number below
  float rh = 1.0f + hw * 0.3f;
  m.mat = MAT_WOOD; m.prism(0, hh + rh * 0.5f - 0.01f, 0, hw * 2.f, rh, hd * 2.f, wall); m.mat = 0;
  m.cyl(0, hh + rh * 0.38f, hd + 0.03f, 0.5f, 0.06f, 0.5f, trim, PI_F * 0.5f, 0);
  m.g.add(P_CYL, base * Xf::T(0, hh + rh * 0.38f, hd + 0.07f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.36f, 0.04f, 0.36f), C(150, 205, 240), Mode::Toon, exOf(0, MAT_GLASS));
  ridgeRoofZ(m, hw, hd, hh, rh, 0.28f, roof, trim);
  m.sph(0, hh + rh + 0.3f, hd + 0.25f, 0.18f, kStripe[(idx + 2) % 7]);   // finial
  // a pennant on a little pole at the back of the ridge, flapping in the breeze
  m.cyl(0, hh + rh + 0.6f, -hd * 0.6f, 0.04f, 1.2f, 0.04f, C(230, 230, 230));
  {
    float fl = std::sin(c.time * 7.f + idx) * 0.25f;
    Xf pf = base * Xf::T(0, hh + rh + 1.05f, -hd * 0.6f) * Xf::RY(fl + PI_F * 0.5f);
    g.add(P_PRISM, pf * Xf::T(0, 0, 0.35f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.3f, 0.7f, 0.02f), kStripe[(idx + 4) % 7], Mode::Toon);
  }
  // number plate
  m.rbox(0, hh - 0.32f, hd + 0.05f, 0.62f, 0.34f, 0.04f, 0.04f, trim);
  int num = l.sign;
  for (int dgt = 0; dgt < (num >= 10 ? 2 : 1); dgt++) {
    int d = num >= 10 ? (dgt == 0 ? num / 10 : num % 10) : num;
    float dx = (num >= 10 ? (dgt == 0 ? -0.1f : 0.1f) : 0.f);
    m.box(dx, hh - 0.32f, hd + 0.08f, 0.05f, 0.2f, 0.01f, C(40, 50, 80));
    if (d != 1) { m.box(dx, hh - 0.23f, hd + 0.08f, 0.13f, 0.035f, 0.01f, C(40, 50, 80)); m.box(dx, hh - 0.41f, hd + 0.08f, 0.13f, 0.035f, 0.01f, C(40, 50, 80)); }
  }
  // double doors: closed, or flung open on a hut that is in use (a deck chair and a towel inside)
  bool open = (idx % 3) == 0;
  float dw = 0.62f, dh = std::min(1.95f, wh - 0.5f);
  m.rbox(0, wy + dh * 0.5f + 0.02f, hd + 0.03f, dw * 2.f + 0.2f, dh + 0.14f, 0.05f, 0.02f, trim);
  if (open) {
    m.rbox(0, wy + dh * 0.5f + 0.02f, hd - 0.02f, dw * 2.f, dh, 0.04f, 0.02f, C(60, 44, 40));   // the dark inside
    for (int s = -1; s <= 1; s += 2) {
      Xf dl = base * Xf::T(s * dw, wy + 0.02f, hd + 0.04f) * Xf::RY(-s * 1.75f);
      M d{g, dl, 0, Mode::Toon};
      d.rboxm(MAT_WOOD, s * dw * 0.5f, dh * 0.5f, 0, dw - 0.03f, dh, 0.07f, 0.03f, door);
      d.rbox(s * dw * 0.5f, dh * 0.5f, 0.045f, dw - 0.25f, dh - 0.3f, 0.02f, 0.02f, mulc(door, 0.85f));
    }
    // inside: a striped deck chair and a towel on a hook
    m.rboxm(MAT_WOOD, -0.25f, wy + 0.4f, hd - 0.6f, 0.06f, 0.8f, 0.06f, 0.02f, kWood);
    m.box(-0.05f, wy + 0.5f, hd - 0.55f, 0.55f, 0.7f, 0.03f, kStripe[(idx + 1) % 7], 0, -0.35f);
    m.box(0.35f, wy + 1.2f, hd - 0.3f, 0.35f, 0.8f, 0.03f, kStripe[(idx + 5) % 7]);
  } else {
    for (int s = -1; s <= 1; s += 2) {
      m.rboxm(MAT_WOOD, s * dw * 0.5f, wy + dh * 0.5f + 0.02f, hd + 0.07f, dw - 0.04f, dh, 0.07f, 0.03f, door);
      m.rbox(s * dw * 0.5f, wy + dh * 0.62f, hd + 0.115f, dw - 0.24f, dh * 0.5f, 0.02f, 0.02f, mulc(door, 0.85f));
      m.rbox(s * dw * 0.5f, wy + dh * 0.2f, hd + 0.115f, dw - 0.24f, dh * 0.25f, 0.02f, 0.02f, mulc(door, 0.85f));
      m.sph(s * 0.08f, wy + dh * 0.5f, hd + 0.14f, 0.07f, C(235, 200, 80));
    }
    m.rboxm(MAT_METAL, 0.0f, wy + dh * 0.5f, hd + 0.15f, 0.05f, 0.18f, 0.04f, 0.01f, C(120, 120, 130));   // a padlock
  }
  // side windows with little shutters
  for (int s = -1; s <= 1; s += 2) {
    M sm{g, base * Xf::T(s * (hw + 0.02f), 0, 0) * Xf::RY(s * PI_F * 0.5f), 0, Mode::Toon};
    sm.rbox(0, wy + wh * 0.62f, 0.02f, 0.66f, 0.56f, 0.05f, 0.02f, trim);
    sm.rboxm(MAT_GLASS, 0, wy + wh * 0.62f, 0.05f, 0.5f, 0.4f, 0.03f, 0.01f, C(150, 205, 240));
    for (int k = -1; k <= 1; k += 2) sm.rboxm(MAT_WOOD, k * 0.45f, wy + wh * 0.62f, 0.04f, 0.22f, 0.56f, 0.04f, 0.02f, door);
  }
  // on the deck: a towel over the rail, a bucket and spade by the steps, flip-flops at the door
  for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_WOOD, s * (hw - 0.08f), lift + 0.45f, hd + 0.8f, 0.08f, 0.9f, 0.08f, 0.02f, trim);
  m.rboxm(MAT_WOOD, hw - 0.08f, lift + 0.86f, hd + 0.45f, 0.07f, 0.07f, 0.8f, 0.02f, trim);
  m.rboxm(MAT_WOOD, -hw + 0.08f, lift + 0.86f, hd + 0.45f, 0.07f, 0.07f, 0.8f, 0.02f, trim);
  if (idx % 2 == 0) {
    Color tc = kStripe[(idx + 3) % 7];
    m.box(hw - 0.08f, lift + 0.62f, hd + 0.45f, 0.08f, 0.5f, 0.66f, tc);
    m.box(hw - 0.03f, lift + 0.62f, hd + 0.45f, 0.02f, 0.5f, 0.12f, kWhite);
  }
  {
    Color bk = kStripe[(idx + 6) % 7];
    m.cyl(-0.95f, 0.17f, hd + 1.75f, 0.3f, 0.34f, 0.3f, bk);
    m.tor(-0.95f, 0.34f, hd + 1.75f, 0.32f, 0.4f, 0.32f, mulc(bk, 0.85f));
    m.cyl(-0.95f, 0.36f, hd + 1.75f, 0.26f, 0.02f, 0.26f, kSand);
    m.box(-0.7f, 0.42f, hd + 1.82f, 0.05f, 0.7f, 0.04f, C(250, 200, 50), 0, 0.2f, -0.4f);
    m.box(-0.58f, 0.1f, hd + 1.88f, 0.16f, 0.2f, 0.03f, C(250, 200, 50), 0, 0.2f, -0.4f);
  }
  if (idx % 4 == 1) for (int s = -1; s <= 1; s += 2) m.sph(0.6f + s * 0.12f, lift + 0.03f, hd + 0.6f, 0.13f, 0.04f, 0.3f, kStripe[(idx + 1) % 7]);
  return true;
}

bool drawBeachBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) {
  (void)md;
  if (l.kind != LotKind::Hut) return false;
  return drawHut(c, l, idx);
}

// ====================================================================== props
static void drawPalm(DrawCtx& c, const Prop& p, const Mood& mood) {
  float sc = p.scale;
  float t = c.time;
  float windK = 0.35f + mood.wind;
  float sway = std::sin(t * 1.1f + p.sway) * 0.04f * windK + std::sin(t * 2.7f + p.sway * 2.f) * 0.015f;
  // a curved, ringed trunk leaning toward the sea breeze
  float lean = 0.16f + 0.08f * (p.variant % 3);
  V3 pos = p.pos;
  Xf seg = Xf::T(pos) * Xf::RY(p.yaw);
  const int N = 9;
  float segL = 0.74f * sc;
  shadow(c, pos + V3{std::sin(p.yaw) * 1.6f * sc, 0, std::cos(p.yaw) * 1.6f * sc}, 4.6f * sc, 4.6f * sc, 0, 0.42f);
  c.g.add(P_CONE, Xf::T(pos) * Xf::T(0, 0.2f * sc, 0) * Xf::S(0.9f * sc, 0.4f * sc, 0.9f * sc), C(150, 120, 86), Mode::Toon, exOf(0, MAT_WOOD));
  for (int i = 0; i < N; i++) {
    float f = (float)i / N;
    float r = (0.5f - f * 0.17f) * sc;
    seg = seg * Xf::RX(lean / N * (1.f + f) + sway * 0.35f);
    Color bark = (i % 2) ? C(150, 116, 82) : C(132, 100, 70);
    c.g.add(P_CYL, seg * Xf::T(0, segL * 0.5f, 0) * Xf::S(r, segL * 1.04f, r), bark, Mode::Toon, exOf(0, MAT_WOOD));
    c.g.add(P_CYL, seg * Xf::T(0, segL * 0.94f, 0) * Xf::S(r * 1.12f, 0.1f * sc, r * 1.12f), mulc(bark, 0.8f), Mode::Toon, exOf(0, MAT_WOOD));
    seg = seg * Xf::T(0, segL, 0);
  }
  Xf top = seg;
  // coconuts
  for (int k = 0; k < 3; k++) c.g.add(P_SPHERE, top * Xf::T(std::cos(k * 2.1f) * 0.24f * sc, -0.18f * sc, std::sin(k * 2.1f) * 0.24f * sc) * Xf::S(0.34f * sc), C(110, 80, 40), Mode::Toon);
  c.g.add(P_SPHERE, top * Xf::T(0, 0.05f * sc, 0) * Xf::S(0.55f * sc, 0.4f * sc, 0.55f * sc), C(86, 130, 50), Mode::Toon, exOf(0, MAT_LEAF));
  // drooping fronds: each a chain of V-folded leaf segments, swaying in the wind
  const int NF = 8;
  bool nearCam = distXZ(p.pos, c.cam) < 46.f;
  Color g0 = mixcol(p.col, C(60, 150, 70), 0.4f), g1 = mixcol(p.col, C(130, 200, 80), 0.5f);
  for (int k = 0; k < NF; k++) {
    float a = k * TAU_F / NF + p.sway + (k % 2) * 0.2f;
    float fw = std::sin(t * 1.7f + k * 1.3f + p.sway) * 0.06f * windK;
    Xf fr = top * Xf::RY(a) * Xf::RX(-0.55f + (k % 2) * 0.25f + fw);
    int nseg = nearCam ? 4 : 3;
    float len = (nearCam ? 0.82f : 1.1f) * sc;
    for (int s = 0; s < nseg; s++) {
      float wdt = (0.5f - s * 0.085f) * sc;
      fr = fr * Xf::RX(0.32f + fw * 0.5f);
      Color col = s % 2 ? g1 : g0;
      if (nearCam) for (int sd = -1; sd <= 1; sd += 2) c.g.add(P_BOX, fr * Xf::T(sd * wdt * 0.25f, 0, len * 0.5f) * Xf::RZ(sd * 0.6f) * Xf::S(wdt * 0.55f, 0.03f, len * 1.04f), mulc(col, sd > 0 ? 1.f : 0.88f), Mode::Toon, exOf(0, MAT_LEAF));
      else c.g.add(P_BOX, fr * Xf::T(0, 0, len * 0.5f) * Xf::S(wdt, 0.03f, len * 1.02f), col, Mode::Toon, exOf(0, MAT_LEAF));
      fr = fr * Xf::T(0, 0, len);
    }
  }
}

static void drawTowel(M& m, float x, float z, float yaw, Color col, float w = 0.9f, float l = 1.8f) {
  m.rbox(x, 0.025f, z, w, 0.03f, l, 0.01f, col, yaw);
  M t{m.g, m.base * Xf::T(x, 0, z) * Xf::RY(yaw), 0, Mode::Toon};
  for (int i = 0; i < 3; i++) t.box(0, 0.045f, -l * 0.3f + i * l * 0.3f, w, 0.01f, l * 0.08f, kWhite);
  t.box(0, 0.045f, l * 0.5f - 0.06f, w, 0.012f, 0.06f, mulc(col, 0.8f));
}

static void parasolCanopy(DrawCtx& c, const Xf& top, float R, Color col, float spin) {
  const int N = 8;
  float panel = 2.f * R * std::sin(PI_F / N);
  float tilt = 0.3f;
  for (int i = 0; i < N; i++) {
    float a = spin + (i + 0.5f) * TAU_F / N;
    Xf pf = top * Xf::RY(a) * Xf::RX(tilt) * Xf::T(0, 0, R * 0.5f);
    c.g.add(P_PRISM, pf * Xf::RX(-PI_F * 0.5f) * Xf::S(panel * 1.02f, R, 0.04f), i % 2 ? kWhite : col, Mode::Toon);
    // scalloped valance
    Xf vf = top * Xf::RY(a) * Xf::RX(tilt) * Xf::T(0, -0.02f, R * 0.98f);
    c.g.add(P_SPHERE, vf * Xf::T(0, -0.1f, 0) * Xf::S(panel * 0.9f, 0.22f, 0.05f), i % 2 ? col : kWhite, Mode::Toon);
  }
  c.g.add(P_SPHERE, top * Xf::T(0, 0.08f, 0) * Xf::S(0.14f), col, Mode::Toon);
}

static void drawSunbather(DrawCtx& c, const Xf& f, int seed) {
  M m{c.g, f, 0, Mode::Toon};
  Color suit = kStripe[seed % 7], skin = seed % 2 ? C(250, 170, 140) : kSkin;   // a bit pink
  m.sph(0, 0.2f, 0, 0.62f, 0.32f, 1.0f, skin);
  m.sph(0, 0.24f, 0.05f, 0.64f, 0.26f, 0.5f, suit);
  for (int s = -1; s <= 1; s += 2) m.cyl(s * 0.16f, 0.14f, -0.75f, 0.2f, 0.9f, 0.2f, skin, PI_F * 0.5f, 0);
  float wig = std::sin(c.time * 3.f + seed) * 0.3f;
  for (int s = -1; s <= 1; s += 2) m.sph(s * 0.17f, 0.2f, -1.2f, 0.16f, 0.22f, 0.12f, skin), m.box(s * 0.17f, 0.32f + wig * (s > 0 ? 0.1f : 0.f), -1.22f, 0.12f, 0.08f, 0.05f, skin);
  for (int s = -1; s <= 1; s += 2) m.cyl(s * 0.36f, 0.22f, 0.62f, 0.14f, 0.6f, 0.14f, skin, -0.4f, s * 1.0f);   // hands behind the head
  m.sph(0, 0.26f, 0.72f, 0.42f, skin);
  m.sph(0, 0.38f, 0.7f, 0.44f, 0.22f, 0.4f, seed % 3 == 0 ? C(250, 220, 120) : C(110, 70, 40));   // hair
  m.box(0, 0.4f, 0.86f, 0.38f, 0.1f, 0.06f, C(30, 30, 40));   // sunglasses
  m.sph(0, 0.27f, 0.93f, 0.09f, C(255, 255, 255));            // zinc on the nose
  if (seed % 2) { m.box(0, 0.42f, 0.2f, 0.5f, 0.04f, 0.36f, kStripe[(seed + 3) % 7], 0, -0.25f); }   // a magazine on the tummy
}

static void drawDeckChair(M& m, float x, float z, float yaw, Color canvas) {
  M d{m.g, m.base * Xf::T(x, 0, z) * Xf::RY(yaw), 0, Mode::Toon};
  for (int s = -1; s <= 1; s += 2) {
    d.rboxm(MAT_WOOD, s * 0.3f, 0.45f, -0.1f, 0.06f, 0.06f, 1.2f, 0.02f, kWood, 0, 0.75f);
    d.rboxm(MAT_WOOD, s * 0.3f, 0.3f, 0.25f, 0.06f, 0.06f, 0.75f, 0.02f, kWood, 0, -0.45f);
  }
  d.box(0, 0.5f, -0.1f, 0.56f, 0.02f, 1.05f, canvas, 0, 0.72f);
  for (int i = 0; i < 3; i++) d.box(-0.18f + i * 0.18f, 0.51f, -0.1f, 0.08f, 0.021f, 1.04f, kWhite, 0, 0.72f);
}

static void drawLifeguard(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  shadow(c, p.pos, 4.2f, 4.2f, p.yaw, 0.5f);
  const float H = 2.6f;
  const BeachSim* b = c.game ? &c.game->plc.beach : nullptr;
  bool alarm = b && (b->phase >= 1 && b->phase <= 3);
  // stilts with cross braces
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rboxm(MAT_WOOD, sx * 1.0f, H * 0.5f, sz * 1.0f, 0.18f, H, 0.18f, 0.04f, kWhite, 0, sz * 0.05f, -sx * 0.05f);
  for (int s = -1; s <= 1; s += 2) {
    g.add(P_BOX, base * Xf::T(s * 1.0f, H * 0.45f, 0) * Xf::RX(0.85f) * Xf::S(0.08f, 0.08f, 2.7f), kWhite, Mode::Toon, exOf(0, MAT_WOOD));
    g.add(P_BOX, base * Xf::T(0, H * 0.45f, s * 1.0f) * Xf::RZ(0.85f) * Xf::S(2.7f, 0.08f, 0.08f), kWhite, Mode::Toon, exOf(0, MAT_WOOD));
  }
  // platform, cabin, roof
  m.rboxm(MAT_WOOD, 0, H + 0.06f, 0.3f, 2.5f, 0.14f, 3.0f, 0.03f, C(200, 170, 130));
  m.rboxm(MAT_WOOD, 0, H + 1.0f, -0.4f, 2.1f, 1.8f, 1.5f, 0.05f, p.col);
  for (int i = 0; i < 4; i++) m.rbox(-0.75f + i * 0.5f, H + 1.0f, 0.37f, 0.22f, 1.8f, 0.02f, 0.01f, kWhite);
  m.rboxm(MAT_GLASS, 0, H + 1.3f, 0.39f, 1.3f, 0.6f, 0.03f, 0.02f, C(150, 205, 240));
  m.rboxm(MAT_ROOF, 0, H + 2.05f, -0.1f, 2.7f, 0.14f, 2.6f, 0.05f, kWhite, 0, -0.12f);
  m.rbox(0, H + 2.0f, 1.18f, 2.7f, 0.12f, 0.05f, 0.02f, p.col);
  // railing round the front of the platform
  for (int i = 0; i < 6; i++) m.rbox(-1.2f + i * 0.48f, H + 0.5f, 1.78f, 0.06f, 0.8f, 0.06f, 0.02f, kWhite);
  m.rbox(0, H + 0.9f, 1.78f, 2.5f, 0.08f, 0.08f, 0.02f, kWhite);
  for (int s = -1; s <= 1; s += 2) m.rbox(s * 1.2f, H + 0.9f, 1.0f, 0.08f, 0.08f, 1.6f, 0.02f, kWhite);
  // the ramp down to the sand (toward the road)
  g.add(P_BOX, base * Xf::T(0.6f, H * 0.5f, 2.95f) * Xf::RX(0.72f) * Xf::S(0.8f, 0.08f, 3.4f), C(200, 170, 130), Mode::Toon, exOf(0, MAT_WOOD));
  for (int i = 0; i < 6; i++) g.add(P_BOX, base * Xf::T(0.6f, H * 0.12f + i * H * 0.15f, 3.9f - i * 0.38f) * Xf::S(0.8f, 0.05f, 0.08f), mulc(C(200, 170, 130), 0.85f), Mode::Toon);
  // a lifebuoy on the cabin and the flag: green for swimming, red when the wave is coming
  m.tor(-0.7f, H + 1.0f, 0.42f, 0.7f, 0.7f, 0.7f, C(240, 70, 60), PI_F * 0.5f, 0);
  for (int k = 0; k < 4; k++) m.box(-0.7f + std::cos(k * 1.57f + 0.78f) * 0.28f, H + 1.0f + std::sin(k * 1.57f + 0.78f) * 0.28f, 0.48f, 0.12f, 0.12f, 0.06f, kWhite, 0, 0, k * 1.57f + 0.78f);
  m.cyl(1.05f, H + 2.9f, -0.9f, 0.06f, 2.0f, 0.06f, C(220, 220, 225));
  Color flag = alarm ? (std::fmod(c.time * 3.f, 1.f) < 0.5f ? C(240, 40, 40) : C(255, 200, 40)) : C(60, 190, 80);
  float fl = std::sin(c.time * 6.f + p.sway) * 0.2f;
  Xf ff = base * Xf::T(1.05f, H + 3.55f, -0.9f) * Xf::RY(fl + 0.6f);
  g.add(P_BOX, ff * Xf::T(0, 0, 0.5f) * Xf::S(0.03f, 0.6f, 1.0f), flag, Mode::Toon);
  if (alarm) drawBillboard(c, base.apply(V3{1.05f, H + 3.55f, -0.4f}), 1.6f, C(255, 80, 60), Mode::Add, 0.4f + 0.3f * std::sin(c.time * 12.f));
  // the lifeguard: watching the sea through binoculars, frantically waving when the wave comes
  {
    Xf lg = base * Xf::T(-0.5f, H + 0.13f, 1.25f) * Xf::RY(alarm ? 0.f : PI_F + std::sin(c.time * 0.4f + p.sway) * 0.5f);
    M q{g, lg, 0, Mode::Toon};
    for (int s = -1; s <= 1; s += 2) q.cyl(s * 0.14f, 0.38f, 0, 0.17f, 0.76f, 0.17f, kSkin);
    q.rbox(0, 0.86f, 0, 0.5f, 0.34f, 0.32f, 0.12f, C(230, 50, 50));     // red shorts
    q.sph(0, 1.28f, 0, 0.56f, 0.7f, 0.42f, C(240, 180, 140));            // tanned
    q.sph(0, 1.82f, 0.02f, 0.44f, kSkin);
    q.sph(0, 2.0f, -0.02f, 0.4f, 0.2f, 0.4f, C(250, 220, 90));          // sun-bleached hair
    q.box(0, 1.86f, 0.2f, 0.36f, 0.09f, 0.06f, C(30, 30, 40));          // shades
    q.sph(0, 1.76f, 0.22f, 0.08f, C(255, 255, 255));                    // zinc
    q.eyes(0, 1.9f, 0.21f, 0.05f, 0.07f, 0, 0);
    if (alarm) {
      float w = std::sin(c.time * 14.f) * 0.6f;
      for (int s = -1; s <= 1; s += 2) q.cyl(s * 0.4f, 1.75f, 0, 0.12f, 0.7f, 0.12f, kSkin, 0, s * (2.6f + w * s));
      q.cyl(0.1f, 1.74f, 0.25f, 0.06f, 0.1f, 0.06f, C(250, 200, 40), PI_F * 0.5f, 0);   // whistle
    } else {
      for (int s = -1; s <= 1; s += 2) q.cyl(s * 0.2f, 1.55f, 0.22f, 0.11f, 0.5f, 0.11f, kSkin, -1.3f, s * 0.2f);
      q.rbox(0, 1.86f, 0.32f, 0.34f, 0.14f, 0.16f, 0.05f, C(40, 40, 46));     // binoculars
    }
  }
}

static void drawBoat(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  shadow(c, p.pos, 2.4f, 4.6f, p.yaw, 0.55f);
  Color hull = p.col, in = C(170, 130, 92), band = p.col.r > 200 && p.col.g > 200 ? C(60, 120, 200) : kWhite;
  if (p.variant == 1) {   // upside down, keel up, a crab sunning on top
    g.add(P_DOME, base * Xf::T(0, 0.02f, 0) * Xf::S(1.7f, 1.1f, 4.2f), hull, Mode::Toon, exOf(0, MAT_GLOSS));
    g.add(P_CYL, base * Xf::T(0, 0.08f, 0) * Xf::S(1.72f, 0.1f, 4.22f), band, Mode::Toon);
    m.rboxm(MAT_WOOD, 0, 0.58f, 0, 0.1f, 0.06f, 3.6f, 0.02f, C(130, 96, 66));
    m.sph(0.1f, 0.62f, 0.6f, 0.34f, 0.14f, 0.26f, C(235, 85, 55));
    drawEyes(g, base * Xf::T(0.1f, 0.72f, 0.72f), 0.04f, 0.06f, V2{0, 0}, V2{0, 0}, 0.f);
    return;
  }
  // upright: a bowl of a hull, a rim, two benches, oars across
  g.add(P_DOME, base * Xf::T(0, 0.62f, 0) * Xf::RX(PI_F) * Xf::S(1.7f, 1.1f, 4.2f), hull, Mode::Toon, exOf(0, MAT_GLOSS));
  g.add(P_CYL, base * Xf::T(0, 0.55f, 0) * Xf::S(1.62f, 0.06f, 4.1f), in, Mode::Toon, exOf(0, MAT_WOOD));
  g.add(P_TORUS, base * Xf::T(0, 0.62f, 0) * Xf::S(1.78f, 0.6f, 4.3f), mulc(hull, 0.85f), Mode::Toon);
  g.add(P_TORUS, base * Xf::T(0, 0.45f, 0) * Xf::S(1.66f, 0.5f, 4.04f), band, Mode::Toon);
  for (int k = -1; k <= 1; k++) m.rboxm(MAT_WOOD, 0, 0.62f, k * 1.05f, 1.45f, 0.08f, 0.32f, 0.02f, C(190, 150, 104));
  if (p.variant == 2) {   // a little sailing dinghy: mast with the sail furled, a rudder
    m.cyl(0, 2.0f, 0.7f, 0.1f, 3.0f, 0.1f, C(220, 220, 225));
    m.cyl(0, 0.95f, -0.2f, 0.08f, 1.9f, 0.08f, C(220, 220, 225), PI_F * 0.5f, 0);
    m.cyl(0, 1.02f, -0.2f, 0.22f, 1.7f, 0.22f, C(250, 250, 245), PI_F * 0.5f, 0);
    for (int i = 0; i < 3; i++) m.cyl(0, 1.02f, -0.8f + i * 0.6f, 0.26f, 0.06f, 0.26f, kStripe[0], PI_F * 0.5f, 0);
    m.rboxm(MAT_WOOD, 0, 0.45f, -2.1f, 0.06f, 0.7f, 0.4f, 0.02f, C(190, 150, 104));
  } else {
    for (int s = -1; s <= 1; s += 2) {
      Xf oar = base * Xf::T(s * 0.25f, 0.72f, 0.2f) * Xf::RY(s * 0.12f);
      g.add(P_CYL, oar * Xf::RX(PI_F * 0.5f) * Xf::S(0.07f, 2.6f, 0.07f), C(190, 150, 104), Mode::Toon, exOf(0, MAT_WOOD));
      g.add(P_BOX, oar * Xf::T(0, 0, -1.3f) * Xf::S(0.24f, 0.04f, 0.6f), C(190, 150, 104), Mode::Toon, exOf(0, MAT_WOOD));
    }
    m.tor(0, 0.24f, 2.25f, 0.44f, 0.44f, 0.44f, C(240, 240, 240), PI_F * 0.5f, 0);   // a fender at the bow
    m.cyl(0.0f, 0.12f, 2.6f, 0.05f, 0.6f, 0.05f, C(200, 180, 130), 0.9f, 0);        // rope to a stake in the sand
  }
  // a gull keeps watch on the bow of some boats
  if (r01((uint32_t)(p.pos.x * 10.f), (uint32_t)(p.pos.z * 10.f)) > 0.5f) drawGull(c, base.apply(V3{0, 0.62f, 1.55f}), p.yaw + 2.6f, 0, false, p.sway, 0.85f);
}

static void drawKiosk(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  shadow(c, p.pos, 5.f, 4.f, p.yaw, 0.55f);
  const float W = 3.4f, D = 2.6f, H = 2.6f;
  Color col = p.col;
  m.rboxm(MAT_CONCRETE, 0, 0.1f, 0, W + 0.3f, 0.2f, D + 0.3f, 0.04f, C(220, 214, 200));
  m.rboxm(MAT_WOOD, 0, H * 0.5f + 0.2f, 0, W, H, D, 0.08f, kWhite);
  for (int i = 0; i < 6; i++) {
    float x = -W * 0.5f + (i + 0.5f) * W / 6.f;
    if (i % 2 == 0) { m.rbox(x, 0.7f, D * 0.5f + 0.02f, W / 6.f, 1.0f, 0.03f, 0.01f, col); m.rbox(x, H * 0.5f + 0.2f, -D * 0.5f - 0.02f, W / 6.f, H, 0.03f, 0.01f, col); }
  }
  // the serving hatch with a counter and a fridge of colours inside, a smiling vendor
  m.rbox(0, 1.75f, D * 0.5f - 0.02f, W - 0.6f, 1.2f, 0.05f, 0.02f, C(60, 46, 44));
  m.rboxm(MAT_WOOD, 0, 1.18f, D * 0.5f + 0.2f, W - 0.3f, 0.08f, 0.5f, 0.02f, C(250, 245, 236));
  for (int i = 0; i < 5; i++) m.cyl(-1.0f + i * 0.5f, 1.32f, D * 0.5f + 0.18f, 0.16f, 0.18f, 0.16f, i % 2 ? C(255, 170, 200) : C(170, 240, 200));   // tubs on the counter
  {
    float bob = std::sin(c.time * 2.f + p.sway) * 0.05f;
    Xf vh = base * Xf::T(0.4f, 1.55f + bob, D * 0.5f - 0.3f);
    M v{g, vh, 0, Mode::Toon};
    v.sph(0, 0, 0, 0.7f, 0.66f, 0.5f, C(240, 240, 250));
    v.sph(0, 0.52f, 0.02f, 0.5f, kSkin);
    v.cyl(0, 0.82f, 0, 0.5f, 0.24f, 0.5f, kWhite);   // paper hat
    v.box(0, 0.82f, 0.02f, 0.52f, 0.06f, 0.52f, col);
    v.sph(0, 0.42f, 0.24f, 0.16f, 0.06f, 0.05f, C(120, 60, 50));   // moustache
    v.eyes(0, 0.58f, 0.22f, 0.06f, 0.08f, std::sin(c.time * 0.7f) * 0.5f, 0);
    float wave = std::sin(c.time * 5.f + p.sway);
    v.cyl(0.4f, 0.2f, 0.1f, 0.14f, 0.6f, 0.14f, C(240, 240, 250), 0, -2.3f - wave * 0.3f);
  }
  // striped awning
  for (int i = 0; i < 7; i++) {
    float x = -W * 0.5f + (i + 0.5f) * W / 7.f;
    m.box(x, 2.45f, D * 0.5f + 0.5f, W / 7.f + 0.01f, 0.05f, 1.1f, i % 2 ? kWhite : col, 0, 0.35f);
    m.sph(x, 2.22f, D * 0.5f + 1.03f, W / 7.f * 0.95f, 0.22f, 0.06f, i % 2 ? col : kWhite);
  }
  m.rboxm(MAT_ROOF, 0, H + 0.3f, 0, W + 0.4f, 0.16f, D + 0.4f, 0.05f, mulc(col, 0.9f));
  // a giant ice-cream cone on the roof, very pleased with itself
  {
    Xf ic = base * Xf::T(0, H + 0.4f, -0.1f) * Xf::RY(std::sin(c.time * 0.6f + p.sway) * 0.3f);
    M q{g, ic, 0, Mode::Toon};
    q.cone(0, 0.75f, 0, 1.0f, 1.5f, 1.0f, C(222, 170, 96), PI_F, 0);
    for (int i = 0; i < 4; i++) q.tor(0, 0.4f + i * 0.28f, 0, 0.42f + i * 0.17f, 0.25f, 0.42f + i * 0.17f, C(196, 140, 72));
    q.sph(0, 1.62f, 0, 1.12f, 0.9f, 1.12f, p.variant ? C(150, 225, 190) : C(255, 170, 200));
    q.sph(0.05f, 2.12f, 0.04f, 0.9f, 0.72f, 0.9f, C(252, 244, 220));
    q.sph(0, 2.5f, 0, 0.6f, 0.5f, 0.6f, C(130, 80, 50));
    q.sph(0.05f, 2.82f, 0, 0.26f, C(230, 30, 50));
    q.cyl(0.12f, 3.0f, 0, 0.03f, 0.3f, 0.03f, C(60, 120, 40), 0, -0.4f);
    for (int k = 0; k < 7; k++) q.box(std::cos(k * 2.3f) * 0.42f, 2.2f + std::sin(k * 1.7f) * 0.18f, std::sin(k * 2.3f) * 0.42f, 0.12f, 0.04f, 0.04f, kStripe[k % 7], k * 0.7f);   // sprinkles
    q.eyes(0, 1.72f, 0.52f, 0.12f, 0.16f, std::sin(c.time) * 0.4f, 0.f);
    q.tor(0, 1.5f, 0.5f, 0.26f, 0.2f, 0.1f, C(120, 40, 50), PI_F * 0.5f, 0);   // grin
  }
  // a menu board and a little sign with a cone on it, a bin, bunting
  m.rboxm(MAT_WOOD, W * 0.5f + 0.75f, 0.55f, D * 0.5f + 0.6f, 0.8f, 1.1f, 0.08f, 0.03f, C(60, 60, 70), 0.25f, -0.15f);
  for (int i = 0; i < 4; i++) m.box(W * 0.5f + 0.75f, 0.85f - i * 0.18f, D * 0.5f + 0.66f, 0.5f - (i % 2) * 0.15f, 0.05f, 0.02f, kStripe[i % 7], 0.25f, -0.15f);
  m.cyl(-W * 0.5f - 0.55f, 0.45f, D * 0.5f - 0.2f, 0.6f, 0.9f, 0.6f, C(70, 150, 90));
  m.cyl(-W * 0.5f - 0.55f, 0.92f, D * 0.5f - 0.2f, 0.66f, 0.06f, 0.66f, C(60, 130, 80));
  for (int i = 0; i < 6; i++) {
    float x = -W * 0.5f + i * W / 5.f;
    m.prism(x, H + 0.05f, D * 0.5f + 0.24f, 0.32f, -0.34f, 0.02f, kStripe[(i + 2) % 7]);
  }
}

static void drawPier(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  const float W = 4.6f, Y = 1.7f, L0 = 2.8f, L1 = 58.f;
  Color wood = C(170, 130, 92), post = C(240, 240, 236), dark = C(110, 84, 60);
  // the steps up from the sand
  for (int i = 0; i < 6; i++) { float z = i * L0 / 6.f; float y = (i + 1) * Y / 6.f; m.rboxm(MAT_WOOD, 0, y * 0.5f, z + 0.25f, 3.6f, y, 0.5f, 0.03f, mulc(wood, 0.95f + 0.05f * (i % 2))); }
  for (int s = -1; s <= 1; s += 2) g.add(P_BOX, base * Xf::T(s * 1.86f, Y * 0.5f + 0.5f, L0 * 0.5f) * Xf::RX(-0.55f) * Xf::S(0.1f, 0.1f, 3.4f), post, Mode::Toon);
  // deck in plank runs, on piles with cross braces
  float camZ = toLocal(c.cam, V3{p.pos.x, 0, p.pos.z}, p.yaw).z;
  for (float z = L0; z < L1; z += 6.f) {
    float zl = std::min(6.f, L1 - z);
    m.rboxm(MAT_WOOD, 0, Y, z + zl * 0.5f, W, 0.22f, zl - 0.04f, 0.04f, wood);
    m.rbox(0, Y - 0.18f, z + zl * 0.5f, W + 0.1f, 0.14f, zl, 0.03f, dark);
  }
  for (float z = L0 + 1.f; z < L1; z += 4.f) {
    bool near = std::fabs(z - camZ) < 50.f;
    for (int s = -1; s <= 1; s += 2) {
      m.cyl(s * (W * 0.5f - 0.25f), Y * 0.5f - 1.1f, z, 0.36f, Y + 2.2f, 0.36f, dark);
      if (near) g.add(P_BOX, base * Xf::T(s * (W * 0.5f - 0.25f), 0.2f, z + 2.f) * Xf::RX(0.6f) * Xf::S(0.12f, 0.12f, 4.4f), dark, Mode::Toon);
    }
    if (near) g.add(P_BOX, base * Xf::T(0, 0.1f, z) * Xf::RZ(0.4f) * Xf::S(W, 0.12f, 0.12f), dark, Mode::Toon);
  }
  // white railings with posts, Victorian lamps, benches, lifebuoys
  for (int s = -1; s <= 1; s += 2) {
    for (float z = L0; z <= L1; z += 2.f) m.rbox(s * (W * 0.5f - 0.06f), Y + 0.55f, z, 0.1f, 0.9f, 0.1f, 0.03f, post);
    for (float z = L0; z < L1; z += 12.f) { float zl = std::min(12.f, L1 - z); m.rbox(s * (W * 0.5f - 0.06f), Y + 1.0f, z + zl * 0.5f, 0.1f, 0.1f, zl, 0.03f, post); m.rbox(s * (W * 0.5f - 0.06f), Y + 0.6f, z + zl * 0.5f, 0.05f, 0.05f, zl, 0.02f, post); }
  }
  for (float z = L0 + 6.f; z < L1 - 4.f; z += 12.f) {
    int k = (int)(z / 12.f);
    float s = (k % 2) ? 1.f : -1.f;
    m.cyl(s * (W * 0.5f - 0.15f), Y + 1.8f, z, 0.14f, 3.2f, 0.14f, C(40, 70, 80));
    m.sph(s * (W * 0.5f - 0.15f), Y + 3.5f, z, 0.5f, c.night ? C(255, 236, 170) : C(250, 248, 236));
    m.cone(s * (W * 0.5f - 0.15f), Y + 3.85f, z, 0.34f, 0.3f, 0.34f, C(40, 70, 80));
    if (c.night) drawBillboard(c, base.apply(V3{s * (W * 0.5f - 0.15f), Y + 3.5f, z}), 3.f, C(255, 220, 140), Mode::Add, 0.5f);
    // bench facing the sea view
    m.rboxm(MAT_WOOD, -s * (W * 0.5f - 0.55f), Y + 0.5f, z + 3.f, 0.5f, 0.08f, 1.8f, 0.02f, C(130, 90, 60));
    m.rboxm(MAT_WOOD, -s * (W * 0.5f - 0.32f), Y + 0.8f, z + 3.f, 0.08f, 0.5f, 1.8f, 0.02f, C(130, 90, 60));
    m.tor(s * (W * 0.5f + 0.0f), Y + 0.75f, z + 5.f, 0.62f, 0.62f, 0.62f, C(240, 70, 60), 0, PI_F * 0.5f);
  }
  // the pavilion at the end: an octagon with a striped onion dome and a flag
  {
    float z = L1 + 2.5f;
    m.rboxm(MAT_WOOD, 0, Y, z, 7.f, 0.24f, 7.f, 0.05f, wood);
    for (int i = 0; i < 8; i++) { float a = i * TAU_F / 8.f; m.cyl(std::cos(a) * 3.2f, Y + 1.4f, z + std::sin(a) * 3.2f, 0.22f, 2.8f, 0.22f, post); }
    m.cyl(0, Y + 0.4f, z, 6.2f, 0.6f, 6.2f, C(240, 240, 236));
    m.cyl(0, Y + 2.9f, z, 7.2f, 0.3f, 7.2f, C(240, 240, 236));
    for (int i = 0; i < 8; i++) { float a = i * TAU_F / 8.f; Xf sf = base * Xf::T(0, Y + 3.0f, z) * Xf::RY(a); g.add(P_PRISM, sf * Xf::T(0, 1.2f, 1.6f) * Xf::RX(0.7f) * Xf::RX(-PI_F * 0.5f) * Xf::S(2.7f, 3.4f, 0.1f) * Xf::RX(PI_F * 0.5f), i % 2 ? kWhite : C(230, 60, 60), Mode::Toon); }
    g.add(P_DOME, base * Xf::T(0, Y + 3.0f, z) * Xf::S(6.8f, 5.0f, 6.8f), C(230, 60, 60), Mode::Toon, exOf(0, MAT_ROOF));
    for (int i = 0; i < 8; i++) { float a = i * TAU_F / 8.f + 0.39f; g.add(P_BOX, base * Xf::T(std::cos(a) * 2.6f, Y + 4.1f, z + std::sin(a) * 2.6f) * Xf::RY(-a) * Xf::RZ(0.0f) * Xf::S(0.3f, 2.2f, 0.06f), kWhite, Mode::Toon); }
    m.cyl(0, Y + 6.0f, z, 0.08f, 2.4f, 0.08f, C(220, 220, 225));
    float fl = std::sin(c.time * 6.f + p.sway) * 0.2f;
    g.add(P_BOX, base * Xf::T(0, Y + 6.9f, z) * Xf::RY(fl + 0.8f) * Xf::T(0, 0, 0.5f) * Xf::S(0.03f, 0.55f, 1.0f), C(60, 140, 230), Mode::Toon);
    // a fisherman with a rod, line into the sea; a telescope on a stand
    Xf fm = base * Xf::T(1.6f, Y + 0.12f, L1 - 1.f) * Xf::RY(0.4f);
    M q{g, fm, 0, Mode::Toon};
    q.rboxm(MAT_WOOD, 0, 0.3f, 0, 0.6f, 0.6f, 0.5f, 0.05f, C(60, 120, 180));   // stool / cool box
    q.sph(0, 0.85f, 0, 0.7f, 0.8f, 0.6f, C(240, 200, 60));                       // yellow oilskin
    q.sph(0, 1.38f, 0.02f, 0.44f, kSkin);
    q.cone(0, 1.62f, 0, 0.6f, 0.3f, 0.6f, C(240, 200, 60));
    q.sph(0, 1.3f, 0.18f, 0.3f, 0.2f, 0.16f, C(235, 235, 235));                  // beard
    q.eyes(0, 1.44f, 0.2f, 0.05f, 0.07f, 0.3f, 0);
    float bend = std::sin(c.time * 1.3f) * 0.05f;
    g.add(P_CYL, fm * Xf::T(0.15f, 1.0f, 0.3f) * Xf::RX(1.0f + bend) * Xf::T(0, 1.4f, 0) * Xf::S(0.04f, 2.8f, 0.04f), C(60, 60, 70), Mode::Toon);
    V3 tip = fm.apply(V3{0.15f, 1.0f + std::cos(1.0f + bend) * 2.8f, 0.3f + std::sin(1.0f + bend) * 2.8f});
    V3 bob = tip + V3{0, -tip.y + 0.05f + std::sin(c.time * 2.f) * 0.04f, 0} + (tip - fm.t) * 0.25f;
    g.add(P_CYL, between(tip, bob, 0.012f), C(230, 230, 230), Mode::Lit);
    g.add(P_SPHERE, Xf::T(bob) * Xf::S(0.16f), C(240, 60, 50), Mode::Toon);
    m.cyl(-1.6f, Y + 0.6f, L1 - 2.f, 0.08f, 1.0f, 0.08f, C(60, 60, 70));
    g.add(P_CYL, base * Xf::T(-1.6f, Y + 1.2f, L1 - 2.f) * Xf::RY(std::sin(c.time * 0.3f) * 0.8f) * Xf::RX(1.35f) * Xf::S(0.22f, 0.9f, 0.22f), C(200, 160, 60), Mode::Toon, exOf(0, MAT_METAL));
  }
}

static void drawDeco(DrawCtx& c, const Prop& p) {
  Gfx& g = c.g;
  Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  float sc = p.scale;
  int v = p.variant % 16;
  switch (v) {
    case 0: {   // a sandcastle somebody is very proud of
      Color s0 = C(226, 196, 136), s1 = C(240, 214, 160);
      m.cyl(0, 0.08f * sc, 0, 1.6f * sc, 0.16f * sc, 1.6f * sc, mulc(s0, 0.92f));
      m.cyl(0, 0.3f * sc, 0, 0.8f * sc, 0.4f * sc, 0.8f * sc, s0);
      m.cone(0, 0.64f * sc, 0, 0.6f * sc, 0.4f * sc, 0.6f * sc, s1);
      for (int i = 0; i < 3; i++) { float a = i * 2.1f; m.cyl(std::cos(a) * 0.62f * sc, 0.22f * sc, std::sin(a) * 0.62f * sc, 0.36f * sc, 0.44f * sc, 0.36f * sc, s1); }
      m.cyl(0, 0.03f, 0, 2.2f * sc, 0.02f, 2.2f * sc, C(120, 170, 190));   // moat
      m.cyl(0, 0.95f * sc, 0, 0.02f, 0.4f, 0.02f, C(120, 90, 60));
      m.box(0.08f, 1.08f * sc, 0, 0.16f, 0.1f, 0.01f, kStripe[(int)(p.sway * 3.f) % 7]);
      break; }
    case 1: {   // bucket and spade
      m.cyl(0, 0.17f, 0, 0.36f, 0.34f, 0.36f, p.col);
      m.tor(0, 0.34f, 0, 0.38f, 0.4f, 0.38f, mulc(p.col, 0.85f));
      m.tor(0, 0.36f, 0, 0.36f, 0.36f, 0.06f, C(230, 230, 230), PI_F * 0.5f, 0);
      m.box(0.45f, 0.08f, 0.1f, 0.06f, 0.04f, 0.6f, C(250, 210, 60), 0.4f, 0.1f);
      m.box(0.52f, 0.06f, 0.42f, 0.2f, 0.03f, 0.22f, C(250, 210, 60), 0.4f);
      break; }
    case 2: {   // a washing line of beach towels between two posts
      for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_WOOD, s * 1.8f, 1.0f, 0, 0.1f, 2.0f, 0.1f, 0.03f, kDrift);
      m.cyl(0, 1.92f, 0, 0.02f, 3.6f, 0.02f, C(240, 240, 240), 0, PI_F * 0.5f);
      for (int i = 0; i < 3; i++) {
        float x = -1.15f + i * 1.15f;
        float fl = std::sin(c.time * 3.f + i + p.sway) * 0.12f;
        Color tc = kStripe[(i * 2 + (int)(p.sway * 5.f)) % 7];
        Xf tf = base * Xf::T(x, 1.92f, 0) * Xf::RX(fl);
        g.add(P_BOX, tf * Xf::T(0, -0.5f, 0) * Xf::S(0.95f, 1.0f, 0.03f), tc, Mode::Toon);
        g.add(P_BOX, tf * Xf::T(0, -0.55f, 0.02f) * Xf::S(0.95f, 0.12f, 0.02f), kWhite, Mode::Toon);
        g.add(P_BOX, tf * Xf::T(0, -0.25f, 0.02f) * Xf::S(0.95f, 0.06f, 0.02f), kWhite, Mode::Toon);
      }
      break; }
    case 3: {   // surfboards leaning on the wall in a rack
      m.rboxm(MAT_WOOD, 0, 0.3f, 0, 0.3f, 0.6f, 2.0f, 0.03f, kDrift);
      for (int i = 0; i < 3; i++) {
        Color bc = kStripe[(i + (int)(p.sway * 4.f)) % 7];
        Xf sb = base * Xf::T(0.12f + i * 0.02f, 1.2f, -0.6f + i * 0.6f) * Xf::RZ(-0.2f);
        g.add(P_SPHERE, sb * Xf::S(0.12f, 2.4f, 0.56f), bc, Mode::Toon, exOf(0, MAT_GLOSS));
        g.add(P_BOX, sb * Xf::T(0.06f, 0, 0) * Xf::S(0.01f, 2.0f, 0.06f), kWhite, Mode::Toon);
      }
      break; }
    case 4: {   // a driftwood post-and-rope fence, two posts per run, with a few shells on top
      for (int s = -1; s <= 1; s += 2) {
        float h = 0.95f + 0.15f * std::sin(p.sway * 7.f + s);
        m.rboxm(MAT_WOOD, s * 1.0f, h * 0.5f, 0, 0.18f, h, 0.18f, 0.06f, mulc(kDrift, 0.95f + 0.08f * s), 0, 0, 0.06f * s);
        m.sph(s * 1.0f, h + 0.02f, 0, 0.14f, 0.06f, 0.12f, C(250, 230, 220));
      }
      for (int r = 0; r < 2; r++) {
        V3 a = base.apply(V3{-1.0f, 0.75f - r * 0.35f, 0}), b = base.apply(V3{1.0f, 0.75f - r * 0.35f, 0});
        V3 mid = (a + b) * 0.5f + V3{0, -0.12f, 0};
        g.add(P_CYL, between(a, mid, 0.04f), C(210, 190, 150), Mode::Toon);
        g.add(P_CYL, between(mid, b, 0.04f), C(210, 190, 150), Mode::Toon);
      }
      break; }
    case 5: {   // shells and a starfish
      m.sph(0.2f, 0.03f, 0.1f, 0.24f * sc, 0.06f, 0.18f * sc, C(255, 225, 215));
      m.sph(-0.3f, 0.03f, 0.25f, 0.18f * sc, 0.05f, 0.16f * sc, C(250, 245, 230));
      M st{g, base * Xf::T(-0.1f, 0.03f, -0.25f) * Xf::RY(p.sway), 0, Mode::Toon};
      for (int i = 0; i < 5; i++) st.box(std::cos(i * 1.2566f) * 0.14f * sc, 0, std::sin(i * 1.2566f) * 0.14f * sc, 0.3f * sc, 0.05f, 0.09f * sc, p.col, -i * 1.2566f);
      st.sph(0, 0.02f, 0, 0.14f * sc, 0.06f, 0.14f * sc, mulc(p.col, 1.08f));
      break; }
    case 6: {   // a pair of flip-flops
      for (int s = -1; s <= 1; s += 2) {
        M f{g, base * Xf::T(s * 0.16f, 0.02f, s * 0.05f) * Xf::RY(s * 0.12f), 0, Mode::Toon};
        f.sph(0, 0, 0, 0.22f, 0.04f, 0.5f, p.col);
        f.box(0, 0.03f, 0.08f, 0.16f, 0.02f, 0.02f, C(250, 250, 250), 0, 0, 0);
        f.tor(0, 0.04f, 0.02f, 0.2f, 0.3f, 0.2f, kWhite);
      }
      break; }
    case 7: {   // an outdoor shower: a post, a showerhead, a duckboard
      m.rboxm(MAT_WOOD, 0, 0.05f, 0, 1.0f, 0.1f, 1.0f, 0.02f, C(170, 132, 94));
      m.cyl(-0.4f, 1.1f, -0.4f, 0.1f, 2.2f, 0.1f, p.col);
      m.cyl(-0.2f, 2.2f, -0.4f, 0.08f, 0.45f, 0.08f, p.col, 0, PI_F * 0.5f);
      m.cone(0.0f, 2.1f, -0.4f, 0.3f, 0.16f, 0.3f, C(200, 200, 210));
      m.sph(-0.4f, 1.1f, -0.33f, 0.12f, C(220, 40, 40));
      break; }
    case 8: {   // seaweed tangle at the tideline
      for (int i = 0; i < 5; i++) { float a = i * 1.3f + p.sway; m.box(std::cos(a) * 0.3f * sc, 0.03f, std::sin(a) * 0.3f * sc, 0.7f * sc, 0.03f, 0.1f, i % 2 ? p.col : mulc(p.col, 0.8f), a * 1.7f); }
      m.sph(0.1f, 0.05f, 0, 0.2f * sc, 0.08f, 0.2f * sc, C(90, 120, 50));
      break; }
    case 9: {   // a lifebuoy on a post
      m.rboxm(MAT_WOOD, 0, 0.8f, 0, 0.16f, 1.6f, 0.16f, 0.04f, kWhite);
      m.tor(0, 1.1f, 0.12f, 0.8f, 0.8f, 0.8f, C(240, 70, 60), PI_F * 0.5f, 0);
      for (int k = 0; k < 4; k++) m.box(std::cos(k * 1.57f + 0.78f) * 0.32f, 1.1f + std::sin(k * 1.57f + 0.78f) * 0.32f, 0.18f, 0.14f, 0.14f, 0.08f, kWhite, 0, 0, k * 1.57f + 0.78f);
      break; }
    case 10: {   // a sign by the promenade (pictogram signs: wave, no gull feeding, ice cream this way, swim between the flags)
      int k = p.variant / 16;
      m.cyl(0, 0.9f, 0, 0.08f, 1.8f, 0.08f, C(130, 130, 140));
      m.rbox(0, 1.85f, 0, 1.3f, 0.95f, 0.08f, 0.05f, k == 1 ? C(230, 60, 60) : (k == 0 ? C(250, 200, 50) : C(60, 140, 220)));
      m.rbox(0, 1.85f, 0.05f, 1.1f, 0.75f, 0.02f, 0.03f, kWhite);
      if (k == 0) {          // a big wave and a running stick person
        for (int i = 0; i < 3; i++) m.sph(-0.3f + i * 0.2f, 1.7f + i * 0.08f, 0.08f, 0.28f, 0.22f, 0.02f, C(60, 140, 220));
        m.sph(0.3f, 2.0f, 0.08f, 0.1f, C(40, 40, 50)); m.box(0.3f, 1.8f, 0.08f, 0.05f, 0.3f, 0.02f, C(40, 40, 50), 0, 0, 0.3f);
      } else if (k == 1) {   // no feeding the gulls
        m.sph(0, 1.85f, 0.08f, 0.4f, 0.24f, 0.02f, C(200, 200, 210));
        m.box(0, 1.85f, 0.09f, 0.7f, 0.06f, 0.02f, C(230, 60, 60), 0, 0, 0.7f);
      } else if (k == 2) {   // ice cream this way
        m.cone(-0.1f, 1.75f, 0.08f, 0.2f, 0.34f, 0.02f, C(222, 170, 96), PI_F, 0); m.sph(-0.1f, 1.98f, 0.08f, 0.24f, 0.2f, 0.02f, C(255, 170, 200));
        m.box(0.3f, 1.85f, 0.08f, 0.3f, 0.08f, 0.02f, C(40, 40, 50)); m.box(0.42f, 1.85f, 0.08f, 0.12f, 0.2f, 0.02f, C(40, 40, 50), 0, 0, 0.78f);
      } else {               // swim between the flags
        m.box(-0.35f, 1.85f, 0.08f, 0.2f, 0.3f, 0.02f, C(230, 60, 60)); m.box(0.35f, 1.85f, 0.08f, 0.2f, 0.3f, 0.02f, C(250, 200, 50));
        m.sph(0, 1.78f, 0.08f, 0.14f, C(40, 40, 50)); m.box(0, 1.68f, 0.08f, 0.4f, 0.04f, 0.02f, C(60, 140, 220));
      }
      break; }
    case 11: {   // a beach volleyball net
      for (int s = -1; s <= 1; s += 2) m.cyl(s * 3.2f, 1.25f, 0, 0.12f, 2.5f, 0.12f, C(240, 240, 240));
      m.box(0, 2.35f, 0, 6.4f, 0.08f, 0.03f, kWhite);
      for (int i = 0; i < 16; i++) m.box(-3.0f + i * 0.4f, 1.95f, 0, 0.02f, 0.8f, 0.02f, C(50, 50, 60));
      for (int i = 0; i < 4; i++) m.box(0, 1.6f + i * 0.2f, 0, 6.4f, 0.02f, 0.02f, C(50, 50, 60));
      { float u = std::fmod(c.time * 0.5f + p.sway, 2.f); float x = (u < 1.f ? -1.f + 2.f * u : 3.f - 2.f * u) * 2.4f; float y = 2.8f + 2.2f * std::sin(std::fmod(u, 1.f) * PI_F);
        m.sph(x, y, 0.3f, 0.36f, C(250, 245, 120)); }   // a volleyball forever in the air
      for (int s = -1; s <= 1; s += 2) m.box(s * 4.4f, 0.03f, 0, 0.05f, 0.02f, 4.f, C(220, 60, 60));
      break; }
    case 12: {   // marram grass on the dune edge: slender blades fanning out, swaying
      float w = std::sin(c.time * 2.2f + p.sway) * 0.1f;
      for (int i = 0; i < 11; i++) {
        float a = i * 2.39f + p.sway;
        float lean = 0.18f + 0.22f * r01((uint32_t)i, (uint32_t)(p.sway * 100.f));
        float h = (0.7f + 0.5f * r01((uint32_t)i + 7u, (uint32_t)(p.sway * 100.f))) * sc;
        Xf bl = base * Xf::T(std::cos(a) * 0.12f * sc, 0, std::sin(a) * 0.12f * sc) * Xf::RZ(std::cos(a) * lean + w) * Xf::RX(-std::sin(a) * lean);
        g.add(P_CONE, bl * Xf::T(0, h * 0.5f, 0) * Xf::S(0.07f * sc, h, 0.07f * sc), i % 3 == 0 ? mixcol(p.col, C(225, 214, 150), 0.55f) : (i % 3 == 1 ? p.col : mulc(p.col, 0.85f)), Mode::Toon, exOf(0, MAT_LEAF));
      }
      g.add(P_SPHERE, base * Xf::T(0, 0.02f, 0) * Xf::S(0.9f * sc, 0.12f, 0.9f * sc), mulc(kSand, 0.94f), Mode::Toon);
      break; }
    default: break;
  }
}

bool drawBeachProp(DrawCtx& c, const Prop& p, const Mood& md) {
  switch (p.kind) {
    case PropKind::Palm: drawPalm(c, p, md); return true;
    case PropKind::Lifeguard: drawLifeguard(c, p); return true;
    case PropKind::Boat: drawBoat(c, p); return true;
    case PropKind::Kiosk: drawKiosk(c, p); return true;
    case PropKind::Pier: drawPier(c, p); return true;
    case PropKind::BeachDeco: drawDeco(c, p); return true;
    case PropKind::Parasol: {
      Gfx& g = c.g;
      Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
      M m{g, base, 0, Mode::Toon};
      float sc = p.scale;
      if (p.variant == 2) {   // a striped windbreak, a towel and a cool box
        for (int i = 0; i < 4; i++) m.cyl(-2.1f + i * 1.4f, 0.65f, -0.8f + std::sin(i * 1.4f) * 0.25f, 0.07f, 1.3f, 0.07f, kWood);
        for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) {
          float x0 = -2.1f + i * 1.4f, z0 = -0.8f + std::sin(i * 1.4f) * 0.25f, z1 = -0.8f + std::sin((i + 1) * 1.4f) * 0.25f;
          float x = x0 + 0.175f + k * 0.35f, z = z0 + (z1 - z0) * (0.125f + k * 0.25f);
          m.box(x, 0.65f, z, 0.36f, 1.1f, 0.03f, k % 2 ? kWhite : p.col, std::atan2(z1 - z0, 1.4f) * -1.f);
        }
        drawTowel(m, 0, 0.6f, 0.1f, kStripe[(int)(p.sway * 4.f) % 7]);
        m.rbox(1.4f, 0.22f, 0.4f, 0.7f, 0.44f, 0.46f, 0.06f, C(70, 140, 220)); m.rbox(1.4f, 0.47f, 0.4f, 0.72f, 0.08f, 0.48f, 0.04f, kWhite);
        return true;
      }
      // a parasol, its towel(s) beneath, someone sunbathing on a few
      float tilt = 0.12f * std::sin(p.sway * 3.f);
      Xf pole = base * Xf::RX(tilt);
      g.add(P_CYL, pole * Xf::T(0, 1.15f * sc, 0) * Xf::S(0.07f, 2.3f * sc, 0.07f), kWhite, Mode::Toon);
      float flap = std::sin(c.time * 4.f + p.sway) * 0.03f;
      parasolCanopy(c, pole * Xf::T(0, 2.3f * sc, 0) * Xf::RZ(flap), 1.6f * sc, p.col, p.sway);
      shadow(c, p.pos + V3{0.4f, 0, 0.6f}, 3.4f * sc, 3.4f * sc, 0, 0.42f);
      if (p.variant == 3) { drawDeckChair(m, -0.7f, 0.6f, 0.3f, p.col); drawDeckChair(m, 0.7f, 0.6f, -0.3f, kStripe[(int)(p.sway * 5.f) % 7]); }
      else {
        drawTowel(m, 0.3f, 1.1f, 0.15f, kStripe[(int)(p.sway * 4.f + 1) % 7]);
        if (p.variant == 1) drawSunbather(c, base * Xf::T(0.3f, 0.04f, 1.1f) * Xf::RY(0.15f), (int)(p.sway * 10.f));
        else { m.rbox(-0.7f, 0.15f, 0.4f, 0.5f, 0.3f, 0.35f, 0.05f, C(70, 140, 220)); m.rbox(-0.7f, 0.31f, 0.4f, 0.52f, 0.05f, 0.37f, 0.03f, kWhite); m.cyl(0.9f, 0.12f, 1.9f, 0.14f, 0.24f, 0.14f, C(250, 180, 60)); }
      }
      return true; }
    default: return false;
  }
}

// ====================================================================== the world: the tide, the sea and its traffic, gulls
static void waterBox(DrawCtx& c, V3 a, float yaw, float l0, float l1, float y0, float len, Color col, float alpha, int sd) {
  // a slab of water between sea-signed laterals l0..l1 at route point a (yaw), top at y0. The slab's local x runs along the road and
  // stays short (< 0.75 m) so the glass shader's diagonal streaks never show: it reads as water, not as a window pane.
  V3 r = rightOf(yaw) * (float)sd;
  float mid = (l0 + l1) * 0.5f, w = l1 - l0;
  V3 p = a + r * mid;
  c.g.add(P_BOX, Xf::T(p.x, y0 - 0.04f, p.z) * Xf::RY(yaw + PI_F * 0.5f) * Xf::S(len, 0.08f, w), col, Mode::Glass, alpha);
}

static void drawTide(DrawCtx& c, const Game& g) {
  const BeachSim& b = g.plc.beach;
  const World& w = g.world;
  const Route& R = w.route;
  const int sd = w.seaSide;
  float camS = R.project(c.cam);
  float t = b.t;
  // ---- the swell rising offshore and rolling in (phase 1 and the start of 2) ----
  if (b.swell > 0.01f) {
    float lat = b.swellLat;
    float hgt = 3.4f * b.swell * (b.big ? 1.5f : 1.f);
    for (float s = std::max(b.s0 - 20.f, camS - 70.f); s < std::min(b.s1 + 20.f, camS + 110.f); s += 3.f) {
      float k = smooth(clampf(std::min(s - (b.s0 - 20.f), (b.s1 + 20.f) - s) / 20.f, 0.f, 1.f));
      if (k <= 0.02f) continue;
      float wl = lat + 1.2f * std::sin(s * 0.13f + t * 1.4f);
      V3 a = R.posAt(s, (float)sd * wl);
      float yaw = R.yawAt(s);
      float h = hgt * k * (0.85f + 0.15f * std::sin(s * 0.31f + t * 2.f));
      Xf f = Xf::T(a.x, 0, a.z) * Xf::RY(yaw);
      c.g.add(P_SPHERE, f * Xf::T(0, 0, 0) * Xf::S(3.2f * (float)sd, h * 2.f, 3.6f) * Xf::S(1.4f, 1.f, 1.f), C(40, 128, 168), Mode::Soft);
      c.g.add(P_SPHERE, f * Xf::T(-0.6f * (float)sd, h * 0.15f, 0) * Xf::S(3.6f, h * 1.6f, 3.5f), C(56, 156, 190), Mode::Soft);
      // the crest curls over toward the beach, foaming
      c.g.add(P_SPHERE, f * Xf::T(-1.2f * (float)sd, h * 0.88f, 0) * Xf::S(2.0f, h * 0.36f + 0.2f, 3.4f), C(236, 246, 250), Mode::Soft);
      for (int i = 0; i < 2; i++) {
        float ph = std::fmod(t * 1.7f + s * 0.37f + i * 0.5f, 1.f);
        c.g.add(P_SPHERE, f * Xf::T((-1.6f - ph * 1.2f) * (float)sd, h * (0.95f - ph * 0.6f), (i - 0.5f) * 1.4f) * Xf::S(0.6f + 0.4f * ph), C(250, 252, 255), Mode::Soft);
      }
    }
  }
  // ---- the surge sheet with its foamy front ----
  if (b.reach > 0.005f) {
    float s0 = std::max(b.s0, camS - 55.f), s1 = std::min(b.s1, camS + 90.f);
    const float step = 0.7f;
    float back = w.seaLat + 3.f;
    Color deep = C(22, 124, 172), shallow = C(76, 192, 212);
    float rush = b.phase == 2 ? 1.f : (b.phase == 3 ? 0.45f : 0.2f);
    float dep = 0.14f + 0.16f * b.reach;
    int k = 0;
    for (float s = std::floor(s0 / step) * step; s < s1; s += step, k++) {
      float sm = s + step * 0.5f;
      float f = beachFront(g, sm);
      if (f >= w.seaLat + 0.5f) continue;
      V3 a = R.posAt(sm, 0);
      float yaw = R.yawAt(sm);
      V3 rt = rightOf(yaw) * (float)sd;
      // the body of the water: deeper toward the sea, a thin shallow tongue at the front; over the pavement it rides higher
      float on = f < 5.1f ? 0.f : 0.1f;
      waterBox(c, a, yaw, f + 1.3f, back, on + dep + 0.05f, step + 0.03f, deep, 0.8f, sd);
      waterBox(c, a, yaw, f, f + 1.5f, on + dep * 0.55f + 0.03f, step + 0.03f, shallow, 0.62f, sd);
      if (f < 5.1f && back > 4.6f) waterBox(c, a, yaw, std::max(f + 1.3f, 4.6f), std::min(back, 7.6f), 0.1f + dep + 0.06f, step + 0.03f, deep, 0.6f, sd);
      if (k % 3) continue;
      // the front: a frothing roll of foam, taller while it rushes in, bubbles riding on it
      float fy = on + dep * 0.55f;
      float ripple = std::sin(s * 0.9f + t * 7.f) * 0.05f;
      V3 fp = a + rt * (f + 0.25f);
      c.g.add(P_SPHERE, Xf::T(fp.x, fy + 0.02f, fp.z) * Xf::RY(yaw) * Xf::S(1.1f + 0.5f * rush, 0.2f + 0.22f * rush + ripple, step * 4.2f), C(246, 251, 253), Mode::Lit);
      if (rush > 0.6f) {   // the breaking lip just behind it, translucent green-blue
        V3 cp = a + rt * (f + 1.1f);
        c.g.add(P_SPHERE, Xf::T(cp.x, fy + 0.18f, cp.z) * Xf::RY(yaw) * Xf::S(1.4f, 0.5f + 0.15f * std::sin(s + t * 9.f), step * 4.4f), C(150, 222, 232), Mode::Glass, 0.75f);
        c.g.add(P_SPHERE, Xf::T(cp.x, fy + 0.38f, cp.z) * Xf::RY(yaw) * Xf::S(0.9f, 0.22f, step * 4.f), C(246, 251, 253), Mode::Lit);
      }
      for (int i = 0; i < 2; i++) {
        float u = r01((uint32_t)(s * 3.f), (uint32_t)i, (uint32_t)(t * 5.f));
        V3 q = a + rt * (f + 0.1f + u * 1.2f) + fwdFromYaw(yaw) * (r01((uint32_t)(s * 7.f), (uint32_t)i + 9u) - 0.5f) * step * 3.f;
        float sz = 0.16f + 0.2f * r01((uint32_t)(s * 5.f), (uint32_t)i + 3u);
        c.g.add(P_SPHERE, Xf::T(q.x, fy + 0.1f + 0.12f * u * rush, q.z) * Xf::S(sz, sz * 0.7f, sz), C(252, 253, 255), Mode::Lit);
      }
      // foam lace and ripple lines drifting on the water (landward while it surges, seaward as it drains)
      for (int i = 0; i < 2; i++) {
        float spd = b.phase == 4 ? -0.22f : 0.3f;
        float u = std::fmod(t * spd + r01((uint32_t)(s * 11.f), (uint32_t)i) + 4.f, 1.f);
        float L = back - u * (back - f - 1.4f);
        V3 q = a + rt * L;
        float yy = (L < 5.1f ? 0.f : 0.1f) + dep + 0.07f;
        if (L > 4.6f && L < 7.6f) yy = 0.1f + dep + 0.08f;
        c.g.add(P_BOX, Xf::T(q.x, yy, q.z) * Xf::RY(yaw + PI_F * 0.5f) * Xf::S(step * 2.6f, 0.02f, 0.14f + 0.1f * i), C(236, 248, 252), Mode::Glass, 0.5f * (1.f - std::fabs(u - 0.5f) * 1.6f));
      }
    }
  }
  // ---- wet sand drying, puddles, footprints ----
  if (b.wetT < 16.f) {
    float a = 0.9f * (1.f - b.wetT / 16.f);
    float s0 = std::max(b.wetS0 + 4.f, camS - 50.f), s1 = std::min(b.wetS1 - 4.f, camS + 80.f);
    for (float s = s0; s < s1; s += 3.2f) {
      for (float L = std::max(b.wetFar + 0.5f, -3.5f); L < w.seaLat; L += 3.2f) {
        float jx = (r01((uint32_t)(s * 2.f), (uint32_t)(L * 3.f + 50.f)) - 0.5f) * 1.2f;
        V3 q = R.posAt(s + jx, (float)sd * L);
        c.g.add(P_DISC, Xf::T(q.x, (L > 7.2f || L < 5.1f ? 0.04f : 0.14f) + (L > 5.1f && L < 7.2f ? 0.f : 0.f), q.z) * Xf::S(4.4f, 1, 4.4f), C(0, 0, 0), Mode::Shadow, a);
      }
    }
  }
  for (const BeachPuddle& q : b.puddles) {
    if (distXZ(q.c, c.cam) > 70.f) continue;
    float u = clampf(q.life / q.max, 0.f, 1.f);
    float r = q.r * (0.35f + 0.65f * std::sqrt(u));
    float L = beachSeaLat(g, q.c);
    float y = (L > 5.1f && L < 7.2f) || L > 7.2f ? 0.11f : 0.025f;
    if (L > 7.2f) y = 0.03f;
    c.g.add(P_CYL, Xf::T(q.c.x, y, q.c.z) * Xf::RY(q.yaw) * Xf::S(r * 2.f, 0.012f, r * 1.5f), C(110, 175, 205), Mode::Glass, 0.7f * std::min(1.f, u * 3.f));
    c.g.add(P_DISC, Xf::T(q.c.x, y - 0.005f, q.c.z) * Xf::RY(q.yaw) * Xf::S(r * 2.6f, 1, r * 2.f), C(0, 0, 0), Mode::Shadow, 0.35f * u);
  }
  for (const BeachPrint& q : b.prints) {
    if (distXZ(q.p, c.cam) > 40.f) continue;
    float u = 1.f - clampf((b.t - q.t) / 14.f, 0.f, 1.f);
    c.g.add(P_DISC, Xf::T(q.p.x, 0.04f, q.p.z) * Xf::RY(q.yaw) * Xf::S(0.2f, 1, 0.34f), C(0, 0, 0), Mode::Shadow, 0.6f * u);
    c.g.add(P_DISC, Xf::T(q.p.x, 0.04f, q.p.z) * Xf::RY(q.yaw) * Xf::T(0, 0, 0.2f) * Xf::S(0.16f, 1, 0.14f), C(0, 0, 0), Mode::Shadow, 0.5f * u);
  }
}

static void drawSeaLife(DrawCtx& c, const Game& g) {
  const World& w = g.world;
  const Route& R = w.route;
  const int sd = w.seaSide;
  const BeachSim& b = g.plc.beach;
  float camS = R.project(c.cam);
  float t = c.time;
  float swellAt = [&]() { return b.swell; }();
  // ---- sailboats tacking slowly along the horizon ----
  for (int i = 0; i < 6; i++) {
    float span = 300.f;
    float base = r01(i, 1) * span + t * (0.8f + 0.6f * r01(i, 2)) * (i % 2 ? 1.f : -1.f);
    float s = camS - 120.f + std::fmod(std::fmod(base, span) + span, span);
    float lat = 48.f + r01(i, 3) * 60.f;
    V3 p = R.posAt(s, (float)sd * lat);
    float yaw = R.yawAt(s) + (i % 2 ? 0.f : PI_F);
    float bob = std::sin(t * 1.3f + i) * 0.15f;
    float heel = 0.12f + 0.06f * std::sin(t * 0.7f + i);
    Xf f = Xf::T(p.x, -0.1f + bob, p.z) * Xf::RY(yaw) * Xf::RZ(heel * (i % 2 ? 1.f : -1.f));
    Color hull = i % 3 == 0 ? C(250, 250, 250) : (i % 3 == 1 ? C(40, 70, 140) : C(220, 70, 60));
    c.g.add(P_SPHERE, f * Xf::T(0, 0.2f, 0) * Xf::S(1.4f, 0.8f, 4.4f), hull, Mode::Soft);
    c.g.add(P_CYL, f * Xf::T(0, 3.0f, 0.2f) * Xf::S(0.1f, 5.4f, 0.1f), C(230, 230, 230), Mode::Soft);
    Color sail = i % 2 ? C(252, 250, 244) : kStripe[i % 7];
    c.g.add(P_PRISM, f * Xf::T(0, 3.0f, -0.7f) * Xf::RY(PI_F * 0.5f) * Xf::S(2.6f, 4.6f, 0.05f), sail, Mode::Soft);
    c.g.add(P_PRISM, f * Xf::T(0, 2.4f, 1.3f) * Xf::RY(PI_F * 0.5f) * Xf::S(1.7f, 3.4f, 0.05f), mulc(sail, 0.95f), Mode::Soft);
    c.g.add(P_DISC, Xf::T(p.x, 0.0f, p.z) * Xf::RY(yaw) * Xf::S(2.2f, 1, 6.f), C(250, 252, 255), Mode::Alpha, 0.35f);
  }
  // ---- a little steamer chugging along further out, smoke from its funnel ----
  {
    float s = camS + 60.f - std::fmod(t * 1.6f, 260.f) + 100.f;
    float lat = 125.f;
    V3 p = R.posAt(s, (float)sd * lat);
    float yaw = R.yawAt(s) + PI_F;
    Xf f = Xf::T(p.x, 0.f + std::sin(t * 0.8f) * 0.1f, p.z) * Xf::RY(yaw);
    M m{c.g, f, 0, Mode::Soft};
    m.rbox(0, 0.6f, 0, 4.2f, 1.6f, 14.f, 0.6f, C(40, 50, 80));
    m.rbox(0, 0.05f, 0, 4.25f, 0.5f, 14.f, 0.3f, C(190, 50, 40));
    m.rbox(0, 1.9f, -0.6f, 3.4f, 1.3f, 7.f, 0.2f, C(250, 250, 246));
    m.rbox(0, 3.0f, 0.4f, 2.6f, 0.9f, 3.2f, 0.2f, C(250, 250, 246));
    for (int k = 0; k < 6; k++) m.box(1.72f, 1.95f, -3.6f + k * 1.2f, 0.04f, 0.5f, 0.6f, C(60, 90, 140));
    for (int k = 0; k < 2; k++) {
      m.cyl(0, 4.2f, -1.2f - k * 2.2f, 1.0f, 2.6f, 1.0f, C(220, 60, 50));
      m.cyl(0, 5.45f, -1.2f - k * 2.2f, 1.04f, 0.3f, 1.04f, C(30, 30, 36));
      for (int j = 0; j < 4; j++) {
        float u = std::fmod(t * 0.35f + j * 0.25f + k * 0.12f, 1.f);
        V3 sp = f.apply(V3{0, 5.8f + u * 4.f, -1.2f - k * 2.2f - u * 4.f});
        drawBillboard(c, sp, 1.4f + u * 3.f, C(240, 240, 244), Mode::Alpha, 0.65f * (1.f - u));
      }
    }
    m.cyl(0, 4.4f, 3.0f, 0.08f, 4.f, 0.08f, C(90, 90, 100));
    c.g.add(P_DISC, Xf::T(p.x, 0.f, p.z) * Xf::RY(yaw) * Xf::T(0, 0, -6.f) * Xf::S(5.f, 1, 14.f), C(250, 252, 255), Mode::Alpha, 0.3f);
  }
  // ---- buoys bobbing (a gull rides one now and then), swimmers that ride the swell ----
  for (int i = 0; i < 10; i++) {
    float s = std::floor(camS / 34.f) * 34.f + (i - 3) * 34.f + r01(i + 30) * 8.f;
    float lat = 36.f + r01((uint32_t)(s * 0.1f), 7) * 16.f;
    V3 p = R.posAt(s, (float)sd * lat);
    float lift = (b.swell > 0.01f && std::fabs(lat - b.swellLat) < 6.f) ? b.swell * 1.6f * (1.f - std::fabs(lat - b.swellLat) / 6.f) : 0.f;
    float bob = std::sin(t * 1.6f + s) * 0.18f + lift;
    float tilt = std::sin(t * 1.1f + s * 0.3f) * 0.18f;
    Xf f = Xf::T(p.x, bob, p.z) * Xf::RZ(tilt) * Xf::RX(tilt * 0.6f);
    Color bc = ((int)(s / 34.f)) % 2 ? C(240, 70, 50) : C(255, 200, 40);
    c.g.add(P_SPHERE, f * Xf::S(1.1f, 0.9f, 1.1f), bc, Mode::Toon);
    c.g.add(P_CONE, f * Xf::T(0, 0.8f, 0) * Xf::S(0.7f, 1.0f, 0.7f), bc, Mode::Toon);
    c.g.add(P_CYL, f * Xf::T(0, 0.45f, 0) * Xf::S(1.0f, 0.18f, 1.0f), kWhite, Mode::Toon);
    if (r01((uint32_t)(s * 0.1f), 9) > 0.6f) drawGull(c, f.apply(V3{0, 1.28f, 0}), s, 0, false, s, 0.8f);
    c.g.add(P_DISC, Xf::T(p.x, 0.02f, p.z) * Xf::S(2.0f, 1, 2.0f), C(250, 252, 255), Mode::Alpha, 0.3f);
  }
  for (int i = 0; i < 4; i++) {
    float s = std::floor(camS / 45.f) * 45.f + (i - 1) * 45.f + 20.f;
    float lat = w.seaLat + 5.f + r01((uint32_t)s, 3) * 5.f;
    V3 p = R.posAt(s + std::sin(t * 0.2f + s) * 3.f, (float)sd * lat);
    float lift = b.reach > 0.f ? 0.f : (b.swell > 0.01f ? b.swell * 1.2f : 0.f);
    float bob = std::sin(t * 1.8f + s) * 0.12f + lift;
    int k = (int)(r01((uint32_t)s, 5) * 3.f);
    Xf f = Xf::T(p.x, bob, p.z) * Xf::RY(R.yawAt(s) + (sd > 0 ? -PI_F * 0.5f : PI_F * 0.5f));
    M m{c.g, f, 0, Mode::Toon};
    if (k == 0) {   // on an inflatable ring
      m.tor(0, 0.05f, 0, 1.5f, 1.2f, 1.5f, kStripe[(int)s % 7]);
    }
    m.sph(0, 0.3f, 0, 0.5f, kSkin);
    m.sph(0, 0.45f, 0, 0.5f, 0.26f, 0.5f, k == 1 ? C(250, 220, 90) : C(90, 60, 40));
    if (k == 2) m.cyl(0, 0.5f, 0, 0.5f, 0.12f, 0.5f, C(250, 250, 250));   // swim cap
    m.eyes(0, 0.36f, 0.22f, 0.05f, 0.07f, 0, 0);
    float wave = b.swell > 0.3f ? 1.f : 0.f;
    for (int s2 = -1; s2 <= 1; s2 += 2) m.cyl(s2 * 0.35f, 0.4f + wave * 0.3f, 0, 0.12f, 0.6f, 0.12f, kSkin, 0, s2 * (1.3f + wave * (0.9f + 0.4f * std::sin(t * 12.f))));
    c.g.add(P_DISC, Xf::T(p.x, 0.02f, p.z) * Xf::S(1.8f, 1, 1.8f), C(250, 252, 255), Mode::Alpha, 0.35f);
  }
  (void)swellAt;
  // ---- sun glints on the water ----
  if (!c.night) for (int i = 0; i < 26; i++) {
    float slot = std::floor(t * 2.f + r01(i, 77) * 4.f);
    float u = r01(i, (uint32_t)slot, 3), v = r01(i, (uint32_t)slot, 4);
    float s = camS - 10.f + u * 90.f, lat = w.seaLat + 3.f + v * 40.f;
    V3 p = R.posAt(s, (float)sd * lat);
    float ph = std::fmod(t * 2.f + r01(i, 77) * 4.f, 1.f);
    drawBillboard(c, p + V3{0, 0.15f, 0}, 0.5f + 0.6f * v, C(255, 250, 225), Mode::Add, 0.7f * std::sin(ph * PI_F));
  }
}

static void drawGulls(DrawCtx& c, const Game& g) {
  const World& w = g.world;
  const Route& R = w.route;
  const int sd = w.seaSide;
  const BeachSim& b = g.plc.beach;
  float camS = R.project(c.cam);
  float t = c.time;
  // ---- flocks gliding in loose circles over the sand ----
  for (int f = 0; f < 3; f++) {
    float s = camS + (f - 0.5f) * 32.f + std::sin(t * 0.05f + f) * 10.f;
    V3 ctr = R.posAt(s, (float)sd * (14.f + f * 5.f)) + V3{0, 13.f + f * 3.f, 0};
    for (int i = 0; i < 4; i++) {
      float a = t * (0.35f + 0.05f * i) * (f % 2 ? 1.f : -1.f) + i * 1.6f + f;
      float rad = 6.f + i * 1.5f;
      V3 p = ctr + V3{std::cos(a) * rad, std::sin(t * 0.7f + i) * 1.2f + i * 0.6f, std::sin(a) * rad};
      float yaw = std::atan2(-std::sin(a), std::cos(a)) * (f % 2 ? 1.f : -1.f) + (f % 2 ? 0.f : PI_F);
      float flap = std::fmod(t * 0.4f + i * 0.37f + f * 0.2f, 1.f) < 0.3f ? 1.f : 0.f;
      drawGull(c, p, yaw, flap, true, (float)(i + f * 7), 1.1f);
    }
  }
  // ---- gulls on the lamp posts: they take off when the horn sounds and come back later ----
  float since = b.t - b.honkT;
  int n = 0;
  for (const Prop& p : w.props) {
    if (p.kind != PropKind::Lamp || p.gone || distXZ(p.pos, c.cam) > 55.f) continue;
    if (r01((uint32_t)(p.pos.x * 7.f), (uint32_t)(p.pos.z * 7.f), 5) < 0.45f) continue;
    if (++n > 10) break;
    V3 perch = (Xf::T(p.pos) * Xf::RY(p.yaw)).apply(V3{0.75f, 4.68f, 0});
    float yaw = p.yaw + (r01((uint32_t)(p.pos.x * 3.f)) - 0.5f) * 2.f;
    if (since < 9.f) {
      float u = clampf(since / 1.6f, 0.f, 1.f), back = clampf((since - 6.5f) / 2.5f, 0.f, 1.f);
      float away = u * (1.f - back);
      V3 dir = V3{std::sin(yaw), 0, std::cos(yaw)};
      V3 q = perch + dir * (away * 9.f) + V3{0, away * (5.f + 3.f * u), 0};
      drawGull(c, q, yaw + (back > 0 ? PI_F : 0.f), 1.f, away > 0.05f, p.sway, 1.0f);
      if (away <= 0.05f) continue;
    } else drawGull(c, perch, yaw, 0, false, p.sway, 1.0f, std::sin(t * 0.5f + p.sway) * 0.6f);
  }
  // ---- a few gulls strutting on the sand, eyeing everyone's chips ----
  for (int i = 0; i < 5; i++) {
    float s = std::floor(camS / 23.f) * 23.f + (i - 1) * 23.f + r01(i, 11) * 10.f;
    float walk = std::sin(t * 0.25f + s) * 2.5f;
    V3 p = R.posAt(s + walk, (float)sd * (9.f + r01((uint32_t)s, 12) * 12.f));
    if (distXZ(p, c.cam) > 45.f) continue;
    float near = 1e9f; for (const Player& q : g.pl) if (q.joined) near = std::min(near, distXZ(q.pos, p));
    if (near < 3.5f) {   // too close: hop away squawking
      V3 away = p; for (const Player& q : g.pl) if (q.joined && distXZ(q.pos, p) < 3.5f) away = p + normXZ(p - q.pos) * (3.5f - distXZ(q.pos, p)) * 1.5f + V3{0, (3.5f - near) * 0.8f, 0};
      drawGull(c, away, R.yawAt(s), 1.f, true, s, 0.9f);
      continue;
    }
    float yaw = R.yawAt(s) + (std::cos(t * 0.25f + s) > 0 ? 0.f : PI_F);
    V3 pos = p + V3{0, std::fabs(std::sin(t * 6.f + s)) * 0.03f, 0};
    c.g.add(P_DISC, Xf::T(p.x, 0.04f, p.z) * Xf::S(0.7f, 1, 0.9f), C(0, 0, 0), Mode::Shadow, 0.5f);
    drawGull(c, pos, yaw, 0, false, s, 0.9f, std::sin(t * 0.8f + s) * 0.7f);
  }
  // ---- the thief ----
  if (b.thief.state > 0) {
    const BeachThief& th = b.thief;
    drawGull(c, th.pos, th.yaw, 1.f, true, 3.f, 1.25f, 0.4f);
    if (th.state == 2) drawBillboard(c, th.pos + V3{0, 1.2f, 0}, 0.6f, C(255, 240, 120), Mode::Add, 0.4f + 0.3f * std::sin(t * 10.f));
    c.g.add(P_DISC, Xf::T(th.pos.x, 0.04f, th.pos.z) * Xf::S(1.2f, 1, 1.4f), C(0, 0, 0), Mode::Shadow, 0.35f);
  }
}

// bunting strung between the bathing huts of a row
static void drawBunting(DrawCtx& c, const Game& g) {
  const World& w = g.world;
  const Lot* prev = nullptr;
  for (const Lot& l : w.lots) {
    if (l.kind != LotKind::Hut) continue;
    if (prev && !prev->gone && !l.gone && distXZ(prev->center, l.center) < 11.f && distXZ(l.center, c.cam) < 70.f) {
      float rhA = 1.0f + prev->hw * 0.3f, rhB = 1.0f + l.hw * 0.3f;
      V3 a = (Xf::T(prev->center.x, 0, prev->center.z) * Xf::RY(prev->yaw)).apply(V3{0, prev->hh + rhA + 0.3f, prev->hd + 0.25f});
      V3 b = (Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw)).apply(V3{0, l.hh + rhB + 0.3f, l.hd + 0.25f});
      const int N = 12;
      V3 pp = a;
      for (int k = 1; k <= N; k++) {
        float f = (float)k / N;
        V3 q = V3{lerpf(a.x, b.x, f), lerpf(a.y, b.y, f) - std::sin(f * PI_F) * 0.7f, lerpf(a.z, b.z, f)};
        c.g.add(P_CYL, between(pp, q, 0.018f), C(240, 240, 240), Mode::Lit);
        V3 mid = (pp + q) * 0.5f;
        float yaw = std::atan2(q.x - pp.x, q.z - pp.z);
        float fl = std::sin(c.time * 5.f + k + l.s) * 0.3f;
        c.g.add(P_CONE, Xf::T(mid + V3{0, -0.2f, 0}) * Xf::RY(yaw + PI_F * 0.5f) * Xf::RX(fl) * Xf::RX(PI_F) * Xf::S(0.36f, 0.4f, 0.02f), kStripe[(k + (int)l.s) % 7], Mode::Toon);
        pp = q;
      }
    }
    prev = &l;
  }
}

// ====================================================================== the whale
// A giant, glossy, very happy blue whale: pale grooved throat, big shiny eyes that blink, rosy cheeks, a wide smile, flippers that
// flap, a tail that swishes (and waves goodbye), a blowhole that spouts, a wet sheen, and a gull that has decided it lives there now.
static void drawDolphin(DrawCtx& c, const BeachDolphin& d) {   // the taxi: grey-blue, smiling, always on time
  if (!d.state || distXZ(d.pos, c.cam) > 90.f) return;
  const float t = c.time, up = d.state == 1 ? lerpf(-1.1f, 0.f, sat(d.t)) : d.state == 2 ? std::fabs(std::sin(t * 3.2f)) * 0.35f : -0.15f - 0.5f * sat(d.t * 0.5f) + d.leap * 2.3f;
  const float pitch = d.state == 3 && d.leap > 0 ? (d.t - 1.8f) * 1.5f : std::cos(t * 3.2f) * 0.12f, tail = std::sin(t * 11.f) * 0.35f;
  M m{c.g, Xf::T(d.pos.x, up + 0.05f, d.pos.z) * Xf::RY(d.yaw) * Xf::RX(pitch), 0, Mode::Toon};
  const Color top = C(92, 142, 186), belly = C(232, 242, 248);
  m.sph(0, 0.1f, 0, 0.95f, 0.85f, 2.9f, top); m.sph(0, -0.04f, 0.1f, 0.86f, 0.72f, 2.6f, belly);
  m.sph(0, 0.2f, 1.25f, 0.8f, 0.72f, 0.95f, top); m.sph(0, 0.08f, 1.82f, 0.3f, 0.2f, 0.7f, top); m.sph(0, 0.0f, 1.8f, 0.28f, 0.14f, 0.66f, belly);
  drawEyes(c.g, m.base * Xf::T(0, 0.42f, 1.52f), 0.17f, 0.27f, V2{0, 0}, V2{0, 0}, 0.f, 0.36f, false, true, -1.f, 0.12f, top, 1.f, t);
  m.cone(0, 0.68f, -0.35f, 0.16f, 0.6f, 0.62f, top, -0.5f);
  for (int s = -1; s <= 1; s += 2) m.sphr(s * 0.6f, 0.0f, 0.5f, 0.75f, 0.1f, 0.34f, top, 0, s * -0.35f);
  m.sphr(0, 0.1f + tail * 0.3f, -1.55f, 0.36f, 0.34f, 0.9f, top, tail * 0.5f, 0); for (int s = -1; s <= 1; s += 2) m.sph(s * 0.36f, 0.1f + tail * 0.7f, -1.95f, 0.7f, 0.09f, 0.36f, top);
  if (up < 0.8f) c.g.add(P_DISC, Xf::T(d.pos.x, 0.03f, d.pos.z) * Xf::RY(d.yaw) * Xf::S(2.2f, 1, 4.4f), C(250, 252, 255), Mode::Alpha, 0.35f);
}

static void drawWhale(DrawCtx& c, const Game& g) {
  const BeachSim& b = g.plc.beach;
  const BeachWhale& wh = b.whale;
  if (wh.state == 0 || wh.state == 6) return;
  WhalePose q = beachWhalePose(g, wh.s, wh.dir, wh.lat);
  if (distXZ(q.c, c.cam) > 160.f) return;
  const float t = c.time;
  const float sea = g.world.seaLat;
  // how far under the water it rides: out at sea mostly hidden, on the beach right up on the sand
  float sink = 0.f;
  if (wh.state == 1) sink = 1.5f + 0.25f * std::sin(t * 1.3f);
  else if (wh.state == 2) sink = 0.35f * (1.f - b.reach);
  else if (wh.state == 4) sink = clampf((wh.lat - (sea - 2.f)) / 6.f, 0.f, 1.f) * 1.2f;
  else if (wh.state == 5) sink = 1.3f + 0.3f * std::sin(t * 1.1f);
  float wig = wh.wiggle > 0 ? std::sin(t * 13.f) * 0.07f * std::min(1.f, wh.wiggle) : 0.f;
  float breathe = 1.f + 0.025f * std::sin(t * 1.6f);
  Xf base = Xf::T(q.c.x, -sink, q.c.z) * Xf::RY(q.yaw) * Xf::RZ(wig) * Xf::RX(wh.state == 2 ? -0.08f : 0.f);
  Gfx& G = c.g;
  const Color blue = C(66, 128, 214), deep = C(48, 98, 182), belly = C(214, 232, 248), groove = C(150, 186, 228), dark = C(30, 40, 70);
  const int gl = (int)exOf(0, MAT_GLOSS);
  // body: a big rounded head-heavy shape
  const V3 bc{0, 1.6f, 0.6f}, br{2.05f, 1.72f * breathe, 4.4f};
  G.add(P_SPHERE, base * Xf::T(bc.x, bc.y, bc.z) * Xf::S(br.x * 2.f, br.y * 2.f, br.z * 2.f), blue, Mode::Lit, (float)gl);
  // a darker back ridge and pale spots
  G.add(P_SPHERE, base * Xf::T(0, 2.05f, 0.2f) * Xf::S(3.0f, 2.7f, 8.0f), deep, Mode::Lit, (float)gl);
  for (int i = 0; i < 7; i++) {
    float z = -1.8f + i * 0.75f, x = (i % 2 ? 0.6f : -0.7f) + 0.2f * std::sin(i * 2.1f);
    G.add(P_SPHERE, base * Xf::T(x, 3.18f - std::fabs(z - 0.6f) * 0.09f, z) * Xf::S(0.36f, 0.08f, 0.3f), C(120, 172, 236), Mode::Soft);
  }
  // pale belly and throat, with grooves running nose to tummy
  G.add(P_SPHERE, base * Xf::T(0, 1.05f, 1.2f) * Xf::S(3.7f, 2.0f, 7.4f), belly, Mode::Lit, (float)gl);
  for (int i = -4; i <= 4; i++) {
    float x = i * 0.36f;
    float zf = 0.6f + 4.1f * std::sqrt(std::max(0.f, 1.f - (x / 1.95f) * (x / 1.95f)));
    G.add(P_SPHERE, base * Xf::T(x, 0.62f, zf - 1.7f) * Xf::RY(-x * 0.12f) * Xf::S(0.07f, 0.06f, 3.0f), groove, Mode::Soft);
    G.add(P_SPHERE, base * Xf::T(x * 0.98f, 0.9f, zf - 0.75f) * Xf::RY(-x * 0.2f) * Xf::RX(-0.35f) * Xf::S(0.07f, 0.06f, 1.5f), groove, Mode::Soft);
  }
  // the smile: a curved line across the front, turned up at the ends
  auto surf = [&](float th, float y, float out) {
    float dy = (y - bc.y) / br.y; float f = std::sqrt(std::max(0.f, 1.f - dy * dy)) * out;
    return V3{br.x * f * std::sin(th), y, bc.z + br.z * f * std::cos(th)};
  };
  for (int i = 0; i <= 18; i++) {
    float th = -1.15f + i * (2.3f / 18.f);
    float y = 1.2f + 0.32f * th * th;
    V3 p = surf(th, y, 1.0f);
    G.add(P_SPHERE, base * Xf::T(p.x, p.y, p.z) * Xf::RY(th) * Xf::S(0.2f, 0.11f, 0.12f), dark, Mode::Toon);
  }
  for (int sd = -1; sd <= 1; sd += 2) {   // dimples at the corners of the smile
    V3 p = surf(sd * 1.2f, 1.62f, 1.0f);
    G.add(P_SPHERE, base * Xf::T(p.x, p.y, p.z) * Xf::S(0.14f), dark, Mode::Toon);
  }
  // rosy cheeks
  for (int sd = -1; sd <= 1; sd += 2) {
    V3 p = surf(sd * 0.95f, 1.75f, 1.0f);
    G.add(P_SPHERE, base * Xf::T(p.x, p.y, p.z) * Xf::RY(sd * 0.95f) * Xf::S(0.75f, 0.42f, 0.14f), C(250, 140, 168), Mode::Soft);
  }
  // big friendly eyes with highlights (they look at the nearest player and blink)
  {
    V3 near = c.cam;
    float bd = 1e9f;
    for (const Player& p : g.pl) if (p.joined && p.seat == Seat::None) { float d = distXZ(p.pos, q.c); if (d < bd) { bd = d; near = p.pos; } }
    V3 l = toLocal(near, q.c, q.yaw);
    float lx = clampf(-l.x * 0.12f, -0.8f, 0.8f);
    V3 e = surf(0.f, 2.25f, 1.0f);
    float blink = wh.blink > 0 ? 1.f : (wh.wiggle > 0.6f ? 0.6f : 0.f);
    drawEyes(G, base * Xf::T(0, 2.25f, e.z - 0.38f), 0.6f, 1.15f, V2{lx, 0.15f}, V2{lx, 0.15f}, blink, 0.4f, false, true, -1.f, 0.f, deep, 3.f, t);
    for (int sd = -1; sd <= 1; sd += 2)   // happy eyebrows
      G.add(P_SPHERE, base * Xf::T(sd * 1.25f, 3.12f + (wh.wiggle > 0 ? 0.15f : 0.f), e.z - 0.8f) * Xf::RY(sd * 0.25f) * Xf::RZ(sd * 0.12f) * Xf::S(0.5f, 0.09f, 0.12f), deep, Mode::Toon);
  }
  // the blowhole and the spout
  G.add(P_SPHERE, base * Xf::T(0, 3.28f, 2.1f) * Xf::S(0.5f, 0.1f, 0.26f), dark, Mode::Toon);
  if (wh.spoutAge < 1.5f) {
    float u = wh.spoutAge / 1.5f;
    float h = 6.5f * std::sin(PI_F * std::min(1.f, u * 1.6f)) + 0.3f;
    G.add(P_CYL, base * Xf::T(0, 3.3f + h * 0.5f, 2.1f) * Xf::S(0.42f * (1.f + u), h, 0.42f * (1.f + u)), C(190, 232, 255), Mode::Glass, 0.6f);
    for (int i = 0; i < 9; i++) {   // the crown of the fountain splashing out
      float a = i * TAU_F / 9.f + t * 0.8f;
      float rr = 0.4f + 1.4f * u;
      G.add(P_SPHERE, base * Xf::T(std::cos(a) * rr, 3.3f + h - 0.2f - u * 1.2f * (0.5f + 0.5f * std::sin(a * 3.f)), 2.1f + std::sin(a) * rr) * Xf::S(0.5f - 0.2f * u), C(225, 245, 255), Mode::Glass, 0.75f);
    }
    G.add(P_SPHERE, base * Xf::T(0, 3.3f + h, 2.1f) * Xf::S(1.1f + u, 0.6f, 1.1f + u), kWhite, Mode::Glass, 0.7f);
  }
  // flippers, flapping
  for (int sd = -1; sd <= 1; sd += 2) {
    float flap = 0.25f * std::sin(t * 2.6f + sd) + (wh.wiggle > 0 ? 0.5f * std::sin(t * 14.f) : 0.f) + (wh.state == 5 ? 0.4f : 0.f);
    Xf f = base * Xf::T(sd * 1.75f, 0.55f, 2.2f) * Xf::RY(sd * 0.55f) * Xf::RZ(sd * (-0.25f + flap));
    G.add(P_SPHERE, f * Xf::T(sd * 1.0f, 0, -0.35f) * Xf::S(2.3f, 0.28f, 1.05f), deep, Mode::Lit, (float)gl);
    G.add(P_SPHERE, f * Xf::T(sd * 1.0f, -0.06f, -0.3f) * Xf::S(2.1f, 0.2f, 0.9f), belly, Mode::Lit, (float)gl);
  }
  // the tail: swishing on the sand, waving goodbye at sea
  {
    float sw = 0.18f + 0.15f * std::sin(t * 2.1f);
    if (wh.wiggle > 0) sw += 0.35f * std::sin(t * 11.f) * std::min(1.f, wh.wiggle);
    if (wh.state == 4 || wh.state == 5) sw = 0.5f + 0.35f * std::sin(t * 4.f);
    float side = 0.2f * std::sin(t * 1.3f);
    // a smooth taper of overlapping segments, each bending a little more, ending in the flukes
    Xf seg = base * Xf::T(0, 1.55f, -2.4f) * Xf::RY(side * 0.5f);
    const int N = 7;
    for (int i = 0; i < N; i++) {
      float u = (float)i / (N - 1);
      float rw = lerpf(1.75f, 0.55f, u), rh = lerpf(1.5f, 0.45f, u);
      seg = seg * Xf::RX(-sw * 0.28f) * Xf::RY(side * 0.12f);
      G.add(P_SPHERE, seg * Xf::S(rw * 2.f, rh * 2.f, 1.9f), blue, Mode::Lit, (float)gl);
      G.add(P_SPHERE, seg * Xf::T(0, -rh * 0.35f, 0) * Xf::S(rw * 1.6f, rh * 1.3f, 1.7f), belly, Mode::Lit, (float)gl);
      seg = seg * Xf::T(0, -0.04f, -0.62f);
    }
    Xf fl = seg * Xf::RX(-sw * 0.4f);
    G.add(P_SPHERE, fl * Xf::S(0.9f, 0.7f, 1.0f), deep, Mode::Lit, (float)gl);
    for (int sd = -1; sd <= 1; sd += 2) {
      Xf lobe = fl * Xf::RY(sd * 0.55f) * Xf::RZ(sd * 0.1f);
      G.add(P_SPHERE, lobe * Xf::T(sd * 1.0f, 0, -0.3f) * Xf::S(2.3f, 0.24f, 1.2f), deep, Mode::Lit, (float)gl);
      G.add(P_SPHERE, lobe * Xf::T(sd * 1.85f, 0, -0.62f) * Xf::RY(sd * 0.3f) * Xf::S(1.0f, 0.22f, 0.65f), deep, Mode::Lit, (float)gl);
    }
  }
  // the wet sheen: glossy streaks along its back and drips
  for (int i = 0; i < 4; i++) {
    float z = -0.8f + i * 1.25f;
    G.add(P_SPHERE, base * Xf::T(-0.55f + 0.1f * i, 3.05f + 0.15f * std::sin(i * 1.3f) - std::fabs(z - 0.8f) * 0.08f, z) * Xf::RY(0.25f) * Xf::S(0.5f, 0.06f, 1.0f), C(245, 252, 255), Mode::Glass, 0.6f);
  }
  G.add(P_SPHERE, base * Xf::T(-0.9f, 2.65f, 3.2f) * Xf::RY(0.6f) * Xf::RX(-0.5f) * Xf::S(0.9f, 0.1f, 0.4f), C(250, 252, 255), Mode::Lit);
  if (wh.state == 3) {
    for (int i = 0; i < 3; i++) {   // drips running down its sides
      float u = std::fmod(t * 0.45f + i * 0.33f, 1.f);
      float sd = i % 2 ? 1.f : -1.f;
      V3 p = surf(sd * (1.3f + 0.2f * i), 2.6f - u * 2.0f, 1.03f);
      G.add(P_SPHERE, base * Xf::T(p.x, p.y, p.z) * Xf::S(0.12f, 0.18f, 0.12f), C(200, 236, 255), Mode::Glass, 0.7f);
    }
    // a wet patch spreading round it, and its shadow
    c.g.add(P_DISC, Xf::T(q.c.x, 0.03f, q.c.z) * Xf::RY(q.yaw) * Xf::S(6.0f, 1, 12.5f), C(0, 0, 0), Mode::Shadow, 0.4f);
    c.g.add(P_DISC, Xf::T(q.c.x, 0.04f, q.c.z) * Xf::RY(q.yaw) * Xf::S(8.5f, 1, 15.f), C(40, 80, 120), Mode::Shadow, 0.22f);
    // a gull on its back that has decided this is home now (off it goes when honked at)
    if (b.t - b.honkT > 6.f) {
      V3 gp = toWorld(v3(0.5f, 3.28f, -1.0f), q.c, q.yaw);
      drawGull(c, gp, q.yaw + 2.2f + 0.3f * std::sin(t * 0.4f), 0.f, false, 7.f, 1.2f);
    } else {
      float u = (b.t - b.honkT);
      V3 gp = toWorld(v3(0.5f + u * 2.f, 3.3f + u * 2.4f, -1.0f + u * 3.f), q.c, q.yaw);
      drawGull(c, gp, q.yaw + 0.8f, 1.f, true, 7.f, 1.2f);
    }
  } else {
    // foam where it meets the water
    for (int i = 0; i < 8; i++) {
      float a = i * TAU_F / 8.f + t * 0.5f;
      V3 p = toWorld(v3(std::cos(a) * 2.4f, 0.1f, 0.6f + std::sin(a) * 4.6f), q.c, q.yaw);
      G.add(P_SPHERE, Xf::T(p.x, 0.12f, p.z) * Xf::S(1.0f + 0.3f * std::sin(t * 3.f + i), 0.3f, 1.0f), C(246, 251, 253), Mode::Lit);
    }
  }
}

void drawBeachWorld(DrawCtx& c, const Game& g, const Mood& md) {
  (void)md;
  if (g.world.seaSide == 0) return;
  drawTide(c, g);
  drawWhale(c, g);
  for (const BeachDolphin& d : g.plc.beach.dolphin) drawDolphin(c, d);
  drawSeaLife(c, g);
  drawGulls(c, g);
  drawBunting(c, g);
}

void BeachLights(const Game& g, V3 focus, float time, const LightAdd& add) {
  (void)time;
  if (!mood(g.cfg.shift).night) return;
  for (const Prop& p : g.world.props) {
    if (p.kind != PropKind::Kiosk || p.gone || distXZ(p.pos, focus) > 60.f) continue;
    add((Xf::T(p.pos) * Xf::RY(p.yaw)).apply(V3{0, 1.8f, 1.6f}), 9.f, V3{1.3f, 1.0f, 0.7f}, 5.f);
  }
}

}  // namespace cc
