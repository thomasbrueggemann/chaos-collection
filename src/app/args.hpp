#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace cc {
struct Args {
  bool headless = false, bots = false, idle = false, solo = false, handover = false, padDebug = false, noAudio = false;
  bool fullscreen = false, windowed = false;
  uint64_t seed = 1;
  int shift = 1, difficulty = 1;
  float seconds = 600.f;
  float chaos = 1.f;
  std::string expect;
  std::string scene;           // title|join|characters|garage|shift|results|wizard|solo
  std::vector<float> shots;
  std::string outDir;
  std::string dumpAudio;
  std::string configDir;
  int width = 1280, height = 720;
  bool vsyncOff = false;
  int hidpi = -1;              // -1 auto (on for the live window, off for screenshots), 0 off, 1 on
  int quality = -1;            // -1 use the saved setting
  int renderScale = -1;        // percent, -1 use the saved setting
  float botSeconds = 0;        // windowed bot run length (exit by itself)
  bool phoneFake = false;      // pretend phone: P picks up, 1-3 choose (bots and headless runs answer by themselves)
  std::string keys;            // hidden runs: a file with scripted keyboard and mouse input (see tests/menus/)
  float bench = 0;             // --bench SECONDS: measure a scene picture by picture in a hidden window
  bool benchPaced = false;     // ... at 60 pictures per second with the sound card running (silently)
  bool practice = false;       // straight into the practice yard
  bool minis = false;          // sudden mini games in bot and headless runs as well
  bool party = false;          // straight into the mini games mode
  int mini = -1;               // --mini N: start with that mini game (the order of MiniKind)
  bool help = false;
  int kid = 0;
  float skill = 0.85f;         // headless bot skill
  float lift = 0.f;            // headless: how keen bots are on pulling out trees and lamp posts
  int twist = -1;              // shift twist for headless runs (-1 none)
  bool zerog = false;          // --zerog: this shift surely hides the DO NOT PRESS button
  float steal = -1.f;          // how often bots take precious things (0 polite .. 1 greedy); -1 default
};
Args parseArgs(int argc, char** argv);
int runHeadless(const Args& a);
int runGame(const Args& a);
int runPadDebug(const Args& a);
int runDumpAudio(const Args& a);
int runCharsPreview(const Args& a);
int runSecretsPreview(const Args& a);
int runWondersPreview(const Args& a);
}  // namespace cc
