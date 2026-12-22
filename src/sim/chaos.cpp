#include "sim/game.hpp"

namespace cc {

static const char* kEventNames[EVENT_TYPES] = {
  "raccoon", "rolling_bin", "grandma", "dog_thief", "goose", "hydrant", "mower", "brakes_fail", "crusher_jam", "dino",
  "bees", "bbq_rocket", "sinkhole", "gulls", "polka_radio", "juice_slick", "wind_gust", "lightning", "wild_hose"};
const char* eventName(int t) { return (t >= 0 && t < EVENT_TYPES) ? kEventNames[t] : "?"; }

static Player* nearestWalker(Game& g, V3 p, bool skipGus) {
  Player* best = nullptr; float bd = 1e9f;
  for (Player& q : g.pl) {
    if (!q.joined || q.seat != Seat::None || q.st == PState::Slurp || q.st == PState::Catapult) continue;
    if (skipGus && q.ch == 4) continue;
    float d = distXZ(q.pos, p);
    if (d < bd) { bd = d; best = &q; }
  }
  return best;
}

static int nearestLot(Game& g, V3 p) {
  int best = 0; float bd = 1e9f;
  for (int i = 0; i < (int)g.world.lots.size(); i++) { float d = distXZ(g.world.lots[i].center, p); if (d < bd) { bd = d; best = i; } }
  return best;
}

static Actor& addActor(Game& g, ActorKind k, V3 pos, float life) {
  Actor a; a.alive = true; a.k = k; a.pos = pos; a.life = life; a.t = 0; a.hp = 1;
  for (Actor& e : g.actors) if (!e.alive) { e = a; return e; }
  g.actors.push_back(a);
  return g.actors.back();
}

int actorIndex(Game& g, const Actor& a) { return (int)(&a - g.actors.data()); }

void Game::startEvent(int type) {
  V3 focus = tr.pos;
  Player* np = nearestWalker(*this, focus, false);
  if (np && distXZ(np->pos, tr.pos) < 30.f) focus = (np->pos + tr.pos) * 0.5f;
  int li = nearestLot(*this, focus);
  Lot& L = world.lots[li];
  const char* line = nullptr;
  lastEvent = type; lastEventT = t; eventCount[type]++; st.eventsFired++;
  beat(24);
  V3 bannerAt = tr.pos;
  auto banner = [&](const char* txt, V3 at) { bannerAt = at; pop(txt, at + v3(0, 3.6f, 0), Color{255, 90, 90, 255}, 1.5f); };
  switch (type) {
    case 0: {  // raccoon ambush
      int bi = -1; float bd = 1e9f;
      for (int i = 0; i < (int)items.size(); i++) { const Item& it = items[i]; if (!it.alive || it.st == IState::Held || it.st == IState::Planted) continue; if (!(itemDef(it.id).flags & F_BIN) || it.id == ItemId::BinEmpty) continue; float d = distXZ(it.pos, focus); if (d < bd) { bd = d; bi = i; } }
      V3 at = bi >= 0 ? items[bi].pos : lotYardPoint(li, 8.5f, 0);
      if (bi >= 0) { items[bi].vel = v3(0, 6, 0); items[bi].st = IState::Fly; items[bi].spinP = 8.f; sfx(Sfx::Clang, at, 1.2f); }
      Actor& a = addActor(*this, ActorKind::Raccoon, at + v3(0, 0.5f, 0), 30.f);
      a.vel = v3(0, 7, 0); a.state = 0; a.hp = 1.0f; a.target = np ? np->idx : 0;
      sfx(Sfx::Chitter, at, 1.f, 1.f); banner("RACCOON AMBUSH!", at); line = "A raccoon! Tickle it to get the loot back.";
      break; }
    case 1: {  // runaway bin
      int bi = -1; float bd = 1e9f;
      for (int i = 0; i < (int)items.size(); i++) { const Item& it = items[i]; if (!it.alive || it.st == IState::Held || it.st == IState::Planted) continue; if (!(itemDef(it.id).flags & F_BIN) || it.id == ItemId::BinEmpty) continue; float d = distXZ(it.pos, focus); if (d < bd) { bd = d; bi = i; } }
      if (bi < 0) { windT = 3; windX = 8; windZ = 0; break; }
      Item& it = items[bi];
      float ry = world.route.yawAt(L.s);
      V3 dir = fwdFromYaw(ry) * (rng.chance(0.5f) ? 1.f : -1.f);
      it.vel = dir * 9.f + v3(0, 3, 0); it.st = IState::Fly; it.rolling = true;
      sfx(Sfx::Whoosh, it.pos, 0.8f); banner("RUNAWAY BIN!", it.pos); line = "Bin on the loose!";
      fx(FxKind::Dust, it.pos, 8);
      break; }
    case 2: {  // grandma
      // whoever is nearest the crew and not busy: grandma if she is within reach, otherwise the closest neighbour (the hug is the joke)
      int ri = -1; float rbd = 1e9f;
      for (int i = 0; i < (int)res.size(); i++) {
        const Resident& q = res[i];
        if (q.st == ResState::Sleep || q.st == ResState::Attack || rageBusy(q.st)) continue;
        float d = distXZ(q.pos, focus) - (q.kind == ResKind::Grandma ? 14.f : 0.f);
        if (d < rbd) { rbd = d; ri = i; }
      }
      if (ri < 0) ri = rng.i((int)res.size());
      Resident& r = res[ri];
      r.st = ResState::Attack; r.t = 24.f; r.look = 0;
      bool gran = r.kind == ResKind::Grandma;
      sfx(Sfx::GrannyBlah, r.pos, 0.8f, 1.f); say(200 + ri, gran ? "GET OFF MY LAWN!" : "GROUP HUG!", 3.f); banner(gran ? "ANGRY GRANDMA!" : "HUG ATTACK!", r.pos);
      line = gran ? "She has a handbag. Respect it." : "He just wants a hug. A very big one.";
      break; }
    case 3: {  // dog steals
      V3 at = lotYardPoint(li, 12.f, rng.range(-4.f, 4.f));
      Actor& a = addActor(*this, ActorKind::Dog, at, 26.f); a.state = 0; a.hp = 1;
      sfx(Sfx::Yip, at, 1.f, 1.f); banner("THIEF DOG!", at);
      line = "That dog has a plan. Tickle it!";
      break; }
    case 4: {  // goose
      V3 at = focus + rotY(v3(rng.range(-8.f, 8.f), 0, rng.range(10.f, 15.f)), rng.f() * TAU_F);
      Actor& a = addActor(*this, ActorKind::Goose, at, 24.f); a.hp = 2.f; a.state = 0; a.aux = v3(rng.chance(0.5f) ? 1.f : 0.f, 0, 0);
      sfx(Sfx::GooseHonk, at, 1.2f, 1.f); banner("VISITING GOOSE!", at);
      line = "A goose. It means well.";
      break; }
    case 5: {  // hydrant geyser
      const Prop* best = nullptr; float bd = 1e9f;
      for (const Prop& p : world.props) if (p.kind == PropKind::Hydrant && !p.gone) { float d = distXZ(p.pos, focus); if (d < bd) { bd = d; best = &p; } }
      if (!best) break;
      Actor& a = addActor(*this, ActorKind::Geyser, best->pos, 7.5f); a.r = 2.4f; a.state = 0;
      sfx(Sfx::Splash, best->pos, 0.7f, 1.f); sfx(Sfx::Clang, best->pos, 0.8f, 1.f); banner("HYDRANT BURST!", best->pos);
      line = "Geyser! Boop the hydrant to close it.";
      break; }
    case 6: {  // runaway lawnmower
      int mi = -1; float bd = 1e9f;
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].id == ItemId::Lawnmower && items[i].st != IState::Held) { float d = distXZ(items[i].pos, focus); if (d < bd && d < 24.f) { bd = d; mi = i; } }
      V3 at;
      if (mi >= 0) { at = items[mi].pos; killItem(mi); } else at = lotYardPoint(li, 11.f, 0);
      Actor& a = addActor(*this, ActorKind::Mower, at, 11.f); a.r = 0.9f; a.aux = at; a.state = 0;
      sfx(Sfx::Chomp, at, 0.6f, 1.f); banner("RUNAWAY MOWER!", at); line = "It mows. Boop it to switch it off.";
      break; }
    case 7: {  // brakes fail
      tr.fx[(int)TFx::Brakes] = 7.f; sfx(Sfx::RecordScratch, tr.pos, 1.f, 0.9f); banner("BRAKES FAILED!", tr.pos);
      line = "Whoops. Wrench the engine!";
      break; }
    case 8: {  // crusher jam
      tr.jamT = 4.f; tr.fx[(int)TFx::Jam] = 4.f; sfx(Sfx::Clang, tr.pos, 0.6f, 1.f); banner("CRUSHER JAM!", hopperPos());
      for (int i = 0; i < 3; i++) ejectFromHopper(rng.chance(0.5f) ? ItemId::Banana : ItemId::Pizza, 1.1f);
      line = "Stuck! Whack the back (R) three times.";
      break; }
    case 9: {  // inflatable dino
      V3 at = lotYardPoint(li, 12.f, 3.f);
      Actor& a = addActor(*this, ActorKind::Dino, at, 32.f); a.hp = 3.f; a.state = 0; a.r = 1.6f;
      sfx(Sfx::SlideUp, at, 0.6f, 1.f); sfx(Sfx::Squeak, at, 0.4f, 1.f); banner("BIG DINO ON THE LOOSE!", at);
      line = "Roar. (It's inflatable.) Boop it three times!";
      break; }
    case 10: {  // bee swarm
      V3 at = lotYardPoint(li, 10.f, rng.range(-3.f, 3.f));
      Actor& a = addActor(*this, ActorKind::Bees, at + v3(0, 1.5f, 0), 15.f); a.hp = 1.2f;
      sfx(Sfx::Buzz, at, 1.f, 1.f); banner("BEES!", at);
      line = "BZZZ! Honk the horn or spray them!";
      break; }
    case 11: {  // BBQ rocket
      int bi = -1; float bd = 1e9f;
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].id == ItemId::Bbq && items[i].st != IState::Held) { float d = distXZ(items[i].pos, focus); if (d < bd && d < 24.f) { bd = d; bi = i; } }
      if (bi < 0) bi = spawnItem(ItemId::Bbq, lotYardPoint(li, 11.f, 0), v3(), li);
      Item& it = items[bi];
      V3 dir = normXZ(focus - it.pos); if (lenXZ(dir) < 0.1f) dir = v3(1, 0, 0);
      dir = rotY(dir, rng.range(-0.5f, 0.5f));
      it.vel = dir * 11.f + v3(0, 15.f, 0); it.st = IState::Fly; it.spinP = 6.f; it.fuse = 2.6f; it.owned = false;
      it.fire = 0.3f; it.burnT = 0;
      sfx(Sfx::FireWhoosh, it.pos, 0.7f, 1.f); sfx(Sfx::FireworkWhistle, it.pos, 0.8f, 1.f); banner("BBQ ROCKET!", it.pos);
      line = "Propane plus grill equals lift-off.";
      break; }
    case 12: {  // sinkhole
      V3 at = focus + rotY(v3(rng.range(-3.f, 3.f), 0, rng.range(8.f, 12.f)), world.route.yawAt(L.s));
      Actor& a = addActor(*this, ActorKind::Sinkhole, at, 10.f); a.r = 2.5f;
      sfx(Sfx::Rumble, at, 0.7f, 1.f); banner("SINKHOLE!", at); line = "The ground is hungry too.";
      break; }
    case 13: {  // seagulls
      Actor& a = addActor(*this, ActorKind::Gulls, tr.pos + v3(0, 8, 0), 17.f); a.t2 = 0;
      sfx(Sfx::Screech, tr.pos, 1.f, 1.f); banner("SEAGULLS!", tr.pos); line = "Seagulls! Honk the horn twice.";
      break; }
    case 14: {  // polka radio
      tr.fx[(int)TFx::Polka] = 26.f; polkaT = 26.f; sfx(Sfx::RecordScratch, tr.pos, 1.f, 1.f); banner("RADIO STUCK ON POLKA!", tr.pos);
      for (Resident& r : res) if (distXZ(r.pos, tr.pos) < 35.f && r.st != ResState::Sleep) { r.st = ResState::Dance; r.t = 8.f; }
      line = "Oompah! Hit my engine to fix it!";
      break; }
    case 15: {  // slick
      V3 at = world.route.posAt(tr.s + rng.range(8.f, 18.f), rng.range(-2.f, 2.f));
      Actor& a = addActor(*this, ActorKind::Slick, at, 15.f); a.r = 5.2f;
      sfx(Sfx::Squelch, at, 0.7f, 1.f); banner("GARBAGE JUICE!", at); line = "Slippery when gross.";
      break; }
    case 16: {  // wind gust
      float ang = rng.f() * TAU_F; windX = std::sin(ang) * 10.f; windZ = std::cos(ang) * 10.f; windT = 6.f;
      sfx(Sfx::Whoosh, tr.pos, 0.5f, 1.f); banner("WIND GUST!", tr.pos); fx(FxKind::Leaf, focus + v3(0, 2, 0), 60, v3(windX, 2, windZ), Color{230, 140, 50, 255});
      line = "Hold onto your hats!";
      break; }
    case 17: {  // lightning
      V3 at = focus;
      float k = rng.f();
      if (k < 0.3f) at = tr.pos;
      else {
        float bd = 1e9f;
        for (const Prop& p : world.props) if (!p.gone && (p.kind == PropKind::Tree || p.kind == PropKind::Lamp || p.kind == PropKind::Pine) && distXZ(p.pos, focus) < bd) { bd = distXZ(p.pos, focus); at = p.pos; }
      }
      Event e; e.k = EvKind::Flash; e.p = at; e.f = 1; events.push_back(e);
      lightning = 1.f;
      Actor& a = addActor(*this, ActorKind::Bolt, at, 0.4f); a.t = 0;
      sfx(Sfx::Thunder, at, 1.f, 1.f); sfx(Sfx::Zap, at, 0.8f, 1.f); doShake(0.8f);
      explodeAt(at, 4.5f, 3.f, 0, 2);
      if (distXZ(at, tr.pos) < 4.5f) { hurtTruck(7.f, "lightning", at); tr.fx[(int)TFx::Zapped] = 2.f; igniteTruck(0.25f); }
      banner("KRAKA-BOOM!", at); line = "Spooky. And very flammable.";
      break; }
    case 18: {  // wild hose
      V3 at = lotYardPoint(li, 10.5f, 0);
      Actor& a = addActor(*this, ActorKind::Geyser, at, 9.f); a.r = 1.6f; a.state = 1; a.aux = at;
      sfx(Sfx::Splash, at, 1.2f, 1.f); banner("WILD HOSE!", at); line = "The hose has opinions. Boop it twice.";
      break; }
    default: break;
  }
  {   // bookkeeping only (never read by the simulation): was the thing close enough for a player to see it?
    float bd = 1e9f; for (const Player& p : pl) if (p.joined && p.ctl != Ctl::Buddy) bd = std::min(bd, distXZ(p.pos, bannerAt));
    evSeenN++; if (bd < 24.f) evSeenNear++; if (evFirstT < 0) evFirstT = t; evDist.push_back({t, bd});
  }
  if (line && rng.chance(0.8f)) { say(100, line, 3.2f, true); garyCd = 3.f; }
}

