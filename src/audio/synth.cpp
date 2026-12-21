#include "audio/synth.hpp"
#include "core/util.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cc {

namespace {

constexpr float SR = (float)SAMPLE_RATE;
constexpr float TWO_PI = 6.28318530718f;

struct Noise {
  uint32_t s;
  explicit Noise(uint32_t seed) : s(seed ? seed : 1) {}
  float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / 8388608.f - 1.f; }
};

struct LP {  // one pole low-pass
  float a = 0, y = 0;
  void set(float fc) { a = 1.f - std::exp(-TWO_PI * fc / SR); }
  float run(float x) { y += a * (x - y); return y; }
};
struct HP {
  LP lp;
  void set(float fc) { lp.set(fc); }
  float run(float x) { return x - lp.run(x); }
};
struct BP {  // resonant state-variable band-pass
  float f = 0.1f, q = 0.2f, lo = 0, bp = 0;
  void set(float fc, float res) { f = 2.f * std::sin(PI_F * std::min(fc, SR * 0.2f) / SR); q = res; }
  float run(float x) { lo += f * bp; float hi = x - lo - q * bp; bp += f * hi; return bp; }
};

float saw(float ph) { return 2.f * (ph - std::floor(ph + 0.5f)); }
float sqr(float ph, float duty = 0.5f) { return (ph - std::floor(ph)) < duty ? 1.f : -1.f; }
float tri(float ph) { return 2.f * std::fabs(saw(ph)) - 1.f; }
float env(float t, float a, float d) {  // attack-decay
  if (t < a) return t / a;
  return std::exp(-(t - a) * d);
}
float envAR(float t, float len, float a, float r) {
  if (t < a) return t / a;
  if (t > len - r) return std::max(0.f, (len - t) / r);
  return 1.f;
}

struct Buf {
  std::vector<float> v;
  explicit Buf(float seconds) : v((size_t)(seconds * SR), 0.f) {}
  size_t n() const { return v.size(); }
  void mix(const Buf& o, float at, float gain = 1.f) {
    size_t off = (size_t)(at * SR);
    for (size_t i = 0; i < o.v.size() && i + off < v.size(); i++) v[i + off] += o.v[i] * gain;
  }
};

template <class F> Buf gen(float seconds, F fn) {
  Buf b(seconds);
  for (size_t i = 0; i < b.v.size(); i++) b.v[i] = fn((float)i / SR, i);
  return b;
}

Pcm finish(Buf& b, float peak = 0.7f, float fade = 0.01f) {
  float mx = 0;
  for (float x : b.v) mx = std::max(mx, std::fabs(x));
  float g = mx > 1e-6f ? peak / mx : 1.f;
  size_t nf = (size_t)(fade * SR);
  for (size_t i = 0; i < b.v.size(); i++) {
    float f = 1.f;
    if (i < 32) f = i / 32.f;
    if (b.v.size() - i < nf) f = std::min(f, (float)(b.v.size() - i) / nf);
    b.v[i] = std::tanh(b.v[i] * g * 1.1f) * 0.95f * f;
  }
  Pcm p; p.s = std::move(b.v); return p;
}

// vowel formants for gibberish voices
struct Formant { float f1, f2; };
const Formant kVowels[] = {{800, 1200}, {400, 2000}, {300, 2300}, {500, 900}, {350, 700}, {650, 1100}};

Buf gibberish(float base, int syll, uint32_t seed, float bright, float tempo) {
  Noise n(seed);
  Rng rng(seed);
  float total = 0; std::vector<float> durs;
  for (int i = 0; i < syll; i++) { float d = (0.07f + 0.07f * rng.f()) * tempo; durs.push_back(d); total += d; }
  Buf out(total + 0.1f);
  float t0 = 0;
  for (int i = 0; i < syll; i++) {
    float d = durs[i];
    const Formant& fm = kVowels[rng.i(6)];
    float pitch = base * (0.85f + 0.5f * rng.f());
    float endPitch = pitch * (0.9f + 0.25f * rng.f());
    bool cons = rng.chance(0.55f);
    BP b1, b2; b1.set(fm.f1, 0.12f); b2.set(fm.f2 * bright, 0.12f);
    size_t i0 = (size_t)(t0 * SR), len = (size_t)(d * SR);
    float ph = 0;
    for (size_t k = 0; k < len && i0 + k < out.v.size(); k++) {
      float u = (float)k / len;
      float f = lerpf(pitch, endPitch, u);
      ph += f / SR;
      float src = saw(ph) * 0.9f + n.next() * (cons && u < 0.2f ? 1.2f : 0.05f);
      float y = b1.run(src) * 1.6f + b2.run(src) * 1.1f;
      float e = std::sin(PI_F * u);
      out.v[i0 + k] += y * e * 0.5f;
    }
    t0 += d;
  }
  return out;
}

Buf horn(float f0, float f1, float len, float detune, float lp, float vib = 0, float noiseAmt = 0, uint32_t seed = 1) {
  Noise n(seed);
  LP l; l.set(lp);
  float p1 = 0, p2 = 0;
  return gen(len, [&](float t, size_t) {
    float u = t / len;
    float f = lerpf(f0, f1, u) * (1.f + vib * std::sin(TWO_PI * 6.f * t));
    p1 += f / SR; p2 += f * detune / SR;
    float x = sqr(p1, 0.45f) * 0.5f + saw(p2) * 0.5f + n.next() * noiseAmt;
    return l.run(x) * envAR(t, len, 0.02f, 0.08f);
  });
}

// ---------------------------------------------------------------- individual sounds
Buf slideWhistle(float f0, float f1, float len, float vibAmt = 0.02f) {
  float ph = 0;
  return gen(len, [&](float t, size_t) {
    float u = t / len;
    float f = f0 * std::pow(f1 / f0, u) * (1.f + vibAmt * std::sin(TWO_PI * 7.f * t));
    ph += f / SR;
    return (std::sin(TWO_PI * ph) + 0.25f * std::sin(TWO_PI * ph * 2.f)) * envAR(t, len, 0.02f, 0.05f);
  });
}

Buf fart(float len, float base, float wob, uint32_t seed, float rough) {
  Noise n(seed);
  float ph = 0; LP l; l.set(900.f); LP l2; l2.set(300.f);
  return gen(len, [&](float t, size_t) {
    float u = t / len;
    float f = base * (1.f + 0.6f * std::sin(TWO_PI * wob * t + 2.f * u) ) * (1.f - 0.45f * u) + 25.f * std::sin(TWO_PI * 17.f * t);
    ph += std::max(15.f, f) / SR;
    float pulse = sqr(ph, 0.2f + 0.1f * std::sin(TWO_PI * 5.f * t));
    float x = pulse * 0.7f + n.next() * rough;
    float e = envAR(t, len, 0.03f, 0.1f) * (0.65f + 0.35f * std::sin(TWO_PI * 23.f * t));
    return (l.run(x) * 0.8f + l2.run(x) * 0.6f) * e;
  });
}

Buf burp(float len, float base, uint32_t seed) {
  Noise n(seed); float ph = 0; BP b1, b2;
  return gen(len, [&](float t, size_t) {
    float u = t / len;
    float f = base * (1.f + 0.5f * std::sin(TWO_PI * 9.f * t) * (1.f - u)) * (1.f - 0.35f * u);
    ph += f / SR;
    float src = saw(ph) + n.next() * 0.2f;
    b1.set(450.f + 350.f * std::sin(PI_F * u), 0.2f); b2.set(900.f + 500.f * u, 0.2f);
    float e = std::sin(PI_F * std::pow(u, 0.7f));
    return (b1.run(src) * 1.4f + b2.run(src)) * e;
  });
}

