// Snow place (Frostbite Village): world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
//   ICE: glossy patches on the road and the pavements. Everybody skates on them (Game::slipAt), things slide far, and the
//        truck fishtails a little and creeps over them (a small yaw wobble the autopilot steers back out).
//   WHUMPF: now and then a chalet roof lets go of its snow onto whoever stands in the front yard (a creak, a falling slab,
//        a harmless wobble and a snowy hat). A honk near the chalets shakes one loose too.
//   RUNAWAY SNOWBALL: a snowball rolls down out of a yard and across the street, growing as it goes, and bursts on whatever
//        it meets (people: a wobble and a snowy hat; the truck: BOOF).
#include "sim/game.hpp"

namespace cc {

namespace {

const Color kIceCol{170, 225, 255, 255};
const Color kSnowCol{240, 246, 255, 255};
const Color kRed{255, 90, 90, 255};

bool eaveFront(const Lot& l) { const int s = l.style % 5; return s == 0 || s == 3 || s == 4; }   // the roof slopes toward the street

// a patch of ice: 0..1 how icy the spot is (soft edge)
float iceAt(const World& w, V3 p) {
  float m = 0;
  for (const Patch& q : w.patches) {
    if (q.k != PatchKind::Ice) continue;
    float dx = p.x - q.c.x, dz = p.z - q.c.z, d2 = dx * dx + dz * dz;
    if (d2 > q.r * q.r) continue;
    float d = std::sqrt(d2);
    m = std::max(m, (q.r >= 5.f ? 0.85f : 0.72f) * sat((q.r - d) / 0.45f));
  }
  return m;
}

bool walking(const Player& p) { return p.joined && p.seat == Seat::None && (p.st == PState::Walk || p.st == PState::Dive) && p.pos.y < 1.2f; }

void snowHat(Game& g, Player& p) {
  SnowSim& s = g.plc.snow;
  bool fresh = s.hat[p.idx] <= 0.f;
  s.hat[p.idx] = 12.f; s.hatN[p.idx]++;
  if (fresh) g.pop("SNOWY HAT!", p.pos + v3(0, 3.0f, 0), Color{200, 235, 255, 255}, 1.0f);
}

void addHeap(SnowSim& s, V3 at, float r) {
  if (s.heaps.size() >= 10) s.heaps.erase(s.heaps.begin());
  SnowSim::Heap h; h.p = V3{at.x, 0, at.z}; h.r = r; s.heaps.push_back(h);
}

// ---- snow off a roof ----
V3 eavePoint(const Lot& l, float x) { return toWorld(v3(clampf(x, -l.hw * 0.7f, l.hw * 0.7f), l.hh + 0.4f, l.hd + 1.05f), V3{l.center.x, 0, l.center.z}, l.yaw); }

void startWhumpf(Game& g, int lot, V3 target) {
  SnowSim& s = g.plc.snow;
  const Lot& l = g.world.lots[lot];
  V3 q = toLocal(target, V3{l.center.x, 0, l.center.z}, l.yaw);
  q.z = clampf(q.z, l.hd + 1.5f, l.hd + 6.5f); q.x = clampf(q.x, -l.hw - 1.f, l.hw + 1.f); q.y = 0;
  s.wLot = lot; s.wT = 0; s.wLanded = false;
  s.wFrom = eavePoint(l, q.x);
  s.wTo = toWorld(q, V3{l.center.x, 0, l.center.z}, l.yaw);
  g.sfx(Sfx::TugCreak, s.wFrom, 0.55f, 0.9f);
  g.pop("creak...", s.wFrom + v3(0, 1.2f, 0), Color{220, 225, 240, 255}, 0.8f);
}

void landWhumpf(Game& g) {
  SnowSim& s = g.plc.snow;
  V3 at = s.wTo;
  s.wLanded = true; s.whumpfs++;
  if (s.wLot >= 0 && s.wLot < (int)s.bare.size()) s.bare[s.wLot] = 0.f;
  g.sfx(Sfx::SnowCrunch, at, 0.5f, 1.f); g.sfx(Sfx::Drop, at, 0.6f, 0.8f);
  g.fx(FxKind::Foam, at + v3(0, 0.4f, 0), 26, v3(0, 3.5f, 0), kSnowCol, 1.5f);
  g.fx(FxKind::Ice, at + v3(0, 0.6f, 0), 10, v3(0, 4, 0), kIceCol, 1.f);
  g.doShake(0.18f);
  g.pop("WHUMPF!", at + v3(0, 2.4f, 0), Color{230, 245, 255, 255}, 1.6f);
  if (s.whumpfs == 1) {
    g.pop("ROOF-A-LANCHE!", at + v3(0, 3.8f, 0), kRed, 1.5f);
    g.say(100, "Snow off the roofs! Mind your heads!", 3.4f, true); g.garyCd = 3.f;
  }
  for (Player& p : g.pl) {
    if (!walking(p) || distXZ(p.pos, at) > 2.7f) continue;
    g.wobble(p, normXZ(p.pos - at + v3(0.01f, 0, 0)) * 4.f);
    snowHat(g, p);
  }
  for (Item& it : g.items) {
    if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.pinned >= 0 || distXZ(it.pos, at) > 2.2f) continue;
    it.vel = it.vel + normXZ(it.pos - at + v3(0.01f, 0, 0)) * 2.5f + v3(0, 3.f, 0); it.st = IState::Fly;
  }
  addHeap(s, at, 1.8f);
}

void updateWhumpf(Game& g, float dt) {
  SnowSim& s = g.plc.snow;
  if (s.wLot >= 0) {
    s.wT += dt;
    if (s.wLot >= (int)g.world.lots.size() || g.world.lots[s.wLot].gone) { s.wLot = -1; return; }   // somebody carried the house off
    if (s.wT < 1.1f) {   // the roof creaks and trickles
      if (std::fmod(s.wT, 0.22f) < dt) g.fx(FxKind::Ice, s.wFrom + v3(0, -0.2f, 0), 2, v3(0, -1.f, 0), kSnowCol, 0.6f);
    } else if (!s.wLanded) {
      if (s.wT - dt < 1.1f) g.sfx(Sfx::Whoosh, s.wFrom, 0.55f, 0.8f);
      if (s.wT >= 1.6f) landWhumpf(g);
    } else if (s.wT > 2.8f) {
      s.wLot = -1; s.wNext = s.t + g.rng.range(30.f, 46.f);
    }
    return;
  }
  if (s.t < s.wNext || g.outcome != Outcome::Running) return;
  // someone in a front yard right under a snowy roof?
  int bestLot = -1, bestP = -1; float best = 1e9f;
  for (const Player& p : g.pl) {
    if (!walking(p)) continue;
    for (int li = 0; li < (int)g.world.lots.size(); li++) {
      const Lot& l = g.world.lots[li];
      if (l.gone || l.kind != LotKind::Chalet || !eaveFront(l) || distXZ(l.center, p.pos) > 16.f) continue;
      if (li < (int)s.bare.size() && s.bare[li] >= 0.f && s.bare[li] < 60.f) continue;   // its snow is already down
      V3 q = toLocal(p.pos, V3{l.center.x, 0, l.center.z}, l.yaw);
      if (q.z < l.hd + 0.3f || q.z > l.hd + 7.5f || std::fabs(q.x) > l.hw + 1.5f) continue;
      float sc = q.z - l.hd;
      if (sc < best) { best = sc; bestLot = li; bestP = p.idx; }
    }
  }
  if (bestLot >= 0) { const Player& p = g.pl[bestP]; startWhumpf(g, bestLot, p.pos + flat(p.vel) * 0.7f); return; }
  if (s.t > s.wNext + 25.f) {   // nobody went close: one lets go in front of the crew anyway (still a good show)
    int li = -1; float bd = 18.f;
    for (const Player& p : g.pl) if (walking(p)) for (int k = 0; k < (int)g.world.lots.size(); k++) {
      const Lot& l = g.world.lots[k];
      if (l.gone || l.kind != LotKind::Chalet || !eaveFront(l)) continue;
      float d = distXZ(l.center, p.pos);
      if (d < bd) { bd = d; li = k; }
    }
    if (li >= 0) { const Lot& l = g.world.lots[li]; startWhumpf(g, li, toWorld(v3(g.rng.range(-l.hw * 0.5f, l.hw * 0.5f), 0, l.hd + 3.f), V3{l.center.x, 0, l.center.z}, l.yaw)); }
    else s.wNext = s.t + 5.f;
  }
}

// ---- runaway snowball ----
void burstBall(Game& g, const char* word) {
  SnowSim& s = g.plc.snow;
  s.ball = false; s.ballBursts++;
  V3 at = s.bPos;
  g.pop(word, at + v3(0, s.bR + 1.6f, 0), Color{230, 245, 255, 255}, 1.4f);
  g.sfx(Sfx::SnowCrunch, at, 0.6f, 1.f);
  g.fx(FxKind::Foam, at + v3(0, s.bR, 0), 22, v3(0, 3, 0), kSnowCol, 1.2f + s.bR);
  g.fx(FxKind::Ice, at + v3(0, s.bR, 0), 8, v3(0, 3, 0), kIceCol, 1.f);
  addHeap(s, at, std::max(1.2f, s.bR * 1.5f));
  s.bNext = s.t + g.rng.range(70.f, 105.f);
}

void updateBall(Game& g, float dt) {
  SnowSim& s = g.plc.snow;
  const Route& R = g.world.route;
  if (!s.ball) {
    if (s.t < s.bNext || g.outcome != Outcome::Running || g.tr.ap == Ap::Dump || g.tr.ap == Ap::Done || g.setPieceActive()) return;
    // somewhere just ahead of the crew, out of a yard
    V3 c = g.tr.pos; float bd = 1e9f;
    for (const Player& p : g.pl) if (walking(p)) { float d = distXZ(p.pos, g.tr.pos); if (d < bd) { bd = d; c = p.pos; } }
    float sc = R.project(c, g.tr.s) + g.rng.range(9.f, 16.f);
    if (sc > g.world.dumpS - 30.f) { s.bNext = s.t + 30.f; return; }
    int side = g.rng.sign();
    V3 from = R.posAt(sc, side * 13.f);
    if (g.world.pointInObstacle(from, 1.f)) { from = R.posAt(sc, side * 9.5f); if (g.world.pointInObstacle(from, 1.f)) { s.bNext = s.t + 4.f; return; } }
    V3 across = rightOf(R.yawAt(sc)) * (float)-side;
    s.ball = true; s.bPos = from; s.bR = 0.45f; s.bT = 0; s.bSide = side; s.bRoll = 0; s.balls++;
    s.bVel = across * 3.4f + fwdFromYaw(R.yawAt(sc)) * g.rng.range(-0.8f, 0.8f);
    g.pop("RUNAWAY SNOWBALL!", from + v3(0, 3.6f, 0), kRed, 1.5f);
    g.sfx(Sfx::Rumble, from, 1.4f, 0.8f);
    if (g.rng.chance(0.8f)) { g.say(100, s.balls == 1 ? "Giant snowball! Step aside, it's not stopping!" : "Another snowball! Duck! Well, don't duck. Move.", 3.2f, true); g.garyCd = 3.f; }
    return;
  }
  s.bT += dt;
  float sp = lenXZ(s.bVel);
  if (sp < 5.2f) s.bVel = s.bVel * (1.f + dt * 0.12f);
  s.bR = std::min(1.35f, s.bR + dt * 0.11f * sp / 3.4f);
  s.bPos = s.bPos + s.bVel * dt; s.bPos.y = 0;
  s.bRoll += sp * dt / std::max(0.3f, s.bR);
  if (g.rng.chance(dt * 6.f)) g.fx(FxKind::Ice, s.bPos + v3(0, 0.2f, 0), 1, v3(0, 1.2f, 0), kSnowCol, 0.5f);
  // the truck
  V3 push;
  if (g.truckSolidHit(s.bPos, s.bR * 0.9f, &push)) { g.tr.squash = 0.35f; g.sfx(Sfx::Boing, g.tr.pos, 0.7f, 0.8f); burstBall(g, "BOOF!"); return; }
  // people
  for (Player& p : g.pl) {
    if (!walking(p) || distXZ(p.pos, s.bPos) > s.bR + 0.45f) continue;
    g.wobble(p, normXZ(p.pos - s.bPos + s.bVel * 0.2f) * 5.f);
    snowHat(g, p);
    burstBall(g, "SPLOOF!"); return;
  }
  // things in its path get bowled along
  for (Item& it : g.items) {
    if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.pinned >= 0 || it.pos.y > 1.f || distXZ(it.pos, s.bPos) > s.bR + itemDef(it.id).r) continue;
    it.vel = it.vel + s.bVel * 0.6f + v3(0, 2.5f, 0); it.st = IState::Fly;
  }
  V3 q = s.bPos;
  bool hit = g.world.resolveCircle(q, s.bR * 0.7f);
  float lat = R.latOf(s.bPos, R.project(s.bPos, g.tr.s));
  if (hit || lat * (float)s.bSide < -11.f || s.bT > 9.f) burstBall(g, "POOF!");
}

}  // namespace

