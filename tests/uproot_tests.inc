// "Lift anything" (src/sim/uproot.cpp): trees and lamp posts come out of the ground and go into the truck.

static Game upGame(uint64_t seed = 21, int shift = 1, bool kid = false) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.chaos = 0.f; gc.steal = 0.f;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Human; ps[i].ch = i; ps[i].col = i; ps[i].kid = kid; }
  Game g; g.init(gc, ps); return g;
}
// a standing thing of this kind with no bag or bin within reach
static int upFind(const Game& g, PropKind k) {
  for (int i = 0; i < (int)g.world.props.size(); i++) {
    const Prop& p = g.world.props[i]; if (p.kind != k || p.gone) continue;
    bool clear = p.pos.z > 25.f; for (const Item& it : g.items) if (it.alive && distXZ(it.pos, p.pos) < 7.f) clear = false;
    if (clear) return i;
  }
  return -1;
}
static void upPut(Game& g, int pl, int prop, float dist = 1.6f, float side = 0.f) {
  Player& p = g.pl[pl]; const V3 at = g.world.props[prop].pos; const V3 d = rotY(normXZ(g.world.route.posAt(g.world.route.project(at)) - at), side);
  p.pos = at + d * dist; p.pos.y = 0; p.vel = v3(); p.st = PState::Walk; p.yaw = p.visYaw = yawFromDir(-d.x, -d.z); p.camYaw = p.yaw;
}
static void upStep(Game& g, float secs, bool a0 = false, bool a1 = false) {
  for (int i = 0; i < (int)(secs * 60.f + 0.5f); i++) { PadFrame f; f.a = a0; g.setInput(0, f); f.a = a1; g.setInput(1, f); g.step(tune::SIM_DT); g.events.clear(); }
}
static void upTruckTo(Game& g, int prop) {      // park the truck with its mouth a few steps away
  const Route& R = g.world.route; const float s = R.project(g.world.props[prop].pos) + 9.f; g.tr.pos = R.posAt(s, 1.9f); g.tr.yaw = R.yawAt(s); g.tr.s = s; g.tr.speed = 0;
  while (g.tr.nextStop < (int)g.world.stops.size() && g.world.stops[g.tr.nextStop].s + 9.f < s) g.tr.nextStop++;
}

