#pragma once
// ZERO GRAVITY, the secret mode. Now and then a purple button that says DO NOT PRESS sits on the pavement by a stop. Press it
// and gravity is gone: everything floats, the crew swim through the air and GARY refuses to drive. A green button hangs over
// the street; swim up and touch it to get gravity back. Logic in sim/zerog.cpp, pictures in render/zerog_props.cpp and
// ui/zerog_hud.cpp. All state lives in struct ZeroG (one member of Game), with its own Rng.
#include "core/util.hpp"
#include <vector>

namespace cc {

struct Game;
struct Player;
struct Item;

namespace zg_rules {
constexpr float FIRST = 30.f;        // no button before this many seconds of a shift
constexpr int TRIES = 3;             // it turns up at up to this many stops, then it has had its chance
constexpr float LOCK = 8.f;          // the green button does nothing this long: nobody ends the fun by accident
constexpr float LONGEST = 75.f;      // ... and then GARY does it himself
constexpr float CEILING = 8.f;       // as high as anybody can swim
}

struct ZeroG {
  Rng rng{1};
  bool on = false;                   // gravity is off
  bool shown = false;                // the purple button is out
  bool done = false;                 // it has been pressed this shift
  float t = 0;                       // seconds since it was switched on
  float lift = 0;                    // 0..1, how far the world has risen (eases): the pictures use it
  float popT = 0;                    // next shout over a button
  V3 button{};                       // the purple button, on the pavement
  V3 back{};                         // the green button, up in the air
  int stop = -1;                     // the stop where the purple button last turned up
  int tries = 0;
  int by = -1;                       // who pressed it
  int beats = 0;                     // great whooshes so far
  std::vector<V3> home;              // per item: the spot it drifts about
};

void zgUpdate(Game& g, float dt);
void zgStart(Game& g, int by);
void zgStop(Game& g, bool byItself);
// a player in zero gravity: swimming through the air (moves p; the caller does collisions and actions as usual)
void zgSwim(Game& g, Player& p, float sx, float sy, bool up, bool kick, float dt);
// one loose item in zero gravity: drifting about its own spot
void zgItem(Game& g, Item& it, int idx, float dt);

}  // namespace cc
