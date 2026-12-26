#include "sim/game.hpp"
#include <cstdio>

namespace cc {

// ---------------------------------------------------------------- events
void Game::sfx(Sfx s, V3 at, float pitch, float vol) {
  Event e; e.k = EvKind::Sfx; e.a = (int)s; e.p = at; e.f = heliumT > 0 ? pitch * (1.f + 0.5f * std::min(1.f, heliumT * 0.7f)) : pitch; e.g = vol; events.push_back(std::move(e));
}
static bool isFillerWord(const std::string& w) {
  static const char* f[] = {"BOINK!", "WHOOPS!", "DOH!", "OOPSY!", "FLOP!", "TUMBLE!", "WHUMP!", "BOING!", "SPLAT!", "CRUNCH!", "CLINK!", "FLUMP!", "SPLONK!", "SQUELCH!", "TAIL BOING!", "RUSTLE!", "STEAMING!", "GLORP!", "CLINK", "OOPSY", "BONK!", "KA-CHUNK!", "WHEEEEEEE!", "WHEEEEEE...", "THWAP!", "SPLORP!"};
  for (const char* x : f) if (w == x) return true;
  return w.rfind("SPLAT!", 0) == 0 || w.rfind("WHEE", 0) == 0 || w.rfind("BONK", 0) == 0;
}
void Game::pop(const std::string& text, V3 at, Color c, float scale) {
  if (setPieceActive() && isFillerWord(text)) {   // while a set piece runs the small words stay out of the way: two per 1.5 s, so the jokes stay readable
    if (t - fillerWinT > 1.5f) { fillerWinT = t; fillerN = 0; }
    if (++fillerN > 2) return;
  }
  Event e; e.k = EvKind::Pop; e.text = text; e.p = at; e.c = c; e.f = scale; events.push_back(std::move(e));
}
void Game::fx(FxKind k, V3 at, float count, V3 vel, Color c, float scale) {
  Event e; e.k = EvKind::Fx; e.a = (int)k; e.p = at; e.v = vel; e.f = count; e.g = scale; e.c = c; events.push_back(std::move(e));
}
void Game::beat(int kind) {
  if (t - lastBeatT < 1.0f) return;
  lastBeatT = t;
  beats.push_back({t, kind});
  if (kind >= 0 && kind < 16) beatKinds[kind]++;
  Event e; e.k = EvKind::Beat; e.a = kind; events.push_back(std::move(e));
}
void Game::say(int anchor, const std::string& text, float life, bool g, int icon) {
  // replace an existing bubble of the same anchor to avoid spam
  for (Bubble& b : bubbles) if (b.anchor == anchor && b.t < b.life) { b.text = text; b.t = 0; b.life = life; b.icon = icon; b.gary = g; return; }
  Bubble b; b.anchor = anchor; b.text = text; b.life = life; b.gary = g; b.icon = icon;
  bubbles.push_back(std::move(b));
}
void Game::gary(Line l, float cd) {
  if (garyCd > 0 && cd >= 0) return;
  lastGary = garyLine(l, rng);
  say(100, lastGary, 3.6f, true);
  garyCd = cd > 0 ? cd : 5.0f;
  if (l == Line::Roast || l == Line::Bored || l == Line::Slow) beat(1);
}

V3 Game::hopperPos() const { return toWorld(V3{0, 0, tune::HOPPER_LOCAL_Z - 0.2f}, tr.pos, tr.yaw); }
V3 Game::hopperMouth() const { return toWorld(V3{0, tune::HOPPER_LOCAL_Y + 0.9f, tune::HOPPER_LOCAL_Z - 0.1f}, tr.pos, tr.yaw); }
V3 Game::hoodPos() const { return toWorld(V3{0, 0, tune::TRUCK_LEN * 0.5f + 0.9f}, tr.pos, tr.yaw); }
V3 Game::cabDoorPos(int seat) const { return toWorld(V3{seat == 0 ? -1.9f : 1.9f, 0, 2.0f}, tr.pos, tr.yaw); }

float Game::nearestPlayerDist(V3 p) const {
  float d = 1e9f;
  for (const Player& q : pl) if (q.joined && q.st != PState::Cab) d = std::min(d, distXZ(q.pos, p));
  return d;
}
float Game::nearestHumanDist(V3 p) const {
  float d = 1e9f;
  for (const Player& q : pl) if (q.joined && (q.ctl == Ctl::Human)) d = std::min(d, distXZ(q.pos, p));
  if (d > 1e8f) return nearestPlayerDist(p);
  return d;
}

bool Game::autoMode() const {
  if (tr.driver < 0) return true;
  return pl[tr.driver].ctl == Ctl::Buddy;
}

bool Game::truckSolidHit(V3 p, float r, V3* push) const {
  if (tr.pos.y > 1.5f) return false;      // flying (the dump gate's boot): nothing is hit under it
  V3 l = toLocal(p, tr.pos, tr.yaw);
  float hx = tune::TRUCK_WID * 0.5f + r, hz = tune::TRUCK_LEN * 0.5f + r;
  if (std::fabs(l.x) < hx && std::fabs(l.z) < hz) {
    if (push) {
      float px = hx - std::fabs(l.x), pz = hz - std::fabs(l.z);
      V3 n = px < pz ? V3{l.x < 0 ? -1.f : 1.f, 0, 0} : V3{0, 0, l.z < 0 ? -1.f : 1.f};
      V3 d = n * (px < pz ? px : pz);
      *push = rotY(d, tr.yaw);
    }
    return true;
  }
  return false;
}

V3 Game::lotYardPoint(int lot, float lateral, float along) {
  const Lot& l = world.lots[lot];
  return world.route.posAt(l.s + along, l.side * lateral);
}

// ---------------------------------------------------------------- items
int Game::spawnItem(ItemId id, V3 pos, V3 vel, int lot) {
  int idx = -1;
  for (int i = 0; i < (int)items.size(); i++) if (!items[i].alive) { idx = i; break; }
  if (idx < 0) { items.emplace_back(); idx = (int)items.size() - 1; }
  Item& it = items[idx];
  it = Item{};
  it.alive = true; it.id = id; it.pos = pos; it.vel = vel; it.lot = lot;
  it.yaw = rng.f() * TAU_F;
  it.st = Vector3Length(vel) > 0.01f ? IState::Fly : IState::Rest;
  it.tint = rng.i(6);
  return idx;
}
void Game::killItem(int i) {
  Item& it = items[i];
  if (!it.alive) return;
  if (it.pTaken || (it.lot >= 0 && it.owned && isPrecious(it.id))) rageLost(i);
  for (Player& p : pl) if (p.held == i) p.held = -1;
  it.alive = false;
}
int Game::nearestItem(V3 p, float reach, int self, bool grabbable) const {
  int best = -1; float bd = reach * reach;
  for (int i = 0; i < (int)items.size(); i++) {
    const Item& it = items[i];
    if (!it.alive || i == self) continue;
    if (grabbable && (it.st == IState::Held || it.st == IState::Stolen)) continue;
    if (grabbable && (itemDef(it.id).flags & F_SOLID) && false) continue;
    float d = dist2XZ(it.pos, p) - sqr(itemDef(it.id).r * 0.6f);
    if (std::fabs(it.pos.y - (zg.on ? p.y : 0.f)) > 3.5f) continue;
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

void Game::complain(int lot, const char* at, V3 where, const Item* item) {
  if (lot < 0) return;
  if (item && isPrecious(item->id)) return;     // precious things anger people through the rage system instead
  Lot& l = world.lots[lot];
  // find resident
  for (size_t ri = 0; ri < res.size(); ri++) {
    Resident& r = res[ri];
    if (r.lot != lot) continue;
    if (r.cd > 0 || rageBusy(r.st)) return;
    r.cd = 6.f;
    r.st = ResState::Angry; r.t = 3.f; r.fallen = 0;
    say(200 + (int)ri, complaintLine(rng), 2.6f);
    sfx(Sfx::GrannyBlah, r.pos, 0.8f + rng.f() * 0.6f, 0.8f);
    l.complaints++;
    st.complaints++;
    float love = 1.f;
    for (const Player& p : pl) if (p.joined && p.ctl != Ctl::Away) love = std::min(love, charDef(p.ch).resLove);
    score -= (int)std::round(4 * love);
    beat(2);
    return;
  }
}

// ---------------------------------------------------------------- stability
void Game::hurtTruck(float amt, const char* why, V3 at, bool silent) {
  if (tr.exploded || cfg.practice || zg.on) return;
  float perk = 1.f;
  if (tr.perk == (int)Perk::PaddedBumper && why && std::string(why) == "bump") perk = 0.55f;
  float a = amt * damageMul() * perk;
  tr.stab -= a;
  dmgBy[why ? why : "?"] += a;
  clearHurt(why, a);
  tr.squash = std::min(1.f, tr.squash + a * 0.08f);
  tr.bulge = std::min(1.f, tr.bulge + 0.4f);
  if (!silent && a > 1.5f) {
    gary(Line::Hurt, 3.5f);
    doShake(std::min(1.f, a * 0.06f));
  }
  if (tr.stab <= 0) {
    tr.stab = 0;
    if (!tr.panic) {
      tr.panic = true; tr.panicT = clearPanicTime(); clr.panicTotal = tr.panicT; tr.whacks = 0;
      sfx(Sfx::Alarm, tr.pos, 1, 1.f);
      gary(Line::Panic, 0.1f);
      pop("MAYDAY!", tr.pos + v3(0, 4.5f, 0), Color{255, 70, 60, 255}, 1.6f);
      beat(3);
    }
  }
}

void Game::updateStability(float dt) {
  Truck& T = tr;
  if (T.exploded) { T.explodeT += dt; return; }
  if (T.panic) {
    T.panicT -= dt;
    if (T.whacks >= 3) {
      T.panic = false; T.stab = tune::STAB_PANIC_RESET; T.fire = 0; T.rumble = std::min(T.rumble, 0.3f);
      sfx(Sfx::Fanfare, T.pos, 1.2f, 0.7f);
      gary(Line::Saved, 0.1f);
      pop("PHEW!!", T.pos + v3(0, 4.5f, 0), Color{120, 255, 120, 255}, 1.6f);
      st.explosionsAverted++;
      fx(FxKind::Confetti, T.pos + v3(0, 3, 0), 40);
      beat(4);
    } else if (T.panicT <= 0) {
      T.exploded = true; T.explodeT = 0;
      sfx(Sfx::Explosion, T.pos, 1.f, 1.f);
      fx(FxKind::Boom, T.pos + v3(0, 1.5f, 0), 60, v3(0, 6, 0), Color{255, 160, 40, 255}, 2.5f);
      fx(FxKind::Smoke, T.pos + v3(0, 2, 0), 60);
      pop("KABLAM!!!", T.pos + v3(0, 5, 0), Color{255, 90, 40, 255}, 2.4f);
      gary(Line::Explode, 0.1f);
      doShake(2.f);
      // launch everyone around
      for (Player& p : pl) if (p.joined) {
        if (p.seat != Seat::None) exitTruck(p, true);
        V3 d = normXZ(p.pos - T.pos); if (lenXZ(d) < 0.01f) d = v3(1, 0, 0);
        launchPlayer(p, d * 9 + v3(0, 12, 0), 2.f);
      }
      finish(Outcome::Lose);
    }
    return;
  }
  // slow regeneration when things are calm
  sinceFeed += dt;
  if (cfg.chaos > 0.01f && sinceFeed > tune::HUNGER_GRACE) {
    hurtTruck(tune::HUNGER_DRAIN * cfg.chaos * dt, "hunger", T.pos, true);
    hungerSay -= dt;
    if (hungerSay <= 0) {
      hungerSay = 11.f;
      gary(Line::Bored, 0.1f);
      sfx(Sfx::Rumble, T.pos, 1.4f, 0.6f);
      pop("*TUMMY GROWL*", T.pos + v3(0, 4.2f, 0), Color{255, 190, 90, 255}, 1.1f);
      beat(8);
    }
  }
  bool calm = T.fire < 0.05f && T.rumble < 0.5f && T.hv.empty() && sinceFeed < tune::HUNGER_GRACE * 0.7f;
  float regen = (cfg.difficulty == 0 ? tune::STAB_REGEN_EASY : (cfg.difficulty == 1 ? tune::STAB_REGEN_NORMAL : tune::STAB_REGEN_HARD));
  if (calm && T.stab < tune::STAB_MAX) T.stab = std::min(tune::STAB_MAX, T.stab + regen * dt);
  if (T.fire > 0.02f) hurtTruck(tune::TRUCK_FIRE_DAMAGE * T.fire * dt, "fire", T.pos, true);
  // heat
  float want = (std::fabs(T.speed) > 11.f ? 0.1f : -0.12f) + (T.fire > 0.1f ? 0.15f : 0.f) + (T.perk == (int)Perk::TurboBeans ? 0.03f : 0.f);
  T.heat = clampf(T.heat + want * dt * (T.fx[(int)TFx::Frost] > 0 ? -1.f : 1.f), 0.f, 1.2f);
  if (T.heat > 1.f) { hurtTruck(2.2f * dt, "heat", T.pos, true); if (rng.chance(dt * 6)) fx(FxKind::Smoke, hoodPos() + v3(0, 2, 0), 2); }
}

// ---------------------------------------------------------------- fire
void Game::ignite(int idx) {
  Item& it = items[idx];
  if (!it.alive || it.fire > 0) return;
  if (!(itemDef(it.id).flags & F_FLAM) && it.id != ItemId::Barrel) return;
  if (mood(cfg.shift).rain && rng.chance(0.4f)) return;
  it.fire = 0.2f; it.burnT = 0;
  st.fires++;
  sfx(Sfx::FireWhoosh, it.pos, 1.f, 0.6f);
  if (it.st == IState::Planted) it.st = IState::Planted;
  if (it.lot >= 0) complain(it.lot, "fire", it.pos, &it);
  beat(5);
}
void Game::ignitePlayer(Player& p) {
  if (p.burn > 0 || p.st == PState::Cab || p.st == PState::Slurp || cfg.practice) return;
  p.burn = 1.f; p.stT = 0;
  float resist = charDef(p.ch).fireResist;
  float dur = (p.kid ? tune::BURN_TIME_KID : tune::BURN_TIME) * (0.4f + 0.6f * resist);
  if (steadyFeet(p)) dur = std::min(dur, 2.f);   // about two seconds for a steered player
  p.st = PState::Burn; p.stT = dur;
  if (p.held >= 0) dropHeld(p, true);
  sfx(Sfx::Ow, p.pos, 0.9f + p.idx * 0.2f, 0.9f);
  sfx(Sfx::Whistle, p.pos, 1.f, 0.6f);
  pop("HOT HOT HOT!", p.pos + v3(0, 2.6f, 0), Color{255, 140, 30, 255}, 1.1f);
  p.burns++; st.burnedTime += dur;
  beat(6);
}
void Game::igniteTruck(float amt) {
  if (tr.exploded) return;
  if (tr.fire <= 0.02f) { gary(Line::Fire, 0.1f); beat(5); sfx(Sfx::FireWhoosh, tr.pos, 0.8f, 0.8f); }
  tr.fire = std::min(1.f, tr.fire + amt);
}

void Game::sprayAt(V3 from, V3 dir, float range, float width, float power, bool foam, int owner) {
  dir = normXZ(dir);
  if (foam) spFoamAt(from + dir * std::min(range, 4.5f), 1.3f, 9.f);
  const Mood& m = mood(cfg.shift);
  (void)m;
  auto inCone = [&](V3 p, float extra) {
    V3 d = p - from; d.y = 0;
    float dist = lenXZ(d);
    if (dist > range + extra) return false;
    if (dist < 0.5f) return true;
    float cs = (d.x * dir.x + d.z * dir.z) / dist;
    return cs > std::cos(width) ;
  };
  for (int i = 0; i < (int)items.size(); i++) {
    Item& it = items[i];
    if (!it.alive || it.fire <= 0) continue;
    if (inCone(it.pos, itemDef(it.id).r)) {
      it.fire -= power * 0.05f;
      if (it.fire <= 0) { it.fire = 0; st.extinguished++; fx(FxKind::Smoke, it.pos + v3(0, 0.8f, 0), 6); sfx(Sfx::Extinguish, it.pos, 1.3f, 0.5f); if (owner >= 0) { score += 3; } }
    }
  }
  for (Player& p : pl) {
    if (!p.joined || p.idx == owner) continue;
    if (p.burn > 0 && inCone(p.pos, 0.5f)) {
      p.burn = 0; if (p.st == PState::Burn) { p.st = PState::Walk; p.stT = 0; }
      st.extinguished++; fx(FxKind::Smoke, p.pos + v3(0, 1, 0), 8);
      pop("PHSSSST!", p.pos + v3(0, 2.4f, 0), Color{150, 220, 255, 255}, 1.f);
      p.soak = 3.f; beat(7);
    }
  }
  if (owner >= 0 && pl[owner].burn > 0 && foam) { /* self-spray: nothing */ }
  // truck
  V3 tc = tr.pos;
  if (tr.fire > 0 && inCone(tc, 2.6f)) {
    tr.fire = std::max(0.f, tr.fire - power * 0.035f);
    if (tr.fire <= 0.0f) { st.extinguished++; gary(Line::Saved, 2.f); fx(FxKind::Smoke, tr.pos + v3(0, 2, 0), 10); }
    tr.heat = std::max(0.f, tr.heat - power * 0.03f);
  }
  // actors on fire: bees get blasted away, goose gets sprayed
  for (Actor& a : actors) {
    if (!a.alive) continue;
    if ((a.k == ActorKind::Bees || a.k == ActorKind::Goose || a.k == ActorKind::Raccoon || a.k == ActorKind::Dog || a.k == ActorKind::Gulls) && inCone(a.pos, 1.2f)) {
      a.hp -= power * 0.07f;
    }
  }
}

void Game::explodeAt(V3 at, float radius, float power, float truckDmg, int fireItems) {
  spBlast(at, radius);
  sfx(Sfx::Explosion, at, 1.1f, 1.f);
  fx(FxKind::Boom, at + v3(0, 1, 0), 50, v3(0, 5, 0), Color{255, 170, 50, 255}, 1.6f);
  fx(FxKind::Smoke, at + v3(0, 1.5f, 0), 40);
  pop("KA-BLOOEY!", at + v3(0, 3.f, 0), Color{255, 100, 50, 255}, 1.8f);
  doShake(0.9f);
  beat(8);
  for (int i = 0; i < (int)items.size(); i++) {
    Item& it = items[i];
    if (!it.alive || it.st == IState::Held) continue;
    float d = distXZ(it.pos, at);
    if (d < radius) {
      V3 dir = normXZ(it.pos - at); if (lenXZ(dir) < 0.01f) dir = v3(1, 0, 0);
      float f = (1.f - d / radius) * power;
      it.vel = it.vel + dir * (f * 1.3f) + v3(0, f * 0.8f + 3, 0);
      it.st = IState::Fly; it.spinP = rng.range(-8, 8); it.spinR = rng.range(-8, 8);
      if (fireItems > 0 && rng.chance(0.5f)) ignite(i);
    }
  }
  for (Player& p : pl) {
    if (!p.joined || p.seat != Seat::None) continue;
    float d = distXZ(p.pos, at);
    if (d < radius) {
      V3 dir = normXZ(p.pos - at); if (lenXZ(dir) < 0.01f) dir = v3(1, 0, 0);
      float f = (1.f - d / radius) * power;
      launchPlayer(p, dir * f * 0.9f + v3(0, 6 + f * 0.4f, 0), 0, true);
      if (d < radius * 0.5f && rng.chance(0.5f)) ignitePlayer(p);
    }
  }
  float dt2 = distXZ(tr.pos, at);
  if (dt2 < radius + 3.f && truckDmg > 0) hurtTruck(truckDmg * (1.f - 0.5f * dt2 / (radius + 3.f)), "boom", at);
  for (Actor& a : actors) if (a.alive && distXZ(a.pos, at) < radius) a.hp -= 5;
}

// ---------------------------------------------------------------- hopper
void Game::ejectFromHopper(ItemId id, float sp) {
  V3 m = hopperMouth();
  V3 back = fwdFromYaw(tr.yaw) * -1.f;
  V3 side = rightOf(tr.yaw) * rng.range(-3.f, 3.f);
  int i = spawnItem(id, m + back * 0.6f, back * (5.f * sp) + side + v3(0, 9.f * sp, 0), -1);
  items[i].junk = true; items[i].owned = false; items[i].spinP = rng.range(-6, 6);
  items[i].thrownT = 0.6f;
}

void Game::applyReaction(Reaction r, V3 at, int itemIdx) {
  Truck& T = tr;
  V3 mouth = hopperMouth();
  V3 behind = hopperPos();
  auto playersBehind = [&](float rad, auto fn) {
    for (Player& p : pl) if (p.joined && p.seat == Seat::None && distXZ(p.pos, behind) < rad) fn(p);
  };
  switch (r) {
    case Reaction::Blush: T.fx[(int)TFx::Blush] = 3.5f; fx(FxKind::Heart, tr.pos + v3(0, 3.5f, 1.5f), 8); pop("tee-hee", mouth + v3(0, 1.5f, 0), Color{255, 140, 200, 255}); break;
    case Reaction::Feathers: T.fx[(int)TFx::Feathers] = 4; fx(FxKind::Feather, mouth, 30, v3(0, 3, 0), Color{255, 130, 180, 255}); sfx(Sfx::GooseHonk, tr.pos, 1.6f, 0.7f); break;
    case Reaction::FlameOut: {
      T.fx[(int)TFx::Fire] = 1.2f; fx(FxKind::Fire, behind + v3(0, 1, 0), 40, rotY(v3(0, 1, -7), tr.yaw), Color{255, 150, 40, 255}, 1.4f);
      sfx(Sfx::FireWhoosh, tr.pos, 0.8f, 0.9f);
      playersBehind(3.6f, [&](Player& p) { if (rng.chance(0.55f)) ignitePlayer(p); });
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && distXZ(items[i].pos, behind) < 5.f && rng.chance(0.7f)) ignite(i);
      break; }
    case Reaction::Letters: fx(FxKind::Confetti, mouth + v3(0, 1, 0), 30, v3(0, 5, 0), Color{250, 250, 240, 255}); pop("YOU'VE GOT MAIL!", mouth + v3(0, 2, 0), Color{120, 190, 255, 255}); break;
    case Reaction::Mow: fx(FxKind::Leaf, behind + v3(0, 1.5f, 0), 40, v3(0, 5, -3), Color{90, 200, 70, 255}); T.fx[(int)TFx::Boost] = 0.6f; sfx(Sfx::Whoosh, tr.pos, 0.6f); break;
    case Reaction::Trampoline: T.tramp = 3; sfx(Sfx::Sproing, tr.pos, 1.f, 1.f); fx(FxKind::Ring, mouth, 3, v3(0, 0, 0), Color{255, 255, 255, 255}); pop("BOING-OING-OING", mouth + v3(0, 2, 0), Color{120, 255, 160, 255}, 1.2f); break;
    case Reaction::Splash: fx(FxKind::Water, behind + v3(0, 1, 0), 45, v3(0, 7, 0), Color{120, 190, 255, 255}); sfx(Sfx::Splash, tr.pos, 1.f);
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].fire > 0 && distXZ(items[i].pos, behind) < 7.f) { items[i].fire = 0; st.extinguished++; fx(FxKind::Smoke, items[i].pos, 5); }
      T.fire = std::max(0.f, T.fire - 0.5f);
      playersBehind(7.f, [&](Player& p) { if (p.burn > 0) { p.burn = 0; if (p.st == PState::Burn) { p.st = PState::Walk; } } p.soak = 3.f; });
      break;
    case Reaction::Static: T.staticT = 5.f; T.fx[(int)TFx::Static] = 5.f; fx(FxKind::Spark, tr.pos + v3(0, 3.5f, 0), 20); sfx(Sfx::Zap, tr.pos, 1.4f); break;
    case Reaction::Tuba: T.fx[(int)TFx::Tuba] = 6.5f; T.tootT = 0; break;
    case Reaction::Sigh: T.fx[(int)TFx::Sigh] = 2.5f; T.stab = std::min(tune::STAB_MAX, T.stab + 2.5f); fx(FxKind::Zzz, tr.pos + v3(0, 3.8f, 1.8f), 3); pop("ahhhh...", mouth + v3(0, 2, 0), Color{200, 200, 255, 255}); break;
    case Reaction::Frost: T.fx[(int)TFx::Frost] = 5.f; T.fire = 0; T.heat = 0; fx(FxKind::Ice, tr.pos + v3(0, 2.5f, 0), 30, v3(0, 2, 0), Color{190, 235, 255, 255}); pop("BRRRR!", mouth + v3(0, 2, 0), Color{170, 230, 255, 255}); T.stab = std::min(tune::STAB_MAX, T.stab + 2.f); break;
    case Reaction::Piano: sfx(Sfx::PianoGliss, tr.pos, 1.f, 0.9f); fx(FxKind::Note, tr.pos + v3(0, 3, 0), 12); T.fx[(int)TFx::Party] = 2.5f; T.stab = std::min(tune::STAB_MAX, T.stab + 2.f); break;
    case Reaction::Fireworks: {
      for (int i = 0; i < 6; i++) fx(FxKind::Firework, mouth + v3(rng.range(-1.5f, 1.5f), 1, rng.range(-1.5f, 1.5f)), 1, v3(rng.range(-2.f, 2.f), 14 + rng.f() * 5, rng.range(-2.f, 2.f)), Color{(unsigned char)rng.irange(120, 255), (unsigned char)rng.irange(60, 255), (unsigned char)rng.irange(80, 255), 255});
      sfx(Sfx::FireworkWhistle, tr.pos, 1.f, 0.8f); T.fx[(int)TFx::Party] = 3.f; break; }
    case Reaction::Zap: sfx(Sfx::Zap, tr.pos, 1.f, 1.f); fx(FxKind::Spark, tr.pos + v3(0, 2, 0), 40, v3(0, 3, 0), Color{140, 220, 255, 255}); T.fx[(int)TFx::Zapped] = 2.f;
      playersBehind(4.5f, [&](Player& p) { tumble(p, tune::TUMBLE_TIME * 0.6f, V3{0, 4, 0}); pop("ZZZAP!", p.pos + v3(0, 2.6f, 0), Color{140, 230, 255, 255}); });
      hurtTruck(2.f, "zap", tr.pos, true); break;
    case Reaction::Mystery: {
      static const Reaction opts[] = {Reaction::Gas, Reaction::Bubbles, Reaction::Party, Reaction::Frost, Reaction::Fireworks, Reaction::Slime, Reaction::Sneeze, Reaction::Tuba};
      applyReaction(opts[rng.i(8)], at, itemIdx); pop("MYSTERY!", mouth + v3(0, 3, 0), Color{200, 120, 255, 255}); break; }
    case Reaction::Gas: T.fx[(int)TFx::Green] = 4.f; fx(FxKind::Gas, behind + v3(0, 1, 0), 40, v3(0, 1, -2), Color{150, 220, 80, 255}, 1.3f); sfx(Sfx::FartB, tr.pos, 0.9f, 1.f);
      gary(Line::Gas, 0.1f); st.farts++; T.rumble += 0.1f; break;
    case Reaction::Beans: T.fx[(int)TFx::Boost] = 3.2f; sfx(Sfx::FartA, tr.pos, 0.8f, 1.f); fx(FxKind::Fire, behind + v3(0, 0.8f, 0), 30, rotY(v3(0, 1, -8), tr.yaw), Color{255, 200, 60, 255}, 1.2f); fx(FxKind::Gas, behind, 20, v3(0, 1, -3), Color{150, 220, 80, 255}); pop("ROCKET FART!", behind + v3(0, 3, 0), Color{255, 190, 50, 255}, 1.5f); st.farts++; break;
    case Reaction::Bubbles: T.fx[(int)TFx::Bubbles] = 6.f; fx(FxKind::Bubble, tr.pos + v3(0, 2, 0), 40, v3(0, 2, 0)); sfx(Sfx::Pop, tr.pos, 1.3f); break;
    case Reaction::Party: T.fx[(int)TFx::Party] = 9.f; fx(FxKind::Confetti, tr.pos + v3(0, 3, 0), 50); sfx(Sfx::Cheer, tr.pos, 1.f, 0.7f); style += 5;
      for (Resident& rs : res) if (distXZ(rs.pos, tr.pos) < 30.f && rs.st != ResState::Sleep) { rs.st = ResState::Dance; rs.t = 6.f; }
      break;
    case Reaction::Squeak: T.fx[(int)TFx::Squeak] = 22.f; sfx(Sfx::Squeak, tr.pos, 1.2f); break;
    case Reaction::Hose: T.fx[(int)TFx::Hose] = 4.f; fx(FxKind::Water, tr.pos + v3(0, 2.5f, 0), 30, v3(0, 5, 0), Color{140, 200, 255, 255}); break;
    case Reaction::Strike: sfx(Sfx::Crash, tr.pos, 1.f, 1.f); pop("STRIKE!!", mouth + v3(0, 2, 0), Color{255, 230, 60, 255}, 1.6f); style += 10;
      for (Item& it : items) if (it.alive && it.st != IState::Held && it.st != IState::Planted && distXZ(it.pos, behind) < 6.f && it.pinned < 0) {
        V3 d = normXZ(it.pos - behind); it.vel = it.vel + d * 8 + v3(0, 5, 0); it.st = IState::Fly; it.spinP = rng.range(-9, 9); }
      break;
    case Reaction::Slip: T.fx[(int)TFx::Slip] = 1.6f; T.eyeSpin = 2.f; sfx(Sfx::SlideDown, tr.pos, 1.f); break;
    case Reaction::Yum: fx(FxKind::Heart, mouth + v3(0, 2, 0), 6); T.chew = 1.f; sfx(Sfx::Chomp, tr.pos, 1.2f); break;
    case Reaction::Flush: sfx(Sfx::Flush, tr.pos, 1.f, 0.9f); fx(FxKind::Water, behind + v3(0, 1, 0), 30, v3(0, 3, 0), Color{140, 210, 255, 255}); break;
    case Reaction::Splat: fx(FxKind::Goo, behind + v3(0, 1, 0), 30, v3(0, 3, -2), Color{255, 150, 30, 255}); sfx(Sfx::Splat, tr.pos, 1.f);
      playersBehind(2.8f, [&](Player& p) { p.soak = 1; pop("SPLORCH!", p.pos + v3(0, 2.2f, 0), Color{255, 150, 30, 255}); }); break;
    case Reaction::Rattle: fx(FxKind::Star, tr.pos + v3(0, 3, 0), 10, v3(0, 3, 0), Color{240, 240, 230, 255}); sfx(Sfx::Rattle, tr.pos, 1.f); T.bounce = 1.f; break;
    case Reaction::Sneeze: T.fx[(int)TFx::Sneeze] = 1.2f; sfx(Sfx::Sneeze, tr.pos, 0.8f, 1.f); fx(FxKind::Leaf, behind + v3(0, 1.5f, 0), 40, rotY(v3(0, 1, -9), tr.yaw), Color{120, 200, 80, 255});
      for (Item& it : items) if (it.alive && it.st != IState::Held && it.st != IState::Planted && it.pinned < 0 && distXZ(it.pos, behind) < 4.5f) { it.vel = it.vel + normXZ(it.pos - behind) * 7.f + v3(0, 4, 0); it.st = IState::Fly; }
      playersBehind(4.f, [&](Player& p) { tumble(p, tune::TUMBLE_TIME * 0.7f, rotY(v3(0, 4, -9), tr.yaw)); pop("AH-CHOOO!", p.pos + v3(0, 2.4f, 0), Color{200, 255, 150, 255}); });
      break;
    case Reaction::Ouch: T.fx[(int)TFx::Static] = 0; sfx(Sfx::Ow, tr.pos, 1.4f); fx(FxKind::Sweat, tr.pos + v3(0, 3.5f, 1.5f), 10); T.eyeSpin = 1.f; hurtTruck(1.f, "cactus", tr.pos, true); break;
    case Reaction::Bongo: T.bounce = 3.f; fx(FxKind::Note, tr.pos + v3(0, 3, 0), 10); break;
    case Reaction::Foam: T.fx[(int)TFx::Foam] = 3.f; T.fire = 0; spFoamAt(behind, 2.6f, 11.f); fx(FxKind::Foam, tr.pos + v3(0, 2, 0), 60, v3(0, 4, 0)); sfx(Sfx::Extinguish, tr.pos, 0.8f);
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].fire > 0 && distXZ(items[i].pos, behind) < 9.f) { items[i].fire = 0; st.extinguished++; }
      for (Player& p : pl) if (p.joined && distXZ(p.pos, tr.pos) < 9.f && p.burn > 0) { p.burn = 0; if (p.st == PState::Burn) p.st = PState::Walk; }
      break;
    case Reaction::Inflate: T.fx[(int)TFx::Inflate] = 4.f; sfx(Sfx::SlideUp, tr.pos, 1.f); break;
    case Reaction::Birds: fx(FxKind::Feather, tr.pos + v3(0, 3, 0), 20, v3(0, 4, 0), Color{120, 180, 255, 255}); sfx(Sfx::Chitter, tr.pos, 1.7f); break;
    case Reaction::Propane: sfx(Sfx::Rumble, tr.pos, 0.8f); fx(FxKind::Sweat, tr.pos + v3(0, 3.5f, 1.5f), 6); T.bulge = 1; break;
    // bin contents
    case Reaction::Fish: T.fx[(int)TFx::Green] = 5.f; fx(FxKind::Stink, behind + v3(0, 1, 0), 30, v3(0, 2, 0), Color{140, 210, 90, 255}); fx(FxKind::Fly, behind + v3(0, 2, 0), 12); sfx(Sfx::Burp, tr.pos, 0.7f); pop("PEE-YEW!", mouth + v3(0, 2, 0), Color{150, 220, 90, 255}); break;
    case Reaction::Pizza: sfx(Sfx::BurpBig, tr.pos, 1.f, 0.9f); fx(FxKind::Heart, mouth + v3(0, 2, 0), 5); st.burps++; break;
    case Reaction::Glitter: fx(FxKind::Glitter, behind + v3(0, 1.5f, 0), 60, v3(0, 4, 0), Color{255, 200, 255, 255}, 1.2f); sfx(Sfx::Pop, tr.pos, 1.6f); playersBehind(4.f, [&](Player& p) { p.sparkle = 20.f; }); pop("SPARKLE!", mouth + v3(0, 2, 0), Color{255, 160, 255, 255}); break;
    case Reaction::Socks: fx(FxKind::Sock, mouth + v3(0, 1, 0), 14, v3(0, 9, 0)); sfx(Sfx::Whoosh, tr.pos, 1.5f); pop("SOCK SHOWER!", mouth + v3(0, 2, 0), Color{255, 120, 120, 255}); break;
    case Reaction::Slime: fx(FxKind::Goo, behind + v3(0, 1.2f, 0), 36, v3(0, 4, -2), Color{110, 230, 90, 255}); sfx(Sfx::Squelch, tr.pos, 0.8f);
      playersBehind(2.6f, [&](Player& p) { p.soak = 2; if (rng.chance(0.4f) && p.st == PState::Walk) tumble(p, tune::TUMBLE_TIME * 0.6f, rotY(v3(0, 3, -5), tr.yaw), "squish"); });
      break;
    case Reaction::Confetti: fx(FxKind::Confetti, mouth + v3(0, 1, 0), 40, v3(0, 5, 0)); sfx(Sfx::Cheer, tr.pos, 1.5f, 0.4f); break;
    case Reaction::Cat: {
      Actor a; a.alive = true; a.k = ActorKind::Cat; a.pos = mouth + v3(0, 0.5f, 0); a.vel = rotY(v3(rng.range(-3.f, 3.f), 7, -4), tr.yaw); a.t = 6; a.r = 0.4f;
      actors.push_back(a); sfx(Sfx::Yowl, tr.pos, 1.f, 0.9f); pop("MEOWWW!", mouth + v3(0, 2, 0), Color{255, 200, 100, 255}); break; }
    case Reaction::Peel:
      for (int i = 0; i < 4; i++) { int k = spawnItem(ItemId::Banana, behind + v3(rng.range(-1.f, 1.f), 2.f, rng.range(-1.f, 1.f)), rotY(v3(rng.range(-3.f, 3.f), 5, -rng.range(2.f, 6.f)), tr.yaw)); items[k].junk = true; items[k].owned = false; }
      pop("PEEL OUT!", mouth + v3(0, 2, 0), Color{255, 230, 60, 255}); break;
    case Reaction::Tools: sfx(Sfx::Clang, tr.pos, 1.f); T.stab = std::min(tune::STAB_MAX, T.stab + 4.f); pop("TUNE-UP!", mouth + v3(0, 2, 0), Color{200, 200, 220, 255}); fx(FxKind::Spark, mouth, 12); break;
    default: break;
  }
}

