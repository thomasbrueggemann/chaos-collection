// ZERO GRAVITY: see zerog.hpp.
#include "sim/game.hpp"
#include "sim/places/beach.hpp"
#include <algorithm>
#include <cmath>

namespace cc {
namespace {
const Color kPurple{205, 130, 255, 255}, kGreen{130, 255, 160, 255}, kWhite{255, 255, 255, 255};
float hash01(int i, int k) { const float v = std::sin(i * 12.9898f + k * 78.233f) * 43758.5453f; return v - std::floor(v); }

// a free bit of pavement by the parked truck
bool placeButton(Game& g, V3& out) {
  const int side0 = g.zg.rng.sign();
  for (float ahead : {6.f, -4.f, 10.f, 1.f, -9.f})
    for (int side : {side0, -side0}) {
      const V3 p = g.world.route.posAt(g.tr.s + ahead, side * 7.4f);
      if (!g.world.clearAt(p, 0.9f)) continue;
      if (g.world.seaSide && beachSink(g, p) > 0.05f) continue;
      out = p; out.y = 0; return true;
    }
  return false;
}
}  // namespace

void zgStart(Game& g, int by) {
  ZeroG& Z = g.zg;
  Z.on = true; Z.shown = false; Z.done = true; Z.t = 0; Z.popT = 6.f; Z.by = by; Z.beats = 0;
  for (Player& p : g.pl) {
    if (!p.joined) continue;
    if (p.seat != Seat::None) g.exitTruck(p, false);
    g.uprootDrop(p);
    p.burn = 0; p.charging = false;
    if (p.st != PState::Slurp) p.st = PState::Walk;
    p.pos.y = std::max(p.pos.y, 0.1f); p.vel.y = Z.rng.range(3.f, 4.5f);
  }
  for (Resident& r : g.res) if (r.st == ResState::Tug || r.st == ResState::Climb || r.st == ResState::Ride || r.st == ResState::Attack) { r.st = ResState::Idle; r.cd = 5.f; }
  Z.home.assign(g.items.size(), V3{});
  for (size_t i = 0; i < g.items.size(); i++) {
    Item& it = g.items[i];
    Z.home[i] = it.pos;
    if (!it.alive || it.st == IState::Held || it.st == IState::Stolen || it.pinned >= 0) continue;
    it.st = IState::Fly; it.vel = it.vel + v3(Z.rng.range(-1.5f, 1.5f), Z.rng.range(2.f, 5.f), Z.rng.range(-1.5f, 1.5f));
    it.spinP = Z.rng.range(-3.f, 3.f); it.spinR = Z.rng.range(-2.f, 2.f); it.spinY = Z.rng.range(-2.f, 2.f);
    it.thrownBy = -1; it.thrownT = 0; it.airT = 0; it.forceFeed = false;
  }
  // the way back: over the street, a swim away
  const float ahead = Z.rng.sign() * Z.rng.range(13.f, 19.f);
  Z.back = g.world.route.posAt(clampf(g.tr.s + ahead, 2.f, g.world.route.length - 2.f), Z.rng.range(-3.5f, 3.5f));
  Z.back.y = 5.2f;
  g.sfx(Sfx::SlideUp, g.tr.pos, 0.6f, 1.f); g.sfx(Sfx::Boing, g.tr.pos, 0.6f, 1.f);
  g.say(100, "WHO PRESSED THAT?!", 4.5f, true);
  g.doShake(0.5f);
}

void zgStop(Game& g, bool byItself) {
  ZeroG& Z = g.zg;
  if (!Z.on) return;
  Z.on = false;
  for (Item& it : g.items) if (it.alive && it.st == IState::Fly) { it.thrownBy = -1; it.airT = 0; }
  g.say(100, byItself ? "FINE. I WILL DO IT MYSELF." : "THANK GOODNESS. DOWN IS BACK.", 4.f, true);
  g.pop("GRAVITY IS BACK!", g.tr.pos + v3(0, 5.f, 0), kGreen, 1.8f);
  g.sfx(Sfx::Crash, g.tr.pos, 0.6f, 1.f); g.sfx(Sfx::Drop, g.tr.pos, 0.5f, 1.f);
  g.doShake(0.8f);
  for (const Player& p : g.pl) if (p.joined) g.fx(FxKind::Dust, V3{p.pos.x, 0.1f, p.pos.z}, 14);
  if (!byItself) { g.score += 25; g.pop("ASTRONAUT BONUS +25", Z.back + v3(0, 1.2f, 0), kGreen, 1.3f); g.sfx(Sfx::Cheer, g.tr.pos, 1.2f, 0.8f); }
}

void zgUpdate(Game& g, float dt) {
  ZeroG& Z = g.zg;
  Z.lift = approach(Z.lift, Z.on ? 1.f : 0.f, dt * (Z.on ? 0.6f : 2.5f));
  Z.popT -= dt;
  if (Z.on) {
    Z.t += dt;
    g.sinceFeed = 0;                                   // no hunger while floating
    g.tr.mouth = std::max(g.tr.mouth, 0.35f);          // the hopper hangs open, hoping
    for (Player& p : g.pl) {                           // nobody falls over up here
      if (!p.joined) continue;
      if (p.st == PState::Fly || p.st == PState::Tumble || p.st == PState::Dive || p.st == PState::Swim || p.st == PState::Nap || p.st == PState::Burn || p.st == PState::Catapult) { p.st = PState::Walk; p.stT = 0; p.burn = 0; }
    }
    const int beat = (int)(Z.t / 11.f);
    if (beat > Z.beats) {      // something funny every ten seconds or so: a great whoosh, and GARY has an opinion
      Z.beats = beat;
      for (Item& it : g.items) {
        if (!it.alive || it.st != IState::Fly || it.thrownBy >= 0 || it.pinned >= 0) continue;
        it.vel = it.vel + v3(Z.rng.range(-5.f, 5.f), Z.rng.range(-1.f, 4.f), Z.rng.range(-5.f, 5.f));
        it.spinP = Z.rng.range(-6.f, 6.f); it.spinY = Z.rng.range(-5.f, 5.f);
      }
      for (Player& p : g.pl) if (p.joined) p.vel = p.vel + v3(Z.rng.range(-3.f, 3.f), Z.rng.range(0.f, 2.5f), Z.rng.range(-3.f, 3.f));
      static const char* const QUIP[] = {"MY COFFEE IS FLOATING!", "IS THAT MY HUBCAP?", "I FEEL SO LIGHT.", "WHICH WAY IS UP?"};
      g.say(100, QUIP[(beat - 1) % 4], 3.5f, true);
      g.pop("WHOOOSH!", g.tr.pos + v3(0, 6.f, 0), kWhite, 1.4f); g.sfx(Sfx::Whoosh, g.tr.pos, 0.6f, 1.f); g.doShake(0.25f);
    }
    if (Z.popT <= 0) { g.pop("TOUCH ME!", Z.back + v3(0, 1.4f, 0), kGreen, 1.1f); Z.popT = 2.2f; }
    if (Z.rng.chance(dt * 6.f)) g.fx(FxKind::Star, g.tr.pos + v3(Z.rng.range(-14.f, 14.f), Z.rng.range(1.f, 8.f), Z.rng.range(-14.f, 14.f)), 1, v3(0, 0.3f, 0), kWhite, 0.7f);
    if (Z.t > zg_rules::LOCK)
      for (const Player& p : g.pl) {
        if (!p.joined || p.ctl == Ctl::Away || p.ctl == Ctl::Idle) continue;
        if (distXZ(p.pos, Z.back) < 2.1f && std::fabs(p.pos.y + 1.f - Z.back.y) < 2.1f) { zgStop(g, false); return; }
      }
    if (Z.t > zg_rules::LONGEST) zgStop(g, true);
    return;
  }
  if (!g.cfg.zeroG || Z.done || g.cfg.practice || g.outcome != Outcome::Running) return;
  if (!Z.shown) {
    const bool calm = g.t > zg_rules::FIRST && g.tr.ap == Ap::Park && g.tr.countdown > 9.f && g.tr.nextStop != Z.stop && Z.tries < zg_rules::TRIES
                      && g.phone.st == PhSt::Idle && !g.setPieceActive() && !g.mini.on() && !g.phoneDramatic();
    if (!calm || !placeButton(g, Z.button)) return;
    Z.shown = true; Z.stop = g.tr.nextStop; Z.tries++; Z.popT = 0;
    g.say(100, "A BUTTON! DO NOT PRESS IT.", 4.5f, true);
    g.sfx(Sfx::Ding, Z.button, 0.6f, 1.f); g.fx(FxKind::Glitter, Z.button + v3(0, 0.6f, 0), 20, v3(0, 2.f, 0), kPurple);
    return;
  }
  if (distXZ(g.tr.pos, Z.button) > 34.f) { Z.shown = false; return; }      // the truck has moved on
  if (Z.popT <= 0) { g.pop("DO NOT PRESS!", Z.button + v3(0, 2.1f, 0), kPurple, 1.1f); g.fx(FxKind::Glitter, Z.button + v3(0, 0.8f, 0), 4, v3(0, 1.5f, 0), kPurple); Z.popT = 2.f; }
  for (Player& p : g.pl) {
    if (!p.joined || p.seat != Seat::None || p.st != PState::Walk || (p.ctl != Ctl::Human && p.ctl != Ctl::Bot)) continue;
    if (distXZ(p.pos, Z.button) < 1.9f && g.pressed(p, Btn::A)) { zgStart(g, p.idx); return; }
  }
}

void zgSwim(Game& g, Player& p, float sx, float sy, bool up, bool kick, float dt) {
  const CharDef& cd = charDef(p.ch);
  V3 dir = fwdFromYaw(p.camYaw) * sy + rightOf(p.camYaw) * sx;
  const float mag = std::min(1.f, std::sqrt(sx * sx + sy * sy));
  if (lenXZ(dir) > 0.01f) dir = normXZ(dir);
  float speed = tune::WALK_SPEED * cd.speed * 1.15f * mag;
  // the test bots and the robot buddy have no eyes for this: they paddle about, then make for the green button
  if (p.ctl == Ctl::Bot || p.ctl == Ctl::Buddy) {
    const float patience = p.ctl == Ctl::Bot ? 14.f : 45.f;
    if (g.zg.t > patience) { const V3 to = g.zg.back - p.pos; dir = lenXZ(to) > 0.3f ? normXZ(to) : v3(); speed = tune::WALK_SPEED * cd.speed * std::min(1.f, lenXZ(to) * 0.6f); up = p.pos.y < g.zg.back.y - 1.2f; }
    else up = std::sin(g.zg.t * 0.9f + p.idx * 2.f) > 0.2f;
    kick = false;
  }
  V3 dv = dir * speed - flat(p.vel);
  const float l = lenXZ(dv), most = 9.f * dt;                 // floaty: slow to get going and slow to stop
  if (l > most) dv = dv * (most / l);
  p.vel = p.vel + dv;
  const float rise = up ? 4.2f : clampf((0.9f - p.pos.y) * 0.7f, -1.1f, 1.4f);      // hold to swim up; let go and drift down
  p.vel.y = approach(p.vel.y, rise, 9.f * dt);
  if (kick) {      // one big stroke
    p.vel = p.vel + (lenXZ(dir) > 0.01f ? dir : fwdFromYaw(p.yaw)) * 3.f + v3(0, 2.f, 0);
    p.squash = -0.4f; g.sfx(Sfx::Whoosh, p.pos, 1.5f, 0.5f); g.fx(FxKind::Bubble, p.pos + v3(0, 0.6f, 0), 6);
  }
  p.pos = p.pos + p.vel * dt;
  if (p.pos.y <= 0) { p.pos.y = 0; p.vel.y = std::max(0.f, p.vel.y); }
  if (p.pos.y > zg_rules::CEILING) { p.pos.y = zg_rules::CEILING; p.vel.y = std::min(0.f, p.vel.y); }
  const float sp = lenXZ(p.vel);
  p.speedVis = lerpf(p.speedVis, sp, dampT(10, dt));
  p.walkPh += (0.6f + sp + std::fabs(p.vel.y)) * dt * 1.4f;
  if (sp > 0.6f) p.yaw = lerpAngle(p.yaw, yawFromDir(p.vel.x, p.vel.z), dampT(8.f, dt));
  p.visYaw = lerpAngle(p.visYaw, p.yaw, dampT(10, dt));
}

void zgItem(Game& g, Item& it, int idx, float dt) {
  ZeroG& Z = g.zg;
  while ((int)Z.home.size() <= idx) Z.home.push_back(it.pos);
  if (it.st == IState::Rest) it.st = IState::Fly;
  if (it.forceFeed) return;                                            // on its way into the truck
  if (it.thrownBy >= 0 && lenXZ(it.vel) > 3.f) return;                 // thrown: it sails straight until it slows down
  it.thrownBy = -1;
  const float a = Z.t * (0.35f + 0.4f * hash01(idx, 1)) + hash01(idx, 2) * TAU_F;
  const V3 h = Z.home[idx];
  const V3 want{h.x + std::sin(a) * 1.8f, 1.f + 4.2f * hash01(idx, 3) + std::sin(a * 1.7f) * 0.6f, h.z + std::cos(a * 0.8f) * 1.8f};
  it.vel = it.vel + (want - it.pos) * (0.9f * dt);
  it.vel = it.vel * std::exp(-0.8f * dt);
  if (std::fabs(it.spinP) < 0.5f) it.spinP = hash01(idx, 4) * 4.f - 2.f;      // keep tumbling
}

}  // namespace cc
