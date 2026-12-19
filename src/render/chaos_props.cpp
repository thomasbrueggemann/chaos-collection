// Drawing for the set pieces (src/sim/setpiece.cpp): foam, trampoline, the giant duck, the runaway washing machine, the helium
// tank, the ice-cream van. One entry point, drawChaosProps(), called once per view.
#include "render/chaos_props.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static float hashf(int i) { uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (h & 0xFFFFFF) / 16777216.f; }
static void shadowBlob(DrawCtx& c, V3 p, float s, float a = 0.6f) { c.g.add(P_DISC, Xf::T(p.x, 0.04f, p.z) * Xf::S(s, 1, s), C(0, 0, 0), Mode::Shadow, a); }

// ------------------------------------------------------------------------------------------------------------- foam
static void drawFoam(DrawCtx& c, const Zone& z) {
  float fade = std::clamp((z.life - z.age) / 3.f, 0.f, 1.f);        // bubbles pop away at the end
  float rr = z.r * std::min(1.f, z.grow);
  // wet foam (the washing machine's) heaps up for a moment, so that only hats and eyes stick out, then sinks back to a blanket
  float heap = z.wet ? 0.5f + 1.35f * std::exp(-std::max(0.f, z.age - 0.8f) * 0.32f) * std::min(1.f, z.age / 0.5f) : 0.f;
  int n = (int)(26.f + z.r * 10.f) + (z.wet ? (int)(34.f + z.r * 12.f) : 0);
  for (int i = 0; i < n; i++) {
    float a = hashf(z.seed * 31 + i) * 6.2832f, dn = std::sqrt(hashf(z.seed * 17 + i * 5)), d = dn * rr;
    float life = hashf(z.seed * 7 + i * 3);
    float keep = std::clamp((fade - life * 0.8f) * 4.f, 0.f, 1.f);       // each bubble pops at its own time in the last seconds
    if (keep <= 0.01f) continue;
    float sz = (0.28f + hashf(z.seed + i * 11) * 0.5f) * (0.5f + 0.5f * std::min(1.f, z.grow * 1.4f)) * keep;
    float wob = 1.f + 0.06f * std::sin(c.time * 3.f + i);
    float y = sz * 0.5f + 0.05f;
    if (z.wet) {     // a dome: highest in the middle, bubbles stacked at random heights under the surface
      float dome = std::sqrt(std::max(0.f, 1.f - dn * dn));
      sz *= 1.25f; y = sz * 0.5f + hashf(z.seed * 3 + i * 13) * heap * dome;
    }
    V3 p{z.pos.x + std::cos(a) * d, y, z.pos.z + std::sin(a) * d};
    Color col = i % 7 == 0 ? C(205, 235, 255) : (i % 11 == 0 ? C(255, 225, 245) : C(250, 252, 255));
    c.g.add(P_SPHERE, Xf::T(p) * Xf::S(sz * wob, sz * 0.82f, sz * wob), col, Mode::Soft);
  }
  c.g.add(P_DISC, Xf::T(z.pos.x, 0.07f, z.pos.z) * Xf::S(rr * 0.95f, 1, rr * 0.95f), C(240, 248, 255), Mode::Soft, 0.9f * fade);
}

