// City place (Neon Night Market): world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
//
// The main thing here is THE TRAM. Two or three tram lines cross the street (World::crossings). Every half a minute or so a
// cheerful little tram comes along one of them: the crossing's lights flash, the bell rings, the barriers drop, "TRAM COMING!".
// The autopilot waits at a closed crossing and goes on when the barriers lift (never longer than a few seconds). Anybody on the
// rails gets scooped onto the tram's soft front bumper for a little ride and set down beside the rails; things on the rails get
// booped off. A truck left on the rails makes the tram stop with a squeal and a cross bell, and if it stays there the tram hops
// over it. Nothing gets hurt, nothing gets stuck.
#include "sim/game.hpp"

namespace cc {

using namespace city;

static constexpr int GUARD = -7;   // obstacles that keep the rails free while the street is furnished (gone again in cityInit)

// ---------------------------------------------------------------------------------------------------- world dressing
static void eraseLot(World& w, int i) {
  w.lots.erase(w.lots.begin() + i);
  w.obstacles.erase(std::remove_if(w.obstacles.begin(), w.obstacles.end(), [&](const Obstacle& o) { return !o.circle && o.lot == i; }), w.obstacles.end());
  for (Obstacle& o : w.obstacles) if (o.lot > i) o.lot--;
  for (Stop& st : w.stops) if (st.lot > i) st.lot--;
}

// how far a lot's footprint reaches along the street from a crossing's rails: [lo, hi] in the crossing's `a`
static void lotSpan(const Lot& l, const CityCross& c, float& lo, float& hi, float& ulo, float& uhi) {
  lo = ulo = 1e9f; hi = uhi = -1e9f;
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) {
    V3 p = toWorld(V3{sx * l.hw, 0, sz * (l.hd + 1.6f)}, l.center, l.yaw);   // + the awning in front
    float a, u; cityLocal(c, p, a, u);
    lo = std::min(lo, a); hi = std::max(hi, a); ulo = std::min(ulo, u); uhi = std::max(uhi, u);
  }
}

static bool nearRails(const World& w, V3 p, float clear) {
  for (int i = 0; i < (int)w.crossings.size(); i++) {
    CityCross c = cityCross(w, i); float a, u; cityLocal(c, p, a, u);
    if (std::fabs(a) < clear && std::fabs(u) < TRACK_END + 4.f) return true;
  }
  return false;
}

