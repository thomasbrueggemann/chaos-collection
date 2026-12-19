#pragma once
// "Lift anything": trees, lamp posts (and later cars, sheds, whole houses) are pulled out of the ground and fed to the truck.
// The logic is in uproot.cpp (Game::uproot...), the drawing in render/uproot_props.cpp.
#include "core/util.hpp"
#include <vector>

namespace cc {

enum class UpKind : int { Tree, Pine, Lamp, Sign, Bush, Car, Shed, House, COUNT };
inline bool upLeafy(UpKind k) { return k == UpKind::Tree || k == UpKind::Pine || k == UpKind::Bush; }
inline bool upBig(UpKind k) { return k == UpKind::Car || k == UpKind::Shed || k == UpKind::House; }   // two can carry it
enum class UpSt : int { Strain, Carry, Fly, Rest, Gulp, Done };
struct UpDef {
  const char* name;
  float need;       // seconds of pulling, alone
  float carry;      // walking speed while carrying (1 = normal)
  int pts;
  float fill;       // how much of the hopper it takes
  float grip;       // hands are this far up the trunk
  float reach;      // pull from this far (added to the obstacle radius)
  float standOff;   // where the puller stands
  float gulp;       // seconds of swallowing
};
const UpDef& upDef(UpKind k);
struct World;
// the standing thing itself: a prop, or a whole house (index = UP_LOT + lot)
constexpr int UP_LOT = 1000000;
constexpr bool UP_HOUSES = false;      // true: whole houses too (unfinished: a lone carrier can get stuck on the way to the truck)
struct UpSpot { UpKind k = UpKind::Tree; V3 pos{}; float yaw = 0, r = 0, hx = 0, hz = 0; bool box = false; float scale = 1; Color col{}; int gone = 0; };
bool upSpot(const World& w, int idx, UpSpot& out);              // false: cannot be pulled out

struct UpThing {
  UpKind k = UpKind::Tree; int idx = -1;         // world.props[idx], or UP_LOT + lot
  UpSt st = UpSt::Strain;
  V3 pos{}, root{};                              // where its foot is now; where it grew
  float yaw = 0, yaw0 = 0;                       // facing now, and as it stood
  float t = 0;                                   // seconds in this state
  float prog = 0;                                // 0..1 pulled
  int h = -1, h2 = -1;                           // who pulls or carries
  int by = -1;                                   // who threw it last
  bool feed = false;                             // in the air towards the hopper
  V3 from{}; V3 to{}; float T = 1;               // flight
  float wob = 0, wobV = 0;                       // sideways wobble (a spring)
  float lie = 0;                                 // direction in which it lies on the ground
  int step = 0;                                  // beats already played in this state
};
enum class UpBitKind : int { Nest, Bulb, Cone, Wheel, Tyre, Rake, Door, Tile };
struct UpTent { int lot = -1; V3 pos{}; float yaw = 0, t = 0; };      // where the people of a lifted house live now
struct UpBit { UpBitKind k = UpBitKind::Nest; V3 pos{}, vel{}; float yaw = 0, spin = 0, ang = 0, t = 0; bool rest = false; };

struct Uproot {
  std::vector<UpThing> things;
  std::vector<UpBit> bits;
  std::vector<UpTent> tents;
  Rng rng{1};
  int thing[2] = {-1, -1};                       // thing each player pulls or carries
  float arm[2] = {0, 0};                         // A is being held with nothing else to grab
  int aim[2] = {-1, -1};                         // prop that A would pull (prompt, highlight)
  float quiet[2] = {0, 0};                       // bots: time until the next idea
  int want[2] = {-1, -1}; float wantT[2] = {0, 0};
  float gape = 0;                                // how absurdly wide the truck's mouth is (0..1)
  int lump = -1; float lumpT = 9.f;              // shape travelling through the tummy (UpKind), and for how long
  int eaten[(int)UpKind::COUNT] = {}; int pulled = 0;
  float alarm = 0;                               // seconds until the next car-alarm hoot
  float talk = 0;                                // neighbours and the truck comment now and then, not every time
  bool used() const { return !things.empty(); }
};

}  // namespace cc
