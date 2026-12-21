#pragma once
// Beach place: simulation state. Owned by the beach level (src/sim/places/beach.cpp); the rest of the game only sees PlaceSim::beach.
#include "core/util.hpp"
#include <vector>

namespace cc {

struct BeachSim {
  float t = 0;   // seconds since the shift started (example field: add what the place needs)
};

}  // namespace cc
