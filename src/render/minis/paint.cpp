// SPLAT THE MAT: a canvas of squares. Everybody has a colour and a pattern: a dot, a stripe, tyre tracks, a flower.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static bool dark(Color c) { return c.r * 3 + c.g * 6 + c.b < 1500; }
static Color mark(Color c) { return dark(c) ? mixcol(c, WHITE, 0.62f) : mulc(c, 0.55f); }       // the pattern: clearly lighter or darker than the paint

static void crown(M m, float y, float t) { m.m_(MAT_GLOSS); m.cyl(0, y, 0, 0.62f, 0.2f, 0.62f, C(255, 206, 40)); for (int i = 0; i < 5; i++) { const float a = i * TAU_F / 5.f + t; m.cone(std::sin(a) * 0.25f, y + 0.24f, std::cos(a) * 0.25f, 0.2f, 0.34f, 0.2f, C(255, 206, 40)); m.sph(std::sin(a) * 0.25f, y + 0.43f, std::cos(a) * 0.25f, 0.12f, C(255, 80, 110)); } }

static void world(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniPaintState& s = mg.paint; M m{c.g, Xf::T(mg.at), 0, Mode::Toon}; const float R = MINI_R;
  // the easel this is lying on: a drum with a rim of paint tubes, and a cloud below
  m.cyl(0, -0.85f, 0, R * 2.f, 1.5f, R * 2.f, C(176, 170, 196));
  for (int i = 0; i < 28; i++) { const float a = i * TAU_F / 28; static const Color rc[4] = {C(255, 255, 255), C(255, 110, 130), C(255, 255, 255), C(100, 180, 250)}; c.g.add(c.g.rbox(0.45f, 0.2f, 0.45f), Xf::T(mg.at.x + std::sin(a) * R, mg.at.y + 0.15f, mg.at.z + std::cos(a) * R) * Xf::RY(a) * Xf::RZ(PI_F * 0.5f) * Xf::S(0.8f, TAU_F * R / 28 * 0.97f, 0.8f), rc[i % 4], Mode::Toon); }
  for (int i = 0; i < 10; i++) { const float a = i * TAU_F / 10.f + 0.2f; m.sph(std::sin(a) * R * 0.8f, -2.4f, std::cos(a) * R * 0.8f, R * 0.5f, R * 0.34f, R * 0.5f, C(255, 255, 255)); }
  Color col[4], sym[4]; for (int i = 0; i < 4; i++) { col[i] = miniColor(g, i); sym[i] = mark(col[i]); }
  const bool end = mg.ph == MiniPh::Result;
  for (int k = 0; k < MINI_MAT * MINI_MAT; k++) {
    if (!miniCellOn(k)) continue; const V3 q = miniCell(k); const int o = s.own[k] - 1; const float age = mg.ph == MiniPh::Play ? mg.T - s.when[k] : 9.f, wv = MINI_CELL * 0.94f;
    if (o < 0 || age < 0) { m.box(q.x, -0.06f, q.z, wv, 0.1f, wv, (k % MINI_MAT + k / MINI_MAT) & 1 ? C(228, 224, 236) : C(214, 209, 226)); continue; }
    const float pop = age < 0.3f ? std::sin(age / 0.3f * PI_F) : 0.f, sz = wv * (age < 0.12f ? 0.5f + 0.5f * age / 0.12f : 1.f) * (1.f + 0.18f * pop), y = pop * 0.35f + (end && o == mg.winner ? 0.3f * std::max(0.f, std::sin(t * 7.f - lenXZ(q) * 0.9f)) : 0.f);
    m.box(q.x, y - 0.06f, q.z, sz, 0.12f + pop * 0.1f, sz, col[o]); const float h = y + pop * 0.05f + 0.012f;
    if (o == 0) m.cyl(q.x, h, q.z, 0.42f, 0.03f, 0.42f, sym[o]);                                                      // a dot
    else if (o == 1) m.box(q.x, h, q.z, 0.2f, 0.03f, 1.1f, sym[o], PI_F * 0.25f);                                     // a stripe across
    else if (o == 2) for (int e = -1; e <= 1; e += 2) m.box(q.x + e * 0.24f, h, q.z, 0.15f, 0.03f, 0.72f, sym[o]);    // two tyres went by
    else { m.box(q.x, h, q.z, 0.66f, 0.03f, 0.2f, sym[o], 0.f); m.box(q.x, h, q.z, 0.2f, 0.03f, 0.66f, sym[o], 0.f); }   // Granny's cross stitch
  }
  if (const float u = (mg.T - s.splatT) / 0.45f; mg.ph == MiniPh::Play && u < 1.f) c.g.add(P_HOOP, Xf::T(mg.at + s.splat + V3{0, 0.25f, 0}) * Xf::S(s.splatR * 2.2f * u, 6.f, s.splatR * 2.2f * u), WHITE, Mode::Toon, exOf(0, MAT_EMIT));
  if (const MiniMop& w = s.mop; w.on) {      // a round robot with two brushes and a lamp in the colour it works for
    const float a = mg.ph == MiniPh::Play ? mg.alpha : 1.f; const V3 p = mg.at + V3{lerpf(w.pp.x, w.p.x, a), 0, lerpf(w.pp.z, w.p.z, a)}; const Color k = w.by >= 0 ? col[w.by] : C(130, 215, 255); M q{c.g, Xf::T(p) * Xf::RY(w.yaw) * Xf::S(1.25f), 0, Mode::Toon};
    q.cyl(0, 0.3f, 0, 1.9f, 0.4f, 1.9f, C(236, 240, 248)); q.cyl(0, 0.2f, 0, 2.0f, 0.2f, 2.0f, C(70, 74, 100)); q.cyl(0, 0.52f, 0, 1.3f, 0.08f, 1.3f, k); q.m_(MAT_EMIT); q.dome(0, 0.55f, -0.1f, 0.5f, 0.42f + 0.05f * std::sin(t * 12.f), 0.5f, k); q.m_(MAT_NONE); q.eyes(0, 0.62f, 0.72f, 0.14f, 0.22f, std::sin(t * 2.f) * 0.3f, 0);
    for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 6; i++) { const float b = i * TAU_F / 6.f + e * t * 12.f; q.box(e * 0.85f + std::sin(b) * 0.3f, 0.09f, 0.75f + std::cos(b) * 0.3f, 0.1f, 0.08f, 0.6f, w.by >= 0 ? k : C(255, 214, 70), b); }
    c.g.add(P_HOOP, Xf::T(p.x, mg.at.y + 0.14f, p.z) * Xf::S(3.f + 0.2f * std::sin(t * 7.f), 2.f, 3.f + 0.2f * std::sin(t * 7.f)), k, Mode::Toon, exOf(0, MAT_EMIT));
  }
  for (const MiniBucket& b : s.b) if (b.on) {
    const bool air = b.p.y > 0; const float z = (b.big ? 1.75f : 1.25f) * (air ? 1.f : 1.f + 0.07f * std::sin(b.t * 9.f)), pu = 0.5f + 0.5f * std::sin(t * 10.f); const V3 p = mg.at + b.p;
    c.g.add(P_DISC, Xf::T(p.x, mg.at.y + 0.075f, p.z) * Xf::S(z * 1.2f), C(0, 0, 0), Mode::Shadow, 0.6f); c.g.add(P_HOOP, Xf::T(p.x, mg.at.y + 0.13f, p.z) * Xf::S(z * (2.f + 0.5f * pu), 2.f, z * (2.f + 0.5f * pu)), pu > 0.5f ? C(255, 236, 90) : WHITE, Mode::Toon, exOf(0, MAT_EMIT));
    M q{c.g, Xf::T(p) * Xf::RY(t * 1.5f) * Xf::RZ(air ? std::sin(t * 6.f) * 0.2f : 0.06f * std::sin(b.t * 9.f)) * Xf::S(z), 0, Mode::Toon};
    q.cyl(0, 0.55f, 0, 0.95f, 1.05f, 0.95f, C(236, 240, 248)); q.cyl(0, 0.5f, 0, 0.98f, 0.42f, 0.98f, C(255, 90, 130)); q.tor(0, 1.06f, 0, 1.05f, 1.05f, 1.05f, C(150, 156, 176)); q.cyl(0, 1.06f, 0, 0.86f, 0.08f, 0.86f, C(255, 214, 50));
    for (int e = 0; e < 3; e++) { static const Color dc[3] = {C(255, 90, 130), C(80, 190, 255), C(255, 214, 50)}; const float a = e * TAU_F / 3.f; q.sph(std::sin(a) * 0.46f, 0.88f - 0.12f * e, std::cos(a) * 0.46f, 0.2f, 0.5f, 0.2f, dc[e]); }
    for (int e = -1; e <= 1; e += 2) { q.sph(e * 0.17f, 0.66f, 0.46f, 0.28f, 0.32f, 0.16f, C(255, 255, 255)); q.sph(e * 0.15f, 0.68f, 0.54f, 0.13f, 0.16f, 0.08f, C(24, 18, 40)); }
  }
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) { (void)root; (void)t; const MiniRunner& r = g.mini.r[i]; if (r.fall <= 0 && r.stun <= 0) { P.arms = Arms::Carry; P.lean += 0.12f; P.mouth = r.dashT > 0 ? 0.8f : 0.25f; } }

