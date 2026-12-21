#include "render/models.hpp"
#include "render/place_props.hpp"
#include <cstdio>

namespace cc {

Color mulc(Color c, float f) { return Color{(unsigned char)clampf(c.r * f, 0, 255), (unsigned char)clampf(c.g * f, 0, 255), (unsigned char)clampf(c.b * f, 0, 255), c.a}; }
Color mixcol(Color a, Color b, float t) { return Color{(unsigned char)lerpf(a.r, b.r, t), (unsigned char)lerpf(a.g, b.g, t), (unsigned char)lerpf(a.b, b.b, t), 255}; }
static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

void drawBillboard(DrawCtx& c, V3 pos, float size, Color col, Mode mode, float alpha, float rot) {
  Xf x;
  float cr = std::cos(rot), sr = std::sin(rot);
  x.x = (c.camRight * cr + c.camUp * sr) * size;
  x.y = (c.camUp * cr - c.camRight * sr) * size;
  x.z = c.camFwd * size;
  x.t = pos;
  c.g.add(P_QUAD, x, col, mode, alpha);
}

void drawBinEyes(DrawCtx& c, const Xf& frame, float r, int seed, float time) {
  float lx = std::sin(time * 0.7f + seed) * 0.6f, ly = std::sin(time * 0.9f + seed * 2.f) * 0.3f;
  drawEyes(c.g, frame, r, r * 1.05f, V2{lx, ly}, V2{lx * 0.8f, ly * 1.1f}, 0.f, 0.36f, true);
}

// ====================================================================== items
static Color binColor(ItemId id) {
  switch (id) {
    case ItemId::BinWheelie: return C(46, 155, 75);
    case ItemId::BinRecycle: return C(55, 120, 225);
    case ItemId::BinCompost: return C(135, 90, 55);
    case ItemId::BinOverflow: return C(70, 160, 70);
    case ItemId::BinEmpty: return C(150, 155, 170);
    default: return C(40, 40, 50);
  }
}

static void drawBin(DrawCtx& c, M& m, const Item& it) {
  Color col = binColor(it.id);
  Color lid = mulc(col, 0.72f);
  if (it.id == ItemId::BinBag) {
    m.sph(0, 0.42f, 0, 0.95f, 0.8f, 0.9f, C(35, 35, 45));
    m.sph(0, 0.88f, 0, 0.3f, 0.34f, 0.3f, C(35, 35, 45));
    m.cone(0.05f, 1.1f, 0, 0.2f, 0.25f, 0.2f, C(35, 35, 45), 0, 0.5f);
    m.sph(-0.3f, 0.55f, 0.35f, 0.18f, 0.12f, 0.1f, C(70, 70, 85));    // shiny highlight blob
    return;
  }
  m.g.add(P_CAPSULE, m.base * Xf::T(0, 0.6f, 0) * Xf::RX(PI_F) * Xf::S(0.95f, 1.15f, 0.95f), col, m.mode, m.flash);   // tapered body (wider at top)
  m.box(0, 1.2f, 0, 1.08f, 0.1f, 1.04f, lid);
  m.box(0, 1.27f, -0.4f, 0.5f, 0.07f, 0.12f, mulc(lid, 0.8f));
  m.cyl(0.0f, 0.2f, -0.55f, 0.2f, 0.34f, 0.3f, C(30, 30, 35), 0, PI_F * 0.5f);       // wheels at the back
  for (int s = -1; s <= 1; s += 2) m.cyl(s * 0.46f, 0.18f, -0.5f, 0.12f, 0.3f, 0.3f, C(30, 30, 35), 0, PI_F * 0.5f);
  m.box(0, 0.9f, 0.5f, 0.55f, 0.35f, 0.04f, mulc(col, 1.2f));
  if (it.id == ItemId::BinRecycle) m.tor(0, 0.78f, 0.53f, 0.42f, 0.42f, 0.2f, C(240, 250, 250), PI_F * 0.5f);
  if (it.id == ItemId::BinOverflow) {
    for (int i = 0; i < 6; i++) { float a = i * 1.1f; m.sph(std::cos(a) * 0.28f, 1.38f + 0.1f * (i % 3), std::sin(a) * 0.25f, 0.28f, i % 2 ? C(220, 220, 200) : C(200, 120, 90)); }
    m.box(0.2f, 1.7f, 0.1f, 0.3f, 0.25f, 0.05f, C(235, 235, 230), 0.4f, 0.3f);
    m.box(0, 1.35f, 0, 1.0f, 0.04f, 0.9f, lid, 0, 0.25f);
  }
  if (it.id == ItemId::BinCompost) { for (int i = 0; i < 3; i++) { float a = c.time * 3.f + i * 2.1f; m.sph(std::cos(a) * 0.5f, 1.7f + std::sin(a * 1.7f) * 0.15f, std::sin(a) * 0.5f, 0.05f, C(20, 20, 20)); } }
  if (it.id == ItemId::BinEmpty) {   // smug face
    drawBinEyes(c, m.base * Xf::T(0, 1.0f, 0.54f), 0.1f, it.lot, c.time);
    m.box(0, 0.8f, 0.55f, 0.28f, 0.03f, 0.03f, C(40, 20, 30), 0, 0, 0.18f);
  } else {
    drawBinEyes(c, m.base * Xf::T(0, 1.02f, 0.5f), 0.09f, (int)it.id + it.lot, c.time);
  }
}

void drawItem(DrawCtx& c, const Item& it, int idx) {
  if (!it.alive || it.st == IState::Stolen) return;
  const ItemDef& d = itemDef(it.id);
  float sq = clampf(it.squash, -0.5f, 0.5f);
  float wob = it.wobbleT > 0 ? std::sin(it.wobbleT * 25.f) * 0.12f * std::min(1.f, it.wobbleT) : 0.f;
  Xf base = Xf::T(it.pos) * Xf::RY(it.yaw) * Xf::RX(it.pitch + wob) * Xf::RZ(it.roll) * Xf::S((1.f + sq) * it.scale, (1.f - sq) * it.scale, (1.f + sq) * it.scale);
  // pop to ground so the model sits on y: sim position is the base
  M m{c.g, base, std::max(0.f, it.flash), Mode::Toon};
  bool ground = it.st == IState::Rest || it.st == IState::Planted;
  if (ground || (it.pos.y < 3.f)) {
    float h = std::max(0.f, it.pos.y);
    float a = clampf(1.f - h * 0.25f, 0.2f, 1.f);
    c.g.add(P_DISC, Xf::T(it.pos.x, 0.035f, it.pos.z) * Xf::S(d.r * 2.3f + 0.3f, 1, d.r * 2.3f + 0.3f), C(0, 0, 0), Mode::Shadow, 0.85f * a);
  }
  switch (it.id) {
    case ItemId::BinWheelie: case ItemId::BinRecycle: case ItemId::BinCompost: case ItemId::BinBag: case ItemId::BinOverflow: case ItemId::BinEmpty:
      drawBin(c, m, it); break;
    case ItemId::Gnome:
      m.sph(0, 0.28f, 0, 0.5f, 0.55f, 0.45f, C(60, 110, 200));
      m.sph(0, 0.58f, 0.05f, 0.38f, C(250, 205, 170));
      m.sph(0, 0.38f, 0.16f, 0.46f, 0.36f, 0.3f, C(245, 245, 250));
      m.cone(0, 0.92f, 0, 0.42f, 0.62f, 0.42f, C(225, 40, 50), 0.1f);
      m.sph(0, 0.62f, 0.2f, 0.09f, 0.08f, 0.08f, C(240, 150, 130));
      m.eyes(0, 0.68f, 0.16f, 0.045f, 0.05f, 0.2f, 0.f);
      m.box(0.0f, 0.04f, 0.0f, 0.5f, 0.08f, 0.4f, C(80, 70, 70));
      break;
    case ItemId::Flamingo:
      m.cyl(-0.05f, 0.45f, 0, 0.05f, 0.9f, 0.05f, C(240, 120, 150));
      m.sph(0, 0.95f, 0, 0.55f, 0.4f, 0.4f, C(255, 120, 170));
      m.cyl(0.22f, 1.3f, 0, 0.09f, 0.65f, 0.09f, C(255, 130, 175), 0, -0.3f);
      m.sph(0.34f, 1.65f, 0, 0.2f, C(255, 130, 175));
      m.cone(0.5f, 1.62f, 0, 0.1f, 0.26f, 0.1f, C(250, 210, 80), 0, -PI_F * 0.5f + 0.4f);
      m.eyes(0.36f, 1.7f, 0.1f, 0.05f, 0.04f, 0.3f, 0.f);
      m.cyl(0, 0.02f, 0, 0.25f, 0.04f, 0.25f, C(100, 100, 100));
      break;
    case ItemId::Bbq:
      m.sph(0, 0.95f, 0, 0.95f, 0.6f, 0.8f, C(35, 35, 40));
      m.cyl(0, 0.78f, 0, 0.95f, 0.1f, 0.8f, C(90, 90, 100));
      for (int s = -1; s <= 1; s += 2) m.cyl(s * 0.35f, 0.4f, -0.3f, 0.07f, 0.8f, 0.07f, C(150, 150, 160), 0.2f * s, 0);
      m.cyl(0.35f, 0.15f, 0.3f, 0.2f, 0.3f, 0.2f, C(25, 25, 30), 0, PI_F * 0.5f);
      m.box(0.55f, 0.95f, 0, 0.4f, 0.1f, 0.5f, C(130, 90, 60));
      m.sph(0, 1.28f, 0.0f, 0.12f, C(220, 220, 225));
      break;
    case ItemId::Mailbox:
      m.cyl(0, 0.5f, 0, 0.12f, 1.0f, 0.12f, C(110, 80, 55));
      m.box(0, 1.1f, 0, 0.5f, 0.38f, 0.8f, C(60, 90, 200));
      m.cyl(0, 1.3f, 0, 0.5f, 0.8f, 0.5f, C(60, 90, 200), PI_F * 0.5f, 0);
      m.box(0.3f, 1.3f, 0.1f, 0.04f, 0.3f, 0.12f, C(240, 60, 60));
      m.box(0, 1.35f, 0.42f, 0.28f, 0.2f, 0.04f, C(255, 250, 235));
      break;
    case ItemId::Lawnmower:
      m.box(0, 0.4f, 0, 0.9f, 0.4f, 1.3f, C(225, 55, 45));
      m.cyl(0, 0.68f, -0.1f, 0.45f, 0.18f, 0.45f, C(60, 60, 70));
      for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.cyl(sx * 0.5f, 0.2f, sz * 0.5f, 0.34f, 0.12f, 0.34f, C(30, 30, 35), 0, PI_F * 0.5f);
      m.cyl(0, 1.0f, -0.7f, 0.05f, 0.8f, 0.05f, C(160, 160, 170), -0.5f, 0);
      m.box(0, 1.4f, -0.95f, 0.8f, 0.06f, 0.06f, C(40, 40, 45));
      break;
    case ItemId::Trampoline:
      m.tor(0, 0.7f, 0, 3.0f, 3.0f, 3.0f, C(60, 70, 200), 0, 0);
      m.cyl(0, 0.68f, 0, 2.5f, 0.05f, 2.5f, C(25, 25, 35));
      for (int i = 0; i < 6; i++) { float a = i / 6.f * TAU_F; m.cyl(std::cos(a) * 1.3f, 0.35f, std::sin(a) * 1.3f, 0.07f, 0.7f, 0.07f, C(190, 190, 200)); }
      break;
    case ItemId::Fence:
      for (int i = 0; i < 5; i++) m.box(-0.8f + i * 0.4f, 0.5f, 0, 0.3f, 1.0f, 0.06f, C(250, 248, 240));
      m.box(0, 0.35f, -0.04f, 1.9f, 0.08f, 0.04f, C(220, 215, 205)); m.box(0, 0.75f, -0.04f, 1.9f, 0.08f, 0.04f, C(220, 215, 205));
      break;
    case ItemId::Pool:
      m.tor(0, 0.3f, 0, 2.6f, 1.2f, 2.6f, C(255, 120, 190));
      m.cyl(0, 0.22f, 0, 2.0f, 0.05f, 2.0f, C(70, 180, 245));
      m.sph(0.4f, 0.28f, 0.2f, 0.18f, 0.08f, 0.18f, C(255, 235, 80));
      break;
    case ItemId::Dish:
      m.cyl(0, 0.3f, 0, 0.1f, 0.6f, 0.1f, C(130, 130, 140));
      m.dome(0, 0.85f, 0.15f, 1.4f, 1.4f, 1.4f, C(235, 235, 240), -1.0f, 0);
      m.cyl(0, 1.0f, 0.65f, 0.04f, 0.5f, 0.04f, C(200, 200, 210), 0.9f, 0);
      m.sph(0, 1.25f, 0.9f, 0.1f, C(235, 90, 70));
      break;
    case ItemId::Tuba:
      m.tor(0, 0.5f, 0, 0.8f, 0.8f, 0.8f, C(240, 195, 50), PI_F * 0.5f);
      m.cone(0.0f, 0.9f, 0, 0.9f, 0.7f, 0.9f, C(250, 205, 60), PI_F, 0);
      m.cyl(0.0f, 1.2f, 0, 0.1f, 0.6f, 0.1f, C(230, 185, 40));
      m.sph(0.3f, 1.0f, 0, 0.1f, C(200, 150, 30));
      break;
    case ItemId::Sofa:
      m.box(0, 0.35f, 0, 2.2f, 0.5f, 0.95f, C(150, 70, 160));
      m.box(0, 0.85f, -0.4f, 2.2f, 0.7f, 0.2f, C(130, 55, 145));
      for (int s = -1; s <= 1; s += 2) m.box(s * 1.05f, 0.6f, 0, 0.25f, 0.6f, 0.95f, C(125, 50, 140));
      for (int i = 0; i < 2; i++) m.box(-0.5f + i * 1.0f, 0.65f, 0.05f, 0.9f, 0.18f, 0.7f, C(170, 90, 180));
      m.sph(0.9f, 0.85f, 0.1f, 0.35f, 0.3f, 0.12f, C(255, 200, 70));
      break;
    case ItemId::Fridge:
      m.box(0, 0.95f, 0, 0.95f, 1.9f, 0.85f, C(235, 240, 245));
      m.box(0, 1.35f, 0.43f, 0.9f, 0.04f, 0.03f, C(120, 125, 135));
      m.box(0.35f, 1.5f, 0.45f, 0.06f, 0.4f, 0.06f, C(120, 125, 135)); m.box(0.35f, 0.9f, 0.45f, 0.06f, 0.5f, 0.06f, C(120, 125, 135));
      m.box(-0.1f, 1.7f, 0.44f, 0.28f, 0.18f, 0.02f, C(255, 235, 80)); m.box(-0.2f, 1.1f, 0.44f, 0.3f, 0.35f, 0.02f, C(250, 120, 150));
      break;
    case ItemId::Piano:
      m.box(0, 0.75f, 0, 1.6f, 1.2f, 0.8f, C(30, 30, 38));
      m.box(0, 1.28f, -0.1f, 1.65f, 0.08f, 0.9f, C(25, 25, 32), 0, -0.25f);
      m.box(0, 0.95f, 0.5f, 1.4f, 0.05f, 0.22f, C(250, 250, 250));
      for (int i = 0; i < 7; i++) m.box(-0.55f + i * 0.18f, 0.99f, 0.52f, 0.06f, 0.04f, 0.12f, C(20, 20, 25));
      for (int s = -1; s <= 1; s += 2) m.cyl(s * 0.7f, 0.1f, 0.3f, 0.1f, 0.2f, 0.1f, C(20, 20, 25));
      m.cyl(0.0f, 0.2f, -0.2f, 0.1f, 0.4f, 0.1f, C(20, 20, 25));
      break;
    case ItemId::Propane:
      m.cyl(0, 0.45f, 0, 0.5f, 0.8f, 0.5f, C(245, 245, 250));
      m.sph(0, 0.85f, 0, 0.5f, 0.3f, 0.5f, C(245, 245, 250));
      m.cyl(0, 1.0f, 0, 0.12f, 0.12f, 0.12f, C(200, 60, 50));
      m.box(0, 0.5f, 0.26f, 0.38f, 0.28f, 0.02f, C(235, 60, 50));
      m.cyl(0, 0.05f, 0, 0.45f, 0.1f, 0.45f, C(110, 110, 120));
      break;
    case ItemId::Fireworks:
      m.box(0, 0.25f, 0, 0.55f, 0.4f, 0.4f, C(230, 60, 80));
      for (int i = 0; i < 3; i++) { m.cyl(-0.15f + i * 0.15f, 0.62f, 0, 0.06f, 0.45f, 0.06f, i == 1 ? C(60, 200, 255) : C(255, 215, 60)); m.cone(-0.15f + i * 0.15f, 0.9f, 0, 0.07f, 0.14f, 0.07f, C(240, 240, 240)); }
      m.sph(0.1f, 0.3f, 0.21f, 0.14f, C(255, 235, 90));
      break;
    case ItemId::Battery:
      m.box(0, 0.25f, 0, 0.7f, 0.5f, 0.4f, C(40, 45, 60));
      m.cyl(-0.2f, 0.55f, 0, 0.1f, 0.1f, 0.1f, C(220, 60, 60)); m.cyl(0.2f, 0.55f, 0, 0.1f, 0.1f, 0.1f, C(60, 60, 60));
      m.box(0, 0.3f, 0.21f, 0.3f, 0.18f, 0.02f, C(255, 220, 50));
      break;
    case ItemId::Barrel:
      m.cyl(0, 0.55f, 0, 0.62f, 1.05f, 0.62f, C(235, 200, 40));
      for (int i = 0; i < 2; i++) m.tor(0, 0.25f + i * 0.6f, 0, 0.66f, 0.2f, 0.66f, C(190, 150, 30));
      m.sph(0, 0.58f, 0.32f, 0.3f, 0.3f, 0.06f, C(40, 230, 110));
      m.sph(0, 1.1f, 0, 0.5f, 0.12f, 0.5f, C(80, 240, 120));
      break;
    case ItemId::Chilli:
      m.cyl(0, 0.2f, 0, 0.55f, 0.35f, 0.55f, C(60, 60, 70));
      m.cyl(0, 0.38f, 0, 0.48f, 0.04f, 0.48f, C(200, 40, 30));
      for (int i = 0; i < 4; i++) m.sph(std::cos(i * 1.6f) * 0.16f, 0.42f, std::sin(i * 1.6f) * 0.16f, 0.12f, i % 2 ? C(240, 190, 90) : C(120, 40, 25));
      m.tor(0, 0.38f, 0, 0.6f, 0.4f, 0.6f, C(40, 40, 50));
      for (int i = 0; i < 3; i++) m.sph(std::sin(c.time * 2 + i) * 0.1f, 0.65f + std::fmod(c.time * 0.5f + i * 0.3f, 0.6f), 0, 0.1f, C(255, 255, 255));
      break;
    case ItemId::Beans:
      m.cyl(0, 0.25f, 0, 0.3f, 0.45f, 0.3f, C(210, 210, 215));
      m.cyl(0, 0.25f, 0, 0.31f, 0.28f, 0.31f, C(230, 120, 40));
      m.sph(0, 0.28f, 0.16f, 0.12f, 0.1f, 0.03f, C(120, 60, 25));
      break;
    case ItemId::Soap:
      m.box(0, 0.2f, 0, 0.8f, 0.4f, 0.55f, C(255, 160, 210));
      m.sph(0, 0.45f, 0, 0.7f, 0.15f, 0.45f, C(255, 190, 225));
      for (int i = 0; i < 3; i++) m.sph(0.2f * i - 0.2f, 0.6f + 0.1f * std::sin(c.time * 2.f + i), 0.1f, 0.18f, C(255, 255, 255));
      break;
    case ItemId::Disco:
      m.sph(0, 0.6f, 0, 0.9f, C(215, 220, 235));
      for (int i = 0; i < 10; i++) { float a = i * 2.4f + c.time * 0.6f; m.sph(std::cos(a) * 0.42f, 0.6f + std::sin(i * 1.7f) * 0.3f, std::sin(a) * 0.42f, 0.12f, i % 3 == 0 ? C(255, 120, 200) : (i % 3 == 1 ? C(120, 220, 255) : C(255, 250, 150))); }
      m.cyl(0, 1.15f, 0, 0.04f, 0.2f, 0.04f, C(100, 100, 110));
      break;
    case ItemId::Duck:
      m.sph(0, 0.45f, 0, 1.1f, 0.8f, 0.9f, C(255, 220, 50));
      m.sph(0.35f, 0.95f, 0, 0.55f, C(255, 220, 50));
      m.box(0.7f, 0.9f, 0, 0.3f, 0.08f, 0.3f, C(255, 140, 30));
      m.eyes(0.52f, 1.02f, 0.14f, 0.07f, 0.07f, 0.4f, 0.f);
      m.sph(-0.5f, 0.6f, 0, 0.35f, 0.25f, 0.2f, C(255, 235, 110));
      break;
    case ItemId::Hose:
      m.tor(0, 0.12f, 0, 1.0f, 0.5f, 1.0f, C(60, 190, 90));
      m.tor(0, 0.22f, 0, 0.8f, 0.5f, 0.8f, C(60, 190, 90));
      m.cyl(0.6f, 0.2f, 0, 0.15f, 0.3f, 0.15f, C(250, 200, 50), 0, PI_F * 0.5f);
      break;
    case ItemId::Bowling:
      m.sph(0, 0.35f, 0, 0.7f, C(40, 50, 140));
      m.sph(0.1f, 0.5f, 0.28f, 0.1f, C(10, 10, 15)); m.sph(-0.05f, 0.55f, 0.28f, 0.1f, C(10, 10, 15)); m.sph(0.02f, 0.4f, 0.32f, 0.09f, C(10, 10, 15));
      break;
    case ItemId::Banana:
      m.box(0, 0.06f, 0, 0.7f, 0.08f, 0.3f, C(255, 225, 60), 0.2f);
      for (int i = 0; i < 3; i++) m.box(0, 0.1f, 0, 0.5f, 0.05f, 0.18f, C(255, 235, 90), i * 2.1f, 0, 0.25f);
      break;
    case ItemId::Pizza:
      m.cyl(0, 0.04f, 0, 0.9f, 0.06f, 0.9f, C(240, 190, 110));
      m.cyl(0, 0.08f, 0, 0.75f, 0.04f, 0.75f, C(235, 120, 60));
      for (int i = 0; i < 5; i++) m.sph(std::cos(i * 1.3f) * 0.25f, 0.12f, std::sin(i * 1.3f) * 0.25f, 0.15f, 0.04f, 0.15f, C(190, 40, 40));
      break;
    case ItemId::Toilet:
      m.box(0, 0.3f, 0, 0.55f, 0.6f, 0.75f, C(245, 245, 250));
      m.box(0, 0.8f, -0.3f, 0.6f, 0.7f, 0.22f, C(240, 240, 248));
      m.cyl(0, 0.62f, 0.1f, 0.55f, 0.1f, 0.5f, C(250, 250, 252));
      m.sph(0, 0.75f, 0.12f, 0.35f, 0.18f, 0.3f, C(120, 90, 50));
      m.sph(0, 0.82f, 0.12f, 0.12f, C(60, 160, 60));
      break;
    case ItemId::Pumpkin:
      for (int i = 0; i < 3; i++) m.sph(std::cos(i * 2.1f) * 0.18f, 0.35f, std::sin(i * 2.1f) * 0.18f, 0.55f, 0.65f, 0.55f, C(255, 130, 20));
      m.sph(0, 0.35f, 0, 0.7f, 0.65f, 0.7f, C(255, 135, 25));
      m.cyl(0, 0.75f, 0, 0.1f, 0.2f, 0.1f, C(90, 140, 50));
      m.box(-0.14f, 0.45f, 0.35f, 0.14f, 0.12f, 0.04f, C(255, 245, 120), 0, 0, 0.3f); m.box(0.14f, 0.45f, 0.35f, 0.14f, 0.12f, 0.04f, C(255, 245, 120), 0, 0, -0.3f);
      m.box(0, 0.22f, 0.37f, 0.35f, 0.1f, 0.04f, C(255, 245, 120));
      break;
    case ItemId::Skeleton:
      m.cyl(0, 0.9f, -0.05f, 0.05f, 1.8f, 0.05f, C(110, 80, 55));
      m.sph(0, 1.55f, 0, 0.38f, 0.4f, 0.36f, C(245, 245, 235));
      m.eyes(0, 1.58f, 0.15f, 0.06f, 0.07f, 0.f, -0.2f);
      for (int i = 0; i < 4; i++) m.box(0, 1.2f - i * 0.12f, 0.02f, 0.4f - i * 0.04f, 0.05f, 0.1f, C(245, 245, 235));
      m.box(0, 0.55f, 0, 0.1f, 0.5f, 0.1f, C(245, 245, 235), 0, 0, 0.15f);
      m.box(-0.3f, 1.2f, 0, 0.5f, 0.06f, 0.06f, C(245, 245, 235), 0, 0, 0.6f); m.box(0.3f, 1.2f, 0, 0.5f, 0.06f, 0.06f, C(245, 245, 235), 0, 0, -0.6f);
      break;
    case ItemId::Scarecrow:
      m.cyl(0, 0.95f, 0, 0.07f, 1.9f, 0.07f, C(120, 85, 55));
      m.box(0, 1.35f, 0, 1.5f, 0.07f, 0.07f, C(120, 85, 55));
      m.box(0, 1.1f, 0, 0.6f, 0.7f, 0.3f, C(70, 100, 190));
      m.sph(0, 1.65f, 0, 0.4f, C(240, 205, 130));
      m.eyes(0, 1.68f, 0.15f, 0.06f, 0.07f, 0.f, 0.f);
      m.cyl(0, 1.86f, 0, 0.55f, 0.03f, 0.55f, C(120, 85, 40)); m.cyl(0, 2.0f, 0, 0.3f, 0.25f, 0.3f, C(120, 85, 40));
      for (int s = -1; s <= 1; s += 2) m.cone(s * 0.85f, 1.35f, 0, 0.14f, 0.3f, 0.14f, C(235, 205, 80), 0, s * PI_F * 0.5f);
      break;
    case ItemId::XmasTree:
      m.cyl(0, 0.15f, 0, 0.15f, 0.3f, 0.15f, C(110, 75, 45));
      for (int i = 0; i < 4; i++) m.cone(0, 0.55f + i * 0.4f, 0, 1.3f - i * 0.28f, 0.7f, 1.3f - i * 0.28f, i % 2 ? C(55, 140, 70) : C(45, 125, 60));
      for (int i = 0; i < 6; i++) { float a = i * 1.7f; m.sph(std::cos(a) * (0.5f - i * 0.05f), 0.6f + i * 0.2f, std::sin(a) * (0.5f - i * 0.05f), 0.1f, i % 2 ? C(255, 80, 80) : C(255, 220, 60)); }
      m.sph(0, 1.95f, 0, 0.2f, C(255, 230, 70));
      break;
    case ItemId::Cactus:
      m.cyl(0, 0.5f, 0, 0.35f, 1.0f, 0.35f, C(70, 160, 80));
      m.cyl(0.3f, 0.7f, 0, 0.2f, 0.45f, 0.2f, C(70, 160, 80), 0, 0.0f); m.cyl(0.18f, 0.55f, 0, 0.18f, 0.3f, 0.18f, C(70, 160, 80), 0, PI_F * 0.5f);
      m.cyl(-0.28f, 0.6f, 0, 0.2f, 0.4f, 0.2f, C(70, 160, 80));
      m.eyes(0, 0.72f, 0.16f, 0.06f, 0.06f, 0.f, 0.f);
      m.sph(0, 1.05f, 0, 0.2f, C(255, 120, 190));
      break;
    case ItemId::Bench:
      m.box(0, 0.45f, 0, 1.8f, 0.1f, 0.5f, C(150, 100, 60));
      m.box(0, 0.8f, -0.22f, 1.8f, 0.4f, 0.08f, C(150, 100, 60));
      for (int s = -1; s <= 1; s += 2) m.box(s * 0.8f, 0.22f, 0, 0.1f, 0.45f, 0.45f, C(50, 50, 60));
      break;
    case ItemId::BirdBath:
      m.cyl(0, 0.4f, 0, 0.25f, 0.8f, 0.25f, C(190, 190, 200));
      m.cyl(0, 0.85f, 0, 0.9f, 0.14f, 0.9f, C(200, 200, 210));
      m.cyl(0, 0.9f, 0, 0.75f, 0.06f, 0.75f, C(110, 190, 245));
      m.sph(0.15f, 1.0f, 0, 0.2f, 0.2f, 0.2f, C(250, 210, 50));
      break;
    case ItemId::Wheelbarrow:
      m.box(0, 0.5f, 0.1f, 0.8f, 0.3f, 1.0f, C(60, 150, 230));
      m.cyl(0, 0.2f, 0.6f, 0.4f, 0.1f, 0.4f, C(30, 30, 35), 0, PI_F * 0.5f);
      m.box(-0.3f, 0.5f, -0.8f, 0.08f, 0.08f, 0.7f, C(140, 95, 60), 0, 0.2f); m.box(0.3f, 0.5f, -0.8f, 0.08f, 0.08f, 0.7f, C(140, 95, 60), 0, 0.2f);
      m.sph(0, 0.75f, 0.1f, 0.5f, 0.25f, 0.5f, C(90, 60, 40));
      break;
    case ItemId::Umbrella:
      m.cyl(0, 0.9f, 0, 0.06f, 1.8f, 0.06f, C(220, 220, 225));
      m.cone(0, 1.75f, 0, 1.9f, 0.5f, 1.9f, C(255, 90, 140));
      for (int i = 0; i < 4; i++) m.cone(std::cos(i * 1.57f) * 0.45f, 1.76f, std::sin(i * 1.57f) * 0.45f, 0.75f, 0.45f, 0.75f, C(255, 250, 250));
      break;
    case ItemId::Hedge:
      m.sph(0, 0.55f, 0, 1.3f, 1.1f, 1.1f, C(55, 150, 65));
      m.sph(0.3f, 0.8f, 0.1f, 0.8f, 0.7f, 0.7f, C(75, 175, 80));
      m.eyes(0, 0.8f, 0.5f, 0.1f, 0.1f, 0.f, 0.f);
      break;
    case ItemId::Unicorn:
      m.sph(0, 0.6f, 0, 1.2f, 0.9f, 0.7f, C(255, 245, 250));
      m.sph(0.55f, 1.1f, 0, 0.6f, 0.55f, 0.5f, C(255, 245, 250));
      m.cone(0.62f, 1.55f, 0, 0.14f, 0.5f, 0.14f, C(255, 215, 70));
      for (int i = 0; i < 3; i++) m.sph(0.35f - i * 0.2f, 1.1f - i * 0.06f + 0.0f, 0.3f, 0.2f, C(255, 130, 200 - i * 40));
      m.eyes(0.62f, 1.15f, 0.2f, 0.07f, 0.07f, 0.3f, 0.f);
      for (int s = -1; s <= 1; s += 2) m.sph(s * 0.3f, 0.12f, 0.2f, 0.25f, 0.3f, 0.25f, C(255, 130, 200));
      m.sph(-0.65f, 0.7f, 0, 0.3f, 0.3f, 0.3f, C(255, 130, 200));
      break;
    case ItemId::Bongos:
      for (int i = 0; i < 2; i++) { m.cyl(-0.18f + i * 0.38f, 0.28f, 0, 0.34f - i * 0.06f, 0.5f, 0.34f - i * 0.06f, C(160, 95, 50)); m.cyl(-0.18f + i * 0.38f, 0.54f, 0, 0.35f - i * 0.06f, 0.03f, 0.35f - i * 0.06f, C(245, 235, 210)); }
      break;
    case ItemId::Trophy:
      m.cyl(0, 0.04f, 0, 0.3f, 0.08f, 0.3f, C(90, 60, 40));
      m.cyl(0, 0.2f, 0, 0.08f, 0.25f, 0.08f, C(255, 205, 50));
      m.cone(0, 0.5f, 0, 0.35f, 0.3f, 0.35f, C(255, 205, 50), PI_F, 0);
      m.tor(-0.19f, 0.5f, 0, 0.18f, 0.18f, 0.1f, C(255, 205, 50), PI_F * 0.5f); m.tor(0.19f, 0.5f, 0, 0.18f, 0.18f, 0.1f, C(255, 205, 50), PI_F * 0.5f);
      m.box(0, 0.12f, 0.17f, 0.2f, 0.06f, 0.02f, C(255, 250, 230));
      break;
    case ItemId::FlowerPot:
      m.cyl(0, 0.17f, 0, 0.34f, 0.3f, 0.34f, C(210, 100, 60));
      m.cyl(0, 0.34f, 0, 0.4f, 0.06f, 0.4f, C(225, 115, 70));
      for (int i = 0; i < 3; i++) { m.cyl((i - 1) * 0.08f, 0.55f, 0, 0.03f, 0.3f, 0.03f, C(60, 150, 70), 0, (i - 1) * 0.3f); m.sph((i - 1) * 0.16f, 0.72f, 0, 0.15f, i == 1 ? C(255, 220, 60) : C(255, 110, 170)); }
      m.eyes(0, 0.22f, 0.17f, 0.05f, 0.05f, 0.f, 0.3f);
      break;
    case ItemId::Extinguisher:
      m.cyl(0, 0.35f, 0, 0.26f, 0.6f, 0.26f, C(225, 40, 40));
      m.sph(0, 0.66f, 0, 0.26f, 0.2f, 0.26f, C(225, 40, 40));
      m.cyl(0, 0.8f, 0, 0.08f, 0.1f, 0.08f, C(40, 40, 45));
      m.cyl(0.1f, 0.7f, 0, 0.04f, 0.3f, 0.04f, C(40, 40, 45), 0, -PI_F * 0.5f + 0.2f);
      m.box(0, 0.35f, 0.14f, 0.16f, 0.2f, 0.02f, C(255, 255, 255));
      break;
    case ItemId::Sprinkler:
      m.cyl(0, 0.12f, 0, 0.18f, 0.24f, 0.18f, C(70, 70, 80));
      m.sph(0, 0.28f, 0, 0.2f, C(235, 110, 40));
      for (int i = 0; i < 6; i++) m.sph(std::cos(i * 1.04f + c.time * 4.f) * 0.5f, 0.45f + std::sin(i * 2.f) * 0.1f, std::sin(i * 1.04f + c.time * 4.f) * 0.5f, 0.1f, C(150, 210, 255));
      break;
    case ItemId::Mat:
      break;
    case ItemId::Lounger:
      m.box(0, 0.3f, 0.2f, 0.7f, 0.1f, 1.2f, C(250, 235, 120));
      m.box(0, 0.6f, -0.55f, 0.7f, 0.08f, 0.8f, C(250, 235, 120), 0, 0.7f);
      for (int i = 0; i < 4; i++) m.box(0, 0.35f, 0.7f - i * 0.3f, 0.72f, 0.02f, 0.1f, C(255, 130, 90));
      for (int s = -1; s <= 1; s += 2) m.box(s * 0.3f, 0.12f, 0.3f, 0.06f, 0.24f, 0.06f, C(200, 200, 210));
      m.sph(0, 0.45f, -0.5f, 0.5f, 0.2f, 0.3f, C(255, 130, 90));
      break;
    case ItemId::Kayak:
      m.sph(0, 0.28f, 0, 0.7f, 0.4f, 2.6f, C(255, 130, 40));
      m.sph(0, 0.4f, 0, 0.4f, 0.2f, 0.9f, C(40, 40, 45));
      m.cone(0, 0.28f, 1.25f, 0.2f, 0.5f, 0.2f, C(255, 235, 80), PI_F * 0.5f, 0);
      m.box(0.2f, 0.65f, 0.4f, 0.05f, 0.05f, 1.6f, C(220, 220, 230), 0.0f, 0, 0.3f);
      break;
    default:
      if (!drawPlaceItem(c, m, it, idx)) m.sph(0, 0.4f, 0, 0.7f, C(255, 0, 255));
  }
  // fire!
  if (it.fire > 0.05f) {
    drawFlames(c, it.pos + V3{0, d.h * 0.25f, 0}, d.r * (0.8f + it.fire * 0.25f), d.h * 1.1f + 0.6f + it.fire * 0.4f, std::min(1.f, it.fire), (float)idx);
    drawBillboard(c, it.pos + V3{0, d.h * 0.7f, 0}, d.r * 2.4f, C(255, 120, 30), Mode::Add, 0.22f);
  }
  // fuse sparkle on volatile things
  if (d.fuse > 0 && it.fuseT > 0) {
    float f = it.fuseT / d.fuse;
    float blink = std::sin(c.time * (8.f + f * 20.f)) > 0 ? 1.f : 0.3f;
    drawBillboard(c, it.pos + V3{0, d.h + 0.3f, 0}, 0.5f, C(255, 80, 50), Mode::Add, blink);
  }
}

// ====================================================================== animals & actors
void drawGoose(DrawCtx& c, V3 pos, float yaw, float t, float aggro) {
  Xf base = Xf::T(pos) * Xf::RY(yaw);
  M m{c.g, base, 0, Mode::Soft};
  float waddle = std::sin(t * 12.f) * 0.1f * aggro;
  c.g.add(P_DISC, Xf::T(pos.x, 0.03f, pos.z) * Xf::S(1.4f, 1, 1.4f), C(0, 0, 0), Mode::Shadow, 0.7f);
  m.sph(0, 0.6f, -0.05f, 0.75f, 0.6f, 1.0f, C(250, 250, 252));
  m.sph(0, 0.65f, -0.55f, 0.35f, 0.3f, 0.5f, C(235, 235, 240));
  m.cyl(0, 1.1f, 0.35f, 0.18f, 0.8f, 0.18f, C(250, 250, 252), 0.3f + aggro * 0.4f, 0);
  m.sph(0, 1.5f, 0.55f + aggro * 0.3f, 0.42f, 0.38f, 0.45f, C(250, 250, 252));
  m.box(0, 1.46f, 0.85f + aggro * 0.3f, 0.2f, 0.09f, 0.35f, C(255, 150, 20), 0, std::sin(t * 20.f) * 0.2f * aggro);
  m.eyes(0, 1.56f, 0.62f + aggro * 0.3f, 0.09f, 0.1f, 0.f, -0.2f * aggro);
  m.box(-0.18f, 0.25f, 0.1f + waddle, 0.12f, 0.5f, 0.12f, C(255, 150, 20)); m.box(0.18f, 0.25f, 0.1f - waddle, 0.12f, 0.5f, 0.12f, C(255, 150, 20));
  m.sph(-0.18f, 0.03f, 0.2f + waddle, 0.3f, 0.06f, 0.4f, C(255, 150, 20)); m.sph(0.18f, 0.03f, 0.2f - waddle, 0.3f, 0.06f, 0.4f, C(255, 150, 20));
  if (aggro > 0.3f) for (int s = -1; s <= 1; s += 2) m.sph(s * 0.5f, 0.8f, -0.1f, 0.15f, 0.5f, 0.9f, C(240, 240, 245));
}

void drawActor(DrawCtx& c, const Actor& a) {
  if (!a.alive) return;
  Xf base = Xf::T(a.pos) * Xf::RY(a.yaw);
  M m{c.g, base, 0, Mode::Soft};
  float t = c.time + a.t2;
  switch (a.k) {
    case ActorKind::Raccoon: {
      c.g.add(P_DISC, Xf::T(a.pos.x, 0.03f, a.pos.z) * Xf::S(1.1f, 1, 1.1f), C(0, 0, 0), Mode::Shadow, 0.7f);
      float run = std::sin(t * 18.f) * 0.15f;
      m.sph(0, 0.35f, 0, 0.5f, 0.45f, 0.85f, C(140, 140, 155));
      m.sph(0, 0.5f, 0.5f, 0.42f, 0.38f, 0.4f, C(150, 150, 165));
      m.sph(0, 0.45f, 0.64f, 0.38f, 0.14f, 0.2f, C(45, 42, 55));
      m.cone(-0.15f, 0.78f, 0.45f, 0.14f, 0.2f, 0.1f, C(140, 140, 155), 0, 0.3f); m.cone(0.15f, 0.78f, 0.45f, 0.14f, 0.2f, 0.1f, C(140, 140, 155), 0, -0.3f);
      m.eyes(0, 0.56f, 0.7f, 0.075f, 0.085f, 0.f, 0.f);
      m.sph(0, 0.45f, 0.84f, 0.07f, C(20, 20, 25));
      for (int i = 0; i < 4; i++) m.sph(-0.04f, 0.28f + i * 0.07f, -0.55f - i * 0.18f, 0.24f - i * 0.02f, 0.24f, 0.3f, i % 2 ? C(45, 42, 55) : C(150, 150, 165));
      for (int s = -1; s <= 1; s += 2) { m.sph(s * 0.18f, 0.1f, 0.3f + run * s, 0.14f, 0.2f, 0.2f, C(55, 52, 62)); m.sph(s * 0.18f, 0.1f, -0.3f - run * s, 0.14f, 0.2f, 0.2f, C(55, 52, 62)); }
      if (a.item >= 0 && c.game) { }
      break; }
    case ActorKind::Dog: {
      c.g.add(P_DISC, Xf::T(a.pos.x, 0.03f, a.pos.z) * Xf::S(1.4f, 1, 1.4f), C(0, 0, 0), Mode::Shadow, 0.7f);
      float run = std::sin(t * 16.f) * 0.2f;
      m.sph(0, 0.55f, 0, 0.6f, 0.55f, 1.2f, C(200, 140, 80));
      m.sph(0, 0.85f, 0.7f, 0.5f, 0.5f, 0.5f, C(205, 145, 85));
      m.sph(0, 0.78f, 1.0f, 0.3f, 0.22f, 0.3f, C(235, 200, 150));
      m.sph(0, 0.8f, 1.15f, 0.12f, C(20, 20, 25));
      for (int s = -1; s <= 1; s += 2) { m.sph(s * 0.3f, 0.95f, 0.55f, 0.18f, 0.4f, 0.12f, C(120, 75, 40)); m.cyl(s * 0.2f, 0.2f, 0.4f + run * s, 0.14f, 0.45f, 0.14f, C(200, 140, 80)); m.cyl(s * 0.2f, 0.2f, -0.4f - run * s, 0.14f, 0.45f, 0.14f, C(200, 140, 80)); }
      m.cyl(0, 0.75f, -0.75f, 0.1f, 0.5f, 0.1f, C(200, 140, 80), -0.9f + std::sin(t * 14.f) * 0.5f, 0);
      m.eyes(0, 0.95f, 0.9f, 0.09f, 0.11f, 0.f, 0.f);
      break; }
    case ActorKind::Goose: drawGoose(c, a.pos, a.yaw, t, a.state == 0 ? 0.2f : 1.f); break;
    case ActorKind::Mower: {
      c.g.add(P_DISC, Xf::T(a.pos.x, 0.03f, a.pos.z) * Xf::S(2.f, 1, 2.f), C(0, 0, 0), Mode::Shadow, 0.7f);
      M q{c.g, base, 0, Mode::Toon};
      q.box(0, 0.45f, 0, 1.1f, 0.5f, 1.6f, C(235, 60, 50)); q.cyl(0, 0.78f, -0.1f, 0.6f, 0.2f, 0.6f, C(60, 60, 70));
      for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) q.cyl(sx * 0.62f, 0.25f, sz * 0.6f, 0.42f, 0.14f, 0.42f, C(30, 30, 35), 0, PI_F * 0.5f);
      q.eyes(0, 0.62f, 0.82f, 0.13f, 0.15f, std::sin(t * 3.f), 0.f);
      q.box(0, 0.12f, 0.9f, 1.1f, 0.06f, 0.4f, C(180, 180, 190));
      break; }
    case ActorKind::Dino: {
      c.g.add(P_DISC, Xf::T(a.pos.x, 0.03f, a.pos.z) * Xf::S(4.f, 1, 4.f), C(0, 0, 0), Mode::Shadow, 0.6f);
      float wob = std::sin(t * 4.f) * 0.15f;
      Xf db = base * Xf::RZ(wob);
      M q{c.g, db, 0, Mode::Soft};
      q.sph(0, 2.3f, 0, 2.2f, 3.2f, 2.0f, C(90, 220, 110));
      q.sph(0, 4.3f, 0.7f, 1.5f, 1.4f, 1.6f, C(100, 230, 120));
      q.sph(0, 4.15f, 1.5f, 1.0f, 0.7f, 1.0f, C(110, 235, 130));
      q.eyes(0, 4.6f, 1.3f, 0.28f, 0.3f, 0.f, 0.f);
      for (int i = 0; i < 5; i++) q.cone(0, 3.8f - i * 0.55f, -0.95f, 0.55f, 0.8f, 0.4f, C(255, 130, 60), -0.6f, 0);
      for (int s = -1; s <= 1; s += 2) { q.sph(s * 0.8f, 0.5f, 0.2f, 0.8f, 1.2f, 1.0f, C(80, 205, 100)); q.sph(s * 1.1f, 2.4f, 0.8f, 0.45f, 1.0f, 0.4f, C(90, 220, 110)); }
      q.cone(0, 1.1f, -1.4f, 0.8f, 2.4f, 0.8f, C(90, 220, 110), -1.2f, 0);
      q.sph(0.0f, 4.0f, 1.9f, 0.14f, 0.1f, 0.05f, C(60, 20, 30));
      break; }
    case ActorKind::Bees: {
      for (int i = 0; i < 14; i++) {
        float ph = t * (3.f + i * 0.2f) + i * 1.7f;
        V3 p = a.pos + V3{std::cos(ph) * 1.4f, 1.8f + std::sin(ph * 1.3f) * 0.6f, std::sin(ph) * 1.4f};
        c.g.add(P_SPHERE, Xf::T(p) * Xf::S(0.16f, 0.14f, 0.2f), C(255, 215, 40), Mode::Toon);
        c.g.add(P_BOX, Xf::T(p) * Xf::S(0.16f, 0.06f, 0.04f), C(30, 30, 30), Mode::Toon);
        drawBillboard(c, p + V3{0, 0.12f, 0}, 0.13f, C(230, 240, 255), Mode::Alpha, 0.5f);
      }
      break; }
    case ActorKind::Gulls: {
      for (int i = 0; i < 9; i++) {
        float ph = t * 2.f + i * 0.9f;
        V3 p = a.pos + V3{std::cos(ph * 0.5f + i) * 5.f, 6.f + std::sin(ph) * 1.f + i * 0.2f, std::sin(ph * 0.5f + i) * 5.f};
        float fl = std::sin(ph * 6.f) * 0.5f;
        Xf b2 = Xf::T(p) * Xf::RY(ph * 0.5f + i + PI_F * 0.5f);
        c.g.add(P_SPHERE, b2 * Xf::S(0.5f, 0.35f, 0.9f), C(250, 250, 252), Mode::Soft);
        for (int s = -1; s <= 1; s += 2) c.g.add(P_BOX, b2 * Xf::T(s * 0.5f, 0.1f, 0) * Xf::RZ(s * fl) * Xf::S(0.9f, 0.05f, 0.4f), C(235, 235, 240), Mode::Soft);
        c.g.add(P_CONE, b2 * Xf::T(0, 0, 0.5f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.1f, 0.25f, 0.1f), C(255, 190, 40), Mode::Soft);
        drawEyes(c.g, b2 * Xf::T(0, 0.1f, 0.35f), 0.07f, 0.09f, V2{0, 0}, V2{0, 0}, 0.f);
      }
      break; }
    case ActorKind::Cat: {
      c.g.add(P_DISC, Xf::T(a.pos.x, 0.03f, a.pos.z) * Xf::S(1.1f, 1, 1.1f), C(0, 0, 0), Mode::Shadow, 0.6f);
      m.sph(0, 0.35f, 0, 0.5f, 0.45f, 0.8f, C(250, 160, 60)); m.sph(0, 0.55f, 0.45f, 0.42f, 0.38f, 0.38f, C(255, 170, 70));
      m.cone(-0.14f, 0.82f, 0.45f, 0.14f, 0.2f, 0.1f, C(250, 160, 60)); m.cone(0.14f, 0.82f, 0.45f, 0.14f, 0.2f, 0.1f, C(250, 160, 60));
      m.eyes(0, 0.6f, 0.62f, 0.07f, 0.08f, 0.f, 0.f);
      m.cyl(0, 0.55f, -0.55f, 0.08f, 0.6f, 0.08f, C(250, 160, 60), -0.8f + std::sin(t * 6.f) * 0.3f, 0);
      break; }
    case ActorKind::Geyser: {
      float h = 6.f + std::sin(t * 12.f) * 1.f;
      for (int i = 0; i < 6; i++) { float f = i / 6.f; drawBillboard(c, a.pos + V3{std::sin(t * 9.f + i) * 0.3f, f * h, std::cos(t * 7.f + i) * 0.3f}, 1.6f - f * 0.6f, C(170, 225, 255), Mode::Alpha, 0.6f); }
      c.g.add(P_CYL, Xf::T(a.pos.x, 0.1f, a.pos.z) * Xf::S(1.4f, 0.2f, 1.4f), C(150, 205, 250), Mode::Toon);
      break; }
    case ActorKind::Sinkhole:
      c.g.add(P_DISC, Xf::T(a.pos.x, 0.06f, a.pos.z) * Xf::S(a.r * 2.f, 1, a.r * 2.f), C(25, 15, 20), Mode::Toon);
      c.g.add(P_TORUS, Xf::T(a.pos.x, 0.08f, a.pos.z) * Xf::S(a.r * 2.1f, 0.4f, a.r * 2.1f), C(120, 85, 55), Mode::Toon);
      break;
    case ActorKind::Slick:
      c.g.add(P_DISC, Xf::T(a.pos.x, 0.05f, a.pos.z) * Xf::S(a.r * 2.2f, 1, a.r * 1.8f), C(150, 200, 60), Mode::Toon);
      for (int i = 0; i < 4; i++) c.g.add(P_SPHERE, Xf::T(a.pos.x + std::cos(i * 1.7f) * a.r * 0.5f, 0.1f + std::fmod(t * 0.5f + i * 0.25f, 1.f) * 0.5f, a.pos.z + std::sin(i * 1.7f) * a.r * 0.5f) * Xf::S(0.14f), C(190, 235, 100), Mode::Toon);
      break;
    case ActorKind::Rocket: {
      M q{c.g, Xf::T(a.pos) * Xf::RY(a.yaw) * Xf::RX(1.2f + t * 0.1f), 0, Mode::Toon};
      q.cyl(0, 0, 0, 0.9f, 1.4f, 0.9f, C(60, 60, 70)); q.sph(0, 0.7f, 0, 0.9f, 0.5f, 0.9f, C(60, 60, 70)); q.eyes(0, 0.1f, 0.45f, 0.1f, 0.1f, 0.f, 0.f);
      drawBillboard(c, a.pos - fwdFromYaw(a.yaw) * 0.6f, 1.8f, C(255, 160, 40), Mode::Add, 0.9f);
      break; }
    case ActorKind::Toilet: {
      M q{c.g, Xf::T(a.pos) * Xf::RY(a.yaw), 0, Mode::Toon};
      q.box(0, 0.4f, 0, 0.8f, 0.8f, 1.0f, C(250, 250, 252)); q.box(0, 1.0f, -0.4f, 0.8f, 0.9f, 0.3f, C(245, 245, 250)); q.cyl(0, 0.85f, 0.1f, 0.7f, 0.12f, 0.7f, C(255, 255, 255));
      q.eyes(0, 1.3f, -0.2f, 0.12f, 0.14f, 0.f, 0.f);
      break; }
    case ActorKind::Wind: break;
    case ActorKind::Bolt: {   // jagged forked bolt: a bright core, a blue halo, a flare where it lands
      float fade = sat(a.life / 0.4f);
      float flick = 0.6f + 0.4f * std::sin(t * 90.f);
      V3 prev = a.pos;
      for (int i = 1; i <= 16; i++) {
        float f = i / 16.f;
        V3 p = Vector3Lerp(a.pos, a.pos + V3{0, 42, 0}, f) + V3{std::sin(i * 5.3f + a.pos.x) * 1.5f * f + std::sin(i * 11.f + t * 30.f) * 0.5f, 0, std::cos(i * 3.7f + a.pos.z) * 1.5f * f};
        for (int k = 0; k < 4; k++) {
          V3 q = Vector3Lerp(prev, p, k / 4.f);
          drawBillboard(c, q, 2.6f * fade, C(120, 160, 255), Mode::Add, 0.55f * flick);
          drawBillboard(c, q, 0.9f * fade + 0.2f, C(255, 255, 255), Mode::Add, 1.f);
        }
        prev = p;
      }
      drawBillboard(c, a.pos + V3{0, 0.6f, 0}, 6.f * fade, C(200, 220, 255), Mode::Add, 0.9f);
      break; }
  }
}

