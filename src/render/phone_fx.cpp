#include "render/phone_fx.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static Color partyCol(int i) { static const Color p[] = {{255, 90, 120, 255}, {90, 205, 255, 255}, {255, 222, 70, 255}, {130, 225, 120, 255}, {205, 130, 255, 255}, {255, 160, 70, 255}}; return p[((i % 6) + 6) % 6]; }
static float popIn(float age, float d = 0.5f) { if (age <= 0) return 0.f; float u = age / d; return u >= 1.f ? 1.f : u * (1.f + 0.7f * std::sin(u * PI_F)); }
static float hashf(int i) { uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (h & 0xFFFFFF) / 16777216.f; }
static void shadowBlob(DrawCtx& c, V3 p, float s) { c.g.add(P_DISC, Xf::T(p.x, 0.03f, p.z) * Xf::S(s, 1, s), C(0, 0, 0), Mode::Shadow, 0.7f); }

static void heart(Gfx& g, const Xf& f, float s, Color col, Mode mode = Mode::Soft) {
  for (int k = -1; k <= 1; k += 2) g.add(P_SPHERE, f * Xf::T(k * 0.23f * s, 0.2f * s, 0) * Xf::RZ(k * -0.6f) * Xf::S(0.56f * s, 0.7f * s, 0.34f * s), col, mode);
  g.add(P_CONE, f * Xf::T(0, -0.2f * s, 0) * Xf::RX(PI_F) * Xf::S(0.84f * s, 0.75f * s, 0.32f * s), col, mode);
}
static void duck(Gfx& g, const Xf& f, float time, float seed) {   // a rubber duck about 1 m tall
  M m{g, f, 0, Mode::Soft}; Color y = C(255, 216, 40), o = C(255, 140, 30);
  float w = std::sin(time * 5.f + seed) * 0.04f;
  m.sph(0, 0.3f, -0.05f, 0.75f, 0.58f, 0.95f, y); m.cone(0, 0.52f, -0.5f, 0.28f, 0.36f, 0.2f, y, -1.0f);
  for (int s = -1; s <= 1; s += 2) m.sph(s * 0.36f, 0.36f, -0.08f, 0.16f, 0.3f, 0.5f, C(246, 192, 25));
  m.sph(w, 0.78f, 0.16f, 0.54f, 0.52f, 0.52f, y); m.sph(w, 0.74f, 0.45f, 0.34f, 0.1f, 0.3f, o); m.sph(w, 0.67f, 0.42f, 0.26f, 0.07f, 0.22f, C(225, 110, 20));
  for (int s = -1; s <= 1; s += 2) { m.sph(w + s * 0.13f, 0.88f, 0.36f, 0.19f, 0.22f, 0.12f, C(255, 255, 255)); m.sph(w + s * 0.11f, 0.88f, 0.42f, 0.08f, 0.09f, 0.05f, C(15, 12, 18)); }
}
static void goose(Gfx& g, const Xf& f, float t, float walk, bool crown, float carry) {
  M m{g, f, 0, Mode::Soft}; Color w = C(250, 250, 252), o = C(255, 150, 20);
  float wd = std::sin(t * 11.f) * 0.14f * walk, nod = std::sin(t * 11.f) * 0.05f * walk;
  m.sph(0, 0.6f, -0.05f, 0.75f, 0.6f, 1.0f, w); m.sph(0, 0.68f, -0.55f, 0.35f, 0.3f, 0.5f, C(235, 235, 240));
  m.cyl(0, 1.1f, 0.35f, 0.18f, 0.8f, 0.18f, w, 0.3f, 0); m.sph(0, 1.5f, 0.55f + nod, 0.42f, 0.38f, 0.45f, w);
  m.box(0, 1.46f, 0.85f + nod, 0.2f, 0.09f, 0.35f, o); if (carry > 0) m.box(0, 1.38f, 0.83f + nod, 0.18f, 0.05f, 0.3f, C(225, 120, 15), 0, 0.4f);
  m.eyes(0, 1.56f, 0.62f + nod, 0.09f, 0.1f, 0.f, 0.f);
  for (int s = -1; s <= 1; s += 2) { m.box(s * 0.18f, 0.25f, 0.1f + wd * s, 0.12f, 0.5f, 0.12f, o); m.sph(s * 0.18f, 0.03f, 0.2f + wd * s, 0.3f, 0.06f, 0.4f, o); m.sph(s * 0.38f, 0.66f, -0.1f, 0.12f, 0.4f, 0.8f, C(238, 238, 243)); }
  if (crown) drawHat(g, f * Xf::T(0, 1.44f, 0.5f + nod) , 1.15f, 0.2f, Hat::Crown, t, w);
}
static void sheep(Gfx& g, const Xf& f, float t, float walk) {
  M m{g, f, 0, Mode::Soft}; Color w = C(252, 250, 242), k = C(62, 54, 62);
  for (int i = 0; i < 9; i++) { float a = i * 0.7f; m.sph(std::cos(a) * 0.3f, 0.68f + std::sin(i * 1.7f) * 0.13f, std::sin(a) * 0.42f, 0.52f, 0.5f, 0.52f, i % 2 ? w : C(240, 237, 228)); }
  m.sph(0, 0.75f, 0, 0.85f, 0.7f, 1.05f, w); m.sph(0, 0.92f, 0.62f, 0.36f, 0.42f, 0.4f, k); m.sph(0, 1.12f, 0.55f, 0.4f, 0.26f, 0.34f, w);
  for (int s = -1; s <= 1; s += 2) { m.sph(s * 0.25f, 0.96f, 0.56f, 0.22f, 0.1f, 0.12f, k); for (int z = -1; z <= 1; z += 2) m.cyl(s * 0.2f, 0.2f, z * 0.28f + std::sin(t * 13.f + s * z) * 0.08f * walk, 0.11f, 0.42f, 0.11f, k); }
  m.eyes(0, 0.99f, 0.77f, 0.075f, 0.085f, 0, 0);
}
static void raccoonWaiter(Gfx& g, const Xf& f, float t, float run, bool carry) {   // upright raccoon in a hi-vis vest
  M m{g, f, 0, Mode::Soft}; Color gr = C(150, 150, 165), dk = C(48, 44, 58);
  float s1 = std::sin(t * 16.f) * 0.16f * run;
  m.sph(0, 0.52f, 0, 0.52f, 0.66f, 0.46f, gr); m.sph(0, 0.52f, 0, 0.56f, 0.46f, 0.5f, C(255, 140, 30)); m.sph(0, 0.5f, 0, 0.575f, 0.07f, 0.515f, C(250, 250, 210));
  m.sph(0, 1.02f, 0.03f, 0.56f, 0.46f, 0.46f, gr); m.sph(0, 1.04f, 0.16f, 0.52f, 0.17f, 0.26f, dk); m.sph(0, 0.93f, 0.27f, 0.09f, C(20, 18, 24));
  m.eyes(0, 1.07f, 0.24f, 0.085f, 0.1f, 0, 0);
  for (int s = -1; s <= 1; s += 2) { m.cone(s * 0.2f, 1.28f, 0, 0.17f, 0.2f, 0.1f, gr, 0, -s * 0.3f); m.sph(s * 0.14f, 0.13f, s1 * s, 0.18f, 0.28f, 0.24f, dk);
    if (carry) g.add(P_CAPSULE, between(f.apply(V3{s * 0.24f, 0.7f, 0.08f}), f.apply(V3{s * 0.3f, 1.35f, 0.1f}), 0.13f), dk, Mode::Soft);
    else m.sph(s * 0.3f, 0.6f + 0.1f * std::sin(t * 9.f + s), 0.14f, 0.14f, 0.3f, 0.14f, dk); }
  for (int i = 0; i < 4; i++) m.sph(std::sin(t * 4.f + i * 0.6f) * 0.06f * i, 0.36f + i * 0.13f, -0.3f - i * 0.1f, 0.24f, 0.2f, 0.22f, i % 2 ? dk : gr);
}
static void fridge(Gfx& g, const Xf& f, float t, bool bride, float dance) {
  M m{g, f, 0, Mode::Soft}; float sw = std::sin(t * 8.f) * 0.12f * dance;
  Xf b = f * Xf::T(0, std::fabs(std::sin(t * 8.f)) * 0.14f * dance, 0) * Xf::RZ(sw); M q{g, b, 0, Mode::Soft};
  q.rboxm(MAT_GLOSS, 0, 1.15f, 0, 1.0f, 1.9f, 0.8f, 0.14f, C(246, 250, 255));
  float open = 0.25f + 0.45f * std::fabs(std::sin(t * 4.f)) * std::max(dance, 0.35f);
  Xf dr = b * Xf::T(-0.48f, 0.86f, 0.4f) * Xf::RY(-open); g.add(g.rbox(0.12f, 0.1f, 0.3f), dr * Xf::T(0.48f, 0, 0.05f) * Xf::S(0.96f, 1.22f, 0.12f), C(235, 242, 250), Mode::Soft, exOf(0, MAT_GLOSS));
  g.add(P_CYL, dr * Xf::T(0.86f, 0.1f, 0.14f) * Xf::S(0.06f, 0.45f, 0.06f), C(150, 160, 175), Mode::Soft);
  q.rboxm(MAT_EMIT, 0, 0.86f, 0.36f, 0.8f, 1.05f, 0.06f, 0.05f, C(255, 240, 180)); q.sph(-0.2f, 0.6f, 0.42f, 0.2f, C(235, 80, 60)); q.sph(0.1f, 0.62f, 0.42f, 0.22f, C(120, 200, 90)); q.box(0.1f, 1.1f, 0.42f, 0.2f, 0.3f, 0.1f, C(250, 250, 250));
  q.eyes(0, 1.76f, 0.42f, 0.14f, 0.17f, std::sin(t * 2.f) * 0.5f, 0); q.sph(-0.3f, 1.56f, 0.4f, 0.16f, 0.1f, 0.04f, C(255, 150, 180)); q.sph(0.3f, 1.56f, 0.4f, 0.16f, 0.1f, 0.04f, C(255, 150, 180));
  for (int s = -1; s <= 1; s += 2) m.sph(s * 0.26f, 0.1f, 0.06f, 0.28f, 0.2f, 0.4f, C(255, 110, 150));
  if (bride) {
    for (int i = 0; i < 7; i++) { float a = i / 7.f * TAU_F; q.sph(std::cos(a) * 0.36f, 2.15f, std::sin(a) * 0.26f, 0.18f, partyCol(i)); }
    for (int i = 0; i < 4; i++) q.sph(std::sin(t * 3.f + i) * 0.05f, 1.95f - i * 0.42f, -0.5f - i * 0.2f, 1.05f + i * 0.1f, 0.6f, 0.2f, C(255, 255, 255));
  }
}
static void penguin(Gfx& g, const Xf& f, float t, float walk) {   // a polite little gentleman, about 1 m tall
  M m{g, f, 0, Mode::Soft}; Color k = C(40, 46, 70), w = C(252, 252, 255), o = C(255, 160, 40);
  m.sph(0, 0.5f, 0, 0.62f, 0.86f, 0.58f, k); m.sph(0, 0.46f, 0.1f, 0.48f, 0.7f, 0.46f, w);
  m.sph(0, 0.98f, 0.02f, 0.5f, 0.46f, 0.48f, k); for (int s = -1; s <= 1; s += 2) m.sph(s * 0.1f, 0.96f, 0.13f, 0.22f, 0.28f, 0.28f, w);
  m.sph(0, 0.92f, 0.32f, 0.13f, 0.08f, 0.26f, o); m.eyes(0, 1.03f, 0.24f, 0.07f, 0.09f, 0, 0);
  for (int s = -1; s <= 1; s += 2) { m.sph(s * 0.16f, 0.05f, 0.14f + std::sin(t * 12.f) * 0.1f * walk * s, 0.24f, 0.1f, 0.34f, o);
    g.add(P_CAPSULE, between(f.apply(V3{s * 0.27f, 0.72f, 0}), f.apply(V3{s * (0.5f + 0.06f * std::sin(t * 12.f)), 0.42f + 0.1f * std::sin(t * 12.f + s), 0.04f}), 0.14f), k, Mode::Soft); }
  m.rbox(0, 0.72f, 0.27f, 0.2f, 0.1f, 0.08f, 0.03f, C(232, 60, 62)); m.sph(0, 0.72f, 0.32f, 0.07f, C(180, 35, 45));     // bow tie
}
static void policeCar(DrawCtx& c, const Extra& e) {   // small, round, very important, with a donut on the roof
  Gfx& g = c.g; float t = c.time; shadowBlob(c, e.pos, 3.4f);
  Xf f = Xf::T(e.pos) * Xf::RY(e.yaw) * Xf::T(0, std::fabs(std::sin(t * 11.f)) * 0.06f * sat(e.spd * 0.3f), 0) * Xf::RZ(std::sin(t * 8.f) * 0.025f); M m{g, f, 0, Mode::Toon};
  Color b = C(58, 104, 226), w = C(250, 252, 255);
  m.rboxm(MAT_GLOSS, 0, 0.78f, 0, 1.9f, 0.8f, 3.6f, 0.34f, b); m.rbox(0, 0.78f, 0, 1.94f, 0.4f, 1.5f, 0.1f, w); m.rboxm(MAT_GLOSS, 0, 1.4f, -0.2f, 1.6f, 0.8f, 1.8f, 0.34f, w);
  m.rbox(0, 1.44f, 0.6f, 1.36f, 0.46f, 0.3f, 0.1f, C(120, 190, 225)); m.eyes(0, 1.3f, 1.42f, 0.28f, 0.32f, std::sin(t * 2.f) * 0.4f, 0); m.rbox(0, 0.62f, 1.82f, 0.8f, 0.12f, 0.06f, 0.05f, C(30, 24, 50));
  for (int s = -1; s <= 1; s += 2) for (int z = -1; z <= 1; z += 2) { m.cyl(s * 0.92f, 0.36f, z * 1.15f, 0.72f, 0.3f, 0.72f, C(36, 36, 42), 0, PI_F * 0.5f); m.cyl(s * 1.08f, 0.36f, z * 1.15f, 0.36f, 0.06f, 0.36f, C(230, 230, 238), 0, PI_F * 0.5f); }
  Xf d = f * Xf::T(0, 2.45f, -0.3f) * Xf::RY(t * 1.2f) * Xf::RX(PI_F * 0.5f); g.add(P_TORUS, d * Xf::S(1.25f, 1.5f, 1.25f), C(222, 160, 96), Mode::Soft); g.add(P_TORUS, d * Xf::T(0, 0.04f, 0) * Xf::S(1.2f, 1.6f, 1.2f), C(255, 130, 185), Mode::Soft);
  for (int i = 0; i < 12; i++) { float a = i * 0.52f; for (int s = -1; s <= 1; s += 2) g.add(P_SPHERE, d * Xf::T(std::cos(a) * 0.44f, s * 0.17f, std::sin(a) * 0.44f) * Xf::S(0.09f), partyCol(i), Mode::Soft); }
  bool on = std::sin(t * 14.f) > 0;
  for (int s = -1; s <= 1; s += 2) { Color l = (s > 0) == on ? C(90, 150, 255) : C(255, 80, 90); m.rboxm(MAT_EMIT, s * 0.5f, 1.9f, 0.3f, 0.4f, 0.24f, 0.34f, 0.1f, l); drawBillboard(c, f.apply(V3{s * 0.5f, 2.f, 0.3f}), 1.6f, l, Mode::Add, (s > 0) == on ? 0.5f : 0.1f); }
}
static void van(DrawCtx& c, const Extra& e, bool amb) {
  Gfx& g = c.g; float t = c.time; shadowBlob(c, e.pos, 3.6f);
  Xf f = Xf::T(e.pos) * Xf::RY(e.yaw) * Xf::T(0, std::fabs(std::sin(t * 11.f)) * 0.06f * sat(e.spd * 0.3f), 0) * Xf::RZ(std::sin(t * 9.f) * 0.03f); M m{g, f, 0, Mode::Toon};
  Color b = amb ? C(252, 252, 255) : C(232, 52, 46);
  m.rboxm(MAT_GLOSS, 0, 1.25f, -0.45f, 1.8f, 1.6f, 2.6f, 0.3f, b); m.rboxm(MAT_GLOSS, 0, 0.95f, 1.15f, 1.72f, 1.0f, 1.3f, 0.32f, b); m.rbox(0, 1.62f, 0.86f, 1.5f, 0.6f, 0.4f, 0.12f, C(120, 190, 225));
  m.rbox(0, 0.9f, -0.2f, 1.86f, 0.22f, 3.3f, 0.06f, amb ? C(255, 130, 165) : C(255, 215, 60));
  m.eyes(0, 1.72f, 1.2f, 0.26f, 0.3f, std::sin(t * 3.f) * 0.4f, 0); m.rbox(0, 0.8f, 1.84f, 0.9f, 0.16f, 0.06f, 0.05f, C(60, 20, 30));
  for (int s = -1; s <= 1; s += 2) { for (int z = -1; z <= 1; z += 2) { m.cyl(s * 0.86f, 0.38f, z * 1.0f, 0.76f, 0.32f, 0.76f, C(36, 36, 42), 0, PI_F * 0.5f); m.cyl(s * 1.03f, 0.38f, z * 1.0f, 0.4f, 0.06f, 0.4f, C(230, 230, 238), 0, PI_F * 0.5f); }
    if (amb) heart(g, f * Xf::T(s * 0.93f, 1.5f, -0.6f) * Xf::RY(PI_F * 0.5f), 0.75f, C(255, 80, 130)); }
  if (amb) heart(g, f * Xf::T(0, 1.4f, -1.78f), 0.8f, C(255, 80, 130));
  bool on = std::sin(t * 14.f) > 0;
  for (int s = -1; s <= 1; s += 2) { Color l = (s > 0) == on ? C(90, 170, 255) : C(255, 110, 180); m.rboxm(MAT_EMIT, s * 0.35f, 2.2f, 0.1f, 0.42f, 0.28f, 0.36f, 0.12f, l); drawBillboard(c, f.apply(V3{s * 0.35f, 2.3f, 0.1f}), 1.7f, l, Mode::Add, (s > 0) == on ? 0.5f : 0.1f); }
  if (!amb) {   // ladder, hose reel and a very serious driver
    for (int s = -1; s <= 1; s += 2) m.rbox(s * 0.3f, 2.2f, -0.9f, 0.09f, 0.09f, 2.4f, 0.03f, C(240, 240, 245), 0, -0.16f);
    for (int i = 0; i < 6; i++) m.rbox(0, 2.02f + i * 0.066f, -1.85f + i * 0.4f, 0.6f, 0.07f, 0.07f, 0.03f, C(240, 240, 245));
    Xf d = f * Xf::T(0, 2.05f, 1.0f) * Xf::S(0.01f); (void)d;
    Xf dd = f * Xf::T(0, 2.3f, -0.3f) * Xf::S(0.95f); duck(g, dd, t, 1.f); drawHat(g, dd * Xf::T(0, 0.72f, 0.16f), 1.15f, 0.2f, Hat::Hard, t, C(225, 45, 45));
  }
}

