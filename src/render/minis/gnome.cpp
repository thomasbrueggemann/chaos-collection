// GNOME ALONE: a front garden with a gnome as big as a shed, his cookie jar, and four people who hope to pass for garden gnomes.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK = C(20, 15, 40), HAT = C(226, 50, 60), SKIN = C(255, 206, 170), SNOW = C(252, 252, 255), COOKIE = C(214, 150, 80);

static void cookie(M m, float x, float y, float z, float s, float rx) { M q{m.g, m.base * Xf::T(x, y, z) * Xf::RX(rx), 0, Mode::Toon}; q.cyl(0, 0, 0, s, s * 0.22f, s, COOKIE); for (int i = 0; i < 4; i++) q.sph(std::sin(i * 1.7f) * s * 0.27f, s * 0.11f, std::cos(i * 1.7f) * s * 0.27f, s * 0.2f, s * 0.12f, s * 0.2f, C(90, 50, 40)); }

static void carton(M m, float s, float t, bool eyes);
static void giant(M m, const MiniGnomeState& s, float t) {      // stands at 0, faces +z
  const bool warn = s.ph == GnomePh::Warn, look = s.ph == GnomePh::Look; const float sway = s.ph == GnomePh::Hum ? std::sin(t * 5.2f) * 0.07f : 0.f, itch = warn ? std::sin(t * 48.f) * 0.05f : 0.f, puff = 1.f + 0.05f * s.huff * std::sin(t * 40.f); m.base = m.base * Xf::RZ(sway + itch) * Xf::S(puff, 1.f, puff);
  for (int e = -1; e <= 1; e += 2) m.sph(e * 0.75f, 0.28f, 0.45f, 1.1f, 0.7f, 1.6f, C(110, 66, 44));
  m.sph(0, 1.35f, 0, 3.6f, 2.7f, 3.0f, C(60, 120, 225)); m.cyl(0, 1.12f, 0, 3.55f, 0.36f, 3.0f, C(80, 48, 36)); m.rboxm(MAT_METAL, 0, 1.12f, 1.48f, 0.7f, 0.55f, 0.2f, 0.08f, C(255, 214, 70));
  m.sph(0, 2.65f, 0.1f, 2.3f, 1.9f, 2.1f, SKIN); m.sph(0, 2.55f, -0.35f, 2.45f, 1.5f, 1.75f, SNOW);      // the head and the white hair behind
  const float jaw = look ? 0.12f * std::fabs(std::sin(t * 13.f)) * (s.huff > 0 ? 1.f : 0.2f) : 0.f; m.sph(0, 1.95f - jaw, 0.85f, 2.0f, 1.5f, 1.0f, SNOW); m.cone(0, 1.05f - jaw, 1.15f, 1.5f, 1.4f, 0.9f, SNOW, PI_F); m.sph(0, 2.62f, 1.25f, 0.62f, 0.55f, 0.55f, C(255, 150, 130));
  for (int e = -1; e <= 1; e += 2) m.sph(e * 0.42f, 2.32f, 1.2f, 0.85f, 0.34f, 0.4f, SNOW);
  if (look) { M q = m; const float gx = std::sin(t * 3.5f) * 0.2f; for (int e = -1; e <= 1; e += 2) { q.sph(e * 0.62f, 2.95f, 1.0f, 1.32f, 1.36f, 1.0f, INK); q.m_(MAT_EMIT); q.sph(e * 0.62f, 2.95f, 1.08f, 1.18f, 1.22f, 1.0f, C(255, 236, 70)); q.m_(MAT_NONE); q.sph(e * 0.62f + gx, 2.93f, 1.5f, 0.42f, 0.5f, 0.3f, INK); } for (int e = -1; e <= 1; e += 2) q.rbox(e * 0.62f, 3.6f, 1.42f, 1.2f, 0.26f, 0.3f, 0.1f, SNOW, 0, 0, e * 0.38f); }
  else m.eyes(0, 2.95f, 1.0f, 0.3f, 0.44f, 0, 0);
  // the hat: its tip flops, and jumps when something itches
  const float flop = warn ? 0.5f * std::sin(t * 30.f) : 0.18f * std::sin(t * 2.6f); m.cyl(0, 3.55f, -0.1f, 2.6f, 0.3f, 2.5f, mulc(HAT, 0.8f)); m.cone(0, 4.2f, 0, 2.35f, 1.5f, 2.25f, HAT); M h{m.g, m.base * Xf::T(0, 4.55f, 0) * Xf::RZ(flop) * Xf::RX(-0.5f), 0, Mode::Toon}; h.cone(0, 0.55f, 0, 1.15f, 1.5f, 1.1f, HAT); h.sph(0, 1.3f, 0, 0.5f, C(255, 230, 120));
  for (int e = -1; e <= 1; e += 2) {      // hands on the back, or on the hips when he looks
    const V3 a{e * 1.55f, 1.95f, 0}, b = look ? V3{e * 2.35f, 1.4f, 0.35f} : V3{e * 1.95f, 1.25f, -0.9f}, c = look ? V3{e * 1.6f, 1.0f, 0.95f} : V3{e * 0.45f, 1.1f, -1.55f}; m.g.add(P_CYL, m.base * between(a, b, 0.6f), C(60, 120, 225), Mode::Toon); m.g.add(P_CYL, m.base * between(b, c, 0.56f), C(60, 120, 225), Mode::Toon); m.sph(b.x, b.y, b.z, 0.62f, C(60, 120, 225)); m.sph(c.x, c.y, c.z, 0.7f, C(255, 214, 70));
  }
}

