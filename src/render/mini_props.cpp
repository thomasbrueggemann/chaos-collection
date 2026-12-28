// What the mini games look like: karts, the bouncy arena in the sky and everything that falls, spins and stinks in it.
#include "render/minis/mini_look.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

Color miniColor(const Game& g, int i) {
  if (i < 2) return kPaints[g.pl[i].col % PAINT_COUNT].c;
  return i == 2 ? C(96, 205, 110) : C(255, 140, 205);
}

const MiniLook* miniLook(MiniKind k) {
  switch (k) {
    case MiniKind::Pump: return &lookPump; case MiniKind::Waffle: return &lookWaffle; case MiniKind::Colour: return &lookColour; case MiniKind::Chicken: return &lookChicken;
    case MiniKind::Paint: return &lookPaint; case MiniKind::Toilet: return &lookToilet; case MiniKind::Gnome: return &lookGnome; case MiniKind::Slide: return &lookSlide; default: return nullptr;
  }
}

// the phone itself, on little legs: whoever holds it plays along
static void phoneGuy(M m, float t, float hop, bool legs) {
  const float y = 0.42f + hop * 0.1f;
  m.rboxm(MAT_GLOSS, 0, y + 0.75f, 0, 0.92f, 1.5f, 0.2f, 0.12f, C(44, 40, 66));
  m.rbox(0, y + 0.78f, 0.1f, 0.78f, 1.22f, 0.04f, 0.05f, C(120, 235, 170));
  m.eyes(0, y + 1.0f, 0.14f, 0.13f, 0.17f, std::sin(t * 1.7f) * 0.3f, 0.05f);
  m.rbox(0, y + 0.55f, 0.13f, 0.3f, 0.09f + 0.05f * std::sin(t * 6.f), 0.03f, 0.03f, C(40, 90, 70));
  for (int s = -1; s <= 1; s += 2) {
    m.sph(s * 0.62f, y + 0.7f + std::sin(t * 9.f + s) * 0.1f, 0.05f, 0.2f, C(250, 220, 90));
    if (legs) { const float k = std::sin(t * 12.f + (s > 0 ? PI_F : 0.f)) * hop; m.cyl(s * 0.2f, 0.28f, k * 0.1f, 0.1f, 0.4f, 0.1f, C(44, 40, 66)); m.sph(s * 0.2f, 0.09f, 0.06f + k * 0.2f, 0.2f, 0.16f, 0.32f, C(250, 220, 90)); }
  }
}

// GARY without his body: a little truck cab on wheels with his eyes
static void miniGary(M m, const Game& g, float t, float roll) {
  const TruckStyle& st = g.tr.style; const Color a = kPaints[st.paint % PAINT_COUNT].c, b = kPaints[st.paint2 % PAINT_COUNT].c;
  m.rbox(0, 0.42f, 0, 0.95f, 0.22f, 1.7f, 0.08f, C(52, 54, 66));
  m.rboxm(MAT_GLOSS, 0, 0.98f, -0.3f, 1.12f, 0.95f, 1.1f, 0.2f, b);
  m.rboxm(MAT_GLOSS, 0, 0.88f, 0.55f, 1.05f, 0.8f, 0.6f, 0.18f, a);
  m.rbox(0, 0.68f, 0.87f, 0.62f, 0.16f, 0.06f, 0.05f, C(60, 30, 50)); for (int i = -1; i <= 1; i++) m.rbox(i * 0.17f, 0.72f, 0.9f, 0.13f, 0.09f, 0.04f, 0.02f, C(250, 248, 235));
  m.eyes(0, 1.34f, 0.62f, 0.17f, 0.24f, std::sin(t * 1.3f) * 0.3f, 0.f);
  m.cyl(-0.42f, 1.55f, -0.3f, 0.12f, 0.4f, 0.12f, C(205, 210, 220));
  for (int s = -1; s <= 1; s += 2) for (int f = -1; f <= 1; f += 2) { m.cyl(s * 0.55f, 0.27f, f * 0.52f, 0.54f, 0.2f, 0.54f, C(32, 32, 38), roll, PI_F * 0.5f); m.cyl(s * 0.6f, 0.27f, f * 0.52f, 0.26f, 0.16f, 0.26f, C(250, 210, 60), roll, PI_F * 0.5f); }
}

static void kart(M m, Color col, float steer, float roll, bool scooter) {
  const Color dark = C(44, 42, 56), rim = C(250, 210, 60), body2 = mulc(col, 0.75f);
  if (scooter) {   // Granny's: basket in front, a flag, a tartan blanket
    m.rbox(0, 0.42f, -0.1f, 0.7f, 0.18f, 1.9f, 0.08f, col); m.rbox(0, 0.72f, -0.55f, 0.66f, 0.5f, 0.6f, 0.12f, body2);
    m.cyl(0, 0.95f, 0.72f, 0.09f, 1.1f, 0.09f, dark, -0.25f); m.rbox(0, 1.45f, 0.58f, 0.8f, 0.09f, 0.12f, 0.04f, dark, steer * 0.6f);
    m.rbox(0, 1.02f, 1.0f, 0.62f, 0.42f, 0.42f, 0.06f, C(214, 170, 104)); m.sph(-0.12f, 1.28f, 1.0f, 0.26f, C(255, 120, 90)); m.sph(0.14f, 1.26f, 1.02f, 0.22f, C(150, 220, 90));
    m.cyl(0.36f, 1.5f, -0.9f, 0.035f, 1.9f, 0.035f, C(240, 240, 240)); m.rbox(0.36f, 2.28f, -1.12f, 0.03f, 0.3f, 0.44f, 0.02f, C(255, 90, 120));
  } else {         // a wheelie bin lying on its back: that is a kart
    m.rboxm(MAT_GLOSS, 0, 0.55f, -0.05f, 1.02f, 0.52f, 1.9f, 0.16f, col); m.rboxm(MAT_GLOSS, 0, 0.62f, 0.98f, 1.12f, 0.6f, 0.2f, 0.08f, body2);
    m.rbox(0, 0.84f, -0.05f, 0.7f, 0.1f, 1.1f, 0.05f, C(60, 50, 80)); m.rbox(0, 1.02f, -0.72f, 0.74f, 0.7f, 0.16f, 0.08f, body2);
    for (int i = -1; i <= 1; i++) m.rbox(i * 0.3f, 0.83f, 0.5f, 0.12f, 0.06f, 0.7f, 0.03f, C(255, 255, 255));
    m.cyl(0, 1.0f, 0.42f, 0.06f, 0.5f, 0.06f, dark, 0.7f); m.tor(0, 1.17f, 0.28f, 0.42f, 0.42f, 0.42f, dark, 0.7f, steer);
    m.eyes(0, 0.72f, 1.09f, 0.12f, 0.2f, steer * 0.4f, 0.f);
    for (int s = -1; s <= 1; s += 2) { m.cyl(s * 0.36f, 0.72f, -1.08f, 0.17f, 0.4f, 0.17f, C(205, 210, 220), PI_F * 0.5f); }
  }
  const float w = scooter ? 0.4f : 0.62f;
  for (int s = -1; s <= 1; s += 2) for (int f = -1; f <= 1; f += 2) { m.cyl(s * w, 0.28f, f * 0.66f, 0.56f, 0.24f, 0.56f, C(32, 32, 38), roll, PI_F * 0.5f, f > 0 ? -steer * 0.5f : 0.f); m.cyl(s * (w + 0.06f), 0.28f, f * 0.66f, 0.26f, 0.2f, 0.26f, rim, roll, PI_F * 0.5f, f > 0 ? -steer * 0.5f : 0.f); }
}

