#pragma once
// CLEAR: a child sees at once what is wrong, where to go and which button fixes it.
//   tips.cpp      the one most urgent thing to do, per player (card + marker in ui/tips_hud.cpp)
//   counters.cpp  a simple, funny counter that beats every chaos event, with progress and a reward
// Everything here is plain data; the Game owns one ClearState (Game::clr) and the HUD only reads it.
#include "core/util.hpp"
#include <cstdint>

namespace cc {

enum class TipKind : int {
  None, Panic, Burning, HotItem, GrabExt, SprayFire, Feed, Crunch, FixEngine,
  Dino, Thief, Bees, Mower, Hug, Gulls, Hose, Hydrant, Sinkhole, Jam, Brakes, Polka, Slick, Wind, Bin, COUNT
};

// Why the truck lost health (what the child sees beside the bar).
enum class Cause : int { None, Fire, Hungry, Bump, Full, Boom, Hot, Other, COUNT };

struct Tip {
  TipKind kind = TipKind::None;
  V3 where{};              // the thing to go to (world position); y is the height of the marker above the ground
  bool marker = true;      // draw a bouncing marker over `where`
  int btn = -1;            // Btn as int, -1 = no button (an "avoid" tip)
  int ico = 0;             // Ico as int
  const char* text = "";   // 2-4 words
  int have = 0, need = 0;  // progress "1/3"
  float count = 0;         // countdown seconds (panic, fuse), 0 = none
  float age = 0;           // seconds this tip has been the chosen one
  float gone = 0;          // seconds since it went away (fades the card out)
  float dist = 0;          // metres from the player to the target
  TipKind last = TipKind::None;   // what the card shows while it fades
};

struct ClearState {
  Tip tip[2];
  // truck health: why it just dropped (decaying sums per cause) and the picture the dashboard shows
  float recent[(int)Cause::COUNT]{};
  Cause shown = Cause::None; float shownT = 0;
  Cause lastCause = Cause::None;     // the biggest cause of the last few seconds: what Gary complains about
  uint32_t explained = 0;            // causes Gary has already explained in this shift
  float moanT = 0;                   // seconds until Gary may complain again
  float smokeT = 0;
  bool lowHealth = false;            // hysteresis for the "fix the engine" tip
  float panicTotal = 0;              // length of the panic that is running (for the ring)
  float fireSeenT = -1;              // when the first fire of the shift was explained
  // event counters
  int jamHits = 0;
  float jamCd = 0;
  int beaten = 0;                    // events beaten with the counters (for tests and stats)
  bool beesWas = false; V3 beesAt{}; float beesLife = 0;   // the swarm last frame: when it vanishes early it was beaten
  float celebrateT = 0;
};

const char* causeName(Cause c);                  // "FIRE", "HUNGRY", ...
const char* causeTip(Cause c);                   // one line: what to do about it
const char* causeGary(Cause c);                  // Gary complains
const char* causeExplain(Cause c);               // Gary explains it the first time
Cause causeOf(const char* why);                  // hurtTruck reason string -> cause

}  // namespace cc