void dressCity(World& w, Rng& rng) {
  const Route& R = w.route;
  const float L = R.length;
  // ---- where the tram lines cross: straight street, away from the stops, rails that never meet the street again ----
  auto straight = [&](float s) { const float y = R.yawAt(s); return std::fabs(angDiff(y, R.yawAt(s - 10.f))) < 0.02f && std::fabs(angDiff(y, R.yawAt(s + 10.f))) < 0.02f; };
  auto good = [&](float s) {
    if (!straight(s)) return false;
    for (const Stop& st : w.stops) if (std::fabs(st.s - s) < 10.f) return false;
    w.crossings.push_back(s); CityCross c = cityCross(w, (int)w.crossings.size() - 1); w.crossings.pop_back();
    for (float u = -TRACK_END; u <= TRACK_END; u += 2.f) {
      if (std::fabs(u) < 10.f) continue;
      V3 p = c.o + c.r * u; float s2 = R.project(p); float lat = R.latOf(p, s2);
      if (s2 > -10.f && s2 < L + 30.f && std::fabs(lat) < 10.f) return false;   // the rails would run over the street somewhere else
    }
    for (const Lot& l : w.lots) if (l.stop >= 0) {
      float lo, hi, ulo, uhi; lotSpan(l, c, lo, hi, ulo, uhi);
      if (lo < 3.6f && hi > -3.6f && ulo < TRACK_END && uhi > -TRACK_END) return false;   // never through a house the crew serves
    }
    return true;
  };
  std::vector<float> cand;
  for (float s = 30.f; s < w.dumpS - 35.f; s += 1.f) if (good(s)) cand.push_back(s);
  const float span = w.dumpS - 35.f - 70.f;
  const float want[3] = {70.f, 70.f + span * 0.42f, 70.f + span * 0.82f};
  for (int k = 0; k < 3; k++) {
    // the first one: just after the first stop, else just before it (seen from the first stop), else wherever there is room
    const float los[3] = {58.f, 30.f, 30.f}, his[3] = {100.f, 58.f, 145.f};
    for (int pass = 0; pass < (k == 0 ? 3 : 1); pass++) {
      float best = -1, bd = 1e9f;
      for (float s : cand) {
        bool spaced = true; for (float o : w.crossings) if (std::fabs(o - s) < 80.f) spaced = false;
        if (!spaced || std::fabs(s - want[k]) > 75.f) continue;
        if (k == 0 && (s < los[pass] || s > his[pass])) continue;
        float d = std::fabs(s - want[k]);
        if (d < bd) { bd = d; best = s; }
      }
      if (best > 0) { w.crossings.push_back(best); break; }
    }
  }
  std::sort(w.crossings.begin(), w.crossings.end());
  // the rails need room: no building on them (a narrow side street), no lamp posts, no bushes
  for (int ci = 0; ci < (int)w.crossings.size(); ci++) {
    CityCross c = cityCross(w, ci);
    for (int i = (int)w.lots.size() - 1; i >= 0; i--) {
      if (w.lots[i].stop >= 0) continue;
      float lo, hi, ulo, uhi; lotSpan(w.lots[i], c, lo, hi, ulo, uhi);
      if (lo < 3.8f && hi > -3.8f && ulo < TRACK_END && uhi > -TRACK_END) eraseLot(w, i);
    }
    // guards keep yard things, parked cars and sheds off the rails while populate() furnishes the street
    for (float u = 6.0f; u <= TRACK_END; u += 1.5f) for (int sd = -1; sd <= 1; sd += 2) w.obstacles.push_back({c.o + c.r * (u * sd), 0, 0, 0, true, 1.9f, GUARD});
  }
  w.removePropsIf([&](const Prop& p) { return nearRails(w, p.pos, 3.4f) || p.kind == PropKind::Bush; });

  // ---- the shops: a kind each (no two the same side by side), city colours ----
  static const Color walls[] = {{178, 84, 66, 255}, {236, 220, 188, 255}, {76, 150, 148, 255}, {160, 208, 178, 255}, {172, 152, 212, 255},
                                {226, 182, 76, 255}, {232, 140, 120, 255}, {120, 168, 218, 255}, {140, 74, 76, 255}, {244, 196, 200, 255}};
  static const Color accents[] = {{230, 60, 70, 255}, {40, 160, 140, 255}, {250, 190, 40, 255}, {70, 110, 220, 255}, {240, 110, 170, 255}, {120, 190, 70, 255}};
  for (int i = 0; i < (int)w.lots.size(); i++) {
    Lot& l = w.lots[i];
    if (l.kind != LotKind::Shop) continue;
    for (int tries = 0; tries < 8; tries++) {
      l.style = rng.i(SHOPS);
      bool same = false;
      for (int j = 0; j < i; j++) if (w.lots[j].style == l.style && distXZ(w.lots[j].center, l.center) < 24.f) same = true;
      if (!same) break;
    }
    l.wall = walls[rng.i(10)];
    l.roof = Color{(unsigned char)((l.wall.r + 255) / 2), (unsigned char)((l.wall.g + 250) / 2), (unsigned char)((l.wall.b + 235) / 2), 255};   // cornice and window heads
    l.door = accents[rng.i(6)];                                       // awning stripes and shop door
    l.trim = rng.chance(0.5f) ? Color{250, 246, 236, 255} : (rng.chance(0.5f) ? Color{46, 92, 80, 255} : Color{60, 60, 82, 255});
  }

  // ---- along the street: strings of paper lanterns across it, benches, planters and bikes on the pavement ----
  auto freeAt = [&](V3 p, float r) { return w.clearAt(p, r) && !nearRails(w, p, 3.6f + r); };
  int bn = 0;
  for (float s = 26.f; s < w.dumpS - 20.f; s += 21.f + rng.range(0.f, 6.f)) {
    if (!straight(s)) continue;
    bool nearX = false; for (float cs : w.crossings) if (std::fabs(cs - s) < 12.f) nearX = true;
    if (nearX) continue;
    bool lampNear = false; for (const Prop& p : w.props) if (p.kind == PropKind::Lamp && std::fabs(R.project(p.pos, s) - s) < 2.5f) lampNear = true;
    if (lampNear) s += 3.f;
    w.addProp(PropKind::Bunting, R.posAt(s, 0), 0, 1, Color{255, 255, 255, 255}, bn++ % 3, R.yawAt(s));
    for (int sd = -1; sd <= 1; sd += 2) w.obstacles.push_back({R.posAt(s, sd * 6.75f), 0, 0, 0, true, 0.2f, -1});
  }
  for (float s = 14.f; s < w.dumpS - 10.f; s += 9.f) for (int sd = -1; sd <= 1; sd += 2) {
    if (!rng.chance(0.42f)) continue;
    float lat = sd * rng.range(8.5f, 9.0f);
    V3 p = R.posAt(s + rng.range(-2.f, 2.f), lat);
    int v = rng.i(10) < 4 ? 0 : (rng.i(10) < 6 ? 1 : 2);   // planter, bench, bike rack
    float r = v == 0 ? 0.55f : (v == 1 ? 0.7f : 0.5f);
    if (!freeAt(p, r + 0.4f)) continue;
    w.addProp(PropKind::CityBit, p, r, rng.range(0.9f, 1.1f), Color{255, 255, 255, 255}, v, R.yawAt(s) + (sd > 0 ? PI_F * 0.5f : -PI_F * 0.5f));
  }

  // ---- in front of each shop: a sandwich board with today's special, now and then a vending machine ----
  for (int i = 0; i < (int)w.lots.size(); i++) {
    const Lot& l = w.lots[i];
    if (l.kind != LotKind::Shop) continue;
    V3 p = toWorld(V3{l.hw * 0.55f * (rng.chance(0.5f) ? 1.f : -1.f), 0, l.hd + 2.3f}, l.center, l.yaw);
    if (freeAt(p, 0.6f)) w.addProp(PropKind::CityBit, p, 0.35f, 1, l.door, 3, l.yaw + rng.range(-0.4f, 0.4f));
    if (rng.chance(0.22f)) {
      V3 q = toWorld(V3{-l.hw + 0.7f, 0, l.hd + 0.7f}, l.center, l.yaw);
      if (freeAt(q, 0.6f)) w.addProp(PropKind::CityBit, q, 0.6f, 1, accents[rng.i(6)], 5, l.yaw);
    }
  }

  // ---- the market: stalls where the shops leave room (gaps, corners, beside the rails), cafe tables, a fountain ----
  int stalls = 0;
  for (int sd = -1; sd <= 1; sd += 2) {
    float run = 0;
    for (float s = 18.f; s < w.dumpS - 6.f; s += 1.f) {
      V3 back = R.posAt(s, sd * 15.5f);
      bool open = w.clearAt(back, 2.2f) && !nearRails(w, back, 4.6f) && w.clearAt(R.posAt(s, sd * 11.6f), 1.6f);
      run = open ? run + 1.f : 0.f;
      if (run >= 4.f) {
        V3 p = R.posAt(s - 2.f, sd * rng.range(11.2f, 12.0f));
        if (freeAt(p, 1.7f)) {
          float yaw = R.yawAt(s) + (sd > 0 ? PI_F * 0.5f : -PI_F * 0.5f);
          w.addProp(PropKind::Stall, p, 1.25f, 1, accents[rng.i(6)], stalls++ % 6, yaw);
          run = -1.5f;
        }
      }
    }
  }
  // the inside of each corner is an open square: a fountain, or a ring of stalls and cafe tables
  int fountains = 0;
  for (float s = 30.f; s < w.dumpS - 20.f; s += 3.f) {
    const float k = angDiff(R.yawAt(s - 3.f), R.yawAt(s + 3.f)) / 6.f;
    if (std::fabs(k) < 0.025f) continue;
    const float inner = k > 0 ? -1.f : 1.f;   // the side the corner's centre is on
    for (float lat : {20.f, 27.f}) {
      V3 p = R.posAt(s, inner * lat);
      if (fountains < 3 && lat == 20.f && freeAt(p, 4.2f)) { w.addProp(PropKind::CityBit, p, 2.3f, 1, Color{120, 190, 230, 255}, 4, R.yawAt(s)); fountains++; s += 12.f; break; }
      if (freeAt(p, 2.0f) && rng.chance(0.6f)) { w.addProp(rng.chance(0.55f) ? PropKind::Stall : PropKind::Awning, p, 1.25f, 1, accents[rng.i(6)], stalls++ % 6, R.yawAt(s) + (inner > 0 ? PI_F * 0.5f : -PI_F * 0.5f)); }
    }
  }
  // beside the rails: tram stops with their poles, and the odd neon sign on a post
  for (int ci = 0; ci < (int)w.crossings.size(); ci++) {
    CityCross c = cityCross(w, ci);
    for (float u = 12.f; u < TRACK_END; u += 17.f) for (int sd = -1; sd <= 1; sd += 2) {
      // poles holding the overhead wire stand on one side, alternating
      const float side = ((int)(u / 17.f) % 2) ? 1.f : -1.f;
      V3 p = c.o + c.r * (u * sd) + c.f * (side * 2.5f);
      bool other = false;
      for (int cj = 0; cj < (int)w.crossings.size(); cj++) if (cj != ci) { float a2, u2; cityLocal(cityCross(w, cj), p, a2, u2); if (std::fabs(a2) < 3.2f && std::fabs(u2) < TRACK_END + 2.f) other = true; }
      if (other || !w.clearAt(p, 0.3f)) continue;
      w.addProp(PropKind::TramPole, p, 0.25f, 1, Color{80, 90, 100, 255}, 0, yawFromDir(-c.f.x * side, -c.f.z * side));
    }
    for (int sd = -1; sd <= 1; sd += 2) {   // the tram stop on each side: a shelter beside the rails
      const float a = rng.chance(0.5f) ? 4.2f : -4.2f;
      V3 p = c.o + c.r * (sd * 24.f) + c.f * a;
      if (w.clearAt(p, 1.6f)) w.addProp(PropKind::TramPole, p, 1.2f, 1, Color{80, 90, 100, 255}, 1, yawFromDir(-c.f.x * a, -c.f.z * a));   // open side faces the rails
    }
  }
  for (float s = 40.f; s < w.dumpS - 30.f; s += 30.f + rng.range(0.f, 20.f)) {
    int sd = rng.chance(0.5f) ? 1 : -1;
    V3 p = R.posAt(s, sd * 8.0f);
    if (freeAt(p, 0.9f)) w.addProp(PropKind::Neon, p, 0.3f, 1, accents[rng.i(6)], rng.i(6), R.yawAt(s) + (sd > 0 ? PI_F * 0.5f : -PI_F * 0.5f));
  }
  (void)L;
}

