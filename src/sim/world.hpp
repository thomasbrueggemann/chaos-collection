#pragma once
// Procedural street: route polyline, lots/houses, stops, scenery.
#include "core/util.hpp"
#include "sim/defs.hpp"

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

struct Lot {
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

enum class PropKind : int { Tree, Pine, Lamp, Hydrant, Bush, Cone, Sign, Flowers, Car, Rock, Gate, DumpHill, Puddle, Mailpost, Leaf, Barrier, Crate, Shed };
struct Prop {
  PropKind kind; V3 pos; float yaw = 0; float scale = 1; Color col{}; int variant = 0;
  float r = 0;        // collision radius (0 = none)
  bool boxed = false; float hx = 0, hz = 0;
  float sway = 0;     // phase
  const char* text = nullptr;
  unsigned char gone = 0;   // "lift anything": 1 = somebody is pulling at it (drawn by uproot_props), 2 = pulled out
};

struct Obstacle { V3 c; float hx, hz, yaw; bool circle; float r; int lot; bool off = false; };   // off: the thing was pulled out

struct World {
  Route route;
  std::vector<Lot> lots;
  std::vector<Stop> stops;
  std::vector<Prop> props;
  std::vector<Obstacle> obstacles;
  float dumpS = 0;
  int shift = 1;
  std::string street;
  void generate(uint64_t seed, int shift, bool smallVariety = false);
  // push a circle out of obstacles; returns true if collided (normal out param).
  bool resolveCircle(V3& pos, float r, V3* normal = nullptr) const;
  bool pointInObstacle(V3 p, float margin = 0) const;
  bool segmentHitsObstacle(V3 a, V3 b, float margin = 0) const;
};

}  // namespace cc
