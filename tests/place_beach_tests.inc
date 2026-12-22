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
  // 4. deterministic (the whale too)
  {
    auto sig = [](uint64_t seed) { Game g = bchGame(seed, Ctl::Idle); bchStep(g, 60 * 75); char buf[200]; std::snprintf(buf, sizeof buf, "%d|%d|%d|%.3f|%.3f|%d|%d|%.1f", g.plc.beach.waves, g.plc.beach.washed, g.score, g.tr.pos.x, g.tr.pos.z, g.plc.beach.whale.wave, g.plc.beach.whale.state, g.plc.beach.whale.s); return std::string(buf); };
    CHECK(sig(51) == sig(51));
  }
  // 5. the whale: a whole shift with bots. It comes exactly once, with the 2nd or 3rd wave, lands where the crew can see it, lets the
  //    truck squeeze past (the truck never touches it, never gets stuck), and the next wave takes it home
  for (uint64_t seed : {21ull, 23ull, 27ull}) {
    Game g = bchGame(seed, Ctl::Bot);
    const BeachWhale& wh = g.plc.beach.whale;
    int lands = 0, leaves = 0, prev = 0, landWave = -1; float landGap = 0, beached = 0;
    for (int i = 0; i < 60 * 700 && g.outcome == Outcome::Running; i++) {
      for (int k = 0; k < 2; k++) g.setInput(k, g.botFrame(g.pl[k], tune::SIM_DT));
      g.step(tune::SIM_DT); g.events.clear();
      if (wh.state == 3 && prev != 3) {
        lands++; landWave = g.plc.beach.waves;
        float m = 0; for (const Player& p : g.pl) m += g.world.route.project(p.pos) * 0.5f;
        landGap = std::fabs(wh.s - m);
      }
      if (wh.state == 4 && prev != 4) leaves++;
      if (wh.state == 3) beached += tune::SIM_DT;
      prev = wh.state;
    }
    if (lands != 1 || leaves != 1 || !g.tr.reachedDump) std::printf("whale seed %d: lands %d leaves %d dump %d waves %d wave %d state %d\n", (int)seed, lands, leaves, (int)g.tr.reachedDump, g.plc.beach.waves, wh.wave, wh.state);
    CHECK(lands == 1);
    CHECK(landWave >= 2 && landWave <= 4);
    CHECK(landGap < 40.f);                    // near the crew: they see it arrive
    CHECK(leaves == 1);                       // and the next wave carries it home
    CHECK(beached > 10.f && beached < 60.f);
    CHECK(g.tr.reachedDump && g.outcome == Outcome::Win);
    CHECK(g.maxStuck < 3.f);
    CHECK(wh.closest > -0.05f);               // the truck's body never pressed into the whale's: a lane stays free
    CHECK(wh.spouts >= 2);
    CHECK(!g.nanFound && !g.outOfWorld);
    std::printf("whale seed %d: wave %d, %.0f s on the street, %d spouts, closest truck %.2f m, truck stuck max %.2f s\n", (int)seed, landWave, beached, wh.spouts, wh.closest, g.maxStuck);
  }
  // 6. staged: it lands next to someone (who is nudged out, not trapped), honking makes it wiggle and spout, and a beach ball beside its
  //    blowhole goes up and lands where people can pick it up
  {
    Game g = bchGame(61);
    bchStep(g, 60);
    BeachSim& b = g.plc.beach;
    b.whale.wave = 1; b.next = 0.01f;
    bchStep(g, 2);
    if (b.whale.state != 1) std::printf("staged whale: state %d wave %d waves %d phase %d truck s %.1f s0 %.0f s1 %.0f\n", b.whale.state, b.whale.wave, b.waves, b.phase, g.tr.s, b.s0, b.s1);
    CHECK(b.whale.state == 1 && b.big);
    WhalePose q = beachWhalePose(g, b.whale.s, b.whale.dir, b.whale.land);
    Player& p = g.pl[0]; p.pos = q.circ[1]; p.pos.y = 0; p.vel = v3(); p.st = PState::Walk;
    for (int i = 0; i < 60 * 10 && b.whale.state != 3; i++) { g.pl[0].pos = q.circ[1]; bchStep(g); }
    CHECK(b.whale.state == 3);
    bchStep(g, 30);
    for (int k = 0; k < 3; k++) CHECK(distXZ(p.pos, q.circ[k]) >= q.r[k] + tune::PLAYER_RADIUS - 0.05f);
    // a ball beside the blowhole, nobody near it
    V3 hole = q.c + fwdFromYaw(q.yaw) * 1.5f;
    V3 side = rightOf(q.yaw);
    V3 at = hole + side * 2.9f; if (g.world.pointInObstacle(at, 0.4f)) at = hole - side * 2.9f;
    for (Player& pp : g.pl) pp.pos = at + v3(8, 0, 8);
    g.world.resolveCircle(g.pl[0].pos, 0.5f); g.world.resolveCircle(g.pl[1].pos, 0.5f);
    int ball = g.spawnItem(ItemId::BeachBall, at);
    g.items[ball].st = IState::Rest; g.items[ball].vel = v3();
    bchStep(g, 5);
    int launched0 = b.whale.launched, honks0 = b.whale.honks;
    b.whale.spoutAge = 5.f; b.whale.wiggle = 0;
    g.tr.hornCd = 0; g.honkTruck(0);
    CHECK(b.whale.honks == honks0 + 1 && b.whale.wiggle > 1.f);
    if (b.whale.launched < launched0 + 1) std::printf("staged whale: launched %d -> %d, ball at %.2f %.2f %.2f vel %.2f %.2f %.2f st %d dist to hole %.2f\n", launched0, b.whale.launched, g.items[ball].pos.x, g.items[ball].pos.y, g.items[ball].pos.z, g.items[ball].vel.x, g.items[ball].vel.y, g.items[ball].vel.z, (int)g.items[ball].st, distXZ(g.items[ball].pos, hole));
    CHECK(b.whale.launched >= launched0 + 1);
    CHECK(g.items[ball].vel.y > 5.f);
    float top = 0;
    for (int i = 0; i < 60 * 4; i++) { bchStep(g); top = std::max(top, g.items[ball].pos.y); }
    if (top <= 2.5f) std::printf("staged whale: top %.2f\n", top);
    CHECK(top > 2.5f);
    const Item& it = g.items[ball];
    CHECK(it.alive && it.pos.y < 0.6f && it.st != IState::Stolen);
    CHECK(!g.world.pointInObstacle(it.pos, 0.f));
    CHECK(beachSeaLat(g, it.pos) < g.world.seaLat - 1.f);
  }
}

