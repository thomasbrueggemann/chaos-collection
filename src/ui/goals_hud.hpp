#pragma once
// HUD for sim/goals.cpp: the gate's bin meter (next to the route bar), the job card and the golden-truck bar (top left),
// the chaos level pips and the twist badge (top right), the level and twist banners.
#include "ui/hud.hpp"

namespace cc::ui {
void drawGoalsHud(const Game& g, Rectangle full, const HudLayout& L, float time);
void drawGateFace(float cx, float cy, float r, float mood, float wow, float time);     // the little gate face (also used by the bin pill)
void drawJobIcon(int kind, float cx, float cy, float r);
void drawTwistIcon(int twist, float cx, float cy, float r, float time);
}  // namespace cc::ui
