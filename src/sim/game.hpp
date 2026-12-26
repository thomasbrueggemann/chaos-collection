#pragma once
// The whole simulation. Independent of rendering and audio; runs on a fixed 60 Hz step.
#include "audio/sfx_ids.hpp"
#include "core/tuning.hpp"
#include "core/util.hpp"
#include "sim/defs.hpp"
#include "sim/gadgets.hpp"
#include "sim/goals.hpp"
#include "sim/minigame.hpp"
#include "sim/phonecall.hpp"
#include "sim/place.hpp"
#include "sim/secrets.hpp"
#include "sim/wonders.hpp"
#include "sim/tips.hpp"
#include "sim/uproot.hpp"
#include "sim/world.hpp"
#include "sim/zerog.hpp"
#include <array>
#include <deque>
#include <map>
#include <memory>
#include <cstdlib>
#include <source_location>
#include <string>
#include <string>

namespace cc {

// ---- input frame (shared by pads, keyboard, test bots and the robot buddy) ----
struct PadFrame {
  float sx = 0, sy = 0;   // stick, x right, y up (screen)
  bool a = false, b = false, z = false, l = false, r = false;
  bool cu = false, cd = false, cl = false, cr = false, start = false;
};
enum class Btn : int { A, B, Z, L, R, CU, CD, CL, CR, START, COUNT };
inline bool btnOf(const PadFrame& f, Btn b) {
  switch (b) {
    case Btn::A: return f.a; case Btn::B: return f.b; case Btn::Z: return f.z; case Btn::L: return f.l;
    case Btn::R: return f.r; case Btn::CU: return f.cu; case Btn::CD: return f.cd; case Btn::CL: return f.cl;
    case Btn::CR: return f.cr; case Btn::START: return f.start; default: return false;
  }
}

// ---- events for presentation (consumed by renderer/audio; counted by the headless run) ----
enum class FxKind : int { Smoke, Fire, Spark, Goo, Confetti, Water, Foam, Dust, Star, Feather, Bubble, Glitter, Heart,
  Sweat, Fly, Leaf, Boom, Ring, Zzz, Gas, Firework, Coin, Stink, Ice, Sock, Note, COUNT };
enum class EvKind : int { Sfx, Pop, Fx, Shake, Flash, Beat, Splat };
struct Event {
  EvKind k = EvKind::Sfx;
  int a = 0;            // Sfx id / FxKind / who
  V3 p{}, v{};
  float f = 1, g = 1;   // pitch/count/scale
  Color c{255, 255, 255, 255};
  std::string text;
};

enum class PState : int { Walk, Dive, Tumble, StuckBin, Slurp, Burn, Fly, Cab, Nap, Catapult, Swatting, Tug, Swim };
enum class Seat : int { None, Driver, Shotgun, Step };
enum class Ctl : int { Human, Bot, Buddy, Idle, Away };
enum class Order : int { Follow, Collect, Drive };
enum class Ico : int { None, Hand, Feed, Drop, Throw, Door, Horn, Spray, Wrench, Crush, Arm, Slap, Kick, Pull, Dive, Taunt, Seat, Give, Uproot, Splash, Stroke };

struct PromptSlot { Btn btn = Btn::A; Ico ico = Ico::None; };

struct Player {
  int idx = 0;
  Ctl ctl = Ctl::Idle;
  int dev = -1;
  int ch = 0, col = 0;
  bool kid = false;
  bool joined = false;
  std::string name;
  PadFrame in, prev;
  V3 pos{}, vel{};
  float yaw = 0, visYaw = 0;
  PState st = PState::Walk;
  float stT = 0;
  Seat seat = Seat::None;
  int held = -1;
  bool charging = false; float charge = 0;
  float diveCd = 0, bonkCd = 0, sprayCd = 0, whackCd = 0, tauntCd = 0, hornCd = 0, armCd = 0, grabCd = 0;
  float burn = 0;
  float squash = 0;          // >0 squashed, <0 stretched (decays)
  float walkPh = 0, speedVis = 0, wobble = 0;
  float camYaw = 0, camHold = 0, camZoom = 0;
  float tauntT = 0;          // taunt pose timer
  float sprayT = 0;
  float swing = 0;           // bonk swing anim
  float bubbleT = 0;
  int lastTauntKind = 0;
  int slurpRide = 0;
  V3 slurpOut{};
  float eyeX = 0, eyeY = 0, dizzy = 0;
  float flinch = 0;
  float stuckFree = 0;       // mash timer helper
  float stateLock = 0;
  float catchupT = 0;        // time spent far behind
  float idleT = 0;
  float stepFall = 0;
  float hat = 1;             // 1 = wearing hat/hair prop on, 0 = it flew off
  int dir = 0;               // facing sign for anims
  // stats
  int stolenN = 0, givenBack = 0;     // neighbour rage: things taken / handed back by this player
  int fed = 0, throwsN = 0, tumbles = 0, bonks = 0, honks = 0, burns = 0, slurps = 0, stuckBins = 0, kicks = 0;
  // context prompts for the HUD
  std::array<PromptSlot, 4> prompts{};
  int nPrompts = 0;
  // AI state (buddy and test bots)
  struct Ai {
    int target = -1; float t = 0, think = 0, nap = 0, distract = 0, stuck = 0; V3 lastPos{};
    int mode = 0; float skill = 1; float tapT = 0; float mistake = 0; V3 wander{};
    float greet = 0; int carriedWrong = -1; float cooldown = 0;
    bool wantEnter = false; float orderIcon = 0;
  } ai;
  Order order = Order::Follow;
  float orderT = 0;
  float crTap = 0;
  float peel = 0, sparkle = 0, soak = 0;
  int hintItem = -1;
  float stuckItemT = 0;
  int stuckBin = -1;
  float fartCd = 0;
  float sink = 0;            // how far the body is under water (m, beach only: see beachSink)
  float splashCd = 0;
  int bounces = 0; float bounceCd = 0;   // trampoline chain
  float fallTok = 1.f, fallGap = 0, wobbleCd = 0;   // steady feet: a real fall needs a full token (refills in 45 s) and 12 s since the last one
};

enum class IState : int { Rest, Held, Fly, Planted, Stolen };
struct Item {
  bool alive = false;
  ItemId id = ItemId::BinWheelie;
  V3 pos{}, vel{};
  float yaw = 0, pitch = 0, roll = 0, spinY = 0, spinP = 0, spinR = 0;
  IState st = IState::Rest;
  int h1 = -1, h2 = -1;
  int lot = -1;
  float fire = 0, burnT = 0, fuse = 0, fuseT = 0;
  float squash = 0, flash = 0, life = 0;
  int content = -1;           // bin contents index, -1 = none
  int thrownBy = -1; float thrownT = 0; float airT = 0; bool forceFeed = false; V3 feedTarget{};
  int bounces = 0;            // times it has hit the ground or a wall since somebody had it in their hands (boing day's trick shots)
  float scale = 1;
  float grabbedCd = 0;
  bool rolling = false;
  int tint = 0;
  bool owned = true;          // belongs to a resident (complaints on loss)
  bool bonus = false;
  float stealT = 0;
  int pinned = -1;
  bool junk = false;
  float wobbleT = 0;
  // neighbour rage: precious things remember where home is
  bool pTaken = false;       // currently away from the yard (the owner is upset)
  V3 homePos{};
  bool homeSet = false;
  float pAway = 0, pGrace = 0;
};

struct Hv { ItemId id; float fuse; float total; };

enum class TFx : int { Tuba, Boost, Bubbles, Green, Party, Squeak, Frost, Blush, Hiccup, Sneeze, Polka, Foam, Inflate,
  Brakes, Jam, Slip, Hose, Static, Feathers, Sigh, Propane, Fire, Tools, Zapped, COUNT };

enum class Ap : int { Drive, Park, Dump, Done };

struct Truck {
  mutable float pitchVis = 0, pitchV = 0, lastSpeedVis = 0;   // render-only suspension spring: the truck rocks when it stops or lurches (the sim never reads these)
  V3 pos{}; float yaw = 0; float speed = 0; float steer = 0; V3 vel{};
  float stab = tune::STAB_MAX;
  float fire = 0;
  float fill = 0, rumble = 0, heat = 0;
  TruckStyle style;
  int perk = 0;
  int driver = -1, shotgun = -1, step = -1;
  Ap ap = Ap::Drive;
  int nextStop = 0;
  float countdown = 0, waitTotal = 0;
  bool warned = false;
  float s = 0;
  std::array<float, (int)TFx::COUNT> fx{};
  bool panic = false; float panicT = 0; int whacks = 0;
  std::vector<Hv> hv;
  float crushCd = 0, needle = 0, jamT = 0, armT = 0;
  float eyeX = 0, eyeY = 0, blink = 0, bulge = 0, chew = 0, squash = 0, nextBlink = 2, hornT = 0, tilt = 0, bounce = 0;
  float stuckT = 0; V3 stuckRef{}; float recoverT = 0; float recoverSteer = 0;
  bool reachedDump = false; float dumpT = 0;
  float lastProgressS = 0;
  float gasCd = 0; float hornCd = 0;
  float latBlend = 0;
  float waitHold = 0;
  bool exploded = false; float explodeT = 0;
  float slideT = 0;
  float mouth = 0;
  float tummy = 0;       // visual jiggle
  float whackFlash = 0;
  float radioWhack = 0;
  float eyeSpin = 0;
  float wheelSpin = 0;
  float rumbleT = 0;
  float pitchBend = 0;
  int bumperSticker = 0;
  float helpT = 0;
  int tramp = 0;
  float tootT = 0;
  float staticT = 0;
  float fartT = 0;
  int lastDriver = -2;
  float bumpCd = 0, beepT = 0;
};

enum class ActorKind : int { Raccoon, Dog, Goose, Mower, Dino, Bees, Gulls, Cat, Geyser, Sinkhole, Slick, Rocket, Toilet, Wind, Bolt };
struct Actor {
  bool alive = false;
  ActorKind k = ActorKind::Raccoon;
  V3 pos{}, vel{}; float yaw = 0;
  float t = 0, t2 = 0, life = 0;
  int state = 0, target = -1, item = -1, lot = -1;
  float r = 1, hp = 1;
  V3 aux{};
  int hits = 0; float hitCd = 0;   // clear.cpp: tickles, boops and honks so far
};

enum class ResState : int { Idle, Startled, Angry, Cheer, Flee, Dance, Sleep, Attack, Home,
  Chase, Tug, Climb, Ride, Hug, Grumble };
inline bool rageBusy(ResState s) { return s == ResState::Chase || s == ResState::Tug || s == ResState::Climb || s == ResState::Ride || s == ResState::Hug || s == ResState::Grumble; }
struct Resident {
  ResKind kind = ResKind::Bathrobe;
  int lot = 0;
  V3 pos{}, home{}; float yaw = 0;
  ResState st = ResState::Idle; float t = 0, anim = 0, speech = 0;
  float fallen = 0; float look = 0;
  int look2 = 0; Color col{};
  float cd = 0;
  int outfit = 0;
  // ---- neighbour rage ----
  float rage = 0;            // 0 calm .. 3 rampage (continuous; render reads it for eyes, colour, steam)
  float chaseT = 0;          // seconds left of the current rampage
  int thief = -1;            // player being chased
  int claim = -1;            // item in dispute (-1 none)
  float tug = 0.5f;          // tug of war meter: 1 = the crew wins
  float tugT = 0;
  float throwT = 0;          // time to the next throw
  float armT = 0;            // throw wind-up animation (render)
  float stunT = 0;           // dancing / charmed / catching their breath
  float waitT = 0;           // seconds spent fuming with no free chase slot
  float fedT = 0;            // seconds left in which the fed item can still be fetched back
  int fedId = -1; int fedPts = 0; V3 fedHome{};
  float rideT = 0, bangT = 0;
  float chkT = 0; V3 chkPos{}; int stuckN = 0;
  float steamT = 0;
  float cd2 = 0;             // cooldown before the next rampage
  bool mob = false;
  int lastLvl = 0;           // highest rage level announced so far
  float grudgeT = 0;         // seconds left of 'this house was robbed' (three robbed houses at once make a mob)
  float busyT = 0;           // time spent continuously in rage states (invariant: bounded)
};

enum class PKind : int { Slipper, Sponge, Pancake, Laundry, Balloon, Water };
struct Proj {
  bool alive = false;
  PKind k = PKind::Slipper;
  V3 pos{}, vel{};
  float spin = 0, ang = 0, life = 0;
  int owner = -1;
};

struct Bubble {
  int anchor = -1;      // -1 world pos, 0..1 player, 100 truck, 200+ resident, 300+ actor
  V3 pos{};
  std::string text;
  float t = 0, life = 3;
  int icon = 0;         // 0 none, else icon id (order icons etc.)
  Color col{255, 255, 255, 255};
  bool gary = false;
};

struct Beat { float t; int kind; };

enum class Outcome : int { Running, Win, Lose };

struct Medals { int bronze = 0; };

struct GameCfg {
  uint64_t seed = 1;
  int shift = 1;
  int difficulty = 1;   // 0 easy, 1 normal, 2 hard
  float chaos = 1.0f;
  bool solo = false;
  TruckStyle style;
  bool autoCamera = true;
  bool practice = false;  // practice yard: the truck only moves when driven and nothing can be hurt
  float lift = 0.f;       // how keen test bots are on pulling out trees and lamp posts (0 = never)
  float steal = 0.30f;    // how often test bots and the robot buddy go for precious things
  uint64_t secretsFound = 0;   // the secrets book from the saved profile (bit per id): new ones are preferred
  int twist = -1;         // shift twist (goals.cpp), -1 none: tests and headless runs keep none unless asked
  int night = 0;          // 0 a normal shift, n = the n-th night shift (endless extra shifts after the third)
  int startLevel = 1;     // chaos level the shift starts at
  bool minis = false;     // sudden mini games: only the app turns them on, tests and headless runs do without unless asked
  bool zeroG = false;     // this shift hides the DO NOT PRESS button (zerog.hpp): the app decides, rarely
};

struct Stats {
  int binsFed = 0, itemsFed = 0, gnomes = 0, flamingos = 0, farts = 0, burps = 0, honks = 0, fires = 0, eventsFired = 0,
      complaints = 0, tumbles = 0, binHeads = 0, slurps = 0, crushes = 0, perfectCrushes = 0, explosionsAverted = 0,
      catapults = 0, heavyTeam = 0, kicks = 0, tubaToots = 0, extinguished = 0, bonks = 0, truckBumps = 0;
  // neighbour rage
  int thefts = 0, rageStare = 0, rageSteam = 0, rampages = 0, tugs = 0, tugsWon = 0, returns = 0, mobs = 0, hopperRaids = 0, rides = 0,
      slipperHits = 0, charmed = 0, distracted = 0, giveUps = 0, rageBangs = 0;
  float rageDamage = 0;
  int mostWanted = -1; float wantedScore = 0;      // player who annoyed the most
  float politeScore = 0;
  float distance = 0, burnedTime = 0;
  int npcFed = 0, playerFed = 0;
};

// ---- set pieces (setpiece.cpp): big, visible, chain-reacting moments ------------------------------------------------------
enum class SpKind : int { None = -1, Duck, Washer, Burp, Trampoline, Magnet, IceVan, Avalanche, COUNT };
// A patch of street with a property that anything can feel: foam is slippery and puts fires out, a trampoline launches.
enum class ZoneKind : int { Foam, Trampoline, Goo };
struct Zone {
  bool alive = false; bool wet = false;
  ZoneKind k = ZoneKind::Foam;
  V3 pos{};
  float r = 2, age = 0, life = 10, grow = 1;     // grow: 0..1 how much of r is covered right now (render and gameplay)
  float bounce = 0;                              // trampoline: seconds since the last launch (render squash)
  int seed = 0;
};
// A big moving thing (not an Item: too large to grab) following the street or the ground freely.
enum class BigKind : int { Duck, Washer, Van, Scoop, Magnet };
struct Big {
  bool alive = false;
  BigKind k = BigKind::Duck;
  V3 pos{}, vel{};
  float yaw = 0, t = 0, r = 2, h = 3;
  int state = 0;
  float hp = 1, aux = 0, aux2 = 0;
  float hitCd[2] = {0, 0};
  float s = 0, lat = 0, ds = 0;                  // road-bound things: progress along the route, lateral offset, speed
  float squash = 0, spin = 0;
  int lot = -1;
  int att[8] = {-1, -1, -1, -1, -1, -1, -1, -1}; int nAtt = 0;   // magnet: the items stuck to it
};
struct SetPiece {
  SpKind k = SpKind::None;
  float t = 0;                                   // seconds since it started
  int phase = 0;
  V3 at{};
  float len = 30;                                // planned length (director waits for it)
  float aux = 0;
};
struct RecentFed { ItemId id; float t; };

struct Prompt;

struct Game {
  GameCfg cfg;
  World world;
  Rng rng{1};
  float t = 0;
  Outcome outcome = Outcome::Running;
  std::array<Player, 2> pl;
  Truck tr;
  std::vector<Item> items;
  std::vector<Actor> actors;
  std::vector<Resident> res;
  std::vector<Proj> projs;
  bool mobActive = false; float mobT = 0; float maxRageBusy = 0;
  int fedClaimLot = -1;
  std::vector<Bubble> bubbles;
  std::vector<Event> events;
  std::vector<Beat> beats;
  Stats st;
  int score = 0, quota = 0, potential = 0, style = 0;
  bool windowOpen = true;
  float shake = 0;
  float windX = 0, windZ = 0, windT = 0, windPhase = 0;
  float rainFx = 0;
  float lightning = 0;
  float polkaT = 0;
  int nHouses = 0, housesServed = 0;
  float comboT = 0; int combo = 0;
  // director
  float dirT = 0; int dirPhase = 0; float dirPhaseT = 0; float quietT = 0; int activeEvents = 0;
  float lastEventT = -100; int lastEvent = -1;
  float lastBeatT = 0;
  float garyCd = 0, garyIdle = 0;
  float catchupCd = 0;
  float hornSwap = 0;
  bool started = false;
  float introT = 0;
  float endT = 0;
  int medal = 0;
  float stabHist[64]{}; int stabHistN = 0; float stabHistT = 0;
  // invariants
  bool nanFound = false; float maxStuck = 0; bool outOfWorld = false;
  float idleChaosT = 0;
  int eventCount[32]{};
  int solo = 0;
  float staleItemT = 0;
  float sleepersWake = 0;
  float handoverT = 0;
  float rackT[2]{};
  int rackItem[2]{-1, -1};
  std::string lastGary;
  int beatKinds[16]{};
  int ambLastA = -1, ambLastB = -1;
  float stabMin = 100.f;
  float sinceFeed = 0, hungerSay = 0;
  std::map<std::string, float> dmgBy;   // truck damage by cause (balance telemetry)
  // ---- set pieces ----
  std::vector<Zone> zones;
  std::vector<Big> bigs;
  SetPiece sp;
  Rng spRng{1};
  float spNext = 0;                    // seconds until the director may start the next set piece
  int spCount = 0; uint32_t spDone = 0;
  float spQuiet = 0;                   // seconds since the last set piece ended
  float gravScale = 1.f, heliumT = 0;
  float lookT = 0; V3 lookAt{};        // something big started here: the camera may take a short look (renderer's choice)
  std::deque<RecentFed> recentFed;
  // how much of it a player could really see (within 24 m of a human): small events at their start, set pieces over their length
  int evSeenN = 0, evSeenNear = 0; float spLen[8]{}, spSeen[8]{}, evFirstT = -1.f; std::vector<std::pair<float, float>> evDist;
  float hoverT = 0; float fillerWinT = -9.f; int fillerN = 0;   // pop() throttle for the small words during set pieces
  bool spHold = false; float spHoldT = 0;       // a set piece is due: the small-event director waits so the stage is clear
  int spStats[8]{}; std::vector<std::pair<float, int>> spLog;   // (time, SpKind) of every set piece that started
  float burpWarn = 0;
  bool setPieceActive() const { return sp.k != SpKind::None; }
  float gravity() const { return zg.on ? 0.f : 22.f * gravScale; }
  float slipAt(V3 p) const;            // 0 normal grip .. 1 ice
  void updateSetPieces(float dt);
  void startSetPiece(SpKind k);
  void endSetPiece();
  void spDuck(float dt); void spWasher(float dt); void spBurp(float dt); void spTramp(float dt); void spMagnet(float dt); void spVan(float dt); void spAvalanche(float dt);
  bool spLandBounce(Player& p);        // a flying player lands on a trampoline: boing again
  void updateZones(float dt);
  void updateBigs(float dt);
  void spBlast(V3 at, float radius);   // explosions and fires reach the set pieces (pops the duck)
  void spFoamAt(V3 at, float r, float life, bool wet = false);   // wet foam also puts fires out (only the washing machine's)
  bool spHonked(V3 at);

