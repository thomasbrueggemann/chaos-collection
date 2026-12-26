#include "sim/game.hpp"

namespace cc {

struct YardEntry { ItemId id; float w; int minShift; bool spooky = false; };   // spooky: autumn and Halloween things, only on the farm and the hill
static const YardEntry kYard[] = {
  {ItemId::Gnome, 6, 1}, {ItemId::Flamingo, 5, 1}, {ItemId::Bbq, 3, 1}, {ItemId::Lawnmower, 2, 1}, {ItemId::Trampoline, 1.5f, 1},
  {ItemId::Pool, 2, 1}, {ItemId::Dish, 2, 1}, {ItemId::Tuba, 1.2f, 1}, {ItemId::Sofa, 2, 1}, {ItemId::Fridge, 1.5f, 1},
  {ItemId::Piano, 0.8f, 1}, {ItemId::Propane, 2.5f, 1}, {ItemId::Fireworks, 1.5f, 2}, {ItemId::Battery, 1.5f, 1},
  {ItemId::Barrel, 1.5f, 2}, {ItemId::Chilli, 2, 1}, {ItemId::Beans, 3, 1}, {ItemId::Soap, 2, 1}, {ItemId::Disco, 1.5f, 1},
  {ItemId::Duck, 2, 1}, {ItemId::Hose, 2, 1}, {ItemId::Bowling, 2, 1}, {ItemId::Banana, 2, 1}, {ItemId::Pizza, 2, 1},
  {ItemId::Toilet, 2, 1}, {ItemId::Pumpkin, 3, 2, true}, {ItemId::Skeleton, 2, 2, true}, {ItemId::Scarecrow, 2, 2, true}, {ItemId::XmasTree, 1.5f, 1},
  {ItemId::Cactus, 2, 1}, {ItemId::Bench, 1.5f, 1}, {ItemId::BirdBath, 2, 1}, {ItemId::Wheelbarrow, 2, 1},
  {ItemId::Umbrella, 2, 1}, {ItemId::Unicorn, 1.5f, 1}, {ItemId::Bongos, 1.5f, 1}, {ItemId::Trophy, 1.5f, 1},
  {ItemId::FlowerPot, 2.5f, 1}, {ItemId::Sprinkler, 1.5f, 1}, {ItemId::Lounger, 1.5f, 1}, {ItemId::Kayak, 1, 1},
};

static ItemId pickYard(Rng& rng, int shift, Place place) {
  const bool spooky = place == Place::Farm || place == Place::Storm;
  auto ok = [&](const YardEntry& e) { return e.minShift <= shift && (!e.spooky || spooky); };
  float tot = 0;
  for (const YardEntry& e : kYard) if (ok(e)) tot += e.w;
  float r = rng.f() * tot;
  for (const YardEntry& e : kYard) { if (!ok(e)) continue; r -= e.w; if (r <= 0) return e.id; }
  return ItemId::Gnome;
}

void Game::init(const GameCfg& c, const std::array<Player, 2>& players) {
  cfg = c;
  rng.reseed(c.seed * 31u + (uint64_t)c.shift * 7u + 5u);
  world = World{};
  world.generate(c.seed, c.shift);
  pl = players;
  items.clear(); actors.clear(); res.clear(); bubbles.clear(); events.clear(); beats.clear();
  st = Stats{}; score = 0; style = 0; outcome = Outcome::Running; t = 0; endT = 0;
  tr = Truck{};
  tr.style = c.style; tr.perk = c.style.perk;
  tr.s = 12.f;
  tr.pos = world.route.posAt(tr.s, 2.0f);
  tr.yaw = world.route.yawAt(tr.s);
  tr.stab = tune::STAB_MAX;
  tr.bumperSticker = (int)(c.seed % 6);
  tr.nextStop = 0; tr.ap = Ap::Drive;
  tr.lastProgressS = tr.s;
  tr.needle = 0;
  tr.stuckRef = tr.pos;
  solo = c.solo ? 1 : 0;
  V3 back = fwdFromYaw(tr.yaw) * -7.5f;
  V3 rt = rightOf(tr.yaw);
  for (int i = 0; i < 2; i++) {
    Player& p = pl[i];
    p.idx = i;
    p.pos = tr.pos + back + rt * (i == 0 ? -1.6f : 1.6f);
    p.yaw = p.visYaw = tr.yaw; p.camYaw = tr.yaw;
    p.vel = v3(); p.st = PState::Walk; p.held = -1;
    p.name = charDef(p.ch).name;
    if (!p.joined) p.ctl = Ctl::Away;
  }
  rackItem[0] = rackItem[1] = -1; rackT[0] = rackT[1] = 99;
  clr = ClearState{};
  windX = windZ = 0; windT = 0;
  spHold = false; spHoldT = 0; zones.clear(); zones.reserve(96); bigs.clear(); bigs.reserve(64); sp = SetPiece{}; spRng.reseed(c.seed * 977u + (uint64_t)c.shift * 13u + 3u); spNext = 0; spCount = 0; spDone = 0; spQuiet = 0;
  up = Uproot{}; up.rng.reseed(c.seed * 1409u + (uint64_t)c.shift * 29u + 11u);
  gravScale = 1.f; heliumT = 0; lookT = 0; recentFed.clear(); burpWarn = 0; for (int& n : spStats) n = 0; spLog.clear();
  dirT = 6.f; dirPhase = 0; dirPhaseT = 0; lastEventT = -100; lastEvent = -1; quietT = 0; lastBeatT = 0;
  garyCd = 0; started = false; combo = 0; comboT = 0;
  nanFound = false; maxStuck = 0; outOfWorld = false; stabHistN = 0; stabHistT = 0;
  for (int& e : eventCount) e = 0;
  for (int& e : beatKinds) e = 0;
  populate();
  if (!cfg.practice) uprootPlace();
  secretsInit(*this);
  wondersInit(*this);
  nHouses = 0;
  for (const Lot& l : world.lots) if (l.stop >= 0) nHouses++;
  quota = (int)(potential * (cfg.difficulty == 0 ? 0.5f : (cfg.difficulty == 1 ? 0.62f : 0.72f)));
  goalsInit();
  placeInit();
  miniInit(*this);
}

void Game::populate() {
  potential = 0;
  const Mood& m = mood(cfg.shift);
  (void)m;
  for (int li = 0; li < (int)world.lots.size(); li++) {
    Lot& L = world.lots[li];
    bool served = L.stop >= 0;
    int nb = served ? rng.irange(2, cfg.shift >= 2 ? 4 : 3) : (rng.chance(0.5f) ? 1 : 0);
    L.binsTotal = served ? nb : 0; L.binsLeft = L.binsTotal;
    static const ItemId bins[] = {ItemId::BinWheelie, ItemId::BinRecycle, ItemId::BinCompost, ItemId::BinBag, ItemId::BinOverflow, ItemId::BinWheelie};
    for (int b = 0; b < nb; b++) {
      float along = -3.2f + b * 2.3f + rng.range(-0.3f, 0.3f);
      V3 pos = world.route.posAt(L.s + along, L.side * (7.7f + rng.range(-0.2f, 0.4f)));
      ItemId id = bins[rng.i(6)];
      int k = spawnItem(id, pos, v3(), li);
      Item& it = items[k]; it.content = rng.i(kBinContentCount); it.yaw = L.yaw + rng.range(-0.4f, 0.4f);
      it.bonus = !served;
      if (served) potential += itemDef(id).pts + kBinContents[it.content].bonus;
    }
    // yard items
    int ny = served ? rng.irange(2, 4) : rng.irange(1, 2);   // a few good things, with lawn to see between them
    for (int y = 0; y < ny; y++) {
      ItemId id; if (!placeYardItem(rng, id)) id = pickYard(rng, cfg.shift, world.place);
      float lat = rng.range(9.6f, 12.8f);
      float along = rng.range(-6.f, 6.f);
      V3 pos = world.route.posAt(L.s + along, L.side * lat);
      if (world.pointInObstacle(pos, itemDef(id).r + 0.3f)) continue;
      int k = spawnItem(id, pos, v3(), li);
      Item& it = items[k];
      it.yaw = L.yaw + rng.range(-0.6f, 0.6f);
      if (itemDef(id).flags & F_FIXED) it.st = IState::Planted;
      if (itemDef(id).flags & F_HEAVY) it.st = IState::Rest;
      if (served && !(itemDef(id).flags & F_TOOL) && itemDef(id).fuse <= 0 && !isPrecious(id)) potential += itemDef(id).pts / 2;   // precious things are a bonus, not part of the quota
    }
    // front furniture: mailbox, hedges, picket fence, gnome (or the place's own)
    if (!placeYard(li)) {
      V3 mp = world.route.posAt(L.s + 5.2f, L.side * 7.0f);
      int k = spawnItem(ItemId::Mailbox, mp, v3(), li); items[k].st = IState::Planted; items[k].yaw = L.yaw;
      for (int h = 0, n = rng.chance(0.5f) ? 2 : 1; h < n; h++) {
        V3 hp = world.route.posAt(L.s + (h == 0 ? -7.f : 7.f), L.side * 9.3f);
        int q = spawnItem(ItemId::Hedge, hp, v3(), li); items[q].st = IState::Planted; items[q].yaw = L.yaw;
      }
      if (rng.chance(0.45f)) {
        for (float a = -5.5f; a <= 5.5f; a += 2.0f) {
          if (std::fabs(a - 0.5f) < 2.0f) continue;
          V3 fp = world.route.posAt(L.s + a, L.side * 8.8f);
          int q = spawnItem(ItemId::Fence, fp, v3(), li); items[q].st = IState::Planted; items[q].yaw = world.route.yawAt(L.s) + PI_F * 0.5f; items[q].bonus = true;
        }
      }
      if (rng.chance(0.45f)) {
        V3 gp = world.route.posAt(L.s + rng.range(-3.f, 3.f), L.side * rng.range(10.f, 12.5f));
        int q = spawnItem(rng.chance(0.55f) ? ItemId::Gnome : ItemId::Flamingo, gp, v3(), li); items[q].st = IState::Planted;
      }
    }
    // resident
    Resident r; r.kind = L.res; r.lot = li;
    r.col = Color{(unsigned char)rng.irange(120, 255), (unsigned char)rng.irange(120, 255), (unsigned char)rng.irange(120, 255), 255};
    r.outfit = rng.i(4);
    V3 door = world.route.posAt(L.s, L.side * 13.8f);
    V3 yard = world.route.posAt(L.s + rng.range(-2.f, 2.f), L.side * rng.range(10.5f, 12.f));
    r.pos = door;
    switch (r.kind) {
      case ResKind::Bathrobe: r.pos = door; break;
      case ResKind::GnomeFan: {
        r.pos = yard;
        int q = spawnItem(ItemId::Gnome, world.route.posAt(L.s + 3.f, L.side * 11.f), v3(), li); items[q].st = IState::Planted; r.look2 = q; break; }
      case ResKind::PoolSleeper: {
        V3 pp = world.route.posAt(L.s - 1.f, L.side * 11.6f);
        int q = spawnItem(ItemId::Pool, pp, v3(), li); items[q].st = IState::Rest; r.pos = pp; r.look2 = q; r.st = ResState::Sleep; break; }
      case ResKind::Yoga: r.pos = yard; break;
      case ResKind::Griller: {
        V3 bp = world.route.posAt(L.s - 3.f, L.side * 11.8f);
        int q = spawnItem(ItemId::Bbq, bp, v3(), li); r.look2 = q; r.pos = bp + rightOf(L.yaw) * 1.4f; break; }
      case ResKind::Kite: r.pos = yard; break;
      case ResKind::Binocular: r.pos = door; break;
      case ResKind::Grandma: r.pos = door; break;
      default: break;
    }
    r.home = r.pos; r.yaw = L.yaw;
    res.push_back(r);
  }
  // truck racks start empty so the first spawn happens at once
  for (int k = 0; k < 2; k++) rackT[k] = 99;
}

void Game::updateItems(float dt) {
  // extinguisher racks on the truck
  for (int k = 0; k < 2; k++) {
    int ri = rackItem[k];
    bool ok = ri >= 0 && ri < (int)items.size() && items[ri].alive;
    if (!ok) {
      rackT[k] += dt;
      if (rackT[k] > 6.f) {
        int i = spawnItem(ItemId::Extinguisher, truckLocal(v3(k == 0 ? -1.5f : 1.5f, 1.4f, -0.2f)), v3(), -1);
        items[i].pinned = k; items[i].st = IState::Planted; items[i].owned = false; items[i].yaw = tr.yaw;
        rackItem[k] = i; rackT[k] = 0;
      }
    } else if (items[ri].pinned != k && items[ri].st == IState::Rest && distXZ(items[ri].pos, tr.pos) > 50.f) {
      killItem(ri);
    }
  }
  // wind
  windPhase += dt;
  const Mood& md = mood(cfg.shift);
  float base = md.wind * 2.5f;
  float gust = windT > 0 ? 11.f * smooth(windT / 1.f) : 0.f;
  windT = std::max(0.f, windT - dt);
  float wa = std::sin(windPhase * 0.13f) * 1.2f;
  float wxx = std::sin(wa) * (base + gust), wzz = std::cos(wa) * (base + gust);
  if (windT > 0) { wxx = windX; wzz = windZ; }
  else { windX = wxx; windZ = wzz; }
  float wmag = std::sqrt(windX * windX + windZ * windZ);

  const float G = gravity();
  for (int i = 0; i < (int)items.size(); i++) {
    Item& it = items[i];
    if (!it.alive) continue;
    const ItemDef& d = itemDef(it.id);
    it.squash *= std::exp(-8.f * dt);
    it.flash = std::max(0.f, it.flash - dt * 3.f);
    it.life += dt;
    it.grabbedCd = std::max(0.f, it.grabbedCd - dt);
    if (it.pinned >= 0) {
      it.pos = truckLocal(v3(it.pinned == 0 ? -1.5f : 1.5f, 1.4f, -0.2f)); it.yaw = tr.yaw; it.vel = v3();
      it.st = IState::Planted;
      continue;
    }
    if (it.st == IState::Held) {
      it.bounces = 0;
      Player& a = pl[std::max(0, it.h1)];
      if (it.h1 < 0 || !a.joined || a.held != i) {
        // orphaned
        if (it.h2 >= 0 && pl[it.h2].held == i) { it.h1 = it.h2; it.h2 = -1; continue; }
        it.st = IState::Fly; it.h1 = it.h2 = -1; continue;
      }
      V3 pos1 = a.pos + fwdFromYaw(a.yaw) * (d.flags & F_HEAVY ? 0.95f : 0.85f) + v3(0, (d.flags & F_HEAVY ? 0.9f : 1.05f) + std::sin(a.walkPh * 2.f) * 0.05f, 0);
      if (it.h2 >= 0 && pl[it.h2].joined && pl[it.h2].held == i) {
        Player& b = pl[it.h2];
        V3 pos2 = b.pos + fwdFromYaw(b.yaw) * 0.85f + v3(0, 1.0f, 0);
        it.pos = (pos1 + pos2) * 0.5f;
        // pull players together if they stray
        V3 dd = b.pos - a.pos; dd.y = 0; float l = lenXZ(dd);
        if (l > 3.2f) { V3 n = dd * (1.f / l); float pull = (l - 3.2f) * 4.f * dt; a.pos = a.pos + n * pull; b.pos = b.pos - n * pull; }
        it.yaw = yawFromDir(dd.x, dd.z) + PI_F * 0.5f;
      } else {
        it.h2 = -1;
        it.pos = pos1; it.yaw = a.yaw;
      }
      it.vel = v3(); it.pitch = it.roll = 0;
      if (it.fire > 0 && a.st == PState::Walk && rng.chance(dt * 1.2f)) ignitePlayer(a);
      if (it.fuse > 0) { it.fuseT = 0; }
      continue;
    }
    if (it.st == IState::Stolen) { continue; }
    // fuse of a primed item that is out of the hopper
    if (it.fuse > 0) {
      it.fuse -= dt;
      if (rng.chance(dt * 6.f)) fx(FxKind::Spark, it.pos + v3(0, d.h, 0), 1, v3(0, 2, 0));
      if (it.fuse < 4.f && rng.chance(dt * 4.f)) sfx(Sfx::Tick, it.pos, 1.f + (4.f - it.fuse) * 0.2f, 0.5f);
      if (it.fuse <= 0) {
        V3 at = it.pos; ItemId id = it.id; killItem(i);
        if (id == ItemId::Fireworks) { applyReaction(Reaction::Fireworks, at, -1); explodeAt(at, 3.f, 4.f, 3.f, 1); }
        else explodeAt(at, id == ItemId::Propane ? 7.f : 5.f, id == ItemId::Propane ? 12.f : 8.f, id == ItemId::Propane ? 12.f : 8.f, 2);
        continue;
      }
    }
    if (it.st == IState::Planted) {
      // truck bulldozes through planted things
      if (distXZ(it.pos, tr.pos) < 8.f && truckSolidHit(it.pos, d.r * 0.7f)) {
        float sp = lenXZ(tr.vel);
        if (sp > 1.2f) {
          it.st = IState::Fly; it.vel = tr.vel * 1.05f + v3(rng.range(-2.f, 2.f), 5.f, rng.range(-2.f, 2.f)); it.spinP = rng.range(-8, 8);
          sfx(Sfx::Crash, it.pos, 1.f, 0.8f); pop("SMASH!", it.pos + v3(0, 1.5f, 0), Color{255, 230, 60, 255}, 1.1f); fx(FxKind::Dust, it.pos, 8);
          if (it.lot >= 0 && it.owned) complain(it.lot, "truck", it.pos, &it);
          beat(21);
        }
      }
      continue;
    }
    // ---- free body ----
    bool asleep = it.st == IState::Rest && lenXZ(it.vel) < 0.05f && it.pos.y <= 0.001f && std::fabs(it.vel.y) < 0.05f && it.spinP == 0 && it.spinR == 0 && !zg.on;
    bool lightWind = (d.flags & F_LIGHT) && wmag > 3.f;
    if (asleep && !lightWind) {
      // still check the truck rolling over it
      if (distXZ(it.pos, tr.pos) < 7.f && truckSolidHit(it.pos, d.r * 0.5f)) { /* fallthrough to collision handling */ }
      else continue;
    }
    if (lightWind) { it.vel.x += windX * 0.5f * dt; it.vel.z += windZ * 0.5f * dt; if (wmag > 8.f && it.id == ItemId::Umbrella) it.vel.y += 14.f * dt; it.st = IState::Fly; }
    if ((d.flags & F_BIN) && wmag > 9.f && rng.chance(dt * 0.4f)) { it.vel.x += windX * 0.4f; it.vel.z += windZ * 0.4f; it.st = IState::Fly; }
    const bool boing = goals.twist == (int)Twist::Boing;      // BOING DAY: rubber everything
    if (zg.on) zgItem(*this, it, i, dt);
    it.vel.y -= G * dt;
    it.pos = it.pos + it.vel * dt;
    if (it.vel.y != 0 || it.pos.y > 0) it.airT += dt;
    bool onGround = false;
    if (it.pos.y <= 0) {
      it.pos.y = 0;
      if (it.vel.y < -2.5f) {
        float rest = (d.flags & F_BIN) ? 0.3f : ((d.flags & F_LIGHT) ? 0.5f : 0.35f);
        if (it.id == ItemId::Trampoline) rest = 0.8f;
        if (boing) rest = 0.78f;
        it.vel.y = -it.vel.y * rest; it.squash = 0.5f;
        if (it.airT > 0.25f) { it.bounces++; if (boing) { it.vel.x *= 0.92f; it.vel.z *= 0.92f; fx(FxKind::Star, it.pos, 2); } }
        if (-it.vel.y > 2.f || true) {
          if (it.airT > 0.25f) {
            Sfx s = (d.flags & F_BIN) ? Sfx::Clang : ((d.flags & F_LIGHT) ? Sfx::Boing : Sfx::Drop);
            if (boing) s = Sfx::Boing;
            if (it.id == ItemId::Piano) s = Sfx::PianoGliss;
            sfx(s, it.pos, 0.8f + rng.f() * 0.5f, std::min(1.f, 0.3f + std::fabs(it.vel.y) * 0.1f));
          }
        }
        it.spinP *= 0.5f; it.spinR *= 0.5f;
      } else { it.vel.y = 0; onGround = true; }
    }
    if (onGround) {
      float damp = (d.flags & F_ROLLS) ? 0.7f : 4.5f;
      if (it.id == ItemId::Banana) damp = 0.4f;
      for (const Actor& a : actors) if (a.alive && a.k == ActorKind::Slick && distXZ(a.pos, it.pos) < a.r) damp = 0.2f;
      { float sl = slipAt(it.pos); if (sl > 0) damp = std::min(damp, lerpf(damp, 0.15f, sl)); }
      float f = std::exp(-damp * dt);
      it.vel.x *= f; it.vel.z *= f;
      // settle spin
      it.spinP *= std::exp(-6.f * dt); it.spinR *= std::exp(-6.f * dt);
      it.pitch = lerpf(it.pitch, 0.f, dampT(10.f, dt)); it.roll = lerpf(it.roll, 0.f, dampT(10.f, dt));
      if (lenXZ(it.vel) < 0.2f) { it.vel.x = it.vel.z = 0; if (std::fabs(it.spinP) < 0.1f) it.spinP = 0; if (std::fabs(it.spinR) < 0.1f) it.spinR = 0; if (it.st == IState::Fly) { it.st = IState::Rest; it.thrownBy = -1; it.thrownT = 0; it.airT = 0; it.bounces = 0; } }
      if ((d.flags & F_ROLLS) && lenXZ(it.vel) > 0.5f) it.yaw = yawFromDir(it.vel.x, it.vel.z);
    } else {
      it.pitch += it.spinP * dt; it.roll += it.spinR * dt; it.yaw += it.spinY * dt;
    }
    it.spinY *= std::exp(-1.f * dt);
    if (lenXZ(it.vel) > 0.4f && onGround && !(d.flags & F_ROLLS)) it.yaw += it.spinY * dt;
    // world collisions
    {
      V3 n;
      if (world.resolveCircle(it.pos, d.r * 0.8f, &n)) {
        float vn = it.vel.x * n.x + it.vel.z * n.z;
        const float e = boing ? 1.9f : 1.5f;
        if (vn < 0) { it.vel.x -= e * vn * n.x; it.vel.z -= e * vn * n.z; if (vn < -3.f) { it.bounces++; sfx(boing ? Sfx::Boing : Sfx::Bonk, it.pos, 0.9f + rng.f() * 0.4f, 0.6f); it.squash = 0.4f; } }
      }
    }
    // truck
    {
      V3 push;
      if (distXZ(it.pos, tr.pos) < 8.f && it.pos.y < 3.6f && truckSolidHit(it.pos, d.r * 0.6f, &push)) {
        float sp = lenXZ(tr.vel);
        bool heavy = (d.flags & F_HEAVY) != 0;
        if (sp > 2.f) {
          V3 tv = tr.vel;
          it.vel = tv * (heavy ? 0.9f : 1.2f) + v3(rng.range(-2.f, 2.f), heavy ? 3.f : 6.f, rng.range(-2.f, 2.f));
          it.st = IState::Fly; it.spinP = rng.range(-9, 9); it.spinR = rng.range(-5, 5);
          it.pos = it.pos + push;
          sfx(heavy ? Sfx::Crash : Sfx::Bonk, it.pos, 0.8f + rng.f() * 0.5f, 0.9f);
          if (it.id != ItemId::BinEmpty && (rng.chance(0.4f) || heavy)) pop(heavy ? "CRASH!" : "BONK!", it.pos + v3(0, 1.8f, 0), Color{255, 230, 60, 255}, 1.1f);
          if (heavy) hurtTruck(d.mass * 0.9f * (sp / 8.f), "bump", it.pos);
          else if (sp > 8.f) hurtTruck(0.6f, "bump", it.pos, true);
          if (it.lot >= 0 && it.owned && !(d.flags & F_BIN)) complain(it.lot, "truck", it.pos, &it);
          beat(21);
        } else {
          it.pos = it.pos + push * 0.5f;
          // slide under the lift arm: no. just keep it outside.
        }
      }
    }
    // thrown things bonk people and creatures
    if (it.thrownT > 0) it.thrownT -= dt * 0.5f;
    if (it.st == IState::Fly && lenXZ(it.vel) > 4.f && it.pos.y < 2.4f) {
      for (Player& q : pl) {
        if (!q.joined || q.seat != Seat::None || q.st == PState::Tumble || q.st == PState::Fly || q.st == PState::Slurp) continue;
        if (q.idx == it.thrownBy && it.airT < 0.35f) continue;
        if (distXZ(q.pos, it.pos) < 0.75f + d.r * 0.5f && it.pos.y < 2.0f) {
          if (steadyFeet(q)) wobble(q, normXZ(it.vel) * 5.f); else tumble(q, tune::TUMBLE_TIME * 0.8f, normXZ(it.vel) * 5.f + v3(0, 3, 0));
          if (!steadyFeet(q)) pop("BOINK!", q.pos + v3(0, 2.6f, 0), Color{255, 230, 60, 255}, 1.3f);
          it.vel = it.vel * -0.3f + v3(0, 3, 0); beat(19);
          break;
        }
      }
      for (Resident& rs : res) {
        if (rs.st == ResState::Attack || rs.fallen > 0 || rageBusy(rs.st)) continue;
        if (distXZ(rs.pos, it.pos) < 1.0f && it.pos.y < 2.2f) {
          it.vel = it.vel * -0.3f + v3(0, 3, 0);      // it bounces off with a boing; the neighbour just blinks
          sfx(Sfx::Boing, rs.pos, 1.f); pop("BOING!", rs.pos + v3(0, 2.2f, 0), Color{255, 230, 60, 255}, 1.f);
          complain(rs.lot, "hit", rs.pos);
        }
      }
    }
    // the hopper eats things that fly or roll into its mouth
    {
      bool eat = false;
      if (it.forceFeed) {
        if (dist2XZ(it.pos, it.feedTarget) < 2.6f && std::fabs(it.pos.y - it.feedTarget.y) < 2.6f) eat = true;
        else if (it.airT > 2.5f && onGround) { it.forceFeed = false; }
        // Fly past: feeding window by horizontal proximity to the hopper itself
        if (!eat && distXZ(it.pos, hopperPos()) < 1.9f && it.pos.y < 3.6f && it.vel.y < 1.f) eat = true;
      } else if (!(d.flags & F_TOOL) && (!zg.on || it.thrownBy >= 0) && it.life > 0.8f && lenXZ(it.vel) > 1.2f && distXZ(it.pos, hopperPos()) < (zg.on || (goals.twist == (int)Twist::Boing && it.thrownBy >= 0 && it.bounces > 0) ? 2.7f : 1.7f) && it.pos.y < 3.4f && !it.junk) {
        eat = true;
      }
      if (eat && it.id != ItemId::BinEmpty) { feedItem(i, it.thrownBy); continue; }
      if (eat && it.id == ItemId::BinEmpty && it.forceFeed) { feedItem(i, it.thrownBy); continue; }
    }
    // far out of the world: bring home
    if (std::fabs(it.pos.x) > 3000 || std::fabs(it.pos.z) > 3000) { killItem(i); continue; }
    // items stuck on high roofs
    if (it.pos.y > 80) { killItem(i); continue; }
  }
}

void Game::updateFire(float dt) {
  const Mood& md = mood(cfg.shift);
  float rain = md.rain ? 0.45f : 1.f;
  int burning = 0;
  for (int i = 0; i < (int)items.size(); i++) {
    Item& it = items[i];
    if (!it.alive || it.fire <= 0) continue;
    burning++;
    const ItemDef& d = itemDef(it.id);
    it.burnT += dt;
    it.fire = std::min(1.f, it.fire + dt * 0.6f);
    V3 top = it.pos + v3(rng.range(-0.3f, 0.3f), d.h * 0.7f, rng.range(-0.3f, 0.3f));
    if (rng.chance(dt * 16)) fx(FxKind::Fire, top, 1, v3(0, 2.4f, 0), Color{255, 160, 50, 255}, 0.7f + d.r * 0.7f);
    if (rng.chance(dt * 4)) fx(FxKind::Smoke, top + v3(0, 0.5f, 0), 1);
    if (rng.chance(dt * 1.0f)) sfx(Sfx::Crackle, it.pos, 0.8f + rng.f() * 0.5f, 0.45f);
    if (md.rain && rng.chance(dt * 0.15f)) { it.fire = 0; fx(FxKind::Smoke, it.pos, 6); continue; }
    // volatile things blow up when they cook
    if ((it.id == ItemId::Propane || it.id == ItemId::Fireworks || it.id == ItemId::Battery || it.id == ItemId::Barrel) && it.burnT > 2.5f) {
      V3 at = it.pos; ItemId id = it.id; killItem(i);
      if (id == ItemId::Fireworks) applyReaction(Reaction::Fireworks, at, -1);
      explodeAt(at, id == ItemId::Propane ? 7.f : 5.f, 10.f, 10.f, 2);
      continue;
    }
    // spread
    for (int j = 0; j < (int)items.size(); j++) {
      Item& o = items[j];
      if (j == i || !o.alive || o.fire > 0) continue;
      if (!((itemDef(o.id).flags & F_FLAM) || o.id == ItemId::Barrel)) continue;
      if (dist2XZ(o.pos, it.pos) < 3.2f * 3.2f && rng.chance(dt * 0.55f * rain)) ignite(j);
    }
    for (Player& p : pl) {
      if (!p.joined || p.burn > 0 || p.seat != Seat::None) continue;
      if (distXZ(p.pos, it.pos) < 1.3f + d.r && rng.chance(dt * 1.4f * rain)) ignitePlayer(p);
    }
    if (distXZ(it.pos, tr.pos) < 8.f && truckSolidHit(it.pos, 1.6f) && rng.chance(dt * 0.9f * rain)) igniteTruck(0.12f);
    if (it.burnT > (it.id == ItemId::Hedge ? 12.f : 8.f)) {
      fx(FxKind::Smoke, it.pos + v3(0, 1, 0), 12); pop("poof", it.pos + v3(0, 1.5f, 0), Color{200, 200, 200, 255}, 0.8f);
      sfx(Sfx::Extinguish, it.pos, 0.7f, 0.5f);
      killItem(i);
    }
  }
  // the truck itself
  if (tr.fire > 0) {
    if (rng.chance(dt * 18)) fx(FxKind::Fire, truckLocal(v3(rng.range(-1.2f, 1.2f), rng.range(1.f, 3.f), rng.range(-3.f, 3.f))), 1, v3(0, 3, 0), Color{255, 150, 40, 255}, 1.f);
    if (rng.chance(dt * 6)) fx(FxKind::Smoke, truckLocal(v3(rng.range(-1.2f, 1.2f), 3.2f, rng.range(-3.f, 3.f))), 1);
    if (rng.chance(dt * 1.2f)) sfx(Sfx::Crackle, tr.pos, 0.8f, 0.6f);
    if (md.rain) tr.fire = std::max(0.f, tr.fire - 0.02f * dt);
    else if (tr.fire > 0.15f) tr.fire = std::min(1.f, tr.fire + 0.015f * dt);
    // sets fire to anything flammable beside it
    for (int j = 0; j < (int)items.size(); j++) {
      Item& o = items[j];
      if (!o.alive || o.fire > 0 || o.pinned >= 0 || !(itemDef(o.id).flags & F_FLAM)) continue;
      if (distXZ(o.pos, tr.pos) < 5.f && rng.chance(dt * 0.4f * tr.fire)) ignite(j);
    }
  }
  burning = burning + (tr.fire > 0 ? 1 : 0);
  (void)burning;
}

}  // namespace cc
