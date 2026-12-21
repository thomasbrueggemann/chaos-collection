#pragma once
// Playback of the synthesized sounds: polyphony with a voice cap, music, engine loop. One mixer of our own does it all on
// the sound card's thread and never waits for the game. On a Mac it talks to Apple's "default output" directly, which
// follows the TV, the speakers or headphones by itself; a watchdog starts the sound again if it ever stops.
#include "audio/synth.hpp"
#include <string>
#include <vector>

namespace cc {

class Audio {
 public:
  bool enabled = false;
  float master = 0.8f, musicVol = 0.6f, sfxVol = 1.f;
  bool musicOn = true;
  bool init(bool enable, bool card = true);      // card false: everything but the sound card (tests mix by hand)
  static void mixForTest(float* stereo, unsigned frames);
  void shutdown();
  void play(Sfx id, float vol = 1.f, float pitch = 1.f, float pan = 0.5f);
  // music: kind Game/Polka/Menu/Results; tempo 1.0 normal. Safe to call every frame.
  void setMusic(int kind, float tempo = 1.f);
  void silenceMusic() { setMusic(-1); }
  void setEngine(bool on, float rpm01, float vol);
  // A call is on: the character is heard from the phone and from nowhere else. Nothing new starts, whatever is still sounding
  // fades within HUSH seconds and is then stopped for good. Safe to call every frame.
  void setHush(bool on);
  void setDuck(bool on) { duckTo_ = on ? 0.25f : 1.f; }   // it is ringing: music steps back
  bool hushed() const { return hush_; }
  int sounding() const;             // voices, music and engine that are audible right now
  static constexpr float HUSH = 0.1f;
  void update(float dt);
  void report() const;              // gaps the sound card saw (CC_AUDIOLOG)
  std::string logPath;              // set before init: what the sound card did, for when somebody heard trouble
  int playedThisFrame = 0;
  long totalPlayed = 0;
  void applyVolumes();

 private:
  struct Slot { float last = -1; bool ok = false; };
  std::vector<Slot> slots_;
  int curMusic_ = -1, wantMusic_ = -1;
  float musicFade_ = 0, tempo_ = 1;
  float engineVol_ = 0, engineRpm_ = 0; bool engineOn_ = false;
  bool hush_ = false, hushDone_ = false; float hushWait_ = 0, duck_ = 1.f, duckTo_ = 1.f;
  void stopAll();
  float clock_ = 0;
  int active_ = 0;
  // the watchdog (main thread)
  bool open_ = false;
  long seenBlocks_ = 0, seenHoles_ = 0; double quietSince_ = 0, holesSince_ = 0; int restarts_ = 0, bigger_ = 0;
  void watch();
  void note(const char* fmt, ...);
};

}  // namespace cc
