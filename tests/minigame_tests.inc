// Mini games and the phone's gadgets.
#include "sim/minis/mini_ext.hpp"
static Game miniGame(uint64_t seed, int shift, Ctl who = Ctl::Bot, bool minis = false) {
  GameCfg c; c.seed = seed; c.shift = shift; c.minis = minis; std::array<Player, 2> ps;
  for (int i = 0; i < 2; i++) { ps[i].idx = i; ps[i].joined = true; ps[i].ctl = who; ps[i].ch = i; ps[i].ai.skill = 0.85f; }
  Game g; g.init(c, ps); return g;
}

#include "minis/pump.inc"
#include "minis/waffle.inc"
#include "minis/colour.inc"
#include "minis/chicken.inc"
#include "minis/paint.inc"
#include "minis/toilet.inc"
#include "minis/gnome.inc"
#include "minis/slide.inc"
#include "minis/twists.inc"

// By hand: chaos_tests --lab K [games]. Robots play mini game K: how long it takes, who wins, what they score.
static int miniLab(int k, int games) {
  int won[MINI_RUNNERS] = {0}, ties = 0; float T = 0, tMin = 1e9f, tMax = 0, score[MINI_RUNNERS] = {0};
  for (int n = 0; n < games; n++) {
    Game g = miniGame(5000 + n, 1 + n % SHIFT_COUNT); miniStart(g, (MiniKind)k);
    while (g.mini.on() && g.mini.ph != MiniPh::Result) { g.step(tune::SIM_DT); g.events.clear(); }
    T += g.mini.T; tMin = std::min(tMin, g.mini.T); tMax = std::max(tMax, g.mini.T); ties += g.mini.tie; for (int i = 0; i < MINI_RUNNERS; i++) { won[i] += g.mini.r[i].place == 1; score[i] += g.mini.r[i].score; }
  }
  std::printf("%s: %d games, %.1f s of play (%.1f to %.1f), %d ties\n", miniDef((MiniKind)k).name, games, T / games, tMin, tMax, ties);
  for (int i = 0; i < MINI_RUNNERS; i++) std::printf("  %-7s first %3d times, mean score %.1f\n", i == 0 ? "crew 1" : i == 1 ? "crew 2" : i == 2 ? "GARY" : "GRANNY", won[i], score[i] / games);
  return 0;
}

// the mini games mode: six different games, points for every place, the last one double, then the cup; the next cup brings the others
static void testParty() {
  uint32_t used = 0;
  for (int cup = 0; cup < 4; cup++) {
    Game g = miniGame(70 + cup, 1 + cup); partyBegin(g, used); const uint32_t before = used; std::vector<int> played; int sum[MINI_RUNNERS] = {0}; MiniPh was = MiniPh::Off; int steps = 0;
    while (g.mini.ph != MiniPh::Cup && steps++ < 60 * 60 * 12) {
      g.step(tune::SIM_DT); g.events.clear(); CHECK(g.mini.on()); const MiniGame& m = g.mini;
      if (m.ph != was && m.ph == MiniPh::Intro) { played.push_back((int)m.k); CHECK(m.party.n == (int)played.size()); }
      if (m.ph != was && m.ph == MiniPh::Result) for (int i = 0; i < MINI_RUNNERS; i++) { static const int pts[4] = {5, 3, 2, 1}; CHECK(m.party.got[i] == pts[m.r[i].place - 1] * (m.party.n == PARTY_GAMES ? 2 : 1)); sum[i] += m.party.got[i]; CHECK(m.party.total[i] == sum[i]); }
      was = m.ph;
    }
    CHECK(g.mini.ph == MiniPh::Cup); CHECK((int)played.size() == PARTY_GAMES); CHECK(std::set<int>(played.begin(), played.end()).size() == played.size());
    if (cup == 1) { int seen = 0; for (int k = 0; k < MINI_COUNT; k++) seen += before >> k & 1; int fresh = 0; for (int k : played) fresh += !(before >> k & 1); CHECK(fresh == std::min(PARTY_GAMES, MINI_COUNT - seen)); }      // first those nobody has seen
    CHECK(g.mini.winner >= 0); for (int i = 0; i < MINI_RUNNERS; i++) { CHECK(sum[g.mini.winner] >= sum[i]); CHECK((g.mini.party.place[i] == 1) == (sum[i] == sum[g.mini.winner])); }
    CHECK(g.t == 0.f && g.score == 0);                                     // no shift goes on underneath
    for (int i = 0; i < 60 * 20; i++) { g.step(tune::SIM_DT); g.events.clear(); } CHECK(g.mini.ph == MiniPh::Cup && !g.mini.party.again && !g.mini.party.leave);      // waits for the crew
    used = g.mini.used;
  }
  { Game g = miniGame(4, 1); partyBegin(g, 0, 2); CHECK(g.mini.k == MiniKind::Rain && g.mini.party.n == 1); partySkip(g); CHECK(g.mini.k != MiniKind::Rain && g.mini.party.n == 1 && g.mini.ph == MiniPh::Intro);      // skipped: another one, nothing counted
    while (g.mini.ph != MiniPh::Result) { g.step(tune::SIM_DT); g.events.clear(); } partySkip(g); CHECK(g.mini.party.n == 1 && g.mini.ph == MiniPh::Result); }
  for (int leave = 0; leave < 2; leave++) {   // A: another cup, B: enough
    Game g = miniGame(3, 1); partyBegin(g, 0); while (g.mini.ph != MiniPh::Cup) { g.step(tune::SIM_DT); g.events.clear(); }
    for (Player& p : g.pl) p.ctl = Ctl::Human; PadFrame none, f; (leave ? f.b : f.a) = true; for (int i = 0; i < 100; i++) { g.setInput(0, none); g.setInput(1, none); g.step(tune::SIM_DT); }
    g.setInput(1, f); g.step(tune::SIM_DT); CHECK(g.mini.party.again == !leave && g.mini.party.leave == !!leave);
  }
}