// ------------------------------------------------------------------------------------------------------------- trampoline
static void drawTrampoline(DrawCtx& c, const Zone& z) {
  float drop = z.age < 1.f ? 1.f - z.age : 0.f;
  float y = drop * drop * 16.f;
  float shrink = z.age > z.life - 2.5f ? std::max(0.f, (z.life - z.age) / 2.5f) : 1.f;     // deflates away at the end
  float R = z.r * shrink;
  if (R < 0.05f) return;
  float press = z.bounce > 0 ? std::sin(std::min(z.bounce, 0.8f) / 0.8f * PI_F * 3.f) * std::exp(-z.bounce * 2.5f) : 0.f;   // surface dips and rebounds
  Xf f = Xf::T(z.pos.x, y, z.pos.z) * Xf::RY(z.seed * 0.1f) * Xf::S(1.f + 0.1f * shrink * (1.f - shrink), 1.f, 1.f + 0.1f * shrink * (1.f - shrink));
  shadowBlob(c, V3{z.pos.x, 0, z.pos.z}, R * (1.f + drop * 0.6f), drop > 0 ? 0.35f + 0.3f * (1.f - drop) : 0.5f);
  float legH = 0.85f;
  // frame ring in red, padded edge, blue mat, springs round the rim, legs
  c.g.add(P_TORUS, f * Xf::T(0, legH, 0) * Xf::S(R, 0.14f / 0.5f * R / R * 1.0f, R), C(236, 66, 60), Mode::Soft);
  float dip = press * 0.5f;
  c.g.add(P_DISC, f * Xf::T(0, legH - 0.05f - dip, 0) * Xf::S(R * 0.9f, 1.f, R * 0.9f), C(70, 120, 235), Mode::Soft);
  c.g.add(P_DISC, f * Xf::T(0, legH - 0.045f - dip, 0) * Xf::S(R * 0.52f, 1.f, R * 0.52f), C(110, 160, 250), Mode::Soft);
  int nsp = 18;
  for (int i = 0; i < nsp; i++) {
    float a = i * 6.2832f / nsp;
    c.g.add(P_CYL, f * Xf::T(std::cos(a) * R * 0.94f, legH - 0.12f, std::sin(a) * R * 0.94f) * Xf::S(0.045f, 0.2f, 0.045f), C(190, 195, 205), Mode::Soft);
  }
  for (int i = 0; i < 6; i++) {
    float a = i * 6.2832f / 6 + 0.3f;
    c.g.add(P_CYL, f * Xf::T(std::cos(a) * R * 0.92f, legH * 0.5f, std::sin(a) * R * 0.92f) * Xf::S(0.12f, legH, 0.12f), C(205, 208, 215), Mode::Soft);
    c.g.add(P_SPHERE, f * Xf::T(std::cos(a) * R * 0.92f, 0.07f, std::sin(a) * R * 0.92f) * Xf::S(0.2f, 0.09f, 0.2f), C(60, 60, 70), Mode::Soft);
  }
  // a big warning sticker
  c.g.add(P_BOX, f * Xf::T(0, legH + 0.03f - dip, R * 0.6f) * Xf::S(0.9f, 0.02f, 0.4f), C(255, 235, 80), Mode::Soft);
}

