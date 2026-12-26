// Houses, trees and street furniture. Bevelled shapes, tiled roofs, curtains with someone peeking, porches,
// garages and driveways, hedges, layered rounded trees, lamps, parked cars, power lines, drains and leaves.
#include "render/uproot_props.hpp"
#include "render/models.hpp"
#include "render/place_props.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static float r01(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return (hs(a * 2654435761u ^ hs(b + 0x9e3779b9u ^ hs(c * 40503u + 7u))) & 0xffffff) / 16777216.f; }

// gable roof with real thickness: two tiled slabs with fascia, ridge cap, and a wall-coloured gable triangle between them.
// Frame: ridge runs along local x; depth is z. The caller rotates the frame for the other orientation.
static void gableRoof(M& m, float cx, float cy, float cz, float W, float D, float rh, Color roof, Color wallc, Color trim, int wallMat, float over = 0.55f) {
  float half = D * 0.5f + over;
  float slope = std::sqrt(half * half + rh * rh);
  float ang = std::atan2(rh, half);
  // gable triangles (wall material), slightly inset so the slabs overhang them
  m.mat = wallMat;
  m.prism(cx, cy + rh * 0.5f - 0.02f, cz, D, rh, W - 0.02f, wallc, PI_F * 0.5f);
  m.mat = MAT_ROOF;
  for (int s = -1; s <= 1; s += 2) {
    float px = cx, py = cy + rh * 0.5f + 0.09f, pz = cz + s * half * 0.5f;
    m.rbox(px, py, pz, W + over * 2.f, 0.17f, slope, 0.06f, roof, 0, s * ang, 0.f);
  }
  m.mat = 0;
}

static void houseWindow(DrawCtx& c, M& m, Gfx& g, float x, float y, float z, float w, float h, Color trim, Color glassDay, bool lit, int seed, bool curtains, bool peek, bool shutters, Color shutterC, bool flowerBox) {
  m.rbox(x, y, z, w + 0.3f, h + 0.3f, 0.12f, 0.05f, trim);                       // frame
  Color glass = lit ? C(255, 214, 120) : glassDay;
  if (lit) m.rboxm(MAT_EMIT, x, y, z + 0.05f, w, h, 0.05f, 0.03f, glass);
  else m.rboxm(MAT_GLASS, x, y, z + 0.05f, w, h, 0.05f, 0.03f, glass);
  if (!lit) {   // sky reflection streak
    m.box(x - w * 0.18f, y + h * 0.1f, z + 0.085f, w * 0.12f, h * 0.7f, 0.01f, C(235, 248, 255), 0, 0, 0.35f);
  }
  float cw = curtains ? 0.34f : 0.f;
  if (curtains) {
    Color cc = (seed % 3 == 0) ? C(235, 110, 120) : ((seed % 3 == 1) ? C(250, 220, 120) : C(130, 190, 230));
    m.rbox(x - w * 0.5f + cw * 0.5f, y, z + 0.08f, cw, h * 0.98f, 0.06f, 0.03f, cc);
    m.rbox(x + w * 0.5f - cw * 0.5f, y, z + 0.08f, cw, h * 0.98f, 0.06f, 0.03f, cc);
    m.rbox(x, y + h * 0.5f - 0.04f, z + 0.09f, w, 0.07f, 0.05f, 0.02f, mulc(cc, 0.8f));
  }
  if (peek && !c.nobody) {   // somebody is definitely watching
    float t = c.time + seed;
    float lx = std::sin(t * 0.8f) * 0.8f;
    drawEyes(g, m.base * Xf::T(x, y - h * 0.08f, z + 0.1f), 0.2f, 0.22f, V2{lx, std::sin(t * 1.1f) * 0.2f}, V2{lx, std::sin(t * 1.1f) * 0.2f}, std::fmod(t, 4.f) > 3.85f ? 1.f : 0.f);
  }
  m.rbox(x, y, z + 0.1f, 0.06f, h, 0.05f, 0.02f, trim);                           // mullions
  m.rbox(x, y, z + 0.1f, w, 0.06f, 0.05f, 0.02f, trim);
  m.rbox(x, y - h * 0.5f - 0.12f, z + 0.25f, w + 0.5f, 0.12f, 0.4f, 0.05f, mulc(trim, 0.92f));   // sill
  if (shutters) for (int s = -1; s <= 1; s += 2) m.rbox(x + s * (w * 0.5f + 0.42f), y, z + 0.06f, 0.34f, h + 0.2f, 0.08f, 0.04f, shutterC);
  if (flowerBox) {
    m.rbox(x, y - h * 0.5f - 0.34f, z + 0.3f, w + 0.2f, 0.3f, 0.34f, 0.06f, C(122, 82, 54));
    for (int i = 0; i < 5; i++) { float fx = x - w * 0.45f + i * w * 0.225f; m.sph(fx, y - h * 0.5f - 0.12f, z + 0.3f, 0.2f, 0.16f, 0.2f, C(70, 150, 66)); m.sph(fx, y - h * 0.5f - 0.02f, z + 0.3f, 0.13f, (seed + i) % 2 ? C(255, 100, 140) : C(255, 215, 70)); }
  }
}