  // ---- lift anything (uproot.cpp) ----
  Uproot up;
  bool uprootInput(Player& p, const PadFrame& in, float dt);   // Walk state: true = the buttons were used for pulling or carrying
  void uprootDrop(Player& p); void uprootFeed(Player& p);
  void updateUproot(float dt);
  void uprootPlace();                                  // parked cars, sheds and street signs
  bool botLift(Player& p, PadFrame& f, float dt);
  bool carryingBig(const Player& p) const; bool pullingBig(const Player& p) const; bool carryingHouse(const Player& p) const;
  bool uprootCollide(Player& p, float dt);      // true: handled (a house carrier walks through everything)
  bool upHuge(const Player& p) const { const int i = up.thing[p.idx]; return i >= 0 && up.things[i].k == UpKind::House; }
  bool upBusy() const; float uprootSpeed(const Player& p) const;
  Secrets sec;                                         // hidden scenes and small surprises (secrets.cpp)
  Wonders won;                                         // little happenings around the players (wonders.cpp)

  // ---- places (place.cpp dispatches to sim/places/<place>.cpp) ----
  PlaceSim plc;
  Place place() const { return world.place; }
  void placeInit(); void placeUpdate(float dt); void placeHonk(int by); void placeFed(const Item& it, int by);
  float placeDrag(V3 p) const; float placeSlip(V3 p) const; float placeTruckCap(float want) const;
  bool placeYard(int lot); void placeEventWeights(float* w) const; bool placeYardItem(Rng& r, ItemId& out) const; float placeSetPieceMul(int kind) const;

