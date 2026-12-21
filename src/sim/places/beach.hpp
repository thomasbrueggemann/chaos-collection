#pragma once
// Beach place: simulation state. Owned by the beach level (src/sim/places/beach.cpp); the rest of the game only sees PlaceSim::beach.
//
// THE TIDE: every 35-50 s a big wave builds up offshore (announced), surges up the sand and over the sea half of the road, holds a
// moment and drains back. Loose things float and drift landward (the sea never keeps anything), walkers get a harmless shove, fires
// go out, and the wave leaves wet sand, puddles and one to three surprises behind.
#include "core/util.hpp"
#include <vector>

namespace cc {

struct BeachPuddle { V3 c; float r = 1, life = 10, max = 10; float yaw = 0; };
struct BeachPrint { V3 p; float yaw = 0, t = 0; };       // a footprint in the sand (render only; the wave wipes them)
struct BeachThief {                                       // a gull that swoops for a light thing and drops it when honked at
  int state = 0;      // 0 none, 1 swooping down, 2 carrying it round, 3 flying off
  int item = -1;
  V3 pos{}, from{}, vel{};
  float t = 0, yaw = 0;
};

struct BeachSim {
  float t = 0;        // seconds since the shift started
  Rng rng{1};
  // ---- the tide ----
  int phase = 0;      // 0 calm, 1 the swell builds offshore (warned), 2 surging up the beach, 3 at its height, 4 draining back
  float phT = 0;      // seconds in this phase
  float next = 58;    // calm: seconds until the next swell starts to build
  float s0 = 0, s1 = 0;   // route progress the wave covers
  float reach = 0;    // 0..1: how far up the beach the water is right now (1 = its farthest)
  float far = 0;      // sea-signed lateral the front reaches at its height (about the middle of the road)
  float swell = 0;    // 0..1 height of the wave rolling in offshore (render)
  float swellLat = 80;    // where that rolling wave is (sea-signed lateral)
  int waves = 0, washed = 0, doused = 0, shoved = 0, floated = 0;
  bool hit[2] = {false, false};   // each player gets one shove per wave
  // what the last wave wet: the sand dries in ~16 s
  float wetT = 99, wetS0 = 0, wetS1 = 0, wetFar = 26;
  std::vector<BeachPuddle> puddles;
  std::vector<BeachPrint> prints;
  float printT[2] = {0, 0}, puffT[2] = {0, 0};
  int printSide[2] = {0, 0};
  // ---- gulls ----
  BeachThief thief; float thiefNext = 42.f; int thefts = 0, gullDrops = 0;
  float honkT = -99;      // when the horn last sounded (the gulls on the lamp posts take off)
  // ambience
  float surfT = 2.f, gullT = 4.f;
};

struct Game;
// sea-signed lateral of a point (+ toward the sea, 0 = road centre); sOut: its route progress
float beachSeaLat(const Game& g, V3 p, float* sOut = nullptr, float hint = -1.f);
// sea-signed lateral where the water starts at route progress s right now (the shoreline when calm)
float beachFront(const Game& g, float s);
// 0..1 how deep the surge is at p (0 = dry)
float beachDepth(const Game& g, V3 p);

}  // namespace cc