void drawHouse(DrawCtx& c, const Lot& l, int idx, const Mood& mood) {
  if (l.kind != LotKind::House) { drawPlaceBuilding(c, l, idx, mood); return; }
  Gfx& g = c.g;
  Xf base = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
  M m{g, base, 0, Mode::Toon};
  float hw = l.hw, hd = l.hd, hh = l.hh;
  Color wall = l.wall, roof = l.roof, door = l.door, trim = l.trim;
  int style = l.style % 5;
  bool night = c.night;
  g.add(P_DISC, Xf::T(l.center.x, 0.03f, l.center.z) * Xf::RY(l.yaw) * Xf::S(hw * 2.5f, 1, hd * 2.7f), C(0, 0, 0), Mode::Shadow, 0.5f);
  int wallMat = style == 1 ? MAT_BRICK : (style == 2 ? MAT_STUCCO : MAT_SIDING);
  Color wallc = style == 1 ? mixcol(wall, C(176, 92, 72), 0.55f) : wall;
  Color stone = C(150, 146, 140);
  // foundation + walls with corner posts
  m.rboxm(MAT_CONCRETE, 0, 0.3f, 0, hw * 2.f + 0.25f, 0.6f, hd * 2.f + 0.25f, 0.06f, stone);
  m.rboxm(wallMat, 0, 0.6f + (hh - 0.6f) * 0.5f, 0, hw * 2.f, hh - 0.6f, hd * 2.f, 0.1f, wallc);
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.rbox(sx * hw, hh * 0.5f + 0.3f, sz * hd, 0.26f, hh - 0.4f, 0.26f, 0.06f, trim);
  m.rbox(0, hh - 0.05f, 0, hw * 2.f + 0.2f, 0.16f, hd * 2.f + 0.2f, 0.05f, trim);   // eaves band
  // ---- roof ----
  float rh = style == 2 ? 0.f : (style == 3 ? 3.0f : 2.4f);
  float roofTop = hh;
  if (style == 2) {   // flat modern roof with parapet and solar panels
    m.rboxm(MAT_CONCRETE, 0, hh + 0.15f, 0, hw * 2.f + 1.0f, 0.3f, hd * 2.f + 1.0f, 0.08f, mulc(roof, 0.8f));
    m.rbox(0, hh + 0.5f, 0, hw * 2.f + 1.2f, 0.24f, hd * 2.f + 1.2f, 0.06f, trim);
    for (int i = 0; i < 3; i++) m.rboxm(MAT_GLASS, -hw * 0.45f + i * hw * 0.45f, hh + 0.85f, -hd * 0.3f, hw * 0.4f, 0.1f, hd * 0.9f, 0.03f, C(40, 70, 130), 0, 0.2f);
    roofTop = hh + 0.7f;
  } else {
    // ridge parallel to the street for most houses, front gable for style 3 and 4
    bool alongX = style != 3;
    if (alongX) { gableRoof(m, 0, hh + 0.02f, 0, hw * 2.f, hd * 2.f, rh, roof, wallc, trim, wallMat); }
    else {
      M r{g, base * Xf::RY(PI_F * 0.5f), 0, Mode::Toon};
      gableRoof(r, 0, hh + 0.02f, 0, hd * 2.f, hw * 2.f, rh, roof, wallc, trim, wallMat);
      // dormer
      m.rbox(0, hh + 0.9f, hd * 0.55f, 2.2f, 1.7f, 1.6f, 0.08f, wallc);
      M dm{g, base * Xf::T(0, hh + 1.7f, hd * 0.55f), 0, Mode::Toon};
      gableRoof(dm, 0, 0, 0, 2.5f, 1.8f, 0.9f, roof, wallc, trim, wallMat, 0.3f);
      houseWindow(c, m, g, 0, hh + 0.9f, hd * 0.55f + 0.82f, 1.0f, 1.0f, trim, C(150, 205, 245), night && idx % 2 == 0, idx, false, false, false, trim, false);
    }
    roofTop = hh + rh;
    // ridge cap
    if (alongX) m.rboxm(MAT_ROOF, 0, hh + rh + 0.12f, 0, hw * 2.f + 1.2f, 0.18f, 0.34f, 0.06f, mulc(roof, 0.85f));
  }
  // ---- chimney (brick) with cap and smoke ----
  if (style != 2) {
    float chx = hw * 0.55f, chz = -hd * 0.15f, chh = roofTop + 1.2f - (style == 3 ? 0.8f : 0.f);
    m.rboxm(MAT_BRICK, chx, (hh + chh) * 0.5f, chz, 0.95f, chh - hh + 0.8f, 0.95f, 0.06f, C(165, 88, 70));
    m.rbox(chx, chh + 0.5f, chz, 1.15f, 0.18f, 1.15f, 0.05f, C(110, 100, 98));
    float sm = std::fmod(c.time * 0.4f + idx * 0.37f, 1.f);
    drawBillboard(c, base.apply(V3{chx, chh + 0.9f + sm * 2.4f, chz}), 0.5f + sm * 0.9f, C(235, 235, 240), Mode::Alpha, 0.5f * (1.f - sm));
  }
  // ---- door, porch, steps ----
  float pz = hd;
  float pw = style == 2 ? 3.4f : 2.8f;
  m.rboxm(MAT_CONCRETE, 0, 0.14f, pz + 0.9f, pw + 0.3f, 0.28f, 1.7f, 0.06f, C(185, 180, 172));          // porch slab
  m.rboxm(MAT_CONCRETE, 0, 0.07f, pz + 2.0f, pw * 0.7f, 0.14f, 0.55f, 0.05f, C(176, 172, 164));         // step
  m.rbox(0, 1.3f, pz + 0.05f, 1.3f, 2.2f, 0.16f, 0.05f, trim);                                             // door frame
  m.rboxm(MAT_WOOD, 0, 1.2f, pz + 0.12f, 1.05f, 2.0f, 0.1f, 0.04f, door);
  for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) m.rbox(-0.22f + i * 0.44f, 0.8f + j * 0.78f, pz + 0.19f, 0.34f, 0.62f, 0.05f, 0.03f, mulc(door, 0.82f));
  m.rboxm(MAT_GLASS, 0, 2.1f, pz + 0.19f, 0.7f, 0.22f, 0.04f, 0.02f, C(250, 230, 170));
  m.sph(0.36f, 1.1f, pz + 0.22f, 0.11f, C(240, 200, 70));
  m.rbox(-0.9f, 1.8f, pz + 0.12f, 0.3f, 0.18f, 0.05f, 0.03f, C(235, 235, 230));                          // house number plate
  m.rbox(0, 0.3f, pz + 1.3f, 1.2f, 0.04f, 0.7f, 0.02f, C(120, 75, 55));                                   // doormat
  if (style != 2) {   // porch roof on posts
    m.rboxm(MAT_ROOF, 0, 2.75f, pz + 1.0f, pw + 0.6f, 0.2f, 1.9f, 0.07f, roof, 0, -0.07f);
    for (int s = -1; s <= 1; s += 2) { m.rbox(s * pw * 0.5f, 1.45f, pz + 1.7f, 0.2f, 2.6f, 0.2f, 0.07f, trim); m.rbox(s * pw * 0.5f, 0.62f, pz + 1.7f, 0.32f, 0.12f, 0.32f, 0.04f, trim); }
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; i++) m.rbox(s * (pw * 0.5f - 0.1f - i * 0.22f), 0.7f, pz + 1.7f, 0.06f, 0.55f, 0.06f, 0.02f, trim);
    m.rbox(0, 0.95f, pz + 1.72f, pw * 0.34f + 0.5f, 0.07f, 0.07f, 0.03f, trim);
  } else {
    m.rboxm(MAT_CONCRETE, 0, 2.75f, pz + 1.1f, pw + 1.4f, 0.22f, 2.2f, 0.07f, C(90, 92, 100));
  }
  // porch lamp (a real light at night)
  m.rbox(1.15f, 2.15f, pz + 0.2f, 0.18f, 0.26f, 0.18f, 0.06f, C(40, 38, 44));
  m.rboxm(MAT_EMIT, 1.15f, 2.15f, pz + 0.22f, 0.12f, 0.2f, 0.12f, 0.05f, night ? C(255, 226, 150) : C(235, 225, 190));
  if (night) drawBillboard(c, base.apply(V3{1.15f, 2.15f, pz + 0.7f}), 2.6f, C(255, 215, 130), Mode::Add, 0.45f);
  // ---- windows ----
  float winY = std::min(hh * 0.58f, 2.5f);
  for (int i = 0; i < 2; i++) {
    float wx = (i == 0 ? -1.f : 1.f) * (hw * 0.62f);
    bool lit = night && ((idx + i) % 3 != 0);
    bool peek = (idx + i) % 4 == 1 && i == 1;
    houseWindow(c, m, g, wx, winY, pz + 0.04f, style == 2 ? 2.4f : 1.5f, style == 2 ? 1.8f : 1.35f, trim, C(150, 205, 245), lit, idx + i, style != 2 && (idx + i) % 2 == 0, peek,
                style == 0 || style == 4, mulc(door, 0.9f), style != 2 && (idx + i) % 2 == 1);
  }
  // side windows (visible when driving past at an angle)
  for (int s = -1; s <= 1; s += 2) {
    bool lit = night && ((idx + s) % 2 == 0);
    M sm{g, base * Xf::T(s * hw, 0, 0) * Xf::RY(s * PI_F * 0.5f), 0, Mode::Toon};
    houseWindow(c, sm, g, 0, winY, 0.04f, 1.3f, 1.2f, trim, C(150, 205, 245), lit, idx + 5 + s, false, false, false, trim, false);
  }
  // ---- style specifics ----
  switch (style) {
    case 1: {   // round corner tower with a pointy hat
      float tx = -hw * 0.95f, tz = hd * 0.3f;
      m.mat = MAT_BRICK;
      m.cyl(tx, hh * 0.55f + 0.5f, tz, 2.4f, hh * 1.1f + 1.0f, 2.4f, wallc);
      m.mat = MAT_ROOF;
      m.cone(tx, hh * 1.1f + 1.0f + 1.0f, tz, 3.0f, 2.2f, 3.0f, roof);
      m.mat = 0;
      m.sph(tx, hh * 1.1f + 2.4f, tz, 0.22f, C(255, 215, 80));
      houseWindow(c, m, g, tx, winY + 0.4f, tz + 1.17f, 0.9f, 1.2f, trim, C(150, 205, 245), night && idx % 2, idx + 9, false, false, false, trim, false);
      break; }
    case 4: {   // attached garage with a sectional door and a driveway
      float gx = hw + 1.9f;
      m.rboxm(MAT_SIDING, gx, 1.4f, 0.0f, 3.8f, 2.8f, hd * 1.7f, 0.08f, wallc);
      M gr{g, base * Xf::T(gx, 2.75f, 0), 0, Mode::Toon};
      gableRoof(gr, 0, 0, 0, 3.9f, hd * 1.7f + 0.2f, 0.8f, roof, wallc, trim, MAT_SIDING, 0.4f);
      m.rboxm(MAT_METAL, gx, 1.15f, hd * 0.85f + 0.04f, 3.0f, 2.3f, 0.1f, 0.04f, C(236, 236, 240));
      for (int i = 0; i < 4; i++) m.rbox(gx, 0.45f + i * 0.58f, hd * 0.85f + 0.1f, 2.9f, 0.05f, 0.03f, 0.015f, C(190, 190, 200));
      for (int i = 0; i < 4; i++) m.rbox(gx - 1.05f + i * 0.7f, 1.75f, hd * 0.85f + 0.1f, 0.4f, 0.2f, 0.03f, 0.03f, C(170, 200, 230));
      m.rboxm(MAT_CONCRETE, gx, 0.03f, hd * 0.85f + 3.0f, 3.4f, 0.06f, 6.0f, 0.02f, C(176, 172, 166));   // driveway to the kerb
      break; }
    case 2: {
      m.rboxm(MAT_METAL, hw * 0.55f, hh + 1.1f, -hd * 0.1f, 0.12f, 1.2f, 0.12f, 0.04f, C(200, 200, 210));
      break; }
    default: break;
  }
  // ---- front garden: path, hedge, flower beds, mailbox-ish bits ----
  float gap = 4.5f;
  if (c.game) {
    float lat = std::fabs(c.game->world.route.latOf(l.center, l.s));
    gap = std::clamp(lat - hd - 5.1f, 3.f, 12.f);
  }
  m.rboxm(MAT_CONCRETE, 0, 0.03f, pz + 2.3f + gap * 0.5f, 1.5f, 0.06f, gap + 0.6f, 0.02f, C(184, 178, 168));   // front path
  for (int s = -1; s <= 1; s += 2) {
    float hl = gap * 0.5f - 0.6f;
    float hz = pz + 3.6f;
    float hx = s * (0.9f + hl * 0.55f + 0.7f);
    m.rboxm(MAT_HEDGE, hx, 0.5f, hz, hl * 1.1f + 0.5f, 1.0f, 0.9f, 0.35f, mulc(C(70, 140, 60), 0.95f + 0.1f * r01(idx, s + 4)));
    for (int i = 0; i < 4; i++) m.sph(hx + (i - 1.5f) * hl * 0.3f, 1.05f, hz, 0.14f, i % 2 ? C(255, 120, 160) : C(255, 225, 80));
  }
  for (int s = -1; s <= 1; s += 2) {   // flower beds hugging the walls
    float bx = s * (hw * 0.62f);
    m.rbox(bx, 0.16f, pz + 0.7f, 2.4f, 0.26f, 0.7f, 0.1f, C(100, 70, 52));
    for (int i = 0; i < 6; i++) { float fx = bx + (i - 2.5f) * 0.38f; float sw = std::sin(c.time * 2.f + i + idx) * 0.04f; m.cyl(fx, 0.5f, pz + 0.7f, 0.04f, 0.5f, 0.04f, C(60, 140, 60), 0, sw); m.sph(fx + sw * 0.4f, 0.78f, pz + 0.7f, 0.22f, 0.15f, 0.22f, (idx + i + s) % 3 == 0 ? C(255, 100, 150) : ((idx + i + s) % 3 == 1 ? C(255, 215, 70) : C(190, 130, 240))); }
  }
  // house sign on a stake (screen label lives in the HUD)
  m.rbox(-hw * 0.5f, 0.55f, hd + 3.6f, 0.1f, 1.1f, 0.1f, 0.03f, C(120, 85, 55));
  m.rbox(-hw * 0.5f, 1.2f, hd + 3.6f, 1.5f, 0.7f, 0.08f, 0.03f, C(250, 245, 225));
  (void)mood;
}

