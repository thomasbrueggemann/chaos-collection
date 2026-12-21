// Frostbite Village (src/sim/places/snow.cpp): the ice is there and slippery, the truck skates across it without getting stuck,
// snow slides off a roof onto whoever stands in the front yard (and the heap melts away), the runaway snowball rolls and bursts.

static Game snGame(uint64_t seed, bool bots) {
  GameCfg gc; gc.seed = seed; gc.shift = 4; gc.chaos = 0.f; gc.steal = 0.f;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = bots ? Ctl::Bot : Ctl::Human; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps); return g;
}

static void testPlaceSnow() {
  // 1. ice patches on the road and the pavements, and they really are slippery (the middle more than the edge, nothing off them)
  {
    Game g = snGame(3, false);
    CHECK(g.world.place == Place::Snow);
    int ice = 0, road = 0; float firstS = 1e9f;
    for (const Patch& p : g.world.patches) {
      if (p.k != PatchKind::Ice) continue;
      ice++;
      CHECK(g.slipAt(p.c) > 0.6f);
      const float s = g.world.route.project(p.c);
      if (std::fabs(g.world.route.latOf(p.c, s)) < 4.6f) { road++; firstS = std::min(firstS, s); }
    }
    CHECK(ice >= 6); CHECK(road >= 3);
    CHECK(firstS < 80.f);                                   // the first one comes early (the truck meets it within the first minute)
    bool dry = false;
    for (float s = 5.f; s < 60.f && !dry; s += 1.f) { const V3 q = g.world.route.posAt(s, -14.f); if (g.slipAt(q) < 0.01f) dry = true; }
    CHECK(dry);
  }
  // 2. a whole shift with the bots: everything happens, the truck is never stuck on the ice, everything clears up again
  for (uint64_t seed : {3ull, 8ull}) {
    Game g = snGame(seed, true);
    float stuck = 0, worst = 0, lastS = g.tr.s, slipped = 0;
    for (int i = 0; i < 60 * 300 && g.outcome == Outcome::Running; i++) {
      g.step(tune::SIM_DT); g.events.clear();
      if (g.plc.snow.truckIce > 0.f) slipped += tune::SIM_DT;
      if (i % 60 == 0) { if (g.tr.ap == Ap::Drive && std::fabs(g.tr.s - lastS) < 0.3f) stuck += 1.f; else stuck = 0; worst = std::max(worst, stuck); lastS = g.tr.s; }
      CHECK(std::isfinite(g.tr.pos.x) && std::isfinite(g.tr.yaw));
    }
    const SnowSim& s = g.plc.snow;
    CHECK(s.skaters >= 1);
    CHECK(slipped > 1.f);                                    // the truck did go over ice
    CHECK(worst < 8.f);
    CHECK(s.whumpfs >= 2);
    CHECK(s.balls >= 1);
    CHECK(s.ballBursts >= s.balls - (s.ball ? 1 : 0));
    CHECK(std::fabs(s.truckYawOff) < 0.5f);
  }
  // 3. a roof lets go over somebody in the front yard: a creak, then WHUMPF within two seconds, a snowy hat; the heap melts away
  {
    Game g = snGame(5, false);
    for (int k = 0; k < 60 * 6; k++) { g.step(tune::SIM_DT); g.events.clear(); }
    int lot = -1;
    for (int i = 0; i < (int)g.world.lots.size() && lot < 0; i++) { const Lot& l = g.world.lots[i]; const int st = l.style % 5; if (l.kind == LotKind::Chalet && !l.gone && (st == 0 || st == 3 || st == 4)) lot = i; }
    CHECK(lot >= 0);
    if (lot >= 0) {
      const Lot& l = g.world.lots[lot];
      Player& p = g.pl[0]; g.dropHeld(p, true); p.seat = Seat::None; p.st = PState::Walk; p.vel = v3();
      p.pos = toWorld(v3(0.5f, 0, l.hd + 2.6f), V3{l.center.x, 0, l.center.z}, l.yaw); p.pos.y = 0;
      SnowSim& s = g.plc.snow; s.wNext = s.t; s.bNext = 1e9f; const int before = s.whumpfs;
      for (int k = 0; k < 60 * 3; k++) { g.pl[0].pos = p.pos; g.pl[0].vel = v3(); g.step(tune::SIM_DT); g.events.clear(); }
      CHECK(s.whumpfs == before + 1);
      CHECK(s.hat[0] > 0.f);
      CHECK(s.bare[lot] >= 0.f);
      CHECK(!s.heaps.empty());
      for (int k = 0; k < 60 * 40; k++) { g.step(tune::SIM_DT); g.events.clear(); }
      CHECK(s.wLot < 0);
      bool old = false; for (const SnowSim::Heap& h : s.heaps) if (h.age > h.life) old = true;
      CHECK(!old);
    }
  }
  // 4. the runaway snowball: it starts, rolls, bursts (on the truck, someone, or a wall) and leaves only a heap
  {
    Game g = snGame(6, false);
    for (int k = 0; k < 60 * 8; k++) { g.step(tune::SIM_DT); g.events.clear(); }
    SnowSim& s = g.plc.snow; s.bNext = s.t; s.wNext = 1e9f;
    bool seen = false; int k = 0;
    for (; k < 60 * 20; k++) { g.step(tune::SIM_DT); g.events.clear(); if (s.ball) seen = true; if (seen && !s.ball) break; }
    CHECK(seen); CHECK(!s.ball); CHECK(s.ballBursts == 1);
    CHECK(k < 60 * 12);
  }
}
