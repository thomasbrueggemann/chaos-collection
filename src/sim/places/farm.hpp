#pragma once
// Farm place: simulation state. Owned by the farm level (src/sim/places/farm.cpp); the rest of the game only sees PlaceSim::farm.
#include "core/util.hpp"
#include <vector>

namespace cc {

// A cow of the herd. Grazes in the pastures; now and then one (or two or three) ambles onto the lane in front of the truck.
enum class CowSt : unsigned char { Graze, ToRoad, Block, Trot, Home };
struct Cow {
  V3 pos{}, home{}, goal{}, vel{};       // vel: a shove slide (decays)
  float yaw = 0, t = 0, stT = 0;         // t: own clock (animation); stT: time in this state
  CowSt st = CowSt::Graze;
  int seed = 0;                          // spots, colours, horns
  int honks = 0, shoves = 0;
  bool stubborn = false;                 // ignores the first honk
  float chew = 0, moo = 0, tail = 0, head = 0, walk = 0, hop = 0, blink = 0;   // animation (moo: mouth open; head: 0 down grazing .. 1 up)
  float mooCd = 0, shoveCd = 0, blockT = 0;
  float gait = 0;                        // walk speed now (render: leg swing)
  int by = -1; float vy = 0;             // carried by this player; falling speed after a drop or a throw
};

// A chicken near a farmhouse: pecks, wanders, scatters flapping when somebody runs through.
struct Chicken {
  V3 pos{}, home{}, vel{};
  float yaw = 0, t = 0, peck = 0, flap = 0, scare = 0, wander = 0, hopY = 0;
  int seed = 0;
  int by = -1; float vy = 0;             // as for cows
};

// A hay bale the wind is rolling across the lane (the item itself lives in Game::items).
struct BaleRoll {
  int item = -1;
  V3 dir{};             // where the wind pushes it (flat, unit)
  float t = 0, ang = 0, spin = 0, hitCd = 0, truckCd = 0;
  bool on = true;       // still pushed by the wind
};

constexpr float kCowR = 0.95f;          // a cow is a solid circle this big for the crew

struct Footprint { V3 pos; float yaw; float t; int side; };

struct FarmSim {
  float t = 0;                         // seconds since the shift started
  std::vector<Cow> cows;
  std::vector<Chicken> hens;
  std::vector<BaleRoll> bales;
  std::vector<Footprint> prints;
  float cap = 1e9f;                    // autopilot speed cap from the cows (TruckCap reads it)
  bool blocking = false;               // a cow is stopping the truck right now
  float crossNext = 0;                 // seconds until the next cow crossing
  float crossT = 0;                    // seconds the current crossing has been going (0 = none)
  int crossings = 0, shooed = 0, shoves = 0, cowsBlocked = 0;
  float gustNext = 0;                  // seconds until the farm's own gust rolls bales
  float lastWindT = 0;
  int balesRolled = 0, baleHits = 0, baleBounces = 0, balesFed = 0;
  float muddy[2] = {0, 0};             // seconds of muddy boots left (footprints)
  float stepAcc[2] = {0, 0};
  int stepSide[2] = {0, 0};
  float mudFxCd[2] = {0, 0};
  float henCd = 0;
  float maxBlock = 0;                  // longest the truck was held by cows (tests)
  float blockRun = 0;
};

// Carrying cows and hens. A takes one, A sets it down, B tosses it gently (it lands on its feet). The truck does not eat friends.
struct Game; struct Player;
int farmCarry(const Game& g, const Player& p);      // 0 nothing, 1 a hen, 2 a cow on the shoulders of p
int farmAnimalNear(const Game& g, const Player& p); // the one A would take: 0 none, 1 hen, 2 cow
bool farmHands(Game& g, Player& p);                 // the buttons; true: they are used up for this step

// read by the renderer: roll angle of a hay bale item (0 if it is not rolling)
float farmBaleAngle(const FarmSim& f, int item);

}  // namespace cc
