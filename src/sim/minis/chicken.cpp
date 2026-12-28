#include "sim/minis/mini_ext.hpp"
namespace cc {
static void step(Game& g, float dt) { g.mini.chicken.t += dt; }
static MiniIn robot(Game& g, int i, float dt) { MiniIn in; (void)g; (void)i; (void)dt; return in; }
const MiniExt miniChicken = {.id = "chicken", .def = {"CHICKEN", "Rule", "Hint", "DASH", 20.f}, .step = step, .robot = robot};
}  // namespace cc
