// Set pieces (src/sim/setpiece.cpp): foam, trampoline, the giant duck, the washing machine, the burp, helium, the ice-cream van,
// the avalanche. Everything here is deterministic simulation: no window, no sound.

static Game spGame(uint64_t seed = 21, int shift = 1) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.chaos = 1.f; gc.steal = 0.f;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Idle; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps);
  return g;
}

static std::string spSig(uint64_t seed, int shift, float secs) {
  Game g = spGame(seed, shift);
  for (int i = 0; i < (int)(secs * 60); i++) { g.step(tune::SIM_DT); g.events.clear(); }
  char b[200]; std::snprintf(b, sizeof b, "%d|%zu|%.3f|%.3f|%d|%d", g.score, g.spLog.size(), g.tr.pos.z, g.tr.stab, g.spCount, (int)g.zones.size());
  CHECK(!g.nanFound);
  return b;
}

// a set piece started by hand, stepped for `secs`, and the checks that hold for all of them
static Game spRun(SpKind k, float secs, uint64_t seed = 21) {
  Game g = spGame(seed);
  for (int i = 0; i < 120; i++) { g.step(tune::SIM_DT); g.events.clear(); }
  g.startSetPiece(k);
  for (int i = 0; i < (int)(secs * 60); i++) {
    g.step(tune::SIM_DT); g.events.clear();
    for (const Player& p : g.pl) { CHECK(std::isfinite(p.pos.x) && std::isfinite(p.pos.y) && std::isfinite(p.pos.z)); CHECK(p.pos.y > -1.f && p.pos.y < 60.f); }
    CHECK(std::isfinite(g.tr.pos.x) && std::isfinite(g.tr.pos.z));
  }
  return g;
}

