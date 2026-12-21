#pragma once
// Places: every shift is its own world (Maple Street, Seagull Bay, Pumpkin Farm Lane, Frostbite Village, Neon Night Market,
// Thunderstorm Hill). The shared hooks are Game::place*() (game.hpp, dispatched in place.cpp); each place keeps its own
// state, logic and drawing in its own files: sim/places/<place>.{hpp,cpp}, render/places/<place>.cpp, audio/places/<place>.cpp.
#include "core/util.hpp"
#include "sim/defs.hpp"
#include "sim/places/beach.hpp"
#include "sim/places/city.hpp"
#include "sim/places/farm.hpp"
#include "sim/places/snow.hpp"

namespace cc {

struct PlaceSim {
  BeachSim beach;
  FarmSim farm;
  SnowSim snow;
  CitySim city;
};

struct World;
struct Game;
struct Item;
// World dressing, called at the end of World::generate() for the place (route, lots and stops already laid out):
// set lot kinds and colours, add place props and ground patches, remove what does not belong.
void dressBeach(World& w, Rng& rng);
void dressFarm(World& w, Rng& rng);
void dressSnow(World& w, Rng& rng);
void dressCity(World& w, Rng& rng);

// The hooks each place implements (sim/places/<place>.cpp). Game::place*() calls the current place's; Maple Street and
// Thunderstorm Hill have none. Defaults when a place has nothing to say: drag 1, slip 0, cap = want, weights untouched,
// yard item false, set piece factor 1.
#define CC_PLACE_HOOKS(P)                                                                                             \
  void P##Init(Game& g);                         /* after populate(): the place's own actors, extra items */          \
  void P##Update(Game& g, float dt);             /* every fixed step, after the actors */                             \
  float P##Drag(const Game& g, V3 p);            /* walking speed factor on the ground at p (sand, mud: < 1) */       \
  float P##Slip(const Game& g, V3 p);            /* 0 grip .. 1 ice at p (joins Game::slipAt) */                      \
  float P##TruckCap(const Game& g, float want);  /* autopilot: most speed allowed now (cows, tram), else want */      \
  void P##Honk(Game& g, int by);                 /* the truck's horn sounded (by: player or -1) */                    \
  void P##EventWeights(const Game& g, float* w); /* small-event director weights, EVENT_TYPES of them */             \
  bool P##YardItem(const Game& g, Rng& r, ItemId& out);   /* a yard item typical for the place, false: common list */ \
  float P##SetPieceMul(const Game& g, int kind); /* how much more (or less) likely a set piece (SpKind) is here */     \
  void P##Fed(Game& g, const Item& it, int by);  /* something went into the hopper */                                \
  bool P##Yard(Game& g, int lot);                /* furnish a lot's front yard (populate); true: skip the suburban */ \
                                                 /* mailbox, hedges, picket fence and gnome */
CC_PLACE_HOOKS(beach)
CC_PLACE_HOOKS(farm)
CC_PLACE_HOOKS(snow)
CC_PLACE_HOOKS(city)

}  // namespace cc
