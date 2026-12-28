#include <set>
// Plain-assert unit tests: config round trip, pad binding capture, virtual SDL pads, sim determinism.
#include "app/config.hpp"
#include "input/input.hpp"
#include "input/pad.hpp"
#include "sim/game.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>

static int g_fail = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fail++; std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

using namespace cc;

static RawPad mkRaw(int axes, int buttons, int hats, float axisRest = 0.f) {
  RawPad r; r.axes.assign(axes, axisRest); r.buttons.assign(buttons, 0); r.hats.assign(hats, 0); return r;
}

static void testConfigRoundTrip() {
  Config c;
  c.master = 0.3f; c.music = 0.5f; c.sfx = 0.9f; c.difficulty = 2; c.kid[1] = true; c.splitVertical = true;
  c.lastChar[0] = 4; c.lastCol[1] = 7; c.style.body = 2; c.style.horn = 5; c.style.perk = 3; c.bestShift = 2;
  c.bestMedal[0] = 3; c.bestMedal[1] = 1; c.recount(); c.bestScore[1] = 1234; c.screenShake = false; c.phoneOn = false;
  PadProfile p; p.guid = "abcd"; p.name = "Retro-Bit Tribute64"; p.known = true;
  p.b[(int)Logical::A] = Binding{BindKind::Button, 3, 1, 0, 1};
  p.b[(int)Logical::StickUp] = Binding{BindKind::Axis, 1, -1, 0.07f, 0.82f};
  p.b[(int)Logical::CUp] = Binding{BindKind::Hat, 0, 1, 0, 1};
  c.pads["abcd"] = p;
  Config d; d.parse(c.serialize());
  CHECK(std::fabs(d.master - 0.3f) < 1e-4f && std::fabs(d.sfx - 0.9f) < 1e-4f);
  CHECK(d.difficulty == 2 && d.kid[1] && !d.kid[0] && d.splitVertical && !d.screenShake);
  CHECK(d.lastChar[0] == 4 && d.lastCol[1] == 7 && d.style.body == 2 && d.style.horn == 5 && d.style.perk == 3);
  CHECK(!d.phoneOn); { Config n; CHECK(n.phoneOn); n.parse("phone_lang 2\nphone_on 0\nmaster 0.4\n"); CHECK(!n.phoneOn && std::fabs(n.master - 0.4f) < 1e-4f); }   // an old file with a language still loads
  CHECK(d.bestShift == 2 && d.medals == 4 && d.bestScore[1] == 1234);
  CHECK(d.pads.count("abcd") == 1);
  const PadProfile& q = d.pads["abcd"];
  CHECK(q.b[(int)Logical::A] == p.b[(int)Logical::A]);
  CHECK(q.b[(int)Logical::StickUp].kind == BindKind::Axis && q.b[(int)Logical::StickUp].dir == -1);
  CHECK(std::fabs(q.b[(int)Logical::StickUp].rest - 0.07f) < 1e-3f && std::fabs(q.b[(int)Logical::StickUp].range - 0.82f) < 1e-3f);
  CHECK(q.b[(int)Logical::CUp].kind == BindKind::Hat);
  // garbage must not crash or leave out-of-range values
  Config e; e.parse("master 77\ndifficulty 9\nchar0 -4\nbogus line\npad  x |  y\nbind A button\n");
  CHECK(e.master <= 1.f && e.difficulty >= 0 && e.difficulty <= 2 && e.lastChar[0] >= 0);
}