static void stinkBag(M m, float t, float s, Color col) {
  const float w = 1.f + 0.06f * std::sin(t * 11.f);
  m.sph(0, 0.42f * s, 0, 0.95f * s * w, 0.86f * s / w, 0.95f * s * w, col); m.cone(0, 0.93f * s, 0, 0.36f * s, 0.34f * s, 0.36f * s, mulc(col, 0.8f)); m.tor(0, 0.8f * s, 0, 0.3f * s, 0.3f * s, 0.3f * s, C(255, 220, 60));
  m.eyes(0, 0.5f * s, 0.42f * s, 0.13f * s, 0.17f * s, std::sin(t * 2.f) * 0.3f, -0.1f); m.sph(0, 0.27f * s, 0.46f * s, 0.18f * s, 0.12f * s, 0.06f * s, C(40, 60, 30));
}

static void goodThing(M m, int look, float t, bool gold) {
  if (gold) { m.cyl(0, 0.1f, 0, 0.5f, 0.2f, 0.5f, C(90, 60, 50)); m.cyl(0, 0.35f, 0, 0.12f, 0.35f, 0.12f, C(255, 205, 50)); m.sph(0, 0.75f, 0, 0.72f, 0.7f, 0.72f, C(255, 215, 60)); m.tor(0.38f, 0.78f, 0, 0.36f, 0.36f, 0.36f, C(255, 205, 50), PI_F * 0.5f); m.tor(-0.38f, 0.78f, 0, 0.36f, 0.36f, 0.36f, C(255, 205, 50), PI_F * 0.5f); return; }
  switch (look) {
    case 0: m.rbox(0, 0.4f, 0, 0.6f, 0.8f, 0.6f, 0.1f, C(80, 180, 100)); m.rbox(0, 0.84f, 0, 0.72f, 0.12f, 0.72f, 0.05f, C(60, 140, 80)); break;
    case 1: m.sph(0, 0.35f, 0, 0.7f, C(255, 110, 70)); m.sph(0, 0.72f, 0, 0.14f, C(80, 160, 70)); break;
    case 2: m.rbox(0, 0.35f, 0, 0.75f, 0.65f, 0.75f, 0.06f, C(214, 160, 96)); m.rbox(0, 0.36f, 0, 0.78f, 0.67f, 0.16f, 0.03f, C(240, 220, 170)); break;
    case 3: m.cyl(0, 0.4f, 0, 0.42f, 0.75f, 0.42f, C(110, 190, 250)); m.cyl(0, 0.4f, 0, 0.44f, 0.3f, 0.44f, C(255, 90, 110)); break;
    case 4: m.sph(0, 0.35f, 0, 0.66f, 0.56f, 0.7f, C(255, 220, 60)); m.sph(0, 0.72f, 0.1f, 0.42f, C(255, 220, 60)); m.cone(0, 0.7f, 0.38f, 0.16f, 0.2f, 0.12f, C(255, 140, 40), PI_F * 0.5f); m.eyes(0, 0.8f, 0.27f, 0.06f, 0.1f, 0, 0); break;
    case 5: m.tor(0, 0.4f, 0, 0.85f, 0.85f, 0.85f, C(255, 150, 200), PI_F * 0.5f); break;
    case 6: m.rbox(0, 0.3f, 0, 0.4f, 0.5f, 0.36f, 0.12f, C(130, 90, 200)); m.rbox(0, 0.13f, 0.2f, 0.4f, 0.26f, 0.7f, 0.12f, C(130, 90, 200)); m.rbox(0, 0.05f, 0.18f, 0.44f, 0.1f, 0.78f, 0.04f, C(250, 250, 250)); break;
    default: m.cyl(0, 0.35f, 0, 0.5f, 0.6f, 0.5f, C(200, 205, 215)); m.cyl(0, 0.35f, 0, 0.52f, 0.36f, 0.52f, C(240, 90, 90)); m.sph(0, 0.7f, 0, 0.42f, 0.2f, 0.42f, C(180, 120, 60)); break;
  }
  (void)t;
}

static void brolly(M m, Color col) {
  m.cyl(0.32f, 2.0f, 0, 0.05f, 1.7f, 0.05f, C(90, 60, 50)); m.dome(0.32f, 2.75f, 0, 2.1f, 0.9f, 2.1f, col);
  for (int i = 0; i < 4; i++) { const float a = i * PI_F * 0.5f; m.sph(0.32f + std::sin(a) * 0.95f, 2.76f, std::cos(a) * 0.95f, 0.18f, C(255, 255, 255)); }
}

