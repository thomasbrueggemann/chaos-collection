#pragma once
// Procedural street: route polyline, lots/houses, stops, scenery.
#include "core/util.hpp"
#include "sim/defs.hpp"
#include <functional>

namespace cc {

inline V3 rightOf(float yaw) { return V3{-std::cos(yaw), 0, std::sin(yaw)}; }

struct PathPt { V3 p; float yaw; float s; };

struct Route {
  std::vector<PathPt> pts;
  float step = 3.0f;
  float length = 0;
  V3 posAt(float s, float lat = 0) const;
  float yawAt(float s) const;
  // Nearest path progress for a world point (searching near hint).
  float project(V3 p, float hintS = -1) const;
  float latOf(V3 p, float s) const;  // signed lateral (+ = right) at progress s
};

// What stands on a lot: a family house everywhere, but each place has its own buildings around it.
enum class LotKind : unsigned char { House, Hut, Farmhouse, Barn, Chalet, Shop };

struct Lot {
  LotKind kind = LotKind::House;
  int stop = -1;            // index of serving stop (-1 decor only)
  int side = 1;             // +1 right, -1 left
  float s = 0;
  V3 center;                // house centre
  float yaw = 0;            // facing the road
  float hw = 5.5f, hd = 4.f, hh = 4.5f;  // half width/depth/height
  int style = 0;
  Color wall{}, roof{}, door{}, trim{};
  V3 kerb;                  // bin spot
  ResKind res = ResKind::Bathrobe;
  int sign = 0;
  int binsTotal = 0, binsLeft = 0;
  bool grandma = false;
  float yardFront = 0;      // lateral distance of lawn start
  int treeStyle = 0;
  bool served = false;
  int complaints = 0;
  unsigned char gone = 0;   // the whole house: 1 = somebody is pulling at it, 2 = carried away
};

struct Stop { float s; int lot; int side; V3 pos; float yaw; };

enum class PropKind : int { Tree, Pine, Lamp, Hydrant, Bush, Cone, Sign, Flowers, Car, Rock, Gate, DumpHill, Puddle, Mailpost, Leaf, Barrier, Crate, Shed,
  // place scenery (render/place_props.cpp)
  Palm, Parasol, Lifeguard, Boat, HayStack, Windmill, Rail, Silo, SnowPine, Snowman, SkiRack, Stall, Neon, Awning, TramPole, Bunting,
  BeachDeco, Kiosk, Pier,   // beach: small seaside things (variant), the ice-cream kiosk, the pier
  CityBit,                  // city: planter, bench, bike rack, sandwich board, fountain, vending machine (variant)
  Tractor, Corn, PumpkinPatch, FarmStand, FarmPole,   // farm (render/places/farm_art.cpp)
  COUNT };
struct Prop {
  PropKind kind; V3 pos; float yaw = 0; float scale = 1; Color col{}; int variant = 0;
  float r = 0;        // collision radius (0 = none)
  bool boxed = false; float hx = 0, hz = 0;
  float sway = 0;     // phase
  const char* text = nullptr;
  unsigned char gone = 0;   // "lift anything": 1 = somebody is pulling at it (drawn by uproot_props), 2 = pulled out
};

struct Obstacle { V3 c; float hx, hz, yaw; bool circle; float r; int lot; bool off = false; };   // off: the thing was pulled out

// A patch of ground with its own feel: ice (slippery), mud (slow), sand (a bit slow).
enum class PatchKind : unsigned char { Ice, Mud, Sand };
struct Patch { V3 c; float r; PatchKind k; float yaw = 0; };

struct World {
  Route route;
  Place place = Place::Suburb;
  int seaSide = 0;                  // beach: the side of the road the sea is on (+1 right, -1 left), 0 none
  float seaLat = 26.f;              // beach: lateral distance where the water starts (sand from the pavement to here)
  std::vector<float> crossings;     // city: route progress of the tram crossings
  std::vector<Patch> patches;
  std::vector<Lot> lots;
  std::vector<Stop> stops;
  std::vector<Prop> props;
  std::vector<Obstacle> obstacles;
  float dumpS = 0;
  int shift = 1;
  std::string street;
  void generate(uint64_t seed, int shift, bool smallVariety = false);
  // for the place dressers (sim/places/*.cpp): add a prop (r > 0: it also blocks), remove props (and their blocking circles),
  // and whether a spot is free (no obstacle within margin, not where the truck parks)
  int addProp(PropKind k, V3 pos, float r = 0, float scale = 1, Color col = Color{255, 255, 255, 255}, int variant = 0, float yaw = 0);
  void removePropsIf(const std::function<bool(const Prop&)>& f);
  bool clearAt(V3 p, float margin = 0) const;
  // push a circle out of obstacles; returns true if collided (normal out param).
  bool resolveCircle(V3& pos, float r, V3* normal = nullptr) const;
  bool pointInObstacle(V3 p, float margin = 0) const;
  bool segmentHitsObstacle(V3 a, V3 b, float margin = 0) const;
};

}  // namespace cc
