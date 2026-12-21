#pragma once
// Farm place: simulation state. Owned by the farm level (src/sim/places/farm.cpp); the rest of the game only sees PlaceSim::farm.
#include "core/util.hpp"
#include <vector>

namespace cc {

struct FarmSim {
  float t = 0;   // seconds since the shift started (example field: add what the place needs)
};

}  // namespace cc
