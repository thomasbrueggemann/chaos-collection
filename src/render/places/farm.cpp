// Farm place: the moving things (cows, hens, rolling bales, mud and muddy footprints) and the farm's items (hay bale, milk churn).
// Buildings and fixed scenery: farm_art.cpp.
#include "render/place_props.hpp"
#include "render/places/farm_art.hpp"
#include "render/zerog_props.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static float h01(int a, int b = 0) { uint32_t x = (uint32_t)a * 2654435761u ^ (uint32_t)(b + 0x9e3779b9) * 40503u; x ^= x >> 15; x *= 0x2c1b3c6dU; x ^= x >> 12; x *= 0x297a2d39U; x ^= x >> 15; return (x & 0xffffff) / 16777216.f; }

static const Color kStraw = C(226, 190, 100), kStrawDk = C(186, 146, 70), kTwine = C(196, 64, 48);

// ---------------------------------------------------------------------------------------------------------------- items
// A round hay bale lying on its side (axis along local x), rolling about that axis; little eyes stay upright on the end cap.
static void drawHayBale(DrawCtx& c, M& m, const Item& it, int idx) {
  const float ang = c.game ? farmBaleAngle(c.game->plc.farm, idx) : 0.f;
  const bool rolling = it.st == IState::Fly && lenXZ(it.vel) > 0.6f;
  M r{c.g, m.base * Xf::T(0, 0.74f, 0) * Xf::RX(ang), m.flash, Mode::Toon};
  r.cyl(0, 0, 0, 1.48f, 1.18f, 1.48f, kStraw, 0, PI_F * 0.5f);
  for (int s = -1; s <= 1; s += 2) {   // the rolled-up spiral on both faces
    r.cyl(s * 0.59f, 0, 0, 1.38f, 0.04f, 1.38f, mixcol(kStraw, C(250, 225, 150), 0.3f), 0, PI_F * 0.5f);
    for (int k = 0; k < 3; k++) r.tor(s * 0.61f, 0, 0, 1.12f - k * 0.34f, 0.08f, 1.12f - k * 0.34f, k % 2 ? kStrawDk : mulc(kStraw, 0.88f), 0, PI_F * 0.5f);
    r.sph(s * 0.61f, 0, 0, 0.06f, 0.14f, 0.14f, kStrawDk);
  }
  for (int k = -1; k <= 1; k += 2) r.cyl(k * 0.3f, 0, 0, 1.52f, 0.05f, 1.52f, kTwine, 0, PI_F * 0.5f);   // twine
  for (int i = 0; i < 9; i++) {   // straws sticking out all round (they show the roll)
    float a = i * 0.7f + h01(idx, i) * 0.5f, x = (h01(idx, i + 20) - 0.5f) * 1.0f;
    V3 p{x, std::cos(a) * 0.74f, std::sin(a) * 0.74f};
    r.box(p.x, p.y, p.z, 0.03f, 0.34f, 0.03f, i % 2 ? kStraw : C(240, 215, 130), 0, -a + PI_F * 0.5f + 0.4f * (h01(idx, i + 40) - 0.5f), 0.3f);
  }
  // a face on the +x end: it looks where it is going and it is a bit worried about it
  M f{c.g, m.base * Xf::RY(PI_F * 0.5f), m.flash, Mode::Toon};
  f.eyes(0, 0.95f, 0.63f, 0.11f, 0.17f, rolling ? std::sin(c.time * 9.f + idx) * 0.6f : 0.f, rolling ? 0.4f : -0.2f);
  if (rolling) f.sph(0, 0.62f, 0.62f, 0.12f, 0.15f, 0.05f, C(60, 30, 20));
  else f.box(0, 0.66f, 0.62f, 0.2f, 0.04f, 0.04f, C(90, 50, 30));
}

