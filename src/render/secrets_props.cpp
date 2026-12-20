// Secrets, drawing. Every scene is a little diorama in a frame of about 1.1 m radius (floor at y = 0, facing +z = the camera) and is only
// drawn near the camera. Nothing here touches the simulation; the little people look at the nearest player.
#include "render/secrets_props.hpp"
#include "sim/secrets.hpp"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color kSkin = C(255, 206, 170), kWhite = C(250, 250, 248), kInk = C(40, 36, 46), kRed = C(230, 60, 60), kGold = C(255, 205, 50), kDirtC = C(104, 70, 46);

struct Sx {
  DrawCtx& c; Xf b; float t = 0, near = 0, act = -1, lx = 0, ly = 0, lyaw = 0, sc = 1; int used = 0; V3 look{};
  Sx at(const Xf& x) const { Sx r = *this; r.b = b * x; return r; }
  Sx at(float x, float y, float z) const { return at(Xf::T(x, y, z)); }
  void add(int mesh, const Xf& x, Color col, Mode m = Mode::Toon, float ex = 0) const { c.g.add(mesh, b * x, col, m, ex); }
  void sph(float x, float y, float z, float sx, float sy, float sz, Color col) const { add(P_SPHERE, Xf::T(x, y, z) * Xf::S(sx, sy, sz), col); }
  void sph(float x, float y, float z, float s, Color col) const { sph(x, y, z, s, s, s, col); }
  void box(float x, float y, float z, float sx, float sy, float sz, Color col, float yaw = 0, float rz = 0) const { add(P_BOX, Xf::T(x, y, z) * Xf::RY(yaw) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void rbx(float x, float y, float z, float sx, float sy, float sz, Color col, float yaw = 0, int mat = 0) const { add(c.g.rbox(0.12f, 0.12f, 0.12f), Xf::T(x, y, z) * Xf::RY(yaw) * Xf::S(sx, sy, sz), col, Mode::Toon, exOf(0, mat)); }
  void cyl(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0) const { add(P_CYL, Xf::T(x, y, z) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void cone(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0) const { add(P_CONE, Xf::T(x, y, z) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void cap(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0, float ry = 0) const { add(P_CAPSULE, Xf::T(x, y, z) * Xf::RY(ry) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void dome(float x, float y, float z, float sx, float sy, float sz, Color col) const { add(P_DOME, Xf::T(x, y, z) * Xf::S(sx, sy, sz), col); }
  void tor(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0) const { add(P_TORUS, Xf::T(x, y, z) * Xf::RX(rx) * Xf::S(sx, sy, sz), col); }
  void disc(float x, float y, float z, float d, Color col, Mode m = Mode::Lit) const { add(P_DISC, Xf::T(x, y, z) * Xf::S(d, 1, d), col, m); }
  void eyes(float x, float y, float z, float r, float sp, float blink = 0.f) const { drawEyes(c.g, b * Xf::T(x, y, z), r, sp, V2{lx, ly}, V2{lx * 0.8f, ly}, blink); }
  void glow(float x, float y, float z, float size, Color col, float a) const { drawBillboard(c, b.apply(V3{x, y, z}), size * sc, col, Mode::Add, a); }
  float blink(float seed = 0) const { return std::fmod(t * 0.9f + seed * 1.7f, 4.f) > 3.85f ? 1.f : 0.f; }
};
static float osc(const Sx& s, float f, float ph = 0) { return std::sin(s.t * f + ph); }
static float bob(const Sx& s, float f, float ph = 0) { return std::max(0.f, std::sin(s.t * f + ph)); }

static void note(const Sx& s, float x, float y, float z, Color col) { s.sph(x, y, z, 0.13f, 0.1f, 0.1f, col); s.box(x + 0.055f, y + 0.12f, z, 0.03f, 0.24f, 0.03f, col); }
static void notes(const Sx& s, float x, float y, float z, float t) {      // a few notes rising and fading away
  for (int i = 0; i < 3; i++) { const float u = std::fmod(t * 0.5f + i * 0.33f, 1.f); note(s.at(0, u * 0.8f, 0), x + std::sin(i * 2.f + t) * 0.15f + i * 0.12f - 0.1f, y, z, i % 2 ? C(255, 120, 200) : C(90, 200, 255)); }
}
static void stage(const Sx& s, Color floor, float d = 2.3f) {
  s.disc(0, 0.085f, 0, d * 1.1f, C(88, 60, 40)); s.disc(0, 0.1f, 0, d, floor);
}
static void gnome(const Sx& s, Color coat, Color hat, float nod = 0.f, float arm = 0.f) {
  const Sx n = s.at(Xf::RZ(nod));
  n.add(P_CONE, Xf::T(0, 0.3f, 0) * Xf::S(0.6f, 0.75f, 0.6f), coat); n.sph(0, 0.66f, 0, 0.4f, kSkin);
  n.sph(0, 0.54f, 0.12f, 0.38f, 0.42f, 0.28f, kWhite); n.cone(0, 1.06f, -0.02f, 0.44f, 0.7f, 0.44f, hat); n.sph(0, 0.65f, 0.22f, 0.12f, C(255, 150, 130));
  for (int k = -1; k <= 1; k += 2) n.sph(k * 0.3f, 0.34f + arm * 0.3f * (k > 0), 0.1f, 0.2f, 0.2f, 0.2f, kSkin);
  n.eyes(0, 0.74f, 0.17f, 0.06f, 0.07f, s.blink(coat.r));
}
// round little animal: body, head, ears, nose. ear: 1 round, 2 pointed, 3 long
static void critter(const Sx& s, Color body, Color belly, float sz, int ear, Color nose, float blink = 0.f) {
  s.sph(0, 0.4f * sz, 0, 0.75f * sz, 0.7f * sz, 0.7f * sz, body); s.sph(0, 0.36f * sz, 0.16f * sz, 0.5f * sz, 0.5f * sz, 0.4f * sz, belly);
  s.sph(0, 0.88f * sz, 0.1f * sz, 0.62f * sz, 0.52f * sz, 0.52f * sz, body);
  for (int k = -1; k <= 1; k += 2) {
    if (ear == 1) s.sph(k * 0.24f * sz, 1.17f * sz, 0.04f * sz, 0.22f * sz, body);
    else if (ear == 2) s.cone(k * 0.2f * sz, 1.2f * sz, 0.04f * sz, 0.2f * sz, 0.3f * sz, 0.14f * sz, body, 0, -k * 0.2f);
    else if (ear == 3) s.cap(k * 0.14f * sz, 1.4f * sz, 0.0f, 0.12f * sz, 0.6f * sz, 0.1f * sz, body, 0, -k * 0.15f);
  }
  s.sph(0, 0.84f * sz, 0.38f * sz, 0.12f * sz, 0.09f * sz, 0.08f * sz, nose);
  s.eyes(0, 0.97f * sz, 0.31f * sz, 0.085f * sz, 0.11f * sz, blink);
}
static void cat(const Sx& s, Color col, Color lo, float tail) {
  s.sph(0, 0.3f, 0, 0.62f, 0.6f, 0.85f, col); s.sph(0, 0.28f, 0.2f, 0.42f, 0.46f, 0.55f, lo); s.sph(0, 0.72f, 0.3f, 0.6f, 0.5f, 0.5f, col);
  for (int k = -1; k <= 1; k += 2) s.cone(k * 0.19f, 1.0f, 0.28f, 0.2f, 0.26f, 0.14f, col, 0, -k * 0.2f);
  s.sph(0, 0.66f, 0.55f, 0.09f, 0.07f, 0.06f, C(255, 120, 140));
  s.cap(0, 0.35f, -0.38f, 0.14f, 0.95f, 0.14f, col, -0.5f, tail);
  s.eyes(0, 0.8f, 0.5f, 0.12f, 0.13f, s.blink(1));
}
static void arm(const Sx& s, float x, float y, float z, float ang, Color col, float len = 0.35f) { s.cap(x, y, z, 0.1f, len, 0.1f, col, 0, ang); }

// ---------------------------------------------------------------------------------------------------------------------------------
static void sGnomeClub(const Sx& s) {
  stage(s, C(150, 110, 70));
  s.cyl(0, 0.28f, 0, 0.75f, 0.5f, 0.75f, C(150, 104, 62));
  for (int i = 0; i < 5; i++) s.box(-0.2f + i * 0.1f, 0.55f + i * 0.004f, (i % 2) * 0.16f - 0.08f, 0.13f, 0.015f, 0.18f, kWhite, i * 0.8f);
  s.sph(0.15f, 0.62f, 0.05f, 0.14f, C(255, 205, 40));
  for (int i = 0; i < 3; i++) {
    const float a = i * 2.094f + 0.5f; const Color coat = i == 0 ? C(70, 130, 220) : (i == 1 ? C(90, 180, 90) : C(230, 170, 60));
    gnome(s.at(Xf::T(std::sin(a) * 0.85f, 0.05f, std::cos(a) * 0.85f) * Xf::RY(a + PI_F)), coat, kRed, osc(s, 2.3f + s.near * 3.f, i * 2.f) * 0.08f, s.near > 0.5f ? bob(s, 6.f, i) : 0.f);
  }
  s.glow(0, 1.3f, 0, 0.8f, C(255, 220, 140), 0.25f);
}
static void sCatUnderCar(const Sx& s) {
  stage(s, C(150, 140, 126));
  for (int i = 0; i < 3; i++) s.disc(0.2f - i * 0.25f, 0.06f, 0.5f - i * 0.7f, 0.7f - i * 0.15f, C(44, 38, 42));
  cat(s.at(Xf::RY(0.3f)), C(240, 160, 80), C(255, 235, 205), osc(s, 3.f) * 0.5f);
  if (s.near < 0.5f) for (int i = 0; i < 3; i++) { const float u = std::fmod(s.t * 0.4f + i * 0.33f, 1.f); s.sph(0.55f + u * 0.3f, 1.1f + u * 0.5f, 0.2f, 0.1f + 0.1f * i, C(200, 220, 255)); }
  else s.sph(0.55f, 1.2f + osc(s, 5.f) * 0.05f, 0.2f, 0.2f, C(255, 110, 150));
}
static void sMole(const Sx& s) {
  stage(s, C(120, 84, 56));
  const float ph = std::fmod(s.t * 0.4f, 1.f), up = s.near > 0.5f ? 1.f : smooth(sat((ph - 0.1f) * 5.f)) * (1.f - smooth(sat((ph - 0.78f) * 8.f)));
  const Sx b = s.at(0, -0.75f + 0.95f * up, 0);
  b.cap(0, 0.2f, 0, 0.72f, 1.1f, 0.66f, C(96, 78, 84)); b.sph(0, 0.44f, 0.36f, 0.34f, 0.26f, 0.34f, C(214, 170, 150)); b.sph(0, 0.5f, 0.54f, 0.17f, C(255, 120, 140));
  for (int k = -1; k <= 1; k += 2) b.sph(k * 0.34f, 0.12f, 0.34f, 0.24f, 0.14f, 0.26f, C(236, 170, 160));
  b.eyes(0, 0.66f, 0.25f, 0.06f, 0.1f, s.blink(2)); b.dome(0, 0.74f, -0.02f, 0.74f, 0.5f, 0.7f, kGold); b.cyl(0, 0.73f, 0.06f, 0.86f, 0.06f, 0.86f, kGold);
  s.sph(0.75f, 0.1f, 0.3f, 0.5f, 0.3f, 0.5f, kDirtC); s.sph(-0.7f, 0.1f, -0.2f, 0.4f, 0.25f, 0.4f, kDirtC);
}
static void sDisco(const Sx& s) {
  stage(s, C(40, 30, 70));
  for (int i = 0; i < 9; i++) { const float k = std::fmod(s.t * 2.f + i * 0.7f, 3.f); s.box(-0.7f + (i % 3) * 0.7f, 0.07f, -0.7f + (i / 3) * 0.7f, 0.66f, 0.04f, 0.66f, k < 1 ? C(255, 80, 160) : (k < 2 ? C(80, 220, 255) : C(255, 230, 80)), 0, 0); }
  s.cap(0, 1.7f, 0, 0.02f, 1.2f, 0.02f, C(200, 200, 200)); const Sx ball = s.at(0, 1.25f, 0);
  ball.add(P_SPHERE, Xf::RY(s.t * 1.5f) * Xf::S(0.55f), C(235, 240, 250), Mode::Toon, exOf(0, MAT_METAL));
  for (int i = 0; i < 6; i++) { const float a = s.t * 2.f + i * 1.05f; s.glow(std::sin(a) * 0.9f, 0.8f + std::sin(a * 1.3f) * 0.4f, std::cos(a) * 0.9f, 0.35f, C(255, 255, 255), 0.9f); }
  for (int i = 0; i < 3; i++) { const float a = i * 2.094f; gnome(s.at(Xf::T(std::sin(a) * 0.65f, 0.08f + bob(s, 7.f, i) * 0.12f, std::cos(a) * 0.65f - 0.1f) * Xf::RY(a + PI_F)), C(255, 90 + i * 50, 200 - i * 60), C(80, 220, 255), osc(s, 7.f, i) * 0.12f, bob(s, 7.f, i * 2) + 0.3f); }
}
static void sGym(const Sx& s) {
  stage(s, C(90, 100, 110)); s.box(0, 0.95f, -0.95f, 1.6f, 1.1f, 0.05f, C(170, 215, 245)); s.box(0, 0.95f, -0.97f, 1.7f, 1.2f, 0.04f, C(150, 100, 60));        // mirror
  const float lift = 0.5f + 0.5f * osc(s, 2.2f), by = 0.55f + lift * 0.75f;
  gnome(s.at(0, 0, 0.05f), C(255, 120, 60), C(255, 240, 60), 0.f, 1.f);
  s.cap(0, by, 0.3f, 0.06f, 1.7f, 0.06f, C(70, 70, 76), 0, PI_F * 0.5f); s.cap(0, by, 0.3f, 0.2f, 1.2f, 0.2f, C(190, 110, 70), 0, PI_F * 0.5f);   // the bar is a sausage
  for (int k = -1; k <= 1; k += 2) s.cyl(k * 0.82f, by, 0.3f, 0.5f, 0.1f, 0.5f, C(50, 50, 56), 0, PI_F * 0.5f);
  for (int i = 0; i < 3; i++) { const float u = std::fmod(s.t * 0.9f + i * 0.33f, 1.f); s.sph(0.3f + i * 0.08f, 1.2f - u * 0.5f, 0.3f, 0.07f, 0.1f, 0.07f, C(150, 210, 255)); }
  s.box(0.8f, 0.2f, 0.5f, 0.3f, 0.4f, 0.3f, C(220, 80, 80));
}
static void sBath(const Sx& s) {
  stage(s, C(200, 230, 240)); s.rbx(0, 0.38f, 0, 1.7f, 0.76f, 0.95f, kWhite, 0, MAT_GLOSS); s.rbx(0, 0.62f, 0.02f, 1.5f, 0.2f, 0.78f, C(120, 200, 255));
  for (int k = -1; k <= 1; k += 2) for (int j = -1; j <= 1; j += 2) s.sph(k * 0.7f, 0.04f, j * 0.35f, 0.16f, C(210, 180, 80));
  for (int i = 0; i < 7; i++) { const float u = std::fmod(s.t * 0.3f + i * 0.14f, 1.f); s.sph(-0.5f + i * 0.17f, 0.72f + u * 0.5f, 0.1f * std::sin(i * 3.f), 0.1f + 0.08f * (i % 3), C(240, 250, 255)); }
  const Sx m = s.at(0.1f, 0.5f + osc(s, 1.3f) * 0.03f, 0.02f);
  m.sph(0, 0.28f, 0, 0.55f, 0.5f, 0.5f, C(96, 78, 84)); m.sph(0, 0.28f, 0.28f, 0.14f, C(255, 120, 140)); m.eyes(0, 0.42f, 0.2f, 0.05f, 0.1f, s.blink(3));
  m.dome(0, 0.5f, 0, 0.7f, 0.35f, 0.7f, C(120, 200, 255)); m.tor(0, 0.5f, 0, 0.7f, 0.4f, 0.7f, C(160, 225, 255));
  s.sph(-0.55f, 0.85f + osc(s, 2.f) * 0.03f, 0.1f, 0.22f, 0.2f, 0.22f, kGold); s.sph(-0.43f, 0.84f, 0.1f, 0.1f, 0.05f, 0.08f, C(255, 140, 40));
  s.cap(0.85f, 1.15f, -0.5f, 0.07f, 1.4f, 0.07f, C(190, 190, 200)); s.cyl(0.78f, 1.82f, -0.35f, 0.3f, 0.06f, 0.3f, C(190, 190, 200));
  for (int i = 0; i < 4; i++) { const float u = std::fmod(s.t * 1.2f + i * 0.25f, 1.f); s.sph(0.78f, 1.75f - u * 1.1f, -0.35f, 0.05f, 0.09f, 0.05f, C(150, 210, 255)); }
}
static void sMetro(const Sx& s) {
  stage(s, C(120, 120, 130)); s.box(0, 0.12f, -0.55f, 2.1f, 0.2f, 0.7f, C(170, 170, 180)); s.box(0, 0.05f, 0.35f, 2.1f, 0.03f, 0.08f, C(60, 60, 66)); s.box(0, 0.05f, 0.65f, 2.1f, 0.03f, 0.08f, C(60, 60, 66));
  s.cyl(-0.85f, 0.75f, -0.8f, 0.06f, 1.3f, 0.06f, C(80, 80, 90)); s.disc(-0.85f, 1.45f, -0.76f, 0.42f, kRed); s.box(-0.85f, 1.45f, -0.74f, 0.36f, 0.08f, 0.03f, kWhite);
  const float ph = std::fmod(s.t * 0.18f, 1.f); const float x = ph < 0.4f ? lerpf(-3.2f, 0.f, 1.f - sqr(1.f - ph / 0.4f)) : (ph < 0.6f ? 0.f : lerpf(0.f, 3.2f, sqr((ph - 0.6f) / 0.4f)));
  for (int w = 0; w < 3; w++) {
    const Sx k = s.at(x - 0.72f * (w - 1) * 1.0f - 0.0f, 0.2f, 0.5f);
    k.rbx(0, 0.28f, 0, 0.7f, 0.5f, 0.52f, w == 1 ? C(250, 200, 70) : C(70, 130, 220), 0, MAT_GLOSS); k.box(0, 0.12f, 0, 0.7f, 0.06f, 0.54f, C(60, 60, 66));
    for (int m = -1; m <= 1; m += 2) { k.rbx(m * 0.17f, 0.36f, 0.27f, 0.2f, 0.2f, 0.03f, C(200, 235, 255)); k.sph(m * 0.17f, 0.36f, 0.3f, 0.14f, C(170, 160, 150)); k.sph(m * 0.17f, 0.4f, 0.3f, 0.12f, C(255, 190, 190)); k.eyes(m * 0.17f, 0.37f, 0.33f, 0.025f, 0.03f); }
  }
}
static void sPeriscope(const Sx& s) {
  stage(s, C(40, 110, 170)); const float up = 0.55f + 0.45f * smooth(0.5f + 0.5f * osc(s, 0.7f)) + s.near * 0.2f;
  for (int i = 0; i < 4; i++) { const float u = std::fmod(s.t * 0.5f + i * 0.25f, 1.f); s.tor(std::sin(i * 2.f) * 0.5f, 0.06f, std::cos(i * 2.f) * 0.5f, 0.3f * u + 0.1f, 0.2f, 0.3f * u + 0.1f, C(200, 235, 255)); }
  s.cyl(0, up * 0.8f, 0, 0.2f, up * 1.6f, 0.2f, C(70, 80, 90), 0, 0); s.cyl(0, up * 1.6f, 0, 0.26f, 0.12f, 0.26f, C(210, 160, 40));
  const Sx h = s.at(Xf::T(0, up * 1.6f + 0.1f, 0) * Xf::RY(s.lyaw));
  h.rbx(0, 0.15f, 0.12f, 0.32f, 0.3f, 0.5f, C(70, 80, 90)); h.cyl(0, 0.15f, 0.4f, 0.3f, 0.06f, 0.3f, C(210, 160, 40), PI_F * 0.5f, 0);
  for (int k = -1; k <= 1; k += 2) { h.sph(k * 0.1f, 0.15f, 0.42f, 0.16f, kWhite); h.sph(k * 0.1f + std::sin(0.f) * 0.f, 0.15f, 0.5f, 0.09f, kInk); }
}
static void frog(const Sx& s, Color col, float croak) {
  s.sph(0, 0.3f, 0, 0.7f, 0.55f, 0.75f, col); s.sph(0, 0.2f, 0.25f, 0.5f, 0.3f, 0.3f, C(235, 245, 150));
  s.sph(0, 0.5f, 0.28f, 0.55f, 0.28f + croak * 0.1f, 0.4f, col); s.sph(0, 0.4f, 0.4f, 0.4f, 0.04f + croak * 0.14f, 0.1f, C(220, 80, 100));
  s.eyes(0, 0.7f, 0.28f, 0.09f, 0.14f, 0.f);
  for (int k = -1; k <= 1; k += 2) s.sph(k * 0.34f, 0.08f, 0.1f, 0.3f, 0.16f, 0.4f, mulc(col, 0.85f));
}
static void sFrogs(const Sx& s) {
  stage(s, C(70, 140, 90)); s.disc(0, 0.06f, 0, 2.0f, C(60, 170, 90));
  for (int i = 0; i < 3; i++) { const float a = -0.9f + i * 0.9f; const Sx f = s.at(Xf::T(std::sin(a) * 0.85f, 0.06f, 0.1f - std::cos(a) * 0.15f) * Xf::RY(a * 0.7f)); const float cr = bob(s, 6.f, i * 1.7f);
    frog(f.at(0, 0, 0), i == 1 ? C(110, 200, 80) : C(70, 170, 70), cr);
    if (i == 0) { f.cyl(0.05f, 0.4f, 0.55f, 0.4f, 0.3f, 0.4f, C(210, 70, 70)); f.cyl(0.05f, 0.56f, 0.55f, 0.42f, 0.03f, 0.42f, kWhite); }               // drum
    if (i == 1) { f.cone(0.3f, 0.75f, 0.45f, 0.14f, 0.6f, 0.14f, kGold, -1.3f, 0.f); f.sph(0.3f, 0.95f, 0.8f, 0.3f, 0.3f, 0.12f, kGold); }           // trumpet
    if (i == 2) { f.rbx(0.35f, 0.5f, 0.35f, 0.3f, 0.4f, 0.1f, C(200, 120, 60), 0.4f); f.cap(0.15f, 0.55f, 0.45f, 0.03f, 0.7f, 0.03f, kInk, 0, 1.1f); }   // violin
  }
  const Sx cf = s.at(0, 0.06f, -0.55f); frog(cf, C(60, 150, 200), bob(s, 3.f)); cf.cone(0, 0.75f, 0.1f, 0.3f, 0.3f, 0.3f, kInk); cf.sph(0.2f, 0.85f, 0.05f, 0.12f, kRed);
  cf.cap(0.45f, 0.62f + osc(s, 5.f) * 0.15f, 0.2f, 0.03f, 0.55f, 0.03f, kWhite, 0, 0.5f + osc(s, 5.f) * 0.5f);
  notes(s, -0.3f, 1.0f, 0.2f, s.t);
}
static void duck(const Sx& s, float sip, bool hat) {
  s.sph(0, 0.35f, 0, 0.7f, 0.55f, 0.85f, C(255, 220, 60)); s.sph(0, 0.3f, -0.4f, 0.28f, 0.25f, 0.3f, C(255, 200, 40));
  const Sx h = s.at(Xf::T(0, 0.72f, 0.2f) * Xf::RX(sip * 0.6f)); h.sph(0, 0.1f, 0, 0.46f, C(255, 224, 70)); h.sph(0, 0.04f, 0.26f, 0.3f, 0.12f, 0.22f, C(255, 140, 40)); h.eyes(0, 0.18f, 0.18f, 0.05f, 0.1f, s.blink(4));
  if (hat) { h.cyl(0, 0.36f, 0, 0.5f, 0.04f, 0.5f, C(240, 100, 150)); h.sph(0.1f, 0.42f, 0, 0.15f, C(255, 255, 255)); }
}
static void sDucks(const Sx& s) {
  stage(s, C(150, 200, 120)); s.cyl(0, 0.38f, 0, 0.9f, 0.05f, 0.9f, C(250, 245, 235)); s.cyl(0, 0.2f, 0, 0.12f, 0.4f, 0.12f, C(200, 150, 100)); s.cyl(0, 0.03f, 0, 0.5f, 0.05f, 0.5f, C(200, 150, 100));
  s.sph(0, 0.55f, 0, 0.28f, 0.2f, 0.28f, C(120, 160, 230)); s.sph(0.17f, 0.57f, 0, 0.12f, 0.08f, 0.08f, C(120, 160, 230)); s.cone(0, 0.7f, 0, 0.08f, 0.1f, 0.08f, C(120, 160, 230));
  for (int k = 0; k < 2; k++) { s.cyl(-0.35f + k * 0.7f, 0.45f, 0.25f, 0.18f, 0.1f, 0.18f, kWhite); s.cyl(-0.35f + k * 0.7f, 0.5f, 0.25f, 0.13f, 0.02f, 0.13f, C(120, 70, 40)); }
  s.cyl(0.3f, 0.5f, -0.2f, 0.3f, 0.16f, 0.3f, C(255, 190, 220)); s.sph(0.3f, 0.62f, -0.2f, 0.08f, kRed);
  for (int i = 0; i < 3; i++) { const float a = 2.2f + i * 2.1f; duck(s.at(Xf::T(std::sin(a) * 0.95f, 0.02f, std::cos(a) * 0.95f) * Xf::RY(a + PI_F) * Xf::S(0.8f)), bob(s, 1.6f, i * 2.f), i == 1); }
}
static void sRaccoon(const Sx& s) {
  stage(s, C(190, 190, 200)); s.rbx(0, 0.45f, -0.35f, 1.9f, 0.1f, 0.7f, C(130, 100, 70)); s.box(-0.8f, 0.2f, -0.35f, 0.1f, 0.4f, 0.6f, C(100, 80, 60)); s.box(0.8f, 0.2f, -0.35f, 0.1f, 0.4f, 0.6f, C(100, 80, 60));
  s.rbx(0.5f, 0.62f, -0.4f, 0.5f, 0.24f, 0.4f, C(210, 210, 215)); s.box(0.5f, 0.76f, -0.2f, 0.4f, 0.03f, 0.2f, C(60, 60, 70));       // printer
  const float p = std::fmod(s.t * 0.4f, 1.f); s.box(0.5f, 0.85f + p * 0.2f, -0.45f, 0.3f, 0.3f * p + 0.04f, 0.01f, kWhite);
  s.rbx(-0.45f, 0.65f, -0.4f, 0.4f, 0.22f, 0.04f, C(60, 70, 90)); s.box(-0.45f, 0.5f, -0.4f, 0.14f, 0.1f, 0.14f, C(80, 80, 90));      // laptop
  for (int k = 0; k < 2; k++) {
    const Sx r = s.at(Xf::T(-0.45f + k * 0.9f, 0, 0.35f) * Xf::RY(k ? -0.4f : 0.4f));
    critter(r, C(130, 130, 140), C(200, 200, 205), 0.95f, 1, kInk, s.blink(k));
    r.box(0, 0.9f, 0.34f, 0.5f, 0.12f, 0.02f, kInk, 0, 0); r.sph(0.0f, 0.6f, 0.34f, 0.12f, 0.2f, 0.06f, k ? kRed : C(60, 120, 230));      // mask and tie
    r.cap(0, 0.3f, -0.4f, 0.2f, 0.7f, 0.2f, C(130, 130, 140), -1.0f, 0.f); for (int q = 0; q < 3; q++) r.sph(0, 0.45f + q * 0.14f, -0.55f - q * 0.14f, 0.23f, 0.1f, 0.2f, kInk);
  }
}
static void sCatBoss(const Sx& s) {
  stage(s, C(130, 60, 60));
  for (int i = 0; i < 14; i++) { const float a = i * 0.9f; s.cap(std::sin(a) * (0.55f + (i % 3) * 0.1f), 0.2f + (i % 4) * 0.2f, -0.2f + std::cos(a) * 0.35f, 0.2f, 0.7f, 0.2f, i % 3 == 0 ? C(240, 90, 90) : (i % 3 == 1 ? C(90, 180, 240) : C(250, 220, 80)), 0, a, a); s.cyl(std::sin(a) * (0.55f + (i % 3) * 0.1f), 0.28f + (i % 4) * 0.2f, -0.2f + std::cos(a) * 0.35f, 0.21f, 0.06f, 0.21f, kWhite, 0, a); }
  s.rbx(0, 1.0f, -0.55f, 1.0f, 1.2f, 0.3f, C(210, 70, 80), 0, 0);
  cat(s.at(0, 0.55f, 0.0f), C(90, 90, 100), C(210, 210, 220), osc(s, 2.5f) * 0.5f);
  s.cone(0, 1.8f, 0.25f, 0.4f, 0.22f, 0.4f, kGold); s.box(0.24f, 0.85f, 0.7f, 0.04f, 0.12f, 0.02f, kRed, 0, 0);
  s.sph(0, 0.88f, 0.67f, 0.2f, 0.12f, 0.08f, kRed);
  for (int k = -1; k <= 1; k += 2) { const Sx m = s.at(Xf::T(k * 0.85f, 0, 0.35f)); critter(m, C(210, 200, 190), C(250, 235, 230), 0.55f, 1, C(255, 150, 150), s.blink(k)); m.box(0, 0.9f, 0.1f, 0.02f, 0.4f, 0.02f, kInk, 0, 0); }
}
static void sWorm(const Sx& s) {
  stage(s, C(190, 140, 90)); s.cyl(0.35f, 0.12f, 0.15f, 1.3f, 0.05f, 1.3f, kWhite); s.cyl(0.35f, 0.15f, 0.15f, 1.0f, 0.03f, 1.0f, C(230, 235, 245));
  Xf f = Xf::T(-0.6f, 0.2f, -0.4f);
  for (int i = 0; i < 10; i++) { const float a = std::sin(s.t * 3.f - i * 0.5f) * 0.25f; f = f * Xf::RZ(0.2f + a * 0.5f) * Xf::T(0, 0.14f, 0); s.sph(f.t.x, f.t.y, f.t.z, 0.26f - i * 0.006f, 0.18f, 0.26f, i % 2 ? C(240, 140, 150) : C(250, 160, 170)); }
  const V3 hd = f.t; s.sph(hd.x + 0.05f, hd.y + 0.08f, hd.z + 0.05f, 0.34f, C(250, 160, 170)); s.eyes(hd.x + 0.05f, hd.y + 0.15f, hd.z + 0.3f, 0.06f, 0.09f, s.blink(5));
  s.cone(hd.x + 0.05f, hd.y + 0.42f, hd.z, 0.4f, 0.28f, 0.4f, kWhite);
  for (int i = 0; i < 16; i++) s.sph(0.15f + i * 0.04f + std::sin(s.t * 2.f + i) * 0.03f, 0.2f + 0.05f * std::sin(i * 0.9f + s.t * 3.f), 0.05f + std::cos(i * 0.5f) * 0.3f, 0.2f, 0.1f, 0.2f, C(250, 220, 120));
  for (int i = 0; i < 14; i++) s.cap(-0.1f + i * 0.07f, 0.3f + i * 0.05f, 0.15f, 0.06f, 0.35f, 0.06f, C(250, 215, 110), 0, 1.2f + std::sin(s.t * 4.f + i) * 0.4f);                // the very long spaghetti
  s.sph(0.35f, 0.32f, 0.15f, 0.3f, C(200, 60, 50));
}
static void sDragon(const Sx& s) {
  stage(s, C(110, 90, 70));
  const Color g = C(90, 200, 120);
  s.sph(0, 0.5f, 0, 0.8f, 0.8f, 0.7f, g); s.sph(0, 0.45f, 0.24f, 0.5f, 0.55f, 0.3f, C(250, 230, 150)); s.sph(0, 1.0f, 0.15f, 0.55f, 0.5f, 0.5f, g); s.sph(0, 0.93f, 0.42f, 0.3f, 0.2f, 0.25f, g);
  for (int k = -1; k <= 1; k += 2) { s.cone(k * 0.2f, 1.35f, 0.1f, 0.12f, 0.3f, 0.12f, C(250, 230, 150), 0, -k * 0.3f); s.sph(k * 0.5f, 0.85f, -0.15f + osc(s, 7.f) * 0.05f, 0.35f, 0.08f, 0.45f, C(70, 170, 200)); s.sph(k * 0.07f, 0.95f, 0.55f, 0.04f, kInk); }
  s.eyes(0, 1.1f, 0.38f, 0.09f, 0.12f, s.blink(6)); s.cap(0, 0.2f, -0.55f, 0.2f, 0.8f, 0.2f, g, 1.3f, 0.2f); for (int i = 0; i < 4; i++) s.cone(0, 0.75f - i * 0.15f, -0.4f - i * 0.1f, 0.12f, 0.15f, 0.12f, C(250, 120, 80), -0.3f);
  s.cap(0.55f, 0.55f, 0.55f, 0.04f, 1.1f, 0.04f, C(130, 90, 60), 0.0f, -0.8f); s.sph(0.82f, 0.92f, 0.55f, 0.16f, 0.16f, 0.2f, C(255, 245, 240));          // marshmallow on a stick
  s.cone(0.82f, 0.2f, 0.7f, 0.5f, 0.6f, 0.5f, C(255, 120, 40), 0, 0);
  s.glow(0.82f, 0.45f, 0.7f, 1.1f + osc(s, 15.f) * 0.1f, C(255, 190, 80), 0.7f);
  if (s.act >= 0 && s.act < 1.f) for (int i = 0; i < 6; i++) s.sph(0.1f * i, 1.0f + s.act * 0.8f + i * 0.1f, 0.7f + i * 0.1f, 0.2f + 0.1f * i, C(220, 220, 220));
}
static void sPenguins(const Sx& s) {
  stage(s, C(200, 230, 245)); s.rbx(0, 0.7f, -0.7f, 1.7f, 1.4f, 0.7f, C(235, 240, 245), 0, MAT_GLOSS); s.rbx(0, 0.7f, -0.34f, 1.5f, 1.2f, 0.04f, C(170, 225, 255)); s.box(-1.0f, 0.7f, -0.25f, 0.06f, 1.2f, 0.8f, C(215, 220, 225), -0.9f);
  s.glow(0, 0.7f, -0.2f, 2.0f, C(150, 220, 255), 0.3f);
  for (int i = 0; i < 3; i++) {
    const Sx p = s.at(Xf::T(-0.55f + i * 0.55f, 0.05f + bob(s, 3.f, i * 1.3f) * 0.08f, 0.35f));
    p.sph(0, 0.4f, 0, 0.55f, 0.75f, 0.5f, kInk); p.sph(0, 0.36f, 0.12f, 0.4f, 0.6f, 0.34f, kWhite); p.sph(0, 0.88f, 0.05f, 0.4f, kInk); p.cone(0, 0.84f, 0.3f, 0.12f, 0.16f, 0.12f, C(255, 160, 40), PI_F * 0.5f);
    p.eyes(0, 0.92f, 0.22f, 0.05f, 0.08f, s.blink(i)); for (int k = -1; k <= 1; k += 2) p.sph(k * 0.3f, 0.4f, 0, 0.08f, 0.36f, 0.2f, kInk);
    if (i == 1) p.cap(0.35f, 0.4f, 0.2f, 0.12f, 0.35f, 0.08f, C(250, 140, 100), 0, 1.5f);
    p.cone(0, 0.97f, 0, 0.3f, 0.2f, 0.3f, i == 2 ? C(240, 60, 120) : C(60, 120, 230));
  }
  for (int i = 0; i < 5; i++) { const float u = std::fmod(s.t * 0.3f + i * 0.2f, 1.f); s.sph(std::sin(i * 3.f) * 0.7f, 0.15f + u * 0.4f, 0.8f, 0.2f + u * 0.2f, C(225, 245, 255)); }
}
static void sAlien(const Sx& s) {
  stage(s, C(130, 150, 120));
  s.sph(0, 0.5f, 0, 0.55f, 0.75f, 0.5f, C(110, 220, 120)); s.sph(0, 1.0f, 0.05f, 0.62f, 0.55f, 0.55f, C(120, 230, 130));
  s.cap(0.1f, 1.45f, 0, 0.04f, 0.4f, 0.04f, C(110, 220, 120), 0, 0.3f); s.sph(0.2f, 1.7f, 0, 0.12f, C(255, 100, 200));
  for (int k = -1; k <= 1; k += 2) { s.sph(k * 0.2f, 1.05f, 0.25f, 0.2f, 0.3f, 0.12f, kInk); s.sph(k * 0.2f + lerpf(0, k * 0.0f + s.lx * 0.03f, 1), 1.07f + s.ly * 0.03f, 0.31f, 0.07f, kWhite); }
  const float pt = s.act >= 0 && s.act < 6.f ? 1.f : 0.f;
  s.cap(-0.3f, 0.6f, 0.15f, 0.1f, 0.5f, 0.1f, C(110, 220, 120), 0, 0.8f); s.cap(0.35f + pt * 0.2f, 0.7f, 0.15f, 0.1f, 0.5f, 0.1f, C(110, 220, 120), 0, -1.0f - pt * 0.5f);
  const Sx m = s.at(Xf::T(-0.45f, 0.62f, 0.4f) * Xf::RZ(PI_F + osc(s, 1.f) * 0.05f)); m.box(0, 0, 0, 0.5f, 0.5f, 0.02f, C(245, 235, 200));
  for (int i = 0; i < 4; i++) m.box(0, -0.2f + i * 0.13f, 0.012f, 0.4f, 0.015f, 0.01f, C(200, 80, 80), 0, 0.3f * i);
  m.sph(0.1f, 0.05f, 0.02f, 0.1f, kRed);
  s.sph(0.7f, 0.15f, -0.3f, 0.5f, 0.15f, 0.5f, C(170, 175, 190)); s.dome(0.7f, 0.2f, -0.3f, 0.3f, 0.22f, 0.3f, C(180, 230, 255));   // the parked saucer
  for (int i = 0; i < 3; i++) s.sph(0.7f + (i - 1) * 0.18f, 0.12f, -0.1f, 0.06f, C(255, 240, 120));
  note(s, -0.7f, 1.3f + osc(s, 3.f) * 0.05f, 0.3f, C(255, 255, 255));
}
static void sDentist(const Sx& s) {
  stage(s, C(190, 225, 235));
  s.rbx(0, 0.35f, -0.2f, 0.9f, 0.18f, 1.1f, C(80, 150, 220), 0, MAT_GLOSS); s.rbx(0, 0.75f, -0.62f, 0.9f, 0.9f, 0.18f, C(80, 150, 220), 0, 0); s.cyl(0, 0.16f, -0.2f, 0.18f, 0.3f, 0.18f, C(200, 200, 210));
  const Sx t = s.at(0, 0.42f, -0.15f);                   // the patient is a big tooth with a worried face
  t.rbx(0, 0.5f, 0, 0.62f, 0.78f, 0.5f, kWhite, 0, MAT_GLOSS); t.cone(-0.17f, 0.0f, 0, 0.22f, 0.3f, 0.22f, kWhite, PI_F); t.cone(0.17f, 0.0f, 0, 0.22f, 0.3f, 0.22f, kWhite, PI_F);
  t.eyes(0, 0.62f, 0.27f, 0.07f, 0.12f, bob(s, 0.8f) > 0.9f ? 1.f : 0.f); t.cap(0, 0.35f, 0.26f, 0.2f, 0.04f, 0.02f, C(200, 80, 90), 0, 0); t.sph(0.3f, 0.75f, 0.2f, 0.12f, C(150, 210, 255));
  gnome(s.at(Xf::T(0.75f, 0, 0.35f) * Xf::RY(-0.9f)), C(255, 255, 255), C(60, 200, 190), osc(s, 3.f) * 0.04f, 1.f); s.cap(0.45f, 0.75f, 0.28f, 0.03f, 0.5f, 0.03f, C(190, 190, 200), 0, 0.9f);
  s.sph(0.3f, 0.95f + bob(s, 9.f) * 0.02f, 0.15f, 0.12f, C(200, 200, 215)); s.glow(0.75f, 1.2f, 0.55f, 0.5f, C(255, 255, 200), 0.6f);
  s.cap(-0.75f, 1.1f, -0.2f, 0.03f, 1.1f, 0.03f, C(150, 150, 160)); s.sph(-0.75f, 1.7f, -0.2f, 0.4f, 0.12f, 0.4f, C(250, 250, 200)); s.glow(-0.75f, 1.6f, -0.2f, 1.0f, C(255, 255, 220), 0.4f);
}
static void sMuseum(const Sx& s) {
  stage(s, C(190, 170, 140));
  const Color col[3] = {C(240, 90, 90), C(80, 160, 240), C(250, 210, 70)};
  for (int i = 0; i < 3; i++) {
    const float x = -0.7f + i * 0.7f; s.rbx(x, 0.25f, 0.05f, 0.4f, 0.5f, 0.4f, C(235, 230, 220)); s.cap(x, 0.75f + osc(s, 2.f, i) * 0.02f, 0.05f, 0.2f, 0.4f, 0.2f, col[i], 0, 0.3f); s.cap(x + 0.1f, 0.55f, 0.05f, 0.2f, 0.2f, 0.2f, col[i], 0, 1.57f);
    s.add(P_SPHERE, Xf::T(x, 0.8f, 0.05f) * Xf::S(0.55f, 0.7f, 0.55f), C(190, 230, 255, 120), Mode::Glass);
    for (int j = 0; j < 3; j++) s.box(x - 0.1f + j * 0.1f, 0.86f, 0.05f, 0.04f, 0.04f, 0.04f, mixcol(col[i], kWhite, 0.5f));
  }
  s.rbx(0, 1.15f, -0.85f, 1.8f, 0.9f, 0.05f, C(150, 100, 70)); s.rbx(0, 1.15f, -0.82f, 1.6f, 0.72f, 0.03f, C(250, 245, 235)); s.cap(0, 1.15f, -0.78f, 0.3f, 0.5f, 0.1f, C(240, 90, 90), 0, 1.1f);
  for (int k = -1; k <= 1; k += 2) { s.cyl(k * 1.0f, 0.3f, 0.7f, 0.08f, 0.6f, 0.08f, kGold); s.sph(k * 1.0f, 0.62f, 0.7f, 0.12f, kGold); }
  s.cap(0, 0.5f, 0.7f, 0.04f, 2.0f, 0.04f, kRed, 0, PI_F * 0.5f);
  const Sx m = s.at(Xf::T(0.2f, 0, 0.65f) * Xf::RY(0.2f)); critter(m, C(170, 170, 180), C(230, 230, 235), 0.65f, 1, C(255, 150, 160), s.blink(1)); m.tor(0.09f, 0.65f, 0.28f, 0.14f, 0.14f, 0.14f, kGold, 0);
}
static void sSnack(const Sx& s) {
  stage(s, C(140, 140, 150)); s.rbx(0, 0.75f, -0.2f, 1.2f, 1.5f, 0.8f, C(230, 70, 70), 0, MAT_GLOSS); s.rbx(-0.15f, 0.9f, 0.2f, 0.82f, 0.95f, 0.06f, C(30, 40, 50));
  const Color it[5] = {C(255, 220, 90), C(120, 200, 90), C(250, 130, 160), C(120, 170, 250), C(250, 170, 60)};
  for (int r = 0; r < 4; r++) for (int k = 0; k < 4; k++) s.rbx(-0.45f + k * 0.2f, 0.55f + r * 0.22f, 0.17f, 0.15f, 0.16f, 0.1f, it[(r + k) % 5]);
  s.box(0.38f, 1.0f, 0.22f, 0.16f, 0.5f, 0.05f, C(60, 60, 70)); for (int i = 0; i < 3; i++) s.box(0.38f, 0.9f + i * 0.15f, 0.26f, 0.08f, 0.06f, 0.02f, i == (int)(s.t) % 3 ? C(255, 80, 80) : C(100, 100, 110));
  s.box(0.38f, 0.65f, 0.24f, 0.14f, 0.03f, 0.02f, C(20, 20, 24)); s.rbx(-0.15f, 0.18f, 0.25f, 0.8f, 0.2f, 0.2f, C(25, 30, 40));
  const float d = s.act >= 0 ? sat(s.act / 0.8f) : std::fmod(s.t * 0.3f, 1.f); s.rbx(-0.15f, 0.62f - d * 0.4f, 0.2f, 0.15f, 0.2f, 0.1f, it[2]);
  s.glow(0, 1.5f, 0.4f, 0.8f, C(255, 255, 200), 0.3f + 0.2f * osc(s, 10.f));
}
static void sBones(const Sx& s) {
  stage(s, C(240, 220, 160), 2.3f);
  s.rbx(0, 0.28f, 0, 0.8f, 0.12f, 1.8f, C(250, 250, 250)); for (int i = 0; i < 6; i++) s.box(0, 0.35f, -0.75f + i * 0.3f, 0.82f, 0.02f, 0.14f, i % 2 ? C(60, 140, 230) : C(255, 255, 255));
  s.rbx(0, 0.75f, -0.9f, 0.8f, 0.5f, 0.1f, C(250, 250, 250), 0, 0); for (int k = -1; k <= 1; k += 2) { s.cyl(k * 0.35f, 0.14f, 0.7f, 0.07f, 0.28f, 0.07f, C(190, 190, 195)); s.cyl(k * 0.35f, 0.14f, -0.7f, 0.07f, 0.28f, 0.07f, C(190, 190, 195)); }
  const Color bn = C(245, 240, 225); s.sph(0, 0.58f, -0.62f, 0.4f, 0.36f, 0.4f, bn); s.rbx(0, 0.5f, -0.56f, 0.3f, 0.08f, 0.2f, C(40, 40, 50), 0, 0);
  for (int k = -1; k <= 1; k += 2) { s.sph(k * 0.1f, 0.6f, -0.43f, 0.12f, C(30, 30, 40)); s.box(k * 0.1f, 0.62f, -0.4f, 0.16f, 0.05f, 0.03f, C(30, 30, 40)); }
  s.box(0, 0.62f, -0.4f, 0.1f, 0.02f, 0.03f, C(30, 30, 40));
  for (int i = 0; i < 4; i++) s.cap(0, 0.42f, -0.35f + i * 0.14f, 0.07f, 0.55f - i * 0.05f, 0.07f, bn, 0, PI_F * 0.5f);
  s.cap(0, 0.4f, 0.28f, 0.06f, 0.3f, 0.06f, bn, 0, PI_F * 0.5f); s.cap(0, 0.36f, 0.45f, 0.1f, 0.6f, 0.1f, bn, 1.45f, 0); s.cap(0.1f, 0.36f, 0.95f, 0.1f, 0.5f, 0.1f, bn, 1.45f, 0);
  s.cap(0.4f, 0.55f, -0.2f, 0.1f, 0.55f, 0.1f, bn, 0.2f, -0.3f); s.sph(0.6f, 0.75f + osc(s, 2.f) * 0.02f, -0.1f, 0.14f, kWhite);
  s.cyl(0.62f, 0.45f, 0.1f, 0.1f, 0.3f, 0.1f, C(250, 140, 50)); s.cyl(0.62f, 0.6f, 0.1f, 0.14f, 0.04f, 0.14f, C(255, 90, 140)); s.cap(0.62f, 0.78f, 0.1f, 0.03f, 0.3f, 0.03f, C(255, 90, 140), 0, 0.2f);
  s.cap(-0.8f, 0.8f, 0.2f, 0.04f, 1.6f, 0.04f, C(200, 160, 100)); s.cone(-0.8f, 1.5f, 0.2f, 1.2f, 0.4f, 1.2f, C(255, 120, 90)); s.glow(1.0f, 1.7f, 0.2f, 0.9f, C(255, 230, 130), 0.5f);
}
static void sGolf(const Sx& s) {
  stage(s, C(60, 160, 70)); s.disc(0.55f, 0.07f, -0.2f, 0.28f, C(20, 30, 20)); s.cap(0.55f, 0.5f, -0.2f, 0.03f, 0.9f, 0.03f, kWhite); s.box(0.65f, 0.85f, -0.2f, 0.22f, 0.15f, 0.01f, kRed);
  s.tor(0, 0.06f, 0, 2.15f, 0.15f, 2.15f, C(130, 90, 60));
  s.rbx(-0.15f, 0.35f, -0.4f, 0.4f, 0.7f, 0.35f, C(235, 90, 80)); s.cone(-0.15f, 0.82f, -0.4f, 0.55f, 0.3f, 0.5f, C(250, 230, 200));
  const Sx w = s.at(-0.15f, 0.62f, -0.2f); for (int i = 0; i < 4; i++) w.add(P_BOX, Xf::RZ(s.t * 1.5f + i * 1.57f) * Xf::T(0.28f, 0, 0) * Xf::S(0.55f, 0.1f, 0.05f), C(250, 250, 245));
  const float u = std::fmod(s.t * 0.3f, 1.f), bx = lerpf(-0.8f, 0.55f, smooth(u)), bz = lerpf(0.5f, -0.2f, smooth(u)); s.sph(bx, 0.12f + (u > 0.9f ? -(u - 0.9f) * 1.5f : 0.f), bz, 0.14f, kWhite);
  gnome(s.at(Xf::T(-0.8f, 0, 0.7f) * Xf::RY(-0.5f)), C(230, 230, 80), C(60, 160, 60), osc(s, 1.5f) * 0.05f); s.cap(-0.55f, 0.35f, 0.7f, 0.03f, 0.8f, 0.03f, C(90, 90, 100), 0, 0.5f);
}
static void snail(const Sx& s, Color shell, float stretch) {
  s.sph(0, 0.1f, 0, 0.3f, 0.16f, 0.7f + stretch * 0.1f, C(220, 200, 130)); s.sph(0, 0.22f, 0.4f, 0.16f, C(220, 200, 130)); s.eyes(0, 0.4f, 0.45f, 0.035f, 0.05f, 0.f);
  s.sph(0, 0.34f, -0.05f, 0.4f, 0.4f, 0.4f, shell); s.tor(0, 0.34f, -0.05f, 0.34f, 0.3f, 0.34f, mulc(shell, 0.7f), PI_F * 0.5f);
}
static void sSnails(const Sx& s) {
  stage(s, C(120, 170, 90)); s.box(0, 0.06f, -0.2f, 2.0f, 0.02f, 0.02f, kWhite); s.box(0.8f, 0.9f, -0.2f, 0.06f, 1.7f, 0.06f, C(150, 150, 160));
  for (int i = 0; i < 8; i++) s.box(0.7f + (i % 2) * 0.14f, 0.2f + i * 0.2f, -0.2f, 0.14f, 0.14f, 0.02f, (i / 1) % 2 ? kInk : kWhite);
  const float lap = std::fmod(s.t * 0.12f, 1.f); const Color sc[3] = {C(240, 90, 90), C(90, 160, 240), C(250, 200, 70)};
  for (int i = 0; i < 3; i++) { const float p = lap < 0.9f ? lap / 0.9f * (0.92f + (i == (int)(s.t * 0.12f) % 3 ? 0.08f : 0.f) - i * 0.015f) : 0.92f - i * 0.015f; snail(s.at(Xf::T(-0.9f + p * 1.6f, 0.04f, 0.4f - i * 0.45f) * Xf::RY(PI_F * 0.5f) * Xf::S(0.75f)), sc[i], std::sin(s.t * 4.f + i)); }
  const Sx cam = s.at(-0.2f, 0, -0.75f); cam.cap(0, 0.4f, 0, 0.05f, 0.8f, 0.05f, C(80, 80, 90)); cam.rbx(0, 0.85f, 0, 0.4f, 0.28f, 0.28f, C(60, 60, 70)); cam.sph(0, 0.85f, 0.15f, 0.2f, C(120, 160, 200));
  if (lap > 0.88f && lap < 0.94f) s.glow(-0.2f, 0.9f, -0.6f, 1.8f, kWhite, 0.9f);
}
static void chest(const Sx& s, float open, Color wood, bool glowOn) {
  s.rbx(0, 0.25f, 0, 1.0f, 0.5f, 0.6f, wood, 0, MAT_WOOD); s.box(0, 0.5f, 0, 1.02f, 0.04f, 0.62f, kGold);
  const Sx lid = s.at(Xf::T(0, 0.5f, -0.3f) * Xf::RX(-open)); lid.add(P_DOME, Xf::T(0, 0, 0.3f) * Xf::RX(0) * Xf::S(1.0f, 0.5f, 0.62f), wood, Mode::Toon, exOf(0, MAT_WOOD)); lid.box(0, 0.0f, 0.3f, 1.02f, 0.04f, 0.62f, kGold);
  s.sph(0, 0.5f, 0.31f, 0.1f, kGold);
  if (glowOn) s.glow(0, 0.6f, 0, 1.6f, C(255, 220, 120), 0.5f);
}
static void sChests(const Sx& s) {
  stage(s, C(150, 130, 100)); const float op = 1.1f + 0.1f * osc(s, 2.f);
  chest(s.at(0, 0, 0.1f), op, C(150, 90, 50), true);
  const Sx b = s.at(Xf::T(0, 0.4f, 0.1f) * Xf::S(0.55f)); chest(b, op, C(60, 110, 170), false);
  const Sx c3 = b.at(Xf::T(0, 0.4f, 0.0f) * Xf::S(0.55f)); chest(c3, op, C(190, 60, 80), false);
  for (int i = 0; i < 6; i++) s.sph(-0.35f + i * 0.14f, 0.52f + std::sin(i * 2.f) * 0.03f, 0.35f, 0.1f, 0.1f, 0.03f, kGold);
  s.sph(-0.8f, 0.1f, 0.6f, 0.18f, 0.12f, 0.18f, kGold); s.sph(0.8f, 0.1f, 0.5f, 0.16f, 0.1f, 0.16f, kGold);
  for (int i = 0; i < 3; i++) s.glow(std::sin(s.t * 2.f + i * 2.f) * 0.5f, 0.9f + std::sin(s.t * 3.f + i) * 0.2f, 0.3f, 0.25f, kWhite, 0.9f);
}
static void sYeti(const Sx& s) {
  stage(s, C(180, 210, 230));
  s.sph(0, 0.55f, 0, 1.0f, 1.0f, 0.85f, C(245, 248, 255)); s.sph(0, 1.2f, 0.08f, 0.7f, 0.6f, 0.6f, C(245, 248, 255)); s.sph(0, 1.18f, 0.35f, 0.4f, 0.34f, 0.15f, C(130, 190, 240));
  s.eyes(0, 1.3f, 0.36f, 0.08f, 0.12f, s.blink(7)); s.cap(0, 1.1f, 0.4f, 0.2f, 0.04f, 0.02f, C(80, 120, 170), 0, 0);
  for (int i = 0; i < 8; i++) s.cone(std::sin(i * 2.3f) * 0.45f, 0.95f + (i % 3) * 0.12f, 0.3f * std::cos(i * 1.9f), 0.2f, 0.28f, 0.2f, C(245, 248, 255));
  for (int k = -1; k <= 1; k += 2) { s.cap(k * 0.5f, 0.2f, 0.4f, 0.28f, 0.7f, 0.28f, C(245, 248, 255), 1.3f, 0); s.cap(k * 0.4f, 0.65f, 0.55f + osc(s, 7.f, k) * 0.03f, 0.2f, 0.6f, 0.2f, C(245, 248, 255), 1.0f, k * 0.4f); s.cap(k * 0.45f, 0.82f, 0.95f, 0.03f, 0.7f, 0.03f, C(200, 160, 100), 0.4f, k * 0.9f + osc(s, 7.f, k) * 0.15f); }
  s.cone(0, 1.62f, 0.05f, 0.5f, 0.4f, 0.5f, C(230, 70, 80)); s.sph(0, 1.84f, 0.05f, 0.14f, kWhite);
  const Color sc[3] = {C(230, 70, 80), C(250, 210, 80), C(80, 160, 230)};
  for (int i = 0; i < 12; i++) s.box(-0.1f + i * 0.09f, 0.04f, 0.65f + std::sin(i * 0.8f + s.t) * 0.12f, 0.12f, 0.04f, 0.22f, sc[i % 3], std::sin(i) * 0.4f);
}
static void sHamster(const Sx& s) {
  stage(s, C(210, 190, 140)); const float spin = s.t * (2.f + s.near * 5.f);
  const Sx w = s.at(0, 0.8f, 0); w.add(P_TORUS, Xf::RX(PI_F * 0.5f) * Xf::S(1.3f, 0.5f, 1.3f), C(170, 170, 185), Mode::Toon, exOf(0, MAT_METAL));
  for (int i = 0; i < 6; i++) w.add(P_BOX, Xf::RZ(spin * 0.6f + i * 0.52f) * Xf::T(0.62f, 0, 0) * Xf::S(0.03f, 0.03f, 0.3f), C(190, 190, 205));
  const Sx h = s.at(Xf::T(0, 0.25f, 0.05f) * Xf::RY(0.f)); critter(h.at(Xf::RX(0)), C(240, 190, 110), kWhite, 0.8f, 1, C(255, 140, 150), s.blink(8));
  for (int k = -1; k <= 1; k += 2) h.cap(k * 0.3f, 0.18f, std::sin(spin * 2.f + k) * 0.2f, 0.12f, 0.35f, 0.1f, C(250, 200, 160), std::sin(spin * 2.f + k) * 0.6f);
  s.cap(0.9f, 0.6f, -0.4f, 0.06f, 1.4f, 0.06f, C(230, 80, 60), 0, 0.1f); s.rbx(1.0f, 1.3f, -0.4f, 0.3f, 0.25f, 0.2f, C(80, 80, 90)); s.sph(1.0f, 1.55f, -0.4f, 0.3f, C(255, 245, 190)); s.glow(1.0f, 1.55f, -0.4f, 1.6f, C(255, 235, 150), 0.5f + s.near * 0.3f);
  if (std::sin(spin * 3.f) > 0.7f) s.glow(0.9f, 0.7f, -0.3f, 0.5f, C(255, 240, 130), 0.9f);
}
static void sGary(const Sx& s) {
  stage(s, C(200, 200, 210)); const Sx t = s.at(Xf::T(0, 0.02f, 0) * Xf::RY(0.3f) * Xf::S(0.85f));
  t.rbx(0, 0.55f, 0.35f, 0.95f, 0.8f, 0.8f, C(70, 190, 130), 0, MAT_GLOSS); t.rbx(0, 0.7f, -0.55f, 0.95f, 0.9f, 1.1f, C(60, 160, 110), 0, MAT_GLOSS);
  t.rbx(0, 1.0f, 0.55f, 0.88f, 0.42f, 0.04f, C(170, 230, 255)); t.eyes(0, 1.0f, 0.62f, 0.14f, 0.24f, s.blink(9)); t.cap(0, 0.8f, 0.76f, 0.5f, 0.05f, 0.05f, kInk, 0, 0.1f);
  for (int k = -1; k <= 1; k += 2) for (int j = 0; j < 2; j++) t.add(P_CYL, Xf::T(k * 0.5f, 0.2f, 0.45f - j * 1.1f) * Xf::RZ(PI_F * 0.5f) * Xf::S(0.4f, 0.15f, 0.4f), kInk);
  t.rbx(0, 0.25f, 0.9f, 0.9f, 0.1f, 0.1f, C(200, 200, 205)); t.cone(0.3f, 0.78f, -0.55f, 0.1f, 0.2f, 0.1f, C(90, 90, 100)); t.glow(0.3f, 1.0f, -0.55f, 0.35f, C(200, 200, 200), 0.5f);
  s.cyl(0.75f, 0.2f, 0.5f, 0.28f, 0.34f, 0.28f, kWhite); s.tor(0.92f, 0.22f, 0.5f, 0.2f, 0.16f, 0.2f, kWhite, PI_F * 0.5f); for (int i = 0; i < 3; i++) { const float u = std::fmod(s.t * 0.6f + i * 0.33f, 1.f); s.sph(0.75f + std::sin(i * 3.f) * 0.05f, 0.45f + u * 0.4f, 0.5f, 0.07f + u * 0.06f, C(235, 235, 240)); }
  s.rbx(-0.8f, 0.6f, 0.2f, 0.1f, 1.2f, 0.1f, C(150, 100, 70)); s.rbx(-0.8f, 1.15f, 0.2f, 0.5f, 0.3f, 0.04f, C(250, 240, 200));
}
static void sPortal(const Sx& s) {
  stage(s, C(50, 40, 70)); const Sx p = s.at(0, 1.05f, 0);
  p.add(P_QUAD, Xf::S(1.7f, 1.7f, 1.f), C(150, 60, 80, 255), Mode::Lit);
  p.add(P_DISC, Xf::RX(PI_F * 0.5f) * Xf::S(1.55f, 1.f, 1.55f), C(190, 90, 110), Mode::Lit);
  for (int i = 0; i < 3; i++) p.add(P_TORUS, Xf::RX(PI_F * 0.5f) * Xf::RY(s.t * (1.5f + i) + i) * Xf::T(0, 0.02f * i, 0) * Xf::S(1.4f - i * 0.4f, 0.4f, 1.4f - i * 0.4f), C(255, 150, 190), Mode::Add, 0.5f);
  for (int i = 0; i < 6; i++) { const float u = std::fmod(s.t * 0.3f + i * 0.17f, 1.f); const float a = i * 1.1f + s.t * 0.6f; p.sph(std::cos(a) * 0.5f * (1.f - u * 0.5f), std::sin(a) * 0.5f * (1.f - u * 0.5f), 0.1f + u * 0.2f, 0.18f + (i % 3) * 0.04f, i % 3 == 0 ? C(255, 220, 80) : (i % 3 == 1 ? C(250, 160, 120) : C(150, 220, 120))); }
  p.add(P_TORUS, Xf::RX(PI_F * 0.5f) * Xf::RY(0) * Xf::S(1.9f, 1.f, 1.9f), C(100, 220, 255), Mode::Toon, exOf(0, MAT_EMIT));
  p.glow(0, 0, 0.2f, 3.2f, C(120, 220, 255), 0.35f + 0.1f * osc(s, 4.f));
  for (int i = 0; i < 3; i++) s.cone(std::sin(i * 2.1f) * 0.9f, 0.15f, std::cos(i * 2.1f) * 0.2f + 0.3f, 0.12f, 0.3f, 0.12f, C(150, 230, 255));
}

typedef void (*SceneFn)(const Sx&);
static const SceneFn kScenes[SEC_HOLES] = {sGnomeClub, sCatUnderCar, sMole, sDisco, sGym, sBath, sMetro, sPeriscope, sFrogs, sDucks, sRaccoon, sCatBoss, sWorm, sDragon, sPenguins,
                                          sAlien, sDentist, sMuseum, sSnack, sBones, sGolf, sSnails, sChests, sYeti, sHamster, sGary, sPortal};

void drawSecretScene(DrawCtx& c, const Game* g, int id, V3 at, float yaw, float stageR, float near, float act, int used, V3 look) {
  if (id < 0 || id >= SEC_HOLES) return;
  const float sc = stageR / 1.1f;
  Sx s{c, Xf::T(at) * Xf::RY(yaw) * Xf::S(sc)};
  s.t = c.time + id * 1.7f; s.near = near; s.act = act; s.used = used; s.sc = sc; s.look = look;
  const V3 d = normXZ(V3{look.x - at.x, 0, look.z - at.z}); const V3 fw = fwdFromYaw(yaw), rt = V3{std::cos(yaw), 0, -std::sin(yaw)};
  s.lx = clampf((d.x * rt.x + d.z * rt.z) * 0.9f, -0.8f, 0.8f); s.ly = clampf((look.y + 1.f - at.y - 1.f) * 0.05f, -0.4f, 0.4f) - 0.1f;
  s.lyaw = std::atan2(d.x * rt.x + d.z * rt.z, d.x * fw.x + d.z * fw.z); (void)g;
  kScenes[id](s);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// surprises
static V3 nearestHumanPos(const Game& g, V3 at) {
  V3 best = at + V3{0, 0, 5}; float bd = 1e9f;
  for (const Player& p : g.pl) if (p.joined && p.ctl == Ctl::Human) { const float d = distXZ(p.pos, at); if (d < bd) { bd = d; best = p.pos + V3{0, 1.3f, 0}; } }
  return best;
}
static Sx frameAt(DrawCtx& c, V3 at, float yaw, float sc, float t, float near, float act, V3 look) {
  Sx s{c, Xf::T(at) * Xf::RY(yaw) * Xf::S(sc)}; s.t = t; s.near = near; s.act = act; s.sc = sc; s.look = look;
  const V3 d = normXZ(V3{look.x - at.x, 0, look.z - at.z}); const V3 fw = fwdFromYaw(yaw), rt = V3{std::cos(yaw), 0, -std::sin(yaw)};
  s.lx = clampf((d.x * rt.x + d.z * rt.z) * 0.9f, -0.8f, 0.8f); s.ly = -0.05f; s.lyaw = std::atan2(d.x * rt.x + d.z * rt.z, d.x * fw.x + d.z * fw.z);
  return s;
}
static void envelope(const Sx& s, float x, float y, float z, float spin) { s.add(P_BOX, Xf::T(x, y, z) * Xf::RZ(spin) * Xf::RX(spin * 0.7f) * Xf::S(0.22f, 0.03f, 0.15f), kWhite); s.add(P_BOX, Xf::T(x, y + 0.02f, z) * Xf::RZ(spin) * Xf::RX(spin * 0.7f) * Xf::S(0.05f, 0.03f, 0.05f), kRed); }

static void surMailbox(const Sx& s) {
  const float a = s.act >= 0 ? s.act : 9.f, wind = a < 0.6f ? sin(a / 0.6f * PI_F * 0.5f) : 0.f, post = a >= 0.6f && a < 0.8f ? 1.f - (a - 0.6f) / 0.2f : 0.f;
  const Sx m = s.at(0, 1.0f, 0);
  m.rbx(0, 0.22f, 0, 0.5f + wind * 0.12f, 0.4f + wind * 0.1f, 0.85f + wind * 0.1f, C(60, 110, 200), 0, MAT_GLOSS); m.add(P_CYL, Xf::T(0, 0.42f, 0) * Xf::RX(PI_F * 0.5f) * Xf::S(0.5f, 0.85f, 0.5f), C(60, 110, 200));
  m.box(0.3f, 0.45f + (a > 0.6f ? 0.2f : 0.f), 0, 0.03f, 0.3f, 0.2f, kRed); m.sph(0, 0.28f, 0.45f, 0.14f, 0.12f, 0.12f, C(255, 140, 150));
  m.eyes(0, 0.42f, 0.38f, 0.07f, 0.12f, wind > 0.3f ? 1.f : s.blink(1)); m.cap(0, 0.12f, 0.43f, 0.2f, 0.03f, 0.02f, C(30, 30, 40), 0, 0);
  if (a >= 0.6f && a < 2.f) for (int i = 0; i < 7; i++) { const float u = a - 0.6f, vz = 1.5f + i * 0.35f, vx = (i - 3) * 0.5f; envelope(m, vx * u, 0.3f + 3.f * u - 3.5f * u * u * (0.7f + 0.1f * i), 0.5f + vz * u, u * (3.f + i)); }
  (void)post;
}
static void surShark(const Sx& s) {
  const float a = s.t * 0.9f, x = std::cos(a) * 0.65f, z = std::sin(a) * 0.45f; const Sx f = s.at(Xf::T(x, 0.02f, z) * Xf::RY(-a + PI_F * 0.5f * 0.f));
  f.cone(0, 0.2f, 0, 0.12f, 0.4f, 0.28f, C(100, 110, 125), 0, 0); f.sph(0, 0.1f, -0.02f, 0.1f, 0.06f, 0.06f, kInk);
  for (int i = 0; i < 3; i++) { const float u = std::fmod(s.t * 0.7f + i * 0.33f, 1.f); f.add(P_HOOP, Xf::T(0, 0.02f, -0.1f - u * 0.5f) * Xf::S(0.3f + u * 0.8f, 0.3f, 0.3f + u * 0.8f), C(220, 240, 255), Mode::Alpha, 0.5f * (1.f - u)); }
  const Sx d = s.at(Xf::T(-0.6f, 0.07f + osc(s, 3.f) * 0.02f, -0.3f) * Xf::RZ(osc(s, 5.f) * 0.15f));
  d.sph(0, 0.1f, 0, 0.3f, 0.22f, 0.3f, C(255, 220, 60)); d.sph(0.1f, 0.25f, 0.1f, 0.2f, C(255, 224, 70)); d.cone(0.1f, 0.24f, 0.25f, 0.08f, 0.1f, 0.08f, C(255, 140, 40), PI_F * 0.5f); d.eyes(0.1f, 0.3f, 0.2f, 0.035f, 0.05f, 0.f);
}
static void surRock(const Sx& s, float dist) {
  const float peek = sat((12.f - dist) / 5.f) * (1.f - sat((3.2f - dist) / 1.2f)); const Sx t = s.at(0.45f, 0.06f, 0.5f - (1.f - peek) * 0.35f);
  t.sph(0, 0.1f, 0.15f, 0.35f, 0.2f, 0.42f, C(90, 160, 90)); t.sph(0, 0.12f, 0.4f, 0.24f, C(100, 175, 100)); t.eyes(0, 0.17f, 0.5f, 0.045f, 0.07f, s.blink(2)); t.sph(0, 0.2f, 0.0f, 0.5f, 0.28f, 0.55f, C(110, 150, 70));
  if (peek < 0.1f) s.glow(0.5f, 0.15f, 0.3f, 0.2f, C(255, 255, 255), 0.7f);
}
static void surHydrant(const Sx& s) {
  const float a = s.act >= 0 ? s.act : 9.f; s.eyes(0, 0.6f, 0.34f, 0.07f, 0.1f, a < 0.5f ? 1.f : s.blink(3)); s.cap(0, 0.42f, 0.38f, 0.14f + (a < 0.5f ? 0.1f : 0.f), 0.04f, 0.02f, kInk, 0, 0);
  if (a < 0.7f) for (int i = 0; i < 6; i++) { const float u = a / 0.7f; s.sph((i - 3) * 0.08f * u, 0.9f + u * (1.2f + 0.2f * (i % 3)) - 1.6f * u * u, 0.1f * (i % 2), 0.09f, C(150, 210, 255)); }
}
static void surBush(const Sx& s, float aux, bool caught) {
  const float wx = std::sin(aux * 0.35f) * 2.2f, wz = std::cos(aux * 0.23f) * 1.3f, step = std::sin(aux * 7.f);
  const Sx b = s.at(Xf::T(wx / std::max(0.01f, s.sc), 0.f, wz / std::max(0.01f, s.sc)));
  b.sph(0, 0.55f, 0, 0.9f, 0.7f, 0.8f, C(60, 150, 60)); b.sph(-0.28f, 0.7f, 0.05f, 0.55f, C(80, 170, 70)); b.sph(0.3f, 0.75f, -0.05f, 0.5f, C(70, 160, 65)); b.sph(0, 0.95f, 0.05f, 0.5f, C(90, 180, 80));
  b.eyes(0, 0.65f, 0.38f, 0.075f, 0.12f, caught ? 0.f : 0.6f);
  for (int k = -1; k <= 1; k += 2) { const float l = k * step; b.cap(k * 0.2f, 0.12f, l * 0.08f, 0.08f, 0.25f, 0.08f, C(110, 80, 50)); b.sph(k * 0.2f, 0.03f, 0.08f + l * 0.12f, 0.16f, 0.08f, 0.24f, C(240, 150, 50)); }
  if (caught) { b.sph(0.45f, 0.9f, 0.3f, 0.07f, 0.1f, 0.07f, C(150, 210, 255)); b.sph(0.5f, 1.15f, 0.3f, 0.05f, C(150, 210, 255)); }
}
static void surDuckCloud(const Sx& s) {
  const Color w = C(250, 252, 255); const Sx k = s.at(0, std::sin(s.t * 0.3f) * 0.4f, 0);
  k.sph(0, 0, 0, 5.2f, 2.6f, 2.8f, w); k.sph(-1.6f, 0.4f, 0, 2.6f, 2.0f, 2.0f, w); k.sph(1.2f, -0.2f, 0.3f, 2.8f, 1.8f, 2.3f, w); k.sph(-3.1f, 0.2f, 0, 2.0f, 1.2f, 1.6f, w);
  k.sph(2.1f, 1.6f, 0, 2.0f, 2.0f, 1.8f, w); k.sph(2.3f, 2.4f, 0, 1.5f, 1.5f, 1.5f, w); k.sph(3.3f, 2.1f, 0, 1.1f, 0.5f, 0.9f, C(255, 235, 190));
  k.sph(2.75f, 2.7f, 0.7f, 0.25f, C(70, 80, 100)); k.sph(2.75f, 2.7f, -0.7f, 0.25f, C(70, 80, 100));
}
static void surUfo(const Sx& s) {
  const Sx u = s.at(Xf::T(0, std::sin(s.t * 1.1f) * 0.5f, 0) * Xf::RZ(std::sin(s.t * 0.8f) * 0.08f));
  u.add(P_SPHERE, Xf::S(6.f, 1.4f, 6.f), C(190, 195, 215), Mode::Toon, exOf(0, MAT_METAL)); u.dome(0, 0.4f, 0, 3.2f, 2.4f, 3.2f, C(150, 230, 255));
  u.sph(0, 0.9f, 0, 1.0f, 1.2f, 1.0f, C(110, 220, 120)); u.eyes(0, 1.0f, 0.5f, 0.17f, 0.25f, s.blink(1));
  for (int i = 0; i < 8; i++) { const float a = i * 0.785f + s.t * 1.5f; u.sph(std::sin(a) * 2.5f, -0.1f, std::cos(a) * 2.5f, 0.38f, std::fmod(a * 2.f, 2.f) > 1 ? C(255, 240, 100) : C(255, 120, 160)); }
  if (std::fmod(s.t, 14.f) < 4.f) u.add(P_CONE, Xf::T(0, -5.5f, 0) * Xf::RX(PI_F) * Xf::S(5.f, 10.f, 5.f), C(190, 255, 200), Mode::Add, 0.18f);
}
static void surGnome(const Sx& s, float bodyYaw) {
  const Sx g0 = s.at(Xf::RY(0.f)); g0.add(P_CONE, Xf::T(0, 0.3f, 0) * Xf::S(0.6f, 0.75f, 0.6f), C(70, 130, 220));
  const Sx h = s.at(Xf::T(0, 0, 0) * Xf::RY(clampf(angDiff(bodyYaw, bodyYaw + s.lyaw), -1.6f, 1.6f)));
  h.sph(0, 0.66f, 0, 0.4f, kSkin); h.sph(0, 0.54f, 0.12f, 0.38f, 0.42f, 0.28f, kWhite); h.cone(0, 1.06f, -0.02f, 0.44f, 0.7f, 0.44f, kRed); h.sph(0, 0.65f, 0.22f, 0.12f, C(255, 150, 130)); h.eyes(0, 0.74f, 0.17f, 0.06f, 0.07f, s.blink(5));
  for (int k = -1; k <= 1; k += 2) g0.sph(k * 0.3f, 0.34f, 0.1f, 0.2f, kSkin);
  g0.cyl(0.55f, 0.1f, 0.1f, 0.3f, 0.2f, 0.3f, C(200, 110, 70)); g0.sph(0.55f, 0.28f, 0.1f, 0.25f, C(240, 90, 120));
}
static void surFish(const Sx& s) {
  const float w = std::sin(s.t * 5.f) * 0.5f; const Sx a = s.at(Xf::T(0, 0, 0.1f) * Xf::RY(0.f));
  a.cap(0.0f, 0.0f, 0.25f, 0.2f, 0.5f, 0.2f, C(110, 80, 120), PI_F * 0.5f, 0); a.sph(0, 0, 0.55f, 0.2f, C(255, 206, 170));
  const Sx f = a.at(Xf::T(0, 0.15f, 0.62f) * Xf::RZ(w * 0.4f)); f.sph(0, 0.2f, 0, 0.18f, 0.4f, 0.12f, C(250, 140, 60)); f.sph(0, 0.46f, 0, 0.14f, 0.12f, 0.1f, C(250, 140, 60)); f.cone(0, 0.0f, 0, 0.2f, 0.18f, 0.06f, C(240, 110, 50), PI_F, 0); f.eyes(0, 0.28f, 0.07f, 0.035f, 0.04f, 0.f);
  f.cap(0, 0.5f, 0, 0.15f, 0.05f, 0.02f, C(200, 60, 60), 0, 0);
}
static void surManhole(const Sx& s, float near) {
  const float a = s.act >= 0 ? s.act : 9.f;
  s.disc(0, 0.025f, 0, 1.15f, C(40, 40, 46)); s.disc(0, 0.03f, 0, 0.9f, C(20, 20, 24)); s.tor(0, 0.03f, 0, 1.2f, 0.4f, 1.2f, C(100, 100, 108));
  s.add(P_DISC, Xf::T(0.45f, 0.05f, 0) * Xf::RZ(-0.12f) * Xf::S(1.0f, 1, 1.0f), C(110, 110, 118), Mode::Lit);
  float h = near > 0.3f ? 0.35f + 0.3f * bob(s, 2.f) : 0.f; if (a < 1.8f) h = a < 0.6f ? 1.0f : 1.0f; else if (a < 3.f) h = 1.0f - (a - 1.8f) / 1.2f * 1.0f;
  if (h > 0.02f) {
    const Sx g = s.at(0, 0, 0); g.cap(0, h * 0.5f - 0.2f, 0, 0.2f, h, 0.2f, C(240, 240, 240)); g.sph(0, h, 0, 0.3f, 0.26f, 0.26f, C(250, 250, 250));
    for (int i = 0; i < 4; i++) g.cap(-0.12f + i * 0.08f, h + 0.12f, 0, 0.06f, 0.18f, 0.06f, C(250, 250, 250), 0, (i - 1.5f) * 0.3f + osc(s, 6.f, i) * 0.2f);
    if (a >= 1.8f && a < 3.f) { g.sph(0.2f, h + 0.3f, 0, 0.3f, 0.12f, 0.3f, kGold); g.cap(0.2f, h + 0.1f, 0, 0.06f, 0.2f, 0.06f, kGold); }
  }
}

void drawSecretSurprise(DrawCtx& c, int id, V3 pos, float yawProp, float near, float act, float aux, float mul, V3 look) {
  float sc = 1.f; float yaw = yawFromDir(c.cam.x - pos.x, c.cam.z - pos.z);
  switch (id) {
    case 32: sc = 3.f * mul; break; case 33: sc = mul; break;
    case 34: sc = 1.2f; yaw = yawProp; break; case 35: yaw = yawProp; sc = 1.1f; break; case 36: yaw = yawProp; break;
    default: break;
  }
  Sx s = frameAt(c, pos, yaw, sc, c.time + aux, near, act, look);
  switch (id) {
    case 27: surMailbox(s); break; case 28: surShark(s); break; case 29: surRock(s, distXZ(look, pos)); break; case 30: surHydrant(s); break;
    case 31: { const float wx = std::sin(aux * 0.35f) * 2.2f, wz = std::cos(aux * 0.23f) * 1.3f; Sx b = frameAt(c, pos + V3{wx, 0, wz}, yawFromDir(look.x - (pos.x + wx), look.z - (pos.z + wz)), 1.f, c.time + aux, near, act, look);
      surBush(b, 0.f, act >= 0 && act < 2.f); break; }
    case 32: surDuckCloud(s); break; case 33: surUfo(s); break; case 34: surGnome(s, yaw); break; case 35: surFish(s); break; case 36: surManhole(s, near); break;
    default: break;
  }
}
static void drawSurprise(DrawCtx& c, const Game& g, const SecSurp& e) { drawSecretSurprise(c, e.id, e.pos, e.yaw, e.near, e.act, e.aux, 1.f, nearestHumanPos(g, e.pos)); }

// ---------------------------------------------------------------------------------------------------------------------------------
// hints on the thing that still stands: light under it, a pair of eyes in the dark gap, a giggle (see secWiggle for the shaking)
static void drawHint(DrawCtx& c, const Game& g, const SecHole& h, const Prop& p) {
  const float u = sat(h.hintT / 1.6f), env = std::sin(u * PI_F);        // fades in and out
  if (env < 0.02f) return;
  const V3 look = nearestHumanPos(g, p.pos); const V3 d = normXZ(V3{look.x - p.pos.x, 0, look.z - p.pos.z});
  const float edge = p.kind == PropKind::Car ? 1.2f : (p.kind == PropKind::Shed ? 1.3f : (p.kind == PropKind::Tree || p.kind == PropKind::Pine ? 0.45f * p.scale : (p.kind == PropKind::Bush ? 0.5f : 0.22f)));
  const float y = p.kind == PropKind::Car ? 0.16f : (p.kind == PropKind::Shed ? 0.14f : 0.22f);
  if (h.hintKind == 1) {           // light from below
    drawBillboard(c, p.pos + V3{0, 0.12f, 0}, (p.kind == PropKind::Car || p.kind == PropKind::Shed ? 3.4f : 1.8f), C(255, 220, 130), Mode::Add, 0.55f * env);
    drawBillboard(c, p.pos + d * edge + V3{0, y, 0}, 0.8f, C(255, 240, 180), Mode::Add, 0.5f * env);
  } else if (h.hintKind == 2) {    // eyes in the crack
    const V3 e = p.pos + d * edge + V3{0, y, 0}; const float yaw = yawFromDir(d.x, d.z);
    c.g.add(P_SPHERE, Xf::T(e.x, e.y, e.z) * Xf::RY(yaw) * Xf::S(0.46f, 0.2f, 0.12f), C(20, 14, 16), Mode::Toon);
    drawEyes(c.g, Xf::T(e.x + d.x * 0.05f, e.y, e.z + d.z * 0.05f) * Xf::RY(yaw), 0.055f * (0.4f + 0.6f * env), 0.1f, V2{0, 0}, V2{0, 0}, env < 0.3f ? 1.f : 0.f);
  } else if (h.hintKind == 3) {    // giggle: tiny sparkles pop out of the ground
    for (int i = 0; i < 4; i++) { const float k = std::fmod(h.hintT * 2.f + i * 0.25f, 1.f); drawBillboard(c, p.pos + V3{std::sin(i * 2.4f) * edge, 0.2f + k * 0.5f, std::cos(i * 2.4f) * edge}, 0.22f, C(255, 240, 120), Mode::Add, 0.8f * (1.f - k) * env); }
  }
}
void secWiggle(DrawCtx& c, const Game& g, const Prop& p, bool begin) {
  if (!begin) { if (c.g.pre.on) c.g.pre = Gfx::Pre{}; return; }
  if (g.sec.holes.empty() || g.cfg.practice) return;
  const int idx = (int)(&p - g.world.props.data()); const SecHole* h = g.sec.holeOf(idx);
  if (!h || h->hintT <= 0 || (h->hintKind != 0 && h->hintKind != 3)) return;
  const float u = sat(h->hintT / 1.6f), env = std::sin(u * PI_F) * (h->hintKind == 0 ? 1.f : 0.5f), a = std::sin(c.time * (h->hintKind == 0 ? 17.f : 29.f)) * 0.04f * env;
  const float tilt = (p.kind == PropKind::Car || p.kind == PropKind::Shed) ? 0.4f : 1.f;
  c.g.pre = Gfx::Pre{}; c.g.pre.on = true; c.g.pre.xf = Xf::T(p.pos) * Xf::RZ(a * tilt) * Xf::RX(a * 0.6f * tilt) * Xf::T(V3{-p.pos.x, 0, -p.pos.z});
}

// the helper gnome walks over from the hole with a bin
static void drawHelper(DrawCtx& c, const SecHelper& h) {
  const float u = sat(h.t / 2.4f); const V3 pos = h.from * (1.f - u) + h.to * u; const V3 d = normXZ(h.to - h.from);
  const Sx s = frameAt(c, V3{pos.x, std::fabs(std::sin(h.t * 11.f)) * 0.12f, pos.z}, yawFromDir(d.x, d.z), 1.f, c.time, 0, -1, h.to);
  gnome(s, C(230, 150, 60), kRed, std::sin(h.t * 11.f) * 0.08f, 0.f); s.cyl(0, 0.35f, 0.45f, 0.4f, 0.5f, 0.4f, C(60, 150, 80)); s.cyl(0, 0.62f, 0.45f, 0.44f, 0.05f, 0.44f, C(40, 110, 60));
}

void drawSecrets(DrawCtx& c, const Game& g, const Mood& m) {
  (void)m; const Secrets& S = g.sec; if (g.cfg.practice || (S.holes.empty() && S.surp.empty())) return;
  for (const SecHole& h : S.holes) {
    const Prop& p = g.world.props[h.prop]; const float d = distXZ(p.pos, c.cam);
    if (p.gone == 2 && d < 55.f) drawSecretScene(c, &g, h.scene, p.pos, yawFromDir(c.cam.x - p.pos.x, c.cam.z - p.pos.z), secStage(p), h.near, h.act, h.used, nearestHumanPos(g, p.pos));
    else if (p.gone == 0 && h.hintT > 0 && d < 40.f) drawHint(c, g, h, p);
  }
  for (const SecSurp& e : S.surp) { const float d = distXZ(e.pos, c.cam); if (d < (e.id == 32 || e.id == 33 ? 170.f : 60.f)) drawSurprise(c, g, e); }
  for (const SecHelper& h : S.helper) if (h.on) drawHelper(c, h);
}

}  // namespace cc