// ====================================================================== props
static void tuftyBlob(DrawCtx& c, const Xf& frame, V3 p, float s, Color col, Mode mode = Mode::Toon, int mat = MAT_LEAF) {
  c.g.add(P_SPHERE, frame * Xf::T(p) * Xf::S(s), col, mode, exOf(0, mat));
}

void drawProp(DrawCtx& c, const Prop& p, const Mood& mood) {
  Gfx& g = c.g;
  Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  float sc = p.scale;
  float sway = std::sin(c.time * (1.2f + mood.wind * 2.f) + p.sway) * (0.02f + 0.05f * mood.wind);
  switch (p.kind) {
    case PropKind::Tree: {
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(4.4f * sc, 1, 4.4f * sc), C(0, 0, 0), Mode::Shadow, 0.5f);
      Color bark = C(112, 78, 52);
      m.mat = MAT_WOOD;
      g.add(P_CONE, base * Xf::T(0, 0.35f * sc, 0) * Xf::S(1.0f * sc, 0.7f * sc, 1.0f * sc), bark, Mode::Toon, exOf(0, MAT_WOOD));   // flared root
      g.add(P_CAPSULE, base * Xf::T(0, 1.3f * sc, 0) * Xf::RX(PI_F) * Xf::S(0.62f * sc, 2.6f * sc, 0.62f * sc), bark, Mode::Toon, exOf(0, MAT_WOOD));
      m.mat = 0;
      Xf cr = base * Xf::T(0, 2.4f * sc, 0) * Xf::RZ(sway) * Xf::RX(sway * 0.7f);
      Color col = p.col;
      Color lo = mulc(col, 0.8f), hi = mixcol(mulc(col, 1.18f), C(220, 220, 90), 0.18f);
      int v = p.variant % 3;
      // branches into the crown, then layered rounded clumps: dark underneath, bright on top
      for (int i = 0; i < 3; i++) g.add(P_CAPSULE, cr * Xf::T(std::cos(i * 2.1f) * 0.5f * sc, 0.5f * sc, std::sin(i * 2.1f) * 0.5f * sc) * Xf::RZ(std::cos(i * 2.1f) * 0.7f) * Xf::RX(-std::sin(i * 2.1f) * 0.7f) * Xf::S(0.22f * sc, 1.4f * sc, 0.22f * sc), bark, Mode::Toon, exOf(0, MAT_WOOD));
      tuftyBlob(c, cr, V3{0, 1.4f * sc, 0}, 3.6f * sc + v * 0.2f, col);
      tuftyBlob(c, cr, V3{1.5f * sc, 0.8f * sc, 0.6f * sc}, 2.5f * sc, lo);
      tuftyBlob(c, cr, V3{-1.5f * sc, 1.0f * sc, -0.5f * sc}, 2.7f * sc, mulc(col, 0.9f));
      tuftyBlob(c, cr, V3{0.2f * sc, 0.5f * sc, -1.5f * sc}, 2.3f * sc, lo);
      tuftyBlob(c, cr, V3{-0.2f * sc, 0.4f * sc, 1.6f * sc}, 2.2f * sc, mulc(col, 0.85f));
      tuftyBlob(c, cr, V3{0.3f * sc, 2.7f * sc, 0.2f * sc}, 2.5f * sc, hi);
      tuftyBlob(c, cr, V3{-0.9f * sc, 2.4f * sc, 0.5f * sc}, 1.8f * sc, mulc(hi, 1.04f));
      tuftyBlob(c, cr, V3{1.1f * sc, 2.2f * sc, -0.4f * sc}, 1.9f * sc, hi);
      if (v == 1) for (int i = 0; i < 7; i++) c.g.add(P_SPHERE, cr * Xf::T(std::cos(i * 1.9f) * 2.0f * sc, (1.0f + std::sin(i * 2.3f) * 0.8f) * sc, std::sin(i * 1.9f) * 2.0f * sc) * Xf::S(0.22f * sc), C(235, 60, 55), Mode::Toon);   // apples
      if (v == 2) { g.add(P_BOX, base * Xf::T(0.5f * sc, 0.3f * sc, 0.7f * sc) * Xf::S(1.2f * sc, 0.12f * sc, 0.9f * sc), C(150, 100, 60), Mode::Toon, exOf(0, MAT_WOOD)); }
      break; }
    case PropKind::Pine: {
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(3.4f * sc, 1, 3.4f * sc), C(0, 0, 0), Mode::Shadow, 0.5f);
      m.mat = MAT_WOOD;
      m.cyl(0, 0.7f * sc, 0, 0.55f * sc, 1.4f * sc, 0.55f * sc, C(100, 70, 46));
      m.mat = 0;
      Color col = mixcol(p.col, C(86, 176, 96), 0.45f);
      for (int i = 0; i < 8; i++) {   // stacked skirts, each wider and a little darker toward the ground
        float f = i / 7.f;
        float rad = (3.5f - f * 2.9f) * sc, hgt = (1.3f + i * 0.78f) * sc;
        float jx = std::sin(i * 2.3f) * 0.06f * sc + sway * (i + 1) * 1.2f, jz = std::cos(i * 1.7f) * 0.06f * sc;
        g.add(P_CONE, base * Xf::T(jx, hgt + 0.55f * sc, jz) * Xf::RY(i * 0.9f) * Xf::S(rad, 1.55f * sc, rad), mixcol(mulc(col, 0.86f + 0.04f * i), C(140, 210, 110), f * 0.3f), Mode::Toon, exOf(0, MAT_LEAF));
      }
      g.add(P_CONE, base * Xf::T(sway * 7.f, (7.2f) * sc, 0) * Xf::S(0.6f * sc, 1.3f * sc, 0.6f * sc), C(150, 205, 110), Mode::Toon, exOf(0, MAT_LEAF));
      break; }
    case PropKind::Lamp: {
      Color pole = mixcol(p.col, C(70, 78, 92), 0.5f);
      m.rboxm(MAT_METAL, 0, 0.35f, 0, 0.5f, 0.7f, 0.5f, 0.12f, pole);
      m.mat = MAT_METAL;
      m.cyl(0, 2.4f, 0, 0.16f, 4.4f, 0.16f, pole);
      m.rbox(0.55f, 4.55f, 0, 1.3f, 0.14f, 0.2f, 0.05f, pole, 0, 0, 0.06f);
      m.mat = 0;
      m.rbox(1.05f, 4.38f, 0, 0.55f, 0.18f, 0.4f, 0.07f, C(55, 58, 66));
      m.rboxm(MAT_EMIT, 1.05f, 4.28f, 0, 0.42f, 0.1f, 0.3f, 0.04f, c.night ? C(255, 232, 160) : C(235, 235, 220));
      if (c.night) { drawBillboard(c, base.apply(V3{1.05f, 4.2f, 0}), 8.f, C(255, 220, 130), Mode::Add, 0.4f); g.add(P_DISC, Xf::T(base.apply(V3{1.05f, 0.05f, 0})) * Xf::S(9.f, 1, 9.f), C(255, 225, 150), Mode::Add, 0.12f); }
      break; }
    case PropKind::Hydrant: {
      m.mat = MAT_GLOSS;
      m.cyl(0, 0.42f, 0, 0.38f, 0.84f, 0.38f, p.col);
      m.dome(0, 0.82f, 0, 0.42f, 0.34f, 0.42f, p.col);
      m.cyl(0, 0.35f, 0, 0.75f, 0.2f, 0.22f, mulc(p.col, 0.85f), 0, PI_F * 0.5f);
      m.cyl(0, 0.35f, 0, 0.22f, 0.2f, 0.75f, mulc(p.col, 0.85f), PI_F * 0.5f, 0);
      m.mat = MAT_METAL;
      m.cyl(0, 1.06f, 0, 0.14f, 0.12f, 0.14f, C(200, 200, 210));
      m.cyl(0.38f, 0.35f, 0, 0.2f, 0.07f, 0.2f, C(210, 210, 220), 0, PI_F * 0.5f);
      m.cyl(-0.38f, 0.35f, 0, 0.2f, 0.07f, 0.2f, C(210, 210, 220), 0, PI_F * 0.5f);
      m.mat = 0;
      m.rbox(0, 0.05f, 0, 0.7f, 0.1f, 0.7f, 0.04f, C(120, 120, 128));
      break; }
    case PropKind::Bush: {
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(2.4f * sc, 1, 2.4f * sc), C(0, 0, 0), Mode::Shadow, 0.45f);
      Color col = p.col;
      for (int i = 0; i < 5; i++) {
        float a = i * 1.3f + p.sway;
        c.g.add(P_SPHERE, base * Xf::T(std::cos(a) * 0.55f * sc, (0.45f + 0.18f * (i % 3)) * sc, std::sin(a) * 0.55f * sc) * Xf::S((1.05f + 0.15f * (i % 2)) * sc, (0.9f + 0.1f * (i % 3)) * sc, 1.0f * sc), mulc(col, 0.85f + 0.08f * i), Mode::Toon, exOf(0, MAT_HEDGE));
      }
      for (int i = 0; i < 5; i++) { float a = i * 2.4f + p.sway; m.sph(std::cos(a) * 0.9f * sc, (0.7f + 0.2f * (i % 2)) * sc, std::sin(a) * 0.9f * sc, 0.17f * sc, i % 2 ? C(255, 110, 150) : C(255, 225, 90)); }
      break; }
    case PropKind::Cone:
      m.mat = MAT_GLOSS;
      m.rbox(0, 0.03f, 0, 0.6f, 0.06f, 0.6f, 0.03f, C(40, 40, 45));
      m.cone(0, 0.4f, 0, 0.5f, 0.78f, 0.5f, p.col);
      m.mat = 0;
      m.cyl(0, 0.46f, 0, 0.36f, 0.12f, 0.36f, C(250, 250, 250));
      m.cyl(0, 0.28f, 0, 0.45f, 0.1f, 0.45f, C(250, 250, 250));
      break;
    case PropKind::Shed: drawShed(c, p); break;
    case PropKind::Sign:
      if (drawStreetSign(c, p)) break;
      m.mat = MAT_METAL;
      m.cyl(0, 1.0f, 0, 0.08f, 2.0f, 0.08f, C(150, 150, 160));
      m.mat = 0;
      m.rbox(0, 2.1f, 0, 1.3f, 0.9f, 0.08f, 0.1f, p.col);
      m.rbox(0, 2.1f, 0.05f, 1.0f, 0.6f, 0.04f, 0.07f, C(250, 250, 250));
      break;
    case PropKind::Flowers:
      for (int i = 0; i < 6; i++) { float a = i * 1.3f + p.sway; float rr = 0.35f * sc * (0.4f + 0.2f * i); float sw = std::sin(c.time * 2.f + i + p.sway) * 0.06f; m.cyl(std::cos(a) * rr, 0.18f * sc, std::sin(a) * rr, 0.03f, 0.35f * sc, 0.03f, C(70, 160, 70), 0, sw); m.sph(std::cos(a) * rr + sw * 0.3f, 0.38f * sc, std::sin(a) * rr, 0.2f * sc, 0.12f * sc, 0.2f * sc, i % 2 ? p.col : mulc(p.col, 0.8f)); m.sph(std::cos(a) * rr + sw * 0.3f, 0.42f * sc, std::sin(a) * rr, 0.08f * sc, C(255, 230, 90)); }
      break;
    case PropKind::Rock:
      m.sph(0, 0.3f * sc, 0, 1.0f * sc, 0.7f * sc, 0.8f * sc, C(150, 150, 160)); m.sph(0.4f * sc, 0.2f * sc, 0.2f * sc, 0.6f * sc, 0.4f * sc, 0.5f * sc, C(135, 135, 145));
      m.sph(-0.5f * sc, 0.12f * sc, -0.3f * sc, 0.5f * sc, 0.3f * sc, 0.4f * sc, C(120, 128, 120));
      break;
    case PropKind::Gate: {
      Color y = C(250, 200, 40);
      for (int s = -1; s <= 1; s += 2) { m.rbox(s * 7.5f, 2.2f, 0, 0.8f, 4.4f, 0.8f, 0.2f, y); m.rbox(s * 7.5f, 4.6f, 0, 1.1f, 0.4f, 1.1f, 0.12f, C(40, 40, 45)); }
      m.rbox(0, 4.8f, 0, 16.f, 1.4f, 0.4f, 0.14f, y);
      for (int i = 0; i < 12; i++) m.rbox(-7.0f + i * 1.28f, 4.8f, 0.22f, 0.6f, 1.2f, 0.04f, 0.02f, i % 2 ? C(30, 30, 35) : y);
      m.rbox(0, 5.6f, 0, 5.6f, 0.8f, 0.3f, 0.12f, C(30, 30, 40)); break; }
    case PropKind::DumpHill:
      m.sph(0, 0.2f * sc, 0, 11.f * sc, 5.f * sc, 11.f * sc, p.col);
      for (int i = 0; i < 12; i++) { float a = i * 2.4f + p.sway; m.sph(std::cos(a) * 3.f * sc, (1.0f + 0.3f * (i % 4)) * sc, std::sin(a) * 3.f * sc, 1.2f * sc, i % 3 == 0 ? C(240, 100, 100) : (i % 3 == 1 ? C(90, 150, 230) : C(255, 220, 90))); }
      m.cone(2.f * sc, 2.4f * sc, 1.f * sc, 0.9f * sc, 1.2f * sc, 0.9f * sc, C(255, 120, 30));
      break;
    case PropKind::Puddle:
      c.g.add(P_DISC, Xf::T(p.pos.x, 0.045f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(2.6f * sc, 1, 1.8f * sc), mixcol(p.col, C(255, 255, 255), 0.1f), Mode::Alpha, 0.0f);
      m.cyl(0, 0.03f, 0, 2.2f * sc, 0.02f, 1.6f * sc, p.col);
      break;
    case PropKind::Leaf:
      m.box(0, 0.04f, 0, 0.5f * sc, 0.02f, 0.3f * sc, p.col, p.yaw);
      m.box(0.3f, 0.04f, 0.2f, 0.4f * sc, 0.02f, 0.25f * sc, mulc(p.col, 0.85f), p.yaw + 1.f);
      break;
    case PropKind::Car: {
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::RY(p.yaw) * Xf::S(2.5f, 1, 5.2f), C(0, 0, 0), Mode::Shadow, 0.55f);
      Color body = p.col;
      m.rboxm(MAT_GLOSS, 0, 0.75f, 0, 1.85f, 0.7f, 4.3f, 0.3f, body);                            // lower body
      m.rboxm(MAT_GLOSS, 0, 1.28f, -0.25f, 1.65f, 0.62f, 2.3f, 0.28f, mulc(body, 1.08f));       // cabin
      g.add(g.rbox(0.1f, 0.1f, 0.1f), base * Xf::T(0, 1.32f, -0.25f) * Xf::S(1.7f, 0.46f, 2.0f), C(150, 205, 235), Mode::Glass, 0.45f);
      m.rbox(0, 0.42f, 2.1f, 1.8f, 0.24f, 0.26f, 0.1f, C(210, 212, 220));                         // bumpers
      m.rbox(0, 0.42f, -2.1f, 1.8f, 0.24f, 0.26f, 0.1f, C(210, 212, 220));
      for (int s = -1; s <= 1; s += 2) {
        m.rboxm(MAT_EMIT, s * 0.62f, 0.85f, 2.12f, 0.36f, 0.2f, 0.06f, 0.05f, c.night ? C(255, 245, 190) : C(255, 240, 180));
        m.rboxm(MAT_EMIT, s * 0.62f, 0.85f, -2.14f, 0.34f, 0.16f, 0.06f, 0.05f, C(230, 40, 40));
        m.rbox(s * 0.96f, 1.1f, 0.9f, 0.14f, 0.16f, 0.26f, 0.05f, body);
        for (int sz = -1; sz <= 1; sz += 2) {
          Xf w = base * Xf::T(s * 0.88f, 0.38f, sz * 1.38f) * Xf::RZ(PI_F * 0.5f);
          g.add(P_CYL, w * Xf::S(0.76f, 0.3f, 0.76f), C(30, 30, 36), Mode::Toon, exOf(0, MAT_TYRE));
          g.add(P_CYL, w * Xf::T(0, s * 0.16f, 0) * Xf::S(0.46f, 0.05f, 0.46f), C(205, 208, 218), Mode::Toon, exOf(0, MAT_METAL));
        }
      }
      break; }
    case PropKind::Mailpost: m.cyl(0, 0.5f, 0, 0.1f, 1.0f, 0.1f, C(110, 80, 55)); break;
    case PropKind::Barrier:
      m.rbox(0, 0.6f, 0, 2.f, 0.5f, 0.12f, 0.04f, C(250, 250, 250)); for (int i = 0; i < 4; i++) m.rbox(-0.75f + i * 0.5f, 0.6f, 0.01f, 0.25f, 0.5f, 0.14f, 0.02f, C(235, 60, 50), 0, 0, 0.5f);
      m.rbox(-0.8f, 0.3f, 0, 0.1f, 0.6f, 0.1f, 0.03f, C(110, 110, 120)); m.rbox(0.8f, 0.3f, 0, 0.1f, 0.6f, 0.1f, 0.03f, C(110, 110, 120));
      if (c.night) m.rboxm(MAT_EMIT, 0, 1.0f, 0, 0.18f, 0.18f, 0.18f, 0.06f, ((int)(c.time * 2.f) % 2) ? C(255, 170, 40) : C(120, 70, 20));
      break;
    case PropKind::Crate:
      m.rboxm(MAT_WOOD, 0, 0.4f, 0, 0.8f, 0.8f, 0.8f, 0.05f, C(170, 120, 70)); break;
    default: drawPlaceProp(c, p, mood); break;
  }
}