static void drawChurn(DrawCtx& c, M& m, const Item& it, int idx) {
  const Color tin = C(204, 210, 218), dark = C(150, 156, 166);
  m.mat = MAT_METAL;
  m.cyl(0, 0.03f, 0, 0.62f, 0.06f, 0.62f, dark);                 // foot ring
  m.cyl(0, 0.34f, 0, 0.6f, 0.6f, 0.6f, tin);                     // body
  m.cone(0, 0.74f, 0, 0.6f, 0.26f, 0.6f, tin);                   // shoulder
  m.cyl(0, 0.86f, 0, 0.32f, 0.22f, 0.32f, tin);                  // neck
  m.cyl(0, 0.98f, 0, 0.42f, 0.06f, 0.42f, dark);                 // lid rim
  m.dome(0, 1.0f, 0, 0.36f, 0.1f, 0.36f, tin);
  m.mat = 0;
  m.sph(0, 1.08f, 0, 0.07f, dark);
  for (int s = -1; s <= 1; s += 2) m.tor(s * 0.27f, 0.84f, 0, 0.18f, 0.04f, 0.18f, dark, 0, PI_F * 0.5f);   // handles
  for (int k = 0; k < 2; k++) m.cyl(0, 0.12f + k * 0.42f, 0, 0.62f, 0.04f, 0.62f, dark);
  m.cyl(0, 0.34f, 0, 0.615f, 0.16f, 0.615f, C(70, 120, 200));    // painted band
  m.sph(0, 0.34f, 0.31f, 0.1f, 0.06f, 0.02f, C(250, 250, 250)); // a little white milk drop on the band
  m.eyes(0, 0.56f, 0.29f, 0.06f, 0.1f, std::sin(c.time * 0.7f + idx) * 0.4f, 0.f);
  if (it.st == IState::Fly || it.st == IState::Held) m.sph(0, 1.0f, 0.12f, 0.12f, 0.06f, 0.12f, C(252, 252, 248));   // sloshing milk
}

bool drawFarmItem(DrawCtx& c, M& m, const Item& it, int idx) {
  switch (it.id) {
    case ItemId::HayBale: drawHayBale(c, m, it, idx); return true;
    case ItemId::MilkChurn: drawChurn(c, m, it, idx); return true;
    default: return false;
  }
}
bool drawFarmBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) { return farmArtBuilding(c, l, idx, md); }
bool drawFarmProp(DrawCtx& c, const Prop& p, const Mood& md) { return farmArtProp(c, p, md); }