// --------------------------------------------------------------------------------------------------- dressing
void dressSnow(World& w, Rng& rng) {
  const Route& R = w.route;
  // chalets: honey and dark log wood, falu red and forest green paint, dark snowy roofs, bright doors and carved trim
  const Color woods[] = {{168, 108, 62, 255}, {128, 80, 48, 255}, {190, 132, 78, 255}, {104, 66, 44, 255}, {176, 52, 46, 255}, {64, 104, 78, 255}};
  const Color roofs[] = {{74, 66, 72, 255}, {104, 60, 46, 255}, {62, 78, 98, 255}, {120, 44, 42, 255}, {66, 88, 68, 255}};
  const Color doors[] = {{196, 42, 48, 255}, {44, 118, 76, 255}, {44, 86, 160, 255}, {226, 172, 52, 255}, {150, 62, 124, 255}};
  const Color trims[] = {{248, 240, 222, 255}, {206, 62, 56, 255}, {244, 222, 170, 255}, {74, 124, 92, 255}};
  for (Lot& l : w.lots) {
    if (l.kind != LotKind::Chalet) continue;
    l.wall = woods[rng.i(6)]; l.roof = roofs[rng.i(5)]; l.door = doors[rng.i(5)]; l.trim = trims[rng.i(4)];
    if ((l.wall.r > 160 && l.wall.g < 80) || l.wall.g > 100) l.trim = trims[0];   // painted walls get white carving
  }
  // the round flowering bushes along the pavement become snow-buried holly
  for (Prop& p : w.props) if (p.kind == PropKind::Bush) { p.kind = PropKind::Snowman; p.variant = 10 + rng.i(3); }
  auto nearStop = [&](V3 p, float d) { for (const Stop& st : w.stops) if (distXZ(p, st.pos) < d) return true; return false; };
  // skis, sleds and a shovel leaning by the front corner of most chalets
  for (const Lot& l : w.lots) {
    if (l.kind != LotKind::Chalet || !rng.chance(0.7f)) continue;
    float sx = rng.chance(0.5f) ? 1.f : -1.f;
    V3 p = toWorld(v3(sx * (l.hw - 0.7f), 0, l.hd + 0.45f), V3{l.center.x, 0, l.center.z}, l.yaw);
    w.addProp(PropKind::SkiRack, p, 0.f, 1.f, l.door, rng.i(4), l.yaw);
  }
  // snowmen keep watch along the street
  for (float s = 26.f; s < w.dumpS - 20.f; s += rng.range(26.f, 44.f)) {
    int sd = rng.sign();
    V3 p = R.posAt(s, sd * rng.range(9.2f, 11.6f));
    if (nearStop(p, 7.f) || !w.clearAt(p, 1.4f)) continue;
    float face = R.yawAt(s) + (sd > 0 ? -PI_F * 0.5f : PI_F * 0.5f) + rng.range(-0.5f, 0.5f);   // looking at the road
    w.addProp(PropKind::Snowman, p, 0.55f, rng.range(0.85f, 1.15f), Color{(unsigned char)rng.irange(60, 255), (unsigned char)rng.irange(40, 200), (unsigned char)rng.irange(40, 220), 255}, rng.i(6), face);
  }
  // the forest behind the village
  for (float s = 4.f; s < w.dumpS + 30.f; s += rng.range(5.f, 9.f)) {
    for (int sd = -1; sd <= 1; sd += 2) {
      V3 p = R.posAt(s, sd * rng.range(27.f, 52.f));
      if (!w.clearAt(p, 3.5f)) continue;
      bool crowd = false; for (int k = (int)w.props.size() - 1; k >= 0 && k > (int)w.props.size() - 30; k--) if (w.props[k].kind == PropKind::SnowPine && distXZ(w.props[k].pos, p) < 4.f) crowd = true;
      if (!crowd) w.addProp(PropKind::SnowPine, p, 0.f, rng.range(1.1f, 1.9f), Color{40, 120, 80, 255}, rng.i(3));
    }
  }
  // a frozen pond or two, well off the road (a big patch of ice: the skater lives there)
  int ponds = 0;
  for (float s = 70.f; s < w.dumpS - 60.f && ponds < 2; s += 23.f) {
    for (int sd = -1; sd <= 1 && ponds < 2; sd += 2) {
      for (float lat = 21.f; lat <= 27.f; lat += 3.f) {
        V3 p = R.posAt(s, sd * lat);
        bool ok = w.clearAt(p, 7.f);
        for (const Patch& q : w.patches) if (distXZ(q.c, p) < 60.f) ok = false;
        if (!ok) continue;
        w.removePropsIf([&](const Prop& q) { return q.kind == PropKind::SnowPine && distXZ(q.pos, p) < 8.f; });
        w.patches.push_back({p, rng.range(5.6f, 6.6f), PatchKind::Ice, R.yawAt(s)});
        ponds++; s += 120.f; break;
      }
    }
  }
  // ice on the road and the pavements: one the truck meets within seconds, one where the crew walks to the first house
  auto ice = [&](float s, float lat, float r) { w.patches.push_back({R.posAt(s, lat), r, PatchKind::Ice, R.yawAt(s) + rng.range(-0.6f, 0.6f)}); };
  ice(34.f, 1.7f, 3.0f);
  if (!w.stops.empty()) ice(w.stops[0].s - 7.f, w.stops[0].side * 6.0f, 2.5f);
  for (float s = 62.f; s < w.dumpS - 24.f; s += rng.range(18.f, 30.f)) {
    switch (rng.i(3)) {
      case 0: ice(s, rng.range(-2.6f, 2.6f), rng.range(2.6f, 3.6f)); break;            // on the road
      case 1: ice(s, rng.sign() * rng.range(5.6f, 6.4f), rng.range(1.9f, 2.6f)); break;   // a pavement
      default: ice(s, rng.range(-1.f, 1.f), 2.4f); ice(s + 3.f, rng.sign() * 5.9f, 2.0f); break;   // both
    }
  }
}