void Game::feedItem(int idx, int by) {
  Item& it = items[idx];
  if (!it.alive) return;
  sinceFeed = 0;
  goalsFed(it, by);
  placeFed(it, by);
  const ItemDef& d = itemDef(it.id);
  V3 mouth = hopperMouth();
  bool isBin = (d.flags & F_BIN) != 0;
  int pts = d.pts;
  int lot = it.lot;
  Reaction react = d.react;
  if (isBin && it.id != ItemId::BinEmpty) {
    int c = it.content >= 0 ? it.content : rng.i(kBinContentCount);
    pts += kBinContents[c].bonus;
    react = kBinContents[c].react;
    pop(kBinContents[c].name, mouth + v3(0, 3.3f, 0), Color{255, 255, 255, 255}, 0.8f);
  }
  if (it.junk) pts = 0;
  // trampoline gag: spit up bananas instead
  bool trampSpit = false;
  if (tr.tramp > 0 && it.id != ItemId::Trampoline) {
    tr.tramp--; trampSpit = true;
    ejectFromHopper(rng.chance(0.5f) ? ItemId::Banana : ItemId::FlowerPot, 1.6f);
    ejectFromHopper(ItemId::Pizza, 1.3f);
  }
  // style bonuses
  int bonus = 0;
  if (it.thrownT > 0 && it.airT > 0.9f) { bonus += 5; pop("SWISH!", mouth + v3(0, 2.2f, 0), Color{120, 255, 255, 255}, 1.2f); sfx(Sfx::Ding, mouth, 1.2f); }
  if (goals.twist == (int)Twist::Boing && it.bounces > 0 && it.thrownBy >= 0) {      // boing day: off the ground and into the truck
    const int n = std::min(it.bounces, 4); bonus += 5 + 5 * n;
    pop(n > 1 ? "TRICK SHOT! BOING x" + std::to_string(n) : "TRICK SHOT!", mouth + v3(0, 3.8f, 0), Color{255, 160, 255, 255}, 1.4f);
    sfx(Sfx::Cheer, mouth, 1.2f, 0.7f); fx(FxKind::Star, mouth + v3(0, 1.5f, 0), 14, v3(0, 3, 0));
  }
  if (zg.on) { bonus += 10; pop("SPACE SNACK!", mouth + v3(0, 3.6f, 0), Color{205, 130, 255, 255}, 1.2f); }
  if (it.h2 >= 0 || (d.flags & F_HEAVY)) { st.heavyTeam++; bonus += (it.h2 >= 0 ? 12 : 4); }
  comboT = 5.f; combo++;
  if (combo >= 3) { bonus += combo; pop("COMBO x" + std::to_string(combo), mouth + v3(0, 3.f, 0), Color{255, 140, 255, 255}, 1.1f); }
  score += pts + bonus;
  style += bonus;
  if (pts > 0) { Event e; e.k = EvKind::Fx; e.a = (int)FxKind::Coin; e.p = mouth + v3(0, 1, 0); e.f = 3; events.push_back(e); }
  if (by >= 0 && by < 2) {
    pl[by].fed++;
    if (pl[by].ctl == Ctl::Buddy) st.npcFed++; else st.playerFed++;
  }
  st.itemsFed++;
  if (isBin && it.id != ItemId::BinEmpty) st.binsFed++;
  if (it.id == ItemId::Gnome) st.gnomes++;
  if (it.id == ItemId::Flamingo) st.flamingos++;
  // lot bookkeeping
  if (lot >= 0 && isBin && it.id != ItemId::BinEmpty && !it.bonus) {
    Lot& L = world.lots[lot];
    L.binsLeft = std::max(0, L.binsLeft - 1);
    if (L.binsLeft == 0 && !L.served && L.stop >= 0) {
      L.served = true; housesServed++;
      pop("HOUSE CLEARED!", tr.pos + v3(0, 5.f, 0), Color{120, 255, 120, 255}, 1.5f);
      sfx(Sfx::Cheer, tr.pos, 1.f, 0.7f);
      for (size_t ri = 0; ri < res.size(); ri++) if (res[ri].lot == lot) { res[ri].st = ResState::Cheer; res[ri].t = 3.f; }
    }
  } else if (it.owned && lot >= 0 && !isBin && !it.junk) {
    if (isPrecious(it.id)) {
      rageFed(it, by);
      score += d.pts; st.politeScore -= 0; style += d.pts / 2;
      pop("LOOT! x2", mouth + v3(0, 3.4f, 0), Color{255, 215, 90, 255}, 1.1f);
    } else if (rng.chance(0.75f)) complain(lot, "fed", it.pos);
  }
  // sounds, pops and the truck's reaction
  if (by >= 0 && d.pts > 0 && garyCd <= 0 && rng.chance(0.25f)) gary(Line::FedGood, 4.f);
  sfx(d.sfx, tr.pos, 0.9f + rng.f() * 0.25f, 0.9f);
  sfx(Sfx::Chomp, tr.pos, 1.f, 0.5f);
  pop(d.feedLine ? d.feedLine : "NOM!", mouth + v3(0, 1.2f, 0), Color{255, 240, 90, 255}, 1.0f);
  tr.chew = 1.f; tr.mouth = 1.f; tr.squash = std::min(1.f, tr.squash + 0.3f); tr.tummy = 1.f;
  tr.fill += clampf(d.mass * 0.035f + 0.03f, 0.04f, 0.35f);
  tr.rumble = clampf(tr.rumble + d.vol * (tr.perk == (int)Perk::MegaHopper ? 1.4f : 1.f), 0.f, 1.5f);
  if (d.fuse > 0) tr.hv.push_back({it.id, d.fuse, d.fuse});
  if (!trampSpit || true) applyReaction(react, it.pos, idx);
  beat(9);
  if (phone.any) phoneFed(lot, mouth);
  fx(FxKind::Dust, mouth, 6);
  // empty bin comes flying back out towards its kerb
  if (isBin && it.id != ItemId::BinEmpty) {
    V3 target = lot >= 0 ? world.lots[lot].kerb : tr.pos;
    target = target + v3(rng.range(-1.5f, 1.5f), 0, rng.range(-1.5f, 1.5f));
    int e = spawnItem(ItemId::BinEmpty, mouth + v3(0, 0.5f, 0), V3{0, 0, 0}, lot);
    Item& eb = items[e];
    float T = 1.35f; V3 dlt = target - eb.pos;
    eb.vel = V3{dlt.x / T, (dlt.y + 0.5f * gravity() * T * T) / T, dlt.z / T};
    eb.st = IState::Fly; eb.spinP = rng.range(-7, 7); eb.owned = false; eb.junk = true;
    eb.thrownT = 0.2f;
    items[e].life = 0;
    sfx(Sfx::Whoosh, mouth, 1.3f, 0.5f);
  }
  recentFed.push_back({it.id, t}); while (!recentFed.empty() && (recentFed.size() > 24 || t - recentFed.front().t > 40.f)) recentFed.pop_front();
  items[idx].owned = false; items[idx].pTaken = false;     // gone for good: the rage system already knows
  killItem(idx);
}

