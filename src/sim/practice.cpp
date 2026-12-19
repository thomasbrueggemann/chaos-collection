#include "sim/practice.hpp"

namespace cc {

static constexpr float S0 = 62.f, S1 = 108.f, HALF = 15.f;   // the fenced part of a straight street

Btn practiceBtn(PCmd c) {
  static const Btn b[PCMDS] = {Btn::COUNT, Btn::A, Btn::A, Btn::B, Btn::Z, Btn::R, Btn::CU, Btn::CD, Btn::A, Btn::B, Btn::R, Btn::L, Btn::CU};
  return b[(int)c];
}

void Practice::start(Game& g, GameCfg cfg, const std::array<Player, 2>& ps) {
  *this = Practice{};
  cfg.shift = 1; cfg.chaos = 0; cfg.difficulty = 0; cfg.practice = true;
  g = Game{}; g.init(cfg, ps);
  g.items.clear(); g.res.clear(); g.started = true; g.garyCd = 1e9f;        // nobody lives here, and the truck keeps its jokes for later
  World& w = g.world; w = World{};
  for (float s = 0; s <= 170.f; s += w.route.step) w.route.pts.push_back({V3{0, 0, s}, 0.f, s});
  w.route.length = 170.f; w.dumpS = 150.f; w.shift = 1; w.street = "PRACTICE YARD";
  auto prop = [&](PropKind k, float lat, float s, float yaw, float sc, Color c) { Prop pr; pr.kind = k; pr.pos = w.route.posAt(s, lat); pr.yaw = yaw; pr.scale = sc; pr.col = c; pr.sway = s + lat; w.props.push_back(pr); };
  for (float s = S0 + 1.f; s < S1; s += 2.1f) for (float lat : {-HALF, HALF}) prop(PropKind::Barrier, lat, s, PI_F * 0.5f, 1, WHITE);
  for (float l = -HALF + 1.f; l < HALF; l += 2.1f) for (float s : {S0, S1}) prop(PropKind::Barrier, l, s, 0, 1, WHITE);
  const V3 mid = w.route.posAt((S0 + S1) * 0.5f, 0); const float hz = (S1 - S0) * 0.5f;
  for (float x : {-HALF, HALF}) w.obstacles.push_back({mid + V3{x, 0, 0}, 0.4f, hz, 0, false, 0, -1});
  for (float z : {-hz, hz}) w.obstacles.push_back({mid + V3{0, 0, z}, HALF, 0.4f, 0, false, 0, -1});
  for (int k = 0; k < 16; k++) prop(PropKind::Tree, (k % 2 ? 1.f : -1.f) * (20.f + k % 3 * 4.f), 46.f + k * 5.2f, 0, 1.f + 0.1f * (k % 4), Color{90, 190, 70, 255});
  for (int k = 0; k < 4; k++) prop(PropKind::DumpHill, (k - 1.5f) * 17.f, 134.f + k % 2 * 8.f, 0, 1.1f + 0.2f * (k % 2), Color{150, 130, 110, 255});
  Truck& T = g.tr; T.s = 86.f; T.pos = w.route.posAt(T.s, 0); T.yaw = 0; T.stuckRef = T.pos;
  boss = w.route.posAt(92.f, -9.f);
  bool second = false;
  for (int i = 0; i < 2; i++) {
    Player& q = g.pl[i]; p[i].away = !q.joined || q.ctl != Ctl::Human;
    if (p[i].away) { q.joined = false; continue; }
    p[i].truck = second;                                                       // two players: one starts in the truck, then they swap
    q.pos = second ? w.route.posAt(86.f, 5.f) : w.route.posAt(72.f, 0.f); q.yaw = q.visYaw = q.camYaw = 0; second = true;
  }
}

void Practice::tick(Game& g, int i, PCmd c) {
  P& q = p[i]; if (q.has(c)) return;
  q.done |= 1u << (int)c; q.idle = 0;
  const V3 at = g.pl[i].seat == Seat::None ? g.pl[i].pos + v3(0, 2.6f, 0) : g.tr.pos + v3(0, 4.5f, 0);
  g.sfx(Sfx::Ding, at, 1.f + 0.07f * (float)__builtin_popcount(q.done)); g.fx(FxKind::Star, at, 6, v3(0, 2, 0));
}

void Practice::step(Game& g, float dt) {
  for (int i = 0; i < 2; i++) {
    const Player& q = g.pl[i]; if (p[i].away) continue;
    const bool cab = q.seat == Seat::Driver;
    if (cab ? g.pressed(q, Btn::CU) : q.st == PState::Walk && g.pressed(q, Btn::CU)) tick(g, i, cab ? PCmd::Horn : PCmd::Honk);
    if (cab && q.in.a) tick(g, i, PCmd::Gas);
    if (cab && q.in.b) tick(g, i, PCmd::Brake);
    if (cab && g.pressed(q, Btn::R)) tick(g, i, PCmd::Crush);
    if (cab && g.pressed(q, Btn::L)) tick(g, i, PCmd::Lift);
  }
  g.step(dt); t += dt;
  bool busy = false;
  for (int i = 0; i < 2; i++) {
    Player& q = g.pl[i]; P& r = p[i];
    q.nPrompts = 0; q.hintItem = -1;                                          // the guide shows the buttons here
    const P& o = p[1 - i];                                                    // the truck belongs to whoever is trying it out
    if (q.joined && q.seat != Seat::None && (r.away || !r.truck) && !o.away && o.truck) { g.tr.speed = 0; g.tr.vel = v3(); g.exitTruck(q); }
    if (r.away) continue;
    r.idle += dt;
    if (q.st == PState::Walk && std::hypot(q.in.sx, q.in.sy) > 0.5f) { r.move += dt; if (r.move > 0.6f) tick(g, i, PCmd::Move); }
    if (q.held >= 0) tick(g, i, PCmd::Grab);
    if (q.fed > r.fed) tick(g, i, PCmd::Feed);
    if (q.throwsN > r.throwsN) tick(g, i, PCmd::Throw);
    if (q.st == PState::Dive) tick(g, i, PCmd::Dive);
    if (q.sprayT > 0) tick(g, i, PCmd::Spray);
    if (q.seat == Seat::Driver) tick(g, i, PCmd::Enter);
    r.fed = q.fed; r.throwsN = q.throwsN;
    // the seat next to the driver is fine for waiting, but only the driver can try everything
    if (r.truck && q.seat != Seat::None && q.seat != Seat::Driver && g.tr.driver < 0) { g.exitTruck(q); q.vel = v3(); g.enterTruck(q, Seat::Driver); }
    if (r.step(r.truck)) {
      r.swap += dt;
      if (r.swap > 1.2f) {
        r.swap = 0; r.idle = 0;
        if (r.step(!r.truck)) r.away = true;
        else { r.truck = !r.truck; if (!r.truck && q.seat != Seat::None) { g.tr.speed = 0; g.tr.vel = v3(); g.exitTruck(q); } }
      }
    }
    busy |= !r.away;
  }
  Truck& T = g.tr; const V3 in{clampf(T.pos.x, -9.f, 9.f), T.pos.y, clampf(T.pos.z, S0 + 7.f, S1 - 7.f)};
  if (distXZ(in, T.pos) > 0.01f) { if (std::fabs(T.speed) > 3.f) { g.sfx(Sfx::Boing, T.pos); T.speed *= -0.5f; T.vel = T.vel * -0.5f; } T.pos = in; }   // the fence is made of rubber
  g.tr.stab = tune::STAB_MAX; g.tr.jamT = 0; g.tr.fill = std::min(g.tr.fill, 0.5f);
  // always something to carry: whatever the truck ate or somebody threw out of reach falls from the sky again
  int loose = 0, foam = 0;
  for (const Item& it : g.items) if (it.alive && it.pinned < 0) { (it.id == ItemId::Extinguisher ? foam : loose)++; }
  if (loose < 5) { static const ItemId ids[3] = {ItemId::BinBag, ItemId::Duck, ItemId::BinBag}; int k = g.spawnItem(ids[loose % 3], g.world.route.posAt(g.rng.range(75.f, 79.f), g.rng.range(-6.f, 6.f)) + v3(0, t < 0.2f ? 0.f : 9.f, 0)); g.items[k].owned = false; if (t >= 0.2f) g.items[k].st = IState::Fly; }
  if (foam < 2) { int k = g.spawnItem(ItemId::Extinguisher, g.world.route.posAt(74.f, foam ? 8.f : -8.f)); g.items[k].owned = false; }
  // the boss is asleep in his deckchair until somebody honks
  if (g.st.honks + g.pl[0].honks + g.pl[1].honks > honks || g.pl[0].tauntT > 0.95f || g.pl[1].tauntT > 0.95f) {
    honks = g.st.honks + g.pl[0].honks + g.pl[1].honks;
    if (awake <= 0) { g.pop("HUH?! WHAT?!", boss + v3(0, 3.2f, 0), Color{255, 230, 60, 255}, 1.2f); g.sfx(Sfx::Sproing, boss); g.sfx(Sfx::GrannyBlah, boss, 0.6f, 0.8f); }
    awake = 2.5f;
  }
  awake -= dt;
  if (awake <= 0 && g.rng.chance(dt * 1.2f)) g.fx(FxKind::Zzz, boss + v3(0, 2.2f, 0), 1);
  if (!busy || t > LIMIT) overT += dt;
  over = overT > 1.f;
}

Practice::Hint Practice::hint(const Game& g, int i) const {
  Hint h; const P& r = p[i]; const Player& q = g.pl[i];
  int c = r.truck ? PFOOT : 0; const int end = r.truck ? PCMDS : PFOOT;
  while (c < end && (r.done >> c & 1)) c++;
  if (c == end) return h;
  h.cmd = (PCmd)c; h.press = h.cmd != PCmd::Move; h.stick = h.cmd == PCmd::Move || h.cmd == PCmd::Dive; h.btn = practiceBtn(h.cmd);
  auto nearest = [&](bool foam) {                                             // first pick something up
    float bd = 1e9f;
    for (const Item& it : g.items) if (it.alive && it.st != IState::Held && it.pos.y < 2.f && (it.id == ItemId::Extinguisher) == foam && it.pinned < 0) { float d = distXZ(it.pos, q.pos); if (d < bd) { bd = d; h.at = it.pos; h.hasAt = true; } }
    h.btn = Btn::A; h.reach = 1.3f; };
  if (r.truck) {
    if (q.seat != Seat::None && q.seat != Seat::Driver) h.press = h.stick = false;   // next to the driver: in a moment
    else if (q.seat != Seat::Driver) { h.cmd = PCmd::Enter; h.btn = Btn::CD; h.at = distXZ(g.cabDoorPos(0), q.pos) < distXZ(g.cabDoorPos(1), q.pos) ? g.cabDoorPos(0) : g.cabDoorPos(1); h.hasAt = true; h.reach = 1.2f; }
  } else if (q.seat != Seat::None) { h.cmd = PCmd::Enter; h.btn = Btn::CD; h.stick = false; h.press = true; }
  else if (h.cmd == PCmd::Grab) nearest(false);
  else if (h.cmd == PCmd::Feed) { if (q.held < 0) nearest(false); else { h.at = g.hopperPos() - fwdFromYaw(g.tr.yaw) * 1.6f; h.hasAt = true; h.reach = 1.4f; } }
  else if (h.cmd == PCmd::Throw) { if (q.held < 0) nearest(false); }
  else if (h.cmd == PCmd::Spray) { if (q.held >= 0 && g.items[q.held].id != ItemId::Extinguisher) h.btn = Btn::A; else if (q.held < 0) nearest(true); }
  return h;
}

PadFrame Practice::bot(const Game& g, int i) const {
  PadFrame f; const Player& q = g.pl[i]; if (p[i].away || p[i].step(p[i].truck)) return f;
  const Hint h = hint(g, i); V3 d = fwdFromYaw(q.camYaw); bool go = h.stick;
  if (h.hasAt && distXZ(h.at, q.pos) > h.reach) { d = normXZ(h.at - q.pos); go = true; }
  else if (h.press) {
    const int n = (int)(t * 60.f + 0.5f); const bool on = h.btn == Btn::B && q.held >= 0 ? n % 50 < 30 : n % 12 < 6;
    switch (h.btn) { case Btn::A: f.a = on; break; case Btn::B: f.b = on; break; case Btn::Z: f.z = on; break; case Btn::L: f.l = on; break; case Btn::R: f.r = on; break; case Btn::CU: f.cu = on; break; case Btn::CD: f.cd = on; break; default: break; }
  }
  if (go) { const V3 a = fwdFromYaw(q.camYaw), b = rightOf(q.camYaw); f.sy = d.x * a.x + d.z * a.z; f.sx = d.x * b.x + d.z * b.z; }
  return f;
}

}  // namespace cc
