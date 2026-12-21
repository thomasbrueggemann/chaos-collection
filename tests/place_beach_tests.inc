// Seagull Bay (src/sim/places/beach.cpp): the tide comes, floats things landward, shoves walkers gently, puts fires out, washes
// surprises up and goes again; nothing is ever lost to the sea; the thief gull lets go when honked at. Deterministic, no window.

static Game bchGame(uint64_t seed, Ctl ctl = Ctl::Human) {
  GameCfg gc; gc.seed = seed; gc.shift = 2; gc.chaos = 1.f; gc.steal = 0.f;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = ctl; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps);
  return g;
}
static void bchStep(Game& g, int n = 1) { for (int i = 0; i < n; i++) { for (int k = 0; k < 2; k++) g.setInput(k, PadFrame{}); g.step(tune::SIM_DT); g.events.clear(); } }
static V3 bchAt(const Game& g, float s, float seaLat) { return g.world.route.posAt(s, (float)g.world.seaSide * seaLat); }

static void testBeach() {
  // 1. the place is a beach, and the tide comes several times a shift, the first one within about a minute
  for (uint64_t seed : {21ull, 23ull}) {
    Game g = bchGame(seed, Ctl::Idle);
    CHECK(g.world.place == Place::Beach && g.world.seaSide != 0);
    float first = -1, longest = 0, inWave = 0; int starts = 0, prev = 0;
    for (int i = 0; i < 60 * 175 && g.outcome == Outcome::Running; i++) {
      bchStep(g);
      const BeachSim& b = g.plc.beach;
      if (b.phase == 1 && prev == 0) { starts++; if (first < 0) first = g.t; }
      inWave = b.phase ? inWave + tune::SIM_DT : 0.f; longest = std::max(longest, inWave);
      prev = b.phase;
      CHECK(std::isfinite(b.reach) && b.reach >= 0.f && b.reach <= 1.05f);
    }
    CHECK(first > 45.f && first < 75.f);
    CHECK(starts >= 3);
    CHECK(longest < 14.f);                            // it always drains again
    CHECK(g.plc.beach.washed >= starts);              // every wave brings at least one surprise
    CHECK(!g.nanFound);
  }
  // 2. one wave, staged: things on the sand float landward and stay on the beach, a fire goes out, the walker is shoved not felled
  {
    Game g = bchGame(31);
    bchStep(g, 60);
    BeachSim& b = g.plc.beach;
    const float s = g.tr.s + 6.f, sea = g.world.seaLat;
    for (Item& it : g.items) if (it.alive && distXZ(it.pos, g.world.route.posAt(s)) < 30.f && it.pinned < 0) it.alive = false;   // a clear stage
    int ball = g.spawnItem(ItemId::BeachBall, bchAt(g, s, 16.f));
    int sofa = g.spawnItem(ItemId::Sofa, bchAt(g, s + 4.f, 14.f));
    int lost = g.spawnItem(ItemId::Duck, bchAt(g, s - 5.f, sea + 7.f));     // thrown into the sea
    g.items[sofa].fire = 0.6f;
    Player& p = g.pl[0]; p.pos = bchAt(g, s - 2.f, 9.f); p.vel = v3(); p.st = PState::Walk;
    g.pl[1].pos = bchAt(g, s + 2.f, -9.f);
    g.tr.speed = 0; g.tr.ap = Ap::Park; g.tr.countdown = 60.f;
    b.next = 0.05f;
    float l0 = beachSeaLat(g, g.items[ball].pos);
    bool dousedSeen = false, everBeyond = false; int shoved0 = b.shoved;
    for (int i = 0; i < 60 * 16; i++) {
      g.tr.speed = 0; g.tr.countdown = 60.f;
      bchStep(g);
      if (g.items[sofa].alive && g.items[sofa].fire <= 0.f) dousedSeen = true;
      if (b.phase == 0 && b.waves > 0 && g.items[ball].alive && beachSeaLat(g, g.items[ball].pos) > sea) everBeyond = true;
      CHECK(p.st != PState::Tumble && p.st != PState::Fly);     // a person keeps their feet
    }
    CHECK(b.waves == 1 && b.phase == 0 && b.reach == 0.f);
    CHECK(g.items[ball].alive && beachSeaLat(g, g.items[ball].pos) < l0 - 2.f);   // carried up the beach
    CHECK(g.items[lost].alive && beachSeaLat(g, g.items[lost].pos) < sea);        // the sea gave the duck back
    CHECK(dousedSeen);
    CHECK(!everBeyond);
    CHECK(b.shoved > shoved0);
    CHECK(p.soak > 0.f || b.shoved > shoved0);
    for (const Item& it : g.items) if (it.alive) { CHECK(std::isfinite(it.pos.x) && std::isfinite(it.pos.z)); if (it.st == IState::Rest) CHECK(beachSeaLat(g, it.pos) < sea + 0.5f); }
  }
  // 3. the thief gull: takes a light thing near the crew, lets go when the horn sounds; the thing lands where people can reach it
  {
    Game g = bchGame(41);
    bchStep(g, 60);
    BeachSim& b = g.plc.beach;
    const float s = g.tr.s + 4.f;
    for (Item& it : g.items) if (it.alive && distXZ(it.pos, g.world.route.posAt(s)) < 30.f && it.pinned < 0) it.alive = false;
    int k = g.spawnItem(ItemId::BeachBall, bchAt(g, s, 9.f));
    g.pl[0].pos = bchAt(g, s - 6.f, 9.f); g.pl[1].pos = bchAt(g, s + 6.f, 9.f);
    b.next = 999.f; b.thiefNext = 0.01f;
    int st2 = -1;
    for (int i = 0; i < 60 * 4 && st2 < 0; i++) { bchStep(g); if (b.thief.state == 2) st2 = i; }
    CHECK(st2 >= 0 && b.thief.item == k);
    bchStep(g, 60);
    CHECK(g.items[k].pos.y > 3.f);                    // up in the air with it
    g.tr.hornCd = 0; g.honkTruck(0);
    CHECK(b.thief.state == 3 && b.gullDrops == 1);
    bchStep(g, 60 * 3);
    CHECK(g.items[k].alive && g.items[k].pos.y < 0.5f && g.items[k].st != IState::Stolen);
    CHECK(beachSeaLat(g, g.items[k].pos) < g.world.seaLat);
    bchStep(g, 60 * 4);
    CHECK(b.thief.state == 0);
  }
  // 4. deterministic
  {
    auto sig = [](uint64_t seed) { Game g = bchGame(seed, Ctl::Idle); bchStep(g, 60 * 75); char buf[160]; std::snprintf(buf, sizeof buf, "%d|%d|%d|%.3f|%.3f", g.plc.beach.waves, g.plc.beach.washed, g.score, g.tr.pos.x, g.tr.pos.z); return std::string(buf); };
    CHECK(sig(51) == sig(51));
  }
}