void Game::updateChaos(float dt) {
  const Mood& md = mood(cfg.shift);
  float diff = cfg.difficulty == 0 ? 0.6f : (cfg.difficulty == 2 ? 1.25f : 1.f);
  float scale = cfg.chaos * md.chaos * diff * goalsChaosMul();
  if (scale <= 0.001f) return;
  // phases: quiet -> build -> peak -> breather
  static const float phaseLen[4] = {16.f, 30.f, 24.f, 20.f};
  static const float phaseGap[4] = {17.f, 10.5f, 6.f, 24.f};
  dirPhaseT += dt;
  if (dirPhaseT > phaseLen[dirPhase]) { dirPhaseT = 0; dirPhase = (dirPhase + 1) % 4; }
  // count running event things
  int act = 0;
  for (const Actor& a : actors) if (a.alive && a.k != ActorKind::Cat && a.k != ActorKind::Toilet && a.k != ActorKind::Bolt) act++;
  for (const Resident& r : res) if (r.st == ResState::Attack) act++;
  if (tr.fx[(int)TFx::Brakes] > 0 || tr.fx[(int)TFx::Polka] > 0 || windT > 0) act++;
  activeEvents = act;
  dirT -= dt;
  if (dirT > 0 || t < 8.f || tr.panic || spHold || sp.k != SpKind::None) return;
  int maxAct = (dirPhase == 2 ? 2 : 1) + goalsExtraAct();
  if (act >= maxAct) { dirT = 1.f; return; }
  // weights
  float w[EVENT_TYPES];
  for (int i = 0; i < EVENT_TYPES; i++) w[i] = 1.f;
  w[17] = md.rain ? 2.2f : 0.f;
  w[16] = md.wind > 0.4f ? 2.f : 0.4f;
  w[15] = md.night ? 1.6f : 0.8f;
  w[11] = 0.8f; w[7] = 0.8f; w[8] = 0.9f;
  placeEventWeights(w);
  if (tr.stab < 30.f) { w[11] = w[17] = w[7] = w[6] = 0.1f; }
  if (lastEvent >= 0) w[lastEvent] = 0.f;
  if (eventCount[4] >= 1) w[4] = 0.f;   // the goose visits once per shift
  // calm events lower the pressure in the breather
  if (dirPhase == 3) { w[11] = w[17] = w[7] = w[9] = w[6] = 0.1f; }
  float tot = 0; for (float x : w) tot += x;
  float r = rng.f() * tot; int pick = 0;
  for (int i = 0; i < EVENT_TYPES; i++) { r -= w[i]; if (r <= 0) { pick = i; break; } }
  if (st.eventsFired == 0) {   // the opening gag: something friendly and close, never a far-away or scary thing
    static const int opener[] = {1, 3, 0, 12, 13};
    pick = opener[rng.i(5)];
  }
  startEvent(pick);
  dirT = phaseGap[dirPhase] / scale * rng.range(0.8f, 1.25f);
  if (t < 60.f) dirT = std::min(dirT, 11.f * rng.range(0.8f, 1.25f));      // the first minute is not a quiet one
  dirT = std::max(dirT, tune::DIRECTOR_MIN_GAP * 0.45f);
}

