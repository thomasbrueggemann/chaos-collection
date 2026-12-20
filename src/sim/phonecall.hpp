#pragma once
// Phone calls, the simulation side: which situations exist, when a character may ring, and what every decision does to
// the world. Everything here has its own random numbers and does nothing at all while `PhoneSim::on` is false, so a
// shift without the phone plays exactly as it always did. Rendering reads PhoneSim, transport lives in src/phone.
#include "core/util.hpp"
#include <array>
#include <string>
#include <vector>

namespace cc {

struct Game;

// Who rings. Neighbours share ResKind's order so the look can be derived directly.
enum class Caller : int { Bob, Gladys, PoolPete, Yvonne, Griller, KiteKid, Binoculars, Grandma,
  Barb, SkinnyPete, Nana, Reeks, Gus, Dave, Gary, Buddy, Boss, Raccoon, Police, Zoo, Reporter, Hungry, COUNT };
struct CallerDef { const char* id; const char* name; const char* color; };
const CallerDef& callerDef(Caller c);


// Lasting changes. `fx[k]` is 0 while off, otherwise the seconds since it started (render uses it to pop things in).
enum class PhFx : int { Bandage, Straw, TugOut, DuckBrigade, Marshmallow, Cake, GnomesHome, GeraldBoss, GnomeArmy,
  Parade, GooseHelpers, GooseKing, Tape, Balloons, GroupHug, Holiday, Karaoke, Love, PancakeRain, Jumper, Lullaby,
  DuckHats, GiantDuck, BubbleBath, Confetti, Flowers, Socks, RaccoonCrew, RaccoonDisco, PizzaRain,
  Wedding, FridgeDance, Moustaches, RedCarpet, Sheep, Crowns,
  AllFine, Police, Penguins, PenguinCrew, PenguinDisco, SuperStar, GateOpen, Magnet, COUNT };
constexpr int PHFX_COUNT = (int)PhFx::COUNT;

enum class Hat : int { None, Duck, Bobble, Nightcap, Bandage, Crown, Party, Pancake, Hard, Marching, Moustache, Straw, Police };

struct CallOption {
  const char* id;
  const char* emoji;       // shown on the phone
  PhFx fx;                 // what happens
  const char* label;                // two or three words
  const char* splash;               // what the big splash says
  const char* news;                 // short news line for the phone after the call
  std::vector<const char*> hints;   // words the caller might say for this option
};
struct Situation {
  const char* id;
  const char* opening;              // spoken by the character; {name} is replaced by the caller's name
  const char* alone;                // said when nobody picked up or nobody decided
  int silly;               // the option the character picks alone
  const char* about;       // the fixed part of the facts for the voice model
  std::vector<CallOption> options;
};
enum Sit : int { SIT_BIN, SIT_FIRE, SIT_GNOME, SIT_GOOSE, SIT_WOBBLY, SIT_GARY, SIT_PANCAKE, SIT_DUCKS, SIT_BUTTON, SIT_RACCOON, SIT_ROBOT, SIT_MAYOR,
  SIT_POLICE, SIT_ZOO, SIT_NEWS, SIT_PIZZA, SIT_COUNT };   // SIT_NEWS: answered with a photo of the TV (or by talking)
const Situation& situation(int i);

// Little helpers and spectators that arrive because of a decision. They never bump into anybody.
enum class ExKind : int { Medic, Ambulance, Goose, Duckling, DuckEngine, Gnome, Raccoon, Fridge, Sheep, GiantDuck, Person, Penguin, PoliceCar, COUNT };
enum class ExJob : int { Parade, Circle, Fetch, Dance, Drive, Stand, Hug, Leave };
struct Extra {
  bool alive = true;
  ExKind k = ExKind::Goose;
  ExJob job = ExJob::Parade;
  ExJob next = ExJob::Leave;   // what to do when `life` runs out
  V3 pos{}; float yaw = 0;
  float t = 0, life = 1e9f;
  int slot = 0;                // place in the queue, angle around the truck, ...
  int item = -1, fetched = 0, quota = 0;
  int who = 0;                 // Person: Caller id
  bool phone = false;          // holds a ringing phone
  bool deco = false;           // drives or walks off at the end and is removed
  float spd = 0;
};

enum class PhSt : int { Idle, Ringing, Call };
enum class AnchorK : int { Truck, Player, Resident, Extra };

struct CallLog { float t; float end; int sit; int opt; bool missed; bool alone; float left; };

// What happened so far, for the lines the characters say (story.cpp)
struct StoryNote { float t; int fun; int key; int n; std::string text; };   // key: the same thing again only counts up
struct LostThing { int lot; int id; bool eaten; float t; };                  // something precious that is not where it belongs
struct StoryEyes {           // the step before, to notice what is new
  struct It { bool alive = false, taken = false; int id = -1; };
  bool open = false; int st[2] = {0, 0}; std::vector<It> items; std::vector<int> res; int ev[32] = {}; int fed = 0, burps = 0, farts = 0;
};

// The next call, picked early so that its lines can be written before it rings
struct CallPlan { int id = -1; int sit = -1; Caller who = Caller::Boss; float made = 0, due = 0; };

struct PhoneSim {
  bool on = false;             // a phone is ready: characters may ring
  bool any = false;            // at least one decision is at work
  Rng rng{1};
  PhSt st = PhSt::Idle;
  int id = 0;                  // the current or last ring
  int ids = 0;                 // counts up with every ring and every plan
  CallPlan plan;               // id < 0: nothing planned
  std::vector<StoryNote> story; std::vector<LostThing> lost; StoryEyes eyes;
  int sit = -1;
  Caller caller = Caller::Bob;
  AnchorK ak = AnchorK::Truck; int anchor = 0;
  float ringT = 0;
  int calls = 0;
  float lastRingEnd = -1e9f, wait = 0;
  uint32_t used = 0;           // situations already played this session (kept by the app between shifts)
  std::vector<CallLog> log;
  std::array<float, PHFX_COUNT> fx{};
  Hat hat = Hat::None; float hatT = 0;
  std::vector<Extra> ex;
  int stuckRes = -1;           // neighbour upside down in a bin
  float mash = 0, mashT = 0;   // "pull them out": meter and time left
  float tick = 0, tick2 = 0;
  std::vector<V3> trail;       // flowers and carpet where the truck has been
  bool has(PhFx f) const { return fx[(int)f] > 0; }
  float age(PhFx f) const { return fx[(int)f]; }
};

// limits (docs/PHONE.md)
namespace phone_rules {
constexpr float FIRST = 60.f, GAP = 120.f, LAST = 45.f, RING_SECONDS = 20.f;
constexpr float LEAD = 75.f, REPLAN = 30.f, PATIENCE = 20.f;   // plan this early; a new plan after one fell through; wait this long for a situation to come true
inline int maxCalls(int shift) { return shift <= 1 ? 2 : 3; }
}

std::string callOpening(int sit, Caller who);                            // ready-made opening line with names filled in
std::string callFacts(const Game& g, int sit, bool early);               // English facts about the moment, for the voice model
// At most 12 short true sentences about this game, the funniest first. early: leave out what may have changed in a minute.
std::vector<std::string> callContext(const Game& g, int sit, Caller who, bool early, const std::vector<std::string>& earlier);

}  // namespace cc