Buf clang(float f0, float len, float bright = 1.f) {
  static const float ratios[] = {1.f, 2.76f, 5.4f, 8.93f, 13.34f};
  return gen(len, [&](float t, size_t) {
    float x = 0;
    for (int k = 0; k < 5; k++) x += std::sin(TWO_PI * f0 * ratios[k] * t) * std::exp(-t * (6.f + k * 5.f / bright)) / (1.f + k * 0.5f);
    return x;
  });
}

Buf noiseBurst(float len, float lpHz, float decay, uint32_t seed) {
  Noise n(seed); LP l; l.set(lpHz);
  return gen(len, [&](float t, size_t) { return l.run(n.next()) * std::exp(-t * decay); });
}

Buf bloop(float f0, float f1, float len, float decay = 18.f) {
  float ph = 0;
  return gen(len, [&](float t, size_t) { float u = t / len; ph += lerpf(f0, f1, u) / SR; return std::sin(TWO_PI * ph) * std::exp(-t * decay); });
}

Buf drumKick(float len = 0.25f) {
  float ph = 0;
  return gen(len, [&](float t, size_t) { float f = 45.f + 120.f * std::exp(-t * 28.f); ph += f / SR; return std::sin(TWO_PI * ph) * std::exp(-t * 11.f); });
}
Buf drumSnare(uint32_t seed) {
  Noise n(seed); HP h; h.set(1200.f); float ph = 0;
  return gen(0.18f, [&](float t, size_t) { ph += 190.f / SR; return (h.run(n.next()) * 0.8f + std::sin(TWO_PI * ph) * 0.4f) * std::exp(-t * 24.f); });
}
Buf drumHat(uint32_t seed, float decay = 70.f) {
  Noise n(seed); HP h; h.set(6000.f);
  return gen(0.06f, [&](float t, size_t) { return h.run(n.next()) * std::exp(-t * decay) * 0.5f; });
}

float midiHz(float m) { return 440.f * std::pow(2.f, (m - 69.f) / 12.f); }

Buf note(float hz, float len, int kind, float vol = 1.f) {
  float ph = 0; LP l; l.set(kind == 0 ? 700.f : 4000.f);
  return gen(len, [&](float t, size_t) {
    ph += hz * (1.f + (kind == 2 ? 0.004f * std::sin(TWO_PI * 5.5f * t) : 0.f)) / SR;
    float x;
    switch (kind) {
      case 0: x = tri(ph) * 0.7f + saw(ph) * 0.35f; return l.run(x) * env(t, 0.004f, 9.f) * vol * 1.4f;   // bass
      case 1: x = sqr(ph, 0.3f); return l.run(x) * env(t, 0.002f, 26.f) * vol * 0.45f;                    // stab
      case 2: x = sqr(ph, 0.25f) * 0.6f + tri(ph) * 0.4f; return l.run(x) * envAR(t, len, 0.01f, 0.05f) * vol * 0.55f;  // lead
      default: x = std::sin(TWO_PI * ph) + 0.4f * std::sin(TWO_PI * ph * 2.f) + 0.2f * std::sin(TWO_PI * ph * 3.f); return x * env(t, 0.003f, 5.f) * vol * 0.5f;
    }
  });
}

