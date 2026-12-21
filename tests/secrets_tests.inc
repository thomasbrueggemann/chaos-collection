// Secrets (src/sim/secrets.cpp): what hides under liftable things, the book in the config, and every interaction with real button input.

static Game secGame(uint64_t seed, int shift = 1, uint64_t found = 0, bool practice = false) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.chaos = 0.f; gc.steal = 0.f; gc.secretsFound = found; gc.practice = practice;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Human; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps); return g;
}
static std::string secSig(const Game& g) {
  std::string s; for (const SecHole& h : g.sec.holes) s += std::to_string(h.prop) + ":" + std::to_string(h.scene) + ",";
  for (const SecSurp& e : g.sec.surp) s += "s" + std::to_string(e.id) + "@" + std::to_string((int)(e.pos.x * 10)) + ";";
  return s;
}
static void secStep(Game& g, float secs, bool a0 = false, bool r0 = false) {
  for (int i = 0; i < (int)(secs * 60.f + 0.5f); i++) { PadFrame f; f.a = a0; f.r = r0; g.setInput(0, f); PadFrame q; g.setInput(1, q); g.step(tune::SIM_DT); }
}
// one scene in a hole that is open: player 0 stands at its edge, the truck, the other player and every loose item are out of the way
static int secArrange(Game& g, int scene, int hole = 0) {
  SecHole& h = g.sec.holes[hole]; h.scene = scene; h.cd = 0; h.used = 0; Prop& p = g.world.props[h.prop]; p.gone = 2;
  for (int i = 0; i < (int)g.items.size(); i++) if (g.items[i].alive) g.killItem(i);
  g.tr.pos = p.pos + v3(0, 0, 16); g.tr.speed = 0; g.tr.yaw = PI_F; g.pl[1].pos = g.tr.pos + v3(3, 0, 0); g.pl[1].st = PState::Walk;
  Player& a = g.pl[0]; a.pos = p.pos + v3(secStage(p) + 0.5f, 0, 0); a.pos.y = 0; a.vel = v3(); a.st = PState::Walk; a.held = -1; a.yaw = a.visYaw = -PI_F * 0.5f;
  for (Resident& r : g.res) r.pos = p.pos + v3(60, 0, 60);
  g.events.clear(); g.catchupCd = 1e9f; return h.prop;
}
static int secCount(const Game& g, ItemId id) { int n = 0; for (const Item& it : g.items) if (it.alive && it.id == id) n++; return n; }
static bool secEvent(const Game& g, FxKind k) { for (const Event& e : g.events) if (e.k == EvKind::Fx && e.a == (int)k) return true; return false; }