// ---------------------------------------------------------------------------------------------------- the tram
static float humanDist(const Game& g, V3 p) { return g.nearestHumanDist(p); }

static const char* pick(Game& g, std::initializer_list<const char*> l) { int n = (int)l.size(); return *(l.begin() + g.rng.i(n)); }

static void startTram(Game& g, int ci, float dir = 0) {
  CitySim& C = g.plc.city;
  CityCross c = cityCross(g.world, ci);
  C.st = CitySim::Run; C.cross = ci; C.dir = dir != 0 ? dir : g.rng.sign(); C.u = -C.dir * 55.f; C.y = 0; C.speed = SPEED; C.runT = 0; C.waitT = 0;
  C.squealed = false; C.bellT = 0; C.humT = 0; C.passengers = g.rng.i(1000);
  C.down[ci] = true; C.downT[ci] = 0; C.lastTram[ci] = g.t; C.trams++;
  if (g.world.crossings[ci] - g.tr.s > 0.f && g.world.crossings[ci] - g.tr.s < 30.f && g.tr.ap == Ap::Drive && !(g.tr.nextStop < (int)g.world.stops.size() && g.world.stops[g.tr.nextStop].s < g.world.crossings[ci])) C.met[ci] = true;   // the truck will meet this one
  const V3 at = c.o + V3{0, 0.f, 0};
  if (humanDist(g, at) < 60.f) {
    g.pop("TRAM COMING!", at + V3{0, 4.2f, 0}, Color{255, 90, 90, 255}, 1.5f);
    g.sfx(Sfx::TramBell, at, 1.f, 1.f);
    if (g.garyCd <= 0.5f) {
      g.say(100, pick(g, {"Tram coming! Everybody off the rails!", "Ding ding! The night tram. It waits for nobody.", "Barriers down. I'll wait. Patiently. Mostly.",
                          "Tram! Hop off the tracks, unless you fancy a ride.", "Here comes the tram. Wave at the nice people!"}), 3.2f, true);
      g.garyCd = 4.f;
    }
    g.beat(24);
  }
}

