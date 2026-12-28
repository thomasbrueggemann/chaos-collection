// WOBBLY WAFFLES: golden waffles over a big blue plate. A fresh one is light with butter on it, a bitten one dark with a bite out of its
// corner, one that is about to drop glows red and shakes: three colours and three shapes, to be told apart from the sofa.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static float hash(int k) { const float v = std::sin(k * 12.9898f + 4.1f) * 43758.547f; return v - std::floor(v); }

static void fork(DrawCtx& c, const Game& g, float t);
static void world(DrawCtx& c, const Game& g, float t) {
  fork(c, g, t);
  const MiniGame& mg = g.mini; const MiniWaffleState& s = mg.waffle; Gfx& G = c.g;
  const float after = mg.ph == MiniPh::Finish ? mg.t : mg.ph == MiniPh::Result ? 1.4f + mg.t : 0.f;      // what is falling when the game stops falls on
  M p{G, Xf::T(mg.at), 0, Mode::Toon};      // the plate, far below, with a knife and a fork: blue, so every hole shows
  p.cyl(0, -8.6f, 0, 31.f, 0.7f, 31.f, C(250, 250, 255)); p.cyl(0, -8.4f, 0, 28.5f, 0.7f, 28.5f, C(58, 116, 206)); p.cyl(0, -8.25f, 0, 25.5f, 0.7f, 25.5f, C(104, 176, 245)); p.cyl(0, -8.2f, 0, 19.f, 0.7f, 19.f, C(128, 194, 250));
  for (int e = -1; e <= 1; e += 2) { p.rboxm(MAT_GLOSS, e * 19.f, -8.4f, -5.f, 1.4f, 0.6f, 11.f, 0.3f, C(240, 84, 100)); if (e > 0) p.rboxm(MAT_METAL, 19.f, -8.4f, 5.f, 1.9f, 0.4f, 10.f, 0.2f, C(225, 230, 240)); else { p.rboxm(MAT_METAL, -19.f, -8.4f, 3.f, 3.2f, 0.4f, 3.4f, 0.2f, C(225, 230, 240)); for (int i = -1; i <= 1; i++) p.rboxm(MAT_METAL, -19.f + i * 1.2f, -8.4f, 7.f, 0.7f, 0.4f, 6.f, 0.2f, C(225, 230, 240)); } }
  for (int k = 0; k < WAFFLES; k++) {
    const WaffleTile& w = s.tile[k]; if (!waffleIn(k)) continue; const float gone = w.gone > 0 ? w.gone + after : 0.f; if (gone > 1.35f || (!w.solid() && w.born <= 0 && gone <= 0)) continue;
    const bool drop = w.hp <= 0, old = w.hp == 1; V3 at = waffleAt(k); const float h = hash(k), press = std::max(0.f, w.rest - 0.1f) * 0.5f;
    float rx = 0, rz = 0; at.y = -0.25f - press; if (old) at.y -= 0.04f;
    if (w.wob > 0) { rx = std::sin(t * 34.f + k) * 0.075f; rz = std::cos(t * 29.f + k) * 0.075f; at.y -= 0.05f; }
    if (gone > 0) { at.y -= 6.f * gone * gone + gone; rx = gone * (h - 0.5f) * 5.f; rz = gone * (hash(k + 50) - 0.5f) * 5.f; }
    if (w.born > 0) at.y += w.born * 8.f;
    M m{G, Xf::T(mg.at + at) * Xf::RY(w.born * 5.f) * Xf::RX(rx) * Xf::RZ(rz), w.wob > 0 && std::fmod(t, 0.16f) < 0.08f ? 0.35f : 0.f, Mode::Toon};
    const float v = 0.96f + 0.07f * h; const Color pit = mulc(drop ? C(200, 52, 40) : old ? C(150, 88, 40) : C(228, 146, 44), v), top = mulc(drop ? C(255, 112, 84) : old ? C(196, 128, 66) : C(255, 212, 112), v);
    if (!old && !drop) {
      m.rbox(0, 0, 0, 1.9f, 0.5f, 1.9f, 0.12f, pit); m.mode = Mode::Lit; for (int e = -1; e <= 1; e++) { m.box(e * 0.62f, 0.27f, 0, 0.2f, 0.12f, 1.8f, top); m.box(0, 0.268f, e * 0.62f, 1.8f, 0.12f, 0.2f, top); } m.mode = Mode::Toon;
      if (w.butter) { const float q = 1.f + 0.06f * std::sin(t * 6.f + k); m.rboxm(MAT_GLOSS, 0, 0.55f, 0, 1.25f * q, 0.5f / q, 1.05f * q, 0.14f, C(255, 240, 120)); m.rboxm(MAT_GLOSS, 0.1f, 0.84f, 0.05f, 0.7f, 0.16f, 0.55f, 0.06f, C(255, 252, 200)); for (int e = 0; e < 2; e++) m.cone(0, 1.25f + e * 0.42f + 0.12f * std::sin(t * 8.f), 0, 0.6f, 0.42f, 0.6f, C(255, 150, 60)); }      // springy, says the arrow
      else if (h > 0.45f) m.rboxm(MAT_GLOSS, 0, 0.4f, 0, 0.5f, 0.18f, 0.5f, 0.07f, C(255, 246, 170), h * 6.f);
    } else {      // one corner is eaten
      m.base = m.base * Xf::RY((int)(h * 4.f) * PI_F * 0.5f); m.rbox(-0.33f, 0, 0, 1.24f, 0.5f, 1.9f, 0.12f, pit); m.rbox(0.4f, 0, -0.33f, 1.1f, 0.5f, 1.24f, 0.12f, pit); m.mode = Mode::Lit;
      m.box(-0.62f, 0.27f, 0, 0.2f, 0.12f, 1.8f, top); m.box(0, 0.27f, 0, 0.2f, 0.12f, 1.8f, top); m.box(0.62f, 0.27f, -0.33f, 0.2f, 0.12f, 1.14f, top); m.box(0, 0.268f, -0.62f, 1.8f, 0.12f, 0.2f, top); m.box(0, 0.268f, 0, 1.8f, 0.12f, 0.2f, top); m.box(-0.33f, 0.268f, 0.62f, 1.14f, 0.12f, 0.2f, top);
    }
  }
}

