// The mini games mode: no shift and no truck to feed, just one mini game after the other and a cup at the end (the rules are in sim/minigame.cpp).
#include "app/app.hpp"

namespace cc {

void App::partyStart() {
  const bool staged = !args.outDir.empty() || args.bench > 0;
  GameCfg gc; gc.seed = args.seed != 1 || staged ? args.seed : (uint64_t)(GetTime() * 1000.0) % 100000 + 7;
  gc.shift = staged ? args.shift : GetRandomValue(1, SHIFT_COUNT);            // the street under the arena (and of the race): any of them, also those not opened yet
  gc.difficulty = cfg.difficulty; gc.chaos = 0.f; gc.style = cfg.style; gc.solo = buddyMode;
  game = Game{}; game.init(gc, crewFromSlots());
  game.introT = 10.f; partyBegin(game, partyUsed, args.mini);                 // --mini N: that one comes first
  gameLive = true; scene->start(game);
  accum = 0; paused = false; disconnectedPause = false; botClock = 0; snapPrev.valid = false; newHere = false;
  for (Device& d : input.devices()) navPrev[d.id] = d.frame;
  changeScreen(Screen::Play);
  audio.setMusic((int)MusicKind::Polka, 1.f);
}

// after every picture: does the crew want another cup, or have they had enough?
void App::partyFrame() {
  const MiniGame& m = game.mini; if (!m.party.on || paused) return;
  partyUsed = m.used;
  if (m.party.again || (args.bots && m.ph == MiniPh::Cup && m.t > 8.f)) { audio.play(Sfx::UiSelect); partyStart(); return; }
  if (!m.party.leave) return;
  desk.leaveShift(game); saveCfg(); gameLive = false; audio.play(Sfx::UiSelect); audio.silenceMusic(); audio.setEngine(false, 0, 0); changeScreen(Screen::Title);
}

}  // namespace cc
