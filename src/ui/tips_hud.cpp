// CLEAR: what to do next, drawn so a child sees it at once: a card (picture, button, two or three words), a bouncing marker over the
// target, an arrow at the screen edge when it is out of sight, the glow on the red bottles while something burns, the cause beside the
// truck health bar and the WHY of an explosion.
#include "ui/hud.hpp"
#include "ui/draw.hpp"
#include "ui/tips_hud.hpp"
#include <algorithm>

namespace cc::ui {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK{20, 15, 40, 255};

// ---------------------------------------------------------------- pictures
static void disc(float cx, float cy, float r, Color fill) {
  DrawCircle((int)cx, (int)cy + 2, r + 3, C(20, 15, 40, 90));
  DrawCircle((int)cx, (int)cy, r + 3, INK);
  DrawCircle((int)cx, (int)cy, r, fill);
}

static void bottle(float cx, float cy, float r, float spray, float time) {
  DrawRectangleRounded(Rectangle{cx - r * 0.34f, cy - r * 0.35f, r * 0.68f, r * 1.15f}, 0.4f, 6, INK);
  DrawRectangleRounded(Rectangle{cx - r * 0.27f, cy - r * 0.28f, r * 0.54f, r * 1.0f}, 0.4f, 6, C(235, 50, 50));
  DrawRectangle((int)(cx - r * 0.27f), (int)(cy + r * 0.1f), (int)(r * 0.54f), (int)(r * 0.28f), C(255, 245, 225));
  DrawRectangleRounded(Rectangle{cx - r * 0.14f, cy - r * 0.62f, r * 0.28f, r * 0.34f}, 0.4f, 4, INK);
  DrawRectangleRounded(Rectangle{cx - r * 0.1f, cy - r * 0.58f, r * 0.2f, r * 0.26f}, 0.4f, 4, C(60, 60, 70));
  DrawLineEx(Vector2{cx + r * 0.05f, cy - r * 0.6f}, Vector2{cx + r * 0.55f, cy - r * 0.35f}, r * 0.16f, INK);
  DrawLineEx(Vector2{cx + r * 0.05f, cy - r * 0.6f}, Vector2{cx + r * 0.55f, cy - r * 0.35f}, r * 0.08f, C(60, 60, 70));
  if (spray > 0) for (int k = 0; k < 5; k++) {
    float u = std::fmod(time * 2.2f + k * 0.2f, 1.f);
    DrawCircle((int)(cx + r * (0.7f + u * 0.7f)), (int)(cy - r * (0.35f - u * 0.35f) + std::sin(k * 3.f) * r * 0.1f), r * (0.1f + 0.1f * u), C(255, 255, 255, (int)(230 * (1 - u))));
  }
}

static void dino(float cx, float cy, float r) {
  Color g = C(110, 210, 90);
  DrawEllipse((int)cx, (int)(cy + r * 0.25f), r * 0.78f, r * 0.62f, INK); DrawEllipse((int)cx, (int)(cy + r * 0.25f), r * 0.72f, r * 0.56f, g);
  DrawCircle((int)(cx + r * 0.35f), (int)(cy - r * 0.2f), r * 0.5f, INK); DrawCircle((int)(cx + r * 0.35f), (int)(cy - r * 0.2f), r * 0.44f, g);
  DrawEllipse((int)(cx + r * 0.62f), (int)(cy - r * 0.05f), r * 0.32f, r * 0.2f, g);
  for (int k = 0; k < 3; k++) DrawTriangle(Vector2{cx - r * 0.5f + k * r * 0.3f, cy - r * 0.2f}, Vector2{cx - r * 0.3f + k * r * 0.3f, cy - r * 0.2f}, Vector2{cx - r * 0.4f + k * r * 0.3f, cy - r * 0.68f}, C(255, 200, 60));
  DrawCircle((int)(cx + r * 0.45f), (int)(cy - r * 0.32f), r * 0.14f, WHITE); DrawCircle((int)(cx + r * 0.48f), (int)(cy - r * 0.32f), r * 0.07f, INK);
  DrawCircleSectorLines(Vector2{cx + r * 0.6f, cy - r * 0.02f}, r * 0.16f, 20.f, 160.f, 6, INK);
}

static void bee(float cx, float cy, float r, float time) {
  float w = std::sin(time * 40.f) * 0.15f;
  DrawEllipse((int)(cx - r * 0.15f), (int)(cy - r * (0.5f + w)), r * 0.28f, r * 0.4f, C(210, 235, 255));
  DrawEllipse((int)(cx + r * 0.2f), (int)(cy - r * (0.5f - w)), r * 0.28f, r * 0.4f, C(210, 235, 255));
  DrawEllipse((int)cx, (int)cy, r * 0.62f, r * 0.46f, INK); DrawEllipse((int)cx, (int)cy, r * 0.56f, r * 0.4f, C(255, 215, 40));
  for (int k = -1; k <= 1; k++) DrawRectangle((int)(cx + k * r * 0.24f - r * 0.06f), (int)(cy - r * 0.32f), (int)(r * 0.12f), (int)(r * 0.64f), INK);
  DrawCircle((int)(cx + r * 0.46f), (int)(cy - r * 0.05f), r * 0.1f, WHITE);
}

static void mask(float cx, float cy, float r, bool dogFace) {   // thief: a raccoon in its mask (or a dog)
  Color body = dogFace ? C(190, 130, 70) : C(150, 150, 165);
  DrawTriangle(Vector2{cx - r * 0.6f, cy - r * 0.2f}, Vector2{cx - r * 0.2f, cy - r * 0.5f}, Vector2{cx - r * 0.55f, cy - r * 0.85f}, INK);
  DrawTriangle(Vector2{cx + r * 0.6f, cy - r * 0.2f}, Vector2{cx + r * 0.2f, cy - r * 0.5f}, Vector2{cx + r * 0.55f, cy - r * 0.85f}, INK);
  DrawCircle((int)cx, (int)cy, r * 0.68f, INK); DrawCircle((int)cx, (int)cy, r * 0.62f, body);
  DrawRectangleRounded(Rectangle{cx - r * 0.6f, cy - r * 0.26f, r * 1.2f, r * 0.36f}, 0.8f, 6, C(40, 35, 55));
  DrawCircle((int)(cx - r * 0.25f), (int)(cy - r * 0.08f), r * 0.11f, WHITE); DrawCircle((int)(cx + r * 0.25f), (int)(cy - r * 0.08f), r * 0.11f, WHITE);
  DrawCircle((int)cx, (int)(cy + r * 0.28f), r * 0.1f, INK);
}

static void waterDrop(float cx, float cy, float r) {
  DrawTriangle(Vector2{cx - r * 0.5f, cy + r * 0.05f}, Vector2{cx + r * 0.5f, cy + r * 0.05f}, Vector2{cx, cy - r * 0.95f}, INK);
  DrawCircle((int)cx, (int)(cy + r * 0.3f), r * 0.6f, INK);
  DrawTriangle(Vector2{cx - r * 0.42f, cy + r * 0.08f}, Vector2{cx + r * 0.42f, cy + r * 0.08f}, Vector2{cx, cy - r * 0.8f}, C(80, 170, 255));
  DrawCircle((int)cx, (int)(cy + r * 0.3f), r * 0.5f, C(80, 170, 255));
  DrawCircle((int)(cx - r * 0.18f), (int)(cy + r * 0.2f), r * 0.12f, C(255, 255, 255, 200));
}

static void bomb(float cx, float cy, float r, float time) {
  DrawCircle((int)cx, (int)(cy + r * 0.15f), r * 0.66f, INK); DrawCircle((int)cx, (int)(cy + r * 0.15f), r * 0.58f, C(60, 60, 80));
  DrawCircle((int)(cx - r * 0.2f), (int)(cy - r * 0.05f), r * 0.14f, C(255, 255, 255, 120));
  DrawLineEx(Vector2{cx + r * 0.3f, cy - r * 0.35f}, Vector2{cx + r * 0.55f, cy - r * 0.7f}, r * 0.12f, INK);
  float s = 1.f + std::sin(time * 20.f) * 0.2f;
  drawStar(cx + r * 0.6f, cy - r * 0.78f, r * 0.3f * s, C(255, 200, 40), time * 3.f);
}

static void gull(float cx, float cy, float r) {
  for (int s = -1; s <= 1; s += 2) {
    DrawLineEx(Vector2{cx, cy}, Vector2{cx + s * r * 0.75f, cy - r * 0.3f}, r * 0.26f, INK);
    DrawLineEx(Vector2{cx + s * r * 0.75f, cy - r * 0.3f}, Vector2{cx + s * r * 1.05f, cy + r * 0.1f}, r * 0.2f, INK);
    DrawLineEx(Vector2{cx, cy}, Vector2{cx + s * r * 0.75f, cy - r * 0.3f}, r * 0.16f, WHITE);
    DrawLineEx(Vector2{cx + s * r * 0.75f, cy - r * 0.3f}, Vector2{cx + s * r * 1.05f, cy + r * 0.1f}, r * 0.1f, WHITE);
  }
  DrawCircle((int)cx, (int)cy, r * 0.28f, INK); DrawCircle((int)cx, (int)cy, r * 0.22f, WHITE);
  DrawTriangle(Vector2{cx + r * 0.1f, cy - r * 0.05f}, Vector2{cx + r * 0.1f, cy + r * 0.12f}, Vector2{cx + r * 0.5f, cy + r * 0.05f}, C(255, 170, 40));
}

static void heart(float cx, float cy, float r, Color c) {
  DrawCircle((int)(cx - r * 0.3f), (int)(cy - r * 0.15f), r * 0.42f, INK); DrawCircle((int)(cx + r * 0.3f), (int)(cy - r * 0.15f), r * 0.42f, INK);
  DrawTriangle(Vector2{cx - r * 0.74f, cy}, Vector2{cx + r * 0.74f, cy}, Vector2{cx, cy + r * 0.85f}, INK);
  DrawCircle((int)(cx - r * 0.3f), (int)(cy - r * 0.15f), r * 0.36f, c); DrawCircle((int)(cx + r * 0.3f), (int)(cy - r * 0.15f), r * 0.36f, c);
  DrawTriangle(Vector2{cx - r * 0.66f, cy}, Vector2{cx + r * 0.66f, cy}, Vector2{cx, cy + r * 0.75f}, c);
}

static void mower(float cx, float cy, float r) {
  DrawRectangleRounded(Rectangle{cx - r * 0.7f, cy - r * 0.3f, r * 1.2f, r * 0.7f}, 0.3f, 6, INK);
  DrawRectangleRounded(Rectangle{cx - r * 0.62f, cy - r * 0.22f, r * 1.04f, r * 0.54f}, 0.3f, 6, C(235, 60, 60));
  DrawLineEx(Vector2{cx + r * 0.4f, cy - r * 0.2f}, Vector2{cx + r * 0.75f, cy - r * 0.8f}, r * 0.14f, INK);
  DrawCircle((int)(cx - r * 0.45f), (int)(cy + r * 0.42f), r * 0.24f, INK); DrawCircle((int)(cx + r * 0.3f), (int)(cy + r * 0.42f), r * 0.24f, INK);
  DrawCircle((int)(cx - r * 0.45f), (int)(cy + r * 0.42f), r * 0.1f, C(200, 200, 210)); DrawCircle((int)(cx + r * 0.3f), (int)(cy + r * 0.42f), r * 0.1f, C(200, 200, 210));
}

static void hole(float cx, float cy, float r) {
  DrawEllipse((int)cx, (int)cy, r * 0.9f, r * 0.6f, INK); DrawEllipse((int)cx, (int)cy, r * 0.82f, r * 0.52f, C(130, 90, 60));
  DrawEllipse((int)cx, (int)(cy + r * 0.04f), r * 0.6f, r * 0.34f, C(30, 20, 30));
}

static void wind(float cx, float cy, float r, float time) {
  for (int k = 0; k < 3; k++) {
    float y = cy + (k - 1) * r * 0.45f, ph = std::sin(time * 4.f + k) * r * 0.08f;
    DrawLineEx(Vector2{cx - r * 0.8f, y + ph}, Vector2{cx + r * 0.5f, y - ph}, r * 0.16f, INK);
    DrawLineEx(Vector2{cx - r * 0.8f, y + ph}, Vector2{cx + r * 0.5f, y - ph}, r * 0.08f, WHITE);
    DrawRing(Vector2{cx + r * 0.5f, y - ph - r * 0.14f}, r * 0.12f, r * 0.22f, 270.f, 540.f, 8, WHITE);
  }
}

static void slick(float cx, float cy, float r) {
  DrawEllipse((int)cx, (int)(cy + r * 0.2f), r * 0.9f, r * 0.5f, INK); DrawEllipse((int)cx, (int)(cy + r * 0.2f), r * 0.82f, r * 0.43f, C(120, 200, 70));
  DrawEllipse((int)(cx - r * 0.2f), (int)(cy + r * 0.1f), r * 0.2f, r * 0.1f, C(255, 255, 255, 140));
  DrawCircle((int)(cx + r * 0.1f), (int)(cy - r * 0.35f), r * 0.2f, INK); DrawRectangle((int)(cx - r * 0.1f), (int)(cy - r * 0.2f), (int)(r * 0.4f), (int)(r * 0.18f), INK);
}

static void belly(float cx, float cy, float r) {
  DrawCircle((int)cx, (int)cy, r * 0.72f, INK); DrawCircle((int)cx, (int)cy, r * 0.65f, C(255, 190, 90));
  for (int k = 0; k < 8; k++) { float a = k * 0.785f; DrawLineEx(Vector2{cx + std::cos(a) * r * 0.7f, cy + std::sin(a) * r * 0.7f}, Vector2{cx + std::cos(a) * r * 0.98f, cy + std::sin(a) * r * 0.98f}, r * 0.1f, INK); }
  DrawEllipse((int)cx, (int)(cy + r * 0.12f), r * 0.28f, r * 0.2f, C(110, 30, 50));
}

static void hungry(float cx, float cy, float r) {
  DrawCircle((int)cx, (int)cy, r * 0.72f, INK); DrawCircle((int)cx, (int)cy, r * 0.65f, C(255, 190, 90));
  DrawEllipse((int)cx, (int)(cy + r * 0.2f), r * 0.4f, r * 0.3f, INK); DrawEllipse((int)cx, (int)(cy + r * 0.2f), r * 0.34f, r * 0.24f, C(150, 40, 60));
  DrawCircle((int)(cx - r * 0.25f), (int)(cy - r * 0.2f), r * 0.1f, INK); DrawCircle((int)(cx + r * 0.25f), (int)(cy - r * 0.2f), r * 0.1f, INK);
}

static void bump(float cx, float cy, float r) {
  drawStar(cx, cy, r * 0.85f, INK, 0.2f); drawStar(cx, cy, r * 0.72f, C(255, 220, 60), 0.2f);
  DrawLineEx(Vector2{cx - r * 0.3f, cy - r * 0.15f}, Vector2{cx - r * 0.05f, cy - r * 0.05f}, r * 0.1f, INK);
  DrawLineEx(Vector2{cx + r * 0.3f, cy - r * 0.15f}, Vector2{cx + r * 0.05f, cy - r * 0.05f}, r * 0.1f, INK);
  DrawEllipse((int)cx, (int)(cy + r * 0.25f), r * 0.2f, r * 0.12f, INK);
}

static void boom(float cx, float cy, float r, float time) {
  drawStar(cx, cy, r * 0.98f, INK, time * 0.6f); drawStar(cx, cy, r * 0.84f, C(255, 130, 40), time * 0.6f); drawStar(cx, cy, r * 0.5f, C(255, 235, 90), -time * 0.4f);
}

static void thermometer(float cx, float cy, float r) {
  DrawRectangleRounded(Rectangle{cx - r * 0.2f, cy - r * 0.85f, r * 0.4f, r * 1.3f}, 0.8f, 6, INK);
  DrawRectangleRounded(Rectangle{cx - r * 0.12f, cy - r * 0.75f, r * 0.24f, r * 1.1f}, 0.8f, 6, C(255, 250, 240));
  DrawRectangle((int)(cx - r * 0.08f), (int)(cy - r * 0.2f), (int)(r * 0.16f), (int)(r * 0.6f), C(240, 50, 50));
  DrawCircle((int)cx, (int)(cy + r * 0.55f), r * 0.38f, INK); DrawCircle((int)cx, (int)(cy + r * 0.55f), r * 0.3f, C(240, 50, 50));
}

void causePicture(Cause c, float cx, float cy, float r, float time) {
  switch (c) {
    case Cause::Fire: icon(Icon::Flame, cx, cy, r * 0.95f, C(255, 120, 30), time); break;
    case Cause::Hungry: hungry(cx, cy, r); break;
    case Cause::Bump: bump(cx, cy, r); break;
    case Cause::Full: belly(cx, cy, r); break;
    case Cause::Boom: boom(cx, cy, r, time); break;
    case Cause::Hot: thermometer(cx, cy, r); break;
    default: bump(cx, cy, r); break;
  }
}

static Color causeColor(Cause c) {
  switch (c) {
    case Cause::Fire: return C(255, 190, 90); case Cause::Hungry: return C(255, 235, 150); case Cause::Bump: return C(255, 235, 150);
    case Cause::Full: return C(255, 200, 200); case Cause::Boom: return C(255, 210, 120); case Cause::Hot: return C(255, 200, 170);
    default: return C(255, 235, 150);
  }
}

void tipPicture(TipKind k, float cx, float cy, float r, float time) {
  switch (k) {
    case TipKind::Panic: drawFace(cx, cy, r * 0.85f, C(250, 90, 70), 5.f, true, time, 0, 0); break;
    case TipKind::Burning: icon(Icon::Flame, cx, cy, r * 0.95f, C(255, 120, 30), time); break;
    case TipKind::HotItem: bomb(cx, cy, r, time); break;
    case TipKind::GrabExt: bottle(cx, cy, r, 0, time); break;
    case TipKind::SprayFire: bottle(cx - r * 0.2f, cy, r, 1, time); break;
    case TipKind::Feed: hungry(cx, cy, r); break;
    case TipKind::Crunch: pictogram(Ico::Crush, cx, cy, r * 0.8f, INK); break;
    case TipKind::FixEngine: case TipKind::Brakes: pictogram(Ico::Wrench, cx, cy, r * 0.95f, INK); break;
    case TipKind::Polka: icon(Icon::Music, cx, cy, r * 0.9f, INK, time); break;
    case TipKind::Dino: dino(cx, cy, r); break;
    case TipKind::Thief: mask(cx, cy, r, false); break;
    case TipKind::Bees: bee(cx, cy, r, time); break;
    case TipKind::Mower: mower(cx, cy, r); break;
    case TipKind::Hug: heart(cx, cy, r * 0.9f, C(255, 110, 160)); break;
    case TipKind::Gulls: gull(cx, cy, r); break;
    case TipKind::Hose: case TipKind::Hydrant: waterDrop(cx, cy, r); break;
    case TipKind::Sinkhole: hole(cx, cy, r); break;
    case TipKind::Jam: pictogram(Ico::Crush, cx, cy, r * 0.8f, INK); break;
    case TipKind::Slick: slick(cx, cy, r); break;
    case TipKind::Wind: wind(cx, cy, r, time); break;
    default: break;
  }
}

static Color tipColor(TipKind k) {
  switch (k) {
    case TipKind::Panic: case TipKind::Burning: case TipKind::HotItem: return C(255, 150, 130);
    case TipKind::GrabExt: case TipKind::SprayFire: return C(255, 200, 150);
    case TipKind::Bees: return C(255, 235, 140);
    case TipKind::Hose: case TipKind::Hydrant: return C(190, 225, 255);
    case TipKind::Dino: return C(200, 245, 180);
    default: return C(255, 240, 200);
  }
}

// ---------------------------------------------------------------- small helpers
static void pips(float x, float y, int have, int need, float r, Color on, Color off) {   // "o o o" progress dots, filled from the left
  for (int i = 0; i < need; i++) {
    float cx = x + i * r * 2.7f;
    DrawCircle((int)cx, (int)y, r + 2, INK);
    DrawCircle((int)cx, (int)y, r, i < have ? on : off);
  }
}

static std::vector<std::string> wrap(const std::string& s, float fs, float maxW) {
  std::vector<std::string> out; std::string cur;
  size_t p = 0;
  while (p <= s.size()) {
    size_t q = s.find(' ', p); if (q == std::string::npos) q = s.size();
    std::string w = s.substr(p, q - p);
    std::string t = cur.empty() ? w : cur + " " + w;
    if (!cur.empty() && textWidth(t, fs) > maxW) { out.push_back(cur); cur = w; } else cur = t;
    p = q + 1;
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

static bool hitAny(Rectangle r, const std::vector<Rectangle>& obs) { for (const Rectangle& o : obs) if (o.width > 0 && CheckCollisionRecs(r, o)) return true; return false; }

// ---------------------------------------------------------------- the card
static Rectangle drawCard(const Game& g, const Tip& t, Rectangle vp, int player, const HudLayout& L, float time) {
  float S = L.S;
  float fs = 35.f * S;
  float picR = 40.f * S;
  float w = 28.f * S + picR * 2 + 14.f * S + std::max(textWidth(t.text, fs), 200.f * S);
  float h = 114.f * S;
  const bool rightView = L.nViews == 2 && !L.vertical && player == 1;
  float x = rightView ? vp.x + vp.width - w - 16.f * S : vp.x + 16.f * S;
  // the crew job, the golden truck, the bin counter and the twist badge own the top row (goals_hud.cpp): tips start below it
  float y = vp.y + (vp.y > 1.f ? 16.f : g.goals.golden > 0 && g.goals.job.active && !rightView ? 232.f : 184.f) * S;
  std::vector<Rectangle> obs;
  for (Rectangle r : {L.dash, L.gary, L.gauges, L.dial}) if (r.width > 0) { r.x -= 8 * S; r.y -= 8 * S; r.width += 16 * S; r.height += 16 * S; obs.push_back(r); }
  Rectangle r{x, y, w, h};
  for (int i = 0; i < 24 && hitAny(r, obs); i++) r.y += 14.f * S;
  r.y = std::min(r.y, vp.y + vp.height - h - 20.f * S);
  // slide in
  float in = easeOutBack(clampf(t.age / 0.3f, 0.f, 1.f));
  float off = (1.f - in) * (rightView ? 200.f : -200.f) * S;
  r.x += off;
  float urgent = (t.kind == TipKind::Panic || t.kind == TipKind::Burning || t.kind == TipKind::HotItem) ? 1.f : 0.f;
  float pulse = urgent > 0 ? 1.f + std::sin(time * 12.f) * 0.025f : 1.f;
  Rectangle rr{r.x - r.width * (pulse - 1.f) * 0.5f, r.y - r.height * (pulse - 1.f) * 0.5f, r.width * pulse, r.height * pulse};
  DrawRectangleRounded(Rectangle{rr.x + 4 * S, rr.y + 6 * S, rr.width, rr.height}, 0.3f, 10, C(20, 15, 40, 120));
  panel(rr, C(255, 250, 235, 245), 0.3f, urgent > 0 ? C(235, 60, 60) : INK, urgent > 0 ? 5.f : 3.f);
  float cx = rr.x + 14.f * S + picR, cy = rr.y + rr.height * 0.5f;
  disc(cx, cy, picR, tipColor(t.kind));
  tipPicture(t.kind, cx, cy, picR * 0.82f, time);
  float tx = cx + picR + 14.f * S;
  text(t.text, tx, rr.y + 10.f * S, fs, C(60, 40, 100), Left, C(0, 0, 0, 0));
  float ry = rr.y + 80.f * S;
  float bx = tx;
  if (t.btn >= 0) {
    float bw = buttonWidth((Btn)t.btn, 24.f * S);
    buttonIcon((Btn)t.btn, bx + bw * 0.5f, ry, 24.f * S);
    bx += bw + 18.f * S;
  }
  if (t.need > 1 && t.kind != TipKind::Panic) { pips(bx + 8.f * S, ry, t.have, t.need, 9.f * S, C(110, 230, 120), C(210, 200, 225)); bx += t.need * 24.f * S + 8.f * S; text(std::to_string(t.have) + "/" + std::to_string(t.need), bx, ry - 14.f * S, 25.f * S, C(60, 40, 100), Left, C(0, 0, 0, 0)); }
  else if (t.need > 1) { text(std::to_string(t.have) + "/3", bx, ry - 14.f * S, 27.f * S, C(60, 40, 100), Left, C(0, 0, 0, 0)); bx += 70.f * S; }
  if (t.count > 0.f) text(std::to_string((int)std::ceil(t.count)) + " s", rr.x + rr.width - 14.f * S, ry - 14.f * S, 27.f * S, t.count < 4.f ? C(235, 60, 60) : C(60, 40, 100), Right, C(0, 0, 0, 0));
  (void)g;
  return rr;
}

// ---------------------------------------------------------------- per view: card, marker, edge arrow, bottle glow
void drawClearView(Scene& sc, const Game& g, Rectangle vp, int player, const Camera3D& cam, float time, const HudLayout& L) {
  if (g.outcome != Outcome::Running || g.tr.exploded || g.cfg.practice) return;
  const Player& me = g.pl[player];
  if (!me.joined || me.ctl != Ctl::Human) return;
  float S = L.S;
  int W = (int)vp.width, Hh = (int)vp.height;
  auto proj = [&](V3 p, bool& behind) { V2 s = sc.project(cam, p, W, Hh, &behind); return V2{vp.x + s.x, vp.y + s.y}; };
  BeginScissorMode((int)vp.x, (int)vp.y, (int)vp.width, (int)vp.height);
  const Tip& t = g.clr.tip[player];
  // ---- the red bottles glow while something burns ----
  bool burning = g.tr.fire > 0.05f;
  for (const Item& it : g.items) if (it.alive && it.fire > 0.f && distXZ(it.pos, g.tr.pos) < 24.f) burning = true;
  for (const Player& q : g.pl) if (q.joined && q.burn > 0.f) burning = true;
  bool holdsExt = me.held >= 0 && me.held < (int)g.items.size() && g.items[me.held].id == ItemId::Extinguisher;
  if (burning && !holdsExt) {
    for (const Item& it : g.items) {
      if (!it.alive || it.id != ItemId::Extinguisher || it.st == IState::Held || it.st == IState::Stolen) continue;
      bool behind; V2 s = proj(it.pos + V3{0, 0.7f, 0}, behind);
      if (behind || s.x < vp.x || s.x > vp.x + vp.width || s.y < vp.y || s.y > vp.y + vp.height) continue;
      float u = std::fmod(time * 1.6f, 1.f);
      DrawCircle((int)s.x, (int)s.y, 46.f * S * (0.8f + 0.2f * std::sin(time * 9.f)), C(255, 220, 60, 90));
      DrawRing(Vector2{s.x, s.y}, 40.f * S * (0.6f + u * 0.8f), 44.f * S * (0.6f + u * 0.8f) + 3, 0, 360, 24, C(255, 80, 60, (int)(230 * (1.f - u))));
      DrawRing(Vector2{s.x, s.y}, 40.f * S, 44.f * S, 0, 360, 24, C(255, 255, 255, 220));
    }
  }
  if (t.kind != TipKind::None) {
    Rectangle card = drawCard(g, t, vp, player, L, time);
    (void)card;
    if (t.marker) {
      bool behind; V2 s = proj(t.where + V3{0, (t.where.y < 1.f ? 2.2f : 0.f), 0}, behind);
      float m = 56.f * S;
      bool off = behind || s.x < vp.x + m || s.x > vp.x + vp.width - m || s.y < vp.y + m || s.y > vp.y + vp.height - m;
      float big = t.kind == TipKind::Panic ? 1.6f : 1.f;
      bool truckArrowShows = false;   // drawView already points at the truck when it is out of sight: a second arrow at the same spot would only clutter
      { bool tb; V2 ts = proj(g.tr.pos + V3{0, 2.5f, 0}, tb); float mm2 = 70.f * S; truckArrowShows = me.st != PState::Cab && (tb || ts.x < vp.x + mm2 || ts.x > vp.x + vp.width - mm2 || ts.y < vp.y + mm2 || ts.y > vp.y + vp.height - mm2); }
      float bounce = std::fabs(std::sin(time * 6.f)) * 14.f * S;
      if (!off) {
        float ax = s.x, ay = s.y - 10.f * S - bounce;
        float k = 22.f * S * big;
        // badge with the button above the arrow
        if (t.btn >= 0) {
          float br = 27.f * S * big;
          DrawCircle((int)ax, (int)(ay - k * 1.7f - br), br + 5.f * S, INK);
          DrawCircle((int)ax, (int)(ay - k * 1.7f - br), br + 1.f * S, C(255, 250, 235));
          buttonIcon((Btn)t.btn, ax, ay - k * 1.7f - br, 21.f * S * big);
          if (t.need > 1) text(std::to_string(t.have) + "/" + std::to_string(t.need), ax, ay - k * 1.7f - br * 2.f - 34.f * S, 30.f * S * big, C(255, 240, 90), Center);
        }
        DrawTriangle(Vector2{ax - k, ay - k * 1.5f}, Vector2{ax, ay}, Vector2{ax + k, ay - k * 1.5f}, INK);
        DrawTriangle(Vector2{ax - k * 0.8f, ay - k * 1.45f}, Vector2{ax, ay - k * 0.25f}, Vector2{ax + k * 0.8f, ay - k * 1.45f}, C(255, 220, 50));
      } else if (!truckArrowShows || distXZ(t.where, g.tr.pos) > 10.f) {
        // an arrow at the edge, pointing at it (the truck arrow of drawView has its own place: we sit a bit further in)
        V2 c{vp.x + vp.width * 0.5f, vp.y + vp.height * 0.5f};
        V2 d{s.x - c.x, s.y - c.y};
        if (behind) { d.x = -d.x; d.y = -d.y; if (std::fabs(d.x) < 1 && std::fabs(d.y) < 1) d = V2{0, 1}; }
        float mm = 120.f * S;
        float kk = std::min((vp.width * 0.5f - mm) / std::max(1.f, std::fabs(d.x)), (vp.height * 0.5f - mm) / std::max(1.f, std::fabs(d.y)));
        V2 p{c.x + d.x * kk, c.y + d.y * kk};
        float ang = std::atan2(d.y, d.x);
        float r = 30.f * S * (1.f + std::sin(time * 9.f) * 0.07f);
        // out of the way of the shared panels, and the truck arrow
        std::vector<Rectangle> obs;
        for (Rectangle ex : {L.dash, L.gary, L.gauges, L.dial}) if (ex.width > 0) obs.push_back(ex);
        for (int i = 0; i < 8; i++) {
          Rectangle q{p.x - r - 20 * S, p.y - r - 20 * S, 2 * r + 40 * S, 2 * r + 40 * S};
          if (!hitAny(q, obs)) break;
          p.y += (p.y < vp.y + vp.height * 0.5f ? 1.f : -1.f) * 30.f * S;
        }
        p.x = clampf(p.x, vp.x + r + 90 * S, vp.x + vp.width - r - 90 * S); p.y = clampf(p.y, vp.y + r + 20 * S, vp.y + vp.height - r - 20 * S);
        DrawCircle((int)p.x, (int)p.y, r + 4, INK);
        DrawCircle((int)p.x, (int)p.y, r, tipColor(t.kind));
        tipPicture(t.kind, p.x, p.y, r * 0.78f, time);
        float ax = p.x + std::cos(ang) * (r + 16 * S), ay = p.y + std::sin(ang) * (r + 16 * S);
        Vector2 a{ax + std::cos(ang) * 15 * S, ay + std::sin(ang) * 15 * S};
        Vector2 b{ax + std::cos(ang + 2.4f) * 15 * S, ay + std::sin(ang + 2.4f) * 15 * S};
        Vector2 c2{ax + std::cos(ang - 2.4f) * 15 * S, ay + std::sin(ang - 2.4f) * 15 * S};
        DrawTriangle(a, c2, b, C(255, 80, 60));
        DrawTriangleLines(a, c2, b, INK);
        text(std::to_string((int)t.dist) + "m", p.x, p.y + r + 6 * S, 21 * S, WHITE, Center);
      }
    }
  }
  EndScissorMode();
}

// ---------------------------------------------------------------- shared: cause beside the health bar, the panic ring, the WHY of a blast
struct WhyCause { Cause c; float amt; };
static std::vector<WhyCause> topCauses(const Game& g) {
  float sum[(int)Cause::COUNT]{};
  for (const auto& kv : g.dmgBy) sum[(int)causeOf(kv.first.c_str())] += kv.second;
  std::vector<WhyCause> v;
  for (int i = 1; i < (int)Cause::COUNT; i++) if (sum[i] > 0.5f) v.push_back({(Cause)i, sum[i]});
  std::sort(v.begin(), v.end(), [](const WhyCause& a, const WhyCause& b) { return a.amt > b.amt; });
  if (v.size() > 2) v.resize(2);
  return v;
}

static void whyCard(Rectangle r, Cause c, float u, float time, float appear) {
  float s = easeOutBack(clampf(appear, 0.f, 1.f));
  Rectangle q{r.x + r.width * (1.f - s) * 0.5f, r.y + r.height * (1.f - s) * 0.5f, r.width * s, r.height * s};
  DrawRectangleRounded(Rectangle{q.x + 5 * u, q.y + 7 * u, q.width, q.height}, 0.16f, 10, C(20, 15, 40, 130));
  panel(q, C(255, 248, 225), 0.16f, INK, 4.f);
  float pr = std::min(q.height * 0.34f, 62.f * u);
  disc(q.x + 20.f * u + pr, q.y + q.height * 0.5f, pr, causeColor(c));
  causePicture(c, q.x + 20.f * u + pr, q.y + q.height * 0.5f, pr * 0.8f, time);
  float tx = q.x + 40.f * u + pr * 2.f;
  text(causeName(c), tx, q.y + 8.f * u, 46.f * u, C(214, 60, 90), Left, C(0, 0, 0, 0));
  float fs = 32.f * u;
  auto lines = wrap(causeTip(c), fs, q.x + q.width - 16.f * u - tx);
  for (size_t i = 0; i < lines.size() && i < 3; i++) text(lines[i], tx, q.y + 64.f * u + i * fs * 1.0f, fs, C(80, 60, 120), Left, C(0, 0, 0, 0));
}

void drawWhy(const Game& g, Rectangle area, float u, float time, float appear) {
  std::vector<WhyCause> v = topCauses(g);
  if (v.empty()) v.push_back({Cause::Other, 1.f});
  text("WHY IT WENT BOOM", area.x + area.width * 0.5f, area.y, 46.f * u, C(255, 240, 90), Center, INK, 4.f * u);
  float ch = std::min(190.f * u, (area.height - 70.f * u) / 2.f - 12.f * u);
  for (size_t i = 0; i < v.size(); i++) whyCard(Rectangle{area.x, area.y + 66.f * u + i * (ch + 14.f * u), area.width, ch}, v[i].c, u, time, appear - i * 0.25f);
}

void drawClearShared(const Game& g, Rectangle full, const HudLayout& L, float time) {
  float S = L.S;
  if (g.cfg.practice) return;
  // ---- the explosion: two causes, each with a picture and a tip ----
  if (g.outcome == Outcome::Lose && g.tr.exploded) {
    float a = (g.endT - 1.0f) / 0.6f;
    if (a > 0.f) {
      float w = std::min(full.width * 0.46f, 640.f * S);
      drawWhy(g, Rectangle{full.x + full.width * 0.5f - w * 0.5f, full.y + full.height * 0.28f + 232.f * S, w, full.height * 0.5f}, S * 0.9f, time, a);
    }
    return;
  }
  if (g.tr.exploded) return;
  // ---- why the truck lost health, beside the bar ----
  const ClearState& c = g.clr;
  if (c.shownT > 0.f && c.shown != Cause::None) {
    const Rectangle d = L.dash;
    float pad = 12.f * S;
    float x1 = d.x + d.width - pad, by = d.y + pad + 4 * S, bh = 28 * S;
    float w = 200.f * S, h = bh + 14.f * S;
    float pop = easeOutBack(clampf((2.8f - c.shownT) / 0.25f + 0.001f, 0.f, 1.f));
    Rectangle r{x1 - w - 6.f * S, by - 8.f * S, w, h};
    r.x -= (1.f - pop) * 40.f * S;
    DrawRectangleRounded(Rectangle{r.x + 3 * S, r.y + 4 * S, r.width, r.height}, 0.5f, 8, C(20, 15, 40, 140));
    panel(r, C(255, 250, 235, 250), 0.5f, C(235, 60, 60), 4.f);
    causePicture(c.shown, r.x + h * 0.55f, r.y + h * 0.5f, h * 0.34f, time);
    text(causeName(c.shown), r.x + h * 1.1f, r.y + h * 0.5f - 15.f * S, 28.f * S, C(214, 60, 90), Left, C(0, 0, 0, 0));
  }
  // ---- panic: a ring that runs down, and three dots for the three whacks ----
  if (g.tr.panic) {
    float cx = full.x + full.width / 2, y = full.y + full.height * 0.3f;
    float f = c.panicTotal > 0.1f ? clampf(g.tr.panicT / c.panicTotal, 0.f, 1.f) : 1.f;
    float rr = 88.f * S;
    DrawRing(Vector2{cx, y + 66.f * S}, rr, rr + 14.f * S, 0, 360, 40, C(20, 15, 40, 190));
    DrawRing(Vector2{cx, y + 66.f * S}, rr + 2.f * S, rr + 12.f * S, -90.f, -90.f + 360.f * f, 40, f < 0.3f ? C(255, 70, 60) : C(255, 220, 60));
    float py = y + 306.f * S;
    for (int i = 0; i < 3; i++) {
      float px = cx + (i - 1) * 74.f * S;
      DrawCircle((int)px, (int)py, 27.f * S, INK);
      DrawCircle((int)px, (int)py, 22.f * S, i < g.tr.whacks ? C(110, 230, 120) : C(255, 255, 255, 200));
      if (i < g.tr.whacks) pictogram(Ico::Wrench, px, py, 14.f * S, INK);
    }
    text(std::to_string(std::min(3, g.tr.whacks)) + " / 3", cx, py + 34.f * S, 36.f * S, WHITE, Center);
  }
}

}  // namespace cc::ui
