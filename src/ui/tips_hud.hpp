#pragma once
// CLEAR: tips, markers, the cause of truck damage and the WHY of an explosion (see tips_hud.cpp, sim/tips.hpp).
#include "ui/hud.hpp"

namespace cc::ui {
void drawClearView(Scene& scene, const Game& game, Rectangle vp, int player, const Camera3D& cam, float time, const HudLayout& layout);   // after drawView
void drawClearShared(const Game& game, Rectangle full, const HudLayout& layout, float time);                                                // after drawShared and drawBanner
void drawWhy(const Game& game, Rectangle area, float u, float time, float appear);   // the two biggest causes with a picture and a tip each (results screen too)
void causePicture(Cause c, float cx, float cy, float r, float time);
void tipPicture(TipKind k, float cx, float cy, float r, float time);
}  // namespace cc::ui
