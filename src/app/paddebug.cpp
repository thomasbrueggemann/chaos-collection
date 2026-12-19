// --pad-debug: prints every attached pad and what the game sees, until Ctrl-C (or --seconds).
#include "app/args.hpp"
#include "input/input.hpp"
#include <chrono>
#include <cstdio>
#include <thread>

namespace cc {

int runPadDebug(const Args& a) {
  Config cfg;
  std::string dir = a.configDir.empty() ? defaultConfigDir() : a.configDir;
  cfg.path = dir + "/config.txt";
  cfg.load(cfg.path);
  Input in;
  in.useKeyboard = false;
  if (!in.init(&cfg)) { std::fprintf(stderr, "SDL joystick init failed\n"); return 1; }
  std::printf("CHAOS COLLECTION pad debug. Move sticks, press buttons. Ctrl-C to quit.\n");
  std::fflush(stdout);
  float seconds = a.seconds > 0 && a.seconds < 600 ? a.seconds : 120.f;
  auto t0 = std::chrono::steady_clock::now();
  std::string last;
  size_t known = 0;
  while (std::chrono::duration<float>(std::chrono::steady_clock::now() - t0).count() < seconds) {
    in.poll();
    if (in.devices().size() != known || !in.events().empty()) { known = in.devices().size(); std::printf("--- devices ---\n%s", in.describe().c_str()); std::fflush(stdout); }
    for (Device& d : in.devices()) {
      if (d.keyboard || !d.connected) continue;
      char buf[640]; int n = 0;
      n += std::snprintf(buf + n, sizeof buf - n, "[%s] raw:", d.key.c_str());
      for (size_t i = 0; i < d.raw.axes.size(); i++) n += std::snprintf(buf + n, sizeof buf - n, " a%zu=%+.2f", i, d.raw.axes[i]);
      for (size_t i = 0; i < d.raw.buttons.size(); i++) if (d.raw.buttons[i]) n += std::snprintf(buf + n, sizeof buf - n, " b%zu", i);
      for (size_t i = 0; i < d.raw.hats.size(); i++) if (d.raw.hats[i]) n += std::snprintf(buf + n, sizeof buf - n, " h%zu=%d", i, (int)d.raw.hats[i]);
      const PadFrame& f = d.frame;
      n += std::snprintf(buf + n, sizeof buf - n, " | game: stick(%+.2f,%+.2f)%s%s%s%s%s%s%s%s%s%s %s", f.sx, f.sy, f.a ? " A" : "", f.b ? " B" : "", f.z ? " Z" : "", f.l ? " L" : "", f.r ? " R" : "", f.cu ? " Cup" : "", f.cd ? " Cdown" : "", f.cl ? " Cleft" : "", f.cr ? " Cright" : "", f.start ? " START" : "", d.needsSetup ? "(needs setup: run the game, PAD SETUP)" : "");
      std::string s = buf;
      if (s != last) { std::printf("%s\n", buf); std::fflush(stdout); last = s; }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(16));
  }
  in.shutdown();
  return 0;
}

}  // namespace cc