void Game::updateActors(float dt) {
  lightning = std::max(0.f, lightning - dt * 2.5f);
  polkaT = std::max(0.f, polkaT - dt);
  for (int ai = 0; ai < (int)actors.size(); ai++) {
    Actor& a = actors[ai];
    if (!a.alive) continue;
    a.t += dt; a.life -= dt;
    if (a.life <= 0 && a.k != ActorKind::Dino && a.k != ActorKind::Mower && a.k != ActorKind::Goose) { a.alive = false; continue; }
    switch (a.k) {
      case ActorKind::Raccoon: {
        if (a.state == 0) {
          Player* tg = (a.target >= 0 && a.target < 2 && pl[a.target].joined && pl[a.target].seat == Seat::None) ? &pl[a.target] : nearestWalker(*this, a.pos, false);
          if (!tg) { a.state = 3; break; }
          a.target = tg->idx;
          if (tg->ch == 4) { a.state = 2; a.t = 0; break; }
          V3 d = tg->pos - a.pos; d.y = 0; float l = lenXZ(d);
          a.vel.y -= 22.f * dt; a.pos.y = std::max(0.f, a.pos.y + a.vel.y * dt);
          if (a.pos.y <= 0) a.vel.y = 0;
          if (l > 0.01f) { a.pos = a.pos + d * (6.8f * dt / l); a.yaw = yawFromDir(d.x, d.z); }
          if (l < 1.1f) {
            if (tg->held >= 0) {
              int k = tg->held; dropHeld(*tg, true);
              Item& it = items[k]; it.st = IState::Stolen; a.item = k;
              pop("YOINK!", a.pos + v3(0, 1.8f, 0), Color{255, 230, 60, 255}, 1.2f);
            } else pop("BOO!", a.pos + v3(0, 1.8f, 0), Color{255, 230, 60, 255}, 1.f);
            tumble(*tg, 0.9f, normXZ(tg->pos - a.pos) * 4.f + v3(0, 4, 0));
            sfx(Sfx::Chitter, a.pos, 1.3f, 1.f);
            a.state = 1; a.t = 0;
          }
        } else if (a.state == 1) {
          Player* tg = nearestWalker(*this, a.pos, false);
          V3 away = tg ? normXZ(a.pos - tg->pos) : v3(1, 0, 0);
          away = rotY(away, std::sin(a.t * 6.f) * 0.8f);
          a.pos = a.pos + away * (7.4f * dt); a.yaw = yawFromDir(away.x, away.z);
          a.pos.y = std::fabs(std::sin(a.t * 14.f)) * 0.25f;
          world.resolveCircle(a.pos, 0.4f);
          if (a.item >= 0 && items[a.item].alive) { items[a.item].pos = a.pos + v3(0, 0.7f, 0); items[a.item].vel = v3(); }
          if (a.t > 6.f || a.hp <= 0) {
            if (a.item >= 0 && items[a.item].alive) { Item& it = items[a.item]; it.st = IState::Fly; it.vel = v3(rng.range(-2.f, 2.f), 6, rng.range(-2.f, 2.f)); it.owned = false; }
            a.item = -1; a.state = 3; a.t = 0;
            if (a.hp <= 0) { sfx(Sfx::Chitter, a.pos, 1.8f, 1.f); pop("EEEK!", a.pos + v3(0, 1.8f, 0), Color{255, 230, 60, 255}); }
          }
        } else if (a.state == 2) {  // salutes Gus
          if (a.t < 0.1f) { say(300 + ai, "~salute~", 2.5f); sfx(Sfx::Chitter, a.pos, 0.8f, 0.7f); beat(25); }
          if (a.t > 3.f) { a.state = 3; a.t = 0; }
        } else {
          a.pos = a.pos + fwdFromYaw(a.yaw) * (8.f * dt);
          if (a.t > 2.5f) a.alive = false;
        }
        break; }
      case ActorKind::Dog: {
        if (a.state == 0) {
          // find loot: held item of a player or a loose bin/light item
          int tgt = -1; float bd = 1e9f;
          for (int i = 0; i < (int)items.size(); i++) {
            const Item& it = items[i];
            if (!it.alive || it.st == IState::Stolen || it.st == IState::Planted || it.pinned >= 0) continue;
            const ItemDef& d = itemDef(it.id);
            if (!(d.flags & (F_BIN | F_LIGHT)) || (d.flags & F_HEAVY)) continue;
            float dd = distXZ(it.pos, a.pos) + (it.st == IState::Held ? 0.f : 3.f);
            if (dd < bd) { bd = dd; tgt = i; }
          }
          if (tgt < 0) { a.life = 0; break; }
          Item& it = items[tgt];
          V3 d = it.pos - a.pos; d.y = 0; float l = lenXZ(d);
          if (l > 0.01f) { a.pos = a.pos + d * (7.5f * dt / l); a.yaw = yawFromDir(d.x, d.z); }
          a.pos.y = std::fabs(std::sin(a.t * 12.f)) * 0.2f;
          if (rng.chance(dt * 1.2f)) sfx(Sfx::Yip, a.pos, 0.9f + rng.f() * 0.4f, 0.6f);
          if (l < 1.0f) {
            if (it.st == IState::Held) { for (Player& q : pl) if (q.held == tgt) { dropHeld(q, true); tumble(q, 0.8f, normXZ(q.pos - a.pos) * 3.f + v3(0, 3, 0)); } }
            it.st = IState::Stolen; a.item = tgt; a.state = 1; a.t = 0;
            pop("GRAB!", a.pos + v3(0, 1.6f, 0), Color{255, 230, 60, 255}, 1.1f); sfx(Sfx::Yip, a.pos, 1.4f, 1.f); beat(26);
          }
        } else {
          Player* tg = nearestWalker(*this, a.pos, false);
          V3 away = tg ? normXZ(a.pos - tg->pos) : v3(1, 0, 0);
          away = rotY(away, std::sin(a.t * 3.f) * 1.2f);
          a.pos = a.pos + away * (7.2f * dt); a.yaw = yawFromDir(away.x, away.z);
          a.pos.y = std::fabs(std::sin(a.t * 12.f)) * 0.2f;
          world.resolveCircle(a.pos, 0.4f);
          if (a.item >= 0 && items[a.item].alive) { items[a.item].pos = a.pos + v3(0, 0.6f, 0); items[a.item].vel = v3(); }
          if (a.t > 8.f || a.hp <= 0) {
            if (a.item >= 0 && items[a.item].alive) { Item& it = items[a.item]; it.st = IState::Fly; it.vel = v3(rng.range(-2.f, 2.f), 6, rng.range(-2.f, 2.f)); }
            a.alive = false; sfx(Sfx::Yip, a.pos, 1.8f, 0.8f); pop("*drops it*", a.pos + v3(0, 1.8f, 0), Color{220, 220, 220, 255}, 0.8f);
          }
        }
        break; }
      case ActorKind::Goose: {
        // A funny guest, never a pest: it never touches, blocks or knocks anyone. Variant 0 hops on the truck and honks from the roof; variant 1
        // marches along next to a player. A honk, a wave or something to eat makes it a friend that carries bits of litter to the hopper.
        if (a.hp <= 0) {   // sprayed or tickled to the end: a happy honk-fart and off it flaps
          if (a.state != 9) { a.state = 9; a.t = 0; a.vel = v3(rng.range(-4.f, 4.f), 12, rng.range(-4.f, 4.f)); sfx(Sfx::GooseHonk, a.pos, 1.5f, 1.f); sfx(Sfx::FartA, a.pos, 1.5f, 0.8f); pop("HONK-FART!", a.pos + v3(0, 2, 0), Color{255, 230, 60, 255}, 1.4f); fx(FxKind::Dust, a.pos, 12); }
          a.vel.y -= 14.f * dt; a.pos = a.pos + a.vel * dt;
          if (a.t > 2.f) a.alive = false;
          break;
        }
        if (a.item >= 0 && (a.item >= (int)items.size() || !items[a.item].alive)) a.item = -1;
        if (a.life <= 0) {
          if (a.item >= 0) { items[a.item].st = IState::Fly; a.item = -1; }
          a.alive = false; sfx(Sfx::GooseHonk, a.pos, 1.2f, 0.7f); pop("*waddles off happily*", a.pos + v3(0, 2.2f, 0), Color{220, 220, 220, 255}, 0.9f); fx(FxKind::Dust, a.pos, 10); break;
        }
        a.t2 -= dt;
        Player* tg = nearestWalker(*this, a.pos, false);
        // food or a friendly gesture: a new friend
        if (a.state != 1 && a.state != 9) {
          for (Item& it : items) {
            if (!it.alive || it.st == IState::Held || it.st == IState::Stolen || it.pinned >= 0) continue;
            if (!(it.id == ItemId::Banana || it.id == ItemId::Pizza || it.id == ItemId::Beans || it.id == ItemId::Chilli)) continue;
            if (distXZ(it.pos, a.pos) < 2.4f) {
              it.alive = false; pop("NOM!", a.pos + v3(0, 2.2f, 0), Color{255, 230, 60, 255}, 1.2f); sfx(Sfx::Chomp, a.pos, 1.2f, 0.7f);
              a.state = 1; a.t = 0; a.life = std::max(a.life, 14.f); pop("NEW FRIEND!", a.pos + v3(0, 2.8f, 0), Color{255, 160, 255, 255}, 1.3f); fx(FxKind::Note, a.pos + v3(0, 1.6f, 0), 6);
              break;
            }
          }
        }
        if (a.state == 0) {
          if (a.aux.x == 0.f) {   // variant 0: onto the truck's roof
            V3 roof = truckLocal(v3(0.9f, 3.5f, 1.6f));
            V3 d = roof - a.pos; d.y = 0; float l = lenXZ(d);
            if (l > 1.4f && a.aux.y == 0.f) { a.pos = a.pos + d * (5.5f * dt / l); a.yaw = yawFromDir(d.x, d.z); a.pos.y = std::fabs(std::sin(a.t * 9.f)) * 0.12f; }
            else {
              if (a.aux.y == 0.f) { a.aux.y = 1.f; a.t = 0; sfx(Sfx::Sproing, roof, 1.f, 0.6f); pop("HOP!", roof + v3(0, 1.4f, 0), Color{255, 230, 60, 255}, 1.1f); tr.bounce = 0.8f; }
              a.pos = roof; a.pos.y = roof.y + std::sin(a.t * 2.f) * 0.03f; a.yaw = tr.yaw;
              if (a.t2 <= 0) { a.t2 = rng.range(1.3f, 2.2f); sfx(Sfx::GooseHonk, a.pos, 1.f + rng.f() * 0.3f, 0.8f); tr.bounce = 0.7f; fx(FxKind::Note, a.pos + v3(0, 1.f, 0), 2); }
              if (a.t > 7.f) { a.state = 2; a.t = 0; a.pos.y = 0; a.pos = truckLocal(v3(2.8f, 0, 0.f)); sfx(Sfx::Sproing, a.pos, 1.2f, 0.6f); pop("*ta-da*", a.pos + v3(0, 2.2f, 0), Color{255, 230, 60, 255}, 1.f); }
            }
          } else {   // variant 1: marching beside the nearest person, three metres off, in step
            if (tg) {
              V3 side = rotY(fwdFromYaw(tg->yaw), 1.4f) * 2.6f;
              V3 want = tg->pos + side; V3 d = want - a.pos; d.y = 0; float l = lenXZ(d);
              if (l > 0.6f) { a.pos = a.pos + d * (std::min(7.f, 3.f + l * 1.2f) * dt / l); a.yaw = yawFromDir(d.x, d.z); }
              else a.yaw = lerpAngle(a.yaw, tg->yaw, dampT(6, dt));
            }
            a.pos.y = std::fabs(std::sin(a.t * 9.f)) * 0.14f;
            if (a.t2 <= 0) { a.t2 = rng.range(1.6f, 2.6f); sfx(Sfx::GooseHonk, a.pos, 0.9f + rng.f() * 0.3f, 0.7f); pop("honk", a.pos + v3(0, 1.9f, 0), Color{240, 240, 240, 255}, 0.7f); }
            if (a.t > 9.f) { a.state = 2; a.t = 0; }
          }
        } else if (a.state == 2) {   // a victory lap and goodbye
          V3 d = truckLocal(v3(14.f, 0, 4.f)) - a.pos; d.y = 0; float l = lenXZ(d);
          if (l > 1.f) { a.pos = a.pos + d * (6.5f * dt / l); a.yaw = yawFromDir(d.x, d.z); }
          a.pos.y = std::fabs(std::sin(a.t * 11.f)) * 0.2f;
          if (a.t > 3.5f) a.life = std::min(a.life, 0.f);
        } else if (a.state == 1) {   // friend: litter to the hopper
          if (a.item < 0) {
            int bi = -1; float bd = 22.f;
            for (int i = 0; i < (int)items.size(); i++) {
              const Item& it = items[i]; const ItemDef& d = itemDef(it.id);
              if (!it.alive || it.st != IState::Rest || it.pinned >= 0 || !(d.flags & F_LIGHT) || (d.flags & (F_BIN | F_HEAVY | F_FIXED)) || (it.owned && !it.junk && it.lot >= 0)) continue;
              float dd = distXZ(it.pos, a.pos); if (dd < bd) { bd = dd; bi = i; }
            }
            if (bi >= 0) {
              V3 d = items[bi].pos - a.pos; d.y = 0; float l = lenXZ(d);
              if (l > 0.9f) { a.pos = a.pos + d * (6.5f * dt / l); a.yaw = yawFromDir(d.x, d.z); }
              else { a.item = bi; items[bi].st = IState::Stolen; sfx(Sfx::GooseHonk, a.pos, 1.3f, 0.7f); pop("GOT IT!", a.pos + v3(0, 2.2f, 0), Color{255, 230, 60, 255}, 1.1f); }
            } else if (a.t > 4.f) a.life = std::min(a.life, 0.f);
          } else {
            V3 mouth = hopperMouth(); V3 d = mouth - a.pos; d.y = 0; float l = lenXZ(d);
            if (l > 2.2f) { a.pos = a.pos + d * (6.8f * dt / l); a.yaw = yawFromDir(d.x, d.z); items[a.item].pos = a.pos + v3(0, 1.0f, 0); items[a.item].vel = v3(); }
            else { int k = a.item; a.item = -1; items[k].st = IState::Fly; items[k].pos = mouth + v3(0, 1.f, 0); items[k].vel = v3(0, 2, 0); feedItem(k, -1); a.state = 3; a.t = 0; a.aux.z += 1.f; pop("HONK-DUNK!", a.pos + v3(0, 2.4f, 0), Color{255, 230, 60, 255}, 1.3f); }
          }
          a.pos.y = std::fabs(std::sin(a.t * 10.f)) * 0.15f;
        } else if (a.state == 3) {   // takes a bow, then back to work (three deliveries at most)
          a.pos.y = std::fabs(std::sin(a.t * 6.f)) * 0.25f;
          if (a.t > 1.2f) { a.state = a.aux.z >= 3.f ? 2 : 1; a.t = 0; }
        }
        if (a.state != 0 || a.aux.x != 0.f) { if (rng.chance(dt * 0.3f)) sfx(Sfx::GooseHonk, a.pos, 0.9f + rng.f() * 0.3f, 0.5f); }
        break; }
      case ActorKind::Mower: {
        if (a.life <= 0) {
          int k = spawnItem(ItemId::Lawnmower, a.pos, v3(), -1); items[k].owned = false;
          fx(FxKind::Smoke, a.pos + v3(0, 1, 0), 10); sfx(Sfx::Squelch, a.pos, 0.5f, 0.8f); pop("*cough*", a.pos + v3(0, 1.8f, 0), Color{200, 200, 200, 255}, 0.9f);
          a.alive = false; break;
        }
        if (a.t2 <= 0 || distXZ(a.pos, a.aux) < 1.0f) {
          a.t2 = rng.range(0.8f, 2.f);
          V3 c = (tr.pos + (nearestWalker(*this, a.pos, false) ? nearestWalker(*this, a.pos, false)->pos : tr.pos)) * 0.5f;
          a.aux = c + v3(rng.range(-12.f, 12.f), 0, rng.range(-12.f, 12.f));
        }
        a.t2 -= dt;
        V3 d = normXZ(a.aux - a.pos);
        a.pos = a.pos + d * (7.5f * dt); a.yaw = lerpAngle(a.yaw, yawFromDir(d.x, d.z), dampT(6, dt));
        V3 n; if (world.resolveCircle(a.pos, 0.9f, &n)) a.aux = a.pos + n * 10.f + v3(rng.range(-5.f, 5.f), 0, rng.range(-5.f, 5.f));
        if (rng.chance(dt * 10)) fx(FxKind::Leaf, a.pos + v3(0, 0.4f, 0), 2, v3(rng.range(-2.f, 2.f), 3, rng.range(-2.f, 2.f)), Color{100, 210, 70, 255}, 0.7f);
        if (rng.chance(dt * 3)) sfx(Sfx::Chomp, a.pos, 0.5f + rng.f() * 0.2f, 0.4f);
        for (int i = 0; i < (int)items.size(); i++) {
          Item& it = items[i];
          if (!it.alive || it.st == IState::Held || it.st == IState::Stolen || it.pinned >= 0) continue;
          if (distXZ(it.pos, a.pos) < 1.4f + itemDef(it.id).r && it.pos.y < 1.5f && (it.st == IState::Planted || lenXZ(it.vel) < 3.f)) {
            it.vel = normXZ(it.pos - a.pos) * 8.f + v3(0, 5, 0); it.st = IState::Fly; it.spinP = rng.range(-8, 8);
            sfx(Sfx::Bonk, it.pos, 1.2f, 0.5f);
            if (it.lot >= 0 && it.owned && !(itemDef(it.id).flags & F_BIN)) complain(it.lot, "mower", it.pos, &it);
            if (it.id == ItemId::Hedge || it.id == ItemId::Fence) { pop("MOWED!", it.pos + v3(0, 1.5f, 0), Color{255, 230, 60, 255}); beat(28); }
          }
        }
        for (Player& q : pl) if (q.joined && q.seat == Seat::None && q.st == PState::Walk && distXZ(q.pos, a.pos) < 1.5f) {
          launchPlayer(q, normXZ(q.pos - a.pos) * 6.f + v3(0, 8, 0), 0); pop("WHEEEE!", q.pos + v3(0, 2.4f, 0), Color{255, 230, 60, 255}, 1.2f); beat(28);
        }
        if (distXZ(a.pos, tr.pos) < 3.4f && truckSolidHit(a.pos, 0.5f) && rng.chance(dt * 4)) { hurtTruck(1.2f, "mower", a.pos); sfx(Sfx::Crash, a.pos, 1.f, 0.7f); a.aux = a.pos + normXZ(a.pos - tr.pos) * 10.f; }
        break; }
      case ActorKind::Dino: {
        bool deflating = a.state == 5;
        if (deflating) {
          a.vel.y = 0;
          if (a.t < 0.05f) { sfx(Sfx::FartC, a.pos, 0.5f, 1.f); sfx(Sfx::SlideDown, a.pos, 0.5f, 1.f); pop("PFFFRRRRT...", a.pos + v3(0, 3.5f, 0), Color{255, 230, 60, 255}, 1.4f); }
          a.pos = a.pos + fwdFromYaw(a.yaw) * (3.f * dt * (1.f - a.t / 3.f)); a.pos.y = 0;
          if (rng.chance(dt * 12)) fx(FxKind::Gas, a.pos + v3(0, 2.2f, 0), 1, v3(0, 1, 0), Color{220, 220, 255, 255});
          if (a.t > 3.f) a.alive = false;
          break;
        }
        if (a.hp <= 0 || a.life <= 0) { a.state = 5; a.t = 0; beat(29); break; }
        a.t2 -= dt;
        if (a.t2 <= 0) {
          a.t2 = rng.range(2.f, 4.f);
          Player* tg = nearestWalker(*this, a.pos, false);
          V3 base = tg ? tg->pos : tr.pos;
          a.aux = base + v3(rng.range(-6.f, 6.f), 0, rng.range(-6.f, 6.f));
        }
        V3 d = normXZ(a.aux - a.pos);
        a.pos = a.pos + d * (2.6f * dt); a.yaw = lerpAngle(a.yaw, yawFromDir(d.x, d.z), dampT(3, dt));
        a.pos.y = std::fabs(std::sin(a.t * 3.f)) * 0.15f;
        V3 n; if (world.resolveCircle(a.pos, 1.5f, &n)) a.aux = a.pos + n * 6.f;
        if (rng.chance(dt * 0.4f)) sfx(Sfx::Squeak, a.pos, 0.4f, 0.8f);
        for (Player& q : pl) if (q.joined && q.seat == Seat::None && q.st == PState::Walk && distXZ(q.pos, a.pos) < 2.2f) {
          launchPlayer(q, normXZ(q.pos - a.pos) * 6.f + v3(0, 9, 0), 0); pop("TAIL BOING!", q.pos + v3(0, 2.4f, 0), Color{255, 230, 60, 255}, 1.2f); sfx(Sfx::Boing, q.pos, 0.7f, 1.f); beat(28);
        }
        for (Item& it : items) {
          if (!it.alive || it.st == IState::Held || it.st == IState::Stolen || it.pinned >= 0) continue;
          if (distXZ(it.pos, a.pos) < 2.2f && it.pos.y < 2.5f) {
            if (it.st == IState::Fly && lenXZ(it.vel) > 5.f && it.thrownBy >= 0) { it.vel = it.vel * -0.4f + v3(0, 4, 0); sfx(Sfx::Squeak, a.pos, 1.5f, 0.9f); pop("BOING!", a.pos + v3(0, 3, 0), Color{255, 230, 60, 255}); }
            else if (it.st != IState::Fly) { it.vel = normXZ(it.pos - a.pos) * 6.f + v3(0, 4, 0); it.st = IState::Fly; }
          }
        }
        if (distXZ(a.pos, tr.pos) < 4.f && truckSolidHit(a.pos, 1.4f)) { a.aux = a.pos + normXZ(a.pos - tr.pos) * 8.f; tr.squash = 0.4f; if (rng.chance(dt * 2)) { sfx(Sfx::Boing, a.pos, 0.6f, 0.9f); } }
        break; }
      case ActorKind::Bees: {
        Player* tg = nearestWalker(*this, a.pos, false);
        if (!tg || a.hp <= 0) { a.alive = false; if (a.hp <= 0) pop("BZZ-BYE!", a.pos + v3(0, 1.5f, 0), Color{255, 230, 60, 255}); break; }
        V3 d = tg->pos + v3(0, 1.5f, 0) - a.pos; float l = Vector3Length(d);
        if (l > 0.01f) a.pos = a.pos + d * (4.3f * dt / l);
        if (l < 1.3f && tg->st == PState::Walk) {
          tg->st = PState::Burn; tg->stT = 2.2f; tg->burn = 0; tg->stuckItemT = 1.f;
          if (tg->held >= 0) dropHeld(*tg, true);
          pop("BZZZ! SWAT!", tg->pos + v3(0, 2.6f, 0), Color{255, 230, 60, 255}, 1.2f); beat(30);
        }
        if (rng.chance(dt * 2)) sfx(Sfx::Buzz, a.pos, 0.8f + rng.f() * 0.4f, 0.5f);
        break; }
      case ActorKind::Gulls: {
        a.pos = tr.pos + v3(std::cos(a.t * 1.6f) * 7.f, 8.f + std::sin(a.t * 3.f), std::sin(a.t * 1.6f) * 7.f);
        a.t2 -= dt;
        if (a.t2 <= 0) {
          a.t2 = rng.range(1.f, 1.9f);
          Player* tg = nearestWalker(*this, tr.pos, false);
          if (tg) {
            Event e; e.k = EvKind::Splat; e.a = tg->idx; e.f = setPieceActive() ? 1.2f : 0.f; events.push_back(e);
            sfx(Sfx::Screech, tg->pos, 1.f + rng.f() * 0.3f, 0.8f); sfx(Sfx::Splat, tg->pos, 1.2f, 0.7f);
            pop("SPLAT! (on lens)", tg->pos + v3(0, 2.6f, 0), Color{255, 255, 255, 255}, 1.1f); beat(31);
          }
        }
        break; }
      case ActorKind::Sinkhole: {
        float grow = smooth(a.t / 1.f) * smooth(a.life / 1.f);
        a.r = 2.5f * std::max(0.2f, grow);
        for (Player& q : pl) if (q.joined && q.seat == Seat::None && q.st == PState::Walk && distXZ(q.pos, a.pos) < a.r * 0.8f) {
          launchPlayer(q, rotY(v3(rng.range(-3.f, 3.f), 15, 4), rng.f() * TAU_F), 0);
          sfx(Sfx::Sproing, q.pos, 1.f); pop("BLORP!", q.pos + v3(0, 2.4f, 0), Color{255, 230, 60, 255}, 1.2f); beat(32);
        }
        for (Item& it : items) if (it.alive && it.st != IState::Held && it.st != IState::Planted && it.pinned < 0 && it.pos.y < 0.5f && distXZ(it.pos, a.pos) < a.r * 0.7f) {
          it.vel = v3(rng.range(-3.f, 3.f), 14, rng.range(-3.f, 3.f)); it.st = IState::Fly; it.spinP = 7.f; sfx(Sfx::Sproing, it.pos, 1.2f, 0.7f);
        }
        if (rng.chance(dt * 6)) fx(FxKind::Dust, a.pos + v3(rng.range(-a.r, a.r), 0.1f, rng.range(-a.r, a.r)), 1);
        break; }
      case ActorKind::Geyser: {
        if (a.state == 1) {  // wild hose wanders
          a.t2 -= dt;
          if (a.t2 <= 0) { a.t2 = rng.range(0.6f, 1.4f); a.aux = a.pos + v3(rng.range(-7.f, 7.f), 0, rng.range(-7.f, 7.f)); }
          V3 d = normXZ(a.aux - a.pos); a.pos = a.pos + d * (4.f * dt);
          world.resolveCircle(a.pos, 0.6f);
        }
        if (rng.chance(dt * 30)) fx(FxKind::Water, a.pos + v3(0, 0.3f, 0), 2, v3(rng.range(-1.f, 1.f), a.state == 0 ? 13.f : 7.f, rng.range(-1.f, 1.f)), Color{140, 200, 255, 255}, a.state == 0 ? 1.4f : 0.9f);
        if (rng.chance(dt * 1.5f)) sfx(Sfx::Splash, a.pos, 0.8f + rng.f() * 0.4f, 0.5f);
        for (Player& q : pl) if (q.joined && q.seat == Seat::None && (q.st == PState::Walk || q.st == PState::Burn) && distXZ(q.pos, a.pos) < a.r) {
          if (q.burn > 0) { q.burn = 0; }
          launchPlayer(q, v3(rng.range(-2.f, 2.f), a.state == 0 ? 17.f : 9.f, rng.range(-2.f, 2.f)), 0);
          pop("WHEEEE!", q.pos + v3(0, 2.4f, 0), Color{140, 210, 255, 255}, 1.2f); beat(32);
        }
        for (int i = 0; i < (int)items.size(); i++) {
          Item& it = items[i];
          if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.pinned >= 0) {
            continue;
          }
          if (distXZ(it.pos, a.pos) < a.r && it.pos.y < 3.f) { it.vel.y = std::max(it.vel.y, a.state == 0 ? 13.f : 8.f); it.st = IState::Fly; it.spinP = rng.range(-5, 5); }
          if (it.fire > 0 && distXZ(it.pos, a.pos) < 8.f) { it.fire = std::max(0.f, it.fire - dt * 1.2f); if (it.fire <= 0) { st.extinguished++; fx(FxKind::Smoke, it.pos, 6); } }
        }
        if (tr.fire > 0 && distXZ(tr.pos, a.pos) < 9.f) tr.fire = std::max(0.f, tr.fire - dt * 0.5f);
        break; }
      case ActorKind::Cat: {
        a.vel.y -= 22.f * dt; a.pos = a.pos + a.vel * dt;
        if (a.pos.y <= 0) { a.pos.y = 0; a.vel.y = 0; if (a.t < 5.f) { Player* tg = nearestWalker(*this, a.pos, false); V3 away = tg ? normXZ(a.pos - tg->pos) : v3(1, 0, 0); a.vel = v3(away.x * 4.f, 0, away.z * 4.f); a.yaw = yawFromDir(away.x, away.z); } }
        a.vel.x *= std::exp(-1.f * dt); a.vel.z *= std::exp(-1.f * dt);
        if (a.pos.y <= 0) a.pos = a.pos + v3(a.vel.x, 0, a.vel.z) * dt;
        break; }
      case ActorKind::Toilet: case ActorKind::Slick: case ActorKind::Rocket: case ActorKind::Wind: case ActorKind::Bolt:
        break;
    }
  }
  // clean the vector tail
  while (!actors.empty() && !actors.back().alive) actors.pop_back();
}

