// Goals (src/sim/goals.cpp): the hungry dump gate and its boot, chaos levels, crew jobs, shift twists.
// Everything here is deterministic simulation: no window, no sound.

static Game glGame(uint64_t seed = 11, int shift = 1, int twist = -1, Ctl ctl = Ctl::Idle, float chaos = 0.f, int diff = 1) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.chaos = chaos; gc.steal = 0.f; gc.twist = twist; gc.difficulty = diff;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = ctl; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps);
  return g;
}
static void glStep(Game& g, float secs) { for (int i = 0; i < (int)(secs * 60); i++) { g.step(tune::SIM_DT); g.events.clear(); } }
static bool glSane(const Game& g) {
  if (g.nanFound || g.outOfWorld) return false;
  for (const Player& p : g.pl) if (!std::isfinite(p.pos.x) || !std::isfinite(p.pos.y) || !std::isfinite(p.pos.z) || p.pos.y < -1.f || p.pos.y > 80.f) return false;
  return std::isfinite(g.tr.pos.x) && std::isfinite(g.tr.pos.y) && std::isfinite(g.tr.pos.z) && std::isfinite(g.tr.yaw);
}
// the truck on the road `before` metres in front of the line, a person at the wheel holding the gas
static void glDriveTo(Game& g, float before) {
  const float s = g.world.dumpS - before;
  g.tr.s = s; g.tr.pos = g.world.route.posAt(s, 1.9f); g.tr.yaw = g.world.route.yawAt(s); g.tr.speed = 0; g.tr.nextStop = (int)g.world.stops.size();
  g.tr.ap = Ap::Drive; g.tr.driver = 0;
}