// ---------------------------------------------------------------- who is who
Color callerColor(Caller k) { const char* s = callerDef(k).color; unsigned v = 0; std::sscanf(s + 1, "%x", &v); return C(v >> 16 & 255, v >> 8 & 255, v & 255); }
PhoneKind phoneKindFor(Caller c) {
  switch (c) {
    case Caller::Bob: return PhoneKind::Duck; case Caller::PoolPete: return PhoneKind::Shoe; case Caller::Yvonne: return PhoneKind::Horn; case Caller::Griller: return PhoneKind::Sausage;
    case Caller::KiteKid: return PhoneKind::TinCan; case Caller::Binoculars: case Caller::Boss: return PhoneKind::Brick; case Caller::SkinnyPete: case Caller::Raccoon: return PhoneKind::Banana;
    case Caller::Barb: return PhoneKind::Dumbbell; case Caller::Gus: return PhoneKind::Slice; case Caller::Dave: return PhoneKind::Shoe; case Caller::Reeks: return PhoneKind::Horn; case Caller::Buddy: return PhoneKind::TinCan;
    case Caller::Reporter: return PhoneKind::Brick; case Caller::Hungry: return PhoneKind::Slice; case Caller::Zoo: return PhoneKind::Banana;
    default: return PhoneKind::Receiver;
  }
}
static Color phoneColFor(Caller c) { return c == Caller::Boss ? C(70, 74, 92) : c == Caller::Binoculars ? C(96, 116, 70) : c == Caller::Dave ? C(225, 70, 220) : c == Caller::Grandma ? C(245, 215, 130) : c == Caller::Gladys ? C(255, 105, 160) : c == Caller::PoolPete ? C(70, 190, 230) : c == Caller::Barb ? C(235, 70, 60) : C(225, 50, 60); }

static Look bossLook() {
  Look l = lookForCrew(0, 2); l.height = 1.0f; l.girth = 1.6f; l.head = 1.12f; l.belly = 1.15f; l.body = C(244, 196, 160); l.hair = HairKind::None; l.vest = C(255, 130, 20); l.pants = C(74, 70, 92); l.gloves = C(250, 220, 90); l.wearsCap = false; l.mismatch = true; l.eyeScale = 1.05f; l.key = 901; return l;
}
static Look raccoonLook() { Look l = lookForCrew(4, 0); l.height = 0.72f; l.girth = 1.05f; l.head = 1.15f; l.vestOn = false; l.hair = HairKind::None; l.gloves = C(60, 56, 70); l.pants = C(120, 120, 136); l.boots = C(60, 56, 70); l.key = 902; return l; }
static Look medicLook(int i) { Look l = lookForResident((ResKind)(i % 2 ? 0 : 6), i); l.robe = true; l.robeCol = C(252, 252, 255); l.hair = i % 3 == 0 ? HairKind::Bun : HairKind::Tuft; l.hairCol = partyCol(i + 2); l.wearsCap = false; l.girth = i % 3 == 1 ? 1.35f : 0.9f; l.height = i % 4 == 2 ? 0.75f : 1.f; l.gloves = C(130, 225, 190); l.pants = C(130, 215, 185); l.boots = C(250, 250, 255); l.key = 910 + i % 12; return l; }

Look lookForCaller(Caller c, const Game* g) {
  int i = (int)c;
  if (i <= (int)Caller::Grandma) {
    if (g && g->phone.ak == AnchorK::Resident && g->phone.anchor >= 0 && g->phone.anchor < (int)g->res.size() && (int)g->res[g->phone.anchor].kind == i) return lookForResident((ResKind)i, g->res[g->phone.anchor].outfit + g->phone.anchor);
    return lookForResident((ResKind)i, 0);
  }
  if (i <= (int)Caller::Dave) return lookForCrew(i - (int)Caller::Barb, (i * 3) % PAINT_COUNT);
  if (c == Caller::Buddy) { if (g) for (const Player& p : g->pl) if (p.joined && p.ctl == Ctl::Buddy) return lookForCrew(p.ch, p.col); return lookForCrew(4, 3); }
  if (c == Caller::Raccoon) return raccoonLook();
  if (c == Caller::Police) { Look l = lookForCrew(0, 2); l.height = 1.0f; l.girth = 1.3f; l.head = 1.12f; l.body = C(150, 104, 76); l.hair = HairKind::Bun; l.hairCol = C(60, 36, 30); l.vest = C(58, 92, 205); l.stripe = C(255, 225, 90); l.pants = C(36, 46, 100); l.gloves = C(250, 250, 255); l.boots = C(30, 30, 44); l.wearsCap = false; l.mismatch = true; l.key = 903; return l; }
  if (c == Caller::Zoo) { Look l = lookForCrew(2, 1); l.height = 0.98f; l.girth = 0.95f; l.body = C(246, 208, 172); l.hair = HairKind::Curly; l.hairCol = C(226, 96, 46); l.vest = C(92, 170, 84); l.stripe = C(250, 240, 200); l.pants = C(188, 160, 104); l.gloves = C(246, 208, 172); l.wearsCap = false; l.mismatch = true; l.key = 904; return l; }
  if (c == Caller::Reporter) { Look l = lookForCrew(1, 4); l.height = 1.05f; l.girth = 0.72f; l.body = C(250, 214, 150); l.hair = HairKind::Tuft; l.hairCol = C(70, 46, 34); l.vest = C(215, 190, 140); l.stripe = C(235, 70, 70); l.pants = C(96, 78, 64); l.gloves = C(250, 250, 250); l.wearsCap = false; l.mismatch = true; l.eyeScale = 1.15f; l.key = 905; return l; }
  if (c == Caller::Hungry) { Look l = lookForCrew(0, 3); l.height = 0.92f; l.girth = 1.55f; l.head = 1.15f; l.belly = 1.25f; l.body = C(244, 176, 140); l.hair = HairKind::Tuft; l.hairCol = C(240, 170, 60); l.vest = C(232, 66, 56); l.stripe = C(250, 250, 250); l.pants = C(80, 120, 180); l.gloves = C(244, 176, 140); l.wearsCap = false; l.mismatch = true; l.key = 906; return l; }
  return bossLook();
}

void prepareCast(Gfx& g) {
  std::vector<Look> all;
  for (int i = 0; i < CHAR_COUNT; i++) all.push_back(lookForCrew(i, 0));
  for (int i = 0; i < (int)ResKind::COUNT; i++) all.push_back(lookForResident((ResKind)i, 0));
  for (int i = 0; i < (int)Caller::COUNT; i++) all.push_back(lookForCaller((Caller)i, nullptr));
  for (int i = 0; i < 12; i++) all.push_back(medicLook(i));
  prepareRigs(g, all);
}

static void drawExtraPerson(DrawCtx& c, const Game& g, const Extra& e, int idx, CharAnim& A) {
  bool medic = e.k == ExKind::Medic;
  Look look = medic ? medicLook(idx) : lookForCaller((Caller)e.who, nullptr);
  const Rig& rig = rigFor(c.g, look);
  Pose P; P.root = Xf::T(e.pos) * Xf::RY(e.yaw); P.hasLook = true; P.lookWorld = g.tr.pos + V3{0, 2.4f, 0};
  float sp = sat(e.spd / 4.f); P.legAmp = sp; P.legPh = c.time * 13.f + idx; P.lean = 0.2f * sp; P.arms = Arms::Hang; P.smile = 1.f;
  if (e.job == ExJob::Dance || (e.job == ExJob::Circle && !medic) || (e.job == ExJob::Parade && e.k == ExKind::Person)) { P.arms = (idx + (int)(c.time * 0.5f)) % 2 ? Arms::Up : Arms::Flail; P.armAmp = 0.5f; P.mouth = 0.5f; P.roll = std::sin(c.time * 8.f + idx) * 0.14f; if (sp < 0.2f) { P.legAmp = 0.6f; P.legPh = c.time * 9.f; } }
  if (e.job == ExJob::Hug) { P.arms = sp > 0.3f ? Arms::Up : Arms::Spread; P.lean = sp > 0.3f ? 0.2f : 0.16f; P.roll = std::sin(c.time * 5.f + idx) * 0.07f; P.mouth = 0.f; P.blink = sp > 0.3f ? -1.f : 1.f; }
  if (medic) { P.arms = Arms::Carry; P.mouth = 0.25f + 0.25f * std::sin(c.time * 9.f + idx * 2.f); P.lookWorld = e.slot % 3 ? g.tr.pos + V3{0, 1.6f, 0} : e.pos + fwdFromYaw(e.yaw) * 5.f; }
  if (e.phone) { P.phone = 1.f; P.phoneKind = phoneKindFor((Caller)e.who); P.phoneCol = phoneColFor((Caller)e.who); P.roll = -0.07f + std::sin(c.time * 30.f) * 0.025f; P.legAmp = std::max(P.legAmp, 0.25f); P.legPh = c.time * 10.f; P.mouth = 0.f; }
  const bool cop = !medic && (Caller)e.who == Caller::Police;
  if (cop) { P.hat = Hat::Police; P.hatPop = 1.f; }
  else if (!medic && g.phone.hat != Hat::None) { P.hat = g.phone.hat; P.hatPop = popIn(g.t - g.phone.hatT); P.hatCol = P.hat == Hat::Moustache ? C(70, 42, 28) : partyCol(idx); }
  else if (!medic && (Caller)e.who == Caller::Boss) { P.hat = Hat::Hard; P.hatCol = C(255, 205, 40); }
  updateAnim(A, P, e.pos, 1.f / 60.f, rig);
  if (cop && e.job == ExJob::Fetch) P.arms = e.item >= 0 ? Arms::Carry : Arms::Hang;
  drawBean(c.g, look, P, A, c.time);
  if (cop && e.job == ExJob::Fetch && e.item < 0) {   // sweeping like mad
    Xf b = P.root * Xf::T(0.1f, 0, 0.55f) * Xf::RZ(std::sin(c.time * 11.f + idx) * 0.5f) * Xf::RX(0.3f);
    c.g.add(P_CYL, b * Xf::T(0, 0.75f, 0) * Xf::S(0.06f, 1.3f, 0.06f), C(190, 130, 75), Mode::Soft); c.g.add(P_CONE, b * Xf::T(0, 0.14f, 0) * Xf::S(0.46f, 0.4f, 0.26f), C(250, 205, 90), Mode::Soft);
  }
  if (medic) {   // a heart on the cap, a fat roll of bandage in front and a long tail of it behind
    M m{c.g, P.root, 0, Mode::Soft}; float h = rig.headY + rig.headRy;
    m.cyl(0, h + 0.02f, 0, 0.34f * rig.hs, 0.14f, 0.34f * rig.hs, C(252, 252, 255)); heart(c.g, P.root * Xf::T(0, h + 0.04f, 0.19f * rig.hs), 0.15f, C(255, 70, 120));
    m.cyl(0, 0.95f * look.height, 0.52f, 0.36f, 0.3f, 0.36f, C(250, 246, 235), 0, PI_F * 0.5f); m.cyl(0, 0.95f * look.height, 0.52f, 0.14f, 0.32f, 0.14f, C(205, 195, 175), 0, PI_F * 0.5f);
    for (int i = 0; i < 6; i++) m.box(0.1f + std::sin(c.time * 6.f + i * 0.8f) * 0.07f, 0.8f * look.height - i * 0.11f, 0.36f - i * 0.26f, 0.15f, 0.02f, 0.29f, i % 2 ? C(250, 246, 235) : C(236, 230, 216), 0, 0.3f + std::sin(c.time * 6.f + i) * 0.2f);
  }
}