static void extra(DrawCtx& c, const Game& g, int i, M m, float t, Color col) {
  const MiniRunner& r = g.mini.r[i]; if (r.fall > 0 || g.mini.ph == MiniPh::Result) return; const float w = r.dashT > 0 ? 2.3f : 1.35f, z = i == 2 ? 1.35f : 1.05f;      // the roller, wide while dashing
  m.cyl(0, 0.24f, z, 0.46f, w, 0.46f, col, 0, PI_F * 0.5f); for (int s = -1; s <= 1; s += 2) m.cyl(s * w * 0.5f, 0.24f, z, 0.3f, 0.12f, 0.3f, C(250, 250, 250), 0, PI_F * 0.5f);
  c.g.add(P_CYL, m.base * between(V3{0, 0.3f, z}, V3{0, i == 2 ? 0.6f : 0.95f, i == 2 ? 0.8f : 0.42f}, 0.09f), C(90, 70, 110), Mode::Toon);
  if (g.mini.paint.lead == i && g.mini.T > 2.f) crown(m, i == 2 ? 1.95f : 2.2f, t);
}

static void art(float x, float y, float r, float t) {
  static const Color cs[4] = {{255, 90, 90, 255}, {70, 160, 245, 255}, {96, 205, 110, 255}, {255, 140, 205, 255}}; const Color ink = C(20, 15, 40); const float q = r * 0.32f; const int now = (int)(t * 3.f);
  for (int i = 0; i < 16; i++) { const float cx = x + (i % 4 - 1.5f) * q, cy = y + (i / 4 - 1.5f) * q; const int age = (now + i * 7) % 16; const Color a = cs[((now + i * 7) / 16 + i * 5) % 4]; const float b = age == 0 ? 1.15f - 0.3f * (t * 3.f - now) : 0.92f; DrawRectangleRounded(Rectangle{cx - q * b / 2 - 2, cy - q * b / 2 - 2, q * b + 4, q * b + 4}, 0.25f, 4, ink); DrawRectangleRounded(Rectangle{cx - q * b / 2, cy - q * b / 2, q * b, q * b}, 0.25f, 4, a); }
  const float px = x + std::sin(t * 2.4f) * r * 0.4f, py = y + r * 0.05f; DrawLineEx(Vector2{px, py}, Vector2{px + r * 0.3f, py + r * 0.62f}, r * 0.12f, ink); DrawRectangleRounded(Rectangle{px - r * 0.34f, py - r * 0.16f, r * 0.68f, r * 0.3f}, 0.5f, 6, ink); DrawRectangleRounded(Rectangle{px - r * 0.3f, py - r * 0.12f, r * 0.6f, r * 0.22f}, 0.5f, 6, C(255, 220, 50));
}

