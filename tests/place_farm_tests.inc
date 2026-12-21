// Pumpkin Farm Lane (src/sim/places/farm.cpp): cows on the road stop the truck and always clear, honks and shoves move them,
// wind gusts roll hay bales across the lane, mud slows the crew. Deterministic and short.

static Game farmGame(uint64_t seed, Ctl ctl, float chaos = 1.f) {
  GameCfg gc; gc.seed = seed; gc.shift = 3; gc.chaos = chaos;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = ctl; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps); return g;
}
static void farmStep(Game& g, float secs, bool follow = true) {   // idle crew standing right behind the truck (so it never waits for them)
  for (int i = 0, n = (int)(secs * 60.f); i < n; i++) {
    if (follow) for (Player& p : g.pl) if (p.ctl == Ctl::Idle) { p.pos = g.tr.pos - fwdFromYaw(g.tr.yaw) * 7.f + rightOf(g.tr.yaw) * (p.idx ? 1.5f : -1.5f); p.pos.y = 0; p.vel = v3(); }
    g.step(tune::SIM_DT); g.events.clear();
  }
}
static int farmCrossingCows(const Game& g) { int n = 0; for (const Cow& c : g.plc.farm.cows) if (c.st == CowSt::ToRoad || c.st == CowSt::Block) n++; return n; }
// bring the crew next to the truck and start a crossing now
static bool farmForceCrossing(Game& g) {
  for (int k = 0; k < 40 && g.plc.farm.crossT <= 0; k++) { g.plc.farm.crossNext = 0; farmStep(g, 0.5f); }
  if (g.plc.farm.crossT <= 0) { std::printf("no crossing: ap %d tr.s %.1f speed %.2f crossNext %.1f cows %d t %.1f\n", (int)g.tr.ap, g.tr.s, g.tr.speed, g.plc.farm.crossNext, (int)g.plc.farm.cows.size(), g.t); for (const Cow& c : g.plc.farm.cows) std::printf("  cow s %.1f lat %.1f st %d\n", g.world.route.project(c.pos), g.world.route.latOf(c.pos, g.world.route.project(c.pos)), (int)c.st); }
  return g.plc.farm.crossT > 0;
}

