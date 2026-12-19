#pragma once
// Small shared helpers: math, seeded RNG, JSON writer.
#include "raylib.h"
#include "raymath.h"
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

namespace cc {

using V3 = Vector3;
using V2 = Vector2;
constexpr float PI_F = 3.14159265358979f;
constexpr float TAU_F = 6.28318530717958f;

inline V3 v3(float x = 0, float y = 0, float z = 0) { return V3{x, y, z}; }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float sat(float v) { return clampf(v, 0.f, 1.f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth(float t) { t = sat(t); return t * t * (3 - 2 * t); }
inline float sqr(float x) { return x * x; }
inline float approach(float v, float target, float step) {
  if (v < target) return std::min(v + step, target);
  return std::max(v - step, target);
}
inline float angDiff(float a, float b) {  // shortest signed a->b
  float d = std::fmod(b - a + PI_F, TAU_F);
  if (d < 0) d += TAU_F;
  return d - PI_F;
}
inline float lerpAngle(float a, float b, float t) { return a + angDiff(a, b) * t; }
inline float dampT(float rate, float dt) { return 1.f - std::exp(-rate * dt); }
inline V3 flat(V3 v) { return V3{v.x, 0, v.z}; }
inline float lenXZ(V3 v) { return std::sqrt(v.x * v.x + v.z * v.z); }
inline float distXZ(V3 a, V3 b) { return std::sqrt(sqr(a.x - b.x) + sqr(a.z - b.z)); }
inline float dist2XZ(V3 a, V3 b) { return sqr(a.x - b.x) + sqr(a.z - b.z); }
inline V3 fwdFromYaw(float yaw) { return V3{std::sin(yaw), 0, std::cos(yaw)}; }  // yaw 0 faces +Z
inline float yawFromDir(float dx, float dz) { return std::atan2(dx, dz); }
inline V3 normXZ(V3 v) {
  float l = lenXZ(v);
  return l < 1e-5f ? V3{0, 0, 0} : V3{v.x / l, 0, v.z / l};
}
inline bool finite3(V3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline V3 rotY(V3 v, float yaw) {  // rotate local (x right, z forward) into world by yaw
  float c = std::cos(yaw), s = std::sin(yaw);
  return V3{v.x * c + v.z * s, v.y, -v.x * s + v.z * c};
}
inline V3 toLocal(V3 w, V3 origin, float yaw) {
  V3 d{w.x - origin.x, w.y - origin.y, w.z - origin.z};
  return rotY(d, -yaw);
}
inline V3 toWorld(V3 l, V3 origin, float yaw) {
  V3 r = rotY(l, yaw);
  return V3{r.x + origin.x, r.y + origin.y, r.z + origin.z};
}

// Deterministic PRNG.
struct Rng {
  uint64_t s0 = 0x9E3779B97F4A7C15ull, s1 = 0xD1B54A32D192ED03ull;
  explicit Rng(uint64_t seed = 1) { reseed(seed); }
  static uint64_t mix(uint64_t& z) {
    z += 0x9E3779B97F4A7C15ull;
    uint64_t x = z;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
  }
  void reseed(uint64_t seed) { uint64_t z = seed; s0 = mix(z); s1 = mix(z); if (!s0 && !s1) s1 = 1; }
  uint64_t next() {
    uint64_t a = s0, b = s1;
    uint64_t r = a + b;
    b ^= a;
    s0 = ((a << 24) | (a >> 40)) ^ b ^ (b << 16);
    s1 = (b << 37) | (b >> 27);
    return r;
  }
  float f() { return (next() >> 40) * (1.0f / 16777216.0f); }       // [0,1)
  float range(float a, float b) { return a + (b - a) * f(); }
  int i(int n) { return n <= 0 ? 0 : (int)(next() % (uint64_t)n); }  // [0,n)
  int irange(int a, int b) { return a + i(b - a + 1); }
  bool chance(float p) { return f() < p; }
  float sign() { return (next() & 1) ? 1.f : -1.f; }
  template <class T> const T& pick(const std::vector<T>& v) { return v[i((int)v.size())]; }
  template <class T, size_t N> const T& pick(const T (&a)[N]) { return a[i((int)N)]; }
};

// Tiny JSON writer for the headless summary.
struct Json {
  std::string out;
  std::vector<bool> first;
  bool pendingKey = false;
  void sep() { if (!first.empty()) { if (!first.back()) out += ","; first.back() = false; } }
  void key(const char* k) { sep(); out += "\""; out += k; out += "\":"; pendingKey = true; }
  void begin(char c) { if (!pendingKey) sep(); pendingKey = false; out += c; first.push_back(true); }
  void end(char c) { out += c; first.pop_back(); }
  void obj(const char* k) { key(k); begin('{'); }
  void arr(const char* k) { key(k); begin('['); }
  void obj() { begin('{'); }
  void closeObj() { end('}'); }
  void closeArr() { end(']'); }
  void val(const char* k, double v) { key(k); char b[64]; snprintf(b, sizeof b, "%.4g", v); out += b; pendingKey = false; }
  void val(const char* k, int v) { key(k); out += std::to_string(v); pendingKey = false; }
  void val(const char* k, bool v) { key(k); out += v ? "true" : "false"; pendingKey = false; }
  void val(const char* k, const std::string& v) { key(k); out += "\"" + v + "\""; pendingKey = false; }
  void item(double v) { if (!pendingKey) sep(); char b[64]; snprintf(b, sizeof b, "%.4g", v); out += b; }
};

}  // namespace cc