static void arenaFloor(DrawCtx& c, const MiniGame& mg) {
  Gfx& g = c.g; const float R = mg.R, t = c.time; const bool bump = mg.k == MiniKind::Bumper; M m{g, Xf::T(mg.at), 0, Mode::Toon};
  static const Color deck[5][2] = {{C(255, 214, 92), C(255, 196, 60)}, {C(110, 200, 250), C(86, 178, 240)}, {C(170, 224, 130), C(144, 206, 108)}, {C(190, 160, 240), C(172, 138, 230)}, {C(255, 176, 150), C(250, 152, 126)}};
  const MiniLook* look = miniLook(mg.k); const Color* dk = look ? look->deck : deck[(int)mg.k % 5];
  static const Color ruled[4][2] = {{}, {C(214, 240, 255), C(170, 220, 250)}, {C(255, 178, 84), C(255, 142, 60)}, {C(255, 226, 96), C(250, 200, 50)}}; if (mg.k == MiniKind::Potato && mg.ph != MiniPh::Cup && mg.twist.rule != PotatoRule::Plain) dk = ruled[(int)mg.twist.rule];      /* the floor shows this round's rule */ const bool own = look && look->ownFloor; const float low = own ? 9.f : 0.f;   // own floor: nothing but clouds far below
  if (!own) {
  // the deck: a fat drum with rings and wedges, so distances are easy to read
  m.cyl(0, -0.75f, 0, R * 2.f, 1.5f, R * 2.f, dk[1]); for (int i = 0; i < 6; i++) g.add(P_BOX, Xf::T(mg.at.x, mg.at.y - 0.012f, mg.at.z) * Xf::RY(i * PI_F / 6.f) * Xf::S(R * 0.17f, 0.024f, R * 1.93f), dk[0], Mode::Toon);
  m.cyl(0, -0.006f, 0, R * 0.9f, 0.07f, R * 0.9f, dk[0]); m.cyl(0, 0.f, 0, R * 0.62f, 0.08f, R * 0.62f, C(255, 250, 235)); m.cyl(0, 0.008f, 0, R * 0.46f, 0.08f, R * 0.46f, dk[1]);
  const int n = 28; const float pulse = bump && mg.T > 8.f ? 0.06f * std::sin(t * 9.f) : 0.f;
  for (int i = 0; i < n; i++) {   // the rim: striped sausages; low where falling off is the point
    const float a = i * TAU_F / n; const float h = bump ? 0.34f : 0.85f; const Color col = i % 2 ? C(255, 255, 255) : C(240, 84, 100);
    g.add(g.rbox(0.45f, 0.2f, 0.45f), Xf::T(mg.at.x + std::sin(a) * R, mg.at.y + (bump ? -0.1f : 0.2f), mg.at.z + std::cos(a) * R) * Xf::RY(a) * Xf::RZ(PI_F * 0.5f) * Xf::S(h * (1.f + pulse), TAU_F * R / n * 0.97f, h * (1.f + pulse)), col, Mode::Toon);
  }
  }
  for (int i = 0; i < 10; i++) { const float a = i * TAU_F / 10.f + 0.2f; m.sph(std::sin(a) * R * 0.8f, -1.8f - low, std::cos(a) * R * 0.8f, R * 0.5f, R * 0.34f, R * 0.5f, C(255, 255, 255)); }   // it sits on a cloud
  m.sph(0, -R * 0.35f - 1.7f - low, 0, R * 1.7f, R * 0.7f, R * 1.7f, C(244, 248, 255));
  for (int i = 0; i < 4; i++) {   // balloons at the corners
    const float a = PI_F * 0.25f + i * PI_F * 0.5f, r = MINI_R + 4.f, bob = std::sin(t * 1.1f + i) * 0.3f; const V3 b{std::sin(a) * r, 4.6f + bob, std::cos(a) * r};
    if (b.z < 0) continue;       // not in front of the lens
    static const Color bc[4] = {C(255, 110, 140), C(120, 200, 255), C(255, 214, 70), C(150, 230, 130)};
    m.sph(b.x, b.y, b.z, 1.9f, 2.2f, 1.9f, bc[i]); m.cone(b.x, b.y - 1.15f, b.z, 0.3f, 0.3f, 0.3f, bc[i]);
    g.add(P_CYL, between(mg.at + V3{b.x, b.y - 1.2f, b.z}, mg.at + V3{std::sin(a) * R, 0.2f, std::cos(a) * R}, 0.05f), C(250, 250, 250), Mode::Toon);
  }
}