void Game::crush(int by) {
  Truck& T = tr;
  if (T.jamT > 0 && clearJamWhack(by)) return;
  if (T.crushCd > 0 || T.jamT > 0) return;
  T.crushCd = 1.1f;
  float n = T.needle;
  bool perfect = n > 0.3f && n < 0.7f;
  st.crushes++;
  T.squash = 1.f; T.mouth = 0.f;
  doShake(0.25f);
  bool surprise = rng.chance(0.3f);
  sfx(Sfx::CrusherCrunch, T.pos, 0.95f + rng.f() * 0.15f, 0.9f);
  if (surprise) sfx(Sfx::CrusherSqueak, T.pos, 1.f + rng.f() * 0.4f, 0.7f);
  V3 mouth = hopperMouth();
  if (perfect) {
    T.fill = std::max(0.f, T.fill - 0.4f);
    T.rumble = std::max(0.f, T.rumble - 0.35f);
    if (!T.hv.empty()) { st.explosionsAverted += (int)T.hv.size(); pop("DEFUSED!", mouth + v3(0, 2.5f, 0), Color{120, 255, 160, 255}, 1.4f); T.hv.clear(); style += 10; }
    pop("PERFECT CRUNCH!", mouth + v3(0, 1.4f, 0), Color{255, 240, 90, 255}, 1.3f);
    fx(FxKind::Star, mouth, 12);
    st.perfectCrushes++;
    score += 3;
    beat(10);
  } else {
    T.fill = std::max(0.f, T.fill - 0.12f);
    T.rumble = std::max(0.f, T.rumble - 0.1f);
    pop("crunch", mouth + v3(0, 1.4f, 0), Color{220, 220, 220, 255}, 0.9f);
    if (rng.chance(T.fill > 0.7f ? 0.5f : 0.2f)) {
      T.jamT = 3.2f; sfx(Sfx::Clang, T.pos, 0.6f); pop("JAM!", mouth + v3(0, 2.2f, 0), Color{255, 100, 60, 255}, 1.3f);
      fx(FxKind::Smoke, mouth, 10); T.fx[(int)TFx::Jam] = 3.2f;
      beat(11);
    }
  }
}

