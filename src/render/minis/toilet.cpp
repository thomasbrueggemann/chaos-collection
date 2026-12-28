// MUSICAL TOILETS: porcelain with feelings, a ring of fountains and a giant toilet brush on patrol.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK = C(20, 15, 40), ROSE = C(255, 120, 160);

static void toilet(M m, float lid, float t, bool gold, bool taken, bool open) {      // faces +z
  const Color a = gold ? C(255, 205, 50) : C(250, 252, 255), b = gold ? C(235, 165, 30) : C(214, 226, 240), seat = gold ? C(200, 50, 90) : ROSE; m.m_(MAT_GLOSS);
  m.cyl(0, 0.22f, 0, 0.85f, 0.44f, 0.95f, b); m.sph(0, 0.55f, 0.12f, 1.5f, 0.95f, 1.75f, a); m.rbox(0, 1.05f, -0.82f, 1.5f, 1.35f, 0.55f, 0.12f, a); m.rbox(0, 1.76f, -0.82f, 1.65f, 0.16f, 0.7f, 0.06f, b);
  m.cyl(0, 0.93f, 0.14f, 1.62f, 0.12f, 1.84f, seat); m.m_(MAT_NONE);
  if (open && !taken) { m.cyl(0, 0.98f, 0.18f, 1.06f, 0.05f, 1.22f, C(40, 110, 200)); m.cyl(0.1f, 1.0f, 0.3f, 0.4f, 0.04f, 0.3f, C(150, 215, 255)); }
  const float up = lid * 1.75f; M h{m.g, m.base * Xf::T(0, 1.0f, -0.52f) * Xf::RX(-up), 0, Mode::Toon}; h.m_(MAT_GLOSS); h.cyl(0, 0.07f, 0.68f, 1.66f, 0.14f, 1.76f, gold ? C(255, 220, 90) : C(120, 215, 245)); h.m_(MAT_NONE);
  if (lid < 0.6f) { h.eyes(0, 0.2f, 0.95f, 0.13f, 0.2f, std::sin(t * 3.f) * 0.4f, 0.1f); }
  else { h.sph(0, -0.03f, 0.75f, 0.5f, 0.06f, 0.5f, gold ? C(200, 50, 90) : C(255, 255, 255)); }
  if (gold) for (int i = 0; i < 3; i++) { m.cone((i - 1) * 0.5f, 2.1f + (i == 1 ? 0.12f : 0.f), -0.82f, 0.36f, i == 1 ? 0.75f : 0.55f, 0.3f, C(255, 215, 60)); m.sph((i - 1) * 0.5f, i == 1 ? 2.62f : 2.4f, -0.82f, 0.18f, C(255, 80, 120)); }
}

