// "Lift anything". Hold the grab button at a tree or a lamp post with empty hands: strain, wobble, POP, waddle off with it and feed
// it to the truck. Nobody is hurt and nothing here runs (or draws random numbers from the shift's streams) until somebody pulls.
#include "sim/game.hpp"

namespace cc {

static const Color kYel{255, 230, 60, 255}, kOrg{255, 190, 80, 255}, kGrn{150, 240, 110, 255};
constexpr float kArmTime = 0.22f;      // a short press never starts pulling
constexpr float kFeedReach = 6.5f;     // generous: anywhere near the back of the truck
constexpr float kFlyTime = 0.85f;

const UpDef& upDef(UpKind k) {
  static const UpDef d[] = {
    //  name     need  carry  pts fill  grip  reach stand gulp
    {"TREE",    1.9f, 0.66f, 60, 0.30f, 1.35f, 1.9f, 0.55f, 1.25f},
    {"PINE",    1.9f, 0.66f, 60, 0.30f, 0.95f, 1.9f, 0.55f, 1.25f},
    {"LAMP",    1.6f, 0.74f, 45, 0.22f, 2.35f, 1.9f, 0.50f, 1.25f},
    {"SIGN",    0.9f, 0.90f, 20, 0.08f, 0.45f, 1.7f, 0.45f, 1.00f},
    {"BUSH",    1.2f, 0.80f, 30, 0.15f, 0.10f, 1.7f, 0.40f, 1.10f},
    {"CAR",     3.0f, 0.50f, 120, 0.45f, 0.30f, 1.7f, 0.55f, 1.60f},
    {"SHED",    3.0f, 0.50f, 110, 0.45f, 0.00f, 1.7f, 0.55f, 1.60f},
    {"HOUSE",   7.0f, 0.62f, 250, 0.50f, 0.00f, 1.9f, 0.60f, 2.60f},
    {"STUFF",   0.7f, 0.95f, 10, 0.05f, 0.00f, 1.5f, 0.40f, 0.90f},
    {"BIG",     2.4f, 0.55f, 90, 0.35f, 0.00f, 1.8f, 0.55f, 1.60f},
    {"TOWER",   4.5f, 0.55f, 180, 0.50f, 0.00f, 2.0f, 0.60f, 2.20f},
  };
  return d[std::clamp((int)k, 0, (int)UpKind::COUNT - 1)];
}

// people do not go into the truck: beach scenery with somebody on it stays put (render/places/beach.cpp draws them)
static bool peopled(const Prop& p) { return p.kind == PropKind::Lifeguard || p.kind == PropKind::Kiosk || (p.kind == PropKind::Parasol && p.variant == 1); }

bool upSpot(const World& w, int idx, UpSpot& o) {
  if (idx >= UP_LOT) {
    o.mul = 1; o.carry = 0; o.rooted = true;
    if (!UP_HOUSES) return false;
    const int li = idx - UP_LOT; if (li >= (int)w.lots.size()) return false;
    const Lot& l = w.lots[li]; o.k = UpKind::House; o.pos = V3{l.center.x, 0, l.center.z}; o.yaw = l.yaw; o.box = true; o.hx = l.hw; o.hz = l.hd; o.r = 0; o.scale = 1.f; o.col = l.wall; o.gone = l.gone;
    return true;
  }
  o.mul = 1; o.carry = 0; o.rooted = true;
  if (idx < 0 || idx >= (int)w.props.size()) return false;
  const Prop& p = w.props[idx];
  if (peopled(p)) return false;
  switch (p.kind) {
    case PropKind::Tree: o.k = UpKind::Tree; break; case PropKind::Pine: o.k = UpKind::Pine; break; case PropKind::Lamp: o.k = UpKind::Lamp; break;
    case PropKind::Sign: o.k = UpKind::Sign; break; case PropKind::Bush: o.k = UpKind::Bush; break; case PropKind::Car: o.k = UpKind::Car; break; case PropKind::Shed: o.k = UpKind::Shed; break;
    default: {   // all the other scenery: {kind, pulling time, size on the shoulders, leaves a hole}
      auto as = [&](UpKind k, float mul, float carry, bool rooted) { o.k = k; o.mul = mul; o.carry = carry; o.rooted = rooted; };
      switch (p.kind) {
        case PropKind::Palm: o.k = UpKind::Tree; break;
        case PropKind::SnowPine: o.k = UpKind::Pine; o.carry = 0.78f / std::max(1.f, p.scale * 0.8f); break;
        case PropKind::Neon: case PropKind::FarmPole: o.k = UpKind::Lamp; break;
        case PropKind::TramPole: if (p.variant == 0) o.k = UpKind::Lamp; else as(UpKind::Big, 1.f, 0.7f, false); break;
        case PropKind::Flowers: as(UpKind::Bush, 0.35f, 0.9f, true); break;
        case PropKind::Corn: as(UpKind::Big, 0.6f, 0.45f, true); break;
        case PropKind::Rock: as(UpKind::Stuff, 1.3f, 1.f, true); break;
        case PropKind::Hydrant: as(UpKind::Stuff, 1.8f, 1.f, true); break;
        case PropKind::Mailpost: case PropKind::Rail: as(UpKind::Stuff, 1.f, 0.8f, true); break;
        case PropKind::Cone: as(UpKind::Stuff, 0.4f, 1.f, false); break;
        case PropKind::Barrier: case PropKind::Crate: as(UpKind::Stuff, 0.7f, 0.95f, false); break;
        case PropKind::Parasol: case PropKind::SkiRack: as(UpKind::Stuff, 0.8f, 0.85f, false); break;
        case PropKind::PumpkinPatch: as(UpKind::Stuff, 1.3f, 0.6f, true); break;
        case PropKind::Snowman: if (p.variant >= 10) o.k = UpKind::Bush; else as(UpKind::Stuff, 1.2f, 0.85f, false); break;      // 10 up: snowed-in holly
        case PropKind::BeachDeco: if (p.variant % 16 == 11) as(UpKind::Big, 0.6f, 0.45f, false); else as(UpKind::Stuff, 0.6f, 0.9f, false); break;   // 11: the volleyball net
        case PropKind::CityBit: if (p.variant == 4) as(UpKind::Big, 1.3f, 0.5f, true); else as(UpKind::Stuff, p.variant == 5 ? 1.8f : 1.f, 0.85f, false); break;   // 4: the fountain, 5: a vending machine
        case PropKind::HayStack: as(UpKind::Big, 0.8f, 0.6f, false); break;
        case PropKind::Boat: as(UpKind::Big, 0.9f, 0.75f, false); break;
        case PropKind::Tractor: as(UpKind::Big, 1.2f, 0.7f, false); break;
        case PropKind::Stall: case PropKind::FarmStand: case PropKind::Awning: as(UpKind::Big, 1.f, 0.7f, false); break;
        case PropKind::Silo: as(UpKind::Tower, 1.f, 0.42f, true); break;
        case PropKind::Windmill: as(UpKind::Tower, 1.2f, 0.34f, true); break;
        default: return false;      // flat things (puddles, leaves), the dump and its gate, the pier (people are on it), flags high over the road
      }
    }
  }
  o.pos = p.pos; o.yaw = p.yaw; o.box = p.boxed; o.hx = p.hx; o.hz = p.hz; o.r = p.r; o.scale = p.scale; o.col = p.col; o.gone = p.gone;
  return true;
}

// the point on its edge that is nearest to `p`
static V3 edgeOf(const UpSpot& q, V3 p) {
  if (!q.box) return q.pos + normXZ(p - q.pos) * q.r;
  V3 l = toLocal(p, q.pos, q.yaw); l.y = 0; l.x = clampf(l.x, -q.hx, q.hx); l.z = clampf(l.z, -q.hz, q.hz); return toWorld(l, q.pos, q.yaw);
}

// the standing thing a player could pull right now or -1; near ones need no aiming at all
static int aimAt(const Game& g, const Player& p) {
  if (g.cfg.practice) return -1;
  const V3 f = fwdFromYaw(p.yaw);
  int best = -1; float bs = 1e9f; UpSpot q;
  auto look = [&](int i, V3 at, float far) {
    if (std::fabs(at.x - p.pos.x) > far || std::fabs(at.z - p.pos.z) > far || !upSpot(g.world, i, q) || q.gone == 2) return;
    const V3 e = edgeOf(q, p.pos); const float d = distXZ(e, p.pos);
    if (d > upDef(q.k).reach * (p.kid ? 1.5f : 1.f)) return;
    const V3 to = normXZ((q.box && d > 0.05f ? e : q.pos) - p.pos); const float face = to.x * f.x + to.z * f.z;
    if (d > 1.1f && face < (p.kid ? -0.2f : 0.25f)) return;
    const float s = d - face + (q.k == UpKind::House ? 0.8f : (q.k == UpKind::Stuff ? 0.25f : 0.f));      // the tree beside the house comes first, and before the flower pot at its foot
    if (s < bs) { bs = s; best = i; }
  };
  for (int i = 0; i < (int)g.world.props.size(); i++) look(i, g.world.props[i].pos, 7.f);
  for (int i = 0; i < (int)g.world.lots.size(); i++) look(UP_LOT + i, g.world.lots[i].center, 13.f);
  return best;
}

static int lieAt(const Game& g, const Player& p) {      // a pulled-out thing on the ground that could be picked up again
  int best = -1; float bd = p.kid ? 4.f : 3.2f;
  for (int i = 0; i < (int)g.up.things.size(); i++) {
    const UpThing& u = g.up.things[i]; if (u.st != UpSt::Rest) continue;
    // it lies along `lie`: the distance to the middle of the trunk counts as well as to the foot
    const V3 mid = u.pos + fwdFromYaw(u.lie) * 2.f;
    const float d = std::min(distXZ(u.pos, p.pos), distXZ(mid, p.pos));
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

static void setGone(Game& g, int idx, unsigned char state) {
  if (idx >= UP_LOT) { g.world.lots[idx - UP_LOT].gone = state; for (Obstacle& o : g.world.obstacles) if (!o.circle && o.lot == idx - UP_LOT) o.off = state == 2; return; }
  Prop& p = g.world.props[idx]; p.gone = state;
  for (Obstacle& o : g.world.obstacles) if (o.lot < 0 && o.c.x == p.pos.x && o.c.z == p.pos.z) o.off = state == 2;
}

static void voice(Game& g, const Player& p, float pitch, float vol = 0.8f) {
  const CharDef& cd = charDef(p.ch); g.sfx((Sfx)((int)Sfx::Voice1 + cd.voice), p.pos, cd.pitch * pitch, vol);
}

static Color colOf(const Game& g, const UpThing& u) { UpSpot q; upSpot(g.world, u.idx, q); return q.col; }

// the nearest neighbour who is awake and calm looks up and says something (nobody gets angry over a tree)
static void neighbour(Game& g, V3 at, const char* const* lines, int n, bool force = false) {
  if (g.up.talk > 0 && !force) return;
  int best = -1; float bd = 24.f;
  for (int i = 0; i < (int)g.res.size(); i++) {
    const Resident& r = g.res[i];
    if (rageBusy(r.st) || r.rage >= 1.f || r.st == ResState::Sleep || r.st == ResState::Home || r.st == ResState::Attack || r.st == ResState::Flee) continue;
    const float d = distXZ(r.pos, at); if (d < bd) { bd = d; best = i; }
  }
  if (best < 0) return;
  Resident& r = g.res[best]; r.st = ResState::Startled; r.t = 2.2f; r.yaw = yawFromDir(at.x - r.pos.x, at.z - r.pos.z);
  g.say(200 + best, lines[g.up.rng.i(n)], 3.f); g.sfx(Sfx::GrannyBlah, r.pos, 1.2f + g.up.rng.f() * 0.4f, 0.6f);
  g.up.talk = 7.f;
}

bool Game::carryingHouse(const Player& p) const { const int i = up.thing[p.idx]; return i >= 0 && up.things[i].st == UpSt::Carry && up.things[i].k == UpKind::House; }
bool Game::carryingBig(const Player& p) const { const int i = up.thing[p.idx]; return i >= 0 && up.things[i].st == UpSt::Carry; }
bool Game::pullingBig(const Player& p) const { const int i = up.thing[p.idx]; return i >= 0 && up.things[i].st == UpSt::Strain; }
bool Game::upBusy() const { return up.thing[0] >= 0 || up.thing[1] >= 0 || up.gape > 0.05f; }
float Game::uprootSpeed(const Player& p) const {
  const int i = up.thing[p.idx]; if (i < 0) return 1.f;
  const UpThing& u = up.things[i]; if (u.st == UpSt::Strain || u.h2 == p.idx) return 0.f;        // the second one is pulled along
  const float s = upDef(u.k).carry * lerpf(0.9f, 1.15f, charDef(p.ch).strength) * (u.h2 >= 0 ? 1.55f : 1.f);
  return std::min(p.kid ? s * 1.15f : s, 1.f);
}

// parked cars, garden sheds and street signs: put where there is nothing else yet (own random numbers, after everything is placed)
void Game::uprootPlace() {
  Rng R(cfg.seed * 7919u + (uint64_t)cfg.shift * 101u + 17u); const Route& W = world.route;
  auto free = [&](V3 p, float r, float items_) {
    if (world.pointInObstacle(p, r)) return false;
    for (const Item& it : items) if (it.alive && distXZ(it.pos, p) < items_) return false;
    for (const Resident& q : res) if (distXZ(q.home, p) < r + 1.5f || distXZ(q.pos, p) < r + 1.5f) return false;
    for (const Stop& s : world.stops) if (distXZ(s.pos, p) < 5.5f + r) return false;
    return true;
  };
  auto put = [&](PropKind k, V3 p, float yaw, Color c, float hx, float hz, float r, int var) {
    Prop q; q.kind = k; q.pos = p; q.yaw = yaw; q.col = c; q.variant = var; q.sway = R.f() * TAU_F; q.boxed = hx > 0; q.hx = hx; q.hz = hz; q.r = r; world.props.push_back(q);
    Obstacle o{p, hx, hz, yaw, hx <= 0, r, -1}; world.obstacles.push_back(o);
  };
  static const Color cars[] = {{230, 70, 60, 255}, {70, 140, 225, 255}, {250, 200, 60, 255}, {120, 200, 130, 255}, {245, 245, 240, 255}, {240, 140, 190, 255}, {150, 110, 210, 255}};
  static const Color sheds[] = {{176, 120, 74, 255}, {120, 160, 120, 255}, {196, 98, 76, 255}, {110, 150, 190, 255}};
  for (const Lot& L : world.lots) {
    const float ry = W.yawAt(L.s);
    if (R.chance(0.42f)) for (int k = 0; k < 8; k++) {        // on the drive, nose to the street or backed in
      const V3 p = W.posAt(L.s + R.range(-8.f, 8.f), L.side * R.range(10.4f, 11.8f));
      if (!free(p, 2.35f, 2.9f)) continue;
      put(PropKind::Car, p, L.yaw + (R.chance(0.5f) ? PI_F : 0.f) + R.range(-0.12f, 0.12f), cars[R.i(7)], 0.95f, 2.15f, 0, R.i(3)); break;
    }
    if (R.chance(0.35f)) for (int k = 0; k < 8; k++) {        // between two houses
      const V3 p = W.posAt(L.s + 9.2f + R.range(-1.6f, 1.6f), L.side * R.range(12.5f, 15.5f));
      if (!free(p, 1.75f, 2.2f)) continue;
      put(PropKind::Shed, p, L.yaw + R.range(-0.15f, 0.15f), sheds[R.i(4)], 1.3f, 1.1f, 0, R.i(3)); break;
    }
    if (R.chance(0.25f)) for (int k = 0; k < 5; k++) {
      const V3 p = W.posAt(L.s + R.range(-9.f, 9.f), L.side * 5.5f);
      if (!free(p, 1.2f, 1.5f)) continue;
      put(PropKind::Sign, p, ry + PI_F, Color{60, 120, 220, 255}, 0, 0, 0.15f, 1 + R.i(4)); break;
    }
  }
}

static void letGo(Game& g, int ti) {
  UpThing& u = g.up.things[ti];
  for (int& k : g.up.thing) if (k == ti) k = -1;
  u.h = u.h2 = -1;
}

// keep a resting thing on the street side of the world: near the road, outside houses, before the dump
static V3 tidySpot(const Game& g, V3 at) {
  const Route& R = g.world.route; float s = R.project(at), lat = R.latOf(at, s);
  s = std::clamp(s, 5.f, g.world.dumpS - 4.f); lat = std::clamp(lat, -12.f, 12.f);
  V3 p = R.posAt(s, lat); g.world.resolveCircle(p, 0.8f); p.y = 0; return p;
}

// where a house is put down: off the road, away from the standing houses and the other lifted ones, nearest to `at`
static V3 houseSpot(const Game& g, V3 at) {
  const Route& R = g.world.route; const float s0 = R.project(at), l0 = R.latOf(at, s0); const float side = l0 < 0 ? -1.f : 1.f;
  V3 best = at; float bs = 1e9f;
  for (int ring = 0; ring < 2; ring++) for (float ds = -30; ds <= 30; ds += 5.f) for (float lat : {21.f, 26.f, 31.f}) {
    const float s = s0 + ds; if (s < 8.f || s > g.world.dumpS - 12.f) continue;
    const V3 p = R.posAt(s, side * (ring ? lat + 0.f : lat)); if (ring) { const V3 q = R.posAt(s, -side * lat); if (distXZ(q, at) > distXZ(p, at)) continue; }
    bool bad = false;
    for (const Lot& l : g.world.lots) if (l.gone != 2 && distXZ(l.center, p) < 11.5f) bad = true;
    for (const UpThing& u : g.up.things) if (u.k == UpKind::House && (u.st == UpSt::Rest || u.st == UpSt::Fly) && distXZ(u.pos, p) < 7.f) bad = true;
    for (const Prop& q : g.world.props) if (!q.gone && q.r > 0.5f && distXZ(q.pos, p) < 3.f) bad = true;
    if (bad) continue;
    const float sc = distXZ(p, at) + (ring ? 12.f : 0.f); if (sc < bs) { bs = sc; best = p; }
  }
  best.y = 0; return best;
}

static void launch(Game& g, int ti, V3 to, bool feed, int by) {
  UpThing& u = g.up.things[ti]; letGo(g, ti);
  u.st = UpSt::Fly; u.t = 0; u.feed = feed; u.from = u.pos + v3(0, 1.9f, 0); u.pos = u.from; u.to = to; u.by = by; u.step = 0; u.hops = 0;
  u.T = feed ? std::max(kFlyTime, distXZ(u.from, to) / 13.f) : 0.8f;
}

// the player lets go without throwing: it topples over beside them
void Game::uprootDrop(Player& p) {
  const int ti = up.thing[p.idx]; if (ti < 0) return;
  UpThing& u = up.things[ti];
  if (u.st == UpSt::Strain) { if (u.h == p.idx) { u.h = u.h2; u.h2 = -1; } else u.h2 = -1; up.thing[p.idx] = -1; return; }
  if (u.st != UpSt::Carry) { up.thing[p.idx] = -1; return; }
  if (u.h2 >= 0) { if (u.h == p.idx) u.h = u.h2; u.h2 = -1; up.thing[p.idx] = -1; return; }     // the other one keeps it up
  u.lie = p.yaw - PI_F * 0.5f;                                   // the crown is on the right-hand side already
  const V3 at = u.k == UpKind::House ? houseSpot(*this, p.pos + fwdFromYaw(p.yaw) * 4.f) : tidySpot(*this, p.pos + fwdFromYaw(p.yaw) * 1.3f);
  launch(*this, ti, at, false, p.idx); u.T = u.k == UpKind::House ? std::max(0.7f, distXZ(p.pos, at) / 9.f) : 0.55f;
  if (u.k == UpKind::Tree || u.k == UpKind::Pine) pop("TIMBER!", p.pos + v3(0, 3.4f, 0), kYel, 1.2f);
}

void Game::uprootFeed(Player& p) {
  const int ti = up.thing[p.idx]; if (!carryingBig(p)) return;
  if (up.things[ti].k == UpKind::House && up.digest > 0) {         // the truck is still stuffed: it hiccups and the house is put down for later
    tr.squash = 0.3f; tr.mouth = 0.3f; sfx(Sfx::Hiccup, tr.pos, 0.8f, 1.f); pop("TUMMY FULL OF HOUSE!", hopperMouth() + v3(0, 3.f, 0), kOrg, 1.2f);
    uprootDrop(p); return;
  }
  launch(*this, ti, hopperMouth(), true, p.idx);
  p.swing = 1.f; p.squash = -0.45f; voice(*this, p, 1.4f); sfx(Sfx::Whoosh, p.pos, 0.6f, 1.f);
}

static void startPull(Game& g, Player& p, int prop) {
  UpSpot q; if (!upSpot(g.world, prop, q)) return;
  int ti = -1;
  for (int i = 0; i < (int)g.up.things.size(); i++) if (g.up.things[i].idx == prop && g.up.things[i].st == UpSt::Strain) ti = i;
  if (ti < 0) {
    UpThing u; u.k = q.k;
    u.mul = q.mul; u.carry = q.carry; u.idx = prop; u.pos = u.root = q.pos; u.yaw = u.yaw0 = q.yaw;
    for (int i = 0; i < (int)g.up.things.size() && ti < 0; i++) if (g.up.things[i].st == UpSt::Done) ti = i;   // reuse a slot
    if (ti < 0) { ti = (int)g.up.things.size(); g.up.things.push_back(u); } else g.up.things[ti] = u;
    setGone(g, prop, 1);
  }
  UpThing& u = g.up.things[ti];
  if (u.h < 0) u.h = p.idx;
  else if (u.h != p.idx) { if (u.h2 >= 0 && u.h2 != p.idx) return; u.h2 = p.idx; g.pop("TEAM LIFT!", p.pos + v3(0, 3.2f, 0), kOrg, 1.1f); }
  g.up.thing[p.idx] = ti; p.charging = false;
  g.sfx(Sfx::Grab, p.pos, 0.7f, 0.9f); g.sfx(Sfx::TugCreak, p.pos, 0.8f, 0.7f);
}

// Called in PState::Walk before the normal buttons. True = the buttons were used here.
bool Game::uprootInput(Player& p, const PadFrame& in, float dt) {
  const int i = p.idx; up.aim[i] = -1;
  if (cfg.practice || outcome != Outcome::Running) return false;
  const bool pa = in.a && !p.prev.a;
  if (up.thing[i] >= 0) {
    UpThing& u = up.things[up.thing[i]]; const UpDef& d = upDef(u.k);
    if (u.st == UpSt::Strain) {
      if (in.z && !p.prev.z) { uprootDrop(p); return false; }
      const float strong = lerpf(0.85f, 1.3f, charDef(p.ch).strength) * (p.kid ? 1.6f : 1.f);
      if (in.a) u.prog += dt * strong / (d.need * u.mul);
      if (pa) u.prog += 0.095f * strong / (d.need * u.mul);                            // hammering the button is just as good as holding it
      if (in.a) u.t = 0;                                           // t: time since anybody pulled
      // both hands on it: stand right at the trunk and look at it
      UpSpot q; upSpot(world, u.idx, q); const V3 e = edgeOf(q, p.pos); V3 away = normXZ(p.pos - e); if (lenXZ(away) < 0.5f) away = normXZ(p.pos - q.pos);
      const V3 at = e + away * d.standOff;
      p.pos.x = lerpf(p.pos.x, at.x, dampT(10.f, dt)); p.pos.z = lerpf(p.pos.z, at.z, dampT(10.f, dt)); p.vel = v3();
      p.yaw = lerpAngle(p.yaw, yawFromDir(-away.x, -away.z), dampT(14.f, dt)); p.idleT = 0;
      return true;
    }
    if (u.st == UpSt::Carry) {
      const bool near = distXZ(p.pos, hopperPos()) < (u.k == UpKind::House ? kFeedReach + 3.f : kFeedReach);       // a house is gulped from further away
      if (u.h2 == i) {                                             // under the same thing, on the other side: goes where the first one goes
        const Player& q = pl[u.h]; const V3 at = q.pos + rightOf(q.visYaw) * -1.15f - fwdFromYaw(q.visYaw) * 0.25f; const V3 was = p.pos;
        p.pos.x = lerpf(p.pos.x, at.x, dampT(12.f, dt)); p.pos.z = lerpf(p.pos.z, at.z, dampT(12.f, dt)); p.vel = v3(); p.yaw = lerpAngle(p.yaw, q.visYaw, dampT(10.f, dt)); p.visYaw = p.yaw;
        const float sp = distXZ(was, p.pos) / dt; p.speedVis = lerpf(p.speedVis, sp, dampT(10.f, dt)); p.walkPh += sp * dt * 1.5f; p.idleT = 0;
        if (pa && near) uprootFeed(p); else if ((pa && u.t > 0.35f) || (in.z && !p.prev.z)) uprootDrop(p);
        return true;
      }
      if (u.t < 0.35f) return true;                                // still swinging it up: the same press must not drop it
      if (pa && near) uprootFeed(p);
      else if (pa) uprootDrop(p);
      else if (in.b && !p.prev.b) {                                // a throw: anywhere towards the truck is good enough
        const V3 to = hopperMouth() - p.pos; const float a = std::fabs(angDiff(p.yaw, yawFromDir(to.x, to.z)));
        if (lenXZ(to) < (p.kid ? 30.f : 24.f) && (a < (p.kid ? 2.2f : 1.6f) || near)) { uprootFeed(p); pop("YEEEET!", p.pos + v3(0, 3.6f, 0), kOrg, 1.3f); }
        else { const int ti = up.thing[i]; u.lie = p.yaw; launch(*this, ti, u.k == UpKind::House ? houseSpot(*this, p.pos + fwdFromYaw(p.yaw) * 8.f) : tidySpot(*this, p.pos + fwdFromYaw(p.yaw) * 8.f), false, i); if (u.k == UpKind::House) u.T = 1.1f; p.swing = 1.f; sfx(Sfx::Whoosh, p.pos, 0.6f, 1.f); voice(*this, p, 1.2f); }
      } else if (in.z && !p.prev.z) { uprootDrop(p); return false; }
      return true;
    }
    up.thing[i] = -1;
  }
  if (p.held >= 0) { up.arm[i] = 0; return false; }
  const bool useful = distXZ(p.pos, hopperPos()) < 3.5f && !tr.hv.empty();
  const bool item = useful || resolveGrabTarget(p, (p.kid ? tune::GRAB_REACH_KID : tune::GRAB_REACH) * charDef(p.ch).grabMul) >= 0;
  const int lying = item ? -1 : lieAt(*this, p); int aim = item || lying >= 0 ? -1 : aimAt(*this, p);
  if (aim >= 0 && aim < UP_LOT) {                                  // a found secret next to a bench or some flowers keeps its button
    UpSpot q; upSpot(world, aim, q); if ((q.k == UpKind::Stuff || q.k == UpKind::Big || q.mul < 0.5f) && secretsPrompt(*this, p) >= 0) aim = -1;
  }
  int bell = -1;
  if (!item && lying < 0 && aim < 0) for (int k = 0; k < (int)up.tents.size(); k++) if (up.tents[k].bell < 0 && distXZ(p.pos, familyDoor(up.tents[k])) < 2.6f) bell = k;
  up.aim[i] = lying >= 0 ? -2 - lying : (bell >= 0 ? -500000 - bell : aim);
  if (bell >= 0 && pa && p.grabCd <= 0) {                       // ding dong: somebody comes to the door that stands all alone
    UpTent& t = up.tents[bell]; t.bell = 0; sfx(Sfx::Ding, familyDoor(t), 1.4f, 1.f); p.squash = 0.3f; pop("DING DONG!", familyDoor(t) + v3(0, 3.f, 0), kYel, 1.1f); return true;
  }
  if (pa) up.arm[i] = (lying >= 0 || aim >= 0) ? 0.001f : 0.f;     // bags and bins always come first
  if (!in.a) { up.arm[i] = 0; return false; }
  if (pa && !item) for (int ti = 0; ti < (int)up.things.size(); ti++) {      // give the other one a hand with something really big
    UpThing& u = up.things[ti]; if (u.st != UpSt::Carry || !upBig(u.k) || u.h2 >= 0 || u.h < 0 || u.h == i || distXZ(pl[u.h].pos, p.pos) > 4.f) continue;
    u.h2 = i; up.thing[i] = ti; up.arm[i] = 0; pop("TEAM LIFT!", p.pos + v3(0, 3.2f, 0), kOrg, 1.1f); sfx(Sfx::Grab, p.pos, 0.7f, 1.f); return true;
  }
  if (up.arm[i] <= 0 || p.grabCd > 0) return false;
  if (lying < 0 && aim < 0) { up.arm[i] = 0; return false; }
  up.arm[i] += dt;
  if (up.arm[i] < kArmTime) return false;
  up.arm[i] = 0;
  if (lying >= 0) {
    UpThing& u = up.things[lying]; u.st = UpSt::Carry; u.t = 0; u.h = i; u.h2 = -1; u.from = u.pos; up.thing[i] = lying; p.squash = 0.4f;
    sfx(Sfx::Grab, p.pos, 0.7f, 1.f); voice(*this, p, 0.8f);
    return true;
  }
  startPull(*this, p, aim);
  return true;
}

V3 familyDoor(const UpTent& t) { return toWorld(v3(0, 0, t.hd + 0.9f), t.pos, t.yaw); }

// a whole house comes off its foundations: the family stays behind in the floor plan and goes on with its evening
static void houseOut(Game& g, UpThing& u) {
  const int li = u.idx - UP_LOT; const Lot& L = g.world.lots[li]; Rng& R = g.up.rng; const V3 ctr{L.center.x, 0, L.center.z};
  for (int i = 0; i < 5; i++) g.fx(FxKind::Dust, toWorld(v3(R.range(-L.hw, L.hw), 0.3f, R.range(-L.hd, L.hd)), ctr, L.yaw), 12, v3(0, 4, 0), Color{190, 180, 165, 255}, 1.6f);
  g.sfx(Sfx::Crash, ctr, 0.5f, 1.2f); g.sfx(Sfx::Pop, ctr, 0.4f, 1.3f); g.doShake(0.8f); g.lookAt = ctr; g.gary(Line::Greet, 99.f);
  g.say(100, "THAT IS NOT ON MY LIST. I LIKE IT.", 3.6f, true);
  UpTent t; t.lot = li; t.pos = ctr; t.yaw = L.yaw; t.hw = L.hw; t.hd = L.hd;
  // houses along a street differ: neighbours walk through the common scenes in turn, and now and then a surprise guest family
  const uint32_t h = (uint32_t)(g.cfg.seed * 2654435761u + (uint64_t)g.cfg.shift * 40503u) >> 7;
  t.scene = (int)((h + (uint32_t)li * 3u) % 5u); if (t.scene >= 5) t.scene = 0;
  static const int common[5] = {0, 1, 2, 3, 4};
  t.scene = common[t.scene];
  if (R.chance(0.14f)) t.scene = 5; else if (R.chance(0.2f)) t.scene = 6;
  for (const UpTent& o : g.up.tents) if (o.scene == t.scene && t.scene < 5 && (int)g.up.tents.size() < 5) t.scene = (t.scene + 1) % 5;      // not twice the same in a row
  g.up.tents.push_back(t);
  for (int i = 0; i < (int)g.res.size(); i++) {                 // the neighbour who lives here is just as surprised as everybody
    Resident& r = g.res[i]; if (r.lot != li || rageBusy(r.st) || r.st == ResState::Sleep) continue;
    r.st = ResState::Startled; r.t = 2.5f; r.yaw = yawFromDir(ctr.x - r.pos.x, ctr.z - r.pos.z);
  }
  g.up.talk = 12.f;
}

// all the other scenery: what the neighbours say when it walks off
static void sceneryOut(Game& g, UpThing& u) {
  const Prop& p = g.world.props[u.idx]; voice(g, g.pl[u.h], u.k == UpKind::Stuff ? 1.2f : 1.4f, u.k == UpKind::Stuff ? 0.5f : 0.8f);
  switch (p.kind) {
    case PropKind::Hydrant: {
      g.fx(FxKind::Water, u.root + v3(0, 0.6f, 0), 30, v3(0, 11, 0), Color{140, 200, 255, 255}, 1.4f); g.sfx(Sfx::Splash, u.root, 0.8f, 1.f);
      static const char* l[] = {"Free shower!", "Did it just rain UP?"}; neighbour(g, u.root, l, 2); break; }
    case PropKind::Snowman: { static const char* l[] = {"He had a NAME!", "Bring him back before spring!", "That was my best carrot!"}; neighbour(g, u.root, l, 3); break; }
    case PropKind::Rock: { static const char* l[] = {"My pet rock! He was asleep!", "Careful, he bites!"}; neighbour(g, u.root, l, 2); break; }
    case PropKind::Boat: { static const char* l[] = {"The sea is the OTHER way!", "Ahoy! That is not how you sail!"}; neighbour(g, u.root, l, 2); break; }
    case PropKind::Stall: case PropKind::FarmStand: case PropKind::Awning: { static const char* l[] = {"Take-away, I see!", "I was still choosing!", "Is that the delivery service?"}; neighbour(g, u.root, l, 3); break; }
    case PropKind::Tractor: { g.sfx(Sfx::HornClassic, u.root, 0.7f, 0.9f); static const char* l[] = {"I was just about to plough!", "Mind the clutch!"}; neighbour(g, u.root, l, 2); break; }
    case PropKind::Windmill: case PropKind::Silo: { g.say(100, "THAT IS NOT A SNACK. THAT IS A LANDMARK.", 3.6f, true); g.garyCd = 5.f; g.doShake(0.7f); static const char* l[] = {"You need a permit for that!", "Well, that improves the view!"}; neighbour(g, u.root, l, 2, true); break; }
    case PropKind::CityBit: { static const char* l[] = {"I was about to sit there!", "Moving day already?", "The city will want that back!"}; neighbour(g, u.root, l, 3); break; }
    default: { static const char* l[] = {"Oh! Spring cleaning?", "Was that not nailed down?", "You missed a spot!", "Take two, they are small!"}; neighbour(g, u.root, l, 4); }
  }
  if (u.k != UpKind::Stuff) g.sfx(Sfx::Clang, u.root, 0.6f, 0.8f);
}

static void popOut(Game& g, int ti) {
  UpThing& u = g.up.things[ti]; Player& p = g.pl[u.h]; Rng& R = g.up.rng;
  setGone(g, u.idx, 2); g.up.pulled++;
  if (u.h2 >= 0) { g.pl[u.h2].squash = -0.4f; if (!upBig(u.k)) { g.up.thing[u.h2] = -1; u.h2 = -1; } }       // two can stay under the really big ones
  u.st = UpSt::Carry; u.t = 0; u.step = 0; u.from = u.root; u.wobV = R.sign() * 5.f; p.squash = -0.6f;
  g.sfx(Sfx::Pop, u.root, 0.55f, 1.2f); g.sfx(Sfx::Sproing, u.root, 0.8f, 0.9f); g.doShake(u.k == UpKind::Stuff || u.mul < 0.5f ? 0.1f : 0.35f);
  const bool light = u.k == UpKind::Stuff || u.mul < 0.5f;
  g.pop("POP!", u.root + v3(0, light ? 3.2f : 4.6f, 0), kYel, light ? 1.2f : 1.9f);
  g.fx(FxKind::Dust, u.root + v3(0, 0.3f, 0), light ? 8 : 18, v3(0, 5, 0), Color{140, 96, 60, 255}, 1.2f);
  if (u.k == UpKind::House) houseOut(g, u);
  else if (u.k == UpKind::Stuff || u.k == UpKind::Big || u.k == UpKind::Tower) sceneryOut(g, u);
  else if (u.k == UpKind::Car) {
    g.sfx(Sfx::Beeper, u.root, 1.4f, 1.f); g.up.alarm = 0.5f; voice(g, p, 1.4f);
    static const char* l[] = {"Did anyone see my car?", "I still have 12 minutes on the meter!", "It was ONLY in second gear!"}; neighbour(g, u.root, l, 3);
  } else if (u.k == UpKind::Shed) {
    g.sfx(Sfx::Clang, u.root, 0.7f, 0.9f); voice(g, p, 1.4f);
    static const char* l[] = {"My secret gnome club!", "The rake was in there!", "So THAT is how you clean a shed."}; neighbour(g, u.root, l, 3);
  } else if (u.k == UpKind::Sign) {
    g.sfx(Sfx::Clang, u.root, 1.3f, 0.8f); static const char* l[] = {"Now nobody knows where to stop!", "I never liked that sign."}; neighbour(g, u.root, l, 2);
  } else if (u.k == UpKind::Lamp) {
    g.fx(FxKind::Spark, u.root + v3(0, 0.6f, 0), 16, v3(0, 6, 0)); g.sfx(Sfx::Zap, u.root, 1.1f, 0.8f);
    static const char* l[] = {"Who turned off the street?", "That lamp was ON, you know!", "Now how do I read my newspaper?", "I was using that light!"}; neighbour(g, u.root, l, 4);
  } else {
    g.fx(FxKind::Leaf, u.root + v3(0, 3.8f * (u.k == UpKind::Bush ? 0.3f : 1.f), 0), 16, v3(0, 2, 0), colOf(g, u)); voice(g, p, 1.5f);
    static const char* l[] = {"My cat lives in there!", "That was my SHADE!", "Hey! I just watered that!", "Trees do NOT work like that!", "Grandpa planted that. Sort of."}; neighbour(g, u.root, l, 5);
  }
  g.beat(9);
}

static void gulped(Game& g, UpThing& u) {                          // swallowed: points, tummy, the same bookkeeping as feedItem()
  const UpDef& d = upDef(u.k); Truck& T = g.tr; const V3 m = g.hopperMouth();
  g.sinceFeed = std::min(g.sinceFeed, tune::HUNGER_GRACE * 0.7f);      // quiets the hunger, but wood and tin do not heal: that takes real rubbish
  g.comboT = 5.f; g.combo++;
  int bonus = 0; if (g.combo >= 3) { bonus = g.combo; g.pop("COMBO x" + std::to_string(g.combo), m + v3(0, 3.f, 0), Color{255, 140, 255, 255}, 1.1f); }
  g.score += d.pts + bonus; g.style += bonus + d.pts / 4; g.st.itemsFed++;
  if (u.by >= 0 && u.by < 2) { g.pl[u.by].fed++; if (g.pl[u.by].ctl == Ctl::Buddy) g.st.npcFed++; else g.st.playerFed++; }
  g.up.eaten[(int)u.k]++; g.up.lump = (int)u.k; g.up.lumpT = 0;
  T.chew = 1.f; T.mouth = 1.f; T.squash = std::min(1.f, T.squash + 0.5f); T.tummy = 1.f; T.bulge = 1.f; T.eyeSpin = 1.2f;
  if (upBig(u.k)) { const float cap = tune::HOPPER_CAPACITY * (T.perk == (int)Perk::MegaHopper ? 1.4f : 1.f); T.fill = std::max(T.fill, std::min(T.fill + d.fill, cap * 0.97f)); }   // full to the brim, but it never hurts
  else T.fill += d.fill;
  g.sfx(Sfx::Gulp, T.pos, 0.6f, 1.3f); g.sfx(Sfx::CrusherCrunch, T.pos, 0.7f, 0.7f);
  g.pop("GULP!", m + v3(0, 2.f, 0), kYel, 1.8f); g.fx(FxKind::Coin, m + v3(0, 1, 0), 6); g.doShake(0.3f); g.beat(9);
  if (u.k == UpKind::Car) { g.sfx(Sfx::HornClassic, T.pos, 0.9f, 1.f); T.hornT = 0.6f; }
  if (u.k == UpKind::House) { g.up.digest = 45.f; g.fx(FxKind::Confetti, m + v3(0, 2, 0), 60, v3(0, 9, 0)); g.sfx(Sfx::Fanfare, T.pos, 1.1f, 0.8f); g.doShake(0.7f); g.gary(Line::FedGood, 0.1f); g.say(100, "I ATE A HOUSE. A WHOLE HOUSE. WITH CURTAINS.", 4.2f, true); g.garyCd = 6.f; }
  if (u.k == UpKind::Car || u.k == UpKind::Shed) { static const char* cl[] = {"CRUNCHY. A BIT OILY.", "BEEP BEEP. THAT WAS MY TUMMY.", "I AM WHAT I EAT. VROOM."}, *sl[] = {"WOODY, WITH A HINT OF GNOME.", "I NEEDED MORE STORAGE ANYWAY."}; g.say(100, u.k == UpKind::Car ? cl[g.up.rng.i(3)] : sl[g.up.rng.i(2)], 3.4f, true); g.garyCd = 5.f; }
  if (u.k == UpKind::Stuff || u.k == UpKind::Big || u.k == UpKind::Tower) {
    static const char* s[] = {"A STARTER. HOW NICE.", "CRUNCHY ON THE OUTSIDE.", "WAS THAT A TRICK QUESTION?", "ONE MORE LIKE THAT, PLEASE."}, *b[] = {"MAIN COURSE!", "I WILL FEEL THAT TOMORROW.", "FURNITURE. MY FAVOURITE FOOD GROUP."}, *w[] = {"I AM NOW A SKYSCRAPER. INSIDE.", "TALL. DARK. DELICIOUS."};
    if (u.k == UpKind::Stuff ? g.garyCd <= 0 : true) { g.say(100, u.k == UpKind::Stuff ? s[g.up.rng.i(4)] : (u.k == UpKind::Big ? b[g.up.rng.i(3)] : w[g.up.rng.i(2)]), 3.4f, true); g.garyCd = u.k == UpKind::Stuff ? 9.f : 5.f; }
  } else if (g.garyCd <= 0 && u.k != UpKind::Sign) {
    static const char* tl[] = {"MMM. SALAD.", "FIBRE. GOOD FOR ME.", "NEXT TIME WITHOUT THE SQUIRREL.", "I AM NOW 12% FOREST."}, *ll[] = {"LIGHT SNACK. GET IT?", "I FEEL SO BRIGHT TODAY.", "TASTES LIKE 60 WATTS."};
    g.say(100, u.k == UpKind::Lamp ? ll[g.up.rng.i(3)] : tl[g.up.rng.i(4)], 3.4f, true); g.garyCd = 5.f;
  }
}

static void burp(Game& g, bool second) {
  Uproot& U = g.up; const V3 m = g.hopperMouth(); Rng& R = U.rng;
  g.sfx(Sfx::BurpBig, g.tr.pos, 0.75f, 1.2f); g.pop("BUUURP!", m + v3(0, 2.4f, 0), kGrn, 1.6f); g.fx(FxKind::Gas, m, 12, rotY(v3(0, 2, -4), g.tr.yaw), kGrn);
  g.tr.mouth = 1.f; g.tr.squash = 0.4f; g.st.burps++;
  if (U.bits.size() >= 12) U.bits.erase(U.bits.begin());
  UpBit b;
  switch ((UpKind)U.lump) {
    case UpKind::Lamp: b.k = UpBitKind::Bulb; break; case UpKind::Sign: b.k = UpBitKind::Cone; break; case UpKind::Car: b.k = second ? UpBitKind::Wheel : UpBitKind::Tyre; break;
    case UpKind::Stuff: b.k = UpBitKind::Cone; break; case UpKind::Big: b.k = UpBitKind::Tyre; break; case UpKind::Tower: b.k = UpBitKind::Tile; break;
    case UpKind::Shed: b.k = UpBitKind::Rake; break; case UpKind::House: b.k = second ? UpBitKind::Tile : UpBitKind::Door; break; default: b.k = UpBitKind::Nest;
  }
  b.pos = m; b.vel = rotY(v3(R.range(-1.5f, 1.5f), 8.5f, R.range(-5.f, -3.5f)), g.tr.yaw); b.spin = R.range(5.f, 9.f); b.yaw = R.f() * TAU_F;
  U.bits.push_back(b); g.sfx(Sfx::Spit, m, 1.1f, 0.9f);
}

void Game::updateUproot(float dt) {
  if (!up.used()) return;
  Rng& R = up.rng; up.talk = std::max(0.f, up.talk - dt);
  for (Player& p : pl) {       // whoever is knocked over, climbs in or leaves lets go
    if (up.thing[p.idx] >= 0 && (!p.joined || p.ctl == Ctl::Away || p.st != PState::Walk || p.held >= 0)) uprootDrop(p);
  }
  bool eating = false;
  for (int ti = 0; ti < (int)up.things.size(); ti++) {
    UpThing& u = up.things[ti]; if (u.st == UpSt::Done) continue;
    u.t += dt;
    u.wobV += (-u.wob * 60.f - u.wobV * 3.2f) * dt; u.wob = clampf(u.wob + u.wobV * dt, -0.5f, 0.5f);
    switch (u.st) {
      case UpSt::Strain: {
        if (u.t > 0.12f) { u.prog -= dt * (upBig(u.k) ? 0.12f : 0.35f); }                 // nobody pulls: it settles back
        const int want = u.prog > 0.75f ? 3 : (u.prog > 0.42f ? 2 : (u.prog > 0.1f ? 1 : 0));
        if (want > u.step && u.h >= 0) {
          u.step = want; Player& p = pl[u.h];
          static const char* w[] = {"", "HNNNNG!", "", "ALMOST...!"}, *hw[] = {"", "HNNNNNNNG!!", "WHAT DID THEY EAT?!", "IT... MOVES...!"}; if (u.k == UpKind::House) w[1] = hw[1], w[2] = hw[2], w[3] = hw[3]; else w[1] = "HNNNNG!", w[2] = "", w[3] = "ALMOST...!";
          const bool easy = upDef(u.k).need * u.mul < 1.f;
          if (*w[want] && !easy) pop(w[want], p.pos + v3(0, 2.7f, 0), want == 3 ? kYel : kOrg, 0.95f + 0.1f * want); voice(*this, p, 0.75f + want * 0.2f); sfx(Sfx::TugCreak, u.root, 0.7f + 0.25f * want, 0.9f);
          fx(FxKind::Dust, u.root + v3(0, 0.2f, 0), 5 + want * 2, v3(0, 2, 0), Color{140, 96, 60, 255}); u.wobV += R.sign() * (2.f + want);
          if (upLeafy(u.k)) fx(FxKind::Leaf, u.root + v3(0, u.k == UpKind::Bush ? 1.f : 3.8f, 0), 3 + want * 2, v3(0, 1, 0), colOf(*this, u)); else if (u.k == UpKind::Lamp) fx(FxKind::Spark, u.root + v3(0, 0.3f, 0), 3 * want);
          if (upBig(u.k)) { sfx(Sfx::Rattle, u.root, 0.7f + 0.1f * want, 0.8f); doShake(0.1f * want); }
        }
        if (R.chance(dt * 5.f) && u.h >= 0) fx(FxKind::Sweat, pl[u.h].pos + v3(0, 1.9f, 0), 1);
        if (R.chance(dt * 7.f * u.prog)) { fx(FxKind::Dust, u.root + v3(R.range(-0.6f, 0.6f), 0.1f, R.range(-0.6f, 0.6f)), 1, v3(0, 2, 0), Color{140, 96, 60, 255}, 0.7f); u.wobV += R.range(-1.5f, 1.5f); }
        if (u.prog >= 1.f && u.h >= 0) popOut(*this, ti);
        else if (u.prog <= 0.f && u.t > 0.3f) {                    // given up: back in the ground with a thunk
          letGo(*this, ti); setGone(*this, u.idx, 0); u.st = UpSt::Done; sfx(Sfx::Drop, u.root, 0.6f, 0.6f);
        }
        break;
      }
      case UpSt::Carry: {
        if (u.h < 0) { u.st = UpSt::Rest; u.pos = tidySpot(*this, u.pos); break; }
        Player& p = pl[u.h]; const float spd = lenXZ(p.vel);
        const float dy = angDiff(u.yaw, p.visYaw); u.yaw = lerpAngle(u.yaw, p.visYaw, dampT(5.f, dt));     // swings round a moment later
        u.wobV += clampf(dy, -1.f, 1.f) * 14.f * dt + std::sin(p.walkPh) * spd * 1.6f * dt; u.pos = p.pos;
        if (spd > 1.f && R.chance(dt * 1.5f)) { if (u.k == UpKind::Lamp) fx(FxKind::Spark, p.pos + v3(0, 2.2f, 0), 1); else if (upLeafy(u.k)) fx(FxKind::Leaf, p.pos + v3(0, 3.f, 0), 1, v3(0, 1, 0), colOf(*this, u)); }
        if (u.k == UpKind::Car) { up.alarm -= dt; if (up.alarm <= 0) { up.alarm = 0.8f; sfx(Sfx::HornClassic, p.pos, 1.5f, 0.45f); u.wobV += R.sign() * 1.f; } }       // the alarm never stops
        if (R.chance(dt * 0.35f)) voice(*this, p, 0.7f + R.f() * 0.2f, 0.4f);
        if (distXZ(p.pos, hopperPos()) < (upBig(u.k) ? 13.f : 9.f)) up.gape = std::min(0.55f, up.gape + dt * 2.5f), eating = true;   // the truck sees dinner coming
        break;
      }
      case UpSt::Fly: {
        if (u.feed) { u.to = hopperMouth(); up.gape = std::min(1.f, up.gape + dt * 3.f); eating = true; }
        const float k = sat(u.t / u.T); u.pos = Vector3Lerp(u.from, u.to, k); u.pos.y += 4.f * (u.feed ? 2.2f : (u.hops == 0 ? 0.5f : (u.hops == 1 ? 1.6f : 0.7f))) * k * (1.f - k);
        if (k < 1.f) break;
        u.t = 0; u.step = 0;
        if (u.feed) { u.st = UpSt::Gulp; u.yaw = tr.yaw; sfx(Sfx::Chomp, tr.pos, 0.7f, 1.f); tr.squash = 0.35f; }
        else if (goals.twist == (int)Twist::Boing && u.hops < 2) {      // boing day: two hops where it lands, then it stays
          u.hops++; u.pos.y = 0; u.from = u.to = u.pos; u.T = u.hops == 1 ? 0.7f : 0.45f; sfx(Sfx::Boing, u.pos, u.hops == 1 ? 0.5f : 0.7f, 0.9f); doShake(0.2f);
        }
        else {
          u.st = UpSt::Rest; u.pos.y = 0; u.wobV = 4.f; sfx(u.k == UpKind::Lamp || u.k == UpKind::Sign ? Sfx::Clang : Sfx::Crash, u.pos, 0.6f, 0.9f); doShake(0.25f);
          fx(FxKind::Dust, u.pos + fwdFromYaw(u.lie) * 2.f, 12); if (upLeafy(u.k)) fx(FxKind::Leaf, u.pos + fwdFromYaw(u.lie) * 3.5f + v3(0, 1, 0), 12, v3(0, 3, 0), colOf(*this, u));
        }
        break;
      }
      case UpSt::Rest:                                               // nobody ends up standing inside a car or a house that was put down
        if (upBig(u.k) && u.k != UpKind::House) for (Player& p : pl) if (p.joined && p.st == PState::Walk) { const V3 d = p.pos - u.pos; const float l = lenXZ(d), rr = u.k == UpKind::House ? 2.9f : 1.7f; if (l < rr) { const V3 n = l > 0.05f ? d * (1.f / l) : v3(0, 0, -1); p.pos.x += n.x * std::min(rr - l, 4.f * dt); p.pos.z += n.z * std::min(rr - l, 4.f * dt); } }
        break;
      case UpSt::Gulp: {                                            // three big bites, then it is gone
        eating = true; up.gape = std::min(1.f, up.gape + dt * 3.f); u.pos = hopperMouth();
        const float gt = u.t / upDef(u.k).gulp; const int want = gt > 0.76f ? 3 : (gt > 0.5f ? 2 : (gt > 0.24f ? 1 : 0));
        if (want > u.step) {
          u.step = want; tr.chew = 1.f; tr.squash = 0.3f; tr.tummy = 1.f; sfx(Sfx::Chomp, tr.pos, 0.6f + 0.15f * want, 1.f);
          if (u.k == UpKind::Lamp) { fx(FxKind::Spark, hopperMouth() + v3(0, 1, 0), 8); sfx(Sfx::Clang, tr.pos, 1.1f, 0.5f); } else if (upLeafy(u.k)) fx(FxKind::Leaf, hopperMouth() + v3(0, 1.f, 0), 10, v3(0, 4, 0), colOf(*this, u)); else { fx(FxKind::Dust, hopperMouth() + v3(0, 1.f, 0), 10, v3(0, 4, 0)); sfx(Sfx::Crash, tr.pos, 0.8f + 0.1f * want, 0.8f); doShake(0.25f); }
        }
        if (gt > 1.f) { u.st = UpSt::Done; gulped(*this, u); }
        break;
      }
      default: break;
    }
  }
  up.digest = std::max(0.f, up.digest - dt);
  for (const Player& p : pl) { const bool hs = p.joined && carryingHouse(p); if (up.wasHouse[p.idx] && !hs) up.eject[p.idx] = 3.f; up.wasHouse[p.idx] = hs; }
  for (UpTent& t : up.tents) {
    t.t += dt; t.lineCd -= dt;
    float nd = 99.f; for (const Player& p : pl) if (p.joined && p.ctl != Ctl::Away && p.st != PState::Cab) nd = std::min(nd, distXZ(p.pos, t.pos));
    t.near = lerpf(t.near, nd < 11.f ? 1.f : 0.f, dampT(3.f, dt));
    if (t.bell >= 0) { const float a = t.bell; t.bell += dt; if (a < 0.6f && t.bell >= 0.6f) sfx(Sfx::Ding, familyDoor(t), 1.0f, 1.f); if (a < 1.2f && t.bell >= 1.2f) { sfx(Sfx::Squeak, familyDoor(t), 0.8f, 0.8f); static const char* w[] = {"COMING!", "OH, A VISITOR!", "WE ARE OPEN!", "BISCUIT?"}; pop(w[(t.lines++) % 4], familyDoor(t) + v3(0, 3.f, 0), kGrn, 1.1f); } if (t.bell > 4.2f) t.bell = -1.f; }
    if (nd < 9.f && t.lineCd <= 0.f) {                 // one short line, now and then
      static const char* l[7][3] = {{"NICE BREEZE!", "SHHH! BEST PART!", "CLOSE THE DOOR!"}, {"PASS THE SALT!", "MORE SPAGHETTI?", "FINALLY, A SKYLIGHT!"}, {"I AM IN THE BATH!", "NICE VIEW!", "QUACK!"},
        {"ONE MORE ROW!", "NICE BREEZE!", "SCARF WEATHER!"}, {"NO GROWN-UPS!", "SECRET CLUB!", "SHHH!"}, {"BLUB BLUB!", "EIGHT HANDS, ZERO TIME!", "HELLO, DRY LAND!"}, {"ONE MOMENT, PLEASE!", "GOOD DAY!", "NEWS IS NEWS!"}};
      pop(l[std::clamp(t.scene, 0, 6)][t.said++ % 3], t.pos + v3(0, 3.4f, 0), t.scene == 5 ? kGrn : kOrg, 1.15f); t.lineCd = 13.f + R.f() * 6.f; if (t.said == 1) sfx(Sfx::GrannyBlah, t.pos, 1.3f, 0.5f);
    }
  }
  if (!eating) up.gape = std::max(0.f, up.gape - dt * 4.f);
  if (up.lump >= 0) {
    const float a = up.lumpT; up.lumpT += dt;
    if (a < 0.9f && up.lumpT >= 0.9f) { sfx(Sfx::Rumble, tr.pos, 1.1f, 0.8f); tr.tummy = 1.f; tr.bulge = 1.f; }
    if (a < 2.4f && up.lumpT >= 2.4f) burp(*this, false);
    const bool two = up.lump == (int)UpKind::Car || up.lump == (int)UpKind::House;
    if (two && a < 3.1f && up.lumpT >= 3.1f) burp(*this, true);
    if (up.lumpT > (two ? 3.6f : 3.f)) up.lump = -1;
  }
  for (UpBit& b : up.bits) {
    b.t += dt; if (b.rest) continue;
    b.vel.y -= 20.f * dt; b.pos = b.pos + b.vel * dt; b.ang += b.spin * dt;
    if (b.pos.y <= 0 && b.vel.y < 0) {
      b.pos.y = 0; sfx(b.k == UpBitKind::Bulb ? Sfx::Ding : (b.k == UpBitKind::Wheel || b.k == UpBitKind::Rake || b.k == UpBitKind::Tile ? Sfx::Clang : Sfx::Boing), b.pos, 1.3f, 0.6f);
      if (b.vel.y < -4.f) { b.vel = v3(b.vel.x * 0.5f, -b.vel.y * 0.4f, b.vel.z * 0.5f); b.spin *= 0.5f; }
      else { b.rest = true; b.vel = v3(); b.ang = 0; b.t = 0; if (b.k == UpBitKind::Nest) { sfx(Sfx::Chitter, b.pos, 1.8f, 0.6f); pop("TWEET!?", b.pos + v3(0, 1.6f, 0), Color{170, 220, 255, 255}, 0.9f); } }
    }
  }
}

// ---- bots that like gardening (cfg.lift > 0): now and then pull out something close to the truck. True = the pad frame is set.
bool Game::botLift(Player& p, PadFrame& f, float dt) {
  if (cfg.lift <= 0 || cfg.practice) return false;
  const int i = p.idx; Rng& R = up.rng;
  auto go = [&](V3 to) {
    V3 d = normXZ(to - p.pos); 
    if (world.segmentHitsObstacle(p.pos, p.pos + d * 1.6f, 0.45f) && distXZ(p.pos, to) > 2.4f) {
      const float s = ((int)(t * 0.4f) % 2) ? 1.f : -1.f;
      for (float a : {0.7f, 1.3f, 1.9f}) { const V3 e = rotY(d, a * s); if (!world.segmentHitsObstacle(p.pos, p.pos + e * 1.6f, 0.45f)) { d = e; break; } }
    }
    const V3 r = rightOf(p.camYaw), fw = fwdFromYaw(p.camYaw); f.sx = clampf(d.x * r.x + d.z * r.z, -1.f, 1.f); f.sy = clampf(d.x * fw.x + d.z * fw.z, -1.f, 1.f);
  };
  if (pullingBig(p)) { f.a = true; return true; }
  if (!carryingBig(p) && p.held < 0) for (const UpThing& u : up.things) if (u.st == UpSt::Carry && u.k == UpKind::House && u.h2 < 0 && u.h >= 0 && u.h != i && pl[u.h].ctl == Ctl::Human && distXZ(pl[u.h].pos, p.pos) < 14.f) {   // lend a hand with the big thing
    if (distXZ(pl[u.h].pos, p.pos) > 2.6f) go(pl[u.h].pos); else f.a = true; return true;
  }
  if (carryingBig(p)) {
    up.wantT[i] += dt;
    if (distXZ(p.pos, hopperPos()) < (upHuge(p) ? 7.5f : 5.5f)) { f.a = ((int)(t * 6.f) % 2) == 0; return true; }
    if (up.wantT[i] > 25.f) { f.a = true; return true; }         // cannot get there: put it down
    go(hopperPos() + fwdFromYaw(tr.yaw) * -1.5f); return true;
  }
  if (p.held >= 0 || tr.panic || !tr.hv.empty() || tr.fire > 0.1f) { up.want[i] = -1; return false; }
  if (up.want[i] < 0) {
    up.quiet[i] -= dt; if (up.quiet[i] > 0) return false;
    up.quiet[i] = R.range(5.f, 12.f) / cfg.lift;
    float bd = 14.f; UpSpot q; const bool big = R.chance(0.3f);
    for (int k = 0; k < (int)world.props.size(); k++) if (upSpot(world, k, q) && !q.gone && (!upBig(q.k) || big)) { const float d = distXZ(q.pos, hopperPos()); if (d < bd) { bd = d; up.want[i] = k; } }
    if (R.chance(0.008f)) for (int k = 0; k < (int)world.lots.size(); k++) if (upSpot(world, UP_LOT + k, q) && !q.gone && distXZ(q.pos, hopperPos()) < 21.f) up.want[i] = UP_LOT + k;
    up.wantT[i] = 0; return up.want[i] >= 0;
  }
  UpSpot q; up.wantT[i] += dt;
  if (!upSpot(world, up.want[i], q) || q.gone || up.wantT[i] > 9.f || distXZ(q.pos, hopperPos()) > 26.f) { up.want[i] = -1; return false; }
  const bool ok = up.aim[i] == up.want[i];
  if (ok) f.a = true; else { if (const V3 e = edgeOf(q, p.pos); distXZ(p.pos, e) > 0.9f) go(e); else { const int a = up.aim[i]; if (a == -1) up.want[i] = -1; else f.a = a < -1; } }
  if (up.thing[i] >= 0) { up.want[i] = -1; up.wantT[i] = 0; }
  return true;
}

// A carried house takes its carrier straight through houses, fences, cars, trees and sheds (no clever squeezing: it simply never sticks).
// Only the edges of the world and the truck still count. Whoever lets go inside something is pushed out smoothly.
bool Game::uprootCollide(Player& p, float dt) {
  const int i = p.idx; if (cfg.practice) return false;
  if (carryingHouse(p)) {
    const Route& R = world.route; const V3 q = R.posAt(R.project(p.pos), 0); const float d = distXZ(p.pos, q);
    if (d > 40.f) { p.pos.x = q.x + (p.pos.x - q.x) * 40.f / d; p.pos.z = q.z + (p.pos.z - q.z) * 40.f / d; }       // the edge of the world
    return true;
  }
  if (up.eject[i] > 0.f) {
    up.eject[i] -= dt; V3 q = p.pos;
    if (!world.resolveCircle(q, tune::PLAYER_RADIUS)) { up.eject[i] = 0.f; return true; }
    const V3 d = q - p.pos; const float l = lenXZ(d); const float stepL = std::min(l, 9.f * dt);
    if (l > 1e-4f) { p.pos.x += d.x / l * stepL; p.pos.z += d.z / l * stepL; }
    if (up.eject[i] <= 0.f) return false;
    return true;
  }
  return false;
}

}  // namespace cc