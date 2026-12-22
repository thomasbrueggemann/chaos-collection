// Beach place (Seagull Bay): world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
// The tide is the main mechanic (see beach.hpp); gulls that pinch light things, sand that slows you down, and a beach full of stuff.
#include "sim/game.hpp"

namespace cc {

// ---------------------------------------------------------------------------------------------------------------- geometry
float beachSeaLat(const Game& g, V3 p, float* sOut, float hint) {
  const World& w = g.world;
  float s = w.route.project(p, hint);
  if (sOut) *sOut = s;
  return w.route.latOf(p, s) * (float)(w.seaSide ? w.seaSide : 1);
}

// how far the water comes at s (0..1 of the wave's reach): the wave is a long tongue that tapers at both ends
static float waveShape(const BeachSim& b, float s) {
  if (b.s1 <= b.s0 || s < b.s0 || s > b.s1) return 0.f;
  return smooth(clampf(std::min(s - b.s0, b.s1 - s) / 16.f, 0.f, 1.f));
}

float beachFront(const Game& g, float s) {
  const BeachSim& b = g.plc.beach;
  const float shore = g.world.seaLat;
  if (b.reach <= 0.f) return shore + 0.6f;
  float k = b.reach * waveShape(b, s);
  if (k <= 0.f) return shore + 0.6f;
  float wig = 1.5f * std::sin(s * 0.17f + 1.3f) + 0.9f * std::sin(s * 0.43f + b.t * 1.1f) + 0.5f * std::sin(s * 1.07f - b.t * 2.3f);
  return lerpf(shore + 0.6f, b.far + wig * (0.4f + 0.6f * k), k);
}

float beachDepth(const Game& g, V3 p) {
  if (g.world.place != Place::Beach || g.world.seaSide == 0) return 0.f;
  const BeachSim& b = g.plc.beach;
  if (b.reach <= 0.f) return 0.f;
  float s; float L = beachSeaLat(g, p, &s);
  if (s < b.s0 - 2.f || s > b.s1 + 2.f) return 0.f;
  float f = beachFront(g, s);
  if (L <= f) return 0.f;
  return clampf((L - f) / 2.5f, 0.f, 1.f) * (0.35f + 0.65f * b.reach);
}

// ---------------------------------------------------------------------------------------------------------------- dressing
static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

enum BeachDecoVar { BD_CASTLE, BD_BUCKET, BD_TOWELS, BD_SURFRACK, BD_FENCE, BD_SHELLS, BD_FLIPFLOP, BD_SHOWER, BD_SEAWEED, BD_BUOY, BD_SIGN, BD_NET, BD_GRASS };

void dressBeach(World& w, Rng& rng) {
  const Route& R = w.route;
  const int sd = w.seaSide ? w.seaSide : 1;
  auto at = [&](float s, float L) { return R.posAt(s, (float)sd * L); };
  auto toRoad = [&](float s) { V3 tr = rightOf(R.yawAt(s)) * (float)(-sd); return yawFromDir(tr.x, tr.z); };   // facing the road from the sea side
  auto toSea = [&](float s) { V3 tr = rightOf(R.yawAt(s)) * (float)sd; return yawFromDir(tr.x, tr.z); };
  const float end = w.dumpS - 12.f;

  // ---- colours: pastel seaside houses with white trim, striped bathing huts ----
  static const Color hw[] = {{168, 222, 214, 255}, {176, 210, 240, 255}, {250, 196, 186, 255}, {252, 232, 160, 255}, {214, 196, 236, 255}, {246, 244, 236, 255}, {190, 232, 190, 255}};
  static const Color hr[] = {{70, 120, 170, 255}, {196, 104, 74, 255}, {96, 120, 140, 255}, {222, 196, 150, 255}, {72, 150, 150, 255}};
  static const Color hd[] = {{40, 80, 150, 255}, {30, 140, 150, 255}, {235, 105, 95, 255}, {250, 196, 60, 255}, {60, 110, 200, 255}};
  static const Color stripe[] = {{226, 60, 60, 255}, {50, 120, 210, 255}, {40, 170, 160, 255}, {250, 190, 40, 255}, {240, 110, 160, 255}, {90, 180, 90, 255}, {255, 140, 50, 255}};
  int hutN = 0;
  for (Lot& l : w.lots) {
    if (l.kind == LotKind::Hut) {
      const int k = (hutN * 3 + rng.i(2)) % 7; hutN++;
      l.wall = stripe[k]; l.door = stripe[(k + 3) % 7]; l.roof = rng.chance(0.5f) ? C(246, 244, 238) : stripe[(k + 2) % 7]; l.trim = C(250, 250, 246);
      l.sign = hutN;   // its number
    } else {
      l.wall = hw[rng.i(7)]; l.roof = hr[rng.i(5)]; l.door = hd[rng.i(5)]; l.trim = C(252, 252, 250);
      if (l.style == 1 && rng.chance(0.7f)) l.style = 0;    // few brick towers by the sea
    }
  }

  // ---- what does not belong on a beach ----
  w.removePropsIf([&](const Prop& p) {
    if (p.kind != PropKind::Flowers && p.kind != PropKind::Bush && p.kind != PropKind::Rock) return false;
    float s = R.project(p.pos); float L = R.latOf(p.pos, s) * (float)sd;
    return L > 6.f || p.kind == PropKind::Bush;
  });

  // ---- the pier: from the sand far out over the water, between two rows of huts ----
  auto spotFree = [&](V3 p, float m) { return !w.pointInObstacle(p, m); };
  float pierS = -1;
  if (!w.stops.empty()) {
    int k = std::clamp((int)w.stops.size() / 2 - 1 + rng.irange(0, 1), 0, (int)w.stops.size() - 1);
    pierS = w.stops[k].s + 1.f + tune::STOP_LENGTH * 0.5f;
    if (pierS > end - 10.f) pierS = -1;
  }
  if (pierS > 0) {
    float y = toSea(pierS);
    w.addProp(PropKind::Pier, at(pierS, 19.6f), 0, 1, C(150, 112, 80), 0, y);
    V3 c = at(pierS, 21.2f);
    w.obstacles.push_back({c, 2.4f, 1.9f, y, false, 0, -1});   // the steps up onto it
  }

  // ---- ice-cream kiosks and lifeguard towers in the gaps between the huts ----
  std::vector<float> gaps;
  for (size_t k = 0; k < w.stops.size(); k++) { float s = w.stops[k].s + 1.f + tune::STOP_LENGTH * 0.5f; if (s < end - 6.f && std::fabs(s - pierS) > 5.f) gaps.push_back(s); }
  if (!gaps.empty()) {
    int a = rng.i((int)std::max<size_t>(1, gaps.size() / 2)), b2 = (int)gaps.size() / 2 + rng.i((int)std::max<size_t>(1, gaps.size() - gaps.size() / 2));
    for (int gi : {a, b2}) {
      if (gi < 0 || gi >= (int)gaps.size()) continue;
      float s = gaps[gi]; V3 p = at(s, 14.3f);
      if (!spotFree(p, 2.2f)) continue;
      w.addProp(PropKind::Kiosk, p, 1.9f, 1, gi == a ? C(255, 150, 190) : C(120, 200, 235), gi == a ? 0 : 1, toRoad(s));
      gaps[gi] = -1;
    }
    int nl = 0;
    for (int tries = 0; tries < 12 && nl < 3; tries++) {
      float s = gaps[rng.i((int)gaps.size())];
      if (s < 0) continue;
      V3 p = at(s + rng.range(-2.f, 2.f), 20.f);
      if (!spotFree(p, 2.4f)) continue;
      w.addProp(PropKind::Lifeguard, p, 1.1f, 1, C(230, 60, 55), nl, toRoad(s));
      w.addProp(PropKind::BeachDeco, at(s + 3.2f, 19.4f), 0.2f, 1, C(240, 70, 60), BD_BUOY, toRoad(s));
      for (float& q : gaps) if (q == s) q = -1;
      nl++;
    }
    for (float s : gaps) if (s > 0 && rng.chance(0.55f)) {   // a beach volleyball net in an open gap
      V3 p = at(s, 18.6f); if (!spotFree(p, 3.f)) continue;
      w.addProp(PropKind::BeachDeco, p, 0, 1, C(250, 250, 250), BD_NET, R.yawAt(s) + PI_F * 0.5f);
      break;
    }
  }

  // ---- the sand: palms, parasols, towels, windbreaks, deck chairs, boats, castles, shells, seaweed ----
  static const Color para[] = {{235, 70, 70, 255}, {60, 140, 230, 255}, {255, 200, 50, 255}, {40, 180, 150, 255}, {245, 120, 180, 255}, {255, 140, 40, 255}};
  for (float s = 6.f; s < end; s += rng.range(5.f, 8.5f)) {
    V3 p = at(s, rng.range(17.2f, 23.6f));
    if (!spotFree(p, 1.6f)) continue;
    if (rng.chance(0.82f)) {
      int v = rng.chance(0.3f) ? 1 : (rng.chance(0.35f) ? 2 : (rng.chance(0.4f) ? 3 : 0));
      w.addProp(PropKind::Parasol, p, 0.3f, rng.range(0.9f, 1.1f), para[rng.i(6)], v, toRoad(s) + rng.range(-0.7f, 0.7f));
      if (rng.chance(0.35f)) w.addProp(PropKind::BeachDeco, p + rightOf(R.yawAt(s)) * (float)(-sd) * 1.6f + fwdFromYaw(R.yawAt(s)) * 1.3f, 0, 1, para[rng.i(6)], BD_FLIPFLOP, rng.f() * TAU_F);
    }
  }
  for (float s = 14.f; s < end; s += rng.range(18.f, 30.f)) {
    V3 p = at(s, rng.range(22.4f, 24.6f));
    if (!spotFree(p, 2.6f)) continue;
    static const Color boat[] = {{235, 235, 230, 255}, {60, 120, 200, 255}, {220, 80, 60, 255}, {250, 200, 60, 255}, {50, 160, 120, 255}};
    w.addProp(PropKind::Boat, p, 1.1f, 1, boat[rng.i(5)], rng.i(3), toSea(s) + rng.range(-0.9f, 0.9f));
  }
  for (float s = 10.f; s < end; s += rng.range(16.f, 26.f)) {
    int n = rng.irange(1, 3);
    for (int k = 0; k < n; k++) {
      V3 p = at(s + rng.range(-3.f, 3.f), rng.range(16.6f, 20.5f));
      if (!spotFree(p, 1.2f)) continue;
      w.addProp(PropKind::Palm, p, 0.45f, rng.range(0.95f, 1.35f), C(70, 170, 80), rng.i(3), rng.f() * TAU_F);
    }
  }
  for (float s = 8.f; s < end; s += rng.range(7.f, 13.f)) {
    if (rng.chance(0.55f)) {
      V3 p = at(s, rng.range(17.f, 24.2f));
      if (spotFree(p, 1.2f)) {
        w.addProp(PropKind::BeachDeco, p, 0, rng.range(0.8f, 1.25f), C(222, 196, 140), BD_CASTLE, rng.f() * TAU_F);
        if (rng.chance(0.7f)) w.addProp(PropKind::BeachDeco, p + V3{rng.range(-1.4f, 1.4f), 0, rng.range(-1.4f, 1.4f)}, 0, 1, para[rng.i(6)], BD_BUCKET, rng.f() * TAU_F);
      }
    }
    for (int k = 0, n = rng.irange(1, 3); k < n; k++) { V3 p = at(s + rng.range(-5.f, 5.f), rng.range(19.f, 25.2f)); if (spotFree(p, 0.6f)) w.addProp(PropKind::BeachDeco, p, 0, rng.range(0.8f, 1.2f), C(255, 140, 90), BD_SHELLS, rng.f() * TAU_F); }
    for (int k = 0, n = rng.irange(1, 2); k < n; k++) w.addProp(PropKind::BeachDeco, at(s + rng.range(-5.f, 5.f), rng.range(24.4f, 25.6f)), 0, rng.range(0.8f, 1.3f), C(70, 110, 50), BD_SEAWEED, rng.f() * TAU_F);
  }
  // dune grass along the edge of the promenade, and signs
  for (float s = 4.f; s < end; s += rng.range(2.5f, 5.f)) {
    V3 p = at(s, rng.range(7.6f, 9.4f));
    if (!spotFree(p, 0.5f)) continue;
    w.addProp(PropKind::BeachDeco, p, 0, rng.range(0.8f, 1.3f), C(150, 170, 80), BD_GRASS, rng.f() * TAU_F);
  }
  int signN = 0;
  for (float s = 24.f; s < end; s += rng.range(55.f, 75.f)) {
    V3 p = at(s, 7.7f);
    if (!spotFree(p, 1.0f)) continue;
    w.addProp(PropKind::BeachDeco, p, 0.15f, 1, C(250, 250, 245), BD_SIGN + 16 * (signN++ % 4), toRoad(s));
  }

  // ---- the land side: beachy front yards (driftwood fences, towels on the line, surfboards by the wall, outdoor showers) ----
  for (const Lot& l : w.lots) {
    if (l.kind != LotKind::House) continue;
    float ry = R.yawAt(l.s);
    for (float a = -5.6f; a <= 5.6f; a += 2.2f) {
      if (std::fabs(a) < 1.6f) continue;     // the path
      V3 p = R.posAt(l.s + a, (float)l.side * 8.7f);
      if (!spotFree(p, 0.35f)) continue;
      w.addProp(PropKind::BeachDeco, p, 0, 1, C(186, 168, 140), BD_FENCE, ry + rng.range(-0.06f, 0.06f));
    }
    auto hb = [&](V3 q) { return toWorld(q, V3{l.center.x, 0, l.center.z}, l.yaw); };
    int k = rng.i(4);
    if (k == 0 || k == 3) w.addProp(PropKind::BeachDeco, hb(V3{(rng.chance(0.5f) ? -1.f : 1.f) * (l.hw + 1.9f), 0, l.hd - 0.8f}), 0, 1, para[rng.i(6)], BD_TOWELS, l.yaw + PI_F * 0.5f);
    if (k == 1 || k == 3) w.addProp(PropKind::BeachDeco, hb(V3{-(l.hw + 0.55f), 0, l.hd - 1.4f}), 0, 1, para[rng.i(6)], BD_SURFRACK, l.yaw - PI_F * 0.5f);
    if (k == 2) w.addProp(PropKind::BeachDeco, hb(V3{l.hw + 1.0f, 0, l.hd - 0.4f}), 0, 1, C(80, 160, 210), BD_SHOWER, l.yaw);
    if (rng.chance(0.6f)) w.addProp(PropKind::BeachDeco, hb(V3{rng.range(-l.hw, l.hw) * 0.7f, 0, l.hd + 2.6f}), 0, 1, para[rng.i(6)], BD_FLIPFLOP, rng.f() * TAU_F);
  }
}

// ---------------------------------------------------------------------------------------------------------------- gameplay
static V3 landward(const Game& g, float s) { return rightOf(g.world.route.yawAt(s)) * (float)(-g.world.seaSide); }

void beachInit(Game& g) {
  BeachSim& b = g.plc.beach;
  b.rng.reseed(g.cfg.seed * 6151u + (uint64_t)g.cfg.shift * 31u + 7u);
  b.next = b.rng.range(52.f, 60.f);
  if (const char* e = std::getenv("CC_BEACH_WAVE")) b.next = (float)std::atof(e);   // developer knob: seconds to the first wave
  b.thiefNext = b.rng.range(38.f, 52.f);
  b.whale = BeachWhale{};
  b.whale.wave = b.rng.chance(0.5f) ? 2 : 3;     // the second or third wave brings the whale
  b.whale.blinkT = b.rng.range(1.5f, 3.f);
  if (const char* e = std::getenv("CC_BEACH_WHALE")) { b.next = (float)std::atof(e); b.whale.wave = 1; }   // developer knob: the whale comes with the first wave, at this many seconds
  World& w = g.world;
  if (w.seaSide == 0) return;
  // the bathing-hut people stand in front of their huts, not inside them
  for (Resident& r : g.res) {
    if (r.lot < 0 || r.lot >= (int)w.lots.size()) continue;
    const Lot& l = w.lots[r.lot];
    if (l.kind != LotKind::Hut) continue;
    float lat = std::fabs(w.route.latOf(l.center, l.s));
    V3 p = w.route.posAt(l.s + b.rng.range(-0.8f, 0.8f), (float)l.side * (lat - l.hd - 1.0f));
    if (r.st == ResState::Idle || r.kind == ResKind::Bathrobe || r.kind == ResKind::Binocular || r.kind == ResKind::Grandma) { r.pos = p; r.home = p; }
  }
}

// the stretch of beach the next wave covers: around the crew, so both cameras see it
static void pickStretch(Game& g) {
  BeachSim& b = g.plc.beach;
  const Route& R = g.world.route;
  float lo = 1e9f, hi = -1e9f;
  for (const Player& p : g.pl) if (p.joined && p.ctl != Ctl::Away) { float s = R.project(p.pos); lo = std::min(lo, s); hi = std::max(hi, s); }
  if (lo > hi) lo = hi = g.tr.s;
  lo = std::min(lo, g.tr.s); hi = std::max(hi, g.tr.s);
  if (hi - lo > 90.f) { float c = (g.tr.s + (lo + hi) * 0.5f) * 0.5f; lo = c - 45.f; hi = c + 45.f; }
  b.s0 = std::max(-10.f, lo - 34.f); b.s1 = std::min(g.world.dumpS - 4.f, hi + 34.f);
  if (b.s1 - b.s0 < 50.f) b.s0 = std::max(-10.f, b.s1 - 50.f);
  b.far = b.rng.range(-0.6f, 0.8f);
}

static const char* kWaveLines[] = {
  "WAVE! Hold on to your bins!", "Big wave! Everything floats. Even Dave.", "Here comes the sea! I'm waterproof. Mostly.",
  "Wave incoming! Grab what washes up!", "Surf's up! Keep your feet dry. Or don't.", "The sea wants a cuddle. Brace!"};

static void washUp(Game& g, int n) {
  BeachSim& b = g.plc.beach;
  const Route& R = g.world.route;
  struct Wash { ItemId id; float w; const char* line; };
  static const Wash kWash[] = {
    {ItemId::BeachBall, 3.f, "A BEACH BALL WASHED UP!"}, {ItemId::Duck, 2.4f, "THE SEA SENT A RUBBER DUCK!"}, {ItemId::Bottle, 2.6f, "MESSAGE IN A BOTTLE!"},
    {ItemId::Crab, 2.2f, "A GRUMPY CRAB!"}, {ItemId::Surfboard, 1.4f, "A SURFBOARD! COWABUNGA!"}, {ItemId::Kayak, 0.9f, "A WHOLE KAYAK?!"},
    {ItemId::Umbrella, 0.9f, "SOMEBODY'S PARASOL!"}, {ItemId::Unicorn, 0.8f, "AN INFLATABLE UNICORN!"}, {ItemId::Lounger, 0.6f, "A SUN LOUNGER, FLOATING BY"},
    {ItemId::Pool, 0.5f, "A PADDLING POOL (FULL OF SEA)"}, {ItemId::Bowling, 0.35f, "A BOWLING BALL. FROM THE SEA?"}, {ItemId::Trophy, 0.3f, "SUNKEN TREASURE! (A TROPHY)"}};
  // near a human player if there is one in the stretch
  std::vector<float> near;
  for (const Player& p : g.pl) if (p.joined && p.ctl != Ctl::Away) { float s = R.project(p.pos); if (s > b.s0 + 6.f && s < b.s1 - 6.f) near.push_back(s); }
  if (near.empty()) near.push_back(clampf(g.tr.s, b.s0 + 8.f, b.s1 - 8.f));
  for (int k = 0; k < n; k++) {
    float tot = 0; for (const Wash& e : kWash) tot += e.w;
    float r = b.rng.f() * tot; int pick = 0;
    for (int i = 0; i < (int)(sizeof(kWash) / sizeof(kWash[0])); i++) { r -= kWash[i].w; if (r <= 0) { pick = i; break; } }
    const Wash& e = kWash[pick];
    for (int tries = 0; tries < 10; tries++) {
      float s = clampf(near[(size_t)k % near.size()] + b.rng.range(-9.f, 9.f), b.s0 + 6.f, b.s1 - 6.f);
      float L = b.rng.range(std::max(1.2f, b.far + 2.5f), 12.f);
      V3 p = R.posAt(s, (float)g.world.seaSide * L);
      if (g.world.pointInObstacle(p, itemDef(e.id).r + 0.4f)) continue;
      int i = g.spawnItem(e.id, p + v3(0, 0.6f, 0), landward(g, s) * 1.5f + v3(0, 3.5f, 0), -1);
      Item& it = g.items[i]; it.owned = false; it.bonus = true; it.spinY = b.rng.range(-3.f, 3.f);
      g.fx(FxKind::Water, p + v3(0, 0.4f, 0), 10, v3(0, 3, 0)); g.fx(FxKind::Foam, p, 4, v3(0, 0.5f, 0));
      g.pop(e.line, p + v3(0, 2.4f, 0), Color{120, 220, 255, 255}, 1.05f);
      g.sfx(Sfx::Splash, p, 1.2f + b.rng.f() * 0.2f, 0.7f);
      b.washed++;
      break;
    }
  }
}

// ---------------------------------------------------------------- the whale
// its pose at route progress s: the nose points up the beach and along the road (dir), so only its head reaches the road's edge
WhalePose beachWhalePose(const Game& g, float s, float dir, float lat) {
  const Route& R = g.world.route;
  WhalePose w;
  float ry = R.yawAt(s);
  V3 lw = rightOf(ry) * (float)(-g.world.seaSide), fw = fwdFromYaw(ry);
  const float a = 1.1f;
  V3 h = lw * std::cos(a) + fw * (std::sin(a) * dir);
  w.c = R.posAt(s, (float)g.world.seaSide * lat);
  w.yaw = yawFromDir(h.x, h.z);
  w.circ[0] = w.c + h * 2.9f; w.r[0] = 1.45f;     // head
  w.circ[1] = w.c + h * 0.2f; w.r[1] = 2.0f;      // middle
  w.circ[2] = w.c - h * 3.0f; w.r[2] = 1.3f;      // tail
  return w;
}
static constexpr float kWhaleLat = 7.1f;          // its head's blocking circle ends ~4.3 m from the road's middle: a lane stays free

static const char* kWhaleLines[] = {"Something BIG is coming. Bigger than me. Rude.", "That is not a normal wave. That wave has a FACE.",
  "Er. Is the sea... smiling at us?"};
static const char* kWhaleHello[] = {"A WHALE! On MY street! Hello, big fella!", "There is a whale. On the pavement. I need a lie down.",
  "Don't worry, the next wave takes it home. Say hi!"};
static const char* kWhaleBye[] = {"Bye bye, whale! Write to us!", "Off it goes! Best street visitor ever.", "Wave goodbye! It's waving back! With its BUM!"};

// where the whale could lie in the stretch the wave covers: clear of huts, palms, lamps, the truck's stops and the truck itself
static bool whaleSpot(Game& g, float& outS, float& outDir) {
  BeachSim& b = g.plc.beach;
  const World& w = g.world;
  // just ahead of the crew (the cameras look up the street), so everybody sees it arrive
  float aim = 0; int n = 0;
  for (const Player& p : g.pl) if (p.joined && p.ctl != Ctl::Away) { aim += w.route.project(p.pos); n++; }
  aim = n ? aim / (float)n + 14.f : g.tr.s + 24.f;
  float lo = std::max(b.s0 + 8.f, 6.f), hi = std::min(std::max(b.s1 - 8.f, aim + 14.f), w.dumpS - 26.f);   // (the wave stretches to it)
  float best = 1e9f; bool found = false;
  for (float s = std::floor(lo); s <= hi; s += 1.f) {
    // the truck must not be under it when it lands (it is waiting or still on its way: it crawls past at the next check)
    float ahead = s - g.tr.s;
    if (ahead > -12.f && ahead < 16.f) continue;     // (Gary stops and waits while it comes in: see beachTruckCap)
    bool bad = false;
    for (const Stop& st : w.stops) if (st.side == w.seaSide && std::fabs(st.s - s) < 13.f) bad = true;   // the truck pulls in toward a sea-side stop
    if (bad) continue;
    for (float dir : {1.f, -1.f}) {
      WhalePose q = beachWhalePose(g, s, dir, kWhaleLat);
      float pen = 0;
      for (int k = 0; k < 3; k++) if (w.pointInObstacle(q.circ[k], q.r[k] + 0.25f)) pen += 10.f;
      for (const Prop& pr : w.props) if (pr.kind == PropKind::Lamp || pr.kind == PropKind::Hydrant || pr.kind == PropKind::Sign || pr.kind == PropKind::Mailpost ||
            (pr.kind == PropKind::BeachDeco && (pr.variant % 16 == BD_SIGN || pr.variant % 16 == BD_BUOY || pr.variant % 16 == BD_SHOWER)))
        for (int k = 0; k < 4; k++) if (distXZ(pr.pos, k < 3 ? q.circ[k] : q.c + fwdFromYaw(q.yaw) * 4.6f) < (k < 3 ? q.r[k] : 1.1f) + 0.6f) pen += 10.f;   // (and its nose)
      if (pen >= 10.f) continue;
      for (const Item& it : g.items) if (it.alive && it.pinned >= 0 && distXZ(it.pos, q.c) < 6.f) pen += 2.f;   // bins stay where they are
      pen += std::fabs(s - aim) * 0.05f + (dir > 0 ? 0.8f : 0.f);   // best with its face toward the crew (the cameras look up the street)
      if (pen < best) { best = pen; outS = s; outDir = dir; found = true; }
    }
  }
  return found;
}

static void whaleSpout(Game& g, bool big) {
  BeachSim& b = g.plc.beach; BeachWhale& wh = b.whale;
  WhalePose q = beachWhalePose(g, wh.s, wh.dir, wh.lat);
  V3 hole = q.c + fwdFromYaw(q.yaw) * 1.5f + v3(0, 3.3f, 0);
  wh.spoutAge = 0; wh.spouts++;
  g.fx(FxKind::Water, hole, big ? 40.f : 26.f, v3(0, big ? 5.f : 4.f, 0), Color{170, 225, 255, 255}, 1.3f);
  g.fx(FxKind::Foam, hole + v3(0, 0.3f, 0), 6, v3(0, 2.f, 0));
  g.sfx(Sfx::Splash, hole, 1.4f, 0.55f);
  if (wh.state != 3) return;
  // light loose things near the blowhole get a ride up and come down beside it, where people can reach them
  V3 lw = rightOf(g.world.route.yawAt(wh.s)) * (float)(-g.world.seaSide);
  for (int i = 0; i < (int)g.items.size(); i++) {
    Item& it = g.items[i];
    if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.st == IState::Stolen || it.pinned >= 0 || it.pos.y > 1.f) continue;
    if (b.thief.state > 0 && b.thief.item == i) continue;
    const ItemDef& d = itemDef(it.id);
    if (d.flags & F_HEAVY) continue;
    if (distXZ(it.pos, hole) > 3.6f) continue;
    bool near = false;
    for (const Player& p : g.pl) if (p.joined && distXZ(p.pos, it.pos) < 1.7f) near = true;   // never straight into somebody's face
    if (near) continue;
    V3 out = normXZ(lw * 1.2f + normXZ(it.pos - q.c));
    it.vel = out * 2.0f + v3(0, 11.5f, 0); it.st = IState::Fly; it.airT = 0; it.spinY = 5.f;
    wh.launched++;
    g.pop(b.rng.chance(0.5f) ? "WHEEE!" : "PFOOOSH!", it.pos + v3(0, 2.2f, 0), Color{140, 220, 255, 255}, 1.f);
  }
}