static void endTram(Game& g) {
  CitySim& C = g.plc.city;
  if (C.cross >= 0) C.down[C.cross] = false;
  for (int i = 0; i < 2; i++) if (C.carry[i] > 0) C.carry[i] = 0.001f;   // set down next step
  C.st = CitySim::Idle; C.cross = -1; C.speed = 0; C.y = 0; C.lastEnd = g.t;
  C.nextTram = g.rng.range(25.f, 35.f);
}

// the truck in the crossing's frame: centre (a, u) and its half extents along the street and along the rails
static void truckFrame(const Game& g, const CityCross& c, float& a, float& u, float& ea, float& eu) {
  cityLocal(c, g.tr.pos, a, u);
  const float ry = yawFromDir(c.f.x, c.f.z);
  const float dy = angDiff(ry, g.tr.yaw);
  const float hl = tune::TRUCK_LEN * 0.5f + 0.3f, hw = tune::TRUCK_WID * 0.5f;
  ea = std::fabs(std::cos(dy)) * hl + std::fabs(std::sin(dy)) * hw;
  eu = std::fabs(std::sin(dy)) * hl + std::fabs(std::cos(dy)) * hw;
}

static void dropPlayer(Game& g, int i, const CityCross& c) {
  CitySim& C = g.plc.city; Player& p = g.pl[i];
  const float side = C.carryA[i] >= 0 ? 1.f : -1.f;
  V3 at = c.o + c.r * (C.u + C.dir * 0.4f) + c.f * (side * 2.8f); at.y = 0;
  g.world.resolveCircle(at, tune::PLAYER_RADIUS);
  p.pos = at; p.vel = c.f * (side * 1.5f);
  g.wobble(p, c.f * (side * 2.f));
  C.carry[i] = 0; C.immune[i] = 1.6f;
  g.pop(pick(g, {"TRAM TAXI!", "FREE RIDE!", "NEXT STOP: YOU!", "MIND THE GAP!", "ALL CHANGE!", "TICKETS PLEASE!"}), at + V3{0, 2.6f, 0}, Color{255, 220, 90, 255}, 1.1f);
  g.fx(FxKind::Star, at + V3{0, 1.6f, 0}, 5, V3{0, 2, 0});
  g.sfx(Sfx::Ding, at, 1.4f, 0.7f);
}