void drawPhoneExtras(DrawCtx& c, const Game& g, std::vector<CharAnim>& anims) {
  if (g.phone.ex.empty()) return;
  if (anims.size() < g.phone.ex.size()) anims.resize(g.phone.ex.size());
  float t = c.time;
  for (int i = 0; i < (int)g.phone.ex.size(); i++) {
    const Extra& e = g.phone.ex[i];
    if (!e.alive) { anims[i] = CharAnim{}; continue; }
    if (distXZ(e.pos, c.cam) > 70.f) continue;
    float ph = t + e.slot * 0.37f, sp = sat(e.spd / 3.f), hop = std::fabs(std::sin(ph * 8.f));
    Xf f = Xf::T(e.pos) * Xf::RY(e.yaw);
    switch (e.k) {
      case ExKind::Medic: case ExKind::Person: drawExtraPerson(c, g, e, i, anims[i]); break;
      case ExKind::Ambulance: van(c, e, true); break;
      case ExKind::DuckEngine: van(c, e, false); break;
      case ExKind::PoliceCar: policeCar(c, e); break;
      case ExKind::Penguin: { float d = e.job == ExJob::Dance ? 1.f : 0.f; shadowBlob(c, e.pos, 1.0f); penguin(c.g, f * Xf::T(0, hop * (0.05f * sp + 0.25f * d), 0) * Xf::RZ(std::sin(ph * 9.f) * (0.2f * std::max(sp, 0.25f) + 0.12f * d)) * Xf::S(1.1f), ph, std::max(sp, d));
        if (d > 0 && e.slot % 2) drawHat(c.g, f * Xf::T(0, 1.2f + hop * 0.3f, 0.02f), 1.0f, 0.2f, Hat::Party, ph, partyCol(e.slot)); break; }
      case ExKind::Goose: {
        shadowBlob(c, e.pos, 1.3f); Xf gf = f * Xf::T(0, hop * 0.07f * sp, 0) * Xf::RZ(std::sin(ph * 8.f) * 0.12f * std::max(sp, 0.35f));
        goose(c.g, gf, ph, sp, g.phone.has(PhFx::GooseKing), e.item >= 0);
        if (g.phone.has(PhFx::Parade)) { drawHat(c.g, gf * Xf::T(0, 1.46f, 0.5f), 1.05f, 0.19f, Hat::Marching, ph, partyCol(e.slot));
          if (e.slot == 0) { c.g.add(P_CYL, gf * Xf::T(0.4f, 1.4f + hop * 0.25f, 0.4f) * Xf::RZ(0.3f) * Xf::S(0.06f, 1.5f, 0.06f), C(250, 240, 220), Mode::Soft); c.g.add(P_SPHERE, gf * Xf::T(0.18f, 2.15f + hop * 0.25f, 0.4f) * Xf::S(0.24f), C(255, 205, 60), Mode::Soft); }
          else if (e.slot % 3 == 1) { c.g.add(P_CYL, gf * Xf::T(0, 0.75f, 0.72f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.8f, 0.4f, 0.8f), partyCol(e.slot), Mode::Soft); c.g.add(P_CYL, gf * Xf::T(0, 0.75f, 0.94f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.72f, 0.03f, 0.72f), C(252, 250, 240), Mode::Soft); }
          else if (e.slot % 3 == 2) { c.g.add(P_CONE, gf * Xf::T(0, 1.46f, 1.4f) * Xf::RX(-PI_F * 0.5f) * Xf::S(0.42f, 0.6f, 0.42f), C(255, 205, 60), Mode::Soft); c.g.add(P_CYL, gf * Xf::T(0, 1.46f, 1.06f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.1f, 0.35f, 0.1f), C(255, 205, 60), Mode::Soft); } }
        break; }
      case ExKind::Duckling: { shadowBlob(c, e.pos, 0.9f); Xf df = f * Xf::T(0, hop * 0.14f * std::max(sp, 0.3f), 0) * Xf::RZ(std::sin(ph * 8.f) * 0.16f) * Xf::S(0.85f); duck(c.g, df, ph, (float)e.slot); drawHat(c.g, df * Xf::T(0, 0.74f, 0.16f), 1.2f, 0.2f, Hat::Hard, ph, C(225, 45, 45));
        if (e.job == ExJob::Circle) { M m{c.g, df, 0, Mode::Soft}; m.cyl(0.35f, 0.45f, 0.45f, 0.12f, 0.6f, 0.12f, C(60, 60, 70), PI_F * 0.45f); for (int k = 0; k < 4; k++) { float u = std::fmod(t * 1.6f + k * 0.25f + e.slot * 0.1f, 1.f); m.sph(0.35f, 0.5f + u * 0.9f - u * u * 0.6f, 0.8f + u * 1.6f, 0.2f + u * 0.5f, C(250, 252, 255)); } } break; }
      case ExKind::Gnome: { Item it; it.alive = true; it.id = ItemId::Gnome; it.pos = e.pos + V3{0, hop * 0.28f, 0}; it.yaw = e.yaw; it.roll = std::sin(ph * 8.f) * 0.2f; it.scale = 0.85f + 0.3f * hashf(e.slot); it.st = IState::Rest; drawItem(c, it, 9300 + i); break; }
      case ExKind::Raccoon: { shadowBlob(c, e.pos, 1.0f); float d = e.job == ExJob::Dance ? 1.f : 0.f; raccoonWaiter(c.g, f * Xf::T(0, hop * (0.1f * sp + 0.25f * d), 0) * Xf::RZ(std::sin(ph * 8.f) * (0.1f + 0.15f * d)), ph, sp + d, e.item >= 0);
        if (d > 0 && e.slot % 2) drawHat(c.g, f * Xf::T(0, 1.0f + hop * 0.35f, 0.02f), 1.1f, 0.2f, Hat::Party, ph, partyCol(e.slot)); break; }
      case ExKind::Fridge: shadowBlob(c, e.pos, 1.5f); fridge(c.g, f, ph, e.who == 1, e.job == ExJob::Dance ? 1.f : 0.25f + 0.3f * sp); break;
      case ExKind::Sheep: shadowBlob(c, e.pos, 1.3f); sheep(c.g, f * Xf::T(0, hop * 0.2f * sp, 0), ph, sp); break;
      case ExKind::GiantDuck: { shadowBlob(c, e.pos, 5.2f); float w = std::sin(t * 4.5f); Xf df = f * Xf::T(0, std::fabs(w) * 0.35f * std::max(sp, 0.2f), 0) * Xf::RZ(w * 0.1f * std::max(0.4f, sp)) * Xf::S(5.4f, 5.4f * (1.f - 0.05f * std::cos(t * 9.f) * sp), 5.4f); duck(c.g, df, t, 0.f);
        for (int s = -1; s <= 1; s += 2) c.g.add(P_SPHERE, f * Xf::T(s * 1.1f, 0.15f + std::max(0.f, w * s) * 0.5f * sp, 0.6f + w * s * 0.5f * sp) * Xf::S(1.3f, 0.35f, 1.8f), C(255, 140, 30), Mode::Soft); break; }
      default: break;
    }
    if (e.item >= 0 && e.item < (int)g.items.size() && g.items[e.item].alive) { Item it = g.items[e.item]; it.st = IState::Held; it.pos = e.pos + V3{0, e.k == ExKind::Goose ? 1.75f : 1.35f, 0} + fwdFromYaw(e.yaw) * (e.k == ExKind::Goose ? 0.45f : 0.05f); it.yaw = e.yaw; it.roll = std::sin(ph * 8.f) * 0.14f; it.pitch = 0; drawItem(c, it, e.item); }
  }
}

// ---------------------------------------------------------------- the neighbour in the bin
int consequenceShow(const Game& g, V3& at) {
  const PhoneSim& P = g.phone;
  if (!P.any || P.st != PhSt::Idle || g.tr.exploded || g.outcome != Outcome::Running) return 0;
  int f = -1; float age = 3.4f;
  for (int i = 0; i < (int)std::size(P.fx); i++) if (P.fx[i] > 0 && P.fx[i] < age) { age = P.fx[i]; f = i; }
  PhFx k = (PhFx)f;
  if (P.mashT > 0) k = PhFx::TugOut; else if (f < 0) return 0;
  at = g.tr.pos;
  if (k == PhFx::TugOut || k == PhFx::Straw) { if (P.stuckRes >= 0) at = g.res[P.stuckRes].pos; else at.y = -1.f; return 1; }   // y < 0: stay where the bin was
  for (const Extra& e : P.ex) if (e.alive && e.job == ExJob::Parade && e.k != ExKind::GiantDuck) return 3;   // the giant duck is one big thing beside the truck
  return 2;
}

void drawStuckInBin(DrawCtx& c, const Game& g, const Look& look, const Resident& r, CharAnim& A) {
  const PhoneSim& S = g.phone; float t = c.time, pull = S.mashT > 0 ? S.mash : 0.f;
  const Rig& rig = rigFor(c.g, look);
  float jig = S.mashT > 0 ? std::sin(t * 34.f) * 0.06f : std::sin(t * 5.f) * 0.03f;
  float H = (rig.headY + rig.headRy);
  Item b; b.alive = true; b.id = ItemId::BinWheelie; b.st = IState::Rest; b.pos = r.pos; b.yaw = r.yaw; b.scale = 1.1f; b.roll = jig; drawItem(c, b, 9200);
  Pose P; P.root = Xf::T(r.pos.x, H + 0.12f + pull * 0.5f, r.pos.z) * Xf::RY(r.yaw) * Xf::RZ(jig * 1.5f) * Xf::RX(PI_F); P.headCovered = true; P.legKick = S.mashT > 0 ? 1.2f : (S.st == PhSt::Ringing ? 0.9f : 0.45f); P.legAmp = 0; P.arms = Arms::Hang; P.shadowScale = 0.2f;
  P.sy = 1.f + pull * 0.35f; P.hasLook = false;
  updateAnim(A, P, r.pos, 1.f / 60.f, rig); drawBean(c.g, look, P, A, t * (S.mashT > 0 ? 1.f : 0.5f));
  Xf f = Xf::T(r.pos) * Xf::RY(r.yaw);
  if (S.st != PhSt::Idle && S.sit == SIT_BIN) drawPhoneProp(c.g, f * Xf::T(0.28f, H + 0.42f + std::fabs(std::sin(t * 9.f)) * 0.12f, 0.1f) * Xf::RZ(std::sin(t * 38.f) * 0.25f) * Xf::S(0.95f), PhoneKind::Duck, C(255, 216, 40), t);
  if (S.has(PhFx::Straw)) {   // the giant bendy straw
    float p = popIn(S.age(PhFx::Straw)); V3 a = f.apply(V3{-0.22f, 0.7f, 0.1f}), k = f.apply(V3{-0.4f, 0.7f + 2.3f * p, 0.1f}), e = f.apply(V3{-1.15f, 0.7f + 2.75f * p, 0.25f});
    for (int i = 0; i < 7; i++) { V3 q0 = Vector3Lerp(a, k, i / 7.f), q1 = Vector3Lerp(a, k, (i + 1) / 7.f); c.g.add(P_CYL, between(q0, q1, 0.2f), i % 2 ? C(255, 80, 110) : C(255, 255, 255), Mode::Soft); }
    for (int i = 0; i < 3; i++) { V3 q0 = Vector3Lerp(k, e, i / 3.f), q1 = Vector3Lerp(k, e, (i + 1) / 3.f); c.g.add(P_CYL, between(q0, q1, 0.2f), i % 2 ? C(255, 255, 255) : C(255, 80, 110), Mode::Soft); }
    for (int i = 0; i < 4; i++) { float u = std::fmod(t * 0.7f + i * 0.25f, 1.f); drawBillboard(c, e + V3{std::sin(i * 2.f + t) * 0.2f, u * 1.2f, 0}, 0.16f + u * 0.25f, C(200, 240, 255), Mode::Alpha, 0.7f * (1.f - u)); }
    c.g.add(P_CONE, f * Xf::T(0.36f, 1.62f, 0.2f) * Xf::RX(PI_F) * Xf::RZ(0.15f) * Xf::S(0.02f), C(255, 255, 255), Mode::Soft);
    for (int i = 0; i < 8; i++) c.g.add(P_CONE, f * Xf::T(0.36f, 1.5f, 0.35f) * Xf::RY(i * PI_F / 4.f) * Xf::T(0.16f, 0, 0) * Xf::RZ(-1.2f) * Xf::S(0.18f, 0.3f, 0.05f), partyCol(i), Mode::Soft);   // cocktail umbrella
    c.g.add(P_CYL, f * Xf::T(0.34f, 1.25f, 0.3f) * Xf::S(0.035f, 0.6f, 0.035f), C(240, 215, 160), Mode::Soft);
  }
}

// ---------------------------------------------------------------- the truck's costume, the trail and the weather
static void wavyFlags(DrawCtx& c, const Xf& root, V3 a, V3 b, int n, float sag) {
  for (int i = 0; i < n; i++) { float u = (i + 0.5f) / n; V3 p = Vector3Lerp(a, b, u); p.y -= std::sin(u * PI_F) * sag; c.g.add(P_CONE, root * Xf::T(p) * Xf::RZ(PI_F + std::sin(c.time * 6.f + i) * 0.2f) * Xf::S(0.34f, 0.42f, 0.06f), partyCol(i), Mode::Toon); }
}