// Swimming: nobody walks on the water; the current sweeps swimmers along, a swimmer beats it, and the sea always gives everybody back.
static void swStep(Game& g, float secs, PadFrame a = {}, bool shoreward = false) {
  for (int i = 0; i < (int)(secs / tune::SIM_DT); i++) { g.setInput(0, shoreward && g.pl[0].st == PState::Swim ? beachSwimAI(g, g.pl[0]) : a); g.setInput(1, PadFrame{}); g.step(tune::SIM_DT); g.events.clear(); }
}
static Game swGame(uint64_t seed, float out) {   // player 1 stands `out` metres beyond the shoreline; no waves, no surprises
  Game g = bchGame(seed); bchStep(g, 30); g.cfg.chaos = 0.f; g.plc.beach.next = 9999.f; g.plc.beach.thiefNext = 9999.f;
  g.tr.ap = Ap::Park; g.tr.countdown = 600.f; g.tr.speed = 0;
  for (Resident& r : g.res) r.st = ResState::Sleep;
  Player& p = g.pl[0]; p.pos = bchAt(g, g.tr.s + 8.f, g.world.seaLat + out); p.vel = v3(); p.st = PState::Walk; p.held = -1;
  const V3 o = normXZ(bchAt(g, g.tr.s + 8.f, 40.f) - bchAt(g, g.tr.s + 8.f, 0.f)); p.yaw = p.visYaw = p.camYaw = yawFromDir(o.x, o.z);   // looking out to sea: stick up = outward
  return g;
}
static void testSwim() {
  { Game g = swGame(51, -4.f); Player& p = g.pl[0]; CHECK(beachSink(g, p.pos) == 0.f);            // walk in from the sand
    int b0 = g.spawnItem(ItemId::BeachBall, p.pos); g.items[b0].st = IState::Held; g.items[b0].h1 = 0; p.held = b0;
    PadFrame f; f.sy = 1.f; bool waded = false, swam = false;
    for (int i = 0; i < 60 * 8 && !swam; i++) { swStep(g, tune::SIM_DT, f); if (p.st == PState::Walk && p.sink > 0.2f) waded = true; swam = p.st == PState::Swim; CHECK(p.st == PState::Swim || p.sink <= SWIM_IN + 0.05f); }
    CHECK(waded && swam && g.plc.beach.swims == 1 && p.held == -1);
    swStep(g, 8.f); CHECK(g.items[b0].alive && beachSeaLat(g, g.items[b0].pos) < g.world.seaLat); }   // what they carried is back on the beach
  { float swept = 0; for (uint64_t seed : {52ull, 53ull, 54ull}) {                                  // floating: swept along, never out of reach, brought back
      Game g = swGame(seed, 5.f); Player& p = g.pl[0]; const V3 at = p.pos; swStep(g, 5.f); CHECK(p.st == PState::Swim); swept = std::max(swept, distXZ(at, p.pos));
      float far = 0; for (int i = 0; i < 30; i++) { swStep(g, 0.5f); far = std::max(far, beachSeaLat(g, p.pos) - g.world.seaLat); }
      CHECK(g.plc.beach.rides >= 1 && far < SWIM_EDGE + 3.f && p.st == PState::Walk && beachSink(g, p.pos) < SWIM_IN); }
    CHECK(swept > 2.f && swept < 14.f); }
  for (uint64_t seed : {55ull, 56ull}) { Game g = swGame(seed, 8.f); swStep(g, 7.f, {}, true); CHECK(g.pl[0].st == PState::Walk && g.plc.beach.rides == 0); }   // and swimming beats the current
  { Game g = swGame(57, 5.f); PadFrame f; f.sy = 1.f; f.z = true; float far = 0; for (int i = 0; i < 80; i++) { swStep(g, 0.25f, f); far = std::max(far, beachSeaLat(g, g.pl[0].pos) - g.world.seaLat); } CHECK(far < SWIM_EDGE + 8.f && g.plc.beach.rides >= 1); }   // straight out to sea: the taxi turns up
  { Game g = swGame(58, 6.f); Player& p = g.pl[0]; p.pos.y = 6.f; p.st = PState::Fly; p.vel = v3(); swStep(g, 2.f); CHECK(p.st == PState::Swim && p.tumbles == 0);   // falling in is a splash, not a bump
    g.tumble(p, 1.f, v3(2, 3, 0)); CHECK(p.st == PState::Swim); g.launchPlayer(p, v3(0, 9, 0)); CHECK(p.st == PState::Swim); }
  { Game g = swGame(59, 1.f); Player& p = g.pl[0]; p.pos = bchAt(g, g.tr.s + 8.f, g.world.seaLat + 5.f); p.st = PState::Burn; p.burn = 3.f; p.stT = 3.f; swStep(g, 0.1f); CHECK(p.burn <= 0.f && p.st == PState::Swim); }
  { Game g = swGame(60, 6.f); g.cfg.chaos = 1.f; g.plc.beach.next = 0.05f; swStep(g, 9.f); CHECK(g.pl[0].st == PState::Walk || beachSeaLat(g, g.pl[0].pos) < g.world.seaLat + 6.f); }   // the big wave carries a swimmer in
  { Game g = bchGame(61, Ctl::Bot); g.pl[0].pos = bchAt(g, g.tr.s + 8.f, g.world.seaLat + 7.f); bchStep(g, 60 * 9); CHECK(g.pl[0].st != PState::Swim); }          // bots do not stay in the water
  { Game g = swGame(62, 5.f); g.tr.pos = bchAt(g, g.tr.s, g.world.seaLat + 6.f); g.tr.nextStop = 99; swStep(g, 0.1f); CHECK(beachSeaLat(g, g.tr.pos) < g.world.seaLat); }
  { Game g; GameCfg gc; gc.seed = 3; gc.shift = 1; std::array<Player, 2> ps; ps[0].joined = ps[1].joined = true; g.init(gc, ps); CHECK(beachSink(g, g.world.route.posAt(40.f, 40.f)) == 0.f); }   // no sea, no swimming
}
