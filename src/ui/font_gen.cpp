// CHAOS COLLECTION's own lettering. Nothing is loaded from disk: every glyph is a handful of centre-line strokes
// (lines and ellipse arcs) that are rasterised here at start-up into a distance-field-antialiased atlas, with a
// forward slant and a tiny deterministic wobble per letter so the text looks hand-inked. All caps; lowercase letters
// map to slightly smaller capitals.  Licence: original work for this project (no third-party font data involved).
#include "ui/draw.hpp"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace cc::ui {
namespace {

struct P2 { float x, y; };
using Stroke = std::vector<P2>;
struct GlyphDef { float w; std::vector<Stroke> strokes; };

Stroke arc(float cx, float cy, float rx, float ry, float a0, float a1, int n = 18) {
  Stroke s;
  for (int i = 0; i <= n; i++) { float a = (a0 + (a1 - a0) * i / n) * 0.0174533f; s.push_back({cx + rx * std::cos(a), cy + ry * std::sin(a)}); }
  return s;
}
Stroke join(Stroke a, const Stroke& b) { a.insert(a.end(), b.begin(), b.end()); return a; }
Stroke dot(float x, float y) { return {{x, y}, {x + 0.001f, y}}; }

const std::map<char, GlyphDef>& defs() {
  static std::map<char, GlyphDef> d;
  if (!d.empty()) return d;
  auto G = [&](char c, float w, std::vector<Stroke> s) { d[c] = GlyphDef{w, std::move(s)}; };
  G('A', 0.56f, {{{0, 0}, {0.28f, 1}, {0.56f, 0}}, {{0.1f, 0.35f}, {0.46f, 0.35f}}});
  G('B', 0.56f, {join({{0, 0}, {0, 1}, {0.3f, 1}}, join(arc(0.3f, 0.75f, 0.24f, 0.25f, 90, -90), {{0, 0.5f}})), join({{0.3f, 0.5f}}, join(arc(0.32f, 0.25f, 0.24f, 0.25f, 90, -90), {{0, 0}}))});
  G('C', 0.58f, {arc(0.3f, 0.5f, 0.3f, 0.5f, 42, 318, 26)});
  G('D', 0.58f, {join({{0, 0}, {0, 1}, {0.2f, 1}}, join(arc(0.2f, 0.5f, 0.36f, 0.5f, 90, -90, 20), {{0, 0}}))});
  G('E', 0.5f, {{{0.5f, 1}, {0, 1}, {0, 0}, {0.5f, 0}}, {{0, 0.5f}, {0.4f, 0.5f}}});
  G('F', 0.48f, {{{0.5f, 1}, {0, 1}, {0, 0}}, {{0, 0.5f}, {0.4f, 0.5f}}});
  G('G', 0.6f, {join(arc(0.3f, 0.5f, 0.3f, 0.5f, 42, 360, 28), {{0.32f, 0.5f}})});
  G('H', 0.54f, {{{0, 0}, {0, 1}}, {{0.54f, 0}, {0.54f, 1}}, {{0, 0.5f}, {0.54f, 0.5f}}});
  G('I', 0.0f, {{{0, 0}, {0, 1}}});
  G('J', 0.48f, {join({{0.46f, 1}}, join({{0.46f, 0.3f}}, arc(0.23f, 0.3f, 0.23f, 0.3f, 0, -180, 14)))});
  G('K', 0.52f, {{{0, 0}, {0, 1}}, {{0.5f, 1}, {0, 0.4f}}, {{0.15f, 0.55f}, {0.52f, 0}}});
  G('L', 0.46f, {{{0, 1}, {0, 0}, {0.46f, 0}}});
  G('M', 0.66f, {{{0, 0}, {0, 1}, {0.33f, 0.35f}, {0.66f, 1}, {0.66f, 0}}});
  G('N', 0.54f, {{{0, 0}, {0, 1}, {0.54f, 0}, {0.54f, 1}}});
  G('O', 0.6f, {arc(0.3f, 0.5f, 0.3f, 0.5f, 0, 360, 32)});
  G('P', 0.54f, {join({{0, 0}, {0, 1}, {0.28f, 1}}, join(arc(0.28f, 0.74f, 0.26f, 0.26f, 90, -90, 14), {{0, 0.48f}}))});
  G('Q', 0.6f, {arc(0.3f, 0.5f, 0.3f, 0.5f, 0, 360, 32), {{0.36f, 0.25f}, {0.62f, -0.1f}}});
  G('R', 0.56f, {join({{0, 0}, {0, 1}, {0.28f, 1}}, join(arc(0.28f, 0.74f, 0.26f, 0.26f, 90, -90, 14), {{0, 0.48f}})), {{0.22f, 0.48f}, {0.56f, 0}}});
  G('S', 0.54f, {join(arc(0.27f, 0.75f, 0.26f, 0.25f, 25, 270, 16), arc(0.27f, 0.25f, 0.27f, 0.25f, 90, -155, 16))});
  G('T', 0.56f, {{{0, 1}, {0.56f, 1}}, {{0.28f, 1}, {0.28f, 0}}});
  G('U', 0.54f, {join({{0, 1}}, join(arc(0.27f, 0.28f, 0.27f, 0.28f, 180, 360, 14), {{0.54f, 1}}))});
  G('V', 0.58f, {{{0, 1}, {0.29f, 0}, {0.58f, 1}}});
  G('W', 0.78f, {{{0, 1}, {0.17f, 0}, {0.39f, 0.7f}, {0.61f, 0}, {0.78f, 1}}});
  G('X', 0.54f, {{{0, 0}, {0.54f, 1}}, {{0, 1}, {0.54f, 0}}});
  G('Y', 0.56f, {{{0, 1}, {0.28f, 0.5f}, {0.56f, 1}}, {{0.28f, 0.5f}, {0.28f, 0}}});
  G('Z', 0.52f, {{{0, 1}, {0.52f, 1}, {0, 0}, {0.52f, 0}}});
  G('0', 0.5f, {arc(0.25f, 0.5f, 0.25f, 0.5f, 0, 360, 28)});
  G('1', 0.3f, {{{0, 0.8f}, {0.22f, 1}, {0.22f, 0}}});
  G('2', 0.54f, {join(arc(0.27f, 0.72f, 0.27f, 0.28f, 160, -40, 16), {{0, 0}, {0.54f, 0}})});
  G('3', 0.52f, {arc(0.26f, 0.75f, 0.25f, 0.25f, 150, -90, 14), arc(0.26f, 0.27f, 0.27f, 0.27f, 90, -150, 14)});
  G('4', 0.55f, {{{0.4f, 0}, {0.4f, 1}, {0, 0.3f}, {0.55f, 0.3f}}});
  G('5', 0.52f, {join({{0.5f, 1}, {0.05f, 1}, {0.02f, 0.56f}}, arc(0.26f, 0.3f, 0.27f, 0.3f, 125, -145, 18))});
  G('6', 0.52f, {arc(0.26f, 0.3f, 0.26f, 0.3f, 0, 360, 22), {{0, 0.3f}, {0.02f, 0.65f}, {0.18f, 0.9f}, {0.42f, 1}}});
  G('7', 0.52f, {{{0, 1}, {0.52f, 1}, {0.18f, 0}}});
  G('8', 0.52f, {arc(0.26f, 0.76f, 0.22f, 0.24f, 0, 360, 20), arc(0.26f, 0.27f, 0.26f, 0.27f, 0, 360, 22)});
  G('9', 0.52f, {arc(0.26f, 0.7f, 0.26f, 0.3f, 0, 360, 22), {{0.52f, 0.7f}, {0.5f, 0.35f}, {0.34f, 0.1f}, {0.1f, 0}}});
  G('.', 0.0f, {dot(0, 0.02f)});
  G(',', 0.0f, {{{0.02f, 0.1f}, {-0.06f, -0.18f}}});
  G('!', 0.0f, {{{0, 1}, {0, 0.34f}}, dot(0, 0.02f)});
  G('?', 0.5f, {join(arc(0.25f, 0.72f, 0.25f, 0.27f, 165, -80, 16), {{0.25f, 0.4f}, {0.25f, 0.3f}}), dot(0.25f, 0.02f)});
  G('\'', 0.0f, {{{0.03f, 1}, {-0.03f, 0.7f}}});
  G('"', 0.2f, {{{0.03f, 1}, {-0.03f, 0.7f}}, {{0.23f, 1}, {0.17f, 0.7f}}});
  G(':', 0.0f, {dot(0, 0.04f), dot(0, 0.6f)});
  G(';', 0.0f, {{{0.02f, 0.1f}, {-0.06f, -0.18f}}, dot(0, 0.6f)});
  G('-', 0.36f, {{{0, 0.45f}, {0.36f, 0.45f}}});
  G('_', 0.5f, {{{0, -0.06f}, {0.5f, -0.06f}}});
  G('+', 0.5f, {{{0, 0.5f}, {0.5f, 0.5f}}, {{0.25f, 0.25f}, {0.25f, 0.75f}}});
  G('=', 0.46f, {{{0, 0.34f}, {0.46f, 0.34f}}, {{0, 0.66f}, {0.46f, 0.66f}}});
  G('/', 0.4f, {{{0, 0}, {0.4f, 1}}});
  G('\\', 0.4f, {{{0, 1}, {0.4f, 0}}});
  G('%', 0.62f, {arc(0.12f, 0.8f, 0.12f, 0.15f, 0, 360, 12), arc(0.5f, 0.2f, 0.12f, 0.15f, 0, 360, 12), {{0, 0}, {0.62f, 1}}});
  G('(', 0.2f, {arc(0.4f, 0.5f, 0.32f, 0.66f, 125, 235, 12)});
  G(')', 0.2f, {arc(-0.2f, 0.5f, 0.32f, 0.66f, -55, 55, 12)});
  G('[', 0.2f, {{{0.2f, 1.05f}, {0, 1.05f}, {0, -0.05f}, {0.2f, -0.05f}}});
  G(']', 0.2f, {{{0, 1.05f}, {0.2f, 1.05f}, {0.2f, -0.05f}, {0, -0.05f}}});
  G('<', 0.4f, {{{0.4f, 0.85f}, {0, 0.5f}, {0.4f, 0.15f}}});
  G('>', 0.4f, {{{0, 0.85f}, {0.4f, 0.5f}, {0, 0.15f}}});
  G('&', 0.58f, {{{0.56f, 0}, {0.1f, 0.58f}, {0.06f, 0.8f}, {0.2f, 1}, {0.36f, 0.8f}, {0.0f, 0.22f}, {0.15f, 0}, {0.36f, 0.04f}, {0.56f, 0.42f}}});
  G('*', 0.36f, {{{0.18f, 1}, {0.18f, 0.58f}}, {{0, 0.9f}, {0.36f, 0.68f}}, {{0.36f, 0.9f}, {0, 0.68f}}});
  G('#', 0.56f, {{{0.15f, 0}, {0.22f, 1}}, {{0.4f, 0}, {0.47f, 1}}, {{0.02f, 0.35f}, {0.55f, 0.35f}}, {{0, 0.7f}, {0.53f, 0.7f}}});
  G('@', 0.7f, {arc(0.35f, 0.5f, 0.35f, 0.5f, 20, 340, 28), arc(0.35f, 0.5f, 0.12f, 0.17f, 0, 360, 12)});
  G('$', 0.54f, {join(arc(0.27f, 0.75f, 0.26f, 0.22f, 25, 270, 16), arc(0.27f, 0.28f, 0.27f, 0.22f, 90, -155, 16)), {{0.27f, 1.1f}, {0.27f, -0.1f}}});
  G('~', 0.5f, {join(arc(0.13f, 0.52f, 0.13f, 0.14f, 180, 0, 8), arc(0.38f, 0.52f, 0.13f, 0.14f, 180, 360, 8))});
  G('^', 0.4f, {{{0, 0.6f}, {0.2f, 1}, {0.4f, 0.6f}}});
  G('|', 0.0f, {{{0, 1.05f}, {0, -0.1f}}});
  G('{', 0.2f, {arc(0.4f, 0.5f, 0.32f, 0.66f, 125, 235, 12)});
  G('}', 0.2f, {arc(-0.2f, 0.5f, 0.32f, 0.66f, -55, 55, 12)});
  G('`', 0.0f, {{{-0.03f, 1}, {0.03f, 0.74f}}});
  G('\x7f', 0.4f, {{{0, 0}, {0.4f, 0}, {0.4f, 1}, {0, 1}, {0, 0}}});   // .notdef
  return d;
}

float segDist(float px, float py, P2 a, P2 b) {
  float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
  float t = l2 > 1e-9f ? ((px - a.x) * dx + (py - a.y) * dy) / l2 : 0.f;
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  float qx = a.x + dx * t - px, qy = a.y + dy * t - py;
  return std::sqrt(qx * qx + qy * qy);
}

}  // namespace

