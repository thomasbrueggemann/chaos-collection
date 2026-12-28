// COLOUR PANIC: nineteen big hexagons in the clouds, each with a colour and a white shape; signs left and right of them and a ring of
// lamps around them show where to go. Colour and shape always say the same, so nobody needs to see both.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }
static const Color kCol[FIELD_COLOURS] = {C(240, 62, 78), C(255, 206, 40), C(48, 128, 245), C(52, 190, 92), C(160, 84, 225)};
static const char* kName[FIELD_COLOURS] = {"RED", "YELLOW", "BLUE", "GREEN", "PURPLE"};      // circle, star, square, triangle, cross

// what the sign shows right now: while the fields are mixed it spins through all of them
static int shown(const MiniColourState& s, float t) { return s.ph == ColourPh::Mix ? (int)(t * 14.f) % FIELD_COLOURS : s.want; }

static void shape3(M m, int c, float k) {      // flat on the floor, about 2.4 m
  const Color w = C(255, 255, 255); m.mode = Mode::Lit; m.base = m.base * Xf::S(k);
  if (c == 0) m.cyl(0, 0, 0, 2.2f, 0.08f, 2.2f, w);
  else if (c == 1) for (int i = 0; i < 5; i++) { const float a = i * TAU_F / 5.f; M q = m; q.base = q.base * Xf::RY(a); q.cone(0, 0, 0.66f, 0.98f, 1.45f, 0.08f, w, PI_F * 0.5f); }
  else if (c == 2) m.box(0, 0, 0, 1.95f, 0.08f, 1.95f, w);
  else if (c == 3) m.cone(0, 0, 0.05f, 2.6f, 2.2f, 0.08f, w, PI_F * 0.5f);
  else for (int e = 0; e < 2; e++) m.box(0, e * 0.004f, 0, 2.6f, 0.08f, 0.78f, w, PI_F * (0.25f + 0.5f * e));
}

static void hexagon(M m, float a, float h, Color c) { for (int i = 0; i < 3; i++) m.rbox(0, i * 0.002f, 0, a * 2.f, h, a * 1.1547f, 0.1f, c, i * PI_F / 3.f); }