static void whaleObstacles(Game& g, bool on) {
  BeachWhale& wh = g.plc.beach.whale;
  World& w = g.world;
  if (wh.obs < 0) { wh.obs = (int)w.obstacles.size(); for (int k = 0; k < 3; k++) w.obstacles.push_back(Obstacle{v3(), 0, 0, 0, true, 1.f, -2, true}); }
  WhalePose q = beachWhalePose(g, wh.s, wh.dir, wh.lat);
  for (int k = 0; k < 3; k++) { Obstacle& o = w.obstacles[(size_t)(wh.obs + k)]; o.c = q.circ[k]; o.r = q.r[k]; o.off = !on; }
}

static void whaleLand(Game& g) {
  BeachSim& b = g.plc.beach; BeachWhale& wh = b.whale;
  for (int k = 0; k < 8; k++) {   // somebody drove the truck right up to it: it lies a little further up the sand
    WhalePose q = beachWhalePose(g, wh.s, wh.dir, wh.land);
    bool hit = false;
    for (float zc : {2.6f, 0.f, -2.6f}) { V3 tc = toWorld(v3(0, 0, zc), g.tr.pos, g.tr.yaw); for (int j = 0; j < 3; j++) if (distXZ(tc, q.circ[j]) < 1.6f + q.r[j]) hit = true; }
    if (!hit) break;
    wh.land += 0.8f;
  }
  wh.lat = wh.land; wh.state = 3; wh.stT = 0; wh.spoutT = 2.2f;
  whaleObstacles(g, true);
  WhalePose q = beachWhalePose(g, wh.s, wh.dir, wh.lat);
  // whoever and whatever it landed on is nudged out, gently
  for (Player& p : g.pl) {
    if (!p.joined || p.seat != Seat::None) continue;
    V3 before = p.pos; V3 n;
    if (g.world.resolveCircle(p.pos, tune::PLAYER_RADIUS + 0.1f, &n)) { p.pos.y = before.y; if (p.st == PState::Walk) g.wobble(p, n * 4.f); g.pop("BOOP!", p.pos + v3(0, 2.4f, 0), Color{140, 220, 255, 255}, 1.f); }
  }
  for (Item& it : g.items) if (it.alive && it.st != IState::Held && it.pinned < 0 && it.st != IState::Stolen && distXZ(it.pos, q.c) < 7.f) g.world.resolveCircle(it.pos, itemDef(it.id).r + 0.1f);
  g.sfx(Sfx::Whale, q.c, 1.f, 1.f); g.sfx(Sfx::Splash, q.c, 0.6f, 1.f);
  g.fx(FxKind::Water, q.c + v3(0, 1, 0), 40, v3(0, 3, 0)); g.fx(FxKind::Foam, q.c + v3(0, 0.3f, 0), 16, v3(0, 1, 0));
  g.doShake(0.4f); g.beat(30);
  g.pop("A WHALE!!", q.c + v3(0, 5.2f, 0), Color{120, 200, 255, 255}, 2.f);
  g.say(100, kWhaleHello[b.rng.i(3)], 3.6f, true); g.garyCd = 4.f;
}

