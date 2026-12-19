#pragma once
// The practice yard: the real simulation in a small fenced yard, where every player tries each command once (about a minute).
#include "sim/game.hpp"

namespace cc {

enum class PCmd : int { Move, Grab, Feed, Throw, Dive, Spray, Honk, Enter, Gas, Brake, Crush, Lift, Horn, COUNT };
constexpr int PFOOT = (int)PCmd::Enter, PCMDS = (int)PCmd::COUNT;   // commands before PFOOT are on foot, the rest in the truck
Btn practiceBtn(PCmd c);                                            // Move has no button: it is the stick

struct Practice {
  static constexpr float LIMIT = 90.f, PATIENCE = 3.f;
  struct P {
    uint32_t done = 0; bool truck = false, away = false;            // truck: which of the two steps; away: finished, skipped or pad gone
    float idle = 0, move = 0, swap = 0, beat = 0;                   // idle: time since the last tick
    int fed = 0, throwsN = 0;
    bool has(PCmd c) const { return done >> (int)c & 1; }
    bool step(bool t) const { const uint32_t m = t ? ((1u << PCMDS) - (1u << PFOOT)) : (1u << PFOOT) - 1; return (done & m) == m; }
  } p[2];
  struct Hint { PCmd cmd = PCmd::Move; bool stick = false, press = false, hasAt = false; Btn btn = Btn::A; V3 at{}; float reach = 1.5f; };
  float t = 0, overT = 0, awake = 0; int honks = 0; V3 boss{}; bool over = false;

  void start(Game& g, GameCfg cfg, const std::array<Player, 2>& ps);
  void step(Game& g, float dt);                // one simulation step; inputs were set before
  void leave(int i) { p[i].away = true; }      // START, or the pad is gone
  Hint hint(const Game& g, int i) const;       // what to show (and press) for the first command that is still open
  PadFrame bot(const Game& g, int i) const;    // follows the hints: for tests and pictures
 private:
  void tick(Game& g, int i, PCmd c);
};

}  // namespace cc