static void testCapture() {
  // button
  { Capture c; RawPad rest = mkRaw(4, 12, 1); c.arm(rest); RawPad now = rest; now.buttons[7] = 1;
    CHECK(c.feed(now)); CHECK(c.result.kind == BindKind::Button && c.result.index == 7); CHECK(!c.released(now)); now.buttons[7] = 0; CHECK(c.released(now)); }
  // hat
  { Capture c; RawPad rest = mkRaw(2, 4, 1); c.arm(rest); RawPad now = rest; now.hats[0] = 4;
    CHECK(c.feed(now)); CHECK(c.result.kind == BindKind::Hat && c.result.dir == 4); }
  // axis resting away from zero (some pads rest at -1 on triggers or +0.3 on a worn stick)
  { Capture c; RawPad rest = mkRaw(4, 4, 0, 0.f); rest.axes[1] = -0.35f; c.arm(rest);
    RawPad now = rest; now.axes[1] = -0.5f; CHECK(!c.feed(now));            // within slop: not a press
    now.axes[1] = 0.55f; CHECK(c.feed(now));
    CHECK(c.result.kind == BindKind::Axis && c.result.index == 1 && c.result.dir == 1);
    CHECK(std::fabs(c.result.rest + 0.35f) < 1e-4f);
    now.axes[1] = 0.62f; c.trackPeak(now); CHECK(c.result.range > 0.9f && c.result.range < 1.0f);
    CHECK(!c.released(now)); now.axes[1] = -0.3f; CHECK(c.released(now)); }
  // a stick that never reaches 1.0 (N64 pads top out near 0.8) still maps to full deflection
  { PadProfile p; p.b[(int)Logical::StickRight] = Binding{BindKind::Axis, 0, 1, 0.f, 0.8f}; p.b[(int)Logical::StickLeft] = Binding{BindKind::Axis, 0, -1, 0.f, 0.8f};
    RawPad r = mkRaw(2, 4, 0); r.axes[0] = 0.8f; PadFrame f = evalProfile(p, r); CHECK(f.sx > 0.95f);
    r.axes[0] = 0.05f; f = evalProfile(p, r); CHECK(std::fabs(f.sx) < 1e-4f); }
  // binding strings round trip
  { Binding b{BindKind::Axis, 3, -1, 0.1f, 0.75f}, o; CHECK(bindingFromString(bindingToString(b), o)); CHECK(o == b); }
}

static void testVirtualPads() {
  Config cfg; Input in; in.useKeyboard = false;
  if (!in.init(&cfg)) { std::fprintf(stderr, "SKIP virtual pad tests (SDL joystick unavailable)\n"); return; }
  int a = in.attachVirtual(6, 12, 1), b = in.attachVirtual(6, 12, 1);
  CHECK(a >= 0 && b >= 0 && a != b);
  in.poll();
  Device* da = in.find(a); Device* db = in.find(b);
  CHECK(da && db);
  if (da && db) {
    CHECK(da->guid == db->guid);             // two identical pads...
    CHECK(da->key != db->key);               // ...still get separate profile keys
    // give each its own profile
    PadProfile p = defaultGuess(da->guid, da->name, da->naxes, da->nbuttons, da->nhats); p.known = true;
    in.saveProfile(*da, p);
    PadProfile q = p; q.b[(int)Logical::A] = Binding{BindKind::Button, 9, 1, 0, 1};
    in.saveProfile(*db, q);
    in.setVirtualButton(a, 0, true); in.setVirtualButton(b, 9, true);
    in.setVirtualAxis(a, 0, 1.0f);
    in.poll(); in.poll();
    CHECK(da->frame.a && !da->frame.b);
    CHECK(db->frame.a);
    CHECK(da->frame.sx > 0.9f && std::fabs(db->frame.sx) < 0.01f);
    in.detachVirtual(a); in.poll();
    CHECK(!in.find(a) || !in.find(a)->connected);
    CHECK(in.find(b) && in.find(b)->connected);
  }
  in.detachVirtual(b);
  in.shutdown();
}

// An unknown pad's provisional guess must never be saved as if the wizard had run (it used to be written out,
// and read back as confirmed, so the wizard never started again).
static void testUnknownPadStaysUnknown() {
  Config cfg; Input in; in.useKeyboard = false;
  if (!in.init(&cfg)) { std::fprintf(stderr, "SKIP unknown pad tests (SDL joystick unavailable)\n"); return; }
  int a = in.attachVirtual(6, 12, 1);
  in.poll();
  Device* da = in.find(a);
  CHECK(da && da->needsSetup);
  std::string saved = cfg.serialize();           // e.g. the player changed a setting before setting up the pad
  CHECK(saved.find("\npad ") == std::string::npos);
  Config cfg2; cfg2.parse(saved);
  in.detachVirtual(a); in.poll(); in.shutdown();
  Input in2; in2.useKeyboard = false;
  if (!in2.init(&cfg2)) return;
  int b = in2.attachVirtual(6, 12, 1);
  in2.poll();
  Device* db = in2.find(b);
  CHECK(db && db->needsSetup);                    // next launch: the wizard still runs
  if (db) {                                       // ...and once it is done, it stays done across a reload
    PadProfile p = defaultGuess(db->guid, db->name, db->naxes, db->nbuttons, db->nhats);
    in2.saveProfile(*db, p);
    CHECK(!db->needsSetup);
    Config cfg3; cfg3.parse(cfg2.serialize());
    CHECK(cfg3.pads.size() == 1 && cfg3.pads.begin()->second.known);
  }
  in2.detachVirtual(b); in2.poll(); in2.shutdown();
}