// ------------------------------------------------------------------------------------------------------------- duck
static void drawDuck(DrawCtx& c, const Big& b) {
  float sq = b.squash;
  float s = b.r * 1.35f;                                           // the model is about 1.2 m: 2.9 m radius -> huge
  bool flat = b.state == 5;
  float rocket = b.state == 4 ? 1.f : 0.f;
  if (!flat) shadowBlob(c, b.pos, b.r * 1.15f / (1.f + b.pos.y * 0.15f), 0.55f);
  else shadowBlob(c, b.pos, b.r * 1.0f, 0.3f);
  Xf f = Xf::T(b.pos.x, b.pos.y, b.pos.z) * Xf::RY(b.yaw);
  if (rocket > 0) f = f * Xf::RZ(std::sin(b.aux * 9.f) * 0.5f) * Xf::RX(std::sin(b.aux * 7.f) * 0.5f);
  float sy = 1.f - sq * 0.35f, sxz = 1.f + sq * 0.22f;
  if (rocket > 0) { float k = std::clamp(b.aux / 3.2f, 0.f, 1.f); sy *= 1.f - 0.45f * k; sxz *= 1.f + 0.18f * k; }
  if (flat) { sy = 0.08f + 0.04f * sq; sxz = 1.35f; }
  Xf base = f * Xf::S(s * sxz, s * sy, s * sxz);
  M m{c.g, base, 0, Mode::Soft}; Color y = C(255, 214, 38), o = C(255, 140, 30), dk = C(244, 186, 25);
  float wob = std::sin(b.t * 5.f) * 0.04f;
  m.sph(0, 0.5f, -0.05f, 0.78f, 0.62f, 1.0f, y);                                         // body
  m.cone(0, 0.74f, -0.58f, 0.3f, 0.4f, 0.22f, y, -1.0f);                                  // tail
  for (int sd = -1; sd <= 1; sd += 2) m.sph(sd * 0.4f, 0.55f, -0.1f, 0.17f, 0.32f, 0.52f, dk);   // wings
  m.sph(wob, 1.0f, 0.2f, 0.56f, 0.55f, 0.54f, y);                                         // head
  m.sph(wob, 0.93f, 0.52f, 0.36f, 0.11f, 0.32f, o);                                       // beak top
  m.sph(wob, 0.84f, 0.5f, 0.28f, 0.08f, 0.24f, C(225, 110, 20));                          // beak bottom
  m.sph(0.1f, 1.18f, 0.0f, 0.12f, 0.2f, 0.1f, C(255, 235, 110));                          // glossy highlight
  // eyes track the nearest player
  V2 look{0, 0};
  if (c.game) { float bd = 1e9f; for (const Player& p : c.game->pl) if (p.joined) { float d = distXZ(p.pos, b.pos); if (d < bd) { bd = d; V3 l = toLocal(p.pos, b.pos, b.yaw); look = V2{clampf(l.x * 0.15f, -0.7f, 0.7f), 0.f}; } } }
  float blink = rocket > 0 ? 0.f : 1.f;
  for (int sd = -1; sd <= 1; sd += 2) {
    m.sph(wob + sd * 0.15f, 1.07f, 0.45f, 0.2f, 0.23f * blink + 0.04f, 0.13f, C(255, 255, 255));
    m.sph(wob + sd * 0.15f + look.x * 0.07f, 1.07f, 0.52f, 0.085f, 0.1f * blink + 0.02f, 0.05f, C(15, 12, 18));
  }
  if (rocket > 0) {   // spiral eyes and a jet of puffed-out air
    for (int sd = -1; sd <= 1; sd += 2) m.sph(wob + sd * 0.15f, 1.07f, 0.55f, 0.06f, 0.06f, 0.03f, C(255, 80, 120));
  }
  if (b.state == 2) { m.sph(0, 1.45f, 0.0f, 0.05f, 0.3f, 0.05f, C(255, 255, 255)); }
}

