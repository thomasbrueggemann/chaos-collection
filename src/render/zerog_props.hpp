#pragma once
// Pictures of the zero gravity mode (sim/zerog.hpp): the two buttons, and lifting the street off the ground.
#include "render/gfx.hpp"
#include "render/models.hpp"

namespace cc {

// While one of these lives, what is drawn floats: up off `pivot` by lo..hi metres (by `key`), rocking by `tilt` radians.
// It does nothing while gravity is as usual. `shadow`: width of the shadow left on the ground (0: none).
struct Floating {
  Floating(DrawCtx& c, const Game& g, uint32_t key, V3 pivot, float lo, float hi, float tilt, float shadow);
  ~Floating();
  Floating(const Floating&) = delete;
  Floating& operator=(const Floating&) = delete;
 private:
  DrawCtx& c_;
  Gfx::Pre was_;
  bool on_ = false;
};

void drawZeroG(DrawCtx& c, const Game& g);      // the buttons and the twinkles

}  // namespace cc