static void hud(const Game& g, Rectangle F, float t) {      // whose floor is it? one bar for the whole mat
  const MiniGame& mg = g.mini; const float u = F.height / 1080.f, w = std::min(1100 * u, F.width - 60 * u), h = 44 * u, x0 = F.x + (F.width - w) / 2, y = F.y + F.height - 74 * u; int all = 0; for (int k = 0; k < MINI_MAT * MINI_MAT; k++) all += miniCellOn(k);
  DrawRectangleRounded(Rectangle{x0 - 7 * u, y - 7 * u, w + 14 * u, h + 14 * u}, 0.35f, 8, C(20, 15, 40)); DrawRectangle((int)x0, (int)y, (int)w, (int)h, C(214, 209, 226)); float x = x0;
  for (int i = 0; i < MINI_RUNNERS; i++) if (mg.r[i].on) { const float q = w * mg.paint.n[i] / std::max(1, all); const Color c = miniColor(g, i); DrawRectangleRec(Rectangle{x, y, q, h}, c); DrawRectangleRec(Rectangle{x + q - 3 * u, y, 3 * u, h}, C(20, 15, 40)); if (mg.paint.lead == i && q > 50 * u) ui::drawStar(x + q / 2, y + h / 2, 19 * u * (1.f + 0.12f * std::sin(t * 8.f)), C(255, 230, 60), 0.f); x += q; }
}

const MiniLook lookPaint = {.deck = {{228, 224, 236, 255}, {214, 209, 226, 255}}, .ownFloor = true, .nameY = 3.3f, .world = world, .pose = pose, .extra = extra, .art = art, .hud = hud};

}  // namespace cc