static void testMinis() {
  testParty(); testMiniPump(); testMiniWaffle(); testMiniColour(); testMiniChicken(); testMiniPaint(); testMiniToilet(); testMiniGnome(); testMiniSlide(); testMiniTwists();
  // every game on every street: it ends, somebody wins, nobody leaves the picture, and the shift goes on where it stopped
  for (int k = 0; k < MINI_COUNT; k++) {
    int won[MINI_RUNNERS] = {0}, sfx = 0;
    for (int n = 0; n < 24; n++) {
      Game g = miniGame(900 + n, 1 + n % SHIFT_COUNT); for (int i = 0; i < 600; i++) { g.step(tune::SIM_DT); g.events.clear(); }
      const float t = g.t, s = g.tr.s, stab = g.tr.stab; const V3 p0 = g.pl[0].pos; const int score = g.score; size_t items = g.items.size();
      miniStart(g, (MiniKind)k); int steps = 0; bool result = false;
      while (g.mini.on() && steps < 60 * 90) {
        g.step(tune::SIM_DT); steps++; for (const Event& e : g.events) sfx += e.k == EvKind::Sfx; g.events.clear();
        for (const MiniRunner& r : g.mini.r) if (r.on) {
          CHECK(finite3(r.p) && finite3(r.v));
          if (g.mini.k == MiniKind::Race) { CHECK(std::fabs(r.p.x) <= MINI_LANE + 0.6f); CHECK(r.p.z < g.mini.len + 60.f); } else if (g.mini.k == MiniKind::Slide) { CHECK(std::fabs(r.p.x) <= 9.f && r.p.z < g.mini.len + 25.f); } else if (r.fall <= 0) CHECK(lenXZ(r.p) <= MINI_R + 0.6f);
        }
        if (g.mini.ph == MiniPh::Result && !result) { result = true; CHECK(g.mini.winner >= 0 && g.mini.r[g.mini.winner].place == 1); won[g.mini.winner]++; }
      }
      CHECK(!g.mini.on()); CHECK(result); if (sfx == 0) std::printf("no sound in %s\n", miniDef((MiniKind)k).name); CHECK(steps > 60 * 8);
      CHECK(g.t == t); CHECK(g.tr.s == s); CHECK(g.pl[0].pos.x == p0.x && g.pl[0].pos.z == p0.z); CHECK(g.items.size() == items);
      CHECK(g.tr.stab >= stab); CHECK(g.score >= score);                  // only something to win
      g.step(tune::SIM_DT); CHECK(g.t > t);
    }
    CHECK(sfx > 0); int winners = 0; for (int w : won) winners += w > 0; if (winners < 3) std::printf("too few winners in %s\n", miniDef((MiniKind)k).name); CHECK(winners >= 3);     // no kind of runner is hopeless
  }
  // the same dice, the same game
  { Game a = miniGame(7, 1), b = miniGame(7, 1); miniStart(a, MiniKind::Potato); miniStart(b, MiniKind::Potato); for (int i = 0; i < 1800; i++) { a.step(tune::SIM_DT); b.step(tune::SIM_DT); } for (int i = 0; i < MINI_RUNNERS; i++) CHECK(a.mini.r[i].p.x == b.mini.r[i].p.x && a.mini.r[i].score == b.mini.r[i].score); }
  // off unless asked for; when on: not at once, never while something dramatic happens, three a shift at most, and different ones
  { Game g = miniGame(11, 1); for (int i = 0; i < 60 * 150 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); CHECK(!g.mini.on()); } }
  int all = 0; for (int n = 0; n < 6; n++) {
    Game g = miniGame(40 + n, 1 + n, Ctl::Bot, true); bool was = false; uint32_t seen = 0; int count = 0;
    for (int i = 0; i < 60 * 900 && g.outcome == Outcome::Running; i++) { const bool ok = miniFits(g); g.step(tune::SIM_DT); g.events.clear(); if (g.mini.on() && !was) { (void)ok; CHECK(g.t >= 60.f); CHECK(!g.phoneDramatic()); CHECK(!(seen >> (int)g.mini.k & 1)); seen |= 1u << (int)g.mini.k; count++; } was = g.mini.on(); }
    CHECK(count <= 3); all += count; CHECK(!g.nanFound);
  }
  CHECK(all >= 6);
  // people: right is right. In the race the kart moves right on the road, in the arena to the right of the picture (seen along +z)
  { Game g = miniGame(5, 1, Ctl::Human); PadFrame none, right; right.sx = 1.f; miniStart(g, MiniKind::Race); auto run = [&](float secs, const PadFrame& f) { for (int i = 0; i < (int)(secs * 60); i++) { g.setInput(0, f); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear(); } };
    PadFrame a; a.a = true; run(1.f, none); CHECK(g.mini.ph == MiniPh::Intro); run(0.1f, a); CHECK(g.mini.r[0].ready && !g.mini.r[1].ready); run(12.f, none); CHECK(g.mini.ph != MiniPh::Intro);     // nobody waits for ever
    while (g.mini.ph != MiniPh::Play) run(0.05f, none);
    const float x = g.mini.r[0].p.x; run(0.8f, right); CHECK(g.mini.r[0].p.x > x + 0.5f || g.mini.r[0].p.x > MINI_LANE - 0.1f); CHECK(g.mini.r[0].p.z > 2.f);
    V3 w0 = miniWorld(g, g.mini.r[0], 1.f); const Route& R = g.world.route; CHECK(R.latOf(w0, R.project(w0)) > -MINI_LANE);
    miniStart(g, MiniKind::Rain); while (g.mini.ph != MiniPh::Play) run(0.05f, none); const float x2 = g.mini.r[0].p.x; run(0.4f, right); CHECK(g.mini.r[0].p.x < x2 - 0.5f); }
  // bumper: whoever goes over the edge floats back and stands on the castle again, however they steer and however small it has become
  { Game g = miniGame(5, 1, Ctl::Human); PadFrame none, out; out.sx = -1.f; miniStart(g, MiniKind::Bumper);      // the arena is seen along +z: stick left is +x
    auto step = [&](const PadFrame& f) { g.setInput(0, f); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear(); };
    while (g.mini.ph != MiniPh::Play) step(none);
    for (int j = 1; j < MINI_RUNNERS; j++) g.mini.r[j].on = false;       // nobody else to bump into
    for (float late : {0.f, 28.f}) {
      MiniRunner& r = g.mini.r[0]; g.mini.T = late; r.p = r.pp = v3(MINI_R + 1.f, 0, 0); step(none); CHECK(r.fall > 0);
      int n = 0; while (r.fall > 0 && n < 60 * 5) { step(out); n++; }
      CHECK(r.fall == 0); CHECK(r.p.y == 0.f); CHECK(lenXZ(r.p) <= g.mini.R);
      for (int i = 0; i < 30; i++) step(none); CHECK(r.fall == 0 && r.p.y == 0.f); } }
  // sausage: whoever just stands there is hit
  { Game g = miniGame(6, 2, Ctl::Human); PadFrame none; miniStart(g, MiniKind::Sausage); for (int i = 0; i < 60 * 40 && g.mini.ph != MiniPh::Result; i++) { g.setInput(0, none); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear(); } CHECK(g.mini.r[0].out && g.mini.r[1].out); }
}