// ---- Sfx table ----
Pcm make(Sfx id) {
  uint32_t seed = 1234u + (uint32_t)id * 77u;
  Noise n(seed);
  switch (id) {
    case Sfx::HornClassic: { Buf a = horn(392.f, 392.f, 0.5f, 1.2599f, 2400.f, 0.f, 0.02f); Buf b = horn(311.f, 311.f, 0.5f, 1.5f, 2400.f); a.mix(b, 0, 0.8f); return finish(a, 0.7f); }
    case Sfx::HornGoose: {
      Buf a = horn(330.f, 240.f, 0.45f, 1.01f, 1800.f, 0.05f, 0.25f, seed);
      BP b1; b1.set(1100.f, 0.25f);
      for (float& x : a.v) x = x * 0.5f + b1.run(x) * 1.2f;
      return finish(a, 0.7f); }
    case Sfx::HornClown: { Buf a = slideWhistle(500.f, 1100.f, 0.12f, 0.f); Buf b = slideWhistle(1100.f, 700.f, 0.2f, 0.f); a.v.resize(a.v.size() + b.v.size()); for (size_t i = 0; i < b.v.size(); i++) a.v[i + (size_t)(0.12f * SR)] += b.v[i]; for (float& x : a.v) x = tanh(x * 2.f); return finish(a, 0.65f); }
    case Sfx::HornTuba: { Buf a = horn(120.f, 108.f, 0.55f, 1.003f, 520.f, 0.01f, 0.f); return finish(a, 0.8f); }
    case Sfx::HornMoo: {
      float ph = 0; BP b1, b2; Noise nn(seed);
      Buf a = gen(1.0f, [&](float t, size_t) {
        float u = t / 1.0f; float f = 150.f * (1.f - 0.25f * u) * (1.f + 0.04f * std::sin(TWO_PI * 5.f * t)); ph += f / SR;
        b1.set(350.f + 250.f * std::sin(PI_F * u), 0.15f); b2.set(900.f, 0.2f);
        float s = saw(ph) + nn.next() * 0.05f; return (b1.run(s) * 1.6f + b2.run(s) * 0.7f) * envAR(t, 1.0f, 0.1f, 0.2f); });
      return finish(a, 0.75f); }
    case Sfx::HornTrombone: {
      float ph = 0; LP l; l.set(1500.f);
      Buf a = gen(0.9f, [&](float t, size_t) { float u = t / 0.9f; float f = 233.f * (u < 0.5f ? 1.f : std::pow(0.7f, (u - 0.5f) * 2.f)) * (1.f + 0.02f * std::sin(TWO_PI * 5.f * t)); ph += f / SR; return l.run(saw(ph)) * envAR(t, 0.9f, 0.05f, 0.15f) * (0.5f + 0.5f * std::sin(TWO_PI * 3.f * t + 1.f)); });
      return finish(a, 0.7f); }
    case Sfx::HornBoing: {
      float ph = 0;
      Buf a = gen(0.7f, [&](float t, size_t) { float f = 260.f + 90.f * std::sin(TWO_PI * 11.f * t * std::exp(-t * 2.f)) * std::exp(-t * 3.f) + 120.f * std::exp(-t * 6.f); ph += f / SR; return std::sin(TWO_PI * ph) * std::exp(-t * 4.f); });
      return finish(a, 0.7f); }
    case Sfx::Beeper: { Buf a = gen(0.5f, [&](float t, size_t) { float ph = std::fmod(t, 0.25f); return (ph < 0.12f ? 1.f : 0.f) * sqr(t * 1000.f) * 0.5f; }); return finish(a, 0.5f); }
    case Sfx::CrusherCrunch: {
      Buf a = noiseBurst(0.6f, 1800.f, 6.f, seed);
      Buf th = bloop(120.f, 40.f, 0.5f, 7.f);
      Noise nn(seed + 9);
      Buf crk = gen(0.6f, [&](float t, size_t) { return (nn.next() > 0.985f ? nn.next() : 0.f) * std::exp(-t * 3.f) * 3.f; });
      a.mix(th, 0, 1.2f); a.mix(crk, 0, 0.8f);
      return finish(a, 0.85f); }
    case Sfx::CrusherSqueak: { Buf a = slideWhistle(1800.f, 3200.f, 0.12f, 0.f); Buf b = slideWhistle(3200.f, 2000.f, 0.14f, 0.f); a.v.resize(a.v.size() + b.v.size()); for (size_t i = 0; i < b.v.size(); i++) a.v[i + (size_t)(0.12f * SR)] += b.v[i]; return finish(a, 0.5f); }
    case Sfx::Burp: { Buf a = burp(0.55f, 95.f, seed); return finish(a, 0.7f); }
    case Sfx::BurpBig: { Buf a = burp(1.1f, 70.f, seed); return finish(a, 0.8f); }
    case Sfx::FartA: { Buf a = fart(0.6f, 85.f, 6.f, seed, 0.25f); return finish(a, 0.75f); }
    case Sfx::FartB: { Buf a = fart(0.9f, 60.f, 4.f, seed, 0.35f); return finish(a, 0.75f); }
    case Sfx::FartC: { Buf a = fart(0.35f, 140.f, 9.f, seed, 0.15f); return finish(a, 0.7f); }
    case Sfx::Squelch: {
      float ph = 0; BP b1; Noise nn(seed);
      Buf a = gen(0.45f, [&](float t, size_t) { float u = t / 0.45f; b1.set(250.f + 900.f * std::sin(PI_F * u) + 200.f * std::sin(TWO_PI * 25.f * t), 0.1f); ph += (180.f + 300.f * u) / SR; return (b1.run(nn.next() + sqr(ph) * 0.6f) * 1.3f) * std::sin(PI_F * u); });
      return finish(a, 0.7f); }
    case Sfx::Boing: {
      float ph = 0;
      Buf a = gen(0.8f, [&](float t, size_t) { float f = 330.f + 260.f * std::sin(TWO_PI * 9.f * t) * std::exp(-t * 3.f); ph += f / SR; return (std::sin(TWO_PI * ph) + 0.3f * std::sin(TWO_PI * ph * 2)) * std::exp(-t * 4.5f); });
      return finish(a, 0.7f); }
    case Sfx::SlideUp: { Buf a = slideWhistle(300.f, 1900.f, 0.7f); return finish(a, 0.55f); }
    case Sfx::SlideDown: { Buf a = slideWhistle(1900.f, 260.f, 0.8f); return finish(a, 0.55f); }
    case Sfx::Splat: { Buf a = noiseBurst(0.35f, 1200.f, 9.f, seed); Buf b = bloop(220.f, 70.f, 0.3f, 10.f); a.mix(b, 0, 1.f); return finish(a, 0.8f); }
    case Sfx::Clang: { Buf a = clang(310.f, 0.8f); return finish(a, 0.75f); }
    case Sfx::Crash: { Buf a = noiseBurst(0.9f, 5000.f, 5.f, seed); Buf c1 = clang(180.f, 0.8f, 0.7f); Buf c2 = clang(420.f, 0.7f); a.mix(c1, 0, 0.8f); a.mix(c2, 0.05f, 0.6f); return finish(a, 0.85f); }
    case Sfx::Bonk: { Buf a = bloop(240.f, 70.f, 0.25f, 14.f); Buf c = noiseBurst(0.04f, 3000.f, 80.f, seed); a.mix(c, 0, 0.6f); return finish(a, 0.8f); }
    case Sfx::Whoosh: { BP b; Noise nn(seed); Buf a = gen(0.45f, [&](float t, size_t) { float u = t / 0.45f; b.set(300.f + 2200.f * std::sin(PI_F * u), 0.4f); return b.run(nn.next()) * std::sin(PI_F * u); }); return finish(a, 0.55f); }
    case Sfx::Grab: { Buf a = bloop(500.f, 1100.f, 0.1f, 25.f); return finish(a, 0.5f); }
    case Sfx::Drop: { Buf a = bloop(140.f, 55.f, 0.25f, 14.f); Buf b = noiseBurst(0.12f, 900.f, 30.f, seed); a.mix(b, 0, 0.5f); return finish(a, 0.7f); }
    case Sfx::Gulp: { Buf a = bloop(320.f, 110.f, 0.22f, 12.f); Buf b = bloop(260.f, 90.f, 0.25f, 12.f); a.v.resize(a.v.size() + 4000); a.mix(b, 0.17f, 0.9f); return finish(a, 0.7f); }
    case Sfx::Chomp: { Buf a(0.5f); for (int i = 0; i < 3; i++) { Buf c = noiseBurst(0.1f, 1500.f, 30.f, seed + i); Buf th = bloop(130.f, 70.f, 0.1f, 25.f); c.mix(th, 0, 1.f); a.mix(c, i * 0.14f, 1.f); } return finish(a, 0.75f); }
    case Sfx::Sneeze: {
      BP b1; Noise nn(seed);
      Buf a = gen(0.95f, [&](float t, size_t) { float s = 0;
        if (t < 0.5f) { float u = t / 0.5f; b1.set(500.f + 1400.f * u, 0.2f); s = b1.run(saw(t * (200.f + 100.f * u)) + nn.next() * 0.1f) * u * u; }
        else if (t > 0.55f && t < 0.9f) { float u = (t - 0.55f) / 0.35f; b1.set(1800.f, 0.4f); s = (b1.run(nn.next()) * 1.5f) * std::exp(-u * 6.f); }
        return s; });
      return finish(a, 0.75f); }
    case Sfx::Hiccup: { float ph = 0; Buf a = gen(0.2f, [&](float t, size_t) { ph += (240.f + 260.f * std::exp(-t * 25.f)) / SR; return (std::sin(TWO_PI * ph) + sqr(ph) * 0.3f) * std::exp(-t * 16.f); }); return finish(a, 0.6f); }
    case Sfx::Yowl: {
      float ph = 0; BP b1, b2; Noise nn(seed);
      Buf a = gen(1.0f, [&](float t, size_t) { float u = t / 1.0f; float f = 520.f + 520.f * std::sin(PI_F * u) * (1.f - 0.3f * u) + 25.f * std::sin(TWO_PI * 8.f * t); ph += f / SR; b1.set(800.f + 700.f * u, 0.15f); b2.set(2200.f, 0.2f); float s = saw(ph) + nn.next() * 0.05f; return (b1.run(s) * 1.3f + b2.run(s) * 0.6f) * std::sin(PI_F * std::pow(u, 0.6f)); });
      return finish(a, 0.65f); }
    case Sfx::GooseHonk: { Buf a = horn(300.f, 220.f, 0.4f, 1.02f, 1600.f, 0.08f, 0.3f, seed); BP b1; b1.set(1000.f, 0.25f); for (float& x : a.v) x = x * 0.4f + b1.run(x) * 1.3f; return finish(a, 0.7f); }
    case Sfx::GrannyBlah: { Buf a = gibberish(250.f, 7, seed, 1.f, 1.1f); return finish(a, 0.65f); }
    case Sfx::Yip: { Buf a(0.3f); for (int i = 0; i < 2; i++) { float ph = 0; LP l; l.set(2500.f); Buf y = gen(0.12f, [&](float t, size_t) { ph += (700.f - 350.f * t / 0.12f) / SR; return l.run(saw(ph)) * std::exp(-t * 18.f); }); a.mix(y, i * 0.15f); } return finish(a, 0.6f); }
    case Sfx::Chitter: { Noise nn(seed); float ph = 0; Buf a = gen(0.5f, [&](float t, size_t) { float g = std::fmod(t * 22.f, 1.f) < 0.4f ? 1.f : 0.f; ph += 1900.f / SR; return sqr(ph) * g * 0.4f * std::exp(-t * 3.f); }); return finish(a, 0.5f); }
    case Sfx::Buzz: { float ph = 0; Noise nn(seed); Buf a = gen(0.7f, [&](float t, size_t) { ph += (190.f + 12.f * std::sin(TWO_PI * 3.f * t)) / SR; return (saw(ph) * 0.6f + nn.next() * 0.15f) * (0.6f + 0.4f * std::sin(TWO_PI * 70.f * t)) * envAR(t, 0.7f, 0.05f, 0.1f); }); return finish(a, 0.55f); }
    case Sfx::Screech: { float ph = 0; BP b1; Noise nn(seed); Buf a = gen(0.8f, [&](float t, size_t) { float u = t / 0.8f; float f = 1400.f + 1000.f * std::sin(PI_F * u * 2.f) + 60.f * std::sin(TWO_PI * 30.f * t); ph += f / SR; b1.set(2600.f, 0.15f); return b1.run(saw(ph) + nn.next() * 0.1f) * 1.5f * std::sin(PI_F * u); }); return finish(a, 0.55f); }
    case Sfx::Squeak: { Buf a = slideWhistle(1700.f, 2600.f, 0.07f, 0.f); Buf b = slideWhistle(2600.f, 1500.f, 0.12f, 0.f); a.v.resize(a.v.size() + 6000); a.mix(b, 0.07f); for (float& x : a.v) x = std::tanh(x * 1.5f); return finish(a, 0.5f); }
    case Sfx::Splash: { BP b; Noise nn(seed); Buf a = gen(0.8f, [&](float t, size_t) { b.set(2500.f + 1500.f * std::sin(t * 30.f), 0.5f); return b.run(nn.next()) * std::exp(-t * 4.f) * 1.2f; }); for (int i = 0; i < 6; i++) { Buf bl = bloop(300.f + i * 130.f, 900.f + i * 100.f, 0.08f, 30.f); a.mix(bl, 0.05f + i * 0.09f, 0.6f); } return finish(a, 0.65f); }
    case Sfx::Crackle: { Noise nn(seed); Buf a = gen(0.6f, [&](float t, size_t) { float r = nn.next(); return (r > 0.992f ? nn.next() * 2.f : 0.f) + 0.04f * nn.next() * (0.5f + 0.5f * std::sin(t * 40.f)); }); HP h; h.set(900.f); for (float& x : a.v) x = h.run(x); return finish(a, 0.5f); }
    case Sfx::FireWhoosh: { LP l; Noise nn(seed); Buf a = gen(0.9f, [&](float t, size_t) { float u = t / 0.9f; l.set(300.f + 2500.f * std::sin(PI_F * std::pow(u, 0.7f))); return l.run(nn.next()) * std::sin(PI_F * std::pow(u, 0.5f)); }); return finish(a, 0.7f); }
    case Sfx::Extinguish: { HP h; h.set(2500.f); Noise nn(seed); Buf a = gen(0.9f, [&](float t, size_t) { return h.run(nn.next()) * envAR(t, 0.9f, 0.04f, 0.3f); }); return finish(a, 0.5f); }
    case Sfx::Explosion: { LP l; Noise nn(seed); Buf a = gen(2.2f, [&](float t, size_t) { l.set(2200.f * std::exp(-t * 2.f) + 80.f); return l.run(nn.next()) * std::exp(-t * 1.6f) * 2.f; }); Buf sub = bloop(70.f, 28.f, 1.6f, 2.4f); a.mix(sub, 0, 1.4f); return finish(a, 0.95f, 0.1f); }
    case Sfx::BoomSmall: { LP l; Noise nn(seed); Buf a = gen(0.8f, [&](float t, size_t) { l.set(1500.f * std::exp(-t * 6.f) + 100.f); return l.run(nn.next()) * std::exp(-t * 5.f) * 2.f; }); Buf sub = bloop(90.f, 35.f, 0.6f, 6.f); a.mix(sub, 0, 1.2f); return finish(a, 0.85f); }
    case Sfx::Alarm: { float ph = 0; Buf a = gen(1.3f, [&](float t, size_t) { float f = std::fmod(t, 0.325f) < 0.16f ? 740.f : 990.f; ph += f / SR; return sqr(ph) * 0.4f * envAR(t, 1.3f, 0.01f, 0.05f); }); LP l; l.set(3000.f); for (float& x : a.v) x = l.run(x); return finish(a, 0.55f); }
    case Sfx::RecordScratch: { Noise nn(seed); float ph = 0; BP b; Buf a = gen(0.6f, [&](float t, size_t) { float u = t / 0.6f; float f = 120.f + 900.f * std::fabs(std::sin(PI_F * u * 2.5f)); ph += f / SR; b.set(900.f + 2500.f * std::fabs(std::sin(PI_F * u * 2.5f)), 0.2f); return b.run(saw(ph) + nn.next() * 0.5f) * 1.3f * envAR(t, 0.6f, 0.01f, 0.1f); }); return finish(a, 0.7f); }
    case Sfx::FailTrombone: {
      float ph = 0; LP l; l.set(1300.f); Buf a(2.4f);
      const float fr[4] = {293.7f, 277.2f, 261.6f, 233.1f}; const float st[4] = {0.f, 0.45f, 0.9f, 1.35f}; const float ln[4] = {0.4f, 0.4f, 0.4f, 1.0f};
      for (int k = 0; k < 4; k++) {
        Buf nb = gen(ln[k], [&](float t, size_t) { float f = fr[k] * (k == 3 ? (1.f - 0.12f * std::sin(PI_F * std::min(1.f, t / 0.9f)) - 0.07f * t) : 1.f) * (1.f + (k == 3 ? 0.03f * std::sin(TWO_PI * 5.f * t) : 0.f)); ph += f / SR; return l.run(saw(ph)) * envAR(t, ln[k], 0.03f, 0.08f) * (k == 3 ? 1.f : 0.9f); });
        a.mix(nb, st[k]);
      }
      return finish(a, 0.75f); }
    case Sfx::Fanfare: { Buf a(1.6f); const float m[6] = {60, 64, 67, 72, 67, 76}; const float st[6] = {0, 0.14f, 0.28f, 0.42f, 0.7f, 0.84f}; for (int k = 0; k < 6; k++) { Buf nb = note(midiHz(m[k]), k == 5 ? 0.7f : 0.2f, 2); a.mix(nb, st[k]); Buf nb2 = note(midiHz(m[k] - 12), k == 5 ? 0.7f : 0.2f, 1); a.mix(nb2, st[k], 0.6f); } return finish(a, 0.7f); }
    case Sfx::JingleMenu: { Buf a(1.0f); const float m[5] = {67, 72, 76, 74, 79}; const float st[5] = {0, 0.12f, 0.24f, 0.4f, 0.55f}; for (int k = 0; k < 5; k++) { Buf nb = note(midiHz(m[k]), 0.18f, 2); a.mix(nb, st[k]); } return finish(a, 0.55f); }
    case Sfx::UiMove: { Buf a = bloop(900.f, 1100.f, 0.05f, 40.f); return finish(a, 0.35f); }
    case Sfx::UiSelect: { Buf a = bloop(700.f, 700.f, 0.08f, 20.f); Buf b = bloop(1050.f, 1050.f, 0.12f, 18.f); a.v.resize(a.v.size() + 3000); a.mix(b, 0.07f); return finish(a, 0.5f); }
    case Sfx::Cheer: { BP b1, b2; Noise nn(seed); Buf a = gen(1.1f, [&](float t, size_t) { float u = t / 1.1f; b1.set(900.f + 400.f * std::sin(t * 7.f), 0.3f); b2.set(2200.f, 0.4f); float s = nn.next(); return (b1.run(s) + b2.run(s) * 0.5f) * std::sin(PI_F * std::pow(u, 0.6f)) * (0.7f + 0.3f * std::sin(TWO_PI * 11.f * t)); }); return finish(a, 0.55f); }
    case Sfx::Voice1: case Sfx::Voice2: case Sfx::Voice3: case Sfx::Voice4: case Sfx::Voice5: case Sfx::Voice6: {
      int v = (int)id - (int)Sfx::Voice1;
      static const float base[6] = {130.f, 330.f, 200.f, 105.f, 360.f, 150.f};
      static const int syl[6] = {4, 6, 5, 4, 7, 5};
      static const float br[6] = {0.8f, 1.2f, 1.f, 0.7f, 1.3f, 1.f};
      Buf a = gibberish(base[v], syl[v], 500u + v * 31u, br[v], v == 1 ? 0.8f : (v == 0 ? 1.4f : 1.f));
      return finish(a, 0.65f); }
    case Sfx::Ding: { Buf a = gen(0.7f, [&](float t, size_t) { return (std::sin(TWO_PI * 1320.f * t) + 0.3f * std::sin(TWO_PI * 2640.f * t)) * std::exp(-t * 7.f); }); return finish(a, 0.5f); }
    case Sfx::Tick: { Buf a = noiseBurst(0.03f, 3500.f, 120.f, seed); return finish(a, 0.4f, 0.003f); }
    case Sfx::Thunder: { LP l; Noise nn(seed); Buf a = gen(3.2f, [&](float t, size_t) { l.set(500.f * std::exp(-t * 0.8f) + 60.f); float cr = (nn.next() > 0.995f ? nn.next() : 0.f) * std::exp(-t * 1.5f); return (l.run(nn.next()) * 2.2f + cr) * std::exp(-t * 0.7f) * (0.6f + 0.4f * std::sin(t * 9.f)); }); return finish(a, 0.85f, 0.2f); }
    case Sfx::Zap: { float ph = 0; Noise nn(seed); Buf a = gen(0.5f, [&](float t, size_t) { ph += (60.f + 1800.f * std::exp(-t * 10.f)) / SR; return (saw(ph) * 0.6f + nn.next() * 0.5f * std::exp(-t * 7.f)) * std::exp(-t * 6.f) * (0.5f + 0.5f * sqr(t * 70.f)); }); return finish(a, 0.65f); }
    case Sfx::Pop: { Buf a = bloop(900.f, 250.f, 0.08f, 40.f); return finish(a, 0.55f); }
    case Sfx::Kaching: { Buf a = gen(0.7f, [&](float t, size_t) { float x = std::sin(TWO_PI * 2093.f * t) * std::exp(-t * 9.f); if (t > 0.09f) x += std::sin(TWO_PI * 2793.f * (t - 0.09f)) * std::exp(-(t - 0.09f) * 7.f); return x; }); return finish(a, 0.5f); }
    case Sfx::FireworkWhistle: { Buf a = slideWhistle(700.f, 3000.f, 0.9f, 0.f); Buf c = noiseBurst(0.5f, 6000.f, 8.f, seed); Buf b2 = a; b2.v.resize(b2.v.size() + (size_t)(0.6f * SR)); b2.mix(c, 0.9f, 1.2f); Buf cr = gen(0.5f, [&](float t, size_t) { return (n.next() > 0.99f ? n.next() : 0.f) * std::exp(-t * 3.f); }); b2.mix(cr, 0.95f, 1.f); return finish(b2, 0.65f); }
    case Sfx::Rattle: { Buf a(0.7f); for (int i = 0; i < 9; i++) { Buf c = clang(900.f + 140.f * (i % 3), 0.1f, 3.f); a.mix(c, i * 0.06f + (i % 2) * 0.01f, 0.5f); } return finish(a, 0.55f); }
    case Sfx::Ow: { float ph = 0; BP b1, b2; Buf a = gen(0.4f, [&](float t, size_t) { float u = t / 0.4f; ph += (520.f - 220.f * u) / SR; b1.set(700.f - 300.f * u, 0.15f); b2.set(1100.f - 300.f * u, 0.15f); float s = saw(ph); return (b1.run(s) * 1.4f + b2.run(s)) * std::sin(PI_F * u); }); return finish(a, 0.65f); }
    case Sfx::Sproing: { float ph = 0; Buf a = gen(0.8f, [&](float t, size_t) { float f = 200.f + 800.f * std::fabs(std::sin(TWO_PI * 5.f * t * (1.f + t))) * std::exp(-t * 3.f); ph += f / SR; return std::sin(TWO_PI * ph + 3.f * std::sin(TWO_PI * 60.f * t)) * std::exp(-t * 3.5f); }); return finish(a, 0.6f); }
    case Sfx::Flush: { Noise nn(seed); BP b; Buf a = gen(1.8f, [&](float t, size_t) { float u = t / 1.8f; b.set(600.f + 800.f * std::sin(PI_F * u) + 200.f * std::sin(TWO_PI * 3.f * t), 0.3f); return b.run(nn.next()) * 1.6f * std::sin(PI_F * std::pow(u, 0.5f)); }); Buf bl = bloop(150.f, 60.f, 0.4f, 6.f); a.mix(bl, 1.4f, 0.8f); return finish(a, 0.65f); }
    case Sfx::Bongo: { Buf a(0.6f); Buf h1 = bloop(260.f, 150.f, 0.25f, 16.f); Buf h2 = bloop(340.f, 200.f, 0.25f, 16.f); Buf c = noiseBurst(0.03f, 4000.f, 90.f, seed); h1.mix(c, 0, 0.5f); h2.mix(c, 0, 0.5f); a.mix(h1, 0.f); a.mix(h2, 0.13f); a.mix(h1, 0.26f, 0.8f); a.mix(h2, 0.34f, 0.9f); return finish(a, 0.7f); }
    case Sfx::PianoGliss: { Buf a(1.3f); for (int i = 0; i < 16; i++) { Buf nb = note(midiHz(48.f + i * 2.f + (i % 3 == 1 ? 1.f : 0.f)), 0.6f, 3, 0.7f); a.mix(nb, i * 0.045f); } return finish(a, 0.65f); }
    case Sfx::Rumble: { LP l; Noise nn(seed); float ph = 0; Buf a = gen(1.4f, [&](float t, size_t) { l.set(180.f); ph += (38.f + 14.f * std::sin(t * 9.f)) / SR; return (l.run(nn.next()) * 1.5f + std::sin(TWO_PI * ph) * 0.9f) * std::sin(PI_F * t / 1.4f) * (0.6f + 0.4f * std::sin(TWO_PI * 11.f * t)); }); return finish(a, 0.7f); }
    case Sfx::Slurp: { BP b; Noise nn(seed); Buf a = gen(0.9f, [&](float t, size_t) { float u = t / 0.9f; b.set(2200.f - 1700.f * u + 300.f * std::sin(t * 50.f), 0.25f); return b.run(nn.next()) * 1.5f * std::sin(PI_F * u); }); Buf bl = bloop(220.f, 90.f, 0.25f, 12.f); a.mix(bl, 0.6f, 0.8f); return finish(a, 0.65f); }
    case Sfx::Spit: { Buf a = noiseBurst(0.25f, 2500.f, 14.f, seed); Buf b = bloop(450.f, 120.f, 0.2f, 14.f); a.mix(b, 0, 0.8f); return finish(a, 0.7f); }
    case Sfx::Whistle: { Buf a = slideWhistle(1300.f, 2100.f, 0.2f, 0.f); Buf b = slideWhistle(2100.f, 1500.f, 0.3f, 0.f); a.v.resize(a.v.size() + (size_t)(0.35f * SR)); a.mix(b, 0.2f); return finish(a, 0.45f); }
    case Sfx::Polka: { Buf a(1.1f); for (int i = 0; i < 4; i++) { Buf bs = note(midiHz(i % 2 ? 43.f : 36.f), 0.2f, 0); a.mix(bs, i * 0.25f); Buf st = note(midiHz(67.f), 0.1f, 1); a.mix(st, i * 0.25f + 0.125f); } return finish(a, 0.6f); }
    case Sfx::AngryGibber: {   // rapid, low, rough: "GRAH-BRO-GROR-NAH!"
      Buf a = gibberish(155.f, 9, seed + 3, 0.8f, 0.62f);
      for (float& x : a.v) x = std::tanh(x * 2.6f);
      Buf g = gen(a.n() / SR, [&](float t, size_t) { static thread_local float ph = 0; ph += (62.f + 9.f * std::sin(t * 40.f)) / SR; return saw(ph) * 0.12f * (0.5f + 0.5f * std::sin(t * 31.f)); });
      a.mix(g, 0.f); return finish(a, 0.7f); }
    case Sfx::SlipperWhoosh: {   // flup-flup-flup through the air
      Noise nn(seed); BP b; float ph = 0;
      Buf a = gen(0.42f, [&](float t, size_t) { float u = t / 0.42f; b.set(500.f + 1500.f * std::sin(PI_F * u), 0.35f); ph += (120.f + 30.f * u) / SR;
        float flap = 0.55f + 0.45f * std::sin(TWO_PI * 17.f * t);
        return (b.run(nn.next()) * 1.4f + std::sin(TWO_PI * ph) * 0.25f) * flap * std::sin(PI_F * u); });
      return finish(a, 0.6f); }
    case Sfx::SlipperSlap: {   // FWAP! rubbery smack and a tiny squeak
      Buf a = noiseBurst(0.12f, 6000.f, 55.f, seed); Buf b = bloop(260.f, 90.f, 0.14f, 28.f); Buf c = bloop(1100.f, 1700.f, 0.08f, 40.f);
      a.mix(b, 0, 1.2f); a.mix(c, 0.03f, 0.35f); return finish(a, 0.75f); }
    case Sfx::KettleWhistle: {   // steam out of the ears
      Noise nn(seed); float ph = 0; BP b; b.set(2400.f, 0.1f);
      Buf a = gen(0.95f, [&](float t, size_t) { float u = t / 0.95f; float f = 1500.f + 1200.f * std::min(1.f, u * 2.2f) + 40.f * std::sin(TWO_PI * 9.f * t); ph += f / SR;
        float e = envAR(t, 0.95f, 0.08f, 0.25f);
        return (std::sin(TWO_PI * ph) * 0.7f + std::sin(TWO_PI * ph * 2.f) * 0.12f + b.run(nn.next()) * 0.5f) * e * (0.85f + 0.15f * std::sin(TWO_PI * 24.f * t)); });
      return finish(a, 0.5f); }
    case Sfx::TugCreak: {   // a rope (and a gnome) under strain
      Noise nn(seed); float ph = 0; BP b;
      Buf a = gen(0.7f, [&](float t, size_t) { float u = t / 0.7f; ph += (78.f + 22.f * std::sin(TWO_PI * 4.f * t) + 18.f * nn.next()) / SR; b.set(320.f + 420.f * std::sin(PI_F * u), 0.3f);
        float pulse = sqr(ph * 0.5f, 0.35f) * 0.5f + 0.5f;
        return b.run(saw(ph) * pulse + nn.next() * 0.15f) * 1.6f * std::sin(PI_F * u); });
      return finish(a, 0.55f); }

    // ======== Seagull Bay (beach) sounds ========
    case Sfx::Wave: {   // a wave: the roar builds as it rises, crashes (a bright burst of noise), then hisses back down the sand with fizz
      Noise nn(seed); LP lp; LP lp2; BP fz; fz.set(4200.f, 0.5f);
      const float D = 2.6f;
      Buf a = gen(D, [&](float t, size_t) {
        float u = t / D;
        float rise = std::min(1.f, u / 0.32f), crash = u < 0.32f ? 0.f : std::exp(-(u - 0.32f) * 9.f);
        float body = std::sin(PI_F * std::min(1.f, u * 1.08f));
        lp.set(250.f + 1400.f * rise * rise + 2600.f * crash);
        lp2.set(160.f + 120.f * std::sin(t * 7.f));
        float n = nn.next();
        float fizz = fz.run(nn.next()) * (u > 0.35f ? (1.f - u) * 1.6f : 0.f) * (0.6f + 0.4f * std::sin(t * 37.f) * std::sin(t * 23.f));
        return lp.run(n) * body * 1.3f + n * crash * 0.5f + lp2.run(nn.next()) * body * 0.9f + fizz;
      });
      return finish(a, 0.62f, 0.05f); }
    case Sfx::Gull: {   // "KYAAA-ka-ka-ka": a long falling squeal, then three short laughing barks
      Buf a = slideWhistle(1650.f + (seed % 5) * 40.f, 1050.f, 0.38f, 0.1f);
      Noise nn(seed); BP b; b.set(1900.f, 0.35f);
      for (size_t i = 0; i < a.v.size(); i++) a.v[i] = a.v[i] * 0.6f + b.run(nn.next()) * 0.22f * (1.f - (float)i / a.v.size());
      for (int k = 0; k < 3; k++) {
        Buf c = slideWhistle(1350.f - k * 60.f, 1000.f - k * 50.f, 0.085f, 0.03f);
        size_t off = (size_t)((0.42f + k * 0.12f) * SR);
        a.v.resize(std::max(a.v.size(), off + c.v.size()));
        for (size_t i = 0; i < c.v.size(); i++) a.v[off + i] += (c.v[i] * 0.55f + b.run(nn.next()) * 0.15f) * (1.f - k * 0.2f);
      }
      return finish(a, 0.55f); }
    case Sfx::Whale: {   // the whale's happy "hmmmm-OOOO-oo": a deep hum that swoops up and sighs down, the mouth opening from mmm to ooo
      const float D = 1.9f;
      float ph = 0, ph2 = 0;
      BP f1, f2; LP lp; Noise nn(seed);
      Buf a = gen(D, [&](float t, size_t) {
        float u = t / D;
        // pitch: hum at ~150 Hz, swoop up to ~300 Hz, sigh down to ~190 Hz, with a slow wobbly vibrato
        float f = u < 0.35f ? lerpf(150.f, 165.f, u / 0.35f) : (u < 0.6f ? lerpf(165.f, 300.f, smooth((u - 0.35f) / 0.25f)) : lerpf(300.f, 190.f, smooth((u - 0.6f) / 0.4f)));
        f *= 1.f + 0.018f * std::sin(t * 31.f) + 0.006f * std::sin(t * 7.f);
        ph += f / SR; ph -= std::floor(ph); ph2 += f * 1.003f / SR; ph2 -= std::floor(ph2);
        float saw = (2.f * ph - 1.f) * 0.6f + (2.f * ph2 - 1.f) * 0.4f;
        float open = smooth(clampf((u - 0.3f) / 0.3f, 0.f, 1.f));          // mmm -> ooo
        f1.set(lerpf(260.f, 420.f, open), 0.25f); f2.set(lerpf(900.f, 750.f, open), 0.4f);
        lp.set(lerpf(500.f, 1400.f, open));
        float v = f1.run(saw) * 1.2f + f2.run(saw) * 0.35f * open + lp.run(saw) * 0.25f;
        float env = std::min(1.f, t / 0.12f) * std::min(1.f, (D - t) / 0.45f);
        return v * env * 0.9f + nn.next() * 0.015f * env;   // a breathy edge
      });
      return finish(a, 0.62f, 0.06f); }

    // ======== Pumpkin Farm Lane sounds ========
    case Sfx::Moo: {   // "mmm-MOOOO-oo": hums through the nose, opens up, sags at the end; a wobble of a cow voice
      const float len = 1.25f; Buf a(len); BP f1, f2; LP lp; lp.set(2200.f); Noise nn(seed);
      float ph = 0;
      for (size_t i = 0; i < a.n(); i++) {
        float t = (float)i / SR, u = t / len;
        float hz = (u < 0.18f ? lerpf(108.f, 132.f, u / 0.18f) : lerpf(132.f, 92.f, smooth((u - 0.18f) / 0.82f))) * (1.f + 0.025f * std::sin(t * 31.f) * sat((t - 0.4f) * 3.f));
        ph += hz / SR;
        float src = saw(ph) * 0.7f + sqr(ph, 0.3f) * 0.3f;
        float open = smooth((t - 0.12f) / 0.25f);                       // the mouth opens after the hum
        f1.set(lerpf(260.f, 420.f, open), 0.25f); f2.set(lerpf(500.f, 820.f, open) - 120.f * u, 0.3f);
        float v = f1.run(src) * 1.3f + f2.run(src) * 0.7f * open;
        v = lp.run(v) * envAR(t, len, 0.06f, 0.35f) * (0.45f + 0.55f * open) + nn.next() * 0.02f * open;
        a.v[i] = v;
      }
      return finish(a, 0.7f, 0.08f); }
    case Sfx::Cluck: {   // "bok-bok-ba-GAWK": two or three clucks and, now and then, the big squawk
      Noise nn(seed); const int n = 2 + (int)(seed % 2); const bool gawk = seed % 3 != 0;
      Buf a(n * 0.13f + (gawk ? 0.36f : 0.05f));
      for (int k = 0; k < n; k++) {
        Buf b(0.09f); BP f; f.set(1300.f + 150.f * k, 0.3f); float ph = 0;
        for (size_t i = 0; i < b.n(); i++) { float t = (float)i / SR; ph += lerpf(760.f, 520.f, t / 0.09f) / SR; b.v[i] = (f.run(sqr(ph, 0.35f)) * 1.4f + nn.next() * 0.15f) * env(t, 0.004f, 45.f); }
        a.mix(b, k * 0.13f, 1.f - k * 0.1f);
      }
      if (gawk) {
        Buf b(0.34f); BP f; f.set(1500.f, 0.25f); float ph = 0;
        for (size_t i = 0; i < b.n(); i++) { float t = (float)i / SR; ph += (t < 0.06f ? 560.f : lerpf(900.f, 700.f, (t - 0.06f) / 0.28f)) / SR; b.v[i] = (f.run(saw(ph)) * 1.2f + sqr(ph) * 0.15f) * envAR(t, 0.34f, 0.01f, 0.12f); }
        a.mix(b, n * 0.13f);
      }
      return finish(a, 0.5f); }


    // ======== Frostbite Village sounds ========
    case Sfx::IceCrack: {   // a sharp crack, a scatter of tiny ticks running away through the ice, and the "pyeww" zing a frozen pond makes
      Noise n(seed); HP h; h.set(2500.f); float ph = 0;
      Buf a = gen(0.7f, [&](float t, size_t) {
        float x = h.run(n.next()) * std::exp(-t * 45.f) * 1.2f;                                       // the crack
        for (int k = 0; k < 6; k++) { float t0 = 0.04f + k * 0.045f + 0.02f * (float)((seed >> k) & 1u); if (t > t0) x += h.run(n.next()) * std::exp(-(t - t0) * 140.f) * (0.7f - k * 0.09f); }   // ticks
        float f = 3400.f * std::exp(-t * 4.2f) + 700.f; ph += f / SR;
        x += std::sin(TWO_PI * ph) * 0.35f * std::exp(-t * 6.f) * (t > 0.02f ? 1.f : t / 0.02f);   // the zing, dropping in pitch
        return x;
      });
      Buf c2 = clang(2400.f, 0.25f, 1.6f); a.mix(c2, 0, 0.25f);
      return finish(a, 0.55f); }
    case Sfx::SnowCrunch: {   // a squeaky footstep in fresh snow: a quick run of grainy little crunches
      Noise n(seed); LP l; l.set(2600.f); HP h; h.set(500.f);
      Buf a = gen(0.2f, [&](float t, size_t) {
        float grains = 0.f;
        for (int k = 0; k < 5; k++) { float t0 = k * 0.03f + 0.008f * (float)((seed >> (k * 2)) & 3u); if (t > t0) grains += std::exp(-(t - t0) * 90.f) * (1.f - k * 0.12f); }
        return h.run(l.run(n.next())) * grains * std::exp(-t * 6.f);
      });
      return finish(a, 0.45f); }


    // ======== Neon Night Market (city) sounds ========
    case Sfx::TramBell: {   // the friendly tram's "ding-ding": a bright hand bell, struck twice, the second a touch softer
      auto ding = [](float f0, float vol) {
        static const float ratios[] = {1.f, 2.f, 3.01f, 4.18f, 5.43f};
        return gen(0.75f, [=](float t, size_t) {
          float x = 0;
          for (int k = 0; k < 5; k++) x += std::sin(TWO_PI * f0 * ratios[k] * t + k) * std::exp(-t * (4.5f + k * 3.f)) / (1.f + k * 0.8f);
          x += std::sin(TWO_PI * 3900.f * t) * std::exp(-t * 90.f) * 0.5f;   // the striker's tick
          return x * vol * std::min(1.f, t * 900.f);
        });
      };
      Buf a(0.95f); a.mix(ding(1318.f, 1.f), 0.f); a.mix(ding(1318.f, 0.75f), 0.19f);
      return finish(a, 0.55f, 0.05f); }
    case Sfx::TramHum: {    // the tram rolling by: a low electric hum, a motor whine that rises, and the clack-clack of the rail joints
      Noise n(seed); LP l; l.set(900.f);
      Buf a = gen(1.5f, [&](float t, size_t) {
        const float u = t / 1.5f;
        float x = std::sin(TWO_PI * 100.f * t) * 0.5f + std::sin(TWO_PI * 200.f * t) * 0.25f;
        x += std::sin(TWO_PI * (330.f + 190.f * u) * t) * 0.18f;
        x += l.run(n.next()) * 0.25f;
        for (float c0 : {0.35f, 0.47f, 1.05f, 1.17f}) if (t > c0) x += std::sin(TWO_PI * 180.f * (t - c0)) * std::exp(-(t - c0) * 60.f) * 0.9f;
        return x * envAR(t, 1.5f, 0.25f, 0.4f);
      });
      return finish(a, 0.4f, 0.2f); }

    default: break;
  }
  Buf z(0.1f); return finish(z);
}

}  // namespace