static void rain(DrawCtx& c, const Game& g, bool pizza, float age) {
  // a steady shower around the truck; pieces that have landed lie around for a moment
  float fade = sat(age / 2.f);
  for (int i = 0; i < (int)(70 * fade); i++) {
    float sp = 5.f + hashf(i) * 2.5f, cyc = 4.f + hashf(i + 300) * 1.4f, u = c.time + hashf(i + 99) * 20.f, loc = std::fmod(u, cyc); int round = (int)(u / cyc);
    float ox = (hashf(i * 7 + round * 131) - 0.5f) * 26.f, oz = (hashf(i * 13 + round * 71) - 0.5f) * 30.f;
    V3 base = g.tr.pos; base.x = std::floor((base.x - ox) / 26.f + 0.5f) * 26.f + ox; base.z = std::floor((base.z - oz) / 30.f + 0.5f) * 30.f + oz;
    float y = 13.f - loc * sp, land = 0.f;
    if (y < 0.08f) { y = 0.08f; land = 1.f; }
    if (land > 0 && loc > cyc - 0.3f) continue;
    V3 l = toLocal(base, g.tr.pos, g.tr.yaw); if (std::fabs(l.x) < 1.35f && l.z > -4.f && l.z < 4.2f && y < 3.3f) y = l.z > 1.4f ? 3.35f : 3.2f;
    float a = land > 0 ? 0.f : u * 4.f;
    Xf f = Xf::T(base.x, y, base.z) * Xf::RY(hashf(i) * 6.f + a * 0.3f) * Xf::RX(land > 0 || y < 3.4f ? 0.f : std::sin(a) * 0.9f); float s = 0.85f + 0.4f * hashf(i + 5);
    if (pizza) {
      c.g.add(P_CYL, f * Xf::S(1.1f * s, 0.07f, 1.1f * s), C(214, 148, 74), Mode::Toon); c.g.add(P_CYL, f * Xf::T(0, 0.04f, 0) * Xf::S(0.95f * s, 0.05f, 0.95f * s), C(255, 208, 90), Mode::Toon);
      for (int k = 0; k < 5; k++) c.g.add(P_CYL, f * Xf::T(std::cos(k * 1.26f + i) * 0.28f * s, 0.07f, std::sin(k * 1.26f + i) * 0.28f * s) * Xf::S(0.2f * s, 0.03f, 0.2f * s), k % 2 ? C(212, 60, 46) : C(90, 160, 70), Mode::Toon);
    } else {
      c.g.add(P_CYL, f * Xf::S(0.9f * s, 0.1f, 0.9f * s), C(240, 190, 108), Mode::Toon); c.g.add(P_CYL, f * Xf::T(0, 0.045f, 0) * Xf::S(0.72f * s, 0.04f, 0.72f * s), C(208, 140, 66), Mode::Toon); c.g.add(P_BOX, f * Xf::T(0, 0.1f, 0) * Xf::S(0.2f * s, 0.08f, 0.2f * s), C(255, 240, 135), Mode::Toon);
    }
  }
}