  // ---- goals (goals.cpp): hungry dump gate, chaos levels, crew jobs, shift twists ----
  ZeroG zg;                                            // the secret zero gravity mode (zerog.cpp)
  Goals goals;
  GadgetSim gadgets;        // gadgets.cpp: what the connected phone does in the street
  MiniGame mini;            // minigame.cpp: the street stands still while one is on
  void goalsInit(); void goalsUpdate(float dt);
  bool goalsTruck(float dt);                       // true: the truck is in the boot's hands this step (kick sequence), skip normal driving
  void goalsFed(const Item& it, int by);           // feedItem() hook
  int goalsNeed() const;                           // bins the gate wants right now (never more than can still be had)
  int goalsObtainable() const; int goalsFedCount() const;                     // bins fed so far plus bins still around
  float goalsChaosMul() const; int goalsExtraAct() const; float goalsParkMul() const; float goalsGrip() const; float goalsCruiseMul() const; float goalsCatchDist(const Player& p) const;
  bool goalsHeavy(const Item& it) const { return (itemDef(it.id).flags & F_HEAVY) || it.scale > 1.5f; }
  bool goalsJobPossible(int kind) const;
  void goalsStartJob(int kind); void goalsEndJob(bool ok);
  void goalsKickStart(); void goalsKickLand();
  void goalsTwistUpdate(float dt); void goalsJobsUpdate(float dt); void goalsLevelUpdate(float dt); void goalsCount(float dt);
  void goalsGoldenFx(float dt);
  static const char* jobName(int kind);

