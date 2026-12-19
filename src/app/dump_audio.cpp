#include "app/args.hpp"
#include "audio/synth.hpp"
#include <cstdio>
#include <sys/stat.h>

namespace cc {
int runDumpAudio(const Args& a) {
  mkdir(a.dumpAudio.c_str(), 0755);
  int bad = 0;
  std::printf("%-20s %8s %7s %7s %5s %s\n", "sound", "seconds", "peak", "rms", "clip", "flags");
  for (int i = 0; i < SFX_COUNT; i++) {
    Pcm p = synthSfx((Sfx)i);
    PcmStats s = analyze(p);
    bool silent = s.rms < 0.005f, clip = s.clipped > 8 || s.peak > 0.99f;
    if (s.nan || silent || clip) bad++;
    std::printf("%-20s %8.2f %7.3f %7.3f %5d %s%s%s\n", sfxName((Sfx)i), s.seconds, s.peak, s.rms, s.clipped, s.nan ? "NAN " : "", silent ? "SILENT " : "", clip ? "CLIP" : "");
    writeWav(a.dumpAudio + "/" + sfxName((Sfx)i) + ".wav", p);
  }
  const char* mn[] = {"music_game", "music_polka", "music_menu", "music_results", "engine_loop"};
  for (int i = 0; i < (int)MusicKind::COUNT; i++) {
    Pcm p = synthMusic((MusicKind)i);
    PcmStats s = analyze(p);
    bool silent = s.rms < 0.005f, clip = s.peak > 0.99f;
    if (s.nan || silent || clip) bad++;
    std::printf("%-20s %8.2f %7.3f %7.3f %5d %s%s%s\n", mn[i], s.seconds, s.peak, s.rms, s.clipped, s.nan ? "NAN " : "", silent ? "SILENT " : "", clip ? "CLIP" : "");
    writeWav(a.dumpAudio + "/" + mn[i] + ".wav", p);
  }
  std::printf("%d sounds + %d music/loops written to %s, %d flagged\n", SFX_COUNT, (int)MusicKind::COUNT, a.dumpAudio.c_str(), bad);
  return bad ? 6 : 0;
}
}  // namespace cc