void Game::liftArm(int by) {
  Truck& T = tr;
  if (T.armT > 0) return;
  T.armT = 1.1f;
  sfx(Sfx::Whoosh, T.pos, 0.7f, 0.8f);
  V3 hp = hopperPos();
  int taken = 0;
  float reach = 5.2f + (T.perk == (int)Perk::MagnetArm ? 4.f : 0.f);
  for (int i = 0; i < (int)items.size() && taken < 2; i++) {
    Item& it = items[i];
    if (!it.alive || it.st == IState::Held || it.pinned >= 0) continue;
    const ItemDef& d = itemDef(it.id);
    if (!(d.flags & F_BIN) || it.id == ItemId::BinEmpty) continue;
    if (distXZ(it.pos, hp) > reach) continue;
    // arc it into the hopper
    V3 target = hopperMouth();
    float Tt = 0.9f; V3 dl = target - it.pos;
    it.vel = V3{dl.x / Tt, (dl.y + 0.5f * gravity() * Tt * Tt) / Tt, dl.z / Tt};
    it.st = IState::Fly; it.forceFeed = true; it.feedTarget = target; it.thrownBy = by; it.thrownT = 0.2f; it.airT = 0;
    taken++;
  }
  // careless players loitering at the lift arm get slurped (comedy)
  for (Player& p : pl) {
    if (!p.joined || p.seat != Seat::None || p.st != PState::Walk) continue;
    if (distXZ(p.pos, hp) < 1.8f && p.held < 0 && p.idx != by && rng.chance(0.45f)) {
      p.st = PState::Slurp; p.stT = 1.8f; p.slurpRide = 0;
      p.slurps++; st.slurps++;
      sfx(Sfx::Slurp, p.pos, 1.f, 1.f);
      pop("SLUUURP!", p.pos + v3(0, 2.5f, 0), Color{255, 150, 220, 255}, 1.3f);
      beat(12);
    }
  }
  if (taken > 0) { T.mouth = 1; }
  else pop("clunk", hp + v3(0, 2, 0), Color{200, 200, 200, 255}, 0.7f);
}

