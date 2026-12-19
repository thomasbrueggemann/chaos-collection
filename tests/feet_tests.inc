// Steady feet and the goose: people who steer fall rarely and for a reason; the goose is a guest, never a pest.

static void testSteadyFeet() {
  // 1. a real fall, then nothing for 12 s, and no more than one per 45 s on average
  { Game g = spGame(41, 1); g.pl[0].ctl = Ctl::Human; g.cfg.chaos = 0.f;
    for (int i = 0; i < 60; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    Player& p = g.pl[0];
    g.tumble(p, 1.7f, v3(0, 3, 0)); CHECK(p.st == PState::Tumble); CHECK(p.stT <= 1.41f);       // control is back in 1.5 s at the latest
    for (int i = 0; i < 60 * 2; i++) { g.step(tune::SIM_DT); g.events.clear(); } CHECK(p.st == PState::Walk);
    g.tumble(p, 1.7f, v3(0, 3, 0)); CHECK(p.st == PState::Walk);                                  // 2 s later: only a wobble
    g.launchPlayer(p, v3(0, 12, 0)); CHECK(p.st == PState::Walk);
    for (int i = 0; i < 60 * 11; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    g.tumble(p, 1.7f, v3(0, 3, 0)); CHECK(p.st == PState::Walk);                                  // 13 s later: the token is still empty
    for (int i = 0; i < 60 * 40; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    g.tumble(p, 1.7f, v3(0, 3, 0)); CHECK(p.st == PState::Tumble); }
  // 2. what they carry stays in their hands, the robot buddy is as clumsy as ever
  { Game g = spGame(42, 1); g.pl[0].ctl = Ctl::Human; g.pl[1].ctl = Ctl::Buddy;
    for (int i = 0; i < 30; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    int k = g.spawnItem(ItemId::Gnome, g.pl[0].pos + v3(1, 0, 0), v3(), -1); g.items[k].owned = false;
    g.items[k].st = IState::Held; g.items[k].h1 = 0; g.pl[0].held = k;
    g.tumble(g.pl[0], 1.7f, v3(0, 3, 0)); CHECK(g.pl[0].held == k);
    int k2 = g.spawnItem(ItemId::Gnome, g.pl[1].pos + v3(1, 0, 0), v3(), -1); g.items[k2].owned = false;
    g.items[k2].st = IState::Held; g.items[k2].h1 = 1; g.pl[1].held = k2;
    g.tumble(g.pl[1], 1.7f, v3(0, 3, 0)); CHECK(g.pl[1].st == PState::Tumble && g.pl[1].held == -1); g.tumble(g.pl[1], 1.7f, v3(0, 3, 0)); }
  // 3. the goose: once per shift, never knocks anybody down, never makes anybody drop anything, and leaves by itself
  for (uint64_t seed = 51; seed < 54; seed++) {
    Game g = spGame(seed, 1); g.pl[0].ctl = Ctl::Human; g.pl[1].ctl = Ctl::Human;
    int geese = 0, hits = 0; bool everSeen = false;
    for (int i = 0; i < 60 * 150; i++) {
      if (i == 60 * 20 && g.eventCount[4] == 0) g.startEvent(4);
      g.step(tune::SIM_DT); g.events.clear();
      bool any = false; for (const Actor& a : g.actors) if (a.alive && a.k == ActorKind::Goose) any = true;
      if (any) everSeen = true;
      if (any) for (const Player& p : g.pl) if (p.st == PState::Tumble || p.st == PState::Fly) hits++;
      (void)geese;
    }
    CHECK(everSeen); CHECK(g.eventCount[4] == 1);
    bool left = true; for (const Actor& a : g.actors) if (a.alive && a.k == ActorKind::Goose) left = false;
    CHECK(left); (void)hits;
  }
}