// ====================================================================== static terrain
static uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static float rnd01(uint32_t a, uint32_t b = 0, uint32_t c = 0) { return (hash32(a * 73856093u ^ hash32(b * 19349663u ^ hash32(c + 83492791u))) & 0xffffff) / 16777216.f; }

void buildStatic(Gfx& g, const World& w, const Mood& m, StaticGeo& out) {
  const Route& r = w.route;
  // vertex colour = albedo, alpha = surface code (see GC_* in gfx.hpp), uv = (lateral, along-route)
  auto vtx = [](Mb& b, V3 p, V3 n, Color c, unsigned char code, float u, float v) {
    int i = b.vert(p, n, V3{0, 1, 0}, u, v);
    b.c[i * 4] = c.r; b.c[i * 4 + 1] = c.g; b.c[i * 4 + 2] = c.b; b.c[i * 4 + 3] = code;
    return i;
  };
  // tame the saturated sim colours: grass leans olive, asphalt is warm grey; the shader adds the variation
  Color lawn = mixcol(m.ground, C(96, 140, 58), 0.45f);
  if (m.night) lawn = mixcol(m.ground, C(40, 78, 60), 0.3f);
  lawn = mulc(lawn, 0.9f);
  Color asph = mixcol(m.road, C(88, 88, 96), 0.4f);
  Color kerbc = C(170, 168, 164), walk = C(178, 172, 162);
  if (m.night) { kerbc = C(140, 140, 150); walk = C(140, 138, 148); }
  struct Band { float a, b; Color c; float y; unsigned char code; };
  // each place has its own ground beyond the pavement: lawns, sand and sea, fields, snow, a paved market square
  const Place pl = w.place;
  Color sand = C(232, 208, 160), sea = C(40, 140, 175), snow = C(238, 242, 250), field = C(128, 92, 58), plaza = mixcol(walk, C(150, 120, 105), 0.35f);
  if (pl == Place::Snow) { lawn = snow; kerbc = C(160, 165, 178); walk = C(190, 192, 204); }
  const unsigned char walkCode = pl == Place::Farm ? GC_GRASS : GC_PAVE;   // a country lane: grass verges, no pavement
  if (pl == Place::Farm) { walk = mixcol(lawn, C(150, 120, 80), 0.35f); kerbc = C(150, 140, 120); }
  std::vector<Band> bands = {{-4.6f, 4.6f, asph, 0.0f, GC_ASPHALT}, {4.6f, 5.1f, kerbc, 0.14f, GC_KERB}, {5.1f, 7.2f, walk, 0.1f, walkCode},
                             {-5.1f, -4.6f, kerbc, 0.14f, GC_KERB}, {-7.2f, -5.1f, walk, 0.1f, walkCode}};
  for (int sd = -1; sd <= 1; sd += 2) {
    auto add = [&](float a, float b, Color c, unsigned char code) { if (sd > 0) bands.push_back({a, b, c, 0.f, code}); else bands.push_back({-b, -a, c, 0.f, code}); };
    if (pl == Place::Beach && sd == w.seaSide) { add(7.2f, w.seaLat, sand, GC_SAND); add(w.seaLat, w.seaLat + 260.f, sea, GC_WATER); }
    else if (pl == Place::Farm) { add(7.2f, 23.f, lawn, GC_GRASS); add(23.f, 120.f, field, GC_FIELD); }
    else if (pl == Place::Snow) add(7.2f, 60.f, snow, GC_SNOW);
    else if (pl == Place::City) { add(7.2f, 60.f, plaza, GC_PAVE); }
    else add(7.2f, 60.f, lawn, GC_GRASS);
  }
  int n = (int)r.pts.size();
  int chunk = 40;
  std::vector<int>& groundMeshes = out.ground;
  std::vector<int>& markMeshes = out.marks;
  groundMeshes.clear(); markMeshes.clear(); out.centers.clear(); out.radii.clear();
  for (int s0 = 0; s0 < n - 1; s0 += chunk) {
    int s1 = std::min(n - 1, s0 + chunk);
    Mb b;
    for (int bi = 0; bi < (int)bands.size(); bi++) {
      const Band& bd = bands[bi];
      for (int i = s0; i < s1; i++) {
        const PathPt& A = r.pts[i]; const PathPt& B = r.pts[i + 1];
        V3 ra = rightOf(A.yaw), rb = rightOf(B.yaw);
        float la = bd.a, lb = bd.b;
        float ya = bd.y, yb = bd.y;
        if (bd.code == GC_GRASS) {   // lawns rise a touch away from the road, no hard edge
          ya += std::fabs(la) < 8.f ? 0.f : 0.f;
        }
        V3 p0 = A.p + ra * la + V3{0, ya, 0}, p1 = A.p + ra * lb + V3{0, yb, 0}, p2 = B.p + rb * lb + V3{0, yb, 0}, p3 = B.p + rb * la + V3{0, ya, 0};
        int a0 = vtx(b, p0, {0, 1, 0}, bd.c, bd.code, la, A.s), a1 = vtx(b, p1, {0, 1, 0}, bd.c, bd.code, lb, A.s), a2 = vtx(b, p2, {0, 1, 0}, bd.c, bd.code, lb, B.s), a3 = vtx(b, p3, {0, 1, 0}, bd.c, bd.code, la, B.s);
        b.tri(a0, a1, a2); b.tri(a0, a2, a3);
        if (bd.code == GC_KERB) {   // vertical kerb face toward the road, and the drop on the pavement side
          bool right = bd.a > 0;
          float xs = right ? bd.a : bd.b;
          V3 nrm = right ? V3{-ra.x, 0, -ra.z} : V3{ra.x, 0, ra.z};
          V3 q0 = A.p + ra * xs, q1 = B.p + rb * xs;
          int k0 = vtx(b, q0, nrm, mulc(kerbc, 0.86f), GC_KERB, xs, A.s), k1 = vtx(b, q1, nrm, mulc(kerbc, 0.86f), GC_KERB, xs, B.s);
          int k2 = vtx(b, q1 + V3{0, bd.y, 0}, nrm, mulc(kerbc, 0.86f), GC_KERB, xs, B.s), k3 = vtx(b, q0 + V3{0, bd.y, 0}, nrm, mulc(kerbc, 0.86f), GC_KERB, xs, A.s);
          if (right) { b.tri(k0, k2, k1); b.tri(k0, k3, k2); } else { b.tri(k0, k1, k2); b.tri(k0, k2, k3); }
        }
      }
    }
    groundMeshes.push_back(g.addMesh(b.upload()));
    out.centers.push_back(r.pts[(s0 + s1) / 2].p); out.radii.push_back(chunk * r.step * 0.5f + 70.f);
    // road paint: dashed centre line, solid edge lines, and a worn pedestrian crossing at each stop
    Mb mkb;
    auto strip = [&](const PathPt& A, const PathPt& B, float l0, float l1, Color c) {
      V3 ra = rightOf(A.yaw), rb = rightOf(B.yaw);
      V3 p0 = A.p + ra * l0 + V3{0, 0.022f, 0}, p1 = A.p + ra * l1 + V3{0, 0.022f, 0}, p2 = B.p + rb * l1 + V3{0, 0.022f, 0}, p3 = B.p + rb * l0 + V3{0, 0.022f, 0};
      int a0 = vtx(mkb, p0, {0, 1, 0}, c, GC_PAINT, l0, A.s), a1 = vtx(mkb, p1, {0, 1, 0}, c, GC_PAINT, l1, A.s), a2 = vtx(mkb, p2, {0, 1, 0}, c, GC_PAINT, l1, B.s), a3 = vtx(mkb, p3, {0, 1, 0}, c, GC_PAINT, l0, B.s);
      mkb.tri(a0, a1, a2); mkb.tri(a0, a2, a3);
    };
    Color yc{240, 205, 70, 255}, wc{232, 232, 226, 255};
    for (int i = s0; i < s1; i++) {
      const PathPt& A = r.pts[i]; const PathPt& B = r.pts[i + 1];
      if (i % 3 != 0) { /* gap */ } else strip(A, B, -0.12f, 0.12f, yc);
      strip(A, B, 4.0f, 4.12f, wc); strip(A, B, -4.12f, -4.0f, wc);
    }
    for (const Stop& st : w.stops) {   // zebra crossing a few metres before each stop
      if (pl == Place::Farm) break;   // (not on a farm lane)
      int si = (int)(std::max(0.f, st.s - 9.f) / r.step);
      if (si < s0 || si >= s1) continue;
      for (int k = 0; k < 9; k++) {
        float l0 = -4.0f + k * 0.95f;
        const PathPt& A = r.pts[si]; const PathPt& B = r.pts[std::min(si + 1, n - 1)];
        strip(A, B, l0, l0 + 0.5f, wc);
      }
    }
    if (mkb.count() > 0) markMeshes.push_back(g.addMesh(mkb.upload()));
  }
  // far ground
  Mb fg;
  V3 mn{1e9f, 0, 1e9f}, mx{-1e9f, 0, -1e9f};
  for (const PathPt& p : r.pts) { mn.x = std::min(mn.x, p.p.x); mn.z = std::min(mn.z, p.p.z); mx.x = std::max(mx.x, p.p.x); mx.z = std::max(mx.z, p.p.z); }
  float pad = 700.f;
  Color fc = mulc(lawn, 0.82f); unsigned char fcode = GC_PLAIN;
  float fy = -0.06f;
  if (pl == Place::Beach) { fc = sea; fcode = GC_WATER; fy = -0.08f; }      // the open sea beyond the beach (the land side has its own wide bands)
  else if (pl == Place::Snow) fc = mulc(snow, 0.92f);
  else if (pl == Place::Farm) fc = mixcol(field, lawn, 0.5f);
  else if (pl == Place::City) fc = mulc(plaza, 0.8f);
  int a0 = vtx(fg, {mn.x - pad, fy, mn.z - pad}, {0, 1, 0}, fc, fcode, 0, 0), a1 = vtx(fg, {mx.x + pad, fy, mn.z - pad}, {0, 1, 0}, fc, fcode, 0, 0), a2 = vtx(fg, {mx.x + pad, fy, mx.z + pad}, {0, 1, 0}, fc, fcode, 0, 0), a3 = vtx(fg, {mn.x - pad, fy, mx.z + pad}, {0, 1, 0}, fc, fcode, 0, 0);
  fg.tri(a0, a2, a1); fg.tri(a0, a3, a2);
  groundMeshes.push_back(g.addMesh(fg.upload()));
  // ---- backdrop: three layered rings of rolling hills + a skyline, baked with atmospheric haze ----
  out.hills.clear();
  Color haze = m.skyHorizon;
  if (m.night) haze = mixcol(m.skyHorizon, m.fog, 0.4f);
  Color hillBase = m.night ? C(28, 42, 62) : (m.autumn ? C(150, 110, 70) : C(92, 140, 120));
  float radii[3] = {820.f, 640.f, 470.f}, heights[3] = {110.f, 80.f, 48.f};
  if (pl == Place::Snow) { hillBase = C(150, 160, 195); heights[0] = 330.f; heights[1] = 230.f; heights[2] = 120.f; }   // mountains
  if (pl == Place::City) { heights[0] = 40.f; heights[1] = 25.f; heights[2] = 12.f; }
  // beach: no hills over the sea (the side of the route's mean heading the sea is on)
  V3 seaDir{0, 0, 0};
  if (pl == Place::Beach && w.seaSide != 0) { float my = 0; for (const PathPt& p : r.pts) my += p.yaw; my /= (float)r.pts.size(); seaDir = rightOf(my) * (float)w.seaSide; }
  for (int k = 0; k < 3; k++) {
    Mb hb;
    int N = 120;
    float t = k / 2.f;   // 0 = farthest
    Color col = mixcol(mixcol(hillBase, haze, 0.62f - 0.5f * t), mulc(hillBase, 0.75f), t * 0.35f);
    Color top = mixcol(col, C(255, 255, 255), m.night ? 0.02f : (pl == Place::Snow ? 0.75f : 0.08f));
    for (int i = 0; i <= N; i++) {
      float a = (float)i / N * TAU_F;
      float ph = k * 1.7f;
      float hgt = heights[k] * (0.35f + 0.65f * (0.5f + 0.5f * std::sin(a * 3.f + ph) * std::cos(a * 5.f + ph * 2.f) * 0.8f + 0.25f * std::sin(a * 11.f + ph)));
      float rr = radii[k];
      if (pl == Place::Snow) hgt *= 0.6f + 0.7f * std::fabs(std::sin(a * 7.f + ph * 3.f));                 // jagged peaks
      if (seaDir.x != 0 || seaDir.z != 0) hgt = lerpf(hgt, -40.f, smooth(clampf((std::cos(a) * seaDir.x + std::sin(a) * seaDir.z + 0.15f) * 3.f, 0.f, 1.f)));
      V3 pb{std::cos(a) * rr, -30.f, std::sin(a) * rr}, pt{std::cos(a) * rr * 0.97f, hgt, std::sin(a) * rr * 0.97f};
      vtx(hb, pb, {0, 1, 0}, col, 255, 0, 0); vtx(hb, pt, {0, 1, 0}, top, 255, 0, 0);
    }
    for (int i = 0; i < N; i++) { int v = i * 2; hb.tri(v, v + 1, v + 3); hb.tri(v, v + 3, v + 2); hb.tri(v, v + 3, v + 1); hb.tri(v, v + 2, v + 3); }
    out.hills.push_back(g.addMesh(hb.upload()));
  }
  // distant town skyline: little boxes with lit windows at night
  {
    Mb sb;
    int N = 70;
    Color bc = mixcol(m.night ? C(30, 36, 60) : C(150, 165, 190), haze, m.night ? 0.25f : 0.45f);
    for (int i = 0; i < N; i++) {
      float a = (i + rnd01(i, 3)) / N * TAU_F;
      float rr = (pl == Place::City ? 260.f : 560.f) + rnd01(i, 4) * 40.f;
      float bw = 14.f + rnd01(i, 5) * 20.f, bh = (18.f + rnd01(i, 6) * 46.f * (rnd01(i, 9) > 0.8f ? 2.2f : 1.f)) * (pl == Place::City ? 2.2f : 1.f);
      if ((seaDir.x != 0 || seaDir.z != 0) && std::cos(a) * seaDir.x + std::sin(a) * seaDir.z > -0.2f) continue;
      if (pl == Place::Snow || pl == Place::Farm) { if (rnd01(i, 12) > 0.25f) continue; bh *= 0.4f; }
      V3 c{std::cos(a) * rr, bh * 0.5f - 10.f, std::sin(a) * rr};
      V3 ax{-std::sin(a), 0, std::cos(a)}, az{std::cos(a), 0, std::sin(a)};
      auto face = [&](V3 p0, V3 p1, V3 p2, V3 p3, V3 nn, Color cc) {
        int q0 = vtx(sb, p0, nn, cc, 255, 0, 0), q1 = vtx(sb, p1, nn, cc, 255, 0, 0), q2 = vtx(sb, p2, nn, cc, 255, 0, 0), q3 = vtx(sb, p3, nn, cc, 255, 0, 0);
        sb.tri(q0, q1, q2); sb.tri(q0, q2, q3); sb.tri(q0, q2, q1); sb.tri(q0, q3, q2);
      };
      V3 o = ax * (bw * 0.5f), d = az * (bw * 0.5f), up{0, bh * 0.5f, 0};
      Color cc = mulc(bc, 0.9f + 0.2f * rnd01(i, 7));
      face(c - o - d - up, c + o - d - up, c + o - d + up, c - o - d + up, {0, 0, 0}, cc);
      face(c - o + d - up, c + o + d - up, c + o + d + up, c - o + d + up, {0, 0, 0}, cc);
      face(c - o - d - up, c - o + d - up, c - o + d + up, c - o - d + up, {0, 0, 0}, mulc(cc, 0.9f));
      face(c + o - d - up, c + o + d - up, c + o + d + up, c + o - d + up, {0, 0, 0}, mulc(cc, 0.9f));
      face(c - o - d + up, c + o - d + up, c + o + d + up, c - o + d + up, {0, 0, 0}, mulc(cc, 1.1f));
      if (m.night) for (int wy = 0; wy < 6; wy++) for (int wx = 0; wx < 4; wx++) if (rnd01(i, wy * 7 + wx, 11) > 0.55f) {
        V3 wp = c - up + V3{0, 4.f + wy * (bh - 6.f) / 6.f, 0} + ax * ((wx - 1.5f) * bw / 5.f) - az * (bw * 0.5f + 0.2f);
        V3 wo = ax * 1.0f, wu{0, 1.2f, 0};
        Color wc2 = rnd01(i, wy, wx) > 0.5f ? C(255, 220, 130) : C(255, 190, 100);
        int q0 = vtx(sb, wp - wo - wu, {0, 0, 0}, wc2, 255, 0, 0), q1 = vtx(sb, wp + wo - wu, {0, 0, 0}, wc2, 255, 0, 0), q2 = vtx(sb, wp + wo + wu, {0, 0, 0}, wc2, 255, 0, 0), q3 = vtx(sb, wp - wo + wu, {0, 0, 0}, wc2, 255, 0, 0);
        sb.tri(q0, q1, q2); sb.tri(q0, q2, q3); sb.tri(q0, q2, q1); sb.tri(q0, q3, q2);
      }
      if (sb.count() > 60000) break;
    }
    out.hills.insert(out.hills.begin() + 1, g.addMesh(sb.upload()));   // skyline sits between the far and middle hills
  }
  out.built = true;
}

