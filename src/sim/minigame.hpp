#pragma once
// Mini games: now and then the street holds its breath (like during a phone call) and the crew competes for half a minute, against each
// other and against two rivals. One is a race along the street itself, the others are played on an inflatable arena floating high above it.
// They own their state and their dice: the shift goes on exactly where it stopped, and nobody can lose anything, only win something.
// A connected phone can steer one of the rivals (see docs/PHONE.md).
#include "core/util.hpp"
#include <string>
#include <vector>
#include "sim/minis/pump.hpp"
#include "sim/minis/waffle.hpp"
#include "sim/minis/colour.hpp"
#include "sim/minis/chicken.hpp"
#include "sim/minis/paint.hpp"
#include "sim/minis/toilet.hpp"
#include "sim/minis/gnome.hpp"
#include "sim/minis/slide.hpp"

namespace cc {

struct Game;
struct PadFrame;

enum class MiniKind : int { Race, Bumper, Rain, Potato, Sausage, Pump, Waffle, Colour, Chicken, Paint, Toilet, Gnome, Slide, COUNT };   // from Pump on: src/sim/minis, see mini_ext.hpp
constexpr int MINI_COUNT = (int)MiniKind::COUNT;
struct MiniDef { const char* name; const char* rule; const char* hint; const char* btn; float secs; };   // btn: what the A button does
const MiniDef& miniDef(MiniKind k);

enum class MiniPh : int { Off, Intro, Count, Play, Finish, Result, Cup };      // Cup: the end of a whole row of games, see MiniParty
enum class MiniItem : int { None, Turbo, Banana, Horn, Bubble };
constexpr int MINI_RUNNERS = 4;              // 0 and 1 the crew, 2 GARY (or whoever holds the phone), 3 Granny
constexpr float MINI_R = 9.5f;               // arena radius
constexpr float MINI_LANE = 4.3f;            // race: the road's usable half width

struct MiniRunner {
  bool on = false;
  V3 p{}, v{}, pp{};                         // arena: metres from its middle; race: x = lateral, y = height, z = metres since the start; pp: last step
  float yaw = 0, pyaw = 0, walk = 0, squash = 0;
  float stun = 0, spin = 0, dashT = 0, dashCd = 0, fall = 0, inv = 0, honk = 0;
  bool back = false;                          // arena: fell off and is now floating down onto it again
  float score = 0; int place = 0; bool out = false, done = false, ready = false; float doneT = 0;
  // race
  float boost = 0, steer = 0; MiniItem item = MiniItem::None; float itemT = 0;
  // bumper: who touched me last
  int hitBy = -1; float hitT = 0;
  // what the robots think
  float think = 0, skill = 0.7f, lane = 0; V3 want{}; bool jump = false;
  bool aPrev = true;
};
enum class MObj : int { Pad, Box, Cone, Banana, Ramp, Puddle, Tyre, Good, Gold, Stink };
struct MiniObj { MObj k = MObj::Pad; V3 p{}; float t = 0, vy = 0, off = 0; int by = -1, look = 0; bool alive = true; };

// what makes the five games in minigame.cpp less predictable
enum class PotatoRule : int { Plain, Ice, Turbo, Twice };
struct MiniTwistState {
  float bubble[MINI_RUNNERS] = {0, 0, 0, 0};                              // race: safe inside a soap bubble for so long
  float big[MINI_RUNNERS] = {0, 0, 0, 0}, pillNext = 6.f; V3 pill{}; bool pillOn = false;      // bumper: GIANT for so long; the pill that does it
  int streak[MINI_RUNNERS] = {0, 0, 0, 0}; float hot[MINI_RUNNERS] = {0, 0, 0, 0};              // rain: good things in a row; everything counts double for so long
  float wind = 0, windNext = 7.f, windA = 0; bool shower = false;
  PotatoRule rule = PotatoRule::Plain; bool iceFirst = false;             // potato: every round has one
  struct Blob { V3 p{}; float t = 0, lies = 0; int id = 0; } blob[3]; float squirt = 6.f; int squirts = 0;      // sausage: mustard on its way down (t seconds left), then on the floor
};

struct MiniPad { float x = 0, y = 0; bool a = false, on = false, tap = false; float age = 99; };   // the phone's stick and button, as last heard

// The mini games mode: no shift, only one mini game after the other. Every place is worth cup points, the last game counts double.
constexpr int PARTY_GAMES = 6;
struct MiniParty {
  bool on = false;
  int n = 0, games = PARTY_GAMES;            // this is game n of so many
  uint32_t mask = 0;                         // played in this cup
  int total[MINI_RUNNERS] = {0, 0, 0, 0}, got[MINI_RUNNERS] = {0, 0, 0, 0}, place[MINI_RUNNERS] = {0, 0, 0, 0};   // got: in the last game; place: in the cup
  bool again = false, leave = false;         // what the crew wants after the last game
  bool last() const { return n >= games; }
};

struct MiniGame {
  MiniKind k = MiniKind::Race; MiniPh ph = MiniPh::Off;
  float t = 0, T = 0, clock = 0;             // seconds in this phase / of play / since the game appeared
  V3 at{};                                   // arena: its middle in the world
  float s0 = 8, len = 330;                   // race: start on the route and length
  float R = MINI_R;                          // arena: radius right now
  MiniRunner r[MINI_RUNNERS];
  std::vector<MiniObj> obj;
  Rng rng{1};
  MiniPad pad; bool phoneNear = false;       // phoneNear: a phone is connected and could join in
  float next = 0;                            // rain: until the next thing falls; potato: pause between rounds
  int holder = -1, round = 0; float fuse = 0, fuse0 = 1, passCd = 0;   // potato
  float ang = 0, omega = 0, flip = 0; int beats = 0;                    // sausage
  float alpha = 1;                           // render: how far between the last two steps
  float firstT = 0; int winner = -1; bool tie = false;
  int gained = 0;                            // stars the crew took home
  float lonely = 0;                          // knockout: seconds since the last of the crew went out
  // the games in src/sim/minis: what each has to remember
  MiniPumpState pump; MiniWaffleState waffle; MiniColourState colour; MiniChickenState chicken; MiniPaintState paint; MiniToiletState toilet; MiniGnomeState gnome; MiniSlideState slide; MiniTwistState twist;
  MiniParty party;
  // director
  float due = 80; int played = 0; uint32_t used = 0; int wins[2] = {0, 0};

