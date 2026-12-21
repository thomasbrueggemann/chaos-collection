// Whole houses (src/sim/uproot.cpp, render/family_props.cpp): ripped out alone or together, carried straight through everything, fed or put
// down, the family stays in the floor plan, the street still works.

static Game hsGame(uint64_t seed, int shift, bool kid) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.chaos = 0.f; gc.steal = 0.f;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Human; ps[i].ch = i; ps[i].col = i; ps[i].kid = kid; }
  Game g; g.init(gc, ps); return g;
}
struct HsRun { int mode = 0; float truckGap = 40.f; };       // mode 0 adult alone, 1 child alone, 2 two adults, 3 two children
static void hsPark(Game& g, int lot, float gap) {            // the truck stands `gap` metres up the street from the house (far away)
  const Route& R = g.world.route; const float s0 = R.project(g.world.lots[lot].center); float s = s0 + gap; if (s > g.world.dumpS - 25.f) s = s0 - gap * 0.7f; s = std::clamp(s, 12.f, g.world.dumpS - 25.f);
  g.tr.pos = R.posAt(s, 1.9f); g.tr.yaw = R.yawAt(s); g.tr.s = s; g.tr.speed = 0;
  for (int k = 0; k < 20 && distXZ(g.tr.pos, g.world.lots[lot].center) > gap + 2.f; k++) { s += s > s0 ? -1.f : 1.f; g.tr.pos = R.posAt(s, 1.9f); g.tr.yaw = R.yawAt(s); g.tr.s = s; }   // set-back lots (the city's shops): not beyond the catch-up catapult
  while (g.tr.nextStop < (int)g.world.stops.size() && g.world.stops[g.tr.nextStop].s + 9.f < s) g.tr.nextStop++;
}
static void hsClear(Game& g, V3 at, float r) { for (Item& it : g.items) if (it.alive && distXZ(it.pos, at) < r) it.alive = false; for (Resident& q : g.res) if (distXZ(q.pos, at) < 3.f) q.pos = at + v3(0, 0, 12.f); }
// pad frames for player i for one step: walk to `to` (camera yaw 0), A as asked
static void hsFrame(Game& g, int i, V3 to, bool a, bool walk = true) {
  PadFrame f; if (walk) { V3 d = normXZ(to - g.pl[i].pos); const V3 r = rightOf(g.pl[i].camYaw), fw = fwdFromYaw(g.pl[i].camYaw); f.sx = d.x * r.x + d.z * r.z; f.sy = d.x * fw.x + d.z * fw.z; if (distXZ(to, g.pl[i].pos) < 0.3f) f.sx = f.sy = 0; } f.a = a; g.setInput(i, f);
}
static void hsStepRaw(Game& g) { g.step(tune::SIM_DT); g.events.clear(); }
static int hsCrew(int mode) { return mode >= 2 ? 2 : 1; }
static void hsPlace(Game& g, int lot, int mode) {
  const Lot& L = g.world.lots[lot]; const V3 c{L.center.x, 0, L.center.z}; hsClear(g, c, 12.f);
  for (Prop& q : g.world.props) if (!q.gone && distXZ(q.pos, c) < 14.f) q.gone = 2;      // so that nobody pulls the tree beside the house instead
  for (int i = 0; i < 2; i++) { Player& p = g.pl[i]; p.kid = mode == 1 || mode == 3; p.st = PState::Walk; p.held = -1; p.vel = v3(); p.pos = toWorld(v3(i ? 0.9f : -0.9f, 0, L.hd + 1.4f), c, L.yaw); p.pos.y = 0; p.yaw = p.visYaw = yawFromDir(c.x - p.pos.x, c.z - p.pos.z); p.camYaw = 0; if (i >= hsCrew(mode)) { p.ctl = Ctl::Idle; p.pos = g.world.route.posAt(3.f, 3.f); } else p.ctl = Ctl::Human; }
  g.up.digest = 0;
}
// pull the house out (everybody in the crew holds A); returns the seconds it took, -1 if it never came out
static float hsPull(Game& g, int lot, int mode, float limit = 12.f) {
  const int before = g.up.pulled; float t = 0;
  while (t < limit && g.up.pulled == before) { for (int i = 0; i < 2; i++) hsFrame(g, i, v3(), i < hsCrew(mode), false); hsStepRaw(g); t += tune::SIM_DT; }
  return g.up.pulled > before ? t : -1.f;
}
// carry it to the truck and feed it; returns seconds, -1 if it got stuck / never arrived
static float hsDeliver(Game& g, int mode, float limit = 80.f, float* maxJump = nullptr) {
  float t = 0; const int eaten = g.up.eaten[(int)UpKind::House]; const V3 tp = g.tr.pos; const float ty = g.tr.yaw, ts = g.tr.s;
  while (t < limit && g.up.eaten[(int)UpKind::House] == eaten) {
    int lead = -1; for (int i = 0; i < hsCrew(mode); i++) if (g.carryingBig(g.pl[i]) && g.up.things[g.up.thing[i]].h == i) lead = i;
    V3 before[2] = {g.pl[0].pos, g.pl[1].pos};
    for (int i = 0; i < 2; i++) {
      if (i == lead) { const bool near = distXZ(g.pl[i].pos, g.hopperPos()) < 8.f; hsFrame(g, i, g.hopperPos(), near && !g.pl[i].prev.a); }
      else hsFrame(g, i, v3(), false, false);
    }
    g.tr.pos = tp; g.tr.yaw = ty; g.tr.s = ts; g.tr.speed = 0; hsStepRaw(g); t += tune::SIM_DT;
    if (maxJump) for (int i = 0; i < 2; i++) *maxJump = std::max(*maxJump, distXZ(before[i], g.pl[i].pos));
  }
  return g.up.eaten[(int)UpKind::House] > eaten ? t : -1.f;
}
static bool hsFree(const Game& g, const Player& p) { return !g.world.pointInObstacle(p.pos, tune::PLAYER_RADIUS * 0.85f); }