static void whaleUpdate(Game& g, float dt) {
  BeachSim& b = g.plc.beach; BeachWhale& wh = b.whale;
  if (wh.state == 0 || wh.state == 6) return;
  wh.t += dt; wh.stT += dt; wh.spoutAge += dt;
  wh.wiggle = std::max(0.f, wh.wiggle - dt);
  wh.blink = std::max(0.f, wh.blink - dt);
  wh.blinkT -= dt; if (wh.blinkT <= 0) { wh.blinkT = b.rng.range(1.8f, 4.5f); wh.blink = 0.18f; }
  const float sea = g.world.seaLat;
  switch (wh.state) {
    case 1:   // riding in on the swell, just behind its crest
      wh.lat = b.swellLat + 3.f;
      if (b.phase >= 2) { wh.state = 2; wh.stT = 0; }
      break;
    case 2: { // surfing up the beach on the surge
      wh.lat = lerpf(sea + 3.f, wh.land, b.reach);
      if (b.phase >= 3 || b.phase == 0) whaleLand(g);
      break; }
    case 3: { // beached and delighted
      wh.spoutT -= dt;
      if (wh.spoutT <= 0) { wh.spoutT = b.rng.range(3.5f, 6.5f); whaleSpout(g, false); if (b.rng.chance(0.5f)) g.sfx(Sfx::Whale, beachWhalePose(g, wh.s, wh.dir, wh.lat).c, b.rng.range(0.95f, 1.1f), 0.7f); }
      // the truck squeezes past: how close does its body come to the whale's?
      WhalePose q = beachWhalePose(g, wh.s, wh.dir, wh.lat);
      for (float zc : {2.6f, 0.f, -2.6f}) { V3 tc = toWorld(v3(0, 0, zc), g.tr.pos, g.tr.yaw); for (int k = 0; k < 3; k++) wh.closest = std::min(wh.closest, distXZ(tc, q.circ[k]) - 1.5f - q.r[k]); }
      // a later wave at its height takes it home
      if (b.waves > wh.wave && b.phase == 3) {
        wh.state = 4; wh.stT = 0; whaleObstacles(g, false);
        g.pop("BYE BYE WHALE!", q.c + v3(0, 5.f, 0), Color{120, 200, 255, 255}, 1.8f);
        g.sfx(Sfx::Whale, q.c, 1.15f, 1.f);
        g.say(100, kWhaleBye[b.rng.i(3)], 3.4f, true); g.garyCd = 4.f;
      }
      break; }
    case 4:   // floated back down the beach with the water
      wh.lat = lerpf(wh.land, sea + 7.f, smooth(clampf(wh.stT / 5.f, 0.f, 1.f)));
      if (wh.stT >= 5.f) { wh.state = 5; wh.stT = 0; wh.spoutT = 1.5f; }
      break;
    case 5:   // swimming away, waving its tail and spouting
      wh.lat += dt * (3.f + wh.stT * 0.5f);
      wh.spoutT -= dt;
      if (wh.spoutT <= 0) { wh.spoutT = 3.f; whaleSpout(g, true); }
      if (wh.stT > 16.f) { wh.state = 6; wh.stT = 0; }
      break;
    default: break;
  }
}

