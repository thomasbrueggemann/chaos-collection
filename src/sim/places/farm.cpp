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
      V3 tp = toWorld(v3(-sx * 0.55f, 0, l.hd + 3.2f), l.center, l.yaw);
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

void farmInit(Game& g) { (void)g; }
void farmUpdate(Game& g, float dt) { g.plc.farm.t += dt; }
float farmDrag(const Game& g, V3 p) { (void)g; (void)p; return 1.f; }
float farmSlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }
float farmTruckCap(const Game& g, float want) { (void)g; return want; }
void farmHonk(Game& g, int by) { (void)g; (void)by; }
void farmEventWeights(const Game& g, float* w) { (void)g; w[5] = 0.f; }
bool farmYardItem(const Game& g, Rng& r, ItemId& out) { (void)g; (void)r; (void)out; return false; }
float farmSetPieceMul(const Game& g, int kind) { (void)g; (void)kind; return 1.f; }
void farmFed(Game& g, const Item& it, int by) { (void)g; (void)it; (void)by; }
bool farmYard(Game& g, int lot) { (void)g; (void)lot; return false; }

}  // namespace cc