  bool on() const { return ph != MiniPh::Off; }
  bool race() const { return on() && k == MiniKind::Race; }
  bool arena() const { return on() && k != MiniKind::Race && k != MiniKind::Slide; }   // everybody in one picture
  bool playing() const { return ph == MiniPh::Play || ph == MiniPh::Finish; }
};

void miniInit(Game& g);
void miniDirector(Game& g, float dt);        // called while the street runs: is it time for one?
bool miniFits(const Game& g);                // nothing dramatic is going on
void miniStart(Game& g, MiniKind k);
void partyBegin(Game& g, uint32_t used, int first = -1);   // the mini games mode: from now on only mini games; used: seen lately; first: this one comes first
void partySkip(Game& g);                     // not this one, please: another one takes its place
void miniStep(Game& g, float dt);            // instead of the street's step
V3 miniWorld(const Game& g, const MiniRunner& r, float alpha, float* yaw = nullptr);   // where that runner is in the world
V3 miniWorldAt(const Game& g, V3 p, float* yaw = nullptr);                             // the same for a point
PadFrame miniRobot(Game& g, int runner);                                               // what a robot would press (staged pictures)
float miniStepY(int place);                  // the cup: how high that place's step is
const char* miniName(const Game& g, int runner);
bool miniHides(const Game& g, V3 at);        // race: is this spot on the track (what stands there is left out of the picture)?

}  // namespace cc
