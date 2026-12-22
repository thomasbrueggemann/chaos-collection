#pragma once
// Helping from the sofa: whoever holds the connected phone has four buttons that do something in the street. They cost energy, which
// fills up again by itself, so the phone is a helper now and then and never plays the whole game. Nothing here can harm the crew.
#include "core/util.hpp"

namespace cc {

struct Game;
enum class Gadget : int { Honk, Rain, Drop, Disco, COUNT };
constexpr int GADGET_COUNT = (int)Gadget::COUNT;
struct GadgetDef { const char* id; const char* say; int cost; };
const GadgetDef& gadgetDef(Gadget g);
constexpr float GADGET_MAX = 5.f, GADGET_FILL = 8.f;     // stars, seconds for one star

struct GadgetSim {
  float energy = 3.f, cd = 0;
  float rainT = 0, discoT = 0;                           // the cloud over the truck, the glitter ball
  int item = -1; float itemT = 0;                        // the crate on its parachute
  int used = 0, uses[GADGET_COUNT] = {0, 0, 0, 0};
};

bool gadgetUse(Game& g, Gadget k);                       // false: not now, or not enough stars
void gadgetsUpdate(Game& g, float dt);

}  // namespace cc
