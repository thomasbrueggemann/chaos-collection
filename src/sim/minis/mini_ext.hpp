#pragma once
// How a mini game that lives in a file of its own plugs in (src/sim/minis/<name>.cpp, its look in src/render/minis/<name>.cpp).
// minigame.cpp does the rules card, the countdown, walking, dashing, jumping, bumping, the end and the prizes; the game does the rest.
// All of them are played on the round arena: metres from its middle, seen along +z from above. In MiniIn +x is world +x (which is LEFT on the
// screen) and +y is world +z (away from the camera, up on the screen); hands() has already turned the players' sticks round.
#include "sim/game.hpp"

namespace cc {

struct MiniIn { float x = 0, y = 0; bool a = false, hit = false; };   // hit: A just went down
enum class MiniBtn { Dash, Jump, Own };                              // what A does by itself; Own: nothing, the game looks at in.hit

struct MiniExt {
  const char* id;                                      // --scene mini_<id>
  MiniDef def;                                         // name, rule, hint, what A does (as text), seconds at the most
  MiniBtn a = MiniBtn::Dash;
  float speed = 6.8f, accel = 42.f;                    // metres per second
  bool points = true;                                  // r.score is shown while playing and decides; else see knockout
  bool clock = true;                                   // the big clock counts down def.secs
  bool knockout = false;                               // the last one standing wins: miniKnock() puts somebody out, whoever falls is out
  bool bump = true;                                    // runners push each other
  bool stick = true;                                   // false: there is nothing to steer (rules card)
  void (*start)(Game& g) = nullptr;                    // after everybody has been put on a circle of 5 m, facing the middle
  void (*move)(Game& g, int i, MiniIn& in, float dt) = nullptr;   // before runner i is moved: look at or change what it wants
  void (*step)(Game& g, float dt) = nullptr;           // after everybody has moved
  MiniIn (*robot)(Game& g, int i, float dt) = nullptr; // what a robot does; r.skill 0..1, r.think / r.want / r.lane / r.jump are its memory
  // a race down a track of its own (track = true): r.p.x across (+ is right on the screen), y above the track, z along it; everybody gets a camera
  // of their own, r.done / r.doneT / m.len decide. run does everything in place of walking, at says where a point of the track is in the world
  bool track = false;
  void (*run)(Game& g, float dt) = nullptr;
  V3 (*at)(const Game& g, V3 p, float* yaw) = nullptr;
  bool (*over)(const Game& g) = nullptr;               // finished early? (the clock and the last one standing are taken care of)
};

const MiniExt* miniExt(MiniKind k);                    // null for the first five, which live in minigame.cpp
bool miniPoints(MiniKind k);                           // points that count while playing
bool miniClock(MiniKind k);                            // plays against the clock
bool miniTrack(MiniKind k);                            // first over the finish line
MiniIn miniHands(Game& g, int i, float dt);            // for run: what runner i wants, person, phone or robot
bool miniKnockout(MiniKind k);                         // last one standing

// helpers for the games
void miniGo(const MiniRunner& r, MiniIn& in, V3 to, float slack = 0.3f);        // steer there; nothing within `slack` metres
void miniYelp(Game& g, int i, float pitch = 1.3f);                              // that runner's voice
void miniFall(Game& g, int i);                                                 // drops off the arena; knockout: out, else back under an umbrella
void miniKnock(Game& g, int i, V3 v, const char* word);                        // knockout: out, flying off with speed v and a word
bool miniKid(const Game& g, int i);                                            // that runner plays in kid mode
inline V3 miniAt(const Game& g, int i) { return g.mini.at + g.mini.r[i].p; }    // where to put sounds, words and sparks

extern const MiniExt miniPump, miniWaffle, miniColour, miniChicken, miniPaint, miniToilet, miniGnome, miniSlide;

}  // namespace cc