static void tramStep(Game& g, float dt) {
  CitySim& C = g.plc.city;
  if (C.st == CitySim::Idle || C.cross < 0) return;
  const CityCross c = cityCross(g.world, C.cross);
  C.runT += dt; C.popCd -= dt; C.nudgeCd -= dt; C.bumpCd -= dt;
  const float front = C.dir * C.u;          // front of the tram, counted in its own travel direction
  // ---- the truck on the rails ahead: stop short of it, ring, and if it stays, hop over ----
  float ta, tu, ea, eu; truckFrame(g, c, ta, tu, ea, eu);
  const bool inStrip = std::fabs(ta) < TRAM_HW + 0.15f + ea && !g.tr.exploded;
  const float tNear = C.dir * tu - eu;      // the truck's near side, in the tram's direction
  const float tFar = C.dir * tu + eu;
  bool blocked = false; float room = 1e9f, bNear = 0, bFar = 0;
  if (C.st == CitySim::Run && inStrip && tFar > front - 0.3f && tNear - front < 40.f) { blocked = true; room = tNear - front - 4.5f; bNear = tNear; bFar = tFar; }
  for (const Player& p : g.pl) {   // somebody carrying a whole house (or a car) across the rails: the tram waits for them too
    if (C.st != CitySim::Run || !p.joined || !(g.carryingBig(p) || g.pullingBig(p))) continue;
    float pa, pu; cityLocal(c, p.pos, pa, pu);
    const float pn = C.dir * pu - 3.f, pf = C.dir * pu + 3.f;
    if (std::fabs(pa) < TRAM_HW + 3.f && pf > front - 0.3f && pn - front < 40.f && pn - front - 4.5f < room) { blocked = true; room = pn - front - 4.5f; bNear = pn; bFar = pf; }
  }
  if (C.st == CitySim::Run) {
    float want = SPEED;
    if (blocked) want = std::min(want, std::sqrt(2.f * 9.f * std::max(0.f, room)));
    if (blocked && room < 14.f && C.speed > 3.f && !C.squealed) {
      C.squealed = true; C.truckStops++;
      g.sfx(Sfx::Screech, c.o, 0.8f, 0.9f); g.sfx(Sfx::TramBell, c.o, 1.15f, 1.f);
      g.pop("SCREEEECH!", c.o + c.r * C.u + V3{0, 3.8f, 0}, Color{255, 120, 80, 255}, 1.3f);
      if (humanDist(g, c.o) < 60.f && bNear != tNear) { g.say(100, "The tram stops for a house crossing. As you do.", 3.2f, true); g.garyCd = 4.f; }
      else if (humanDist(g, c.o) < 60.f) { g.say(100, pick(g, {"Oops. I think we're parked on the tram tracks.", "The tram would like its rails back, please!", "Move the truck! The tram is giving us the look."}), 3.2f, true); g.garyCd = 4.f; }
    }
    C.speed = want < C.speed ? std::max(want, C.speed - 14.f * dt) : std::min(want, C.speed + 4.f * dt);
    if (blocked && room < 0.05f) C.speed = 0;
    if (blocked && C.speed < 0.3f) {
      C.waitT += dt;
      C.bellT -= dt;
      if (C.bellT <= 0) { C.bellT = 1.3f; g.sfx(Sfx::TramBell, c.o + c.r * C.u, 1.1f, 0.9f); g.pop(pick(g, {"DING DING!", "MOVE IT, BUDDY!", "DING DING DING!", "TOOT TOOT!"}), c.o + c.r * C.u + V3{0, 4.f, 0}, Color{255, 200, 80, 255}, 1.0f); }
      if (C.waitT > 5.f) {   // still there: the tram hops over it, like a happy goat
        C.st = CitySim::Hop; C.hops++; C.hopU0 = C.u; C.hopLen = std::max(4.5f, bNear - front) + (bFar - bNear) + TRAM_LEN + 4.5f;
        C.hopH = 8.f; C.speed = 7.5f;
        g.sfx(Sfx::Sproing, c.o + c.r * C.u, 0.8f, 1.f); g.pop("TRAM HOP!", c.o + c.r * C.u + V3{0, 5.f, 0}, Color{140, 255, 170, 255}, 1.4f);
      }
    } else if (!blocked) { C.waitT = 0; C.squealed = C.squealed && C.speed < SPEED - 0.5f; }
  }
  if (C.st == CitySim::Hop) {
    float f = C.dir * (C.u - C.hopU0) / C.hopLen;
    C.y = 4.f * C.hopH * std::clamp(f, 0.f, 1.f) * (1.f - std::clamp(f, 0.f, 1.f));
    if (f >= 1.f) { C.y = 0; C.st = CitySim::Run; C.waitT = 0; C.squealed = false; g.sfx(Sfx::Boing, c.o + c.r * C.u, 0.7f, 0.9f); g.doShake(0.15f); }
  }
  C.u += C.dir * C.speed * dt;
  const float nf = C.dir * C.u;
  // ---- bell, hum and sparks ----
  const V3 at = c.o + c.r * C.u;
  if (C.down[C.cross]) { C.bellT -= dt; if (C.bellT <= 0 && C.speed > 0.3f) { C.bellT = 1.15f; g.sfx(Sfx::TramBell, c.o, 1.f, 0.75f); } }
  C.humT -= dt; if (C.humT <= 0 && C.speed > 0.5f) { C.humT = 1.4f; if (humanDist(g, at) < 70.f) g.sfx(Sfx::TramHum, at, 0.9f + C.speed * 0.02f, 0.8f); }
  C.sparkT -= dt; if (C.sparkT <= 0 && C.speed > 1.f) { C.sparkT = g.rng.range(0.4f, 1.6f); if (humanDist(g, at) < 50.f) g.fx(FxKind::Spark, c.o + c.r * (C.u - C.dir * TRAM_LEN * 0.5f) + V3{0, WIRE_Y, 0}, 5, V3{0, 1, 0}, Color{180, 220, 255, 255}); }
  // ---- the barriers lift once the tail is past the road ----
  if (C.down[C.cross] && nf - TRAM_LEN > 7.5f && C.y < 0.1f) { C.down[C.cross] = false; }
  // ---- people and things on the rails ----
  const bool low = C.y < 1.0f;
  for (int i = 0; i < 2; i++) {
    Player& p = g.pl[i];
    C.immune[i] = std::max(0.f, C.immune[i] - dt);
    if (C.carry[i] > 0) {     // riding the bumper
      C.carry[i] -= dt;
      if (!p.joined || p.seat != Seat::None || C.carry[i] <= 0 || C.speed < 1.f || C.st != CitySim::Run) { dropPlayer(g, i, c); continue; }
      p.pos = c.o + c.r * (C.u + C.dir * 0.55f) + c.f * std::clamp(C.carryA[i], -0.7f, 0.7f); p.pos.y = 0.42f;
      p.vel = c.r * (C.dir * C.speed); p.yaw = yawFromDir(c.r.x * C.dir, c.r.z * C.dir);
      continue;
    }
    if (!p.joined || p.seat != Seat::None || p.st == PState::Cab || p.st == PState::Fly || p.st == PState::Slurp || p.st == PState::Catapult || p.pos.y > 1.3f || !low) continue;
    if (g.carryingBig(p) || g.pullingBig(p)) continue;
    float a, u; cityLocal(c, p.pos, a, u);
    const float ahead = C.dir * u - nf;   // + in front of the nose
    if (std::fabs(a) < TRAM_HW + 0.45f && ahead > -0.5f && ahead < 0.8f && C.speed > 2.f && C.immune[i] <= 0) {
      C.carry[i] = 1.4f; C.carryA[i] = a == 0.f ? 0.01f : a; C.scoops++;
      g.sfx(Sfx::Boing, p.pos, 1.1f, 0.9f); g.sfx(Sfx::TramBell, p.pos, 1.2f, 0.7f);
      g.pop(pick(g, {"SCOOPED!", "HOP ON!", "WHEEE, TRAM!", "BOOP!"}), p.pos + V3{0, 2.6f, 0}, Color{140, 230, 255, 255}, 1.2f);
      if (g.garyCd <= 0 && p.ctl == Ctl::Human) { g.say(100, pick(g, {"Free tram ride! Mind the doors!", "Ha! The tram picked you up. Very polite tram.", "That's one way to catch the tram."}), 3.f, true); g.garyCd = 4.f; }
    } else if (std::fabs(a) < TRAM_HW + 0.45f && ahead <= -0.5f && ahead > -TRAM_LEN) {   // beside / inside the body: a gentle shove out
      const float side = a >= 0 ? 1.f : -1.f;
      p.pos = p.pos + c.f * (side * (TRAM_HW + 0.46f - std::fabs(a)));
    }
  }
  for (Resident& r : g.res) {
    float a, u; cityLocal(c, r.pos, a, u); const float ahead = C.dir * u - nf;
    if (low && std::fabs(a) < TRAM_HW + 0.4f && ahead < 0.8f && ahead > -TRAM_LEN) r.pos = r.pos + c.f * ((a >= 0 ? 1.f : -1.f) * (TRAM_HW + 0.42f - std::fabs(a)));
  }
  for (Item& it : g.items) {
    if (!it.alive || (it.st != IState::Rest && it.st != IState::Fly) || it.pos.y > 1.6f || !low) continue;
    float a, u; cityLocal(c, it.pos, a, u);
    const float rr = itemDef(it.id).r;
    const float ahead = C.dir * u - nf;
    if (std::fabs(a) < TRAM_HW + rr && ahead < 0.9f && ahead > -TRAM_LEN) {
      const float side = a >= 0 ? 1.f : -1.f;
      it.pos = it.pos + c.f * (side * (TRAM_HW + rr + 0.05f - std::fabs(a)));
      it.vel = c.f * (side * 4.5f) + c.r * (C.dir * std::max(2.f, C.speed * 0.5f)) + V3{0, 3.5f, 0};
      it.st = IState::Fly; it.spinY = 6.f;
      C.nudges++;
      if (C.nudgeCd <= 0) { C.nudgeCd = 0.8f; g.sfx(Sfx::Boing, it.pos, 1.3f, 0.6f); g.pop("BOOP!", it.pos + V3{0, 1.6f, 0}, Color{255, 230, 120, 255}, 0.9f); }
    }
  }
  // ---- a truck driven into the tram's side: a soft boing back, no harm done ----
  if (low && C.st == CitySim::Run) {
    const float tailF = nf - TRAM_LEN;
    if (std::fabs(ta) < TRAM_HW + ea && tFar > tailF && tNear < nf - 0.3f) {
      const float side = ta >= 0 ? 1.f : -1.f; const float push = TRAM_HW + ea + 0.05f - std::fabs(ta);
      g.tr.pos = g.tr.pos + c.f * (side * push);
      g.tr.speed = -0.3f * g.tr.speed; g.tr.squash = 0.4f;
      if (C.bumpCd <= 0) { C.bumpCd = 1.5f; C.bumps++; g.sfx(Sfx::Boing, g.tr.pos, 0.6f, 1.f); g.sfx(Sfx::TramBell, at, 1.2f, 0.9f); g.pop("BOINK!", g.tr.pos + V3{0, 4.5f, 0}, Color{255, 170, 90, 255}, 1.2f); }
    }
  }
  // ---- off the end of the line: gone until the next one ----
  if (nf > 75.f || C.runT > 40.f) endTram(g);
}

