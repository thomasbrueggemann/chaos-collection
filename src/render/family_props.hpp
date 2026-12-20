#pragma once
// The family that goes on living in the floor plan of a lifted house (logic: sim/uproot.cpp, UpTent).
#include "render/models.hpp"

namespace cc {
// everything that stays in the floor plan: rug, wallpaper left on the wall stubs, the lonely door frame with its bell, and the household scene
// (`nearest`: where the nearest human is, for the little people to look at). Frame: foot of the lot centre, facing the street.
void drawFamily(DrawCtx& c, const Game& g, const UpTent& t, const Lot& l, const Mood& m);
// one scene on its own (developer scene): at, yaw, half width/depth of the plan, look = what the people look at, closeness 0..1
void drawFamilyScene(DrawCtx& c, int scene, V3 at, float yaw, float hw, float hd, float t, float closeness, V3 look, bool rain, float bell, Color wall, int seed);
}  // namespace cc