void Game::updateHopper(float dt) {
  Truck& T = tr;
  T.needle += dt / 1.5f; if (T.needle > 1.f) T.needle -= 1.f;
  T.crushCd = std::max(0.f, T.crushCd - dt);
  T.armT = std::max(0.f, T.armT - dt);
  T.fill = std::max(0.f, T.fill - tune::HOPPER_DIGEST * dt * (T.perk == (int)Perk::MegaHopper ? 0.6f : 1.f));
  T.rumble = std::max(0.f, T.rumble - (oldFeet() ? 0.015f : 0.03f)   /* steadier crews feed ~60% more and burn for less: the tummy settles faster */ * dt);
  T.chew = std::max(0.f, T.chew - dt * 1.5f);
  T.mouth = std::max(0.f, T.mouth - dt * 2.5f);
  T.tummy = std::max(0.f, T.tummy - dt * 2.f);
  float cap = tune::HOPPER_CAPACITY * (T.perk == (int)Perk::MegaHopper ? 1.4f : 1.f);
  if (T.jamT > 0) {
    T.jamT -= dt;
    if (rng.chance(dt * 4.f)) { ejectFromHopper(rng.chance(0.5f) ? ItemId::Banana : ItemId::Trophy, 1.0f); sfx(Sfx::Spit, T.pos, 1.f, 0.8f); }
    if (T.jamT <= 0) { T.fx[(int)TFx::Jam] = 0; }
  }
  // overfull: spit back
  if (T.fill > cap) {
    T.fill -= 0.3f;
    ejectFromHopper(rng.chance(0.5f) ? ItemId::Pizza : ItemId::Fence, 1.2f);
    ejectFromHopper(ItemId::Banana, 1.3f);
    sfx(Sfx::BurpBig, T.pos, 0.8f, 1.f);
    pop("TOO FULL!", hopperMouth() + v3(0, 2.2f, 0), Color{255, 160, 60, 255}, 1.3f);
    hurtTruck(2.5f, "overfill", T.pos, true);
    beat(13);
  }
  // rumble: tummy noises and the occasional comic toot; blast at the top end
  if (T.rumble > 0.55f) {
    T.rumbleT -= dt;
    if (T.rumbleT <= 0) {
      T.rumbleT = 1.8f - T.rumble;
      sfx(Sfx::Rumble, T.pos, 0.9f + T.rumble * 0.4f, 0.6f);
      T.bulge = 0.6f;
      if (rng.chance(0.4f)) { sfx(rng.chance(0.5f) ? Sfx::FartA : Sfx::FartC, T.pos, 1.f + rng.f() * 0.4f, 0.8f); fx(FxKind::Gas, hopperPos() + v3(0, 1, 0), 10, v3(0, 1, 0), Color{150, 220, 80, 255}); st.farts++; }
      if (rng.chance(0.15f)) gary(Line::Rumble, 6.f);
    }
  }
  if (T.rumble >= 1.f) {
    T.rumble = 0.35f;
    sfx(Sfx::BurpBig, T.pos, 0.6f, 1.f);
    pop("BURP BLAST!", hopperMouth() + v3(0, 3, 0), Color{255, 160, 60, 255}, 1.5f);
    hurtTruck(11.f, "burp", T.pos);
    for (int k = 0; k < 4; k++) ejectFromHopper(rng.chance(0.5f) ? ItemId::Banana : ItemId::Pizza, 1.3f);
    for (Player& p : pl) if (p.joined && p.seat == Seat::None && distXZ(p.pos, hopperPos()) < 5.f)
      tumble(p, tune::TUMBLE_TIME, rotY(v3(0, 5, -10), tr.yaw));
    beat(14);
  }
  // fuses of volatile items in the hopper
  for (size_t i = 0; i < T.hv.size();) {
    Hv& h = T.hv[i];
    h.fuse -= dt;
    if (rng.chance(dt * 4.f)) fx(FxKind::Spark, hopperMouth(), 1, v3(0, 2, 0));
    if (h.fuse < 4.f && rng.chance(dt * 3.f)) sfx(Sfx::Tick, T.pos, 1.f + (4.f - h.fuse) * 0.2f, 0.5f);
    if (h.fuse <= 0) {
      ItemId id = h.id;
      T.hv.erase(T.hv.begin() + i);
      V3 at = hopperPos() + v3(0, 1.5f, 0);
      if (id == ItemId::Propane) { explodeAt(at, 7.f, 12.f, 22.f, 2); T.fire = std::min(1.f, T.fire + 0.5f); }
      else if (id == ItemId::Fireworks) { applyReaction(Reaction::Fireworks, at, -1); explodeAt(at, 3.f, 4.f, 5.f, 1); }
      else if (id == ItemId::Battery) { applyReaction(Reaction::Zap, at, -1); hurtTruck(6.f, "battery", at); }
      else { explodeAt(at, 5.f, 9.f, 14.f, 1); }
      continue;
    }
    i++;
  }
  for (int k = 0; k < (int)TFx::COUNT; k++) T.fx[k] = std::max(0.f, T.fx[k] - dt);
  T.eyeSpin = std::max(0.f, T.eyeSpin - dt);
  T.hornT = std::max(0.f, T.hornT - dt);
  T.whackFlash = std::max(0.f, T.whackFlash - dt * 3);
  // reaction timers with ongoing behaviour
  if (T.fx[(int)TFx::Tuba] > 0) {
    T.tootT -= dt;
    if (T.tootT <= 0) { T.tootT = 0.55f; sfx(Sfx::HornTuba, T.pos, 0.8f + rng.f() * 0.5f, 0.8f); fx(FxKind::Note, T.pos + v3(0, 3.5f, 0), 2); T.bounce = 0.6f; st.tubaToots++; }
  }
  if (T.fx[(int)TFx::Static] > 0) {
    T.staticT -= dt;
    if (T.staticT <= 0) { T.staticT = 0.7f; sfx(rng.chance(0.5f) ? Sfx::Zap : Sfx::Squeak, T.pos, 0.8f + rng.f(), 0.5f); fx(FxKind::Spark, T.pos + v3(0, 3.6f, 0), 4); }
  }
  if (T.fx[(int)TFx::Party] > 0 && rng.chance(dt * 6)) fx(FxKind::Confetti, T.pos + v3(0, 3, 0), 3);
  if (T.fx[(int)TFx::Bubbles] > 0 && rng.chance(dt * 10)) fx(FxKind::Bubble, T.pos + v3(rng.range(-1.5f, 1.5f), 2, rng.range(-3.f, 3.f)), 1);
  if (T.fx[(int)TFx::Hose] > 0) {
    for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].fire > 0 && distXZ(items[i].pos, T.pos) < 8.f) { items[i].fire -= dt * 0.6f; if (items[i].fire <= 0) { items[i].fire = 0; st.extinguished++; } }
    T.fire = std::max(0.f, T.fire - dt * 0.5f);
    if (rng.chance(dt * 12)) fx(FxKind::Water, T.pos + v3(rng.range(-1.2f, 1.2f), 2.5f, rng.range(-3.f, 3.f)), 3, v3(rng.range(-3.f, 3.f), 4, rng.range(-3.f, 3.f)), Color{140, 200, 255, 255});
  }
  if (T.fx[(int)TFx::Foam] > 0) T.fire = 0;
  if (T.fx[(int)TFx::Squeak] > 0 && std::fabs(T.speed) > 1.f && rng.chance(dt * std::fabs(T.speed) * 0.35f)) sfx(Sfx::Squeak, T.pos, 0.9f + rng.f() * 0.6f, 0.45f);
  if (T.perk == (int)Perk::HoseCannon && T.fire > 0.05f) {
    T.fire = std::max(0.f, T.fire - 0.25f * dt);
    if (rng.chance(dt * 15)) fx(FxKind::Water, T.pos + v3(0, 3, 0), 2, v3(rng.range(-3.f, 3.f), 5, rng.range(-3.f, 3.f)), Color{140, 200, 255, 255});
    for (Player& p : pl) if (p.joined && p.seat == Seat::None && distXZ(p.pos, T.pos) < 3.2f && rng.chance(dt * 0.5f)) { tumble(p, tune::TUMBLE_TIME * 0.5f, rotY(v3(p.pos.x - T.pos.x, 4, p.pos.z - T.pos.z) * 0.8f, 0)); pop("OOPS! SPLASH!", p.pos + v3(0, 2.4f, 0), Color{150, 210, 255, 255}); }
  }
  if (T.fx[(int)TFx::Boost] > 0) { if (rng.chance(dt * 25)) fx(FxKind::Fire, hopperPos() + v3(0, 0.8f, 0), 2, rotY(v3(0, 0.5f, -7), tr.yaw), Color{255, 190, 60, 255}); }
}