// Two identical unknown pads: setting up one must make both usable (re-running the wizard by hand stays possible).
static void testIdenticalPadsShareSetup() {
  for (int first = 0; first < 2; first++) {
    Config cfg; Input in; in.useKeyboard = false;
    if (!in.init(&cfg)) return;
    int a = in.attachVirtual(6, 12, 1), b = in.attachVirtual(6, 12, 1);
    in.poll();
    Device* da = in.find(a); Device* db = in.find(b);
    CHECK(da && db && da->needsSetup && db->needsSetup);
    if (da && db) {
      Device* one = first == 0 ? da : db; Device* two = first == 0 ? db : da;
      PadProfile p = defaultGuess(one->guid, one->name, one->naxes, one->nbuttons, one->nhats);
      p.b[(int)Logical::A] = Binding{BindKind::Button, 7, 1, 0, 1};
      in.saveProfile(*one, p);
      CHECK(!one->needsSetup);
      CHECK(!two->needsSetup);                    // inherits instead of a second wizard
      in.setVirtualButton(two->id, 7, true); in.poll(); in.poll();
      CHECK(two->frame.a);                        // and actually uses the wizard's bindings
      Config re; re.parse(cfg.serialize());       // survives a restart with both pads plugged in
      CHECK(!re.pads.empty());
      for (auto& [k, pp] : re.pads) CHECK(pp.known);
      // a manual re-run on the second pad is still allowed and only changes that pad
      PadProfile q = p; q.b[(int)Logical::A] = Binding{BindKind::Button, 8, 1, 0, 1};
      in.saveProfile(*two, q);
      in.setVirtualButton(two->id, 7, false); in.setVirtualButton(two->id, 8, true); in.poll(); in.poll();
      CHECK(two->frame.a);
    }
    in.detachVirtual(a); in.detachVirtual(b); in.poll(); in.shutdown();
  }
}

static std::string runSig(uint64_t seed, int shift) {
  GameCfg gc; gc.seed = seed; gc.shift = shift;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Bot; ps[i].ch = i * 2; ps[i].col = i; }
  Game g; g.init(gc, ps);
  for (int i = 0; i < 60 * 90; i++) { g.step(tune::SIM_DT); g.events.clear(); }
  char b[160]; std::snprintf(b, sizeof b, "%d|%.3f|%.3f|%.3f|%d|%d", g.score, g.tr.pos.x, g.tr.pos.z, g.tr.stab, g.st.itemsFed, (int)g.items.size());
  CHECK(!g.nanFound);
  return b;
}

static void testSim() {
  { std::string a = runSig(7, 1), b = runSig(7, 1); if (a != b) std::fprintf(stderr, "%s vs %s\n", a.c_str(), b.c_str()); CHECK(a == b); }       // deterministic
  CHECK(runSig(7, 2) == runSig(7, 2));
  CHECK(runSig(7, 1) != runSig(8, 1));       // seeds differ
  // item table is complete (a missing row once crashed feeding a kayak)
  for (int i = 0; i < (int)ItemId::COUNT; i++) { const ItemDef& d = itemDef(i); CHECK(d.name && d.feedLine); }
  // worlds are generated for every shift and have houses and a dump
  for (int s = 1; s <= 3; s++) { World w; w.generate(3, s); CHECK(!w.lots.empty()); CHECK(w.dumpS > 100.f); CHECK(!w.stops.empty()); }
  // every sfx and joke line exists
  Rng r(1); for (int l = 0; l < (int)Line::COUNT; l++) CHECK(garyLine((Line)l, r) != nullptr);
}