// ---------------------------------------------------------------------------------------------------------------- cows
static void drawCow(DrawCtx& c, const Cow& w) {
  Gfx& g = c.g;
  const float dcam = distXZ(w.pos, c.cam);
  const bool near = dcam < 40.f;
  const bool aloft = w.by >= 0 || w.pos.y > 0.05f;      // carried or tossed: the legs paddle
  const float walkA = std::sin(aloft ? w.t * 9.f : w.walk * 2.2f), gaitK = aloft ? 0.8f : sat(w.gait / 1.2f);
  const float hop = w.hop > 0 ? std::fabs(std::sin(w.t * 11.f)) * 0.25f * w.hop : 0.f;
  const float bob = std::fabs(walkA) * 0.05f * gaitK + hop;
  g.add(P_DISC, Xf::T(w.pos.x, 0.03f, w.pos.z) * Xf::RY(w.yaw) * Xf::S(1.8f, 1, 2.9f), C(0, 0, 0), Mode::Shadow, 0.55f);
  const Xf base = Xf::T(w.pos.x, w.pos.y + bob, w.pos.z) * Xf::RY(w.yaw) * Xf::RZ(std::sin(w.walk * 2.2f) * 0.03f * gaitK);
  M m{g, base, 0, Mode::Toon};
  const int sd = w.seed;
  const bool brown = sd % 5 == 3, highland = sd % 9 == 7;
  const Color hide = highland ? C(196, 112, 60) : C(248, 245, 238);
  const Color spot = brown ? C(132, 78, 46) : C(38, 34, 40);
  const Color pink = C(244, 170, 170), hoof = C(60, 48, 44);
  // body: a big soft barrel with patches
  m.sph(0, 1.1f, -0.05f, 1.5f, 1.22f, 2.3f, hide);
  m.sph(0, 1.18f, 0.55f, 1.32f, 1.12f, 1.2f, hide);              // chest
  if (!highland) for (int i = 0; i < (near ? 7 : 4); i++) {
    float a = h01(sd, i) * TAU_F, z = (h01(sd, i + 9) - 0.5f) * 1.7f, sz = 0.32f + 0.22f * h01(sd, i + 3);
    float y = std::sin(a), x = std::cos(a);
    if (y < -0.5f) y = -y;   // patches on the back and sides, not the belly
    m.sph(x * 0.66f, 1.1f + y * 0.54f, z, sz * (0.7f + 0.3f * std::fabs(y)), sz * (0.7f + 0.3f * std::fabs(x)), sz * 1.3f, spot);
  }
  // udder
  m.sph(0, 0.58f, -0.55f, 0.42f, 0.3f, 0.42f, pink);
  if (near) for (int i = 0; i < 4; i++) m.cyl((i % 2 ? 0.1f : -0.1f), 0.42f, -0.55f + (i / 2 ? 0.1f : -0.1f), 0.06f, 0.12f, 0.06f, pink);
  // legs swing at the hip
  for (int i = 0; i < 4; i++) {
    float lx = (i % 2 ? 0.36f : -0.36f), lz = i < 2 ? 0.7f : -0.75f;
    float sw = walkA * 0.45f * gaitK * ((i == 0 || i == 3) ? 1.f : -1.f);
    Xf hip = base * Xf::T(lx, 0.85f, lz) * Xf::RX(sw);
    g.add(P_CYL, hip * Xf::T(0, -0.38f, 0) * Xf::S(0.32f, 0.78f, 0.32f), hide, Mode::Toon);
    if (!highland && (i + sd) % 3 == 0) g.add(P_CYL, hip * Xf::T(0, -0.2f, 0) * Xf::S(0.335f, 0.3f, 0.335f), spot, Mode::Toon);
    g.add(P_CYL, hip * Xf::T(0, -0.8f, 0) * Xf::S(0.36f, 0.14f, 0.36f), hoof, Mode::Toon);
  }
  // tail: swishes, faster when she is annoyed
  {
    float sw = std::sin(w.t * (w.st == CowSt::Block ? 3.4f : 1.9f) + sd) * 0.55f;
    Xf t0 = base * Xf::T(0, 1.55f, -1.12f) * Xf::RY(sw) * Xf::RX(-2.6f);
    g.add(P_CYL, t0 * Xf::T(0, 0.3f, 0) * Xf::S(0.07f, 0.62f, 0.07f), hide, Mode::Toon);
    Xf t1 = t0 * Xf::T(0, 0.6f, 0) * Xf::RZ(sw * 0.6f);
    g.add(P_CYL, t1 * Xf::T(0, 0.22f, 0) * Xf::S(0.06f, 0.46f, 0.06f), hide, Mode::Toon);
    g.add(P_SPHERE, t1 * Xf::T(0, 0.5f, 0) * Xf::S(0.16f, 0.26f, 0.16f), highland ? C(150, 80, 40) : spot, Mode::Toon);
  }
  // collar and bell (swings as she walks)
  m.tor(0, 1.42f, 1.02f, 0.78f, 0.13f, 0.66f, C(170, 50, 40), -1.0f, 0);
  {
    float bs = std::sin(w.walk * 2.2f + 0.6f) * 0.35f * gaitK + std::sin(c.time * 2.f + sd) * 0.08f + w.hop * std::sin(w.t * 14.f) * 0.5f;
    Xf bell = base * Xf::T(0, 1.02f, 1.36f) * Xf::RX(bs * 0.6f) * Xf::RZ(bs);
    g.add(P_DOME, bell * Xf::T(0, -0.22f, 0) * Xf::S(0.3f, 0.32f, 0.3f), C(236, 190, 70), Mode::Toon, exOf(0, MAT_GLOSS));
    g.add(P_SPHERE, bell * Xf::T(0, -0.25f, 0) * Xf::S(0.1f), C(120, 90, 40), Mode::Toon);
  }
  // head: down in the grass while grazing, up and looking about otherwise; chewing all the time, mouth wide for a moo
  const float pitch = lerpf(1.05f, -0.05f, w.head) + std::sin(w.t * 0.7f + sd) * 0.05f;
  const float turn = w.head > 0.5f ? std::sin(w.t * 0.45f + sd * 0.3f) * 0.35f : 0.f;
  Xf hb = base * Xf::T(0, 1.5f, 1.15f) * Xf::RY(turn) * Xf::RX(pitch);
  M h{g, hb, 0, Mode::Toon};
  h.sph(0, 0.02f, 0.18f, 0.5f, 0.62f, 0.5f, hide);                        // neck into head
  h.sph(0, 0.12f, 0.42f, 0.78f, 0.74f, 0.88f, hide);                       // head
  if (!highland && sd % 2) h.sph(0.18f, 0.3f, 0.6f, 0.34f, 0.36f, 0.3f, spot);   // a patch over one eye
  const float chew = std::sin(w.t * 7.f) * (w.moo > 0 ? 0.f : 0.05f);
  h.sph(0, -0.08f, 0.82f, 0.64f, 0.48f, 0.5f, pink);                       // muzzle
  for (int s = -1; s <= 1; s += 2) h.sph(s * 0.12f, -0.02f, 1.04f, 0.1f, 0.12f, 0.06f, C(150, 80, 90));   // nostrils
  h.sph(chew, -0.3f - w.moo * 0.12f, 0.78f, 0.46f, 0.18f + w.moo * 0.1f, 0.38f, mulc(pink, 0.92f));    // chewing jaw
  if (w.moo > 0.05f) h.sph(0, -0.2f - w.moo * 0.06f, 0.98f, 0.22f, 0.1f + w.moo * 0.14f, 0.06f, C(90, 30, 40));   // MOO
  h.eyes(0, 0.34f, 0.78f, 0.15f, 0.24f, turn * -0.6f, w.st == CowSt::Block ? 0.3f : 0.f);
  // horns, ears (they flick), a tuft
  const Color horn = C(240, 232, 205);
  for (int s = -1; s <= 1; s += 2) {
    h.cone(s * 0.28f, 0.55f, 0.36f, 0.12f, highland ? 0.5f : 0.26f, 0.12f, horn, 0, -s * (highland ? 1.1f : 0.5f));
    float flick = std::max(0.f, std::sin(w.t * 1.3f + s * 2.f + sd)) > 0.97f ? 0.5f : 0.f;
    Xf ear = hb * Xf::T(s * 0.42f, 0.32f, 0.3f) * Xf::RZ(-s * (1.25f + flick)) * Xf::RX(0.2f);
    g.add(P_SPHERE, ear * Xf::T(0, 0.18f, 0) * Xf::S(0.18f, 0.36f, 0.1f), hide, Mode::Toon);
    g.add(P_SPHERE, ear * Xf::T(0, 0.18f, 0.03f) * Xf::S(0.11f, 0.26f, 0.06f), pink, Mode::Toon);
  }
  h.sph(0, 0.52f, 0.42f, 0.26f, 0.16f, 0.2f, highland ? C(170, 90, 45) : (brown ? spot : C(120, 80, 50)));
  if (highland) h.sph(0, 0.4f, 0.66f, 0.56f, 0.24f, 0.24f, C(196, 112, 60));   // a shaggy fringe over the eyes
}