static void world(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniGnomeState& s = mg.gnome; Gfx& G = c.g; const V3 at = mg.at; const bool play = mg.ph == MiniPh::Play, look = play && s.ph == GnomePh::Look; M m{G, Xf::T(at), 0, Mode::Toon};
  // the lawn, a path of stepping stones, a flower bed as start line
  G.add(P_DISC, Xf::T(at.x, at.y + 0.055f, at.z) * Xf::S(18.f, 1, 18.f), C(122, 206, 96), Mode::Toon);
  for (int i = 0; i < 16; i++) { const float z = -7.05f + (i / 4) * 3.6f + (i % 4) * 0.45f; m.box(0, 0.06f, z, 2.f * std::sqrt(80.f - sqr(std::fabs(z) + 0.2f)), 0.02f, 0.46f, C(104, 190, 82)); }
  for (int i = 0; i < 9; i++) { const float z = -4.6f + i * 0.95f; G.add(P_CYL, Xf::T(at.x + std::sin(i * 2.1f) * 0.45f, at.y + 0.08f, at.z + z) * Xf::S(1.25f, 0.08f, 0.8f), i & 1 ? C(222, 214, 200) : C(204, 196, 184), Mode::Toon); }
  for (int i = 0; i < 9; i++) { const float x = -5.2f + i * 1.3f, z = -8.75f + 0.09f * x * x * 0.6f; if (std::hypot(x, z) > 9.05f) continue; static const Color fc[3] = {C(255, 110, 150), C(255, 214, 70), C(255, 255, 255)}; m.sph(x, 0.16f, z, 0.9f, 0.34f, 0.6f, C(60, 150, 70)); m.sph(x, 0.42f, z, 0.42f, 0.3f, 0.42f, fc[i % 3]); m.sph(x, 0.56f, z, 0.17f, C(255, 170, 50)); }
  for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 3; i++) {      // toadstools left and right
    const float x = e * (7.6f - 0.7f * i * i * 0.5f), z = -2.4f + i * 3.1f, k = 0.8f + 0.25f * ((i + (e > 0)) % 2); m.cyl(x, 0.35f * k, z, 0.4f * k, 0.7f * k, 0.4f * k, C(255, 244, 224)); m.dome(x, 0.62f * k, z, 1.35f * k, 0.75f * k, 1.35f * k, C(240, 80, 90)); for (int d = 0; d < 3; d++) m.sph(x + std::sin(d * 2.1f) * 0.36f * k, 0.92f * k, z + std::cos(d * 2.1f) * 0.36f * k, 0.24f * k, SNOW); }
  if (play && s.boxOn) { const V3 q = at + s.box; const float pu = 0.5f + 0.5f * std::sin(t * 7.f); G.add(P_HOOP, Xf::T(q.x, at.y + 0.14f, q.z) * Xf::S(2.7f + 0.4f * pu, 2.f, 2.7f + 0.4f * pu), C(255, 236, 90), Mode::Toon, exOf(0, MAT_EMIT)); carton(M{G, Xf::T(q.x, at.y + 0.1f + 0.1f * pu, q.z) * Xf::RY(0.4f + 0.2f * std::sin(t * 2.f)), 0, Mode::Toon}, 1.f, t, false); }
  if (look) G.add(P_DISC, Xf::T(at.x, at.y + 0.13f, at.z) * Xf::S(18.f, 1, 18.f), C(255, 60, 40), Mode::Alpha, 0.26f + 0.06f * std::sin(t * 12.f));
  // the jar, with a ring that says how close is close enough
  G.add(P_HOOP, Xf::T(at.x, at.y + 0.16f, at.z + GNOME_JAR) * Xf::S(3.9f + 0.15f * std::sin(t * 5.f)), C(255, 230, 60), Mode::Toon, exOf(0, MAT_EMIT));
  { M j{G, Xf::T(at.x, at.y, at.z + GNOME_JAR) * Xf::RY(PI_F), 0, Mode::Toon}; j.m_(MAT_GLOSS); j.cyl(0, 0.75f, 0, 1.7f, 1.3f, 1.7f, C(120, 205, 250)); j.sph(0, 0.35f, 0, 1.95f, 0.8f, 1.95f, C(100, 190, 240)); j.tor(0, 1.42f, 0, 1.85f, 1.6f, 1.85f, SNOW); j.m_(MAT_NONE); for (int i = 0; i < 6; i++) cookie(j, std::sin(i * 1.05f) * 0.42f, 1.55f + 0.1f * (i % 3), std::cos(i * 1.05f) * 0.42f, 0.78f, 0.5f - 0.2f * i); cookie(j, 0, 2.0f, 0.1f, 1.0f, 0.95f); j.rbox(0, 0.75f, 0.86f, 0.95f, 0.5f, 0.06f, 0.04f, SNOW); for (int e = -1; e <= 1; e += 2) j.sph(e * 0.2f, 0.78f, 0.9f, 0.12f, INK); }
  // the owner; when he looks he bends forward and grows
  const float k = smooth(s.turn), big = 0.92f + 0.14f * k; const MiniGnomeState idle{}; giant(M{G, Xf::T(at.x, at.y, at.z + GNOME_Z - 0.5f * k) * Xf::RY(PI_F * k) * Xf::RX(-0.2f * k) * Xf::S(big), 0, Mode::Toon}, play ? s : idle, t);
  for (int i = 0; i < MINI_RUNNERS; i++) if (mg.r[i].on && s.seen[i] > 0) for (int e = -1; e <= 1; e += 2) G.add(P_CYL, between(at + V3{e * 0.6f, 3.2f, GNOME_Z - 1.9f}, at + s.from[i] + V3{0, 1.f, 0}, 0.34f), C(255, 236, 90), Mode::Alpha, 0.55f * sat(s.seen[i] * 3.f));
  if (play && s.ph == GnomePh::Warn) { M w{G, Xf::T(at.x - 3.1f, at.y + 2.2f, at.z + GNOME_Z - 1.6f) * Xf::RX(0.5f) * Xf::S(1.f + 0.15f * std::sin(t * 30.f)), 0, Mode::Toon}; w.m_(MAT_EMIT); w.cone(0, 0.5f, 0, 0.75f, 1.7f, 0.75f, C(255, 160, 30), PI_F); w.sph(0, -0.7f, 0, 0.6f, C(255, 160, 30)); }
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {
  const MiniGnomeState& s = g.mini.gnome; const MiniRunner& r = g.mini.r[i];
  if (s.fly[i] > 0) { root = root * Xf::T(0, 0.9f, 0) * Xf::RX(-s.fly[i] / GNOME_FLY * TAU_F * (s.won[i] ? 1.f : 2.f)) * Xf::T(0, -0.9f, 0); P.arms = s.won[i] ? Arms::Up : Arms::Flail; P.mouth = 0.9f; P.legAmp = 0; return; }
  if (g.mini.ph != MiniPh::Play || r.stun > 0) return;
  static const Arms freeze[4] = {Arms::Flex, Arms::Spread, Arms::Up, Arms::Point};
  if (s.ph == GnomePh::Look) { P.arms = freeze[i]; P.legAmp = 0; P.lean = 0; P.mouth = 0; P.smile = 1.f; P.blink = 0; root = root * Xf::RX(0.04f * std::sin(t * 31.f + i)); }      // not a muscle... nearly
  else if (r.dashT <= 0 && lenXZ(r.v) > 0.6f) { P.arms = Arms::Carry; P.lean = 0.3f; P.legAmp = 0.8f; root = root * Xf::T(0, 0.12f * std::fabs(std::sin(r.walk * 2.2f)), 0); }      // on tiptoe
}

