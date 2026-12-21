// Farm place: world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
#include "sim/game.hpp"

namespace cc {

static Color FC(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

// is there a building (lot) on this side of the lane near progress s? (pad: extra metres around its width)
static bool nearLot(const World& w, float s, int side, float pad) {
  for (const Lot& l : w.lots) if (l.side == side && std::fabs(l.s - s) < l.hw + pad) return true;
  return false;
}
static bool nearStop(const World& w, V3 p, float r) {
  for (const Stop& st : w.stops) if (distXZ(st.pos, p) < r) return true;
  return false;
}
static bool nearProp(const World& w, V3 p, float r, PropKind k = PropKind::COUNT) {
  for (const Prop& q : w.props) if ((k == PropKind::COUNT || q.kind == k) && distXZ(q.pos, p) < r) return true;
  return false;
}
static float roadYaw(const World& w, float s, int side) {   // yaw of something beside the lane that faces the road (local +z to the road)
  V3 toRoad = rightOf(w.route.yawAt(s)) * (float)(-side);
  return yawFromDir(toRoad.x, toRoad.z);
}

void dressFarm(World& w, Rng& rng) {
  const Route& R = w.route;
  const float L = R.length;
  // ---- buildings: white and cream farmhouses, red barns ----
  static const Color fhWalls[] = {{246, 242, 228, 255}, {250, 230, 182, 255}, {206, 222, 190, 255}, {192, 214, 232, 255}, {242, 212, 172, 255}};
  static const Color fhRoofs[] = {{150, 52, 46, 255}, {84, 90, 102, 255}, {72, 108, 80, 255}, {118, 80, 60, 255}};
  static const Color fhDoors[] = {{172, 52, 46, 255}, {58, 90, 140, 255}, {70, 120, 72, 255}, {226, 176, 58, 255}};
  for (Lot& l : w.lots) {
    if (l.kind == LotKind::Barn) {
      float k = rng.f();
      l.wall = k < 0.68f ? FC(178 + rng.irange(-10, 10), 46, 38) : (k < 0.88f ? FC(150, 118, 92) : FC(232, 226, 210));
      l.roof = rng.chance(0.6f) ? FC(72, 74, 84) : FC(116, 54, 42);
      l.trim = FC(250, 246, 236);
      l.door = l.wall;
    } else if (l.kind == LotKind::Farmhouse) {
      l.wall = fhWalls[rng.i(5)]; l.roof = fhRoofs[rng.i(4)]; l.door = fhDoors[rng.i(4)];
      l.trim = rng.chance(0.7f) ? FC(250, 248, 240) : FC(120, 74, 56);
    }
  }
  // ---- no street lamps or hydrants on a country lane: wooden telegraph poles on one side ----
  w.removePropsIf([](const Prop& p) { return p.kind == PropKind::Lamp || p.kind == PropKind::Hydrant; });
  const int poleSide = rng.sign() > 0 ? 1 : -1;
  for (float s = 10.f; s < L - 8.f; s += 27.f) {
    V3 pp = R.posAt(s, poleSide * 6.6f);
    if (nearStop(w, pp, 3.f)) pp = R.posAt(s + 4.f, poleSide * 6.6f);
    w.addProp(PropKind::FarmPole, pp, 0.22f, 1.f, FC(116, 86, 60), ((int)(s / 27.f) % 3 == 1) ? 1 : 0, R.yawAt(s));
  }
  // ---- mud: puddles on the lane edges and in the yards ----
  for (int i = 0, n = 0; i < 60 && n < 16; i++) {
    float s = rng.range(24.f, L - 40.f);
    int sd = rng.sign() > 0 ? 1 : -1;
    bool yard = rng.chance(0.4f);
    float lat = yard ? rng.range(9.6f, 12.2f) : rng.range(3.1f, 4.5f);
    V3 c = R.posAt(s, sd * lat);
    if (nearStop(w, c, 3.5f) || w.pointInObstacle(c, 0.6f)) continue;
    bool close = false;
    for (const Patch& q : w.patches) if (distXZ(q.c, c) < 9.f) close = true;
    if (close) continue;
    Patch pt; pt.c = c; pt.r = yard ? rng.range(1.5f, 2.3f) : rng.range(1.3f, 1.9f); pt.k = PatchKind::Mud; pt.yaw = R.yawAt(s) + rng.range(-0.4f, 0.4f);
    w.patches.push_back(pt); n++;
  }
  // ---- split-rail fences along the open fields (none in front of the farms: their yards are open to the lane) ----
  for (int sd = -1; sd <= 1; sd += 2) {
    int k = 0;
    for (float s = 6.f; s < w.dumpS - 6.f; s += 4.f, k++) {
      if (nearLot(w, s, sd, 4.5f)) continue;
      V3 pp = R.posAt(s, sd * 9.0f);
      if (nearStop(w, pp, 6.f) || nearProp(w, pp, 1.3f, PropKind::Tree) || nearProp(w, pp, 1.3f, PropKind::Pine)) continue;
      int var = rng.chance(0.08f) ? 2 : (rng.chance(0.25f) ? 1 : 0);       // 2: an open gate, 1: a leaning, older bit
      w.addProp(PropKind::Rail, pp, 0.f, 1.f, FC(150, 116, 82), var, R.yawAt(s + 2.f) + PI_F * 0.5f);
    }
  }
  // ---- out in the fields: haystacks, corn, windmills ----
  for (float s = 18.f; s < L - 30.f; s += rng.range(16.f, 28.f)) {
    int sd = rng.sign() > 0 ? 1 : -1;
    V3 pp = R.posAt(s, sd * rng.range(27.f, 46.f));
    if (w.pointInObstacle(pp, 3.f)) continue;
    w.addProp(PropKind::HayStack, pp, 1.8f, rng.range(0.9f, 1.25f), FC(226, 190, 96), rng.i(3), rng.f() * TAU_F);
  }
  for (int sd = -1; sd <= 1; sd += 2) for (float s = 10.f; s < L - 20.f; s += 13.f) {
    if (!rng.chance(0.42f)) continue;
    V3 pp = R.posAt(s, sd * rng.range(30.f, 48.f));
    if (w.pointInObstacle(pp, 4.f) || nearProp(w, pp, 7.f)) continue;
    w.addProp(PropKind::Corn, pp, 0.f, rng.range(0.9f, 1.15f), rng.chance(0.7f) ? FC(214, 180, 82) : FC(150, 170, 70), rng.i(3), R.yawAt(s));
  }
  for (int i = 0; i < 2; i++) {
    float s = L * (i == 0 ? rng.range(0.22f, 0.35f) : rng.range(0.6f, 0.75f));
    int sd = (i == 0 ? 1 : -1) * poleSide;
    V3 pp = R.posAt(s, sd * rng.range(36.f, 44.f));
    w.removePropsIf([&](const Prop& q) { return distXZ(q.pos, pp) < 7.f && q.kind != PropKind::FarmPole; });
    w.addProp(PropKind::Windmill, pp, 3.2f, 1.f, FC(236, 226, 206), i, roadYaw(w, s, sd));
  }
  // ---- around the barns: silos and parked tractors ----
  int bi = 0;
  for (const Lot& l : std::vector<Lot>(w.lots)) {
    if (l.kind != LotKind::Barn) continue;
    float sx = (bi % 2 ? 1.f : -1.f) * (l.hw + 2.7f);
    V3 sp = toWorld(v3(sx, 0, -l.hd * 0.25f), l.center, l.yaw);
    if (!w.pointInObstacle(sp, 2.3f)) {
      float k = rng.f();
      Color sc = k < 0.45f ? FC(196, 200, 206) : (k < 0.8f ? FC(170, 64, 50) : FC(90, 120, 160));
      w.addProp(PropKind::Silo, sp, 2.1f, rng.range(0.95f, 1.15f), sc, rng.i(3), l.yaw);
    }
    if (bi % 2 == 0) {
      V3 tp = toWorld(v3(-sx * 1.12f, 0, l.hd * 0.35f), l.center, l.yaw);   // beside the barn (never in front of its doors)
      float lat = std::fabs(R.latOf(tp, R.project(tp)));
      if (lat > 12.5f && !w.pointInObstacle(tp, 1.9f) && !nearStop(w, tp, 6.f))
        w.addProp(PropKind::Tractor, tp, 1.6f, 1.f, rng.chance(0.6f) ? FC(196, 46, 40) : FC(56, 128, 66), rng.i(2), l.yaw + rng.range(-0.5f, 0.5f) + PI_F * 0.5f);
    }
    bi++;
  }
  // ---- by the lane: pumpkin patches, apple orchards and a farm stand or two ----
  int stands = 0, orchards = 0;
  for (float s = 26.f; s < w.dumpS - 20.f; s += 9.f) {
    int sd = rng.sign() > 0 ? 1 : -1;
    if (nearLot(w, s, sd, 3.f)) continue;
    V3 c = R.posAt(s, sd * 10.4f);
    if (nearStop(w, c, 8.f)) continue;
    float k = rng.f();
    if (stands < 3 && k < 0.16f && !w.pointInObstacle(c, 2.2f) && !nearProp(w, c, 4.f, PropKind::FarmStand)) {
      static const char* signs[] = {"FRESH PUMPKINS", "APPLES & EGGS", "HONEST PIES", "FREE MANURE"};
      int pi = w.addProp(PropKind::FarmStand, c, 1.3f, 1.f, FC(178, 128, 82), stands % 4, roadYaw(w, s, sd));
      w.props[pi].text = signs[(stands + rng.i(4)) % 4];
      stands++;
    } else if (k < 0.5f) {
      V3 pp = R.posAt(s, sd * rng.range(14.f, 20.f));
      if (!w.pointInObstacle(pp, 2.5f) && !nearProp(w, pp, 4.f)) w.addProp(PropKind::PumpkinPatch, pp, 0.f, rng.range(0.9f, 1.2f), FC(240, 128, 30), rng.i(3), R.yawAt(s));
    } else if (k < 0.62f && orchards < 3 && !nearLot(w, s + 8.f, sd, 4.f)) {
      for (int row = 0; row < 2; row++) for (int col = 0; col < 3; col++) {
        V3 tp = R.posAt(s + col * 5.5f, sd * (14.5f + row * 5.f));
        if (w.pointInObstacle(tp, 1.2f) || nearProp(w, tp, 2.5f)) continue;
        w.addProp(PropKind::Tree, tp, 0.5f, rng.range(0.55f, 0.68f), FC(140 + rng.irange(-15, 15), 156, 62), 1, 0);
      }
      orchards++;
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------- hooks
float farmBaleAngle(const FarmSim& f, int item) {
  for (const BaleRoll& b : f.bales) if (b.item == item) return b.ang;
  return 0.f;
}

static const Color kRed{255, 90, 90, 255}, kYellow{255, 230, 60, 255}, kMud{110, 76, 44, 255}, kStraw{232, 200, 110, 255};

static float cowSpeed(const Cow& c) {
  switch (c.st) { case CowSt::Graze: return 0.45f; case CowSt::ToRoad: return 2.3f; case CowSt::Block: return 0.6f; case CowSt::Trot: return 3.9f; case CowSt::Home: return 1.5f; }
  return 1.f;
}
static bool crossing(const Cow& c) { return c.st == CowSt::ToRoad || c.st == CowSt::Block; }

// a cow leaves the lane: trotting (shooed) or ambling (bored); toward the side it is nearer to, or `side`
static void cowLeave(Game& g, Cow& c, bool trot, int side = 0) {
  const Route& R = g.world.route;
  float s = R.project(c.pos, g.tr.s);
  if (side == 0) side = R.latOf(c.pos, s) >= 0 ? 1 : -1;
  float lat = side * g.rng.range(14.f, 18.f);
  V3 goal = R.posAt(s + g.rng.range(-3.f, 3.f), lat);
  for (int k = 0; k < 6 && g.world.pointInObstacle(goal, 1.2f); k++) goal = R.posAt(s + g.rng.range(-8.f, 8.f), side * g.rng.range(13.f, 21.f));
  c.goal = goal; c.home = goal; c.st = trot ? CowSt::Trot : CowSt::Home; c.stT = 0;
  if (trot) c.hop = 1.f;
}

static void cowMoo(Game& g, Cow& c, float vol = 1.f) {
  g.sfx(Sfx::Moo, c.pos, 0.85f + 0.3f * ((c.seed % 7) / 6.f), vol);
  c.moo = 1.f; c.mooCd = 2.2f;
}

static void startCrossing(Game& g) {
  FarmSim& F = g.plc.farm;
  const Route& R = g.world.route;
  // where the truck will be driving next: just ahead of it, or beyond the stop it is about to park at
  float w0 = g.tr.s + 14.f;
  if (g.tr.nextStop < (int)g.world.stops.size()) {
    float st = g.world.stops[g.tr.nextStop].s;
    if (g.tr.ap == Ap::Drive && st - g.tr.s < 22.f) w0 = st + 12.f;
  }
  if (w0 > g.world.dumpS - 30.f) { F.crossNext = 4.f; return; }
  // the cows grazing there, near enough to the lane to get to it soon
  std::vector<std::pair<float, int>> cand;
  for (int i = 0; i < (int)F.cows.size(); i++) {
    const Cow& c = F.cows[i];
    if (c.st != CowSt::Graze) continue;
    float s = R.project(c.pos, w0 + 10.f), lat = std::fabs(R.latOf(c.pos, s));
    if (s < w0 - 4.f || s > w0 + 28.f || lat > 24.f) continue;
    cand.push_back({std::fabs(s - w0 - 6.f) * 0.5f + lat, i});
  }
  if (cand.empty()) { F.crossNext = 3.f; return; }
  std::sort(cand.begin(), cand.end());
  float k = g.rng.f();
  int n = std::min((int)cand.size(), k < 0.6f ? 1 : (k < 0.9f ? 2 : 3));
  float s0 = std::max(w0, R.project(F.cows[cand[0].second].pos, w0 + 10.f));
  for (int j = 0; j < n; j++) {
    Cow& c = F.cows[cand[j].second];
    c.st = CowSt::ToRoad; c.stT = 0; c.honks = 0; c.shoves = 0; c.blockT = 0;
    c.stubborn = g.rng.chance(0.45f);
    c.goal = R.posAt(s0 + j * 2.8f + g.rng.range(-0.5f, 0.5f), g.rng.range(-1.2f, 2.6f));
    F.cowsBlocked++;
  }
  F.crossT = 0.001f; F.crossings++;
  Cow& lead = F.cows[cand[0].second];
  g.pop(n > 1 ? "COWS ON THE ROAD!" : "COW ON THE ROAD!", lead.pos + v3(0, 3.6f, 0), kRed, 1.5f);
  cowMoo(g, lead);
  static const char* lines[] = {"A cow! Honk the horn, or give her a gentle shove.", "Cow ahead! Moo-ve along, please!", "Udderly blocked. HONK!",
                                "Excuse me, madam cow. Some of us have bins to eat.", "Cows have right of way. Apparently."};
  g.say(100, lines[F.crossings == 1 ? 0 : g.rng.i(5)], 3.4f, true); g.garyCd = 3.f;
  F.crossNext = g.rng.range(50.f, 75.f);
}

static void rollBales(Game& g, V3 wind, bool own) {
  FarmSim& F = g.plc.farm;
  const Route& R = g.world.route;
  int alive = 0;
  for (const BaleRoll& b : F.bales) if (b.on) alive++;
  if (alive >= 3) return;
  V3 rt = rightOf(R.yawAt(g.tr.s));
  float side = wind.x * rt.x + wind.z * rt.z;
  int dir = std::fabs(side) < 0.5f ? (g.rng.chance(0.5f) ? 1 : -1) : (side > 0 ? 1 : -1);   // where the bales roll to
  int n = std::min(3 - alive, own ? (g.rng.chance(0.5f) ? 2 : (g.rng.chance(0.6f) ? 1 : 3)) : (g.rng.chance(0.6f) ? 1 : 2));
  V3 first{};
  for (int k = 0; k < n; k++) {
    float s = g.tr.s + g.rng.range(3.f, 20.f) + k * 4.f;
    V3 p = R.posAt(s, -dir * g.rng.range(15.f, 19.f));
    for (int tries = 0; tries < 5 && g.world.pointInObstacle(p, 1.2f); tries++) p = R.posAt(s + g.rng.range(-6.f, 6.f), -dir * g.rng.range(13.f, 20.f));
    V3 d = normXZ(rightOf(R.yawAt(s)) * (float)dir + fwdFromYaw(R.yawAt(s)) * g.rng.range(-0.25f, 0.25f));
    int i = g.spawnItem(ItemId::HayBale, p, d * 2.5f, -1);
    Item& it = g.items[i]; it.st = IState::Fly; it.owned = false; it.yaw = yawFromDir(d.x, d.z);
    BaleRoll b; b.item = i; b.dir = d; b.spin = g.rng.range(0.f, 6.f);
    F.bales.push_back(b); F.balesRolled++;
    if (k == 0) first = p;
  }
  g.sfx(Sfx::Whoosh, first, 0.7f, 1.f);
  if (own || F.balesRolled <= 3) {
    g.pop("HAY BALES ON THE LOOSE!", first + v3(0, 3.6f, 0), kRed, 1.4f);
    static const char* lines[] = {"Runaway hay! Grab one, it's worth a lot.", "The wind is bowling with hay bales!", "Duck! Or catch. Catching is better."};
    if (g.garyCd <= 0 || own) { g.say(100, lines[F.balesRolled <= 3 ? 0 : g.rng.i(3)], 3.2f, true); g.garyCd = 3.f; }
  }
}

void farmInit(Game& g) {
  FarmSim& F = g.plc.farm;
  F = FarmSim{};
  const World& w = g.world;
  const Route& R = w.route;
  Rng rng(g.cfg.seed * 7919u + 31u);
  // the herd: two or three cows in each open pasture by the lane
  int side = rng.chance(0.5f) ? 1 : -1;
  for (float s = 30.f; s < w.dumpS - 30.f; s += rng.range(20.f, 27.f), side = -side) {
    int n = rng.irange(2, 3);
    for (int tries = 0; tries < 2; tries++) {
      int sd = tries == 0 ? side : -side, made = 0;
      for (int k = 0; k < n * 3 && made < n; k++) {
        float cs = s + rng.range(-6.f, 6.f);
        V3 p = R.posAt(cs, sd * rng.range(13.f, 20.f));
        if (nearLot(w, cs, sd, 0.5f) || w.pointInObstacle(p, 1.5f)) continue;
        Cow c; c.pos = c.home = c.goal = p; c.yaw = rng.f() * TAU_F; c.seed = rng.i(1000); c.t = rng.range(0.f, 20.f);
        c.stT = rng.range(0.f, 8.f); c.head = 0.f;
        F.cows.push_back(c); made++;
      }
      if (made) break;
    }
  }
  // hens in the farmhouse yards
  for (const Lot& l : w.lots) {
    if (l.kind != LotKind::Farmhouse) continue;
    int n = rng.irange(3, 5);
    for (int k = 0; k < n; k++) {
      V3 p = R.posAt(l.s + rng.range(-5.f, 5.f), l.side * rng.range(9.8f, 12.8f));
      if (w.pointInObstacle(p, 0.4f)) continue;
      Chicken h; h.pos = h.home = p; h.yaw = rng.f() * TAU_F; h.seed = rng.i(1000); h.t = rng.range(0.f, 10.f); h.wander = rng.range(0.f, 3.f);
      F.hens.push_back(h);
    }
  }
  F.crossNext = rng.range(36.f, 48.f);
  F.gustNext = rng.range(62.f, 74.f);
}

// ---------------------------------------------------------------------------------------------------------------- carrying
int farmCarry(const Game& g, const Player& p) {
  for (const Cow& c : g.plc.farm.cows) if (c.by == p.idx) return 2;
  for (const Chicken& h : g.plc.farm.hens) if (h.by == p.idx) return 1;
  return 0;
}
static bool handsFree(const Player& p) { return p.ctl == Ctl::Human && p.st == PState::Walk && p.seat == Seat::None && p.held < 0; }
template <class T> static int nearestAnimal(const std::vector<T>& v, const Player& p, float reach) {
  int best = -1; float bd = reach; const V3 f = fwdFromYaw(p.yaw);
  for (int i = 0; i < (int)v.size(); i++) {
    if (v[i].by >= 0 || v[i].pos.y > 0.3f) continue;
    const V3 d = flat(v[i].pos - p.pos); const float l = lenXZ(d);
    if (l < bd && (l < 0.4f || (d.x * f.x + d.z * f.z) / l > 0.3f)) { bd = l; best = i; }
  }
  return best;
}
static int henNear(const Game& g, const Player& p) { return nearestAnimal(g.plc.farm.hens, p, 1.7f); }
static int cowNear(const Game& g, const Player& p) { return nearestAnimal(g.plc.farm.cows, p, kCowR + (p.kid ? 1.7f : 1.3f)); }
int farmAnimalNear(const Game& g, const Player& p) { if (g.cfg.practice || !handsFree(p) || g.up.thing[p.idx] >= 0) return 0; return henNear(g, p) >= 0 ? 1 : (cowNear(g, p) >= 0 ? 2 : 0); }

template <class T> static void letGo(Game& g, const Player& p, T& a, float fwd, float up) {
  const V3 f = fwdFromYaw(p.yaw); a.by = -1; a.vy = up; a.vel = f * fwd; a.yaw = p.yaw;
  V3 at = p.pos + f * 0.9f; const float y = a.pos.y; g.world.resolveCircle(at, 0.8f); a.pos = at; a.pos.y = y;
}
static void release(Game& g, const Player& p, float fwd, float up) {
  for (Cow& c : g.plc.farm.cows) if (c.by == p.idx) { letGo(g, p, c, fwd, up); cowMoo(g, c); }
  for (Chicken& h : g.plc.farm.hens) if (h.by == p.idx) { letGo(g, p, h, fwd, up); h.flap = 1.f; g.sfx(Sfx::Cluck, h.pos, 1.2f, 0.9f); g.fx(FxKind::Feather, h.pos, 4, v3(0, 1.5f, 0)); }
}

bool farmHands(Game& g, Player& p) {
  FarmSim& F = g.plc.farm;
  if (F.cows.empty() && F.hens.empty()) return false;
  if (const int k = farmCarry(g, p)) {
    g.up.aim[p.idx] = -1;
    if (g.pressed(p, Btn::A) && distXZ(p.pos, g.hopperPos()) < 3.8f) {      // no animals in the truck, ever
      static const char* cow[] = {"I do not eat friends.", "Madam, this is a garbage truck.", "She is a colleague. Put her down gently."};
      static const char* hen[] = {"No, thank you. She is busy laying eggs.", "I only take empty egg boxes.", "Shoo! Not you, the chicken."};
      g.say(100, (k == 2 ? cow : hen)[g.rng.i(3)], 3.f, true); g.garyCd = 3.f; g.sfx(Sfx::Slurp, g.hopperPos(), 1.2f, 0.7f); g.fx(FxKind::Heart, p.pos + v3(0, 3.f, 0), 6);
      for (Cow& c : F.cows) if (c.by == p.idx) { c.hop = 1.f; cowMoo(g, c); }
    } else if (g.pressed(p, Btn::A)) { release(g, p, 1.2f, 0.f); g.sfx(Sfx::Pop, p.pos, 0.8f, 0.7f); }
    else if (g.pressed(p, Btn::B)) { release(g, p, k == 2 ? 6.f : 7.5f, k == 2 ? 5.5f : 6.5f); g.sfx(Sfx::Whoosh, p.pos, 1.f, 0.8f); g.pop(k == 2 ? "MOO-VE!" : "FLY!", p.pos + v3(0, 3.4f, 0), kYellow, 1.2f); }
    return true;
  }
  if (!g.pressed(p, Btn::A) || g.resolveGrabTarget(p, (p.kid ? tune::GRAB_REACH_KID : tune::GRAB_REACH) * charDef(p.ch).grabMul) >= 0) return false;
  const int k = farmAnimalNear(g, p); if (!k) return false;
  p.squash = 0.35f;
  if (k == 1) { Chicken& h = F.hens[henNear(g, p)]; h.by = p.idx; h.vy = 0; h.vel = v3(); h.flap = 1.f; h.hopY = 0; g.sfx(Sfx::Cluck, h.pos, 1.1f, 1.f); g.fx(FxKind::Feather, h.pos + v3(0, 0.5f, 0), 5, v3(0, 2, 0)); g.pop("BAWK?!", p.pos + v3(0, 3.f, 0), kYellow, 1.1f); }
  else {
    Cow& c = F.cows[cowNear(g, p)]; const bool lane = crossing(c); c.by = p.idx; c.vy = 0; c.vel = v3(); c.gait = 0; c.st = CowSt::Graze; c.stT = 0; c.hop = 0; c.head = 1.f; cowMoo(g, c); if (lane) F.shooed++;
    static const char* words[] = {"MOO?!", "UP WE GO!", "FLYING COW!"}; g.pop(words[g.rng.i(3)], p.pos + v3(0, 4.f, 0), kYellow, 1.4f); g.doShake(0.15f);
  }
  return true;
}

// carried or in the air: true = nothing else to do for this animal in this step
template <class T> static bool animalAloft(Game& g, T& a, float dt, float height, bool& landed) {
  landed = false;
  if (a.by >= 0) {
    const Player& p = g.pl[a.by];
    if (!p.joined || p.st != PState::Walk || p.seat != Seat::None || g.outcome != Outcome::Running) { letGo(g, p, a, 1.5f, 1.f); return true; }
    a.pos = p.pos + v3(0, height * (p.kid ? 0.78f : 1.f), 0); a.yaw = p.visYaw; return true;
  }
  if (a.pos.y <= 0.f && a.vy <= 0.f) return false;
  a.vy -= 20.f * dt; a.pos = a.pos + a.vel * dt; a.pos.y += a.vy * dt;
  V3 at = flat(a.pos); g.world.resolveCircle(at, 0.4f); a.pos.x = at.x; a.pos.z = at.z;
  if (a.pos.y <= 0.f) { a.pos.y = 0; a.vy = 0; a.vel = a.vel * 0.3f; landed = true; }
  return true;
}

static void updateCows(Game& g, float dt) {
  FarmSim& F = g.plc.farm;
  const Route& R = g.world.route;
  bool any = false;
  for (Cow& c : F.cows) {
    c.t += dt; c.stT += dt;
    c.mooCd = std::max(0.f, c.mooCd - dt); c.shoveCd = std::max(0.f, c.shoveCd - dt);
    c.moo = std::max(0.f, c.moo - dt * 1.4f); c.hop = std::max(0.f, c.hop - dt * 0.8f);
    if (bool landed; animalAloft(g, c, dt, 2.0f, landed)) {
      if (landed) {
        c.home = c.goal = c.pos; c.st = CowSt::Graze; c.stT = 0; c.hop = 0.7f; cowMoo(g, c); g.fx(FxKind::Dust, c.pos, 10, v3(0, 1.5f, 0), Color{170, 140, 100, 255}); g.sfx(Sfx::Boing, c.pos, 0.8f, 0.7f);
        const float s = R.project(c.pos, g.tr.s); if (std::fabs(R.latOf(c.pos, s)) < 9.f) cowLeave(g, c, true);      // set down on the lane: she walks off it by herself
      }
      continue;
    }
    bool near = distXZ(c.pos, g.tr.pos) < 95.f || g.nearestPlayerDist(c.pos) < 95.f;
    if (!near && !crossing(c)) continue;
    // where to go
    switch (c.st) {
      case CowSt::Graze:
        if (c.stT > 7.f + (c.seed % 5)) { c.stT = 0; c.goal = c.home + v3(g.rng.range(-3.5f, 3.5f), 0, g.rng.range(-3.5f, 3.5f)); if (g.world.pointInObstacle(c.goal, 1.2f)) c.goal = c.home; }
        if (c.mooCd <= 0 && g.rng.chance(dt * 0.02f) && g.nearestHumanDist(c.pos) < 30.f) cowMoo(g, c, 0.55f);
        break;
      case CowSt::ToRoad:
        if (distXZ(c.pos, c.goal) < 0.4f || c.stT > 9.f) { c.st = CowSt::Block; c.stT = 0; c.yaw = R.yawAt(g.tr.s) + PI_F + g.rng.range(-0.9f, 0.9f); }
        break;
      case CowSt::Block:
        {   // she stands there chewing; her patience runs while she is holding the truck up (or once the truck has gone by)
          float ahead = R.project(c.pos, g.tr.s) - g.tr.s;
          if (ahead < 20.f) c.blockT += dt;
          if (c.mooCd <= 0 && g.rng.chance(dt * (ahead < 20.f ? 0.6f : 0.1f))) cowMoo(g, c, 0.8f);
        }
        if (c.blockT > 6.5f || c.stT > 32.f) { cowLeave(g, c, false); g.pop("*wanders off*", c.pos + v3(0, 2.6f, 0), Color{230, 230, 230, 255}, 0.9f); }
        break;
      case CowSt::Trot: case CowSt::Home:
        if (distXZ(c.pos, c.goal) < 0.6f || c.stT > 14.f) { c.st = CowSt::Graze; c.stT = 0; c.home = c.pos; c.goal = c.pos; }
        break;
    }
    if (crossing(c) && (F.crossT > 45.f || F.blockRun > 6.5f)) cowLeave(g, c, false);   // never hold the truck for long
    any |= crossing(c);
    // move
    V3 to = flat(c.goal - c.pos); float d = lenXZ(to);
    float sp = cowSpeed(c);
    if (c.st == CowSt::Home && c.stT < 3.f) sp = 2.4f;   // off the lane briskly, then the slow amble
    float want = 0;
    if (d > 0.3f && c.st != CowSt::Block) {
      float wantYaw = yawFromDir(to.x, to.z);
      c.yaw = lerpAngle(c.yaw, wantYaw, dampT(c.st == CowSt::Trot ? 6.f : 2.5f, dt));
      float face = std::cos(angDiff(c.yaw, wantYaw));
      want = sp * sat(face) * sat(d / 0.8f);
    }
    c.gait = approach(c.gait, want, 3.f * dt);
    c.pos = c.pos + fwdFromYaw(c.yaw) * (c.gait * dt) + c.vel * dt;
    c.vel = c.vel * std::exp(-3.5f * dt);
    c.walk += c.gait * dt * 2.2f;
    c.head = approach(c.head, c.st == CowSt::Graze && c.gait < 0.2f && std::fmod(c.t + c.seed, 9.f) < 6.f ? 0.f : 1.f, dt * 1.5f);
    if (c.st != CowSt::Graze) c.head = std::max(c.head, 0.6f);
    g.world.resolveCircle(c.pos, kCowR * 0.8f);
    c.pos.y = 0;
    // the truck nudges cows aside (never hurts them)
    V3 push;
    if (distXZ(c.pos, g.tr.pos) < 8.f && g.truckSolidHit(c.pos, kCowR, &push)) {
      c.pos = c.pos + flat(push);
      if (std::fabs(g.tr.speed) > 1.5f && c.shoveCd <= 0) { c.vel = c.vel + normXZ(push) * 4.f; cowMoo(g, c); g.pop("MOO!", c.pos + v3(0, 2.6f, 0), kYellow, 1.1f); c.shoveCd = 1.5f; if (crossing(c)) cowLeave(g, c, true); }
    }
    // the crew walks into cows: a cow is big and solid, but a good shove moves her
    for (Player& p : g.pl) {
      if (!p.joined || p.seat != Seat::None || p.pos.y > 1.2f) continue;
      V3 dd = flat(c.pos - p.pos); float dl = lenXZ(dd), rr = kCowR + tune::PLAYER_RADIUS;
      if (dl >= rr || dl < 1e-4f) continue;
      V3 n = dd * (1.f / dl);
      float into = p.vel.x * n.x + p.vel.z * n.z;
      p.pos = p.pos - n * (rr - dl);
      if (into > 1.2f && c.shoveCd <= 0 && (p.st == PState::Walk || p.st == PState::Dive)) {
        c.shoveCd = 0.9f; c.shoves++; F.shoves++;
        c.vel = c.vel + n * (p.st == PState::Dive ? 5.5f : 3.6f);
        cowMoo(g, c);
        static const char* words[] = {"MOOOVE?!", "HOOF!", "EXCUSE MOO!", "MOO-RUDE!", "*chews*"};
        g.pop(words[g.rng.i(5)], c.pos + v3(0, 2.6f, 0), kYellow, 1.1f);
        g.fx(FxKind::Dust, c.pos, 5, v3(0, 1, 0), Color{170, 140, 100, 255});
        p.squash = 0.3f;
        if (crossing(c) && (c.shoves >= 2 || !c.stubborn)) { cowLeave(g, c, true, (R.latOf(c.pos, R.project(c.pos, g.tr.s)) >= 0) ? 1 : -1); F.shooed++; c.hop = 1.f; }
        else if (crossing(c)) c.hop = 0.6f;
      }
    }
  }
  if (any) F.crossT += dt; else F.crossT = 0;
}

static void updateTruckCap(Game& g, float dt) {
  FarmSim& F = g.plc.farm;
  const Route& R = g.world.route;
  float cap = 1e9f;
  for (const Cow& c : F.cows) {
    if (!crossing(c)) continue;
    float s = R.project(c.pos, g.tr.s), ahead = s - g.tr.s;
    float lat = std::fabs(R.latOf(c.pos, s));
    if (c.st == CowSt::ToRoad) { float gs = R.project(c.goal, g.tr.s); if (lat < 11.f) ahead = std::min(ahead, gs - g.tr.s); else continue; }
    else if (lat > 5.8f) continue;
    if (ahead < 1.5f || ahead > 32.f) continue;
    cap = std::min(cap, std::max(0.f, (ahead - 8.5f) * 0.55f));
  }
  F.cap = cap;
  F.blocking = cap < 0.3f;
  if (F.blocking && g.tr.ap == Ap::Drive) g.tr.waitHold = std::max(g.tr.waitHold, 1.f);   // waiting for a cow is not being stuck
  if (F.blocking && std::fabs(g.tr.speed) < 0.4f) { F.blockRun += dt; F.maxBlock = std::max(F.maxBlock, F.blockRun); } else F.blockRun = 0;
}

static void updateHens(Game& g, float dt) {
  FarmSim& F = g.plc.farm;
  F.henCd = std::max(0.f, F.henCd - dt);
  for (Chicken& h : F.hens) {
    h.t += dt;
    if (bool landed; animalAloft(g, h, dt, 2.05f, landed)) { h.flap = 1.f; h.scare = 0; if (landed) { h.home = h.pos; const Route& R = g.world.route; const float s = R.project(h.pos), lat = R.latOf(h.pos, s); if (std::fabs(lat) < 9.f) h.home = R.posAt(s, lat < 0 ? -9.f : 9.f); g.sfx(Sfx::Cluck, h.pos, 1.3f, 0.8f); } continue; }
    if (g.nearestPlayerDist(h.pos) > 70.f && distXZ(h.pos, g.tr.pos) > 70.f) continue;
    h.peck = std::max(0.f, h.peck - dt * 3.f); h.flap = std::max(0.f, h.flap - dt * 2.f); h.scare = std::max(0.f, h.scare - dt);
    // somebody runs through: flap, cluck, scatter
    V3 threat{}; bool scared = false;
    for (const Player& p : g.pl) if (p.joined && p.seat == Seat::None && distXZ(p.pos, h.pos) < 2.4f && lenXZ(p.vel) > 1.5f) { threat = p.pos; scared = true; }
    if (distXZ(g.tr.pos, h.pos) < 5.5f && std::fabs(g.tr.speed) > 0.5f) { threat = g.tr.pos; scared = true; }
    if (scared && h.scare <= 0.3f) {
      V3 away = normXZ(flat(h.pos - threat) + v3(g.rng.range(-0.4f, 0.4f), 0, g.rng.range(-0.4f, 0.4f)));
      h.vel = away * g.rng.range(4.f, 5.5f); h.scare = 1.2f; h.flap = 1.f; h.hopY = 0.9f;
      if (F.henCd <= 0) { g.sfx(Sfx::Cluck, h.pos, 0.9f + g.rng.f() * 0.4f, 0.9f); F.henCd = 0.35f; g.fx(FxKind::Feather, h.pos + v3(0, 0.5f, 0), 3, v3(0, 1.5f, 0)); }
    }
    if (h.scare > 0) {
      h.yaw = lerpAngle(h.yaw, yawFromDir(h.vel.x, h.vel.z), dampT(12.f, dt));
    } else {
      h.wander -= dt;
      if (h.wander <= 0) {
        h.wander = g.rng.range(1.f, 3.5f);
        if (g.rng.chance(0.45f)) h.peck = 1.f;
        else { V3 to = flat(h.home - h.pos); V3 dir = lenXZ(to) > 2.5f ? normXZ(to) : fwdFromYaw(g.rng.f() * TAU_F); h.vel = dir * g.rng.range(0.6f, 1.3f); }
      }
      if (h.peck > 0) h.vel = h.vel * std::exp(-10.f * dt);
      if (lenXZ(h.vel) > 0.2f) h.yaw = lerpAngle(h.yaw, yawFromDir(h.vel.x, h.vel.z), dampT(8.f, dt));
      if (g.rng.chance(dt * 0.05f) && F.henCd <= 0 && g.nearestHumanDist(h.pos) < 14.f) { g.sfx(Sfx::Cluck, h.pos, 1.f + g.rng.f() * 0.3f, 0.4f); F.henCd = 1.f; }
    }
    h.pos = h.pos + h.vel * dt;
    h.vel = h.vel * std::exp(-(h.scare > 0 ? 1.5f : 2.5f) * dt);
    h.hopY = std::max(0.f, h.hopY - dt * 1.4f);
    g.world.resolveCircle(h.pos, 0.25f);
    // stay off the lane: back toward the yard
    const Route& R = g.world.route;
    float s = R.project(h.pos, R.project(h.home)), lat = R.latOf(h.pos, s), hl = R.latOf(h.home, R.project(h.home));
    if (lat * hl < 0 || std::fabs(lat) < 7.6f) { h.pos = R.posAt(s, (hl >= 0 ? 1.f : -1.f) * 7.6f); h.vel = h.vel * -0.5f; }
    if (distXZ(h.pos, h.home) > 12.f) h.vel = h.vel + normXZ(flat(h.home - h.pos)) * (2.f * dt);
    h.pos.y = 0;
  }
}

static void updateBales(Game& g, float dt) {
  FarmSim& F = g.plc.farm;
  const Route& R = g.world.route;
  for (BaleRoll& b : F.bales) {
    if (b.item < 0 || b.item >= (int)g.items.size()) { b.item = -1; continue; }
    Item& it = g.items[b.item];
    if (!it.alive || it.id != ItemId::HayBale) { b.item = -1; continue; }
    if (it.st == IState::Held || it.st == IState::Planted) { b.on = false; b.ang = 0; continue; }
    b.t += dt; b.hitCd = std::max(0.f, b.hitCd - dt); b.truckCd = std::max(0.f, b.truckCd - dt);
    float spd = lenXZ(it.vel);
    // the roll: the bale turns as far as it travels (radius 0.75), plus a wobble
    V3 fw = fwdFromYaw(it.yaw);
    float along = it.vel.x * fw.x + it.vel.z * fw.z;
    b.ang += along / 0.75f * dt;
    if (b.on) {
      float s = R.project(it.pos, g.tr.s);
      float lat = R.latOf(it.pos, s);
      V3 rt = rightOf(R.yawAt(s));
      float dirLat = b.dir.x * rt.x + b.dir.z * rt.z;
      if (b.t > 13.f || lat * dirLat > 17.f || g.outcome != Outcome::Running) b.on = false;
      else if (it.pos.y < 0.05f && b.truckCd <= 0) {
        float va = it.vel.x * b.dir.x + it.vel.z * b.dir.z;
        float target = 3.6f + 0.6f * std::sin(b.t * 2.3f + b.spin);
        it.vel = it.vel + b.dir * ((target - va) * 2.2f * dt);
        if (it.st == IState::Rest) it.st = IState::Fly;
        if (g.rng.chance(dt * 1.5f)) g.fx(FxKind::Leaf, it.pos + v3(0, 0.6f, 0), 2, v3(0, 1.2f, 0), kStraw, 0.6f);
        if (g.rng.chance(dt * 0.8f)) { it.vel.y = 2.2f; }   // bump over a clod
      }
    }
    if (spd < 1.2f) continue;
    // bonk the crew (a wobble; a real fall only when the game allows one)
    for (Player& p : g.pl) {
      if (!p.joined || p.seat != Seat::None || b.hitCd > 0 || p.st == PState::Tumble || p.st == PState::Fly) continue;
      if (distXZ(p.pos, it.pos) > 1.3f || p.pos.y > 1.4f) continue;
      V3 d = normXZ(it.vel);
      if (g.canFall(p) && g.rng.chance(0.3f)) g.tumble(p, 1.0f, d * 5.f + v3(0, 3.f, 0));
      else g.wobble(p, d * 6.f);
      static const char* words[] = {"HAY!", "BALED!", "STRAW-IKE!", "HAY THERE!"};
      g.pop(words[g.rng.i(4)], p.pos + v3(0, 2.6f, 0), kYellow, 1.2f);
      g.sfx(Sfx::Bonk, it.pos, 0.7f, 0.9f);
      g.fx(FxKind::Leaf, it.pos + v3(0, 0.8f, 0), 10, v3(0, 2.5f, 0), kStraw, 0.7f);
      it.vel = it.vel * -0.35f + v3(0, 2.5f, 0); it.squash = 0.4f;
      b.hitCd = 1.0f; F.baleHits++;
    }
    // bounce off the truck
    V3 push;
    if (b.truckCd <= 0 && distXZ(it.pos, g.tr.pos) < 8.f && it.pos.y < 3.f && g.truckSolidHit(it.pos, itemDef(it.id).r * 0.75f, &push)) {
      V3 n = normXZ(push); if (lenXZ(push) < 1e-4f) n = normXZ(flat(it.pos - g.tr.pos));
      float vn = it.vel.x * n.x + it.vel.z * n.z;
      if (vn < 0) it.vel = it.vel - n * (1.8f * vn);
      it.vel = it.vel + n * 1.5f + v3(0, 3.f, 0); it.st = IState::Fly; it.squash = 0.5f;
      it.pos = it.pos + push;
      g.tr.squash = std::min(1.f, g.tr.squash + 0.35f);
      g.sfx(Sfx::Boing, it.pos, 0.8f, 1.f); g.pop("BOING!", it.pos + v3(0, 2.4f, 0), kYellow, 1.2f);
      g.fx(FxKind::Leaf, it.pos + v3(0, 1.f, 0), 12, v3(0, 2.5f, 0), kStraw, 0.7f);
      b.truckCd = 1.5f; b.on = false; F.baleBounces++;
    }
  }
  F.bales.erase(std::remove_if(F.bales.begin(), F.bales.end(), [](const BaleRoll& b) { return b.item < 0; }), F.bales.end());
}

static const Patch* mudAt(const World& w, V3 p) {
  for (const Patch& q : w.patches) if (q.k == PatchKind::Mud && distXZ(q.c, p) < q.r * 0.92f) return &q;
  return nullptr;
}

static void updateMud(Game& g, float dt) {
  FarmSim& F = g.plc.farm;
  for (int i = 0; i < 2; i++) {
    Player& p = g.pl[i];
    F.mudFxCd[i] = std::max(0.f, F.mudFxCd[i] - dt);
    F.muddy[i] = std::max(0.f, F.muddy[i] - dt);
    if (!p.joined || p.seat != Seat::None || p.pos.y > 0.3f) continue;
    float sp = lenXZ(p.vel);
    bool in = mudAt(g.world, p.pos) != nullptr;
    if (in) {
      if (F.muddy[i] <= 0) g.sfx(Sfx::Squelch, p.pos, 0.8f + g.rng.f() * 0.3f, 0.7f);
      F.muddy[i] = 4.f;
      if (sp > 0.8f && F.mudFxCd[i] <= 0) { F.mudFxCd[i] = 0.22f; g.fx(FxKind::Goo, p.pos + v3(0, 0.2f, 0), 3, v3(0, 2.2f, 0), kMud, 0.6f); if (g.rng.chance(0.25f)) g.sfx(Sfx::Squelch, p.pos, 1.1f + g.rng.f() * 0.4f, 0.35f); }
    }
    if (F.muddy[i] > 0 && sp > 0.5f) {
      F.stepAcc[i] += sp * dt;
      if (F.stepAcc[i] > 0.62f) {
        F.stepAcc[i] = 0; F.stepSide[i] ^= 1;
        V3 rt = rightOf(p.yaw);
        Footprint fp; fp.pos = p.pos + rt * (F.stepSide[i] ? 0.17f : -0.17f); fp.yaw = p.yaw; fp.t = g.t; fp.side = F.stepSide[i];
        F.prints.push_back(fp);
        if (F.prints.size() > 140) F.prints.erase(F.prints.begin());
      }
    }
  }
  while (!F.prints.empty() && g.t - F.prints.front().t > 14.f) F.prints.erase(F.prints.begin());
  // the truck splashes through
  if (std::fabs(g.tr.speed) > 1.f && g.rng.chance(dt * 8.f)) {
    for (int s = -1; s <= 1; s += 2) { V3 w = g.truckLocal(v3(s * 1.2f, 0, -2.f)); if (mudAt(g.world, w)) g.fx(FxKind::Goo, w + v3(0, 0.3f, 0), 3, v3(s * 1.5f, 2.5f, 0), kMud, 0.7f); }
  }
}

void farmUpdate(Game& g, float dt) {
  FarmSim& F = g.plc.farm;
  F.t += dt;
  if (g.outcome != Outcome::Running) { F.cap = 1e9f; F.blocking = false; return; }
  // cows wander onto the lane now and then
  F.crossNext -= dt;
  if (F.crossNext <= 0 && F.crossT <= 0) {
    bool ok = (g.tr.ap == Ap::Drive || g.tr.ap == Ap::Park) && !g.tr.panic && g.cfg.chaos > 0.f;
    if (ok && g.tr.s > g.world.dumpS - 50.f) ok = false;
    if (ok) startCrossing(g); else F.crossNext = 3.f;
  }
  updateCows(g, dt);
  updateTruckCap(g, dt);
  updateHens(g, dt);
  // the wind: every wind gust (the director's or the farm's own) sends hay bales rolling across the lane
  bool newGust = g.windT > 0 && F.lastWindT <= 0;
  F.lastWindT = g.windT;
  if (newGust) rollBales(g, v3(g.windX, 0, g.windZ), false);
  F.gustNext -= dt;
  if (F.gustNext <= 0) {
    if (g.windT <= 0 && g.cfg.chaos > 0.f && g.tr.s < g.world.dumpS - 40.f) {
      V3 rt = rightOf(g.world.route.yawAt(g.tr.s)) * g.rng.sign();
      g.windX = rt.x * 10.f; g.windZ = rt.z * 10.f; g.windT = 4.5f; F.lastWindT = g.windT;
      g.fx(FxKind::Leaf, g.tr.pos + v3(0, 2, 0), 40, v3(g.windX, 2, g.windZ), Color{230, 140, 50, 255});
      rollBales(g, v3(g.windX, 0, g.windZ), true);
      F.gustNext = g.rng.range(55.f, 85.f);
    } else F.gustNext = 4.f;
  }
  updateBales(g, dt);
  updateMud(g, dt);
}

float farmDrag(const Game& g, V3 p) { return mudAt(g.world, p) ? 0.6f : 1.f; }
float farmSlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }
float farmTruckCap(const Game& g, float want) { return std::min(want, g.plc.farm.cap); }

void farmHonk(Game& g, int by) {
  FarmSim& F = g.plc.farm;
  for (Cow& c : F.cows) {
    if (distXZ(c.pos, g.tr.pos) > (crossing(c) ? 48.f : 32.f)) continue;
    if (!crossing(c)) { if (distXZ(c.pos, g.tr.pos) < 18.f) { c.head = 1.f; if (c.mooCd <= 0) cowMoo(g, c, 0.6f); } continue; }
    if (by < 0) { if (c.mooCd <= 0) { cowMoo(g, c, 0.8f); g.pop("MOO.", c.pos + v3(0, 2.8f, 0), kYellow, 1.f); } continue; }   // Gary's own toot: she answers, she stays
    c.honks++;
    cowMoo(g, c);
    if (c.stubborn && c.honks == 1) {
      static const char* words[] = {"MOO?!", "...MOO.", "*keeps chewing*", "NOPE-MOO"};
      g.pop(words[g.rng.i(4)], c.pos + v3(0, 2.8f, 0), kYellow, 1.2f);
      c.hop = 0.4f;
      if (by >= 0 && g.garyCd <= 0) { g.say(100, "She's stubborn. Honk again!", 2.6f, true); g.garyCd = 2.5f; }
    } else {
      g.pop("MOOOO!", c.pos + v3(0, 2.8f, 0), kYellow, 1.3f);
      g.fx(FxKind::Dust, c.pos, 6, v3(0, 1, 0), Color{170, 140, 100, 255});
      cowLeave(g, c, true); F.shooed++;
    }
  }
  for (Chicken& h : F.hens) if (distXZ(h.pos, g.tr.pos) < 12.f && h.scare <= 0) { h.scare = 1.f; h.flap = 1.f; h.hopY = 0.9f; h.vel = normXZ(flat(h.pos - g.tr.pos)) * 3.5f; }
}

void farmEventWeights(const Game& g, float* w) {
  (void)g;
  w[16] = 3.5f;   // wind gust: the bales roll
  w[4] = 2.5f;    // the goose fits a farm
  w[5] = 0.f;     // no hydrants on a country lane
  w[13] = 0.3f;   // gulls are far from the sea
  w[9] = 0.6f;
}

bool farmYardItem(const Game& g, Rng& r, ItemId& out) {
  (void)g;
  if (!r.chance(0.5f)) return false;
  struct E { ItemId id; float w; };
  static const E kE[] = {{ItemId::Pumpkin, 4.f}, {ItemId::MilkChurn, 3.f}, {ItemId::HayBale, 1.6f}, {ItemId::Scarecrow, 1.4f}, {ItemId::Wheelbarrow, 2.f}, {ItemId::Barrel, 0.8f}, {ItemId::Skeleton, 0.4f}};
  float tot = 0; for (const E& e : kE) tot += e.w;
  float x = r.f() * tot;
  for (const E& e : kE) { x -= e.w; if (x <= 0) { out = e.id; return true; } }
  out = ItemId::Pumpkin; return true;
}

float farmSetPieceMul(const Game& g, int kind) {
  (void)g;
  switch ((SpKind)kind) {
    case SpKind::Duck: return 0.7f; case SpKind::Washer: return 0.6f; case SpKind::Burp: return 0.8f; case SpKind::Trampoline: return 1.3f;
    case SpKind::Magnet: return 1.f; case SpKind::IceVan: return 0.6f; default: return 1.f;
  }
}

void farmFed(Game& g, const Item& it, int by) {
  FarmSim& F = g.plc.farm;
  V3 at = g.hopperPos();
  if (it.id == ItemId::HayBale) {
    F.balesFed++;
    g.fx(FxKind::Leaf, at + v3(0, 1.5f, 0), 30, v3(0, 5, 0), kStraw, 0.8f);
    static const char* lines[] = {"Hay-CHOO! Bless me.", "Mmm, crunchy. Like breakfast cereal.", "I am now 40 percent cow."};
    if (g.garyCd <= 0) { g.say(100, lines[g.rng.i(3)], 2.8f, true); g.garyCd = 3.f; }
  } else if (it.id == ItemId::MilkChurn) {
    g.fx(FxKind::Water, at + v3(0, 1.5f, 0), 14, v3(0, 4, 0), Color{250, 250, 245, 255});
  }
  (void)by;
}

bool farmYard(Game& g, int li) {
  World& w = g.world;
  const Lot& L = w.lots[li];
  const Route& R = w.route;
  // a farm mailbox on its post by the lane
  V3 mp = R.posAt(L.s + 5.2f, L.side * 7.0f);
  int k = g.spawnItem(ItemId::Mailbox, mp, v3(), li); g.items[k].st = IState::Planted; g.items[k].yaw = L.yaw;
  // split-rail fences on both sides of the yard (the front stays open to the lane)
  for (int sd = -1; sd <= 1; sd += 2) for (int j = 0; j < 2; j++) {
    float s = L.s + sd * (L.hw + 2.6f);
    V3 fp = R.posAt(s, L.side * (10.2f + j * 3.9f));
    if (!w.pointInObstacle(fp, 0.3f) && !nearStop(w, fp, 3.f)) w.addProp(PropKind::Rail, fp, 0.f, 1.f, Color{150, 116, 82, 255}, (li + j) % 4 == 0 ? 1 : 0, R.yawAt(s));
  }
  // farm things by the gate
  float r = g.rng.f();
  if (r < 0.4f) {
    for (int c = 0; c < 2; c++) { V3 p = R.posAt(L.s + 3.2f + c * 0.85f, L.side * 8.5f); if (!w.pointInObstacle(p, 0.5f)) { int q = g.spawnItem(ItemId::MilkChurn, p, v3(), li); g.items[q].yaw = L.yaw + g.rng.range(-0.5f, 0.5f); } }
  } else if (r < 0.65f) {
    V3 p = R.posAt(L.s - 4.5f, L.side * 10.2f);
    if (!w.pointInObstacle(p, 1.1f)) { int q = g.spawnItem(ItemId::HayBale, p, v3(), li); g.items[q].yaw = L.yaw + PI_F * 0.5f; }
  }
  if (g.rng.chance(0.25f)) {
    V3 p = R.posAt(L.s + g.rng.range(-4.f, 4.f), L.side * 12.6f);
    if (!w.pointInObstacle(p, 0.7f)) { int q = g.spawnItem(ItemId::Scarecrow, p, v3(), li); g.items[q].st = IState::Planted; g.items[q].yaw = L.yaw; }
  }
  return true;
}

}  // namespace cc
