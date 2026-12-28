#pragma once
// State of PUMP IT UP: how full every balloon is, and what is sitting on it.
#include "core/util.hpp"
namespace cc {
enum class PumpMood : int { Plain, Turbo, Hedgehog };      // Turbo: every push counts double; Hedgehog: hands off!
constexpr int PUMP_BALLOONS = 2;
struct MiniPumpState {
  float air[4] = {0, 0, 0, 0};       // 0..1, at 1 it goes BANG
  float kick[4] = {0, 0, 0, 0};      // the pump handle: 1 just pushed down
  float beat[4] = {0, 0, 0, 0};      // robots: until the next push
  int said[4] = {0, 0, 0, 0}; int bang = -1;
  int popped[4] = {0, 0, 0, 0}; float pop[4] = {9, 9, 9, 9};      // balloons done; seconds since the last bang
  PumpMood mood = PumpMood::Plain; float moodT = 0, len = 0, next = 3.f; bool last = false;      // moodT: seconds of it so far, len: how long it takes; last: the last one was a hedgehog
  float react[4] = {0, 0, 0, 0}, ouch[4] = {0, 0, 0, 0}; bool daft[4] = {false, false, false, false};
};
}  // namespace cc
