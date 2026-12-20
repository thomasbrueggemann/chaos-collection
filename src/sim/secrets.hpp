#pragma once
// Secrets: a little scene hides under about half of the things that can be lifted (tree, bush, lamp, sign, car, shed), and a few
// small surprises stand around the street without lifting anything. Everything is picked by an own random stream per game, so the
// street is different every time. Logic: sim/secrets.cpp, drawing: render/secrets_props.cpp, card + book: ui/secrets_hud.cpp, app/secrets_page.cpp.
#include "core/util.hpp"
#include <cstdint>
#include <vector>

namespace cc {

struct Game; struct Player; struct Prop;

constexpr int SEC_HOLES = 27;                         // scenes that wait in a hole (ids 0..26)
constexpr int SEC_SURP = 10;                          // surprises that stand around (ids 27..36)
constexpr int SEC_COUNT = SEC_HOLES + SEC_SURP;       // the book: ids are saved in the config file, so never renumber
enum SecHost : uint32_t { H_TREE = 1, H_BUSH = 2, H_LAMP = 4, H_SIGN = 8, H_CAR = 16, H_SHED = 32 };
enum class SecAct : int { None, Dance, Item, Heal, Launch, Confetti, Helper, Point, Chest, Portal, Banana };
struct SecDef { const char* title; const char* hint; uint32_t hosts; SecAct act; bool useR; };   // useR: answers to R, else to A
const SecDef& secDef(int id);
const char* secJoke(int id);                        // one line for the book
inline bool secIsHole(int id) { return id >= 0 && id < SEC_HOLES; }

struct SecHole {
  int prop = -1, scene = 0;
  float near = 0;               // 0..1: somebody is close (render: the little people look up and wave)
  float act = -1;               // seconds since it was set off, -1 never
  float hintCd = 3.f, hintT = 0; int hintKind = 0;     // hints while the thing still stands: 0 wiggle, 1 glow, 2 eyes, 3 giggle
  int used = 0; float cd = 0, seen = 0; bool greeted = false;
  float aux = 0;
};
struct SecSurp { int id = 27; V3 pos{}; float yaw = 0, aux = 0; int lot = -1; float near = 0, act = -1, seen = 0, hintCd = 0; int used = 0; bool greeted = false; };
struct SecHelper { bool on = false; V3 from{}, to{}; float t = 0; int pl = 0; };
struct SecCard { int id = -1; bool fresh = false; int n = 0; float t = 0; };

struct Secrets {
  Rng rng{1};
  uint64_t found = 0;                               // the book as it was when the shift began (plus whatever was found since)
  std::vector<SecHole> holes;
  std::vector<int> byProp;                          // world.props index -> index into holes, or -1
  std::vector<SecSurp> surp;
  SecHelper helper[2];
  std::vector<int> fresh;                           // newly found this shift: the app saves them to the config
  SecCard card;
  int use[SEC_COUNT] = {};
  int rolls = 0;                                    // for tests: how many holes were drawn
  bool has(int id) const { return id >= 0 && id < 64 && ((found >> id) & 1ull); }
  int count() const { int n = 0; for (int i = 0; i < SEC_COUNT; i++) n += has(i); return n; }
  int sceneOf(int prop) const { return prop >= 0 && prop < (int)byProp.size() && byProp[prop] >= 0 ? holes[byProp[prop]].scene : -1; }
  const SecHole* holeOf(int prop) const { return prop >= 0 && prop < (int)byProp.size() && byProp[prop] >= 0 ? &holes[byProp[prop]] : nullptr; }
};

void secretsInit(Game& g);                          // after the street and the liftable things are placed
void secretsUpdate(Game& g, float dt);              // each sim step
void secretsUse(Game& g, Player& p);                // players.cpp: before A and R do their usual things (does nothing when they have something to do)
int secretsPrompt(Game& g, Player& p);  // -1 nothing here, 0 A, 1 R: shows the button icon
void secretsFind(Game& g, int id);                  // the book (also used by tests)
float secStage(const Prop& p);                      // radius of the little stage in the hole, in metres
bool secretsNear(const Game& g, int prop, float within);   // a human is within `within` of the thing

}  // namespace cc