// --------------------------------------------------------------------------------------------------- hooks
void snowInit(Game& g) {
  SnowSim& s = g.plc.snow;
  // the chalets' deep roofs reach further than a house's: no garden shed or parked car tucked in under (or through) one
  g.world.removePropsIf([&](const Prop& p) {
    if (p.kind != PropKind::Shed && p.kind != PropKind::Car) return false;
    for (const Lot& l : g.world.lots) { V3 q = toLocal(p.pos, V3{l.center.x, 0, l.center.z}, l.yaw); if (std::fabs(q.x) < l.hw + 2.6f && std::fabs(q.z) < l.hd + 2.2f) return true; }
    return false;
  });
  s.bare.assign(g.world.lots.size(), -1.f);
  s.wNext = g.rng.range(52.f, 62.f);
  s.snowy.assign(g.items.size(), 0);
  for (size_t i = 0; i < g.items.size(); i++) s.snowy[i] = g.items[i].alive && g.items[i].pinned < 0 ? 1 : 0;
  s.bNext = g.rng.range(130.f, 165.f);
}

void snowUpdate(Game& g, float dt) {
  SnowSim& s = g.plc.snow;
  s.t += dt;
  s.iceCd = std::max(0.f, s.iceCd - dt); s.honkCd = std::max(0.f, s.honkCd - dt); s.truckSayCd = std::max(0.f, s.truckSayCd - dt);
  if (s.bare.size() != g.world.lots.size()) s.bare.resize(g.world.lots.size(), -1.f);
  for (float& b : s.bare) if (b >= 0.f) b += dt;
  // ---- snow caps come off what gets picked up or knocked about (a little puff) ----
  if (s.snowy.size() < g.items.size()) s.snowy.resize(g.items.size(), 0);
  for (size_t i = 0; i < g.items.size(); i++) {
    if (!s.snowy[i]) continue;
    const Item& it = g.items[i];
    if (!it.alive) { s.snowy[i] = 0; continue; }
    if (it.st == IState::Held || it.st == IState::Fly || it.pinned >= 0 || lenXZ(it.vel) > 1.5f) {
      s.snowy[i] = 0;
      g.fx(FxKind::Foam, it.pos + v3(0, itemDef(it.id).h * it.scale, 0), 5, v3(0, 1.5f, 0), kSnowCol, 0.6f);
    }
  }
  // ---- the crew on the ice ----
  for (Player& p : g.pl) {
    const int i = p.idx;
    s.wheeCd[i] = std::max(0.f, s.wheeCd[i] - dt);
    if (s.hat[i] > 0.f) { s.hat[i] -= dt; if (p.st == PState::Tumble || p.st == PState::Fly) s.hat[i] = std::min(s.hat[i], 0.4f); }
    bool on = walking(p) && p.pos.y < 0.2f && iceAt(g.world, p.pos) > 0.3f;
    {   // a soft crunch per footstep in the snow
      int step = (int)(p.walkPh / PI_F);
      if (step != s.lastStep[i]) { s.lastStep[i] = step; if (!on && walking(p) && p.pos.y < 0.2f && lenXZ(p.vel) > 1.2f) g.sfx(Sfx::SnowCrunch, p.pos, 0.9f + 0.25f * g.rng.f(), 0.16f); }
    }
    if (!on) { s.onIce[i] = 0; s.iceSpd[i] = 0; continue; }
    float sp = lenXZ(p.vel);
    if (s.onIce[i] <= 0.f) {
      s.skaters++;
      if (sp > 1.f && s.iceNews < 4 && s.iceCd <= 0.f) {
        s.iceNews++; s.iceCd = 16.f;
        g.pop("SLIPPERY!", p.pos + v3(0, 3.2f, 0), Color{150, 220, 255, 255}, 1.3f);
        g.sfx(Sfx::IceCrack, p.pos, 1.f, 0.8f);
        if (!s.iceTold) { s.iceTold = true; g.say(100, "Ice! Don't stomp - skate! Wheee!", 3.2f, true); g.garyCd = 3.f; }
      }
    }
    s.onIce[i] += dt; s.iceSpd[i] = sp;
    if (sp > 2.5f && g.rng.chance(dt * 9.f)) g.fx(FxKind::Ice, p.pos + v3(0, 0.1f, 0), 2, flat(p.vel) * -0.15f + v3(0, 1.2f, 0), kIceCol, 0.45f);
    if (sp > 6.4f && s.wheeCd[i] <= 0.f) { s.wheeCd[i] = 10.f; g.pop(g.rng.chance(0.5f) ? "WHEEE!" : "SKATE!", p.pos + v3(0, 2.8f, 0), Color{190, 235, 255, 255}, 1.0f); }
  }
  // ---- the truck on the ice: a gentle fishtail ----
  {
    Truck& T = g.tr;
    float ice = 0;
    for (float z : {2.4f, -2.4f}) ice = std::max(ice, iceAt(g.world, toWorld(v3(0, 0, z), T.pos, T.yaw)));
    bool on = ice > 0.3f && std::fabs(T.speed) > 0.7f && !T.exploded && T.ap != Ap::Done;
    if (on) {
      float k = std::min(1.f, std::fabs(T.speed) / 3.f);
      if (s.truckIce <= 0.05f) {
        if (s.truckSayCd <= 0.f && s.truckSlides < 3) {
          s.truckSayCd = 30.f;
          static const char* lines[] = {"Whoa! Ice! I'm a ballerina!", "No grip! No grip! Wheee-eek!", "Trucks can't skate! Apparently we can!"};
          g.say(100, lines[s.truckSlides % 3], 3.f, true); g.garyCd = 3.f;
          g.pop("SLIPPERY!", T.pos + v3(0, 5.2f, 0), Color{150, 220, 255, 255}, 1.4f);
          g.sfx(Sfx::IceCrack, T.pos, 0.85f, 1.f);
        }
        s.truckSlides++;
      }
      s.fishPh += dt * 2.6f;
      float yr = std::sin(s.fishPh) * 0.3f * k;
      T.yaw += yr * dt; s.truckYawOff += yr * dt;
      T.tilt += std::sin(s.fishPh) * 0.05f * k;
      s.truckIce = approach(s.truckIce, k, dt * 3.f);
      if (g.rng.chance(dt * 10.f)) g.fx(FxKind::Ice, toWorld(v3(g.rng.sign() * 1.3f, 0.2f, -2.6f), T.pos, T.yaw), 2, v3(0, 1.5f, 0), kIceCol, 0.6f);
    } else s.truckIce = approach(s.truckIce, 0.f, dt * 2.f);
  }
  updateWhumpf(g, dt);
  updateBall(g, dt);
  for (SnowSim::Heap& h : s.heaps) h.age += dt;
  s.heaps.erase(std::remove_if(s.heaps.begin(), s.heaps.end(), [](const SnowSim::Heap& h) { return h.age > h.life; }), s.heaps.end());
}

