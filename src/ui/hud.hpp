#pragma once
#include "app/config.hpp"
#include "render/scene.hpp"

namespace cc::ui {
// Draws world-anchored overlays (pops, bubbles, signs) and the HUD for one viewport.
struct HudLayout {
  float S = 1.f; int nViews = 1; bool vertical = false;
  Rectangle dash{}, gary{}, gauges{}, dial{};
};
HudLayout computeLayout(const Game& game, Rectangle full, int nViews, bool vertical);
// shared crew info (stability, score, route, gauges, GARY): once per frame, centred across the split
void drawShared(const Game& game, Rectangle full, const HudLayout& layout, float time);
void drawView(Scene& scene, const Game& game, Rectangle vp, int player, const Camera3D& cam, float time, const HudLayout& layout);
void drawBanner(const Game& game, Rectangle full, float time, bool solo);
void drawFace(float cx, float cy, float r, Color body, float stab, bool panic, float time, float eyeX, float eyeY);
}  // namespace cc::ui