// ---------------------------------------------------------------------------------------------------------------- hens
static void drawHen(DrawCtx& c, const Chicken& h) {
  Gfx& g = c.g;
  const bool brown = h.seed % 3 == 0;
  const Color body = brown ? C(178, 104, 52) : C(250, 248, 240), wing = brown ? C(150, 82, 40) : C(232, 230, 222);
  const float hy = h.hopY > 0 ? std::sin(h.hopY / 0.9f * PI_F) * 0.45f : 0.f;
  const float trot = lenXZ(h.vel) > 0.3f ? std::fabs(std::sin(h.t * 14.f)) * 0.05f : 0.f;
  g.add(P_DISC, Xf::T(h.pos.x, 0.03f, h.pos.z) * Xf::S(0.55f, 1, 0.55f), C(0, 0, 0), Mode::Shadow, 0.45f);
  Xf base = Xf::T(h.pos.x, h.pos.y + hy + trot, h.pos.z) * Xf::RY(h.yaw);
  M m{g, base, 0, Mode::Toon};
  m.sph(0, 0.36f, -0.02f, 0.42f, 0.38f, 0.52f, body);
  m.cone(0, 0.52f, -0.26f, 0.22f, 0.3f, 0.16f, wing, -0.5f, 0);        // tail
  for (int s = -1; s <= 1; s += 2) {
    float fl = h.flap > 0 ? std::sin(h.t * 40.f) * 0.9f * h.flap : 0.f;
    Xf wb = base * Xf::T(s * 0.19f, 0.42f, 0) * Xf::RZ(s * (0.2f + std::fabs(fl)));
    g.add(P_SPHERE, wb * Xf::T(s * 0.04f, -0.02f, 0) * Xf::S(0.12f, 0.24f, 0.36f), wing, Mode::Toon);
  }
  for (int s = -1; s <= 1; s += 2) m.cyl(s * 0.08f, 0.1f, 0, 0.04f, 0.2f, 0.04f, C(240, 180, 50), lenXZ(h.vel) > 0.3f ? std::sin(h.t * 14.f + s) * 0.5f : 0.f, 0);
  const float pk = h.peck > 0 ? std::sin(h.peck * PI_F) : 0.f;
  Xf hd = base * Xf::T(0, 0.56f - pk * 0.32f, 0.2f + pk * 0.12f) * Xf::RX(pk * 0.9f);
  M q{g, hd, 0, Mode::Toon};
  q.sph(0, 0.04f, 0, 0.24f, 0.26f, 0.24f, body);
  q.cone(0, 0.02f, 0.15f, 0.08f, 0.14f, 0.08f, C(250, 190, 50), PI_F * 0.5f, 0);   // beak
  for (int i = 0; i < 3; i++) q.sph(0, 0.17f + (i == 1 ? 0.03f : 0.f), -0.05f + i * 0.06f, 0.05f, 0.08f, 0.06f, C(230, 50, 45));   // comb
  q.sph(0, -0.08f, 0.1f, 0.05f, 0.08f, 0.04f, C(230, 50, 45));       // wattle
  if (distXZ(h.pos, c.cam) < 30.f) q.eyes(0, 0.08f, 0.09f, 0.045f, 0.13f, 0.f, 0.f);
}

