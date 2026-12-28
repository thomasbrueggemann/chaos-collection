#pragma once
// State of SPLASH DASH: the slide itself (one sample per metre), what floats about on it and who has passed whom.
#include "core/util.hpp"
namespace cc {
constexpr int SLIDE_LEN = 360;                       // metres to the pool
constexpr int SLIDE_N = SLIDE_LEN + 41;
constexpr float SLIDE_HW = 4.1f;                     // how far a ring can go to the side
constexpr float SLIDE_POOL = 2.6f, SLIDE_POOL_R = 14.f, SLIDE_POOL_Z = 13.f;      // the water is so far below the end; radius; its middle is so far behind it
enum class SlideK : int { Boost, Duck, Geyser };
struct SlideThing { SlideK k = SlideK::Boost; float x = 0, z = 0, ph = 0, off = 0; int by = -1; };   // off: a duck that was hit is up in the air for so long
constexpr int SLIDE_THINGS = 40;
struct SlideFrame { V3 p{}, f{0, 0, 1}, r{-1, 0, 0}, n{0, 1, 0}; float yaw = 0, curv = 0, grade = 0; };      // f along, r to the right, n away from the slide
struct MiniSlideState {
  V3 c[SLIDE_N]; float yaw[SLIDE_N], curv[SLIDE_N], grade[SLIDE_N];      // curv > 0 turns left; grade: metres down per metre
  float lip[4] = {0, 0, 0, 0}; int lips = 0;                                // where it suddenly gets steep: everybody takes off
  float loop0 = 0, loop1 = 0;                                                // the corkscrew
  SlideThing th[SLIDE_THINGS]; int things = 0;
  bool ahead[4][4] = {}; float passT[4] = {0, 0, 0, 0};
  float wet[4] = {0, 0, 0, 0};                      // seconds since the big splash
  float wave = -1, waveAt = 150.f; int waves = 0; bool surf[4] = {false, false, false, false};      // the big wave: where its crest is (-1: none) and how far the first one is when it comes
  float draft[4] = {0, 0, 0, 0};
};
SlideFrame slideAt(const MiniSlideState& s, float z);
inline float slideDish(float x) { return 0.07f * x * x; }                       // how much higher the slide is at the sides
}  // namespace cc
