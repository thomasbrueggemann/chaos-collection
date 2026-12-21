#pragma once
// City place: simulation state. Owned by the city level (src/sim/places/city.cpp); the rest of the game only sees PlaceSim::city.
#include "core/util.hpp"
#include <vector>

namespace cc {

struct CitySim {
  float t = 0;   // seconds since the shift started (example field: add what the place needs)
};

}  // namespace cc