static void world(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniToiletState& s = mg.toilet; Gfx& G = c.g; const V3 at = mg.at; const bool play = mg.ph == MiniPh::Play, music = s.ph == LooPh::Music;
  // a bathroom floor: the wet zone in the middle and the running track with arrows
  G.add(P_DISC, Xf::T(at.x, at.y + 0.055f, at.z) * Xf::S(18.f, 1, 18.f), C(120, 214, 220), Mode::Toon);
  for (int i = 0; i < 16; i++) { const float a = i * TAU_F / 16 + (play && music && s.fakeT <= 0 ? t * 0.4f * s.dir : 0.f); M m{G, Xf::T(at.x + std::sin(a) * 7.f, at.y + 0.075f, at.z + std::cos(a) * 7.f) * Xf::RY(a + (s.dir > 0 ? PI_F * 0.5f : -PI_F * 0.5f)), 0, Mode::Toon}; for (int e = -1; e <= 1; e += 2) m.box(e * 0.32f, 0, 0, 0.95f, 0.02f, 0.3f, C(240, 255, 255), e * 0.75f); }
  G.add(P_DISC, Xf::T(at.x, at.y + 0.085f, at.z) * Xf::S(9.8f, 1, 9.8f), C(255, 255, 255), Mode::Toon); G.add(P_DISC, Xf::T(at.x, at.y + 0.095f, at.z) * Xf::S(9.1f, 1, 9.1f), C(255, 205, 222), Mode::Toon);
  for (int i = 0; i < 12; i++) { const float a = i * TAU_F / 12; G.add(P_DISC, Xf::T(at.x + std::sin(a) * 3.f, at.y + 0.105f, at.z + std::cos(a) * 3.f) * Xf::S(0.8f, 1, 0.8f), C(255, 224, 234), Mode::Toon); }
  // the fountains: as long as they play nobody gets in
  const float j = mg.ph == MiniPh::Count || mg.ph == MiniPh::Intro ? 1.f : play ? s.jets : 0.f;
  for (int i = 0; i < 28; i++) {
    const float a = i * TAU_F / 28; const V3 q{at.x + std::sin(a) * 4.72f, at.y, at.z + std::cos(a) * 4.72f}; G.add(P_CYL, Xf::T(q.x, q.y + 0.1f, q.z) * Xf::S(0.34f, 0.16f, 0.34f), C(90, 110, 150), Mode::Toon);
    if (j < 0.05f) continue; const float h = j * (1.3f + 0.3f * std::sin(t * 9.f + i * 1.9f));
    G.add(P_CYL, Xf::T(q.x, q.y + h * 0.5f, q.z) * Xf::S(0.36f, h, 0.36f), C(70, 165, 255), Mode::Toon, exOf(0.15f, 0)); G.add(P_SPHERE, Xf::T(q.x, q.y + h, q.z) * Xf::S(0.72f, 0.42f, 0.72f), C(205, 236, 255), Mode::Toon, exOf(0.2f, 0));
  }
  const int n = std::max(1, s.n);
  for (int k = 0; k < n; k++) {
    const float hop = play && music && s.fakeT <= 0 ? std::fabs(std::sin(s.hop[k])) * 0.4f : 0.f, wob = play && music ? std::sin(s.hop[k]) * 0.16f : 0.f, sh = s.fakeT > 0 ? std::sin(t * 50.f + k) * 0.06f : s.flush[k] > 0 ? std::sin(t * 60.f) * 0.05f : 0.f;
    V3 p = at + s.p[k]; if (mg.ph == MiniPh::Result) for (const MiniRunner& r : mg.r) if (r.on && !r.out && distXZ(r.p, s.p[k]) < 1.4f) p.z = at.z + r.p.z + 1.9f;      // whoever still sat there now cheers in front of it
    const float yaw = PI_F - 0.12f * s.p[k].x, big = n == 1 ? 1.25f : 1.1f; const bool open = s.ph == LooPh::Dash;
    if (open && s.by[k] < 0) { const float q = 1.f + 0.15f * std::sin(t * 14.f); G.add(P_DISC, Xf::T(p.x, at.y + 0.12f, p.z) * Xf::S(3.3f * q, 1, 3.3f * q), C(90, 235, 120), Mode::Toon, exOf(0.2f, MAT_EMIT)); M ar{G, Xf::T(p.x, p.y + 3.7f + 0.3f * std::sin(t * 10.f), p.z), 0, Mode::Toon}; ar.m_(MAT_EMIT); ar.cone(0, 0, 0, 1.1f, 1.1f, 1.1f, C(90, 235, 120), PI_F); ar.cyl(0, 0.85f, 0, 0.45f, 0.7f, 0.45f, C(90, 235, 120)); }
    else G.add(P_DISC, Xf::T(p.x, at.y + 0.115f, p.z) * Xf::S(2.f, 1, 2.2f), C(0, 0, 0), Mode::Shadow, 0.45f);
    toilet(M{G, Xf::T(p.x + sh, p.y + hop, p.z) * Xf::RY(yaw) * Xf::RZ(wob) * Xf::S(big), 0, Mode::Toon}, s.lid[k], t + k, n == 1, s.by[k] >= 0, s.lid[k] > 0.5f);
    if (n == 1) for (int i = 0; i < 6; i++) { const float a = t * 1.5f + i * TAU_F / 6; M st{G, Xf::T(p.x + std::sin(a) * 1.9f, p.y + 1.4f + 0.5f * std::sin(t * 3.f + i), p.z + std::cos(a) * 1.9f) * Xf::RY(a) * Xf::RZ(t * 3.f), 0, Mode::Toon}; st.rboxm(MAT_EMIT, 0, 0, 0, 0.24f, 0.24f, 0.24f, 0.04f, C(255, 240, 120)); }
  }
  if (s.mimic && mg.playing()) {      // the one with the teeth: purple, and the lid snaps
    const V3 p = at + s.p[s.n]; const bool wait = s.ph == LooPh::Music; const float hop = wait && s.fakeT <= 0 ? std::fabs(std::sin(s.hop[s.n])) * 0.4f : 0.f, gape = wait ? 0.12f + 0.08f * std::sin(t * 5.f) : s.snap > 0 && s.snap < 0.4f ? 0.02f : 0.55f + 0.25f * std::sin(t * 13.f);
    G.add(P_DISC, Xf::T(p.x, at.y + 0.115f, p.z) * Xf::S(2.f, 1, 2.2f), C(0, 0, 0), Mode::Shadow, 0.45f); M m{G, Xf::T(p.x, p.y + hop, p.z) * Xf::RY(PI_F - 0.12f * s.p[s.n].x) * Xf::S(1.15f), 0, Mode::Toon}; const Color a = C(150, 96, 214), b = C(112, 66, 176); m.m_(MAT_GLOSS);
    m.cyl(0, 0.22f, 0, 0.85f, 0.44f, 0.95f, b); m.sph(0, 0.55f, 0.12f, 1.5f, 0.95f, 1.75f, a); m.rbox(0, 1.05f, -0.82f, 1.5f, 1.35f, 0.55f, 0.12f, a); m.rbox(0, 1.76f, -0.82f, 1.65f, 0.16f, 0.7f, 0.06f, b); m.cyl(0, 0.93f, 0.14f, 1.62f, 0.12f, 1.84f, C(90, 200, 90)); m.m_(MAT_NONE); m.cyl(0, 0.98f, 0.18f, 1.2f, 0.05f, 1.4f, C(120, 20, 50)); m.sph(0, 1.02f, 0.45f, 0.6f, 0.18f, 0.9f, C(255, 110, 150));
    M h{G, m.base * Xf::T(0, 1.0f, -0.52f) * Xf::RX(-gape * 1.5f), 0, Mode::Toon}; h.m_(MAT_GLOSS); h.cyl(0, 0.07f, 0.68f, 1.66f, 0.16f, 1.76f, a); h.m_(MAT_NONE); for (int e = -1; e <= 1; e += 2) { h.eyes(0, 0.3f, 1.05f, 0.16f, 0.26f, 0, 0); h.rbox(e * 0.3f, 0.6f, 1.05f, 0.46f, 0.12f, 0.14f, 0.04f, INK, 0, 0, e * 0.45f); }
    for (int i = 0; i < 7; i++) { const float q = (i - 3) * 0.42f; h.cone(std::sin(q) * 0.72f, -0.12f, 0.68f + std::cos(q) * 0.78f, 0.2f, 0.32f, 0.2f, WHITE, PI_F); m.cone(std::sin(q + 0.2f) * 0.68f, 1.1f, 0.14f + std::cos(q + 0.2f) * 0.78f, 0.18f, 0.28f, 0.18f, WHITE); }
  }
  // the brush: bristles all along, a handle out over the rim, and it takes its job seriously
  if (mg.ph == MiniPh::Result) return;
  const float rest = play && music ? 0.f : 1.f; M b{G, Xf::T(at.x + std::sin(s.brush) * 7.1f, at.y + 0.95f, at.z + std::cos(s.brush) * 7.1f) * Xf::RY(s.brush), 0, Mode::Toon}; const float spin = -s.dir * t * (rest > 0.5f || s.fakeT > 0 ? 0.f : 7.f);
  G.add(P_DISC, Xf::T(at.x + std::sin(s.brush) * 7.f, at.y + 0.11f, at.z + std::cos(s.brush) * 7.f) * Xf::RY(s.brush) * Xf::S(2.2f, 1, 4.6f), C(0, 0, 0), Mode::Shadow, 0.5f);
  M r{G, b.base * Xf::RZ(spin), 0, Mode::Toon}; r.cyl(0, 0, 0, 1.1f, 4.0f, 1.1f, C(120, 60, 200), PI_F * 0.5f);
  for (int k = 0; k < 7; k++) for (int i = 0; i < 8; i++) { const float a = i * TAU_F / 8 + k * 0.4f, z = -1.8f + k * 0.6f; r.sph(std::sin(a) * 0.62f, std::cos(a) * 0.62f, z, 0.52f, 0.52f, 0.5f, (i + k) & 1 ? C(170, 110, 250) : C(255, 255, 255)); }
  b.cyl(0, 0, -2.25f, 0.5f, 0.6f, 0.5f, C(250, 220, 60), PI_F * 0.5f); b.cyl(0, 0.1f, 2.7f, 0.42f, 1.6f, 0.42f, C(250, 220, 60), PI_F * 0.5f);
  { M f{G, Xf::T(at.x + std::sin(s.brush) * 7.1f, at.y + 2.0f, at.z + std::cos(s.brush) * 7.1f) * Xf::RY(s.brush + s.dir * PI_F * 0.5f), 0, Mode::Toon}; f.eyes(0, 0, 0.1f, 0.24f, 0.36f, std::sin(t * 4.f) * 0.3f, -0.1f); for (int e = -1; e <= 1; e += 2) f.rbox(e * 0.32f, 0.42f, 0.2f, 0.5f, 0.14f, 0.16f, 0.05f, INK, 0, 0, e * 0.4f); }
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {
  const MiniToiletState& s = g.mini.toilet; const MiniRunner& r = g.mini.r[i];
  if (s.seat[i] >= 0) { root = root * Xf::T(0, i == 2 ? 0.75f : 0.62f, 0.1f); P.sit = 1.f; P.legAmp = 0; P.lean = 0; P.arms = s.t < 0.7f || s.ph == LooPh::Dash ? Arms::Up : Arms::Hang; P.smile = 1.f; P.mouth = 0.45f; P.roll = std::sin(t * 9.f + i) * 0.06f; return; }
  if (r.fall > 0) { root = root * Xf::RY(t * 14.f); return; }
  if (s.ph == LooPh::Dash) { P.arms = Arms::Flail; P.mouth = 0.8f; P.panic = 1.f; }
  else if (s.ph == LooPh::Flush) { P.arms = Arms::Scratch; P.mouth = 0.6f; P.panic = 1.f; }
}

static void sign(float x, float y, float r, int k, float t) {      // k 0: go on running, 1: SIT, 2: don't
  using namespace ui; const Color ink = INK;
  if (k == 1) { DrawPoly(Vector2{x, y}, 8, r * 1.12f, 22.5f, ink); DrawPoly(Vector2{x, y}, 8, r, 22.5f, std::fmod(t, 0.24f) < 0.12f ? C(255, 80, 80) : C(220, 40, 60)); text("STOP!", x, y - r * 0.62f, r * 0.62f, WHITE, Center, ink, r * 0.05f); text("SIT!", x, y + r * 0.02f, r * 0.62f, C(255, 230, 60), Center, ink, r * 0.05f); }
  else if (k == 2) { DrawTriangle(Vector2{x, y - r * 1.2f}, Vector2{x - r * 1.2f, y + r * 0.85f}, Vector2{x + r * 1.2f, y + r * 0.85f}, ink); DrawTriangle(Vector2{x, y - r * 0.95f}, Vector2{x - r * 0.97f, y + r * 0.72f}, Vector2{x + r * 0.97f, y + r * 0.72f}, C(255, 200, 50)); text("?!", x, y - r * 0.35f, r * 0.95f, ink, Center, C(0, 0, 0, 0)); }
  else { DrawCircle((int)x, (int)y, r * 1.08f, ink); DrawCircle((int)x, (int)y, r * 0.96f, C(80, 205, 120)); const float b = std::fabs(std::sin(t * 7.f)) * r * 0.12f; for (int e = 0; e < 2; e++) { const float nx = x + (e ? 0.36f : -0.28f) * r, ny = y + r * 0.28f - b; DrawEllipse((int)nx, (int)ny, r * 0.2f, r * 0.15f, WHITE); DrawRectangle((int)(nx + r * 0.12f), (int)(ny - r * 0.75f), (int)(r * 0.09f), (int)(r * 0.75f), WHITE); } DrawRectangle((int)(x - r * 0.16f), (int)(y - r * 0.5f - b), (int)(r * 0.73f), (int)(r * 0.18f), WHITE); }
}

static void hud(const Game& g, Rectangle F, float t) {
  const MiniToiletState& s = g.mini.toilet; if (g.mini.ph != MiniPh::Play) return; const float u = F.height / 1080.f; const bool stop = s.ph == LooPh::Dash; if (s.ph == LooPh::Flush) return;
  const int k = stop ? 1 : s.fakeT > 0 ? 2 : 0; const float r = (stop ? 150.f + 14.f * std::sin(t * 16.f) : k == 2 ? 105.f : 88.f) * u, x = std::max(170 * u, F.width * 0.11f);
  if (stop && s.t < 0.9f) { const float w = 26 * u; const Color c = C(255, 80, 80, (int)(255 * sat((0.9f - s.t) * 3.f))); DrawRectangle(0, 0, (int)F.width, (int)w, c); DrawRectangle(0, (int)(F.height - w), (int)F.width, (int)w + 1, c); DrawRectangle(0, 0, (int)w, (int)F.height, c); DrawRectangle((int)(F.width - w), 0, (int)w + 1, (int)F.height, c); }
  for (int e = 0; e < 2; e++) { const float cx = e ? F.width - x : x; sign(cx, F.height * 0.44f, r, k, t); if (k == 0) ui::text("KEEP RUNNING!", cx, F.height * 0.44f + r * 1.25f, 34 * u, WHITE, ui::Center, INK, 3 * u); if (k == 2) ui::text("WAIT...", cx, F.height * 0.44f + r * 1.1f, 40 * u, C(255, 220, 60), ui::Center, INK, 3 * u); }
}

static void art(float x, float y, float r, float t) {      // the lid claps
  const float k = std::fmod(t, 1.6f) < 0.8f ? 1.f : 0.f; const Color w = C(250, 252, 255); auto rr = [&](float a, float b, float c, float d, float q, Color col) { DrawRectangleRounded(Rectangle{x + a * r - 4, y + b * r - 4, c * r + 8, d * r + 8}, q, 8, INK); DrawRectangleRounded(Rectangle{x + a * r, y + b * r, c * r, d * r}, q, 8, col); };
  rr(-0.4f, -0.62f, 0.8f, 0.62f, 0.3f, w); if (k > 0.5f) rr(-0.33f, -0.5f, 0.66f, 0.6f, 0.8f, C(120, 215, 245));
  DrawRectangleRounded(Rectangle{x - 0.2f * r - 4, y + 0.3f * r, 0.4f * r + 8, 0.45f * r + 4}, 0.2f, 6, INK); DrawRectangleRounded(Rectangle{x - 0.2f * r, y + 0.3f * r, 0.4f * r, 0.45f * r}, 0.2f, 6, C(214, 226, 240));
  DrawEllipse((int)x, (int)(y + 0.2f * r), 0.5f * r + 4, 0.34f * r + 4, INK); DrawEllipse((int)x, (int)(y + 0.2f * r), 0.5f * r, 0.34f * r, w); DrawEllipse((int)x, (int)(y + 0.1f * r), 0.48f * r, 0.2f * r, ROSE); DrawEllipse((int)x, (int)(y + 0.1f * r), 0.32f * r, 0.11f * r, k > 0.5f ? C(40, 110, 200) : C(120, 215, 245));
  for (int s = -1; s <= 1; s += 2) { DrawCircle((int)(x + s * 0.16f * r), (int)(y + 0.36f * r), 0.075f * r, INK); }
  for (int i = 0; i < 2; i++) { const float q = std::fmod(t * 0.7f + i * 0.5f, 1.f), nx = x + (i ? 0.62f : -0.72f) * r, ny = y - (0.1f + 0.5f * q) * r; if (k > 0.5f) continue; DrawEllipse((int)nx, (int)ny, 0.09f * r, 0.07f * r, INK); DrawRectangle((int)(nx + 0.05f * r), (int)(ny - 0.32f * r), (int)(0.05f * r), (int)(0.32f * r), INK); }
}

const MiniLook lookToilet = {.deck = {{120, 214, 220, 255}, {90, 192, 205, 255}}, .world = world, .pose = pose, .art = art, .hud = hud};

}  // namespace cc
