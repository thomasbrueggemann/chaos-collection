// The mixer without a sound card: left and right, voice limits, the fade for a call, stopping.
#include "audio/audio.hpp"
#include <cmath>
#include <vector>

static void soundLevels(const std::vector<float>& o, float& l, float& r) {
  l = r = 0;
  for (size_t i = 0; i + 1 < o.size(); i += 2) { l += o[i] * o[i]; r += o[i + 1] * o[i + 1]; }
}

static void testSound() {
  Audio a; a.master = 1.f; a.sfxVol = 1.f; a.musicOn = false;
  CHECK(a.init(true, false));
  std::vector<float> o(2 * 4096);
  auto block = [&] { Audio::mixForTest(o.data(), 4096); a.update(4096 / 48000.f); };
  block();                                               // the master fade comes up
  float l, r;
  a.play(Sfx::Ding, 1.f, 1.f, 0.5f); block(); soundLevels(o, l, r);
  CHECK(l > 0.01f && std::fabs(l - r) < 0.01f * l);      // the middle is the middle (raylib 6 wanted -1..1: it was 8 dB to the right)
  a.update(1.f); a.update(1.f);                          // let it end; 40 ms rule
  for (int k = 0; k < 40; k++) block();
  CHECK(a.sounding() == 0);
  a.play(Sfx::Ding, 1.f, 1.f, 0.f); block(); soundLevels(o, l, r);
  CHECK(l > 0.01f && r < 1e-6f * (l + 1e-9f) + 1e-12f);  // all the way left
  a.update(1.f);
  for (int k = 0; k < 12; k++) { a.play(Sfx::Ding); a.update(0.05f); }
  block();
  CHECK(a.sounding() <= 4);                              // one sound has at most four voices; none is cut off
  a.setHush(true);
  for (int k = 0; k < 6; k++) block();
  soundLevels(o, l, r);
  CHECK(l + r == 0.f && a.sounding() == 0);              // a call: silent, and everything stopped once it could not be heard
  a.play(Sfx::Ding); block();
  CHECK(a.sounding() == 0);                              // nothing new starts during a call
  a.setHush(false);
  a.play(Sfx::Ding); block();
  CHECK(a.sounding() == 1);
  float peak = 0;
  for (int k = 0; k < 30; k++) { for (int s = 0; s < (int)SFX_COUNT; s += 3) a.play((Sfx)s); a.update(0.05f); Audio::mixForTest(o.data(), 4096);
    for (float x : o) { peak = std::max(peak, std::fabs(x)); CHECK(std::isfinite(x)); } }
  CHECK(peak <= 1.0f);                                   // the limiter holds a crowd of sounds
  a.shutdown();
}
