#pragma once
// Goofy bean characters: one-piece SDF body, bulging mismatched eyes, mitten hands, tiny uniform.
// One rig serves the crew, the robot buddy, the residents and (eyes) the animals and the truck.
#include "render/gfx.hpp"
#include "sim/defs.hpp"
#include "sim/phonecall.hpp"

namespace cc {

struct Look {
  float height = 1, girth = 1, head = 1, belly = 1;
  Color body{230, 150, 90, 255}, pants{50, 70, 120, 255}, boots{70, 50, 35, 255}, gloves{255, 140, 30, 255};
  Color vest{255, 150, 20, 255}, stripe{235, 240, 245, 255}, hairCol{120, 60, 30, 255}, capCol{255, 150, 20, 255};
  HairKind hair = HairKind::None;
  bool vestOn = true, armor = false, raccoon = false, robe = false, swim = false, mismatch = true, wearsCap = true;
  Color robeCol{255, 255, 255, 255};
  float eyeScale = 1.f;
  int key = 0;        // who it is
};

Look lookForCrew(int ch, int colorIdx);
Look lookForResident(ResKind kind, int variant);

struct Rig {
  bool ok = false;
  int body = -1, vest = -1, stripe = -1, hand = -1, boot = -1, upper = -1, lower = -1, thigh = -1, shin = -1, tail = -1, robe = -1, robeHem = -1, robeCol = -1;
  float H = 1, g = 1, hs = 1;
  float hipY = 0.44f, shoulderY = 0.9f, shoulderX = 0.2f, hipX = 0.1f;
  float L1 = 0.17f, L2 = 0.17f, A1 = 0.19f, A2 = 0.19f;
  float headY = 1.17f, headRx = 0.2f, headRy = 0.26f;
  float mouthZ[5] = {0.17f, 0.18f, 0.186f, 0.18f, 0.17f};   // where the face surface really is at the mouth (head frame), x = -1..1 * 0.075 * hs
};
const Rig& rigFor(Gfx& g, const Look& look);
void prepareRigs(Gfx& g, const std::vector<Look>& all);   // make these bodies now, so that nobody's first appearance holds up the game

struct CharAnim {          // render-side secondary motion (springs); never affects the sim
  V2 pL{}, vL{}, pR{}, vR{};
  V3 lastPos{}, lastVel{};
  float blinkT = 0, blinkNext = 2.f, blinkLate = 0, lagX = 0, lagXv = 0, lagZ = 0, lagZv = 0;
  float armLagL = 0, armLagLv = 0, armLagR = 0, armLagRv = 0;
  float phase = 0, tailPh = 0;
  bool init = false;
  float sq = 0, sqv = 0;   // squash(+)/stretch(-) spring driven by vertical and horizontal acceleration
  float hatX = 0, hatXv = 0, hatZ = 0, hatZv = 0;   // floppy headgear / hair lag
  float bellyJ = 0, bellyV = 0;
  float jiggle = 0;        // extra pupil kick on impact
};

// the silly things a phone can be
enum class PhoneKind : int { Receiver, Banana, Brick, TinCan, Sausage, Shoe, Slice, Dumbbell, Horn, Duck };
void drawPhoneProp(Gfx& g, const Xf& f, PhoneKind k, Color col, float time);   // y = along the handset (ear piece up), -x = toward the ear
void drawHat(Gfx& g, const Xf& head, float hs, float top, Hat h, float time, Color tint);   // head frame as used by drawBean

enum class Arms : int { Hang, Carry, Flail, Up, Spread, Slap, Point, Spray, Fist, Throw, Tug, Flex, Scratch, Limp, Swim };   // Fist: shaking fist overhead; Throw: wind-up; Tug: both hands pulling
struct Pose {
  Xf root;                       // feet position + yaw
  float sx = 1, sy = 1, sz = 1;  // squash/stretch about the feet
  float lean = 0, roll = 0;      // body bend about the hips (rad)
  float legPh = 0, legAmp = 0, knee = 1;
  Arms arms = Arms::Hang; float armPh = 0, armAmp = 1;
  V3 lookWorld{0, 0, 0}; bool hasLook = false;
  float mouth = 0;               // 0 deadpan line .. 1 huge scream
  float smile = 0;
  float blink = -1;              // <0 = use anim
  float dizzy = 0, panic = 0;
  float soot = 0;
  bool headCovered = false;
  float flash = 0;
  float hatOff = 0;              // hat lifted/flew (0 on)
  float sit = 0;                 // 1 = seated (cab)
  float shadowScale = 1;
  float legKick = 0;
  Hat hat = Hat::None; float hatPop = 1; Color hatCol{235, 80, 90, 255};   // silly headwear from a phone decision
  float phone = 0; PhoneKind phoneKind = PhoneKind::Receiver; Color phoneCol{235, 60, 60, 255};   // 1 = right hand holds a phone to the ear
  bool closeup = false;          // full-screen call: wide mouth with teeth and tongue, squeezed cheek
  Color glasses{0, 0, 0, 0};   // close-up: huge round glasses, alpha 0 = none
  float anger = 0;               // 0 calm .. 3 full rampage: narrowed eyes + brows, red face, steam from the ears, shaking, gritted mouth
};

void updateAnim(CharAnim& a, const Pose& p, V3 worldPos, float dt, const Rig& rig);
void drawBean(Gfx& g, const Look& look, const Pose& pose, CharAnim& anim, float time);
// eyes only (truck, animals): two bulging eyes with pupils
void drawEyes(Gfx& g, Xf frame, float radius, float spacing, V2 pupilL, V2 pupilR, float blink, float pupilScale = 0.3f, bool mismatch = true, bool glossy = true, float blinkR = -1.f, float lid = 0.3f, Color lidCol = Color{74, 62, 74, 255}, float seed = 0.f, float time = 0.f);

}  // namespace cc
