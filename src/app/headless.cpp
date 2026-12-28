#include "app/args.hpp"
#include "phone/desk.hpp"
#include "sim/game.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cc {

Args parseArgs(int argc, char** argv) {
  Args a;
  for (int i = 1; i < argc; i++) {
    std::string s = argv[i];
    auto next = [&](const char* def = "") { return i + 1 < argc ? std::string(argv[++i]) : std::string(def); };
    if (s == "--headless") a.headless = true;
    else if (s == "--bots") a.bots = true;
    else if (s == "--idle") a.idle = true;
    else if (s == "--solo") a.solo = true;
    else if (s == "--handover") a.handover = true;
    else if (s == "--pad-debug") a.padDebug = true;
    else if (s == "--phone-fake") a.phoneFake = true;
    else if (s == "--practice") a.practice = true;
    else if (s == "--keys") a.keys = next();
    else if (s == "--bench") a.bench = (float)std::atof(next("30").c_str());
    else if (s == "--bench-paced") a.benchPaced = true;
    else if (s == "--no-audio") a.noAudio = true;
    else if (s == "--fullscreen") a.fullscreen = true;
    else if (s == "--seed") a.seed = (uint64_t)std::atoll(next("1").c_str());
    else if (s == "--shift") a.shift = std::atoi(next("1").c_str());
    else if (s == "--difficulty") a.difficulty = std::atoi(next("1").c_str());
    else if (s == "--seconds") a.seconds = (float)std::atof(next("600").c_str());
    else if (s == "--chaos") a.chaos = (float)std::atof(next("1").c_str());
    else if (s == "--expect") a.expect = next();
    else if (s == "--scene") a.scene = next();
    else if (s == "--out") a.outDir = next();
    else if (s == "--dump-audio") a.dumpAudio = next();
    else if (s == "--config-dir") a.configDir = next();
    else if (s == "--width") a.width = std::atoi(next("1280").c_str());
    else if (s == "--height") a.height = std::atoi(next("720").c_str());
    else if (s == "--no-vsync") a.vsyncOff = true;
    else if (s == "--hidpi") a.hidpi = 1;
    else if (s == "--no-hidpi") a.hidpi = 0;
    else if (s == "--quality") a.quality = std::atoi(next("2").c_str());
    else if (s == "--render-scale") a.renderScale = std::atoi(next("100").c_str());
    else if (s == "--skill") a.skill = (float)std::atof(next("0.85").c_str());
    else if (s == "--lift") a.lift = (float)std::atof(next("1").c_str());
    else if (s == "--minis") a.minis = true;
    else if (s == "--party") a.party = true;
    else if (s == "--zerog") a.zerog = true;
    else if (s == "--mini") { a.mini = std::atoi(next("0").c_str()); a.minis = true; }
    else if (s == "--twist") a.twist = std::atoi(next("-1").c_str());
    else if (s == "--steal") a.steal = (float)std::atof(next("0.3").c_str());
    else if (s == "--kid") a.kid = std::atoi(next("1").c_str());
    else if (s == "--bot-seconds") a.botSeconds = (float)std::atof(next("20").c_str());
    else if (s == "--screenshot-at") {
      std::string v = next();
      size_t p = 0;
      while (p < v.size()) { size_t q = v.find(',', p); if (q == std::string::npos) q = v.size(); a.shots.push_back((float)std::atof(v.substr(p, q - p).c_str())); p = q + 1; }
    } else if (s == "--help" || s == "-h") a.help = true;
  }
  if (a.bots && a.seconds > 3600) a.seconds = 3600;
  return a;
}

static void setupPlayers(std::array<Player, 2>& ps, const Args& a, int shiftSeed) {
  (void)shiftSeed;
  for (int i = 0; i < 2; i++) { ps[i] = Player{}; ps[i].idx = i; ps[i].joined = true; ps[i].ch = i * 2 + (i ? 1 : 0); ps[i].col = i * 3; }
  ps[0].ch = 0; ps[1].ch = 3;
  if (a.solo) {
    ps[0].ctl = Ctl::Human;           // scripted by a bot (or idle) in headless runs
    ps[1].ctl = Ctl::Buddy; ps[1].ch = 4; ps[1].order = Order::Collect;
  } else {
    ps[0].ctl = a.idle ? Ctl::Idle : Ctl::Bot;
    ps[1].ctl = a.idle ? Ctl::Idle : Ctl::Bot;
  }
  if (a.kid) ps[0].kid = true;
  for (Player& p : ps) p.ai.skill = a.skill;
}

