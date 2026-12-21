// Neon Night Market (src/sim/places/city.cpp): the tram crossings. The rails are clear, the tram comes often and early, the autopilot
// waits at a closed crossing and always goes on, people on the rails ride the bumper and are set down beside it, things get booped off,
// a truck parked on the rails stops the tram (and then gets hopped over). Deterministic simulation only.

static Game ctGame(uint64_t seed, Ctl ctl = Ctl::Idle, float chaos = 0.f) {
  GameCfg gc; gc.seed = seed; gc.shift = 5; gc.chaos = chaos; gc.steal = 0.f;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = ctl; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps); return g;
}
static void ctStep(Game& g, int n = 1) { for (int i = 0; i < n; i++) { g.step(tune::SIM_DT); g.events.clear(); } }

static void testCity() {
  CHECK(placeOf(5) == Place::City);
  // 1. the crossings: two or three, on straight street, the rails free of buildings and street furniture, every served shop still there
  for (uint64_t seed = 1; seed <= 12; seed++) {
    Game g = ctGame(seed);
    const World& w = g.world; const int n = (int)w.crossings.size();
    if (n < 2) std::printf("city seed %d: %d crossings\n", (int)seed, n);
    CHECK(n >= 2 && n <= city::MAXX);
    for (int i = 0; i < n; i++) {
      const CityCross c = cityCross(w, i);
      CHECK(std::fabs(angDiff(w.route.yawAt(c.s - 10.f), w.route.yawAt(c.s + 10.f))) < 0.05f);
      if (i > 0) CHECK(w.crossings[i] - w.crossings[i - 1] > 60.f);
      for (const Stop& st : w.stops) CHECK(std::fabs(st.s - c.s) >= 9.9f);
      for (const Lot& l : w.lots) { float a, u; cityLocal(c, l.center, a, u); CHECK(!(std::fabs(a) < l.hw && std::fabs(u) < city::TRACK_END)); }
      for (const Prop& p : w.props) { if (p.kind == PropKind::TramPole || p.kind == PropKind::Bunting) continue; float a, u; cityLocal(c, p.pos, a, u); if (std::fabs(u) < city::TRACK_END && std::fabs(u) > 5.f) CHECK(std::fabs(a) > city::TRAM_HW + 0.2f); }
      for (float u = 6.f; u < city::TRACK_END; u += 1.f) for (int sd = -1; sd <= 1; sd += 2) { V3 q = c.o + c.r * (u * sd); bool hit = w.pointInObstacle(q, city::TRAM_HW * 0.8f); CHECK(!hit);
        if (hit) for (const Obstacle& o : w.obstacles) { V3 z = q; World w1; w1.obstacles = {o}; if (w1.pointInObstacle(z, city::TRAM_HW * 0.8f)) std::printf("  seed %d x%d u=%.0f: obstacle circle %d r %.2f hx %.1f lot %d\n", (int)seed, i, u * sd, (int)o.circle, o.r, o.hx, o.lot); } }
      for (const Item& it : g.items) if (it.alive) { float a, u; cityLocal(c, it.pos, a, u); if (std::fabs(u) < city::TRACK_END && std::fabs(u) > 5.f) CHECK(std::fabs(a) > city::TRAM_HW); }
    }
    for (const Stop& st : w.stops) CHECK(st.lot >= 0 && st.lot < (int)w.lots.size() && w.lots[st.lot].stop >= 0);
    int shops = 0; for (const Lot& l : w.lots) if (l.kind == LotKind::Shop) { shops++; CHECK(l.style >= 0 && l.style < city::SHOPS); }
    CHECK(shops > 30);
  }
  // 2. a whole shift with nobody playing: trams come early and often, the autopilot waits at closed crossings and always goes on
  for (uint64_t seed : {3ull, 7ull}) {
    Game g = ctGame(seed);
    float first = -1, maxDownOpen = 0; int seenWaits = 0;
    for (int i = 0; i < 60 * 1100 && g.outcome == Outcome::Running; i++) {
      ctStep(g);
      const CitySim& C = g.plc.city;
      if (first < 0 && C.trams > 0) first = g.t;
      maxDownOpen = std::max(maxDownOpen, C.maxDown);
      seenWaits = C.waits;
    }
    const CitySim& C = g.plc.city;
    std::printf("city seed %d: %d crossings, %d trams (first at %.0f s), autopilot waited %d times (longest %.1f s), longest closed %.1f s, shift %s at %.0f s\n",
                (int)seed, (int)g.world.crossings.size(), C.trams, first, seenWaits, C.maxWait, C.maxDown, g.outcome == Outcome::Win ? "won" : "running", g.t);
    CHECK(g.outcome == Outcome::Win); CHECK(!g.nanFound && !g.outOfWorld); CHECK(g.maxStuck < 30.f);
    CHECK(first > 0 && first < 90.f); CHECK(C.trams >= 6);
    CHECK(seenWaits >= 1); CHECK(C.maxWait < 9.f); CHECK(C.maxDown < 10.f); CHECK(C.hops == 0 && C.truckStops == 0);
  }
  // 3. a player on the rails rides the soft bumper for a moment and is set down beside the rails, steady and unhurt
  {
    Game g = ctGame(5, Ctl::Human); ctStep(g, 30);
    const CityCross c = cityCross(g.world, 1);
    g.tr.pos = g.world.route.posAt(c.s - 30.f, 1.9f); g.tr.s = c.s - 30.f;
    Player& p = g.pl[0]; p.pos = c.o + c.r * 22.f; p.vel = v3(); g.pl[1].pos = c.o + c.r * 22.f + c.f * 6.f;
    cityStartTram(g, 1, 1.f);
    float rode = 0; bool wasOn = false; float maxY = 0;
    for (int i = 0; i < 60 * 14; i++) {
      g.setInput(0, PadFrame{}); g.setInput(1, PadFrame{});
      ctStep(g);
      if (g.plc.city.carry[0] > 0) { rode += tune::SIM_DT; wasOn = true; }
      maxY = std::max(maxY, p.pos.y);
      CHECK(std::isfinite(p.pos.x) && std::isfinite(p.pos.z));
    }
    float a, u; cityLocal(c, p.pos, a, u);
    std::printf("city scoop: rode %.2f s, set down %.1f m beside the rails, %d scoops\n", rode, std::fabs(a), g.plc.city.scoops);
    CHECK(wasOn); CHECK(rode > 0.8f && rode < 2.f); CHECK(std::fabs(a) > city::TRAM_HW + 0.3f); CHECK(p.st == PState::Walk); CHECK(p.tumbles == 0); CHECK(maxY < 1.f);
    CHECK(g.plc.city.st == CitySim::Idle || g.plc.city.u > 40.f);
  }
  // 4. a crate on the rails gets booped off
  {
    Game g = ctGame(5); ctStep(g, 30);
    const CityCross c = cityCross(g.world, 0);
    g.tr.pos = g.world.route.posAt(c.s - 40.f, 1.9f); g.tr.s = c.s - 40.f;
    int k = g.spawnItem(ItemId::FruitCrate, c.o + c.r * 15.f); g.items[k].st = IState::Rest;
    cityStartTram(g, 0, 1.f);
    ctStep(g, 60 * 12);
    float a, u; cityLocal(c, g.items[k].pos, a, u);
    CHECK(g.plc.city.nudges > 0); CHECK(!g.items[k].alive || std::fabs(a) > city::TRAM_HW);
  }
  // 5. the truck parked on the rails: the tram stops short with a squeal, rings, then hops over it. Never through it.
  {
    Game g = ctGame(9); ctStep(g, 30);
    const CityCross c = cityCross(g.world, 0);
    const V3 tp = g.world.route.posAt(c.s, 1.9f); const float ty = g.world.route.yawAt(c.s);
    cityStartTram(g, 0, -1.f);
    bool through = false; float stopAt = 0; bool stopped = false;
    for (int i = 0; i < 60 * 30 && g.plc.city.st != CitySim::Idle; i++) {
      g.tr.pos = tp; g.tr.yaw = ty; g.tr.s = c.s; g.tr.speed = 0;
      ctStep(g);
      const CitySim& C = g.plc.city;
      if (C.st == CitySim::Run && C.speed < 0.1f && !stopped) { stopped = true; stopAt = g.t; }
      float ta, tu; cityLocal(c, g.tr.pos, ta, tu);
      const float front = C.dir * C.u, tn = C.dir * tu - tune::TRUCK_WID * 0.5f, tf = C.dir * tu + tune::TRUCK_WID * 0.5f;
      if (C.y < 3.6f && tf > front - city::TRAM_LEN && tn < front - 0.05f) through = true;
    }
    const CitySim& C = g.plc.city;
    std::printf("city truck on the rails: stopped %d, hopped %d, through %d, tram done %d\n", (int)stopped, C.hops, (int)through, (int)(C.st == CitySim::Idle));
    CHECK(stopped); CHECK(C.truckStops == 1); CHECK(C.hops == 1); CHECK(!through); CHECK(C.st == CitySim::Idle); (void)stopAt;
  }
  // 6. deterministic
  {
    auto sig = [](uint64_t seed) { Game g = ctGame(seed, Ctl::Bot, 1.f); ctStep(g, 60 * 150); char b[160]; std::snprintf(b, sizeof b, "%d|%d|%d|%.3f|%.3f", g.score, g.plc.city.trams, g.plc.city.scoops, g.tr.pos.x, g.plc.city.u); return std::string(b); };
    CHECK(sig(4) == sig(4));
  }
}
