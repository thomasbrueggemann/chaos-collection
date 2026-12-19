#pragma once
// Pure (SDL-free) pad binding logic: profiles, capture of the "press X" prompts, evaluation of raw readings.
#include "sim/game.hpp"
#include <string>
#include <vector>

namespace cc {

enum class Logical : int { StickUp, StickDown, StickLeft, StickRight, A, B, Z, L, R, CUp, CDown, CLeft, CRight, Start, COUNT };
constexpr int LOGICAL_COUNT = (int)Logical::COUNT;
const char* logicalName(Logical l);
const char* logicalPrompt(Logical l);   // "Push the stick UP", "Press A" ...

enum class BindKind : int { None, Button, Axis, Hat };
struct Binding {
  BindKind kind = BindKind::None;
  int index = 0;
  int dir = 1;          // axis sign (+1/-1) or hat bitmask
  float rest = 0;       // axis rest value (not always 0)
  float range = 1;      // observed full-throw excursion (N64 sticks do not reach 1.0)
  bool operator==(const Binding& o) const { return kind == o.kind && index == o.index && dir == o.dir; }
};

struct RawPad {
  std::vector<float> axes;       // -1..1
  std::vector<unsigned char> buttons;
  std::vector<unsigned char> hats;
};

struct PadProfile {
  std::string guid;
  std::string name;
  Binding b[LOGICAL_COUNT];
  bool known = false;     // saved or wizard-completed
  bool seeded = false;    // came from an SDL game controller mapping guess
};

// Read one logical control as 0..1
float evalBinding(const Binding& b, const RawPad& raw);
// Turn a raw reading into a game frame (radial dead zone, scaled range)
PadFrame evalProfile(const PadProfile& p, const RawPad& raw, float deadZone = 0.14f);

// ---- capture ----
struct Capture {
  RawPad baseline;
  bool armed = false;
  bool found = false;
  Binding result;
  float peak = 0;
  // Begin listening with the resting state as baseline.
  void arm(const RawPad& rest);
  // Feed a new reading; returns true once a binding has been found and remembered.
  bool feed(const RawPad& now, bool allowAxis = true);
  // After detection: keep sampling the peak throw until the control is released. Returns true when released.
  bool released(const RawPad& now) const;
  void trackPeak(const RawPad& now);
};

// Parse an SDL game controller mapping string and seed what we can for the N64 layout.
PadProfile seedFromMapping(const std::string& guid, const std::string& name, const std::string& mapping, int naxes, int nbuttons, int nhats);
PadProfile defaultGuess(const std::string& guid, const std::string& name, int naxes, int nbuttons, int nhats);

std::string bindingToString(const Binding& b);
bool bindingFromString(const std::string& s, Binding& b);

}  // namespace cc