const char* sfxName(Sfx id) {
  static const char* n[] = {"horn_classic", "horn_goose", "horn_clown", "horn_tuba", "horn_moo", "horn_trombone", "horn_boing",
    "beeper", "crusher_crunch", "crusher_squeak", "burp", "burp_big", "fart_a", "fart_b", "fart_c", "squelch",
    "boing", "slide_up", "slide_down", "splat", "clang", "crash", "bonk", "whoosh", "grab", "drop", "gulp", "chomp",
    "sneeze", "hiccup", "yowl", "goose_honk", "granny_blah", "yip", "chitter", "buzz", "screech", "squeak",
    "splash", "crackle", "fire_whoosh", "extinguish", "explosion", "boom_small", "alarm", "record_scratch",
    "fail_trombone", "fanfare", "jingle_menu", "ui_move", "ui_select", "cheer", "voice1_barb", "voice2_pete", "voice3_nana",
    "voice4_sir", "voice5_gus", "voice6_dave", "ding", "tick", "thunder", "zap", "pop", "kaching", "firework_whistle",
    "rattle", "ow", "sproing", "flush", "bongo", "piano_gliss", "rumble", "slurp", "spit", "whistle", "polka_stinger",
    "angry_gibber", "slipper_whoosh", "slipper_slap", "kettle_whistle", "tug_creak",
    "wave", "gull", "moo", "cluck", "ice_crack", "snow_crunch", "tram_bell", "tram_hum",
    "whale",
    "phone_ring", "phone_pickup", "phone_hangup"};
  int i = (int)id;
  return (i >= 0 && i < SFX_COUNT) ? n[i] : "?";
}

