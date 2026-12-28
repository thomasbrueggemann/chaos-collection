#pragma once
// State of PUMP IT UP: how full every balloon is.
#include "core/util.hpp"
namespace cc {
struct MiniPumpState {
  float air[4] = {0, 0, 0, 0};       // 0..1, at 1 it goes BANG
  float kick[4] = {0, 0, 0, 0};      // the pump handle: 1 just pushed down
  float beat[4] = {0, 0, 0, 0};      // robots: until the next push
  int said[4] = {0, 0, 0, 0}; int bang = -1;
};
}  // namespace cc