static void fork(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniWaffleState& s = mg.waffle; if (s.fork < 0 || mg.ph != MiniPh::Play) return; const V3 p = mg.at + waffleAt(s.fork);
  if (s.forkT > 0) c.g.add(P_BOX, Xf::T(p.x, p.y + 0.12f, p.z) * Xf::S(5.8f, 0.03f, 1.9f), C(255, 60, 50), Mode::Alpha, 0.35f + 0.25f * std::sin(t * 24.f));
  const float y = s.forkT > 0.18f ? 7.5f + 0.4f * std::sin(t * 9.f) : s.forkT > 0 ? 7.5f * s.forkT / 0.18f : s.forkT > -0.35f ? 0.f : (-0.35f - s.forkT) * 30.f; M m{c.g, Xf::T(p.x, p.y + y, p.z) * Xf::RX(-0.16f), 0, Mode::Toon}; const Color st = C(226, 232, 244);
  for (int e = -1; e <= 1; e++) { m.rboxm(MAT_METAL, e * 2.f, 0.9f, 0, 0.42f, 2.6f, 0.3f, 0.12f, st); m.m_(MAT_METAL); m.cone(e * 2.f, -0.55f, 0, 0.44f, 0.6f, 0.3f, st, PI_F); m.m_(MAT_NONE); }
  m.rboxm(MAT_METAL, 0, 2.5f, 0, 4.5f, 0.9f, 0.36f, 0.16f, st); m.rboxm(MAT_METAL, 0, 4.3f, 0, 0.7f, 3.f, 0.34f, 0.14f, st); m.rboxm(MAT_GLOSS, 0, 8.4f, 0, 1.2f, 5.6f, 0.6f, 0.25f, C(240, 84, 100)); m.eyes(0, 2.55f, -0.24f, -0.2f, 0.3f, 0, 0);
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {
  (void)root; const MiniGame& m = g.mini; const MiniRunner& r = m.r[i]; if (r.fall > 0 || r.out) return; const MiniWaffleState& s = m.waffle;
  if (r.p.y > 0.05f) { P.arms = Arms::Up; P.mouth = 0.6f; }
  else if (const int k = s.on[i]; k >= 0 && s.tile[k].wob > 0) { P.arms = Arms::Flail; P.panic = 1.f; P.mouth = 0.9f; P.roll = std::sin(t * 30.f) * 0.08f; }
}

static void art(float x, float y, float r, float t) {
  const Color ink = C(20, 15, 40); const float u = std::fmod(t * 0.55f, 1.f);
  for (int k = 0; k < 9; k++) {
    const bool mid = k == 4; const float w = r * 0.44f, sh = mid && u > 0.3f && u < 0.6f ? std::sin(t * 50.f) * r * 0.03f : 0.f, d = mid && u > 0.6f ? (u - 0.6f) * 2.5f : 0.f, q = w * (1.f - d); if (q <= 1.f) continue;
    const float px = x + (k % 3 - 1) * w * 1.08f + sh, py = y + (k / 3 - 1) * w * 1.08f; const Color a = mid && u > 0.3f ? C(255, 112, 84) : C(255, 212, 112), b = mid && u > 0.3f ? C(200, 52, 40) : C(226, 150, 52);
    DrawRectangleRounded(Rectangle{px - q / 2 - 3, py - q / 2 - 3, q + 6, q + 6}, 0.25f, 4, ink); DrawRectangleRounded(Rectangle{px - q / 2, py - q / 2, q, q}, 0.25f, 4, a);
    for (int e = 0; e < 4; e++) DrawRectangleRounded(Rectangle{px + (e % 2 ? 0.07f : -0.37f) * q, py + (e / 2 ? 0.07f : -0.37f) * q, q * 0.3f, q * 0.3f}, 0.3f, 4, b);
  }
}

const MiniLook lookWaffle = {.deck = {{120, 185, 245, 255}, {96, 160, 230, 255}}, .ownFloor = true, .world = world, .pose = pose, .art = art};

}  // namespace cc