static void startWave(Game& g) {
  BeachSim& b = g.plc.beach;
  pickStretch(g);
  b.phase = 1; b.phT = 0; b.waves++; b.hit[0] = b.hit[1] = false; b.swellLat = g.world.seaLat + 70.f;
  b.big = false;
  BeachWhale& wh = b.whale;
  if (wh.state == 3) { b.s0 = std::min(b.s0, wh.s - 16.f); b.s1 = std::max(b.s1, std::min(g.world.dumpS - 4.f, wh.s + 16.f)); }   // this one takes it home
  if (wh.state == 0 && b.waves >= wh.wave) {
    float ws, wd;
    if (whaleSpot(g, ws, wd)) {
      b.s0 = std::min(b.s0, ws - 16.f); b.s1 = std::max(b.s1, std::min(g.world.dumpS - 4.f, ws + 16.f));
      wh.state = 1; wh.stT = 0; wh.s = ws; wh.dir = wd; wh.land = kWhaleLat; wh.lat = b.swellLat + 3.f; wh.wave = b.waves;
      b.big = true;
    } else wh.wave = b.waves + 1;          // nowhere to lie this time: the next wave brings it
  }
  float cs = clampf((b.s0 + b.s1) * 0.5f, b.s0, b.s1);
  for (const Player& p : g.pl) if (p.joined && p.ctl == Ctl::Human) { cs = g.world.route.project(p.pos); break; }
  V3 at = g.world.route.posAt(cs, 0.f);
  if (b.big) {
    g.pop("SOMETHING BIG IS COMING!", at + v3(0, 3.9f, 0), Color{90, 200, 255, 255}, 2.f);
    g.say(100, kWhaleLines[b.rng.i(3)], 3.6f, true); g.garyCd = 4.f;
    g.sfx(Sfx::Whale, g.world.route.posAt(cs, (float)g.world.seaSide * 40.f), 0.85f, 0.8f);
  } else g.pop("WAVE INCOMING!", at + v3(0, 3.9f, 0), Color{90, 200, 255, 255}, 1.6f);
  g.sfx(Sfx::Wave, g.world.route.posAt(cs, (float)g.world.seaSide * 30.f), 0.7f, 1.f);
  g.sfx(Sfx::Whistle, g.world.route.posAt(cs, (float)g.world.seaSide * 20.f), 1.1f, 0.6f);   // the lifeguard's whistle
  g.beat(24);
  if (!b.big && (g.garyCd < 2.f || b.waves == 1)) { g.say(100, kWaveLines[(b.waves - 1) % 6], 3.4f, true); g.garyCd = 3.5f; }
}

