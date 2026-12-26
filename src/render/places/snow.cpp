// Snow place (Frostbite Village): chalets, snowy pines, snowmen, skis and sleds, ice on the road, the frozen pond and its
// skater, snow banks, falling snow, the ski lift on the mountain, snow sliding off the roofs, the runaway snowball.
// See render/place_props.hpp for the hooks.
#include "render/place_props.hpp"

namespace cc {

namespace {

Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
float r01(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return (hs(a * 2654435761u ^ hs(b + 0x9e3779b9u ^ hs(c * 40503u + 7u))) & 0xffffff) / 16777216.f; }

const Color kSnow = C(244, 248, 255), kSnowSh = C(214, 226, 246), kIcicle = C(206, 236, 252), kGlow = C(255, 198, 112);
const Color kStone = C(150, 146, 152), kStone2 = C(126, 122, 130), kCoal = C(40, 36, 44), kCarrot = C(255, 130, 40);
const Color kBulbs[5] = {C(255, 70, 70), C(255, 210, 60), C(80, 220, 110), C(80, 160, 255), C(255, 120, 220)};

bool eaveFront(const Lot& l) { const int s = l.style % 5; return s == 0 || s == 3 || s == 4; }

// icicles hanging along local x from x0 to x1 under the edge at (y, z)
bool g_near = true;   // level of detail for the building being drawn (set per chalet)

void icicles(M& m, float x0, float x1, float y, float z, int seed, float maxLen) {
  int n = std::max(2, (int)((x1 - x0) / (g_near ? 0.42f : 0.9f)));
  for (int i = 0; i < n; i++) {
    float u = (i + 0.5f) / n, x = lerpf(x0, x1, u) + (r01(seed, i, 1) - 0.5f) * 0.2f;
    float L = maxLen * (0.25f + 0.75f * r01(seed, i, 2)) * (i % 3 == 1 ? 0.5f : 1.f);
    m.mat = MAT_GLASS; m.cone(x, y - L * 0.5f + 0.04f, z, 0.13f, L, 0.13f, kIcicle, PI_F); m.mat = 0;
  }
}

// a pillowy snow lip along local x at (y, z), with lumps drooping over the edge
void snowLip(M& m, float x0, float x1, float y, float z, float t, int seed) {
  m.cyl((x0 + x1) * 0.5f, y, z, t * 1.5f, x1 - x0, t * 1.5f, kSnow, 0, PI_F * 0.5f);
  int n = g_near ? std::max(2, (int)((x1 - x0) / 1.3f)) : 0;
  for (int i = 0; i < n; i++) { float x = lerpf(x0, x1, (i + 0.5f) / n) + (r01(seed, i, 7) - 0.5f) * 0.4f; m.sph(x, y - t * 0.35f, z + 0.05f, 0.9f + 0.5f * r01(seed, i, 8), t * 1.6f, t * 1.7f, kSnow); }
}

// Steep roof with real thickness and a thick snow blanket. Frame: ridge along local x, slopes toward +-z.
// snowFront/snowBack: snow thickness on each side (0 = bare); slide: how far the front blanket has crept over the eave.
void snowRoof(M& m, float W, float D, float y0, float rh, Color roof, Color gableC, int gableMat, Color trim, float overD, float overW,
              float snowFront, float snowBack, float slide, int seed, bool iceFront, bool iceBack) {
  float half = D * 0.5f + overD;
  float slope = std::sqrt(half * half + rh * rh);
  float ang = std::atan2(rh, half);
  m.mat = gableMat;
  m.prism(0, y0 + rh * 0.5f - 0.02f, 0, D, rh, W - 0.02f, gableC, PI_F * 0.5f);
  m.mat = 0;
  float len = W + overW * 2.f;
  for (int s = -1; s <= 1; s += 2) {
    float cs = std::cos(ang), sn = std::sin(ang);
    float py = y0 + rh * 0.5f + 0.09f, pz = s * half * 0.5f;
    m.rboxm(MAT_ROOF, 0, py, pz, len, 0.2f, slope, 0.06f, roof, 0, s * ang, 0.f);
    // fascia board along the eave
    m.rboxm(MAT_WOOD, 0, y0 + 0.02f, s * (half + 0.04f), len, 0.26f, 0.1f, 0.03f, trim);
    float st = s > 0 ? snowFront : snowBack;
    if (st > 0.02f) {
      float sl = s > 0 ? slide : 0.f;
      V3 n{0, cs, s * sn}, d{0, -sn, s * cs};   // slab normal and the way down the slope
      float o = 0.1f + st * 0.5f;
      m.rbox(0, py + n.y * o + d.y * sl, pz + n.z * o + d.z * sl, len - 0.12f, st, slope - 0.05f, st * 0.48f, kSnow, 0, s * ang, 0.f);
      float ey = y0 + 0.1f + st * 0.55f + d.y * sl, ez = s * (half + 0.02f) + d.z * sl;
      snowLip(m, -len * 0.5f + 0.15f, len * 0.5f - 0.15f, ey, ez, st * 0.55f, seed + s * 7);
    }
    if ((s > 0 && iceFront) || (s < 0 && iceBack)) icicles(m, -len * 0.5f + 0.25f, len * 0.5f - 0.25f, y0 - 0.1f, s * (half - 0.02f), seed + s, 0.85f);
  }
  float rt = std::max(snowFront, snowBack);
  if (rt > 0.02f) m.cyl(0, y0 + rh + 0.12f + rt * 0.35f, 0, rt * 1.6f, len - 0.2f, rt * 1.4f, kSnow, 0, PI_F * 0.5f);   // snowy ridge
  else m.rboxm(MAT_ROOF, 0, y0 + rh + 0.12f, 0, len, 0.18f, 0.34f, 0.06f, mulc(roof, 0.85f));
}

// carved shutter with a heart cut out
void shutter(M& m, float x, float y, float z, float w, float h, Color col) {
  m.rboxm(MAT_WOOD, x, y, z, w, h, 0.08f, 0.03f, col);
  if (g_near) for (int i = -1; i <= 1; i += 2) m.rbox(x, y + i * h * 0.36f, z + 0.045f, w * 0.86f, 0.06f, 0.03f, 0.01f, mulc(col, 0.8f));
  Color hole = C(50, 34, 30);
  m.sph(x - 0.055f, y + 0.08f, z + 0.045f, 0.12f, 0.12f, 0.03f, hole);
  m.sph(x + 0.055f, y + 0.08f, z + 0.045f, 0.12f, 0.12f, 0.03f, hole);
  m.box(x, y + 0.02f, z + 0.045f, 0.12f, 0.12f, 0.03f, hole, 0, 0, PI_F * 0.25f);
}

void flowerBox(M& m, float x, float y, float z, float w, int seed) {
  m.rboxm(MAT_WOOD, x, y, z, w, 0.28f, 0.32f, 0.05f, C(132, 84, 52));
  m.rbox(x, y + 0.2f, z, w + 0.06f, 0.14f, 0.36f, 0.07f, kSnow);
  for (int i = 0; i < 3; i++) { float fx = x - w * 0.3f + i * w * 0.3f; m.sph(fx, y + 0.3f, z + 0.12f, 0.15f, (seed + i) % 2 ? C(230, 40, 60) : C(250, 80, 110)); m.sph(fx + 0.1f, y + 0.24f, z + 0.15f, 0.12f, 0.08f, 0.08f, C(50, 120, 60)); }
}

void chaletWindow(DrawCtx& c, M& m, float x, float y, float z, float w, float h, const Lot& l, bool lit, int seed, bool shutters, bool box, bool peek) {
  Color trim = l.trim;
  m.rboxm(MAT_WOOD, x, y, z, w + 0.32f, h + 0.32f, 0.12f, 0.05f, trim);
  if (lit) m.rboxm(MAT_EMIT, x, y, z + 0.05f, w, h, 0.05f, 0.03f, seed % 4 == 0 ? C(255, 176, 96) : kGlow);
  else m.rboxm(MAT_GLASS, x, y, z + 0.05f, w, h, 0.05f, 0.03f, C(120, 150, 205));
  // lace curtains tied back
  Color cc = seed % 3 == 0 ? C(236, 70, 76) : (seed % 3 == 1 ? C(250, 246, 236) : C(90, 150, 110));
  if (g_near) m.rbox(x - w * 0.36f, y + 0.02f, z + 0.08f, w * 0.26f, h * 0.95f, 0.05f, 0.03f, cc);
  if (g_near) m.rbox(x + w * 0.36f, y + 0.02f, z + 0.08f, w * 0.26f, h * 0.95f, 0.05f, 0.03f, cc);
  if (peek && !c.nobody) {
    float t = c.time + seed;
    float lx = std::sin(t * 0.8f) * 0.8f;
    drawEyes(m.g, m.base * Xf::T(x, y - h * 0.06f, z + 0.1f), 0.19f, 0.21f, V2{lx, std::sin(t * 1.1f) * 0.2f}, V2{lx, std::sin(t * 1.1f) * 0.2f}, std::fmod(t, 4.f) > 3.85f ? 1.f : 0.f);
  }
  m.rbox(x, y, z + 0.1f, 0.06f, h, 0.05f, 0.02f, trim);
  m.rbox(x, y + h * 0.1f, z + 0.1f, w, 0.06f, 0.05f, 0.02f, trim);
  // sill with a ridge of snow on it
  m.rboxm(MAT_WOOD, x, y - h * 0.5f - 0.12f, z + 0.22f, w + 0.5f, 0.12f, 0.38f, 0.05f, mulc(trim, 0.9f));
  m.rbox(x, y - h * 0.5f - 0.02f, z + 0.24f, w + 0.4f, 0.12f, 0.32f, 0.06f, kSnow);
  if (shutters) for (int s = -1; s <= 1; s += 2) shutter(m, x + s * (w * 0.5f + 0.38f), y, z + 0.06f, 0.42f, h + 0.18f, l.door);
  if (box && g_near) flowerBox(m, x, y - h * 0.5f - 0.42f, z + 0.32f, w + 0.1f, seed);
  if (lit) drawBillboard(c, m.base.apply(V3{x, y, z + 0.5f}), 1.6f + w * 0.6f, C(255, 190, 110), Mode::Add, 0.22f);
}

// carved balcony along local x at floor height y, jutting from z0 to z0 + d
void balcony(DrawCtx& c, M& m, float y, float z0, float wdt, float d, const Lot& l, int seed) {
  Color wood = mixcol(l.wall, C(120, 80, 50), 0.4f), trim = l.trim;
  m.rboxm(MAT_WOOD, 0, y, z0 + d * 0.5f, wdt, 0.16f, d, 0.04f, wood);
  for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_WOOD, s * (wdt * 0.5f - 0.3f), y - 0.4f, z0 + d * 0.35f, 0.16f, 0.16f, d * 0.9f, 0.04f, wood, 0, 0.6f);   // brackets
  float zr = z0 + d - 0.06f;
  int n = (int)(wdt / (g_near ? 0.3f : 0.6f));
  for (int i = 0; i <= n; i++) {
    float x = -wdt * 0.5f + i * (wdt / n);
    m.rboxm(MAT_WOOD, x, y + 0.5f, zr, 0.2f, 0.82f, 0.05f, 0.03f, trim);
    if (i % 2 == 1 && g_near) { Color hole = C(46, 34, 34); m.sph(x - 0.035f, y + 0.6f, zr + 0.03f, 0.08f, 0.08f, 0.02f, hole); m.sph(x + 0.035f, y + 0.6f, zr + 0.03f, 0.08f, 0.08f, 0.02f, hole); m.box(x, y + 0.56f, zr + 0.03f, 0.08f, 0.08f, 0.02f, hole, 0, 0, PI_F * 0.25f); }
  }
  for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_WOOD, s * wdt * 0.5f, y + 0.5f, z0 + d * 0.5f, 0.08f, 0.82f, d, 0.03f, trim);
  m.rboxm(MAT_WOOD, 0, y + 0.95f, zr, wdt + 0.12f, 0.12f, 0.14f, 0.04f, trim);
  m.rbox(0, y + 1.06f, zr, wdt + 0.1f, 0.12f, 0.2f, 0.06f, kSnow);                 // snow along the rail
  m.rbox(0, y + 0.13f, z0 + d * 0.55f, wdt - 0.3f, 0.1f, d * 0.7f, 0.05f, kSnowSh);   // and on the floor
  flowerBox(m, -wdt * 0.28f, y + 1.18f, zr, 0.9f, seed);
  flowerBox(m, wdt * 0.28f, y + 1.18f, zr, 0.9f, seed + 1);
  // fairy lights along the rail
  int nb = (int)(wdt / (g_near ? 0.45f : 0.9f));
  for (int i = 0; i < nb; i++) {
    float x = -wdt * 0.5f + (i + 0.5f) * wdt / nb, sag = std::sin((i + 0.5f) / nb * PI_F * 3.f);
    bool on = std::sin(c.time * 2.3f + i * 1.7f + seed) > -0.6f;
    Color b = kBulbs[(i + seed) % 5];
    if (on) m.rboxm(MAT_EMIT, x, y + 0.86f - std::fabs(sag) * 0.08f, zr + 0.1f, 0.09f, 0.12f, 0.09f, 0.04f, b);
    else m.sph(x, y + 0.86f - std::fabs(sag) * 0.08f, zr + 0.1f, 0.08f, mulc(b, 0.45f));
  }
}