void Scene::drawMini(DrawCtx& c, const Game& game) {
  const MiniGame& mg = game.mini; const bool race = mg.k == MiniKind::Race; const float t = time;
  if (race) {
    const Route& R = game.world.route;
    // both kerbs: striped bumpers and, now and then, a string of flags
    float mid = 0; int n = 0; for (int i = 0; i < 2; i++) if (mg.r[i].on) { mid += mg.r[i].p.z; n++; } (void)mid; (void)n;
    const float camS = R.project(c.cam) - mg.s0;
    for (float z = std::floor(std::max(-8.f, camS - 6.f) / 2.4f) * 2.4f; z < std::min(mg.len + 14.f, camS + 95.f); z += 2.4f) {
      const int k = (int)std::lround(z / 2.4f); const float yaw = R.yawAt(mg.s0 + z);
      for (int s = -1; s <= 1; s += 2) { const V3 q = R.posAt(mg.s0 + z, s * 5.25f); g_.add(g_.rbox(0.3f, 0.3f, 0.1f), Xf::T(q.x, 0.28f, q.z) * Xf::RY(yaw) * Xf::S(0.42f, 0.5f, 2.3f), k & 1 ? C(250, 250, 250) : C(240, 80, 90), Mode::Toon); }
      if (k > 0 && k % 16 == 0 && z < mg.len - 8.f) for (int i = 0; i <= 12; i++) { const float u = i / 12.f, sag = 4.f * u * (1.f - u); static const Color fc[4] = {C(255, 214, 70), C(110, 200, 250), C(255, 120, 150), C(150, 230, 130)}; const V3 q = R.posAt(mg.s0 + z, lerpf(-5.6f, 5.6f, u)); g_.add(P_CONE, Xf::T(q.x, 5.6f - sag * 1.1f, q.z) * Xf::RY(yaw) * Xf::RX(PI_F + std::sin(t * 5.f + i) * 0.2f) * Xf::S(0.5f, 0.6f, 0.08f), fc[i % 4], Mode::Toon); }
      if (k > 0 && k % 16 == 0 && z < mg.len - 8.f) for (int s = -1; s <= 1; s += 2) { const V3 q = R.posAt(mg.s0 + z, s * 5.6f); g_.add(P_CYL, Xf::T(q.x, 2.8f, q.z) * Xf::S(0.14f, 5.8f, 0.14f), C(250, 250, 250), Mode::Toon); }
    }
    for (int e = 0; e < 2; e++) {   // start line and finish gate
      const float z = e ? mg.len : 1.6f; const V3 q = R.posAt(mg.s0 + z, 0); const float yaw = R.yawAt(mg.s0 + z); M m{g_, Xf::T(q.x, 0, q.z) * Xf::RY(yaw), 0, Mode::Toon};
      for (int i = 0; i < 10; i++) for (int j = 0; j < 2; j++) m.box(-4.5f + i * 1.f, 0.045f, j * 0.8f, 1.f, 0.02f, 0.8f, (i + j) & 1 ? C(30, 28, 40) : C(250, 250, 250));
      if (!e) continue;
      for (int s = -1; s <= 1; s += 2) { m.cyl(s * 5.6f, 2.8f, 0.4f, 0.6f, 5.6f, 0.6f, C(255, 110, 140)); m.sph(s * 5.6f, 5.9f, 0.4f, 1.2f, C(255, 214, 70)); }
      m.rbox(0, 5.2f, 0.4f, 11.2f, 1.4f, 0.4f, 0.15f, C(255, 250, 235)); for (int i = 0; i < 14; i++) for (int j = 0; j < 2; j++) if ((i + j) & 1) m.box(-5.2f + i * 0.8f, 4.85f + j * 0.7f, 0.18f, 0.8f, 0.7f, 0.04f, C(30, 28, 40));
    }
  } else if (!miniTrack(mg.k)) arenaFloor(c, mg);
  for (size_t k = 0; k < mg.obj.size(); k++) {
    const MiniObj& o = mg.obj[k]; if (!o.alive || o.off > 0) continue; float yaw; const V3 q = miniWorldAt(game, o.p, &yaw); if (distXZ(q, c.cam) > 95.f) continue; M m{g_, Xf::T(q) * Xf::RY(yaw), 0, Mode::Toon};
    switch (o.k) {
      case MObj::Pad: { m.rbox(0, 0.05f, 0, 2.3f, 0.08f, 2.6f, 0.04f, C(255, 130, 40)); m.m_(MAT_EMIT); for (int i = 0; i < 3; i++) { const float z = std::fmod(t * 2.2f + i * 0.8f, 2.4f) - 1.1f; for (int s = -1; s <= 1; s += 2) m.box(s * 0.42f, 0.11f, z, 1.05f, 0.03f, 0.26f, C(255, 236, 90), s * 0.7f); } break; }
      case MObj::Box: { m.base = m.base * Xf::T(0, 0.35f + 0.12f * std::sin(t * 3.f + (float)k), 0) * Xf::RY(t * 1.6f + (float)k); m.rboxm(MAT_GLOSS, 0, 0.5f, 0, 0.95f, 1.0f, 0.95f, 0.14f, C(150, 90, 230)); m.rbox(0, 1.08f, 0, 1.12f, 0.18f, 1.12f, 0.08f, C(255, 214, 70)); for (int i = 0; i < 4; i++) { M f{g_, m.base * Xf::RY(i * PI_F * 0.5f), 0, Mode::Toon}; f.tor(0, 0.66f, 0.49f, 0.34f, 0.34f, 0.34f, C(255, 255, 255), PI_F * 0.5f); f.box(-0.12f, 0.6f, 0.5f, 0.16f, 0.2f, 0.09f, C(150, 90, 230)); f.sph(0, 0.26f, 0.5f, 0.14f, C(255, 255, 255)); } break; }
      case MObj::Cone: m.rbox(0, 0.05f, 0, 0.8f, 0.1f, 0.8f, 0.04f, C(255, 120, 40)); m.cone(0, 0.55f, 0, 0.6f, 1.0f, 0.6f, C(255, 120, 40)); m.cyl(0, 0.5f, 0, 0.34f, 0.18f, 0.34f, C(255, 255, 255)); break;
      case MObj::Banana: for (int i = 0; i < 4; i++) m.sphr(std::sin(i * PI_F * 0.5f + 0.4f) * 0.32f, 0.12f, std::cos(i * PI_F * 0.5f + 0.4f) * 0.32f, 0.26f, 0.12f, 0.6f, C(255, 226, 60), 0, 0); m.cone(0, 0.36f, 0, 0.22f, 0.5f, 0.22f, C(255, 226, 60)); m.sph(0, 0.62f, 0, 0.1f, C(110, 80, 40)); break;
      case MObj::Ramp: m.wedge(0, 0.45f, 0, 2.6f, 0.9f, 2.6f, C(90, 180, 250), PI_F); for (int i = 0; i < 3; i++) m.box(0, 0.42f + (i - 1) * 0.28f, (i - 1) * 0.8f, 1.2f, 0.05f, 0.25f, C(255, 255, 255), 0, -0.333f); break;
      case MObj::Puddle: g_.add(P_DISC, Xf::T(q.x, 0.05f, q.z) * Xf::RY((float)k) * Xf::S(3.2f, 1, 2.4f), C(90, 170, 235), Mode::Toon); g_.add(P_DISC, Xf::T(q.x + 0.3f, 0.06f, q.z + 0.2f) * Xf::S(1.5f, 1, 0.7f), C(190, 228, 255), Mode::Toon); break;
      case MObj::Tyre: { const float a = o.p.z * 0.63f + mg.clock * 1.35f, roll = 3.9f * std::sin(a) / 0.62f; M w{g_, m.base * Xf::T(0, 0.72f, 0) * Xf::RZ(roll), 0, Mode::Toon}; w.tor(0, 0, 0, 1.45f, 1.9f, 1.45f, C(44, 42, 56), PI_F * 0.5f); w.cyl(0, 0, 0, 0.8f, 0.24f, 0.8f, C(255, 214, 70), PI_F * 0.5f); for (int i = 0; i < 4; i++) { const float b = i * PI_F * 0.5f; w.sph(std::sin(b) * 0.24f, std::cos(b) * 0.24f, -0.12f, 0.13f, C(120, 90, 40)); } g_.add(P_BOX, Xf::T(q.x, 0.04f, q.z) * Xf::RY(yaw) * Xf::S(1.3f, 0.01f, 0.5f), C(0, 0, 0), Mode::Shadow, 0.5f); break; }
      default: {   // falling things and where they will land
        const V3 f = mg.at + V3{o.p.x, 0.08f, o.p.z}; const float u = 1.f - sat(o.p.y / 15.f); g_.add(P_DISC, Xf::T(f) * Xf::S(0.6f + u * 0.9f, 1, 0.6f + u * 0.9f), o.k == MObj::Stink ? C(90, 150, 40) : o.k == MObj::Gold ? C(230, 160, 20) : C(40, 60, 110), Mode::Alpha, 0.25f + 0.45f * u);
        m.base = m.base * Xf::RY(t * 2.f + (float)k) * Xf::RX(0.3f * std::sin(t * 3.f + (float)k)); if (o.k == MObj::Stink) stinkBag(m, t, 1.1f, C(110, 180, 60)); else goodThing(m, o.look, t, o.k == MObj::Gold);
        break; }
    }
  }
  const MiniLook* mine = mg.ph == MiniPh::Cup ? nullptr : miniLook(mg.k);
  if (mine && mine->world) mine->world(c, game, t);
  if (mg.ph == MiniPh::Cup) for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = mg.r[i]; r.on && miniStepY(r.place) > 0) {      // the steps
    const float h = miniStepY(r.place); static const Color sc[3] = {C(255, 214, 70), C(205, 214, 230), C(226, 150, 96)}; const Color a = sc[std::clamp(r.place - 1, 0, 2)]; M m{g_, Xf::T(mg.at.x + r.p.x, mg.at.y, mg.at.z + r.p.z), 0, Mode::Toon};
    m.rboxm(MAT_GLOSS, 0, h * 0.5f, 0, 2.45f, h, 2.4f, 0.12f, a); m.rbox(0, h - 0.08f, 0, 2.6f, 0.18f, 2.55f, 0.07f, C(255, 250, 235)); for (int k = 0; k < 4 - r.place; k++) m.sph((k - (3 - r.place) * 0.5f) * 0.6f, h * 0.5f, -1.22f, 0.4f, 0.4f, 0.1f, C(255, 90, 120));
  }
  if (const MiniTwistState& w = mg.twist; mg.k == MiniKind::Bumper && w.pillOn && mg.playing()) {      // the pill: half red, half white, as in old arcade halls
    const V3 q = mg.at + w.pill; const float pu = 0.5f + 0.5f * std::sin(t * 9.f); g_.add(P_HOOP, Xf::T(q.x, mg.at.y + 0.1f, q.z) * Xf::S(2.3f + 0.5f * pu, 2.f, 2.3f + 0.5f * pu), C(255, 236, 90), Mode::Toon, exOf(0, MAT_EMIT));
    M p{g_, Xf::T(q.x, q.y + 1.f + 0.15f * std::sin(t * 4.f), q.z) * Xf::RY(t * 2.f) * Xf::RZ(0.6f), 0, Mode::Toon}; p.m_(MAT_GLOSS); p.cyl(0, 0.25f, 0, 0.75f, 0.5f, 0.75f, C(240, 60, 80)); p.sph(0, 0.5f, 0, 0.75f, C(240, 60, 80)); p.cyl(0, -0.25f, 0, 0.75f, 0.5f, 0.75f, C(255, 255, 255)); p.sph(0, -0.5f, 0, 0.75f, C(255, 255, 255)); p.eyes(0, 0.35f, 0.38f, 0.08f, 0.13f, 0, 0);
  }
  if (mg.k == MiniKind::Rain && mg.twist.wind > 0 && mg.playing()) { const V3 f = fwdFromYaw(mg.twist.windA); for (int i = 0; i < 22; i++) { const float u = std::fmod(t * 1.3f + i * 0.37f, 1.f), s = (std::fmod(i * 0.618f, 1.f) - 0.5f) * 18.f; const V3 q = mg.at + f * ((u - 0.5f) * 26.f) + V3{-f.z, 0, f.x} * s + V3{0, 1.f + std::fmod(i * 0.37f, 1.f) * 5.f, 0}; g_.add(P_BOX, Xf::T(q) * Xf::RY(mg.twist.windA) * Xf::S(0.07f, 0.07f, 2.6f), C(255, 255, 255), Mode::Alpha, 0.6f * std::sin(u * PI_F)); } }
  if (mg.k == MiniKind::Sausage && mg.playing()) for (const auto& b : mg.twist.blob) {
    const V3 q = mg.at + b.p; if (b.lies > 0) { const float k = std::min(1.f, b.lies * 2.f); g_.add(P_DISC, Xf::T(q.x, q.y + 0.09f, q.z) * Xf::S(2.7f * k, 1, 2.3f * k), C(255, 205, 30), Mode::Toon); for (int i = 0; i < 5; i++) { const float a = i * 1.3f + b.id; g_.add(P_DISC, Xf::T(q.x + std::sin(a) * 1.5f, q.y + 0.085f, q.z + std::cos(a) * 1.4f) * Xf::S((0.5f + 0.2f * (i % 3)) * k), C(255, 205, 30), Mode::Toon); } }
    if (b.t <= 0) continue;
    const float u = 1.f - b.t / 1.35f; g_.add(P_DISC, Xf::T(q.x, q.y + 0.08f, q.z) * Xf::S(2.9f, 1, 2.9f), C(255, 90, 40), Mode::Alpha, 0.35f + 0.25f * std::sin(t * 22.f)); g_.add(P_HOOP, Xf::T(q.x, q.y + 0.12f, q.z) * Xf::S(2.9f * (2.f - u), 2.f, 2.9f * (2.f - u)), C(255, 214, 40), Mode::Toon, exOf(0, MAT_EMIT));
    for (int i = 0; i < 4; i++) { const float v = std::max(0.f, u - i * 0.05f); g_.add(P_SPHERE, Xf::T(mg.at.x + b.p.x * v, mg.at.y + 2.6f * (1.f - v) + 14.f * v * (1.f - v), mg.at.z + b.p.z * v) * Xf::S(0.85f - i * 0.17f), C(255, 205, 30), Mode::Toon); }
  }
  if (mg.k == MiniKind::Sausage) {
    M m{g_, Xf::T(mg.at), 0, Mode::Toon}; const float a = mg.ang + (mg.playing() ? mg.omega * (mg.alpha - 1.f) * tune::SIM_DT : 0.f); m.cyl(0, 0.6f, 0, 1.7f, 1.2f, 1.7f, C(255, 214, 70)); m.dome(0, 1.2f, 0, 1.7f, 1.0f, 1.7f, C(255, 240, 200)); m.sph(0, 2.0f, 0, 0.5f, C(240, 84, 100));
    M s{g_, Xf::T(mg.at) * Xf::RY(a), 0, Mode::Toon}; s.eyes(0, 1.5f, 0.62f, 0.14f, 0.2f, 0, 0);
    for (int e = -1; e <= 1; e += 2) { s.rboxm(MAT_GLOSS, 0, 0.42f, e * mg.R * 0.5f, 0.76f, 0.76f, mg.R * 1.0f, 0.36f, C(196, 92, 58)); for (int i = 0; i < 4; i++) s.box(0, 0.79f, e * (2.2f + i * 1.7f), 0.36f, 0.05f, 0.14f, C(130, 54, 34), 0.5f); s.sph(0, 0.42f, e * mg.R * 1.0f, 0.24f, C(150, 70, 44)); }
  }
  for (int i = 0; i < MINI_RUNNERS; i++) {
    const MiniRunner& r = mg.r[i]; if (!r.on || (r.out && r.p.y < -30.f)) continue;
    float yaw; const V3 p = miniWorld(game, r, mg.alpha, &yaw); const Color col = miniColor(game, i); const bool phone = i == 2 && mg.pad.on, gary = i == 2 && !phone;
    const float sp = race ? r.v.z : lenXZ(r.v), sq = clampf(r.squash, -0.5f, 0.5f), sy = 1.f - sq * 0.4f, sx = 1.f + sq * 0.25f, hop = sat(sp / 5.f);
    const float ground = race ? 0.f : mg.at.y; const bool over = race || (!miniTrack(mg.k) && lenXZ(r.p) < mg.R && !(mg.ph == MiniPh::Cup && r.place < 4) && !(r.fall > 0 && miniLook(mg.k) && miniLook(mg.k)->ownFloor));   // no ring over a hole
    if (over && p.y >= ground - 0.1f) g_.add(P_DISC, Xf::T(p.x, ground + 0.07f, p.z) * Xf::RY(yaw) * Xf::S(race ? 1.8f : 1.5f, 1, race ? 2.8f : 1.5f), C(0, 0, 0), Mode::Shadow, 0.55f);
    if (over && !race) g_.add(P_HOOP, Xf::T(p.x, ground + 0.1f, p.z) * Xf::S(2.5f, 1, 2.5f), col, Mode::Toon, exOf(0, MAT_EMIT));
    const float tip = r.fall > 0 && r.fall < 1.3f ? r.fall * 5.f : 0.f;
    Xf root = Xf::T(p) * Xf::RY(yaw) * Xf::RX(race ? clampf(-r.v.y * 0.04f, -0.3f, 0.3f) : tip) * Xf::RZ(race ? r.steer * 0.1f : 0.f) * Xf::S((race ? 1.f : 1.28f) * sx, (race ? 1.f : 1.28f) * sy, (race ? 1.f : 1.28f) * sx); M m{g_, root, 0, Mode::Toon};
    Pose P; P.root = root; P.legPh = r.walk * 2.2f; P.legAmp = race ? 0.f : std::min(1.f, sp / 5.f); P.lean = race ? 0.f : 0.22f * hop; P.arms = r.fall > 0 ? Arms::Flail : r.dashT > 0 ? Arms::Up : Arms::Hang; P.armPh = t * 2.f; P.mouth = r.fall > 0 || r.stun > 0 ? 0.9f : race ? 0.25f + 0.4f * sat(r.boost) : 0.15f; P.smile = 0.6f; P.dizzy = r.stun > 0 || r.spin > 0 ? 1.f : 0.f; P.shadowScale = 0.f;
    if (const float b = mg.twist.big[i]; mg.k == MiniKind::Bumper && b > 0 && r.fall <= 0) { const float k = 1.f + 0.6f * std::min({1.f, (5.f - b) * 4.f + 0.2f, b * 2.f}); root = root * Xf::S(k); P.root = root; m.base = root; P.mouth = 0.7f; }      // the giant
    if (r.stun > 0) P.arms = Arms::Flail;
    if (mg.k == MiniKind::Potato && mg.holder == i) { P.arms = Arms::Up; P.mouth = 0.9f; P.panic = 1.f; }
    if (mg.k == MiniKind::Rain && r.stun <= 0) { P.arms = Arms::Up; }
    if (mine && mine->pose && mg.ph != MiniPh::Result) { mine->pose(game, i, P, root, t); P.root = root; m.base = root; }
    if (mg.ph == MiniPh::Result || mg.ph == MiniPh::Cup || (mg.ph == MiniPh::Finish && !race)) { if (r.place == 1) { P.arms = Arms::Up; P.mouth = 0.8f; P.root = P.root * Xf::T(0, std::fabs(std::sin(t * 7.f)) * 0.35f, 0); m.base = P.root; } else { P.arms = Arms::Hang; P.roll = std::sin(t * 2.f + i) * 0.08f; } }
    if (mg.k == MiniKind::Potato && r.honk > 0) P.soot = 0.f, P.flash = 0.f;
    float bodyY = 0.f;
    if (race) {
      const float roll = r.walk * 1.8f;
      if (gary) miniGary(m, game, t, roll);
      else { kart(m, col, r.steer, roll, i == 3); if (phone) { M q = m; q.base = q.base * Xf::T(0, 0.45f, -0.35f) * Xf::S(0.85f); phoneGuy(q, t, 0, false); } }
      if (r.boost > 0) for (int s = -1; s <= 1; s += 2) { const float f = 0.6f + 0.25f * std::sin(t * 40.f + s); M q = m; q.m_(MAT_EMIT); q.cone(s * 0.36f, 0.72f, -1.5f - f * 0.3f, 0.34f, f * 1.2f, 0.34f, C(255, 170, 50), -PI_F * 0.5f); q.cone(s * 0.36f, 0.72f, -1.45f - f * 0.15f, 0.2f, f * 0.7f, 0.2f, C(255, 240, 150), -PI_F * 0.5f); }
      if (const float b = mg.twist.bubble[i]; b > 0 && (b > 1.5f || std::fmod(t, 0.2f) < 0.12f)) { const float k = 3.3f + 0.12f * std::sin(t * 6.f); g_.add(P_SPHERE, Xf::T(p.x, p.y + 1.15f, p.z) * Xf::S(k, k * 0.92f, k), C(150, 220, 255), Mode::Alpha, 0.3f); drawBillboard(c, p + V3{0.55f, 2.1f, 0} - c.camFwd * 1.2f, 0.7f, C(255, 255, 255), Mode::Glow, 0.8f); }
      if (r.honk > 0) g_.add(P_HOOP, Xf::T(p.x, 0.5f, p.z) * Xf::S((0.6f - r.honk) * 50.f), C(255, 220, 90), Mode::Alpha, r.honk);
      P.root = root * Xf::T(0, i == 3 ? 0.42f : 0.36f, i == 3 ? -0.42f : -0.3f); P.sit = 1.f; if (P.arms == Arms::Hang) { P.arms = Arms::Carry; } P.roll = -r.steer * 0.2f;
    } else if (mg.k == MiniKind::Bumper && !gary) {   // a round bin with a tyre round its tummy
      m.cyl(0, 0.52f, 0, 1.15f, 0.9f, 1.15f, col); m.tor(0, 0.6f, 0, 1.75f, 1.75f, 1.75f, C(44, 42, 56), 0, 0); m.tor(0, 0.98f, 0, 1.25f, 1.25f, 1.25f, mulc(col, 0.75f)); m.eyes(0, 0.86f, 0.62f, 0.11f, 0.16f, 0, 0);
      bodyY = 0.42f; P.legAmp = 0; P.arms = r.fall > 0 || r.stun > 0 ? Arms::Flail : Arms::Up;
      for (int s = -1; s <= 1; s += 2) { m.sph(s * 0.25f, 0.08f, std::sin(r.walk * 2.2f + (s > 0 ? PI_F : 0.f)) * 0.3f * hop, 0.3f, 0.2f, 0.42f, C(70, 50, 35)); }
      P.root = P.root * Xf::T(0, bodyY, 0);
    }
    if (gary && !race) { M q = m; q.base = q.base * Xf::S(0.95f); miniGary(q, game, t, r.walk); if (mg.k == MiniKind::Bumper) q.tor(0, 0.55f, 0, 2.0f, 1.9f, 2.0f, C(44, 42, 56)); }
    else if (phone && !race) phoneGuy(m, t, hop, mg.k != MiniKind::Bumper);
    else if (i != 2) { const Look look = i < 2 ? lookForCrew(game.pl[i].ch, game.pl[i].col) : lookForResident(ResKind::Grandma, 1); const Rig& rig = rigFor(g_, look); updateAnim(miniAnim[i], P, p, 1.f / 60.f, rig); drawBean(g_, look, P, miniAnim[i], t); }
    if (mine && mine->extra) mine->extra(c, game, i, m, t, col);
    if (r.fall > 1.3f && !r.out) brolly(m, col);
    if (mg.k == MiniKind::Rain) { M q{g_, root, 0, Mode::Toon}; const float y = gary ? 1.95f : 2.15f; q.cyl(0, y, 0, 1.25f, 0.5f, 1.25f, col); q.cyl(0, y + 0.26f, 0, 1.1f, 0.03f, 1.1f, mulc(col, 0.45f)); q.tor(0, y + 0.25f, 0, 1.35f, 1.35f, 1.35f, C(255, 255, 255));
      const float hot = mg.twist.hot[i]; for (int k = 0; k < (hot > 0 ? 7 : 0); k++) { const float a = k * TAU_F / 7.f + t * 2.f, f = 0.7f + 0.3f * std::sin(t * 23.f + k * 2.f); q.m_(MAT_EMIT); q.cone(std::sin(a) * 0.55f, y + 0.5f + 0.3f * f, std::cos(a) * 0.55f, 0.42f, 0.95f * f, 0.42f, k & 1 ? C(255, 150, 40) : C(255, 225, 90)); }
      if (hot <= 0) for (int k = 0; k < mg.twist.streak[i]; k++) { q.m_(MAT_EMIT); q.sph((k - 2.f) * 0.3f, y - 0.02f, 0.62f, 0.22f, C(255, 214, 60)); } }   // everybody carries a basket on the head
    if (mg.k == MiniKind::Potato && mg.holder == i) { const float u = 1.f - sat(mg.fuse / std::max(0.1f, mg.fuse0)); M q{g_, Xf::T(p.x, p.y + 2.6f, p.z) * Xf::RY(yaw) * Xf::RZ(std::sin(t * (8.f + u * 26.f)) * 0.12f), u > 0.6f && std::fmod(t, 0.2f) < 0.1f ? 0.5f : 0.f, Mode::Toon}; stinkBag(q, t * (1.f + u * 2.f), 1.15f + u * 0.7f, mixcol(C(120, 190, 70), C(240, 110, 60), u)); }
    if (mg.k == MiniKind::Potato && r.honk > 0) for (int k = 0; k < 3; k++) drawBillboard(c, p + V3{std::sin(t * 2.f + k * 2.1f) * 0.6f, 1.6f + 0.4f * std::sin(t * 3.f + k), std::cos(t * 2.f + k * 2.1f) * 0.6f}, 0.7f, C(150, 220, 80), Mode::Alpha, 0.35f);
  }
}