// ------------------------------------------------------------------------------------------------------------- washing machine
static void drawWasher(DrawCtx& c, const Big& b) {
  float hop = b.state == 1 ? std::fabs(std::sin(b.t * 7.f)) : 0.f;
  shadowBlob(c, V3{b.pos.x, 0, b.pos.z}, 1.9f - hop * 0.3f, 0.55f);
  float lean = b.state == 1 ? std::sin(b.t * 7.f) * 0.18f : (b.state == 0 ? std::sin(b.t * 40.f) * 0.05f : 0.f);
  Xf f = Xf::T(b.pos.x, b.pos.y, b.pos.z) * Xf::RY(b.yaw) * Xf::RZ(lean) * Xf::RX(b.state == 2 ? b.t * 14.f : 0.f);
  f = f * Xf::S(1.3f, 1.3f, 1.3f);
  M m{c.g, f, 0, Mode::Soft}; Color wh = C(120, 225, 200), sh = C(255, 150, 70), dark = C(60, 70, 90);       // a loud mint cabinet with an orange door, so it never disappears into the foam
  m.rbox(0, 1.0f, 0, 1.5f, 1.8f, 1.4f, 0.16f, wh);                         // cabinet
  m.rbox(0, 1.82f, 0.f, 1.5f, 0.12f, 1.4f, 0.05f, sh);                      // top lip
  for (int sd = -1; sd <= 1; sd += 2) for (int fz = -1; fz <= 1; fz += 2) m.rbox(sd * 0.55f, 0.1f + hop * 0.12f, fz * 0.45f, 0.26f, 0.22f + hop * 0.2f, 0.26f, 0.06f, dark);   // stubby legs
  m.tor(0, 0.95f, 0.72f, 0.48f, 0.48f, 0.48f, sh, PI_F * 0.5f, 0);          // door ring
  m.cyl(0, 0.95f, 0.72f, 0.5f, 0.05f, 0.5f, C(110, 170, 225), PI_F * 0.5f);  // porthole glass
  float slosh = std::sin(b.t * 9.f) * 0.1f;
  m.sph(slosh, 0.85f, 0.78f, 0.34f, 0.3f, 0.12f, C(235, 248, 255));          // foam pressing at the glass
  m.sph(-0.15f - slosh, 1.1f, 0.8f, 0.14f, C(255, 255, 255));
  m.sph(0.2f, 0.75f, 0.8f, 0.1f, C(255, 255, 255));
  // goofy face on the control panel: googly eyes and a wonky grin
  float bl = std::sin(b.t * 3.1f) > 0.95f ? 0.2f : 1.f;
  for (int sd = -1; sd <= 1; sd += 2) {
    m.sph(sd * 0.36f, 1.62f, 0.72f, 0.2f, 0.2f * bl, 0.08f, C(255, 255, 255));
    m.sph(sd * 0.36f + std::sin(b.t * 6.f) * 0.05f, 1.62f, 0.78f, 0.085f, 0.085f * bl, 0.04f, C(10, 10, 14));
  }
  m.box(0.f, 1.42f, 0.73f, 0.5f, 0.045f, 0.03f, C(200, 80, 90), 0, 0, 0.12f);
  m.sph(-0.6f, 1.65f, 0.72f, 0.07f, C(255, 90, 90)); m.sph(0.6f, 1.65f, 0.72f, 0.07f, C(90, 220, 120));   // buttons
  if (b.state == 0 || b.state == 1) {   // a sock hanging out of the door
    m.sph(0.55f, 1.0f, 0.66f, 0.14f, 0.3f, 0.1f, C(250, 130, 190));
  }
}

// ------------------------------------------------------------------------------------------------------------- helium tank
static void drawMagnet(DrawCtx& c, const Big& b) {
  shadowBlob(c, V3{b.pos.x, 0, b.pos.z}, 2.4f / (1.f + b.pos.y * 0.08f), 0.4f);
  float sw = std::sin(b.t * 1.7f) * 0.05f;
  Xf f = Xf::T(b.pos.x, b.pos.y, b.pos.z) * Xf::RY(b.yaw) * Xf::RZ(sw) * Xf::S(1.9f, 1.9f, 1.9f);
  M m{c.g, f, 0, Mode::Soft};
  // the cable goes up out of the picture
  m.cyl(0, 20.f, 0, 0.06f, 19.f, 0.06f, C(70, 70, 80));
  m.tor(0, 1.12f, 0, 0.2f, 0.2f, 0.2f, C(200, 200, 210), PI_F * 0.5f);
  // a horseshoe: two legs and a bridge, opening downwards
  Color red = C(235, 40, 50), tip = C(225, 230, 240);
  m.rbox(-0.78f, 0.0f, 0, 0.58f, 1.9f, 0.7f, 0.14f, red);
  m.rbox(0.78f, 0.0f, 0, 0.58f, 1.9f, 0.7f, 0.14f, red);
  m.rbox(0, 0.72f, 0, 2.14f, 0.62f, 0.7f, 0.2f, red);
  m.rbox(-0.78f, -0.98f, 0, 0.6f, 0.5f, 0.72f, 0.06f, tip);
  m.rbox(0.78f, -0.98f, 0, 0.6f, 0.5f, 0.72f, 0.06f, tip);
  // goofy googly eyes on the bridge
  for (int s2 = -1; s2 <= 1; s2 += 2) {
    m.sph(s2 * 0.42f, 0.78f, 0.36f, 0.26f, 0.26f, 0.1f, C(255, 255, 255));
    m.sph(s2 * 0.42f + std::sin(b.t * 2.1f + s2) * 0.06f, 0.7f, 0.44f, 0.11f, C(10, 10, 14));
  }
  m.sph(0, 0.52f, 0.37f, 0.22f, 0.09f, 0.06f, C(120, 20, 30));     // a little mouth
  // buzzing sparks between the tips
  if (b.state == 1 || b.state == 3) for (int i = 0; i < 3; i++) m.sph(std::sin(b.t * 20.f + i * 2.f) * 0.78f, -1.3f + std::sin(b.t * 31.f + i) * 0.12f, 0, 0.09f, C(255, 240, 110));
}

