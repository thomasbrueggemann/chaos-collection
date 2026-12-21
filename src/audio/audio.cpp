#include "audio/audio.hpp"
#include "core/util.hpp"
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <thread>
#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#else
#include "raylib.h"
#endif

namespace cc {

// ---- the mixer: everything that is heard is added up here, on the sound card's own thread -------------------------------------
// The game only drops short orders into a queue. Nothing in here waits for anything: no lock, no allocation, no file. (A sound
// library with a lock shared with the game, which set up the TV itself, once left a TV repeating its last block for good.)
namespace {
constexpr int RATE = 48000, VOICES = 32, PER_SOUND = 4, QUEUE = 256;
constexpr unsigned WANT_FRAMES = 2048;           // 43 ms per block: TVs and projectors stutter with less
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Loop { std::vector<float> s; bool loops = true; };
struct Order { int sfx = -1; float vol = 0, pitch = 1, pan = 0.5f; };   // sfx -1: stop everything
struct Voice { int sfx = -1; double at = 0, step = 1; float l = 0, r = 0; };
struct Mixer {
  std::vector<std::vector<float>> sfx;           // fixed before the sound starts
  std::vector<Loop> loops;                       // by MusicKind; the same
  Order queue[QUEUE]; std::atomic<unsigned> head{0}, tail{0};   // the game writes at head, the mixer reads at tail
  Voice voice[VOICES]; std::atomic<int> playing[VOICES];        // what each voice plays, for the game to count (-1: nothing)
  std::atomic<int> music{-1}; std::atomic<bool> restart{false};
  std::atomic<float> musicVol{0}, musicSpeed{1}, engVol{0}, engSpeed{1};
  std::atomic<float> master{0}, heard{0};        // the volume asked for, and where the sound is on its way there
  double at = 0, engAt = 0; int cur = -1; float mv = 0, ms = 1, ev = 0, es = 1, gain = 1, out = 0;
  // what the sound card saw
  std::atomic<long> calls{0}, late{0}, loud{0}, holes{0}; std::atomic<float> worst{0}; double last = 0; unsigned lastN = 0;
} mix;

float tap(const Loop& l, double& at, float speed) {
  const size_t n = l.s.size(); if (n < 2) return 0;
  if (at >= (double)n) { if (!l.loops) return 0; at = std::fmod(at, (double)n); }
  const size_t i = (size_t)at; const float f = (float)(at - (double)i), a = l.s[i], b = l.s[i + 1 < n ? i + 1 : (l.loops ? 0 : i)];
  at += speed * (double)SAMPLE_RATE / (double)RATE;
  return a + (b - a) * f;
}

bool order(const Order& o) {
  const unsigned h = mix.head.load(std::memory_order_relaxed);
  if (h - mix.tail.load(std::memory_order_acquire) >= QUEUE) return false;
  mix.queue[h % QUEUE] = o;
  mix.head.store(h + 1, std::memory_order_release);
  return true;
}

void start(const Order& o) {
  if (o.sfx < 0) { for (int v = 0; v < VOICES; v++) { mix.voice[v].sfx = -1; mix.playing[v] = -1; } return; }
  if (o.sfx >= (int)mix.sfx.size() || mix.sfx[(size_t)o.sfx].size() < 2) return;
  int same = 0, free = -1;
  for (int v = 0; v < VOICES; v++) { same += mix.voice[v].sfx == o.sfx; if (free < 0 && mix.voice[v].sfx < 0) free = v; }
  if (same >= PER_SOUND || free < 0) return;     // never cut a sound off in the middle: that is a click
  Voice& v = mix.voice[free];
  const float right = clampf(o.pan, 0.f, 1.f), left = 1.f - right;   // sine-like pan law, the same at both sides
  v.sfx = o.sfx; v.at = 0; v.step = o.pitch * (double)SAMPLE_RATE / (double)RATE;
  v.l = o.vol * 0.5f * left * (3.f - left * left); v.r = o.vol * 0.5f * right * (3.f - right * right);
  mix.playing[free] = o.sfx;
}

// adds this block's sound to o (stereo, interleaved)
void render(float* o, unsigned frames) {
  const double t = now();
  if (mix.calls++ > 8) {                         // a gap much longer than the last block = the listener heard a hole
    const float gap = (float)(t - mix.last), had = (float)mix.lastN / (float)RATE;
    if (gap > had * 2.5f + 0.01f) mix.late++;
    if (gap > mix.worst) mix.worst = gap;
  }
  mix.last = t; mix.lastN = frames;
  for (unsigned q = mix.tail.load(std::memory_order_relaxed); q != mix.head.load(std::memory_order_acquire); q++) {
    start(mix.queue[q % QUEUE]);
    mix.tail.store(q + 1, std::memory_order_release);
  }
  for (int n = 0; n < VOICES; n++) {
    Voice& v = mix.voice[n];
    if (v.sfx < 0) continue;
    const std::vector<float>& s = mix.sfx[(size_t)v.sfx];
    const double end = (double)(s.size() - 1);
    unsigned k = 0;
    for (; k < frames && v.at < end; k++) {
      const size_t i = (size_t)v.at; const float f = (float)(v.at - (double)i), x = s[i] + (s[i + 1] - s[i]) * f;
      o[2 * k] += x * v.l; o[2 * k + 1] += x * v.r;
      v.at += v.step;
    }
    if (v.at >= end) { v.sfx = -1; mix.playing[n] = -1; }
  }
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
    mix.out += clampf(tm - mix.out, -1.f / 2000, 1.f / 240);   // 42 ms from full to nothing, 5 ms back: no click either way
    o[2 * k] = l * mix.gain * mix.out; o[2 * k + 1] = r * mix.gain * mix.out;
  }
  mix.heard = mix.out;
}

// ---- the way out ----------------------------------------------------------------------------------------------------------------
#ifdef __APPLE__
AudioComponentInstance unit = nullptr;
AudioObjectID device = 0;
std::atomic<bool> moved{false};                  // the default output changed (TV on or off, headphones, AirPlay)
std::atomic<int> restarting{0};                  // 1: the watchdog's helper thread is at work, 2: it is done, -1: it failed

OSStatus pull(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* list) {
  float* o = (float*)list->mBuffers[0].mData;
  frames = std::min<UInt32>(frames, list->mBuffers[0].mDataByteSize / (2 * sizeof(float)));
  std::memset(o, 0, frames * 2 * sizeof(float));
  render(o, frames);
  return noErr;
}
OSStatus onHole(AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void*) { mix.holes++; return noErr; }
OSStatus onMove(AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void*) { moved = true; return noErr; }

const AudioObjectPropertyAddress OVERLOAD{kAudioDeviceProcessorOverload, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
const AudioObjectPropertyAddress DEFAULT_OUT{kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};

unsigned bufferOf(AudioObjectID dev) {
  AudioObjectPropertyAddress a{kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  UInt32 n = 0, size = sizeof n;
  return AudioObjectGetPropertyData(dev, &a, 0, nullptr, &size, &n) == noErr ? n : 0;
}
// asks for frames per block (within what the device allows); returns what it got
unsigned setBuffer(AudioObjectID dev, unsigned frames) {
  AudioObjectPropertyAddress a{kAudioDevicePropertyBufferFrameSizeRange, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  AudioValueRange range{}; UInt32 size = sizeof range;
  if (AudioObjectGetPropertyData(dev, &a, 0, nullptr, &size, &range) == noErr)
    frames = (unsigned)std::clamp((double)frames, range.mMinimum, range.mMaximum);
  UInt32 n = frames;
  a.mSelector = kAudioDevicePropertyBufferFrameSize;
  AudioObjectSetPropertyData(dev, &a, 0, nullptr, sizeof n, &n);
  return bufferOf(dev);
}
std::string nameOf(AudioObjectID dev) {
  AudioObjectPropertyAddress a{kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  CFStringRef s = nullptr; UInt32 size = sizeof s; char buf[256] = "?";
  if (AudioObjectGetPropertyData(dev, &a, 0, nullptr, &size, &s) == noErr && s) { CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8); CFRelease(s); }
  return buf;
}
double rateOf(AudioObjectID dev) {
  AudioObjectPropertyAddress a{kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  Float64 r = 0; UInt32 size = sizeof r;
  return AudioObjectGetPropertyData(dev, &a, 0, nullptr, &size, &r) == noErr ? r : 0;
}
// the device the output unit is using now; the overload listener moves with it
void follow(unsigned frames) {
  AudioObjectID dev = 0; UInt32 size = sizeof dev;
  if (AudioUnitGetProperty(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, &dev, &size) != noErr || !dev) {
    size = sizeof dev;                           // the default output unit plays to the default output
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &DEFAULT_OUT, 0, nullptr, &size, &dev) != noErr || !dev) return;
  }
  if (dev != device) {
    if (device) AudioObjectRemovePropertyListener(device, &OVERLOAD, onHole, nullptr);
    device = dev;
    AudioObjectAddPropertyListener(device, &OVERLOAD, onHole, nullptr);
  }
  setBuffer(device, frames);
}
bool openUnit() {
  AudioComponentDescription d{kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0};
  AudioComponent c = AudioComponentFindNext(nullptr, &d);
  if (!c || AudioComponentInstanceNew(c, &unit) != noErr) { unit = nullptr; return false; }
  AudioStreamBasicDescription f{};
  f.mSampleRate = RATE; f.mFormatID = kAudioFormatLinearPCM; f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
  f.mFramesPerPacket = 1; f.mChannelsPerFrame = 2; f.mBitsPerChannel = 32; f.mBytesPerFrame = f.mBytesPerPacket = 8;
  UInt32 slice = 16384;                          // any block size the device may choose later is fine (or else nothing is rendered)
  AURenderCallbackStruct cb{pull, nullptr};
  if (AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f) != noErr ||
      AudioUnitSetProperty(unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &slice, sizeof slice) != noErr ||
      AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb) != noErr ||
      AudioUnitInitialize(unit) != noErr) {
    AudioComponentInstanceDispose(unit); unit = nullptr; return false;
  }
  if (AudioOutputUnitStart(unit) != noErr) { AudioUnitUninitialize(unit); AudioComponentInstanceDispose(unit); unit = nullptr; return false; }
  follow(WANT_FRAMES);                           // only a running unit knows its device
  return true;
}
void closeUnit() {
  if (!unit) return;
  AudioOutputUnitStop(unit); AudioUnitUninitialize(unit); AudioComponentInstanceDispose(unit); unit = nullptr;
  if (device) AudioObjectRemovePropertyListener(device, &OVERLOAD, onHole, nullptr);
  device = 0;
}
bool openOutput() {
  if (!openUnit()) return false;
  AudioObjectAddPropertyListener(kAudioObjectSystemObject, &DEFAULT_OUT, onMove, nullptr);
  return true;
}
void closeOutput() { AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &DEFAULT_OUT, onMove, nullptr); closeUnit(); }
#else
void addOn(void* data, unsigned frames) { render((float*)data, frames); }
bool openOutput() {
  InitAudioDevice();
  if (!IsAudioDeviceReady()) return false;
  AttachAudioMixedProcessor(addOn);
  return true;
}
void closeOutput() { DetachAudioMixedProcessor(addOn); CloseAudioDevice(); }
#endif
}  // namespace