// ---------------------------------------------------------------- finish / invariants
void Game::finish(Outcome o) {
  if (outcome != Outcome::Running) return;
  outcome = o;
  endT = 0;
  // medal
  float frac = quota > 0 ? (float)score / quota : 1.f;
  medal = 0;
  if (o == Outcome::Win) {
    medal = 1;
    if (frac > 0.75f) medal = 2;
    if (frac > 1.0f) medal = 3;
    if (goals.bronze && medal > 1) medal = 1;   // the gate only let us in grudgingly
  }
}

void Game::checkInvariants(float dt) {
  auto bad = [&](V3 v) { return !finite3(v) || std::fabs(v.x) > 5000 || std::fabs(v.z) > 5000 || v.y < -60 || v.y > 400; };
  if (bad(tr.pos) || !std::isfinite(tr.speed) || !std::isfinite(tr.stab) || !std::isfinite(tr.yaw)) nanFound = true;
  for (const Player& p : pl) {
    if (!p.joined) continue;
    if (!finite3(p.pos) || !finite3(p.vel)) nanFound = true;
    if (bad(p.pos)) outOfWorld = true;
  }
  for (const Item& it : items) if (it.alive && (!finite3(it.pos) || !finite3(it.vel))) nanFound = true;
  // truck stuck: autopilot should be moving, or parked with the countdown running
  if (outcome == Outcome::Running && !tr.panic) {
    bool shouldMove = autoMode() && tr.ap == Ap::Drive;
    if (shouldMove && std::fabs(tr.speed) < 0.2f && tr.waitHold <= 0) tr.stuckT += dt; else tr.stuckT = std::max(0.f, tr.stuckT - dt * 2);
    maxStuck = std::max(maxStuck, tr.stuckT);
  }
}

