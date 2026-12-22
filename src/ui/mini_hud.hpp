#pragma once
#include "render/scene.hpp"
#include "ui/draw.hpp"
namespace cc::ui {
void drawPops(Scene& sc, Rectangle vp, const Camera3D& cam, float S);                                                        // comic words
void drawMiniView(Scene& sc, const Game& g, Rectangle vp, int player, const Camera3D& cam, float time, bool shared);          // one half of the screen
void drawMiniShared(const Game& g, Rectangle full, float time, const GlyphSet own[2]);                                              // rules, countdown, scores, winner
}  // namespace cc::ui