// ---------------------------------------------------------------------------------------------------------------- mud
static void drawMud(DrawCtx& c, const Patch& p, int i) {
  Gfx& g = c.g;
  const Xf f = Xf::T(p.c.x, 0, p.c.z) * Xf::RY(p.yaw);
  const Color rim = C(104, 74, 46), mud = C(84, 58, 36), wet = C(66, 44, 28);
  // a blobby outline: overlapping lobes, a dark glossy middle and a sky glint
  g.add(P_DISC, f * Xf::T(0, 0.035f, 0) * Xf::S(p.r * 2.25f, 1, p.r * 1.75f), rim, Mode::Toon, exOf(0, MAT_CONCRETE));
  for (int k = 0; k < 4; k++) {
    float a = k * 1.57f + h01(i, k) * 0.8f, rr = p.r * (0.55f + 0.2f * h01(i, k + 5));
    g.add(P_DISC, f * Xf::T(std::cos(a) * p.r * 0.62f, 0.037f, std::sin(a) * p.r * 0.45f) * Xf::S(rr * 1.4f, 1, rr * 1.1f), rim, Mode::Toon, exOf(0, MAT_CONCRETE));
  }
  g.add(P_DISC, f * Xf::T(0, 0.042f, 0) * Xf::S(p.r * 1.85f, 1, p.r * 1.38f), mud, Mode::Toon, exOf(0, MAT_GLOSS));
  g.add(P_DISC, f * Xf::T(p.r * 0.1f, 0.047f, 0) * Xf::S(p.r * 1.3f, 1, p.r * 0.95f), wet, Mode::Toon, exOf(0, MAT_GLOSS));
  g.add(P_DISC, f * Xf::T(-p.r * 0.3f, 0.052f, -p.r * 0.2f) * Xf::RY(0.4f) * Xf::S(p.r * 0.5f, 1, p.r * 0.14f), C(150, 128, 100), Mode::Toon, exOf(0, MAT_GLOSS));
  if (distXZ(p.c, c.cam) > 40.f) return;
  for (int k = 0; k < 7; k++) {   // clods around the rim
    float a = k * 0.9f + h01(i, k + 11) * 0.6f;
    g.add(P_SPHERE, f * Xf::T(std::cos(a) * p.r * 1.02f, 0.05f, std::sin(a) * p.r * 0.8f) * Xf::S(0.22f + 0.14f * h01(i, k + 2), 0.1f, 0.2f), mulc(rim, 0.86f), Mode::Toon);
  }
  for (int k = 0; k < 3; k++) {   // a bubble swells and pops now and then
    float u = std::fmod(c.time * 0.45f + h01(i, k + 30) * 3.f, 3.f);
    if (u > 1.f) continue;
    float s = 0.05f + 0.13f * u;
    g.add(P_DOME, f * Xf::T((h01(i, k + 40) - 0.5f) * p.r * 1.f, 0.05f, (h01(i, k + 50) - 0.5f) * p.r * 0.7f) * Xf::S(s, s * 0.8f, s), mulc(wet, 1.25f), Mode::Toon, exOf(0, MAT_GLOSS));
  }
}