static void tideUpdate(Game& g, float dt) {
  BeachSim& b = g.plc.beach;
  b.phT += dt;
  switch (b.phase) {
    case 0: {
      b.reach = 0; b.swell = std::max(0.f, b.swell - dt * 0.5f);
      bool ok = g.cfg.chaos > 0.001f && !g.cfg.practice && g.tr.ap != Ap::Dump && g.tr.ap != Ap::Done && g.tr.s < g.world.dumpS - 30.f && !g.tr.exploded;
      if (ok) b.next -= dt;
      if (b.next <= 0.f) startWave(g);
      break; }
    case 1: {   // building offshore: the swell rises and rolls toward the beach
      float u = clampf(b.phT / 4.2f, 0.f, 1.f);
      b.swell = smooth(std::min(1.f, u * 1.3f));
      b.swellLat = lerpf(g.world.seaLat + 70.f, g.world.seaLat + 1.f, u * u);
      if (b.phT >= 4.2f) {
        b.phase = 2; b.phT = 0;
        float cs = (b.s0 + b.s1) * 0.5f;
        for (const Player& p : g.pl) if (p.joined && p.ctl != Ctl::Away) { cs = g.world.route.project(p.pos); break; }
        g.sfx(Sfx::Wave, g.world.route.posAt(cs, (float)g.world.seaSide * 14.f), 1.0f, 1.f);
        g.sfx(Sfx::Splash, g.world.route.posAt(cs, (float)g.world.seaSide * 10.f), 0.6f, 1.f);
        g.doShake(0.25f);
      }
      break; }
    case 2: {   // surging up the beach
      float u = clampf(b.phT / 2.3f, 0.f, 1.f);
      b.reach = 1.f - (1.f - u) * (1.f - u);
      b.swell = std::max(0.f, 1.f - u * 1.6f); b.swellLat = g.world.seaLat;
      if (b.phT >= 2.3f) { b.phase = 3; b.phT = 0; washUp(g, 1 + (b.rng.chance(0.55f) ? 1 : 0) + (b.rng.chance(0.2f) ? 1 : 0)); }
      break; }
    case 3: {   // at its height: sloshing
      b.reach = 1.f - 0.04f * std::sin(b.phT * 4.f);
      if (b.phT >= 2.2f) { b.phase = 4; b.phT = 0; }
      break; }
    case 4: {   // draining back to the sea
      float u = clampf(b.phT / 3.2f, 0.f, 1.f);
      b.reach = 1.f - u * u * (3.f - 2.f * u);
      if (b.phT >= 3.2f) {
        b.phase = 0; b.phT = 0; b.reach = 0;
        b.next = b.rng.range(26.f, 36.f);
        b.wetT = 0; b.wetS0 = b.s0; b.wetS1 = b.s1; b.wetFar = b.far;
        // puddles where it lay deepest (in the dips of the sand and on the road)
        int n = b.rng.irange(7, 11);
        b.puddles.erase(std::remove_if(b.puddles.begin(), b.puddles.end(), [](const BeachPuddle& p) { return p.life < 4.f; }), b.puddles.end());
        for (int k = 0; k < n && b.puddles.size() < 28; k++) {
          float s = b.rng.range(b.s0 + 10.f, b.s1 - 10.f), L = b.rng.range(std::max(-3.f, b.far + 1.5f), 22.f);
          BeachPuddle q; q.c = g.world.route.posAt(s, (float)g.world.seaSide * L); q.r = b.rng.range(0.7f, 1.9f); q.max = q.life = b.rng.range(12.f, 20.f); q.yaw = b.rng.f() * TAU_F;
          b.puddles.push_back(q);
        }
      }
      break; }
    default: b.phase = 0; break;
  }
  if (b.phase == 0) { b.wetT += dt; }
  for (BeachPuddle& q : b.puddles) q.life -= dt;
  b.puddles.erase(std::remove_if(b.puddles.begin(), b.puddles.end(), [](const BeachPuddle& p) { return p.life <= 0.f; }), b.puddles.end());
  const bool wet = b.phase >= 2 && b.reach > 0.02f;

  // ---- loose things float and drift landward; anything that ends up in the sea is handed back ----
  const float seaLat = g.world.seaLat;
  for (int i = 0; i < (int)g.items.size(); i++) {
    Item& it = g.items[i];
    if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.st == IState::Stolen || it.pinned >= 0) continue;
    if (it.pos.y > 1.4f) continue;
    if (b.thief.state > 0 && b.thief.item == i) continue;
    float s; float L = beachSeaLat(g, it.pos, &s);
    float depth = 0.f;
    if (wet && s > b.s0 - 2.f && s < b.s1 + 2.f) { float f = beachFront(g, s); if (L > f) depth = clampf((L - f) / 1.5f, 0.f, 1.f); }
    bool inSea = L > seaLat - 0.8f;
    if (depth <= 0.02f && !inSea) continue;
    const ItemDef& d = itemDef(it.id);
    const bool heavy = (d.flags & F_HEAVY) != 0;
    float spd;
    if (b.phase == 2) spd = 3.6f; else if (b.phase == 3) spd = 1.4f; else spd = 0.5f;
    if (inSea && depth <= 0.02f) { spd = 2.4f; depth = 1.f; }        // the sea gives it back
    if (heavy) spd *= 0.45f;
    V3 lw = landward(g, s);
    V3 want = lw * spd + fwdFromYaw(g.world.route.yawAt(s)) * (0.35f * std::sin(b.t * 0.7f + i));
    float k = dampT(heavy ? 1.6f : 3.2f, dt) * depth;
    it.vel.x = lerpf(it.vel.x, want.x, k); it.vel.z = lerpf(it.vel.z, want.z, k);
    if (lenXZ(it.vel) > 3.8f) { float l = lenXZ(it.vel); it.vel.x *= 3.8f / l; it.vel.z *= 3.8f / l; }   // stays below the speed that bonks people
    float bob = (heavy ? 0.05f : 0.16f) + 0.06f * std::sin(b.t * 3.1f + i * 1.7f);
    if (it.pos.y < bob) { it.pos.y = bob; if (it.vel.y < 0) it.vel.y = 0; }
    it.roll = 0.18f * std::sin(b.t * 2.3f + i) * depth; it.spinY = 0.4f * std::sin(i * 3.1f);
    if (it.st == IState::Rest) { it.st = IState::Fly; b.floated++; }
    it.airT = 0;
    if (it.fire > 0.f) {
      it.fire = 0; it.burnT = 0; b.doused++;
      g.fx(FxKind::Smoke, it.pos + v3(0, 0.8f, 0), 8); g.sfx(Sfx::Extinguish, it.pos, 1.f, 0.7f); g.pop("PSSSHH!", it.pos + v3(0, 1.8f, 0), Color{150, 220, 255, 255}, 1.f);
    }
  }
  if (!wet) return;
  // ---- the truck wades through (and its fire goes out) ----
  if (g.tr.fire > 0.f && beachDepth(g, g.tr.pos) > 0.05f) {
    g.tr.fire = 0; b.doused++;
    g.fx(FxKind::Smoke, g.tr.pos + v3(0, 3, 0), 14); g.sfx(Sfx::Extinguish, g.tr.pos, 0.8f, 0.9f); g.pop("THE SEA PUT IT OUT!", g.tr.pos + v3(0, 4.2f, 0), Color{120, 220, 255, 255}, 1.2f);
  }
  // juice slicks get rinsed off the road
  for (Actor& a : g.actors) if (a.alive && a.k == ActorKind::Slick && beachDepth(g, a.pos) > 0.1f && a.life > 0.6f) { a.life = 0.6f; g.pop("RINSED!", a.pos + v3(0, 1.5f, 0), Color{120, 220, 255, 255}, 0.9f); }
  // ---- walkers: one shove per wave, a gentle drift, and out goes any fire ----
  for (Player& p : g.pl) {
    if (!p.joined || p.seat != Seat::None || p.pos.y > 0.5f) continue;
    if (p.st == PState::Cab || p.st == PState::Slurp || p.st == PState::Catapult || p.st == PState::Fly) continue;
    float s; float L = beachSeaLat(g, p.pos, &s);
    if (s < b.s0 - 1.f || s > b.s1 + 1.f) continue;
    float f = beachFront(g, s);
    if (L <= f) continue;
    float depth = clampf((L - f) / 2.f, 0.f, 1.f);
    V3 lw = landward(g, s);
    if (p.burn > 0.f) { p.burn = 0; if (p.st == PState::Burn) { p.st = PState::Walk; p.stT = 0; } g.fx(FxKind::Smoke, p.pos + v3(0, 1, 0), 6); g.pop("PFFSSH!", p.pos + v3(0, 2.4f, 0), Color{150, 220, 255, 255}, 1.f); }
    p.soak = std::max(p.soak, 2.5f);
    if (b.phase == 2 && p.st == PState::Walk) p.pos = p.pos + lw * (1.7f * depth * dt);
    if (b.phase == 3 && p.st == PState::Walk) p.pos = p.pos + lw * (0.5f * depth * dt);
    g.world.resolveCircle(p.pos, tune::PLAYER_RADIUS);
    if (b.phase == 2 && !b.hit[p.idx & 1]) {
      b.hit[p.idx & 1] = true; b.shoved++;
      g.sfx(Sfx::Splash, p.pos, 0.9f + p.idx * 0.15f, 0.9f);
      g.fx(FxKind::Water, p.pos + v3(0, 0.6f, 0), 14, lw * 2.f + v3(0, 3, 0)); g.fx(FxKind::Foam, p.pos + v3(0, 0.2f, 0), 5, lw);
      if (p.ctl == Ctl::Buddy && g.canFall(p) && b.rng.chance(0.5f)) { g.tumble(p, 0.9f, lw * 5.f + v3(0, 3, 0)); g.pop("SPLOOSH! (ROBOT OVERBOARD)", p.pos + v3(0, 2.6f, 0), Color{120, 220, 255, 255}, 1.1f); }
      else { g.wobble(p, lw * 5.f); g.pop(b.rng.chance(0.5f) ? "SPLOOSH!" : "WET FEET!", p.pos + v3(0, 2.6f, 0), Color{120, 220, 255, 255}, 1.1f); }
    }
  }
  // spray along the front while it surges (a handful of particles near the players)
  if (b.phase == 2 || (b.phase == 3 && b.phT < 0.6f)) {
    for (const Player& p : g.pl) {
      if (!p.joined || !b.rng.chance(dt * 9.f)) continue;
      float s = clampf(g.world.route.project(p.pos) + b.rng.range(-14.f, 14.f), b.s0 + 4.f, b.s1 - 4.f);
      V3 q = g.world.route.posAt(s, (float)g.world.seaSide * beachFront(g, s));
      g.fx(FxKind::Water, q + v3(0, 0.3f, 0), 3, landward(g, s) * 2.5f + v3(0, 2.5f, 0));
      if (b.rng.chance(0.5f)) g.fx(FxKind::Foam, q + v3(0, 0.15f, 0), 2, landward(g, s) * 1.5f);
    }
  }
}