static void testUproot() {
  for (PropKind k : {PropKind::Tree, PropKind::Lamp, PropKind::Pine}) {
    Game g; int i = -1; for (uint64_t s = 21; s < 40 && i < 0; s++) { g = upGame(s); i = upFind(g, k); } CHECK(i >= 0); if (i < 0) continue;
    upTruckTo(g, i); upPut(g, 0, i); const V3 at = g.world.props[i].pos; const int score = g.score;
    CHECK(g.world.pointInObstacle(at));
    // a short press does nothing, the prompt shows the button
    upStep(g, 0.05f, true); upStep(g, 0.2f); CHECK(g.up.thing[0] < 0 && !g.world.props[i].gone);
    bool hint = false; for (int n = 0; n < g.pl[0].nPrompts; n++) hint |= g.pl[0].prompts[n].ico == Ico::Uproot && g.pl[0].prompts[n].btn == Btn::A; CHECK(hint);
    // letting go early: it stays where it is
    upStep(g, 1.0f, true); CHECK(g.pullingBig(g.pl[0])); CHECK(g.world.props[i].gone == 1); CHECK(g.world.pointInObstacle(at));
    upStep(g, 5.f); CHECK(!g.world.props[i].gone); CHECK(g.up.thing[0] < 0);
    // the whole way: pull, carry, feed
    upPut(g, 0, i); upTruckTo(g, i); upStep(g, 3.3f, true); CHECK(g.carryingBig(g.pl[0])); CHECK(g.world.props[i].gone == 2); CHECK(!g.world.pointInObstacle(at));
    upStep(g, 0.5f, false); CHECK(g.carryingBig(g.pl[0]));                       // the press that pulled it out does not drop it
    g.pl[0].pos = g.hopperPos() + fwdFromYaw(g.tr.yaw) * -4.5f; g.pl[0].pos.y = 0; upStep(g, 0.1f, true); CHECK(!g.carryingBig(g.pl[0]));
    upStep(g, 6.f); CHECK(g.score > score + 40); CHECK(g.up.lump < 0 && g.up.bits.size() == 1); CHECK(g.tr.fill > 0.02f); CHECK(g.up.gape < 0.01f);
    CHECK(g.world.props[i].gone == 2); CHECK(!g.nanFound && !g.outOfWorld);
  }
  { // bags come first: with a bag in reach the button grabs the bag, however long it is held
    Game g = upGame(); const int i = upFind(g, PropKind::Tree); upPut(g, 0, i); const int k = g.spawnItem(ItemId::BinBag, g.pl[0].pos + fwdFromYaw(g.pl[0].yaw) * 1.2f); g.items[k].st = IState::Rest;
    upStep(g, 3.f, true); CHECK(g.pl[0].held == k); CHECK(!g.world.props[i].gone); }
  { // together it goes faster, and only one of them carries it
    Game a = upGame(), b = a; const int i = upFind(a, PropKind::Tree); upPut(a, 0, i); upPut(b, 0, i); upPut(b, 1, i, 1.6f, 1.2f);
    float ta = 0, tb = 0; while (!a.carryingBig(a.pl[0]) && ta < 6.f) { upStep(a, 1.f / 60.f, true); ta += 1.f / 60.f; }
    while (!b.carryingBig(b.pl[0]) && !b.carryingBig(b.pl[1]) && tb < 6.f) { upStep(b, 1.f / 60.f, true, true); tb += 1.f / 60.f; }
    CHECK(ta > 1.f && ta < 4.f); CHECK(tb < ta * 0.75f); CHECK(b.carryingBig(b.pl[0]) != b.carryingBig(b.pl[1])); }
  { // knocked over: the tree lands next to the player, inside the world, and can be picked up again
    Game g = upGame(); const int i = upFind(g, PropKind::Tree); upTruckTo(g, i); upPut(g, 0, i); upStep(g, 3.3f, true); CHECK(g.carryingBig(g.pl[0]));
    g.tumble(g.pl[0], 1.f); upStep(g, 3.f); CHECK(!g.carryingBig(g.pl[0])); CHECK(g.up.things[0].st == UpSt::Rest); CHECK(finite3(g.up.things[0].pos)); CHECK(std::fabs(g.world.route.latOf(g.up.things[0].pos, g.world.route.project(g.up.things[0].pos))) < 13.f);
    g.pl[0].st = PState::Walk; g.pl[0].pos = g.up.things[0].pos + v3(1.f, 0, 0); g.world.resolveCircle(g.pl[0].pos, 0.6f); upStep(g, 0.6f, true); CHECK(g.carryingBig(g.pl[0])); }
  { // a thrown tree finds the mouth from far away
    Game g = upGame(); const int i = upFind(g, PropKind::Tree); upTruckTo(g, i); upPut(g, 0, i); upStep(g, 3.3f, true); upStep(g, 0.5f); Player& p = g.pl[0]; CHECK(g.carryingBig(p));
    p.pos = g.hopperPos() + fwdFromYaw(g.tr.yaw) * -12.f; p.pos.y = 0; p.yaw = g.tr.yaw + 0.6f; PadFrame f; f.b = true; g.setInput(0, f); g.step(tune::SIM_DT); upStep(g, 5.f); CHECK(g.up.eaten[0] == 1); }
  { // the practice yard stays as it is
    Game g = upGame(); g.cfg.practice = true; const int i = upFind(g, PropKind::Tree); upPut(g, 0, i); upStep(g, 3.f, true); CHECK(!g.world.props[i].gone); }
  { // a parked car, a shed and a whole house: pulled out, carried by two, swallowed; the truck is full but fine, the people are fine
    for (UpKind k : {UpKind::Car, UpKind::Shed, UpKind::House}) { if (k == UpKind::House && !UP_HOUSES) continue;
      Game g; int idx = -1; UpSpot q;
      for (uint64_t s = 21; s < 60 && idx < 0; s++) { g = upGame(s);
        for (int i = 0; i < (int)g.world.props.size() + (int)g.world.lots.size() && idx < 0; i++) {
          const int id = i < (int)g.world.props.size() ? i : UP_LOT + i - (int)g.world.props.size(); if (!upSpot(g.world, id, q) || q.k != k) continue;
          const V3 e = toWorld(v3(0, 0, q.hz + 0.9f), q.pos, q.yaw); bool clear = q.pos.z > 30.f && !g.world.pointInObstacle(e, 0.6f); for (const Item& it : g.items) if (it.alive && distXZ(it.pos, e) < 4.f) clear = false;
          if (clear) idx = id; } }
      CHECK(idx >= 0); if (idx < 0) continue;
      upSpot(g.world, idx, q); const V3 out = fwdFromYaw(q.yaw); const float s = g.world.route.project(q.pos) + 9.f;
      auto park = [&] { g.tr.pos = g.world.route.posAt(s, 1.9f); g.tr.yaw = g.world.route.yawAt(s); g.tr.s = s; g.tr.speed = 0; };
      park(); while (g.tr.nextStop < (int)g.world.stops.size() && g.world.stops[g.tr.nextStop].s + 9.f < s) g.tr.nextStop++;
      for (int i = 0; i < 2; i++) { Player& p = g.pl[i]; p.pos = q.pos + out * (q.hz + 0.9f) + rightOf(q.yaw) * (i ? 0.6f : -0.6f); p.pos.y = 0; p.vel = v3(); p.st = PState::Walk; p.yaw = p.visYaw = p.camYaw = yawFromDir(-out.x, -out.z); }
      float one = 0; while (one < 8.f && g.up.pulled == 0) { upStep(g, 1.f / 60.f, true, true); park(); one += 1.f / 60.f; }
      CHECK(g.up.pulled == 1); CHECK(one < (k == UpKind::House ? 7.f : 3.f)); CHECK(g.carryingBig(g.pl[0]) && g.carryingBig(g.pl[1])); CHECK(!g.world.pointInObstacle(q.pos)); upSpot(g.world, idx, q); CHECK(q.gone == 2);
      upStep(g, 0.6f); CHECK(g.carryingBig(g.pl[0]) && g.carryingBig(g.pl[1]));
      park(); const float stab = g.tr.stab; const int h = g.up.things[0].h; g.pl[h].pos = g.hopperPos() + fwdFromYaw(g.tr.yaw) * -5.f; g.pl[h].pos.y = 0; upStep(g, 0.1f, h == 0, h == 1); CHECK(!g.carryingBig(g.pl[0]) && !g.carryingBig(g.pl[1]));
      upStep(g, k == UpKind::House ? 10.f : 7.f); CHECK(g.up.eaten[(int)k] == 1); CHECK(g.tr.stab > stab - 12.f); CHECK(g.up.lump < 0); CHECK(!g.nanFound && !g.outOfWorld && g.outcome == Outcome::Running);
      if (k == UpKind::House) { CHECK(g.up.tents.size() == 1); for (const Resident& r : g.res) if (r.lot == idx - UP_LOT) CHECK(finite3(r.pos) && distXZ(r.pos, q.pos) < 30.f);
        for (int i = 0; i < 60 * 60; i++) { g.step(tune::SIM_DT); g.events.clear(); } CHECK(!g.nanFound && !g.outOfWorld); CHECK(g.maxStuck < 30.f); }
    } }
  { // cars, sheds and signs never stand in the road, in a house, or on a stop
    for (uint64_t s = 1; s < 25; s++) for (int shift = 1; shift <= SHIFT_COUNT; shift++) { Game g = upGame(s, shift); int n = 0;
      for (const Prop& p : g.world.props) if (p.kind == PropKind::Car || p.kind == PropKind::Shed) { if (p.r > 0 || !p.boxed) continue; n++; CHECK(std::fabs(g.world.route.latOf(p.pos, g.world.route.project(p.pos))) > 8.f); for (const Lot& l : g.world.lots) { const V3 q = toLocal(p.pos, l.center, l.yaw); CHECK(std::fabs(q.x) > l.hw || std::fabs(q.z) > l.hd); } }
      CHECK(n > 0); } }
  // keen bots, all shifts: things get eaten, nobody and nothing gets stuck, the same seed gives the same shift
  for (int shift = 1; shift <= SHIFT_COUNT; shift++) for (uint64_t seed = 1; seed <= 3; seed++) {
    std::string sig[2];
    for (int r = 0; r < (seed == 1 ? 2 : 1); r++) {
      Game g = upGame(seed, shift); g.cfg.lift = 1.f; g.cfg.chaos = 1.f; for (Player& p : g.pl) { p.ctl = Ctl::Bot; p.ai.skill = 0.85f; }
      for (int i = 0; i < 60 * 400 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); }
      CHECK(!g.nanFound); CHECK(!g.outOfWorld); CHECK(g.maxStuck < 30.f); CHECK(g.up.pulled > 0);
      sig[r] = std::to_string(g.score) + "|" + std::to_string(g.t) + "|" + std::to_string(g.up.pulled);
    }
    if (seed == 1) CHECK(sig[0] == sig[1]);
  }
}