// a row of fairy lights from a to b (local), sagging between pins
void fairyLights(DrawCtx& c, M& m, V3 a, V3 b, int n, int seed) {
  if (!g_near) n = std::max(3, n / 2);
  V3 prev = a;
  for (int i = 1; i <= n; i++) {
    float u = (float)i / n;
    V3 p{lerpf(a.x, b.x, u), lerpf(a.y, b.y, u) - std::sin(std::fmod(u * 4.f, 1.f) * PI_F) * 0.16f, lerpf(a.z, b.z, u)};
    if (g_near) c.g.add(P_CYL, m.base * between(prev, p, 0.025f), C(30, 50, 30), Mode::Lit);
    prev = p;
    Color col = kBulbs[(i + seed) % 5];
    bool on = std::sin(c.time * 1.9f + i * 2.1f + seed) > -0.5f;
    if (on) m.rboxm(MAT_EMIT, p.x, p.y - 0.07f, p.z, 0.1f, 0.14f, 0.1f, 0.045f, col);
    else m.sph(p.x, p.y - 0.07f, p.z, 0.09f, mulc(col, 0.45f));
    if (on && i % 3 == 0) drawBillboard(c, m.base.apply(V3{p.x, p.y - 0.07f, p.z}), 0.7f, col, Mode::Add, 0.35f);
  }
}

void woodpile(M& m, float x, float z, float yaw, int seed) {
  M w{m.g, m.base * Xf::T(x, 0, z) * Xf::RY(yaw), 0, Mode::Toon};
  w.rboxm(MAT_WOOD, 0, 0.08f, 0, 0.9f, 0.16f, 2.0f, 0.03f, C(96, 70, 50));
  for (int row = 0; row < 3; row++) for (int k = 0; k < 5 - (row == 2 ? 1 : 0); k++) {
    float zz = -0.8f + k * 0.4f + (row % 2) * 0.2f, yy = 0.36f + row * 0.34f;
    Color lc = r01(seed, row, k) > 0.5f ? C(176, 126, 80) : C(150, 104, 66);
    w.mat = MAT_WOOD; w.cyl(0, yy, zz, 0.36f, 0.85f, 0.36f, lc, 0, PI_F * 0.5f); w.mat = 0;
    if (g_near) w.cyl(0.43f, yy, zz, 0.27f, 0.02f, 0.27f, C(230, 196, 140), 0, PI_F * 0.5f);   // the cut end
  }
  w.rboxm(MAT_ROOF, 0, 1.5f, 0, 1.2f, 0.12f, 2.3f, 0.04f, C(90, 70, 60), 0, 0, -0.15f);
  w.rbox(0.02f, 1.64f, 0, 1.1f, 0.2f, 2.2f, 0.1f, kSnow, 0, 0, -0.15f);
}

void smoke(DrawCtx& c, V3 top, int idx) {
  for (int k = 0; k < 3; k++) {
    float sm = std::fmod(c.time * 0.32f + idx * 0.37f + k / 3.f, 1.f);
    V3 p = top + V3{sm * 1.6f + std::sin(sm * 6.f + idx) * 0.3f, 0.4f + sm * 3.4f, sm * 0.6f};
    drawBillboard(c, p, 0.6f + sm * 1.4f, C(226, 228, 238), Mode::Alpha, 0.55f * (1.f - sm));
  }
}

// a snowman: three balls, coal buttons, a carrot, googly eyes and whatever he is wearing today
void snowman(DrawCtx& c, M& m, float s, int v, Color acc, int seed, bool proud) {
  float b0 = 1.05f * s, b1 = 0.78f * s, b2 = 0.58f * s;
  float y0 = b0 * 0.42f, y1 = b0 * 0.8f + b1 * 0.38f, y2 = y1 + b1 * 0.42f + b2 * 0.4f;
  if (proud) { b1 *= 1.12f; }
  m.sph(0, y0, 0, b0, b0 * 0.92f, b0, kSnow);
  m.sph(0, y1, 0.02f, b1, b1 * 0.94f, b1 * (proud ? 1.08f : 1.f), kSnow);
  float lean = v == 3 ? 0.12f : 0.f;
  m.sph(lean, y2, 0.02f, b2, b2 * 0.95f, b2, kSnow);
  m.sph(0, 0.06f * s, 0, b0 * 1.25f, 0.16f * s, b0 * 1.25f, kSnowSh);   // snow around the feet
  for (int i = 0; i < 3; i++) m.sph(0, y1 - b1 * 0.25f + i * b1 * 0.22f - (i == 0 ? b1 * 0.02f : 0.f), b1 * 0.48f + (proud ? 0.04f : 0.f), 0.09f * s, kCoal);
  // face
  m.mat = 0; m.cone(lean, y2 - b2 * 0.02f, b2 * 0.5f + 0.12f * s, 0.1f * s, 0.34f * s, 0.1f * s, kCarrot, PI_F * 0.5f + (v == 3 ? 0.4f : 0.f));
  m.eyes(lean, y2 + b2 * 0.16f, b2 * 0.43f, 0.07f * s, 0.075f * s, std::sin(c.time * 0.6f + seed) * 0.5f, 0.1f);
  for (int i = 0; i < 5; i++) { float a = (i - 2) * 0.32f; m.sph(lean + std::sin(a) * b2 * 0.28f, y2 - b2 * 0.2f - std::cos(a) * b2 * 0.05f + (proud ? 0.f : 0.f), b2 * 0.44f, 0.05f * s, kCoal); }
  // stick arms (waving a little)
  float wave = std::sin(c.time * 2.2f + seed) * 0.18f;
  for (int sd = -1; sd <= 1; sd += 2) {
    float ang = sd * (proud ? 0.4f : 1.0f) + (sd > 0 ? wave : 0.f);
    V3 a{sd * b1 * 0.42f, y1 + b1 * 0.1f, 0}, b{sd * (b1 * 0.42f + 0.7f * s * std::sin(std::fabs(ang) + 0.6f)), y1 + b1 * 0.1f + 0.55f * s * std::cos(std::fabs(ang) + 0.6f) * (proud ? -0.4f : 1.f), proud ? 0.25f * s : 0.f};
    c.g.add(P_CYL, m.base * between(a, b, 0.07f * s), C(100, 70, 46), Mode::Toon, exOf(0, MAT_WOOD));
    V3 tw{b.x + sd * 0.14f * s, b.y + 0.14f * s, b.z};
    c.g.add(P_CYL, m.base * between(V3{lerpf(a.x, b.x, 0.7f), lerpf(a.y, b.y, 0.7f), lerpf(a.z, b.z, 0.7f)}, tw, 0.04f * s), C(100, 70, 46), Mode::Toon, exOf(0, MAT_WOOD));
    if (!proud) m.sph(b.x, b.y, b.z, 0.17f * s, acc);   // mittens
  }
  // scarf
  Color scarf = acc;
  m.tor(0, y1 + b1 * 0.42f, 0.02f, b1 * 0.86f, b1 * 0.5f, b1 * 0.86f, scarf);
  m.rbox(b1 * 0.2f, y1 + b1 * 0.1f, b1 * 0.42f, 0.18f * s, 0.5f * s, 0.06f * s, 0.03f, mulc(scarf, 0.85f), 0, 0.2f, 0.15f);
  float top = y2 + b2 * 0.42f;
  switch (v % 6) {
    case 0: case 4:   // top hat
      m.cyl(lean, top + 0.02f * s, 0, b2 * 1.05f, 0.05f * s, b2 * 1.05f, C(34, 32, 40));
      m.cyl(lean, top + 0.24f * s, 0, b2 * 0.66f, 0.44f * s, b2 * 0.66f, C(34, 32, 40));
      m.cyl(lean, top + 0.1f * s, 0, b2 * 0.68f, 0.08f * s, b2 * 0.68f, acc);
      break;
    case 1:   // a bucket, and a broom
      m.cyl(lean, top + 0.12f * s, 0, b2 * 0.72f, 0.3f * s, b2 * 0.72f, C(170, 176, 190), 0, 0.15f);
      c.g.add(P_CYL, m.base * between(V3{b1 * 0.5f, 0.1f, 0.3f * s}, V3{b1 * 0.6f, y1 + 0.9f * s, 0.32f * s}, 0.06f * s), C(150, 110, 66), Mode::Toon, exOf(0, MAT_WOOD));
      m.cone(b1 * 0.5f, 0.25f * s, 0.3f * s, 0.34f * s, 0.5f * s, 0.2f * s, C(214, 180, 90));
      break;
    case 2:   // bobble hat
      m.dome(lean, top - 0.02f * s, 0, b2 * 0.92f, b2 * 0.7f, b2 * 0.92f, acc);
      m.cyl(lean, top + 0.0f, 0, b2 * 0.94f, 0.08f * s, b2 * 0.94f, C(250, 250, 250));
      m.sph(lean, top + b2 * 0.36f, 0, 0.2f * s, C(250, 250, 250));
      break;
    case 3:   // sunglasses, very cool, slightly melting
      m.rbox(lean, y2 + b2 * 0.16f, b2 * 0.47f, b2 * 0.8f, 0.12f * s, 0.05f, 0.03f, C(20, 20, 26));
      m.cone(lean, top + 0.1f * s, 0, b2 * 0.9f, 0.4f * s, b2 * 0.9f, acc);
      break;
    default:   // earmuffs
      m.tor(lean, top - 0.06f * s, 0, b2 * 0.9f, b2 * 0.9f, 0.12f * s, C(240, 240, 245), PI_F * 0.5f, 0);
      for (int sd = -1; sd <= 1; sd += 2) m.sph(lean + sd * b2 * 0.47f, y2 + 0.02f, 0, 0.2f * s, acc);
      break;
  }
  if (proud) {   // first prize rosette
    m.cyl(-b1 * 0.25f, y1 + b1 * 0.18f, b1 * 0.5f, 0.3f * s, 0.04f * s, 0.3f * s, C(60, 110, 230), PI_F * 0.5f, 0);
    m.cyl(-b1 * 0.25f, y1 + b1 * 0.18f, b1 * 0.52f, 0.17f * s, 0.04f * s, 0.17f * s, C(255, 215, 60), PI_F * 0.5f, 0);
    m.rbox(-b1 * 0.3f, y1 - b1 * 0.08f, b1 * 0.5f, 0.08f * s, 0.26f * s, 0.02f, 0.01f, C(60, 110, 230), 0, 0, 0.2f);
    m.rbox(-b1 * 0.2f, y1 - b1 * 0.08f, b1 * 0.5f, 0.08f * s, 0.26f * s, 0.02f, 0.01f, C(60, 110, 230), 0, 0, -0.2f);
  }
}

