#include "app/args.hpp"
#include <cstdio>

int main(int argc, char** argv) {
  cc::Args a = cc::parseArgs(argc, argv);
  if (a.help) {
    std::printf("CHAOS COLLECTION\n  --headless --seed N --shift N --bots|--idle|--solo --seconds S\n"
                "  --scene title|join|characters|garage|shift|results|wizard --screenshot-at T1,T2 --out DIR\n"
                "  --pad-debug  --dump-audio DIR\n"
                "  --bench SECONDS [--bench-paced] --scene NAME --width W --height H [--hidpi]   measure every picture (see tests/bench.sh)\n"
                "  --practice     straight into the practice yard (first two pads, or WASD keys; add --solo for one player)\n"
                "  --party        only mini games, one after the other (--solo: with the robot buddy)\n"
                "  --mini 0..11   a shift that soon turns into this mini game; with --party: this one first (the list is in the README)\n"
                "  --phone-fake   a pretend phone: P picks up and hangs up, 1 2 3 decide, 4 5 6 7 are the gadgets (bots and --headless answer by themselves)\n");
    return 0;
  }
  if (!a.dumpAudio.empty()) return cc::runDumpAudio(a);
  if (a.headless) return cc::runHeadless(a);
  if (a.scene.rfind("chars", 0) == 0) return cc::runCharsPreview(a);
  if (a.scene.rfind("secrets", 0) == 0) return cc::runSecretsPreview(a);
  if (a.scene.rfind("wonders-", 0) == 0) return cc::runWondersPreview(a);
  if (a.padDebug) return cc::runPadDebug(a);
  return cc::runGame(a);
}