  // ---- API ----
  void init(const GameCfg& c, const std::array<Player, 2>& players);
  void step(float dt);                       // advance one fixed step
  void setInput(int p, const PadFrame& f) { pl[p].in = f; }
  bool pressed(const Player& p, Btn b) const { return btnOf(p.in, b) && !btnOf(p.prev, b); }
  bool released(const Player& p, Btn b) const { return !btnOf(p.in, b) && btnOf(p.prev, b); }

  // events
  void sfx(Sfx s, V3 at, float pitch = 1, float vol = 1);
  void pop(const std::string& text, V3 at, Color c = Color{255, 230, 60, 255}, float scale = 1);
  void fx(FxKind k, V3 at, float count = 6, V3 vel = V3{0, 2, 0}, Color c = Color{255, 255, 255, 255}, float scale = 1);
  void doShake(float amt) { shake = std::max(shake, amt); }
  void beat(int kind);
  void say(int anchor, const std::string& text, float life = 3.2f, bool gary = false, int icon = 0);
  void gary(Line l, float cd = 0);

  // items
  int spawnItem(ItemId id, V3 pos, V3 vel = V3{0, 0, 0}, int lot = -1);
  void killItem(int i);
  int nearestItem(V3 p, float reach, int self = -1, bool grabbable = true) const;
  V3 hopperPos() const;
  V3 hopperMouth() const;
  V3 hoodPos() const;
  V3 cabDoorPos(int seat) const;