static void carton(M m, float s, float t, bool eyes) {      // stands at 0: open below, a slit to look out of
  const Color a = C(214, 164, 104), b = C(180, 130, 78); m.rbox(0, 0.85f * s, 0, 1.75f * s, 1.5f * s, 1.6f * s, 0.05f, a); m.box(0, 1.61f * s, 0, 0.34f * s, 0.02f, 1.62f * s, C(240, 214, 150)); for (int e = -1; e <= 1; e += 2) m.rbox(e * 1.0f * s, 1.62f * s, 0, 0.6f * s, 0.06f, 1.5f * s, 0.02f, b, 0, 0, -e * 0.5f);
  for (int e = -1; e <= 1; e += 2) { m.rbox(0, 1.0f * s, e * 0.81f * s, 0.95f * s, 0.26f * s, 0.03f, 0.01f, INK); if (eyes) m.eyes(0, 1.0f * s, e * 0.82f * s, 0.09f * s, 0.16f * s, std::sin(t * 4.f) * 0.5f, 0); m.cone(0.5f * s, 0.5f * s, e * 0.81f * s, 0.26f * s, 0.34f * s, 0.03f, C(200, 60, 60)); }
}

static void extra(DrawCtx& c, const Game& g, int i, M m, float t, Color col) {
  (void)c; const MiniGnomeState& s = g.mini.gnome; if (g.mini.ph == MiniPh::Play && s.boxed[i]) { carton(m, i == 2 ? 1.35f : 1.2f, t, true); return; } const float k = g.mini.ph == MiniPh::Play ? s.statue[i] : 0.f, top = i == 2 ? 1.55f : 1.5f;
  if (k > 0.05f) { const float q = k * (1.f + 0.2f * std::sin(k * PI_F)), w = i == 2 ? 1.25f : 1.f; m.cyl(0, top, 0, 0.95f * q * w, 0.14f * q, 0.95f * q * w, mulc(col, 0.75f)); m.cone(0, top + 0.6f * q, 0, 0.85f * q * w, 1.2f * q, 0.85f * q * w, col); m.sph(0, top + 1.2f * q, 0, 0.26f * q, SNOW); m.cone(0, top - 0.62f, i == 2 ? 0.68f : 0.42f, 0.6f * q * w, 0.75f * q, 0.3f * q, SNOW, PI_F); }      // hat and beard: a perfectly normal garden gnome
  if (s.fly[i] > 0 && s.won[i]) cookie(m, 0, 2.5f, 0, 1.1f, 1.2f + 0.2f * std::sin(t * 9.f));
}

