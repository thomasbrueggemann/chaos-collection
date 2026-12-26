// Zero gravity (src/sim/zerog.cpp): the DO NOT PRESS button, floating, swimming, and the green button that ends it.

static Game zgGame(uint64_t seed = 11, int shift = 1, bool secret = true, Ctl ctl = Ctl::Idle) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.chaos = 0.f; gc.steal = 0.f; gc.zeroG = secret;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = ctl; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps);
  return g;
}
static void zgHold(Game& g, int i, bool swim, float secs) {
  for (int k = 0; k < (int)(secs * 60); k++) { PadFrame f; f.z = swim; g.setInput(i, f); g.step(tune::SIM_DT); g.events.clear(); }
}
static bool zgAwaitButton(Game& g) {
  for (int i = 0; i < 60 * 400 && !g.zg.shown && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); }
  return g.zg.shown;
}
static void zgPress(Game& g, int i) {      // walk up to the purple button and press A
  Player& p = g.pl[i]; p.ctl = Ctl::Human; g.dropHeld(p, true); p.seat = Seat::None; p.st = PState::Walk;
  p.pos = g.zg.button + v3(0.9f, 0, 0); p.pos.y = 0; p.vel = v3();
  g.setInput(i, PadFrame{}); g.step(tune::SIM_DT);
  PadFrame f; f.a = true; g.setInput(i, f); g.step(tune::SIM_DT); g.events.clear();
}

static void testZeroG() {
  // 1. a shift without the secret never shows a button
  {
    Game g = zgGame(11, 1, false, Ctl::Bot); bool seen = false;
    for (int i = 0; i < 60 * 240 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); seen = seen || g.zg.shown || g.zg.on; }
    CHECK(!seen);
  }
  // 2. with it, the button turns up beside a stop on every street, and nothing else gets in its way
  for (int shift = 1; shift <= 6; shift++) {
    Game g = zgGame(3 + shift, shift);
    CHECK(zgAwaitButton(g));
    CHECK(g.t >= zg_rules::FIRST && !g.zg.on && g.gravity() > 10.f);
    CHECK(g.phoneDramatic());                                   // no call, set piece or mini game on top of it
    CHECK(distXZ(g.zg.button, g.tr.pos) < 18.f && g.world.clearAt(g.zg.button, 0.5f));
  }
  // 3. press it: everybody out, everything floats, the truck stays put
  {
    Game g = zgGame(); CHECK(zgAwaitButton(g));
    g.enterTruck(g.pl[1], Seat::Driver);
    zgPress(g, 0);
    CHECK(g.zg.on && g.zg.done && g.zg.by == 0 && g.gravity() == 0.f);
    CHECK(g.pl[1].seat == Seat::None);
    g.enterTruck(g.pl[1], Seat::Driver); CHECK(g.pl[1].seat == Seat::None);
    const V3 truck = g.tr.pos; const float countdown = g.tr.countdown, stab = g.tr.stab;
    g.hurtTruck(30.f, "test", g.tr.pos);
    zgHold(g, 0, false, 2.f);
    int loose = 0, high = 0;
    for (const Item& it : g.items) if (it.alive && it.st == IState::Fly) { loose++; if (it.pos.y > 0.5f) high++; }
    CHECK(loose > 3 && high * 10 >= loose * 7);
    CHECK(distXZ(g.tr.pos, truck) < 0.01f && g.tr.countdown == countdown && g.tr.stab == stab);
    // the green button does nothing in the first seconds
    g.pl[0].pos = g.zg.back - v3(0, 1.f, 0); g.pl[0].vel = v3();
    zgHold(g, 0, false, 0.2f); CHECK(g.zg.on);
    // swimming: hold to go up, let go and drift down
    g.pl[0].pos = g.tr.pos + v3(0, 1.f, 6.f); g.pl[0].vel = v3();
    zgHold(g, 0, true, 2.5f);
    CHECK(g.pl[0].pos.y > 5.f && g.pl[0].pos.y <= zg_rules::CEILING);
    zgHold(g, 0, false, 7.f);
    CHECK(g.pl[0].pos.y < 1.8f);
    // ... and now it brings gravity back
    const int score = g.score;
    g.pl[0].pos = g.zg.back - v3(0, 1.f, 0); g.pl[0].vel = v3();
    zgHold(g, 0, false, 0.1f);
    CHECK(!g.zg.on && g.gravity() > 10.f && g.score >= score + 25);
    zgHold(g, 0, false, 4.f);
    CHECK(g.pl[0].pos.y < 0.2f);
    for (const Item& it : g.items) if (it.alive && it.st != IState::Held && it.st != IState::Stolen && it.pinned < 0) CHECK(it.pos.y < 2.5f);
    // once a shift is enough
    bool again = false;
    for (int i = 0; i < 60 * 200 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); again = again || g.zg.shown || g.zg.on; }
    CHECK(!again);
  }
  // 4. nobody finds the way back: GARY does it himself
  {
    Game g = zgGame(); CHECK(zgAwaitButton(g)); zgPress(g, 0);
    zgHold(g, 0, false, zg_rules::LONGEST - 2.f); CHECK(g.zg.on);
    zgHold(g, 0, false, 4.f); CHECK(!g.zg.on);
  }
  // 5. junk drifting past the hopper stays out; what is thrown in goes down
  {
    Game g = zgGame(); CHECK(zgAwaitButton(g)); zgPress(g, 0); zgHold(g, 0, false, 1.f);
    int i = -1;
    for (int k = 0; k < (int)g.items.size() && i < 0; k++) { const Item& it = g.items[k]; if (it.alive && it.st == IState::Fly && !(itemDef(it.id).flags & (F_TOOL | F_HEAVY))) i = k; }
    CHECK(i >= 0);
    if (i >= 0) {
      auto at = [&](int thrownBy, float speed) { Item& it = g.items[i]; it.pos = g.hopperPos(); it.pos.y = 1.5f; it.vel = v3(speed, 0, 0); it.thrownBy = thrownBy; it.life = 2.f; zgHold(g, 0, false, 0.05f); };
      const int fed = g.st.itemsFed;
      at(-1, 1.6f); CHECK(g.st.itemsFed == fed && g.items[i].alive);
      at(0, 4.f); CHECK(g.st.itemsFed == fed + 1);
    }
  }
  // 6. the same seed floats the same way
  {
    auto sig = [] { Game g = zgGame(9, 2); zgAwaitButton(g); zgPress(g, 0); zgHold(g, 0, true, 8.f);
      float s = g.pl[0].pos.x + g.pl[0].pos.y * 7.f; for (const Item& it : g.items) s += it.pos.x + it.pos.y * 3.f + it.pos.z; return s; };
    CHECK(sig() == sig());
  }
  // 7. two bots on every street, the button pressed as soon as it shows: it ends, and nothing leaves the world
  for (int shift = 1; shift <= 6; shift++) {
    Game g = zgGame(21, shift, true, Ctl::Bot); int floated = 0;
    for (int i = 0; i < 60 * 900 && g.outcome == Outcome::Running; i++) {
      if (g.zg.shown && !g.zg.done) zgStart(g, 0);
      g.step(tune::SIM_DT); g.events.clear();
      if (g.zg.on) floated++;
    }
    CHECK(floated > 0 && floated <= (int)(60 * (zg_rules::LONGEST + 1.f)));
    CHECK(!g.zg.on); CHECK(!g.nanFound); CHECK(!g.outOfWorld);
  }
}
