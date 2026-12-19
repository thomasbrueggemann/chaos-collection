#pragma once
// Every sound in the game is synthesized here. No raylib dependency, so it runs headless.
#include "audio/sfx_ids.hpp"
#include <string>
#include <vector>

namespace cc {

constexpr int SAMPLE_RATE = 44100;
struct Pcm { std::vector<float> s; };   // mono, -1..1

const char* sfxName(Sfx id);
Pcm synthSfx(Sfx id);

enum class MusicKind : int { Game, Polka, Menu, Results, Engine, COUNT };
Pcm synthMusic(MusicKind k);

// 16-bit mono WAV bytes (used for dumping and for raylib's memory loader)
std::vector<unsigned char> wavBytes(const Pcm& p);
bool writeWav(const std::string& path, const Pcm& p);

struct PcmStats { float peak = 0, rms = 0; bool nan = false; float lead = 0; int clipped = 0; double seconds = 0; };
PcmStats analyze(const Pcm& p);

}  // namespace cc