void Game::updateResidents(float dt) {
  for (size_t ri = 0; ri < res.size(); ri++) {
    Resident& r = res[ri];
    r.anim += dt; r.cd = std::max(0.f, r.cd - dt); r.t = std::max(0.f, r.t - dt);
    r.fallen = std::max(0.f, r.fallen - dt);
    // far away residents are frozen to save time
    float dn = std::min(distXZ(r.pos, tr.pos), nearestPlayerDist(r.pos));
    if (dn > 70.f && r.st != ResState::Attack && !rageBusy(r.st)) continue;
    // ties to items
    if (r.kind == ResKind::PoolSleeper && r.look2 >= 0 && r.look2 < (int)items.size()) {
      Item& pool = items[r.look2];
      if (pool.alive && pool.id == ItemId::Pool && r.st == ResState::Sleep) {
        r.pos = pool.pos + v3(0, 0.2f + std::sin(r.anim * 1.5f) * 0.05f, 0);
        if (pool.st == IState::Fly || pool.st == IState::Held) { r.st = ResState::Angry; r.t = 3.f; r.fallen = 2.f; say(200 + (int)ri, "MY POOL! ...mmm... where?", 3.f); sfx(Sfx::GrannyBlah, r.pos, 0.7f); beat(33); }
      } else if (r.st == ResState::Sleep) { r.st = ResState::Angry; r.t = 3.f; r.fallen = 2.f; say(200 + (int)ri, "Where's my POOL?!", 3.f); beat(33); }
    }
    if (r.kind == ResKind::GnomeFan && r.look2 >= 0 && r.look2 < (int)items.size() && !items[r.look2].alive && r.cd <= 0 && r.st == ResState::Idle) {
      r.st = ResState::Angry; r.t = 4.f; r.cd = 30.f; say(200 + (int)ri, "GERALD!!! NOOO!", 3.f); sfx(Sfx::GrannyBlah, r.pos, 1.1f, 1.f); beat(34);
    }
    // fire panic
    if (r.st == ResState::Idle || r.st == ResState::Startled) {
      for (const Item& it : items) if (it.alive && it.fire > 0 && distXZ(it.pos, r.pos) < 8.f) { r.st = ResState::Flee; r.t = 3.5f; say(200 + (int)ri, "FIRE! BUCKET! SOMEONE!", 2.5f); beat(35); break; }
    }
    switch (r.st) {
      case ResState::Flee: {
        V3 d = rotY(v3(0, 0, 1), r.anim * 3.f + (float)ri);
        r.pos = r.pos + d * (3.5f * dt); r.yaw = yawFromDir(d.x, d.z);
        if (distXZ(r.pos, r.home) > 5.f) r.pos = r.pos + normXZ(r.home - r.pos) * (4.f * dt);
        if (r.t <= 0) r.st = ResState::Idle;
        break; }
      case ResState::Attack: {
        Player* tg = nearestWalker(*this, r.pos, false);
        if (!tg || r.t <= 0) { r.st = ResState::Home; r.t = 8.f; break; }
        V3 d = tg->pos - r.pos; d.y = 0; float l = lenXZ(d);
        if (l > 1.4f) { r.pos = r.pos + d * (3.3f * dt / l); r.yaw = yawFromDir(d.x, d.z); }
        V3 n; world.resolveCircle(r.pos, 0.5f, &n);
        r.look -= dt;
        if (l < 1.8f && r.look <= 0) {
          r.look = 2.f;
          if (tg->st == PState::Walk || tg->st == PState::Dive) {
            launchPlayer(*tg, normXZ(tg->pos - r.pos) * 5.f + v3(0, 8, 0), 0);
            sfx(Sfx::Boing, tg->pos, 0.8f, 1.f); sfx(Sfx::GrannyBlah, r.pos, 1.f, 0.9f);
            pop(resDef(r.kind).name == nullptr || r.kind == ResKind::Grandma ? "BOING! (granny hug)" : "BOING! (big hug)", tg->pos + v3(0, 2.6f, 0), Color{255, 230, 60, 255}, 1.2f); beat(36);
          }
        }
        for (const Player& q : pl) if (q.joined && q.tauntT > 0.5f && charDef(q.ch).idle == IdleKind::Dance && distXZ(q.pos, r.pos) < 8.f) { r.st = ResState::Dance; r.t = 6.f; say(200 + (int)ri, "Oh, a boogie!", 2.f); }
        break; }
      case ResState::Home: {
        V3 d = r.home - r.pos; d.y = 0; float l = lenXZ(d);
        if (l > 0.5f) { r.pos = r.pos + d * (2.8f * dt / l); r.yaw = yawFromDir(d.x, d.z); }
        if (r.t <= 0 || l <= 0.5f) r.st = ResState::Idle;
        break; }
      case ResState::Startled: case ResState::Angry: case ResState::Cheer: case ResState::Dance:
        if (r.t <= 0) r.st = ResState::Idle;
        break;
      case ResState::Sleep: break;
      case ResState::Chase: case ResState::Tug: case ResState::Climb: case ResState::Ride: case ResState::Hug: case ResState::Grumble: break;   // rage.cpp
      case ResState::Idle: {
        // wander lightly around home
        r.look -= dt;
        if (r.kind == ResKind::Kite) { r.pos = r.home + v3(std::sin(r.anim * 0.7f) * 3.f, 0, std::cos(r.anim * 0.9f) * 2.f); r.yaw = std::cos(r.anim * 0.7f); }
        else if (r.kind == ResKind::Griller) { r.yaw = lerpAngle(r.yaw, world.lots[r.lot].yaw + PI_F, 0.02f); }
        // idle chatter when the crew passes by
        if (r.cd <= 0 && dn < 10.f && rng.chance(dt * 0.12f)) {
          r.cd = 14.f; say(200 + (int)ri, resDef(r.kind).idleLine, 3.f); beat(37);
          if (r.kind == ResKind::Yoga) { r.st = ResState::Startled; r.t = 1.5f; }
        }
        break; }
    }
  }
}