void Game::step(float dt) {
  if (phone.st == PhSt::Call) return;   // somebody is on the phone: the world holds its breath
  if (mini.on()) { miniStep(*this, dt); for (Player& p : pl) p.prev = p.in; return; }   // so does a mini game
  if (events.size() > 4000) events.clear();
  if (!started) { started = true; gary(Line::Greet, 0.1f); }
  t += dt;
  introT += dt;
  shake = std::max(0.f, shake - dt * 2.2f);
  garyCd = std::max(0.f, garyCd - dt);
  if (comboT > 0) { comboT -= dt; if (comboT <= 0) combo = 0; }
  if (outcome != Outcome::Running) {
    endT += dt;
    // let things keep wobbling for the victory/explosion cutscene
    updateItems(dt); updateUproot(dt); updateBubbles(dt);
    for (Player& p : pl) if (p.joined) { updatePlayer(p, dt); p.prev = p.in; }
    tr.explodeT += tr.exploded ? dt : 0;
    updateHopper(dt);
    return;
  }
  runAI(dt);
  zgUpdate(*this, dt);
  updatePlayers(dt);
  updateTruck(dt);
  updateItems(dt);
  updateUproot(dt);
  const bool floating = zg.on;      // zero gravity: the street holds still and watches, only the floating goes on
  if (!floating) { secretsUpdate(*this, dt); wondersUpdate(*this, dt); }
  updateHopper(dt);
  updateFire(dt);
  if (!floating) { updateChaos(dt); updateSetPieces(dt); updateActors(dt); }
  placeUpdate(dt);
  if (!floating) { updateResidents(dt); updateRage(dt); updateCatchup(dt); updateStability(dt); }
  stabMin = std::min(stabMin, tr.stab);
  updateClear(dt);
  updateComedy(dt);
  if (!floating) goalsUpdate(dt);
  updateBubbles(dt);
  if (phone.on || phone.any) phoneUpdate(dt);
  gadgetsUpdate(*this, dt);
  miniDirector(*this, dt);
  for (Player& p : pl) p.prev = p.in;
  stabHistT += dt;
  if (stabHistT >= 10.f) { stabHistT = 0; if (stabHistN < 64) stabHist[stabHistN++] = tr.stab; }
  checkInvariants(dt);
}

}  // namespace cc