int runHeadless(const Args& a) {
  GameCfg cfg;
  cfg.seed = a.seed; cfg.shift = a.shift; cfg.difficulty = a.difficulty; cfg.chaos = a.chaos; cfg.solo = a.solo;
  cfg.style = TruckStyle{};
  if (a.steal >= 0) cfg.steal = a.steal;
  cfg.lift = a.lift; cfg.twist = a.twist; cfg.minis = a.minis; cfg.zeroG = a.zerog;
  std::array<Player, 2> ps;
  setupPlayers(ps, a, a.shift);
  Game g;
  g.init(cfg, ps);
  PhoneDesk desk;
  if (a.phoneFake) { FakeCfg fc; fc.automatic = fc.instant = fc.connected = true; fc.seed = a.seed * 31u + (uint64_t)a.shift; desk.startFake(fc); }
  auto t0 = std::chrono::steady_clock::now();
  int steps = (int)(a.seconds / tune::SIM_DT);
  bool handedOver = false, handedBack = false;
  for (int i = 0; i < steps && g.outcome == Outcome::Running; i++) {
    if (a.solo) {
      // the "human" slot is played by a scripted bot (or left idle)
      Player& h = g.pl[0];
      if (!a.idle) { h.ai.skill = a.skill * 0.9f; g.setInput(0, g.botFrame(h, tune::SIM_DT)); }
      else g.setInput(0, PadFrame{});
      if (a.handover) {
        if (!handedOver && g.t > 40.f) {
          g.takeOverBuddy(1, 7); handedOver = true;
        }
        if (handedOver && !handedBack && g.t > 80.f) { g.handBackToBuddy(1); handedBack = true; }
        if (handedOver && !handedBack) { Player& p2 = g.pl[1]; p2.ai.skill = a.skill * 0.9f; g.setInput(1, g.botFrame(p2, tune::SIM_DT)); }
      }
    }
    g.step(tune::SIM_DT);
    if (a.phoneFake) desk.update(&g, tune::SIM_DT);
    g.events.clear();
    if (std::getenv("CC_TRACE") && i % 300 == 0) {
      std::fprintf(stderr, "t=%.0f truck s=%.0f ap=%d next=%d cd=%.1f stab=%.0f | ", g.t, g.tr.s, (int)g.tr.ap, g.tr.nextStop, g.tr.countdown, g.tr.stab);
      for (const Player& p : g.pl) std::fprintf(stderr, "P%d st=%d held=%d tgt=%d d=%.0f pos=(%.0f,%.0f) | ", p.idx, (int)p.st, p.held, p.ai.target, distXZ(p.pos, g.tr.pos), p.pos.x, p.pos.z);
      std::fprintf(stderr, "\n");
    }
  }
  // let the ending play for a moment
  for (int i = 0; i < 180 && g.outcome != Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); }
  double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::string mode = a.solo ? (a.idle ? "solo_idle" : (a.handover ? "solo_handover" : "solo")) : (a.idle ? "idle" : "bots");
  std::printf("%s\n", summaryJson(g, mode.c_str(), (float)wall).c_str());
  int rc = 0;
  if (g.nanFound) { std::fprintf(stderr, "INVARIANT: NaN or non-finite value\n"); rc = 2; }
  if (g.maxStuck > 30.f) { std::fprintf(stderr, "INVARIANT: truck stuck for %.1fs\n", g.maxStuck); rc = 3; }
  if (g.outOfWorld) { std::fprintf(stderr, "INVARIANT: player out of world\n"); rc = 4; }
  if (a.expect == "win" && g.outcome != Outcome::Win) { std::fprintf(stderr, "EXPECTED win, got %s\n", g.outcome == Outcome::Lose ? "lose" : "timeout"); rc = 5; }
  if (a.expect == "survive" && g.outcome == Outcome::Lose) { std::fprintf(stderr, "EXPECTED survive\n"); rc = 5; }
  return rc;
}

}  // namespace cc
