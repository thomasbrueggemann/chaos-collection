#include "audio/audio.hpp"
#include "core/util.hpp"
#include <cstdio>
#include <cstring>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <thread>
#ifdef __APPLE__
#include <CoreAudio/CoreAudio.h>
#endif

namespace cc {

// ---- music, engine and limiter: made on the sound card's own thread -----------------------------------------------------------
// Nothing here waits for the game: however long a picture takes, the music goes on. (Streams filled from the main loop ran dry.)
namespace {
constexpr int mixRate() { return 48000; }      // AUDIO_DEVICE_SAMPLE_RATE in CMakeLists.txt
struct Loop { std::vector<float> s; bool loops = true; };
struct Mixer {
  std::vector<Loop> loops;                       // by MusicKind; fixed before the callback is attached
  std::atomic<int> music{-1}; std::atomic<bool> restart{false};
  std::atomic<float> musicVol{0}, musicSpeed{1}, engVol{0}, engSpeed{1};
  std::atomic<float> master{0}, heard{0};        // the volume asked for, and where the sound card is on its way there
  double at = 0, engAt = 0; int cur = -1; float mv = 0, ms = 1, ev = 0, es = 1, gain = 1, out = 0;
  // what the sound card saw (CC_AUDIOLOG prints it)
  std::atomic<long> calls{0}, late{0}, loud{0}, holes{0}; std::atomic<float> worst{0}; std::chrono::steady_clock::time_point last{}; unsigned lastN = 0;
} mix;

float tap(const Loop& l, double& at, float speed) {
  const size_t n = l.s.size(); if (n < 2) return 0;
  if (at >= (double)n) { if (!l.loops) return 0; at = std::fmod(at, (double)n); }
  const size_t i = (size_t)at; const float f = (float)(at - (double)i), a = l.s[i], b = l.s[i + 1 < n ? i + 1 : (l.loops ? 0 : i)];
  at += speed * (double)SAMPLE_RATE / (double)mixRate();
  return a + (b - a) * f;
}

void mixMore(void* data, unsigned frames) {
  float* o = (float*)data;
  const auto now = std::chrono::steady_clock::now();
  if (mix.calls++ > 8) {                         // a gap much longer than what was asked for last time = the listener heard a hole
    const float gap = std::chrono::duration<float>(now - mix.last).count(), had = (float)mix.lastN / (float)mixRate();
    if (gap > had * 2.5f + 0.01f) mix.late++;
    if (gap > mix.worst) mix.worst = gap;
  }
  mix.last = now; mix.lastN = frames;
  const int want = mix.music.load();
  if (want != mix.cur || mix.restart.exchange(false)) { mix.cur = want; mix.at = 0; }
  const float tv = mix.musicVol, ts = mix.musicSpeed, te = mix.engVol, tp = mix.engSpeed, tm = mix.master;
  for (unsigned k = 0; k < frames; k++) {
    mix.mv += (tv - mix.mv) * 0.002f; mix.ms += (ts - mix.ms) * 0.0005f; mix.ev += (te - mix.ev) * 0.002f; mix.es += (tp - mix.es) * 0.001f;
    float add = 0;
    if (mix.cur >= 0) add += tap(mix.loops[(size_t)mix.cur], mix.at, mix.ms) * mix.mv;
    if (mix.ev > 0.0005f) add += tap(mix.loops[(size_t)MusicKind::Engine], mix.engAt, mix.es) * mix.ev;
    float l = o[2 * k] + add, r = o[2 * k + 1] + add;
    // twenty sounds at once would be cut off at the top (crackle): turn everything down quickly and come back slowly
    const float peak = std::max(std::fabs(l), std::fabs(r)) * mix.gain;
    if (peak > 0.92f) { mix.gain *= 0.92f / peak; if (peak > 1.2f) mix.loud++; } else mix.gain += (1.f - mix.gain) * 0.00004f;
    mix.out += clampf(tm - mix.out, -1.f / 2000, 1.f / 240);   // 42 ms from full to nothing, 5 ms back; raylib's own master volume jumps once per block, which clicks
    o[2 * k] = l * mix.gain * mix.out; o[2 * k + 1] = r * mix.gain * mix.out;
  }
  mix.heard = mix.out;
}

#ifdef __APPLE__
// The system's own count of blocks that came too late: the only sure sign of a stutter. It watches whatever output was the default at the start.
OSStatus hole(AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void*) { mix.holes++; return noErr; }
void watchHoles() {
  AudioObjectPropertyAddress a{kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  AudioObjectID dev = 0; UInt32 n = sizeof dev;
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &n, &dev) != noErr) return;
  a.mSelector = kAudioDeviceProcessorOverload;
  AudioObjectAddPropertyListener(dev, &a, hole, nullptr);
}
#else
void watchHoles() {}
#endif
}  // namespace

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
  {                                            // every sound is made now, on all cores, never in the middle of the game
    std::vector<Pcm> pcm(SFX_COUNT); std::atomic<int> at{0}; std::vector<std::thread> pool;
    for (int k = 0; k < 8; k++) pool.emplace_back([&] { for (int i; (i = at++) < (int)SFX_COUNT;) pcm[(size_t)i] = synthSfx((Sfx)i); });
    for (std::thread& th : pool) th.join();
    for (int i = 0; i < (int)SFX_COUNT; i++) if (!pcm[(size_t)i].s.empty()) load(slots_[(size_t)i], pcm[(size_t)i]);
  }
  mix.loops.clear();
  for (int i = 0; i < (int)MusicKind::COUNT; i++) { Pcm p = synthMusic((MusicKind)i); mix.loops.push_back({std::move(p.s), i != (int)MusicKind::Results}); }
  AttachAudioMixedProcessor(mixMore);
  if (std::getenv("CC_AUDIOLOG")) watchHoles();
  applyVolumes();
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
  if (std::getenv("CC_AUDIOLOG")) report();
  for (Slot& s : slots_) {
    for (Sound& a : s.alias) UnloadSoundAlias(a);
    if (s.ok) UnloadSound(s.snd);
  }
  DetachAudioMixedProcessor(mixMore);
  CloseAudioDevice();
  enabled = false;
}