// what the phone sends into the street: a grumpy little rain cloud, a parachute, a glitter ball
void Scene::drawGadgets(DrawCtx& c, const Game& game) {
  const GadgetSim& G = game.gadgets; if (game.mini.race()) return; const V3 tp = game.tr.pos; const float t = time;
  if (G.rainT > 0) {
    const float k = std::min(1.f, std::min(G.rainT * 2.f, (4.5f - G.rainT) * 3.f)); M m{g_, Xf::T(tp.x, 6.1f + 0.15f * std::sin(t * 3.f), tp.z) * Xf::RY(game.tr.yaw) * Xf::S(std::max(0.01f, k)), 0, Mode::Toon};
    const Color a = C(150, 170, 205), b = C(120, 140, 180); m.sph(0, 0, 0, 3.4f, 1.9f, 3.6f, a); m.sph(-0.9f, 0.1f, 1.9f, 2.5f, 1.6f, 2.5f, b); m.sph(0.8f, 0.2f, -1.9f, 2.8f, 1.8f, 2.8f, b); m.sph(0.7f, 0.7f, 0.7f, 2.2f, 1.7f, 2.2f, a); m.eyes(0, 0.1f, 3.1f, 0.3f, 0.42f, 0, -0.2f);
  }
  if (G.item >= 0 && G.item < (int)game.items.size() && game.items[G.item].alive) {
    const V3 p = game.items[G.item].pos; const float sw = 0.12f * std::sin(G.itemT * 3.f); M m{g_, Xf::T(p.x, p.y, p.z) * Xf::RZ(sw), 0, Mode::Toon};
    m.dome(0, 3.0f, 0, 3.2f, 1.7f, 3.2f, C(255, 110, 140)); m.tor(0, 3.0f, 0, 3.2f, 3.2f, 3.2f, C(255, 255, 255));
    for (int i = 0; i < 4; i++) { const float a = i * PI_F * 0.5f + 0.4f; g_.add(P_CYL, m.base * between(V3{0, 0.9f, 0}, V3{std::sin(a) * 1.5f, 3.0f, std::cos(a) * 1.5f}, 0.05f), C(250, 250, 250), Mode::Toon); }
  }
  if (G.discoT > 0) {
    const float y = 6.0f + 4.f * std::max(0.f, 1.f - (9.f - G.discoT) * 2.f) + 4.f * std::max(0.f, 1.f - G.discoT * 2.f); M m{g_, Xf::T(tp.x, y, tp.z) * Xf::RY(t * 2.f), 0, Mode::Toon};
    m.m_(MAT_METAL); m.sph(0, 0, 0, 1.7f, C(220, 225, 240)); static const Color dc[5] = {C(255, 90, 140), C(255, 214, 70), C(110, 210, 255), C(150, 240, 130), C(190, 140, 255)};
    for (int i = 0; i < 22; i++) { const float a = i * 2.4f, h = 1.f - 2.f * (i + 0.5f) / 22.f, r = std::sqrt(1.f - h * h); m.rboxm(MAT_EMIT, std::sin(a) * r * 0.82f, h * 0.82f, std::cos(a) * r * 0.82f, 0.24f, 0.24f, 0.12f, 0.02f, dc[(i + (int)(t * 6.f)) % 5], a); }
    for (int i = 0; i < 10; i++) { const float a = t * 0.9f + i * TAU_F / 10.f, r = 4.f + 2.5f * std::sin(t * 0.7f + i * 2.f); g_.add(P_DISC, Xf::T(tp.x + std::sin(a) * r, 0.09f, tp.z + std::cos(a) * r) * Xf::S(1.3f, 1, 1.3f), dc[i % 5], Mode::Add, 0.5f); }
  }
}

