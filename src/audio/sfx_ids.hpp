#pragma once
// Every synthesized sound effect. Order matches sfxName() in synth.cpp.
namespace cc {
enum class Sfx : int {
  HornClassic, HornGoose, HornClown, HornTuba, HornMoo, HornTrombone, HornBoing,
  Beeper, CrusherCrunch, CrusherSqueak, Burp, BurpBig, FartA, FartB, FartC, Squelch,
  Boing, SlideUp, SlideDown, Splat, Clang, Crash, Bonk, Whoosh, Grab, Drop, Gulp, Chomp,
  Sneeze, Hiccup, Yowl, GooseHonk, GrannyBlah, Yip, Chitter, Buzz, Screech, Squeak,
  Splash, Crackle, FireWhoosh, Extinguish, Explosion, BoomSmall, Alarm, RecordScratch,
  FailTrombone, Fanfare, JingleMenu, UiMove, UiSelect, Cheer, Voice1, Voice2, Voice3,
  Voice4, Voice5, Voice6, Ding, Tick, Thunder, Zap, Pop, Kaching, FireworkWhistle,
  Rattle, Ow, Sproing, Flush, Bongo, PianoGliss, Rumble, Slurp, Spit, Whistle, Polka,
  AngryGibber, SlipperWhoosh, SlipperSlap, KettleWhistle, TugCreak,
  // places (each place's block in synth.cpp)
  Wave, Gull, Moo, Cluck, IceCrack, SnowCrunch, TramBell, TramHum,
  Whale,   // beach: the whale's happy hum
  COUNT
};
constexpr int SFX_COUNT = (int)Sfx::COUNT;
}  // namespace cc