static void testFarm() {
  { // the place is dressed: herd, hens, mud, farm buildings and scenery
    Game g = farmGame(3, Ctl::Bot);
    CHECK(g.world.place == Place::Farm);
    CHECK(g.plc.farm.cows.size() >= 12); CHECK(g.plc.farm.hens.size() >= 10);
    int mud = 0; for (const Patch& p : g.world.patches) mud += p.k == PatchKind::Mud; CHECK(mud >= 6);
    int fh = 0, barn = 0; for (const Lot& l : g.world.lots) { fh += l.kind == LotKind::Farmhouse; barn += l.kind == LotKind::Barn; } CHECK(fh >= 8); CHECK(barn >= 5);
    int kinds[(int)PropKind::COUNT]{}; for (const Prop& p : g.world.props) kinds[(int)p.kind]++;
    CHECK(kinds[(int)PropKind::Rail] > 20); CHECK(kinds[(int)PropKind::Windmill] == 2); CHECK(kinds[(int)PropKind::FarmPole] > 8); CHECK(kinds[(int)PropKind::Lamp] == 0); CHECK(kinds[(int)PropKind::Hydrant] == 0);
    // mud slows walking
    const Patch* m = nullptr; for (const Patch& p : g.world.patches) if (p.k == PatchKind::Mud) { m = &p; break; }
    if (m) { CHECK(g.placeDrag(m->c) < 0.7f); CHECK(g.placeDrag(m->c + v3(m->r + 2.f, 0, 0)) > 0.99f || g.placeDrag(m->c + v3(m->r + 2.f, 0, 0)) < 0.7f); }
  }
  { // a crossing stops the truck, and the cow wanders off by herself (nobody honks or shoves)
    Game g = farmGame(5, Ctl::Idle);
    farmStep(g, 2.f);
    CHECK(farmForceCrossing(g));
    float stopped = 0, t = 0; bool cleared = false;
    while (t < 25.f) { farmStep(g, 0.1f); t += 0.1f; if (g.plc.farm.blocking && std::fabs(g.tr.speed) < 0.3f) stopped += 0.1f; if (farmCrossingCows(g) == 0) { cleared = true; break; } }
    CHECK(cleared); CHECK(t < 17.f); CHECK(stopped > 0.5f); CHECK(g.plc.farm.maxBlock < 11.f); CHECK(g.maxStuck < 5.f);
    std::printf("farm: crossing cleared alone in %.1fs, truck held %.1fs\n", t, stopped);
  }
  { // cows and hens can be carried, set down and tossed; they land on their feet, and the truck never eats one
    for (int kind = 1; kind <= 2; kind++) for (int how = 0; how < 3; how++) {      // how: 0 set down, 1 toss, 2 offer to the truck
      Game g = farmGame(9, Ctl::Human, 0.f); FarmSim& F = g.plc.farm; Player& p = g.pl[0]; const size_t cows = F.cows.size(), hens = F.hens.size();
      auto step = [&](float secs, bool a, bool b) { for (int i = 0; i < (int)(secs * 60.f + 0.5f); i++) { PadFrame f; f.a = a; f.b = b; g.setInput(0, f); g.setInput(1, PadFrame{}); g.step(tune::SIM_DT); g.events.clear(); } };
      int got = 0;
      for (int i = 0; i < (int)(kind == 2 ? cows : hens) && !got; i++) {
        const V3 at = kind == 2 ? F.cows[i].pos : F.hens[i].pos; p.pos = at + v3(kind == 2 ? 1.6f : 1.f, 0, 0); p.pos.y = 0; p.yaw = p.visYaw = yawFromDir(-1.f, 0); p.vel = v3(); p.st = PState::Walk;
        step(0.05f, false, false); step(0.05f, true, false); got = farmCarry(g, p);
      }
      CHECK(got == kind); step(0.3f, false, false); CHECK(farmCarry(g, p) == kind); CHECK(p.held < 0);
      if (how == 2) { p.pos = g.hopperPos() - fwdFromYaw(g.tr.yaw) * 1.5f; p.pos.y = 0; step(0.05f, true, false); CHECK(farmCarry(g, p) == kind); step(0.2f, false, false); p.pos = g.world.route.posAt(g.tr.s - 30.f > 5.f ? g.tr.s - 30.f : g.tr.s + 40.f, 12.f); p.pos.y = 0; step(0.1f, false, false); }
      step(0.05f, how != 1, how == 1); step(3.f, false, false); CHECK(farmCarry(g, p) == 0);
      CHECK(F.cows.size() == cows && F.hens.size() == hens); for (const Cow& c : F.cows) CHECK(c.pos.y == 0.f && c.by < 0); for (const Chicken& h : F.hens) CHECK(h.pos.y == 0.f && h.by < 0); CHECK(!g.nanFound);
    }
  }
  { // two honks always shoo the cows
    Game g = farmGame(6, Ctl::Idle);
    farmStep(g, 2.f);
    CHECK(farmForceCrossing(g));
    for (int k = 0; k < 2; k++) { g.tr.hornCd = 0; g.honkTruck(0); farmStep(g, 0.2f); }
    CHECK(farmCrossingCows(g) == 0); CHECK(g.plc.farm.shooed >= 1);
    farmStep(g, 1.f); CHECK(!g.plc.farm.blocking);
  }
  { // a shove: walk a player into a cow on the lane
    Game g = farmGame(7, Ctl::Idle);
    farmStep(g, 2.f);
    CHECK(farmForceCrossing(g));
    int ci = -1; for (int i = 0; i < (int)g.plc.farm.cows.size(); i++) if (g.plc.farm.cows[i].st == CowSt::ToRoad || g.plc.farm.cows[i].st == CowSt::Block) ci = i;
    CHECK(ci >= 0);
    if (ci >= 0) {
      Player& p = g.pl[0]; p.ctl = Ctl::Human;
      for (int k = 0; k < 240 && g.plc.farm.shoves == 0; k++) {
        const Cow& c = g.plc.farm.cows[ci];
        if (k == 0) { p.pos = c.pos + v3(3.f, 0, 0); p.vel = v3(); }
        V3 d = normXZ(c.pos - p.pos); PadFrame f; const V3 r = rightOf(p.camYaw), fw = fwdFromYaw(p.camYaw); f.sx = d.x * r.x + d.z * r.z; f.sy = d.x * fw.x + d.z * fw.z; g.setInput(0, f);
        g.step(tune::SIM_DT); g.events.clear();
        CHECK(distXZ(p.pos, g.plc.farm.cows[ci].pos) > kCowR + tune::PLAYER_RADIUS - 0.25f);   // nobody walks into a cow
      }
      CHECK(g.plc.farm.shoves >= 1);
    }
  }
  { // wind rolls hay bales across the lane; they are real items that can be fed
    Game g = farmGame(8, Ctl::Idle);
    farmStep(g, 2.f);
    g.plc.farm.gustNext = 0; farmStep(g, 0.1f);
    CHECK(g.plc.farm.balesRolled >= 1);
    std::vector<std::pair<int, V3>> start; for (const BaleRoll& b : g.plc.farm.bales) start.push_back({b.item, g.items[b.item].pos});
    farmStep(g, 6.f);
    float moved = 0; for (auto& s : start) if (g.items[s.first].alive) moved = std::max(moved, distXZ(s.second, g.items[s.first].pos));
    CHECK(moved > 10.f);
    farmStep(g, 12.f);
    for (auto& s : start) if (g.items[s.first].alive) CHECK(lenXZ(g.items[s.first].vel) < 3.f);   // and they settle
    for (auto& s : start) if (g.items[s.first].alive) { int sc = g.score; g.feedItem(s.first, 0); CHECK(g.score > sc); CHECK(g.plc.farm.balesFed == 1); break; }
  }
  { // whole shifts with bots: cows cross several times (the first within 90 s), bales roll, the truck never stays stuck
    for (uint64_t seed : {1ull, 2ull, 3ull}) {
      Game g = farmGame(seed, Ctl::Bot);
      float first = -1;
      for (int i = 0; i < 60 * 600 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); if (first < 0 && g.plc.farm.crossings > 0) first = g.t; }
      const FarmSim& F = g.plc.farm;
      std::printf("farm seed %llu: %s t=%.0f crossings %d (first %.0fs) shooed %d shoves %d maxBlock %.1f bales %d hits %d bounces %d fed %d stuck %.1f\n", (unsigned long long)seed,
                  g.outcome == Outcome::Win ? "win" : (g.outcome == Outcome::Lose ? "LOST" : "running"), g.t, F.crossings, first, F.shooed, F.shoves, F.maxBlock, F.balesRolled, F.baleHits, F.baleBounces, F.balesFed, g.maxStuck);
      CHECK(g.outcome != Outcome::Running); CHECK(F.crossings >= 3); CHECK(first > 0 && first < 90.f); CHECK(F.maxBlock < 11.f);
      CHECK(F.balesRolled >= 3); CHECK(!g.nanFound && !g.outOfWorld); CHECK(g.maxStuck < 30.f);
    }
  }
}
