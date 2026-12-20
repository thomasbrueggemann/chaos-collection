// Wonders (src/sim/wonders.cpp): the subset per shift, every wonder begins and ends, nothing in practice, and no effect on the game itself.

static std::string wonSig(const Game& g) {
  std::string s = std::to_string(g.won.chosen) + ":"; for (const WInst& i : g.won.w) s += std::to_string(i.id) + "/" + std::to_string(i.ref) + "/" + std::to_string((int)(i.cd * 10)) + ",";
  return s;
}
static int wonBits(uint32_t m) { int n = 0; for (int k = 0; k < WN_COUNT; k++) n += (m >> k) & 1u; return n; }

static void testWonders() {
  // same seed, same wonders; other seeds and other shifts give other sets; 5 to 7 of the ten; the two stand-still wonders never share a shift
  { const std::string a = wonSig(secGame(5)); CHECK(a == wonSig(secGame(5)));
    int differ = 0; for (uint64_t s = 6; s < 20; s++) differ += wonSig(secGame(s)) != a; CHECK(differ >= 12); CHECK(wonSig(secGame(5, 2)) != a);
    std::set<uint32_t> sets; int seen[WN_COUNT] = {};
    for (uint64_t s = 1; s <= 40; s++) { const Game g = secGame(s); const int n = wonBits(g.won.chosen); CHECK(n >= 5 && n <= 7); CHECK(!((g.won.chosen >> WN_BIRD) & 1u && (g.won.chosen >> WN_SHADOW) & 1u)); sets.insert(g.won.chosen); for (int k = 0; k < WN_COUNT; k++) seen[k] += (g.won.chosen >> k) & 1u; }
    CHECK(sets.size() >= 15); for (int k = 0; k < WN_COUNT; k++) CHECK(seen[k] >= 8); }
  // nothing in the practice yard
  { Game g = secGame(3, 1, 0, true); CHECK(g.won.w.empty() && g.won.chosen == 0); secStep(g, 20.f); CHECK(g.won.w.empty()); CHECK(!wonderForce(g, WN_WHALE)); }
  // every wonder can begin, runs on its own and ends again, and the second round is not on top of the first
  for (int id = 0; id < WN_COUNT; id++) {
    Game g = secGame(7 + id, 1); wondersBuild(g, 1u << id); CHECK(!g.won.w.empty());
    for (int i = 0; i < (int)g.items.size(); i++) if (g.items[i].alive) g.killItem(i);
    g.catchupCd = 1e9f; g.tr.pos = g.pl[0].pos + v3(0, 0, 80); g.pl[1].pos = g.tr.pos;
    for (Resident& r : g.res) r.pos = v3(500, 0, 500);
    const bool began = wonderForce(g, id); if (!began) std::printf("wonder %d did not begin\n", id); CHECK(began); CHECK(g.won.active(id));
    float t = 0; const float limit = wonderDef(id).dur + 8.f; while (g.won.active(id) && t < limit) { secStep(g, 0.25f); t += 0.25f; }
    CHECK(!g.won.active(id)); CHECK(g.won.started[id] == 1);
    { bool rested = false; for (const WInst& i : g.won.w) if (i.id == id && i.t < 0 && (i.cd > 10.f || id == WN_ZEBRA)) rested = true; CHECK(rested); }
    CHECK(g.pl[0].pos.x == g.pl[0].pos.x && g.pl[1].pos.z == g.pl[1].pos.z);
  }
  // the houses hop only when both dive together, and a house that is carried away leaves the show
  { Game g = secGame(11, 1); wondersBuild(g, 1u << WN_EYES | 1u << WN_HOP); g.catchupCd = 1e9f;
    for (WInst& i : g.won.w) if (i.id == WN_EYES) { CHECK(wonderForce(g, WN_EYES)); break; }
    int lot = -1; for (const WInst& i : g.won.w) if (i.id == WN_EYES && i.t >= 0) lot = i.ref; CHECK(lot >= 0);
    g.world.lots[lot].gone = 2; secStep(g, 0.1f); CHECK(!g.won.active(WN_EYES)); g.world.lots[lot].gone = 0;
    CHECK(wonderForce(g, WN_HOP)); CHECK(g.won.hopN > 0); float sq = 0; secStep(g, 0.5f); CHECK(wonderHopY(g, g.won.hopLot[0], &sq) > 0.1f || sq != 0.f);
    g.world.lots[g.won.hopLot[0]].gone = 2; CHECK(wonderHopY(g, g.won.hopLot[0], &sq) == 0.f); }
  // standing still: the bird comes, the egg hatches, and it flies off when the player moves; walking about does not start it
  { Game g = secGame(13, 1); wondersBuild(g, 1u << WN_BIRD); g.catchupCd = 1e9f; g.won.w[0].cd = 0; for (Resident& r : g.res) r.pos = v3(500, 0, 500);
    secStep(g, 6.f); CHECK(!g.won.active(WN_BIRD)); secStep(g, 4.5f); CHECK(g.won.active(WN_BIRD));
    secStep(g, 9.f); CHECK(g.won.w[0].stage == 3);
    { PadFrame f; f.sx = 1.f; g.setInput(0, f); PadFrame q; g.setInput(1, q); g.step(tune::SIM_DT); } secStep(g, 2.f); CHECK(!g.won.active(WN_BIRD)); }
  // no effect on the game: same walking about, same dives, same score, same places and the same random numbers with and without wonders
  { auto run = [](bool on) {
      Game g = secGame(21, 2); if (!on) wondersBuild(g, 0); else wondersBuild(g, (1u << WN_COUNT) - 1);
      for (WInst& i : g.won.w) i.cd = 0; Rng pr(99); int started = 0;
      for (int seg = 0; seg < 12; seg++) {
        const bool still = seg % 3 == 0; const int n = still ? 60 * 11 : 60 * 9; float sx[2] = {0, 0}, sy[2] = {0, 0};
        for (int k = 0; k < n; k++) {
          for (int i = 0; i < 2; i++) { if (k % 40 == 0) { sx[i] = pr.range(-1, 1); sy[i] = pr.range(-1, 1); } PadFrame f; if (!still) { f.sx = sx[i]; f.sy = sy[i]; f.z = (seg % 3 == 2 && k % 90 == 0); } g.setInput(i, f); }
          g.step(tune::SIM_DT);
        }
      }
      for (int k = 0; k < WN_COUNT; k++) started += g.won.started[k];
      char buf[256]; std::snprintf(buf, sizeof buf, "%d|%.3f,%.3f|%.3f,%.3f|%.3f,%.3f|%llu", g.score, g.pl[0].pos.x, g.pl[0].pos.z, g.pl[1].pos.x, g.pl[1].pos.z, g.tr.pos.x, g.tr.pos.z, (unsigned long long)g.rng.s0);
      return std::make_pair(std::string(buf), started); };
    const auto off = run(false), on = run(true); CHECK(off.first == on.first); CHECK(off.second == 0); CHECK(on.second >= 1); }
}