void cityStartTram(Game& g, int ci, float dir) { if (ci >= 0 && ci < (int)g.world.crossings.size()) { if (g.plc.city.st != CitySim::Idle) endTram(g); startTram(g, ci, dir); } }

// ---------------------------------------------------------------------------------------------------- hooks
void cityInit(Game& g) {
  CitySim& C = g.plc.city;
  C = CitySim{};
  World& w = g.world;
  w.obstacles.erase(std::remove_if(w.obstacles.begin(), w.obstacles.end(), [](const Obstacle& o) { return o.lot == GUARD; }), w.obstacles.end());
  // anything that still ended up on the rails (bins, the odd parked car) moves to the side
  for (int ci = 0; ci < (int)w.crossings.size(); ci++) {
    CityCross c = cityCross(w, ci);
    for (Item& it : g.items) {
      if (!it.alive) continue;
      float a, u; cityLocal(c, it.pos, a, u);
      const float need = TRAM_HW + itemDef(it.id).r + 0.2f;
      if (std::fabs(u) < TRACK_END && std::fabs(u) > 4.8f && std::fabs(a) < need) { it.pos = it.pos + c.f * ((a >= 0 ? 1.f : -1.f) * (need - std::fabs(a) + 0.1f)); it.homePos = it.pos; }
    }
    for (Prop& p : w.props) {
      if (p.kind == PropKind::TramPole) continue;
      float a, u; cityLocal(c, p.pos, a, u);
      const float need = TRAM_HW + std::max(p.r, std::max(p.hx, p.hz)) + 0.3f;
      if (std::fabs(u) < TRACK_END && std::fabs(u) > 5.5f && std::fabs(a) < need) {
        V3 old = p.pos; p.pos = p.pos + c.f * ((a >= 0 ? 1.f : -1.f) * (need - std::fabs(a) + 0.2f));
        for (Obstacle& o : w.obstacles) if (o.lot < 0 && o.c.x == old.x && o.c.z == old.z) o.c = p.pos;
      }
    }
  }
}