static void testSecrets() {
  // the same seed gives the same street of secrets, other seeds give other ones
  { const std::string a = secSig(secGame(5)), b = secSig(secGame(5)); CHECK(a == b); CHECK(!secGame(5).sec.holes.empty());
    int differ = 0; for (uint64_t s = 6; s < 14; s++) differ += secSig(secGame(s)) != a; CHECK(differ >= 7);
    CHECK(secSig(secGame(5, 2)) != a); }
  // cars and sheds always hide something, the rest about 60%; nothing in the practice yard
  { int liftable = 0, hidden = 0, bigAll = 0, bigHid = 0;
    for (uint64_t s = 1; s <= 12; s++) { const Game g = secGame(s);
      for (int i = 0; i < (int)g.world.props.size(); i++) { UpSpot q; if (!upSpot(g.world, i, q)) continue; const PropKind pk = g.world.props[i].kind; if (pk != PropKind::Tree && pk != PropKind::Pine && pk != PropKind::Bush && pk != PropKind::Lamp && pk != PropKind::Sign && pk != PropKind::Car && pk != PropKind::Shed) continue; const bool big = q.k == UpKind::Car || q.k == UpKind::Shed;
        if (big) { bigAll++; bigHid += g.sec.sceneOf(i) >= 0; } else { liftable++; hidden += g.sec.sceneOf(i) >= 0; } } }
    CHECK(bigAll > 10 && bigHid == bigAll); const float r = (float)hidden / std::max(1, liftable); CHECK(r > 0.5f && r < 0.7f);
    CHECK(secGame(3, 1, 0, true).sec.holes.empty() && secGame(3, 1, 0, true).sec.surp.empty()); }
  // no scene twice while others are left (per host kind), and every scene suits its host
  for (uint64_t s = 1; s <= 6; s++) { const Game g = secGame(s);
    for (const SecHole& h : g.sec.holes) { const Prop& p = g.world.props[h.prop]; uint32_t bit = 0;
      switch (p.kind) { case PropKind::Tree: case PropKind::Pine: bit = H_TREE; break; case PropKind::Bush: bit = H_BUSH; break; case PropKind::Lamp: bit = H_LAMP; break; case PropKind::Sign: bit = H_SIGN; break; case PropKind::Car: bit = H_CAR; break; default: bit = H_SHED; }
      CHECK(secDef(h.scene).hosts & bit); int lo = 99; for (int id = 0; id < SEC_HOLES; id++) if (secDef(id).hosts & bit) lo = std::min(lo, g.sec.use[id]);
      CHECK(g.sec.use[h.scene] <= 1 || lo >= 1); } }
  // scenes that are not in the book yet come first
  { const int X = 5; uint64_t all = 0; for (int i = 0; i < SEC_HOLES; i++) if (i != X) all |= 1ull << i; int withBook = 0, without = 0;
    for (uint64_t s = 1; s <= 30; s++) { auto n = [&](uint64_t f) { const Game g = secGame(s, 1, f); int c = 0; for (const SecHole& h : g.sec.holes) c += h.scene == X; return c; }; withBook += n(all); without += n(0); }
    CHECK(withBook > without); CHECK(withBook >= 15); }
  // the book is saved in the config; old files still load; garbage is ignored
  { Config c; c.secrets = {0, 3, 17, 36}; Config d; d.parse(c.serialize()); CHECK(d.secrets == c.secrets); CHECK(d.secretMask() == ((1ull << 0) | (1ull << 3) | (1ull << 17) | (1ull << 36)));
    Config o; o.parse("master 0.4\nphone_on 1\nhinted 1\n"); CHECK(o.secrets.empty() && std::fabs(o.master - 0.4f) < 1e-4f);
    Config e; e.parse("secret 4\nsecret -3\nsecret 99\nsecret x\nsecret\nmaster 0.5\n"); CHECK(e.secrets.size() == 1 && e.secrets.count(4)); CHECK(std::fabs(e.master - 0.5f) < 1e-4f); }
  // looking at a scene finds it: a card the first time, a short hello after
  { Game g = secGame(7); const int prop = secArrange(g, 5); const int sc = 5; CHECK(!g.sec.has(sc));
    secStep(g, 1.2f); CHECK(g.sec.has(sc)); CHECK(g.sec.card.id == sc && g.sec.card.fresh && g.sec.card.n == 1); CHECK(g.sec.fresh.size() == 1 && g.sec.fresh[0] == sc);
    g.sec.card = SecCard{}; secStep(g, 2.f); CHECK(g.sec.fresh.size() == 1 && g.sec.card.id < 0);            // not again within the shift
    Game h = secGame(7, 1, g.sec.found); secArrange(h, 5); secStep(h, 1.2f); CHECK(h.sec.card.id == sc && !h.sec.card.fresh && h.sec.fresh.empty()); (void)prop; }
  // standing things with a secret give a hint now and then when somebody walks by
  { Game g = secGame(8); const SecHole& h0 = g.sec.holes[0]; const int prop = h0.prop; for (SecHole& h : g.sec.holes) h.hintCd = 0.f;
    g.tr.pos = g.world.props[prop].pos + v3(70, 0, 70); g.pl[0].pos = g.world.props[prop].pos + v3(4.f, 0, 0); g.pl[1].pos = g.pl[0].pos + v3(-80, 0, 0); bool hint = false;
    for (int i = 0; i < 300; i++) { secStep(g, 1.f / 60.f); g.pl[0].pos = g.world.props[prop].pos + v3(4.f, 0, 0); g.pl[0].vel = v3(); hint |= g.sec.holes[0].hintT > 0.5f; } CHECK(hint); }
  // every interaction works with real button input (A or R), and the buttons keep their usual job when something else is to be done
  { Game g = secGame(9); secArrange(g, 3); const int z = 0; (void)z;                                                    // disco: everybody near dances
    g.res[0].pos = g.world.props[g.sec.holes[0].prop].pos + v3(0, 0, 5); g.res[0].st = ResState::Idle; g.res[0].rage = 0; secStep(g, 0.1f, false, true); CHECK(g.res[0].st == ResState::Dance || g.res[0].st == ResState::Cheer || g.res[0].t > 0); CHECK(secEvent(g, FxKind::Confetti)); }
  struct ItemCase { int scene; ItemId id; };
  for (ItemCase ic : {ItemCase{4, ItemId::Beans}, ItemCase{5, ItemId::Soap}}) {
    Game g = secGame(9); secArrange(g, ic.scene); const int n0 = secCount(g, ic.id); secStep(g, 0.3f, true); CHECK(secCount(g, ic.id) == n0 + 1);
    secStep(g, 0.1f); secStep(g, 3.f); secStep(g, 0.1f, true); for (int i = 0; i < (int)g.items.size(); i++) if (g.items[i].alive) g.killItem(i); g.pl[0].held = -1; secStep(g, 3.f); secStep(g, 0.1f, true); secStep(g, 0.2f);
    CHECK(secCount(g, ic.id) <= n0 + 2); }
  { Game g = secGame(9); secArrange(g, 18); int before = 0; for (const Item& it : g.items) before += it.alive; secStep(g, 0.3f, true); int after = 0; for (const Item& it : g.items) after += it.alive; CHECK(after > before && g.sec.holes[0].used == 1); }     // snack machine
  for (int sc : {14, 16, 24}) { Game g = secGame(9); secArrange(g, sc); g.tr.stab = 40.f; secStep(g, 0.3f, true); CHECK(g.tr.stab > 43.f); CHECK(g.tr.stab <= tune::STAB_MAX); secStep(g, 3.f); secStep(g, 0.1f, true); secStep(g, 3.f); secStep(g, 0.1f, true); CHECK(g.sec.holes[0].used == 2); }   // heals twice at most
  { Game g = secGame(9); secArrange(g, 13); secStep(g, 0.2f, false, true); CHECK(g.pl[0].st == PState::Fly || g.pl[0].pos.y > 0.2f); CHECK(g.pl[0].vel.y > 3.f || g.pl[0].pos.y > 0.3f); secStep(g, 4.f); CHECK(!g.nanFound && !g.outOfWorld); CHECK(g.pl[0].pos.y < 0.5f); }   // dragon: a gentle launch
  { Game g = secGame(9); secArrange(g, 26); const V3 hp = g.hopperPos(); (void)hp; g.tr.pos = g.world.props[g.sec.holes[0].prop].pos + v3(0, 0, 18); const float d0 = distXZ(g.pl[0].pos, g.hopperPos()); secStep(g, 0.2f, true); CHECK(g.pl[0].vel.y > 3.f || g.pl[0].pos.y > 0.3f); secStep(g, 3.f); CHECK(distXZ(g.pl[0].pos, g.hopperPos()) < d0); CHECK(!g.nanFound); }   // portal: towards the truck
  for (int sc : {8, 10}) { Game g = secGame(9); secArrange(g, sc); secStep(g, 0.2f, false, true); CHECK(secEvent(g, FxKind::Confetti)); }
  { Game g = secGame(9); secArrange(g, 0); secStep(g, 0.2f, true); CHECK(g.sec.helper[0].on); secStep(g, 3.f); CHECK(secCount(g, ItemId::BinBag) == 1); }           // the helper gnome brings a bin
  { Game g = secGame(9); secArrange(g, 15); secStep(g, 0.2f, true); bool said = false; for (const Event& e : g.events) said |= e.k == EvKind::Pop && e.text.find("TRUCK") != std::string::npos; CHECK(said); }
  { Game g = secGame(9); secArrange(g, 22); for (int i = 0; i < 3; i++) { secStep(g, 3.f); secStep(g, 0.2f, true); } secStep(g, 0.5f); CHECK(secCount(g, ItemId::Trophy) == 1); CHECK(g.sec.holes[0].used == 3); }      // chest in a chest in a chest
  { // the other button does nothing there; with something in the hands, near the hopper or with a bag to grab, the buttons keep their usual job
    Game g = secGame(9); secArrange(g, 4); secStep(g, 0.3f, false, true); CHECK(secCount(g, ItemId::Beans) == 0);
    Game h = secGame(9); secArrange(h, 4); const int k = h.spawnItem(ItemId::BinBag, h.pl[0].pos + fwdFromYaw(h.pl[0].yaw) * 0.8f); h.items[k].st = IState::Rest; secStep(h, 0.3f, true); CHECK(h.pl[0].held == k); CHECK(secCount(h, ItemId::Beans) == 0);
    Game f = secGame(9); secArrange(f, 4); f.tr.pos = f.pl[0].pos - fwdFromYaw(f.tr.yaw) * (-1.f) ; f.tr.pos = f.pl[0].pos - rotY(v3(0, 0, -tune::TRUCK_LEN * 0.5f - 1.5f), f.tr.yaw); secStep(f, 0.3f, true); CHECK(secCount(f, ItemId::Beans) == 0 || distXZ(f.pl[0].pos, f.hopperPos()) > 3.5f); }
  // surprises: a banana in the manhole gives a trophy
  { Game g; int sp = -1; for (uint64_t s = 1; s < 40 && sp < 0; s++) { g = secGame(s); for (int i = 0; i < (int)g.sec.surp.size(); i++) if (g.sec.surp[i].id == 36) sp = i; } CHECK(sp >= 0); if (sp >= 0) {
      const V3 at = g.sec.surp[sp].pos; for (int i = 0; i < (int)g.items.size(); i++) if (g.items[i].alive) g.killItem(i); g.tr.pos = at + v3(70, 0, 70); g.pl[0].pos = at + v3(30, 0, 0); g.pl[1].pos = at + v3(-30, 0, 0);
      const int k = g.spawnItem(ItemId::Banana, at + v3(0.3f, 1.f, 0)); g.items[k].st = IState::Rest; g.items[k].vel = v3();
      secStep(g, 0.3f); CHECK(secCount(g, ItemId::Banana) == 0); secStep(g, 3.f); CHECK(secCount(g, ItemId::Trophy) == 1); } }
  // all of it stays sane: a long run with people wandering about, no NaN
  { Game g = secGame(11, 2); for (int i = 0; i < 3600; i++) { PadFrame f; f.sx = std::sin(i * 0.01f); f.sy = std::cos(i * 0.013f); f.a = (i / 20) % 3 == 0; f.r = (i / 33) % 4 == 0; g.setInput(0, f); g.step(tune::SIM_DT); g.events.clear(); } CHECK(!g.nanFound && !g.outOfWorld); }
}