void Audio::note(const char* fmt, ...) {
  if (logPath.empty()) return;
  FILE* f = std::fopen(logPath.c_str(), "a");
  if (!f) return;
  std::fprintf(f, "%8.1f s  ", clock_);
  va_list a; va_start(a, fmt); std::vfprintf(f, fmt, a); va_end(a);
  std::fputc('\n', f);
  std::fclose(f);
}

void Audio::mixForTest(float* o, unsigned frames) { std::memset(o, 0, frames * 2 * sizeof(float)); render(o, frames); }

bool Audio::init(bool enable, bool card) {
  enabled = enable;
  if (!enabled) return false;
  slots_.assign(SFX_COUNT, Slot{});
  {                                            // every sound is made now, on all cores, never in the middle of the game
    std::vector<Pcm> pcm(SFX_COUNT); std::atomic<int> at{0}; std::vector<std::thread> pool;
    for (int k = 0; k < 8; k++) pool.emplace_back([&] { for (int i; (i = at++) < (int)SFX_COUNT;) pcm[(size_t)i] = synthSfx((Sfx)i); });
    for (std::thread& th : pool) th.join();
    mix.sfx.assign(SFX_COUNT, {});
    for (int i = 0; i < (int)SFX_COUNT; i++) {
      std::vector<float>& s = mix.sfx[(size_t)i];
      s = std::move(pcm[(size_t)i].s);
      for (float& x : s) x = clampf(x, -1.f, 1.f);
      slots_[(size_t)i].ok = s.size() >= 2;
    }
  }
  mix.loops.clear();
  for (int i = 0; i < (int)MusicKind::COUNT; i++) { Pcm p = synthMusic((MusicKind)i); mix.loops.push_back({std::move(p.s), i != (int)MusicKind::Results}); }
  for (int v = 0; v < VOICES; v++) { mix.voice[v] = Voice{}; mix.playing[v] = -1; }
  if (!logPath.empty()) if (FILE* f = std::fopen(logPath.c_str(), "w")) std::fclose(f);   // one start, one log
  mix.head = mix.tail = 0;
  if (!card) { quietSince_ = 1e30; applyVolumes(); return true; }
  if (!openOutput()) { note("no sound output"); enabled = false; return false; }
  open_ = true;
#ifdef __APPLE__
  note("sound to \"%s\", %.0f Hz, %u frames per block", nameOf(device).c_str(), rateOf(device), bufferOf(device));
#endif
  quietSince_ = now();
  applyVolumes();
  return true;
}

