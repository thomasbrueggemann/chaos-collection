// Test bots (--bots) and the robot buddy (solo play) share the same navigation and work loop,
// but the buddy adds personality, pacing, orders and goofy mistakes.
#include "sim/game.hpp"

namespace cc {

namespace {

V3 steerDir(Game& g, Player& p, V3 target) {
  V3 d = normXZ(target - p.pos);
  if (lenXZ(d) < 0.01f) return d;
  if (!g.world.segmentHitsObstacle(p.pos, p.pos + d * 2.4f, 0.6f)) return d;
  float s = p.ai.wander.x == 0 ? 1.f : (p.ai.wander.x > 0 ? 1.f : -1.f);
  static const float angs[] = {0.5f, 1.0f, 1.5f, 2.1f, 2.7f};
  for (float a : angs) {
    for (int k = 0; k < 2; k++) {
      V3 d2 = rotY(d, a * s * (k == 0 ? 1.f : -1.f));
      if (!g.world.segmentHitsObstacle(p.pos, p.pos + d2 * 2.4f, 0.6f)) { p.ai.wander.x = s * (k == 0 ? 1.f : -1.f); return d2; }
    }
  }
  return d;
}

void setStick(Player& p, PadFrame& f, V3 dir, float mag = 1.f) {
  V3 r = rightOf(p.camYaw), fw = fwdFromYaw(p.camYaw);
  f.sx = clampf((dir.x * r.x + dir.z * r.z) * mag, -1.f, 1.f);
  f.sy = clampf((dir.x * fw.x + dir.z * fw.z) * mag, -1.f, 1.f);
}

// Walk toward target; returns distance remaining.
float walkTo(Game& g, Player& p, PadFrame& f, V3 target, float stopDist, float mag = 1.f) {
  if (g.world.place == Place::Beach && g.world.seaSide) {   // robots and bots keep their feet dry
    float s; const float L = beachSeaLat(g, target, &s);
    if (L > g.world.seaLat + 0.8f) target = g.world.route.posAt(s, (float)g.world.seaSide * (g.world.seaLat + 0.8f));
  }
  float d = distXZ(p.pos, target);
  if (d > stopDist) setStick(p, f, steerDir(g, p, target), mag);
  return d;
}

bool isBin(ItemId id) { return (itemDef(id).flags & F_BIN) && id != ItemId::BinEmpty; }

// deterministic "does this bot feel like taking that?" roll in [0,1) for a (player, item) pair
float rollFor(const Game& g, int salt, int item) {
  uint32_t h = (uint32_t)(g.cfg.seed * 2654435761u) ^ (uint32_t)(salt * 40503u + 11u) ^ (uint32_t)(item * 2246822519u + 3u);
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
  return (h & 0xFFFFu) / 65536.f;
}

int pickTarget(Game& g, Player& p, bool binsOnly, bool allowVolatile) {
  const Player& mate = g.pl[1 - p.idx];
  // join a teammate's heavy lift
  if (mate.joined && mate.held >= 0 && g.items[mate.held].alive && (itemDef(g.items[mate.held].id).flags & F_HEAVY) && g.items[mate.held].h2 < 0 && distXZ(mate.pos, p.pos) < 18.f && !binsOnly)
    return mate.held;
  int best = -1; float bs = 1e9f;
  int curLot = -1;
  if (g.tr.nextStop < (int)g.world.stops.size()) curLot = g.world.stops[g.tr.nextStop].lot;
  if (g.tr.ap == Ap::Park && g.tr.nextStop < (int)g.world.stops.size()) curLot = g.world.stops[g.tr.nextStop].lot;
  V3 hp = g.hopperPos();
  for (int i = 0; i < (int)g.items.size(); i++) {
    const Item& it = g.items[i];
    if (!it.alive || it.pinned >= 0 || it.st == IState::Held || it.st == IState::Stolen) continue;
    if (it.fire > 0 || it.junk || it.pos.y > 2.f) continue;
    const ItemDef& d = itemDef(it.id);
    if (d.flags & F_TOOL) continue;
    if (it.owned && it.lot >= 0 && isPrecious(it.id)) {      // somebody's pride and joy: only sometimes
      static const float kShiftSteal[3] = {1.0f, 0.8f, 0.35f};   // busy nights leave less time for borrowing gnomes
      float rate = (p.ctl == Ctl::Buddy ? g.cfg.steal * 0.5f : g.cfg.steal) * shiftK(kShiftSteal, g.cfg.shift);
      if (rollFor(g, p.idx, i) >= rate) continue;
    }
    bool bin = isBin(it.id);
    if (binsOnly && !bin) continue;
    if (!bin && d.pts < 10) continue;
    if (g.goalsHeavy(it) && !(mate.joined && mate.ctl != Ctl::Idle && distXZ(mate.pos, it.pos) < 20.f)) continue;
    if (d.fuse > 0 && !allowVolatile) continue;
    if (it.id == ItemId::Fence || it.id == ItemId::Hedge || it.id == ItemId::Mailbox) { if (binsOnly) continue; }
    if (mate.joined && mate.ai.target == i && mate.ctl != Ctl::Human) continue;
    float dTruck = distXZ(it.pos, g.tr.pos);
    if (dTruck > (g.tr.ap == Ap::Park && g.tr.countdown > 7.f ? 24.f : 13.f)) continue;
    float s = distXZ(it.pos, p.pos) + 0.35f * distXZ(it.pos, hp);
    if (bin) s -= 14.f; else s -= d.pts * 0.12f;
    if (it.lot == curLot && curLot >= 0) s -= 8.f;
    if (it.bonus && !bin) s += 6.f;
    if (g.rackItem[0] == i || g.rackItem[1] == i) continue;
    if (s < bs) { bs = s; best = i; }
  }
  return best;
}

int findExtinguisher(Game& g, V3 from) {
  int best = -1; float bd = 1e9f;
  for (int i = 0; i < (int)g.items.size(); i++) {
    const Item& it = g.items[i];
    if (!it.alive || it.id != ItemId::Extinguisher || it.st == IState::Held) continue;
    float d = distXZ(it.pos, from);
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

bool anyFireNearTruck(Game& g, V3& where) {
  float bd = 1e9f; bool found = false;
  if (g.tr.fire > 0.08f) { where = g.tr.pos; bd = 0; found = true; }
  for (const Item& it : g.items) if (it.alive && it.fire > 0 && distXZ(it.pos, g.tr.pos) < 14.f) {
    float d = distXZ(it.pos, g.tr.pos);
    if (d < bd) { bd = d; where = it.pos; found = true; }
  }
  for (const Player& q : g.pl) if (q.joined && q.burn > 0 && q.st == PState::Burn) { where = q.pos; found = true; bd = 0; }
  return found;
}

// Shared "do the work" brain. Returns true when it produced useful input.
void work(Game& g, Player& p, PadFrame& f, float dt, bool binsOnly, float skill) {
  auto& ai = p.ai;
  ai.think -= dt; ai.cooldown -= dt;
  V3 hp = g.hopperPos();
  // --- stuck/tumbled states: mash to recover
  if (p.st == PState::StuckBin) { f.a = ((int)(g.t * 12) % 2) == 0; f.b = !f.a; return; }
  if (p.st == PState::Tug) { float hz = 3.6f + 3.2f * skill; f.a = ((int)(g.t * 2.f * hz) % 2) == 0; return; }   // mash A
  if (p.st != PState::Walk) return;
  // --- panic: bonk the engine
  if (g.tr.panic) {
    V3 hood = g.hoodPos();
    float d = walkTo(g, p, f, hood, 2.2f);
    if (d < 2.8f) f.r = ((int)(g.t * 8) % 2) == 0;
    return;
  }
  // --- fire fighting
  V3 fireAt;
  bool fire = anyFireNearTruck(g, fireAt);
  bool holdExt = p.held >= 0 && (g.items[p.held].id == ItemId::Extinguisher);
  if (fire && skill > 0.3f) {
    if (holdExt) {
      float d = walkTo(g, p, f, fireAt, 3.4f);
      V3 dir = normXZ(fireAt - p.pos);
      p.yaw = lerpAngle(p.yaw, yawFromDir(dir.x, dir.z), 0.3f);
      if (d < 4.8f) f.r = true;
      return;
    } else if (p.held < 0) {
      int e = findExtinguisher(g, p.pos);
      if (e >= 0) {
        float d = walkTo(g, p, f, g.items[e].pos, 1.4f);
        if (d < 2.0f) f.a = ((int)(g.t * 6) % 2) == 0;
        return;
      }
    }
  } else if (holdExt && !fire) {
    // put it back near the truck
    float d = walkTo(g, p, f, g.truckLocal(V3{-2.6f, 0, 0}), 1.2f);
    if (d < 2.f) f.a = ((int)(g.t * 5) % 2) == 0;
    return;
  }
  // --- volatile stuff in the hopper: crush it at the right moment
  if (!g.tr.hv.empty() && skill > 0.4f) {
    float d = walkTo(g, p, f, hp + fwdFromYaw(g.tr.yaw) * -1.f, 2.4f);
    if (d < 3.2f && p.held < 0) {
      if (g.tr.needle > 0.38f && g.tr.needle < 0.62f && g.tr.crushCd <= 0) f.r = true;
      else if (g.tr.hv[0].fuse < 2.5f && g.tr.hv.size() && g.tr.crushCd > 0.9f) f.a = true;  // last resort: spit it out
    }
    if (p.held < 0) return;
  }
  if (g.botLift(p, f, dt)) return;
  // --- carrying something: take it to the hopper
  if (p.held >= 0) {
    Item& it = g.items[p.held];
    if (!it.alive) return;
    bool loot = it.owned && it.lot >= 0 && isPrecious(it.id);
    int chaser = loot ? g.chaserOf(p, 11.f) : -1;
    if (chaser >= 0) {
      // feeling guilty (some of the time): hand it back with an apology
      if (rollFor(g, p.idx + 7, p.held) < 0.35f && g.res[chaser].lot == it.lot && distXZ(p.pos, hp) > 4.5f) {
        float dd = walkTo(g, p, f, g.res[chaser].pos, 1.7f, 0.8f);
        if (dd < 3.0f) f.a = ((int)(g.t * 6) % 2) == 0;
        return;
      }
      f.z = true;            // otherwise run for the hopper
    }
    V3 tgt = hp + fwdFromYaw(g.tr.yaw) * -0.6f;
    float d = walkTo(g, p, f, tgt, 2.6f, (itemDef(it.id).flags & F_HEAVY) ? 0.9f : 1.f);
    if (d < 3.2f) { if (ai.think <= 0) { f.a = true; ai.think = 0.2f; } }
    // throw from a distance when the truck is just beyond reach (competent bots only)
    return;
  }
  // --- pick something to carry
  if (ai.target >= 0 && (!g.items[ai.target].alive || g.items[ai.target].st == IState::Held || g.items[ai.target].fire > 0)) {
    // someone else took it; a teammate's heavy lift is still joinable
    const Player& mate = g.pl[1 - p.idx];
    if (!(mate.joined && mate.held == ai.target && g.items[ai.target].h2 < 0 && (itemDef(g.items[ai.target].id).flags & F_HEAVY))) ai.target = -1;
  }
  if (ai.target < 0 && ai.think <= 0) {
    ai.target = pickTarget(g, p, binsOnly, skill > 0.6f);
    ai.think = 0.3f + (1.f - skill) * 0.6f;
  }
  if (ai.target >= 0 && g.tr.ap != Ap::Park && distXZ(g.items[ai.target].pos, g.tr.pos) > 16.f) ai.target = -1;
  if (ai.target >= 0 && g.tr.ap == Ap::Park && g.tr.countdown < 5.f && distXZ(g.items[ai.target].pos, g.tr.pos) > 10.f) ai.target = -1;
  if (ai.target >= 0) {
    Item& it = g.items[ai.target];
    float d = walkTo(g, p, f, it.pos, 1.3f);
    ai.stuck += (distXZ(p.pos, ai.lastPos) < 0.02f * 60 * dt) ? dt : -ai.stuck;
    ai.lastPos = p.pos;
    if (ai.stuck > 3.f) { ai.target = -1; ai.stuck = 0; ai.wander = v3(-ai.wander.x, 0, 0); }
    if (d < 2.2f && g.pressed(p, Btn::A) == false) f.a = ((int)(g.t * 7) % 2) == 0;
    return;
  }
  // nothing to do: stay with the truck (and keep up while it rolls)
  walkTo(g, p, f, hp + rotY(v3(2.5f, 0, -3.f), g.tr.yaw), g.tr.ap == Ap::Drive ? 1.f : 2.f, g.tr.ap == Ap::Drive ? 1.f : 0.6f);
}

}  // namespace

PadFrame Game::botFrame(Player& p, float dt) {
  PadFrame f;
  if (p.st == PState::Swim) return beachSwimAI(*this, p);
  if (p.ai.skill <= 0) p.ai.skill = 0.85f;
  // lazy reaction: ignore the world in short bursts at low skill
  p.ai.mistake -= dt;
  if (p.ai.mistake > 0) return f;
  if (rng.chance(dt * 0.04f * (1.f - p.ai.skill) * 4.f)) { p.ai.mistake = rng.range(0.6f, 2.0f); return f; }
  work(*this, p, f, dt, false, p.ai.skill);
  return f;
}

PadFrame Game::buddyFrame(Player& p, float dt) {
  PadFrame f;
  if (p.st == PState::Swim) return beachSwimAI(*this, p);
  auto& ai = p.ai;
  const CharDef& cd = charDef(p.ch);
  if (ai.skill <= 0) ai.skill = 0.75f;
  // who is the human?
  Player* human = nullptr;
  for (Player& q : pl) if (q.joined && q.ctl == Ctl::Human) human = &q;
  V3 anchor = human ? human->pos : tr.pos;
  float dHuman = human ? distXZ(p.pos, human->pos) : 0;
  ai.orderIcon = std::max(0.f, ai.orderIcon - dt);
  ai.distract -= dt; ai.nap -= dt; ai.greet -= dt; ai.mistake -= dt;

  // ---- orders: C-right tap by the human cycles follow / collect / drive ----
  if (human) {
    if (human->in.cr && !human->prev.cr) human->crTap = 0.0001f;
    if (human->crTap > 0) {
      if (human->in.cr) human->crTap += dt;
      else {
        if (human->crTap < 0.2f) {
          p.order = (Order)(((int)p.order + 1) % 3);
          static const char* nm[] = {"Follow me!", "I'll collect!", "I'll drive!"};
          say(p.idx, nm[(int)p.order], 2.4f, false, 1 + (int)p.order);
          sfx(Sfx::Ding, p.pos, 1.f + 0.2f * (int)p.order, 0.7f);
          pop(p.order == Order::Follow ? "FOLLOW" : (p.order == Order::Collect ? "COLLECT" : "DRIVE"), p.pos + v3(0, 3.f, 0), Color{140, 220, 255, 255}, 0.9f);
          beat(40);
        }
        human->crTap = 0;
      }
    }
  }
  // automatic order: drive when the human has been on foot far from the cab a long time? (kept gentle)
  if (human && p.order == Order::Collect && human->st != PState::Cab && false) {}
  // the human wants the cab
  if (p.seat != Seat::None) {
    if (p.order != Order::Drive || (tr.driver >= 0 && tr.driver != p.idx)) {
      ai.t += dt;
      if (ai.t > 1.2f) { f.cd = true; ai.t = 0; }
    }
    // chatter while driving
    if (p.seat == Seat::Driver && rng.chance(dt * 0.05f)) say(p.idx, rng.chance(0.5f) ? "vroom vroom!" : "I love driving!", 2.2f);
    return f;
  }
  // ---- personality: states that interrupt work ----
  if (p.st == PState::StuckBin) { f.a = ((int)(t * 10) % 2) == 0; return f; }
  if (p.st == PState::Tug) { f.a = ((int)(t * 11) % 2) == 0; if (ai.greet <= 0) { say(p.idx, "LET GO OF IT! IT'S MINE NOW!", 2.2f); ai.greet = 3.f; } return f; }
  if (p.st != PState::Walk) return f;
  // chased by an angry neighbour: run away screaming (the buddy "found" that gnome by mistake)
  {
    int ch = chaserOf(p, 14.f);
    if (ch >= 0) {
      if (ai.greet <= 0) { say(p.idx, rng.chance(0.5f) ? "AAAAAH! I DIDN'T DO IT!" : "IT FOLLOWED ME HOME!", 2.2f, false, 9); sfx((Sfx)((int)Sfx::Voice1 + cd.voice), p.pos, cd.pitch * 1.6f, 0.9f); ai.greet = 3.5f; beat(52); }
      if (p.held >= 0) { work(*this, p, f, dt, false, ai.skill); f.z = true; }
      else { setStick(p, f, normXZ(p.pos - res[ch].pos)); f.z = true; }
      return f;
    }
  }
  // the human struggles with something really big: the robot comes running and takes the other side
  if (up.thing[p.idx] >= 0) { if (up.things[up.thing[p.idx]].st == UpSt::Strain) f.a = true; return f; }
  if (human && up.thing[human->idx] >= 0 && p.held < 0) {
    const UpThing& u = up.things[up.thing[human->idx]];
    if (upBig(u.k) && u.h2 < 0) {
      if (ai.greet <= 0) { say(p.idx, u.k == UpKind::House ? "A HOUSE?! YES!!!" : "I'll take the other side!", 2.4f, false, 1); ai.greet = 6.f; }
      const float d = walkTo(*this, p, f, human->pos + rightOf(human->yaw) * 1.1f, 0.5f);
      if (d < 2.6f) { f.a = u.st == UpSt::Strain || ((int)(t * 6) % 2) == 0; if (d < 1.2f) { const V3 to = u.root - p.pos; if (u.st == UpSt::Strain) setStick(p, f, normXZ(to), 0.3f); } }
      return f;
    }
  }
  // rescue a stuck partner
  if (human && human->st == PState::StuckBin) {
    float d = walkTo(*this, p, f, human->pos, 1.1f);
    if (d < 1.5f) { human->stT -= 1.5f * dt * 3.f; if (ai.greet <= 0) { say(p.idx, "I got you!", 1.6f, false, 7); ai.greet = 2.f; } }
    return f;
  }
  // nap / butterfly distractions (never at critical moments)
  bool critical = tr.panic || tr.fire > 0.1f || !tr.hv.empty();
  if (ai.nap > 0 && !critical) return f;
  if (ai.distract > 0 && !critical) {
    // chase a butterfly in lazy circles
    V3 w = rotY(v3(0, 0, 1), t * 1.7f + p.idx);
    setStick(p, f, w, 0.45f);
    if (rng.chance(dt * 0.3f)) fx(FxKind::Heart, p.pos + v3(0, 2.6f, 0), 1);
    return f;
  }
  if (!critical && ai.cooldown <= 0) {
    if (rng.chance(dt / 70.f)) { ai.distract = rng.range(2.5f, 4.f); say(p.idx, "Ooh, butterfly!", 2.4f, false, 8); sfx(Sfx::Pop, p.pos, 1.4f, 0.6f); ai.cooldown = 20.f; beat(41); return f; }
    if (rng.chance(dt / 150.f) && p.held < 0) {
      ai.nap = rng.range(3.5f, 5.f); p.st = PState::Nap; p.stT = ai.nap; say(p.idx, "zzz...", 3.f, false, 6); ai.cooldown = 40.f; beat(41); return f;
    }
    if (rng.chance(dt / 110.f) && p.held < 0) {
      // proudly bring a wrong item (a gnome, a flamingo...)
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && (items[i].id == ItemId::Gnome || items[i].id == ItemId::Flamingo) && items[i].st == IState::Planted && distXZ(items[i].pos, p.pos) < 18.f) {
        ai.target = i; say(p.idx, "Look what I found!", 3.f, false, 5); ai.cooldown = 25.f; beat(41); break;
      }
    }
    if (rng.chance(dt / 120.f) && p.held < 0) {
      // over-enthusiastic dive straight into a bin
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && isBin(items[i].id) && items[i].st == IState::Rest && distXZ(items[i].pos, p.pos) < 7.f) {
        V3 d = normXZ(items[i].pos - p.pos);
        setStick(p, f, d); f.z = true; ai.cooldown = 35.f; say(p.idx, "YOLO!", 1.6f); return f;
      }
    }
  }
  // greet / high five when the human is close and idle
  if (human && dHuman < 3.f && human->idleT > 3.f && ai.greet <= 0 && p.held < 0) {
    ai.greet = 12.f; say(p.idx, "High five!", 2.f, false, 4); pop("*clap*", (p.pos + human->pos) * 0.5f + v3(0, 2.2f, 0), Color{255, 240, 120, 255}, 0.9f);
    sfx(Sfx::Pop, p.pos, 1.5f, 0.6f); fx(FxKind::Star, (p.pos + human->pos) * 0.5f + v3(0, 2, 0), 5); beat(41);
    return f;
  }
  // ---- orders ----
  if (p.order == Order::Drive && p.seat == Seat::None) {
    if (tr.driver >= 0 && tr.driver != p.idx) { p.order = Order::Collect; }
    else {
      V3 door = cabDoorPos(p.idx);
      float d = walkTo(*this, p, f, door, 1.6f);
      if (d < 3.0f) f.cd = true;
      return f;
    }
  }
  if (p.order == Order::Follow && human) {
    // stay close, but help with heavy lifts / fire
    bool help = human->held >= 0 && (itemDef(items[human->held].id).flags & F_HEAVY) && items[human->held].h2 < 0;
    V3 tgt = human->pos - fwdFromYaw(human->yaw) * 2.2f;
    if (!help && dHuman > 3.5f) walkTo(*this, p, f, tgt, 2.f, dHuman > 9.f ? 1.f : 0.7f);
    if (help) {
      float d = walkTo(*this, p, f, items[human->held].pos, 1.4f);
      if (d < 2.2f) f.a = ((int)(t * 7) % 2) == 0;
      return f;
    }
    if (p.held >= 0 || tr.panic || tr.fire > 0.1f) work(*this, p, f, dt, true, ai.skill);
    return f;
  }
  // ---- Collect: work, but leave the fun to the human ----
  int human_fed = human ? human->fed : 0;
  bool slack = !human || human->idleT > 10.f || sinceFeed > tune::HUNGER_GRACE * 0.5f;   // human AFK or truck hungry: stop pacing and just work
  bool ahead = !slack && p.fed > human_fed + 1 + (int)(human_fed * 0.35f);
  if (human && !slack && dHuman > 26.f) {
    walkTo(*this, p, f, anchor, 8.f);  // pace itself to the player
    return f;
  }
  if (ahead && p.held < 0 && !critical) {
    // slow down: do a little dance rather than clear the yard alone
    if (ai.greet <= 0) { say(p.idx, "Your turn!", 2.2f, false, 3); ai.greet = 10.f; }
    V3 w = rotY(v3(0, 0, 1), t * 2.1f);
    if (cd.idle == IdleKind::Dance || rng.chance(0.5f)) setStick(p, f, w, 0.25f);
    return f;
  }
  work(*this, p, f, dt, false, ai.skill);
  return f;
}

void Game::runAI(float dt) {
  for (Player& p : pl) {
    if (!p.joined) continue;
    if (p.ctl == Ctl::Bot) p.in = botFrame(p, dt);
    else if (p.ctl == Ctl::Buddy) p.in = buddyFrame(p, dt);
    else if (p.ctl == Ctl::Idle || p.ctl == Ctl::Away) p.in = PadFrame{};
  }
}

void Game::takeOverBuddy(int slot, int dev) {
  Player& p = pl[slot];
  p.ctl = Ctl::Human; p.dev = dev;
  p.ai = Player::Ai{};
  p.in = PadFrame{}; p.prev = PadFrame{};
  say(slot, "My turn!", 2.2f); sfx(Sfx::Fanfare, p.pos, 1.3f, 0.5f);
  pop("PLAYER 2 JOINS!", p.pos + v3(0, 3.f, 0), Color{140, 255, 160, 255}, 1.2f);
  beat(42);
  handoverT = 2.f;
}
void Game::handBackToBuddy(int slot) {
  Player& p = pl[slot];
  p.ctl = Ctl::Buddy; p.dev = -1; p.ai = Player::Ai{}; p.order = Order::Collect;
  say(slot, "I'll take it from here!", 2.4f); sfx(Sfx::Pop, p.pos, 1.f, 0.6f);
  handoverT = 2.f;
}

}  // namespace cc