// ---------------------------------------------------------------- neighbour rage
static void stepN(Game& g, float seconds) { for (int i = 0; i < (int)(seconds * 60); i++) { g.step(tune::SIM_DT); g.events.clear(); } }

static Game rageGame(uint64_t seed = 5, int shift = 1) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.chaos = 0.f; gc.steal = 0.f;
  std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Idle; ps[i].ch = i; ps[i].col = i; }
  Game g; g.init(gc, ps);
  return g;
}

// a served lot whose resident is a plain Bathrobe-type is not needed: any resident will do
static int stagedLot(Game& g) { for (int i = 0; i < (int)g.world.lots.size(); i++) if (g.world.lots[i].stop >= 0) return i; return 0; }

// put a precious item of lot `li` into player 0's hands, far from the other players
static int stealGnome(Game& g, int li) {
  Lot& L = g.world.lots[li];
  V3 yard = g.world.route.posAt(L.s, L.side * 11.f);
  int k = g.spawnItem(ItemId::Gnome, yard, v3(), li);
  Item& it = g.items[k]; it.homePos = yard; it.homeSet = true; it.life = 5.f; it.st = IState::Planted;
  g.pl[0].pos = yard + v3(0, 0, 0.5f);
  g.res[li].kind = ResKind::Bathrobe;       // gain 1.0, so the numbers below are the same for every street
  stepN(g, 0.2f);
  it.st = IState::Held; it.h1 = 0; g.pl[0].held = k;
  return k;
}