float snowDrag(const Game& g, V3 p) {
  float d = 1.f;
  for (const SnowSim::Heap& h : g.plc.snow.heaps) if (distXZ(h.p, p) < h.r) d = std::min(d, lerpf(0.62f, 1.f, sat((h.age - h.life + 6.f) / 6.f)));   // wading through a heap
  return d;
}

float snowSlip(const Game& g, V3 p) { return iceAt(g.world, p); }

float snowTruckCap(const Game& g, float want) {
  const Truck& T = g.tr;
  if (g.plc.snow.truckIce > 0.05f) return std::min(want, 2.2f);
  V3 ahead = toWorld(v3(0, 0, 7.f), T.pos, T.yaw);
  if (iceAt(g.world, ahead) > 0.2f) return std::min(want, 2.4f);   // easy does it
  return want;
}

void snowHonk(Game& g, int by) {
  SnowSim& s = g.plc.snow;
  if (by < 0 || s.honkCd > 0.f || s.wLot >= 0 || s.t < 15.f || g.outcome != Outcome::Running) return;
  int li = -1; float bd = 28.f;
  for (int k = 0; k < (int)g.world.lots.size(); k++) {
    const Lot& l = g.world.lots[k];
    if (l.gone || l.kind != LotKind::Chalet || !eaveFront(l)) continue;
    if (k < (int)s.bare.size() && s.bare[k] >= 0.f && s.bare[k] < 60.f) continue;
    float d = distXZ(l.center, g.tr.pos);
    if (d < bd) { bd = d; li = k; }
  }
  if (li < 0) return;
  s.honkCd = 28.f;
  const Lot& l = g.world.lots[li];
  V3 target = toWorld(v3(g.rng.range(-l.hw * 0.5f, l.hw * 0.5f), 0, l.hd + 3.f), V3{l.center.x, 0, l.center.z}, l.yaw);
  for (const Player& p : g.pl) {   // somebody standing in that yard gets it
    if (!walking(p)) continue;
    V3 q = toLocal(p.pos, V3{l.center.x, 0, l.center.z}, l.yaw);
    if (q.z > l.hd && q.z < l.hd + 7.5f && std::fabs(q.x) < l.hw + 1.5f) target = p.pos;
  }
  startWhumpf(g, li, target);
  g.say(100, "SHHH! Avalanche country!", 3.f, true); g.garyCd = 3.f;
  s.wNext = std::max(s.wNext, s.t + 20.f);
}

