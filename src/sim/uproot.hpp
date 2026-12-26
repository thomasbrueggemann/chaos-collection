#pragma once
// "Lift anything": trees, lamp posts (and later cars, sheds, whole houses) are pulled out of the ground and fed to the truck.
// The logic is in uproot.cpp (Game::uproot...), the drawing in render/uproot_props.cpp.
#include "core/util.hpp"
#include <vector>

namespace cc {

// Stuff: anything one person carries overhead (cones, benches, snowmen...); Big: two can carry it (stalls, boats, tractors...); Tower: silly big
// (windmill, silo). What each piece of scenery counts as, how heavy it is and how large it looks on the shoulders: upSpot().
enum class UpKind : int { Tree, Pine, Lamp, Sign, Bush, Car, Shed, House, Stuff, Big, Tower, COUNT };
inline bool upLeafy(UpKind k) { return k == UpKind::Tree || k == UpKind::Pine || k == UpKind::Bush; }
inline bool upBig(UpKind k) { return k == UpKind::Car || k == UpKind::Shed || k == UpKind::House || k == UpKind::Big || k == UpKind::Tower; }   // two can carry it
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
constexpr bool UP_HOUSES = true;       // whole houses too: the carrier walks straight through everything (see Game::uprootCollide)
struct UpSpot { UpKind k = UpKind::Tree; V3 pos{}; float yaw = 0, r = 0, hx = 0, hz = 0; bool box = false; float scale = 1; Color col{}; int gone = 0;
  float mul = 1;            // pulling time compared with its kind
  float carry = 0;          // size while carried (0: the usual one for its kind)
  bool rooted = true;       // leaves a hole; otherwise it just stood there
};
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
  int hops = 0;                                  // boing day: hops made since it was thrown
  float mul = 1, carry = 0;                      // see UpSpot
};
enum class UpBitKind : int { Nest, Bulb, Cone, Wheel, Tyre, Rake, Door, Tile };
constexpr int FAM_SCENES = 7;                          // 0 telly, 1 spaghetti, 2 bath, 3 knitting, 4 pillow fort, 5 octopus (rare), 6 newspaper
// the family that goes on living in the floor plan of a lifted house (drawn by render/family_props.cpp)
struct UpTent { int lot = -1; V3 pos{}; float yaw = 0, t = 0; int scene = 0; float hw = 5, hd = 4; float bell = -1, near = 0, lineCd = 2.f; int said = 0, lines = 0; };
V3 familyDoor(const UpTent& t);                         // where the lonely door frame stands (world)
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
  float eject[2] = {0, 0};                       // seconds left of being pushed out of a house, fence or car smoothly after letting go of a house
  bool wasHouse[2] = {false, false};
  float digest = 0;                              // after a house the truck is stuffed with house for a while
  float alarm = 0;                               // seconds until the next car-alarm hoot
  float talk = 0;                                // neighbours and the truck comment now and then, not every time
  bool used() const { return !things.empty(); }
};

}  // namespace cc