void sled(M& m, Color col, float s) {
  Color wood = C(196, 140, 86);
  for (int sd = -1; sd <= 1; sd += 2) {   // runners curling up at the front
    m.rboxm(MAT_METAL, sd * 0.32f * s, 0.05f * s, -0.1f * s, 0.06f * s, 0.06f * s, 1.3f * s, 0.02f, C(70, 70, 80));
    m.mat = MAT_METAL; m.tor(sd * 0.32f * s, 0.2f * s, 0.55f * s, 0.36f * s, 0.36f * s, 0.36f * s, C(70, 70, 80), 0, PI_F * 0.5f); m.mat = 0;
    for (int k = 0; k < 3; k++) m.rboxm(MAT_WOOD, sd * 0.32f * s, 0.17f * s, (-0.55f + k * 0.45f) * s, 0.06f * s, 0.24f * s, 0.07f * s, 0.02f, wood);
  }
  for (int k = 0; k < 5; k++) m.rboxm(MAT_WOOD, 0, 0.31f * s, (-0.65f + k * 0.28f) * s, 0.86f * s, 0.05f * s, 0.2f * s, 0.02f, k % 2 ? col : mulc(col, 0.9f));
  m.rboxm(MAT_WOOD, 0, 0.36f * s, 0.62f * s, 0.8f * s, 0.12f * s, 0.08f * s, 0.03f, mulc(col, 0.8f));
  m.tor(0, 0.4f * s, 0.75f * s, 0.6f * s, 0.6f * s, 0.3f * s, C(220, 200, 150), 0.f, 0.f);   // the pull rope
}

// glossy blue ice on the ground (a blob made of discs at the surface height under each)
float groundY(const World& w, V3 p) {
  float s = w.route.project(p);
  float lat = std::fabs(w.route.latOf(p, s));
  if (lat < 4.6f) return 0.f;
  if (lat < 7.25f) return 0.1f;
  return 0.f;
}

struct IceCache { const World* w = nullptr; size_t n = 0; float len = 0; std::vector<float> y; };   // [patch * 7 + k]
IceCache& iceCache(const World& w) {
  static IceCache ic;
  if (ic.w != &w || ic.n != w.patches.size() || ic.len != w.route.length) {
    ic.w = &w; ic.n = w.patches.size(); ic.len = w.route.length; ic.y.assign(ic.n * 7, 0.f);
    for (size_t i = 0; i < ic.n; i++) {
      const Patch& q = w.patches[i];
      for (int k = 0; k < 7; k++) {
        float a = k * 1.047f + q.yaw, rr = k == 0 ? 0.f : q.r * 0.48f;
        ic.y[i * 7 + k] = q.r >= 5.f ? 0.f : groundY(w, q.c + V3{std::cos(a) * rr, 0, std::sin(a) * rr});
      }
    }
  }
  return ic;
}

void drawIce(DrawCtx& c, const World& w, size_t i, float yk[7]) {
  const Patch& q = w.patches[i];
  bool pond = q.r >= 5.f;
  Color iceC = pond ? C(150, 205, 240) : C(184, 226, 250), rim = C(236, 244, 255);
  for (int k = 0; k < 7; k++) {
    float a = k * 1.047f + q.yaw, rr = k == 0 ? 0.f : q.r * 0.48f, sz = k == 0 ? q.r * 1.25f : q.r * (0.95f + 0.25f * r01((uint32_t)i, k, 3));
    V3 p = q.c + V3{std::cos(a) * rr, 0, std::sin(a) * rr};
    float y = yk[k];
    c.g.add(P_DISC, Xf::T(p.x, y + 0.028f, p.z) * Xf::RY(a) * Xf::S(sz + 0.35f, 1, (sz + 0.35f) * 0.9f), rim, Mode::Lit);
  }
  for (int k = 0; k < 7; k++) {
    float a = k * 1.047f + q.yaw, rr = k == 0 ? 0.f : q.r * 0.48f, sz = k == 0 ? q.r * 1.25f : q.r * (0.95f + 0.25f * r01((uint32_t)i, k, 3));
    V3 p = q.c + V3{std::cos(a) * rr, 0, std::sin(a) * rr};
    c.g.add(P_DISC, Xf::T(p.x, yk[k] + 0.036f, p.z) * Xf::RY(a) * Xf::S(sz, 1, sz * 0.9f), iceC, Mode::Lit, exOf(0, MAT_GLOSS));
  }
  float y = yk[0] + 0.044f;
  // white shine streaks and a few cracks
  Xf f = Xf::T(q.c.x, y, q.c.z) * Xf::RY(q.yaw);
  for (int k = 0; k < 3; k++) c.g.add(P_BOX, f * Xf::T(-q.r * 0.25f + k * 0.3f, 0, -q.r * 0.1f + k * 0.25f) * Xf::RY(0.7f) * Xf::S(0.12f, 0.01f, q.r * (0.9f - k * 0.2f)), C(250, 254, 255), Mode::Lit);
  for (int k = 0; k < 5; k++) {
    float a = r01((uint32_t)i, k, 11) * TAU_F, L = q.r * (0.3f + 0.4f * r01((uint32_t)i, k, 12));
    V3 o{std::cos(a) * q.r * 0.25f, 0, std::sin(a) * q.r * 0.25f};
    Xf cf = f * Xf::T(o.x, 0.002f, o.z) * Xf::RY(a);
    c.g.add(P_BOX, cf * Xf::T(L * 0.5f, 0, 0) * Xf::S(L, 0.01f, 0.035f), C(120, 170, 210), Mode::Lit);
    c.g.add(P_BOX, cf * Xf::T(L * 0.85f, 0, 0) * Xf::RY(0.6f) * Xf::T(L * 0.18f, 0, 0) * Xf::S(L * 0.36f, 0.01f, 0.03f), C(120, 170, 210), Mode::Lit);
  }
  // sparkles that come and go
  if (distXZ(q.c, c.cam) < 40.f) for (int k = 0; k < 4; k++) {
    float ph = c.time * 1.3f + r01((uint32_t)i, k, 21) * 7.f, tw = std::sin(ph);
    if (tw < 0.4f) continue;
    float a = r01((uint32_t)i, k, 22) * TAU_F, rr = q.r * 0.7f * r01((uint32_t)i, k, 23);
    drawBillboard(c, V3{q.c.x + std::cos(a) * rr, y + 0.12f, q.c.z + std::sin(a) * rr}, 0.35f * tw, C(255, 255, 255), Mode::Add, 0.9f, ph);
  }
}

// a little skater going round the frozen pond, arms out, scarf flying
void skater(DrawCtx& c, V3 ctr, float R, int seed) {
  float a = c.time * 0.55f + seed, rr = R * 0.6f;
  V3 p = ctr + V3{std::cos(a) * rr, 0.04f, std::sin(a) * rr};
  float yaw = -a + PI_F;   // tangent
  M m{c.g, Xf::T(p) * Xf::RY(yaw) * Xf::RZ(-0.18f), 0, Mode::Toon};
  Color coat = seed % 2 ? C(220, 60, 80) : C(60, 120, 220), hat = seed % 2 ? C(255, 220, 60) : C(240, 90, 160);
  c.g.add(P_DISC, Xf::T(p.x, 0.06f, p.z) * Xf::S(0.9f, 1, 0.9f), C(0, 0, 0), Mode::Shadow, 0.4f);
  float kick = std::sin(c.time * 3.f + seed);
  for (int sd = -1; sd <= 1; sd += 2) {
    float lift = sd * kick > 0 ? sd * kick * 0.25f : 0.f;
    m.rbox(sd * 0.12f, 0.35f + lift, -lift * 0.6f, 0.13f, 0.5f, 0.14f, 0.05f, C(60, 60, 90));
    m.rbox(sd * 0.12f, 0.1f + lift, 0.04f - lift * 0.6f, 0.14f, 0.16f, 0.32f, 0.05f, C(250, 250, 250));
    m.rboxm(MAT_METAL, sd * 0.12f, 0.02f + lift, 0.04f - lift * 0.6f, 0.03f, 0.04f, 0.42f, 0.01f, C(210, 215, 230));
  }
  m.sph(0, 0.85f, 0, 0.55f, 0.62f, 0.45f, coat);
  m.sph(0, 1.3f, 0.02f, 0.42f, C(250, 210, 180));
  m.eyes(0, 1.36f, 0.17f, 0.05f, 0.06f, 0.f, 0.f);
  m.sph(0, 1.26f, 0.2f, 0.07f, C(255, 140, 140));
  m.dome(0, 1.42f, 0, 0.44f, 0.34f, 0.44f, hat);
  m.sph(0, 1.62f, -0.02f, 0.14f, C(255, 255, 255));
  for (int sd = -1; sd <= 1; sd += 2) m.rbox(sd * 0.45f, 0.98f + std::sin(c.time * 2.f + sd) * 0.06f, 0, 0.6f, 0.11f, 0.12f, 0.05f, coat, 0, 0, sd * 0.25f);
  m.rbox(0, 1.1f, -0.3f, 0.14f, 0.06f, 0.6f, 0.03f, hat, 0, -0.3f + std::sin(c.time * 7.f) * 0.15f);   // scarf streaming behind
}

void snowCapBox(DrawCtx& c, const Xf& f, float y, float sx, float sz, float t) {
  c.g.add(c.g.rbox(0.45f, 0.45f, 0.45f), f * Xf::T(0, y + t * 0.4f, 0) * Xf::S(sx, t, sz), kSnow, Mode::Toon);
}

}  // namespace

// ============================================================================================ items
bool drawSnowItem(DrawCtx& c, M& m, const Item& it, int idx) {
  switch (it.id) {
    case ItemId::Snowman: {
      static const Color acc[6] = {C(220, 50, 60), C(60, 120, 220), C(60, 170, 90), C(250, 190, 40), C(170, 80, 200), C(255, 120, 60)};
      snowman(c, m, 1.05f, idx % 6 == 3 ? 0 : idx % 6, acc[(idx + it.tint) % 6], idx, true);
      return true; }
    case ItemId::Sled: {
      static const Color cols[4] = {C(210, 50, 50), C(60, 120, 210), C(60, 160, 90), C(230, 170, 50)};
      sled(m, cols[(idx + it.tint) % 4], 1.f);
      if (it.st == IState::Fly || it.st == IState::Held) m.eyes(0, 0.5f, 0.82f, 0.08f, 0.09f, 0.f, 0.3f);   // it rather enjoys the ride
      return true; }
    default: return false;
  }
}

