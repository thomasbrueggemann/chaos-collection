#pragma once
// Goals: the hungry dump gate (and its boot), chaos levels, crew jobs and shift twists. The logic is in goals.cpp (Game::goals...),
// the pictures in render/goals_props.cpp and ui/goals_hud.cpp. All state lives in struct Goals (one member of Game), with its own Rng.
#include "core/util.hpp"
#include <string>
#include <vector>

namespace cc {

// ---- shift twists ---------------------------------------------------------------------------------------------------------
enum class Twist : int { None = -1, ShyBins, Moon, Sneaky, Butter, Hungry, Giant, Windy, Boing, COUNT };
constexpr int TWIST_COUNT = (int)Twist::COUNT;
const char* twistName(int t);       // three to five words for the banner
const char* twistHint(int t);       // one short line: what changes

// ---- crew jobs ------------------------------------------------------------------------------------------------------------
enum class JobKind : int { Gnomes, Tree, Combo, Crunch, Throw, Car, Lift, GiveBack, Dance, Honk, TwoHouses, Pink, NoFire, Bins, House, COUNT };
constexpr int JOB_COUNT = (int)JobKind::COUNT;
// counters that only ever grow, fed from real game events
enum Cnt : int { C_GNOME, C_TREE, C_CAR, C_THROW, C_CRUNCH, C_LIFT, C_GIVE, C_DANCE, C_HONK, C_HOUSE, C_PINK, C_FIRE, C_BIN, C_COUNT };

struct Job {
  bool active = false;
  int kind = -1;
  int target = 1;
  long base = 0;             // counter value when the job started
  float t = 0, limit = 40;   // seconds so far, and the time allowed
  std::string title;         // "FEED 3 GNOMES"
  int shown = 0;             // progress for the card
};

enum class Kick : int { None, Windup, Fly, Land };

struct Goals {
  Rng rng{1};
  bool on = false;
  // ---- the hungry gate ----
  int want = 0;              // what the gate asked for at the start of the shift
  int need = 0;              // what it wants now: never more than are still to be had
  int kicks = 0;
  float hungryT = 0;         // > 0: the banner "the gate wants N more" is up
  bool open = false;         // enough bins: the gate smiles and lets the truck in
  bool grudge = false, bronze = false;
  Kick kp = Kick::None; float kT = 0;
  V3 kFrom{}, kTo{}; float kYa = 0, kYb = 0, kSa = 0, kSb = 0; int kStop = 0;
  float bootExt = 0, bootAng = 0;     // render: how far the spring is out (0..1), and how far the toe has swung up
  float gateMood = 0;                  // render and HUD: -1 furious .. +1 delighted (smooth)
  float gateWow = 0;                   // seconds of "mouth open" after a kick
  V3 gatePos{}; float gateYaw = 0;
  float fedFrac = 0;
  float satT = 0;                      // seconds since the gate became happy (cheers once)
  // ---- chaos levels ----
  int level = 1, startLevel = 1; float lvlBanner = 0; float lvlCheck = 0;
  // ---- jobs ----
  Job job; float nextJob = 30.f; uint32_t usedMask = 0; int offered = 0, done = 0, failed = 0, streak = 0, lastKind = -1;
  float golden = 0; float resultT = 0; int result = 0; std::string resultText;     // result: 1 done, -1 failed (banner on the card)
  float sulkT = 0;
  long cnt[C_COUNT]{};
  int prevHouses = 0, prevPerfect = 0, prevHonks = 0, prevReturns = 0, prevFires = 0, prevBins = 0, prevEatTree = 0, prevEatCar = 0;
  int prevHeld[2]{-1, -1};
  float lastTaunt[2]{-99, -99}, prevTaunt[2]{0, 0};
  std::vector<char> pairPrev, pairPrevUp;
  bool prevTruckFire = false; int prevBurns = 0;
  int prevScore = 0;
  // ---- twist ----
  int twist = -1;
  std::vector<float> cd;               // per item: shy bins' hop timer
  std::vector<int> riders;             // sneaky gnomes riding the truck (item indices)
  float twistT = 0, twistT2 = 0, popCd = 0;
  int giants = 0;
  float intro = 0;                     // how long the twist has been announced
  int night = 0;
};

}  // namespace cc