void drawPhoneWorld(DrawCtx& c, const Game& g) {
  const PhoneSim& S = g.phone; const Truck& T = g.tr; Gfx& G = c.g; float t = c.time;
  bool ringing = S.st != PhSt::Idle && S.ak == AnchorK::Truck;
  if (!S.any && !ringing) return;
  float lift = S.has(PhFx::Balloons) ? truckLift(g, t) : 0.f;
  Xf R = Xf::T(T.pos.x, T.pos.y + T.bounce * 0.2f + lift, T.pos.z) * Xf::RY(T.yaw) * Xf::RZ(T.tilt - T.steer * std::fabs(T.speed) * 0.0035f + (lift > 0 ? std::sin(t * 1.4f) * 0.025f : 0.f)) * Xf::RX(T.pitchVis);
  if (T.exploded) return;
  M m{G, R, 0, Mode::Toon};
  bool tall = T.style.body == 2; float cr = tall ? 3.45f : 3.2f, rf = tall ? 3.75f : 3.2f;   // container roof, cab roof
  auto age = [&](PhFx f) { return S.age(f); }; auto P = [&](PhFx f, float d = 0.5f) { return popIn(S.age(f), d); };

  if (ringing) {   // GARY's own phone: a giant receiver leaping on the roof
    float j = std::fabs(std::sin(t * 9.f)) * 0.3f;
    G.add(P_CYL, R * Xf::T(0, rf + 1.0f, 1.9f) * Xf::S(0.9f, 0.5f, 0.9f), C(210, 45, 55), Mode::Toon);
    drawPhoneProp(G, R * Xf::T(0, rf + 1.75f + j, 1.9f) * Xf::RZ(PI_F * 0.5f + std::sin(t * 36.f) * 0.14f) * Xf::S(2.6f), PhoneKind::Receiver, C(235, 55, 60), t);
  }
  if (S.has(PhFx::Bandage)) {
    Color w = C(250, 246, 235), w2 = C(230, 224, 210); float a = age(PhFx::Bandage);
    for (int i = 0; i < 7; i++) if (a > 1.2f + i * 0.9f) m.rbox(0, 2.0f, -3.2f + i * 0.62f, 2.82f, 2.5f, 0.42f, 0.2f, i % 2 ? w : w2, 0, i % 2 ? 0.12f : -0.14f);
    if (a > 3.f) { m.rbox(0, 1.35f, 2.6f, 2.66f, 0.3f, 2.4f, 0.1f, w, 0, 0, 0.05f); m.rbox(-0.65f, rf + 0.62f, 3.3f, 1.75f, 0.42f, 1.5f, 0.18f, w, 0, 0, -0.32f); }   // a patch over one eye
    if (a > 5.f) { for (int s = -1; s <= 1; s += 2) m.sph(s * 0.55f, cr + 0.35f, -1.3f, 1.1f, 0.65f, 0.5f, w); m.sph(0, cr + 0.3f, -1.3f, 0.45f, w2);
      for (int s = -1; s <= 1; s += 2) { m.rbox(s * 1.46f, 2.2f, 0.75f, 0.06f, 0.26f, 1.1f, 0.05f, C(255, 160, 175), 0, 0.7f); m.rbox(s * 1.47f, 2.2f, 0.75f, 0.06f, 0.26f, 1.1f, 0.05f, C(255, 145, 165), 0, -0.7f); } }
  }
  if (S.has(PhFx::DuckBrigade)) { for (int i = 0; i < 16; i++) { float s2 = 0.6f + hashf(i) * 0.8f, p = P(PhFx::DuckBrigade, 0.6f + i * 0.15f); m.sph((hashf(i + 9) - 0.5f) * 2.4f, cr + 0.1f, -3.4f + hashf(i + 21) * 4.2f, s2 * p * 1.3f, s2 * p, s2 * p * 1.3f, C(248, 251, 255)); } }
  if (S.has(PhFx::Marshmallow)) {
    float p = P(PhFx::Marshmallow, 0.35f), wb = 1.f + 0.03f * std::sin(t * 4.f), drop = std::max(0.f, 1.f - age(PhFx::Marshmallow) * 3.5f) * 12.f;
    Xf f = R * Xf::T(0, cr + 0.55f + drop, -1.2f) * Xf::S(p * wb, p / wb, p * wb); M q{G, f, 0, Mode::Soft};
    q.rbox(0, 0, 0, 3.3f, 1.7f, 5.3f, 0.8f, C(255, 246, 248)); q.rbox(0, 0.62f, 0, 2.7f, 0.5f, 4.6f, 0.25f, C(240, 205, 165)); q.rbox(0.2f, 0.8f, 0.3f, 1.6f, 0.3f, 2.8f, 0.15f, C(205, 150, 100));
    for (int i = 0; i < 6; i++) q.sph((i % 2 ? 1.f : -1.f) * 1.5f, -0.8f - 0.1f * (i % 3), -2.f + i * 0.8f, 0.6f, 1.3f + 0.4f * (i % 3), 0.6f, C(255, 246, 248));
    q.eyes(0, 0.25f, 2.62f, 0.2f, 0.26f, std::sin(t) * 0.4f, 0); q.sph(0, -0.1f, 2.66f, 0.34f, 0.14f, 0.06f, C(90, 40, 50));
  }
  if (S.has(PhFx::Cake)) {
    float p = P(PhFx::Cake); Xf f = R * Xf::T(0, cr + 0.02f, -1.3f) * Xf::S(1.f, p, 1.f); M q{G, f, 0, Mode::Soft};
    q.rbox(0, 0.4f, 0, 2.5f, 0.9f, 4.3f, 0.2f, C(220, 160, 96)); q.rbox(0, 0.95f, 0, 2.62f, 0.4f, 4.42f, 0.18f, C(255, 150, 190)); for (int i = 0; i < 12; i++) q.sph((i % 2 ? 1.3f : -1.3f), 0.72f - 0.1f * (i % 3), -2.f + (i / 2) * 0.8f, 0.34f, 0.6f, 0.4f, C(255, 150, 190));
    for (int i = 0; i < 6; i++) { float x = i % 2 ? 0.6f : -0.6f, z = -1.5f + (i / 2) * 1.5f; q.cyl(x, 1.6f, z, 0.2f, 1.0f, 0.2f, partyCol(i)); drawBillboard(c, f.apply(V3{x, 2.35f, z}), 0.6f, C(255, 190, 60), Mode::Add, 0.8f); q.cone(x, 2.3f, z, 0.16f, 0.42f + 0.08f * std::sin(t * 13.f + i), 0.16f, C(255, 225, 110)); }
    q.sph(0, 1.35f, 0, 0.55f, C(225, 30, 50));
    drawHat(G, R * Xf::T(0, rf + 0.55f, 2.6f), 2.6f, 0.5f, Hat::Party, t, C(255, 90, 150));
  }
  if (S.has(PhFx::GeraldBoss)) {
    Item it; it.alive = true; it.id = ItemId::Gnome; it.scale = 3.7f * P(PhFx::GeraldBoss); it.st = IState::Fly; it.pos = R.apply(V3{0, cr + 0.02f, -0.9f}); it.yaw = T.yaw + std::sin(t * 0.8f) * 0.35f; it.roll = std::sin(t * 2.2f) * 0.05f; drawItem(c, it, 9400);
    Xf gf = Xf::T(it.pos) * Xf::RY(it.yaw) * Xf::RZ(it.roll) * Xf::S(it.scale); float wv = std::sin(t * 7.f) * 0.4f;
    G.add(P_CAPSULE, between(gf.apply(V3{0.22f, 0.36f, 0.f}), gf.apply(V3{0.5f + wv * 0.1f, 0.75f, 0.05f}), 0.13f * it.scale), C(60, 110, 200), Mode::Toon); G.add(P_SPHERE, gf * Xf::T(0.52f + wv * 0.12f, 0.8f, 0.05f) * Xf::S(0.16f), C(250, 205, 170), Mode::Toon);
    G.add(P_BOX, gf * Xf::T(-0.02f, 0.3f, 0.33f) * Xf::S(0.3f, 0.12f, 0.03f), C(255, 250, 235), Mode::Toon); heart(G, gf * Xf::T(-0.02f, 0.31f, 0.36f), 0.07f, C(225, 40, 50), Mode::Toon);
  }
  if (S.has(PhFx::GnomesHome)) for (int i = 0; i < 5; i++) { float u = std::fmod(age(PhFx::GnomesHome) * 0.25f + i * 0.2f, 1.f); if (age(PhFx::GnomesHome) > 12.f) break; V3 p = T.pos + rotY(V3{3.f + u * 7.f, 2.f + u * 6.f, -3.f + i * 1.6f}, T.yaw); Item it; it.alive = true; it.id = i % 2 ? ItemId::Flamingo : ItemId::Gnome; it.st = IState::Fly; it.pos = p; it.yaw = t + i; drawItem(c, it, 9410 + i); for (int k = -1; k <= 1; k++) { V3 b = p + V3{k * 0.45f, 2.2f, 0}; G.add(P_SPHERE, Xf::T(b) * Xf::S(0.6f, 0.72f, 0.6f), partyCol(i + k + 1), Mode::Toon); G.add(P_CYL, between(p + V3{0, 0.9f, 0}, b, 0.02f), C(250, 250, 250), Mode::Toon); } }
  if (S.has(PhFx::GooseKing)) {
    float p = P(PhFx::GooseKing); m.rbox(0, cr + 0.25f, -1.3f, 2.3f, 0.5f, 2.6f, 0.2f, C(170, 40, 90)); m.rbox(0, cr + 0.55f, -1.3f, 2.5f, 0.3f, 2.8f, 0.14f, C(255, 205, 60)); m.rbox(0, cr + 1.6f, -2.5f, 2.3f, 2.6f, 0.4f, 0.3f, C(170, 40, 90)); for (int s = -1; s <= 1; s += 2) m.sph(s * 1.1f, cr + 2.95f, -2.5f, 0.45f, C(255, 205, 60));
    goose(G, R * Xf::T(0, cr + 0.62f, -1.3f) * Xf::RY(std::sin(t * 0.7f) * 0.6f) * Xf::RZ(std::sin(t * 2.f) * 0.05f) * Xf::S(1.75f * p), t * 0.4f, 0.f, true, 0);
  }
  if (S.has(PhFx::Tape)) {
    Color pk = C(255, 95, 170), p2 = C(255, 130, 190); float a = age(PhFx::Tape) * 5.f;
    for (int i = 0; i < 6; i++) if (a > i) m.rbox(0, 2.0f, -3.1f + i * 0.75f, 2.76f, 2.4f, 0.24f, 0.1f, i % 2 ? pk : p2, 0, i % 2 ? 0.4f : -0.4f);
    for (int s = -1; s <= 1; s += 2) { m.rbox(s * 1.32f, 1.9f, 2.3f, 0.08f, 0.22f, 1.9f, 0.05f, pk, 0, 0.6f); m.rbox(s * 1.33f, 1.9f, 2.3f, 0.08f, 0.22f, 1.9f, 0.05f, p2, 0, -0.6f); m.sph(s * 0.75f, cr + 0.5f, -1.3f, 1.5f, 0.95f, 0.6f, pk); m.rbox(s * 0.5f, cr + 0.12f, -0.6f, 0.35f, 0.08f, 1.5f, 0.04f, p2, s * 0.4f); }
    m.sph(0, cr + 0.45f, -1.3f, 0.6f, p2); m.cyl(1.45f, 2.6f, -0.9f, 0.8f, 0.2f, 0.8f, p2, 0, PI_F * 0.5f); m.cyl(1.5f, 2.6f, -0.9f, 0.45f, 0.2f, 0.45f, C(200, 170, 130), 0, PI_F * 0.5f);
  }
  if (S.has(PhFx::Balloons)) {
    float p = P(PhFx::Balloons, 0.9f);
    for (int i = 0; i < 16; i++) { float a = i * 2.4f, rd = 0.6f + (i % 4) * 0.5f; V3 knot = R.apply(V3{(i % 2 ? 0.6f : -0.6f), cr, -2.6f + (i % 4) * 0.8f}); V3 b = R.apply(V3{std::cos(a) * rd * 1.1f, cr + (2.3f + (i % 5) * 0.55f) * p, -1.3f + std::sin(a) * rd * 1.5f}) + V3{std::sin(t * 1.3f + i) * 0.18f, std::sin(t * 1.9f + i * 2.f) * 0.12f, 0};
      G.add(P_SPHERE, Xf::T(b) * Xf::S(1.0f * p, 1.2f * p, 1.0f * p), partyCol(i), Mode::Toon, exOf(0, MAT_GLOSS)); G.add(P_CONE, Xf::T(b - V3{0, 0.62f * p, 0}) * Xf::S(0.2f), partyCol(i), Mode::Toon); G.add(P_CYL, between(knot, b - V3{0, 0.65f * p, 0}, 0.025f), C(250, 250, 250), Mode::Toon); }
  }
  if (S.has(PhFx::GroupHug)) { float p = P(PhFx::GroupHug), b = 1.f + 0.1f * std::max(0.f, std::sin(t * 6.f)); heart(G, R * Xf::T(0, cr + 1.5f, -1.f) * Xf::RY(t * 0.9f), 1.7f * p * b, C(255, 80, 140), Mode::Toon); }
  if (S.has(PhFx::Holiday)) {
    float p = P(PhFx::Holiday); m.rbox(0, cr + 0.1f, -1.3f, 2.6f, 0.3f, 4.6f, 0.14f, C(246, 220, 150)); m.sph(-0.4f, cr + 0.25f, -2.f, 1.7f, 0.5f, 2.2f, C(250, 226, 160));
    V3 q{-0.5f, cr + 0.2f, -2.2f}; for (int i = 0; i < 7; i++) { float u = i / 6.f; V3 n{-0.5f + std::sin(u * 1.4f) * 0.9f, cr + 0.2f + u * 3.1f * p, -2.2f}; if (i) G.add(P_CYL, between(R.apply(q), R.apply(n), 0.34f - u * 0.12f), i % 2 ? C(160, 110, 65) : C(140, 94, 54), Mode::Toon); q = n; }
    for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) { float a = i * PI_F / 4.f + std::sin(t * 1.4f) * 0.06f, u = k / 2.f; G.add(P_SPHERE, R * Xf::T(q) * Xf::RY(a) * Xf::T(0, 0.1f - u * u * 0.75f, 0.35f + u * 0.95f) * Xf::RX(0.15f + u * 0.8f) * Xf::S(0.42f, 0.09f, 0.95f), k % 2 ? C(70, 170, 80) : C(88, 196, 92), Mode::Toon); }
    for (int i = 0; i < 3; i++) m.sph(q.x + std::cos(i * 2.1f) * 0.2f, q.y - 0.12f, q.z + std::sin(i * 2.1f) * 0.2f, 0.3f, C(125, 80, 45));
    m.rbox(0.55f, cr + 0.6f, -0.6f, 0.9f, 0.1f, 1.1f, 0.04f, C(90, 200, 230)); m.rbox(0.55f, cr + 1.05f, -1.3f, 0.9f, 1.1f, 0.1f, 0.04f, C(90, 200, 230), 0, -0.5f);       // deck chair
    for (int s = -1; s <= 1; s += 2) m.rbox(s * 0.72f, rf + 0.52f, 4.0f, 1.18f, 0.62f, 0.16f, 0.14f, C(26, 24, 36)); m.rbox(0, rf + 0.62f, 4.0f, 0.5f, 0.12f, 0.12f, 0.05f, C(255, 110, 60));       // sunglasses over the googly eyes
    for (int i = 0; i < 11; i++) { float a = i / 10.f * PI_F; m.sph(std::cos(a) * 1.35f, 1.25f - std::sin(a) * 0.55f, 4.35f, 0.4f, 0.4f, 0.26f, partyCol(i)); }   // flower garland
    duck(G, R * Xf::T(g.pl[0].st == PState::Cab && g.pl[0].seat == Seat::Driver ? 0.55f : -0.4f, 1.55f, 2.55f) * Xf::S(1.0f), t, 0.f);
    duck(G, R * Xf::T(0.75f, rf + 0.12f, 1.7f) * Xf::S(0.9f), t, 2.f);
  }
  if (S.has(PhFx::Karaoke)) {
    float b = std::sin(t * 8.f); m.cyl(0.55f, 1.5f, 5.0f, 0.07f, 1.7f, 0.07f, C(60, 60, 72), 0.1f, 0.12f); m.sph(0.42f, 2.35f, 4.95f, 0.5f, 0.55f, 0.5f, C(80, 84, 100)); m.tor(0.42f, 2.28f, 4.95f, 0.52f, 0.3f, 0.52f, C(255, 205, 60)); m.cyl(0.6f, 0.62f, 5.05f, 0.8f, 0.08f, 0.8f, C(60, 60, 72));
    for (int s = -1; s <= 1; s += 2) { m.rbox(s * 0.72f, cr + 0.85f, -1.8f, 1.25f, 1.7f + 0.06f * b, 0.95f, 0.1f, C(42, 40, 54)); for (int k = 0; k < 2; k++) { m.cyl(s * 0.72f, cr + 0.45f + k * 0.85f, -1.3f, (k ? 0.5f : 0.8f) * (1.f + 0.1f * b), 0.1f, (k ? 0.5f : 0.8f) * (1.f + 0.1f * b), C(255, 110, 180), PI_F * 0.5f); m.sph(s * 0.72f, cr + 0.45f + k * 0.85f, -1.24f, 0.26f, C(30, 28, 38)); } }
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 5; k++) G.add(P_CONE, R * Xf::T(s * 0.72f, rf + 0.52f, 3.98f) * Xf::RZ(k * TAU_F / 5.f) * Xf::T(0, 0.45f, 0) * Xf::S(0.42f, 0.6f, 0.1f), C(255, 90, 170), Mode::Toon);   // star glasses
    for (int i = 0; i < 5; i++) drawBillboard(c, R.apply(V3{std::sin(t * 1.7f + i * 1.3f) * 4.5f, 0.6f + (i % 3) * 1.5f, std::cos(t * 1.3f + i * 1.3f) * 6.f}), 3.f, partyCol(i + (int)(t * 2.f)), Mode::Add, 0.3f);
  }
  if (S.has(PhFx::Love)) { float p = P(PhFx::Love); for (int s = -1; s <= 1; s += 2) { float w = std::sin(t * 5.f + s) * 0.2f; V3 a = R.apply(V3{s * 0.5f, rf, 2.1f}), b = R.apply(V3{s * (0.95f + w * 0.3f), rf + 2.0f * p, 1.9f + w}); G.add(P_CYL, between(a, b, 0.09f), C(255, 205, 220), Mode::Toon); heart(G, Xf::T(b) * Xf::RY(T.yaw) * Xf::RZ(-s * 0.2f + w * 0.4f), 1.0f * p, C(255, 70, 130), Mode::Toon); heart(G, R * Xf::T(s * 1.38f, 2.2f, -1.3f) * Xf::RY(s * PI_F * 0.5f), 1.5f * p, C(255, 110, 160), Mode::Toon); } }
  if (S.has(PhFx::PancakeRain)) { rain(c, g, false, age(PhFx::PancakeRain)); float p = P(PhFx::PancakeRain, 6.f); for (int i = 0; i < 7; i++) m.cyl(std::sin(i * 2.f) * 0.1f, cr + 0.12f + i * 0.2f * p, -1.2f, 2.6f - i * 0.08f, 0.2f, 2.6f - i * 0.08f, i % 2 ? C(212, 148, 70) : C(242, 192, 108)); m.sph(0, cr + 0.22f + 1.35f * p, -1.2f, 2.1f, 0.18f, 2.0f, C(165, 80, 25)); m.rbox(0, cr + 0.42f + 1.35f * p, -1.2f, 0.7f, 0.35f, 0.7f, 0.1f, C(255, 238, 130), 0.4f); }
  if (S.has(PhFx::PizzaRain)) { rain(c, g, true, age(PhFx::PizzaRain)); float p = P(PhFx::PizzaRain, 6.f); for (int i = 0; i < 8; i++) { Xf f = R * Xf::T(std::sin(i * 2.7f) * 0.14f, cr + 0.14f + i * 0.24f * p, -1.3f) * Xf::RY(std::sin(i * 5.f) * 0.3f); G.add(G.rbox(0.03f, 0.2f, 0.03f), f * Xf::S(1.9f, 0.22f, 1.9f), i % 2 ? C(236, 222, 196) : C(250, 240, 222), Mode::Toon); G.add(P_DISC, f * Xf::T(0, 0.12f, 0) * Xf::S(1.1f, 1, 1.1f), C(225, 60, 50), Mode::Toon); } }
  if (S.has(PhFx::Jumper)) {
    float p = P(PhFx::Jumper, 0.8f); Color r = C(225, 62, 70), w = C(255, 246, 226), gr = C(60, 150, 110);
    m.rbox(0, 0.95f + 1.15f * p, -1.25f, 2.86f, 2.4f * p, 4.1f, 0.36f, r); for (int i = 0; i < 3; i++) m.rbox(0, 1.25f + i * 0.72f * p, -1.25f, 2.92f, 0.16f, 4.16f, 0.07f, i == 1 ? gr : w);
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 12; i++) { m.rbox(s * 1.45f, 1.6f + ((i % 2) ? 0.1f : -0.1f), -3.05f + i * 0.33f, 0.08f, 0.1f, 0.42f, 0.04f, w, 0, i % 2 ? 0.6f : -0.6f); if (i % 3 == 1) heart(G, R * Xf::T(s * 1.46f, 2.32f, -3.0f + i * 0.33f) * Xf::RY(s * PI_F * 0.5f), 0.42f, w, Mode::Toon); }
    for (int z = -1; z <= 1; z += 2) m.rbox(0, 0.95f + 1.15f * p, -1.25f + z * 2.05f, 2.95f, 2.48f * p, 0.26f, 0.12f, w);
    drawHat(G, R * Xf::T(0, rf + 0.35f, 2.55f), 3.4f, 0.6f, Hat::Bobble, t, r);
    for (int s = -1; s <= 1; s += 2) m.sph(s * 1.62f, 1.95f, 3.35f, 0.5f, 0.6f, 0.45f, r);   // mittens on the mirrors
  }
  if (S.has(PhFx::Lullaby)) {
    float p = P(PhFx::Lullaby); drawHat(G, R * Xf::T(0.1f, rf + 0.4f, 2.5f), 3.5f * p, 0.7f, Hat::Nightcap, t * 0.7f, C(110, 130, 225));
    for (int s = -1; s <= 1; s += 2) G.add(P_DOME, R * Xf::T(s * 0.69f, rf + (s < 0 ? 0.55f : 0.67f), 3.2f) * Xf::S(s < 0 ? 1.8f : 1.46f, s < 0 ? 0.84f : 0.68f, s < 0 ? 1.82f : 1.48f), C(120, 140, 215), Mode::Toon);   // heavy lids
    m.rbox(0, cr + 0.25f, -1.3f, 2.7f, 0.5f, 4.4f, 0.24f, C(150, 170, 245)); for (int i = 0; i < 6; i++) m.rbox(0, cr + 0.3f, -3.1f + i * 0.72f, 2.74f, 0.46f, 0.2f, 0.1f, i % 2 ? C(255, 250, 220) : C(190, 160, 240)); m.rbox(0, cr + 0.68f, 0.55f, 2.1f, 0.55f, 0.9f, 0.26f, C(255, 255, 255));
    V3 mo = R.apply(V3{0, cr + 3.4f + std::sin(t) * 0.15f, -1.2f}); for (int i = 0; i < 9; i++) { float a = -1.9f + i * 0.475f; float w = 0.75f * std::cos((i - 4) / 4.6f * 1.5f) + 0.1f; G.add(P_SPHERE, Xf::T(mo) * Xf::RY(T.yaw + 0.7f) * Xf::T(std::cos(a) * -0.8f, std::sin(a) * 0.9f, 0) * Xf::S(w, w, w * 0.7f), C(255, 232, 130), Mode::Toon, exOf(0, MAT_EMIT)); }
    for (int i = 0; i < 6; i++) drawBillboard(c, R.apply(V3{std::cos(i * 1.05f + t * 0.3f) * 2.6f, cr + 2.3f + std::sin(i * 2.f) * 1.1f, -1.2f + std::sin(i * 1.05f + t * 0.3f) * 2.8f}), 0.45f + 0.15f * std::sin(t * 3.f + i), C(255, 240, 150), Mode::Add, 0.9f);
  }
  if (S.has(PhFx::DuckHats)) { float p = P(PhFx::DuckHats); duck(G, R * Xf::T(0, cr, -1.1f) * Xf::RY(std::sin(t * 1.1f) * 0.25f) * Xf::RZ(std::sin(t * 3.f) * 0.05f) * Xf::S(3.3f * p), t, 0.f); }
  if (S.has(PhFx::BubbleBath)) {
    float p = P(PhFx::BubbleBath, 1.2f);
    for (int i = 0; i < 46; i++) { float a = hashf(i) * TAU_F, rx = 1.5f + hashf(i + 50) * 1.2f, rz = 4.3f + hashf(i + 90) * 1.0f, s = (0.7f + hashf(i + 130) * 0.9f) * p * (1.f + 0.06f * std::sin(t * 3.f + i)); V3 q = R.apply(V3{std::cos(a) * rx, 0, std::sin(a) * rz}); G.add(P_SPHERE, Xf::T(q.x, s * 0.25f, q.z) * Xf::S(s * 1.2f, s, s * 1.2f), i % 5 == 0 ? C(225, 240, 255) : C(252, 252, 255), Mode::Soft); }
    for (int i = 0; i < 14; i++) { float s = (0.7f + hashf(i + 7) * 0.8f) * p; m.sph((hashf(i + 31) - 0.5f) * 2.2f, cr + 0.1f, -3.3f + hashf(i + 61) * 4.f, s * 1.3f, s, s * 1.3f, C(252, 252, 255)); }
    for (int i = 0; i < 12; i++) { float u = std::fmod(t * 0.25f + hashf(i), 1.f); V3 q = R.apply(V3{(hashf(i + 3) - 0.5f) * 6.f, 0.8f + u * 5.f, (hashf(i + 5) - 0.5f) * 10.f}); G.add(P_SPHERE, Xf::T(q) * Xf::S(0.3f + 0.5f * hashf(i + 8)), C(190, 230, 255), Mode::Glass, 0.35f); }
    G.add(P_DOME, R * Xf::T(0, rf + 0.75f, 2.7f) * Xf::S(3.1f, 2.3f, 2.4f), C(255, 160, 200), Mode::Toon); for (int i = 0; i < 12; i++) { float a = i / 12.f * TAU_F, h = 0.45f + (i % 3) * 0.25f, k = std::sqrt(1.f - h * h); m.sph(std::cos(a) * 1.5f * k, rf + 0.75f + h * 1.1f, 2.7f + std::sin(a) * 1.16f * k, 0.3f, 0.3f, 0.3f, C(255, 255, 255)); } m.tor(0, rf + 0.8f, 2.7f, 3.2f, 0.8f, 2.5f, C(255, 255, 255));   // shower cap
    duck(G, R * Xf::T(-0.2f, cr + 0.45f, -2.2f) * Xf::S(1.2f * p), t, 0.f); m.cyl(0.9f, cr + 1.1f, -0.4f, 0.12f, 2.0f, 0.12f, C(160, 110, 70), 0.2f + std::sin(t * 6.f) * 0.35f, 0.3f); m.rbox(0.62f, cr + 0.35f, -0.5f, 0.5f, 0.3f, 0.8f, 0.1f, C(255, 235, 160));
  }
  if (S.has(PhFx::Confetti)) {
    float p = P(PhFx::Confetti); for (int s = -1; s <= 1; s += 2) wavyFlags(c, R, V3{s * 1.42f, cr + 0.1f, -3.5f}, V3{s * 1.42f, cr + 0.1f, 1.2f}, 11, 0.5f);
    float push = std::max(0.f, std::sin(t * 4.f)) * 0.12f; m.cyl(0, cr + 0.15f, -1.3f, 2.0f, 0.4f, 2.0f, C(60, 58, 74)); m.cyl(0, cr + 0.5f - push, -1.3f, 1.6f * p, 0.5f, 1.6f * p, C(255, 70, 160)); m.dome(0, cr + 0.74f - push, -1.3f, 1.6f * p, 0.5f, 1.6f * p, C(255, 110, 185));
    for (int i = 0; i < 46; i++) { float u = std::fmod(t * 0.5f + hashf(i), 1.f), a = hashf(i + 40) * TAU_F, v = 1.f + hashf(i + 80) * 3.2f; V3 q = R.apply(V3{std::cos(a) * v * u * 1.6f, cr + 0.6f + u * 6.5f - u * u * 8.5f, -3.6f + std::sin(a) * v * u * 1.6f}); if (q.y < 0.05f) q.y = 0.06f; G.add(P_BOX, Xf::T(q) * Xf::RY(t * 5.f + i) * Xf::RX(t * 7.f + i) * Xf::S(0.34f, 0.03f, 0.22f), partyCol(i), Mode::Soft); }
  }
  if (S.has(PhFx::Flowers)) {
    float p = P(PhFx::Flowers, 1.f);
    for (int i = 0; i < 11; i++) { float x = (i % 3 - 1) * 0.85f, z = -3.2f + (i / 3) * 1.15f + (i % 2) * 0.3f, h = (0.9f + hashf(i) * 0.9f) * p, w = std::sin(t * 2.f + i) * 0.14f; V3 a{x, cr - 0.1f, z}, b{x + w, cr + h, z}; G.add(P_CYL, between(R.apply(a), R.apply(b), 0.1f), C(80, 170, 80), Mode::Toon); for (int k = 0; k < 7; k++) { float an = k / 7.f * TAU_F; m.sph(b.x + std::cos(an) * 0.3f, b.y + std::sin(an) * 0.3f, b.z, 0.36f, 0.36f, 0.14f, partyCol(i)); } m.sph(b.x, b.y, b.z, 0.36f, 0.36f, 0.24f, i % 3 ? C(255, 220, 70) : C(120, 72, 40)); m.sph(x + 0.2f, cr + h * 0.4f, z, 0.4f, 0.12f, 0.2f, C(96, 190, 90)); }
    for (int i = 0; i < 9; i++) { float a = i / 8.f * PI_F; m.sph(std::cos(a) * 1.3f, rf + 0.1f + std::sin(a) * 0.2f, 2.1f, 0.42f, partyCol(i + 1)); }
  }
  if (S.has(PhFx::Socks)) {
    for (int s = -1; s <= 1; s += 2) { V3 a{s * 1.65f, cr + 0.75f, -3.5f}, b{s * 1.65f, cr + 0.75f, 1.3f}; for (int e = 0; e < 2; e++) m.cyl(s * 1.55f, cr + 0.1f, e ? 1.3f : -3.5f, 0.1f, 1.7f, 0.1f, C(160, 110, 70));
      G.add(P_CYL, between(R.apply(a), R.apply(b), 0.04f), C(250, 250, 250), Mode::Toon);
      for (int i = 0; i < 7; i++) { float sw = std::sin(t * 4.f + i) * 0.25f + T.speed * 0.06f; Xf f = R * Xf::T(a.x, a.y, -3.1f + i * 0.68f) * Xf::RX(sw) * Xf::S(P(PhFx::Socks)); Color k = partyCol(i * 2 + s + 3); G.add(P_CAPSULE, f * Xf::T(0, -0.38f, 0) * Xf::S(0.26f, 0.75f, 0.26f), k, Mode::Toon); G.add(P_SPHERE, f * Xf::T(0, -0.72f, 0.14f) * Xf::S(0.27f, 0.25f, 0.5f), k, Mode::Toon); G.add(P_CYL, f * Xf::T(0, -0.25f, 0) * Xf::S(0.29f, 0.08f, 0.29f), C(255, 255, 255), Mode::Toon); G.add(P_CYL, f * Xf::T(0, -0.42f, 0) * Xf::S(0.29f, 0.08f, 0.29f), C(255, 255, 255), Mode::Toon); } }
  }
  if (S.has(PhFx::RaccoonDisco)) {
    V3 b = R.apply(V3{0, cr + 2.6f, -1.2f}); m.cyl(0, cr + 1.f, -1.2f, 0.12f, 2.f, 0.12f, C(200, 200, 212)); G.add(P_SPHERE, Xf::T(b) * Xf::S(2.1f), C(200, 208, 228), Mode::Toon, exOf(0, MAT_METAL));
    for (int i = 0; i < 60; i++) { float y = 1.f - 2.f * (i + 0.5f) / 60.f, rd = std::sqrt(1.f - y * y), a = i * 2.39996f + t * 1.5f; V3 n{std::cos(a) * rd, y, std::sin(a) * rd}; G.add(P_BOX, Xf::T(b + n * 1.04f) * Xf::RY(yawFromDir(n.x, n.z)) * Xf::RX(-std::asin(y)) * Xf::S(0.22f, 0.22f, 0.05f), (i * 7 + (int)(t * 6.f)) % 5 ? C(225, 235, 250) : partyCol(i), Mode::Soft); }
    for (int i = 0; i < 26; i++) { float a = hashf(i) * TAU_F + t * 0.5f, rr = 3.f + hashf(i + 40) * 7.f; V3 q = T.pos + V3{std::cos(a) * rr, 0.06f, std::sin(a) * rr}; G.add(P_DISC, Xf::T(q) * Xf::S(1.0f, 1, 1.0f), partyCol(i + (int)(t * 2.f)), Mode::Add, 0.55f); }
  }
  if (S.has(PhFx::Wedding)) {
    Color k = C(36, 34, 46); for (int s = -1; s <= 1; s += 2) G.add(P_CONE, R * Xf::T(s * 0.42f, 0.95f, 4.55f) * Xf::RZ(s * PI_F * 0.5f) * Xf::S(0.75f, 0.85f, 0.3f), k, Mode::Toon); m.sph(0, 0.95f, 4.6f, 0.36f, k);   // bow tie
    m.cyl(0, rf + 1.0f, 2.2f, 1.7f, 0.14f, 1.7f, k); m.cyl(0, rf + 1.75f, 2.2f, 1.1f, 1.5f, 1.1f, k); m.cyl(0, rf + 1.2f, 2.2f, 1.14f, 0.28f, 1.14f, C(255, 90, 150));   // top hat
    for (int i = 0; i < 5; i++) { float z = -5.2f - i * 0.55f, x = (i % 2 ? 0.35f : -0.35f) + std::sin(t * 7.f + i) * 0.15f * sat(T.speed); V3 q = R.apply(V3{x, 0.22f + std::fabs(std::sin(t * 11.f + i)) * 0.16f * sat(T.speed), z}); G.add(P_CYL, Xf::T(q) * Xf::RY(T.yaw) * Xf::RX(PI_F * 0.5f) * Xf::S(0.34f, 0.44f, 0.34f), i % 2 ? C(200, 206, 218) : C(235, 90, 80), Mode::Toon); G.add(P_CYL, between(R.apply(V3{0, 0.8f, -4.5f}), q, 0.03f), C(250, 250, 250), Mode::Toon); }
    heart(G, R * Xf::T(0, 2.1f, -3.95f), 1.3f, C(255, 80, 140), Mode::Toon); for (int s = -1; s <= 1; s += 2) wavyFlags(c, R, V3{s * 1.42f, cr, -3.5f}, V3{s * 1.42f, cr, 1.2f}, 9, 0.4f);
  }
  if (S.has(PhFx::FridgeDance)) { float p = P(PhFx::FridgeDance); fridge(G, R * Xf::T(0, cr, -1.3f) * Xf::RY(t * 1.4f) * Xf::S(1.25f * p), t, false, 1.f); }
  if (S.has(PhFx::Moustaches)) {
    float p = P(PhFx::Moustaches), w = std::sin(t * 4.f) * 0.08f; Color k = C(74, 44, 30);
    for (int s = -1; s <= 1; s += 2) { G.add(P_SPHERE, R * Xf::T(s * 0.62f, 1.32f, 4.45f) * Xf::RZ(s * (-0.15f + w)) * Xf::S(1.5f * p, 0.62f, 0.5f), k, Mode::Toon); G.add(P_SPHERE, R * Xf::T(s * 1.4f, 1.36f, 4.4f) * Xf::RZ(s * (0.5f + w)) * Xf::S(1.0f * p, 0.42f, 0.4f), k, Mode::Toon); G.add(P_SPHERE, R * Xf::T(s * 1.8f, 1.78f + w, 4.4f) * Xf::S(0.36f * p, 0.7f, 0.34f), k, Mode::Toon); }
    m.cyl(0.35f, rf + 1.12f, 2.1f, 1.8f, 0.14f, 1.8f, C(40, 36, 52)); m.cyl(0.35f, rf + 1.9f, 2.1f, 1.15f, 1.6f, 1.15f, C(40, 36, 52)); m.cyl(0.35f, rf + 1.35f, 2.1f, 1.2f, 0.3f, 1.2f, C(220, 60, 80)); m.tor(-0.7f, rf + 0.5f, 4.0f, 1.5f, 1.2f, 1.5f, C(255, 205, 60), PI_F * 0.5f);   // hat and monocle
  }
  if (S.has(PhFx::Sheep)) {
    Color w = C(253, 251, 244), w2 = C(238, 234, 222), k = C(66, 56, 66); float p = P(PhFx::Sheep, 0.7f);
    for (int i = 0; i < 64; i++) { int col = i % 8, row = i / 8; float a = (col / 7.f) * PI_F, z = -3.4f + row * 0.66f; float s = (0.95f + 0.25f * hashf(i)) * p; m.sph(std::cos(a) * 1.35f, 1.35f + std::sin(a) * (cr - 1.25f), z, s, s, s, (i + row) % 3 ? w : w2); }
    for (int i = 0; i < 9; i++) m.sph(std::cos(i * 0.8f) * 0.8f, rf + 1.15f + 0.1f * (i % 2), 2.35f + std::sin(i * 0.8f) * 0.5f, 0.95f * p, 0.8f * p, 0.95f * p, w); for (int s = -1; s <= 1; s += 2) { G.add(P_SPHERE, R * Xf::T(s * 1.75f, rf + 0.55f, 2.6f) * Xf::RZ(s * (-0.35f + std::sin(t * 3.f) * 0.12f)) * Xf::S(1.3f * p, 0.5f, 0.7f), k, Mode::Toon); } m.sph(0, 2.6f, -4.3f, 1.0f * p, w);
    m.sph(0, 1.45f, 4.42f, 0.5f, 0.34f, 0.24f, C(255, 150, 170));
  }
  if (S.has(PhFx::Crowns)) { float p = P(PhFx::Crowns); drawHat(G, R * Xf::T(0, rf + 0.55f, 2.3f) * Xf::RZ(std::sin(t * 2.f) * 0.04f), 4.6f * p, 1.f, Hat::Crown, t, C(255, 255, 255)); m.rbox(0, cr + 0.12f, -1.4f, 2.7f, 0.3f, 4.8f, 0.14f, C(190, 35, 70)); for (int i = 0; i < 14; i++) m.sph((i % 2 ? 1.36f : -1.36f), cr + 0.05f, -3.5f + (i / 2) * 0.7f, 0.42f, 0.3f, 0.5f, i % 4 < 2 ? C(252, 252, 252) : C(232, 232, 236)); }
  if (S.has(PhFx::Parade) || S.has(PhFx::RedCarpet)) for (int s = -1; s <= 1; s += 2) { wavyFlags(c, R, V3{s * 1.42f, cr, -3.5f}, V3{s * 1.42f, cr, 1.2f}, 10, 0.5f); m.cyl(s * 1.2f, cr + 0.9f, -3.4f, 0.08f, 1.8f, 0.08f, C(255, 205, 60)); G.add(P_BOX, R * Xf::T(s * 1.2f, cr + 1.5f, -3.9f) * Xf::RY(std::sin(t * 7.f) * 0.2f) * Xf::S(0.04f, 0.6f, 1.0f), partyCol(s + 1), Mode::Toon); }
  if (S.has(PhFx::RedCarpet) && std::fmod(t, 0.7f) < 0.08f) { int i = (int)(t / 0.7f); drawBillboard(c, T.pos + V3{std::cos(i * 2.3f) * 5.f, 1.6f, std::sin(i * 2.3f) * 5.f}, 3.4f, C(255, 255, 255), Mode::Add, 0.8f); }

  if (S.has(PhFx::SuperStar)) {   // a fat golden star that turns, and flashing cameras all around
    float p = P(PhFx::SuperStar); Xf f = R * Xf::T(0, cr + 1.9f, -1.f) * Xf::RY(t * 1.1f) * Xf::S(p);
    for (int k = 0; k < 5; k++) G.add(P_CONE, f * Xf::RZ(k * TAU_F / 5.f) * Xf::T(0, 0.75f, 0) * Xf::S(1.05f, 1.2f, 0.5f), C(255, 200, 40), Mode::Toon, exOf(0, MAT_GLOSS));
    G.add(P_SPHERE, f * Xf::S(1.25f, 1.25f, 0.62f), C(255, 214, 70), Mode::Toon, exOf(0, MAT_GLOSS)); for (int z = -1; z <= 1; z += 2) { M q{G, f * Xf::RY(z < 0 ? PI_F : 0.f), 0, Mode::Soft}; q.eyes(0, 0.1f, 0.3f, 0.16f, 0.2f, 0, 0); }
    if (age(PhFx::SuperStar) < 60.f && std::fmod(t, 0.45f) < 0.07f) { int i = (int)(t / 0.45f); drawBillboard(c, T.pos + V3{std::cos(i * 2.3f) * 5.f, 1.7f, std::sin(i * 2.3f) * 5.f}, 3.2f, C(255, 255, 255), Mode::Add, 0.8f); }
  }
  if (S.has(PhFx::GateOpen)) {   // the front page, pinned to the truck: a big green tick
    float p = P(PhFx::GateOpen); for (int s = -1; s <= 1; s += 2) { M q{G, R * Xf::T(s * 1.46f, 2.1f, -1.2f) * Xf::RY(s * PI_F * 0.5f) * Xf::S(p), 0, Mode::Toon};
      q.rbox(0, 0, 0, 2.3f, 1.7f, 0.08f, 0.04f, C(252, 248, 232), 0, 0, 0.05f); for (int i = 0; i < 3; i++) q.rbox(0, 0.66f - i * 0.13f, 0.05f, 1.9f, 0.06f, 0.04f, 0.01f, C(80, 74, 96)); q.rbox(-0.28f, -0.3f, 0.07f, 0.2f, 0.6f, 0.06f, 0.04f, C(60, 190, 90), 0, 0.75f); q.rbox(0.2f, -0.14f, 0.07f, 0.2f, 1.1f, 0.06f, 0.04f, C(60, 190, 90), 0, -0.65f); }
  }
  if (S.has(PhFx::Magnet) && age(PhFx::Magnet) < 47.f) {   // a horseshoe magnet as big as a sofa, and rings of pull behind the truck
    float p = P(PhFx::Magnet) * sat((47.f - age(PhFx::Magnet)) * 1.5f); Xf f = R * Xf::T(0, cr + 1.1f, -2.4f) * Xf::RX(-1.1f + std::sin(t * 5.f) * 0.06f) * Xf::S(p);
    for (int i = 0; i <= 8; i++) { float a = i / 8.f * PI_F; G.add(P_SPHERE, f * Xf::T(std::cos(a) * 0.95f, -std::sin(a) * 0.95f, 0) * Xf::S(0.72f), C(50, 120, 240), Mode::Toon, exOf(0, MAT_GLOSS)); }
    for (int s = -1; s <= 1; s += 2) { G.add(P_CYL, f * Xf::T(s * 0.95f, 0.45f, 0) * Xf::S(0.7f, 0.95f, 0.7f), C(50, 120, 240), Mode::Toon); G.add(P_CYL, f * Xf::T(s * 0.95f, 1.15f, 0) * Xf::S(0.72f, 0.5f, 0.72f), C(235, 238, 245), Mode::Toon); }
    for (int i = 0; i < 3; i++) { float u = 1.f - std::fmod(t * 0.8f + i / 3.f, 1.f); G.add(P_TORUS, R * Xf::T(0, 2.2f, -4.6f - u * 4.f) * Xf::RX(PI_F * 0.5f) * Xf::S(1.4f + u * 3.2f, 0.5f, 1.4f + u * 3.2f), C(140, 210, 255), Mode::Add, 0.5f * p * (1.f - u)); }
  }

  // trails
  bool car = S.has(PhFx::RedCarpet), flo = S.has(PhFx::Flowers);
  for (int i = 0; i < (int)S.trail.size(); i++) {
    V3 p = S.trail[i]; float yaw = p.y; Xf f = Xf::T(p.x, 0, p.z) * Xf::RY(yaw);
    if (distXZ(p, c.cam) > 70.f) continue;
    if (car) { G.add(P_BOX, f * Xf::T(0, 0.05f, 0) * Xf::S(2.6f, 0.05f, 1.25f), C(205, 28, 48), Mode::Lit); for (int s = -1; s <= 1; s += 2) G.add(P_BOX, f * Xf::T(s * 1.2f, 0.055f, 0) * Xf::S(0.16f, 0.06f, 1.25f), C(255, 205, 60), Mode::Lit);
      if (i % 6 == 0) for (int s = -1; s <= 1; s += 2) { G.add(P_CYL, f * Xf::T(s * 1.8f, 0.5f, 0) * Xf::S(0.12f, 1.0f, 0.12f), C(255, 205, 60), Mode::Toon); G.add(P_SPHERE, f * Xf::T(s * 1.8f, 1.05f, 0) * Xf::S(0.22f), C(255, 205, 60), Mode::Toon); } }
    if (flo) for (int k = 0; k < 4; k++) { int h = (int)(p.x * 13.f) * 7 + (int)(p.z * 17.f) + k * 31; float x = (hashf(h) - 0.5f) * 3.2f, z = (hashf(h + 1) - 0.5f) * 1.1f, hh = 0.35f + 0.35f * hashf(h + 2), w = std::sin(t * 2.f + h) * 0.1f; G.add(P_CYL, f * Xf::T(x, hh * 0.5f, z) * Xf::S(0.05f, hh, 0.05f), C(80, 170, 80), Mode::Toon); Color pc = partyCol(h); for (int j = 0; j < 5; j++) G.add(P_SPHERE, f * Xf::T(x + w * 0.3f + std::cos(j * 1.256f) * 0.13f, hh, z + std::sin(j * 1.256f) * 0.13f) * Xf::S(0.19f, 0.09f, 0.19f), pc, Mode::Toon); G.add(P_SPHERE, f * Xf::T(x + w * 0.3f, hh + 0.03f, z) * Xf::S(0.14f), C(255, 235, 110), Mode::Toon); }
  }
}

