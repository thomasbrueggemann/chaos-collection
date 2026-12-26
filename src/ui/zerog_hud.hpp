#pragma once
// What the screen says in zero gravity: the big words, and in each half an arrow to the green button.
#include "render/scene.hpp"
#include "ui/hud.hpp"

namespace cc::ui {
void drawZeroGView(const Scene& scene, const Game& game, Rectangle vp, int player, const Camera3D& cam, float time, const HudLayout& L);
void drawZeroGShared(const Game& game, Rectangle full, float time, const HudLayout& L);
}  // namespace cc::ui
