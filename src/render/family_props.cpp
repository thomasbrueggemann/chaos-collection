// The family under a lifted house, drawing. Seven little household scenes live in the floor plan (picked by the sim, see UpTent::scene):
// 0 telly, 1 spaghetti, 2 bath, 3 knitting, 4 pillow fort, 5 octopus family (rare), 6 newspaper in the little room (rare). Nobody is ever hurt or sad:
// they are amused or unimpressed. Stateless: everything is a function of time, the scene and how close the nearest human is.
#include "render/family_props.hpp"
#include "render/uproot_props.hpp"
#include "sim/game.hpp"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color kSkin = C(255, 206, 170), kSkin2 = C(224, 160, 120), kWhite = C(250, 250, 248), kInk = C(40, 36, 46), kRed = C(230, 60, 60), kGold = C(255, 205, 50);

struct F {
  DrawCtx& c; Xf b; float t = 0, near = 0; V3 look{}; bool rain = false;
  F at(const Xf& x) const { F r = *this; r.b = b * x; return r; }
  F at(float x, float y, float z) const { return at(Xf::T(x, y, z)); }
  void add(int mesh, const Xf& x, Color col, Mode m = Mode::Toon, float ex = 0) const { c.g.add(mesh, b * x, col, m, ex); }
  void sph(float x, float y, float z, float sx, float sy, float sz, Color col) const { add(P_SPHERE, Xf::T(x, y, z) * Xf::S(sx, sy, sz), col); }
  void sph(float x, float y, float z, float s, Color col) const { sph(x, y, z, s, s, s, col); }
  void box(float x, float y, float z, float sx, float sy, float sz, Color col, float yaw = 0, float rz = 0) const { add(P_BOX, Xf::T(x, y, z) * Xf::RY(yaw) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void rbx(float x, float y, float z, float sx, float sy, float sz, Color col, float yaw = 0, int mat = 0) const { add(c.g.rbox(0.1f, 0.1f, 0.1f), Xf::T(x, y, z) * Xf::RY(yaw) * Xf::S(sx, sy, sz), col, Mode::Toon, exOf(0, mat)); }
  void cyl(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0) const { add(P_CYL, Xf::T(x, y, z) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void cone(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0) const { add(P_CONE, Xf::T(x, y, z) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void cap(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0, float ry = 0) const { add(P_CAPSULE, Xf::T(x, y, z) * Xf::RY(ry) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void dome(float x, float y, float z, float sx, float sy, float sz, Color col) const { add(P_DOME, Xf::T(x, y, z) * Xf::S(sx, sy, sz), col); }
  void tor(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0) const { add(P_TORUS, Xf::T(x, y, z) * Xf::RX(rx) * Xf::S(sx, sy, sz), col); }
  void disc(float x, float y, float z, float d, Color col, Mode m = Mode::Lit) const { add(P_DISC, Xf::T(x, y, z) * Xf::S(d, 1, d), col, m); }
  void eyes(float x, float y, float z, float r, float sp, float lx, float ly, float blink = 0.f) const { drawEyes(c.g, b * Xf::T(x, y, z), r, sp, V2{lx, ly}, V2{lx * 0.8f, ly}, blink); }
  void glow(float x, float y, float z, float size, Color col, float a) const { drawBillboard(c, b.apply(V3{x, y, z}), size, col, Mode::Add, a); }
  float blink(float seed = 0) const { return std::fmod(t * 0.9f + seed * 1.7f, 4.f) > 3.85f ? 1.f : 0.f; }
  // direction (angle in this frame, 0 = straight ahead +z) to what the people look at
  float lookAng() const { const V3 q = inverse(b).apply(look); return std::atan2(q.x, q.z); }
};
static float osc(const F& f, float fr, float ph = 0) { return std::sin(f.t * fr + ph); }
static float bob(const F& f, float fr, float ph = 0) { return std::max(0.f, std::sin(f.t * fr + ph)); }

struct Per {
  Color skin = kSkin, shirt = C(90, 150, 230), pants = C(70, 70, 110), hair = C(90, 60, 40), shoe = C(60, 50, 60);
  float s = 1.f; int hairStyle = 1; bool sit = false; bool glasses = false, stache = false;
  float turn = 0.f;            // 0..1: heads turn to whatever is looked at (the whole way round, cartoon owls)
  float aL = 0, aR = 0, sL = 0, sR = 0;      // arm swing forward (negative) / backward, and sideways out
  float nod = 0, seed = 0, happy = 0.f;
  float tilt = 0;
};
// one little person: feet at the origin, facing +z
static void person(const F& f0, const Per& P) {
  const F f = f0.at(Xf::S(P.s)); const float hip = P.sit ? 0.55f : 0.9f;
  for (int k = -1; k <= 1; k += 2) {
    if (P.sit) { f.cap(k * 0.17f, hip, 0.3f, 0.2f, 0.58f, 0.2f, P.pants, PI_F * 0.5f); f.cap(k * 0.17f, 0.27f, 0.58f, 0.18f, 0.56f, 0.18f, P.pants); f.sph(k * 0.17f, 0.07f, 0.66f, 0.2f, 0.14f, 0.32f, P.shoe); }
    else { f.cap(k * 0.16f, hip * 0.5f, 0, 0.2f, hip, 0.2f, P.pants); f.sph(k * 0.16f, 0.07f, 0.08f, 0.22f, 0.14f, 0.34f, P.shoe); }
  }
  f.cap(0, hip + 0.42f, 0, 0.5f, 0.86f, 0.36f, P.shirt); f.sph(0, hip + 0.82f, 0, 0.3f, 0.12f, 0.2f, mulc(P.shirt, 0.92f));
  for (int k = -1; k <= 1; k += 2) {
    const float a = k < 0 ? P.aL : P.aR, sd = k < 0 ? P.sL : P.sR; const F ar = f.at(Xf::T(k * 0.31f, hip + 0.72f, 0) * Xf::RZ(k * sd) * Xf::RX(a));
    ar.cap(0, -0.27f, 0, 0.14f, 0.56f, 0.14f, P.shirt); ar.sph(0, -0.58f, 0, 0.17f, P.skin);
  }
  const float yaw = clampf(f.lookAng(), -2.7f, 2.7f) * P.turn;
  const F h = f.at(Xf::T(0, hip + 1.12f, 0) * Xf::RY(yaw) * Xf::RZ(P.tilt) * Xf::RX(P.nod));
  h.sph(0, 0, 0, 0.47f, 0.5f, 0.47f, P.skin); h.sph(0, -0.04f, 0.23f, 0.07f, mulc(P.skin, 0.9f));
  for (int k = -1; k <= 1; k += 2) h.sph(k * 0.23f, 0, 0, 0.09f, 0.14f, 0.08f, mulc(P.skin, 0.95f));
  h.eyes(0, 0.06f, 0.2f, 0.065f, 0.095f, 0.f, 0.f, f.blink(P.seed));
  h.box(0, -0.13f, 0.2f, 0.12f + P.happy * 0.1f, 0.03f + P.happy * 0.02f, 0.04f, C(150, 60, 60));
  if (P.hairStyle == 1) h.dome(0, 0.1f, -0.02f, 0.5f, 0.34f, 0.5f, P.hair);
  else if (P.hairStyle == 2) { h.dome(0, 0.1f, -0.02f, 0.5f, 0.3f, 0.5f, P.hair); h.sph(0, 0.34f, -0.08f, 0.22f, P.hair); }
  else if (P.hairStyle == 3) { h.dome(0, 0.1f, -0.03f, 0.5f, 0.3f, 0.5f, P.hair); h.cone(0, 0.38f, 0, 0.1f, 0.2f, 0.1f, P.hair); h.cone(-0.12f, 0.34f, 0.02f, 0.1f, 0.18f, 0.1f, P.hair, 0, 0.4f); h.cone(0.12f, 0.34f, 0.02f, 0.1f, 0.18f, 0.1f, P.hair, 0, -0.4f); }
  if (P.stache) h.box(0, -0.075f, 0.23f, 0.24f, 0.05f, 0.06f, P.hair);
  if (P.glasses) for (int k = -1; k <= 1; k += 2) h.tor(k * 0.1f, 0.06f, 0.22f, 0.15f, 0.15f, 0.04f, C(60, 60, 70), PI_F * 0.5f);
}
static Per dad() { Per p; p.shirt = C(220, 110, 60); p.pants = C(60, 70, 120); p.hair = C(80, 56, 40); p.stache = true; return p; }
static Per mum() { Per p; p.shirt = C(150, 90, 200); p.pants = C(50, 60, 90); p.hair = C(220, 150, 60); p.hairStyle = 2; p.skin = kSkin2; p.s = 0.95f; return p; }
static Per kid(int v) { Per p; p.s = 0.62f; p.shirt = v ? C(90, 200, 120) : C(250, 200, 60); p.pants = C(240, 120, 150); p.hair = v ? C(40, 30, 30) : C(200, 120, 60); p.hairStyle = v ? 3 : 2; p.seed = (float)v; p.happy = 1; return p; }
static Per gran() { Per p; p.shirt = C(180, 150, 220); p.pants = C(120, 90, 130); p.hair = C(235, 235, 240); p.hairStyle = 2; p.glasses = true; p.s = 0.9f; p.skin = kSkin; return p; }

static void cookie(const F& f, float x, float y, float z) {
  f.cyl(x, y, z, 0.3f, 0.06f, 0.3f, C(210, 150, 80)); for (int i = 0; i < 4; i++) f.sph(x + std::sin(i * 1.7f) * 0.08f, y + 0.04f, z + std::cos(i * 2.3f) * 0.08f, 0.06f, C(80, 50, 36));
}
// an arm held out with a biscuit when somebody is close, or a wave (returns the arm swing)
static void waveArm(Per& p, const F& f, bool right, float amount) {
  const float w = std::sin(f.t * 9.f) * 0.35f;
  if (right) { p.aR = -amount * 0.3f; p.sR = amount * (2.5f + w); } else { p.aL = -amount * 0.3f; p.sL = amount * (2.5f + w); }
}

static void lamp(const F& f, float x, float z) {       // a standard lamp that still sways a little
  const F l = f.at(Xf::T(x, 0, z) * Xf::RZ(osc(f, 1.1f, x) * 0.05f));
  l.cyl(0, 0.05f, 0, 0.6f, 0.1f, 0.6f, C(70, 60, 60)); l.cyl(0, 1.1f, 0, 0.07f, 2.2f, 0.07f, C(190, 170, 110)); l.cone(0, 2.35f, 0, 0.8f, 0.55f, 0.8f, C(255, 235, 170), PI_F);
  l.glow(0, 2.1f, 0, 2.6f, C(255, 220, 130), 0.32f);
}
static void catOnShelf(const F& f, float x, float y, float z, float yaw) {
  const F s = f.at(Xf::T(x, y, z) * Xf::RY(yaw)); const float tail = osc(f, 2.6f) * 0.5f; const Color col = C(240, 160, 80), lo = C(255, 235, 205);
  s.sph(0, 0.22f, 0, 0.5f, 0.42f, 0.66f, col); s.sph(0, 0.2f, 0.12f, 0.34f, 0.32f, 0.4f, lo); s.sph(0, 0.5f, 0.2f, 0.42f, 0.36f, 0.36f, col);
  for (int k = -1; k <= 1; k += 2) s.cone(k * 0.13f, 0.72f, 0.2f, 0.14f, 0.18f, 0.1f, col, 0, -k * 0.2f);
  s.sph(0, 0.46f, 0.38f, 0.07f, 0.05f, 0.04f, C(255, 120, 140)); s.cap(0, 0.25f, -0.3f, 0.1f, 0.7f, 0.1f, col, -0.5f, tail);
  s.eyes(0, 0.56f, 0.34f, 0.08f, 0.09f, 0.f, 0.f, f.blink(3));
}
static void wallStub(const F& f, float x, float z, float w, float h, float d, Color paper, float yaw = 0) {     // a bit of wall with wallpaper still on it
  f.at(Xf::T(x, 0, z) * Xf::RY(yaw)).box(0, h * 0.5f, 0, w, h, d, C(236, 230, 220));
  const F p = f.at(Xf::T(x, 0, z) * Xf::RY(yaw)); p.box(0, h * 0.5f, d * 0.5f + 0.01f, w * 0.96f, h * 0.96f, 0.03f, paper);
  for (int i = 0; i < 4; i++) p.box(-w * 0.36f + i * w * 0.24f, h * 0.5f, d * 0.5f + 0.03f, 0.07f, h * 0.9f, 0.02f, mulc(paper, 0.82f));
}
static void umbrella(const F& f, float x, float z, float y, Color col) {
  if (!f.rain) return; const F u = f.at(Xf::T(x, 0, z) * Xf::RZ(0.12f));
  u.cyl(0, y * 0.5f, 0, 0.05f, y, 0.05f, C(70, 60, 60)); u.dome(0, y, 0, 2.4f, 1.0f, 2.4f, col); u.dome(0, y + 0.02f, 0, 1.2f, 1.0f, 1.2f, mulc(col, 1.2f)); u.sph(0, y + 0.52f, 0, 0.12f, kGold);
}

// ----------------------------------------------------------------------------------------------------------------- scenes
static void sTelly(const F& f, float hd) {
  const float zb = -hd + 0.75f;                                               // the telly stands against the back, looks at the street
  f.rbx(0, 0.4f, zb, 2.6f, 0.8f, 0.8f, C(150, 100, 60), 0, MAT_WOOD); f.rbx(0, 1.55f, zb, 2.3f, 1.4f, 0.4f, C(40, 40, 48), 0, MAT_GLOSS);
  const float kk0 = std::fmod(f.t * 2.f, 3.f); const Color scr = kk0 < 1 ? C(255, 120, 190) : (kk0 < 2 ? C(110, 220, 255) : C(255, 235, 110));
  f.box(0, 1.55f, zb + 0.21f, 2.0f, 1.1f, 0.03f, scr); f.add(P_BOX, Xf::T(0, 1.55f, zb + 0.23f) * Xf::S(2.0f, 1.1f, 0.01f), scr, Mode::Toon, exOf(0, MAT_EMIT));
  f.sph(-0.5f + std::fmod(f.t * 0.7f, 1.2f), 1.5f + std::sin(f.t * 5.f) * 0.15f, zb + 0.24f, 0.28f, 0.28f, 0.03f, kWhite);                         // a bouncing ball on the screen
  f.cap(-0.4f, 2.5f, zb, 0.04f, 0.7f, 0.04f, C(150, 150, 160), 0, 0.5f); f.cap(0.4f, 2.5f, zb, 0.04f, 0.7f, 0.04f, C(150, 150, 160), 0, -0.5f);
  f.glow(0, 1.55f, zb + 1.2f, 4.f, scr, 0.18f);
  const F s = f.at(Xf::T(0.2f, 0, 0.7f) * Xf::RY(PI_F));                       // the sofa, back to the street
  s.rbx(0, 0.32f, 0, 3.8f, 0.64f, 1.3f, C(210, 80, 90), 0, MAT_SIDING); s.rbx(0, 0.95f, -0.52f, 3.8f, 0.9f, 0.3f, C(190, 66, 78)); for (int k = -1; k <= 1; k += 2) s.rbx(k * 1.95f, 0.55f, 0, 0.3f, 0.8f, 1.3f, C(190, 66, 78));
  const float turn = smooth((f.near - 0.15f) / 0.5f);
  Per d = dad(); d.sit = true; d.turn = turn; waveArm(d, f, true, 0.f); d.aL = -1.3f * (1.f - f.near) ; d.seed = 1;
  { const F a = s.at(-1.2f, 0.6f, 0.05f); person(a, d); }
  Per m = mum(); m.sit = true; m.turn = turn; m.seed = 2; if (f.near > 0.4f) waveArm(m, f.at(0, 0, 0), true, 1.f);
  { const F a = s.at(1.2f, 0.6f, 0.05f); person(a, m); }
  Per k = kid(1); k.sit = true; k.turn = turn; k.seed = 3; k.aL = k.aR = -0.9f; { const F a = s.at(0.0f, 0.62f, 0.05f); person(a, k); }
  // popcorn: the bowl pops now and then
  const F bw = s.at(0, 0.0f, 0.55f); bw.cyl(0, 1.25f, 0, 0.5f, 0.26f, 0.5f, C(240, 90, 90)); for (int i = 0; i < 9; i++) bw.sph(std::sin(i * 2.1f) * 0.16f, 1.43f + 0.04f * (i % 3), std::cos(i * 1.7f) * 0.14f, 0.13f, kWhite);
  for (int i = 0; i < 2; i++) { const float u = std::fmod(f.t * 0.8f + i * 0.5f, 1.f); bw.sph(0.05f * i, 1.45f + u * 0.9f * (1.f - u) * 3.2f, 0.f, 0.13f, kWhite); }
  lamp(f, 3.9f, -1.5f);
  const float hw = hd * 1.45f; wallStub(f, -hw - 0.3f, -0.4f, 0.4f, 3.0f, 2.2f, C(150, 190, 230), PI_F * 0.5f);        // the one shelf that is left
  f.box(-hw + 0.0f, 1.9f, -0.4f, 1.0f, 0.09f, 1.9f, C(150, 100, 60)); for (int i = 0; i < 3; i++) f.box(-hw + 0.0f, 2.15f, -1.0f + i * 0.28f, 0.45f, 0.5f, 0.2f, i % 2 ? C(220, 70, 70) : C(70, 120, 220));
  catOnShelf(f, -hw + 0.0f, 1.94f, 0.3f, 0.3f);
  umbrella(f, 0.2f, 0.7f, 2.8f, C(250, 200, 50));
}
static void sSpaghetti(const F& f, float) {
  const F tb = f.at(0, 0, 0.1f); tb.cyl(0, 0.5f, 0, 0.35f, 1.0f, 0.35f, C(140, 96, 60)); tb.cyl(0, 1.02f, 0, 3.4f, 0.14f, 3.4f, C(240, 240, 235)); tb.cyl(0, 1.0f, 0, 3.0f, 0.16f, 3.0f, C(230, 70, 70));
  for (int i = 0; i < 6; i++) tb.box(std::cos(i * 1.05f) * 1.4f, 1.09f, std::sin(i * 1.05f) * 1.4f, 0.5f, 0.02f, 0.5f, C(250, 250, 250), i * 0.5f);
  const float turn = smooth((f.near - 0.1f) / 0.5f);
  for (int i = 0; i < 4; i++) {                                                       // four chairs, four people, four plates
    const float a = i * PI_F * 0.5f + 0.5f, x = std::sin(a) * 2.0f, z = std::cos(a) * 1.8f;
    const F p = tb.at(Xf::T(x, 0, z) * Xf::RY(a + PI_F)); p.rbx(0, 0.28f, -0.2f, 0.9f, 0.56f, 0.8f, C(120, 160, 220)); p.rbx(0, 0.9f, -0.62f, 0.9f, 0.7f, 0.1f, C(120, 160, 220));
    Per q = i == 0 ? dad() : (i == 1 ? mum() : (i == 2 ? kid(0) : kid(1))); q.sit = true; q.turn = turn * (i == 3 ? 1.f : 0.6f); q.seed = (float)i;
    const float sa = f.t * 0.7f; const float da = std::fabs(std::fmod(sa + PI_F * 4.f - a, PI_F * 2.f) - PI_F);       // the salt goes round: whoever it passes reaches
    if (da > 2.4f) { q.aR = -1.35f; q.aL = -0.4f; }
    if (i == 2 && f.near > 0.5f) { q.aR = -1.5f; }
    if (i == 3) { q.aL = -0.9f; q.aR = -0.5f - std::fabs(osc(f, 3.f)) * 0.7f; q.nod = std::fabs(osc(f, 3.f)) * 0.2f; }       // twirling
    person(p.at(0, 0.62f, 0.05f), q);
    const F pl = tb.at(Xf::T(x * 0.58f, 1.1f, z * 0.58f)); pl.cyl(0, 0.0f, 0, 0.8f, 0.05f, 0.8f, kWhite); pl.sph(0, 0.1f, 0, 0.5f, 0.2f, 0.5f, C(255, 225, 120));
    pl.sph(0.05f, 0.24f, 0.0f, 0.3f, C(220, 60, 50)); pl.sph(-0.12f, 0.2f, 0.12f, 0.16f, C(130, 60, 40)); for (int k = 0; k < 3; k++) pl.cap(-0.2f + k * 0.2f, 0.15f, 0.2f, 0.04f, 0.4f, 0.04f, C(255, 225, 120), 0, 0.6f);
  }
  { const float sa = f.t * 0.7f; const float r = 1.05f; tb.cyl(std::sin(sa) * r, 1.28f + std::fabs(std::sin(sa * 2.f)) * 0.2f, std::cos(sa) * r, 0.16f, 0.3f, 0.16f, C(240, 245, 250)); tb.sph(std::sin(sa) * r, 1.46f + std::fabs(std::sin(sa * 2.f)) * 0.2f, std::cos(sa) * r, 0.15f, kGold); }   // the salt
  { const float u = std::fmod(f.t * 0.5f, 1.f); tb.cap(1.3f, 1.4f - u * 0.2f, 0.9f, 0.04f, 0.9f - u * 0.5f, 0.04f, C(255, 225, 120), 0, 0.3f); }   // a strand being slurped
  lamp(f, -4.1f, -1.9f); umbrella(f, 0.f, 0.1f, 3.0f, C(90, 190, 120));
}
static void sBath(const F& f, float hd) {
  const F tb = f.at(0, 0, -hd * 0.1f);
  tb.sph(0, 0.55f, 0, 3.3f, 1.1f, 1.7f, kWhite); tb.add(P_TORUS, Xf::T(0, 1.0f, 0) * Xf::S(3.2f, 0.9f, 1.6f), kWhite, Mode::Toon, exOf(0, MAT_GLOSS)); tb.sph(0, 0.9f, 0, 2.7f, 0.18f, 1.3f, C(130, 205, 255));
  for (int k = -1; k <= 1; k += 2) for (int j = -1; j <= 1; j += 2) tb.sph(k * 1.1f, 0.1f, j * 0.55f, 0.28f, C(215, 185, 80));
  Per d = dad(); d.sit = true; d.hair = C(120, 90, 60); d.hairStyle = 0; d.turn = 0.2f; const float close = smooth((f.near - 0.2f) / 0.35f);
  d.aL = -1.4f; d.aR = -0.4f; d.sR = 0.5f;
  { const F p = tb.at(Xf::T(-0.5f, 0.35f, -0.1f)); person(p, d); }
  for (int i = 0; i < 26; i++) { const float a = i * 2.4f, r = std::sqrt((i % 9 + 1) / 10.f); tb.sph(std::cos(a) * r * 1.4f, 1.05f + 0.06f * std::sin(f.t * 2.f + i), std::sin(a) * r * 0.62f, 0.3f + 0.12f * ((i * 7) % 3), i % 3 ? C(250, 252, 255) : C(205, 235, 255)); }
  const F du = tb.at(Xf::T(0.9f, 1.18f + 0.04f * osc(f, 2.5f), 0.1f) * Xf::RY(osc(f, 0.6f) * 0.5f)); du.sph(0, 0, 0, 0.5f, 0.36f, 0.6f, kGold); du.sph(0, 0.28f, 0.18f, 0.34f, kGold); du.cone(0, 0.27f, 0.4f, 0.14f, 0.2f, 0.1f, C(250, 130, 40), PI_F * 0.5f); du.eyes(0, 0.34f, 0.3f, 0.04f, 0.05f, 0, 0);
  // the shower curtain: open at the left end, pulled across when somebody is close
  const float cl = close; const float z = 1.15f;
  tb.cyl(0, 3.3f, z, 0.06f, 5.f, 0.06f, C(190, 190, 200), 0, PI_F * 0.5f);
  for (int i = 0; i < 9; i++) {
    const float u = i / 8.f; const float x = lerpf(-2.35f + u * 0.5f, -2.35f + u * 4.7f, cl) + std::sin(f.t * 3.f + i) * 0.03f * cl;
    tb.box(x, 1.85f, z + 0.05f * std::sin(i * 1.7f), lerpf(0.4f, 0.62f, cl), 3.0f, 0.05f, i % 2 ? C(120, 200, 255) : C(255, 150, 200));
    tb.sph(x, 3.3f, z, 0.12f, kWhite);
  }
  { const float vis = smooth(cl * 3.f - 1.7f); if (vis > 0.01f) { tb.sph(-0.45f, 2.3f, z + 0.08f, 0.2f, kWhite); tb.sph(0.0f, 2.3f, z + 0.08f, 0.2f, kWhite); tb.sph(-0.45f, 2.3f, z + 0.14f, 0.09f, kInk); tb.sph(0.0f, 2.3f, z + 0.14f, 0.09f, kInk); tb.cap(0.4f, 2.5f, z, 0.1f, 0.5f, 0.1f, kSkin, 0, 0.5f); } }   // peeking out
  Per k = kid(0); k.turn = 1.f; k.aR = -1.2f; k.hair = C(250, 200, 80); const F kk = f.at(Xf::T(3.3f, 0, 1.2f) * Xf::RY(-0.5f)); person(kk, k);
  umbrella(f, -0.5f, -0.6f, 3.2f, C(255, 120, 150));
}
static void sKnit(const F& f, float hd) {
  const float hw = hd * 1.4f;
  const F ch = f.at(Xf::T(-1.8f, 0, -0.9f));           // armchair
  ch.rbx(0, 0.35f, 0, 1.9f, 0.7f, 1.6f, C(100, 150, 110), 0, MAT_SIDING); ch.rbx(0, 1.15f, -0.65f, 1.9f, 1.6f, 0.35f, C(80, 130, 90)); for (int k = -1; k <= 1; k += 2) ch.rbx(k * 1.0f, 0.65f, 0, 0.3f, 0.7f, 1.6f, C(80, 130, 90));
  Per g = gran(); g.sit = true; g.turn = smooth((f.near - 0.15f) / 0.5f);
  g.aL = -1.2f + osc(f, 11.f) * 0.12f; g.aR = -1.2f - osc(f, 11.f) * 0.12f; g.sL = 0.15f; g.sR = -0.15f;
  person(ch.at(0, 0.7f, 0.15f), g);
  for (int k = -1; k <= 1; k += 2) ch.cap(k * 0.25f + 0.1f * osc(f, 11.f, k), 1.2f, 0.8f, 0.05f, 1.2f, 0.05f, C(230, 230, 235), PI_F * 0.5f - 0.3f * k, -0.5f * k);    // needles
  ch.box(0, 0.98f, 0.5f, 1.3f, 0.12f, 0.9f, C(230, 120, 140));                                                                                   // blanket on the lap
  // the scarf: it goes all the way round the room, along the wall stubs, and slowly crawls along
  const float mx = hw - 0.6f, mz = hd - 0.6f; const int N = 74; const float per = 4.f * (mx + mz);
  for (int i = 0; i < N; i++) {
    float d = std::fmod(i * per / N + f.t * 0.35f, per), x, z, yaw;
    if (d < 2 * mx) { x = -mx + d; z = mz; yaw = 0; } else if (d < 2 * mx + 2 * mz) { x = mx; z = mz - (d - 2 * mx); yaw = PI_F * 0.5f; } else if (d < 4 * mx + 2 * mz) { x = mx - (d - 2 * mx - 2 * mz); z = -mz; yaw = 0; } else { x = -mx; z = -mz + (d - 4 * mx - 2 * mz); yaw = PI_F * 0.5f; }
    f.box(x, 0.17f + 0.03f * std::sin(i * 1.3f + f.t), z, per / N * 1.15f, 0.13f, 0.5f, (i / 3) % 2 ? C(240, 90, 110) : ((i / 3) % 4 == 0 ? C(255, 220, 90) : C(100, 190, 240)), yaw);
  }
  for (int i = 0; i < 6; i++) f.box(-1.8f + 0.1f * i, 0.2f, -0.1f + i * 0.28f, 0.5f, 0.1f, 0.4f, i % 2 ? C(240, 90, 110) : C(255, 220, 90), 0.3f - 0.1f * i);   // from the needles to the floor
  const F yb = f.at(Xf::T(-0.6f + std::sin(f.t * 0.6f) * 0.2f, 0.3f, 0.9f) * Xf::RX(f.t * 2.f)); yb.sph(0, 0, 0, 0.5f, C(240, 90, 110)); yb.tor(0, 0, 0, 0.52f, 0.52f, 0.2f, C(255, 160, 180));
  // a plate of biscuits when somebody comes close
  const float off = smooth((f.near - 0.4f) / 0.4f);
  if (off > 0.05f) { const F p = ch.at(Xf::T(0.2f, 1.1f, 0.85f + off * 0.2f)); p.cyl(0, 0, 0, 0.6f, 0.05f, 0.6f, kWhite); cookie(p, -0.1f, 0.06f, 0); cookie(p, 0.12f, 0.08f, 0.08f); }
  const F rg = f.at(Xf::T(1.5f, 0.14f, 0.1f)); rg.disc(0, 0, 0, 3.2f, C(210, 90, 90)); rg.disc(0, 0.01f, 0, 2.2f, C(250, 220, 160)); rg.disc(0, 0.02f, 0, 1.2f, C(90, 150, 210));
  lamp(f, hw - 0.8f, -hd + 0.8f); umbrella(f, -1.8f, -0.4f, 2.7f, C(140, 100, 220));
}
static void sFort(const F& f, float hd) {
  const float hw = hd * 1.4f;
  const F bk = f.at(Xf::T(-hw + 1.7f, 0, -hd + 1.4f));          // bunk bed
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) bk.cyl(sx * 1.05f, 1.5f, sz * 0.55f, 0.12f, 3.0f, 0.12f, C(160, 110, 70));
  bk.rbx(0, 0.7f, 0, 2.2f, 0.25f, 1.2f, C(250, 250, 255)); bk.rbx(0, 2.2f, 0, 2.2f, 0.25f, 1.2f, C(250, 250, 255)); bk.rbx(0, 0.88f, 0, 2.1f, 0.12f, 1.1f, C(110, 170, 240)); bk.rbx(0, 2.38f, 0, 2.1f, 0.12f, 1.1f, C(110, 170, 240));
  bk.cap(1.25f, 1.5f, 0, 0.1f, 1.6f, 0.1f, C(160, 110, 70), 0, 0.12f); for (int i = 0; i < 4; i++) bk.cyl(1.3f, 0.6f + i * 0.5f, 0.0f, 0.5f, 0.06f, 0.06f, C(160, 110, 70), 0, PI_F * 0.5f);
  { Per k = kid(0); k.sit = true; k.turn = smooth((f.near - 0.1f) / 0.4f); const float up = std::fabs(osc(f, 4.f)) * 0.35f; waveArm(k, f, true, f.near > 0.3f ? 1.f : 0.f); k.aL = -0.5f; person(bk.at(-0.3f, 2.5f + up, 0.0f), k); }   // bouncing on the top bunk
  { const F fr = f.at(Xf::T(1.2f, 0, 0.4f)); fr.add(P_PRISM, Xf::T(0, 1.15f, 0) * Xf::S(4.4f, 2.3f, 3.6f), C(255, 160, 110)); fr.add(P_PRISM, Xf::T(0, 1.1f, 0.12f) * Xf::S(3.9f, 2.0f, 3.5f), C(255, 215, 150));
    fr.add(P_PRISM, Xf::T(0, 0.95f, 0.4f) * Xf::S(1.6f, 1.6f, 3.5f), C(66, 44, 70));
    for (int i = 0; i < 5; i++) fr.sph(-2.4f + i * 1.15f, 0.25f + 0.08f * (i % 2), 1.9f - 0.2f * (i % 3), 0.9f, 0.6f, 0.7f, i % 2 ? C(250, 120, 160) : (i % 3 ? C(120, 210, 255) : C(255, 230, 100)));       // pillows
    for (int k = -1; k <= 1; k += 2) fr.cap(k * 2.0f, 2.5f, 0.0f, 0.06f, 1.4f, 0.06f, C(150, 100, 60), 0, k * 0.4f);
    Per a = kid(1); a.sit = true; a.turn = 1.f; a.aR = -1.5f; person(fr.at(0.5f, 0.1f, 0.9f), a);                     // peeking out with a torch
    const float sw = std::sin(f.t * 1.3f) * 0.6f; fr.add(P_CONE, Xf::T(0.3f, 1.1f, 2.1f) * Xf::RY(sw) * Xf::RX(PI_F * 0.5f) * Xf::T(0, 1.2f, 0) * Xf::S(1.1f, 2.6f, 1.1f), C(255, 245, 160, 255), Mode::Add, 0.f);
    fr.glow(0.3f + sw * 0.6f, 0.9f, 3.0f, 2.2f, C(255, 245, 170), 0.35f);
    Per b = kid(0); b.turn = 1.f; b.sit = true; b.hair = C(60, 40, 30); if (f.near > 0.35f) { b.aL = -1.6f; b.sL = 0.2f; } const F bb = fr.at(Xf::T(-1.5f, 0.1f, 1.3f) * Xf::RY(0.2f)); person(bb, b);
    if (f.near > 0.55f) cookie(bb, 0.0f, 0.95f, 0.9f);
  }
  lamp(f, hw - 0.7f, -hd + 0.9f); umbrella(f, 1.0f, 0.7f, 3.3f, C(250, 90, 90));
}
static void tentacle(const F& f, float ph, float len, Color col, float curl) {
  Xf w = Xf::S(1.f); for (int i = 0; i < 5; i++) { w = w * Xf::RZ(std::sin(f.t * 2.2f + ph + i * 0.7f) * curl) * Xf::RX(std::cos(f.t * 1.7f + ph + i) * 0.1f); f.add(P_CAPSULE, w * Xf::T(0, len * 0.5f, 0) * Xf::S(0.22f - i * 0.03f, len, 0.22f - i * 0.03f), col); w = w * Xf::T(0, len * 0.92f, 0); }
}
static void sOctopus(const F& f, float hd) {
  const float turn = smooth((f.near - 0.1f) / 0.5f); const float hw = hd * 1.4f;
  const Color pur = C(170, 110, 220), pur2 = C(210, 160, 245);
  const F ch = f.at(Xf::T(0, 0, -0.9f)); ch.rbx(0, 0.3f, 0, 3.0f, 0.6f, 1.8f, C(250, 160, 60), 0, MAT_SIDING); ch.rbx(0, 1.3f, -0.7f, 3.0f, 1.9f, 0.4f, C(230, 130, 40));
  const F mu = ch.at(Xf::T(0, 0.7f, 0.0f) * Xf::RY(clampf(f.lookAng(), -1.2f, 1.2f) * turn * 0.4f));
  mu.sph(0, 1.0f, 0, 1.7f, 1.9f, 1.6f, pur); mu.sph(0, 1.9f, -0.1f, 1.3f, 0.7f, 1.2f, pur2); mu.eyes(0, 1.15f, 0.65f, 0.19f, 0.34f, clampf(f.lookAng() * 0.2f * turn, -0.5f, 0.5f), 0.f, f.blink(5));
  mu.dome(0, 2.2f, 0, 1.2f, 0.45f, 1.1f, C(255, 230, 120)); mu.sph(0.5f, 2.55f, 0, 0.3f, C(250, 90, 140));
  mu.tor(-0.3f, 1.2f, 0.78f, 0.45f, 0.45f, 0.1f, C(60, 60, 70), PI_F * 0.5f);
  for (int i = 0; i < 8; i++) {                                                // eight hands, eight things to do
    const float a = (i - 3.5f) * 0.36f; const F t = mu.at(Xf::T(std::sin(a) * 0.9f, 0.55f, 0.5f + std::cos(a) * 0.15f) * Xf::RY(a) * Xf::RX(1.9f - (i == 7 && f.near > 0.3f ? 0.7f : 0.f)));
    tentacle(t, i * 0.9f, 0.6f, i % 2 ? pur : pur2, 0.28f + (i == 7 ? 0.5f * std::sin(f.t * 8.f) * f.near : 0.f));
    const V3 tip = t.b.t; (void)tip;
  }
  mu.cap(-1.1f, 0.85f, 0.6f, 0.04f, 1.0f, 0.04f, C(230, 230, 235), 0, 0.6f); mu.box(0.9f, 0.45f, 0.95f, 0.5f, 0.07f, 0.4f, C(250, 250, 255)); mu.cyl(1.4f, 0.55f, 0.8f, 0.3f, 0.3f, 0.3f, C(250, 120, 120));
  mu.cyl(1.4f, 0.75f, 0.8f, 0.22f, 0.02f, 0.22f, C(140, 80, 40));
  for (int i = 0; i < 4; i++) { const float u = std::fmod(f.t * 0.4f + i * 0.25f, 1.f); f.sph(-1.0f + std::sin(i * 3.f) * 0.5f, 1.5f + u * 2.5f, -0.4f + std::cos(i * 2.f) * 0.4f, 0.15f + 0.1f * (i % 2), C(200, 235, 255)); }    // bubbles
  for (int k = 0; k < 2; k++) {                                                  // two little ones on the rug, in their own world
    const F b = f.at(Xf::T(k ? 2.6f : -2.7f, 0.0f, 0.9f - k * 0.4f) * Xf::RY(k ? -0.4f : 0.4f * (1 + turn) + turn * clampf(f.lookAng(), -1.5f, 1.5f) * 0.5f)); const Color col = k ? C(255, 150, 120) : C(110, 200, 230);
    const float hop = std::fabs(osc(f, 4.f, k * 2.f)) * 0.15f; b.sph(0, 0.65f + hop, 0, 0.9f, 0.95f, 0.85f, col); b.eyes(0, 0.75f + hop, 0.35f, 0.12f, 0.2f, 0, 0, f.blink(k)); b.cone(0, 1.35f + hop, 0, 0.3f, 0.3f, 0.3f, k ? C(255, 220, 90) : C(250, 90, 140));
    for (int i = 0; i < 4; i++) { const F t = b.at(Xf::T((i - 1.5f) * 0.2f, 0.3f, 0.2f) * Xf::RX(1.9f)); tentacle(t, i + k * 3.f, 0.3f, col, 0.35f); }
  }
  f.at(Xf::T(0, 0.14f, 1.4f)).disc(0, 0, 0, 5.2f, C(120, 190, 220)); lamp(f, hw - 0.8f, -hd + 0.8f); umbrella(f, 0.0f, -0.9f, 4.0f, C(80, 190, 190));
}
static void sNews(const F& f, float hd) {
  const float zb = -hd + 1.1f; const float hw = hd * 1.4f;
  wallStub(f, -1.7f, -hd + 0.3f, 0.3f, 3.0f, 0.3f, C(200, 170, 230), PI_F * 0.5f); wallStub(f, 1.7f, -hd + 0.3f, 0.3f, 3.0f, 0.3f, C(200, 170, 230), PI_F * 0.5f);
  const F t = f.at(0, 0, zb);                                                      // the throne
  t.rbx(0, 0.4f, -0.25f, 0.9f, 0.8f, 0.5f, kWhite, 0, MAT_GLOSS); t.rbx(0, 1.0f, -0.55f, 0.95f, 1.0f, 0.4f, kWhite, 0, MAT_GLOSS); t.cyl(0, 0.78f, 0.1f, 0.85f, 0.14f, 0.95f, kWhite); t.rbx(0, 1.4f, -0.5f, 0.9f, 0.4f, 0.4f, C(240, 245, 250));
  Per p; p.sit = true; p.shirt = C(110, 190, 150); p.pants = C(240, 240, 120); p.hair = C(110, 110, 120); p.stache = true; p.hairStyle = 0; p.shoe = C(255, 150, 190); p.seed = 4; p.turn = 0.f;
  const float polite = smooth((f.near - 0.25f) / 0.4f); p.aL = -1.3f; p.aR = -1.3f + polite * 0.3f; p.sR = polite * 2.6f; p.sL = -0.0f; p.tilt = 0.f;
  const F ps = t.at(0, 0.85f, 0.18f); person(ps, p);
  const float fl = std::sin(f.t * 1.3f) * 0.04f, drop = polite;      // the newspaper: hides the face, folds down a little for a nod
  const F np = ps.at(Xf::T(0, 1.55f - drop * 0.35f, 0.3f) * Xf::RX(-0.1f + fl)); np.box(-0.28f, 0, 0, 0.55f, 1.0f, 0.04f, C(240, 236, 220), 0.1f); np.box(0.28f, 0, 0, 0.55f, 1.0f, 0.04f, C(236, 232, 214), -0.1f);
  for (int i = 0; i < 5; i++) { np.box(-0.28f, 0.34f - i * 0.17f, 0.03f, 0.4f, 0.03f, 0.01f, C(60, 60, 64)); np.box(0.28f, 0.34f - i * 0.17f, 0.03f, 0.4f, 0.03f, 0.01f, C(60, 60, 64)); }
  np.box(0, 0.3f, 0.03f, 0.3f, 0.25f, 0.01f, C(150, 190, 230));
  const F hat = ps.at(Xf::T(0.0f, 1.95f + polite * 0.75f, 0.2f) * Xf::RZ(polite * -0.3f)); hat.cyl(0, 0, 0, 0.7f, 0.06f, 0.7f, C(40, 40, 50)); hat.cyl(0, 0.3f, 0, 0.46f, 0.55f, 0.46f, C(40, 40, 50)); hat.cyl(0, 0.12f, 0, 0.48f, 0.12f, 0.48f, kRed);
  if (polite > 0.3f) { ps.cap(0.56f, 2.3f, 0.2f, 0.14f, 0.5f, 0.14f, p.shirt, 0, -0.4f); ps.sph(0.62f, 2.57f, 0.2f, 0.17f, kSkin); }
  t.cyl(1.4f, 0.4f, -0.1f, 0.4f, 0.4f, 0.4f, kWhite); t.cyl(1.4f, 0.4f, -0.1f, 0.15f, 0.42f, 0.15f, C(160, 140, 120));      // spare roll
  // a lone bit of curtain and a tiny window with a plant: the little room that stays
  const F pl = f.at(Xf::T(-hw + 0.9f, 0, 0.8f)); pl.cyl(0, 0.3f, 0, 0.6f, 0.6f, 0.6f, C(210, 110, 70)); for (int i = 0; i < 5; i++) pl.cap(0, 1.0f, 0, 0.1f, 0.9f, 0.1f, C(70, 190, 90), 0.5f * std::sin(i * 2.f), 0.3f * std::cos(i * 2.f) + std::sin(f.t * 1.5f + i) * 0.05f, i);
  lamp(f, hw - 0.8f, 0.6f); umbrella(f, 0.f, zb, 3.4f, C(120, 160, 240));
}

// ----------------------------------------------------------------------------------------------------------------- the floor plan
static void doorFrame(const F& f, const Lot* lot, float bell, Color wood, Color doorCol, float hd) {
  const F d = f.at(0, 0, hd + 0.05f);
  d.box(-0.75f, 1.3f, 0, 0.18f, 2.6f, 0.2f, wood); d.box(0.75f, 1.3f, 0, 0.18f, 2.6f, 0.2f, wood); d.box(0, 2.62f, 0, 1.8f, 0.2f, 0.2f, wood);
  const float open = bell >= 1.1f && bell < 3.6f ? smooth((bell - 1.1f) / 0.5f) * (1.f - smooth((bell - 3.2f) / 0.4f)) : 0.f;
  const F lf = d.at(Xf::T(-0.66f, 0, 0.05f) * Xf::RY(-open * 1.7f)); lf.rbx(0.66f, 1.2f, 0, 1.3f, 2.4f, 0.1f, doorCol, 0, MAT_WOOD); lf.sph(1.15f, 1.15f, 0.08f, 0.14f, kGold);
  for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) lf.box(0.66f + (i ? 0.26f : -0.26f), 0.8f + j * 0.8f, 0.07f, 0.4f, 0.6f, 0.04f, mulc(doorCol, 0.8f));
  d.cyl(1.05f, 1.2f, 0.1f, 0.2f, 0.04f, 0.2f, kGold, PI_F * 0.5f); const bool ring = bell >= 0 && bell < 0.7f;
  d.sph(1.05f, 1.2f, 0.14f, 0.12f, ring ? C(255, 120, 120) : C(255, 255, 255)); d.sph(-1.05f, 1.55f, 0.1f, 0.22f, 0.26f, 0.05f, C(255, 255, 255)); d.box(-1.05f, 1.55f, 0.13f, 0.1f, 0.14f, 0.02f, C(60, 60, 70));
  f.at(0, 0.13f, hd + 1.1f).box(0, 0, 0, 1.5f, 0.05f, 0.9f, C(120, 75, 55));
  if (ring) { d.glow(1.05f, 1.2f, 0.4f, 1.6f, C(255, 230, 120), 0.7f); for (int i = 0; i < 3; i++) d.sph(1.6f + i * 0.35f, 1.9f + std::sin(bell * 20.f + i) * 0.1f, 0.2f, 0.18f, 0.12f, 0.1f, C(255, 220, 90)); }     // ding dong
  if (open > 0.4f) { Per p = kid(0); p.turn = 1.f; waveArm(p, f.at(0, 0, 0), true, 1.f); const F q = f.at(Xf::T(0.1f, 0.1f, hd - 0.7f)); person(q.at(Xf::S(1.f + 0.f)), p); }
  (void)lot;
}

static void scene(const F& f, int sc, float hd) {
  switch (sc) { case 0: sTelly(f, hd); break; case 1: sSpaghetti(f, hd); break; case 2: sBath(f, hd); break; case 3: sKnit(f, hd); break; case 4: sFort(f, hd); break; case 5: sOctopus(f, hd); break; default: sNews(f, hd); break; }
}
static float closeness(const Game* g, V3 at, V3& look) {
  look = at + V3{0, 1.5f, 6.f}; float bd = 1e9f;
  if (g) for (const Player& p : g->pl) if (p.joined && p.ctl != Ctl::Away && p.st != PState::Cab) { const float d = distXZ(p.pos, at); if (d < bd) { bd = d; look = p.pos + V3{0, 1.5f, 0}; } }
  return 1.f - smooth((bd - 4.f) / 9.f);
}
void drawFamilyScene(DrawCtx& c, int sc, V3 at, float yaw, float hw, float hd, float t, float cl, V3 look, bool rain, float bell, Color wall, int seed) {
  F f{c, Xf::T(at.x, 0.12f, at.z) * Xf::RY(yaw)}; f.t = t; f.near = cl; f.look = look; f.rain = rain;
  const Color paper = mulc(wall, 0.92f);
  doorFrame(f, nullptr, bell, C(150, 100, 64), C(80, 150, 220), hd);
  (void)paper; (void)hw;
  (void)seed;
  scene(f, sc, hd);
}
void drawFamily(DrawCtx& c, const Game& g, const UpTent& t, const Lot& l, const Mood& m) {
  V3 look; const float cl = closeness(&g, t.pos, look);
  drawFamilyScene(c, t.scene, t.pos, t.yaw, t.hw, t.hd, c.time, cl, look, m.rain || std::getenv("CC_RAINY") != nullptr, t.bell, l.wall, t.lot);
}

}  // namespace cc