  // helpers for AI and prompts
  Player& P(int i) { return pl[i]; }
  int playersActive() const { return (pl[0].joined ? 1 : 0) + (pl[1].joined ? 1 : 0); }
  float nearestHumanDist(V3 p) const;
  float nearestPlayerDist(V3 p) const;
  V3 truckLocal(V3 l) const { return toWorld(l, tr.pos, tr.yaw); }
  bool truckSolidHit(V3 p, float r, V3* push = nullptr) const;
  bool autoMode() const;
  int teammate(int i) const { return 1 - i; }
  float damageMul() const { return (cfg.difficulty == 0 ? 0.55f : (cfg.difficulty == 2 ? 1.3f : 1.0f)) * shiftK(tune::SHIFT_DAMAGE, cfg.shift); }
  void hurtTruck(float amt, const char* why, V3 at, bool silent = false);
  void ignite(int itemIdx);
  void ignitePlayer(Player& p);
  void igniteTruck(float amt);
  void sprayAt(V3 from, V3 dir, float range, float width, float power, bool foam, int owner);
  void explodeAt(V3 at, float radius, float power, float truckDmg, int fireItems);
  void feedItem(int itemIdx, int by);
  void applyReaction(Reaction r, V3 at, int itemIdx);
  void ejectFromHopper(ItemId id, float speedMul = 1);
  void crush(int by);
  void liftArm(int by);
  void whackEngine(Player& p);
  void honkTruck(int by);
  void befriendGoose(Actor& a);
  using Src = std::source_location;
  void launchPlayer(Player& p, V3 vel, float stun = 0, bool slapstick = true, Src w = Src::current());
  void tumble(Player& p, float time, V3 impulse = V3{0, 0, 0}, const char* sound = nullptr, Src w = Src::current());
  void dropHeld(Player& p, bool soft);
  // measurement only (never read by the simulation): every fall, launch and lost-control second of a player, by cause (file:line of the call)
  // Steady feet: people who steer (a person, or a bot standing in for one) fall for a rare, visible reason; the robot buddy stays clumsy for laughs.
  static bool oldFeet() { static const bool o = std::getenv("CC_OLDFEET") != nullptr; return o; }   // developer knob: the clumsy feet of before, for measuring
  bool steadyFeet(const Player& p) const { return p.ctl != Ctl::Buddy && !oldFeet(); }
  bool canFall(const Player& p) const { return !steadyFeet(p) || tr.exploded || fallForce || (p.fallTok >= 1.f && p.fallGap <= 0.f && p.st != PState::Tumble && p.st != PState::Fly); }
  bool fallForce = false;                           // set by a caller that wants the fall itself (trampoline hops, the finale)
  void wobble(Player& p, V3 impulse);               // what a blocked fall turns into: a squash, a little shove, a funny sound, nothing lost
  void noteFall(const Player& p, const char* kind, const Src& w);
  std::map<std::string, int> fallLog[2];            // [0] players a person (or a bot standing in for one) steers, [1] the robot buddy
  float lostT[2][13]{};                             // seconds per PState
  float slipT[2]{}; int dropsByFall[2]{};
  void enterTruck(Player& p, Seat s);
  void exitTruck(Player& p, bool thrown = false);
  void complain(int lot, const char* at, V3 where, const Item* it = nullptr);
  // neighbour rage (rage.cpp)
  void updateRage(float dt);
  void rageFed(const Item& it, int by);
  void rageLost(int itemIdx);
  bool giveBack(Player& p, int ri);
  int residentNear(V3 p, float r) const;
  void tauntRage(Player& p);
  int chaserOf(const Player& p, float within = 12.f) const;   // resident chasing this player (index) or -1

