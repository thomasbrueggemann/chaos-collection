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
enum class FoxPh : int { Away, Hunt, Run };      // Hunt: after the tallest tower; Run: off with it (or with nothing but a fright)
struct MiniFox { FoxPh ph = FoxPh::Away; V3 p{}, pp{}, v{}; float yaw = 0, t = 0, next = 7.5f, run = 0; int who = -1, from = -1; bool has = false, gold = false; };
struct MiniChickenState {
  MiniFox fox; int robbed = 0, saved = 0;
  MiniHen hen[MINI_HENS];
  int n[4] = {0, 0, 0, 0};           // how many sit on that head ...
  uint64_t gold[4] = {0, 0, 0, 0};   // ... and which of them are golden (one bit each)
  float land[4] = {9, 9, 9, 9}; V3 from[4];   // the newest one: seconds since it was caught, and where
  bool rush = false; float golden = 0;        // rush: the stampede at the end; golden: until the next golden one
};
}  // namespace cc