// ------------------------------------------------------------------------------------------------------------- ice-cream van
static void drawVan(DrawCtx& c, const Big& b) {
  float bounce = std::fabs(std::sin(b.t * 9.f)) * 0.07f;
  shadowBlob(c, V3{b.pos.x, 0, b.pos.z}, 4.0f, 0.55f);
  Xf f = Xf::T(b.pos.x, b.pos.y + bounce, b.pos.z) * Xf::RY(b.yaw) * Xf::RZ(b.state == 1 ? std::sin(b.t * 8.f) * 0.1f : 0.f) * Xf::S(1.35f, 1.35f, 1.35f);
  M m{c.g, f, 0, Mode::Soft}; Color cream = C(255, 244, 214), pink = C(255, 140, 190), mint = C(150, 235, 215);
  m.rbox(0, 1.65f, 0.1f, 2.2f, 2.0f, 4.4f, 0.28f, cream);                         // body
  m.rbox(0, 1.1f, 2.3f, 2.1f, 1.1f, 1.1f, 0.25f, cream);                          // bonnet
  m.rbox(0, 2.5f, -0.2f, 2.3f, 0.2f, 3.6f, 0.08f, pink);                           // roof trim
  for (int i = 0; i < 6; i++) m.rbox(0, 0.9f, -1.7f + i * 0.7f, 2.26f, 0.3f, 0.36f, 0.06f, i % 2 ? pink : mint);  // candy stripes
  for (int sd = -1; sd <= 1; sd += 2) {
    m.rbox(sd * 1.12f, 1.85f, -0.4f, 0.05f, 0.9f, 1.8f, 0.04f, C(120, 190, 230));  // serving window
    m.rbox(sd * 1.2f, 2.35f, -0.4f, 0.4f, 0.12f, 2.0f, 0.04f, pink);                // awning
    for (int w = 0; w < 4; w++) m.rbox(sd * 1.38f, 2.25f, -1.1f + w * 0.55f, 0.04f, 0.3f, 0.26f, 0.02f, w % 2 ? cream : mint);
    for (int ax = -1; ax <= 1; ax += 2) {
      Xf wf = f * Xf::T(sd * 1.1f, 0.5f, ax * 1.5f + (ax > 0 ? 0.6f : 0.f));
      M wm{c.g, wf, 0, Mode::Soft};
      wm.cyl(sd * 0.0f, 0, 0, 0.5f, 0.28f, 0.5f, C(40, 40, 50), 0, PI_F * 0.5f);
      wm.cyl(sd * 0.14f, 0, 0, 0.26f, 0.06f, 0.26f, C(225, 225, 235), 0, PI_F * 0.5f);
    }
  }
  m.rbox(0, 1.55f, 2.9f, 1.8f, 0.55f, 0.1f, 0.05f, C(120, 190, 230));             // windscreen
  m.sph(-0.55f, 0.75f, 2.88f, 0.17f, C(255, 245, 160)); m.sph(0.55f, 0.75f, 2.88f, 0.17f, C(255, 245, 160));
  // the big cone on the roof, leaning on a swirl of ice cream
  m.cone(0, 3.3f, -0.4f, 0.55f, 1.2f, 0.55f, C(235, 170, 80), PI_F);
  m.sph(0, 3.95f, -0.4f, 0.62f, 0.5f, 0.62f, pink);
  m.sph(0, 4.45f, -0.4f, 0.45f, 0.4f, 0.45f, C(255, 250, 240));
  m.sph(0, 4.8f, -0.4f, 0.18f, 0.18f, 0.18f, C(240, 50, 70));
  // speaker with sound notes: cheerful and slightly menacing eyes on the front
  for (int sd = -1; sd <= 1; sd += 2) {
    m.sph(sd * 0.5f, 1.85f, 2.96f, 0.26f, 0.3f, 0.09f, C(255, 255, 255));
    m.sph(sd * 0.5f + std::sin(b.t * 2.f) * 0.06f, 1.85f, 3.03f, 0.1f, C(10, 10, 14));
  }
}

