#pragma once
// Snow place: simulation state. Owned by the snow level (src/sim/places/snow.cpp); the rest of the game only sees PlaceSim::snow.
#include "core/util.hpp"
#include <vector>

namespace cc {

struct SnowSim {
  float t = 0;   // seconds since the shift started (example field: add what the place needs)
};

}  // namespace cc