// developer knob (pictures): CC_CITYCAM=1 puts the crew at the first crossing and sends a tram along; 2: somebody stands on the rails;
// 3: the truck stands on the rails
static void cityCam(Game& g) {
  static const int mode = std::getenv("CC_CITYCAM") ? std::atoi(std::getenv("CC_CITYCAM")) : 0;
  if (!mode || g.world.crossings.empty()) return;
  CitySim& C = g.plc.city;
  const CityCross c = cityCross(g.world, 0);
  const float ry = g.world.route.yawAt(c.s);
  if (C.t < 0.05f) {
    g.cfg.chaos = 0.f;
    const float ts = mode == 3 ? c.s : c.s - 16.f;
    g.tr.pos = g.world.route.posAt(ts, 1.9f); g.tr.yaw = g.world.route.yawAt(ts); g.tr.s = ts; g.tr.speed = 0;
    while (g.tr.nextStop < (int)g.world.stops.size() && g.world.stops[g.tr.nextStop].s < ts + 2.f) g.tr.nextStop++;
    for (int i = 0; i < 2; i++) { Player& p = g.pl[i]; p.ctl = Ctl::Idle; p.vel = v3(); p.camZoom = -3.f; }
    g.pl[0].pos = c.o + c.f * -9.f + c.r * 6.2f; g.pl[0].camYaw = ry + 0.35f; g.pl[0].yaw = g.pl[0].visYaw = ry;
    g.pl[1].pos = mode == 2 ? c.o + c.r * 9.f : c.o + c.f * 9.f + c.r * -6.2f; g.pl[1].camYaw = ry + PI_F + 0.35f; g.pl[1].yaw = g.pl[1].visYaw = ry + PI_F;
  }
  if (mode == 3) { g.tr.pos = g.world.route.posAt(c.s, 1.9f); g.tr.yaw = ry; g.tr.s = c.s; g.tr.speed = 0; }
  if (C.st == CitySim::Idle && C.t > 1.5f && C.t - C.lastEnd > 3.f) cityStartTram(g, 0, mode == 2 ? -1.f : (C.trams % 2 ? 1.f : -1.f));
}

void cityUpdate(Game& g, float dt) {
  CitySim& C = g.plc.city;
  cityCam(g);
  C.t += dt;
  const World& w = g.world;
  const int n = (int)w.crossings.size();
  for (int i = 0; i < n && i < MAXX; i++) {
    C.barrier[i] = approach(C.barrier[i], C.down[i] ? 1.f : 0.f, dt / 1.1f);
    if (C.down[i] || C.barrier[i] > 0.02f) { C.downT[i] += dt; C.maxDown = std::max(C.maxDown, C.downT[i]); } else C.downT[i] = 0;
  }
  if (n == 0) return;
  if (C.st == CitySim::Idle) {
    C.nextTram -= dt;
    // the truck rolls up to a crossing that has not seen a tram for a while: here it comes (so every crossing gets its moment)
    int now = -1;
    if (g.tr.ap == Ap::Drive && C.t > 14.f && C.t - C.lastEnd > 4.f) for (int i = 0; i < n && i < MAXX; i++) { float d = w.crossings[i] - g.tr.s; if (d > 13.f && d < 24.f && !C.met[i] && !(g.tr.nextStop < (int)w.stops.size() && w.stops[g.tr.nextStop].s < w.crossings[i])) now = i; }
    if (now < 0 && C.nextTram <= 0) {
      V3 focus = g.tr.pos; float hd = 1e9f;
      for (const Player& p : g.pl) if (p.joined && p.ctl == Ctl::Human) { float d = distXZ(p.pos, g.tr.pos); if (d < hd) { hd = d; focus = p.pos; } }
      float bd = 1e9f; int bi = -1;
      const float fs = w.route.project(focus, g.tr.s);
      for (int i = 0; i < n; i++) {
        const float dt2 = std::fabs(w.crossings[i] - g.tr.s);
        if (dt2 < BAR_A + tune::TRUCK_LEN * 0.5f + 2.5f) continue;   // never with the truck standing on the rails (the crew may be far behind)
        float d = std::max(std::fabs(w.crossings[i] - fs), distXZ(cityCross(w, i).o, focus)); if (d < bd) { bd = d; bi = i; } }
      if (bi >= 0 && (bd < 80.f || C.t - C.lastEnd > 70.f)) now = bi; else C.nextTram = 3.f;
    }
    if (now >= 0) startTram(g, now);
  }
  for (int i = 0; i < n && i < MAXX; i++) if (w.crossings[i] - g.tr.s < -9.f) C.met[i] = true;   // the truck is past it
  tramStep(g, dt);
  // the autopilot standing at a closed crossing (for the tests: it must always go on by itself)
  float cap = cityTruckCap(g, 5.f);
  if (g.tr.ap == Ap::Drive && cap < 0.05f && std::fabs(g.tr.speed) < 0.3f) { if (C.waitNow == 0) C.waits++; C.waitNow += dt; C.maxWait = std::max(C.maxWait, C.waitNow); }
  else C.waitNow = 0;
  // a neon sign somewhere fizzes now and then
  if (g.rng.chance(dt * 0.08f)) C.neonFlick++;
}

float cityDrag(const Game& g, V3 p) { (void)g; (void)p; return 1.f; }
float citySlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }

// the autopilot stops at a closed crossing: its front stays behind the barrier; a truck already past the line keeps going
float cityTruckCap(const Game& g, float want) {
  const CitySim& C = g.plc.city;
  const World& w = g.world;
  float cap = want;
  for (int i = 0; i < (int)w.crossings.size() && i < MAXX; i++) {
    if (!C.down[i] && C.barrier[i] < 0.15f) continue;
    const float d = w.crossings[i] - g.tr.s;
    const float stopAt = BAR_A + 0.5f + tune::TRUCK_LEN * 0.5f;   // truck centre this far before the rails
    if (d < stopAt - 0.6f || d > 45.f) continue;                   // committed (already over the line) or far away
    cap = std::min(cap, d - stopAt < 0.25f ? 0.f : (d - stopAt) * 1.2f);
  }
  return cap;
}