void drawGround(DrawCtx& c, const StaticGeo& s, const Mood& m) {
  (void)m;
  size_t chunks = s.centers.size();
  for (size_t i = 0; i < s.ground.size(); i++) {
    bool far = i >= chunks;
    if (!far && distXZ(s.centers[i], c.cam) > s.radii[i] + 160.f) continue;
    c.g.add(s.ground[i], Xf::id(), C(255, 255, 255), Mode::VColor);
  }
  for (size_t i = 0; i < s.marks.size(); i++) {
    if (i < chunks && distXZ(s.centers[i], c.cam) > s.radii[i] + 160.f) continue;
    c.g.add(s.marks[i], Xf::id(), C(255, 255, 255), Mode::VColor);
  }
}

// grass tufts, flowers and fallen leaves scattered on the lawns near the camera. Deterministic (hash of the cell),
// so nothing flickers, and cheap: instanced, wind-swayed in the vertex shader.
void drawLawnDetail(DrawCtx& c, const World& w, const Mood& m, int maxTufts) {
  const Route& r = w.route;
  if (maxTufts <= 0 || r.pts.empty() || w.place == Place::Snow || w.place == Place::City) return;   // no lawns in the snow or on the market square
  float s0 = r.project(c.cam);
  int i0 = std::max(0, (int)((s0 - 34.f) / r.step)), i1 = std::min((int)r.pts.size() - 2, (int)((s0 + 46.f) / r.step));
  int per = std::max(1, maxTufts / std::max(1, (i1 - i0 + 1) * 2));
  Color g0 = m.night ? C(46, 96, 70) : (m.autumn ? C(170, 160, 64) : C(104, 168, 66));
  int placed = 0;
  for (int i = i0; i <= i1; i++) {
    const PathPt& A = r.pts[i];
    for (int side = -1; side <= 1; side += 2) for (int k = 0; k < per; k++) {
      if (side == w.seaSide) continue;                  // sand, not lawn
      float u = rnd01(i, k, side + 5), v = rnd01(i, k + 77, side + 9), q = rnd01(i, k + 13, 3);
      float lat = 7.5f + u * u * 18.f;
      V3 p = A.p + rightOf(A.yaw) * (side * lat) + fwdFromYaw(A.yaw) * (v * r.step);
      p.y = 0.f;
      if (distXZ(p, c.cam) > 38.f) continue;
      if (w.pointInObstacle(p, 0.4f)) continue;
      bool floorThere = false;                          // no grass through the floor of a house that was carried away
      for (const Lot& L : w.lots) if (L.gone == 2 && distXZ(L.center, p) < 12.f) { const V3 q2 = toLocal(p, L.center, L.yaw); floorThere |= std::fabs(q2.x) < L.hw + 0.3f && std::fabs(q2.z) < L.hd + 0.3f; }
      if (floorThere) continue;
      float sc = 0.55f + q * 0.85f;
      Color col = mixcol(g0, q > 0.5f ? C(150, 190, 70) : C(70, 130, 60), 0.3f + 0.4f * rnd01(i, k, 21));
      c.g.add(P_TUFT, Xf::T(p) * Xf::RY(rnd01(i, k, 4) * 6.28f) * Xf::S(sc * 0.95f, sc * 0.8f, sc * 0.95f), col, Mode::Foliage, 0.f);
      if (++placed >= maxTufts) return;
    }
  }
}

}  // namespace cc