void Game::updateBubbles(float dt) {
  for (Bubble& b : bubbles) b.t += dt;
  bubbles.erase(std::remove_if(bubbles.begin(), bubbles.end(), [](const Bubble& b) { return b.t >= b.life; }), bubbles.end());
}

void Game::ambientGag() {
  static const int N = 14;
  int& lastA = ambLastA; int& lastB = ambLastB;
  int g = rng.i(N);
  for (int tries = 0; tries < 6 && (g == lastA || g == lastB); tries++) g = rng.i(N);
  lastB = lastA; lastA = g;
  V3 focus = tr.pos;
  Player* np = nearestWalker(*this, tr.pos, false);
  if (np) focus = np->pos;
  switch (g) {
    case 0: sfx(Sfx::Hiccup, tr.pos, 1.f, 0.9f); tr.bounce = 0.6f; tr.fx[(int)TFx::Hiccup] = 1.f; pop("hic!", tr.pos + v3(0, 4.5f, 0), Color{200, 255, 200, 255}, 1.1f); say(100, "Hic! Pardon me.", 2.5f, true); break;
    case 1: applyReaction(Reaction::Sneeze, tr.pos, -1); break;
    case 2: sfx(Sfx::BurpBig, tr.pos, 0.9f, 0.9f); tr.bulge = 1.f; st.burps++; pop("BRAAAP!", tr.pos + v3(0, 4.5f, 0), Color{255, 220, 120, 255}, 1.3f); gary(Line::Rumble, 0.1f); break;
    case 3: {
      int best = -1; float bd = 30.f;
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].id == ItemId::Gnome && items[i].st == IState::Planted) { float d = distXZ(items[i].pos, focus); if (d < bd) { bd = d; best = i; } }
      if (best >= 0) { items[best].wobbleT = 2.f; items[best].flash = 1.f; sfx(Sfx::Squeak, items[best].pos, 1.6f, 0.8f); pop("hehe!", items[best].pos + v3(0, 1.6f, 0), Color{255, 200, 120, 255}); }
      else { sfx(Sfx::Boing, focus, 1.2f, 0.7f); pop("boing!", focus + v3(0, 2, 0), Color{255, 230, 60, 255}); }
      break; }
    case 4: {
      int best = -1; float bd = 40.f;
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].id == ItemId::Mailbox && items[i].st == IState::Planted) { float d = distXZ(items[i].pos, focus); if (d < bd) { bd = d; best = i; } }
      if (best >= 0) { items[best].wobbleT = 1.5f; fx(FxKind::Confetti, items[best].pos + v3(0, 1.5f, 0), 14, v3(0, 5, 0), Color{250, 250, 240, 255}); sfx(Sfx::Pop, items[best].pos, 1.f); pop("YOU'VE GOT SPAM!", items[best].pos + v3(0, 2.2f, 0), Color{120, 190, 255, 255}); }
      else sfx(Sfx::Squeak, focus, 1.5f, 0.7f);
      break; }
    case 5: {
      int best = -1; float bd = 30.f;
      for (int i = 0; i < (int)res.size(); i++) { float d = distXZ(res[i].pos, focus); if (res[i].st == ResState::Idle && d < bd) { bd = d; best = i; } }
      if (best >= 0) { res[best].st = ResState::Dance; res[best].t = 5.f; sfx(Sfx::Cheer, res[best].pos, 1.f, 0.5f); sfx(Sfx::Bongo, res[best].pos, 1.f, 0.6f); fx(FxKind::Note, res[best].pos + v3(0, 2.2f, 0), 4); pop("BOOGIE!", res[best].pos + v3(0, 2.6f, 0), Color{255, 150, 255, 255}); }
      else { sfx(Sfx::Cheer, focus, 1.f, 0.5f); }
      break; }
    case 6: fx(FxKind::Feather, focus + v3(0, 3, 0), 8, v3(0, 2, 0), Color{200, 200, 210, 255}); sfx(Sfx::Chitter, focus, 1.8f, 0.7f); pop("coo? (tiny hat)", focus + v3(0, 3.2f, 0), Color{220, 220, 255, 255}, 0.9f); break;
    case 7: {
      V3 sp = focus + rotY(v3(2.5f, 0, 2.5f), rng.f() * TAU_F);
      fx(FxKind::Water, sp, 22, v3(0, 7, 0), Color{140, 200, 255, 255}); sfx(Sfx::Splash, sp, 1.f, 0.7f); pop("TSSSST! (sprinkler)", sp + v3(0, 2.2f, 0), Color{140, 210, 255, 255});
      for (Player& q : pl) if (q.joined && distXZ(q.pos, sp) < 3.2f) { q.soak = 3.f; if (q.burn > 0) q.burn = 0; }
      break; }
    case 8: {
      if (np) {
        V3 at = np->pos + rotY(v3(2.f, 6.5f, 2.f), rng.f() * TAU_F);
        int k = spawnItem(ItemId::FlowerPot, at, v3(0, 0, 0), -1); items[k].junk = true; items[k].owned = false;
        pop("WATCH OUT! (flowerpot)", at - v3(0, 3, 0), Color{255, 230, 60, 255}, 1.f); sfx(Sfx::SlideDown, at, 1.2f, 0.7f);
      }
      break; }
    case 9: sfx(Sfx::RecordScratch, tr.pos, 1.f, 0.7f); gary(Line::Roast, 0.1f); break;
    case 10: tr.eyeSpin = 2.f; sfx(Sfx::Whistle, tr.pos, 1.2f, 0.8f); pop("*dizzy*", tr.pos + v3(0, 4.6f, 1.5f), Color{255, 255, 200, 255}, 1.f); break;
    case 11: {
      int best = -1; float bd = 25.f;
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && (itemDef(items[i].id).flags & F_BIN) && items[i].st == IState::Rest && items[i].id != ItemId::BinEmpty) { float d = distXZ(items[i].pos, focus); if (d < bd) { bd = d; best = i; } }
      if (best >= 0) { items[best].vel = v3(0, 6, 0); items[best].st = IState::Fly; items[best].spinP = 6.f; fx(FxKind::Gas, items[best].pos + v3(0, 1, 0), 10, v3(0, 1, 0), Color{150, 220, 80, 255}); sfx(Sfx::FartC, items[best].pos, 1.3f, 0.8f); pop("pffft (bin)", items[best].pos + v3(0, 2, 0), Color{170, 230, 90, 255}); }
      else sfx(Sfx::FartC, focus, 1.3f, 0.7f);
      break; }
    case 12: if (np) { Event e; e.k = EvKind::Splat; e.a = np->idx; e.f = setPieceActive() ? 1.2f : 0.f; events.push_back(e); sfx(Sfx::Splat, np->pos, 1.3f, 0.7f); sfx(Sfx::Chitter, np->pos, 1.6f, 0.6f); pop("SPLAT! (pigeon)", np->pos + v3(0, 2.6f, 0), Color{255, 255, 255, 255}); } break;
    case 13: {
      for (Player& q : pl) if (q.joined && q.seat == Seat::None) { sfx(Sfx::Pop, q.pos, 1.f, 0.6f); fx(FxKind::Heart, q.pos + v3(0, 2.4f, 0), 3); pop("yawn...", q.pos + v3(0, 2.8f, 0), Color{200, 200, 255, 255}, 0.9f); break; }
      break; }
  }
  beat(38);
}

