#pragma once
// Wonders: small happenings in the living world around the players that mostly answer to what they do (a house opens its eyes when
// you look at it, a bird nests on your head when you stand still, the houses hop when both dive together ...). About half of the ten
// are picked per shift by an own random stream, each has long cool-downs, and none of them touches a player, the truck, an item or a
// job: they are pure show. Logic: sim/wonders.cpp, drawing: render/wonders_props.cpp, dev pictures: app/wonders_preview.cpp.
#include "core/util.hpp"
#include <cstdint>
#include <vector>

namespace cc {

struct Game; struct Player;

enum WonderId : int { WN_EYES, WN_HOP, WN_TREE, WN_LAMP, WN_ZEBRA, WN_WHALE, WN_BIRD, WN_SHADOW, WN_DUCKS, WN_SUN, WN_COUNT };
struct WonderDef { const char* title; const char* how; float dur; int group; };   // group: wonders of one group never share a shift
const WonderDef& wonderDef(int id);

struct WInst {
  int id = 0, ref = -1, who = 0, stage = 0;       // ref: lot or prop index; who: the player it is about
  V3 pos{}, tgt{};                                // place; what it looks at (or, for the zebra and the ducklings, where it is now)
  float yaw = 0, t = -1.f;                        // t: seconds since it began, -1 while it waits
  float cd = 0, aux = 0, aux2 = -1.f, near = 0, rnd = 0;
};

constexpr int WN_TRAIL = 200;                     // ducklings follow the trail the player leaves (every 0.05 s)
struct Wonders {
  Rng rng{1};
  uint32_t chosen = 0;
  std::vector<WInst> w;
  float idCd[WN_COUNT] = {};
  float gap = 0, clock = 0;
  int started[WN_COUNT] = {};
  float still[2] = {0, 0}, diveT[2] = {-99.f, -99.f}; bool wasDive[2] = {false, false};
  int hopLot[6] = {-1, -1, -1, -1, -1, -1}; float hopDel[6] = {}; int hopN = 0;
  V3 trail[WN_TRAIL]; int trailHead = 0; float trailAcc = 0;
  V3 duck[4]; float duckYaw[4] = {}, duckHop[4] = {}, duckSp[4] = {}; int duckKind[4] = {};
  int forceId = -1;
  const WInst* find(int id, int ref = -1) const { for (const WInst& i : w) if (i.id == id && (ref < 0 || i.ref == ref)) return &i; return nullptr; }
  bool active(int id) const { for (const WInst& i : w) if (i.id == id && i.t >= 0) return true; return false; }
};

void wondersInit(Game& g);                         // after secretsInit
void wondersBuild(Game& g, uint32_t mask);         // (tests, dev scenes) replace the chosen set
void wondersUpdate(Game& g, float dt);             // each sim step
bool wonderForce(Game& g, int id);                 // (tests, dev scenes) begin one now, with player 0 standing where it can be seen
float wonderHeadY(const Player& p);               // where a player's head ends (bird, ducklings)
float wonderHopY(const Game& g, int lot, float* squash);   // render: how high the house hops, and how squashed it is
}  // namespace cc