Pcm synthSfx(Sfx id) { return make(id); }

// ---------------------------------------------------------------- music
static Buf drumsPattern(int steps, float stepLen, uint32_t seed, bool ska) {
  Buf a(steps * stepLen + 0.5f);
  Buf k = drumKick(), s = drumSnare(seed), h = drumHat(seed + 5);
  for (int i = 0; i < steps; i++) {
    float at = i * stepLen;
    int beat = i % 8;  // eighths in a 4/4 bar
    if (beat == 0 || beat == 4) a.mix(k, at, ska ? 0.6f : 0.9f);
    if (beat == 2 || beat == 6) a.mix(s, at, 0.55f);
    if (beat % 2 == 1) a.mix(h, at, 0.55f);
  }
  return a;
}

Pcm synthMusic(MusicKind kind) {
  switch (kind) {
    case MusicKind::Game: case MusicKind::Menu: {
      bool menu = kind == MusicKind::Menu;
      float bpm = menu ? 104.f : 132.f;
      int bars = 8;
      float eighth = 60.f / bpm / 2.f;
      Buf a(bars * 8 * eighth + 0.6f);
      // chords per bar (C F C G C Am F G), root midi
      const int roots[8] = {48, 53, 48, 55, 48, 45, 53, 55};
      const int third[8] = {4, 4, 4, 4, 4, 3, 4, 4};
      // original little tune in C major pentatonic-ish, 2 bars motif repeated with variation
      const int mel[8][8] = {
        {72, 0, 76, 74, 72, 0, 67, 0}, {77, 0, 76, 74, 72, 0, 69, 0}, {72, 74, 76, 0, 79, 76, 74, 0}, {74, 0, 71, 0, 67, 0, 0, 0},
        {72, 0, 76, 79, 81, 0, 79, 76}, {76, 0, 74, 72, 69, 0, 72, 0}, {77, 76, 74, 72, 74, 0, 77, 0}, {79, 0, 74, 0, 79, 0, 0, 0}};
      for (int b = 0; b < bars; b++) {
        float t0 = b * 8 * eighth;
        int r = roots[b];
        for (int e = 0; e < 8; e++) {
          float at = t0 + e * eighth;
          // oompah: bass on 1 and 3, off-beat chord stabs
          if (e == 0 || e == 4) a.mix(note(midiHz(r - 12 + (e == 4 ? 7 : 0)), eighth * 1.8f, 0, 1.f), at);
          if (e == 2 || e == 6 || (!menu && e % 2 == 1)) { Buf st = note(midiHz(r + 12), eighth * 0.7f, 1, 0.8f); a.mix(st, at, e % 2 ? 0.4f : 0.8f); Buf st2 = note(midiHz(r + 12 + third[b]), eighth * 0.7f, 1, 0.8f); a.mix(st2, at, e % 2 ? 0.4f : 0.8f); Buf st3 = note(midiHz(r + 19), eighth * 0.7f, 1, 0.8f); a.mix(st3, at, e % 2 ? 0.4f : 0.8f); }
          int m = mel[b][e];
          if (m) a.mix(note(midiHz((float)m), eighth * 1.6f, 2, 1.f), at, menu ? 0.7f : 0.9f);
        }
      }
      Buf d = drumsPattern(bars * 8, eighth, 99, !menu);
      a.mix(d, 0, menu ? 0.4f : 0.7f);
      return finish(a, 0.55f, 0.001f); }
    case MusicKind::Polka: {
      float bpm = 168.f; int bars = 8; float q = 60.f / bpm;  // 2/4, 8 beats per 4 bars... use quarter notes
      Buf a(bars * 2 * q + 0.5f);
      const int roots[8] = {48, 48, 55, 55, 53, 48, 55, 48};
      const int mel[8][4] = {{76, 79, 76, 72}, {74, 77, 74, 71}, {72, 76, 79, 76}, {74, 71, 67, 71}, {77, 81, 77, 72}, {76, 72, 67, 72}, {74, 77, 79, 74}, {72, 76, 72, 0}};
      for (int b = 0; b < bars; b++) {
        float t0 = b * 2 * q;
        a.mix(note(midiHz((float)roots[b] - 12), q * 0.9f, 0, 1.2f), t0);
        a.mix(note(midiHz((float)roots[b] + 7 - 12), q * 0.9f, 0, 1.1f), t0 + q);
        for (int h = 0; h < 2; h++) { Buf st = note(midiHz((float)roots[b] + 12 + 4), q * 0.4f, 1, 0.9f); a.mix(st, t0 + h * q + q * 0.5f); Buf st2 = note(midiHz((float)roots[b] + 19), q * 0.4f, 1, 0.9f); a.mix(st2, t0 + h * q + q * 0.5f); }
        for (int e = 0; e < 4; e++) if (mel[b][e]) a.mix(note(midiHz((float)mel[b][e]), q * 0.55f, 2, 1.f), t0 + e * q * 0.5f, 1.f);
      }
      Buf k = drumKick(), s = drumSnare(3);
      for (int b = 0; b < bars * 2; b++) { a.mix(k, b * q, 0.5f); if (b % 2) a.mix(s, b * q + q * 0.5f, 0.35f); }
      return finish(a, 0.55f, 0.001f); }
    case MusicKind::Results: {
      Buf a(7.f); const float m[10] = {67, 72, 76, 79, 76, 81, 79, 76, 72, 84}; const float st[10] = {0, 0.2f, 0.4f, 0.6f, 1.0f, 1.2f, 1.6f, 2.0f, 2.4f, 2.8f};
      for (int k = 0; k < 10; k++) { a.mix(note(midiHz(m[k]), 0.35f, 2), st[k]); if (k % 2 == 0) a.mix(note(midiHz(m[k] - 24), 0.3f, 0), st[k]); }
      for (int k = 0; k < 4; k++) a.mix(note(midiHz(48.f), 0.4f, 0), 3.2f + k * 0.5f), a.mix(note(midiHz(72.f + (k % 2) * 4), 0.2f, 1), 3.35f + k * 0.5f);
      return finish(a, 0.5f, 0.01f); }
    case MusicKind::Engine: {
      // ~0.5 s loop of a rumbling engine at base 40 Hz; cycle fits integer periods
      int n = (int)(0.5f * SR); Buf a(0.5f); Noise nn(77); LP l; l.set(260.f); float ph = 0;
      for (int i = 0; i < n; i++) { float t = (float)i / SR; ph += 40.f / SR; float pulse = std::pow(std::max(0.f, std::sin(TWO_PI * 20.f * t)), 6.f); a.v[i] = l.run(saw(ph) * 0.5f + nn.next() * 0.25f) * (0.5f + pulse) + std::sin(TWO_PI * 20.f * t) * 0.3f; }
      Pcm p; float mx = 0; for (float x : a.v) mx = std::max(mx, std::fabs(x)); for (float& x : a.v) x = x / mx * 0.5f; p.s = a.v; return p; }
    default: break;
  }
  return Pcm{};
}