// Nearly everything that stands around can be taken along: every sort of scenery in every place comes out, is carried and is swallowed.
// Quick run: ./chaos_tests --lift
static void testLiftScenery() {
  { // the yellow camera buttons: C-right swings the camera to the right (the view turns left), C-left the other way
    for (int right = 0; right < 2; right++) { Game g = upGame(); const float y0 = g.pl[0].camYaw; PadFrame f; f.cr = right; f.cl = !right;
      for (int i = 0; i < 30; i++) { g.setInput(0, f); g.step(tune::SIM_DT); }
      const float d = angDiff(y0, g.pl[0].camYaw); const V3 v = fwdFromYaw(g.pl[0].camYaw), r = rightOf(y0); CHECK(std::fabs(d) > 0.5f); CHECK((v.x * r.x + v.z * r.z < 0) == (right == 1)); } }
  { // nobody goes into the truck: the sunbather's parasol, the lifeguard and the ice-cream seller stay, empty parasols still come out
    int people = 0, empty = 0;
    for (int shift = 1; shift <= SHIFT_COUNT; shift++) {
      const Game base = upGame(21, shift);
      for (int i = 0; i < (int)base.world.props.size(); i++) {
        const Prop& p = base.world.props[i]; UpSpot q;
        if (p.kind == PropKind::Lifeguard || p.kind == PropKind::Kiosk || (p.kind == PropKind::Parasol && p.variant == 1)) {
          people++; CHECK(!upSpot(base.world, i, q));
          Game g = base; upTruckTo(g, i); upPut(g, 0, i, std::max(p.r, std::max(p.hx, p.hz)) + 0.8f, 0.f); upStep(g, 6.f, true); CHECK(g.world.props[i].gone == 0);
        } else if (p.kind == PropKind::Parasol) { empty++; CHECK(upSpot(base.world, i, q)); }
      }
    }
    CHECK(people > 0 && empty > 0); }
  int kinds = 0;
  for (int shift = 1; shift <= SHIFT_COUNT; shift++) {
    std::vector<int> seen; int can = 0, all = 0;      // seen: kind * 32 + variant
    for (uint64_t seed = 21; seed < 25; seed++) {
      Game base = upGame(seed, shift);
      for (int i = 0; i < (int)base.world.props.size(); i++) {
        const Prop& p = base.world.props[i]; if (p.kind == PropKind::Puddle || p.kind == PropKind::Leaf || p.kind == PropKind::Gate || p.kind == PropKind::DumpHill) continue;
        all++; UpSpot q; if (!upSpot(base.world, i, q)) continue;
        can++; const int key = (int)p.kind * 32 + p.variant % 16; if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
        const float s = base.world.route.project(p.pos); if (s < 25.f || s > base.world.dumpS - 25.f || std::fabs(base.world.route.latOf(p.pos, s)) > 34.f) continue;
        bool clear = true; for (const Item& it : base.items) if (it.alive && distXZ(it.pos, p.pos) < 4.5f + q.r) clear = false;
        if (!clear) continue;
        // stand next to it on some free side where it is the thing A would take
        Game g = base; upTruckTo(g, i); const float edge = q.box ? std::max(q.hx, q.hz) : q.r; bool ok = false;
        for (int k = 0; k < 12 && !ok; k++) { upPut(g, 0, i, edge + 0.8f, k * 0.52f); g.pl[1].pos = g.world.route.posAt(8.f, 0); if (g.world.pointInObstacle(g.pl[0].pos, 0.4f)) continue; g.setInput(0, PadFrame{}); g.step(tune::SIM_DT); ok = g.up.aim[0] == i; }
        if (!ok) continue;
        seen.push_back(key); kinds++;
        float t = 0; while (g.up.pulled == 0 && t < 9.f) { upStep(g, 1.f / 60.f, true); t += 1.f / 60.f; }
        CHECK(g.up.pulled == 1); CHECK(g.world.props[i].gone == 2); CHECK(g.carryingBig(g.pl[0])); if (q.k == UpKind::Stuff) CHECK(t < 2.2f);
        if (g.up.pulled != 1) { std::printf("lift: shift %d kind %d variant %d not pulled in %.1f s\n", shift, (int)p.kind, p.variant, t); continue; }
        if (q.r > 0) CHECK(!g.world.pointInObstacle(p.pos));
        upStep(g, 0.6f); upTruckTo(g, i); const int score = g.score, eaten = g.up.eaten[(int)q.k];
        g.pl[0].pos = g.hopperPos() + fwdFromYaw(g.tr.yaw) * -4.5f; g.pl[0].pos.y = 0; upStep(g, 0.1f, true); upStep(g, 5.f);
        CHECK(g.up.eaten[(int)q.k] == eaten + 1); CHECK(g.score > score); CHECK(!g.nanFound && !g.outOfWorld && g.outcome == Outcome::Running);
      }
    }
    std::printf("lift: %s: %d of %d standing things can be picked up, %d sorts tried\n", mood(shift).name, can / 4, all / 4, (int)seen.size());
    CHECK(can > all * 9 / 10); CHECK((int)seen.size() >= 6);
  }
  CHECK(kinds > 60);
}
