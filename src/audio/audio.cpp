#include "audio/audio.hpp"
#include "core/util.hpp"
#include <cstdio>
#include <cstring>
#include <atomic>
#include <thread>

namespace cc {

static Wave toWave(const Pcm& p, std::vector<short>& store) {
  store.resize(p.s.size());
  for (size_t i = 0; i < p.s.size(); i++) store[i] = (short)std::lround(clampf(p.s[i], -1.f, 1.f) * 32767.f);
  Wave w{};
  w.frameCount = (unsigned)store.size(); w.sampleRate = SAMPLE_RATE; w.sampleSize = 16; w.channels = 1;
  w.data = store.data();
  return w;
}

bool Audio::init(bool enable) {
  enabled = enable;
  if (!enabled) return false;
  InitAudioDevice();
  if (!IsAudioDeviceReady()) { enabled = false; return false; }
  slots_.resize(SFX_COUNT);
  SetAudioStreamBufferSizeDefault(16384);      // a third of a second of music in hand: a slow picture must not be heard
  {                                            // every sound is made now, on all cores, never in the middle of the game
    std::vector<Pcm> pcm(SFX_COUNT); std::atomic<int> at{0}; std::vector<std::thread> pool;
    for (int k = 0; k < 8; k++) pool.emplace_back([&] { for (int i; (i = at++) < (int)SFX_COUNT;) pcm[(size_t)i] = synthSfx((Sfx)i); });
    for (std::thread& th : pool) th.join();
    for (int i = 0; i < (int)SFX_COUNT; i++) if (!pcm[(size_t)i].s.empty()) load(slots_[(size_t)i], pcm[(size_t)i]);
  }
  for (int i = 0; i < (int)MusicKind::COUNT; i++) {
    Pcm p = synthMusic((MusicKind)i);
    music_[i].bytes = wavBytes(p);
    music_[i].m = LoadMusicStreamFromMemory(".wav", music_[i].bytes.data(), (int)music_[i].bytes.size());
    music_[i].ok = music_[i].m.stream.buffer != nullptr;
    music_[i].m.looping = (i != (int)MusicKind::Results);
  }
  SetMasterVolume(master);
  return true;
}

void Audio::load(Slot& s, const Pcm& p) {
  std::vector<short> store;
  Wave w = toWave(p, store);
  s.snd = LoadSoundFromWave(w);
  s.ok = IsSoundValid(s.snd);
  for (int k = 0; k < 3 && s.ok; k++) s.alias.push_back(LoadSoundAlias(s.snd));
}

void Audio::shutdown() {
  if (!enabled) return;
  for (Slot& s : slots_) {
    for (Sound& a : s.alias) UnloadSoundAlias(a);
    if (s.ok) UnloadSound(s.snd);
  }
  for (Mus& m : music_) if (m.ok) UnloadMusicStream(m.m);
  CloseAudioDevice();
  enabled = false;
}

void Audio::applyVolumes() {
  if (!enabled) return;
  SetMasterVolume(master * hushGain_);
}

void Audio::setHush(bool on) {
  if (on == hush_) return;
  hush_ = on;
  if (!on) { stopAll(); hushGain_ = 1.f; applyVolumes(); }   // whatever is left belongs to before the call
}

void Audio::stopAll() {
  if (!enabled) return;
  for (Slot& s : slots_) if (s.ok) { StopSound(s.snd); for (Sound& a : s.alias) StopSound(a); }
  for (Mus& m : music_) if (m.ok && IsMusicStreamPlaying(m.m)) StopMusicStream(m.m);
  curMusic_ = -1; musicFade_ = 0;                            // music starts afresh afterwards
}

int Audio::sounding() const {
  if (!enabled) return 0;
  int n = 0;
  for (const Slot& s : slots_) if (s.ok) { n += IsSoundPlaying(s.snd); for (const Sound& a : s.alias) n += IsSoundPlaying(a); }
  for (const Mus& m : music_) if (m.ok) n += IsMusicStreamPlaying(m.m);
  return n;
}

void Audio::play(Sfx id, float vol, float pitch, float pan) {
  if (!enabled || hush_) return;
  int i = (int)id;
  if (i < 0 || i >= (int)slots_.size()) return;
  Slot& s = slots_[i];
  if (!s.ok && s.alias.empty()) return;
  if (playedThisFrame >= 6 || active_ >= 22) return;
  if (clock_ - s.last < 0.04f) return;   // same sound twice within 40 ms is mush
  s.last = clock_;
  Sound* snd = &s.snd;
  int total = 1 + (int)s.alias.size();
  int pick = s.next++ % total;
  if (pick > 0) snd = &s.alias[pick - 1];
  SetSoundVolume(*snd, clampf(vol * sfxVol, 0.f, 1.f));
  SetSoundPitch(*snd, clampf(pitch, 0.3f, 3.f));
  SetSoundPan(*snd, clampf(pan, 0.f, 1.f));
  PlaySound(*snd);
  playedThisFrame++; totalPlayed++;
}

void Audio::setMusic(int kind, float tempo) { wantMusic_ = kind; tempo_ = tempo; }

void Audio::setEngine(bool on, float rpm01, float vol) { engineOn_ = on; engineRpm_ = rpm01; engineVol_ = vol; }

void Audio::update(float dt) {
  if (!enabled) return;
  clock_ += dt;
  playedThisFrame = 0;
  duck_ = duckTo_ < duck_ ? std::max(duckTo_, duck_ - dt * 4.f) : std::min(duckTo_, duck_ + dt * 2.f);
  if (hush_) {
    if (hushGain_ > 0) { hushGain_ = std::max(0.f, hushGain_ - std::max(dt, 0.001f) / HUSH); applyVolumes(); if (hushGain_ <= 0) stopAll(); }
    if (hushGain_ <= 0) return;                              // and it stays that way: no music, no engine
  }
  // count active voices (cheap: a few dozen sounds)
  active_ = 0;
  for (Slot& s : slots_) {
    if (!s.ok) continue;
    if (IsSoundPlaying(s.snd)) active_++;
    for (Sound& a : s.alias) if (IsSoundPlaying(a)) active_++;
  }
  // music crossfade
  if (!musicOn) wantMusic_ = -1;
  if (wantMusic_ != curMusic_) {
    musicFade_ -= dt * 3.f;
    if (musicFade_ <= 0) {
      if (curMusic_ >= 0 && music_[curMusic_].ok) StopMusicStream(music_[curMusic_].m);
      curMusic_ = wantMusic_; musicFade_ = 0;
      if (curMusic_ >= 0 && music_[curMusic_].ok) { SeekMusicStream(music_[curMusic_].m, 0); PlayMusicStream(music_[curMusic_].m); }
    }
  } else musicFade_ = std::min(1.f, musicFade_ + dt * 2.f);
  if (curMusic_ >= 0 && music_[curMusic_].ok) {
    Music& m = music_[curMusic_].m;
    SetMusicVolume(m, clampf(musicVol * 0.55f * musicFade_ * duck_, 0.f, 1.f));
    SetMusicPitch(m, clampf(tempo_, 0.5f, 1.6f));
    UpdateMusicStream(m);
  }
  // engine loop
  Mus& e = music_[(int)MusicKind::Engine];
  if (e.ok) {
    if (engineOn_ && !IsMusicStreamPlaying(e.m)) PlayMusicStream(e.m);
    if (IsMusicStreamPlaying(e.m)) {
      SetMusicVolume(e.m, engineOn_ ? clampf(engineVol_ * 0.5f * sfxVol, 0.f, 1.f) : 0.f);
      SetMusicPitch(e.m, 0.7f + 1.4f * clampf(engineRpm_, 0.f, 1.f));
      UpdateMusicStream(e.m);
      if (!engineOn_) StopMusicStream(e.m);
    }
  }
}

}  // namespace cc