std::vector<unsigned char> wavBytes(const Pcm& p) {
  std::vector<unsigned char> b;
  uint32_t dataSize = (uint32_t)p.s.size() * 2, rate = SAMPLE_RATE;
  auto w32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((v >> (8 * i)) & 255); };
  auto w16 = [&](uint16_t v) { b.push_back(v & 255); b.push_back(v >> 8); };
  b.insert(b.end(), {'R', 'I', 'F', 'F'}); w32(36 + dataSize);
  b.insert(b.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '}); w32(16); w16(1); w16(1); w32(rate); w32(rate * 2); w16(2); w16(16);
  b.insert(b.end(), {'d', 'a', 't', 'a'}); w32(dataSize);
  for (float x : p.s) { int v = (int)std::lround(clampf(x, -1.f, 1.f) * 32767.f); w16((uint16_t)(int16_t)v); }
  return b;
}
bool writeWav(const std::string& path, const Pcm& p) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  std::vector<unsigned char> b = wavBytes(p);
  std::fwrite(b.data(), 1, b.size(), f);
  std::fclose(f);
  return true;
}
PcmStats analyze(const Pcm& p) {
  PcmStats s; double sum = 0;
  for (float x : p.s) {
    if (!std::isfinite(x)) { s.nan = true; continue; }
    float a = std::fabs(x); s.peak = std::max(s.peak, a); sum += (double)x * x; if (a >= 0.999f) s.clipped++;
  }
  s.rms = p.s.empty() ? 0.f : (float)std::sqrt(sum / p.s.size());
  s.seconds = (double)p.s.size() / SAMPLE_RATE;
  return s;
}

}  // namespace cc
