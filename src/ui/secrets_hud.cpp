#include "ui/secrets_hud.hpp"
#include "ui/draw.hpp"

namespace cc::ui {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color kInk{20, 15, 40, 255};

// a picture for every secret: a colour and one of the game's own icons
static Icon iconOf(int id) {
  static const Icon ic[SEC_COUNT] = {
    Icon::Star, Icon::Home, Icon::Wheel, Icon::Music, Icon::Fist, Icon::Sun, Icon::Flag, Icon::Zoom, Icon::Music, Icon::Duck, Icon::Trophy, Icon::Star,
    Icon::Home, Icon::Flame, Icon::Sun, Icon::Robot, Icon::Perk, Icon::Stripes, Icon::Perk, Icon::Skull, Icon::Flag, Icon::Flag, Icon::Trophy, Icon::Stripes,
    Icon::Gear, Icon::Truck, Icon::Quality, Icon::Phone, Icon::Sound, Icon::Home, Icon::Horn, Icon::Perk, Icon::Sun, Icon::Robot, Icon::Kid, Icon::Back, Icon::Trophy};
  return ic[std::clamp(id, 0, SEC_COUNT - 1)];
}
static Color colOf(int id) {
  const float h = std::fmod(id * 0.137f + 0.05f, 1.f);
  return ColorFromHSV(h * 360.f, 0.55f, 0.95f);
}

void drawSecretTile(int id, bool found, bool sel, Rectangle r, float time) {
  const Color bg = found ? C(60, 40, 110) : C(40, 30, 80), edge = sel ? C(255, 220, 50) : C(20, 15, 40);
  DrawRectangleRounded(Rectangle{r.x - 4, r.y - 4, r.width + 8, r.height + 8}, 0.22f, 8, edge);
  DrawRectangleRounded(r, 0.2f, 8, bg);
  const float pad = r.height * 0.1f, s = r.height - pad * 2.f; const Rectangle ic{r.x + pad, r.y + pad, s, s};
  DrawRectangleRounded(ic, 0.3f, 8, found ? colOf(id) : C(70, 60, 110));
  const float cx = ic.x + s / 2, cy = ic.y + s / 2;
  if (found) icon(iconOf(id), cx, cy, s * 0.36f, C(255, 255, 255), time + id);
  else text("?", cx, cy - s * 0.36f, s * 0.8f, C(210, 200, 240), Center, kInk, 3.f);
  const SecDef& d = secDef(id);
  const float tx = ic.x + s + pad * 1.5f, tw = r.x + r.width - tx - pad; const float fs = r.height * 0.27f;
  if (found) {
    std::string t = d.title; std::string a = t, b; size_t sp = std::string::npos; for (size_t i = 0; i < t.size(); i++) if (t[i] == ' ' && (sp == std::string::npos || std::abs((int)i - (int)t.size() / 2) < std::abs((int)sp - (int)t.size() / 2))) sp = i;
    if (textWidth(t, fs) > tw * 0.8f && sp != std::string::npos) { a = t.substr(0, sp); b = t.substr(sp + 1); }
    if (b.empty()) text(a, tx, r.y + r.height / 2 - fs * 0.5f, fs, WHITE, Left, kInk, 2.f);
    else { text(a, tx, r.y + r.height / 2 - fs * 1.05f, fs, WHITE, Left, kInk, 2.f); text(b, tx, r.y + r.height / 2 + fs * 0.0f, fs, WHITE, Left, kInk, 2.f); }
  } else {
    text("LOOK AT", tx, r.y + r.height / 2 - fs * 1.05f, fs * 0.8f, C(170, 160, 210), Left, kInk, 2.f);
    text(d.hint, tx, r.y + r.height / 2 - fs * 0.05f, fs, C(255, 220, 90), Left, kInk, 2.f);
  }
}

void drawSecretCard(const Game& g, Rectangle full, float time) {
  const SecCard& k = g.sec.card; if (k.t <= 0 || k.id < 0 || g.cfg.practice) return;
  const float u = full.height / 1080.f; const float life = k.fresh ? 5.f : 2.2f, age = life - k.t;
  const float slide = smooth(sat(age / 0.35f)) * smooth(sat(k.t / 0.4f));
  const float w = (k.fresh ? 900.f : 620.f) * u, h = (k.fresh ? 170.f : 96.f) * u;
  const float x = full.x + full.width / 2 - w / 2, y = full.y + full.height - (k.fresh ? 330.f : 280.f) * u + (1.f - slide) * 260.f * u;
  DrawRectangleRounded(Rectangle{x - 5 * u, y - 5 * u, w + 10 * u, h + 10 * u}, 0.2f, 8, k.fresh ? C(255, 210, 50) : kInk);
  DrawRectangleRounded(Rectangle{x, y, w, h}, 0.18f, 8, C(45, 30, 95));
  const float s = h - 24 * u; DrawRectangleRounded(Rectangle{x + 12 * u, y + 12 * u, s, s}, 0.3f, 8, colOf(k.id));
  icon(iconOf(k.id), x + 12 * u + s / 2, y + 12 * u + s / 2, s * 0.36f, WHITE, time * 2.f);
  const float tx = x + s + 36 * u; const SecDef& d = secDef(k.id);
  if (k.fresh) {
    char b[48]; std::snprintf(b, sizeof b, "NEW SECRET!  %d/%d", k.n, SEC_COUNT);
    text(b, tx, y + 14 * u, 48 * u, C(255, 220, 50), Left, kInk, 3 * u);
    text(d.title, tx, y + 68 * u, 42 * u, WHITE, Left, kInk, 3 * u);
    text(secJoke(k.id), tx, y + 124 * u, 26 * u, C(210, 200, 250), Left, kInk, 2 * u);
    for (int i = 0; i < 6; i++) { const float a = time * 3.f + i * 1.05f; DrawCircle((int)(x + w - 60 * u + std::cos(a) * 30 * u), (int)(y + h / 2 + std::sin(a) * 30 * u), 5 * u, C(255, 240, 120)); }
  } else {
    text("HELLO AGAIN!", tx, y + 10 * u, 32 * u, C(160, 230, 255), Left, kInk, 2 * u);
    text(d.title, tx, y + 46 * u, 36 * u, WHITE, Left, kInk, 3 * u);
  }
}

}  // namespace cc::ui
