#include "sim/defs.hpp"

namespace cc {

using R = Reaction;
constexpr uint32_t FL = F_FLAM, HV = F_HEAVY, BN = F_BIN, FX = F_FIXED, TL = F_TOOL, RL = F_ROLLS, LT = F_LIGHT, PR = F_PRECIOUS;

static const ItemDef kItemTable[(int)ItemId::COUNT] = {
  //  name                          r     h    mass pts vol  fuse flags       react          sfx            line
  {"Wheelie Bin of Mystery",      0.60f, 1.2f, 2.f, 12, 0.0f, 0, BN | RL,    R::None,       Sfx::Gulp,      "GLORP!"},
  {"Judgy Recycling Bin",         0.60f, 1.2f, 2.f, 14, 0.0f, 0, BN | RL,    R::None,       Sfx::Gulp,      "CLINK!"},
  {"Compost Bin (Don't Look)",    0.60f, 1.2f, 2.f, 14, 0.1f, 0, BN | RL,    R::None,       Sfx::Squelch,   "SQUELCH!"},
  {"Bag of Bags",                 0.55f, 0.9f, 1.f, 8,  0.0f, 0, BN | FL | LT, R::None,    Sfx::Squelch,   "FLUMP!"},
  {"Overflowing Bin",             0.65f, 1.3f, 2.5f, 18, 0.1f, 0, BN | RL,   R::None,       Sfx::Burp,      "BLORP!"},
  {"Empty Bin (Smug)",            0.60f, 1.2f, 1.f, 0,  0.0f, 0, BN | RL | TL, R::None,    Sfx::Gulp,      "PING!"},
  {"Gerald the Gnome",            0.45f, 0.9f, 1.f, 25, 0.0f, 0, FX | PR,         R::Blush,      Sfx::Squeak,    "EEP!"},
  {"Sheila the Flamingo",         0.45f, 1.5f, 1.f, 20, 0.0f, 0, FX | PR,         R::Feathers,   Sfx::GooseHonk, "SQUAWK!"},
  {"Greasy BBQ",                  0.90f, 1.3f, 3.f, 40, 0.3f, 0, FL | PR,         R::FlameOut,   Sfx::FireWhoosh,"WHOOMPF!"},
  {"Mailbox (Has Mail!)",         0.40f, 1.3f, 1.f, 15, 0.0f, 0, FX,         R::Letters,    Sfx::Clang, "SPLONK!"},
  {"Lawnmower (Mostly Works)",    0.80f, 1.0f, 3.f, 50, 0.1f, 0, F_SOLID,    R::Mow,        Sfx::Chomp,     "BRRRRP!"},
  {"Trampoline",                  1.60f, 1.0f, 4.f, 60, 0.0f, 0, HV | PR,         R::Trampoline, Sfx::Boing,     "BOINGGG!"},
  {"Fence Panel",                 0.90f, 1.0f, 1.f, 10, 0.0f, 0, FL | FX,    R::None,       Sfx::Crash,     "CRUNCH!"},
  {"Inflatable Pool",             1.30f, 0.6f, 2.f, 35, 0.0f, 0, LT,         R::Splash,     Sfx::Splash,    "SPLOOSH!"},
  {"Satellite Dish",              0.80f, 1.0f, 2.f, 30, 0.0f, 0, FX | PR,         R::Static,     Sfx::Zap,       "BZZZT!"},
  {"Tuba",                        0.60f, 1.1f, 2.f, 45, 0.0f, 0, PR,        R::Tuba,       Sfx::HornTuba,  "PAAARP!"},
  {"Sofa (Questionable)",         1.30f, 1.0f, 5.f, 70, 0.0f, 0, HV | FL,    R::Sigh,       Sfx::Squelch,   "FWUMPF!"},
  {"Fridge of Regret",            0.90f, 1.9f, 6.f, 80, 0.0f, 0, HV,         R::Frost,      Sfx::Clang,     "BRRR-CLUNK!"},
  {"Out-of-Tune Piano",           1.20f, 1.4f, 8.f, 90, 0.0f, 0, HV,         R::Piano,      Sfx::PianoGliss,"PLINKETY-DONK!"},
  {"Propane Tank",                0.50f, 1.0f, 2.f, 30, 0.6f, 12, 0,         R::Propane,    Sfx::Rumble,    "uh oh..."},
  {"Box of Fireworks",            0.50f, 0.6f, 1.f, 30, 0.5f, 8, FL,         R::Fireworks,  Sfx::FireworkWhistle, "FSSSSS..."},
  {"Car Battery",                 0.45f, 0.5f, 2.f, 20, 0.35f, 10, 0,        R::Zap,        Sfx::Zap,       "ZZZAP!"},
  {"Mystery Barrel",              0.60f, 1.1f, 3.f, 35, 0.5f, 10, 0,         R::Mystery,    Sfx::Rumble,    "???"},
  {"Pot of Chilli Con Carne",     0.55f, 0.6f, 1.f, 20, 0.4f, 0, 0,          R::Gas,        Sfx::FartB,     "PFFFFT!"},
  {"Can of Suspicious Beans",     0.30f, 0.5f, 0.5f, 15, 0.2f, 0, LT,        R::Beans,      Sfx::FartA,     "BRRAAP!"},
  {"Giant Soap",                  0.55f, 0.4f, 1.f, 15, 0.0f, 0, LT,         R::Bubbles,    Sfx::Pop,       "BLOOP!"},
  {"Disco Ball",                  0.55f, 1.0f, 1.f, 40, 0.0f, 0, 0,          R::Party,      Sfx::Cheer,     "DISCO!"},
  {"Giant Rubber Duck",           0.80f, 1.2f, 1.f, 35, 0.0f, 0, LT,         R::Squeak,     Sfx::Squeak,    "SQUEEEK!"},
  {"Garden Hose",                 0.60f, 0.4f, 1.f, 10, 0.0f, 0, LT | TL,    R::Hose,       Sfx::Splash,    "SHHHHH!"},
  {"Bowling Ball",                0.35f, 0.7f, 2.f, 20, 0.0f, 0, RL,         R::Strike,     Sfx::Clang,     "STRIKE!"},
  {"Banana Peel",                 0.35f, 0.2f, 0.3f, 5, 0.0f, 0, LT,         R::Slip,       Sfx::SlideDown, "WHOOPS!"},
  {"Cold Pizza (Day 4)",          0.45f, 0.3f, 0.5f, 10, 0.1f, 0, LT,        R::Yum,        Sfx::Chomp,     "NOM!"},
  {"Toilet Planter",              0.60f, 1.0f, 3.f, 25, 0.0f, 0, 0,          R::Flush,      Sfx::Flush,     "FLUSHHH!"},
  {"Pumpkin (Judging You)",       0.55f, 0.8f, 1.f, 15, 0.0f, 0, RL,         R::Splat,      Sfx::Splat,     "SPLORCH!"},
  {"Skelly Steve (Decor)",        0.50f, 1.7f, 1.f, 25, 0.0f, 0, FX,         R::Rattle,     Sfx::Rattle,    "RATTLE!"},
  {"Scarecrow of Mild Concern",   0.55f, 1.9f, 1.f, 30, 0.0f, 0, FL | FX,    R::Sigh,       Sfx::Squelch,   "FWOOMP!"},
  {"Sad Xmas Tree (Still Up)",    0.70f, 1.8f, 1.f, 20, 0.0f, 0, FL,         R::Sneeze,     Sfx::Sneeze,    "AH-CHOO!"},
  {"Cactus (Do Not Hug)",         0.45f, 1.0f, 1.f, 15, 0.0f, 0, 0,          R::Ouch,       Sfx::Sproing,   "PRICKLE-BOING!"},
  {"Garden Bench",                1.10f, 0.9f, 4.f, 25, 0.0f, 0, FL | HV,    R::Sigh,       Sfx::Crash,     "CRRUNCH!"},
  {"Bird Bath",                   0.70f, 1.2f, 3.f, 20, 0.0f, 0, FX | PR,         R::Birds,      Sfx::Chitter,   "TWEET?!"},
  {"Wheelbarrow",                 0.80f, 0.8f, 2.f, 20, 0.0f, 0, FL,         R::Squeak,     Sfx::Squeak,    "SKREEE!"},
  {"Beach Umbrella",              0.55f, 1.8f, 1.f, 15, 0.0f, 0, FL | LT,    R::Inflate,    Sfx::Whoosh,    "FWOP!"},
  {"Hedge (Very Round)",          0.90f, 1.1f, 2.f, 10, 0.0f, 0, FL | FX,    R::Sneeze,     Sfx::Crash,     "RUSTLE!"},
  {"Inflatable Unicorn",          0.90f, 1.4f, 1.f, 30, 0.0f, 0, LT | PR,         R::Inflate,    Sfx::SlideUp,   "PFFFWEEE!"},
  {"Dad's Mid-Life Bongos",       0.50f, 0.7f, 1.f, 25, 0.0f, 0, PR,        R::Bongo,      Sfx::Bongo,     "BONGO!"},
  {"Trophy of Participation",     0.35f, 0.7f, 1.f, 10, 0.0f, 0, PR,        R::Party,      Sfx::Ding,      "DING!"},
  {"Flower Pot (Nervous)",        0.35f, 0.5f, 0.5f, 5, 0.0f, 0, LT,         R::Sneeze,     Sfx::Crash,     "POT!"},
  {"Fire Extinguisher",           0.30f, 0.8f, 1.f, 0,  0.0f, 0, TL,         R::Foam,       Sfx::Extinguish,"FOOM?!"},
  {"Sprinkler",                   0.40f, 0.5f, 1.f, 8,  0.0f, 0, FX | LT,    R::Splash,     Sfx::Splash,    "TSSST!"},
  {"Sun Lounger",                 1.00f, 0.5f, 2.f, 15, 0.0f, 0, FL,         R::Sigh,       Sfx::Squelch,   "FLOP!"},
  {"Welcome Mat (A Lie)",         0.70f, 0.1f, 0.5f, 6,  0.0f, 0, FL | LT,    R::Slip,       Sfx::Whoosh,    "WIPE YOUR FEET!"},
  {"Kayak (No Water Nearby)",     1.30f, 0.5f, 2.f, 25, 0.0f, 0, FL,         R::Splash,     Sfx::Splash,    "PADDLE!"},
  // place items
  {"Beach Ball (Over-Inflated)",  0.55f, 1.1f, 0.5f, 15, 0.0f, 0, LT | RL,    R::Inflate,    Sfx::Boing,     "BWOING!"},
  {"Prize Sandcastle",            0.70f, 1.0f, 2.f, 35, 0.0f, 0, FX | PR,    R::Splat,      Sfx::Splat,     "SPLUMPH!"},
  {"Surfboard (Never Surfed)",    0.60f, 0.3f, 1.5f, 25, 0.0f, 0, FL,        R::Splash,     Sfx::Splash,    "COWABUNGA!"},
  {"Runaway Hay Bale",            0.90f, 1.2f, 3.f, 30, 0.0f, 0, FL | RL | HV, R::Sneeze,   Sfx::Sneeze,    "HAY-CHOO!"},
  {"Milk Churn (Mostly Milk)",    0.40f, 1.0f, 2.f, 20, 0.0f, 0, RL,         R::Yum,        Sfx::Slurp,     "GLUG GLUG!"},
  {"Snowman (Very Proud)",        0.80f, 1.9f, 3.f, 40, 0.0f, 0, FX | PR,    R::Frost,      Sfx::Squelch,   "BRRRR-FLUMPF!"},
  {"Wooden Sled",                 0.70f, 0.5f, 1.5f, 20, 0.0f, 0, FL,        R::Squeak,     Sfx::SlideDown, "WHEEEE!"},
  {"Crate of Fruit (Ripe-ish)",   0.60f, 0.6f, 1.5f, 20, 0.0f, 0, FL,        R::Yum,        Sfx::Splat,     "SQUISH!"},
  {"Paper Lantern",               0.40f, 0.6f, 0.3f, 15, 0.0f, 0, FL | LT,   R::Party,      Sfx::Pop,       "FWOOP!"},
  {"Message in a Bottle",         0.35f, 0.5f, 0.4f, 40, 0.0f, 0, LT | RL,   R::Letters,    Sfx::Ding,      "YOU'VE GOT MAIL!"},
  {"Grumpy Crab",                 0.40f, 0.4f, 0.6f, 20, 0.0f, 0, LT,        R::Squeak,     Sfx::Squeak,    "SNIP SNAP!"},
};

static_assert(sizeof(kItemTable) / sizeof(kItemTable[0]) == (size_t)ItemId::COUNT, "item table size");
const ItemDef& itemDef(ItemId id) { return kItemTable[(int)id]; }

const BinContent kBinContents[] = {
  {"Fish Heads (Week-Old)", R::Fish, 6},
  {"Pizza Boxes", R::Pizza, 4},
  {"Industrial Glitter", R::Glitter, 8},
  {"One Thousand Odd Socks", R::Socks, 6},
  {"Mystery Slime", R::Slime, 7},
  {"Leftover Confetti", R::Confetti, 5},
  {"A Very Surprised Cat", R::Cat, 10},
  {"Banana Peels (All Of Them)", R::Peel, 4},
  {"Someone's Toolbox", R::Tools, 5},
};
const int kBinContentCount = sizeof(kBinContents) / sizeof(kBinContents[0]);

const char* reactionName(Reaction r) {
  static const char* n[] = {"none", "blush", "feathers", "flameout", "letters", "mow", "trampoline", "splash",
    "static", "tuba", "sigh", "frost", "piano", "fireworks", "zap", "mystery", "gas", "beans", "bubbles", "party",
    "squeak", "hose", "strike", "slip", "yum", "flush", "splat", "rattle", "sneeze", "ouch", "bongo", "foam",
    "inflate", "birds", "propane", "fish", "pizza", "glitter", "socks", "slime", "confetti", "cat", "peel", "tools"};
  int i = (int)r;
  return (i >= 0 && i < (int)(sizeof n / sizeof n[0])) ? n[i] : "?";
}

// ---- Characters -------------------------------------------------------------
// speed, strength, throw, wrench, fireRes, resLove, grab | height girth head belly | skin | hair
static const CharDef kChars[CHAR_COUNT] = {
  {"Big Barb", "Strong as a bin lorry. Slow as one too.",
   0.88f, 1.0f, 0.9f, 1.f, 1.f, 1.f, 1.f,
   1.00f, 1.35f, 1.0f, 1.25f, Color{230, 150, 90, 255}, HairKind::Bun, Color{120, 60, 30, 255},
   0.72f, 0, IdleKind::Flex, false, "FLEXES AT A BIN"},
  {"Skinny Pete Moss", "Fast, flingy, and made of spaghetti.",
   1.16f, 0.15f, 1.55f, 1.f, 1.f, 1.f, 1.f,
   1.30f, 0.72f, 1.05f, 0.7f, Color{110, 200, 90, 255}, HairKind::Tuft, Color{50, 120, 40, 255},
   1.45f, 1, IdleKind::Wobble, true, "WIGGLES LIKE NOODLE"},
  {"Nana Compost", "Wrench wizard. Everyone loves Nana.",
   0.94f, 0.45f, 1.0f, 2.0f, 1.f, 0.4f, 1.f,
   0.88f, 1.05f, 1.1f, 1.0f, Color{245, 200, 160, 255}, HairKind::Curly, Color{235, 235, 245, 255},
   1.15f, 2, IdleKind::Whistle, false, "CLANGS WRENCH SASSILY"},
  {"Sir Reeks-a-Lot", "A knight in bin armour. Flies orbit him.",
   0.92f, 0.6f, 1.0f, 1.f, 0.4f, 1.f, 1.f,
   1.10f, 1.15f, 1.0f, 0.9f, Color{170, 175, 185, 255}, HairKind::Bucket, Color{140, 150, 160, 255},
   0.85f, 3, IdleKind::Scratch, false, "ANNOUNCES HIS ODOUR"},
  {"Gus the Raccoon", "Hi-vis vest. Raccoons ignore him.",
   1.06f, 0.3f, 1.1f, 1.f, 1.f, 1.f, 1.5f,
   0.72f, 0.95f, 1.15f, 0.9f, Color{150, 150, 160, 255}, HairKind::Beanie, Color{60, 60, 70, 255},
   1.6f, 4, IdleKind::Whistle, true, "CHITTERS ANGRILY"},
  {"Disco Dumpster Dave", "Leaves glitter. Calms residents by dancing.",
   1.0f, 0.5f, 1.0f, 1.f, 1.f, 0.7f, 1.f,
   1.15f, 0.95f, 1.0f, 0.8f, Color{120, 80, 55, 255}, HairKind::Afro, Color{30, 20, 20, 255},
   0.95f, 5, IdleKind::Dance, true, "BOOGIES SHAMELESSLY"},
};
const CharDef& charDef(int i) { return kChars[((i % CHAR_COUNT) + CHAR_COUNT) % CHAR_COUNT]; }

const PaintDef kPaints[PAINT_COUNT] = {
  {"Tomato Red", Color{235, 60, 50, 255}}, {"Slime Green", Color{110, 210, 60, 255}},
  {"Banana Yellow", Color{255, 215, 40, 255}}, {"Sky Blue", Color{70, 160, 245, 255}},
  {"Grape Purple", Color{150, 80, 215, 255}}, {"Bubblegum Pink", Color{255, 130, 190, 255}},
  {"Orange Crush", Color{255, 140, 30, 255}}, {"Minty Teal", Color{50, 205, 185, 255}},
  {"Cloud White", Color{245, 245, 250, 255}}, {"Midnight", Color{50, 55, 95, 255}},
};

// ---- Truck parts --------------------------------------------------------------
const PartDef kBodies[BODY_COUNT] = {
  {"Chonky Classic", "Round, proud, full of burps.", 0},
  {"Rocket Cab", "Pointy nose. Goes nowhere faster.", 0},
  {"Boxy Bus", "Tall, wobbly and very square.", 1},
  {"Bathtub Special", "A bathtub on wheels. Why not.", 3},
};
const PartDef kStripes[STRIPE_COUNT] = {
  {"Plain", "Boring but honest.", 0}, {"Racing Stripe", "Fast. Looking.", 0},
  {"Polka Dots", "Oompah ready.", 0}, {"Zigzag", "Lightning in a bin.", 0},
  {"Flames", "Not as ironic as it sounds.", 2},
};
const PartDef kHorns[HORN_COUNT] = {
  {"Classic Honk", "HONK.", 0}, {"Goose", "HONK, but angrier.", 0}, {"Clown Squeeze", "Squeaky bulb.", 0},
  {"Tuba", "PAAARP.", 0}, {"Cow", "MOOOO.", 1}, {"Trombone", "Wah wah wahhh.", 1}, {"Boing", "Springy.", 0},
};
const PartDef kOrnaments[ORN_COUNT] = {
  {"None", "Minimalist.", 0}, {"Giant Duck", "Supervising.", 0}, {"Flamingo", "Pink and judgy.", 0},
  {"Traffic Cone", "Hat for a truck.", 0}, {"Disco Ball", "Spins at night.", 1}, {"Siren Light", "Wee-woo.", 0},
  {"Tiny Flag", "Feels official.", 0}, {"Propeller Hat", "Does nothing. Bravely.", 2},
};
const PartDef kWheels[WHEEL_COUNT] = {
  {"Stock", "Round. Reliable.", 0}, {"Monster", "Huge. Wobbly.", 1}, {"Tiny Clown", "Little tyres, big grin.", 0},
  {"Hubcap Shine", "Gold and shiny.", 0}, {"Donut", "Pink frosted rims.", 2},
};
const PartDef kPerks[PERK_COUNT] = {
  {"None", "Stock hopper. No surprises.", 0},
  {"Turbo Bean Engine", "+Speed, runs hot.", 0},
  {"Padded Bumper", "Bumps bounce softer, top speed lower.", 0},
  {"Mega Hopper", "Eats more, rumbles louder.", 1},
  {"Hose Buddy", "Auto-sprays fires. Also sprays you.", 2},
  {"Magnet Arm", "Pulls bins in. Also your hat.", 2},
};

// ---- Moods ----------------------------------------------------------------------
static const Mood kMoods[SHIFT_COUNT] = {
  {"Maple Street", "Sunny morning. Birds sing. Bins wait. Nothing can go wrong.",
   Color{70, 150, 240, 255}, Color{190, 230, 255, 255}, Color{110, 200, 80, 255}, Color{95, 100, 112, 255},
   Color{150, 170, 215, 255}, Color{255, 244, 215, 255}, Color{190, 225, 250, 255},
   V3{-0.45f, 0.8f, -0.35f}, 0.85f, 0.15f, false, false, false, 10, 25.f, 1.0f, Place::Suburb, false,
   "It is a sunny morning on Maple Street."},
  {"Seagull Bay", "Beach day. Sand in everything. The gulls want your trash. The tide wants everything.",
   Color{55, 140, 235, 255}, Color{205, 238, 255, 255}, Color{150, 205, 95, 255}, Color{100, 104, 115, 255},
   Color{165, 185, 220, 255}, Color{255, 242, 212, 255}, Color{200, 232, 250, 255},
   V3{-0.3f, 0.75f, -0.5f}, 0.95f, 0.35f, false, false, false, 10, 24.f, 1.0f, Place::Beach, false,
   "It is a sunny afternoon at the beach in Seagull Bay, with sand, waves and very greedy seagulls."},
  {"Pumpkin Farm Lane", "Windy autumn on the farm. Cows on the road. Hay bales on the loose.",
   Color{235, 140, 70, 255}, Color{255, 215, 140, 255}, Color{170, 175, 70, 255}, Color{100, 96, 105, 255},
   Color{190, 150, 150, 255}, Color{255, 195, 130, 255}, Color{255, 200, 150, 255},
   V3{-0.7f, 0.45f, -0.4f}, 1.1f, 0.7f, false, false, true, 11, 23.f, 1.0f, Place::Farm, false,
   "It is a windy autumn evening on a farm lane, with cows, hay bales and pumpkins."},
  {"Frostbite Village", "Snowy dusk in the mountains. Icy roads. Snowmen everywhere. Wear mittens.",
   Color{80, 105, 175, 255}, Color{250, 205, 195, 255}, Color{232, 238, 250, 255}, Color{92, 94, 108, 255},
   Color{170, 182, 225, 255}, Color{255, 215, 180, 255}, Color{215, 215, 238, 255},
   V3{-0.6f, 0.4f, -0.45f}, 1.25f, 0.4f, false, false, false, 12, 21.f, 1.0f, Place::Snow, true,
   "It is a snowy evening in Frostbite Village in the mountains, with icy roads and lots of snowmen."},
  {"Neon Night Market", "City night. Market stalls, neon signs and a tram that waits for nobody.",
   Color{30, 22, 75, 255}, Color{150, 80, 140, 255}, Color{70, 74, 82, 255}, Color{62, 62, 74, 255},
   Color{110, 100, 175, 255}, Color{205, 175, 255, 255}, Color{85, 62, 125, 255},
   V3{0.3f, 0.75f, 0.4f}, 1.35f, 0.2f, true, false, false, 13, 20.f, 1.1f, Place::City, false,
   "It is a warm night in the city at the Neon Night Market, with food stalls, neon signs and a tram."},
  {"Thunderstorm Hill", "Spooky. Slippery. Extremely flammable (somehow).",
   Color{25, 25, 70, 255}, Color{75, 70, 130, 255}, Color{40, 95, 70, 255}, Color{55, 58, 80, 255},
   Color{80, 90, 170, 255}, Color{170, 185, 255, 255}, Color{50, 55, 110, 255},
   V3{0.3f, 0.85f, 0.3f}, 1.45f, 0.5f, true, true, false, 14, 18.f, 1.1f, Place::Storm, false,
   "It is a rainy night with a thunderstorm on Thunderstorm Hill."},
};
const Mood& mood(int shift) { return kMoods[std::clamp(shift, 1, SHIFT_COUNT) - 1]; }

// ---- Residents --------------------------------------------------------------------
static const ResDef kRes[(int)ResKind::COUNT] = {
  {"Bob in a Bathrobe", "Sips coffee. Stares at the truck."},
  {"Gladys (Gnome Fan)", "Hugs Gerald. Talks to Gerald."},
  {"Pete, Asleep in a Pool", "ZZZzzz..."},
  {"Yvonne the Yogi", "Balancing on one leg. For now."},
  {"Gary the Griller", "Flips nothing. Proudly."},
  {"Kid With a Kite", "Kite is winning."},
  {"Mr. Binoculars", "Watching. Always watching."},
  {"Grandma Gertrude", "Hugs at the ready."},
};
const ResDef& resDef(ResKind k) { return kRes[(int)k]; }

// ---- Jokes ----------------------------------------------------------------------
static const char* const L_greet[] = {
  "GARY-9000 online. Please mind the smell.", "Good morning, meat-colleagues. Let's make a mess.",
  "I have calculated a 4% chance you'll be useful.", "Bins ahead. Dignity behind."};
static const char* const L_arrive[] = {
  "Stop! Bins! Do the thing!", "Kerb reached. Hop to it, mammals.", "Another house. Another regret.",
  "Collecting begins. Complaining optional.", "Beep beep. Feed me.", "Park mode! Feed me garbage!"};
static const char* const L_leaving[] = {
  "Leaving in 3... 2... ok I'm bored.", "HONK! Last call for trash!", "Keep up or ride the toilet!",
  "I'm leaving. This is not a drill.", "Moving out! Run, little legs!"};
static const char* const L_wait[] = {
  "Waiting. Politely. Ish.", "Take your time. Tick tock.", "I'll just sit here, rusting.",
  "You're being so slow it hurts.", "Nobody's hurrying? Great. Love that."};
static const char* const L_honk[] = {"HONK!", "Beep beep, beans!", "That was my good horn!", "Again! Again!"};
static const char* const L_fed[] = {
  "Mmm! Crunchy!", "Delicious! More!", "That's the stuff.", "Yum. Is that a sock?", "I love my job!",
  "Nailed it. Burp.", "10 out of 10. Would eat again."};
static const char* const L_bad[] = {
  "Ugh. Why.", "That was NOT food.", "My tummy hurts.", "I feel funny.", "I regret everything.", "Blegh!"};
static const char* const L_hurt[] = {
  "OW. That was my face.", "I felt that in my bumper.", "My insurance is crying.", "Careful! I'm sensitive!",
  "Rude!"};
static const char* const L_fire[] = {
  "I'M ON FIRE! This is fine!", "Hot hot HOT! Hose me!", "Smells like victory. And toast.",
  "Somebody extinguish my bottom!"};
static const char* const L_panic[] = {
  "I'M GONNA BLOOOW!", "TUMMY CRITICAL! HIT MY ENGINE!", "RUN TO MY ENGINE! WHACK IT 3 TIMES!",
  "I'm too young to explode!"};
static const char* const L_saved[] = {
  "Phew! You absolute legends.", "I forgive you. Mostly.", "Boop. Back to normal. Ish."};
static const char* const L_win[] = {
  "We made it! I'm so proud. And gassy.", "Dump reached! Nobody exploded. Mostly.", "Shift complete. I need a bath."};
static const char* const L_roast[] = {
  "Is that a gnome? In your arms?", "My nephew drives better. He's a toaster.", "Nice dive. Ten for style.",
  "Did you trip on purpose? Do it again.", "Bin: 1. You: 0.", "You smell like victory. And fish.",
  "Seen worse. Not recently.", "That bin is winning the argument."};
static const char* const L_catch[] = {
  "Falling behind? Here's the Flush-O-Pult!", "Portable toilet taxi inbound!", "Hold your nose. Launching!"};
static const char* const L_slow[] = {"Hello? Anyone? Bueller?", "I could do this faster. I am a truck.", "Time flies when you're garbage."};
static const char* const L_bored[] = {"Counting bins... still one.", "I'm going to sneeze. Stand back.", "Idle. Hungry. Judgy."};
static const char* const L_cheer[] = {"WOOHOO!", "Yeah, baby!", "That's the spirit!"};
static const char* const L_expl[] = {"Tell my bumper I loved it...", "Goodbye cruel dump!", "KABLAM-ish!"};
static const char* const L_rumble[] = {"My tummy is making noises.", "Rumble rumble. Please don't.", "Something's brewing in there."};
static const char* const L_gas[] = {"Excuse me!", "That wasn't me. It was the chilli.", "Pardon my exhaust."};

#define LINES(a) a, (int)(sizeof(a) / sizeof(a[0]))
struct LineSet { const char* const* v; int n; };
static const LineSet kLines[(int)Line::COUNT] = {
  {LINES(L_greet)}, {LINES(L_arrive)}, {LINES(L_leaving)}, {LINES(L_wait)}, {LINES(L_honk)}, {LINES(L_fed)},
  {LINES(L_bad)}, {LINES(L_hurt)}, {LINES(L_fire)}, {LINES(L_panic)}, {LINES(L_saved)}, {LINES(L_win)},
  {LINES(L_roast)}, {LINES(L_catch)}, {LINES(L_slow)}, {LINES(L_bored)}, {LINES(L_cheer)}, {LINES(L_expl)},
  {LINES(L_rumble)}, {LINES(L_gas)}};
const char* garyLine(Line l, Rng& rng) { const LineSet& s = kLines[(int)l]; return s.v[rng.i(s.n)]; }

static const char* const kComplaints[] = {
  "That was my GNOME!", "My lawn!! My beautiful lawn!", "Is that my sofa?!", "I was using that!",
  "WHO eats a mailbox?!", "I'm calling the council!", "That was Grandpa's!", "Not the flamingo!",
  "My roses had names!", "I just bought that!", "Seriously?! Seriously.", "My cat is IN there!",
  "Unbelievable!", "That cost $9!", "Rude! RUDE!", "Hey! That's ART!"};
const char* complaintLine(Rng& rng) { return rng.pick(kComplaints); }

// ---- Neighbour rage ---------------------------------------------------------------
//                       speed throw proj              tug  climb rider gain cool chase  lines
static const RageStyle kRage[(int)ResKind::COUNT] = {
  /* Bathrobe    */ {3.7f, 2.3f, ProjKind::Slipper, 0.20f, false, false, 1.00f, 0.15f, 15.f, "COME BACK HERE, YOU BIN BANDIT!", "Hey! That's MINE!"},
  /* GnomeFan    */ {3.5f, 3.4f, ProjKind::Slipper, 0.30f, true,  false, 1.35f, 0.12f, 15.f, "GERALD! I'M COMING FOR YOU!", "Not GERALD!"},
  /* PoolSleeper */ {3.3f, 2.8f, ProjKind::Balloon, 0.16f, false, false, 0.80f, 0.18f, 14.f, "WHO WOKE ME?! THAT'S MY STUFF!", "mmf... my things?"},
  /* Yoga        */ {3.6f, 2.6f, ProjKind::Sponge,  0.18f, false, true,  0.70f, 0.24f, 13.f, "THIS IS NOT VERY ZEN OF YOU!", "Namaste... NOT!"},
  /* Griller     */ {3.6f, 2.0f, ProjKind::Pancake, 0.24f, true,  false, 1.10f, 0.14f, 15.f, "MY BBQ! MY PANCAKES! MY EVERYTHING!", "Oi! Hands off!"},
  /* Kite        */ {3.9f, 2.5f, ProjKind::Laundry, 0.16f, false, true,  0.90f, 0.16f, 14.f, "MY STUFF IS NOT A KITE!", "Hey, that's mine!"},
  /* Binocular   */ {3.6f, 2.4f, ProjKind::Hose,    0.20f, false, false, 1.30f, 0.14f, 15.f, "I SAW EVERYTHING! GIVE IT BACK!", "I SAW THAT!"},
  /* Grandma     */ {4.3f, 1.6f, ProjKind::Slipper, 0.36f, true,  true,  1.15f, 0.10f, 20.f, "I'LL TELL YOUR MOTHER!", "My things! My precious things!"},
};
const RageStyle& rageStyle(ResKind k) { return kRage[(int)k]; }

static const char* const R_stare[] = {"Hey! Is that mine?", "Put. It. Down.", "Those are MINE!", "I'm WATCHING you!", "Hmm. Suspicious!"};
static const char* const R_steam[] = {"I'M WARNING YOU!", "GRRRRRR!", "Bring. It. BACK.", "You will REGRET this!", "*kettle noises*"};
static const char* const R_rampage[] = {"GIVE IT BAAACK!", "MY SLIPPERS ARE COMING!", "STOP, THIEF!", "COME HERE, YOU SCAMP!", "I HAVE PANCAKES!"};
static const char* const R_thanks[] = {"Aww, thank you, dear!", "All is forgiven!", "A hug? Fine. FINE.", "You're a good bin person!", "Bless you!"};
static const char* const R_mob[] = {"WE WANT OUR STUFF!", "HONK IF YOU HATE GNOME THEFT!", "THE PEOPLE DEMAND GNOMES!", "NO GNOME, NO PEACE!"};
static const char* const R_giveup[] = {"*pant* ...I'll get you... next time...", "*wheeze* ...my knees...", "Fine! KEEP IT! ...no, wait!", "I need a sit down."};
#define RLINES(a) a, (int)(sizeof(a) / sizeof(a[0]))
const char* rageLine(int kind, Rng& rng) {
  static const LineSet sets[] = {{RLINES(R_stare)}, {RLINES(R_steam)}, {RLINES(R_rampage)}, {RLINES(R_thanks)}, {RLINES(R_mob)}, {RLINES(R_giveup)}};
  const LineSet& s = sets[std::clamp(kind, 0, 5)];
  return s.v[rng.i(s.n)];
}

static const char* const kStreets[] = {
  "Wobbly Lane", "Soggy Sock Street", "Mildew Mews", "Gnome Sweet Gnome Way", "Burp Boulevard",
  "Noodle Court", "Flamingo Drive", "Banana Peel Place", "Dump Road"};
const int kStreetCount = sizeof(kStreets) / sizeof(kStreets[0]);
const char* streetName(int i) { return kStreets[((i % kStreetCount) + kStreetCount) % kStreetCount]; }

static const char* const kSigns[] = {
  "BEWARE OF THE GOOSE", "NO SOLICITORS (OR TRUCKS)", "THE JONESES: PROUDLY AVERAGE", "HONK IF YOU LOVE BINS",
  "FOR SALE: ONE GNOME (USED)", "WELCOME (PLEASE GO)", "SMILE! YOU'RE ON NANA'S CAMERA", "KEEP OFF THE GRASS. ALSO THE PATIO.",
  "THIS HOUSE HAS A GOOSE", "MIND THE SOCKS", "EAT MORE PIZZA", "WET PAINT (SINCE 2009)"};
const int kSignCount = sizeof(kSigns) / sizeof(kSigns[0]);
const char* houseSign(int i) { return kSigns[((i % kSignCount) + kSignCount) % kSignCount]; }

static const char* const kStickers[] = {
  "MY OTHER TRUCK IS A BIGGER TRUCK", "HONK IF YOU'RE FULL OF BEANS", "BIN THERE, DUMPED THAT",
  "I BRAKE FOR GNOMES", "CAUTION: LOADS OF FUN", "GARBAGE IS MY JAM"};
const int kStickerCount = sizeof(kStickers) / sizeof(kStickers[0]);
const char* bumperSticker(int i) { return kStickers[((i % kStickerCount) + kStickerCount) % kStickerCount]; }

static const char* const kTitles[] = {
  "Certified Bin Wrangler", "Professional Mess Maker", "Gnome Defender (Failed)", "Chaos Janitors",
  "Slightly Less Disaster", "Truck Whisperers", "Hopper Heroes"};
const char* resultsTitle(Rng& rng) { return rng.pick(kTitles); }

const char* medalName(int m) {
  static const char* n[] = {"No Medal (Participation Sticker)", "Bronze Bin Lid", "Silver Sock", "Golden Gnome"};
  return n[clampf((float)m, 0.f, 3.f) > 0 ? (int)clampf((float)m, 0.f, 3.f) : 0];
}

}  // namespace cc