static void testRage() {
  // 1. trash and bins never anger anybody, even when carried away
  { Game g = rageGame(); int li = stagedLot(g);
    int bin = -1; for (int i = 0; i < (int)g.items.size(); i++) if (g.items[i].alive && g.items[i].lot == li && (itemDef(g.items[i].id).flags & F_BIN)) bin = i;
    CHECK(bin >= 0);
    if (bin >= 0) { g.items[bin].st = IState::Held; g.items[bin].h1 = 0; g.pl[0].held = bin; g.pl[0].pos = g.items[bin].pos; }
    for (int i = 0; i < 600; i++) { if (bin >= 0) { g.pl[0].pos = g.pl[0].pos + v3(0.04f, 0, 0.0f); g.items[bin].pos = g.pl[0].pos; } g.step(tune::SIM_DT); g.events.clear(); }
    for (const Resident& r : g.res) CHECK(r.rage < 0.01f);
    CHECK(g.st.thefts == 0);
  }
  // 2. grabbing raises rage a little, leaving the yard with it raises it a lot; rage never exceeds 3.2
  { Game g = rageGame(); int li = stagedLot(g); int k = stealGnome(g, li);
    stepN(g, 0.3f);
    float r1 = g.res[li].rage; CHECK(r1 >= 0.9f && r1 < 2.0f); CHECK(g.st.thefts == 1);
    g.pl[0].pos = g.pl[0].pos + v3(0, 0, 0); g.items[k].pos = g.res[li].home + v3(0, 0, 9.f);   // carried out of the yard
    float prev = r1;
    for (int i = 0; i < 360; i++) { g.items[k].pos = g.res[li].home + v3(0, 0, 9.f); g.pl[0].pos = g.items[k].pos; g.step(tune::SIM_DT); g.events.clear(); CHECK(g.res[li].rage <= 3.21f); prev = g.res[li].rage; }
    CHECK(prev > 1.9f);
  }
  // 3. rage cools when the thing comes home (and the owner never stays angry for ever)
  { Game g = rageGame(); int li = stagedLot(g); int k = stealGnome(g, li);
    stepN(g, 3.f);
    CHECK(g.res[li].rage > 0.9f);
    Item& it = g.items[k]; it.st = IState::Rest; it.h1 = -1; it.pos = it.homePos; g.pl[0].held = -1; it.vel = v3();
    stepN(g, 25.f);
    CHECK(g.res[li].rage < 0.05f);
    CHECK(!rageBusy(g.res[li].st));
  }
  // 4. feeding a gnome to the truck: big jump to a rampage, only one chaser slot used, then it all ends again
  { Game g = rageGame(); int li = stagedLot(g); int k = stealGnome(g, li);
    for (int i = 0; i < 60 * 4; i++) { g.items[k].pos = g.res[li].home + v3(0, 0, 9.f); g.pl[0].pos = g.items[k].pos; g.step(tune::SIM_DT); g.events.clear(); }   // four seconds out of the yard
    g.pl[0].held = -1; g.items[k].st = IState::Fly; g.items[k].vel = v3(); g.items[k].pos = g.pl[0].pos;
    stepN(g, 0.1f);
    g.feedItem(k, 0);
    stepN(g, 0.2f);
    CHECK(g.res[li].rage >= 2.9f);
    CHECK(g.res[li].st == ResState::Chase || g.res[li].st == ResState::Angry);
    float busyMax = 0; int maxChasers = 0;
    for (int i = 0; i < 60 * 80; i++) {
      g.step(tune::SIM_DT); g.events.clear();
      int n = 0; for (const Resident& r : g.res) if (r.st == ResState::Chase || r.st == ResState::Tug || r.st == ResState::Tickle || r.st == ResState::Ride) n++;
      maxChasers = std::max(maxChasers, n);
    }
    busyMax = g.maxRageBusy;
    CHECK(maxChasers <= 3); CHECK(busyMax < 60.f);
    CHECK(g.res[li].st == ResState::Idle || g.res[li].st == ResState::Grumble || g.res[li].st == ResState::Angry || g.res[li].st == ResState::Startled);
  }
  // 5. giving it back: hearts, a hug, a bonus, rage drops and the gnome flies home
  { Game g = rageGame(); int li = stagedLot(g); int k = stealGnome(g, li);
    stepN(g, 2.f);
    g.pl[0].pos = g.res[li].pos + v3(1.f, 0, 1.f);
    int before = g.score;
    CHECK(g.giveBack(g.pl[0], li));
    CHECK(g.res[li].st == ResState::Hug); CHECK(g.res[li].rage <= 0.5f);
    CHECK(g.pl[0].held == -1); CHECK(g.score == before + 10); CHECK(g.st.returns == 1);
    stepN(g, 4.f);
    CHECK(g.items[k].alive && dist2XZ(g.items[k].pos, g.items[k].homePos) < 4.f);     // home again
    CHECK(g.res[li].rage < 0.2f);
    CHECK(g.st.thefts == 1);     // flying home is not a second theft
  }
  // 6. tug of war: left alone the neighbour wins the item back, a masher wins it
  for (int mash = 0; mash < 2; mash++) {
    Game g = rageGame(); int li = stagedLot(g); int k = stealGnome(g, li);
    Resident& r = g.res[li];
    r.rage = 3.2f; r.thief = 0; r.st = ResState::Chase; r.chaseT = 15.f; r.pos = g.pl[0].pos + v3(1.2f, 0, 0); r.chkPos = r.pos;
    g.items[k].pTaken = true;
    bool sawTug = false; float run = 0, longest = 0;
    for (int i = 0; i < 60 * 12; i++) {
      PadFrame f; if (mash && g.pl[0].st == PState::Tug) f.a = ((i / 4) % 2) == 0;
      g.setInput(0, f); g.pl[0].ctl = Ctl::Human;
      g.step(tune::SIM_DT); g.events.clear();
      if (g.res[li].st == ResState::Tug) sawTug = true;
      run = g.pl[0].st == PState::Tug ? run + tune::SIM_DT : 0.f; longest = std::max(longest, run);
    }
    CHECK(sawTug); CHECK(g.st.tugs >= 1);
    if (mash) CHECK(g.st.tugsWon >= 1 && g.items[k].alive); else CHECK(g.st.tugsWon == 0 && g.st.returns >= 1);
    CHECK(longest < 9.5f);      // a tug always ends (the neighbour may come back for another one)
  }
  // 7. the neighbour tickles the item back out of the hopper (from the ground, never inside): points are taken away again
  { Game g = rageGame(); int li = stagedLot(g); int k = stealGnome(g, li);
    g.res[li].kind = ResKind::Grandma;        // ticklers: Grandma, Gladys and Gary
    g.pl[0].held = -1; g.items[k].st = IState::Fly; g.pl[0].pos = g.hopperPos() + fwdFromYaw(g.tr.yaw) * -5.f; g.items[k].pos = g.pl[0].pos;
    g.res[li].pos = g.hopperPos() + fwdFromYaw(g.tr.yaw) * -6.f; g.res[li].chkPos = g.res[li].pos;
    g.feedItem(k, 0);
    { Resident& q = g.res[li]; q.rage = 3.2f; q.thief = 0; q.st = ResState::Chase; q.chaseT = 15.f; q.cd2 = 0; }   // already on the warpath
    int tickled = 0; bool outside = true, was = false, paidBack = false;
    for (int i = 0; i < 60 * 25; i++) {
      const int before = g.score;
      g.step(tune::SIM_DT); g.events.clear();
      const Resident& r = g.res[li];
      if (was && r.st == ResState::Hug) paidBack = g.score < before;      // the sneeze takes the points away
      was = r.st == ResState::Tickle;
      if (r.st != ResState::Tickle) continue;
      tickled++;
      if (tickled == 30) {      // the crew finish their house in the middle of it: no cheering, no starting over
        g.world.lots[r.lot].binsLeft = 1; g.world.lots[r.lot].served = false;
        for (int b = 0; b < (int)g.items.size(); b++) if (g.items[b].alive && g.items[b].lot == r.lot && (itemDef(g.items[b].id).flags & F_BIN)) { g.feedItem(b, 0); break; }
        CHECK(g.world.lots[r.lot].served); CHECK(g.res[li].st == ResState::Tickle);
      }
      const V3 rel = r.pos - g.tr.pos, f = fwdFromYaw(g.tr.yaw);
      if (r.pos.y > 0.05f || rel.x * f.x + rel.z * f.z > tune::HOPPER_LOCAL_Z - 0.8f) outside = false;
    }
    CHECK(g.st.hopperRaids == 1); CHECK(tickled > 60 && tickled < 200); CHECK(outside);
    CHECK(g.st.returns >= 1); CHECK(paidBack);
  }
  // 8. bots that steal everything: invariants hold, chasers are always released, truck damage by neighbours is capped
  for (int seed = 21; seed < 27; seed++) for (int shift = 1; shift <= SHIFT_COUNT; shift++) {
    GameCfg gc; gc.seed = seed; gc.shift = shift; gc.steal = 1.f;
    std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Bot; ps[i].ch = i * 2; ps[i].col = i; }
    Game g; g.init(gc, ps);
    int maxChasers = 0;
    for (int i = 0; i < 60 * 240 && g.outcome == Outcome::Running; i++) {
      g.step(tune::SIM_DT); g.events.clear();
      int n = 0; for (const Resident& r : g.res) if (r.st == ResState::Chase || r.st == ResState::Tug || r.st == ResState::Tickle || r.st == ResState::Ride) n++;
      maxChasers = std::max(maxChasers, n);
      for (const Resident& r : g.res) if (!(std::isfinite(r.pos.x) && std::isfinite(r.pos.z) && std::isfinite(r.rage)) || r.rage > 3.25f || r.rage < 0.f) { CHECK(false); }
    }
    CHECK(maxChasers <= 3);
    CHECK(g.maxRageBusy < 90.f);
    CHECK(g.dmgBy["neighbour"] <= 15.f);
    CHECK(!g.nanFound); CHECK(!g.outOfWorld);
    for (const Player& p : g.pl) CHECK(p.st != PState::Tug || p.stT < 9.5f);
  }
  // 9. kid mode makes chasers slower than grown-ups can outrun anyway (the rampage speed is below the walking speed)
  for (int k = 0; k < (int)ResKind::COUNT; k++) CHECK(rageStyle((ResKind)k).speed < tune::WALK_SPEED * 0.9f);
  // 11. no real violence: the slap button never hurts a neighbour or an animal, and all neighbour ammunition is soft
  { Game g = rageGame(); int li = stagedLot(g);
    Resident& r = g.res[li]; r.pos = g.pl[0].pos + v3(0, 0, 1.2f); r.st = ResState::Idle; r.rage = 0;
    Actor a; a.alive = true; a.k = ActorKind::Goose; a.pos = g.pl[0].pos + v3(0, 0, 1.0f); a.hp = 2.f; a.life = 30.f; g.actors.push_back(a);
    for (int i = 0; i < 20; i++) { PadFrame f; f.r = (i % 4) == 0; g.setInput(0, f); g.pl[0].ctl = Ctl::Human; g.pl[0].held = -1; g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(g.res[li].fallen <= 0.f); CHECK(g.actors[0].hp >= 2.f);
    for (int k = 0; k < (int)ResKind::COUNT; k++) { ProjKind pk = rageStyle((ResKind)k).proj; CHECK(pk != ProjKind::None); }
  }
  // 10. rage is deterministic
  { auto sig = [](float steal) { GameCfg gc; gc.seed = 9; gc.shift = 2; gc.steal = steal; std::array<Player, 2> ps; for (int i = 0; i < 2; i++) { ps[i].joined = true; ps[i].ctl = Ctl::Bot; ps[i].ch = i; ps[i].col = i; }
      Game g; g.init(gc, ps); stepN(g, 120.f); return std::to_string(g.st.thefts) + "/" + std::to_string(g.st.rampages) + "/" + std::to_string(g.score); };
    CHECK(sig(0.6f) == sig(0.6f)); }
}