Camera3D Scene::miniCamera(const Game& game, int vp, float dt, float aspect) {
  const MiniGame& m = game.mini; ViewCam& vc = cams[std::clamp(vp, 0, 1)]; V3 pos, tgt; float fov = 52.f;
  if (m.k == MiniKind::Race) {
    const MiniRunner& r = m.r[std::clamp(vp, 0, 1)]; const V3 p = miniWorld(game, r, m.alpha); const Route& R = game.world.route; const float s = m.s0 + lerpf(r.pp.z, r.p.z, m.alpha), x = lerpf(r.pp.x, r.p.x, m.alpha);
    pos = R.posAt(std::max(0.f, s - 7.6f), x * 0.8f) + V3{0, 3.7f + r.p.y * 0.3f, 0}; if (s < 7.6f) pos = pos - fwdFromYaw(R.yawAt(0)) * (7.6f - s);
    tgt = R.posAt(s + 6.f, x * 0.7f) + V3{0, 1.2f + r.p.y * 0.5f, 0}; fov = 58.f + 8.f * sat(r.boost) + (aspect < 1.2f ? 6.f : 0.f);
    if (m.ph == MiniPh::Intro) { const float u = smooth(m.t / 2.5f), a = R.yawAt(s) + PI_F + (1.f - u) * 2.4f; pos = V3{p.x, 0, p.z} + fwdFromYaw(a) * lerpf(11.f, 7.6f, u) + V3{0, lerpf(2.2f, 3.7f, u), 0}; tgt = v3(lerpf(p.x, tgt.x, u), 1.2f, lerpf(p.z, tgt.z, u)); }
    if (r.done && m.ph != MiniPh::Intro) { const float a = R.yawAt(s) + 0.5f + (m.ph == MiniPh::Result ? m.t * 0.25f : 0.f); pos = p + fwdFromYaw(a) * 6.5f + V3{0, 2.6f, 0}; tgt = p + V3{0, 1.1f, 0}; }
  } else if (const MiniLook* l = miniLook(m.k); l && l->camera && m.ph != MiniPh::Cup) { l->camera(game, std::clamp(vp, 0, 1), aspect, pos, tgt, fov);
  } else {
    const float k = std::max(1.f, 1.5f / std::max(aspect, 0.4f)); float d = 1.f; V3 f = m.at;
    if (m.ph == MiniPh::Intro) d = 1.f + 1.6f * (1.f - smooth(m.t / 1.8f));
    if (m.ph == MiniPh::Result && m.winner >= 0) { const float u = smooth(m.t / 1.2f); d = lerpf(1.f, 0.55f, u); f = f + flat(m.r[m.winner].p) * u; }
    if (m.ph == MiniPh::Cup) { d = 0.62f; f.y += 2.1f; }
    tgt = f + V3{0, 0.4f, -0.8f * d}; pos = f + V3{0, 17.f * k * d, -15.5f * k * d}; fov = 46.f; if (m.ph == MiniPh::Cup) pos = f + V3{std::sin(m.t * 0.4f) * 2.f, 4.2f * k, -13.f * k};
  }
  const bool cut = !vc.init || distXZ(vc.pos, pos) > 25.f || std::fabs(vc.pos.y - pos.y) > 20.f; const float k = cut ? 1.f : miniTrack(m.k) ? dampT(14.f, dt) : dampT(8.f, dt);
  vc.pos = Vector3Lerp(vc.pos, pos, k); vc.target = Vector3Lerp(vc.target, tgt, k); vc.fov = lerpf(vc.fov, fov, cut ? 1.f : dampT(6.f, dt)); vc.init = vc.mini = true;
  const float sh = std::max(shakeAmt, game.shake) * 0.2f; const V3 j{std::sin(time * 61.f) * sh, std::sin(time * 53.f + 1.f) * sh, 0};
  Camera3D cam{}; cam.position = vc.pos + j; cam.target = vc.target + j; cam.up = {0, 1, 0}; cam.fovy = vc.fov; cam.projection = CAMERA_PERSPECTIVE; return cam;
}

}  // namespace cc