// ====================================================================== street furniture
void drawStreetDetail(DrawCtx& c, const World& w, const Mood& m) {
  const Route& r = w.route;
  if (r.pts.empty()) return;
  float s0 = r.project(c.cam);
  int i0 = std::max(0, (int)((s0 - 40.f) / r.step)), i1 = std::min((int)r.pts.size() - 2, (int)((s0 + 70.f) / r.step));
  for (int i = i0; i <= i1; i++) {
    const PathPt& A = r.pts[i];
    V3 rt = rightOf(A.yaw);
    if (i % 9 == 4) {   // storm drains in the gutter
      for (int s = -1; s <= 1; s += 2) {
        if (r01(i, s + 3) < 0.4f) continue;
        V3 p = A.p + rt * (s * 4.25f);
        Xf f = Xf::T(p.x, 0.03f, p.z) * Xf::RY(A.yaw);
        c.g.add(c.g.rbox(0.2f, 0.2f, 0.1f), f * Xf::S(0.7f, 0.05f, 0.5f), C(34, 34, 42), Mode::Lit, exOf(0, MAT_METAL));
        for (int k = 0; k < 4; k++) c.g.add(P_BOX, f * Xf::T(0, 0.035f, -0.18f + k * 0.12f) * Xf::S(0.6f, 0.02f, 0.04f), C(8, 8, 12), Mode::Lit);
      }
    }
    if (i % 17 == 8) {   // manhole cover
      V3 p = A.p + rt * (r01(i, 7) > 0.5f ? 1.8f : -1.8f);
      Xf f = Xf::T(p.x, 0.025f, p.z);
      c.g.add(P_CYL, f * Xf::S(0.95f, 0.04f, 0.95f), C(70, 70, 78), Mode::Lit, exOf(0, MAT_METAL));
      for (int k = 0; k < 3; k++) c.g.add(P_BOX, f * Xf::T(0, 0.025f, 0) * Xf::RY(k * 1.05f) * Xf::S(0.82f, 0.02f, 0.05f), C(40, 40, 48), Mode::Lit);
    }
    // leaves on the pavement and gutters (lots in autumn)
    int nl = m.autumn ? 5 : 1;
    for (int k = 0; k < nl; k++) {
      float u = r01(i, k, 31), v = r01(i, k, 32);
      float side = r01(i, k, 33) > 0.5f ? 1.f : -1.f;
      float lat = 4.1f + u * 3.6f;
      V3 p = A.p + rt * (side * lat) + fwdFromYaw(A.yaw) * (v * r.step);
      if (distXZ(p, c.cam) > 42.f) continue;
      static const Color lc[4] = {{228, 130, 40, 255}, {196, 84, 36, 255}, {222, 178, 52, 255}, {150, 110, 40, 255}};
      Color col = m.autumn ? lc[(i + k) % 4] : mixcol(C(90, 130, 50), C(160, 130, 50), r01(i, k, 3));
      float sz = 0.16f + 0.1f * r01(i, k, 5);
      c.g.add(P_SPHERE, Xf::T(p.x, 0.12f + (lat > 5.f ? 0.1f : 0.f), p.z) * Xf::RY(r01(i, k, 6) * 6.28f) * Xf::S(sz * 1.2f, 0.02f, sz), col, Mode::Lit);
    }
  }
  // power lines: the wires between lamp posts sag, with the odd bird on them
  // (lamps are generated in left/right pairs along the road, so each side keeps its own previous post: the wires run
  //  along the kerb on each side and never cut across the street in front of the cameras)
  const Prop* prevSide[2] = {nullptr, nullptr};
  int lampN = 0;
  for (const Prop& p : w.props) {
    if (p.kind != PropKind::Lamp) continue;
    const Prop*& prev = prevSide[(lampN++) & 1];
    if (p.gone) { prev = nullptr; continue; }   // pulled out: no post, no wire
    if (distXZ(p.pos, c.cam) > 110.f) { prev = nullptr; continue; }
    // spans right next to the camera are skipped: a wire a metre from the lens reads as a giant stick across the picture
    bool nearCam = prev && (distXZ(prev->pos, c.cam) < 13.f || distXZ(p.pos, c.cam) < 13.f || distXZ((prev->pos + p.pos) * 0.5f, c.cam) < 13.f);
    if (prev && !nearCam && distXZ(prev->pos, p.pos) < 36.f && std::fabs(prev->pos.x - p.pos.x) + std::fabs(prev->pos.z - p.pos.z) > 1.f) {
      for (int wire = 0; wire < 2; wire++) {
        V3 a = prev->pos + V3{0, 4.5f - wire * 0.4f, 0}, b = p.pos + V3{0, 4.5f - wire * 0.4f, 0};
        float off = (wire ? -0.5f : 0.5f);
        a.x += off * 0.f; b.x += off * 0.f;
        V3 prevP = a;
        for (int k = 1; k <= 6; k++) {
          float f = k / 6.f;
          V3 q = V3{lerpf(a.x, b.x, f), lerpf(a.y, b.y, f) - std::sin(f * PI_F) * 0.9f, lerpf(a.z, b.z, f)};
          c.g.add(P_CYL, between(prevP, q, 0.035f), C(26, 26, 32), Mode::Lit);
          prevP = q;
        }
        if (wire == 0 && r01((int)p.pos.x, (int)p.pos.z) > 0.55f) {
          V3 q = V3{lerpf(a.x, b.x, 0.5f), lerpf(a.y, b.y, 0.5f) - 0.9f + 0.18f, lerpf(a.z, b.z, 0.5f)};
          Color bc = r01((int)p.pos.z, 4) > 0.5f ? C(60, 70, 120) : C(50, 50, 60);
          c.g.add(P_SPHERE, Xf::T(q) * Xf::S(0.28f, 0.26f, 0.34f), bc, Mode::Soft);
          c.g.add(P_SPHERE, Xf::T(q + V3{0.08f, 0.18f, 0.12f}) * Xf::S(0.17f), bc, Mode::Soft);
          drawEyes(c.g, Xf::T(q + V3{0.1f, 0.22f, 0.2f}), 0.06f, 0.07f, V2{0, 0}, V2{0, 0}, 0.f);
        }
      }
    }
    prev = &p;
  }
}

}  // namespace cc