// ============================================================================================ chalets
bool drawSnowBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) {
  (void)md;
  if (l.kind != LotKind::Chalet) return false;
  Gfx& g = c.g;
  Xf base = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
  M m{g, base, 0, Mode::Toon};
  const float hw = l.hw, hd = l.hd;
  const int style = l.style % 5;
  const bool eave = eaveFront(l);
  const Color wall = l.wall, door = l.door, trim = l.trim;
  g_near = distXZ(l.center, c.cam) < 42.f;
  const bool logs = style == 0 || style == 4 || (style == 2 && idx % 2 == 0);
  const int wallMat = MAT_WOOD;
  // snow on the roof: thinner (and growing back) where it slid off; the front blanket creeps forward while the roof creaks
  float snowT = 0.42f, slide = 0.f;
  float frontSnow = snowT;
  if (c.game) {
    const SnowSim& s = c.game->plc.snow;
    if (idx < (int)s.bare.size() && s.bare[idx] >= 0.f) frontSnow = 0.06f + 0.36f * sat(s.bare[idx] / 70.f);
    if (s.wLot == idx) { if (s.wT < 1.1f) slide = smooth(s.wT / 1.1f) * 0.55f + std::sin(c.time * 45.f) * 0.02f; else frontSnow = 0.05f; }
  }
  g.add(P_DISC, Xf::T(l.center.x, 0.03f, l.center.z) * Xf::RY(l.yaw) * Xf::S(hw * 2.5f, 1, hd * 2.8f), C(0, 0, 0), Mode::Shadow, 0.5f);
  // ---- stone plinth ----
  const float pY = 0.75f;
  m.rboxm(MAT_CONCRETE, 0, pY * 0.5f, 0, hw * 2.f + 0.3f, pY, hd * 2.f + 0.3f, 0.08f, kStone);
  for (int i = 0; i < (g_near ? 9 : 0); i++) {   // the odd bigger stone standing proud of the plinth
    float x = -hw + 0.4f + i * (hw * 2.f - 0.8f) / 8.f;
    if (std::fabs(x) < 1.0f) continue;
    m.rboxm(MAT_CONCRETE, x, 0.2f + 0.35f * r01(idx, i), hd + 0.16f, 0.55f + 0.3f * r01(idx, i, 2), 0.3f, 0.06f, 0.06f, i % 2 ? kStone2 : mulc(kStone, 1.05f));
  }
  // ---- walls ----
  float wT = l.hh;                       // top of the walls (eave height)
  if (style == 3) wT = l.hh + 2.0f;      // two storeys
  if (style == 1) wT = l.hh + 0.3f;
  if (style == 2) wT = 1.6f;             // A-frame: the roof comes almost to the ground
  float split = style == 1 || style == 3 ? 2.75f : 0.f;   // plaster ground floor below, wood above
  if (split > 0.f) {
    m.rboxm(MAT_STUCCO, 0, pY + (split - pY) * 0.5f, 0, hw * 2.f, split - pY, hd * 2.f, 0.08f, C(240, 232, 214));
    m.rboxm(wallMat, 0, split + (wT - split) * 0.5f, 0, hw * 2.f, wT - split, hd * 2.f, 0.08f, wall);
    m.rboxm(MAT_WOOD, 0, split, 0, hw * 2.f + 0.12f, 0.16f, hd * 2.f + 0.12f, 0.04f, mulc(wall, 0.8f));
    for (int i = 0; i < (g_near ? 2 * (int)hw : 0); i++) { float x = -hw + 0.5f + i; m.rbox(x, split + (wT - split) * 0.5f, hd + 0.02f, 0.04f, wT - split - 0.1f, 0.03f, 0.01f, mulc(wall, 0.82f)); }   // board joints
  } else {
    m.rboxm(wallMat, 0, pY + (wT - pY) * 0.5f, 0, hw * 2.f, wT - pY, hd * 2.f, 0.08f, wall);
  }
  if (logs) {   // round logs with ends crossing at the corners
    int row = 0;
    for (float y = pY + 0.2f; y < wT - 0.12f; y += 0.34f, row++) {
      Color lc = mulc(wall, row % 2 ? 0.92f : 1.04f);
      m.mat = MAT_WOOD;
      m.cyl(0, y, hd + 0.02f, 0.36f, hw * 2.f + 0.5f, 0.36f, lc, 0, PI_F * 0.5f);
      for (int s = -1; s <= 1; s += 2) m.cyl(s * (hw + 0.02f), y + 0.17f, 0, 0.36f, hd * 2.f + 0.5f, 0.36f, lc, PI_F * 0.5f, 0);
      m.mat = 0;
      if (g_near) for (int s = -1; s <= 1; s += 2) m.cyl(s * (hw + 0.25f), y, hd + 0.02f, 0.3f, 0.02f, 0.3f, C(222, 186, 132), 0, PI_F * 0.5f);   // cut ends
    }
  } else {
    for (int sx = -1; sx <= 1; sx += 2) m.rboxm(MAT_WOOD, sx * hw, pY + (wT - pY) * 0.5f, hd, 0.26f, wT - pY, 0.26f, 0.05f, mulc(wall, 0.75f));   // corner posts
  }
  // ---- roof ----
  float roofTop;
  if (eave) {
    float rh = style == 3 ? 3.0f : (style == 4 ? 2.7f : 2.9f);
    float overD = style == 0 ? 1.9f : 1.15f;
    snowRoof(m, hw * 2.f, hd * 2.f, wT, rh, l.roof, wall, wallMat, trim, overD, 0.7f, frontSnow, snowT, slide, idx * 13, frontSnow > 0.2f, false);
    roofTop = wT + rh;
    // gable ends: carved bargeboards on the sides, a heart vent
    for (int s = -1; s <= 1; s += 2) {
      M sm{g, base * Xf::T(s * (hw + 0.72f), 0, 0) * Xf::RY(s * PI_F * 0.5f), 0, Mode::Toon};
      float half = hd + overD, ang = std::atan2(rh, half), sl = std::sqrt(half * half + rh * rh);
      for (int k = -1; k <= 1; k += 2) sm.rboxm(MAT_WOOD, k * half * 0.5f, wT + rh * 0.5f - 0.05f, 0.02f, sl, 0.3f, 0.1f, 0.04f, trim, 0, 0, -k * ang);
      shutter(sm, 0, wT + rh * 0.42f, -0.7f, 0.5f, 0.6f, mulc(wall, 0.7f));
    }
    if (style == 0) {   // porch posts under the long front eave, a lantern on each
      for (int s = -1; s <= 1; s += 2) {
        m.mat = MAT_WOOD; m.cyl(s * (hw - 0.4f), (pY + wT) * 0.5f - 0.1f, hd + 1.55f, 0.3f, wT - 0.2f, 0.3f, mulc(wall, 0.9f)); m.mat = 0;
        m.rbox(s * (hw - 0.4f), 0.35f, hd + 1.55f, 0.6f, 0.3f, 0.6f, 0.15f, kSnow);   // drift round the post
      }
      m.rboxm(MAT_WOOD, 0, pY - 0.08f, hd + 1.0f, hw * 2.f - 0.4f, 0.14f, 1.8f, 0.04f, mulc(wall, 0.75f));   // porch deck
      m.rbox(-hw * 0.4f, pY + 0.02f, hd + 1.4f, 2.2f, 0.12f, 0.9f, 0.06f, kSnowSh);
    }
    // fairy lights along the front eave
    {
      float half = hd + overD;
      fairyLights(c, m, V3{-hw - 0.5f, wT - 0.12f, half - 0.12f}, V3{hw + 0.5f, wT - 0.12f, half - 0.12f}, 16, idx);
    }
  } else {
    float rh = style == 2 ? l.hh + 2.9f : 3.5f;
    float overSide = style == 2 ? 0.55f : 0.85f, overFront = 1.05f;
    M rf{g, base * Xf::RY(PI_F * 0.5f), 0, Mode::Toon};
    snowRoof(rf, hd * 2.f, hw * 2.f, wT, rh, l.roof, wall, wallMat, trim, overSide, overFront, snowT, snowT, 0.f, idx * 13, true, true);
    roofTop = wT + rh;
    // carved bargeboards along the front gable, a finial on top, snow along the rakes
    float half = hw + overSide, ang = std::atan2(rh, half), sl = std::sqrt(half * half + rh * rh), zf = hd + overFront + 0.06f;
    for (int k = -1; k <= 1; k += 2) {
      m.rboxm(MAT_WOOD, k * half * 0.5f, wT + rh * 0.5f - 0.12f, zf, sl, 0.36f, 0.1f, 0.04f, trim, 0, 0, -k * ang);
      for (int j = 1; j < (g_near ? 6 : 0); j++) { float u = j / 6.f; m.sph(k * half * (1.f - u), wT + rh * u - 0.38f, zf, 0.16f, mulc(trim, 0.85f)); }   // scallops
    }
    m.rboxm(MAT_WOOD, 0, wT + rh + 0.4f, zf - 0.1f, 0.14f, 0.9f, 0.14f, 0.04f, trim);
    m.sph(0, wT + rh + 0.9f, zf - 0.1f, 0.24f, C(240, 200, 70));
    fairyLights(c, m, V3{-half + 0.3f, wT + 0.15f, zf + 0.08f}, V3{0, wT + rh - 0.2f, zf + 0.08f}, 9, idx);
    fairyLights(c, m, V3{0, wT + rh - 0.2f, zf + 0.08f}, V3{half - 0.3f, wT + 0.15f, zf + 0.08f}, 9, idx + 3);
    // gable face: vertical boards
    for (int i = -4; i <= (g_near ? 4 : -5); i++) { float x = i * hw * 0.2f, h = rh * (1.f - std::fabs(x) / (hw + 0.01f)) - 0.2f; if (h > 0.3f) m.rbox(x, wT + h * 0.5f, hd + 0.01f, 0.05f, h, 0.03f, 0.01f, mulc(wall, 0.8f)); }
  }
  // ---- chimney: stone, a snow cap, smoke ----
  {
    float chx = hw * 0.48f, chz = eave ? -hd * 0.22f : -hd * 0.2f;
    if (!eave) chx = hw * 0.4f;
    float chTop = roofTop + (eave ? 1.2f : 0.6f);
    float chBase = wT + 0.5f;
    m.rboxm(MAT_CONCRETE, chx, (chBase + chTop) * 0.5f, chz, 0.95f, chTop - chBase, 0.95f, 0.08f, kStone);
    for (int i = 0; i < 3; i++) m.rboxm(MAT_CONCRETE, chx, chTop - 0.5f - i * 0.7f, chz + 0.49f, 0.5f + 0.3f * r01(idx, i, 9), 0.28f, 0.04f, 0.03f, kStone2);
    m.rbox(chx, chTop + 0.1f, chz, 1.2f, 0.2f, 1.2f, 0.05f, C(96, 92, 98));
    m.rbox(chx, chTop + 0.3f, chz, 1.1f, 0.26f, 1.1f, 0.12f, kSnow);
    smoke(c, base.apply(V3{chx, chTop + 0.4f, chz}), idx);
  }
  // ---- the front: door, windows, balcony ----
  const float zf = hd + (logs ? 0.22f : 0.04f);   // window frames stand proud of the logs
  bool litA = (idx % 5) != 2, litB = (idx % 3) != 1;
  if (style == 2) {
    // A-frame: a tall glass triangle, glowing, with an entrance porch in front
    float gw = hw * 1.5f, gh = l.hh + 1.9f;
    m.mat = MAT_EMIT; m.prism(0, wT + gh * 0.5f - 0.1f, hd + 0.04f, gw, gh, 0.06f, litA ? kGlow : C(130, 160, 210)); m.mat = 0;
    for (int k = -1; k <= 1; k += 2) { float a = std::atan2(gh, gw * 0.5f), sl = std::sqrt(gw * gw * 0.25f + gh * gh); m.rboxm(MAT_WOOD, k * gw * 0.25f, wT + gh * 0.5f - 0.1f, hd + 0.1f, sl, 0.14f, 0.08f, 0.03f, trim, 0, 0, -k * a); }
    for (int i = -2; i <= 2; i++) { float x = i * gw * 0.18f, h = gh * (1.f - std::fabs(x) / (gw * 0.5f)); if (h > 0.2f) m.rbox(x, wT - 0.1f + h * 0.5f, hd + 0.1f, 0.07f, h, 0.06f, 0.02f, trim); }
    m.rbox(0, wT + gh * 0.33f, hd + 0.1f, gw * 0.66f, 0.07f, 0.06f, 0.02f, trim);
    if (litA) drawBillboard(c, base.apply(V3{0, wT + gh * 0.35f, hd + 0.6f}), 5.f, C(255, 190, 110), Mode::Add, 0.25f);
    // someone is having cocoa in there
    if (idx % 2 == 0 && !c.nobody) drawEyes(g, base * Xf::T(-gw * 0.15f, wT + 0.8f, hd + 0.12f), 0.22f, 0.24f, V2{std::sin(c.time * 0.7f) * 0.7f, 0}, V2{std::sin(c.time * 0.7f) * 0.7f, 0}, std::fmod(c.time + idx, 5.f) > 4.85f ? 1.f : 0.f);
    balcony(c, m, wT + gh * 0.33f + 0.1f - 1.f, hd + 0.1f, gw * 0.45f, 0.9f, l, idx);
    // porch
    m.rboxm(wallMat, 0, 1.3f, hd + 0.75f, 2.4f, 2.6f, 1.5f, 0.06f, mulc(wall, 0.95f));
    M pr{g, base * Xf::T(0, 2.6f, hd + 0.8f) * Xf::RY(PI_F * 0.5f), 0, Mode::Toon};
    snowRoof(pr, 1.6f, 2.4f, 0.f, 1.0f, l.roof, wall, wallMat, trim, 0.3f, 0.35f, 0.28f, 0.28f, 0.f, idx * 7, true, true);
  } else if (split > 0.f || style == 3) {
    // upper floor (wood) with a balcony, ground floor windows below
    float by = split + 0.08f;
    float uy = style == 3 ? by + 1.75f : by + 1.25f;
    for (int i = -1; i <= 1; i += 2) chaletWindow(c, m, i * hw * 0.52f, uy, zf, 1.1f, 1.1f, l, i > 0 ? litB : litA, idx + 3 + i, true, false, idx % 4 == 1 && i > 0);
    // balcony door
    m.rboxm(MAT_WOOD, 0, by + 1.1f, zf + 0.02f, 1.2f, 2.0f, 0.1f, 0.03f, trim);
    m.rboxm(MAT_EMIT, 0, by + 1.15f, zf + 0.06f, 0.9f, 1.75f, 0.04f, 0.02f, litA ? kGlow : C(130, 160, 210));
    m.rbox(0, by + 1.15f, zf + 0.09f, 0.05f, 1.75f, 0.03f, 0.01f, trim);
    balcony(c, m, by, hd, hw * 1.7f, 1.15f, l, idx);
    if (!eave) {   // a round window high in the gable with a heart under it
      float gy = wT + 1.4f;
      m.mat = MAT_WOOD; m.cyl(0, gy, hd + 0.04f, 0.95f, 0.12f, 0.95f, trim, PI_F * 0.5f, 0); m.mat = 0;
      m.mat = MAT_EMIT; m.cyl(0, gy, hd + 0.09f, 0.7f, 0.06f, 0.7f, litB ? kGlow : C(130, 160, 210), PI_F * 0.5f, 0); m.mat = 0;
      m.sph(-0.1f, gy - 0.9f, hd + 0.05f, 0.18f, 0.18f, 0.05f, door); m.sph(0.1f, gy - 0.9f, hd + 0.05f, 0.18f, 0.18f, 0.05f, door); m.box(0, gy - 0.98f, hd + 0.05f, 0.18f, 0.18f, 0.05f, door, 0, 0, PI_F * 0.25f);
    }
    for (int i = -1; i <= 1; i += 2) chaletWindow(c, m, i * hw * 0.55f, 1.75f, zf, 1.2f, 1.0f, l, i > 0 ? litA : litB, idx + i, true, true, false);
  } else {
    // one storey: two windows either side of the door
    for (int i = -1; i <= 1; i += 2) chaletWindow(c, m, i * hw * 0.56f, std::min(2.0f, wT - 0.9f), zf, 1.2f, 1.1f, l, i > 0 ? litA : litB, idx + i, true, true, idx % 4 == 1 && i < 0);
  }
  // ---- door (a wreath on it), lantern, steps ----
  if (style != 2) {
    float dz = logs ? hd + 0.22f : hd + 0.04f;
    m.rboxm(MAT_WOOD, 0, pY + 1.05f, dz, 1.4f, 2.3f, 0.14f, 0.05f, trim);
    m.rboxm(MAT_WOOD, 0, pY + 1.0f, dz + 0.06f, 1.1f, 2.1f, 0.1f, 0.04f, door);
    for (int i = -1; i <= 1; i++) m.rbox(i * 0.32f, pY + 1.0f, dz + 0.12f, 0.04f, 2.0f, 0.03f, 0.01f, mulc(door, 0.78f));
    m.sph(0.38f, pY + 0.95f, dz + 0.16f, 0.1f, C(240, 200, 70));
    // the wreath
    m.mat = MAT_LEAF; m.tor(0, pY + 1.45f, dz + 0.18f, 0.7f, 0.7f, 0.24f, C(40, 110, 60), PI_F * 0.5f, 0); m.mat = 0;
    for (int i = 0; i < 6; i++) { float a = i * 1.05f; m.sph(std::cos(a) * 0.28f, pY + 1.45f + std::sin(a) * 0.28f, dz + 0.24f, 0.08f, C(220, 30, 40)); }
    m.sph(-0.08f, pY + 1.2f, dz + 0.24f, 0.13f, 0.1f, 0.06f, C(220, 40, 50)); m.sph(0.08f, pY + 1.2f, dz + 0.24f, 0.13f, 0.1f, 0.06f, C(220, 40, 50));
    // little canopy over the door, heavy with snow and icicles
    if (style != 0 && split <= 0.f) {
      M cp{g, base * Xf::T(0, pY + 2.45f, dz + 0.55f), 0, Mode::Toon};
      snowRoof(cp, 1.9f, 1.0f, 0.f, 0.45f, l.roof, wall, wallMat, trim, 0.15f, 0.12f, 0.26f, 0.f, 0.f, idx * 5, true, false);
      for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_WOOD, s * 0.85f, pY + 2.2f, dz + 0.5f, 0.1f, 0.1f, 0.9f, 0.03f, trim, 0, -0.6f);
    }
    // a lantern by the door
    m.rbox(-1.05f, pY + 1.8f, dz + 0.2f, 0.1f, 0.1f, 0.3f, 0.02f, C(40, 38, 44));
    m.rbox(-1.05f, pY + 1.62f, dz + 0.36f, 0.26f, 0.36f, 0.26f, 0.06f, C(40, 38, 44));
    m.rboxm(MAT_EMIT, -1.05f, pY + 1.6f, dz + 0.36f, 0.18f, 0.26f, 0.18f, 0.05f, C(255, 214, 130));
    drawBillboard(c, base.apply(V3{-1.05f, pY + 1.6f, dz + 0.6f}), 1.6f, C(255, 200, 120), Mode::Add, 0.35f);
    // steps down from the plinth, snow on their edges
    for (int i = 0; i < 2; i++) {
      m.rboxm(MAT_CONCRETE, 0, pY - 0.2f - i * 0.28f, dz + 0.45f + i * 0.4f, 1.8f - i * 0.0f, 0.28f, 0.45f, 0.05f, kStone);
      for (int s = -1; s <= 1; s += 2) m.sph(s * 0.8f, pY - 0.04f - i * 0.28f, dz + 0.45f + i * 0.4f, 0.5f, 0.2f, 0.4f, kSnow);
    }
    m.rbox(0, 0.06f, dz + 1.3f, 1.2f, 0.04f, 0.7f, 0.02f, C(140, 60, 50));   // doormat
  } else {
    float dz = hd + 1.5f;
    m.rboxm(MAT_WOOD, 0, 1.05f, dz + 0.02f, 1.1f, 2.0f, 0.1f, 0.04f, door);
    m.mat = MAT_LEAF; m.tor(0, 1.5f, dz + 0.1f, 0.6f, 0.6f, 0.22f, C(40, 110, 60), PI_F * 0.5f, 0); m.mat = 0;
    m.sph(0, 1.27f, dz + 0.14f, 0.16f, 0.12f, 0.07f, C(220, 40, 50));
    m.sph(0.35f, 1.0f, dz + 0.1f, 0.09f, C(240, 200, 70));
  }
  // ---- style details ----
  if (style == 4) {
    // a woodshed lean-to on the side, and a cuckoo clock above the door that really cuckoos
    woodpile(m, hw + 0.75f, 0.f, 0.f, idx);
    float cy = pY + 2.75f, cz = hd + 0.34f;
    m.rboxm(MAT_WOOD, 0, cy, cz, 0.8f, 0.8f, 0.3f, 0.05f, C(110, 70, 44));
    m.rboxm(MAT_ROOF, -0.22f, cy + 0.52f, cz, 0.6f, 0.08f, 0.4f, 0.02f, C(90, 60, 40), 0, 0, 0.6f);
    m.rboxm(MAT_ROOF, 0.22f, cy + 0.52f, cz, 0.6f, 0.08f, 0.4f, 0.02f, C(90, 60, 40), 0, 0, -0.6f);
    m.rbox(0, cy + 0.68f, cz, 0.5f, 0.12f, 0.36f, 0.06f, kSnow);
    m.cyl(0, cy - 0.1f, cz + 0.16f, 0.46f, 0.04f, 0.46f, C(250, 244, 226), PI_F * 0.5f, 0);
    float hand = c.time * 0.5f;
    m.rbox(std::sin(hand) * 0.08f, cy - 0.1f + std::cos(hand) * 0.08f, cz + 0.2f, 0.03f, 0.18f, 0.02f, 0.01f, kCoal, 0, 0, -hand);
    float ck = std::fmod(c.time + idx * 1.3f, 7.f);
    float out = ck < 0.9f ? std::sin(ck / 0.9f * PI_F) : 0.f;
    m.rbox(0, cy + 0.22f, cz + 0.16f + out * 0.05f, 0.24f, 0.22f, 0.03f, 0.01f, C(60, 40, 30), 0, out * 1.5f);
    if (out > 0.05f) {
      m.sph(0, cy + 0.22f, cz + 0.1f + out * 0.4f, 0.22f, 0.2f, 0.26f, C(255, 210, 60));
      m.cone(0, cy + 0.22f, cz + 0.25f + out * 0.4f, 0.08f, 0.14f, 0.08f, C(255, 130, 40), PI_F * 0.5f);
      m.eyes(0, cy + 0.3f, cz + 0.2f + out * 0.4f, 0.04f, 0.05f, 0.f, 0.2f);
    }
  } else if (style == 0 || style == 3) {
    woodpile(m, -(hw + 0.75f), -hd * 0.1f, 0.f, idx + 5);
  }
  // snow drifted up against the front wall
  for (int i = 0; i < 5; i++) {
    float x = -hw + 0.5f + i * (hw * 2.f - 1.f) / 4.f;
    if (std::fabs(x) < 1.4f) continue;
    m.sph(x, 0.12f, hd + 0.45f, 1.6f + 0.8f * r01(idx, i, 31), 0.7f + 0.4f * r01(idx, i, 32), 1.1f, i % 2 ? kSnow : kSnowSh);
  }
  for (int s = -1; s <= 1; s += 2) m.sph(s * (hw + 0.3f), 0.15f, hd + 0.3f, 1.6f, 1.0f, 1.6f, kSnow);
  // ---- front garden: a shovelled path between snow banks, a name board ----
  float gap = 4.5f;
  if (c.game) { float lat = std::fabs(c.game->world.route.latOf(l.center, l.s)); gap = std::clamp(lat - hd - 5.1f, 3.f, 12.f); }
  float pz0 = style == 2 ? hd + 1.6f : hd + 1.4f, pz1 = hd + 2.3f + gap;
  m.rboxm(MAT_CONCRETE, 0, 0.03f, (pz0 + pz1) * 0.5f, 1.4f, 0.06f, pz1 - pz0, 0.02f, C(150, 154, 168));
  for (int k = 0; k < (g_near ? (int)(pz1 - pz0) : 0); k++) m.rboxm(MAT_CONCRETE, (k % 2 ? 0.25f : -0.25f), 0.065f, pz0 + 0.5f + k, 0.55f, 0.03f, 0.45f, 0.02f, C(170, 172, 184));
  for (int s = -1; s <= 1; s += 2) for (int k = 0; k < (int)(pz1 - pz0); k += g_near ? 1 : 2) m.sph(s * (0.95f + 0.1f * r01(idx, k, s + 40)), 0.12f, pz0 + 0.5f + k, 0.9f, 0.55f + 0.15f * r01(idx, k, s + 41), 1.2f, k % 2 ? kSnow : kSnowSh);
  m.rboxm(MAT_WOOD, -hw * 0.5f, 0.55f, hd + 3.6f, 0.12f, 1.1f, 0.12f, 0.03f, C(120, 85, 55));
  m.rboxm(MAT_WOOD, -hw * 0.5f, 1.2f, hd + 3.6f, 1.5f, 0.7f, 0.08f, 0.03f, C(196, 150, 100));
  m.rbox(-hw * 0.5f, 1.2f, hd + 3.65f, 1.2f, 0.08f, 0.02f, 0.01f, C(120, 80, 50));
  m.rbox(-hw * 0.5f, 1.6f, hd + 3.6f, 1.55f, 0.14f, 0.2f, 0.07f, kSnow);
  return true;
}