void snowEventWeights(const Game& g, float* w) {
  (void)g;
  w[6] = 0.f;     // runaway mower: no lawns under all that snow
  w[10] = 0.f;    // bees are asleep for the winter
  w[13] = 0.f;    // no seagulls up a mountain
  w[17] = 0.f;    // no thunderstorm, just snow
  w[18] = 0.2f;   // the garden hose is frozen (mostly)
  w[1] *= 1.6f;   // bins love an icy road
  w[7] *= 1.3f;   // brakes on ice...
  w[16] *= 1.2f;  // a gust of powder snow
}

bool snowYardItem(const Game& g, Rng& r, ItemId& out) {
  (void)g;
  if (r.f() > 0.5f) return false;
  float k = r.f();
  out = k < 0.45f ? ItemId::Sled : (k < 0.75f ? ItemId::XmasTree : ItemId::Snowman);
  return true;
}

float snowSetPieceMul(const Game& g, int kind) {
  (void)g;
  switch ((SpKind)kind) {
    case SpKind::IceVan: return 2.5f;      // an ice-cream van. In the snow. Of course.
    case SpKind::Duck: return 0.3f;        // the pond is frozen
    case SpKind::Trampoline: return 0.6f;
    default: return 1.f;
  }
}

void snowFed(Game& g, const Item& it, int by) {
  (void)by;
  if (it.id == ItemId::Snowman && g.rng.chance(0.7f)) { g.say(100, g.rng.chance(0.5f) ? "He was SO proud. And SO crunchy." : "Brain freeze! Worth it.", 3.f, true); g.garyCd = 3.f; }
}

