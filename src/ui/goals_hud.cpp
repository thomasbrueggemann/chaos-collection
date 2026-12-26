#include "ui/goals_hud.hpp"
#include "ui/draw.hpp"
#include <algorithm>
#include <cstdio>

namespace cc {
const char* goalsLevelWord(int l);     // sim/goals.cpp
}

namespace cc::ui {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK = C(20, 15, 40);

// ---------------------------------------------------------------- small pictures
static void binIcon(float cx, float cy, float r, Color body) {
  DrawRectangleRounded(Rectangle{cx - r * 0.62f, cy - r * 0.55f, r * 1.24f, r * 1.4f}, 0.25f, 6, INK);
  DrawRectangleRounded(Rectangle{cx - r * 0.54f, cy - r * 0.47f, r * 1.08f, r * 1.24f}, 0.22f, 6, body);
  DrawRectangleRounded(Rectangle{cx - r * 0.76f, cy - r * 0.86f, r * 1.52f, r * 0.42f}, 0.5f, 6, INK);
  DrawRectangleRounded(Rectangle{cx - r * 0.7f, cy - r * 0.8f, r * 1.4f, r * 0.3f}, 0.5f, 6, shade(body, 0.8f));
  for (int i = -1; i <= 1; i += 2) DrawRectangle((int)(cx + i * r * 0.2f - r * 0.05f), (int)(cy - r * 0.2f), (int)std::max(2.f, r * 0.1f), (int)(r * 0.8f), shade(body, 0.7f));
  DrawCircle((int)(cx - r * 0.38f), (int)(cy + r * 0.85f), r * 0.17f, INK);
  DrawCircle((int)(cx + r * 0.38f), (int)(cy + r * 0.85f), r * 0.17f, INK);
}

void drawGateFace(float cx, float cy, float r, float mood, float wow, float time) {
  const Color skin = mixcol(C(255, 205, 60), C(255, 120, 70), sat(-mood) * 0.5f);
  DrawCircle((int)cx, (int)cy + 2, r + 3, INK);
  DrawCircle((int)cx, (int)cy, r, skin);
  for (int s = -1; s <= 1; s += 2) {
    float ex = cx + s * r * 0.38f, ey = cy - r * 0.12f;
    DrawCircle((int)ex, (int)ey, r * 0.27f, WHITE);
    DrawCircle((int)(ex + s * r * 0.03f), (int)(ey + r * 0.03f), r * 0.12f, INK);
    // brows: slanted in when furious, high when happy
    float tilt = -mood * 0.35f * r;
    DrawLineEx(Vector2{ex - r * 0.25f, ey - r * 0.38f - s * tilt * 0.5f - mood * r * 0.08f}, Vector2{ex + r * 0.25f, ey - r * 0.38f + s * tilt * 0.5f - mood * r * 0.08f}, std::max(2.f, r * 0.12f), INK);
  }
  float my = cy + r * 0.42f;
  if (wow > 0.1f) DrawEllipse((int)cx, (int)my, r * 0.3f, r * 0.26f, C(90, 20, 40));
  else {
    Vector2 prev{cx - r * 0.42f, my};
    for (int i = 1; i <= 8; i++) {
      float u = (i - 4) / 4.f;
      Vector2 q{cx + u * r * 0.42f, my + mood * r * 0.22f * (1.f - u * u)};
      DrawLineEx(prev, q, std::max(2.f, r * 0.1f), INK); prev = q;
    }
  }
  (void)time;
}

void drawJobIcon(int kind, float cx, float cy, float r) {
  const Color red = C(235, 70, 70), grn = C(90, 200, 90), yel = C(255, 220, 60), blu = C(90, 160, 240), pnk = C(255, 140, 200), brn = C(150, 100, 60);
  switch ((JobKind)kind) {
    case JobKind::Gnomes: {   // pointy red hat, beard
      DrawCircle((int)cx, (int)(cy + r * 0.25f), r * 0.5f, C(255, 215, 180));
      DrawTriangle(Vector2{cx - r * 0.55f, cy - r * 0.05f}, Vector2{cx + r * 0.55f, cy - r * 0.05f}, Vector2{cx + r * 0.1f, cy - r * 0.95f}, red);
      DrawCircle((int)cx, (int)(cy + r * 0.62f), r * 0.38f, WHITE);
      DrawCircle((int)(cx - r * 0.18f), (int)(cy + r * 0.2f), r * 0.07f, INK); DrawCircle((int)(cx + r * 0.18f), (int)(cy + r * 0.2f), r * 0.07f, INK);
      break; }
    case JobKind::Tree: DrawRectangle((int)(cx - r * 0.12f), (int)(cy + r * 0.2f), (int)(r * 0.24f), (int)(r * 0.7f), brn); DrawCircle((int)cx, (int)(cy - r * 0.2f), r * 0.62f, grn); DrawCircle((int)(cx - r * 0.3f), (int)(cy + r * 0.05f), r * 0.4f, shade(grn, 0.9f)); DrawCircle((int)(cx + r * 0.3f), (int)(cy + r * 0.05f), r * 0.4f, shade(grn, 0.9f)); break;
    case JobKind::Combo: drawStar(cx, cy, r * 0.95f, yel); drawStar(cx, cy, r * 0.55f, C(255, 140, 60)); break;
    case JobKind::Crunch: DrawCircle((int)cx, (int)cy, r * 0.85f, INK); DrawCircle((int)cx, (int)cy, r * 0.74f, C(70, 80, 120)); DrawCircleSector(Vector2{cx, cy}, r * 0.7f, -50, 50, 10, grn); DrawLineEx(Vector2{cx, cy}, Vector2{cx + r * 0.55f, cy - r * 0.3f}, r * 0.12f, yel); break;
    case JobKind::Throw: {
      Vector2 prev{cx - r * 0.8f, cy + r * 0.6f};
      for (int i = 1; i <= 10; i++) { float u = i / 10.f; Vector2 q{cx - r * 0.8f + u * r * 1.6f, cy + r * 0.6f - std::sin(u * 3.14f) * r * 1.2f}; DrawLineEx(prev, q, r * 0.14f, yel); prev = q; }
      DrawCircle((int)prev.x, (int)prev.y, r * 0.28f, C(120, 180, 140)); DrawCircle((int)(cx - r * 0.8f), (int)(cy + r * 0.6f), r * 0.22f, red);
      break; }
    case JobKind::Car: DrawRectangleRounded(Rectangle{cx - r * 0.9f, cy - r * 0.1f, r * 1.8f, r * 0.7f}, 0.4f, 6, red); DrawRectangleRounded(Rectangle{cx - r * 0.5f, cy - r * 0.55f, r * 1.0f, r * 0.55f}, 0.4f, 6, shade(red, 0.9f)); DrawCircle((int)(cx - r * 0.5f), (int)(cy + r * 0.62f), r * 0.24f, INK); DrawCircle((int)(cx + r * 0.5f), (int)(cy + r * 0.62f), r * 0.24f, INK); break;
    case JobKind::Lift: DrawRectangleRounded(Rectangle{cx - r * 0.5f, cy - r * 0.2f, r * 1.0f, r * 0.7f}, 0.2f, 6, brn); for (int s = -1; s <= 1; s += 2) { DrawCircle((int)(cx + s * r * 0.62f), (int)(cy - r * 0.3f), r * 0.26f, C(255, 215, 180)); DrawLineEx(Vector2{cx + s * r * 0.62f, cy - r * 0.1f}, Vector2{cx + s * r * 0.7f, cy + r * 0.8f}, r * 0.16f, blu); } break;
    case JobKind::GiveBack: { DrawCircle((int)(cx - r * 0.28f), (int)(cy - r * 0.2f), r * 0.4f, pnk); DrawCircle((int)(cx + r * 0.28f), (int)(cy - r * 0.2f), r * 0.4f, pnk); DrawTriangle(Vector2{cx - r * 0.66f, cy - r * 0.05f}, Vector2{cx, cy + r * 0.8f}, Vector2{cx + r * 0.66f, cy - r * 0.05f}, pnk); break; }
    case JobKind::Dance: DrawCircle((int)(cx - r * 0.3f), (int)(cy + r * 0.5f), r * 0.28f, C(255, 140, 255)); DrawCircle((int)(cx + r * 0.45f), (int)(cy + r * 0.35f), r * 0.28f, C(255, 140, 255)); DrawLineEx(Vector2{cx - r * 0.12f, cy + r * 0.5f}, Vector2{cx - r * 0.12f, cy - r * 0.6f}, r * 0.12f, C(255, 140, 255)); DrawLineEx(Vector2{cx + r * 0.63f, cy + r * 0.35f}, Vector2{cx + r * 0.63f, cy - r * 0.75f}, r * 0.12f, C(255, 140, 255)); DrawLineEx(Vector2{cx - r * 0.12f, cy - r * 0.6f}, Vector2{cx + r * 0.63f, cy - r * 0.75f}, r * 0.2f, C(255, 140, 255)); break;
    case JobKind::Honk: DrawTriangle(Vector2{cx - r * 0.7f, cy}, Vector2{cx + r * 0.1f, cy - r * 0.6f}, Vector2{cx + r * 0.1f, cy + r * 0.6f}, yel); DrawRectangle((int)(cx - r * 0.8f), (int)(cy - r * 0.2f), (int)(r * 0.35f), (int)(r * 0.4f), shade(yel, 0.8f)); for (int i = 1; i <= 2; i++) DrawRing(Vector2{cx + r * 0.1f, cy}, r * (0.3f + i * 0.28f), r * (0.4f + i * 0.28f), -40, 40, 8, WHITE); break;
    case JobKind::TwoHouses: case JobKind::House: DrawRectangle((int)(cx - r * 0.6f), (int)(cy - r * 0.1f), (int)(r * 1.2f), (int)(r * 0.8f), C(250, 235, 200)); DrawTriangle(Vector2{cx - r * 0.8f, cy - r * 0.1f}, Vector2{cx + r * 0.8f, cy - r * 0.1f}, Vector2{cx, cy - r * 0.8f}, red); DrawRectangle((int)(cx - r * 0.12f), (int)(cy + r * 0.25f), (int)(r * 0.24f), (int)(r * 0.45f), brn); if (kind == (int)JobKind::House) drawStar(cx + r * 0.6f, cy - r * 0.55f, r * 0.35f, yel); break;
    case JobKind::Pink: DrawCircle((int)cx, (int)(cy + r * 0.1f), r * 0.5f, pnk); DrawLineEx(Vector2{cx + r * 0.2f, cy - r * 0.2f}, Vector2{cx + r * 0.45f, cy - r * 0.8f}, r * 0.14f, pnk); DrawCircle((int)(cx + r * 0.5f), (int)(cy - r * 0.85f), r * 0.2f, pnk); DrawLineEx(Vector2{cx, cy + r * 0.5f}, Vector2{cx - r * 0.05f, cy + r * 0.95f}, r * 0.08f, pnk); break;
    case JobKind::NoFire: DrawCircle((int)cx, (int)(cy + r * 0.2f), r * 0.55f, C(255, 140, 40)); DrawTriangle(Vector2{cx - r * 0.5f, cy + r * 0.1f}, Vector2{cx + r * 0.5f, cy + r * 0.1f}, Vector2{cx, cy - r * 0.85f}, C(255, 140, 40)); DrawCircle((int)cx, (int)(cy + r * 0.3f), r * 0.28f, yel); DrawLineEx(Vector2{cx - r * 0.8f, cy - r * 0.8f}, Vector2{cx + r * 0.8f, cy + r * 0.8f}, r * 0.2f, red); break;
    case JobKind::Bins: binIcon(cx, cy - r * 0.1f, r * 0.8f, C(80, 150, 110)); break;
    default: break;
  }
}

void drawTwistIcon(int twist, float cx, float cy, float r, float time) {
  const Color yel = C(255, 220, 60);
  switch ((Twist)twist) {
    case Twist::ShyBins: { float hop = std::fabs(std::sin(time * 4.f)) * r * 0.35f; binIcon(cx, cy - hop, r * 0.7f, C(80, 150, 110)); DrawEllipse((int)cx, (int)(cy + r * 0.95f), r * 0.5f * (1.f - hop / r * 0.5f), r * 0.1f, C(0, 0, 0, 80)); break; }
    case Twist::Moon: DrawCircle((int)cx, (int)cy, r * 0.8f, C(250, 240, 200)); DrawCircle((int)(cx + r * 0.38f), (int)(cy - r * 0.2f), r * 0.68f, C(40, 40, 90)); for (int i = 0; i < 3; i++) drawStar(cx + r * (0.5f + i * 0.2f), cy + r * (0.3f - i * 0.5f), r * 0.14f, yel, time); break;
    case Twist::Sneaky: drawJobIcon((int)JobKind::Gnomes, cx, cy, r); DrawCircle((int)(cx + r * 0.7f), (int)(cy - r * 0.6f), r * 0.14f, WHITE); DrawCircle((int)(cx + r * 0.7f), (int)(cy - r * 0.6f), r * 0.06f, INK); break;
    case Twist::Butter: DrawRectangleRounded(Rectangle{cx - r * 0.8f, cy - r * 0.35f, r * 1.6f, r * 0.8f}, 0.3f, 6, C(255, 232, 110)); DrawRectangleRounded(Rectangle{cx - r * 0.8f, cy - r * 0.35f, r * 1.6f, r * 0.3f}, 0.5f, 6, C(255, 246, 170)); DrawLineEx(Vector2{cx - r, cy + r * 0.7f}, Vector2{cx - r * 0.3f, cy + r * 0.7f}, r * 0.1f, WHITE); DrawLineEx(Vector2{cx + r * 0.2f, cy + r * 0.85f}, Vector2{cx + r, cy + r * 0.85f}, r * 0.1f, WHITE); break;
    case Twist::Hungry: DrawCircle((int)cx, (int)cy, r * 0.85f, C(255, 205, 60)); DrawEllipse((int)cx, (int)(cy + r * 0.2f), r * 0.5f, r * 0.4f * (0.7f + 0.3f * std::sin(time * 8.f)), C(90, 20, 40)); text("2x", cx, cy - r * 0.85f, r * 0.8f, WHITE, Center); break;
    case Twist::Giant: DrawRectangleRounded(Rectangle{cx - r * 0.85f, cy - r * 0.7f, r * 1.7f, r * 1.5f}, 0.15f, 6, C(150, 110, 80)); DrawRectangleRounded(Rectangle{cx - r * 0.3f, cy + r * 0.1f, r * 0.6f, r * 0.55f}, 0.15f, 6, C(255, 220, 90)); text("x3", cx, cy - r * 0.6f, r * 0.7f, WHITE, Center); break;
    case Twist::Windy: for (int i = 0; i < 3; i++) { float y = cy + (i - 1) * r * 0.55f; DrawLineEx(Vector2{cx - r * 0.9f, y}, Vector2{cx + r * 0.5f - i * r * 0.1f, y}, r * 0.12f, C(200, 230, 255)); DrawRing(Vector2{cx + r * 0.5f - i * r * 0.1f, y - r * 0.2f}, r * 0.16f, r * 0.28f, -90, 180, 8, C(200, 230, 255)); } break;
    case Twist::Boing: {
      const float ph = std::fmod(time * 1.4f, 1.f), hop = 4.f * ph * (1.f - ph) * r * 0.75f;
      for (int i = 0; i <= 10; i++) { const float u = i / 10.f, x = cx - r * 0.95f + u * r * 1.9f, y = cy + r * 0.7f - std::fabs(std::sin(u * PI_F * 2.f)) * r * 0.9f * (1.f - u * 0.45f); DrawCircle((int)x, (int)y, r * 0.06f, C(255, 190, 240)); }
      DrawCircle((int)cx, (int)(cy + r * 0.4f - hop), r * 0.42f, C(255, 80, 120)); DrawCircle((int)(cx - r * 0.13f), (int)(cy + r * 0.27f - hop), r * 0.12f, WHITE);
      DrawEllipse((int)cx, (int)(cy + r * 0.92f), r * (0.45f - 0.2f * hop / r), r * 0.09f, C(0, 0, 0, 80)); break;
    }
    default: break;
  }
}

// ---------------------------------------------------------------- the HUD
static float fitSize(const std::string& s, float size, float maxW) { float w = textWidth(s, size); return w > maxW ? size * maxW / w : size; }

void drawGoalsHud(const Game& g, Rectangle full, const HudLayout& L, float time) {
  const Goals& G = g.goals;
  if (!G.on || g.tr.exploded || g.cfg.practice) return;
  const float S = L.S;
  // ---- the bin pill right of the route bar: how many bins the gate wants
  {
    Rectangle d = L.dash;
    const bool enough = g.goalsFedCount() >= G.need || G.open;
    char buf[24]; std::snprintf(buf, sizeof buf, "%d/%d", std::min(g.goalsFedCount(), G.need), G.need);
    const float tsz = 36 * S, tw = textWidth(buf, tsz);
    const float h = 54.f * S, w = 54.f * S + tw;
    Rectangle p{d.x + d.width + 8.f * S, d.y + (d.height - h) * 0.5f, w, h};
    float bump = G.kp == Kick::None ? 0.f : std::fabs(std::sin(time * 14.f)) * 5.f * S;
    Color bg = enough ? C(40, 120, 70, 240) : (G.kp != Kick::None ? C(190, 50, 50, 245) : C(60, 55, 100, 240));
    panel(Rectangle{p.x, p.y - bump, p.width, p.height}, bg, 0.35f, enough ? C(120, 255, 160) : INK, 3.f);
    drawGateFace(p.x + 24 * S, p.y - bump + h * 0.5f, 17 * S, enough ? 1.f : -0.5f, 0.f, time);
    text(buf, p.x + 46 * S, p.y - bump + 6 * S, tsz, enough ? C(170, 255, 190) : WHITE, Left);
  }
  // ---- chaos level pips and the twist badge, top right
  {
    float x1 = full.x + full.width - 18 * S, y = full.y + 14 * S;
    for (int i = 5; i >= 1; i--) {
      float x = x1 - (5 - i) * 24 * S - 10 * S;
      bool on = i <= G.level;
      Color c = on ? mixcol(C(255, 220, 60), C(255, 70, 50), (i - 1) / 4.f) : C(60, 55, 90, 200);
      DrawCircle((int)x, (int)(y + 12 * S), 11 * S, INK);
      DrawCircle((int)x, (int)(y + 12 * S), 9 * S, c);
    }
    if (G.twist >= 0) {
      float ty = y + 40 * S;
      std::string nm = twistName(G.twist);
      float sz = 24 * S, tw = textWidth(nm, sz);
      Rectangle b{x1 - tw - 50 * S, ty, tw + 50 * S, 40 * S};
      panel(b, C(50, 45, 100, 235), 0.4f, INK, 3.f);
      drawTwistIcon(G.twist, b.x + 22 * S, b.y + 20 * S, 15 * S, time);
      text(nm, b.x + 42 * S, b.y + 6 * S, sz, C(255, 240, 160), Left);
    }
  }
  // ---- the job card, top left
  {
    const float S = L.S * 1.2f;   // (the job card is read by kids: a bit bigger)
    float x = full.x + 16 * S, y = full.y + 14 * S;
    const float cw = 340 * S, ch = 104 * S;
    const Job& J = G.job;
    float slide = 1.f;
    if (J.active) slide = smooth(J.t / 0.45f);
    else if (G.resultT > 0) slide = smooth(G.resultT / 0.4f);
    else slide = 0.f;
    // stars: the streak towards a golden truck
    if (slide > 0.01f || G.golden > 0) {
      float ox = -(1.f - slide) * (cw + 40 * S);
      Rectangle r{x + ox, y, cw, ch};
      Color paper = G.result < 0 && !J.active ? C(255, 215, 215) : (G.result > 0 && !J.active ? C(215, 255, 225) : C(255, 248, 225));
      panel(r, paper, 0.18f, INK, 3.f);
      // the stars (0..3)
      for (int i = 0; i < 3; i++) drawStar(r.x + r.width - 24 * S - (2 - i) * 30 * S, r.y + 18 * S, 12 * S, i < G.streak ? C(255, 200, 40) : C(205, 195, 170), time * (i < G.streak ? 1.5f : 0.f));
      DrawCircle((int)(r.x + 44 * S), (int)(r.y + ch * 0.46f), 34 * S, INK);
      DrawCircle((int)(r.x + 44 * S), (int)(r.y + ch * 0.46f), 31 * S, C(190, 225, 255));
      if (J.active) {
        drawJobIcon(J.kind, r.x + 44 * S, r.y + ch * 0.46f, 24 * S);
        float tsz = fitSize(J.title, 24 * S, cw - 98 * S - 4 * S);
        text(J.title, r.x + 90 * S, r.y + 36 * S, tsz, C(60, 40, 90), Left, C(0, 0, 0, 0));
        char buf[24];
        if (J.kind == (int)JobKind::NoFire) std::snprintf(buf, sizeof buf, "%d/%d S", J.shown, J.target);
        else std::snprintf(buf, sizeof buf, "%d/%d", std::min(J.shown, J.target), J.target);
        text(buf, r.x + 90 * S, r.y + 4 * S, 30 * S, C(235, 90, 60), Left, C(0, 0, 0, 0));
        float left = J.kind == (int)JobKind::NoFire ? J.t / J.limit : 1.f - J.t / J.limit;
        bar(Rectangle{r.x + 90 * S, r.y + ch - 26 * S, cw - 110 * S, 12 * S}, sat(left), (J.kind == (int)JobKind::NoFire ? true : left > 0.3f) ? C(90, 210, 120) : C(255, 90, 70), C(190, 180, 160));
      } else {
        text(G.resultText, r.x + cw * 0.5f, r.y + ch * 0.5f - 22 * S, fitSize(G.resultText, 40 * S, cw - 20 * S), G.result > 0 ? C(40, 170, 80) : C(220, 70, 70), Center, C(255, 255, 255), 3.f * S);
      }
    }
    if (G.golden > 0) {
      Rectangle b{x, slide > 0.01f ? y + ch + 10 * S : y, cw * 0.82f, 46 * S};
      panel(b, C(255, 200, 50, 245), 0.4f, INK, 3.f);
      bar(Rectangle{b.x + 10 * S, b.y + b.height - 12 * S, b.width - 20 * S, 7 * S}, sat(G.golden / 15.f), C(255, 255, 255), C(200, 140, 20));
      text("GOLDEN TRUCK 2x", b.x + b.width * 0.5f, b.y + 1 * S, 26 * S, C(120, 60, 0), Center, C(255, 240, 180), 2.f);
    }
  }
  // ---- the gate is still hungry: before the truck gets there, and after the boot
  if (G.hungryT > 0 && g.outcome == Outcome::Running) {
    const float a = smooth(G.hungryT / 0.5f), k = S * 1.15f, left = (float)std::max(1, G.need - g.goalsFedCount());
    const std::string t = "THE GATE WANTS " + std::to_string((int)left) + " MORE!", u = "FEED THE TRUCK ANYTHING: TRASH, TREES, HOUSES!";
    const float sz = fitSize(t, 58 * k, full.width * 0.6f), sz2 = fitSize(u, 28 * k, full.width * 0.6f), w = std::max(textWidth(t, sz), textWidth(u, sz2)) + 170 * k, h = 124 * k;
    Rectangle r{full.x + (full.width - w) * 0.5f, full.y + full.height * 0.27f, w, h};
    DrawRectangleRounded(Rectangle{r.x - 5, r.y - 5, r.width + 10, r.height + 10}, 0.3f, 8, withAlpha(INK, a));
    DrawRectangleRounded(r, 0.28f, 8, withAlpha(C(225, 70, 55), a));
    if (a > 0.6f) drawGateFace(r.x + 66 * k, r.y + h * 0.5f, 46 * k, -1.f, 0.5f + 0.5f * std::sin(time * 8.f), time);
    const float cx = r.x + 125 * k + (r.width - 150 * k) * 0.5f;
    text(t, cx, r.y + 10 * k, sz, withAlpha(WHITE, a), Center, withAlpha(INK, a), 4.f * S);
    text(u, cx, r.y + 80 * k, sz2, withAlpha(C(255, 240, 170), a), Center, withAlpha(INK, a), 3.f * S);
  }
  // ---- the chaos level banner and the twist banner
  if (G.lvlBanner > 0 && g.outcome == Outcome::Running) {
    float a = std::min(smooth((4.f - G.lvlBanner) / 0.35f), smooth(G.lvlBanner / 0.6f));
    float cx = full.x + full.width * 0.5f, y = full.y + full.height * 0.2f - (1.f - a) * 40 * S;
    if (L.gary.width > 0) y = std::max(y, L.gary.y + L.gary.height + 24 * S);
    std::string t = goalsLevelWord(G.level);
    float sz = fitSize(t, 48 * S, full.width * 0.7f);
    float tw = textWidth(t, sz);
    Rectangle r{cx - tw / 2 - 30 * S, y, tw + 60 * S, 66 * S};
    DrawRectangleRounded(Rectangle{r.x - 4, r.y - 4, r.width + 8, r.height + 8}, 0.3f, 8, withAlpha(INK, a));
    DrawRectangleRounded(r, 0.28f, 8, withAlpha(mixcol(C(255, 200, 50), C(255, 70, 50), (G.level - 1) / 4.f), a));
    text(t, cx, y + 8 * S, sz, withAlpha(WHITE, a), Center, withAlpha(INK, a), 4.f * S);
  }
  if (g.outcome == Outcome::Running && g.introT < 4.4f && (G.twist >= 0 || G.night > 0)) {
    float tt = g.introT;
    float in = smooth((tt - 0.3f) / 0.5f), out = 1.f - smooth((tt - 3.6f) / 0.8f);
    float a = std::min(in, out);
    float cx = full.x + full.width * 0.5f, y = full.y + full.height * 0.3f + 345 * S;
    if (a > 0.01f) {
      if (G.night > 0) text("NIGHT SHIFT " + std::to_string(G.night), cx, full.y + full.height * 0.3f - 52 * S, 40 * S, withAlpha(C(255, 150, 120), a), Center, withAlpha(INK, a), 4.f * S);
      if (G.twist >= 0) {
        std::string nm = twistName(G.twist), hint = twistHint(G.twist);
        float nsz = 54 * S, tw = textWidth(nm, nsz);
        float bx = cx - tw / 2 - 40 * S;
        DrawCircle((int)(bx - 6 * S), (int)(y + 36 * S), 52 * S, withAlpha(INK, a));
        DrawCircle((int)(bx - 6 * S), (int)(y + 36 * S), 48 * S, withAlpha(C(70, 60, 140), a));
        if (a > 0.5f) drawTwistIcon(G.twist, bx - 6 * S, y + 36 * S, 34 * S, time);
        text(nm, cx + 20 * S, y, nsz, withAlpha(C(255, 235, 120), a), Center, withAlpha(INK, a), 5.f * S);
        text(hint, cx + 20 * S, y + 62 * S, fitSize(hint, 30 * S, full.width * 0.8f), withAlpha(WHITE, a), Center, withAlpha(INK, a), 3.f * S);
      }
    }
  }
}

}  // namespace cc::ui