// ============================================================================================ props
bool drawSnowProp(DrawCtx& c, const Prop& p, const Mood& md) {
  Gfx& g = c.g;
  Xf base = Xf::T(p.pos) * Xf::RY(p.yaw);
  M m{g, base, 0, Mode::Toon};
  float sc = p.scale;
  switch (p.kind) {
    case PropKind::SnowPine: {
      float d = distXZ(p.pos, c.cam);
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(3.6f * sc, 1, 3.6f * sc), C(0, 0, 0), Mode::Shadow, 0.45f);
      m.mat = MAT_WOOD; m.cyl(0, 0.7f * sc, 0, 0.5f * sc, 1.4f * sc, 0.5f * sc, C(96, 66, 46)); m.mat = 0;
      m.sph(0, 0.1f, 0, 2.2f * sc, 0.5f * sc, 2.2f * sc, kSnow);   // drift round the trunk
      int v = p.variant % 3;
      float slim = v == 2 ? 0.72f : 1.f;
      float sway = std::sin(c.time * (1.f + md.wind * 2.f) + p.sway) * (0.015f + 0.03f * md.wind);
      Color col = mixcol(p.col, C(30, 96, 72), 0.4f);
      int tiers = d > 55.f ? 4 : 7;
      for (int i = 0; i < tiers; i++) {
        float f = i / (float)(tiers - 1);
        float rad = (3.4f - f * 2.8f) * sc * slim, hgt = (1.2f + f * 5.4f) * sc;
        float jx = sway * (i + 1) * 1.2f;
        float tall = (7.f / tiers) * 0.95f;
        g.add(P_CONE, base * Xf::T(jx, hgt + 0.55f * sc, 0) * Xf::RY(i * 0.9f) * Xf::S(rad, 1.5f * sc * tall * 0.75f + 0.4f * sc, rad), mulc(col, 0.82f + 0.05f * i), Mode::Toon, exOf(0, MAT_LEAF));
        // the snow lying on this skirt (thick on the full pines, patchy on variant 1)
        float sk = (v == 1 ? 0.58f : 0.74f) + 0.1f * r01(i, (uint32_t)(p.sway * 50.f));
        g.add(P_CONE, base * Xf::T(jx, hgt + 0.78f * sc, 0) * Xf::RY(i * 0.9f + 0.4f) * Xf::S(rad * sk, 1.1f * sc * tall * 0.75f + 0.25f * sc, rad * sk), i % 2 ? kSnow : mulc(kSnow, 0.97f), Mode::Toon);
        if (d < 32.f && i < tiers - 1) for (int k = 0; k < 3; k++) { float a = i * 2.1f + k * 2.09f; g.add(P_SPHERE, base * Xf::T(jx + std::cos(a) * rad * 0.42f, hgt + 0.32f * sc, std::sin(a) * rad * 0.42f) * Xf::S(rad * 0.32f, 0.22f * sc, rad * 0.32f), kSnow, Mode::Toon); }
      }
      g.add(P_SPHERE, base * Xf::T(sway * 8.f, 7.15f * sc, 0) * Xf::S(0.5f * sc, 0.6f * sc, 0.5f * sc), kSnow, Mode::Toon);
      return true; }
    case PropKind::Snowman: {
      if (p.variant >= 10) {   // a shrub buried in snow, holly poking out
        g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(2.6f * sc, 1, 2.6f * sc), C(0, 0, 0), Mode::Shadow, 0.4f);
        for (int i = 0; i < 4; i++) { float a = i * 1.6f + p.sway; m.sph(std::cos(a) * 0.45f * sc, (0.4f + 0.12f * (i % 2)) * sc, std::sin(a) * 0.45f * sc, (1.3f - 0.15f * i) * sc, (0.9f - 0.1f * i) * sc, (1.2f - 0.1f * i) * sc, i % 2 ? kSnowSh : kSnow); }
        for (int i = 0; i < 7; i++) {
          float a = i * 0.9f + p.sway, rr = 0.75f * sc;
          V3 q{std::cos(a) * rr, (0.55f + 0.25f * std::sin(i * 2.3f)) * sc, std::sin(a) * rr};
          m.mat = MAT_LEAF; m.sph(q.x, q.y, q.z, 0.34f * sc, 0.1f * sc, 0.2f * sc, C(30, 110, 60)); m.mat = 0;
          if (i % 2 == 0) for (int k = 0; k < 3; k++) m.sph(q.x + (k - 1) * 0.08f, q.y + 0.06f, q.z + 0.05f, 0.1f * sc, C(225, 30, 40));
        }
        return true;
      }
      g.add(P_DISC, Xf::T(p.pos.x, 0.03f, p.pos.z) * Xf::S(1.9f * sc, 1, 1.9f * sc), C(0, 0, 0), Mode::Shadow, 0.45f);
      snowman(c, m, sc, p.variant % 6, p.col, (int)(p.sway * 100.f), false);
      if (p.variant % 6 == 5) {   // and a little one beside him
        M k{g, base * Xf::T(0.95f * sc, 0, 0.3f * sc) * Xf::RY(-0.4f), 0, Mode::Toon};
        snowman(c, k, sc * 0.45f, 2, mulc(p.col, 1.2f), (int)(p.sway * 100.f) + 3, false);
      }
      return true; }
    case PropKind::SkiRack: {
      // skis, poles, a sled or a shovel leaning on the chalet wall (the wall is behind: local -z)
      m.sph(0, 0.1f, -0.1f, 2.0f, 0.4f, 0.8f, kSnow);
      int v = p.variant % 4;
      static const Color skis[4] = {C(230, 50, 60), C(40, 140, 230), C(250, 200, 40), C(60, 200, 120)};
      for (int k = 0; k < (v == 0 ? 2 : 1); k++) {
        float x = (v == 0 ? -0.5f + k * 0.55f : -0.55f);
        Color sk = skis[(k + v + (int)(p.sway * 10.f)) % 4];
        for (int j = 0; j < 2; j++) {
          M s{g, base * Xf::T(x + j * 0.16f, 0.05f, 0.1f) * Xf::RX(-0.2f) * Xf::RZ((j - 0.5f) * 0.05f), 0, Mode::Toon};
          s.rboxm(MAT_GLOSS, 0, 0.9f, 0, 0.12f, 1.8f, 0.04f, 0.02f, sk);
          s.rboxm(MAT_GLOSS, 0, 1.86f, 0.06f, 0.12f, 0.22f, 0.04f, 0.02f, sk, 0, 0.6f);
          s.rbox(0, 0.85f, 0.03f, 0.13f, 0.22f, 0.06f, 0.02f, C(40, 40, 50));
        }
      }
      // ski poles
      for (int j = 0; j < 2; j++) {
        M s{g, base * Xf::T(0.35f + j * 0.12f, 0.05f, 0.15f) * Xf::RX(-0.16f), 0, Mode::Toon};
        s.mat = MAT_METAL; s.cyl(0, 0.65f, 0, 0.04f, 1.3f, 0.04f, C(200, 205, 215)); s.mat = 0;
        s.tor(0, 0.15f, 0, 0.22f, 0.22f, 0.22f, C(40, 40, 50));
        s.rbox(0, 1.28f, 0, 0.07f, 0.18f, 0.07f, 0.03f, C(40, 40, 50));
      }
      if (v == 1) {   // a sled on its end
        M s{g, base * Xf::T(0.45f, 0.62f, 0.1f) * Xf::RX(-PI_F * 0.5f + 0.25f), 0, Mode::Toon};
        sled(s, p.col, 0.9f);
      } else if (v == 2) {   // snowboard
        M s{g, base * Xf::T(0.2f, 0.05f, 0.12f) * Xf::RX(-0.18f), 0, Mode::Toon};
        s.rboxm(MAT_GLOSS, 0, 0.78f, 0, 0.36f, 1.5f, 0.05f, 0.15f, p.col);
        s.rbox(0, 0.78f, 0.03f, 0.1f, 1.3f, 0.03f, 0.03f, C(250, 250, 250));
      } else if (v == 3) {   // a snow shovel and a broom
        M s{g, base * Xf::T(0.45f, 0.05f, 0.1f) * Xf::RX(-0.22f), 0, Mode::Toon};
        s.mat = MAT_WOOD; s.cyl(0, 0.8f, 0, 0.06f, 1.4f, 0.06f, C(170, 120, 70)); s.mat = 0;
        s.rboxm(MAT_GLOSS, 0, 0.2f, 0.04f, 0.5f, 0.45f, 0.05f, 0.04f, p.col);
        s.rbox(0, 0.32f, 0.07f, 0.45f, 0.12f, 0.12f, 0.05f, kSnow);
      }
      return true; }
    default: return false;
  }
}

