#pragma once
// State of CHICKEN CHASE: the chickens on the lawn, and those that already sit on somebody's head.
#include "core/util.hpp"
namespace cc {
constexpr int MINI_HENS = 12;        // the last one is the golden one
struct MiniHen {
  V3 p{}, pp{}, v{};                 // p.y > 0: still hanging on its parachute
  float yaw = 0, off = 0, think = 0, zig = 0, trip = 0, puff = 0, run = 0;   // off: until the next one comes; trip: lies on its beak; puff: out of breath 0..1; run: legs
  bool on = false, scared = false;
};
struct MiniChickenState {
  MiniHen hen[MINI_HENS];
  int n[4] = {0, 0, 0, 0};           // how many sit on that head ...
  uint32_t gold[4] = {0, 0, 0, 0};   // ... and which of them are golden (one bit each)
  float land[4] = {9, 9, 9, 9}; V3 from[4];   // the newest one: seconds since it was caught, and where
  bool rush = false; float golden = 0;        // rush: the stampede at the end; golden: until the next golden one
};
}  // namespace cc
