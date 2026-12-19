#pragma once
// raylib audio playback of the synthesized sounds: polyphony with a voice cap, music, engine loop.
#include "audio/synth.hpp"
#include "raylib.h"
#include <vector>

namespace cc {

class Audio {
 public:
  bool enabled = false;
  float master = 0.8f, musicVol = 0.6f, sfxVol = 1.f;
  bool musicOn = true;
  bool init(bool enable);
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
  int playedThisFrame = 0;
  long totalPlayed = 0;
  void applyVolumes();

 private:
  struct Slot { Sound snd{}; std::vector<Sound> alias; int next = 0; bool ok = false; float last = -1; };
  std::vector<Slot> slots_;
  struct Mus { Music m{}; std::vector<unsigned char> bytes; bool ok = false; };
  Mus music_[(int)MusicKind::COUNT];
  int curMusic_ = -1, wantMusic_ = -1;
  float musicFade_ = 0, tempo_ = 1;
  float engineVol_ = 0, engineRpm_ = 0; bool engineOn_ = false;
  bool hush_ = false; float hushGain_ = 1.f, duck_ = 1.f, duckTo_ = 1.f;
  void stopAll();
  float clock_ = 0;
  int active_ = 0;
  void load(Slot& s, const Pcm& p);
};

}  // namespace cc
