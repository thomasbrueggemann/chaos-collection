#pragma once
// State of SPLAT THE MAT: who owns which square of the floor, and the paint buckets that fall from the sky.
#include "core/util.hpp"
namespace cc {
constexpr int MINI_MAT = 17;                   // squares along one side; only those on the round arena count
constexpr float MINI_CELL = 1.1f;
struct MiniBucket { V3 p{}; bool on = false, big = false; float t = 0; };
struct MiniMop { bool on = false; V3 p{}, pp{}; float yaw = 0, t = 0, cd = 0; int by = -1; };      // the cleaning robot; by: whoever has bumped into it, it paints for them a while
struct MiniPaintState {
  MiniMop mop; int wiped = 0;
  unsigned char own[MINI_MAT * MINI_MAT] = {};  // 0 nobody, else runner + 1
  float when[MINI_MAT * MINI_MAT] = {};         // T when it was painted (the picture lets it pop up; a splat spreads outwards)
  MiniBucket b[3]; float next = 0;
  int n[4] = {0, 0, 0, 0}, lead = -1; float leadT = 0, squish[4] = {0, 0, 0, 0};
  bool rush = false;                            // the frenzy at the end
  V3 splat{}; float splatT = -9, splatR = 0; int splatBy = 0;
};
inline V3 miniCell(int k) { return V3{(k % MINI_MAT - MINI_MAT / 2) * MINI_CELL, 0, (k / MINI_MAT - MINI_MAT / 2) * MINI_CELL}; }
inline bool miniCellOn(int k) { return lenXZ(miniCell(k)) < 8.95f; }
}  // namespace cc
