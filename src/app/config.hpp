#pragma once
// Saved settings, profile and pad bindings. Plain text so it can be hand-edited and tested.
#include "input/pad.hpp"
#include "sim/defs.hpp"
#include <map>
#include <set>
#include <string>

namespace cc {

struct Config {
  float master = 0.8f, music = 0.6f, sfx = 1.0f;
  int difficulty = 1;                 // 0 easy 1 normal 2 hard
  bool kid[2] = {false, false};
  bool splitVertical = false;         // false = side by side, true = top/bottom
  int lastChar[2] = {0, 1};
  int lastCol[2] = {0, 1};
  TruckStyle style;
  int medals = 0;
  int bestShift = 0;                  // highest shift cleared (0 none)
  int bestScore[SHIFT_COUNT] = {};
  int bestMedal[SHIFT_COUNT] = {};    // 0..3 per shift; `medals` is their sum
  bool placeOpen(int shift) const { return shift <= 1 || (shift <= SHIFT_COUNT && bestScore[shift - 2] >= unlockScore(shift - 1)); }
  bool screenShake = true;
  bool musicOn = true;
  int quality = 2;                    // 0 low .. 3 ultra
  bool qualityAuto = true;            // the game may lower the quality by itself when the frame rate cannot keep up (off once the player picks one)
  int renderScale = 100;              // percent of native resolution (50..200)
  std::set<std::string> practiced;    // pads (and "keyboard") that have been through the practice yard
  bool hinted = false;                // has grabbed, fed and crushed alone once: no more hints
  bool miniOn = true;                 // sudden mini games during a shift
  bool phoneOn = true;                // characters may ring the player's phone
  std::set<int> secrets;              // ids in the secrets book (sim/secrets.hpp): found scenes and surprises
  std::map<std::string, PadProfile> pads;   // by GUID (+ suffix when two pads share one)

  uint64_t secretMask() const { uint64_t m = 0; for (int i : secrets) if (i >= 0 && i < 64) m |= 1ull << i; return m; }
  void recount() { medals = bestMedal[0] + bestMedal[1] + bestMedal[2]; }
  std::string path;                   // file path used by save()
  bool load(const std::string& file);
  bool save() const;
  std::string serialize() const;
  void parse(const std::string& text);
};

std::string defaultConfigDir();

}  // namespace cc