static void testGadgets() {
  auto game = [](uint64_t seed) { Game g = miniGame(seed, 1); g.introT = 10.f; for (int i = 0; i < 30; i++) g.step(tune::SIM_DT); return g; };
  auto run = [](Game& g, float secs) { for (int i = 0; i < (int)(secs * 60); i++) { g.step(tune::SIM_DT); g.events.clear(); } };
  { Game g = game(3); const int h = g.st.honks; CHECK(gadgetUse(g, Gadget::Honk)); CHECK(g.st.honks == h + 1); CHECK(!gadgetUse(g, Gadget::Honk)); }          // not twice in a breath
  { Game g = game(4); g.tr.fire = 0.9f; CHECK(gadgetUse(g, Gadget::Rain)); run(g, 2.5f); CHECK(g.tr.fire < 0.3f); }
  { Game g = game(5); const size_t n = g.items.size(); int alive = 0; for (const Item& it : g.items) alive += it.alive; CHECK(gadgetUse(g, Gadget::Drop)); const int i = g.gadgets.item; CHECK(i >= 0); int now = 0; for (const Item& it : g.items) now += it.alive; CHECK(now == alive + 1); (void)n; run(g, 1.f); CHECK(g.gadgets.item == i && g.items[i].pos.y > 6.f); run(g, 6.f); CHECK(g.gadgets.item == -1); CHECK(!g.items[i].alive || g.items[i].pos.y < 3.f); }
  { Game g = game(6); g.gadgets.energy = 5.f; CHECK(gadgetUse(g, Gadget::Disco)); CHECK(g.polkaT > 5.f); run(g, 0.5f); CHECK(!gadgetUse(g, Gadget::Disco)); run(g, 10.f); CHECK(g.gadgets.discoT <= 0); }
  { Game g = game(7); g.gadgets.energy = 0.5f; CHECK(!gadgetUse(g, Gadget::Honk)); run(g, GADGET_FILL); CHECK(gadgetUse(g, Gadget::Honk)); miniStart(g, MiniKind::Rain); g.gadgets.energy = 5.f; CHECK(!gadgetUse(g, Gadget::Honk)); }
  // over the line: the page learns what its buttons are for, and they work
  Game g = game(8); PhoneDesk d; FakeCfg fc; fc.connected = true; d.startFake(fc); FakeLink* L = d.fake();
  auto last = [&](JsonV& m) { for (int i = (int)L->sent.size() - 1; i >= 0; i--) { JsonV v; CHECK(parseJson(L->sent[i], v)); if (v.str("t") == "play") { m = v; return true; } } return false; };
  auto tick = [&](float secs) { for (int i = 0; i < (int)(secs * 60); i++) { if (!d.hold) g.step(tune::SIM_DT); g.events.clear(); d.update(&g, 1 / 60.f); } };
  tick(1.f); JsonV m; CHECK(last(m)); CHECK(m.str("mode") == "street"); CHECK((int)m.num("energy") == 3); CHECK(!m.boolean("wait"));
  const int h = g.st.honks; L->pressGadget("honk"); tick(0.3f); CHECK(g.gadgets.uses[0] == 1); CHECK(g.st.honks > h); CHECK(last(m)); CHECK((int)m.num("energy") == 2);
  d.receive("{\"t\":\"gadget\",\"id\":\"explode\"}", &g); d.receive("{\"t\":\"gadget\"}", &g); CHECK(g.gadgets.used == 1);
  d.hold = true; tick(0.5f); L->pressGadget("honk"); tick(0.3f); CHECK(g.gadgets.used == 1); CHECK(last(m)); CHECK(m.boolean("wait")); d.hold = false; tick(0.5f);      // a paused game stays as it is
  // a mini game: the phone drives the third kart as long as somebody holds it
  miniStart(g, MiniKind::Race); tick(0.4f); CHECK(last(m)); CHECK(m.str("mode") == "mini" && m.str("phase") == "intro" && m.str("name") == "TRASH DASH"); CHECK(!g.mini.pad.on); CHECK(g.mini.phoneNear);
  d.receive("{\"t\":\"pad\",\"x\":9e30,\"y\":\"x\",\"a\":true}", &g); CHECK(g.mini.pad.x == 1.f && g.mini.pad.y == 0.f && g.mini.pad.a);
  while (g.mini.ph != MiniPh::Play) tick(0.05f); CHECK(!g.mini.pad.on);
  for (int i = 0; i < 70; i++) { L->pad(1.f, 0.f, false); tick(0.05f); } CHECK(g.mini.pad.on); CHECK(g.mini.r[2].p.x > 1.f); CHECK(g.mini.r[2].steer > 0.9f || g.mini.r[2].spin > 0); CHECK(std::string(miniName(g, 2)) == "THE PHONE");
  tick(2.5f); CHECK(!g.mini.pad.on); CHECK(std::string(miniName(g, 2)) == "GARY");
  for (int i = 0; i < 60 * 90 && g.mini.on(); i++) tick(1 / 60.f); CHECK(!g.mini.on()); tick(0.3f); CHECK(last(m)); CHECK(m.str("mode") == "street");
  const size_t quiet = L->sent.size(); tick(2.f); CHECK(L->sent.size() < quiet + 4);        // nothing new, nothing said
  d.leaveShift(g); CHECK(last(m)); CHECK(m.str("mode") == "off");
}