  // subsystems (implemented in separate files)
  void populate();
  void updatePlayers(float dt);
  void updatePlayer(Player& p, float dt);
  void updateTruck(float dt);
  void updateAutopilot(float dt);
  void updateManualDrive(Player& drv, float dt);
  void updateItems(float dt);
  void updateHopper(float dt);
  void updateFire(float dt);
  void updateChaos(float dt);
  void startEvent(int type);
  void updateActors(float dt);
  void updateResidents(float dt);
  void updateComedy(float dt);
  void updateBubbles(float dt);
  void updateCatchup(float dt);
  void updateStability(float dt);
  void runAI(float dt);
  PadFrame botFrame(Player& p, float dt);
  PadFrame buddyFrame(Player& p, float dt);
  void computePrompts(Player& p);
  void finish(Outcome o);
  void takeOverBuddy(int slot, int dev);
  void handBackToBuddy(int slot);
  void checkInvariants(float dt);
  int resolveGrabTarget(Player& p, float reach);
  Player* partnerHolding(const Player& p, int item);
  void ambientGag();
  V3 lotYardPoint(int lot, float lateral, float along);

  // phone calls (phonecall.cpp); inert until phoneEnable()
  PhoneSim phone;
  void phoneEnable(uint32_t usedSituations);           // a phone is ready: characters may ring from now on
  void phoneDisable();                                 // the phone went away (decisions already made stay)
  void phoneUpdate(float dt);
  bool phoneDramatic() const;                          // something exciting is going on: no calls now
  float phoneTimeLeft() const;                         // lower estimate of the seconds until the dump
  bool phoneFits(int sit, Caller& who, AnchorK& ak, int& anchor, int only = -1) const;   // only: this ResKind or nobody
  bool phoneRing(int sit, const CallPlan* plan = nullptr);   // start ringing (director, tests and scripted scenes)
  void phonePlan(float in, bool steady);               // pick the call that rings in `in` seconds
  bool phonePlanFits(AnchorK& ak, int& anchor) const;  // is the planned situation true right now?
  bool phonePlanHopeless() const;                      // it can't come true any more
  void storyWatch(); void storyNote(int key, int fun, const std::string& text);   // story.cpp
  const LostThing* lostOf(Caller who) const;
  void phoneAnswer();                                  // picked up: the world freezes until phoneResolve()
  void phoneResolve(int option, bool missed = false);  // option index, or -1: the character decides alone
  void phoneCancel();                                  // stop ringing without any consequence
  void phoneApply(PhFx f);                             // the consequence itself
  void phoneFed(int lot, V3 at);                       // feedItem() hook
  void phoneExtras(float dt);
  bool phoneAnchorPos(V3& out) const;                  // where the ringing character stands
  int addExtra(ExKind k, ExJob j, V3 pos, int slot);

  // ---- clear tips and counters (tips.cpp, counters.cpp) ----
  ClearState clr;
  void updateClear(float dt);
  void clearTips(float dt);
  void clearCounters(float dt);
  void clearHonk(int by);                              // honkTruck hook: bees and gulls like the note
  void clearHurt(const char* why, float amt);          // hurtTruck hook: remembers the cause
  bool clearJamWhack(int by);                          // crush hook: the jammed crusher takes three whacks
  float clearPanicTime() const;                        // seconds the crew gets to reach the engine
  bool clearProgress(const Actor& a, int& have, int& need) const;
  V3 nearestExtinguisher(V3 from, bool* racked = nullptr) const;
};

constexpr int EVENT_TYPES = 19;
const char* eventName(int t);
std::string summaryJson(const Game& g, const char* mode, float wall);

}  // namespace cc
