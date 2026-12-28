#pragma once
// State of WOBBLY WAFFLES: every tile of the breakfast (plain data only, it is copied with the game). miniStart sets it back to this.
#include "core/util.hpp"
namespace cc {
constexpr int WAFFLE_N = 10, WAFFLES = WAFFLE_N * WAFFLE_N;      // a square grid; the corners outside the round arena stay empty
constexpr float WAFFLE_W = 2.f;                                  // one tile, metres
struct WaffleTile {
  int hp = 0;            // 2 fresh, 1 bitten, 0 about to go (while wob > 0) or gone
  float wob = 0;         // wobbles this much longer, then it drops
  float gone = 0;        // seconds since it dropped, 0: it never did
  float born = 0;        // a new one on its way down from the toaster: seconds until it lies there
  float rest = 0;        // no second bite right after the first
  bool butter = false;   // whoever steps on it flies
  bool solid() const { return born <= 0 && (hp > 0 || wob > 0); }
};
struct MiniWaffleState {
  WaffleTile tile[WAFFLES]; int left = 0;
  int on[4] = {-1, -1, -1, -1};            // the tile everybody stands on, -1 in the air
  float stay[4] = {0, 0, 0, 0}, air[4] = {0, 0, 0, 0}, phew[4] = {0, 0, 0, 0};   // stay: how long on that tile; air: how long over nothing; phew: until the next PHEW
  int saved[4] = {0, 0, 0, 0};             // kid mode: bounced back up this often
  bool slip[4] = {false, false, false, false};   // robots: will miss the next jump
  float crumble = 0; int fresh = 0;        // crumble: until the next tile goes by itself; fresh: portions from the toaster so far
  int fork = -1, forks = 0; float forkT = 0, forkNext = 6.5f;      // the fork: the tile in the middle of the three it wants, seconds until it is there (below 0: it is stuck in them)
};
inline V3 waffleAt(int k) { return V3{(k % WAFFLE_N - (WAFFLE_N - 1) * 0.5f) * WAFFLE_W, 0, (k / WAFFLE_N - (WAFFLE_N - 1) * 0.5f) * WAFFLE_W}; }
inline bool waffleIn(int k) { const V3 p = waffleAt(k); return std::hypot(std::fabs(p.x) - WAFFLE_W * 0.5f, std::fabs(p.z) - WAFFLE_W * 0.5f) < 8.6f; }
inline int waffleOf(V3 p) { const int x = (int)std::floor(p.x / WAFFLE_W + WAFFLE_N * 0.5f), z = (int)std::floor(p.z / WAFFLE_W + WAFFLE_N * 0.5f); return x < 0 || z < 0 || x >= WAFFLE_N || z >= WAFFLE_N ? -1 : z * WAFFLE_N + x; }
}  // namespace cc