void cityHonk(Game& g, int by) {
  // honking at a tram stopped for the truck: the tram honks back (a cheeky little ding)
  CitySim& C = g.plc.city;
  if (C.st != CitySim::Idle && C.cross >= 0) {
    CityCross c = cityCross(g.world, C.cross);
    if (distXZ(g.tr.pos, c.o) < 30.f) { g.sfx(Sfx::TramBell, c.o + c.r * C.u, 1.3f, 0.8f); g.pop("DING!", c.o + c.r * C.u + V3{0, 4.f, 0}, Color{255, 230, 120, 255}, 1.f); }
  }
  (void)by;
}

void cityEventWeights(const Game& g, float* w) {
  (void)g;
  w[6] *= 0.15f;   // mower: no lawns on the market square
  w[4] *= 0.6f;    // goose
  w[10] *= 0.5f;   // bees
  w[12] *= 1.3f;   // sinkhole: roadworks!
  w[14] *= 1.6f;   // stuck radio: the market loves a polka
  w[16] *= 0.5f;   // wind
  w[17] = 0.f;     // no thunder on a warm night
  w[18] *= 0.6f;   // wild hose
}

bool cityYardItem(const Game& g, Rng& r, ItemId& out) {
  (void)g;
  if (!r.chance(0.5f)) return false;
  static const struct { ItemId id; float w; } k[] = {
    {ItemId::FruitCrate, 28}, {ItemId::Lantern, 22}, {ItemId::Pizza, 9}, {ItemId::Disco, 7}, {ItemId::Bongos, 7}, {ItemId::Tuba, 5},
    {ItemId::Banana, 6}, {ItemId::Chilli, 5}, {ItemId::Beans, 5}, {ItemId::Duck, 4}, {ItemId::Trophy, 3}, {ItemId::Soap, 4}, {ItemId::FlowerPot, 5}};
  float tot = 0; for (const auto& e : k) tot += e.w;
  float x = r.f() * tot;
  for (const auto& e : k) { x -= e.w; if (x <= 0) { out = e.id; return true; } }
  out = ItemId::FruitCrate; return true;
}

float citySetPieceMul(const Game& g, int kind) {
  (void)g;
  switch ((SpKind)kind) {
    case SpKind::Washer: return 1.6f;     // the laundromat's washing machine makes a break for it
    case SpKind::IceVan: return 1.4f;     // a night market has an ice cream van
    case SpKind::Duck: return 1.0f;
    default: return 1.f;
  }
}

void cityFed(Game& g, const Item& it, int by) {
  if (it.id == ItemId::Lantern) g.fx(FxKind::Glitter, g.hopperMouth(), 14, V3{0, 4, 0}, Color{255, 120, 80, 255});
  if (it.id == ItemId::FruitCrate) g.fx(FxKind::Confetti, g.hopperMouth(), 10, V3{0, 4, 0}, Color{255, 160, 60, 255});
  (void)by;
}

// a shop's frontage: no lawn, no hedges. Potted plants by the door and goods out on the pavement, by the kind of shop.
bool cityYard(Game& g, int lot) {
  const Lot& L = g.world.lots[lot];
  if (L.kind != LotKind::Shop) return false;
  auto put = [&](ItemId id, float x, float z, bool planted) {
    V3 p = toWorld(V3{x, 0, L.hd + z}, L.center, L.yaw); p.y = 0;
    if (g.world.pointInObstacle(p, itemDef(id).r + 0.2f)) return;
    for (const Item& it : g.items) if (it.alive && distXZ(it.pos, p) < itemDef(id).r + itemDef(it.id).r + 0.2f) return;
    int k = g.spawnItem(id, p, v3(), lot); Item& it = g.items[k]; it.yaw = L.yaw + g.rng.range(-0.3f, 0.3f); it.bonus = true;
    if (planted) it.st = IState::Planted;
  };
  const float side = g.rng.chance(0.5f) ? 1.f : -1.f;
  put(ItemId::FlowerPot, side * (1.7f), 0.55f, true);
  switch (L.style) {
    case Shop::Grocer: put(ItemId::FruitCrate, -side * L.hw * 0.6f, 1.0f, false); put(ItemId::FruitCrate, -side * (L.hw * 0.6f - 1.3f), 1.0f, false); break;
    case Shop::Flowers: put(ItemId::FlowerPot, -side * 1.7f, 0.55f, true); put(ItemId::FlowerPot, -side * L.hw * 0.65f, 1.0f, false); break;
    case Shop::Noodles: put(ItemId::Lantern, -side * L.hw * 0.6f, 1.2f, false); break;
    case Shop::Music: if (g.rng.chance(0.6f)) put(ItemId::Bongos, -side * L.hw * 0.6f, 1.2f, false); break;
    case Shop::Laundry: if (g.rng.chance(0.6f)) put(ItemId::Soap, -side * L.hw * 0.6f, 1.2f, false); break;
    case Shop::Toys: if (g.rng.chance(0.6f)) put(ItemId::Duck, -side * L.hw * 0.6f, 1.3f, false); break;
    case Shop::Bakery: if (g.rng.chance(0.5f)) put(ItemId::Pizza, -side * L.hw * 0.6f, 1.2f, false); break;
    default: break;
  }
  return true;
}

}  // namespace cc