// ---- the thief gull: swoops for a light thing near the crew and circles with it until the horn sounds (or it gets bored) ----
static void thiefUpdate(Game& g, float dt) {
  BeachSim& b = g.plc.beach;
  BeachThief& th = b.thief;
  if (th.state == 0) {
    if (b.phase != 0) return;
    b.thiefNext -= dt;
    if (b.thiefNext > 0) return;
    b.thiefNext = b.rng.range(34.f, 52.f);
    int best = -1; float bd = 1e9f;
    for (int i = 0; i < (int)g.items.size(); i++) {
      const Item& it = g.items[i];
      if (!it.alive || it.st != IState::Rest || it.pinned >= 0 || it.fire > 0) continue;
      const ItemDef& d = itemDef(it.id);
      if (!(d.flags & F_LIGHT) || (d.flags & (F_BIN | F_PRECIOUS | F_TOOL)) || d.fuse > 0) continue;
      if (distXZ(it.pos, g.hopperPos()) < 5.f) continue;
      float pd = g.nearestHumanDist(it.pos);
      if (pd < 3.f || pd > 16.f) continue;
      if (pd < bd) { bd = pd; best = i; }
    }
    if (best < 0) { b.thiefNext = 8.f; return; }
    th = BeachThief{}; th.state = 1; th.item = best; th.t = 0;
    th.from = g.items[best].pos + v3(b.rng.range(-14.f, 14.f), 13.f, b.rng.range(-14.f, 14.f)); th.pos = th.from;
    g.sfx(Sfx::Gull, th.pos, 1.0f, 1.f);
    return;
  }
  th.t += dt;
  bool have = th.item >= 0 && th.item < (int)g.items.size() && g.items[th.item].alive;
  if (th.state == 1) {   // swooping down
    if (!have || g.items[th.item].st == IState::Held) { th.state = 3; th.t = 0; th.item = -1; return; }
    Item& it = g.items[th.item];
    V3 tgt = it.pos + v3(0, 0.9f, 0);
    float u = clampf(th.t / 1.5f, 0.f, 1.f);
    V3 np = Vector3Lerp(th.from, tgt, u * u * (3.f - 2.f * u)); np.y += std::sin(u * PI_F) * -1.5f;
    th.vel = (np - th.pos) * (1.f / std::max(dt, 1e-4f)); th.pos = np;
    if (lenXZ(th.vel) > 0.1f) th.yaw = yawFromDir(th.vel.x, th.vel.z);
    if (u >= 1.f) {
      th.state = 2; th.t = 0; b.thefts++;
      it.st = IState::Fly; it.vel = v3(); it.owned = false;
      g.sfx(Sfx::Gull, th.pos, 1.25f, 1.f); g.sfx(Sfx::Whoosh, th.pos, 1.3f, 0.6f);
      g.pop("YOINK! (GULL)", th.pos + v3(0, 1.8f, 0), Color{255, 255, 255, 255}, 1.2f);
      g.say(100, "A gull took it! HONK the horn!", 3.f, true); g.garyCd = 3.f;
    }
    return;
  }
  if (th.state == 2) {   // carrying it round over the crew
    if (!have) { th.state = 3; th.t = 0; th.item = -1; return; }
    Item& it = g.items[th.item];
    V3 c = g.tr.pos; int n = 0; V3 sum = v3();
    for (const Player& p : g.pl) if (p.joined && p.ctl != Ctl::Away) { sum = sum + p.pos; n++; }
    if (n) c = sum * (1.f / n);
    // keep the circle over the land side of the beach, never out over the sea
    float s; float L = beachSeaLat(g, c, &s);
    if (L > 10.f) c = g.world.route.posAt(s, (float)g.world.seaSide * 10.f);
    float a = th.t * 1.3f;
    V3 tgt = c + v3(std::cos(a) * 4.5f, 6.5f + std::sin(th.t * 2.f) * 0.6f, std::sin(a) * 4.5f);
    V3 np = Vector3Lerp(th.pos, tgt, dampT(2.5f, dt));
    th.vel = (np - th.pos) * (1.f / std::max(dt, 1e-4f)); th.pos = np;
    if (lenXZ(th.vel) > 0.1f) th.yaw = yawFromDir(th.vel.x, th.vel.z);
    it.pos = th.pos + v3(0, -0.9f - itemDef(it.id).h * 0.5f, 0); it.vel = v3(); it.st = IState::Fly; it.airT = 0;
    if (b.rng.chance(dt * 0.9f)) g.sfx(Sfx::Gull, th.pos, 1.1f + b.rng.f() * 0.3f, 0.7f);
    if (th.t > 8.5f) {   // bored: drops it by the crew
      it.vel = v3(b.rng.range(-1.f, 1.f), -1.f, b.rng.range(-1.f, 1.f)); b.gullDrops++;
      g.pop("BLEH. (DROPPED IT)", th.pos + v3(0, 1.6f, 0), Color{255, 255, 255, 255}, 1.f);
      th.state = 3; th.t = 0; th.item = -1;
    }
    return;
  }
  if (th.state == 3) {   // off it goes
    th.pos = th.pos + v3(std::sin(th.yaw), 0.4f, std::cos(th.yaw)) * (9.f * dt);
    if (th.t > 3.f) th = BeachThief{};
  }
}