void Audio::report() const {
  std::fprintf(stderr, "audio: %ld blocks, %ld gaps, %ld underruns, longest %.0f ms, %ld overloads softened, %ld sounds\n", mix.calls.load(), mix.late.load(), mix.holes.load(), mix.worst.load() * 1000.f, mix.loud.load(), totalPlayed);
}

void Audio::applyVolumes() {
  if (!enabled) return;
  mix.master = hush_ ? 0.f : master;
}

void Audio::setHush(bool on) {
  if (on == hush_) return;
  hush_ = on; hushDone_ = false; hushWait_ = 0;
  if (!on) stopAll();   // whatever is left belongs to before the call
  applyVolumes();
}

void Audio::stopAll() {
  if (!enabled) return;
  for (Slot& s : slots_) if (s.ok) { StopSound(s.snd); for (Sound& a : s.alias) StopSound(a); }
  mix.musicVol = 0; mix.engVol = 0; mix.music = -1; engineOn_ = false;
  curMusic_ = -1; musicFade_ = 0;                            // music starts afresh afterwards
}

int Audio::sounding() const {
  if (!enabled) return 0;
  int n = 0;
  for (const Slot& s : slots_) if (s.ok) { n += IsSoundPlaying(s.snd); for (const Sound& a : s.alias) n += IsSoundPlaying(a); }
  n += mix.music >= 0 && mix.musicVol > 0; n += mix.engVol > 0;       // what the sound card gets, not what the game asks for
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
  if (IsSoundPlaying(*snd)) {                    // all voices of this sound are busy: never cut one off in the middle, that is a click
    Sound* free = nullptr;
    if (!IsSoundPlaying(s.snd)) free = &s.snd;
    for (Sound& a : s.alias) if (!free && !IsSoundPlaying(a)) free = &a;
    if (!free) return;
    snd = free;
  }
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
  if (hush_) {                                               // the mixer is fading out; stop things only once nobody can hear them being cut
    if (!hushDone_ && (mix.heard <= 0.f || (hushWait_ += dt) >= HUSH)) { stopAll(); hushDone_ = true; }
    return;                                                  // and it stays that way: no music, no engine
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
      curMusic_ = wantMusic_; musicFade_ = 0; mix.music = curMusic_; mix.restart = true;
    }
  } else musicFade_ = std::min(1.f, musicFade_ + dt * 2.f);
  mix.musicVol = curMusic_ >= 0 ? clampf(musicVol * 0.55f * musicFade_ * duck_, 0.f, 1.f) : 0.f;
  mix.musicSpeed = clampf(tempo_, 0.5f, 1.6f);
  mix.engVol = engineOn_ ? clampf(engineVol_ * 0.5f * sfxVol, 0.f, 1.f) : 0.f;
  mix.engSpeed = 0.7f + 1.4f * clampf(engineRpm_, 0.f, 1.f);
}

}  // namespace cc
