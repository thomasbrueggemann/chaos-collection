#pragma once
// --bench SECONDS: plays a scene with a fixed seed in a hidden window, one simulation step per picture, and measures every picture.
#include <string>
#include <vector>

namespace cc {
struct Bench {
  struct Rec { float t, cpu, total, sec[16]; int calls, inst; };   // total: until the graphics card has finished the picture as well
  std::vector<Rec> recs; double t0 = 0, next = 0;
  void begin();
  void end(float gameT, int calls, int inst, bool paced);
  void report(const std::string& what, int w, int h) const;
};
}  // namespace cc
