#pragma once
// State of MUSICAL TOILETS: where the toilets stand, who sits on them and what the music is up to.
#include "core/util.hpp"
namespace cc {
enum class LooPh : int { Music, Dash, Flush };      // run round / the lids are open / everybody sits, somebody goes down the drain
struct MiniToiletState {
  LooPh ph = LooPh::Music; float t = 0;             // seconds in this phase
  int round = 0, n = 0;                             // n: toilets still in the game, always one too few
  float len = 6, fakeAt = -1, fakeT = 0, sinceFake = 9;      // how long the tune plays; the stutter that means nothing
  V3 p[3]{}; float hop[3] = {0, 0, 0}, lid[3] = {0, 0, 0}, flush[3] = {0, 0, 0}; int by[3] = {-1, -1, -1};   // lid 0 shut .. 1 open
  bool mimic = false; float snap = 0; int bites = 0; bool trick[4] = {false, false, false, false};      // one more toilet, p[n]: it has teeth. snap: seconds since it shut; trick: robots that fall for it
  int seat[4] = {-1, -1, -1, -1}; bool told[4] = {false, false, false, false}, done = false;                 // told: has heard OCCUPIED; done: the loser is gone
  float turn = 0, dir = 1;                          // the toilets' waltz and which way everybody runs
  float brush = 0, brushW = 0, scrub[4] = {0, 0, 0, 0}, wet[4] = {0, 0, 0, 0};    // the big brush that chases dawdlers: angle and speed
  float jets = 0;                                   // how high the fountains are (a picture of ph and fakeT)
  float beat = 0; int note = 0;
  float react[4] = {0, 0, 0, 0}; bool fooled[4] = {false, false, false, false};   // robots
};
}  // namespace cc