void Game::updateComedy(float dt) {
  if (cfg.practice) return;
  // quiet-time gag so something funny happens at least every ~10 seconds
  float quiet = t - lastBeatT;
  if (quiet > tune::COMEDY_MAX_QUIET && t > 3.f) ambientGag();
  // truck idles as a character
  tr.gasCd -= 0;
  garyIdle += dt;
  if (garyIdle > 22.f && garyCd <= 0) { garyIdle = 0; gary(rng.chance(0.5f) ? Line::Roast : Line::Bored, 0.1f); }
}

void Game::updateCatchup(float dt) {
  catchupCd = std::max(0.f, catchupCd - dt);
  for (Player& p : pl) {
    if (!p.joined || p.ctl == Ctl::Away) continue;
    if ((p.st == PState::Walk || p.st == PState::Swim) && p.seat == Seat::None) {
      float d = distXZ(p.pos, tr.pos);
      if (d > goalsCatchDist(p)) p.catchupT += dt; else p.catchupT = std::max(0.f, p.catchupT - dt * 2);
      if (p.catchupT > 3.f && catchupCd <= 0) {
        p.catchupT = 0; catchupCd = 12.f;
        p.st = PState::Catapult; p.stT = 0; p.vel = v3();
        if (p.held >= 0) dropHeld(p, true);
        Actor& a = addActor(*this, ActorKind::Toilet, p.pos + v3(0, 14, 0), 8.f);
        a.target = p.idx; a.state = 0; a.aux = p.pos;
        st.catapults++;
        gary(Line::Catchup, 0.1f); beat(39);
      }
    } else p.catchupT = 0;
    if (p.st == PState::Catapult) {
      p.stT += dt;
      Actor* toilet = nullptr;
      for (Actor& a : actors) if (a.alive && a.k == ActorKind::Toilet && a.target == p.idx) toilet = &a;
      if (!toilet) { p.st = PState::Walk; continue; }
      if (p.stT < 0.9f) {
        toilet->pos.y = std::max(0.f, 14.f * (1.f - p.stT / 0.9f) * (1.f - p.stT / 0.9f));
        toilet->pos.x = toilet->aux.x; toilet->pos.z = toilet->aux.z;
        if (p.stT + dt >= 0.9f) { sfx(Sfx::Crash, toilet->pos, 0.8f, 1.f); pop("PLONK!", toilet->pos + v3(0, 2, 0), Color{255, 230, 60, 255}, 1.2f); fx(FxKind::Dust, toilet->pos, 12); }
      } else if (p.stT < 1.9f) {
        p.pos = toilet->pos + v3(0, 0.6f, 0); toilet->state = 1;
        if (rng.chance(dt * 8)) fx(FxKind::Water, toilet->pos + v3(0, 0.8f, 0), 1, v3(0, 4, 0), Color{140, 200, 255, 255});
        if (p.stT < 0.9f + dt * 1.5f) { sfx(Sfx::Flush, toilet->pos, 1.f, 0.9f); pop("FLUSH-O-PULT!", toilet->pos + v3(0, 3, 0), Color{140, 210, 255, 255}, 1.5f); }
      } else {
        // launch to just behind the truck
        float T2 = 2.3f;
        V3 target = toWorld(v3(rng.range(-1.5f, 1.5f), 0, -6.5f), tr.pos, tr.yaw) + tr.vel * T2;
        V3 dl = target - p.pos;
        p.st = PState::Fly; p.vel = V3{dl.x / T2, (dl.y + 0.5f * gravity() * T2 * T2) / T2, dl.z / T2};
        sfx(Sfx::SlideUp, p.pos, 0.9f, 1.f); sfx(Sfx::Whoosh, p.pos, 0.6f, 1.f);
        pop("WHEEEEE!", p.pos + v3(0, 2.8f, 0), Color{140, 210, 255, 255}, 1.6f);
        toilet->alive = false; fx(FxKind::Water, p.pos, 30, v3(0, 5, 0), Color{140, 200, 255, 255});
        p.camYaw = yawFromDir(target.x - p.pos.x, target.z - p.pos.z);
      }
    }
  }
}

}  // namespace cc