float truckLift(const Game& g, float time) { return (g.phone.has(PhFx::Balloons) ? 0.5f * sat(g.phone.age(PhFx::Balloons) * 0.5f) + 0.1f * std::sin(time * 1.6f) * sat(g.phone.age(PhFx::Balloons) * 0.5f) : 0.f) + (g.heliumT > 0.f ? 0.5f * sat(g.heliumT * 0.7f) * (0.55f + 0.45f * std::sin(time * 5.f)) : 0.f); }   // helium leak (set piece): the truck bobs about

// ---------------------------------------------------------------- the close-up
Camera3D callCamera(const CallShot& s, float aspect) {
  Camera3D cam{}; cam.up = {0, 1, 0}; cam.projection = CAMERA_PERSPECTIVE; (void)aspect;
  float in = 1.f - smooth(s.look / 0.7f), wob = std::sin(s.time * 0.8f) * 0.015f;
  if (s.caller == Caller::Gary) { cam.position = {1.6f + wob * 3.f, 2.7f, 12.2f + in * 6.f}; cam.target = {-1.15f, 2.75f, 3.f}; cam.fovy = 40.f; return cam; }
  Look l = lookForCaller(s.caller, s.game); float y = 1.17f * l.height, k = l.head;
  if (s.sit == SIT_NEWS) { cam.position = {wob - 0.3f * k, y - 0.2f * k, (1.75f + in * 0.9f) * k}; cam.target = {-0.3f * k, y - 0.36f * k, 0.f}; cam.fovy = 56.f; return cam; }   // the face on top, three big pictures below
  cam.position = {-0.02f * k + wob, y + 0.02f * k, (1.24f + in * 0.9f) * k}; cam.target = {-0.27f * k, y - 0.05f * k, 0.f}; cam.fovy = 56.f;
  return cam;
}