static void drawScoop(DrawCtx& c, const Big& b) {
  Color cols[3] = {C(255, 150, 200), C(250, 235, 170), C(150, 235, 215)};
  Color col = cols[std::clamp(b.state, 0, 2)];
  Xf f = Xf::T(b.pos.x, b.pos.y, b.pos.z) * Xf::RY(b.yaw) * Xf::RX(b.t * 0.f);
  M m{c.g, f, 0, Mode::Soft};
  m.sph(0, 0, 0, 0.5f, 0.45f, 0.5f, col);
  m.sph(0, 0.1f, 0, 0.37f, 0.14f, 0.37f, mixcol(col, C(255, 255, 255), 0.5f));
  m.sph(0.1f, 0.5f, 0.05f, 0.1f, C(240, 50, 70));
  m.cone(0, -0.55f, 0, 0.3f, 0.7f, 0.3f, C(235, 170, 80), PI_F);
  shadowBlob(c, V3{b.pos.x, 0, b.pos.z}, 0.5f, 0.35f);
}

// ------------------------------------------------------------------------------------------------------------- goo (dropped ice cream)
static void drawGoo(DrawCtx& c, const Zone& z) {
  Color cols[3] = {C(255, 150, 200), C(250, 235, 170), C(150, 235, 215)};
  Color col = cols[((z.seed % 3) + 3) % 3];
  float fade = std::clamp((z.life - z.age) / 3.f, 0.f, 1.f);
  float rr = z.r * std::min(1.f, z.grow) * (0.7f + 0.3f * fade);
  c.g.add(P_DISC, Xf::T(z.pos.x, 0.08f, z.pos.z) * Xf::S(rr, 1, rr), col, Mode::Soft, 0.95f);
  c.g.add(P_SPHERE, Xf::T(z.pos.x, 0.18f, z.pos.z) * Xf::S(rr * 0.55f, 0.22f * fade + 0.02f, rr * 0.55f), mixcol(col, C(255, 255, 255), 0.35f), Mode::Soft);
  for (int i = 0; i < 4; i++) {
    float a = hashf(z.seed * 13 + i) * 6.28f;
    c.g.add(P_SPHERE, Xf::T(z.pos.x + std::cos(a) * rr * 0.8f, 0.1f, z.pos.z + std::sin(a) * rr * 0.8f) * Xf::S(rr * 0.2f, 0.08f, rr * 0.2f), col, Mode::Soft);
  }
}

// ------------------------------------------------------------------------------------------------------------- entry
void drawChaosProps(DrawCtx& c, const Game& g) {
  for (const Zone& z : g.zones) {
    if (!z.alive) continue;
    if (distXZ(z.pos, c.cam) > 90.f) continue;
    if (z.k == ZoneKind::Foam) drawFoam(c, z);
    else if (z.k == ZoneKind::Goo) drawGoo(c, z);
    else drawTrampoline(c, z);
  }
  for (const Big& b : g.bigs) {
    if (!b.alive || distXZ(b.pos, c.cam) > 110.f) continue;
    switch (b.k) {
      case BigKind::Duck: drawDuck(c, b); break;
      case BigKind::Washer: drawWasher(c, b); break;
      case BigKind::Magnet: drawMagnet(c, b); break;
      case BigKind::Van: drawVan(c, b); break;
      case BigKind::Scoop: drawScoop(c, b); break;
      default: break;
    }
  }
}

}  // namespace cc