void beachHonk(Game& g, int by) {
  BeachSim& b = g.plc.beach;
  b.honkT = b.t;
  BeachWhale& wh = b.whale;
  if (wh.state == 3) {
    WhalePose q = beachWhalePose(g, wh.s, wh.dir, wh.lat);
    if (distXZ(q.c, g.tr.pos) < 40.f && wh.wiggle <= 0.3f) {
      wh.wiggle = 1.4f; wh.honks++;
      if (wh.spoutAge > 1.2f) { whaleSpout(g, false); wh.spoutT = b.rng.range(3.5f, 6.5f); }
      g.sfx(Sfx::Whale, q.c, 1.2f, 0.9f);
      g.pop("HMMM-OOO!", q.c + v3(0, 4.6f, 0), Color{140, 220, 255, 255}, 1.3f);
    }
  }
  BeachThief& th = b.thief;
  if (th.state == 2 && th.item >= 0 && th.item < (int)g.items.size() && g.items[th.item].alive) {
    Item& it = g.items[th.item];
    it.vel = v3(0, -0.5f, 0) + normXZ(g.tr.pos - it.pos) * 2.f; it.st = IState::Fly; b.gullDrops++;
    g.sfx(Sfx::Gull, th.pos, 1.5f, 1.f); g.fx(FxKind::Feather, th.pos, 10, v3(0, 1, 0), Color{250, 250, 252, 255});
    g.pop("SQUAWK! DROPPED IT!", th.pos + v3(0, 1.6f, 0), Color{255, 230, 60, 255}, 1.2f);
    th.state = 3; th.t = 0; th.item = -1;
    (void)by;
  } else if (th.state == 1) { th.state = 3; th.t = 0; th.item = -1; g.sfx(Sfx::Gull, th.pos, 1.5f, 0.8f); }
}

