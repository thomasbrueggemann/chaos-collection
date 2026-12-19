#pragma once
// "Lift anything" drawing: things being pulled, carried, thrown and eaten, the holes they leave, what the truck burps back out.
#include "render/models.hpp"

namespace cc {
void drawUprooted(DrawCtx& c, const Game& g, const Mood& m);
bool uprootLampPos(const Game& g, const UpThing& u, V3& out);          // where a lifted lamp shines
void stretchHopper(Gfx& g, const Xf& root, float gape);                // the truck's mouth opens absurdly wide (until g.pre.on = false)
Xf inverse(const Xf& a);
void drawShed(DrawCtx& c, const Prop& p);
bool drawStreetSign(DrawCtx& c, const Prop& p);      // false: an ordinary sign
}  // namespace cc
