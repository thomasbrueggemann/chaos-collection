#include "ui/zerog_hud.hpp"
#include "sim/game.hpp"
#include "ui/draw.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace cc::ui {
namespace {
const Color kInk{20, 15, 40, 255}, kYellow{255, 232, 90, 255}, kGreen{120, 255, 160, 255}, kPurple{215, 150, 255, 255};
}

void drawZeroGView(const Scene& scene, const Game& g, Rectangle vp, int player, const Camera3D& cam, float time, const HudLayout& L) {
  if (!g.zg.on || g.pl[player].seat != Seat::None) return;
  const float S = L.S, edge = 70.f * S;
  bool behind = false;
  const V2 s = scene.project(cam, g.zg.back, (int)vp.width, (int)vp.height, &behind);
  V2 at{s.x, s.y};
  const V2 mid{vp.width * 0.5f, vp.height * 0.5f};
  if (behind) at = V2{mid.x - (at.x - mid.x), vp.height};           // behind the lens: point down and to that side
  const bool off = behind || at.x < edge || at.x > vp.width - edge || at.y < edge || at.y > vp.height - edge;
  if (!off) return;                                                   // in sight: the button speaks for itself
  V2 d{at.x - mid.x, at.y - mid.y};
  const float len = std::max(1.f, std::sqrt(d.x * d.x + d.y * d.y));
  d = V2{d.x / len, d.y / len};
  const float k = std::min(std::fabs(d.x) > 0.001f ? (mid.x - edge) / std::fabs(d.x) : 1e9f, std::fabs(d.y) > 0.001f ? (mid.y - edge) / std::fabs(d.y) : 1e9f);
  const float bob = std::sin(time * 6.f) * 8.f * S;
  const Vector2 c{vp.x + mid.x + d.x * (k + bob), vp.y + mid.y + d.y * (k + bob)};
  auto arrow = [&](float r, Color col) {
    const Vector2 tip{c.x + d.x * r, c.y + d.y * r}, a{c.x - d.x * r * 0.6f - d.y * r * 0.8f, c.y - d.y * r * 0.6f + d.x * r * 0.8f}, b{c.x - d.x * r * 0.6f + d.y * r * 0.8f, c.y - d.y * r * 0.6f - d.x * r * 0.8f};
    DrawTriangle(tip, a, b, col); DrawTriangle(tip, b, a, col);      // either winding
  };
  arrow(44.f * S, kInk); arrow(34.f * S, kGreen);
  char dist[16]; std::snprintf(dist, sizeof dist, "%d m", (int)std::lround(distXZ(g.pl[player].pos, g.zg.back)));
  text(dist, c.x - d.x * 62.f * S, c.y - d.y * 62.f * S - 12.f * S, 26.f * S, WHITE, Center, kInk, 3.f * S);
}

void drawZeroGShared(const Game& g, Rectangle full, float time, const HudLayout& L) {
  if (!g.zg.on) return;
  const float S = L.S, cx = full.x + full.width * 0.5f;
  if (g.zg.t < 4.5f) {      // the big wobbly words
    const char* word = "ZERO GRAVITY!";
    const float size = 92.f * S, total = textWidth(word, size);
    float x = cx - total * 0.5f;
    for (int i = 0; word[i]; i++) {
      const std::string ch(1, word[i]);
      const float w = textWidth(ch, size);
      text(ch, x + w * 0.5f, full.y + full.height * 0.3f + std::sin(time * 5.f + i * 0.7f) * 20.f * S, size, i % 2 ? kPurple : kYellow, Center, kInk, 7.f * S);
      x += w;
    }
  }
  const float y = full.y + full.height * (g.zg.t < 4.5f ? 0.44f : 0.135f);
  text(g.zg.t <= zg_rules::LOCK ? "WHEEE!  HOLD THE SWIM BUTTON TO GO UP" : "SWIM UP TO THE GREEN BUTTON TO GET GRAVITY BACK", cx, y, 32.f * S, WHITE, Center, kInk, 4.f * S);
}

}  // namespace cc::ui