static void world(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniColourState& s = mg.colour; const bool call = s.ph == ColourPh::Call, live = mg.playing() || mg.ph == MiniPh::Result;
  const float after = mg.ph == MiniPh::Finish ? mg.t : mg.ph == MiniPh::Result ? 1.4f + mg.t : 0.f, fell = s.fell > 0 ? s.fell + after : 0.f, back = s.ph == ColourPh::Mix && s.round > 0 ? s.dur - s.t : 9.f;
  const float hurry = call ? sat(1.f - s.t / 0.7f) : 0.f;
  M u{c.g, Xf::T(mg.at), 0, Mode::Toon}; u.cyl(0, -8.3f, 0, 27.f, 0.6f, 27.f, C(255, 120, 170)); u.cyl(0, -8.f, 0, 24.f, 0.4f, 24.f, C(52, 40, 92)); u.cyl(0, -7.98f, 0, 15.f, 0.4f, 15.f, C(66, 52, 112)); u.cyl(0, -7.96f, 0, 6.f, 0.4f, 6.f, C(82, 66, 134));      // a giant trampoline far below: dark, so the fields that stay stand out
  for (int k = 0; k < FIELDS; k++) {
    V3 at = fieldAt(k); const float d = lenXZ(at), late = 0.02f * (k * 7 % 5); float size = 0.975f, tilt = 0, sym = 1; int col = s.col[k];
    if (s.ph == ColourPh::Drop) { if (s.gone[k]) { const float u = std::max(0.f, fell - late); if (u > 1.3f) continue; at.y -= 16.f * u * u + u * 2.f; tilt = u * (k % 2 ? 0.9f : -0.9f); } else { size *= std::max(0.f, s.size); if (size < 0.03f) continue; } }
    if (back < 0.5f) { const float u = sat((back - d * 0.018f) * 3.2f), e = ui::easeOutBack(u); at.y -= (1.f - e) * 5.f; sym = e; }      // up they come again, from the middle outwards
    if (hurry > 0) at.y += std::sin(t * 42.f + k * 2.f) * 0.05f * hurry;      // nervous: about to go
    M m{c.g, Xf::T(mg.at + at) * Xf::RX(tilt), 0, Mode::Toon}; const bool dark = call && s.rule == ColourRule::Memory && s.dur - s.t > 0.12f; const Color a = dark ? (k % 2 ? C(122, 116, 150) : C(136, 130, 164)) : kCol[col];
    m.base.t.y -= 0.4f; hexagon(m, FIELD_A * size, 0.8f, a); m.base = m.base * Xf::T(0, 0.4f, 0); if (!dark) shape3(m, col, size * std::max(0.05f, sym)); else { m.mode = Mode::Lit; m.tor(0, 0, 0, 1.2f, 0.4f, 1.2f, C(196, 190, 216)); m.mode = Mode::Toon; }
    m.cone(0, -1.3f, 0, 1.7f * size, 1.4f, 1.7f * size, mulc(a, 0.7f), PI_F);
  }
  // the lamps: the colour of the sign, going out one by one as the time runs out
  const int n = 30; const int want = shown(s, t); const float left = call ? s.t / s.dur : 1.f; const bool no = s.rule == ColourRule::Not && s.ph != ColourPh::Mix;
  for (int i = 0; i < n; i++) {
    const float a = i * TAU_F / n; const bool lit = live && (s.ph == ColourPh::Mix ? (i + (int)(t * 14.f)) % 3 == 0 : (i + 0.5f) / n < left); const Color col = !lit ? C(70, 62, 100) : no && i % 2 ? C(30, 26, 44) : kCol[want];
    M m{c.g, Xf::T(mg.at.x + std::sin(a) * 11.6f, mg.at.y - 0.6f, mg.at.z + std::cos(a) * 11.6f), 0, Mode::Toon}; m.sph(0, 0, 0, 1.05f, C(250, 250, 255)); if (lit) m.m_(MAT_EMIT); m.sph(0, 0.35f, 0, 0.85f, col);
  }
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {
  (void)root; (void)t; const MiniGame& m = g.mini; const MiniColourState& s = m.colour; const MiniRunner& r = m.r[i]; if (r.fall > 0 || r.out) return;
  if (r.p.y > 0.3f) { P.arms = Arms::Flail; P.mouth = 0.9f; } else if (s.ph == ColourPh::Call && s.t < 1.2f && r.dashT <= 0) { P.arms = Arms::Flail; P.panic = 0.7f; P.mouth = 0.6f; }
}

// kid mode: a big arrow in the runner's colour hops up and down on the nearest field that stays
static void extra(DrawCtx& c, const Game& g, int i, M, float t, Color col) {
  const MiniGame& mg = g.mini; const MiniColourState& s = mg.colour; const MiniRunner& r = mg.r[i]; if (!miniKid(g, i) || r.out || s.ph != ColourPh::Call || mg.ph != MiniPh::Play) return;
  int best = -1; float bd = 1e9f; for (int k = 0; k < FIELDS; k++) if (s.safe(k)) if (const float d = fieldOut(k, r.p); d < bd) { bd = d; best = k; } if (best < 0 || bd < -0.7f) return;
  M a{c.g, Xf::T(mg.at + fieldAt(best) + v3((i - 0.5f) * 0.9f, 0.5f + 0.7f * std::fabs(std::sin(t * 7.f)), 0)), 0, Mode::Toon}; a.cone(0, 0.7f, 0, 1.7f, 1.4f, 1.7f, col, PI_F); a.cyl(0, 2.1f, 0, 0.75f, 1.5f, 0.75f, col); a.cyl(0, 2.9f, 0, 0.9f, 0.2f, 0.9f, C(255, 255, 255));
}

static void shape2(int c, float x, float y, float r, Color w) {
  if (c == 0) DrawCircle((int)x, (int)y, r * 0.86f, w); else if (c == 1) ui::drawStar(x, y, r * 1.08f, w); else if (c == 2) DrawRectangleRec(Rectangle{x - r * 0.76f, y - r * 0.76f, r * 1.52f, r * 1.52f}, w);
  else if (c == 3) DrawTriangle(Vector2{x, y - r * 0.95f}, Vector2{x - r, y + r * 0.78f}, Vector2{x + r, y + r * 0.78f}, w); else for (int e = -1; e <= 1; e += 2) DrawLineEx(Vector2{x - r * 0.75f * e, y - r * 0.75f}, Vector2{x + r * 0.75f * e, y + r * 0.75f}, r * 0.55f, w);
}

static void sign(const MiniColourState& s, float cx, float cy, float w, float t) {
  const Color ink = C(20, 15, 40); const bool mix = s.ph == ColourPh::Mix, no = !mix && s.rule == ColourRule::Not, call = s.ph == ColourPh::Call; const int c = shown(s, t);
  const float since = s.dur - s.t, pop = call && since < 0.3f ? 1.f + 0.25f * std::sin(since / 0.3f * PI_F) : call && s.t < 1.f ? 1.f + 0.05f * std::sin(t * 30.f) : 1.f, q = w * pop;
  DrawRectangleRounded(Rectangle{cx - q / 2 - 7, cy - q / 2 - 7, q + 14, q + 14}, 0.2f, 8, ink); DrawRectangleRounded(Rectangle{cx - q / 2, cy - q / 2, q, q}, 0.2f, 8, WHITE); DrawRectangleRounded(Rectangle{cx - q * 0.45f, cy - q * 0.45f, q * 0.9f, q * 0.9f}, 0.17f, 8, kCol[c]);
  if (mix) ui::text("?", cx, cy - q * 0.31f, q * 0.62f, WHITE, ui::Center, ink, q * 0.03f); else shape2(c, cx, cy, q * 0.29f, WHITE);
  if (no) { DrawLineEx(Vector2{cx - q * 0.42f, cy + q * 0.42f}, Vector2{cx + q * 0.42f, cy - q * 0.42f}, q * 0.13f, ink); DrawLineEx(Vector2{cx - q * 0.4f, cy + q * 0.4f}, Vector2{cx + q * 0.4f, cy - q * 0.4f}, q * 0.07f, C(255, 236, 60)); }
  const std::string word = mix ? (s.rule == ColourRule::Memory ? "REMEMBER!" : "WAIT...") : no ? std::string("NOT ") + kName[c] + "!" : std::string(kName[c]) + "!"; const float fs = std::min(w * 0.3f, w * 0.3f * (w * 1.3f) / std::max(1.f, ui::textWidth(word, w * 0.3f))); ui::text(word, cx, cy - w * 0.62f - fs, fs, no ? C(255, 150, 60) : WHITE, ui::Center, ink, fs * 0.1f);
  if (call) { const float u = sat(s.t / s.dur), bw = w * 1.04f, bh = w * 0.13f, by = cy + w * 0.64f; DrawRectangleRounded(Rectangle{cx - bw / 2 - 5, by - 5, bw + 10, bh + 10}, 0.5f, 8, ink); if (u > 0.04f) DrawRectangleRounded(Rectangle{cx - bw / 2, by, bw * u, bh}, 0.5f, 8, s.t < 1.f ? C(255, 80, 80) : C(120, 255, 140)); }
}

static void hud(const Game& g, Rectangle F, float t) {      // left and right of the fields: whoever looks at their runner still sees one of them
  const MiniGame& m = g.mini; if (m.ph != MiniPh::Play) return; const MiniColourState& s = m.colour; const float w = std::min(F.height * 0.21f, F.width * 0.115f), x = w * 0.78f, y = F.height * 0.46f;
  sign(s, F.x + x, F.y + y, w, t); sign(s, F.x + F.width - x, F.y + y, w, t);
}

static void art(float x, float y, float r, float t) {
  const int c = (int)(t * 1.2f) % FIELD_COLOURS; const Color ink = C(20, 15, 40);
  for (int i = 0; i < 6; i++) { const float a = (i + 0.5f) * PI_F / 3.f; DrawPoly(Vector2{x + std::cos(a) * r * 0.62f, y + std::sin(a) * r * 0.62f}, 6, r * 0.3f, 0, ink); DrawPoly(Vector2{x + std::cos(a) * r * 0.62f, y + std::sin(a) * r * 0.62f}, 6, r * 0.26f, 0, kCol[(i + c + 1) % FIELD_COLOURS]); }
  DrawPoly(Vector2{x, y}, 6, r * 0.5f, 0, ink); DrawPoly(Vector2{x, y}, 6, r * 0.44f, 0, kCol[c]); shape2(c, x, y, r * 0.22f, WHITE);
}

const MiniLook lookColour = {.deck = {{255, 248, 225, 255}, {240, 230, 205, 255}}, .ownFloor = true, .world = world, .pose = pose, .extra = extra, .art = art, .hud = hud};

}  // namespace cc
