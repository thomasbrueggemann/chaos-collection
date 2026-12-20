// CLEAR: tips say what to do; every chaos event can be beaten with the normal buttons (never by setting fields); the truck explains its health.

static Game clGame(uint64_t seed = 61, int shift = 1) {
  Game g = spGame(seed, shift);
  g.cfg.chaos = 0.f;                                        // nothing else happens by itself
  for (Player& p : g.pl) p.ctl = Ctl::Human;
  for (int i = 0; i < 90; i++) { g.step(tune::SIM_DT); g.events.clear(); }
  return g;
}
static void clStep(Game& g, int n = 1) { for (int i = 0; i < n; i++) { g.step(tune::SIM_DT); g.events.clear(); } }
// a button pressed for one frame, then let go for `gap` frames
static void clTap(Game& g, int who, Btn b, int gap = 14) {
  PadFrame f; f.a = b == Btn::A; f.b = b == Btn::B; f.r = b == Btn::R; f.cu = b == Btn::CU; f.z = b == Btn::Z;
  g.setInput(who, f); clStep(g); g.setInput(who, PadFrame{}); clStep(g, gap);
}
static Actor* clActor(Game& g, ActorKind k) { for (Actor& a : g.actors) if (a.alive && a.k == k) return &a; return nullptr; }
// put the person `d` metres from `at`, facing it, standing still
static void clFace(Game& g, int who, V3 at, float d, float ang = 0.f) {
  Player& p = g.pl[who];
  V3 dir = rotY(v3(0, 0, 1), ang);
  p.pos = at + dir * d; p.pos.y = 0; p.vel = v3(); p.st = PState::Walk; p.stT = 0; p.burn = 0;
  V3 to = at - p.pos; p.yaw = p.visYaw = yawFromDir(to.x, to.z);
}
static void clOther(Game& g, int who, V3 at) { Player& q = g.pl[1 - who]; q.pos = at + v3(30, 0, 30); q.vel = v3(); q.st = PState::Walk; (void)who; }

