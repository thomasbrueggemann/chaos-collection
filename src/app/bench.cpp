#include "app/bench.hpp"
#include "core/prof.hpp"
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace cc {

void Bench::begin() { for (double& v : prof::cur) v = 0; t0 = prof::ms(); }

void Bench::end(float gameT, int calls, int inst, bool paced) {
  Rec r{}; r.t = gameT; r.cpu = (float)(prof::ms() - t0);
  glFinish();                                     // waits for the graphics card: processor and card one after the other, the honest worst case
  r.total = (float)(prof::ms() - t0);
  for (int i = 0; i < prof::COUNT; i++) r.sec[i] = (float)prof::cur[i];
  r.calls = calls; r.inst = inst; recs.push_back(r);
  if (!paced) return;
  if (next <= 0) next = t0;                       // like a 60 Hz screen: needed to load the sound card in real time
  next += 1000.0 / 60.0; const double now = prof::ms();
  if (now < next) std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(next - now)); else next = now;
}

void Bench::report(const std::string& what, int w, int h) const {
  constexpr size_t SKIP = 3;                      // the first pictures still belong to loading
  if (recs.size() < SKIP + 10) return;
  std::vector<Rec> r(recs.begin() + SKIP, recs.end());
  auto pct = [&](auto get, double p) { std::vector<float> v; v.reserve(r.size()); for (const Rec& q : r) v.push_back(get(q)); std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, (size_t)((double)v.size() * p))]; };
  auto row = [&](const char* n, auto get) { std::printf("  %-7s %7.2f %7.2f %7.2f %7.2f\n", n, pct(get, 0.5), pct(get, 0.95), pct(get, 0.99), pct(get, 1.0)); };
  std::printf("%s %dx%d, %zu pictures (first %.0f ms)\n  ms        median     p95     p99     max\n", what.c_str(), w, h, r.size(), recs[0].total);
  row("total", [](const Rec& q) { return q.total; });
  row("cpu", [](const Rec& q) { return q.cpu; });
  for (int i = 0; i < prof::COUNT; i++) row(prof::name(i), [i](const Rec& q) { return q.sec[i]; });
  int over16 = 0, over25 = 0; for (const Rec& q : r) { over16 += q.total > 16.7f; over25 += q.total > 25.f; }
  std::printf("  over 16.7 ms: %d, over 25 ms: %d; draw calls %.0f (max %.0f), instances %.0f (max %.0f)\n", over16, over25, pct([](const Rec& q) { return (float)q.calls; }, 0.5), pct([](const Rec& q) { return (float)q.calls; }, 1.0),
              pct([](const Rec& q) { return (float)q.inst; }, 0.5), pct([](const Rec& q) { return (float)q.inst; }, 1.0));
  std::vector<Rec> worst = r; std::sort(worst.begin(), worst.end(), [](const Rec& a, const Rec& b) { return a.total > b.total; });
  for (size_t i = 0; i < 5 && i < worst.size(); i++) {
    const Rec& q = worst[i]; std::printf("  worst: t=%.2f total %.1f cpu %.1f |", q.t, q.total, q.cpu);
    for (int s = 0; s < prof::COUNT; s++) std::printf(" %s %.1f", prof::name(s), q.sec[s]);
    std::printf("\n");
  }
  if (const char* f = std::getenv("CC_BENCHCSV")) if (FILE* o = std::fopen(f, "w")) {
    std::fprintf(o, "t,total,cpu"); for (int s = 0; s < prof::COUNT; s++) std::fprintf(o, ",%s", prof::name(s));
    std::fprintf(o, ",calls\n");
    for (const Rec& q : recs) { std::fprintf(o, "%.3f,%.3f,%.3f", q.t, q.total, q.cpu); for (int s = 0; s < prof::COUNT; s++) std::fprintf(o, ",%.3f", q.sec[s]); std::fprintf(o, ",%d\n", q.calls); }
    std::fclose(o);
  }
}

}  // namespace cc