Font makeComicFont() {
  const int base = 96;
  const float cap = 64.f;          // cap height in pixels at the base size
  const float baseline = 78.f;     // distance from the top of the line to the baseline
  const float th = 0.175f * cap;   // stroke thickness
  const float skew = 0.10f;
  const int pad = 4;
  // codepoints: ASCII 32..126 (lowercase shares the capital strokes, scaled)
  std::vector<int> cps;
  for (int c = 32; c < 127; c++) cps.push_back(c);
  int n = (int)cps.size();
  struct Raster { int w, h, ox, oy, adv; std::vector<unsigned char> a; };
  std::vector<Raster> rs(n);
  for (int gi = 0; gi < n; gi++) {
    int c = cps[gi];
    bool lower = c >= 'a' && c <= 'z';
    char key = lower ? (char)(c - 32) : (char)c;
    float sc = lower ? 0.86f : 1.f;
    Raster& r = rs[gi];
    if (c == ' ') { r.w = r.h = 1; r.a.assign(1, 0); r.adv = (int)(0.36f * cap); r.ox = 0; r.oy = 0; continue; }
    auto it = defs().find(key);
    if (it == defs().end()) it = defs().find('\x7f');
    const GlyphDef& gd = it->second;
    // per-glyph wobble: tiny rotation and vertical offset, deterministic from the codepoint
    float h1 = std::fmod(std::sin(c * 12.9898f) * 43758.5453f, 1.f), h2 = std::fmod(std::sin(c * 78.233f) * 12345.679f, 1.f);
    float rot = h1 * 0.05f, dy = h2 * 1.6f;
    float cs = std::cos(rot), sn = std::sin(rot);
    // transform the strokes to pixel space (y down, origin at the pen position on the baseline)
    std::vector<std::vector<P2>> st;
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (const Stroke& s : gd.strokes) {
      std::vector<P2> o;
      for (P2 p : s) {
        float x = (p.x - gd.w * 0.5f) * cap * sc, y = (p.y - 0.5f) * cap * sc;   // centre on the glyph
        float rx = x * cs - y * sn, ry = x * sn + y * cs;
        rx += (-ry) * skew;                                                      // forward slant (up = right)
        P2 q{rx + gd.w * 0.5f * cap * sc, baseline - (ry + 0.5f * cap * sc) + dy};
        o.push_back(q);
        minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y);
      }
      st.push_back(std::move(o));
    }
    float lo = std::floor(minx - th * 0.5f - 2), hi = std::ceil(maxx + th * 0.5f + 2);
    float top = std::floor(miny - th * 0.5f - 2), bot = std::ceil(maxy + th * 0.5f + 2);
    r.w = (int)(hi - lo); r.h = (int)(bot - top); r.ox = (int)lo; r.oy = (int)top;
    r.adv = (int)std::ceil(maxx + th * 0.5f + 0.1f * cap) - 0;
    if (r.ox > 0) r.adv -= 0;
    // the advance runs from the pen origin (0) to just past the right edge, plus a small gap
    r.adv = std::max((int)(maxx + th * 0.5f + 0.2f * cap), 2);
    // pen origin is at x=0 for the glyph box, so shift so that the left edge sits at its own offset
    r.a.assign((size_t)r.w * r.h, 0);
    for (int y = 0; y < r.h; y++)
      for (int x = 0; x < r.w; x++) {
        float px = lo + x + 0.5f, py = top + y + 0.5f, best = 1e9f;
        for (const auto& o : st)
          for (size_t i = 0; i + 1 < o.size(); i++) best = std::min(best, segDist(px, py, o[i], o[i + 1]));
        float a = 0.5f - (best - th * 0.5f);
        a = a < 0 ? 0 : (a > 1 ? 1 : a);
        r.a[(size_t)y * r.w + x] = (unsigned char)(a * 255.f + 0.5f);
      }
  }
  // pack into an atlas
  int aw = 1024, x = pad, y = pad, rowh = 0;
  std::vector<std::pair<int, int>> pos(n);
  for (int i = 0; i < n; i++) {
    if (x + rs[i].w + pad > aw) { x = pad; y += rowh + pad * 2; rowh = 0; }
    pos[i] = {x, y};
    x += rs[i].w + pad * 2; rowh = std::max(rowh, rs[i].h);
  }
  int ah = 1; while (ah < y + rowh + pad) ah <<= 1;
  Image img = GenImageColor(aw, ah, Color{255, 255, 255, 0});
  Color* px = (Color*)img.data;
  for (int i = 0; i < n; i++)
    for (int yy = 0; yy < rs[i].h; yy++)
      for (int xx = 0; xx < rs[i].w; xx++)
        px[(size_t)(pos[i].second + yy) * aw + pos[i].first + xx] = Color{255, 255, 255, rs[i].a[(size_t)yy * rs[i].w + xx]};
  Font f{};
  f.baseSize = base; f.glyphCount = n; f.glyphPadding = pad;
  f.texture = LoadTextureFromImage(img);
  UnloadImage(img);
  f.recs = (Rectangle*)RL_MALLOC(sizeof(Rectangle) * n);
  f.glyphs = (GlyphInfo*)RL_MALLOC(sizeof(GlyphInfo) * n);
  for (int i = 0; i < n; i++) {
    f.recs[i] = Rectangle{(float)pos[i].first, (float)pos[i].second, (float)rs[i].w, (float)rs[i].h};
    f.glyphs[i].value = cps[i];
    f.glyphs[i].offsetX = rs[i].ox;
    f.glyphs[i].offsetY = rs[i].oy;
    f.glyphs[i].advanceX = rs[i].adv;
    f.glyphs[i].image = Image{};
  }
  return f;
}

}  // namespace cc::ui