static void closeupBackdrop(DrawCtx& c, const CallShot& s, float y, float k) {
  Gfx& g = c.g; float t = s.time; M m{g, Xf::T(0, y, -1.6f * k) * Xf::S(k), 0, Mode::Toon};
  auto item = [&](ItemId id, float x, float yy, float z, float sc, float yaw, float roll = 0) { Item it; it.alive = true; it.id = id; it.st = IState::Fly; it.pos = V3{x * k, y + yy * k, z * k}; it.scale = sc * k; it.yaw = yaw; it.roll = roll; drawItem(c, it, 9500 + (int)id); };
  switch (s.caller) {
    case Caller::Gladys: for (int i = 0; i < 6; i++) item(ItemId::Gnome, -1.9f + i * 0.72f, -0.75f + std::fabs(std::sin(t * 3.f + i)) * 0.1f, -1.5f, 0.9f, 0.15f * (2.5f - i), std::sin(t * 2.f + i) * 0.1f); break;
    case Caller::KiteKid: { Xf f = Xf::T(0.78f * k, y - 1.15f * k, -0.75f * k) * Xf::RY(-0.35f + std::sin(t * 0.7f) * 0.1f) * Xf::S(0.82f * k); goose(g, f, t * 0.3f, 0.f, false, std::sin(t * 5.f) > 0.6f ? 1.f : 0.f); for (int i = 0; i < 2; i++) goose(g, Xf::T((-1.5f + i * 0.75f) * k, y - 1.2f * k, -1.9f * k) * Xf::RY(0.3f) * Xf::S(0.75f * k), t * 0.3f + i, 0, false, 0); break; }
    case Caller::Grandma: for (int i = 0; i < 9; i++) m.cyl(1.5f + std::sin(i * 2.f) * 0.03f, -0.75f + i * 0.09f, 0.2f, 0.75f, 0.08f, 0.75f, i % 2 ? C(212, 148, 70) : C(242, 192, 108), 0, std::sin(t * 2.f + i * 0.2f) * 0.02f); for (int i = 0; i < 3; i++) { m.sph(-1.7f + i * 0.45f, -0.6f + (i == 1 ? 0.35f : 0.f), 0, 0.5f, partyCol(i)); m.tor(-1.7f + i * 0.45f, -0.6f + (i == 1 ? 0.35f : 0.f), 0, 0.52f, 0.3f, 0.52f, mulc(partyCol(i), 0.8f), 0.6f * i, 0.5f); } break;
    case Caller::Griller: item(ItemId::Bbq, 1.35f, -0.85f, -1.2f, 0.95f, -0.4f); for (int i = 0; i < 4; i++) { float u = std::fmod(t * 0.3f + i * 0.25f, 1.f); drawBillboard(c, V3{(1.3f + std::sin(i + t) * 0.15f) * k, y + (-0.2f + u * 1.4f) * k, -1.2f * k}, (0.3f + u * 0.7f) * k, C(235, 235, 240), Mode::Alpha, 0.5f * (1.f - u)); } break;
    case Caller::Dave: for (int i = 0; i < 14; i++) duck(g, Xf::T((-2.1f + (i % 7) * 0.65f + (i / 7) * 0.3f) * k, y + (-0.95f + (i / 7) * 0.45f + std::fabs(std::sin(t * 4.f + i)) * 0.06f) * k, (-1.5f - (i / 7) * 0.4f) * k) * Xf::RY(std::sin(i * 3.f) * 0.5f) * Xf::S(0.62f * k), t, (float)i); m.sph(0.95f, 1.05f, -0.4f, 0.7f, C(205, 214, 235)); for (int i = 0; i < 26; i++) { float yy = 1.f - 2.f * (i + 0.5f) / 26.f, rd = std::sqrt(1.f - yy * yy), a = i * 2.4f + t * 1.4f; m.sph(0.95f + std::cos(a) * rd * 0.35f, 1.05f + yy * 0.35f, -0.4f + std::sin(a) * rd * 0.35f, 0.1f, partyCol(i)); } break;
    case Caller::SkinnyPete: { float p = std::max(0.f, std::sin(t * 3.f)) * 0.05f; m.rbox(1.35f, -0.15f, 0.2f, 1.1f, 1.1f, 0.3f, 0.12f, C(90, 94, 112)); m.cyl(1.35f, -0.15f, 0.45f - p, 0.75f, 0.28f, 0.75f, C(255, 80, 165), PI_F * 0.5f); m.rbox(1.35f, 0.55f, 0.36f, 0.95f, 0.18f, 0.04f, 0.03f, C(255, 225, 70)); break; }
    case Caller::Raccoon: case Caller::Gus: item(ItemId::BinOverflow, 1.3f, -0.95f, -1.0f, 0.9f, -0.3f, std::sin(t * 4.f) * 0.04f); item(ItemId::Pizza, -1.2f, -0.7f, -1.2f, 1.0f, 0.4f); raccoonWaiter(g, Xf::T(-1.25f * k, y - 1.05f * k + std::fabs(std::sin(t * 2.5f)) * 0.14f * k, -1.5f * k) * Xf::RY(0.3f) * Xf::S(0.95f * k), t, 0, false); break;
    case Caller::Buddy: { fridge(g, Xf::T(1.25f * k, y - 1.45f * k, -1.1f * k) * Xf::RY(-0.35f) * Xf::S(0.95f * k), t, false, 0.35f); for (int i = 0; i < 5; i++) { float u = std::fmod(t * 0.3f + i * 0.2f, 1.f); heart(g, Xf::T((1.2f + std::sin(i * 2.f + t) * 0.5f) * k, y + (-0.1f + u * 1.2f) * k, -0.9f * k), 0.22f * k * (1.f - u * 0.5f), C(255, 90, 150)); } break; }
    case Caller::Boss: for (int i = 0; i < 12; i++) m.sph(-2.1f + i * 0.38f, -0.8f + std::sin(i * 1.4f) * 0.22f, -0.2f, 0.9f, 0.8f, 0.8f, i % 3 == 0 ? C(120, 108, 92) : (i % 3 == 1 ? C(96, 132, 96) : C(140, 120, 150))); item(ItemId::Tuba, 1.35f, -0.4f, -1.5f, 0.7f, -0.4f); item(ItemId::Sofa, -1.4f, -0.45f, -1.8f, 0.6f, 0.4f, 0.2f); break;
    case Caller::PoolPete: m.tor(1.3f, -0.4f, 0, 1.2f, 1.0f, 1.2f, C(255, 110, 70), 1.2f); item(ItemId::Duck, -1.2f, -0.6f, -1.2f, 1.f, 0.3f); break;
    case Caller::Binoculars: for (int i = 0; i < 8; i++) m.sph(-1.9f + i * 0.55f, -0.75f + (i % 2) * 0.14f, 0, 0.95f, 0.85f, 0.8f, i % 2 ? C(80, 150, 80) : C(98, 172, 92)); break;
    case Caller::Police: for (int s = -1; s <= 1; s += 2) { bool on = (std::sin(t * 9.f) > 0) == (s > 0); drawBillboard(c, V3{s * 1.5f * k, y + 0.45f * k, -1.4f * k}, 2.2f * k, s > 0 ? C(90, 140, 255) : C(255, 80, 90), Mode::Add, on ? 0.75f : 0.15f); }
      for (int i = 0; i < 6; i++) { m.tor(1.3f + (i % 2) * 0.1f, -0.8f + i * 0.17f, 0.3f, 0.62f, 0.5f, 0.62f, i % 2 ? C(255, 130, 185) : C(222, 160, 96)); } break;
    case Caller::Zoo: for (int i = 0; i < 6; i++) penguin(g, Xf::T((i < 3 ? -2.f + i * 0.62f : 0.5f + (i - 3) * 0.6f) * k, y + (-1.0f + std::fabs(std::sin(t * 4.f + i)) * 0.12f) * k, (-1.2f - (i % 2) * 0.4f) * k) * Xf::RY(std::sin(t + i) * 0.4f) * Xf::RZ(std::sin(t * 5.f + i) * 0.12f) * Xf::S(0.85f * k), t, 1.f); break;
    case Caller::Hungry: for (int i = 0; i < 8; i++) m.rbox(1.25f + std::sin(i * 2.f) * 0.05f, -0.8f + i * 0.14f, 0.1f, 1.1f, 0.12f, 0.9f, 0.04f, i % 2 ? C(236, 226, 206) : C(214, 190, 150)); item(ItemId::Pizza, -1.2f, -0.45f + std::sin(t * 2.f) * 0.08f, -1.1f, 1.5f, 0.4f, 0.3f); break;
    case Caller::Reporter: for (int i = 0; i < 12; i++) { float u = std::fmod(t * 0.25f + i / 12.f, 1.f); m.rbox(-2.2f + (i * 7 % 12) * 0.4f, 1.3f - u * 2.6f, -0.2f, 0.34f, 0.44f, 0.02f, 0.01f, C(250, 248, 236), std::sin(t * 2.f + i) * 0.7f, 0, std::sin(t * 1.5f + i) * 0.5f); } break;
    default: for (int i = 0; i < 5; i++) m.sph(-1.9f + i * 0.95f, -0.85f, 0, 1.1f, 0.8f, 0.8f, i % 2 ? C(96, 176, 92) : C(116, 196, 104)); break;
  }
}