static void testClear() {
  // ---- 1. dino: three boops (R) let the air out, with progress and a reward ----
  { Game g = clGame(); g.startEvent(9); Actor* d = clActor(g, ActorKind::Dino); CHECK(d);
    int score0 = g.score;
    for (int n = 1; n <= 3; n++) {
      d = clActor(g, ActorKind::Dino); CHECK(d); if (!d) break;
      clOther(g, 0, d->pos); clFace(g, 0, d->pos, 3.0f);
      { int h = 0, nd = 0; CHECK(g.clearProgress(*d, h, nd) && h == n - 1 && nd == 3); }
      clTap(g, 0, Btn::R);
      d = clActor(g, ActorKind::Dino); CHECK(d && d->hits == n);
    }
    d = clActor(g, ActorKind::Dino); CHECK(d && d->hp <= 0.f);
    clStep(g, 60 * 5); CHECK(!clActor(g, ActorKind::Dino)); CHECK(g.score > score0); CHECK(g.clr.beaten == 1); }
  // ---- 1b. dino: kicks (B) work too, and so do thrown things ----
  { Game g = clGame(62); g.startEvent(9);
    for (int n = 0; n < 3; n++) { Actor* d = clActor(g, ActorKind::Dino); if (!d) break; clOther(g, 0, d->pos); clFace(g, 0, d->pos, 3.0f); clTap(g, 0, Btn::B); }
    clStep(g, 60 * 5); CHECK(!clActor(g, ActorKind::Dino)); CHECK(g.clr.beaten == 1); }
  { Game g = clGame(63); g.startEvent(9);                                   // a kicked banana that flies into the dino counts as well
    for (int n = 0; n < 3; n++) {
      Actor* d = clActor(g, ActorKind::Dino); if (!d) break;
      clOther(g, 0, d->pos); clFace(g, 0, d->pos, 4.6f);
      Player& p = g.pl[0];
      int k = g.spawnItem(ItemId::Banana, p.pos + fwdFromYaw(p.yaw) * 0.9f, v3(), -1); g.items[k].owned = false;
      clTap(g, 0, Btn::B, 0);
      for (int i = 0; i < 60; i++) { clStep(g); d = clActor(g, ActorKind::Dino); if (!d || d->hits > n) break; }
      d = clActor(g, ActorKind::Dino); CHECK(!d || d->hits == n + 1);
    }
    clStep(g, 60 * 5); CHECK(!clActor(g, ActorKind::Dino)); CHECK(g.clr.beaten == 1); }
  // ---- 2. raccoon: a tickle makes it drop the loot ----
  { Game g = clGame(67); g.pl[0].ctl = Ctl::Human;
    Player& p = g.pl[0];
    int k = g.spawnItem(ItemId::Banana, p.pos + v3(0.3f, 0, 0), v3(), -1); g.items[k].owned = false;
    clTap(g, 0, Btn::A); CHECK(p.held == k);
    g.startEvent(0); Actor* a = clActor(g, ActorKind::Raccoon); CHECK(a); if (a) a->target = 0;      // after the one with the banana, not the other
    for (int i = 0; i < 60 * 6 && a && a->state != 1; i++) { clStep(g); a = clActor(g, ActorKind::Raccoon); }
    CHECK(a && a->state == 1); CHECK(g.items[k].st == IState::Stolen);
    if (a) { clOther(g, 0, a->pos); clFace(g, 0, a->pos, 1.5f); clStep(g, 1); a = clActor(g, ActorKind::Raccoon); clFace(g, 0, a->pos, 1.5f); clTap(g, 0, Btn::R, 2); }
    clStep(g, 30); CHECK(g.items[k].st != IState::Stolen); CHECK(g.clr.beaten == 1); }
  // ---- 3. dog: one tickle sends it off giggling ----
  { Game g = clGame(65); g.startEvent(3); Actor* a = clActor(g, ActorKind::Dog); CHECK(a);
    if (a) { clOther(g, 0, a->pos); clFace(g, 0, a->pos, 1.8f); clTap(g, 0, Btn::R, 2); }
    clStep(g, 20); CHECK(!clActor(g, ActorKind::Dog)); CHECK(g.clr.beaten == 1); }
  // ---- 4. bees: three honks of the truck horn, or spray ----
  { Game g = clGame(66); g.startEvent(10); Actor* a = clActor(g, ActorKind::Bees); CHECK(a);
    for (int n = 1; n <= 3; n++) {
      a = clActor(g, ActorKind::Bees); CHECK(a); if (!a) break;
      clFace(g, 0, g.tr.pos, 4.f, 1.2f); a->pos = g.pl[0].pos + v3(0, 1.5f, 6.f); clOther(g, 0, g.tr.pos);
      clTap(g, 0, Btn::CU, 40);
      a = clActor(g, ActorKind::Bees); if (n < 3) { CHECK(a && a->hits == n); }
    }
    clStep(g, 10); CHECK(!clActor(g, ActorKind::Bees)); CHECK(g.clr.beaten == 1); }
  { Game g = clGame(67); Player& p = g.pl[0];
    int e = g.spawnItem(ItemId::Extinguisher, p.pos + v3(0.3f, 0, 0), v3(), -1); g.items[e].owned = false;
    clTap(g, 0, Btn::A); CHECK(p.held == e);
    g.startEvent(10); Actor* a = clActor(g, ActorKind::Bees); CHECK(a);
    PadFrame f; f.r = true; g.setInput(0, f);
    for (int i = 0; i < 90; i++) { a = clActor(g, ActorKind::Bees); if (!a) break; a->pos = g.pl[0].pos + fwdFromYaw(g.pl[0].yaw) * 3.f + v3(0, 1.5f, 0); clStep(g); }
    g.setInput(0, PadFrame{}); clStep(g, 5); CHECK(!clActor(g, ActorKind::Bees)); CHECK(g.clr.beaten == 1); }
  // ---- 5. mower: a boop switches it off ----
  { Game g = clGame(68); g.startEvent(6); Actor* a = clActor(g, ActorKind::Mower); CHECK(a);
    if (a) { clOther(g, 0, a->pos); clFace(g, 0, a->pos, 2.2f); clTap(g, 0, Btn::R, 2); }
    clStep(g, 10); CHECK(!clActor(g, ActorKind::Mower)); CHECK(g.clr.beaten == 1); }
  // ---- 6. hug attack: anybody's wave (C-up) makes it a dance ----
  { Game g = clGame(69); g.startEvent(2); int ri = -1; for (size_t i = 0; i < g.res.size(); i++) if (g.res[i].st == ResState::Attack) ri = (int)i; CHECK(ri >= 0);
    if (ri >= 0) { clFace(g, 1, g.res[ri].pos, 6.f); clOther(g, 1, g.res[ri].pos); clTap(g, 1, Btn::CU, 2); CHECK(g.res[ri].st == ResState::Dance); CHECK(g.clr.beaten == 1); } }
  // ---- 7. gulls: two honks ----
  { Game g = clGame(70); g.startEvent(13); CHECK(clActor(g, ActorKind::Gulls));
    clFace(g, 0, g.tr.pos, 4.f, 1.2f); clOther(g, 0, g.tr.pos);
    clTap(g, 0, Btn::CU, 40); CHECK(clActor(g, ActorKind::Gulls)); clTap(g, 0, Btn::CU, 40);
    clStep(g, 5); CHECK(!clActor(g, ActorKind::Gulls)); CHECK(g.clr.beaten == 1); }
  // ---- 8. wild hose: two boops; hydrant: one ----
  { Game g = clGame(71); g.startEvent(18); Actor* a = clActor(g, ActorKind::Geyser); CHECK(a);
    for (int n = 0; n < 2; n++) { a = clActor(g, ActorKind::Geyser); if (!a) break; clOther(g, 0, a->pos); clFace(g, 0, a->pos, 2.2f); clTap(g, 0, Btn::R, 9); if (n == 0) CHECK(clActor(g, ActorKind::Geyser)); }
    clStep(g, 10); CHECK(!clActor(g, ActorKind::Geyser)); CHECK(g.clr.beaten == 1); }
  { Game g = clGame(72); g.startEvent(5); Actor* a = clActor(g, ActorKind::Geyser);
    if (a) { clOther(g, 0, a->pos); clFace(g, 0, a->pos, 3.2f); clTap(g, 0, Btn::R, 2); clStep(g, 10); CHECK(!clActor(g, ActorKind::Geyser)); CHECK(g.clr.beaten == 1); } }
  // ---- 9. sinkhole: whatever falls in makes it burp shut ----
  { Game g = clGame(73); g.startEvent(12); Actor* a = clActor(g, ActorKind::Sinkhole); CHECK(a);
    a->pos = toWorld(v3(12, 0, -34), g.tr.pos, g.tr.yaw);                      // behind the truck, out of its way
    clStep(g, 100); a = clActor(g, ActorKind::Sinkhole); CHECK(a);
    if (a) { a->pos = toWorld(v3(12, 0, -34), g.tr.pos, g.tr.yaw) ; 
      Player& p = g.pl[0]; clOther(g, 0, a->pos); clFace(g, 0, a->pos, 2.9f);
      int k = g.spawnItem(ItemId::Banana, p.pos + fwdFromYaw(p.yaw) * 0.3f, v3(), -1); g.items[k].owned = false;
      clTap(g, 0, Btn::A); CHECK(p.held == k);
      clTap(g, 0, Btn::A, 2);                                                           // drop it into the hole
      clStep(g, 70);
      CHECK(g.clr.beaten == 1); clStep(g, 90); CHECK(!clActor(g, ActorKind::Sinkhole)); }
  }
  // ---- 10. crusher jam: three whacks at the hopper ----
  { Game g = clGame(74); g.startEvent(8); CHECK(g.tr.jamT > 0.f); clOther(g, 0, g.hopperPos());
    for (int n = 1; n <= 3; n++) {
      clFace(g, 0, g.hopperPos(), 2.2f); clTap(g, 0, Btn::R, 10);
      if (n < 3) { CHECK(g.clr.jamHits == n); CHECK(g.tr.jamT > 0.f); }
    }
    CHECK(g.tr.jamT <= 0.f); CHECK(g.clr.beaten == 1); }
  // ---- 11. panic gives time to get there: about 8 s plus the way, 15 s at most ----
  { Game g = clGame(75); clFace(g, 0, g.hoodPos(), 2.f); clFace(g, 1, g.hoodPos(), 3.f);
    g.tr.stab = 1.f; g.hurtTruck(5.f, "bump", g.tr.pos); CHECK(g.tr.panic); CHECK(g.tr.panicT >= 7.9f && g.tr.panicT < 9.5f); }
  { Game g = clGame(76); clFace(g, 0, g.hoodPos(), 60.f, 1.f); clFace(g, 1, g.hoodPos(), 70.f, 2.f);
    g.tr.stab = 1.f; g.hurtTruck(5.f, "bump", g.tr.pos); CHECK(g.tr.panic); CHECK(g.tr.panicT > 14.9f && g.tr.panicT <= 15.01f); }
  // ---- 12. tips: fire without a bottle points at the bottle on the truck; with a bottle at the fire ----
  { Game g = clGame(77); clFace(g, 0, g.tr.pos, 9.f); g.igniteTruck(0.5f); clStep(g, 5);
    const Tip& t = g.clr.tip[0]; CHECK(t.kind == TipKind::GrabExt);
    V3 e = g.nearestExtinguisher(g.pl[0].pos); CHECK(e.y > -1e5f); CHECK(distXZ(t.where, e) < 0.1f); CHECK(distXZ(e, g.tr.pos) < 3.f);   // it hangs on the truck
    CHECK(t.btn == (int)Btn::A);
    clFace(g, 0, e, 0.6f); clTap(g, 0, Btn::A, 4); CHECK(g.pl[0].held >= 0 && g.items[g.pl[0].held].id == ItemId::Extinguisher);
    clStep(g, 5); CHECK(g.clr.tip[0].kind == TipKind::SprayFire); CHECK(g.clr.tip[0].btn == (int)Btn::R);
    // hysteresis: nothing flickers while the situation stays the same
    TipKind k0 = g.clr.tip[0].kind; int flips = 0;
    for (int i = 0; i < 300; i++) { g.igniteTruck(0.01f); clStep(g); if (g.clr.tip[0].kind != k0) flips++; }
    CHECK(flips == 0);
    CHECK(g.clr.tip[1].kind == TipKind::GrabExt); }
  // ---- 13. tips: panic, burning, low health, hot item, and an event ----
  { Game g = clGame(78); clFace(g, 0, g.tr.pos, 12.f); g.tr.stab = 20.f; g.clr.lowHealth = false; clStep(g, 3);
    CHECK(g.clr.tip[0].kind == TipKind::FixEngine && g.clr.tip[0].btn == (int)Btn::R);
    g.hurtTruck(40.f, "boom", g.tr.pos); CHECK(g.tr.panic); clStep(g, 3);
    CHECK(g.clr.tip[0].kind == TipKind::Panic); CHECK(g.clr.tip[0].need == 3 && g.clr.tip[0].count > 5.f);
    g.pl[0].st = PState::Burn; g.pl[0].burn = 1.f; g.pl[0].stT = 3.f; clStep(g, 3);
    CHECK(g.clr.tip[0].kind == TipKind::Panic);                                            // the truck wins over my own flames
    g.tr.panic = false; g.tr.stab = 80.f; g.pl[0].st = PState::Burn; g.pl[0].burn = 1.f; g.pl[0].stT = 3.f; clStep(g, 2);
    CHECK(g.clr.tip[0].kind == TipKind::Burning && g.clr.tip[0].btn == (int)Btn::Z); }
  { Game g = clGame(79); clFace(g, 0, g.hopperPos(), 3.f); g.tr.hv.push_back({ItemId::Propane, 6.f, 12.f}); clStep(g, 3);
    CHECK(g.clr.tip[0].kind == TipKind::HotItem && g.clr.tip[0].count > 4.f && g.clr.tip[0].btn == (int)Btn::A); }
  { Game g = clGame(80); g.startEvent(9); Actor* d = clActor(g, ActorKind::Dino); clFace(g, 0, d->pos, 6.f); clStep(g, 2);
    CHECK(g.clr.tip[0].kind == TipKind::Dino); CHECK(g.clr.tip[0].need == 3); }
  // no tips for robots, none in practice
  { Game g = clGame(81); g.pl[0].ctl = Ctl::Bot; g.igniteTruck(0.5f); clStep(g, 3); CHECK(g.clr.tip[0].kind == TipKind::None); }
  { GameCfg gc; gc.seed = 5; gc.practice = true; std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Human; ps[i].ch = i; }
    Game g; g.init(gc, ps); g.igniteTruck(0.5f); clStep(g, 5); CHECK(g.clr.tip[0].kind == TipKind::None); }
  // ---- 14. the truck says why it hurts: cause on the dashboard, Gary explains it once, smoke below 35 ----
  { Game g = clGame(82); g.hurtTruck(5.f, "fire", g.tr.pos, true); clStep(g, 2);
    CHECK(g.clr.shown == Cause::Fire && g.clr.shownT > 1.f);
    bool said = false; for (const Bubble& b : g.bubbles) if (b.anchor == 100 && b.text == causeExplain(Cause::Fire)) said = true; CHECK(said);
    clStep(g, 60 * 8); g.bubbles.clear(); g.hurtTruck(5.f, "fire", g.tr.pos, true); clStep(g, 2);
    said = false; for (const Bubble& b : g.bubbles) if (b.anchor == 100 && b.text == causeExplain(Cause::Fire)) said = true; CHECK(!said);   // only the first time
    g.hurtTruck(4.f, "hunger", g.tr.pos, true); clStep(g, 2); CHECK(g.clr.shown == Cause::Hungry || g.clr.shown == Cause::Fire); }
  { Game g = clGame(83); g.tr.stab = 30.f; int smoke = 0; bool moan = false;
    for (int i = 0; i < 120; i++) { g.step(tune::SIM_DT); for (const Event& e : g.events) if (e.k == EvKind::Fx && e.a == (int)FxKind::Smoke && distXZ(e.p, g.hoodPos()) < 2.5f) smoke++; g.events.clear(); }
    CHECK(smoke >= 4);
    for (const Bubble& b : g.bubbles) if (b.anchor == 100) moan = true; CHECK(moan);
    g.tr.stab = 80.f; smoke = 0; for (int i = 0; i < 60; i++) { g.step(tune::SIM_DT); for (const Event& e : g.events) if (e.k == EvKind::Fx && e.a == (int)FxKind::Smoke && distXZ(e.p, g.hoodPos()) < 2.5f) smoke++; g.events.clear(); } CHECK(smoke == 0); }
  // ---- 15. every cause has words and a picture to go with it ----
  for (int c = 1; c < (int)Cause::COUNT; c++) { CHECK(std::string(causeName((Cause)c)).size() > 0); CHECK(std::string(causeTip((Cause)c)).size() > 10); CHECK(std::string(causeGary((Cause)c)).size() > 5); }
  CHECK(causeOf("hunger") == Cause::Hungry && causeOf("overfill") == Cause::Full && causeOf("lightning") == Cause::Boom && causeOf("whatever") == Cause::Other);
}