// ============================================================================================ the world
void drawSnowWorld(DrawCtx& c, const Game& g, const Mood& md) {
  (void)md;
  const World& w = g.world;
  const Route& R = w.route;
  const SnowSim& s = g.plc.snow;
  Gfx& gx = c.g;
  // ---- ice: on the road, the pavements, and the frozen pond ----
  {
    IceCache& ic = iceCache(w);
    for (size_t i = 0; i < w.patches.size(); i++) {
      const Patch& q = w.patches[i];
      if (q.k != PatchKind::Ice || distXZ(q.c, c.cam) > 85.f + q.r) continue;
      drawIce(c, w, i, &ic.y[i * 7]);
      if (q.r >= 5.f) {   // the pond: a snowy bank, bulrushes, a bench, lanterns and a skater
        for (int k = 0; k < 16; k++) {
          float a = k * TAU_F / 16.f, rr = q.r * 1.12f;
          gx.add(P_SPHERE, Xf::T(q.c.x + std::cos(a) * rr, 0.1f, q.c.z + std::sin(a) * rr) * Xf::RY(-a) * Xf::S(2.4f, 0.7f + 0.3f * r01((uint32_t)i, k, 51), 1.4f), k % 2 ? kSnow : kSnowSh, Mode::Toon);
        }
        for (int k = 0; k < 5; k++) {
          float a = q.yaw + 2.2f + k * 0.18f, rr = q.r * 0.98f;
          V3 b{q.c.x + std::cos(a) * rr, 0, q.c.z + std::sin(a) * rr};
          gx.add(P_CYL, Xf::T(b.x, 0.7f, b.z) * Xf::RZ(0.08f * (k - 2)) * Xf::S(0.05f, 1.4f, 0.05f), C(140, 120, 70), Mode::Toon);
          gx.add(P_CAPSULE, Xf::T(b.x + 0.06f * (k - 2), 1.45f, b.z) * Xf::S(0.14f, 0.36f, 0.14f), C(110, 70, 40), Mode::Toon);
          gx.add(P_SPHERE, Xf::T(b.x + 0.06f * (k - 2), 1.66f, b.z) * Xf::S(0.12f, 0.08f, 0.12f), kSnow, Mode::Toon);
        }
        {   // bench
          float a = q.yaw + 4.0f, rr = q.r * 1.35f;
          M bm{gx, Xf::T(q.c.x + std::cos(a) * rr, 0, q.c.z + std::sin(a) * rr) * Xf::RY(-a - PI_F * 0.5f), 0, Mode::Toon};
          bm.rboxm(MAT_WOOD, 0, 0.5f, 0, 1.8f, 0.1f, 0.5f, 0.03f, C(150, 100, 60));
          bm.rboxm(MAT_WOOD, 0, 0.85f, -0.22f, 1.8f, 0.4f, 0.08f, 0.03f, C(150, 100, 60));
          for (int sd = -1; sd <= 1; sd += 2) bm.rboxm(MAT_METAL, sd * 0.8f, 0.25f, 0, 0.1f, 0.5f, 0.45f, 0.03f, C(50, 50, 60));
          bm.rbox(0, 0.62f, 0, 1.7f, 0.14f, 0.46f, 0.06f, kSnow); bm.rbox(0, 1.1f, -0.22f, 1.7f, 0.12f, 0.14f, 0.05f, kSnow);
        }
        for (int k = 0; k < 2; k++) {   // lanterns on posts
          float a = q.yaw + 0.6f + k * 3.1f, rr = q.r * 1.25f;
          V3 b{q.c.x + std::cos(a) * rr, 0, q.c.z + std::sin(a) * rr};
          gx.add(P_CYL, Xf::T(b.x, 1.0f, b.z) * Xf::S(0.12f, 2.0f, 0.12f), C(50, 50, 60), Mode::Toon, exOf(0, MAT_METAL));
          gx.add(c.g.rbox(0.2f, 0.2f, 0.2f), Xf::T(b.x, 2.2f, b.z) * Xf::S(0.36f, 0.46f, 0.36f), C(255, 210, 130), Mode::Toon, exOf(0, MAT_EMIT));
          gx.add(P_SPHERE, Xf::T(b.x, 2.5f, b.z) * Xf::S(0.42f, 0.18f, 0.42f), kSnow, Mode::Toon);
          drawBillboard(c, V3{b.x, 2.2f, b.z}, 2.4f, C(255, 200, 120), Mode::Add, 0.4f);
        }
        if (distXZ(q.c, c.cam) < 80.f) skater(c, q.c, q.r, (int)i);
      }
    }
  }
  // ---- snow banks along the pavements and slush in the gutters ----
  {
    float s0 = R.project(c.cam);
    int i0 = std::max(0, (int)((s0 - 40.f) / R.step)), i1 = std::min((int)R.pts.size() - 2, (int)((s0 + 75.f) / R.step));
    for (int i = i0; i <= i1; i++) {
      const PathPt& A = R.pts[i];
      V3 rt = rightOf(A.yaw), fw = fwdFromYaw(A.yaw);
      for (int sd = -1; sd <= 1; sd += 2) {
        bool nearStop = false;
        for (const Stop& st : w.stops) if (st.side == sd && std::fabs(st.s - A.s) < 8.f) nearStop = true;
        if (!nearStop || r01(i, sd + 5) > 0.7f) {
          V3 p = A.p + rt * (sd * (7.45f + 0.2f * r01(i, sd))) + fw * (r01(i, sd, 2) * R.step);
          V3 p2 = p + rt * (sd * 0.5f) + fw * 1.1f;
          gx.add(P_SPHERE, Xf::T(p.x, 0.06f, p.z) * Xf::RY(A.yaw + 0.3f) * Xf::S(0.9f, 0.22f + 0.1f * r01(i, sd, 4), 1.6f + 0.8f * r01(i, sd, 3)), kSnowSh, Mode::Lit);
          gx.add(P_SPHERE, Xf::T(p2.x, 0.05f, p2.z) * Xf::RY(A.yaw - 0.4f) * Xf::S(0.8f, 0.18f + 0.1f * r01(i, sd, 9), 1.3f + 0.6f * r01(i, sd, 10)), kSnow, Mode::Lit);
        }
        if (r01(i, sd, 6) > 0.45f) {
          V3 p = A.p + rt * (sd * 4.3f) + fw * (r01(i, sd, 7) * R.step);
          gx.add(P_SPHERE, Xf::T(p.x, 0.02f, p.z) * Xf::RY(A.yaw) * Xf::S(0.5f, 0.1f, 1.6f + r01(i, sd, 8)), C(200, 204, 216), Mode::Lit);
        }
      }
    }
  }
  // ---- snow on things: lamp posts, hydrants, and every bin, mailbox, hedge and fence that has not been touched yet ----
  for (const Prop& p : w.props) {
    if (p.gone || distXZ(p.pos, c.cam) > 70.f) continue;
    if (p.kind == PropKind::Lamp) {
      Xf b = Xf::T(p.pos) * Xf::RY(p.yaw);
      gx.add(c.g.rbox(0.45f, 0.45f, 0.45f), b * Xf::T(1.05f, 4.56f, 0) * Xf::S(0.62f, 0.16f, 0.46f), kSnow, Mode::Toon);
      gx.add(c.g.rbox(0.45f, 0.45f, 0.45f), b * Xf::T(0.45f, 4.7f, 0) * Xf::S(1.0f, 0.12f, 0.22f), kSnow, Mode::Toon);
      gx.add(P_SPHERE, b * Xf::T(0, 0.2f, 0) * Xf::S(1.0f, 0.35f, 1.0f), kSnow, Mode::Toon);
      V3 bulb = b.apply(V3{1.05f, 4.25f, 0});
      drawBillboard(c, bulb, 4.f, C(255, 214, 140), Mode::Add, 0.32f);
      gx.add(P_DISC, Xf::T(bulb.x, 0.13f, bulb.z) * Xf::S(6.5f, 1, 6.5f), C(255, 214, 150), Mode::Add, 0.1f);
    } else if (p.kind == PropKind::Hydrant) {
      gx.add(P_SPHERE, Xf::T(p.pos + V3{0, 1.08f, 0}) * Xf::S(0.5f, 0.2f, 0.5f), kSnow, Mode::Toon);
    }
  }
  for (size_t i = 0; i < g.items.size(); i++) {
    const Item& it = g.items[i];
    if (!it.alive || (it.st != IState::Rest && it.st != IState::Planted) || it.pos.y > 0.3f || distXZ(it.pos, c.cam) > 60.f) continue;
    if (i >= s.snowy.size() || !s.snowy[i]) continue;
    Xf f = Xf::T(it.pos) * Xf::RY(it.yaw) * Xf::S(it.scale);
    switch (it.id) {
      case ItemId::BinWheelie: case ItemId::BinRecycle: case ItemId::BinCompost: case ItemId::BinEmpty: snowCapBox(c, f, 1.25f, 1.0f, 0.95f, 0.2f); break;
      case ItemId::BinOverflow: gx.add(P_SPHERE, f * Xf::T(0, 1.62f, 0) * Xf::S(0.9f, 0.3f, 0.8f), kSnow, Mode::Toon); break;
      case ItemId::BinBag: gx.add(P_SPHERE, f * Xf::T(0, 0.82f, 0) * Xf::S(0.6f, 0.2f, 0.55f), kSnow, Mode::Toon); break;
      case ItemId::Mailbox: gx.add(P_SPHERE, f * Xf::T(0, 1.68f, 0) * Xf::S(0.6f, 0.28f, 0.95f), kSnow, Mode::Toon); gx.add(P_SPHERE, f * Xf::T(0, 0.08f, 0) * Xf::S(0.9f, 0.3f, 0.9f), kSnow, Mode::Toon); break;
      case ItemId::Hedge: gx.add(P_DOME, f * Xf::T(0, 0.72f, 0) * Xf::S(1.38f, 0.82f, 1.18f), kSnow, Mode::Toon); gx.add(P_SPHERE, f * Xf::T(0.3f, 1.12f, 0.1f) * Xf::S(0.7f, 0.32f, 0.6f), kSnow, Mode::Toon); break;
      case ItemId::Fence: gx.add(c.g.rbox(0.45f, 0.45f, 0.45f), f * Xf::T(0, 1.04f, 0) * Xf::S(1.95f, 0.14f, 0.16f), kSnow, Mode::Toon); break;
      case ItemId::Bench: snowCapBox(c, f, 0.5f, 1.7f, 0.45f, 0.14f); break;
      case ItemId::Gnome: gx.add(P_SPHERE, f * Xf::T(0, 1.2f, 0) * Xf::S(0.26f, 0.14f, 0.26f), kSnow, Mode::Toon); break;
      case ItemId::XmasTree: for (int k = 0; k < 3; k++) gx.add(P_CONE, f * Xf::T(0, 0.72f + k * 0.4f, 0) * Xf::S(1.0f - k * 0.26f, 0.4f, 1.0f - k * 0.26f), kSnow, Mode::Toon); break;
      case ItemId::Sled: gx.add(c.g.rbox(0.45f, 0.45f, 0.45f), f * Xf::T(0, 0.38f, -0.05f) * Xf::S(0.8f, 0.1f, 1.2f), kSnow, Mode::Toon); break;
      default: break;
    }
  }
  // ---- snow sliding off a roof ----
  if (s.wLot >= 0 && s.wT >= 1.1f && !s.wLanded) {
    float u = sat((s.wT - 1.1f) / 0.5f);
    V3 p{lerpf(s.wFrom.x, s.wTo.x, u), lerpf(s.wFrom.y, 0.6f, u * u) + std::sin(u * PI_F) * 0.6f, lerpf(s.wFrom.z, s.wTo.z, u)};
    for (int k = 0; k < 6; k++) {
      float a = k * 1.1f + s.wT * 6.f;
      gx.add(P_SPHERE, Xf::T(p + V3{std::cos(a) * 0.5f, std::sin(k * 1.7f) * 0.3f, std::sin(a) * 0.5f}) * Xf::S(1.1f - k * 0.08f, 0.8f, 1.0f), k % 2 ? kSnow : kSnowSh, Mode::Toon);
    }
  }
  // ---- heaps of snow (melting away) ----
  for (size_t k = 0; k < s.heaps.size(); k++) {
    const SnowSim::Heap& h = s.heaps[k];
    if (distXZ(h.p, c.cam) > 80.f) continue;
    float grow = sat(h.age / 0.15f), melt = 1.f - sat((h.age - h.life + 6.f) / 6.f);
    float r = h.r * grow * (0.4f + 0.6f * melt);
    for (int i = 0; i < 5; i++) {
      float a = i * 1.26f + k, rr = i == 0 ? 0.f : r * 0.45f;
      gx.add(P_SPHERE, Xf::T(h.p.x + std::cos(a) * rr, 0.05f, h.p.z + std::sin(a) * rr) * Xf::S(r * (i == 0 ? 1.5f : 0.9f), r * (i == 0 ? 0.9f : 0.6f) * melt + 0.05f, r * (i == 0 ? 1.4f : 0.9f)), i % 2 ? kSnowSh : kSnow, Mode::Toon);
    }
  }
  // ---- the runaway snowball ----
  if (s.ball) {
    V3 p = s.bPos + V3{0, s.bR * 0.95f, 0};
    float yaw = yawFromDir(s.bVel.x, s.bVel.z);
    Xf b = Xf::T(p) * Xf::RY(yaw) * Xf::RX(s.bRoll);
    gx.add(P_DISC, Xf::T(s.bPos.x, 0.06f, s.bPos.z) * Xf::S(s.bR * 2.2f, 1, s.bR * 2.2f), C(0, 0, 0), Mode::Shadow, 0.55f);
    gx.add(P_SPHERE, b * Xf::S(s.bR * 2.f), kSnow, Mode::Toon);
    for (int k = 0; k < 6; k++) { float a = k * 1.05f; gx.add(P_SPHERE, b * Xf::T(std::cos(a) * s.bR * 0.9f, std::sin(a) * s.bR * 0.9f, 0) * Xf::S(s.bR * 0.7f), k % 2 ? kSnowSh : kSnow, Mode::Toon); }
    for (int k = 0; k < 4; k++) { float a = k * 1.7f + 0.4f; gx.add(P_CYL, b * Xf::T(std::cos(a) * s.bR * 0.98f, std::sin(a) * s.bR * 0.98f, (k - 1.5f) * 0.2f * s.bR) * Xf::RZ(a) * Xf::S(0.06f, 0.5f * s.bR, 0.06f), C(100, 70, 46), Mode::Toon); }   // sticks it picked up
    // it has noticed you
    drawEyes(gx, Xf::T(p + V3{0, s.bR * 0.25f, 0} + fwdFromYaw(yaw) * (s.bR * 0.92f)) * Xf::RY(yaw), s.bR * 0.2f, s.bR * 0.22f, V2{0, 0}, V2{0.2f, 0.1f}, 0.f);
    gx.add(P_DISC, Xf::T(s.bPos.x, 0.05f, s.bPos.z) * Xf::RY(yaw) * Xf::S(s.bR * 1.6f, 1, s.bR * 3.f), kSnowSh, Mode::Lit);   // the track
  }
  // ---- snowy hats ----
  for (const Player& p : g.pl) {
    if (!p.joined || p.seat != Seat::None || s.hat[p.idx] <= 0.f) continue;
    const CharDef& cd = charDef(p.ch);
    float k = sat(s.hat[p.idx] / 2.f);
    float top = p.pos.y + 1.17f * cd.height * (1.f - std::max(-0.6f, std::min(0.7f, p.squash)) * 0.35f) + 0.24f * cd.headSize + 0.1f;
    V3 hp{p.pos.x, top, p.pos.z};
    gx.add(P_SPHERE, Xf::T(hp) * Xf::RY(p.visYaw) * Xf::S(0.62f * k + 0.05f, 0.34f * k + 0.04f, 0.58f * k + 0.05f), kSnow, Mode::Toon);
    gx.add(P_SPHERE, Xf::T(hp + V3{0.06f, 0.18f * k, 0.02f}) * Xf::S(0.36f * k + 0.03f), kSnow, Mode::Toon);
    gx.add(P_CONE, Xf::T(hp + V3{0.05f, 0.36f * k, 0.03f}) * Xf::S(0.14f * k + 0.01f, 0.22f * k + 0.01f, 0.14f * k + 0.01f), kSnow, Mode::Toon);
  }
  // ---- the ski lift up the mountain: pylons, a cable, chairs on their way up (far off, misty in the fog; real depth so nothing nearer is drawn over) ----
  {
    V3 cp = c.cam;
    float baseA = 0.9f;
    V3 dir{std::cos(baseA), 0, std::sin(baseA)};
    V3 side{-dir.z, 0, dir.x};
    auto at = [&](float u, float off) { float r = lerpf(175.f, 270.f, u); return V3{cp.x + dir.x * r + side.x * off, lerpf(-2.f, 70.f, u), cp.z + dir.z * r + side.z * off}; };
    Color pyl = C(96, 100, 130), cable = C(70, 72, 96);
    for (int k = 0; k <= 5; k++) {
      float u = k / 5.f;
      V3 top = at(u, 0) + V3{0, 14.f, 0};
      gx.add(P_CYL, between(top - V3{0, 22.f, 0}, top, 1.6f), pyl, Mode::Lit);
      gx.add(P_BOX, Xf::T(top) * Xf::RY(-baseA) * Xf::S(1.2f, 1.2f, 12.f), pyl, Mode::Lit);
    }
    for (int side2 = -1; side2 <= 1; side2 += 2) {
      for (int k = 0; k < 5; k++) {
        V3 a = at(k / 5.f, side2 * 5.5f) + V3{0, 14.f, 0}, b = at((k + 1) / 5.f, side2 * 5.5f) + V3{0, 14.f, 0};
        gx.add(P_CYL, between(a, b, 0.35f), cable, Mode::Lit);
      }
      for (int k = 0; k < 9; k++) {   // gondolas: up on one side, down on the other
        float u = std::fmod(k / 9.f + c.time * 0.006f * (float)side2 + 10.f, 1.f);
        V3 hang = at(u, side2 * 5.5f) + V3{0, 14.f, 0};
        Color gc = (k % 3 == 0) ? C(220, 70, 70) : ((k % 3 == 1) ? C(250, 190, 60) : C(70, 140, 220));
        gx.add(P_CYL, between(hang, hang - V3{0, 4.f, 0}, 0.3f), cable, Mode::Lit);
        gx.add(P_BOX, Xf::T(hang - V3{0, 6.f, 0}) * Xf::RY(-baseA) * Xf::S(4.f, 3.6f, 3.4f), gc, Mode::Lit);
        gx.add(P_BOX, Xf::T(hang - V3{0, 5.6f, 0}) * Xf::RY(-baseA) * Xf::S(4.1f, 1.4f, 3.5f), C(255, 220, 150), Mode::Lit);
      }
    }
  }
  // ---- falling snow: big soft flakes drifting down, gently ----
  {
    V3 cp = c.cam + c.camFwd * 10.f;
    const int N = 240;
    for (int i = 0; i < N; i++) {
      float hx = r01(i, 1), hz = r01(i, 2), hy = r01(i, 3), sp = 0.7f + 0.6f * r01(i, 4);
      float t = c.time * sp;
      float x = std::fmod(hx * 44.f + std::sin(t * 0.9f + i) * 0.8f + c.windX * t * 0.2f + 4400.f, 44.f) - 22.f;
      float z = std::fmod(hz * 44.f + std::cos(t * 0.7f + i * 1.3f) * 0.8f + c.windZ * t * 0.2f + 4400.f, 44.f) - 22.f;
      float y = std::fmod(hy * 20.f - t * 1.1f + 2000.f, 20.f);
      V3 p{std::floor(cp.x / 44.f) * 44.f + x, y - 2.f + cp.y * 0.3f, std::floor(cp.z / 44.f) * 44.f + z};
      // keep each flake in the box around the view (wrap relative to the camera)
      if (p.x < cp.x - 22.f) p.x += 44.f; else if (p.x > cp.x + 22.f) p.x -= 44.f;
      if (p.z < cp.z - 22.f) p.z += 44.f; else if (p.z > cp.z + 22.f) p.z -= 44.f;
      if (p.y < 0.f) continue;
      drawBillboard(c, p, 0.09f + 0.07f * r01(i, 5), C(255, 255, 255), Mode::Alpha, 0.85f);
    }
  }
}

// lit windows of the chalets nearby, the street lamps (it is dusk), the lanterns round the pond
void SnowLights(const Game& g, V3 focus, float time, const LightAdd& add) {
  const World& w = g.world;
  for (size_t i = 0; i < w.lots.size(); i++) {
    const Lot& l = w.lots[i];
    if (l.gone == 2 || distXZ(l.center, focus) > 45.f) continue;
    Xf hb = Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw);
    add(hb.apply(V3{0, 2.0f, l.hd + 1.6f}), 8.f, V3{1.25f, 0.82f, 0.42f}, 4.f);
  }
  for (const Prop& p : w.props) if (!p.gone && p.kind == PropKind::Lamp && distXZ(p.pos, focus) < 60.f) add((Xf::T(p.pos) * Xf::RY(p.yaw)).apply(V3{1.05f, 4.0f, 0}), 13.f, V3{1.15f, 0.9f, 0.55f}, 0.f);
  for (const Patch& q : w.patches) if (q.r >= 5.f && distXZ(q.c, focus) < 60.f) add(q.c + V3{0, 2.5f, 0}, 12.f, V3{1.1f, 0.8f, 0.45f}, 2.f);
  (void)time;
}

}  // namespace cc