#include "phone_tests.inc"
#include "practice_tests.inc"
#include "keys_tests.inc"
#include "setpiece_tests.inc"
#include "uproot_tests.inc"
#include "secrets_tests.inc"
#include "houses_tests.inc"
#include "wonders_tests.inc"
#include "feet_tests.inc"
#include "goals_tests.inc"
#include "zerog_tests.inc"
#include "clear_tests.inc"
#include "place_beach_tests.inc"
#include "place_snow_tests.inc"
#include "place_city_tests.inc"
#include "place_farm_tests.inc"
#include "minigame_tests.inc"

#include "sound_tests.inc"

int main(int argc, char** argv) {
  if (argc > 3 && std::string(argv[1]) == "--phone-server") return phoneServerRun(argv[2], argv[3]);   // by hand, see README
  if (argc > 1 && std::string(argv[1]) == "--clear") { testClear(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the clear tests only
  if (argc > 1 && std::string(argv[1]) == "--beach") { testBeach(); testSwim(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the beach tests only
  if (argc > 2 && std::string(argv[1]) == "--lab") return miniLab(std::atoi(argv[2]), argc > 3 ? std::atoi(argv[3]) : 200);
  if (argc > 1 && std::string(argv[1]) == "--minis") { testMinis(); testGadgets(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the mini games and the phone's gadgets
  if (argc > 1 && std::string(argv[1]) == "--snow") { testPlaceSnow(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the Frostbite Village tests only
  if (argc > 1 && std::string(argv[1]) == "--city") { testCity(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the city tests only
  if (argc > 1 && std::string(argv[1]) == "--farm") { testFarm(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the farm tests only
  if (argc > 1 && std::string(argv[1]) == "--zerog") { testZeroG(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the zero gravity tests only
  if (argc > 1 && std::string(argv[1]) == "--lift") { testLiftScenery(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the scenery lifting tests only
  if (argc > 1 && std::string(argv[1]) == "--houses") { testHouses(); std::printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail ? 1 : 0; }   // quick run of the house tests only
  // "--part K N": only every N-th test starting at the K-th (0..N-1), so that ctest can run the parts side by side; no arguments: all of them
  using Fn = void (*)();
  static const Fn all[] = {testConfigRoundTrip, testSound, testCapture, testVirtualPads, testUnknownPadStaysUnknown, testIdenticalPadsShareSetup, testSim, testRage, testPhone, testPractice, testKeys, testSetPieces, testUproot, testLiftScenery, testSecrets, testHouses, testWonders, testSteadyFeet, testGoals, testZeroG, testClear, testBeach, testSwim, testPlaceSnow, testCity, testFarm, testMinis, testGadgets};
  int part = 0, parts = 1; if (argc > 3 && std::string(argv[1]) == "--part") { part = std::atoi(argv[2]); parts = std::max(1, std::atoi(argv[3])); }
  int n = 0; for (Fn f : all) if (n++ % parts == part) f();
  std::printf("%d checks, %d failed\n", g_checks, g_fail);
  return g_fail ? 1 : 0;
}
