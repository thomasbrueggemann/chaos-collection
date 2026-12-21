#pragma once
// Snow place: simulation state. Owned by the snow level (src/sim/places/snow.cpp); the rest of the game only sees PlaceSim::snow.
// Frostbite Village: ice patches on the road and the pavements (everyone skates, things slide, the truck fishtails a little),
// snow that slides off the chalet roofs onto whoever stands below (WHUMPF: a wobble and a snowy hat), and the odd runaway
// snowball that rolls down from the yards, growing as it goes.
#include "core/util.hpp"
#include <vector>

namespace cc {

struct SnowSim {
  float t = 0;   // seconds since the shift started
  // ---- ice ----
  float onIce[2]{};          // seconds each player has been skating (0 = on grip); render: skating pose, ice spray
  float iceSpd[2]{};         // the player's speed while on ice (render)
  int iceNews = 0;           // "SLIPPERY!" announcements so far (the first few get a pop and a crack)
  float iceCd = 0;           // cooldown of those
  bool iceTold = false;      // Gary explained the ice
  float wheeCd[2]{};
  float truckIce = 0;        // > 0: the truck is on ice (its slide strength 0..1, render: the wobble)
  float fishPh = 0;          // phase of the fishtail
  float truckYawOff = 0;     // the extra yaw the fishtail has put in (it is taken back out when the truck leaves the ice)
  int truckSlides = 0; float truckSayCd = 0;
  // ---- snow sliding off a roof ----
  int wLot = -1;             // the chalet whose roof is letting go (-1 none)
  float wT = 0;              // seconds since it started: creak (0..1), the slab falls (1..1.55), WHUMPF, the heap settles
  V3 wFrom{}, wTo{};         // eave point and landing point
  bool wLanded = false;
  float wNext = 58.f;        // shift time of the next one (the first within about a minute)
  int whumpfs = 0;           // how many fell
  float honkCd = 0;          // a honk near the chalets shakes snow loose (not too often)
  std::vector<float> bare;   // per lot: seconds since its roof slid (render: thin snow, growing back), < 0 never
  float hat[2]{};            // seconds of snowy hat left per player
  int hatN[2]{};             // how often each player got one
  // ---- heaps of snow left behind (a little slow to wade through, melt away) ----
  struct Heap { V3 p; float r = 1.6f, age = 0, life = 30.f; };
  std::vector<Heap> heaps;
  // ---- runaway snowball ----
  bool ball = false;
  V3 bPos{}, bVel{};
  float bR = 0.5f, bT = 0, bRoll = 0;
  int bSide = 1;
  float bNext = 150.f;       // shift time of the next one
  int balls = 0, ballBursts = 0;
  // ---- snow on things: every item that has not been touched since the shift began wears a snow cap (render) ----
  std::vector<char> snowy;
  int lastStep[2]{};         // footstep counter for the crunch
  // test hooks / counters
  int skaters = 0;           // distinct times a player started skating
};

}  // namespace cc
