#pragma once
// Static game data: items, reactions, characters, truck parts, moods, jokes.
#include "audio/sfx_ids.hpp"
#include "core/util.hpp"
#include <cstdint>

namespace cc {

enum class Reaction : int {
  None, Blush, Feathers, FlameOut, Letters, Mow, Trampoline, Splash, Static, Tuba, Sigh, Frost, Piano,
  Fireworks, Zap, Mystery, Gas, Beans, Bubbles, Party, Squeak, Hose, Strike, Slip, Yum, Flush, Splat,
  Rattle, Sneeze, Ouch, Bongo, Foam, Inflate, Birds, Propane,
  // bin contents
  Fish, Pizza, Glitter, Socks, Slime, Confetti, Cat, Peel, Tools,
  COUNT
};

enum ItemFlag : uint32_t {
  F_FLAM = 1, F_HEAVY = 2, F_BIN = 4, F_FIXED = 8, F_TOOL = 16, F_ROLLS = 32, F_LIGHT = 64, F_SOLID = 128, F_PRECIOUS = 256
};

enum class ItemId : int {
  BinWheelie, BinRecycle, BinCompost, BinBag, BinOverflow, BinEmpty,
  Gnome, Flamingo, Bbq, Mailbox, Lawnmower, Trampoline, Fence, Pool, Dish, Tuba, Sofa, Fridge, Piano,
  Propane, Fireworks, Battery, Barrel, Chilli, Beans, Soap, Disco, Duck, Hose, Bowling, Banana, Pizza,
  Toilet, Pumpkin, Skeleton, Scarecrow, XmasTree, Cactus, Bench, BirdBath, Wheelbarrow, Umbrella,
  Hedge, Unicorn, Bongos, Trophy, FlowerPot, Extinguisher, Sprinkler, Lounger, Mat, Kayak,
  // place items (drawn in render/places/<place>.cpp)
  BeachBall, Sandcastle, Surfboard, HayBale, MilkChurn, Snowman, Sled, FruitCrate, Lantern,
  Bottle, Crab,   // beach: washed up by the waves
  COUNT
};

struct ItemDef {
  const char* name;
  float r;        // collision / grab radius
  float h;        // height
  float mass;
  int pts;
  float vol;      // adds to hopper rumble when fed (0..1)
  float fuse;     // seconds until it blows inside the hopper (0 = inert)
  uint32_t flags;
  Reaction react;
  Sfx sfx;        // plays when fed
  const char* feedLine;  // comic pop text on feeding
};

const ItemDef& itemDef(ItemId id);
inline const ItemDef& itemDef(int id) { return itemDef((ItemId)id); }
inline bool isPrecious(ItemId id) { return (itemDef(id).flags & F_PRECIOUS) != 0; }
const char* reactionName(Reaction r);

// Bin contents (what spills out when a bin is tipped into the hopper).
struct BinContent { const char* name; Reaction react; int bonus; };
extern const BinContent kBinContents[];
extern const int kBinContentCount;

// ---- Characters -----------------------------------------------------------
enum class HairKind : int { None, Spiky, Bun, Afro, Bucket, Beanie, Mop, Cap, Helmet, Tuft, Tophat, Curly };
enum class IdleKind : int { Stare, Whistle, Wobble, Scratch, Flex, Dance };
struct CharDef {
  const char* name;
  const char* tag;       // one-line description
  float speed, strength, throwMul, wrench, fireResist, resLove, grabMul;
  float height, girth, headSize, belly;   // body proportions (1.0 = baseline)
  Color skin;
  HairKind hair; Color hairCol;
  float pitch;           // voice pitch multiplier
  int voice;             // 0..5, which gibberish voice
  IdleKind idle;
  bool eyesMismatch;
  const char* taunt;
};
constexpr int CHAR_COUNT = 6;
const CharDef& charDef(int i);

struct PaintDef { const char* name; Color c; };
extern const PaintDef kPaints[];
constexpr int PAINT_COUNT = 10;

// ---- Truck customisation --------------------------------------------------
struct PartDef { const char* name; const char* desc; int unlockMedals; };
extern const PartDef kBodies[];    constexpr int BODY_COUNT = 4;
extern const PartDef kStripes[];   constexpr int STRIPE_COUNT = 5;
extern const PartDef kHorns[];     constexpr int HORN_COUNT = 7;
extern const PartDef kOrnaments[]; constexpr int ORN_COUNT = 8;
extern const PartDef kWheels[];    constexpr int WHEEL_COUNT = 5;
extern const PartDef kPerks[];     constexpr int PERK_COUNT = 6;
enum class Perk : int { None, TurboBeans, PaddedBumper, MegaHopper, HoseCannon, MagnetArm };

struct TruckStyle {
  int body = 0, paint = 0, paint2 = 4, stripe = 1, horn = 0, ornament = 0, wheels = 0, perk = 0;
};

// ---- Moods (per-shift look) and places (per-shift street) ---------------------
// Every shift is its own place: the street is built, dressed and played differently (world.cpp, place.cpp, place_props.cpp).
enum class Place : int { Suburb, Beach, Farm, Snow, City, Storm, COUNT };
struct Mood {
  const char* name;
  const char* subtitle;
  Color skyTop, skyHorizon, ground, road, ambient, sun, fog;
  V3 sunDir;
  float chaos;        // director intensity multiplier
  float wind;
  bool night, rain, autumn;
  int houses;
  float waitTime;     // autopilot wait countdown
  float exposure;
  Place place;
  bool snow;
  const char* when;   // one sentence for the phone characters and the story: "It is a sunny morning on Maple Street."
};
const Mood& mood(int shift);   // shift 1..SHIFT_COUNT
constexpr int SHIFT_COUNT = 6;
inline Place placeOf(int shift) { return mood(shift).place; }
// The next place opens once the best score here reaches this (any finished shift counts, made it to the dump or not).
inline int unlockScore(int shift) { return 1000 + 200 * (std::clamp(shift, 1, SHIFT_COUNT) - 1); }
// Old three-step tuning tables (first, middle, last shift) spread over all the shifts.
inline float shiftK(const float (&k)[3], int shift) {
  float t = clampf((float)(shift - 1) / (float)(SHIFT_COUNT - 1), 0.f, 1.f) * 2.f;
  int i = std::min(1, (int)t);
  return k[i] + (k[i + 1] - k[i]) * (t - (float)i);
}

// ---- Residents ------------------------------------------------------------
enum class ResKind : int { Bathrobe, GnomeFan, PoolSleeper, Yoga, Griller, Kite, Binocular, Grandma, COUNT };
struct ResDef { const char* name; const char* idleLine; };
const ResDef& resDef(ResKind k);

// Neighbour rage: each resident type loses their temper in their own silly way.
enum class ProjKind : int { None, Slipper, Sponge, Pancake, Laundry, Balloon, Hose, COUNT };   // all soft and silly
struct RageStyle {
  float speed;        // rampage run speed (m/s); the crew walks at about 5
  float throwCd;      // seconds between throws
  ProjKind proj;
  float tugPull;      // tug-of-war strength (meter units per second)
  bool tickler;       // tickles the truck until it sneezes their thing back out (nobody climbs in)
  bool rider;         // hops on the truck and bangs on it
  float gain;         // how quickly they get cross
  float cool;         // how quickly they calm down (per second)
  float chase;        // rampage length in seconds
  const char* rampageLine;
  const char* grabLine;
};
const RageStyle& rageStyle(ResKind k);
const char* rageLine(int kind, Rng& rng);   // 0 stare, 1 steam, 2 hug/thanks, 3 mob

// ---- Jokes ----------------------------------------------------------------
enum class Line : int {
  Greet, Arrive, Leaving, Waiting, Honk, FedGood, FedBad, Hurt, Fire, Panic, Saved, Win, Roast, Catchup,
  Slow, Bored, Cheer, Explode, Rumble, Gas, COUNT
};
const char* garyLine(Line l, Rng& rng);
const char* complaintLine(Rng& rng);
const char* streetName(int i);
const char* houseSign(int i);
const char* bumperSticker(int i);
const char* resultsTitle(Rng& rng);
extern const int kStreetCount, kSignCount, kStickerCount;

// medals
const char* medalName(int m);

}  // namespace cc