bool snowYard(Game& g, int lot) {
  const Lot& L = g.world.lots[lot];
  const Route& R = g.world.route;
  // a mailbox up to its knees in snow, snow-laden shrubs, a fence with a snow ridge, and a proud snowman (or a gnome in a scarf)
  int k = g.spawnItem(ItemId::Mailbox, R.posAt(L.s + 5.2f, L.side * 7.0f), v3(), lot); g.items[k].st = IState::Planted; g.items[k].yaw = L.yaw;
  for (int h = 0, n = g.rng.chance(0.5f) ? 2 : 1; h < n; h++) {
    V3 hp = R.posAt(L.s + (h == 0 ? -7.f : 7.f), L.side * 9.3f);
    if (g.world.pointInObstacle(hp, 0.9f)) continue;
    int q = g.spawnItem(ItemId::Hedge, hp, v3(), lot); g.items[q].st = IState::Planted; g.items[q].yaw = L.yaw;
  }
  if (g.rng.chance(0.4f)) {
    for (float a = -5.5f; a <= 5.5f; a += 2.0f) {
      if (std::fabs(a - 0.5f) < 2.0f) continue;
      V3 fp = R.posAt(L.s + a, L.side * 8.8f);
      int q = g.spawnItem(ItemId::Fence, fp, v3(), lot); g.items[q].st = IState::Planted; g.items[q].yaw = R.yawAt(L.s) + PI_F * 0.5f; g.items[q].bonus = true;
    }
  }
  float r = g.rng.f();
  if (r < 0.5f) {
    V3 sp = R.posAt(L.s + g.rng.range(-4.f, 4.f), L.side * g.rng.range(10.4f, 12.4f));
    if (!g.world.pointInObstacle(sp, 1.f)) { int q = g.spawnItem(ItemId::Snowman, sp, v3(), lot); g.items[q].st = IState::Planted; g.items[q].yaw = L.yaw + g.rng.range(-0.4f, 0.4f); }
  } else if (r < 0.7f) {
    V3 gp = R.posAt(L.s + g.rng.range(-3.f, 3.f), L.side * g.rng.range(10.f, 12.5f));
    int q = g.spawnItem(ItemId::Gnome, gp, v3(), lot); g.items[q].st = IState::Planted;
  }
  return true;
}

}  // namespace cc
