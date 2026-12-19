// The garbage truck: bevelled chunky shapes, a proper cab (windscreen, doors, interior), huge googly eyes,
// a grille mouth, treaded tyres on rimmed hubs, a toothy hopper with hydraulics, lights, mud flaps, rust,
// stickers and an exhaust. All four body styles share this builder and differ in a few proportions.
#include "render/uproot_props.hpp"
#include "render/models.hpp"
#include "render/phone_fx.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

void drawTruck(DrawCtx& c, const Game& game, const Truck& t) {
  Gfx& g = c.g;
  const TruckStyle& st = t.style;
  Color paint = kPaints[st.paint % PAINT_COUNT].c, paint2 = kPaints[st.paint2 % PAINT_COUNT].c;
  float green = t.fx[(int)TFx::Green] > 0 ? sat(t.fx[(int)TFx::Green] / 2.f) : 0.f;
  float frost = t.fx[(int)TFx::Frost] > 0 ? sat(t.fx[(int)TFx::Frost] / 2.f) : 0.f;
  paint = mixcol(paint, C(110, 210, 70), green * 0.75f); paint2 = mixcol(paint2, C(120, 190, 70), green * 0.6f);
  paint = mixcol(paint, C(190, 235, 255), frost * 0.6f); paint2 = mixcol(paint2, C(210, 240, 255), frost * 0.6f);
  float soot = sat(t.fire * 0.5f);
  if (t.exploded) soot = 1.f;
  if (t.fx[(int)TFx::Blush] > 0) paint = mixcol(paint, C(255, 150, 190), 0.4f);
  paint = mixcol(paint, C(38, 32, 32), soot * 0.62f); paint2 = mixcol(paint2, C(38, 32, 32), soot * 0.62f);
  float bounce = t.bounce + (t.fx[(int)TFx::Squeak] > 0 ? std::sin(c.time * 20.f) * 0.03f : 0.f);
  float rumble = t.rumble > 0.5f ? std::sin(c.time * 50.f) * 0.025f * (t.rumble - 0.5f) * 2.f : 0.f;
  float shiver = t.panic ? std::sin(c.time * 60.f) * 0.04f : 0.f;
  float sq = t.squash;
  Xf root = Xf::T(t.pos.x, t.pos.y + bounce * 0.2f + rumble + truckLift(game, c.time), t.pos.z) * Xf::RY(t.yaw) * Xf::RZ(t.tilt + shiver - t.steer * std::fabs(t.speed) * 0.0035f) * Xf::RX(-t.chew * 0.01f + t.pitchVis) * Xf::S((1.f - sq * 0.3f) * (1.f + 0.004f * std::sin(c.time * 2.4f)), (1.f + sq) * (1.f + 0.009f * std::sin(c.time * 2.4f + 0.6f) + t.chew * 0.02f * std::sin(c.time * 14.f)), (1.f - sq * 0.3f));
  float fl = std::max(t.whackFlash, t.panic ? (std::sin(c.time * 12.f) > 0 ? 0.3f : 0.f) : 0.f);
  M m{g, root, fl, Mode::Toon};
  int body = st.body;
  float tum = 1.f + t.tummy * 0.06f + t.bulge * 0.12f;
  bool night = c.night;
  Color chrome = C(205, 210, 220), dark = C(38, 40, 50), rubber = C(32, 32, 38), yellow = C(244, 196, 40), glass = C(150, 205, 235);
  // soft contact shadow under the whole truck (the shadow map does the real work)
  g.add(P_DISC, Xf::T(t.pos.x, 0.03f, t.pos.z) * Xf::RY(t.yaw) * Xf::S(3.9f, 1, 9.0f), C(0, 0, 0), Mode::Shadow, 0.55f);

  // ---- chassis ---------------------------------------------------------------------------------------------
  m.rboxm(MAT_METAL, 0, 0.58f, 0.2f, 2.3f, 0.4f, 7.0f, 0.1f, C(52, 54, 66));
  m.rbox(-0.75f, 0.52f, -1.5f, 0.5f, 0.45f, 1.3f, 0.12f, C(70, 72, 84));     // fuel tank
  m.cyl(0.0f, 0.5f, 0.6f, 0.16f, 3.6f, 0.16f, C(60, 60, 70), PI_F * 0.5f, 0);  // drive shaft
  // ---- container (the tummy) ---------------------------------------------------------------------------------
  float ch = body == 2 ? 2.4f : 2.1f;
  float by0 = 0.9f;
  if (body == 3) {   // ice-cream-van style: white box, big window band, awning stripe, pastel roof pods
    m.rboxm(MAT_GLOSS, 0, by0 + 0.85f, -1.2f, 2.55f * tum, 1.7f * tum, 4.8f * tum, 0.35f, C(250, 250, 252));
    m.rboxm(MAT_GLOSS, 0, by0 + 1.78f, -1.2f, 2.35f * tum, 0.34f, 4.6f * tum, 0.16f, paint2);
    for (int s = -1; s <= 1; s += 2) {
      g.add(g.rbox(0.05f, 0.1f, 0.1f), root * Xf::T(s * 1.3f * tum, by0 + 1.15f, -1.2f) * Xf::S(0.06f, 0.66f, 3.9f), glass, Mode::Glass, 0.42f);
      for (int i = 0; i < 9; i++) m.rbox(s * 1.3f * tum, by0 + 0.35f + (i % 2) * 0.02f, -3.1f + i * 0.5f, 0.08f, 0.38f, 0.3f, 0.04f, i % 2 ? C(255, 120, 170) : C(255, 255, 255));
    }
    for (int i = 0; i < 3; i++) m.sph(0, by0 + 2.0f + 0.1f, -2.6f + i * 1.4f, 0.8f, 0.5f, 0.9f, i % 2 ? C(255, 150, 190) : C(130, 225, 255));
    for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) m.cyl(sx * 1.05f, 0.95f, -1.2f + sz * 1.8f, 0.2f, 0.34f, 0.2f, C(225, 195, 80));
  } else {
    // main box, a rounded roof drum, side ribs
    m.rboxm(MAT_GLOSS, 0, by0 + ch * 0.5f, -1.3f, 2.55f * tum, ch * tum, 4.8f * tum, 0.34f, paint2);
    g.add(P_CYL, root * Xf::T(0, by0 + ch - 0.05f, -1.3f) * Xf::RX(PI_F * 0.5f) * Xf::S(2.1f, 4.78f * tum, 1.15f), mulc(paint2, 1.06f), Mode::Toon, exOf(fl, MAT_GLOSS));
    float y0 = by0 + ch * 0.5f;
    for (int s = -1; s <= 1; s += 2) {
      float sx = s * 1.285f * tum;
      // reinforcing ribs and the dark skirt
      for (int i = 0; i < 5; i++) m.rbox(sx + s * 0.02f, y0, -3.2f + i * 0.95f, 0.07f, ch * 0.86f, 0.12f, 0.03f, mulc(paint2, 0.78f));
      m.rbox(sx + s * 0.01f, by0 + 0.18f, -1.3f, 0.09f, 0.3f, 4.6f * tum, 0.05f, mulc(paint2, 0.55f));
      // grime + rust blotches (flattened ellipsoids hugging the panel)
      Xf rb = Xf::T(sx + s * 0.03f, 0.0f, 0.0f);
      g.add(P_SPHERE, root * rb * Xf::T(0, by0 + 0.35f, -3.1f) * Xf::S(0.05f, 0.5f, 0.9f), C(150, 80, 40), Mode::Toon, exOf(fl, MAT_RUST));
      g.add(P_SPHERE, root * rb * Xf::T(0, by0 + 0.3f, 0.5f) * Xf::S(0.05f, 0.4f, 0.7f), C(150, 80, 40), Mode::Toon, exOf(fl, MAT_RUST));
      g.add(P_SPHERE, root * rb * Xf::T(0, by0 + ch - 0.3f, -2.2f) * Xf::S(0.04f, 0.3f, 0.6f), C(140, 90, 55), Mode::Toon, exOf(fl, MAT_RUST));
      switch (st.stripe) {
        case 1: m.rbox(sx + s * 0.03f, y0 + 0.2f, -1.3f, 0.06f, 0.34f, 4.7f, 0.03f, paint); m.rbox(sx + s * 0.03f, y0 - 0.22f, -1.3f, 0.06f, 0.12f, 4.7f, 0.03f, C(250, 250, 250)); break;
        case 2: for (int i = 0; i < 5; i++) for (int j = 0; j < 2; j++) m.sph(sx + s * 0.03f, y0 - 0.5f + j * 0.7f, -3.0f + i * 0.9f + j * 0.45f, 0.06f, 0.42f, 0.42f, paint); break;
        case 3: for (int i = 0; i < 8; i++) m.rbox(sx + s * 0.03f, y0 + (i % 2 ? 0.28f : -0.28f), -3.3f + i * 0.6f, 0.06f, 0.14f, 0.78f, 0.03f, paint, 0, i % 2 ? 0.8f : -0.8f); break;
        case 4: for (int i = 0; i < 6; i++) m.cone(sx + s * 0.03f, y0 - 0.5f + (i % 2) * 0.1f, -3.4f + i * 0.8f, 0.14f, 0.5f + 0.2f * (i % 3), 0.5f, i % 2 ? C(255, 210, 40) : C(255, 120, 30), 0, -PI_F * 0.5f * s); break;
        default: break;
      }
      // company sticker: a cream oval with a tiny grinning bin
      Xf sticker = root * Xf::T(sx + s * 0.04f, by0 + ch * 0.5f + 0.55f, -0.6f) * Xf::RY(s * PI_F * 0.5f);
      g.add(P_DISC, sticker * Xf::RX(PI_F * 0.5f) * Xf::S(1.5f, 1, 0.9f), C(255, 246, 205), Mode::Lit);
      g.add(P_DISC, sticker * Xf::T(0, 0, 0.012f) * Xf::RX(PI_F * 0.5f) * Xf::S(1.3f, 1, 0.7f), C(70, 150, 90), Mode::Lit);
      g.add(g.rbox(0.1f, 0.1f, 0.1f), sticker * Xf::T(0, -0.1f, 0.03f) * Xf::S(0.34f, 0.4f, 0.05f), C(250, 250, 250), Mode::Toon);
      g.add(P_SPHERE, sticker * Xf::T(-0.07f, -0.02f, 0.06f) * Xf::S(0.07f), C(20, 20, 25), Mode::Toon);
      g.add(P_SPHERE, sticker * Xf::T(0.07f, -0.02f, 0.06f) * Xf::S(0.07f), C(20, 20, 25), Mode::Toon);
      g.add(P_BOX, sticker * Xf::T(0, -0.16f, 0.06f) * Xf::S(0.2f, 0.035f, 0.02f), C(20, 20, 25), Mode::Toon);
    }
    // back panel, chevron warning stripes and a bumper sticker
    m.rbox(0, by0 + ch * 0.5f, -3.76f * tum, 2.3f, ch * 0.92f, 0.12f, 0.05f, mulc(paint2, 0.8f));
    for (int i = 0; i < 9; i++) m.rbox(-1.0f + i * 0.25f, by0 + 0.18f, -3.84f * tum, 0.14f, 0.3f, 0.05f, 0.02f, i % 2 ? C(30, 30, 35) : yellow, 0, 0, 0.6f);
    m.rbox(-0.6f, 1.55f, -3.86f * tum, 1.0f, 0.3f, 0.04f, 0.03f, C(255, 245, 190));
  }
  // ---- rear hopper (the mouth) -------------------------------------------------------------------------------
  float open = std::max(sat(t.mouth), game.up.gape * 1.8f);
  stretchHopper(g, root, game.up.gape);   // something huge is coming
  float lid = sat(t.chew) * 0.4f;
  m.rboxm(MAT_METAL, 0, 0.93f, -4.1f, 2.35f, 0.28f, 1.05f, 0.1f, yellow);                                  // loading lip
  m.rbox(0, 1.35f, -3.78f, 2.0f, 0.85f, 0.18f, 0.06f, C(28, 24, 30));                                       // dark throat
  for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_METAL, s * 1.07f, 1.62f, -4.02f, 0.2f, 1.35f, 0.95f, 0.07f, yellow);   // side cheeks
  m.rbox(0, 1.18f, -4.32f, 2.2f, 0.45f, 0.1f, 0.05f, yellow, 0, open * 0.2f);                                // tailgate
  Xf hinge = root * Xf::T(0, 2.4f, -3.55f) * Xf::RX(-0.9f + lid - open * 0.5f);                              // lid pivots about the roof edge
  g.add(g.rbox(0.05f, 0.4f, 0.1f), hinge * Xf::T(0, 0, -0.5f) * Xf::S(2.2f, 0.14f, 1.1f), yellow, Mode::Toon, exOf(fl, MAT_METAL));
  for (int i = 0; i < 6; i++) { float tx = -0.95f + i * 0.38f; g.add(P_CONE, root * Xf::T(tx, 1.08f, -4.38f - open * 0.05f) * Xf::RX(PI_F) * Xf::S(0.2f, 0.34f, 0.2f), C(250, 250, 238), Mode::Toon, fl); }   // lower teeth
  for (int i = 0; i < 6; i++) { float tx = -0.95f + i * 0.38f; g.add(P_CONE, hinge * Xf::T(tx, -0.02f, -1.03f) * Xf::S(0.2f, 0.3f, 0.2f) * Xf::RX(0.0f), C(250, 250, 238), Mode::Toon, fl); }   // upper teeth
  // hydraulic rams: body, chrome rod, clevis pins
  for (int s = -1; s <= 1; s += 2) {
    V3 root2 = root.apply(V3{s * 1.2f, 1.2f, -3.35f});
    V3 tip = hinge.apply(V3{s * 1.0f, 0.0f, -0.25f});
    V3 midw{lerpf(root2.x, tip.x, 0.5f), lerpf(root2.y, tip.y, 0.5f), lerpf(root2.z, tip.z, 0.5f)};
    g.add(P_CYL, between(root2, midw, 0.2f), C(70, 74, 88), Mode::Toon, exOf(fl, MAT_METAL));
    g.add(P_CYL, between(midw, tip, 0.1f), chrome, Mode::Toon, exOf(fl, MAT_METAL));
    g.add(P_SPHERE, Xf::T(root2) * Xf::S(0.2f), C(60, 60, 70), Mode::Toon);
    g.add(P_SPHERE, Xf::T(tip) * Xf::S(0.16f), C(60, 60, 70), Mode::Toon);
  }
  if (t.armT > 0) m.rbox(0, 1.1f + t.armT * 0.5f, -4.55f, 2.2f, 0.12f, 0.3f, 0.05f, C(240, 120, 40));
  g.pre.on = false;
  // tail lights and plate
  for (int s = -1; s <= 1; s += 2) {
    m.rbox(s * 0.95f, 1.0f, -4.5f, 0.42f, 0.34f, 0.12f, 0.06f, C(40, 36, 40));
    m.rboxm(MAT_EMIT, s * 0.95f, 1.0f, -4.58f, 0.3f, 0.22f, 0.07f, 0.05f, night ? C(255, 55, 40) : C(235, 50, 45));
    m.rbox(s * 0.95f, 0.78f, -4.52f, 0.28f, 0.1f, 0.08f, 0.04f, C(240, 240, 235));
  }
  m.rbox(0, 0.72f, -4.52f, 0.7f, 0.26f, 0.05f, 0.04f, C(245, 240, 200));
  // mud flaps behind the rear axles
  for (int s = -1; s <= 1; s += 2) {
    m.rbox(s * 1.28f, 0.72f, -3.35f, 0.08f, 0.8f, 0.7f, 0.04f, rubber);
    m.rbox(s * 1.28f, 0.9f, -3.35f, 0.1f, 0.18f, 0.3f, 0.04f, C(235, 190, 40));
    m.rbox(s * 1.3f, 0.76f, 1.5f, 0.07f, 0.7f, 0.5f, 0.04f, rubber);
  }
  // ---- cab ---------------------------------------------------------------------------------------------------
  float cabH = body == 2 ? 2.75f : 2.2f;
  float rf = 1.0f + cabH;                 // roof height
  float cabR = body == 1 ? 0.55f : 0.2f;  // bubble cab for style 1
  Color cabc = paint;
  // doors / lower cab
  m.rboxm(MAT_GLOSS, 0, 1.12f, 2.45f, 2.5f, 0.95f, 2.3f, cabR * 0.7f, cabc);
  if (body == 1) { m.rboxm(MAT_GLOSS, 0, 1.18f, 3.65f, 2.45f, 1.05f, 1.2f, 0.5f, cabc); }
  else m.rboxm(MAT_GLOSS, 0, 1.0f, 3.7f, 2.42f, 0.85f, 0.95f, 0.28f, mulc(cabc, 0.96f));   // nose / hood
  for (int s = -1; s <= 1; s += 2) {
    float sx = s * 1.26f;
    m.rbox(sx, 1.1f, 2.3f, 0.06f, 0.78f, 1.35f, 0.05f, mulc(cabc, 0.88f));             // door panel
    m.rbox(sx + s * 0.04f, 1.24f, 1.7f, 0.1f, 0.06f, 0.35f, 0.03f, chrome);             // handle
    m.rbox(sx + s * 0.05f, 0.7f, 2.4f, 0.06f, 0.1f, 1.3f, 0.03f, C(235, 235, 240));    // step trim
    // side window (translucent so the crew show through) in a slim frame
    g.add(g.rbox(0.05f, 0.1f, 0.1f), root * Xf::T(sx, 2.1f, 2.28f) * Xf::S(0.05f, 0.85f, 1.3f), glass, Mode::Glass, 0.32f);
    // mirrors on arms
    m.cyl(s * 1.45f, 1.9f, 3.3f, 0.05f, 0.45f, 0.05f, dark, 0, PI_F * 0.5f * s);
    m.rbox(s * 1.62f, 1.95f, 3.3f, 0.12f, 0.5f, 0.3f, 0.05f, dark);
    g.add(P_BOX, root * Xf::T(s * 1.555f, 1.95f, 3.3f) * Xf::S(0.02f, 0.4f, 0.22f), C(190, 225, 245), Mode::Toon, 0.f);
  }
  // pillars + roof
  for (int s = -1; s <= 1; s += 2) {
    m.rbox(s * 1.2f, rf - 0.82f, 3.3f, 0.12f, 1.55f, 0.14f, 0.05f, mulc(cabc, 0.82f), 0, 0.0f, s * -0.04f);
    m.rbox(s * 1.2f, rf - 0.8f, 1.5f, 0.12f, 1.6f, 0.12f, 0.05f, mulc(cabc, 0.82f));
  }
  m.rboxm(MAT_GLOSS, 0, rf + 0.02f, 2.4f, 2.7f, 0.2f, 2.2f, 0.09f, cabc);
  m.rbox(0, rf - 0.05f, 3.55f, 2.62f, 0.12f, 0.34f, 0.05f, mulc(cabc, 0.7f));         // sun visor
  // windscreen (slightly raked) and wipers
  g.add(g.rbox(0.08f, 0.08f, 0.2f), root * Xf::T(0, rf - 0.85f, 3.36f) * Xf::RX(-0.12f) * Xf::S(2.3f, 1.3f, 0.05f), glass, Mode::Glass, 0.3f);
  for (int s = -1; s <= 1; s += 2) m.rbox(s * 0.45f + 0.15f, 1.75f, 3.43f, 0.55f, 0.04f, 0.03f, 0.015f, C(20, 20, 24), 0, 0, 0.18f * s);
  // interior: back panel, dashboard, seats, wheel, gary panel
  m.rbox(0, 1.9f, 1.6f, 2.3f, 0.7f, 0.12f, 0.05f, C(46, 46, 58));
  m.rbox(0, 1.72f, 3.2f, 2.2f, 0.32f, 0.5f, 0.12f, C(56, 52, 66));
  m.rbox(0, 1.94f, 3.22f, 1.0f, 0.18f, 0.06f, 0.04f, C(30, 40, 60));                            // GARY-9000 panel
  m.rboxm(MAT_EMIT, 0, 1.94f, 3.255f, 0.8f, 0.08f, 0.02f, 0.02f, night ? C(120, 220, 255) : C(80, 170, 230));
  for (int s = -1; s <= 1; s += 2) {
    float sx = s < 0 ? -0.5f : 0.6f;
    m.rbox(sx, 1.36f, 2.3f, 0.7f, 0.26f, 0.62f, 0.1f, C(150, 70, 60));                         // cushion
    m.rbox(sx, 1.85f, 1.95f, 0.66f, 0.8f, 0.18f, 0.1f, C(160, 78, 66));                        // back rest
    m.rbox(sx, 2.32f, 1.95f, 0.4f, 0.22f, 0.14f, 0.06f, C(140, 64, 54));                       // headrest
  }
  m.cyl(-0.5f, 1.82f, 2.95f, 0.46f, 0.07f, 0.46f, C(30, 30, 36), 0.7f, 0);                     // steering wheel
  m.cyl(-0.5f, 1.66f, 3.1f, 0.06f, 0.5f, 0.06f, C(30, 30, 36), 0.7f, 0);
  // ---- googly eyes bulging off the cab roof ---------------------------------------------------------------------
  V2 pl{t.eyeX, t.eyeY}, pr{t.eyeX * 0.85f, t.eyeY * 1.05f};
  if (t.eyeSpin > 0) { float a = c.time * 8.f; pl = {std::cos(a) * 0.8f, std::sin(a) * 0.8f}; pr = {std::cos(-a * 1.3f) * 0.8f, std::sin(-a * 1.3f) * 0.8f}; }
  float er = body == 2 ? 0.82f : 0.74f;
  Xf eyeBase = root * Xf::T(0, rf + 0.5f, 3.15f);
  for (int s = -1; s <= 1; s += 2) m.cyl(s * er * 0.93f, rf + 0.2f, 3.15f, er * 0.85f, 0.4f, er * 0.85f, mulc(cabc, 0.7f));   // eye sockets
  if (!t.exploded) drawEyes(g, eyeBase, er, er * 0.93f, pl, pr, sat(t.blink / 0.15f), t.panic ? 0.22f : 0.36f, true);
  // expressive brows
  float brow = t.panic ? 0.5f : (t.fire > 0.3f ? -0.3f : 0.12f);
  for (int s = -1; s <= 1; s += 2) m.rbox(s * er * 0.93f, rf + 0.5f + er * 1.0f, 3.35f, er * 0.9f, 0.12f, 0.14f, 0.05f, C(40, 28, 30), 0, 0, -s * brow);
  if (t.fx[(int)TFx::Blush] > 0) for (int s = -1; s <= 1; s += 2) g.add(P_DISC, root * Xf::T(s * 1.0f, 1.45f, 4.2f) * Xf::RX(PI_F * 0.5f) * Xf::S(0.5f, 1, 0.3f), C(255, 120, 170), Mode::Toon);
  // ---- grille mouth, bumper, headlights ------------------------------------------------------------------------
  float mo = sat(t.mouth * 0.5f + (t.panic ? 0.6f : 0.f));
  m.rbox(0, 0.92f, 4.2f, 1.7f, 0.5f + mo * 0.28f, 0.1f, 0.12f, C(34, 14, 26));
  for (int i = 0; i < 6; i++) { float tx = -0.7f + i * 0.28f; m.rbox(tx, 1.12f + mo * 0.1f, 4.28f, 0.2f, 0.17f, 0.08f, 0.05f, C(250, 250, 238)); if (i % 2 == 0) m.rbox(tx + 0.14f, 0.72f - mo * 0.05f, 4.28f, 0.18f, 0.14f, 0.08f, 0.05f, C(248, 248, 236)); }
  m.rbox(0, 1.46f, 4.22f, 1.8f, 0.1f, 0.08f, 0.04f, chrome);
  m.rboxm(MAT_METAL, 0, 0.52f, 4.22f, 2.6f, 0.32f, 0.38f, 0.14f, chrome);                        // bumper
  for (int s = -1; s <= 1; s += 2) {
    float hx = s * 0.88f;
    m.cyl(hx, 1.2f, 4.24f, 0.46f, 0.1f, 0.46f, chrome, PI_F * 0.5f, 0);
    m.cyl(hx, 1.2f, 4.28f, 0.34f, 0.07f, 0.34f, C(255, 248, 190), PI_F * 0.5f, 0);
    m.rboxm(MAT_EMIT, hx, 1.2f, 4.31f, 0.3f, 0.3f, 0.05f, 0.14f, night ? C(255, 246, 190) : C(255, 240, 170));
    m.rbox(hx * 1.2f, 0.78f, 4.26f, 0.18f, 0.14f, 0.06f, 0.05f, C(255, 160, 30));              // indicators
    if (night) {
      V3 hp = root.apply(V3{hx, 1.2f, 4.9f});
      drawBillboard(c, hp, 1.7f, C(255, 245, 190), Mode::Add, 0.45f);
    }
  }
  if (night) {   // headlight beams on the road
    for (int s = -1; s <= 1; s += 2) {
      Xf beam = root * Xf::T(s * 0.88f, 0.06f, 9.5f) * Xf::S(3.2f, 1, 10.f);
      g.add(P_DISC, beam, C(255, 240, 175), Mode::Add, 0.16f);
    }
  }
  // ---- wheels ---------------------------------------------------------------------------------------------------
  float wr = st.wheels == 1 ? 0.95f : (st.wheels == 2 ? 0.45f : 0.7f);
  Color tyre = st.wheels == 4 ? C(255, 150, 200) : C(34, 34, 40), hub = st.wheels == 3 ? C(255, 205, 50) : C(205, 208, 218);
  float zs[3] = {-2.55f, -1.0f, 2.6f};
  for (int i = 0; i < 3; i++) for (int s = -1; s <= 1; s += 2) {
    Xf w = root * Xf::T(s * 1.3f, wr, zs[i]) * Xf::RZ(PI_F * 0.5f * (s > 0 ? -1.f : 1.f) * 1.f);
    Xf wsp = w * Xf::RY(t.wheelSpin * (s > 0 ? 1.f : -1.f));
    g.add(P_CYL, wsp * Xf::S(wr * 2.f, 0.52f, wr * 2.f), tyre, Mode::Toon, exOf(0, MAT_TYRE));
    g.add(P_TORUS, wsp * Xf::T(0, 0.26f, 0) * Xf::S(wr * 1.72f, 0.3f, wr * 1.72f), mulc(tyre, 1.1f), Mode::Toon);
    g.add(P_TORUS, wsp * Xf::T(0, -0.26f, 0) * Xf::S(wr * 1.72f, 0.3f, wr * 1.72f), mulc(tyre, 1.1f), Mode::Toon);
    g.add(P_CYL, wsp * Xf::T(0, 0.27f, 0) * Xf::S(wr * 1.15f, 0.07f, wr * 1.15f), hub, Mode::Toon, exOf(0, MAT_METAL));
    g.add(P_CYL, wsp * Xf::T(0, 0.31f, 0) * Xf::S(wr * 0.55f, 0.09f, wr * 0.55f), mulc(hub, 0.85f), Mode::Toon, exOf(0, MAT_METAL));
    g.add(P_CYL, wsp * Xf::T(0, -0.27f, 0) * Xf::S(wr * 1.15f, 0.07f, wr * 1.15f), mulc(hub, 0.75f), Mode::Toon, exOf(0, MAT_METAL));
    for (int k = 0; k < 6; k++) { float a = k * PI_F / 3.f; g.add(P_SPHERE, wsp * Xf::T(std::cos(a) * wr * 0.38f, 0.37f, std::sin(a) * wr * 0.38f) * Xf::S(wr * 0.12f), C(90, 92, 104), Mode::Toon); }
    for (int k = 0; k < 5; k++) g.add(P_BOX, wsp * Xf::RY(k * PI_F * 0.4f) * Xf::T(wr * 0.3f, 0.29f, 0) * Xf::S(wr * 0.5f, 0.04f, wr * 0.12f), mulc(hub, 0.7f), Mode::Toon, exOf(0, MAT_METAL));
    if (st.wheels == 2) g.add(P_SPHERE, w * Xf::T(0, s * 0.34f, 0) * Xf::S(0.3f), C(255, 60, 60), Mode::Toon);
    // fender
    if (i == 2 && wr < 0.9f) m.rbox(s * 1.36f, wr * 2.f + 0.12f, zs[i], 0.55f, 0.14f, wr * 2.6f, 0.07f, mulc(cabc, 0.7f));
  }
  // ---- exhaust stack ---------------------------------------------------------------------------------------------
  m.rboxm(MAT_METAL, -1.34f, 2.4f, 1.0f, 0.2f, 2.8f, 0.2f, 0.09f, chrome);
  m.cyl(-1.34f, 3.82f, 1.0f, 0.26f, 0.12f, 0.26f, C(60, 60, 68));
  if (t.speed > 3.f || t.panic || t.fire > 0.1f) {
    float ph = std::fmod(c.time * 0.9f, 1.f);
    for (int i = 0; i < 3; i++) {
      float p2 = std::fmod(ph + i * 0.33f, 1.f);
      drawBillboard(c, root.apply(V3{-1.34f, 3.9f + p2 * 1.6f, 1.0f - p2 * 1.2f}), 0.35f + p2 * 0.8f, t.fire > 0.1f ? C(60, 55, 60) : C(150, 150, 160), Mode::Alpha, 0.4f * (1.f - p2));
    }
  }
  if (t.fire > 0.1f && !t.exploded) {   // the truck is on fire: tongues out of the hopper and the engine
    float f = sat(t.fire);
    drawFlames(c, root.apply(V3{0, 3.3f, -2.6f}), 1.0f + f * 0.5f, 1.1f + f * 0.9f, f, 3.f);
    drawFlames(c, root.apply(V3{0.5f, 2.3f, 2.6f}), 0.6f + f * 0.3f, 0.7f + f * 0.6f, f, 7.f);
    drawBillboard(c, root.apply(V3{0, 3.6f, 0}), 5.f + f * 2.f, C(255, 120, 30), Mode::Add, 0.16f);
  }
  // roof ornament
  float oy = rf + 0.1f;
  // every ornament is authored around (0, oy, 1.8); lift it behind the big roof eyes and make it properly 'giant'
  Xf orn = root * Xf::T(0, oy + 0.28f, 0.45f) * Xf::S(1.3f) * Xf::T(0, -oy, -1.8f);
  M om{g, orn, fl, Mode::Toon};
  switch (st.ornament) {
    case 1: om.sph(0, oy + 0.35f, 1.8f, 0.8f, 0.6f, 0.9f, C(255, 220, 50)); om.sph(0, oy + 0.85f, 2.0f, 0.45f, C(255, 220, 50)); om.rbox(0, oy + 0.8f, 2.35f, 0.3f, 0.08f, 0.25f, 0.03f, C(255, 140, 30)); om.eyes(0, oy + 0.95f, 2.2f, 0.07f, 0.09f, 0.f, 0.f); break;
    case 2: om.sph(0, oy + 0.5f, 1.8f, 0.7f, 0.5f, 0.5f, C(255, 120, 170)); om.cyl(0, oy + 1.1f, 1.9f, 0.1f, 0.8f, 0.1f, C(255, 130, 175), 0.2f, 0); om.sph(0, oy + 1.55f, 2.1f, 0.25f, C(255, 130, 175)); om.cone(0, oy + 1.55f, 2.35f, 0.1f, 0.25f, 0.1f, C(250, 210, 80), PI_F * 0.5f, 0); om.cyl(0.0f, oy + 0.1f, 1.8f, 0.05f, 0.4f, 0.05f, C(240, 120, 150)); break;
    case 3: om.cone(0, oy + 0.45f, 1.8f, 0.7f, 0.9f, 0.7f, C(255, 120, 30)); om.cyl(0, oy + 0.15f, 1.8f, 0.9f, 0.1f, 0.9f, C(255, 120, 30)); om.cyl(0, oy + 0.5f, 1.8f, 0.45f, 0.14f, 0.45f, C(250, 250, 250)); break;
    case 4: g.add(P_SPHERE, orn * Xf::T(0, oy + 0.55f, 1.8f) * Xf::S(0.8f), C(220, 225, 240), Mode::Toon, 0.f);
            for (int i = 0; i < 8; i++) { float a = i * 0.9f + c.time * 2.f; g.add(P_SPHERE, orn * Xf::T(std::cos(a) * 0.34f, oy + 0.55f + std::sin(i * 2.f) * 0.2f, 1.8f + std::sin(a) * 0.34f) * Xf::S(0.12f), i % 2 ? C(255, 130, 200) : C(130, 230, 255), Mode::Toon, 0.f); } break;
    case 5: om.cyl(0, oy + 0.15f, 1.8f, 0.5f, 0.3f, 0.5f, C(255, 60, 50)); om.dome(0, oy + 0.3f, 1.8f, 0.5f, 0.35f, 0.5f, ((int)(c.time * 3) % 2) ? C(255, 80, 70) : C(80, 120, 255)); break;
    case 6: om.cyl(0, oy + 0.7f, 1.8f, 0.05f, 1.4f, 0.05f, C(200, 200, 210)); om.box(0.35f, oy + 1.25f, 1.8f, 0.7f, 0.4f, 0.03f, C(235, 60, 70), 0, std::sin(c.time * 6.f) * 0.15f); break;
    case 7: om.cyl(0, oy + 0.06f, 1.8f, 0.5f, 0.12f, 0.5f, C(60, 150, 240)); om.cyl(0, oy + 0.25f, 1.8f, 0.07f, 0.3f, 0.07f, C(200, 200, 210));
            for (int i = 0; i < 2; i++) g.add(P_BOX, orn * Xf::T(0, oy + 0.42f, 1.8f) * Xf::RY(c.time * 25.f + i * PI_F * 0.5f) * Xf::S(1.0f, 0.03f, 0.12f), C(250, 90, 90), Mode::Toon); break;
    default: break;
  }
  // horn (cosmetic) on the hood
  switch (st.horn) {
    case 0: m.cone(0.9f, rf + 0.25f, 3.2f, 0.25f, 0.4f, 0.25f, C(30, 30, 35), PI_F * 0.5f, 0); break;
    case 1: m.sph(0.9f, rf + 0.3f, 3.1f, 0.3f, 0.5f, 0.3f, C(250, 250, 250)); m.sph(0.9f, rf + 0.65f, 3.2f, 0.2f, C(250, 250, 250)); m.box(0.9f, rf + 0.62f, 3.4f, 0.12f, 0.04f, 0.2f, C(255, 150, 30)); break;
    case 2: m.sph(0.9f, rf + 0.25f, 3.1f, 0.3f, C(255, 50, 60)); m.cone(0.9f, rf + 0.25f, 3.35f, 0.2f, 0.3f, 0.2f, C(40, 40, 40), PI_F * 0.5f, 0); break;
    case 3: m.cone(0.9f, rf + 0.35f, 3.1f, 0.5f, 0.5f, 0.5f, C(250, 205, 60), PI_F, 0); break;
    case 4: m.cone(0.9f, rf + 0.3f, 3.0f, 0.1f, 0.4f, 0.1f, C(245, 235, 210), 0, 0.5f); m.cone(1.1f, rf + 0.3f, 3.0f, 0.1f, 0.4f, 0.1f, C(245, 235, 210), 0, -0.5f); break;
    case 5: m.cone(0.9f, rf + 0.3f, 3.3f, 0.45f, 0.6f, 0.45f, C(230, 180, 60), PI_F * 0.5f, 0); break;
    default: m.sph(0.9f, rf + 0.25f, 3.1f, 0.3f, C(100, 220, 255)); break;
  }
  // perk part
  switch (st.perk) {
    case 1: m.cyl(0, 1.4f, -4.55f, 0.5f, 0.5f, 0.5f, C(180, 90, 40), PI_F * 0.5f, 0); break;
    case 2: m.rbox(0, 0.45f, 4.5f, 2.7f, 0.3f, 0.3f, 0.1f, C(255, 235, 80)); break;
    case 3: m.rbox(0, 3.15f, -2.5f, 2.4f, 0.4f, 1.8f, 0.14f, mulc(paint2, 1.2f)); break;
    case 4: m.cyl(0, rf + 0.15f, 0.9f, 0.2f, 0.5f, 0.2f, C(70, 130, 220), PI_F * 0.35f, 0); break;
    case 5: m.cyl(0, 1.2f, -4.6f, 0.2f, 0.6f, 0.2f, C(120, 120, 130)); m.cyl(0, 1.5f, -4.6f, 0.6f, 0.15f, 0.2f, C(235, 60, 70), 0, PI_F * 0.5f); break;
    default: break;
  }
  // statuses
  if (t.fx[(int)TFx::Party] > 0) for (int i = 0; i < 4; i++) { float a = c.time * 3.f + i * 1.6f; Color pc = i % 3 == 0 ? C(255, 80, 200) : (i % 3 == 1 ? C(80, 220, 255) : C(255, 240, 80)); drawBillboard(c, root.apply(V3{std::cos(a) * 3.f, 1.5f, std::sin(a) * 3.5f}), 2.4f, pc, Mode::Add, 0.35f); }
  if (t.fx[(int)TFx::Bubbles] > 0) for (int i = 0; i < 6; i++) { float ph = std::fmod(c.time * 0.6f + i * 0.17f, 1.f); drawBillboard(c, root.apply(V3{std::sin(i * 2.f) * 1.8f, 2.5f + ph * 3.f, std::cos(i * 3.f) * 3.f}), 0.5f + 0.5f * std::sin(i * 1.3f) * 0.3f, C(200, 235, 255), Mode::Alpha, 0.35f); }
  (void)game;
}

}  // namespace cc