void drawCallCloseup(DrawCtx& c, const CallShot& s, CharAnim& A) {
  Gfx& g = c.g; float t = s.time, v = sat(s.mouth);
  // deadpan blink script: long stares, a slow single-eye blink now and then
  float bt = std::fmod(t, 5.3f); float blink = bt > 5.0f ? std::sin((bt - 5.0f) / 0.3f * PI_F) : 0.f;
  if (s.caller == Caller::Gary) {
    static Game stage; Truck T; T.style = s.game ? s.game->tr.style : TruckStyle{};
    T.pos = V3{0.9f, 0, 0}; T.yaw = 0.f; T.mouth = v * 2.f; T.eyeX = std::sin(t * 0.5f) * 0.12f + 0.05f; T.eyeY = -0.05f; T.blink = blink > 0.5f ? 0.15f : 0.f; T.squash = std::sin(t * 6.f) * 0.012f + v * 0.03f; T.tilt = std::sin(t * 1.4f) * 0.03f; if (s.sit == SIT_FIRE) T.fire = 0.35f;
    drawTruck(c, stage, T);
    Xf R = Xf::T(T.pos) * Xf::RZ(T.tilt); float rf = T.style.body == 2 ? 3.75f : 3.2f; M m{g, R, 0, Mode::Toon};
    // a mop holds the phone to where a truck's ear would be
    drawPhoneProp(g, R * Xf::T(1.85f, rf + 0.15f, 3.3f) * Xf::RZ(0.16f + std::sin(t * 2.f) * 0.02f) * Xf::S(3.7f), PhoneKind::Receiver, C(235, 55, 60), t);
    V3 a = R.apply(V3{1.3f, 1.2f, 3.4f}), e = R.apply(V3{2.9f, 1.55f, 3.6f}), h = R.apply(V3{2.35f, rf + 0.05f, 3.4f});
    g.add(P_CAPSULE, between(a, e, 0.34f), C(250, 200, 60), Mode::Toon); g.add(P_CAPSULE, between(e, h, 0.3f), C(250, 200, 60), Mode::Toon); g.add(P_SPHERE, Xf::T(e) * Xf::S(0.46f), C(90, 94, 112), Mode::Toon); g.add(P_SPHERE, Xf::T(h) * Xf::S(0.85f, 0.95f, 0.8f), C(250, 250, 255), Mode::Toon); for (int i = 0; i < 3; i++) g.add(P_SPHERE, Xf::T(h + V3{-0.1f, 0.32f - i * 0.3f, 0.38f}) * Xf::S(0.55f, 0.3f, 0.34f), C(250, 250, 255), Mode::Toon);
    // a big rubbery mouth over the grille
    float o = 0.25f + v * 1.0f; m.sph(0, 0.95f - v * 0.12f, 4.25f, 2.0f - v * 0.25f, o, 0.35f, C(60, 14, 30)); if (v > 0.12f) m.sph(0.1f, 0.75f - v * 0.2f, 4.36f, 1.1f, o * 0.45f, 0.3f, C(238, 105, 125)); for (int i = 0; i < 5; i++) m.rbox(-0.64f + i * 0.32f, 1.05f + o * 0.18f, 4.4f, 0.27f, 0.24f, 0.1f, 0.06f, C(252, 250, 238), 0, 0, (i % 2 ? 0.06f : -0.06f));
    for (int sd = -1; sd <= 1; sd += 2) m.rbox(sd * 0.7f, rf + 1.5f + v * 0.12f + (sd > 0 ? 0.12f * std::sin(t * 1.7f) : 0.f), 3.6f, 1.0f, 0.2f, 0.2f, 0.08f, C(44, 30, 34), 0, 0, sd * (s.sit == SIT_GARY ? -0.35f : 0.15f));
    if (s.sit == SIT_GARY) { float u = std::fmod(t * 0.35f, 1.f); m.sph(-1.15f, rf + 0.1f - u * 1.6f, 3.95f, 0.2f, 0.32f * (1.f - u * 0.4f), 0.2f, C(120, 205, 255)); }   // one dramatic tear
    for (int i = 0; i < 9; i++) g.add(P_SPHERE, Xf::T(-9.f + i * 2.4f, 0.2f, -7.f) * Xf::S(3.6f, 3.f, 2.f), i % 2 ? C(96, 176, 92) : C(116, 196, 104), Mode::Toon);
    g.add(P_BOX, Xf::T(0, -0.1f, 0) * Xf::S(60, 0.1f, 40), C(96, 100, 116), Mode::Lit);
    return;
  }
  Look look = lookForCaller(s.caller, s.game);
  float y = 1.17f * look.height, k = look.head;
  look.eyeScale *= s.caller == Caller::Gladys || s.caller == Caller::Grandma ? 1.12f : 1.42f; look.mismatch = true;   // glasses need room, too
  const Rig& rig = rigFor(g, look);
  bool stuck = s.sit == SIT_BIN && (int)s.caller <= (int)Caller::Grandma;
  Pose P; P.closeup = true; P.phone = 1.f; P.phoneKind = phoneKindFor(s.caller); P.phoneCol = phoneColFor(s.caller); P.arms = Arms::Hang;
  P.mouth = v; P.roll = 0.045f + std::sin(t * 1.3f) * 0.025f - v * 0.03f; P.lean = 0.02f + std::sin(t * 0.9f) * 0.02f + v * 0.05f; P.sy = 1.f + v * 0.035f + std::sin(t * 2.6f) * 0.006f; P.sx = 1.f - v * 0.02f;
  P.hasLook = true; P.lookWorld = V3{0.02f, 1.43f + 0.15f * std::sin(t * 0.37f), 4.f}; float gl = std::fmod(t, 7.f); if (gl > 5.6f && gl < 6.4f) P.lookWorld = V3{-3.f, 2.1f, 2.f};   // a quick suspicious glance, then back to the lens
  P.blink = -1.f;
  if (s.caller == Caller::Gladys || s.caller == Caller::Grandma) P.glasses = s.caller == Caller::Grandma ? C(255, 205, 80) : C(190, 70, 160);
  if (s.caller == Caller::PoolPete) P.blink = 0.45f + 0.35f * std::sin(t * 0.9f);
  if (s.caller == Caller::Boss) { P.hat = Hat::Hard; P.hatCol = C(255, 205, 40); }
  if (s.caller == Caller::Police) P.hat = Hat::Police;
  if (s.sit == SIT_ROBOT || s.sit == SIT_GOOSE || s.caller == Caller::KiteKid) P.panic = 0.25f;
  if (s.caller != Caller::Police && s.game && s.game->phone.hat != Hat::None) { P.hat = s.game->phone.hat; P.hatCol = P.hat == Hat::Moustache ? C(70, 42, 28) : C(235, 80, 90); }
  if (std::fmod(t, 4.1f) < 0.02f) A.jiggle = 1.f;
  updateAnim(A, P, V3{0, 0, 0}, 1.f / 60.f, rig);
  if (stuck) {   // upside down inside the bin: the whole head hangs into the picture
    P.root = Xf::T(0, y * 2.f, 0) * Xf::RZ(PI_F); P.lookWorld = V3{0, y, 4.f};
    drawBean(g, look, P, A, t);
    M m{g, Xf::T(0, y, 0) * Xf::S(k), 0, Mode::Toon};
    for (int i = 0; i < 9; i++) m.rbox(-2.4f + i * 0.6f, 0, -1.2f, 0.5f, 3.6f, 0.2f, 0.1f, i % 2 ? C(52, 112, 76) : C(62, 128, 88));   // ribbed inside of the bin
    m.rbox(0, -0.86f, -0.4f, 5.f, 0.6f, 1.4f, 0.2f, C(92, 74, 60)); for (int i = 0; i < 7; i++) m.sph(-1.2f + i * 0.42f, -0.62f, -0.2f + (i % 2) * 0.2f, 0.4f, 0.3f, 0.35f, i % 3 == 0 ? C(150, 190, 80) : (i % 3 == 1 ? C(235, 130, 60) : C(170, 120, 90)));
    for (int i = 0; i < 4; i++) g.add(P_CAPSULE, Xf::T(0.03f * k, y - 0.30f * k, 0.08f * k) * Xf::RY(i * PI_F * 0.5f + 0.6f) * Xf::T(0.1f * k, -0.035f * k, 0) * Xf::RZ(1.15f) * Xf::S(0.075f * k, 0.24f * k, 0.03f * k), i % 2 ? C(255, 222, 70) : C(240, 200, 60), Mode::Soft);   // banana peel (worn as a hat)
    m.cyl(-0.9f, -0.2f, -0.6f, 0.05f, 0.7f, 0.05f, C(245, 245, 235), 0, 0.5f); for (int i = 0; i < 4; i++) m.cyl(-0.82f - i * 0.06f + 0.04f, -0.32f + i * 0.12f, -0.6f, 0.03f, 0.3f, 0.03f, C(245, 245, 235), 0, -1.0f); m.sph(-1.06f, 0.14f, -0.6f, 0.2f, 0.22f, 0.1f, C(245, 245, 235));   // fish bone
    for (int i = 0; i < 4; i++) { float a = t * (3.f + i) + i * 2.f; m.sph(std::cos(a) * 0.55f, 0.35f + std::sin(a * 1.3f) * 0.2f, 0.2f + std::sin(a) * 0.2f, 0.035f, C(25, 25, 30)); }
    return;
  }
  P.root = Xf::id();
  drawBean(g, look, P, A, t);
  Xf Hd = Xf::T(0, rig.headY, 0) * Xf::RZ(P.roll); 
  if (s.caller == Caller::Buddy) {   // antenna and bolts: it is a robot, after all
    for (int sd = -1; sd <= 1; sd += 2) { V3 a = Hd.apply(V3{sd * 0.06f * k, rig.headRy * 0.9f, 0}), b = Hd.apply(V3{sd * (0.16f + 0.02f * std::sin(t * 9.f)) * k, rig.headRy + 0.2f * k, 0}); g.add(P_CYL, between(a, b, 0.018f * k), C(190, 198, 214), Mode::Soft); bool on = std::sin(t * 6.f + sd) > 0; g.add(P_SPHERE, Xf::T(b) * Xf::S(0.07f * k), on ? C(110, 255, 205) : C(50, 150, 125), Mode::Soft, on ? 0.6f : 0.f); }
  }
  if (s.caller == Caller::Binoculars) {   // he never takes them off
    float by = y - 0.43f * k, bz = 0.40f * k;
    for (int sd = -1; sd <= 1; sd += 2) {
      g.add(P_CYL, Xf::T(sd * 0.095f * k, by, bz) * Xf::RX(PI_F * 0.5f) * Xf::S(0.16f * k, 0.2f * k, 0.16f * k), C(48, 50, 62), Mode::Soft); g.add(P_TORUS, Xf::T(sd * 0.095f * k, by, bz + 0.1f * k) * Xf::RX(PI_F * 0.5f) * Xf::S(0.19f * k, 0.16f * k, 0.19f * k), C(90, 94, 110), Mode::Soft);
      g.add(P_SPHERE, Xf::T(sd * 0.095f * k, by, bz + 0.1f * k) * Xf::S(0.13f * k, 0.13f * k, 0.04f * k), C(130, 205, 255), Mode::Soft, 0.25f); g.add(P_CYL, between(V3{sd * 0.13f * k, by + 0.05f * k, bz - 0.02f * k}, V3{sd * 0.25f * k, by + 0.34f * k, 0.17f * k}, 0.025f * k), C(70, 44, 30), Mode::Soft);
    }
    g.add(P_BOX, Xf::T(0, by, bz) * Xf::S(0.08f * k, 0.05f * k, 0.09f * k), C(70, 74, 90), Mode::Soft);
  }
  if (s.caller == Caller::Yvonne) g.add(P_TORUS, Hd * Xf::T(0, 0.17f * k, 0) * Xf::S(0.44f * k, 0.3f * k, 0.45f * k), C(90, 220, 230), Mode::Soft);
  closeupBackdrop(c, s, y, k);
  // sweat drops when it is urgent
  if (s.sit == SIT_FIRE || s.sit == SIT_MAYOR || s.sit == SIT_WOBBLY) for (int i = 0; i < 2; i++) { float u = std::fmod(t * 0.6f + i * 0.5f, 1.f); g.add(P_SPHERE, Hd * Xf::T((i ? -0.2f : -0.16f) * k, (0.2f - u * 0.42f) * k, 0.13f * k) * Xf::S(0.035f * k, 0.055f * k, 0.03f * k), C(130, 210, 255), Mode::Soft); }
}

}  // namespace cc