static void testGoalsGate() {
  // 1. an empty hand-driven truck is kicked back once, not further than needed, and gets in the second time (bronze at most)
  {
    Game g = glGame(11, 1, -1, Ctl::Human);
    g.enterTruck(g.pl[0], Seat::Driver);
    CHECK(g.goals.want >= 2 && g.goals.need == g.goals.want);
    for (int round = 0; round < 1; round++) {
      glDriveTo(g, 16.f);
      bool kicked = false; float maxY = 0;
      for (int i = 0; i < 60 * 12 && g.outcome == Outcome::Running; i++) {
        g.pl[0].in.a = true; g.pl[0].in.sx = 0;
        g.step(tune::SIM_DT); g.events.clear();
        maxY = std::max(maxY, g.tr.pos.y);
        if (g.goals.kicks > round) kicked = true;
        if (kicked && g.goals.kp == Kick::None) break;
      }
      CHECK(kicked); CHECK(g.outcome == Outcome::Running);
      CHECK(maxY > 8.f);                                                          // a high arc
      CHECK(g.tr.s < g.world.dumpS - 40.f && g.tr.s > g.world.stops[0].s + 20.f);   // a part of the way back, not the whole street
      CHECK(g.tr.nextStop == g.goals.kStop && g.tr.ap == Ap::Drive && std::fabs(g.tr.speed) < 0.5f && g.tr.pos.y < 0.2f);
      CHECK(g.pl[0].seat == Seat::Driver && distXZ(g.pl[0].pos, g.tr.pos) < 5.f);   // the driver flew along
      CHECK(glSane(g));
    }
    CHECK(g.goals.hungryT > 0.f);                                                   // and the screen says what is missing
    // 2. the second arrival is let in, full or not
    glDriveTo(g, 16.f);
    for (int i = 0; i < 60 * 12 && g.outcome == Outcome::Running; i++) { g.pl[0].in.a = true; g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(g.outcome == Outcome::Win && g.goals.kicks == 1 && g.goals.grudge && g.medal <= 1);
  }
  // 2b. anything the truck eats counts, not only bins: no kick, no grumbling
  for (int kind = 0; kind < 3; kind++) {
    Game g = glGame(11, 1, -1, Ctl::Human); g.enterTruck(g.pl[0], Seat::Driver);
    if (kind == 0) g.st.itemsFed = g.goals.need;
    if (kind == 1) { g.up.eaten[(int)UpKind::Tree] = g.st.itemsFed = g.goals.need; }
    if (kind == 2) { const int n = (g.goals.need + 4) / 5; g.up.eaten[(int)UpKind::House] = g.st.itemsFed = n; }
    glDriveTo(g, 16.f);
    for (int i = 0; i < 60 * 12 && g.outcome == Outcome::Running; i++) { g.pl[0].in.a = true; g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(g.outcome == Outcome::Win && g.goals.kicks == 0 && !g.goals.grudge);
  }
  // 3. the gate never wants more bins than are still to be had
  {
    Game g = glGame(12, 2);
    const int want = g.goals.want;
    for (Item& it : g.items) if (it.alive && (itemDef(it.id).flags & F_BIN)) g.killItem((int)(&it - g.items.data()));
    glStep(g, 0.1f);
    CHECK(g.goalsNeed() == 0 && g.goals.need == 0 && want > 0);
    Game h = glGame(12, 2); h.st.itemsFed = 4; int keep = 2;
    for (size_t i = 0; i < h.items.size(); i++) if (h.items[i].alive && (itemDef(h.items[i].id).flags & F_BIN) && h.items[i].id != ItemId::BinEmpty) { if (keep > 0) keep--; else h.killItem((int)i); }
    CHECK(h.goalsNeed() <= 6);
  }
  // 4. easy asks for less than hard, and the numbers are sensible
  { Game e = glGame(13, 1, -1, Ctl::Idle, 0.f, 0), h = glGame(13, 1, -1, Ctl::Idle, 0.f, 2); CHECK(e.goals.want < h.goals.want); }
  // 5. an idle crew with chaos off is still carried to the dump (the second arrival is let through grudgingly, bronze at most)
  for (int sh = 1; sh <= SHIFT_COUNT; sh++) {
    Game g = glGame(11, sh);
    for (int i = 0; i < 60 * 1500 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(g.outcome == Outcome::Win); CHECK(g.goals.grudge && g.goals.kicks == 1 && g.medal == 1);
    CHECK(!g.nanFound && !g.outOfWorld && g.maxStuck < 30.f);
  }
  // 6. a crew that feeds enough walks straight in (no kick), at full medals
  { Game g = glGame(11, 1, -1, Ctl::Bot);
    for (int i = 0; i < 60 * 1500 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(g.outcome == Outcome::Win); CHECK(g.goals.kicks == 0 && !g.goals.grudge); }
}

static void testGoalsLevels() {
  Game g = glGame(21, 1, -1, Ctl::Idle, 1.f);
  CHECK(g.goals.level == 1 && g.goalsChaosMul() > 0.5f && g.goalsExtraAct() == 0);
  int last = 1;
  for (int i = 0; i < 60 * 330; i++) { g.step(tune::SIM_DT); g.events.clear(); if (i == 60 * 100) g.t = 322.f; if (g.outcome != Outcome::Running) break; CHECK(g.goals.level >= last); last = g.goals.level; }
  CHECK(g.goals.level >= 4 || g.outcome != Outcome::Running);
  // from level 3 on: more pressure on normal and hard, less than today on easy at level 1-2
  { Game e = glGame(21, 1, -1, Ctl::Idle, 1.f, 0); CHECK(e.goalsChaosMul() < 1.f);
    Game n = glGame(21, 1, -1, Ctl::Idle, 1.f, 1); n.goals.level = 4; CHECK(n.goalsChaosMul() > 1.f && n.goalsExtraAct() >= 1); n.goals.level = 1; CHECK(n.goalsChaosMul() <= 1.f); }
  // a night shift starts higher
  { GameCfg gc; gc.seed = 5; gc.shift = 3; gc.night = 2; gc.startLevel = 3; gc.twist = 1; std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Idle; ps[i].ch = i; }
    Game n; n.init(gc, ps); CHECK(n.goals.level == 3 && n.goals.twist == 1 && n.goals.night == 2); }
}

// stand in a whole job: make its real counter move, then check the job closes with the reward
static bool glComplete(Game& g, int kind) {
  Goals& G = g.goals;
  g.goalsStartJob(kind);
  CHECK(G.job.active && G.job.kind == kind && !G.job.title.empty());
  const int n = G.job.target;
  const Vector3 near = g.hopperMouth();
  switch ((JobKind)kind) {
    case JobKind::Gnomes: for (int i = 0; i < n; i++) { int k = g.spawnItem(ItemId::Gnome, near, v3(), -1); g.feedItem(k, 0); } break;
    case JobKind::Pink: { int k = g.spawnItem(ItemId::Flamingo, near, v3(), -1); g.feedItem(k, 0); break; }
    case JobKind::Throw: for (int i = 0; i < n; i++) { int k = g.spawnItem(ItemId::Pizza, near, v3(), -1); g.items[k].thrownBy = 0; g.items[k].thrownT = 0.5f; g.feedItem(k, 0); } break;
    case JobKind::Bins: for (int i = 0; i < n; i++) { int k = g.spawnItem(ItemId::BinWheelie, near, v3(), -1); g.items[k].content = 0; g.feedItem(k, 0); } break;
    case JobKind::Tree: g.up.eaten[(int)UpKind::Tree] += n; break;
    case JobKind::Car: g.up.eaten[(int)UpKind::Car] += n; break;
    case JobKind::Combo: g.combo = n; g.comboT = 5.f; break;
    case JobKind::Crunch: g.st.perfectCrushes += n; break;
    case JobKind::Lift: { int k = g.spawnItem(ItemId::Sofa, g.pl[0].pos, v3(), -1); g.items[k].st = IState::Held; g.items[k].h1 = 0; g.items[k].h2 = 1; g.pl[0].held = k; g.pl[1].held = k; break; }
    case JobKind::GiveBack: { int k = g.spawnItem(ItemId::Gnome, g.pl[0].pos, v3(), -1); g.pl[0].held = k; g.items[k].st = IState::Held; g.items[k].h1 = 0; glStep(g, 0.05f); g.pl[0].held = -1; g.st.returns++; break; }
    case JobKind::Dance: g.pl[0].tauntT = 1.f; g.pl[1].tauntT = 1.f; break;
    case JobKind::Honk: g.st.honks += n; break;
    case JobKind::TwoHouses: case JobKind::House: g.housesServed += n; break;
    case JobKind::NoFire: glStep(g, G.job.limit + 1.f); break;
    default: break;
  }
  glStep(g, 0.1f);
  return !G.job.active && G.result == 1;
}

static void testGoalsJobs() {
  CHECK(JOB_COUNT >= 14);
  // every job can be completed, and rewards and the golden streak work
  for (int k = 0; k < JOB_COUNT; k++) {
    Game g = glGame(31, 1, -1, Ctl::Idle, 0.02f);
    g.goals.nextJob = 1e9f; g.tr.stab = 60.f; const int done0 = g.goals.done, score0 = g.score;
    bool ok = glComplete(g, k); if (!ok) std::fprintf(stderr, "job %d (%s) not completed: active %d result %d shown %d target %d\n", k, Game::jobName(k), (int)g.goals.job.active, g.goals.result, g.goals.job.shown, g.goals.job.target);
    CHECK(ok);
    CHECK(g.goals.done == done0 + 1 && g.score > score0 && g.tr.stab > 60.f && glSane(g));
  }
  // three in a row: golden truck, double points
  { Game g = glGame(32, 1, -1, Ctl::Idle, 0.02f); g.goals.nextJob = 1e9f;
    for (int k : {(int)JobKind::Honk, (int)JobKind::Crunch, (int)JobKind::Combo}) { glComplete(g, k); g.goals.nextJob = 1e9f; }
    CHECK(g.goals.golden > 10.f && g.goals.streak == 0);
    glStep(g, 0.1f); int s0 = g.score; g.score += 10; glStep(g, 0.05f); CHECK(g.score - s0 >= 20 && g.score - s0 < 25);
    glStep(g, 16.f); CHECK(g.goals.golden == 0.f); }
  // a failed job: harmless, the streak is gone, next job comes later
  { Game g = glGame(33, 1, -1, Ctl::Idle, 0.02f), same = glGame(33, 1, -1, Ctl::Idle, 0.02f); g.goals.nextJob = same.goals.nextJob = 1e9f; g.goals.streak = 2;
    g.goalsStartJob((int)JobKind::Honk); for (int i = 0; i < 130 && g.goals.job.active; i++) { glStep(g, 1.f); glStep(same, 1.f); }   // (its clock may pause)
    CHECK(!g.goals.job.active && g.goals.failed == 1 && g.goals.streak == 0 && g.goals.result == -1 && glSane(g));
    CHECK(g.tr.stab >= same.tr.stab - 0.5f); }                                       // the same street without the job: no difference for the truck
  // jobs are offered every so often, only possible ones, never the same twice in a shift
  { Game g = glGame(34, 2, -1, Ctl::Bot, 1.f);
    std::vector<int> seen; bool wasActive = false;
    for (int i = 0; i < 60 * 900 && g.outcome == Outcome::Running; i++) {
      g.step(tune::SIM_DT); g.events.clear();
      if (g.goals.job.active && !wasActive) { seen.push_back(g.goals.job.kind); CHECK(g.goalsJobPossible(g.goals.job.kind) || g.goals.job.t > 0.f); }
      wasActive = g.goals.job.active;
    }
    CHECK(seen.size() >= 4);
    for (size_t a = 0; a < seen.size(); a++) for (size_t b = a + 1; b < seen.size() && b < JOB_COUNT; b++) CHECK(seen[a] != seen[b]);
    CHECK(g.goals.done + g.goals.failed >= 3); }
  // no jobs in the practice yard
  { GameCfg gc; gc.practice = true; std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Idle; }
    Game g; g.init(gc, ps); glStep(g, 120.f); CHECK(!g.goals.on && g.goals.offered == 0); }
}

static void testGoalsTwists() {
  CHECK(TWIST_COUNT >= 6);
  for (int t = 0; t < TWIST_COUNT; t++) {
    CHECK(std::string(twistName(t)).size() > 3 && std::string(twistHint(t)).size() > 3);
    for (int sh = 1; sh <= SHIFT_COUNT; sh += 2) {
      Game g = glGame(41 + t, sh, t, Ctl::Bot, 1.f);
      CHECK(g.goals.twist == t);
      for (int i = 0; i < 60 * 150 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); CHECK(glSane(g)); if (!glSane(g)) break; }
      CHECK(!g.nanFound && !g.outOfWorld && g.maxStuck < 30.f);
    }
  }
  // MOON: low gravity.  GIANT: some items twice the size, worth triple and heavy.
  { Game g = glGame(51, 1, (int)Twist::Moon); CHECK(g.gravity() < 12.f); }
  { Game g = glGame(52, 1, (int)Twist::Giant); CHECK(g.goals.giants >= 3);
    int k = -1; for (size_t i = 0; i < g.items.size(); i++) if (g.items[i].alive && g.items[i].scale > 1.5f) { k = (int)i; break; }
    CHECK(k >= 0 && g.goalsHeavy(g.items[k]));
    g.items[k].junk = false; int pts = itemDef(g.items[k].id).pts; g.items[k].owned = false; g.items[k].lot = -1; int s0 = g.score; g.feedItem(k, 0); glStep(g, 0.05f);
    CHECK(g.score - s0 >= pts * 3); }
  // HUNGRY HOUR: double points
  { Game g = glGame(53, 1, (int)Twist::Hungry); glStep(g, 0.1f); int s0 = g.score; g.score += 10; glStep(g, 0.05f); CHECK(g.score - s0 == 20); }
  // SHY BINS: a full bin hops away from one person, freezes when two corner it
  { Game g = glGame(54, 1, (int)Twist::ShyBins); int k = -1;
    for (size_t i = 0; i < g.items.size(); i++) if (g.items[i].alive && (itemDef(g.items[i].id).flags & F_BIN) && g.items[i].id != ItemId::BinEmpty) { k = (int)i; break; }
    CHECK(k >= 0);
    g.tr.pos = g.items[k].pos + v3(10, 0, 0);
    g.pl[0].pos = g.items[k].pos + v3(2.f, 0, 0); g.pl[1].pos = g.items[k].pos + v3(40.f, 0, 0);
    g.items[k].st = IState::Rest; g.items[k].vel = v3(); V3 p0 = g.items[k].pos;
    glStep(g, 0.05f); CHECK(g.items[k].st == IState::Fly && g.items[k].vel.y > 2.f);
    glStep(g, 2.5f); CHECK(distXZ(g.items[k].pos, p0) > 1.5f); }
  { Game g = glGame(54, 1, (int)Twist::ShyBins); int k = -1;
    for (size_t i = 0; i < g.items.size(); i++) if (g.items[i].alive && (itemDef(g.items[i].id).flags & F_BIN) && g.items[i].id != ItemId::BinEmpty) { k = (int)i; break; }
    g.tr.pos = g.items[k].pos + v3(10, 0, 0); g.items[k].st = IState::Rest; g.items[k].vel = v3(); V3 p0 = g.items[k].pos;
    g.pl[0].pos = p0 + v3(2.f, 0, 0); g.pl[1].pos = p0 + v3(-2.f, 0, 0);
    glStep(g, 0.05f); CHECK(g.items[k].st == IState::Rest && distXZ(g.items[k].pos, p0) < 0.6f); }
  // SNEAKY GNOMES: a gnome nobody looks at creeps towards the truck
  { Game g = glGame(55, 1, (int)Twist::Sneaky); int k = g.spawnItem(ItemId::Gnome, g.tr.pos + v3(30, 0, 0), v3(), 0); g.items[k].st = IState::Rest;
    V3 gp = g.items[k].pos; g.tr.pos = gp + v3(20, 0, 0);
    for (Player& p : g.pl) { p.pos = gp + v3(60, 0, 0); p.yaw = 1.57f; }
    float d0 = distXZ(g.items[k].pos, g.tr.pos); glStep(g, 3.f);
    CHECK(distXZ(g.items[k].pos, g.tr.pos) < d0 - 2.f || !g.goals.riders.empty());
    // ... and freezes when somebody looks
    Game h = glGame(55, 1, (int)Twist::Sneaky); k = h.spawnItem(ItemId::Gnome, h.tr.pos + v3(30, 0, 0), v3(), 0); h.items[k].st = IState::Rest; V3 hp = h.items[k].pos; h.tr.pos = hp + v3(20, 0, 0);
    for (Player& p : h.pl) { p.pos = hp + v3(10, 0, 0); p.yaw = -1.57f; }
    glStep(h, 2.f); CHECK(distXZ(h.items[k].pos, hp) < 0.5f); }
  // BUTTER STREET: the road slips, the yard does not.  WINDY: gusts come.
  { Game g = glGame(56, 1, (int)Twist::Butter); CHECK(g.slipAt(g.tr.pos) > 0.3f); CHECK(g.slipAt(g.tr.pos + v3(25, 0, 0)) < 0.1f); CHECK(g.goalsGrip() < 1.f); }
  { Game g = glGame(57, 1, (int)Twist::Windy); bool gust = false; for (int i = 0; i < 60 * 15; i++) { g.step(tune::SIM_DT); g.events.clear(); if (g.windT > 0) gust = true; } CHECK(gust); }
  // BOING DAY: things bounce higher, a bounced shot into the truck scores extra, a thrown tree hops before it stays
  { auto peak = [](int twist) { Game g = glGame(59, 1, twist); const int k = g.spawnItem(ItemId::Gnome, g.tr.pos + v3(30, 6, 0), v3(), 0); g.items[k].st = IState::Fly;
      float top = 0; bool hit = false; for (int i = 0; i < 180; i++) { g.step(tune::SIM_DT); g.events.clear(); const float y = g.items[k].pos.y; if (y <= 0.01f) hit = true; else if (hit) top = std::max(top, y); }
      return top; };
    CHECK(peak((int)Twist::Boing) > peak(-1) + 1.5f); }
  { auto shot = [](int bounces) { Game g = glGame(60, 1, (int)Twist::Boing); const int k = g.spawnItem(ItemId::Gnome, g.tr.pos + v3(30, 0, 0), v3(), 0);
      g.items[k].thrownBy = 0; g.items[k].bounces = bounces; g.items[k].junk = false; g.items[k].owned = false; const int s0 = g.score; g.feedItem(k, 0); return g.score - s0; };
    CHECK(shot(1) == shot(0) + 10); CHECK(shot(3) == shot(0) + 20); CHECK(shot(9) == shot(0) + 25); }
  { Game g = glGame(61, 1, (int)Twist::Boing); g.pl[0].pos = g.tr.pos + v3(6, 0, 0); bool hopped = false;
    for (int i = 0; i < 60 * 20 && !hopped; i++) { g.step(tune::SIM_DT); g.events.clear(); for (const Item& it : g.items) if (it.alive && it.st == IState::Fly && it.pos.y > 1.5f) hopped = true; }
    CHECK(hopped); }
  // no twist unless asked for
  { Game g = glGame(58, 1); CHECK(g.goals.twist == -1); glStep(g, 5.f); CHECK(g.gravity() > 21.f); }
}

static void testGoals() {
  testGoalsGate();
  testGoalsLevels();
  testGoalsJobs();
  testGoalsTwists();
}
