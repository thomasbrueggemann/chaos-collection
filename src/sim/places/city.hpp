#pragma once
// City place (Neon Night Market): simulation state. Owned by the city level (src/sim/places/city.cpp); the rest of the game only
// sees PlaceSim::city. The tram crosses the street on its own little tracks (World::crossings) every half a minute or so.
#include "core/util.hpp"
#include "sim/world.hpp"
#include <vector>

namespace cc {

// shapes shared by the simulation and the drawing
namespace city {
constexpr int MAXX = 4;              // crossings at most
constexpr float GAUGE = 0.72f;       // half the distance between the rails
constexpr float TRAM_HW = 1.35f;     // tram half width
constexpr float TRAM_LEN = 11.f;     // tram length (front to back)
constexpr float TRAM_H = 3.3f;       // roof height
constexpr float WIRE_Y = 5.7f;       // overhead wire
constexpr float BAR_A = 3.1f;        // the barriers stand this far before / after the rails (along the street)
constexpr float TRACK_END = 95.f;    // how far the rails run into the city on each side
constexpr float SPEED = 10.f;        // cruising speed (m/s)
// shop kinds (Lot::style of a LotKind::Shop)
enum Shop : int { Bakery, Noodles, Toys, Fish, Laundry, Pets, Grocer, Flowers, Music, SHOPS };
}

struct CityCross { V3 o, f, r; float s; };   // centre on the road, along the street, along the rails (+ = the route's right)
inline CityCross cityCross(const World& w, int i) {
  const float s = w.crossings[i]; const float y = w.route.yawAt(s);
  return CityCross{w.route.posAt(s, 0), fwdFromYaw(y), rightOf(y), s};
}
// a point in a crossing's frame: a = along the street (metres from the rails' centre), u = along the rails
inline void cityLocal(const CityCross& c, V3 p, float& a, float& u) { const V3 d{p.x - c.o.x, 0, p.z - c.o.z}; a = d.x * c.f.x + d.z * c.f.z; u = d.x * c.r.x + d.z * c.r.z; }

struct CitySim {
  float t = 0;               // seconds since the shift started
  // ---- the tram (one at a time) ----
  enum St : int { Idle, Run, Hop };
  int st = Idle;
  int cross = -1;            // the crossing it is on
  float dir = 1;             // +1 travels toward the route's right, -1 toward its left
  float u = 0;               // front of the tram along the rails (metres from the street's centre line)
  float y = 0;               // height (only when it hops over a truck parked on the rails)
  float speed = 0;
  float runT = 0;            // seconds since this tram set off
  float waitT = 0;           // seconds stopped for the truck
  float hopU0 = 0, hopLen = 1, hopH = 6;
  bool squealed = false;
  float nextTram = 22.f;     // seconds to the next tram
  float bellT = 0, humT = 0, sparkT = 0, popCd = 0, nudgeCd = 0, bumpCd = 0;
  float barrier[city::MAXX] = {};   // 0 up .. 1 down (animated)
  bool down[city::MAXX] = {};       // the crossing is closed (lights flash, barrier goes down)
  float downT[city::MAXX] = {};     // how long it has been closed
  float lastTram[city::MAXX] = {-99.f, -99.f, -99.f, -99.f};
  float lastEnd = 0.f;
  bool met[city::MAXX] = {};        // the truck has met a tram at this crossing (or is past it)
  int passengers = 0;        // a seed for who is waving from the windows
  // players riding on the soft front bumper
  float carry[2] = {};       // seconds left on the bumper
  float carryA[2] = {};      // where on the bumper
  float immune[2] = {};
  // ---- numbers for tests and the summary ----
  int trams = 0, scoops = 0, nudges = 0, truckStops = 0, hops = 0, waits = 0, bumps = 0;
  float maxDown = 0;         // longest time a crossing stayed closed
  float waitNow = 0, maxWait = 0;   // the autopilot standing at a closed crossing
  int neonFlick = 0;
};

struct Game;
void cityStartTram(Game& g, int crossing, float dir = 0);   // a tram now (tests, previews); dir 0: either way

}  // namespace cc
