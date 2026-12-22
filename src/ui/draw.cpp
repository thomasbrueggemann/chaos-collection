#include "ui/draw.hpp"
#include <cmath>
#include <cstdio>
#include <vector>

namespace cc::ui {

static Font g_font{};
static bool g_haveFont = false;

bool initFont() {
  // our own generated lettering (see font_gen.cpp): no system fonts, no files
  g_font = makeComicFont();
  if (g_font.texture.id > 0) { SetTextureFilter(g_font.texture, TEXTURE_FILTER_BILINEAR); g_haveFont = true; return true; }
  g_font = GetFontDefault();
  return false;
}
void shutdownFont() { if (g_haveFont) UnloadFont(g_font); g_haveFont = false; }
Font& font() { return g_font; }

float textWidth(const std::string& s, float size) { return MeasureTextEx(g_font, s.c_str(), size, size * 0.02f).x; }

Color withAlpha(Color c, float a) { c.a = (unsigned char)(clampf(a, 0, 1) * 255); return c; }
Color shade(Color c, float f) { return Color{(unsigned char)clampf(c.r * f, 0, 255), (unsigned char)clampf(c.g * f, 0, 255), (unsigned char)clampf(c.b * f, 0, 255), c.a}; }

void text(const std::string& s, float x, float y, float size, Color c, Align a, Color outline, float ow) {
  if (s.empty()) return;
  float w = textWidth(s, size);
  if (a == Center) x -= w * 0.5f; else if (a == Right) x -= w;
  if (ow <= 0) ow = std::max(2.f, size * 0.07f);
  Vector2 sp{0, 0};
  float spacing = size * 0.02f;
  if (outline.a > 0) {
    for (int i = 0; i < 12; i++) {
      float ang = i / 12.f * 6.2832f;
      DrawTextEx(g_font, s.c_str(), Vector2{x + std::cos(ang) * ow, y + std::sin(ang) * ow}, size, spacing, outline);
    }
  }
  (void)sp;
  DrawTextEx(g_font, s.c_str(), Vector2{x, y}, size, spacing, c);
}

void panel(Rectangle r, Color fill, float radius, Color border, float bw) {
  if (border.a > 0 && bw > 0) DrawRectangleRounded(Rectangle{r.x - bw, r.y - bw, r.width + bw * 2, r.height + bw * 2}, radius, 10, border);
  DrawRectangleRounded(r, radius, 10, fill);
}

void bar(Rectangle r, float v, Color fill, Color back) {
  DrawRectangleRounded(Rectangle{r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 0.5f, 8, Color{20, 15, 40, 255});
  DrawRectangleRounded(r, 0.5f, 8, back);
  v = clampf(v, 0.f, 1.f);
  if (v > 0.01f) DrawRectangleRounded(Rectangle{r.x, r.y, std::max(r.height, r.width * v), r.height}, 0.5f, 8, fill);
  DrawRectangleRounded(Rectangle{r.x + 3, r.y + 2, std::max(2.f, r.width * v - 6), r.height * 0.3f}, 0.5f, 6, withAlpha(WHITE, 0.25f));
}

static void tri(float cx, float cy, float r, float ang, Color c) {
  Vector2 a{cx + std::cos(ang) * r, cy + std::sin(ang) * r};
  Vector2 b{cx + std::cos(ang + 2.5f) * r * 0.8f, cy + std::sin(ang + 2.5f) * r * 0.8f};
  Vector2 d{cx + std::cos(ang - 2.5f) * r * 0.8f, cy + std::sin(ang - 2.5f) * r * 0.8f};
  DrawTriangle(a, d, b, c);
}

static void padIcon(Btn b, float cx, float cy, float r) {
  Color base, fg = WHITE; std::string label;
  switch (b) {
    case Btn::A: base = Color{50, 110, 235, 255}; label = "A"; break;
    case Btn::B: base = Color{40, 170, 80, 255}; label = "B"; break;
    case Btn::Z: base = Color{90, 90, 105, 255}; label = "Z"; break;
    case Btn::L: base = Color{90, 90, 105, 255}; label = "L"; break;
    case Btn::R: base = Color{90, 90, 105, 255}; label = "R"; break;
    case Btn::START: base = Color{225, 55, 55, 255}; label = "START"; break;
    default: base = Color{250, 205, 40, 255}; fg = Color{60, 40, 0, 255}; break;
  }
  if (b == Btn::START) {
    DrawRectangleRounded(Rectangle{cx - r * 1.5f - 3, cy - r * 0.7f - 3, r * 3.f + 6, r * 1.4f + 8}, 0.6f, 8, Color{20, 15, 40, 255});
    DrawRectangleRounded(Rectangle{cx - r * 1.5f, cy - r * 0.7f, r * 3.f, r * 1.4f}, 0.6f, 8, base);
    text("START", cx, cy - r * 0.5f, r * 0.95f, WHITE, Center, Color{0, 0, 0, 0});
    return;
  }
  if (b == Btn::L || b == Btn::R || b == Btn::Z) {   // shoulder buttons and the trigger are long, not round
    DrawRectangleRounded(Rectangle{cx - r * 1.15f - 3, cy - r * 0.8f - 3, r * 2.3f + 6, r * 1.6f + 8}, b == Btn::Z ? 0.35f : 0.75f, 8, Color{20, 15, 40, 255});
    DrawRectangleRounded(Rectangle{cx - r * 1.15f, cy - r * 0.8f, r * 2.3f, r * 1.6f}, b == Btn::Z ? 0.35f : 0.75f, 8, base);
    text(label, cx, cy - r * 0.62f, r * 1.25f, fg, Center, Color{0, 0, 0, 0}); return;
  }
  DrawCircle((int)cx, (int)cy + 2, r + 3, Color{20, 15, 40, 255});
  DrawCircle((int)cx, (int)cy, r, base);
  DrawCircle((int)(cx - r * 0.25f), (int)(cy - r * 0.3f), r * 0.45f, withAlpha(WHITE, 0.25f));
  if (!label.empty()) text(label, cx, cy - r * 0.62f, r * 1.25f, fg, Center, Color{0, 0, 0, 0});
  else {
    float ang = b == Btn::CU ? -PI / 2 : (b == Btn::CD ? PI / 2 : (b == Btn::CL ? PI : 0.f));
    tri(cx, cy, r * 0.6f, ang, fg);
  }
}

static const Color kGlow{255, 225, 70, 255}, kNone{0, 0, 0, 0}, kInk{20, 15, 40, 255}, kCap{70, 64, 110, 255};

void keyCap(float cx, float cy, float w, float h, const std::string& s, Color c, bool on, float glow, int arrow) {
  if (glow > 0) DrawRectangleRounded(Rectangle{cx - w / 2 - 7 * glow, cy - h / 2 - 7 * glow, w + 14 * glow, h + 14 * glow}, 0.35f, 6, kGlow);
  const float d = std::max(3.f, h * 0.14f), y = cy + (on ? d * 0.7f : 0.f);
  DrawRectangleRounded(Rectangle{cx - w / 2 - 3, cy - h / 2 - 3, w + 6, h + 6 + d}, 0.3f, 6, kInk);
  DrawRectangleRounded(Rectangle{cx - w / 2, cy - h / 2 + d, w, h}, 0.3f, 6, shade(c, 0.62f));                        // the side of the key
  const Color f = on ? WHITE : c, ink = on ? kInk : (c.r + c.g > 400 ? Color{60, 40, 0, 255} : WHITE);
  DrawRectangleRounded(Rectangle{cx - w / 2, y - h / 2, w, h}, 0.3f, 6, f);
  if (arrow >= 0) { const float a = arrow == 0 ? -90.f : arrow == 1 ? 90.f : arrow == 2 ? 180.f : 0.f; DrawPoly(Vector2{cx, y}, 3, h * 0.3f, a, ink); }
  else { const float fs = std::min(h * 0.72f, (w - 6) / std::max(1.f, textWidth(s, 1.f))); text(s, cx, y - fs * 0.5f, fs, ink, Center, kNone); }
}

float glyphWidth(const GlyphSet& g, Btn b, float r) {
  if (b == Btn::COUNT) return r * 2.3f;
  if (g.keys) return g.label[4 + (int)b].size() > 1 ? r * 2.4f : r * 1.7f;
  return b == Btn::START ? r * 3.f : b == Btn::L || b == Btn::R || b == Btn::Z ? r * 2.3f : r * 2.f;
}

void glyph(const GlyphSet& g, Btn b, float x, float y, float r, bool on, float glow) {
  if (g.keys) {
    if (b == Btn::COUNT) { for (int k = 0; k < 4; k++) keyCap(x + (k == 2 ? -1 : k == 3 ? 1 : 0) * r * 0.78f, y + (k == 0 ? -0.42f : 0.42f) * r, r * 0.66f, r * 0.64f, g.label[k], kCap, on, k ? 0 : glow * 0.4f, g.label[k].empty() ? k : -1); return; }
    const Color c = b == Btn::A ? Color{50, 110, 235, 255} : b == Btn::B ? Color{40, 170, 80, 255} : b == Btn::START ? Color{225, 55, 55, 255} : b == Btn::Z || b == Btn::L || b == Btn::R ? Color{110, 110, 128, 255} : Color{250, 205, 40, 255};
    keyCap(x, y - r * 0.08f, glyphWidth(g, b, r), r * 1.6f, g.label[4 + (int)b], c, on, glow); return;
  }
  if (glow > 0) DrawCircleV(Vector2{x, y}, r + 10 * glow, kGlow);
  if (b == Btn::COUNT) {
    DrawCircleV(Vector2{x, y}, r, kInk); DrawCircleV(Vector2{x, y}, r * 0.9f, Color{70, 70, 85, 255}); DrawCircleV(Vector2{x, y}, r * 0.5f, on ? WHITE : Color{205, 205, 220, 255});
    for (int k = 0; k < 4; k++) { const float a = k * 1.5708f; DrawPoly(Vector2{x + std::cos(a) * r * 0.72f, y + std::sin(a) * r * 0.72f}, 3, r * 0.18f, a * 57.2958f, kGlow); }
    return;
  }
  padIcon(b, x, y, r);
  if (on) DrawCircleV(Vector2{x, y}, r * 0.9f, Color{255, 255, 255, 190});
}

static GlyphSet gNow, gAlso; static bool gBoth = false;
void setGlyphs(const GlyphSet& a, const GlyphSet* b) { gNow = a; gBoth = b != nullptr; if (b) gAlso = *b; }
float buttonWidth(Btn b, float r) { return glyphWidth(gNow, b, r); }
float buttonSpan(Btn b, float r) { return buttonWidth(b, r) + (gBoth && (gNow.keys != gAlso.keys || (gNow.keys && gNow.label[4 + (int)b] != gAlso.label[4 + (int)b])) ? 2.6f * r : 0.f); }
void buttonIcon(Btn b, float cx, float cy, float r) {
  if (gBoth && (gNow.keys != gAlso.keys || (gNow.keys && gNow.label[4 + (int)b] != gAlso.label[4 + (int)b]))) { glyph(gNow, b, cx - 1.3f * r, cy, r); glyph(gAlso, b, cx + 1.3f * r, cy, r); }
  else glyph(gNow, b, cx, cy, r);
}

const char* icoLabel(Ico i) {
  switch (i) {
    case Ico::Hand: return "GRAB"; case Ico::Feed: return "FEED!"; case Ico::Drop: return "DROP"; case Ico::Throw: return "THROW";
    case Ico::Door: return "DOOR"; case Ico::Horn: return "HONK"; case Ico::Spray: return "SPRAY"; case Ico::Wrench: return "WHACK";
    case Ico::Crush: return "CRUNCH"; case Ico::Arm: return "LIFT"; case Ico::Slap: return "BOOP"; case Ico::Kick: return "KICK";
    case Ico::Pull: return "PULL"; case Ico::Dive: return "DIVE"; case Ico::Taunt: return "TAUNT"; case Ico::Seat: return "SEAT"; case Ico::Give: return "GIVE BACK"; case Ico::Uproot: return "HOLD!"; case Ico::Splash: return "SPLASH"; case Ico::Stroke: return "SWIM!";
    default: return "";
  }
}

void drawStar(float cx, float cy, float r, Color c, float rot) {
  Vector2 pts[10];
  for (int i = 0; i < 10; i++) { float a = rot + i * 3.14159f / 5.f - 1.5708f; float rr = (i % 2) ? r * 0.45f : r; pts[i] = Vector2{cx + std::cos(a) * rr, cy + std::sin(a) * rr}; }
  for (int i = 0; i < 10; i++) DrawTriangle(Vector2{cx, cy}, pts[(i + 1) % 10], pts[i], c);
}

void pictogram(Ico i, float cx, float cy, float r, Color c) {
  Color dk{20, 15, 40, 255};
  switch (i) {
    case Ico::Hand: case Ico::Pull:
      DrawRectangleRounded(Rectangle{cx - r * 0.55f, cy - r * 0.1f, r * 1.1f, r * 0.9f}, 0.4f, 6, c);
      for (int k = 0; k < 4; k++) DrawRectangleRounded(Rectangle{cx - r * 0.55f + k * r * 0.3f, cy - r * 0.85f + (k == 1 || k == 2 ? -r * 0.1f : 0), r * 0.25f, r * 0.9f}, 0.8f, 4, c);
      break;
    case Ico::Feed:
      DrawRectangleRounded(Rectangle{cx - r * 0.8f, cy - r * 0.2f, r * 1.6f, r * 0.9f}, 0.3f, 6, c);
      for (int k = 0; k < 4; k++) DrawTriangle(Vector2{cx - r * 0.6f + k * r * 0.4f, cy - r * 0.2f}, Vector2{cx - r * 0.4f + k * r * 0.4f, cy - r * 0.2f}, Vector2{cx - r * 0.5f + k * r * 0.4f, cy + r * 0.2f}, dk);
      tri(cx, cy - r * 0.8f, r * 0.45f, 1.5708f, c);
      break;
    case Ico::Drop: tri(cx, cy + r * 0.4f, r * 0.8f, 1.5708f, c); DrawRectangle((int)(cx - r * 0.2f), (int)(cy - r * 0.8f), (int)(r * 0.4f), (int)(r * 0.9f), c); break;
    case Ico::Throw: tri(cx + r * 0.5f, cy - r * 0.3f, r * 0.7f, -0.3f, c); DrawCircleLines((int)(cx - r * 0.1f), (int)(cy + r * 0.5f), r * 0.8f, c); break;
    case Ico::Door: DrawRectangleRounded(Rectangle{cx - r * 0.5f, cy - r * 0.8f, r, r * 1.6f}, 0.2f, 6, c); DrawCircle((int)(cx + r * 0.25f), (int)cy, r * 0.12f, dk); break;
    case Ico::Horn: DrawTriangle(Vector2{cx - r * 0.8f, cy - r * 0.2f}, Vector2{cx - r * 0.8f, cy + r * 0.2f}, Vector2{cx + r * 0.6f, cy + r * 0.8f}, c); DrawTriangle(Vector2{cx - r * 0.8f, cy - r * 0.2f}, Vector2{cx + r * 0.6f, cy + r * 0.8f}, Vector2{cx + r * 0.6f, cy - r * 0.8f}, c); break;
    case Ico::Spray: DrawRectangleRounded(Rectangle{cx - r * 0.5f, cy - r * 0.2f, r * 0.6f, r * 1.0f}, 0.3f, 6, c); for (int k = 0; k < 3; k++) DrawCircle((int)(cx + r * 0.5f + k * r * 0.2f), (int)(cy - r * 0.4f + k * r * 0.3f), r * 0.15f, c); break;
    case Ico::Wrench: DrawRectangleRounded(Rectangle{cx - r * 0.15f, cy - r * 0.5f, r * 0.3f, r * 1.3f}, 0.5f, 6, c); DrawCircle((int)cx, (int)(cy - r * 0.6f), r * 0.42f, c); DrawCircle((int)cx, (int)(cy - r * 0.75f), r * 0.2f, dk); break;
    case Ico::Crush: DrawRectangle((int)(cx - r * 0.8f), (int)(cy - r * 0.8f), (int)(r * 1.6f), (int)(r * 0.4f), c); DrawRectangle((int)(cx - r * 0.8f), (int)(cy + r * 0.4f), (int)(r * 1.6f), (int)(r * 0.4f), c); tri(cx, cy, r * 0.5f, 1.5708f, c); break;
    case Ico::Arm: DrawRectangle((int)(cx - r * 0.1f), (int)(cy - r * 0.8f), (int)(r * 0.2f), (int)(r * 1.5f), c); DrawRectangle((int)(cx - r * 0.7f), (int)(cy + r * 0.5f), (int)(r * 1.4f), (int)(r * 0.3f), c); break;
    case Ico::Slap: case Ico::Kick: drawStar(cx, cy, r * 0.9f, c, 0.3f); break;
    case Ico::Dive: tri(cx, cy, r * 0.9f, 0.f, c); DrawRectangle((int)(cx - r * 0.9f), (int)(cy - r * 0.1f), (int)(r * 0.8f), (int)(r * 0.2f), c); break;
    case Ico::Stroke: for (int k = 0; k < 2; k++) for (int j = 0; j < 4; j++) DrawLineEx(Vector2{cx + (j - 2) * r * 0.45f, cy + r * (0.15f + 0.45f * k) + (j % 2 ? -r * 0.16f : r * 0.16f)}, Vector2{cx + (j - 1) * r * 0.45f, cy + r * (0.15f + 0.45f * k) + (j % 2 ? r * 0.16f : -r * 0.16f)}, r * 0.2f, c); DrawCircle((int)(cx + r * 0.35f), (int)(cy - r * 0.45f), r * 0.3f, c); break;
    case Ico::Splash: for (int k = 0; k < 3; k++) { const float a = -2.3f + k * 0.72f; const float px = cx + std::cos(a) * r * 0.55f, py = cy + r * 0.3f + std::sin(a) * r * 0.75f; DrawCircle((int)px, (int)py, r * 0.24f, c); tri(px, py - r * 0.26f, r * 0.26f, -1.5708f, c); } DrawRectangleRounded(Rectangle{cx - r * 0.8f, cy + r * 0.45f, r * 1.6f, r * 0.25f}, 1.f, 4, c); break;
    case Ico::Taunt: DrawCircle((int)cx, (int)cy, r * 0.7f, c); DrawCircle((int)(cx - r * 0.25f), (int)(cy - r * 0.15f), r * 0.14f, dk); DrawCircle((int)(cx + r * 0.25f), (int)(cy - r * 0.15f), r * 0.14f, dk); DrawCircleSectorLines(Vector2{cx, cy + r * 0.1f}, r * 0.4f, 20.f, 160.f, 8, dk); break;
    case Ico::Seat: DrawRectangleRounded(Rectangle{cx - r * 0.6f, cy - r * 0.1f, r * 1.2f, r * 0.7f}, 0.3f, 6, c); DrawRectangleRounded(Rectangle{cx - r * 0.6f, cy - r * 0.8f, r * 0.3f, r * 1.0f}, 0.3f, 6, c); break;
    case Ico::Uproot: {   // a tree going up
      DrawRectangle((int)(cx - r * 0.62f), (int)(cy + r * 0.1f), (int)(r * 0.24f), (int)(r * 0.5f), c); DrawCircle((int)(cx - r * 0.5f), (int)(cy - r * 0.35f), r * 0.55f, c);
      DrawRectangle((int)(cx - r * 1.f), (int)(cy + r * 0.75f), (int)(r * 2.f), (int)(r * 0.16f), c);
      tri(cx + r * 0.55f, cy - r * 0.4f, r * 0.5f, -1.5708f, c); DrawRectangle((int)(cx + r * 0.43f), (int)(cy - r * 0.2f), (int)(r * 0.24f), (int)(r * 0.8f), c);
      break; }
    case Ico::Give: {   // a heart held out
      Color pk{255, 90, 150, 255};
      DrawCircle((int)(cx - r * 0.3f), (int)(cy - r * 0.35f), r * 0.42f, pk); DrawCircle((int)(cx + r * 0.3f), (int)(cy - r * 0.35f), r * 0.42f, pk);
      DrawTriangle(Vector2{cx - r * 0.7f, cy - r * 0.15f}, Vector2{cx, cy + r * 0.75f}, Vector2{cx + r * 0.7f, cy - r * 0.15f}, pk);
      DrawRectangleRounded(Rectangle{cx - r * 0.8f, cy + r * 0.55f, r * 1.6f, r * 0.3f}, 0.8f, 4, c);
      break; }
    default: break;
  }
}

void orderIcon(int id, float cx, float cy, float r) {
  Color dk{20, 15, 40, 255};
  switch (id) {
    case 1: DrawCircle((int)cx, (int)cy, r * 0.5f, Color{255, 110, 160, 255}); tri(cx + r * 0.7f, cy, r * 0.5f, 0.f, Color{255, 110, 160, 255}); break;   // follow me
    case 2: DrawRectangleRounded(Rectangle{cx - r * 0.5f, cy - r * 0.6f, r, r * 1.3f}, 0.25f, 6, Color{60, 190, 90, 255}); DrawRectangle((int)(cx - r * 0.6f), (int)(cy - r * 0.8f), (int)(r * 1.2f), (int)(r * 0.25f), Color{40, 130, 60, 255}); break;  // collect: bin
    case 3: DrawCircleLines((int)cx, (int)cy, r * 0.7f, dk); DrawCircle((int)cx, (int)cy, r * 0.7f, Color{240, 240, 245, 255}); DrawCircleLines((int)cx, (int)cy, r * 0.7f, dk); DrawCircle((int)cx, (int)cy, r * 0.15f, dk); DrawLineEx(Vector2{cx - r * 0.7f, cy}, Vector2{cx + r * 0.7f, cy}, 3, dk); DrawLineEx(Vector2{cx, cy}, Vector2{cx, cy + r * 0.7f}, 3, dk); break;   // drive: wheel
    case 4: pictogram(Ico::Hand, cx, cy, r * 0.8f, Color{255, 220, 120, 255}); break;
    case 5: DrawTriangle(Vector2{cx - r * 0.5f, cy + r * 0.2f}, Vector2{cx + r * 0.5f, cy + r * 0.2f}, Vector2{cx, cy - r * 0.9f}, Color{225, 40, 50, 255}); DrawCircle((int)cx, (int)(cy + r * 0.45f), r * 0.4f, Color{250, 235, 220, 255}); break;
    case 6: text("Z", cx, cy - r * 0.8f, r * 1.4f, Color{200, 220, 255, 255}, Center, dk, 2.f); break;
    case 7: pictogram(Ico::Hand, cx, cy, r * 0.8f, Color{255, 255, 255, 255}); break;
    case 8: DrawTriangle(Vector2{cx, cy}, Vector2{cx - r * 0.9f, cy - r * 0.6f}, Vector2{cx - r * 0.5f, cy + r * 0.5f}, Color{255, 140, 220, 255}); DrawTriangle(Vector2{cx, cy}, Vector2{cx + r * 0.9f, cy - r * 0.6f}, Vector2{cx + r * 0.5f, cy + r * 0.5f}, Color{140, 220, 255, 255}); break;
    case 9: text("!", cx, cy - r * 0.9f, r * 1.8f, Color{255, 90, 90, 255}, Center, dk, 3.f); break;
    default: break;
  }
}

void speechBubble(const std::string& s, float x, float y, float size, bool gary, Color tint, int icon) {
  float w = textWidth(s, size) + size * 1.2f + (icon ? size * 1.4f : 0.f);
  float h = size * 1.6f;
  Rectangle r{x - w * 0.5f, y - h, w, h};
  Color fill = gary ? Color{40, 55, 85, 255} : Color{255, 255, 255, 255};
  Color border = gary ? Color{90, 255, 200, 255} : Color{20, 15, 40, 255};
  panel(r, fill, 0.5f, border, gary ? 4.f : 3.f);
  DrawTriangle(Vector2{x - size * 0.4f, y - 2}, Vector2{x + size * 0.4f, y - 2}, Vector2{x, y + size * 0.6f}, border);
  DrawTriangle(Vector2{x - size * 0.3f, y - 5}, Vector2{x + size * 0.3f, y - 5}, Vector2{x, y + size * 0.35f}, fill);
  float tx = x - w * 0.5f + size * 0.6f;
  if (icon) { orderIcon(icon, tx + size * 0.6f, y - h * 0.5f, size * 0.7f); tx += size * 1.4f; }
  Color tc = gary ? Color{140, 255, 220, 255} : Color{30, 25, 60, 255};
  text(s, tx, y - h + size * 0.28f, size, tc, Left, Color{0, 0, 0, 0});
  (void)tint;
}

}  // namespace cc::ui