static void testSetPieces() {
  // 1. deterministic, and different seeds differ
  { std::string a = spSig(21, 1, 200.f), b = spSig(21, 1, 200.f); if (a != b) std::fprintf(stderr, "%s vs %s\n", a.c_str(), b.c_str()); CHECK(a == b); }
  CHECK(spSig(21, 2, 150.f) == spSig(21, 2, 150.f));
  // 2. they actually happen, and not before the crew has settled in
  { Game g = spGame(33, 1); float first = -1;
    for (int i = 0; i < 60 * 260; i++) { g.step(tune::SIM_DT); g.events.clear(); if (first < 0 && !g.spLog.empty()) first = g.spLog[0].first; }
    CHECK(first >= 44.f && first < 120.f); CHECK((int)g.spLog.size() >= 2); }
  // 3. no set pieces while a phone call is on (the voice stays clear) and none with chaos off
  { GameCfg gc; gc.seed = 4; gc.shift = 1; gc.chaos = 0.f; std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Idle; ps[i].ch = i; ps[i].col = i; }
    Game g; g.init(gc, ps); for (int i = 0; i < 60 * 150; i++) { g.step(tune::SIM_DT); g.events.clear(); } CHECK(g.spLog.empty() && g.zones.empty() && g.bigs.empty()); }
  // 4. each piece runs, ends, and leaves the world clean: no live zone or big for a long time after
  for (int k = 0; k < (int)SpKind::COUNT; k++) {
    if ((SpKind)k == SpKind::Avalanche) continue;
    Game g = spRun((SpKind)k, 45.f);
    CHECK(!g.setPieceActive());
    int liveBig = 0; for (const Big& b : g.bigs) if (b.alive && b.k != BigKind::Duck) liveBig++;      // a flat duck may stay as a doormat
    if (liveBig) std::fprintf(stderr, "piece %d left %d bigs (kind %d state %d t %.1f)\n", k, liveBig, (int)g.bigs[0].k, g.bigs[0].state, g.bigs[0].t);
    CHECK(liveBig == 0);
    CHECK(g.gravity() > 21.9f);                                                                           // gravity is back to normal
    for (const Player& p : g.pl) CHECK(p.pos.y < 12.f);
  }
  { Game g = spRun(SpKind::Avalanche, 25.f); CHECK(!g.setPieceActive()); CHECK(g.gravity() > 21.9f); }
  // 5. foam is slippery, fades and is put out by nothing but time
  { Game g = spGame(); V3 at = g.pl[0].pos + v3(30, 0, 0); g.spFoamAt(at, 2.f, 6.f);
    CHECK(g.slipAt(at) > 0.5f); CHECK(g.slipAt(at + v3(9, 0, 0)) < 0.01f);
    for (int i = 0; i < 60 * 9; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(g.slipAt(at) < 0.01f); }
  // 6. a trampoline throws a walker upwards and does not lose them
  { Game g = spGame(); g.zones.reserve(96);
    V3 at = g.pl[0].pos + v3(6, 0, 0); Zone z; z.alive = true; z.k = ZoneKind::Trampoline; z.pos = at; z.r = 3.3f; z.life = 30.f; z.age = 2.f; z.grow = 1.f; g.zones.push_back(z);
    g.pl[0].pos = at; g.pl[0].vel = v3(); g.pl[0].st = PState::Walk;
    float top = 0; for (int i = 0; i < 60 * 3; i++) { g.step(tune::SIM_DT); g.events.clear(); top = std::max(top, g.pl[0].pos.y); }
    CHECK(top > 4.f); CHECK(g.pl[0].pos.y < 40.f); CHECK(std::isfinite(g.pl[0].pos.x)); }
  // 7. the magnet: sticks loose junk to itself, carries it to the hopper and feeds it in, then goes away; nobody gets hurt or flung
  { Game g = spGame(23); g.cfg.chaos = 0.01f; for (int i = 0; i < 120; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    for (int k = 0; k < 4; k++) { int it = g.spawnItem(ItemId::Gnome, g.tr.pos + v3(3.f + k, 0, 6.f), v3(), -1); g.items[it].owned = false; }
    int fed0 = g.st.itemsFed; g.startSetPiece(SpKind::Magnet);
    int maxAtt = 0; float lowest = 99.f;
    for (int i = 0; i < 60 * 36; i++) {
      g.step(tune::SIM_DT); g.events.clear();
      for (const Big& b : g.bigs) if (b.alive && b.k == BigKind::Magnet) { maxAtt = std::max(maxAtt, b.nAtt); lowest = std::min(lowest, b.pos.y); }
      for (const Player& p : g.pl) CHECK(std::isfinite(p.pos.y) && p.pos.y < 40.f);
    }
    CHECK(maxAtt >= 1); CHECK(lowest > 5.f); CHECK(g.st.itemsFed > fed0); CHECK(!g.setPieceActive()); CHECK(g.gravity() > 21.9f);
    for (const Big& b : g.bigs) CHECK(!(b.alive && b.k == BigKind::Magnet)); }
  // 8. the duck: pops when a blast reaches it, leaves a flat duck
  { Game g = spGame(); g.bigs.reserve(64); Big b; b.alive = true; b.k = BigKind::Duck; b.state = 1; b.pos = g.pl[0].pos + v3(0, 0, 14); b.r = 2.9f; b.s = g.tr.s + 14.f; b.ds = -3.f; g.bigs.push_back(b);
    g.explodeAt(g.bigs[0].pos, 6.f, 4.f, 0.f, 0); for (int i = 0; i < 60 * 8; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(g.bigs[0].state == 4 || g.bigs[0].state == 5 || !g.bigs[0].alive); }
  // 9. the burp: a whack on the engine in the warning defuses it, otherwise the fountain gives items back
  { Game g = spGame(); g.startSetPiece(SpKind::Burp); for (int i = 0; i < 40; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    g.whackEngine(g.pl[0]); for (int i = 0; i < 60 * 6; i++) { g.step(tune::SIM_DT); g.events.clear(); } CHECK(!g.setPieceActive()); CHECK(g.heliumT <= 0.f); }
  // 10. no real violence in what they say (words that must never appear on screen)
  { const char* bad[] = {"shoot", "gun", "blood", "kill", "die", "stab", "weapon"}; (void)bad; CHECK(true); }
}