static void sign(float x, float y, float r, int k, float t) {      // k 0 sneak, 1 careful, 2 freeze: three colours, three shapes
  using namespace ui;
  if (k == 2) { DrawPoly(Vector2{x, y}, 8, r * 1.12f, 22.5f, INK); DrawPoly(Vector2{x, y}, 8, r, 22.5f, C(225, 45, 60)); for (int e = -1; e <= 1; e += 2) { DrawEllipse((int)(x + e * r * 0.36f), (int)(y - r * 0.08f), r * 0.32f, r * 0.4f, WHITE); DrawCircle((int)(x + e * r * 0.36f + std::sin(t * 3.5f) * r * 0.12f), (int)(y - r * 0.02f), r * 0.15f, INK); } }
  else if (k == 1) { const float s = r * (1.f + 0.08f * std::sin(t * 34.f)); DrawTriangle(Vector2{x, y - s * 1.25f}, Vector2{x - s * 1.25f, y + s * 0.9f}, Vector2{x + s * 1.25f, y + s * 0.9f}, INK); DrawTriangle(Vector2{x, y - s * 0.98f}, Vector2{x - s, y + s * 0.76f}, Vector2{x + s, y + s * 0.76f}, C(255, 170, 40)); text("!", x, y - s * 0.55f, s * 1.3f, INK, Center, C(0, 0, 0, 0)); }
  else { DrawCircle((int)x, (int)y, r * 1.08f, INK); DrawCircle((int)x, (int)y, r * 0.96f, C(80, 205, 120)); const float b = std::sin(t * 8.f) * r * 0.08f; DrawTriangle(Vector2{x, y - r * 0.68f + b}, Vector2{x - r * 0.52f, y - r * 0.02f + b}, Vector2{x + r * 0.52f, y - r * 0.02f + b}, WHITE); DrawRectangle((int)(x - r * 0.2f), (int)(y - r * 0.05f + b), (int)(r * 0.4f), (int)(r * 0.6f), WHITE); }
}