// ---------------------------------------------------------------------------------------------------------------- world
void drawFarmWorld(DrawCtx& c, const Game& g, const Mood& md) {
  farmArtWorld(c, g, md);
  const FarmSim& F = g.plc.farm;
  for (int i = 0; i < (int)g.world.patches.size(); i++) { const Patch& p = g.world.patches[i]; if (p.k == PatchKind::Mud && distXZ(p.c, c.cam) < 80.f) drawMud(c, p, i); }
  for (const Footprint& fp : F.prints) {
    if (distXZ(fp.pos, c.cam) > 45.f) continue;
    float a = sat(1.f - (g.t - fp.t) / 14.f);
    Xf f = Xf::T(fp.pos.x, 0.06f, fp.pos.z) * Xf::RY(fp.yaw);
    c.g.add(P_DISC, f * Xf::T(0, 0, 0.07f) * Xf::S(0.2f, 1, 0.3f), C(60, 40, 25), Mode::Shadow, 0.75f * a);
    c.g.add(P_DISC, f * Xf::T(0, 0, -0.16f) * Xf::S(0.16f, 1, 0.16f), C(60, 40, 25), Mode::Shadow, 0.75f * a);
  }
  for (size_t i = 0; i < F.cows.size(); i++) if (distXZ(F.cows[i].pos, c.cam) < 85.f) { Floating up(c, g, 11000u + (uint32_t)i, F.cows[i].pos + V3{0, 1.f, 0}, 1.f, 3.5f, 0.6f, 2.f); drawCow(c, F.cows[i]); }
  for (size_t i = 0; i < F.hens.size(); i++) if (distXZ(F.hens[i].pos, c.cam) < 55.f) { Floating up(c, g, 12000u + (uint32_t)i, F.hens[i].pos + V3{0, 0.3f, 0}, 0.8f, 3.f, 0.9f, 0.7f); drawHen(c, F.hens[i]); }
}

void FarmLights(const Game& g, V3 focus, float time, const LightAdd& add) {
  const float fl = 0.9f + 0.1f * std::sin(time * 7.f);
  for (const Prop& p : g.world.props) if (!p.gone && p.kind == PropKind::FarmPole && p.variant == 1 && distXZ(p.pos, focus) < 55.f) add(p.pos + V3{0, 3.2f, 0}, 8.f, V3{1.3f, 0.85f, 0.4f} * fl, 1.f);
  for (const Lot& l : g.world.lots) {
    if (l.kind != LotKind::Farmhouse || l.gone == 2 || distXZ(l.center, focus) > 50.f) continue;
    add(toWorld(V3{0, 2.3f, l.hd + 0.6f}, l.center, l.yaw), 9.f, V3{1.35f, 0.9f, 0.45f} * fl, 2.f);
  }
}

}  // namespace cc