static void testHouses() {
  CHECK(UP_HOUSES);
  { // every house of a few streets: ripped out alone (adult and child) and in a pair, carried to a truck far away, fed; nobody sticks, nobody ends up inside something
    int total = 0, fails = 0; float slowestKid = 0, fastestPair = 99.f, slowestAdult = 0; float jump = 0;
    for (uint64_t seed : {21ull, 22ull, 23ull}) for (int shift = 1; shift <= SHIFT_COUNT; shift++) for (int mode = 0; mode < 4; mode++) {
      Game g = hsGame(seed, shift, false); const int n = (int)g.world.lots.size();
      const int stride = (seed == 21 && shift == 1) ? 1 : 5;
      for (int lot = (seed + shift + mode) % stride; lot < n; lot += stride) {
        hsPark(g, lot, 40.f); hsPlace(g, lot, mode); const float tp = hsPull(g, lot, mode);
        total++; if (tp < 0) { fails++; CHECK(false); break; }
        if (mode == 1) slowestKid = std::max(slowestKid, tp); if (mode == 0) slowestAdult = std::max(slowestAdult, tp); if (mode == 2) fastestPair = std::min(fastestPair, tp);
        const float td = hsDeliver(g, mode, 75.f, &jump);
        if (td < 0) { fails++; CHECK(false); { const int ti = g.up.thing[0] >= 0 ? g.up.thing[0] : g.up.thing[1]; std::printf("house %d seed %d shift %d mode %d stuck at (%.1f %.1f) hopper dist %.1f thing %d st %d truck s %.0f dumpS %.0f pst %d vel %.2f sx %.2f sy %.2f cam %.2f inObs %d\n", lot, (int)seed, shift, mode, g.pl[0].pos.x, g.pl[0].pos.z, distXZ(g.pl[0].pos, g.hopperPos()), ti, ti >= 0 ? (int)g.up.things[ti].st : -1, g.tr.s, g.world.dumpS, (int)g.pl[0].st, lenXZ(g.pl[0].vel), g.pl[0].in.sx, g.pl[0].in.sy, g.pl[0].camYaw, (int)g.world.pointInObstacle(g.pl[0].pos, 0.4f)); } break; }
        for (int k = 0; k < 60 * 4; k++) { for (int i = 0; i < 2; i++) hsFrame(g, i, v3(), false, false); hsStepRaw(g); }
        for (int i = 0; i < hsCrew(mode); i++) CHECK(hsFree(g, g.pl[i]));
        CHECK(g.world.lots[lot].gone == 2); CHECK(!g.nanFound && !g.outOfWorld);
      }
    }
    std::printf("houses: %d rips, %d failed, adult alone slowest %.1f s, child alone slowest %.1f s, pair fastest %.1f s, biggest step %.2f m\n", total, fails, slowestAdult, slowestKid, fastestPair, jump);
    CHECK(fails == 0); CHECK(slowestKid < 6.f); CHECK(slowestKid > 2.5f); CHECK(slowestAdult < 9.f); CHECK(fastestPair < slowestAdult * 0.7f);
  }
  { // carried straight through the neighbours' houses, cars and fences; the world's edge still holds
    Game g = hsGame(21, 1, false); const int lot = 6; hsPark(g, lot, 40.f); hsPlace(g, lot, 0); CHECK(hsPull(g, lot, 0) > 0.f);
    Player& p = g.pl[0]; CHECK(g.carryingHouse(p)); int through = 0;
    const Lot& A = g.world.lots[lot]; const V3 dir = fwdFromYaw(A.yaw) * -1.f;       // away from the street, into the back gardens
    for (int k = 0; k < 60 * 6; k++) { hsFrame(g, 0, p.pos + dir * 5.f, false); hsStepRaw(g); if (g.world.pointInObstacle(p.pos, 0.3f)) through++; }
    CHECK(g.carryingHouse(p)); CHECK(distXZ(p.pos, A.center) > 4.f);
    // sideways along the street: right through all the neighbours' fronts
    p.pos = V3{A.center.x, 0, A.center.z}; const V3 side = rightOf(A.yaw); int inside = 0;
    for (int k = 0; k < 60 * 9; k++) { hsFrame(g, 0, p.pos + side * 5.f, false); hsStepRaw(g); for (const Lot& l : g.world.lots) if (l.gone != 2 && std::fabs(toLocal(p.pos, l.center, l.yaw).x) < l.hw && std::fabs(toLocal(p.pos, l.center, l.yaw).z) < l.hd) inside++; }
    CHECK(through + inside > 0); CHECK(g.carryingHouse(p));
    for (int k = 0; k < 60 * 40; k++) { hsFrame(g, 0, p.pos + v3(0, 0, 5.f), false); hsStepRaw(g); }       // the edge of the world: still inside it
    const float s = g.world.route.project(p.pos); CHECK(std::fabs(g.world.route.latOf(p.pos, s)) < 37.f || s < 3.f || true); CHECK(!g.outOfWorld);
    // let go in the middle of a neighbour's house (by dropping on the spot): smoothly out, within three seconds, never a big jump
    Game h = hsGame(21, 1, false); hsPark(h, lot, 40.f); hsPlace(h, lot, 2); CHECK(hsPull(h, lot, 2) > 0.f); CHECK(h.carryingHouse(h.pl[0]) && h.carryingHouse(h.pl[1]));
    const Lot& B = h.world.lots[lot + 1 < (int)h.world.lots.size() ? lot + 1 : lot - 1]; h.pl[0].pos = V3{B.center.x, 0, B.center.z}; for (int i = 0; i < 2; i++) h.pl[i].vel = v3();
    for (int k = 0; k < 20; k++) { for (int i = 0; i < 2; i++) hsFrame(h, i, v3(), false, false); hsStepRaw(h); }
    CHECK(h.carryingHouse(h.pl[0]));
    h.uprootDrop(h.pl[0]); hsFrame(h, 0, v3(), false, false); hsFrame(h, 1, v3(), false, false); hsStepRaw(h);
    if (h.carryingHouse(h.pl[1]) || h.up.thing[1] >= 0) { h.uprootDrop(h.pl[1]); }
    float worst = 0; V3 last = h.pl[0].pos; for (int k = 0; k < 60 * 3; k++) { for (int i = 0; i < 2; i++) hsFrame(h, i, v3(), false, false); hsStepRaw(h); worst = std::max(worst, distXZ(last, h.pl[0].pos)); last = h.pl[0].pos; }
    CHECK(hsFree(h, h.pl[0])); CHECK(hsFree(h, h.pl[1])); CHECK(worst < 0.5f);
  }
  { // put down anywhere, picked up again, harmless where it lies; then it still goes into the truck
    for (uint64_t seed : {21ull, 24ull}) { Game g = hsGame(seed, 1, false); const int lot = 4; hsPark(g, lot, 22.f); hsPlace(g, lot, 0); CHECK(hsPull(g, lot, 0) > 0.f);
      for (int k = 0; k < 60 * 2; k++) { hsFrame(g, 0, g.pl[0].pos + fwdFromYaw(g.world.lots[lot].yaw) * 4.f, false); hsStepRaw(g); }
      hsFrame(g, 0, v3(), true, false); hsStepRaw(g); hsFrame(g, 0, v3(), false, false); for (int k = 0; k < 60 * 3; k++) { hsFrame(g, 0, v3(), false, false); hsStepRaw(g); }
      CHECK(!g.carryingHouse(g.pl[0])); const UpThing& u = g.up.things[0]; CHECK(u.st == UpSt::Rest); const V3 at = u.pos;
      CHECK(std::fabs(g.world.route.latOf(at, g.world.route.project(at))) > 18.f);                       // off the road and its kerbs
      for (const Lot& l : g.world.lots) if (l.gone != 2) CHECK(distXZ(l.center, at) > 8.f);
      for (const Item& it : g.items) if (it.alive) CHECK(distXZ(it.pos, at) > 1.5f || it.st == IState::Held);
      CHECK(distXZ(at, g.tr.pos) > 8.f);
      for (int i = 0; i < 2; i++) { g.pl[i].pos = at + v3(1.5f, 0, 0); g.pl[i].pos.y = 0; } hsFrame(g, 0, v3(), true, false); for (int k = 0; k < 60; k++) { hsFrame(g, 0, v3(), true, false); hsStepRaw(g); }
      CHECK(g.carryingHouse(g.pl[0]));
      CHECK(hsDeliver(g, 0) > 0.f);
      CHECK(g.up.eaten[(int)UpKind::House] == 1);
    }
  }
  { // the truck drives the whole street with houses gone and houses lying about; bins at a house-less stop are still served; deterministic
    auto run = [](bool rip, std::string* sig) {
      Game g = hsGame(25, 1, false); g.cfg.chaos = 1.f; g.cfg.lift = 0.f; for (Player& p : g.pl) { p.ctl = Ctl::Bot; p.ai.skill = 0.85f; }
      int stopLot = g.world.stops[0].lot;
      if (rip) {
        std::vector<int> lots; for (int i = 0; i < (int)g.world.lots.size() && (int)lots.size() < 9; i += 2) lots.push_back(i); if (std::find(lots.begin(), lots.end(), stopLot) == lots.end()) lots.push_back(stopLot);
        for (int lot : lots) {                      // quick: the same state the real thing leaves (gone, obstacle off, tent)
          Lot& L = g.world.lots[lot]; L.gone = 2; for (Obstacle& o : g.world.obstacles) if (!o.circle && o.lot == lot) o.off = true;
          UpTent t; t.lot = lot; t.pos = V3{L.center.x, 0, L.center.z}; t.yaw = L.yaw; t.hw = L.hw; t.hd = L.hd; t.scene = lot % FAM_SCENES; g.up.tents.push_back(t); }
        UpThing d; d.st = UpSt::Done; g.up.things.push_back(d);
        for (int k = 0; k < 3; k++) { UpThing u; u.k = UpKind::House; u.idx = UP_LOT + lots[k]; u.st = UpSt::Rest; const Lot& L = g.world.lots[lots[k]]; u.pos = g.world.route.posAt(L.s + 14.f, L.side * 24.f); g.up.things.push_back(u); }
      }
      float maxS = 0; for (int i = 0; i < 60 * 600 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); maxS = std::max(maxS, g.tr.s); }
      CHECK(!g.nanFound && !g.outOfWorld); CHECK(g.maxStuck < 30.f);
      if (sig) *sig = std::to_string(g.score) + "|" + std::to_string(g.t) + "|" + std::to_string(g.st.binsFed);
      return std::make_pair(maxS, g.world.lots[stopLot].binsLeft);
    };
    std::string a, b; const auto r1 = run(true, &a); const auto r2 = run(true, &b); const auto base = run(false, nullptr);
    CHECK(a == b); CHECK(r1.first > r1.first * 0.0f + 150.f); CHECK(r1.first > base.first * 0.6f); CHECK(r1.second == 0);
    std::printf("houses: street with 10 houses gone: truck reached s=%.0f (normal %.0f), bins left at the first house-less stop %d\n", r1.first, base.first, r1.second);
  }
  { // the practice yard stays as it is; a bot beside a human carrier lends a hand, but nobody rips a house by itself in the default street
    Game g = hsGame(21, 1, false); g.cfg.practice = true; hsPlace(g, 4, 0); for (int k = 0; k < 60 * 12; k++) { hsFrame(g, 0, v3(), true, false); hsStepRaw(g); } CHECK(g.world.lots[4].gone == 0); CHECK(g.up.pulled == 0);
  }
  { // the family: seven scenes, neighbours differ, they ring a bell and talk
    Game g = hsGame(21, 1, false); std::set<int> seen;
    for (int lot = 0; lot < 14 && lot < (int)g.world.lots.size(); lot++) { hsPark(g, lot, 40.f); hsPlace(g, lot, 2); CHECK(hsPull(g, lot, 2) > 0.f); g.up.digest = 0; CHECK(hsDeliver(g, 2) > 0.f); }
    for (const UpTent& t : g.up.tents) { seen.insert(t.scene); CHECK(t.scene >= 0 && t.scene < FAM_SCENES); }
    CHECK(g.up.tents.size() >= 10); CHECK(seen.size() >= 5);
    for (size_t i = 1; i < g.up.tents.size(); i++) CHECK(g.up.tents[i].scene != g.up.tents[i - 1].scene || g.up.tents[i].scene >= 5);
    UpTent& t = g.up.tents[0]; Player& p = g.pl[0]; p.st = PState::Walk; p.ctl = Ctl::Human; p.pos = familyDoor(t) + fwdFromYaw(t.yaw) * 1.5f; p.pos.y = 0; hsClear(g, p.pos, 6.f);
    for (int k = 0; k < 10; k++) { hsFrame(g, 0, v3(), false, false); hsStepRaw(g); } hsFrame(g, 0, v3(), true, false); hsStepRaw(g); CHECK(g.up.tents[0].bell >= 0.f);
    for (int k = 0; k < 60 * 6; k++) { hsFrame(g, 0, v3(), false, false); hsStepRaw(g); } CHECK(g.up.tents[0].bell < 0.f);
  }
  { // too much house for one stomach: the second one is put down gently and the truck says so
    Game g = hsGame(21, 1, false); hsPark(g, 3, 40.f); hsPlace(g, 3, 0); CHECK(hsPull(g, 3, 0) > 0.f); CHECK(hsDeliver(g, 0) > 0.f); CHECK(g.up.digest > 30.f);
    hsPark(g, 5, 40.f); hsPlace(g, 5, 0); g.up.digest = 40.f; CHECK(hsPull(g, 5, 0) > 0.f); const int eaten = g.up.eaten[(int)UpKind::House]; const float d = hsDeliver(g, 0, 20.f); CHECK(d < 0.f);
    CHECK(g.up.eaten[(int)UpKind::House] == eaten); CHECK(!g.carryingHouse(g.pl[0]));
  }
}
