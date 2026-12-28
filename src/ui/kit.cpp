// The comic UI kit: hard-shadowed buttons with big pictograms, sunbursts, halftone dots, hazard stripes and
// bouncing banners. Everything is drawn with raylib primitives (no image files). Icons are meant to be understood
// by a child who cannot read yet, so every menu row has one.
#include "ui/draw.hpp"
#include "rlgl.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

namespace cc::ui {

static const Color INK{20, 15, 40, 255};
static Color C4(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }

float easeOutBack(float x) { x = x < 0 ? 0 : (x > 1 ? 1 : x); float c1 = 1.70158f, c3 = c1 + 1; return 1 + c3 * std::pow(x - 1, 3) + c1 * std::pow(x - 1, 2); }
float easeOutElastic(float x) {
  if (x <= 0) return 0; if (x >= 1) return 1;
  return std::pow(2.f, -10.f * x) * std::sin((x * 10.f - 0.75f) * 2.0944f) + 1.f;
}

Icon iconForLabel(const std::string& l) {
  struct M { const char* k; Icon i; };
  static const M m[] = {
    {"PLAY AGAIN", Icon::Again}, {"NEXT SHIFT", Icon::Next}, {"NEXT PLACE", Icon::Next}, {"NIGHT SHIFT", Icon::Skull}, {"PLAY", Icon::Play}, {"PRACTICE", Icon::Flag}, {"PAD SETUP", Icon::Pad}, {"SETTINGS", Icon::Gear}, {"QUIT TO TITLE", Icon::Home},
    {"QUIT", Icon::Quit}, {"GARAGE", Icon::Garage}, {"TITLE", Icon::Home}, {"BODY", Icon::Truck}, {"PAINT", Icon::Paint}, {"ACCENT", Icon::Paint}, {"STRIPES", Icon::Stripes},
    {"HORN", Icon::Horn}, {"ORNAMENT", Icon::Duck}, {"WHEELS", Icon::Wheel}, {"PERK", Icon::Perk}, {"SHIFT", Icon::Sun}, {"DIFFICULTY", Icon::Skull}, {"GO!", Icon::Flag},
    {"MASTER VOLUME", Icon::Volume}, {"MUSIC VOLUME", Icon::Music}, {"MUSIC", Icon::Music}, {"SFX VOLUME", Icon::Sound}, {"SCREEN SHAKE", Icon::Fist}, {"SPLIT SCREEN", Icon::Split},
    {"GRAPHICS", Icon::Quality}, {"RENDER SCALE", Icon::Zoom}, {"BACK", Icon::Back}, {"RESUME", Icon::Resume}, {"SKIP", Icon::Next}, {"SECRETS", Icon::Star}, {"ROBOT", Icon::Robot}, {"HAND P2", Icon::Robot}, {"KID MODE", Icon::Kid}, {"PHONE", Icon::Phone}, {"MINI GAMES", Icon::Flag},
  };
  for (const M& e : m) if (l.rfind(e.k, 0) == 0) return e.i;
  return Icon::None;
}

static void thickLine(float x0, float y0, float x1, float y1, float w, Color c) { DrawLineEx(Vector2{x0, y0}, Vector2{x1, y1}, w, c); DrawCircle((int)x0, (int)y0, w * 0.5f, c); DrawCircle((int)x1, (int)y1, w * 0.5f, c); }

void icon(Icon ic, float cx, float cy, float r, Color c, float t) {
  Color dk = INK, wh = C4(255, 255, 255);
  float lw = std::max(2.f, r * 0.16f);
  switch (ic) {
    case Icon::Play: DrawTriangle(Vector2{cx - r * 0.45f, cy - r * 0.7f}, Vector2{cx - r * 0.45f, cy + r * 0.7f}, Vector2{cx + r * 0.75f, cy}, c); break;
    case Icon::Resume: DrawTriangle(Vector2{cx - r * 0.45f, cy - r * 0.7f}, Vector2{cx - r * 0.45f, cy + r * 0.7f}, Vector2{cx + r * 0.75f, cy}, c); break;
    case Icon::Pad:
      DrawRectangleRounded(Rectangle{cx - r * 0.9f, cy - r * 0.45f, r * 1.8f, r * 0.95f}, 0.6f, 8, c);
      DrawRectangle((int)(cx - r * 0.55f), (int)(cy - r * 0.08f), (int)(r * 0.5f), (int)(r * 0.16f), dk); DrawRectangle((int)(cx - r * 0.38f), (int)(cy - r * 0.25f), (int)(r * 0.16f), (int)(r * 0.5f), dk);
      DrawCircle((int)(cx + r * 0.35f), (int)(cy + r * 0.05f), r * 0.13f, dk); DrawCircle((int)(cx + r * 0.6f), (int)(cy - r * 0.1f), r * 0.13f, dk); break;
    case Icon::Gear: {
      for (int i = 0; i < 8; i++) { float a = i * 0.7854f + t * 0.4f; DrawCircle((int)(cx + std::cos(a) * r * 0.72f), (int)(cy + std::sin(a) * r * 0.72f), r * 0.2f, c); }
      DrawCircle((int)cx, (int)cy, r * 0.65f, c); DrawCircle((int)cx, (int)cy, r * 0.26f, dk); break; }
    case Icon::Quit: DrawRectangleRounded(Rectangle{cx - r * 0.7f, cy - r * 0.8f, r * 0.9f, r * 1.6f}, 0.15f, 6, c); thickLine(cx - r * 0.05f, cy, cx + r * 0.8f, cy, lw * 1.3f, c); DrawTriangle(Vector2{cx + r * 0.9f, cy}, Vector2{cx + r * 0.4f, cy - r * 0.4f}, Vector2{cx + r * 0.4f, cy + r * 0.4f}, c); DrawCircle((int)(cx - r * 0.1f), (int)cy, r * 0.09f, dk); break;
    case Icon::Truck:
      DrawRectangleRounded(Rectangle{cx - r * 0.95f, cy - r * 0.45f, r * 1.2f, r * 0.8f}, 0.25f, 6, c);
      DrawRectangleRounded(Rectangle{cx + r * 0.3f, cy - r * 0.2f, r * 0.65f, r * 0.55f}, 0.3f, 6, shade(c, 0.85f));
      DrawCircle((int)(cx - r * 0.5f), (int)(cy + r * 0.45f), r * 0.26f, dk); DrawCircle((int)(cx + r * 0.55f), (int)(cy + r * 0.45f), r * 0.26f, dk);
      DrawCircle((int)(cx - r * 0.5f), (int)(cy + r * 0.45f), r * 0.1f, wh); DrawCircle((int)(cx + r * 0.55f), (int)(cy + r * 0.45f), r * 0.1f, wh); break;
    case Icon::Paint:
      DrawCircle((int)cx, (int)(cy + r * 0.2f), r * 0.62f, c); DrawTriangle(Vector2{cx - r * 0.55f, cy + r * 0.0f}, Vector2{cx + r * 0.55f, cy + r * 0.0f}, Vector2{cx, cy - r * 0.9f}, c);
      DrawCircle((int)(cx - r * 0.22f), (int)(cy + r * 0.05f), r * 0.14f, withAlpha(wh, 0.6f)); break;
    case Icon::Stripes: for (int i = -1; i <= 1; i++) DrawRectangle((int)(cx - r * 0.85f), (int)(cy + i * r * 0.5f - r * 0.12f), (int)(r * 1.7f), (int)(r * 0.26f), i == 0 ? wh : c); break;
    case Icon::Horn:
      DrawRectangleRounded(Rectangle{cx - r * 0.85f, cy - r * 0.25f, r * 0.5f, r * 0.5f}, 0.3f, 4, c);
      DrawTriangle(Vector2{cx - r * 0.4f, cy - r * 0.2f}, Vector2{cx - r * 0.4f, cy + r * 0.2f}, Vector2{cx + r * 0.45f, cy + r * 0.75f}, c);
      DrawTriangle(Vector2{cx - r * 0.4f, cy - r * 0.2f}, Vector2{cx + r * 0.45f, cy + r * 0.75f}, Vector2{cx + r * 0.45f, cy - r * 0.75f}, c);
      for (int k = 0; k < 2; k++) DrawRing(Vector2{cx + r * 0.5f, cy}, r * (0.35f + k * 0.28f), r * (0.35f + k * 0.28f) + lw, -50.f, 50.f, 10, c); break;
    case Icon::Duck:
      DrawCircle((int)(cx - r * 0.1f), (int)(cy + r * 0.25f), r * 0.55f, c); DrawCircle((int)(cx + r * 0.2f), (int)(cy - r * 0.3f), r * 0.4f, c);
      DrawTriangle(Vector2{cx + r * 0.55f, cy - r * 0.4f}, Vector2{cx + r * 0.55f, cy - r * 0.15f}, Vector2{cx + r * 0.95f, cy - r * 0.25f}, C4(255, 140, 30));
      DrawCircle((int)(cx + r * 0.3f), (int)(cy - r * 0.4f), r * 0.08f, dk); break;
    case Icon::Wheel: DrawCircle((int)cx, (int)cy, r * 0.8f, dk); DrawCircle((int)cx, (int)cy, r * 0.62f, c); DrawCircle((int)cx, (int)cy, r * 0.3f, dk); for (int i = 0; i < 5; i++) { float a = i * 1.2566f + t; DrawCircle((int)(cx + std::cos(a) * r * 0.45f), (int)(cy + std::sin(a) * r * 0.45f), r * 0.07f, wh); } break;
    case Icon::Perk: case Icon::Star: drawStar(cx, cy, r * 0.95f, c, std::sin(t * 2.f) * 0.15f); break;
    case Icon::Sun:
      DrawCircle((int)cx, (int)cy, r * 0.45f, c);
      for (int i = 0; i < 8; i++) { float a = i * 0.7854f + t * 0.5f; thickLine(cx + std::cos(a) * r * 0.68f, cy + std::sin(a) * r * 0.68f, cx + std::cos(a) * r * 0.95f, cy + std::sin(a) * r * 0.95f, lw, c); } break;
    case Icon::Skull:
      DrawCircle((int)cx, (int)(cy - r * 0.1f), r * 0.65f, c); DrawRectangleRounded(Rectangle{cx - r * 0.4f, cy + r * 0.3f, r * 0.8f, r * 0.5f}, 0.3f, 4, c);
      DrawCircle((int)(cx - r * 0.25f), (int)(cy - r * 0.12f), r * 0.17f, dk); DrawCircle((int)(cx + r * 0.25f), (int)(cy - r * 0.12f), r * 0.17f, dk);
      DrawRectangle((int)(cx - r * 0.2f), (int)(cy + r * 0.45f), (int)(r * 0.07f), (int)(r * 0.3f), dk); DrawRectangle((int)(cx + r * 0.13f), (int)(cy + r * 0.45f), (int)(r * 0.07f), (int)(r * 0.3f), dk); break;
    case Icon::Flag:
      thickLine(cx - r * 0.6f, cy + r * 0.85f, cx - r * 0.6f, cy - r * 0.85f, lw, c);
      for (int y = 0; y < 3; y++) for (int x = 0; x < 3; x++) DrawRectangle((int)(cx - r * 0.55f + x * r * 0.42f), (int)(cy - r * 0.85f + y * r * 0.34f + std::sin(t * 4.f + x) * r * 0.05f), (int)(r * 0.42f), (int)(r * 0.34f), (x + y) % 2 ? dk : wh); break;
    case Icon::Next: DrawTriangle(Vector2{cx - r * 0.8f, cy - r * 0.6f}, Vector2{cx - r * 0.8f, cy + r * 0.6f}, Vector2{cx, cy}, c); DrawTriangle(Vector2{cx, cy - r * 0.6f}, Vector2{cx, cy + r * 0.6f}, Vector2{cx + r * 0.8f, cy}, c); break;
    case Icon::Again: DrawRing(Vector2{cx, cy}, r * 0.5f, r * 0.5f + lw * 1.4f, 40.f, 330.f, 16, c); DrawTriangle(Vector2{cx + r * 0.55f, cy - r * 0.6f}, Vector2{cx + r * 0.95f, cy - r * 0.05f}, Vector2{cx + r * 0.1f, cy - r * 0.05f}, c); break;
    case Icon::Garage: case Icon::Home:
      DrawTriangle(Vector2{cx - r * 0.95f, cy - r * 0.1f}, Vector2{cx + r * 0.95f, cy - r * 0.1f}, Vector2{cx, cy - r * 0.9f}, c);
      DrawRectangle((int)(cx - r * 0.7f), (int)(cy - r * 0.1f), (int)(r * 1.4f), (int)(r * 0.9f), c);
      if (ic == Icon::Garage) { for (int i = 0; i < 3; i++) DrawRectangle((int)(cx - r * 0.45f), (int)(cy + r * 0.05f + i * r * 0.22f), (int)(r * 0.9f), (int)(r * 0.1f), dk); }
      else DrawRectangle((int)(cx - r * 0.18f), (int)(cy + r * 0.25f), (int)(r * 0.36f), (int)(r * 0.55f), dk); break;
    case Icon::Music: DrawCircle((int)(cx - r * 0.35f), (int)(cy + r * 0.5f), r * 0.3f, c); DrawCircle((int)(cx + r * 0.45f), (int)(cy + r * 0.3f), r * 0.3f, c); thickLine(cx - r * 0.1f, cy + r * 0.45f, cx - r * 0.1f, cy - r * 0.7f, lw, c); thickLine(cx + r * 0.7f, cy + r * 0.25f, cx + r * 0.7f, cy - r * 0.9f, lw, c); thickLine(cx - r * 0.1f, cy - r * 0.7f, cx + r * 0.7f, cy - r * 0.9f, lw * 1.4f, c); break;
    case Icon::Sound: case Icon::Volume:
      DrawRectangle((int)(cx - r * 0.8f), (int)(cy - r * 0.25f), (int)(r * 0.4f), (int)(r * 0.5f), c); DrawTriangle(Vector2{cx - r * 0.4f, cy - r * 0.25f}, Vector2{cx - r * 0.4f, cy + r * 0.25f}, Vector2{cx + r * 0.15f, cy + r * 0.75f}, c); DrawTriangle(Vector2{cx - r * 0.4f, cy - r * 0.25f}, Vector2{cx + r * 0.15f, cy + r * 0.75f}, Vector2{cx + r * 0.15f, cy - r * 0.75f}, c);
      DrawRing(Vector2{cx + r * 0.2f, cy}, r * 0.4f, r * 0.4f + lw, -45.f, 45.f, 8, c); if (ic == Icon::Volume) DrawRing(Vector2{cx + r * 0.2f, cy}, r * 0.7f, r * 0.7f + lw, -45.f, 45.f, 8, c); break;
    case Icon::Screen: DrawRectangleRounded(Rectangle{cx - r * 0.85f, cy - r * 0.6f, r * 1.7f, r * 1.2f}, 0.15f, 6, c); DrawRectangle((int)(cx - r * 0.7f), (int)(cy - r * 0.45f), (int)(r * 1.4f), (int)(r * 0.9f), dk); break;
    case Icon::Split: DrawRectangleRounded(Rectangle{cx - r * 0.9f, cy - r * 0.6f, r * 1.8f, r * 1.2f}, 0.15f, 6, c); DrawRectangle((int)(cx - r * 0.04f), (int)(cy - r * 0.6f), (int)(r * 0.08f), (int)(r * 1.2f), dk); break;
    case Icon::Quality: drawStar(cx - r * 0.4f, cy + r * 0.25f, r * 0.45f, c, 0); drawStar(cx + r * 0.1f, cy - r * 0.3f, r * 0.55f, c, 0.2f); drawStar(cx + r * 0.55f, cy + r * 0.4f, r * 0.3f, c, 0.1f); break;
    case Icon::Zoom: DrawRing(Vector2{cx - r * 0.1f, cy - r * 0.1f}, r * 0.5f, r * 0.5f + lw * 1.3f, 0.f, 360.f, 20, c); thickLine(cx + r * 0.28f, cy + r * 0.28f, cx + r * 0.85f, cy + r * 0.85f, lw * 1.5f, c); break;
    case Icon::Back: DrawTriangle(Vector2{cx - r * 0.9f, cy}, Vector2{cx - r * 0.1f, cy + r * 0.75f}, Vector2{cx - r * 0.1f, cy - r * 0.75f}, c); DrawRing(Vector2{cx + r * 0.1f, cy + r * 0.1f}, r * 0.35f, r * 0.35f + lw * 1.6f, -90.f, 90.f, 12, c); DrawRectangle((int)(cx - r * 0.1f), (int)(cy - r * 0.35f - lw * 1.6f + r * 0.1f), (int)(r * 0.3f), (int)(lw * 1.6f), c); break;
    case Icon::Robot:
      DrawRectangleRounded(Rectangle{cx - r * 0.65f, cy - r * 0.5f, r * 1.3f, r * 1.1f}, 0.3f, 6, c); thickLine(cx, cy - r * 0.5f, cx, cy - r * 0.85f, lw * 0.8f, c); DrawCircle((int)cx, (int)(cy - r * 0.9f), r * 0.12f, C4(255, 90, 90));
      DrawCircle((int)(cx - r * 0.3f), (int)(cy - r * 0.05f), r * 0.2f, wh); DrawCircle((int)(cx + r * 0.3f), (int)(cy - r * 0.05f), r * 0.2f, wh); DrawCircle((int)(cx - r * 0.3f), (int)(cy - r * 0.05f), r * 0.08f, dk); DrawCircle((int)(cx + r * 0.3f), (int)(cy - r * 0.05f), r * 0.08f, dk); break;
    case Icon::Kid: DrawCircle((int)cx, (int)(cy + r * 0.05f), r * 0.65f, c); DrawCircle((int)(cx - r * 0.22f), (int)(cy - r * 0.05f), r * 0.1f, dk); DrawCircle((int)(cx + r * 0.22f), (int)(cy - r * 0.05f), r * 0.1f, dk); DrawRing(Vector2{cx, cy + r * 0.1f}, r * 0.28f, r * 0.28f + lw * 0.7f, 20.f, 160.f, 8, dk); DrawCircle((int)cx, (int)(cy - r * 0.75f), r * 0.14f, c); break;
    case Icon::Trophy: DrawRectangleRounded(Rectangle{cx - r * 0.5f, cy - r * 0.8f, r, r * 1.0f}, 0.3f, 6, c); DrawRectangle((int)(cx - r * 0.1f), (int)(cy + r * 0.15f), (int)(r * 0.2f), (int)(r * 0.4f), c); DrawRectangleRounded(Rectangle{cx - r * 0.5f, cy + r * 0.55f, r, r * 0.25f}, 0.4f, 4, c); break;
    case Icon::Flame: DrawCircle((int)cx, (int)(cy + r * 0.25f), r * 0.55f, c); DrawTriangle(Vector2{cx - r * 0.5f, cy + r * 0.1f}, Vector2{cx + r * 0.5f, cy + r * 0.1f}, Vector2{cx + r * 0.1f, cy - r * 0.95f}, c); DrawCircle((int)cx, (int)(cy + r * 0.38f), r * 0.28f, C4(255, 240, 150)); break;
    case Icon::Phone: { float a = std::sin(t * 18.f) * 0.08f - 0.5f; auto R = [&](float x, float y) { return Vector2{cx + (x * std::cos(a) - y * std::sin(a)) * r, cy + (x * std::sin(a) + y * std::cos(a)) * r}; };
      for (int i = 0; i <= 12; i++) { float u = i / 6.f - 1.f; DrawCircleV(R(u * 0.62f, -0.28f + u * u * 0.28f), r * 0.24f, c); }
      for (int s = -1; s <= 1; s += 2) { DrawCircleV(R(s * 0.64f, 0.18f), r * 0.34f, c); DrawCircleV(R(s * 0.66f, 0.3f), r * 0.17f, dk); } break; }
    case Icon::Fist: DrawRectangleRounded(Rectangle{cx - r * 0.6f, cy - r * 0.35f, r * 1.2f, r * 0.9f}, 0.4f, 6, c); for (int i = 0; i < 4; i++) DrawCircle((int)(cx - r * 0.45f + i * r * 0.3f), (int)(cy - r * 0.35f), r * 0.15f, c); break;
    default: break;
  }
}

static Color accentFor(Icon i) {
  switch (i) {
    case Icon::Play: case Icon::Resume: case Icon::Flag: case Icon::Next: return C4(60, 200, 110);
    case Icon::Quit: case Icon::Skull: return C4(235, 80, 90);
    case Icon::Pad: case Icon::Sound: case Icon::Volume: case Icon::Zoom: return C4(70, 150, 240);
    case Icon::Gear: case Icon::Quality: case Icon::Screen: case Icon::Split: return C4(150, 120, 230);
    case Icon::Paint: case Icon::Stripes: case Icon::Duck: return C4(255, 150, 60);
    case Icon::Music: case Icon::Horn: return C4(255, 110, 160);
    case Icon::Phone: return C4(60, 200, 110);
    case Icon::Robot: case Icon::Kid: return C4(80, 200, 200);
    default: return C4(255, 190, 40);
  }
}

void comicButton(Rectangle r, const std::string& label, const std::string& value, Icon ic, bool sel, bool arrows, float t, Color swatch) {
  float h = r.height;
  float pulse = sel ? 1.f + std::sin(t * 7.f) * 0.012f : 1.f;
  float scale = (sel ? 1.035f : 1.f) * pulse;
  float cx = r.x + r.width * 0.5f, cy = r.y + h * 0.5f;
  rlPushMatrix();
  rlTranslatef(cx, cy, 0);
  if (sel) rlRotatef(std::sin(t * 5.f) * 0.7f - 0.6f, 0, 0, 1);
  rlScalef(scale, scale, 1);
  rlTranslatef(-cx, -cy, 0);
  float sh = std::max(3.f, h * 0.1f);
  Rectangle body = r;
  DrawRectangleRounded(Rectangle{r.x + sh * 0.6f, r.y + sh, r.width, h}, 0.4f, 10, C4(20, 15, 40, 150));        // hard drop shadow
  DrawRectangleRounded(Rectangle{body.x - 4, body.y - 4, body.width + 8, body.height + 8}, 0.42f, 10, INK);      // ink outline
  Color fill = sel ? C4(255, 226, 80) : C4(252, 246, 232);
  DrawRectangleRounded(body, 0.4f, 10, fill);
  DrawRectangleRounded(Rectangle{body.x + h * 0.25f, body.y + 3, body.width - h * 0.5f, h * 0.2f}, 0.8f, 6, withAlpha(WHITE, sel ? 0.55f : 0.7f));   // gloss
  // icon badge
  float br = h * 0.4f, bx = body.x + h * 0.52f;
  Color acc = accentFor(ic);
  if (ic != Icon::None) {
    DrawCircle((int)bx, (int)cy + 2, br + 4, INK);
    DrawCircle((int)bx, (int)cy, br + 2, INK);
    DrawCircle((int)bx, (int)cy, br, sel ? acc : shade(acc, 0.95f));
    DrawCircle((int)(bx - br * 0.3f), (int)(cy - br * 0.35f), br * 0.35f, withAlpha(WHITE, 0.3f));
    icon(ic, bx, cy, br * 0.74f, WHITE, t);
  }
  float tx = body.x + (ic != Icon::None ? h * 1.2f : h * 0.4f);
  Color ink = sel ? C4(80, 30, 90) : C4(70, 50, 100);
  float ls = h * 0.62f, lw0 = textWidth(label, ls), lmax = body.width - (tx - body.x) - h * 0.35f - (value.empty() ? 0.f : h * 3.f);
  if (lw0 > lmax && lmax > 30) ls *= lmax / lw0;
  text(label, tx, cy - ls * 0.5f, ls, ink, Left, Color{0, 0, 0, 0});
  float rx = body.x + body.width - h * 0.4f;
  if (!value.empty()) {
    bool isPct = value.size() > 1 && value.back() == '%' && std::isdigit((unsigned char)value[0]);
    Color vc = sel ? C4(190, 40, 80) : C4(110, 80, 150);
    if (isPct) {
      float v = std::atof(value.c_str()) / 100.f;
      float bw = h * 3.4f, bh = h * 0.34f, bxx = rx - bw - (arrows && sel ? h * 0.7f : 0.f);
      DrawRectangleRounded(Rectangle{bxx - 3, cy - bh * 0.5f - 3, bw + 6, bh + 6}, 0.5f, 8, INK);
      DrawRectangleRounded(Rectangle{bxx, cy - bh * 0.5f, bw, bh}, 0.5f, 8, C4(210, 200, 225));
      if (v > 0.01f) DrawRectangleRounded(Rectangle{bxx, cy - bh * 0.5f, std::max(bh, bw * v), bh}, 0.5f, 8, sel ? C4(255, 110, 140) : C4(150, 120, 230));
      DrawCircle((int)(bxx + std::max(bh * 0.5f, bw * v - bh * 0.1f)), (int)cy, bh * 0.75f, INK);
      DrawCircle((int)(bxx + std::max(bh * 0.5f, bw * v - bh * 0.1f)), (int)cy, bh * 0.58f, C4(255, 255, 255));
      rx = bxx - h * 0.25f;
      text(value, rx, cy - h * 0.28f, h * 0.5f, vc, Right, Color{0, 0, 0, 0});
    } else {
      std::string v = value;
      float vs = h * 0.56f;
      float wv = textWidth(v, vs);
      float maxW = body.width - (tx - body.x) - textWidth(label, ls) - h * 1.2f;
      if (wv > maxW && maxW > 40) vs *= maxW / wv;
      if (arrows && sel) {
        float aw = h * 0.16f, off = std::sin(t * 9.f) * 2.5f;
        float vw = textWidth(v, vs);
        DrawTriangle(Vector2{rx - vw - h * 0.55f - off, cy}, Vector2{rx - vw - h * 0.3f - off, cy + aw * 1.5f}, Vector2{rx - vw - h * 0.3f - off, cy - aw * 1.5f}, vc);
        DrawTriangle(Vector2{rx + h * 0.35f + off, cy}, Vector2{rx + h * 0.1f + off, cy - aw * 1.5f}, Vector2{rx + h * 0.1f + off, cy + aw * 1.5f}, vc);
      }
      if (swatch.a > 0) {
        float sr = h * 0.27f, sx = rx - textWidth(v, vs) - h * 0.4f - (arrows && sel ? h * 0.35f : 0.f);
        DrawCircle((int)sx, (int)cy + 1, sr + 3, INK); DrawCircle((int)sx, (int)cy, sr, swatch); DrawCircle((int)(sx - sr * 0.3f), (int)(cy - sr * 0.3f), sr * 0.3f, withAlpha(WHITE, 0.45f));
      }
      text(v, rx, cy - vs * 0.55f, vs, vc, Right, Color{0, 0, 0, 0});
    }
  }
  rlPopMatrix();
  if (sel) {   // bouncing pointer in the margin
    float bob = std::sin(t * 8.f) * h * 0.1f;
    float px = r.x - h * 0.55f + bob, py = cy;
    DrawTriangle(Vector2{px + h * 0.42f, py}, Vector2{px - h * 0.02f, py + h * 0.3f}, Vector2{px - h * 0.02f, py - h * 0.3f}, INK);
    DrawTriangle(Vector2{px + h * 0.34f, py}, Vector2{px + h * 0.06f, py + h * 0.2f}, Vector2{px + h * 0.06f, py - h * 0.2f}, C4(255, 90, 120));
  }
}

void sunburst(float cx, float cy, float r, int rays, float rot, Color a, Color b) {
  for (int i = 0; i < rays; i++) {
    float a0 = rot + i * 6.2832f / rays, a1 = rot + (i + 0.5f) * 6.2832f / rays;
    Vector2 p0{cx + std::cos(a0) * r, cy + std::sin(a0) * r}, p1{cx + std::cos(a1) * r, cy + std::sin(a1) * r};
    DrawTriangle(Vector2{cx, cy}, p1, p0, a);
    float a2 = rot + (i + 1) * 6.2832f / rays;
    Vector2 p2{cx + std::cos(a2) * r, cy + std::sin(a2) * r};
    DrawTriangle(Vector2{cx, cy}, p2, p1, b);
  }
}

void halftone(Rectangle area, Color c, float cell, float t, int corner) {
  float ox = (corner & 1) ? area.x + area.width : area.x, oy = (corner & 2) ? area.y + area.height : area.y;
  float maxd = std::sqrt(area.width * area.width + area.height * area.height) * 0.7f;
  for (float y = 0; y < area.height; y += cell)
    for (float x = 0; x < area.width; x += cell) {
      float px = area.x + x + ((int)(y / cell) % 2) * cell * 0.5f, py = area.y + y;
      float d = std::sqrt((px - ox) * (px - ox) + (py - oy) * (py - oy)) / maxd;
      float rr = (1.f - d) * cell * 0.5f * (0.9f + 0.1f * std::sin(t * 1.5f + d * 6.f));
      if (rr > 0.8f) DrawCircle((int)px, (int)py, rr, c);
    }
}

void hazardStripe(Rectangle r, float t, float h) {
  BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
  DrawRectangleRec(r, C4(255, 214, 40));
  float w = h * 0.9f, off = std::fmod(t * 30.f, w * 2.f);
  for (float x = r.x - r.height - w * 2 + off; x < r.x + r.width + r.height; x += w * 2)
    DrawTriangle(Vector2{x, r.y + r.height}, Vector2{x + w, r.y + r.height}, Vector2{x + w + r.height, r.y}, INK), DrawTriangle(Vector2{x, r.y + r.height}, Vector2{x + w + r.height, r.y}, Vector2{x + r.height, r.y}, INK);
  EndScissorMode();
}

void titleBanner(const std::string& s, float cx, float y, float size, Color fill, Color ink, float t, float tilt) {
  rlPushMatrix();
  rlTranslatef(cx, y + size * 0.5f, 0);
  rlRotatef(tilt * 57.3f + std::sin(t * 1.7f) * 0.8f, 0, 0, 1);
  rlTranslatef(-cx, -(y + size * 0.5f), 0);
  text(s, cx + size * 0.05f, y + size * 0.07f, size, C4(20, 15, 40, 120), Center, C4(20, 15, 40, 120), size * 0.07f);   // drop shadow
  text(s, cx, y, size, fill, Center, ink, size * 0.07f);
  rlPopMatrix();
}

void logoText(const std::string& s, float cx, float y, float size, Color fill, Color ink, float t, float intro, float phase) {
  float total = 0; std::vector<float> w;
  for (char ch : s) { float cw = textWidth(std::string(1, ch), size); w.push_back(cw); total += cw; }
  float x = cx - total * 0.5f;
  for (size_t i = 0; i < s.size(); i++) {
    float cwid = w[i];
    if (s[i] != ' ') {
      float k = (float)i / std::max<size_t>(1, s.size());
      float u = (intro - k * 0.35f) / 0.55f;               // staggered drop-in
      float e = u <= 0 ? 0.f : easeOutElastic(std::min(1.f, u));
      float drop = (1.f - e) * -size * 1.6f;
      float bob = std::sin(t * 2.4f + phase + i * 0.8f) * size * 0.025f;
      float rot = std::sin(t * 1.6f + phase + i * 1.3f) * 2.2f + (1.f - e) * 25.f;
      float px = x + cwid * 0.5f, py = y + size * 0.5f + drop + bob;
      if (u > -0.2f) {
        rlPushMatrix(); rlTranslatef(px, py, 0); rlRotatef(rot, 0, 0, 1); rlTranslatef(-px, -py, 0);
        float sc = 0.9f + 0.1f * e; (void)sc;
        std::string c(1, s[i]);
        text(c, px + size * 0.045f, y + drop + bob + size * 0.06f, size, C4(20, 15, 40, 110), Center, C4(20, 15, 40, 110), size * 0.075f);
        text(c, px, y + drop + bob, size, fill, Center, ink, size * 0.075f);
        text(c, px - size * 0.02f, y + drop + bob - size * 0.02f, size, withAlpha(WHITE, 0.0f), Center, Color{0, 0, 0, 0});
        rlPopMatrix();
      }
    }
    x += cwid;
  }
}

void ticket(Rectangle r, Color fill, float tilt) {
  float cx = r.x + r.width * 0.5f, cy = r.y + r.height * 0.5f;
  rlPushMatrix();
  rlTranslatef(cx, cy, 0); rlRotatef(tilt * 57.3f, 0, 0, 1); rlTranslatef(-cx, -cy, 0);
  DrawRectangleRounded(Rectangle{r.x + 10, r.y + 12, r.width, r.height}, 0.04f, 8, C4(20, 15, 40, 140));
  DrawRectangleRounded(Rectangle{r.x - 5, r.y - 5, r.width + 10, r.height + 10}, 0.04f, 8, INK);
  DrawRectangleRounded(r, 0.04f, 8, fill);
  for (float x = r.x + 20; x < r.x + r.width - 14; x += 26) DrawCircle((int)x, (int)(r.y + 14), 4.f, withAlpha(INK, 0.35f));
  rlPopMatrix();
}

}  // namespace cc::ui