void beachUpdate(Game& g, float dt) {
  BeachSim& b = g.plc.beach;
  b.t += dt;
  if (g.world.seaSide == 0) return;
  tideUpdate(g, dt);
  whaleUpdate(g, dt);
  thiefUpdate(g, dt);
  beachSwimUpdate(g, dt);
  // ---- grumpy crabs scuttle sideways when nobody holds them ----
  for (Item& it : g.items) {
    if (!it.alive || it.id != ItemId::Crab || it.st != IState::Rest || it.pos.y > 0.05f) continue;
    float ph = std::sin(b.t * 0.9f + it.tint * 1.7f);
    if (std::fabs(ph) < 0.35f) continue;
    V3 side = rightOf(it.yaw) * (ph > 0 ? 1.f : -1.f);
    V3 np = it.pos + side * (1.1f * dt);
    float L = beachSeaLat(g, np);
    if (L > g.world.seaLat - 3.f) continue;
    if (!g.world.pointInObstacle(np, 0.35f)) it.pos = np;
  }
  // ---- feet in the sand: footprints and little puffs ----
  for (Player& p : g.pl) {
    if (!p.joined || p.seat != Seat::None || p.st != PState::Walk || p.pos.y > 0.1f) continue;
    float sp = lenXZ(p.vel);
    float L = beachSeaLat(g, p.pos);
    if (L < 7.3f || L > g.world.seaLat + 0.3f || sp < 1.2f) continue;
    int k = p.idx & 1;
    b.printT[k] += dt * sp;
    if (b.printT[k] > 0.62f) {
      b.printT[k] = 0; b.printSide[k] ^= 1;
      V3 r = rightOf(p.yaw) * (b.printSide[k] ? 0.17f : -0.17f);
      if (b.prints.size() >= 80) b.prints.erase(b.prints.begin());
      b.prints.push_back(BeachPrint{p.pos + r, p.yaw, b.t});
    }
    b.puffT[k] += dt;
    if (b.puffT[k] > (sp > 6.f ? 0.12f : 0.25f)) { b.puffT[k] = 0; g.fx(FxKind::Dust, p.pos + v3(0, 0.08f, 0), 1, p.vel * -0.15f + v3(0, 0.8f, 0), Color{235, 212, 160, 255}, 0.55f); }
  }
  while (!b.prints.empty() && b.t - b.prints.front().t > 14.f) b.prints.erase(b.prints.begin());
  if (b.reach > 0.f) b.prints.erase(std::remove_if(b.prints.begin(), b.prints.end(), [&](const BeachPrint& q) { return beachDepth(g, q.p) > 0.f; }), b.prints.end());
  // ---- ambience: surf on the shore and gulls calling, near whoever is playing ----
  b.surfT -= dt; b.gullT -= dt;
  V3 ear = g.tr.pos;
  for (const Player& p : g.pl) if (p.joined && p.ctl == Ctl::Human) { ear = p.pos; break; }
  if (b.surfT <= 0) {
    b.surfT = b.rng.range(3.2f, 5.5f);
    float s = g.world.route.project(ear);
    g.sfx(Sfx::Wave, g.world.route.posAt(s + b.rng.range(-10.f, 10.f), (float)g.world.seaSide * (g.world.seaLat + 1.f)), b.rng.range(0.75f, 0.95f), 0.22f);
  }
  if (b.gullT <= 0) {
    b.gullT = b.rng.range(4.f, 9.f);
    g.sfx(Sfx::Gull, ear + v3(b.rng.range(-12.f, 12.f), 9.f, b.rng.range(-12.f, 12.f)), b.rng.range(0.85f, 1.2f), 0.3f);
  }
}

float beachDrag(const Game& g, V3 p) {
  if (g.world.seaSide == 0) return 1.f;
  const BeachSim& b = g.plc.beach;
  float s; float L = beachSeaLat(g, p, &s);
  float d = 1.f;
  if (L > 7.25f) {
    d = 0.86f;   // soft sand
    if (b.wetT < 16.f && s > b.wetS0 && s < b.wetS1) d = 0.8f;   // wet sand
    if (L > g.world.seaLat - 0.5f) d = lerpf(0.76f, 0.5f, sat(beachSink(g, p) / SWIM_IN));   // paddling, wading
  }
  if (b.reach > 0.f) { float dep = beachDepth(g, p); if (dep > 0.f) d = std::min(d, 1.f - 0.3f * dep); }
  return d;
}
float beachSlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }
float beachTruckCap(const Game& g, float want) {
  const BeachWhale& wh = g.plc.beach.whale;
  if (wh.state == 3 && std::fabs(g.tr.s - wh.s) < 11.f) want = std::min(want, 2.6f);                // squeezing past the whale
  if ((wh.state == 1 || wh.state == 2) && wh.s - g.tr.s > -6.f && wh.s - g.tr.s < 40.f) want = std::min(want, 0.35f);   // crawls, waiting for it   // something big is coming in: wait
  if (g.plc.beach.reach > 0.2f && beachDepth(g, g.tr.pos) > 0.2f) return want * 0.8f;   // wading
  return want;
}
void beachEventWeights(const Game& g, float* w) {
  (void)g;
  w[13] *= 3.5f;    // gulls: it is their bay
  w[16] *= 1.3f;    // a breezy coast
  w[17] = 0.f;      // no thunder on a sunny beach
  w[12] *= 0.7f;    // fewer sinkholes in the coast road
}
bool beachYardItem(const Game& g, Rng& r, ItemId& out) {
  (void)g;
  if (!r.chance(0.5f)) return false;
  struct E { ItemId id; float w; };
  static const E k[] = {{ItemId::BeachBall, 3.f}, {ItemId::Surfboard, 2.5f}, {ItemId::Sandcastle, 1.6f}, {ItemId::Umbrella, 2.f}, {ItemId::Lounger, 2.f},
                        {ItemId::Kayak, 1.2f}, {ItemId::Unicorn, 1.f}, {ItemId::Duck, 1.2f}, {ItemId::Pool, 1.f}, {ItemId::Bbq, 0.8f}};
  float tot = 0; for (const E& e : k) tot += e.w;
  float x = r.f() * tot;
  for (const E& e : k) { x -= e.w; if (x <= 0) { out = e.id; return true; } }
  out = ItemId::BeachBall; return true;
}
float beachSetPieceMul(const Game& g, int kind) {
  (void)g;
  switch ((SpKind)kind) {
    case SpKind::Duck: return 4.f;     // the giant rubber duck comes in on the tide
    case SpKind::IceVan: return 1.8f;  // ice cream at the beach, obviously
    case SpKind::Washer: return 0.5f;
    case SpKind::Avalanche: return 0.f;
    default: return 1.f;
  }
}
void beachFed(Game& g, const Item& it, int by) {
  (void)by;
  if (it.id == ItemId::Bottle) {
    static const char* msgs[] = {"IT SAYS: 'HELP, I AM A BOTTLE'", "IT SAYS: 'WISH YOU WERE HERE'", "IT SAYS: 'MORE BINS PLEASE'", "IT SAYS: 'LOVE, A CRAB'"};
    g.pop(msgs[g.plc.beach.rng.i(4)], g.hopperPos() + v3(0, 3.4f, 0), Color{255, 245, 200, 255}, 1.0f);
  } else if (it.id == ItemId::Crab) {
    g.say(100, "The crab says it was never this rude to me.", 3.f, true); g.garyCd = 3.f;
  }
}
bool beachYard(Game& g, int lot) {
  if (g.world.seaSide == 0 || lot < 0 || lot >= (int)g.world.lots.size()) return false;
  const Lot& L = g.world.lots[lot];
  Rng& r = g.plc.beach.rng;   // (populate runs before placeInit: own stream, seeded per lot so the yards stay the same)
  r.reseed(g.cfg.seed * 977u + (uint64_t)lot * 131u + 3u);
  if (L.kind == LotKind::Hut) {
    if (r.chance(0.4f)) {   // a prize sandcastle in front of the hut (the family is very proud)
      V3 p = g.world.route.posAt(L.s + r.range(-2.5f, 2.5f), (float)L.side * r.range(9.8f, 11.2f));
      if (!g.world.pointInObstacle(p, 1.0f)) { int q = g.spawnItem(ItemId::Sandcastle, p, v3(), lot); g.items[q].st = IState::Planted; g.items[q].yaw = L.yaw; }
    }
    return true;
  }
  // houses: a mailbox by the kerb, maybe a flamingo in a sun hat; driftwood fences instead of hedges (props, dressBeach)
  V3 mp = g.world.route.posAt(L.s + 5.2f, (float)L.side * 7.0f);
  int k = g.spawnItem(ItemId::Mailbox, mp, v3(), lot); g.items[k].st = IState::Planted; g.items[k].yaw = L.yaw;
  if (r.chance(0.45f)) {
    V3 gp = g.world.route.posAt(L.s + r.range(-3.f, 3.f), (float)L.side * r.range(10.f, 12.5f));
    if (!g.world.pointInObstacle(gp, 0.8f)) { int q = g.spawnItem(r.chance(0.6f) ? ItemId::Flamingo : ItemId::Gnome, gp, v3(), lot); g.items[q].st = IState::Planted; }
  }
  return true;
}

}  // namespace cc