void Audio::shutdown() {
  if (!enabled) return;
  if (std::getenv("CC_AUDIOLOG")) report();
  note("end: %ld blocks, %ld gaps, %ld underruns, longest %.0f ms, %d restarts", mix.calls.load(), mix.late.load(), mix.holes.load(), mix.worst.load() * 1000.f, restarts_);
#ifdef __APPLE__
  while (restarting == 1) std::this_thread::sleep_for(std::chrono::milliseconds(5));
#endif
  if (open_) closeOutput();
  open_ = false;
  enabled = false;
}

// The main thread looks at the sound card now and then. A device that has stopped asking for sound for a second is opened afresh
// (a TV left repeating its last block would otherwise stay like that); a device that keeps coming too late gets bigger blocks.
void Audio::watch() {
#ifdef __APPLE__
  const double t = now();
  if (!unit && restarting == 0) return;          // tests without a sound card
  static const double stopAt = std::getenv("CC_AUDIO_TEST_STOP") ? std::atof(std::getenv("CC_AUDIO_TEST_STOP")) : -1;
  static bool stopped = false;
  if (stopAt > 0 && clock_ > stopAt && !stopped && unit) { stopped = true; AudioOutputUnitStop(unit); note("test: the sound card was stopped"); }   // as if the TV had dropped it
  if (restarting == 2 || restarting == -1) {
    const bool ok = restarting == 2; restarting = 0;
    if (ok) note("sound started again: \"%s\", %.0f Hz, %u frames", nameOf(device).c_str(), rateOf(device), bufferOf(device));
    else note("sound could not be started again");
    quietSince_ = t; seenBlocks_ = mix.calls;
  }
  if (moved.exchange(false) && unit && restarting == 0) {
    follow(bigger_ ? 2 * WANT_FRAMES : WANT_FRAMES);
    note("output moved to \"%s\", %.0f Hz, %u frames", nameOf(device).c_str(), rateOf(device), bufferOf(device));
  }
  const long blocks = mix.calls;
  if (blocks != seenBlocks_) { seenBlocks_ = blocks; quietSince_ = t; }
  else if (t - quietSince_ > 1.0 && restarting == 0 && restarts_ < 20) {
    restarts_++; restarting = 1; quietSince_ = t;
    note("the sound card has asked for nothing for a second: starting it again");
    std::thread([] { closeUnit(); restarting = openUnit() ? 2 : -1; }).detach();   // may take a moment: not in the picture's time
  }
  const long holes = mix.holes;
  if (holes != seenHoles_) {
    if (t - holesSince_ > 10.0) { holesSince_ = t; seenHoles_ = holes; }
    else if (holes - seenHoles_ >= 3 && !bigger_ && unit && restarting == 0) {
      bigger_ = 1;
      note("blocks came too late %ld times in a few seconds: %u frames per block now", holes - seenHoles_, setBuffer(device, 2 * WANT_FRAMES));
    }
  }
#endif
}

