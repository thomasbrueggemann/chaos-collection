#pragma once
// Where a frame's time goes: named sections, summed per frame. Costs two clock reads per section, so it stays on.
#include <chrono>

namespace cc::prof {
enum Sec : int { Sim, Fx, Sound, Build, Shadow, World, Post, Hud, Swap, COUNT };
inline const char* name(int s) { static const char* n[] = {"sim", "fx", "sound", "build", "shadow", "world", "post", "hud", "swap"}; return n[s]; }
inline double cur[COUNT] = {};
inline double ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
struct Scope { Sec s; double t0 = ms(); explicit Scope(Sec q) : s(q) {} ~Scope() { cur[s] += ms() - t0; } };
}  // namespace cc::prof
