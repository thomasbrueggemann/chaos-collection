// WONDERS: staged pictures in the real street, from the normal player cameras: --scene wonder_<id> (id 0..9, see sim/wonders.hpp),
// with --screenshot-at giving seconds after the wonder began. Both players stand still where it can be seen.
#include "app/app.hpp"
#include "app/args.hpp"
#include <cstdio>
#include <cstdlib>

namespace cc {

bool App::wonderScene(const std::string& sc) {
  if (sc.rfind("wonder_", 0) != 0) return false;
  const int id = std::atoi(sc.c_str() + 7);
  startShift(args.shift);
  game.cfg.chaos = 0.f; game.cfg.steal = 0.f;
  for (float t = 0; t < 3.f; t += tune::SIM_DT) { game.step(tune::SIM_DT); game.events.clear(); }
  for (Player& p : game.pl) { p.ctl = Ctl::Human; p.camZoom = 0; }
  scriptIn = [](int) { return PadFrame{}; };
  wondersBuild(game, 0);
  if (!wonderForce(game, id)) std::fprintf(stderr, "wonder %d did not start\n", id);
  { Player& p = game.pl[0]; const float yaw = p.camYaw; (void)yaw; }
  sceneT0 = game.t;
  return true;
}

}  // namespace cc