void Audio::report() const {
  std::fprintf(stderr, "audio: %ld blocks, %ld gaps, %ld underruns, longest %.0f ms, %ld overloads softened, %ld sounds, %d restarts\n", mix.calls.load(), mix.late.load(), mix.holes.load(), mix.worst.load() * 1000.f, mix.loud.load(), totalPlayed, restarts_);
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
  order(Order{});
  mix.musicVol = 0; mix.engVol = 0; mix.music = -1; engineOn_ = false;
  curMusic_ = -1; musicFade_ = 0;                            // music starts afresh afterwards
}

int Audio::sounding() const {
  if (!enabled) return 0;
  int n = 0;
  for (int v = 0; v < VOICES; v++) n += mix.playing[v] >= 0;
  n += mix.music >= 0 && mix.musicVol > 0; n += mix.engVol > 0;       // what the sound card gets, not what the game asks for
  return n;
}

void Audio::play(Sfx id, float vol, float pitch, float pan) {
  if (!enabled || hush_) return;
  int i = (int)id;
  if (i < 0 || i >= (int)slots_.size() || !slots_[(size_t)i].ok) return;
  Slot& s = slots_[(size_t)i];
  if (playedThisFrame >= 6 || active_ >= 22) return;
  if (clock_ - s.last < 0.04f) return;   // same sound twice within 40 ms is mush
  s.last = clock_;
  if (!order(Order{i, clampf(vol * sfxVol, 0.f, 1.f), clampf(pitch, 0.3f, 3.f), clampf(pan, 0.f, 1.f)})) return;
  playedThisFrame++; totalPlayed++; active_++;
}

void Audio::setMusic(int kind, float tempo) { wantMusic_ = kind; tempo_ = tempo; }

void Audio::setEngine(bool on, float rpm01, float vol) { engineOn_ = on; engineRpm_ = rpm01; engineVol_ = vol; }

void Audio::update(float dt) {
  if (!enabled) return;
  clock_ += dt;
  playedThisFrame = 0;
  watch();
  duck_ = duckTo_ < duck_ ? std::max(duckTo_, duck_ - dt * 4.f) : std::min(duckTo_, duck_ + dt * 2.f);
  if (hush_) {                                               // the mixer is fading out; stop things only once nobody can hear them being cut
    if (!hushDone_ && (mix.heard <= 0.f || (hushWait_ += dt) >= HUSH)) { stopAll(); hushDone_ = true; }
    return;                                                  // and it stays that way: no music, no engine
  }
  active_ = 0;
  for (int v = 0; v < VOICES; v++) active_ += mix.playing[v] >= 0;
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