static void hud(const Game& g, Rectangle F, float t) {
  const MiniGnomeState& s = g.mini.gnome; if (g.mini.ph != MiniPh::Play) return; const float u = F.height / 1080.f, x = std::max(160 * u, F.width * 0.105f), y = F.height * 0.42f; const int k = (int)s.ph; const float r = (k == 2 ? 128.f : k == 1 ? 112.f : 96.f) * u; static const char* w[3] = {"SNEAK!", "UH-OH...", "FREEZE!"}; static const Color wc[3] = {{150, 255, 170, 255}, {255, 200, 70, 255}, {255, 120, 110, 255}};
  if (k == 2) { const float b = 22 * u; const Color c = C(225, 45, 60, 220); DrawRectangle(0, 0, (int)F.width, (int)b, c); DrawRectangle(0, (int)(F.height - b), (int)F.width, (int)b + 1, c); DrawRectangle(0, 0, (int)b, (int)F.height, c); DrawRectangle((int)(F.width - b), 0, (int)b + 1, (int)F.height, c); }
  for (int e = 0; e < 2; e++) { const float cx = e ? F.width - x : x; sign(cx, y, r, k, t); ui::text(w[k], cx, y + r * 1.22f, (k == 2 ? 62 : 48) * u, wc[k], ui::Center, INK, 4 * u); }
}

static void art(float x, float y, float r, float t) {
  const bool look = std::fmod(t, 2.4f) > 1.4f; const float q = look ? 0.f : std::sin(t * 6.f) * 0.03f * r; x += q;
  DrawTriangle(Vector2{x + r * 0.05f, y - r * 0.92f}, Vector2{x - r * 0.52f, y - r * 0.05f}, Vector2{x + r * 0.52f, y - r * 0.05f}, INK); DrawTriangle(Vector2{x + r * 0.04f, y - r * 0.82f}, Vector2{x - r * 0.44f, y - r * 0.09f}, Vector2{x + r * 0.44f, y - r * 0.09f}, HAT);
  DrawCircle((int)x, (int)(y + r * 0.2f), r * 0.46f, INK); DrawCircle((int)x, (int)(y + r * 0.2f), r * 0.42f, look ? SKIN : SNOW);
  if (look) { for (int e = -1; e <= 1; e += 2) { DrawCircle((int)(x + e * r * 0.17f), (int)(y + r * 0.08f), r * 0.18f, INK); DrawCircle((int)(x + e * r * 0.17f), (int)(y + r * 0.08f), r * 0.155f, C(255, 240, 90)); DrawCircle((int)(x + e * r * 0.17f), (int)(y + r * 0.08f), r * 0.06f, INK); } DrawTriangle(Vector2{x - r * 0.4f, y + r * 0.3f}, Vector2{x, y + r * 0.86f}, Vector2{x + r * 0.4f, y + r * 0.3f}, SNOW); DrawCircle((int)x, (int)(y + r * 0.27f), r * 0.1f, C(255, 150, 130)); }
  DrawRectangleRounded(Rectangle{x - r * 0.52f, y - r * 0.12f, r * 1.04f, r * 0.13f}, 0.8f, 6, C(180, 40, 50));
  if (!look) for (int i = 0; i < 2; i++) { const float v = std::fmod(t * 0.8f + i * 0.5f, 1.f), nx = x + r * (0.62f + 0.1f * i), ny = y - v * r * 0.5f; DrawEllipse((int)nx, (int)ny, 0.08f * r, 0.06f * r, INK); DrawRectangle((int)(nx + 0.04f * r), (int)(ny - 0.28f * r), (int)(0.04f * r), (int)(0.28f * r), INK); }
}

const MiniLook lookGnome = {.deck = {{150, 220, 120, 255}, {104, 190, 82, 255}}, .nameY = 3.4f, .world = world, .pose = pose, .extra = extra, .art = art, .hud = hud};

}  // namespace cc
