#include "sim/game.hpp"

namespace cc {

static V3 camFwd(float yaw) { return fwdFromYaw(yaw); }

void Game::dropHeld(Player& p, bool soft) {
  if (p.held < 0) return;
  Item& it = items[p.held];
  if (it.alive) {
    V3 f = fwdFromYaw(p.yaw);
    it.st = soft ? IState::Fly : IState::Fly;
    it.pos = p.pos + f * 0.9f + v3(0, 0.7f, 0);
    it.vel = f * (soft ? 1.2f : 0.6f) + v3(0, 2.f, 0);
    it.h1 = it.h2 = -1; it.thrownBy = -1; it.thrownT = 0;
    // partner loses it too
    for (Player& q : pl) if (q.held == p.held && q.idx != p.idx) q.held = -1;
  }
  p.held = -1;
  p.charging = false;
}

void Game::noteFall(const Player& p, const char* kind, const Src& w) {
  std::string f = w.file_name(); size_t s = f.rfind('/'); if (s != std::string::npos) f = f.substr(s + 1);
  std::string k = kind; if (p.st == PState::Fly && k == "tumble") k = "landing"; if (fallForce && k == "launch") k = "launch-forced";
  fallLog[p.ctl == Ctl::Buddy ? 1 : 0][k + " " + f + ":" + std::to_string(w.line())]++;
}
void Game::wobble(Player& p, V3 impulse) {
  p.squash = -0.35f;
  V3 f = flat(impulse); float l = lenXZ(f); if (l > 3.f) f = f * (3.f / l);
  if (p.st == PState::Walk || p.st == PState::Dive || p.st == PState::Swim) p.vel = p.vel + f * 0.5f;
  if (p.wobbleCd <= 0) { p.wobbleCd = 2.5f; sfx(Sfx::Boing, p.pos, 1.3f + p.idx * 0.2f, 0.5f); fx(FxKind::Star, p.pos + v3(0, 2.1f, 0), 2, v3(0, 1, 0)); }
}
void Game::launchPlayer(Player& p, V3 vel, float stun, bool slapstick, Src w) {
  if (p.seat != Seat::None) return;
  if (p.st == PState::Swim) { wobble(p, vel); return; }
  if (zg.on) { p.vel = p.vel + vel * 0.4f; return; }      // nobody falls over with no down to fall to
  if (!canFall(p)) { noteFall(p, "launch-blocked", w); wobble(p, vel); return; }
  noteFall(p, "launch", w);
  if (steadyFeet(p) && !tr.exploded) { p.fallTok = 0.f; p.fallGap = 12.f; }
  if (p.held >= 0 && !steadyFeet(p)) { dropsByFall[p.ctl == Ctl::Buddy ? 1 : 0]++; dropHeld(p, true); }
  p.st = PState::Fly; p.stT = 0; p.vel = vel; p.pos.y = std::max(p.pos.y, 0.15f);
  p.squash = -0.5f; p.charging = false;
  if (p.st == PState::Slurp) return;
  sfx(Sfx::SlideUp, p.pos, 0.8f + p.idx * 0.3f, 0.7f);
}

void Game::tumble(Player& p, float time, V3 impulse, const char* sound, Src w) {
  if (p.seat != Seat::None || p.st == PState::Slurp) return;
  if (p.st == PState::Swim) { wobble(p, impulse); return; }   // nobody falls over in the water
  if (zg.on) { p.vel = p.vel + impulse * 0.5f; return; }
  if (!canFall(p)) { noteFall(p, "tumble-blocked", w); wobble(p, impulse); return; }
  noteFall(p, "tumble", w);
  if (steadyFeet(p) && !tr.exploded && !fallForce && p.st != PState::Fly) { p.fallTok = 0.f; p.fallGap = 12.f; }
  if (p.held >= 0 && !steadyFeet(p)) { dropsByFall[p.ctl == Ctl::Buddy ? 1 : 0]++; dropHeld(p, true); }
  p.st = PState::Tumble;
  if (steadyFeet(p)) time = std::min(time, 1.4f);
  p.stT = p.kid ? std::min(time, tune::TUMBLE_TIME_KID) : time;
  p.vel = p.vel + impulse;
  if (impulse.y > 0.5f) { p.pos.y = std::max(p.pos.y, 0.05f); }
  p.charging = false;
  p.squash = 0.6f;
  p.tumbles++; st.tumbles++;
  static const char* words[] = {"WHOOPS!", "OOPSY!", "BOING!", "WHUMP!", "DOH!", "FLOP!", "SPLAT!", "TUMBLE!"};
  if (!sound) {
    sfx(rng.chance(0.5f) ? Sfx::Boing : Sfx::Bonk, p.pos, 0.8f + rng.f() * 0.5f, 0.9f);
    sfx((Sfx)((int)Sfx::Voice1 + charDef(p.ch).voice), p.pos, charDef(p.ch).pitch * 1.3f, 0.8f);
  } else sfx(Sfx::Squelch, p.pos, 1.f, 0.8f);
  pop(words[rng.i(8)], p.pos + v3(0, 2.4f, 0), Color{255, 230, 60, 255}, 1.f);
  fx(FxKind::Star, p.pos + v3(0, 2.1f, 0), 5, v3(0, 1, 0));
  fx(FxKind::Dust, p.pos, 8);
  beat(15);
}

void Game::enterTruck(Player& p, Seat s) {
  if (zg.on) return;
  if (s == Seat::Driver) {
    if (tr.driver >= 0 && tr.driver != p.idx) {
      Player& old = pl[tr.driver];
      // seat swap with a comic shove
      tr.driver = -1;
      if (tr.shotgun < 0) { tr.shotgun = old.idx; old.seat = Seat::Shotgun; pop("SHOVE!", tr.pos + v3(0, 3.5f, 0), Color{255, 200, 80, 255}); }
      else exitTruck(old, false);
    }
    tr.driver = p.idx;
  } else if (s == Seat::Shotgun) tr.shotgun = p.idx;
  else tr.step = p.idx;
  if (tr.step == p.idx && s != Seat::Step) tr.step = -1;
  p.seat = s; p.st = PState::Cab; p.stT = 0; p.vel = v3();
  if (p.held >= 0) dropHeld(p, true);
  sfx(Sfx::Pop, tr.pos, 1.2f, 0.8f);
  p.squash = -0.3f;
  p.catchupT = 0;
}
void Game::exitTruck(Player& p, bool thrown) {
  if (p.seat == Seat::None) return;
  if (tr.driver == p.idx) tr.driver = -1;
  if (tr.shotgun == p.idx) tr.shotgun = -1;
  if (tr.step == p.idx) tr.step = -1;
  bool wasStep = p.seat == Seat::Step;
  p.seat = Seat::None;
  p.st = PState::Walk;
  V3 door = wasStep ? hopperPos() + fwdFromYaw(tr.yaw) * -1.8f : cabDoorPos(p.idx);
  p.pos = door; p.pos.y = 0;
  p.vel = tr.vel * 0.8f;
  p.camYaw = tr.yaw;
  if (thrown || std::fabs(tr.speed) > 6.f) {
    tumble(p, tune::TUMBLE_TIME * 0.7f, tr.vel * 0.5f + v3(0, 3, 0));
    pop(thrown ? "FLUNG OFF!" : "BAIL OUT!", p.pos + v3(0, 2.8f, 0), Color{255, 180, 80, 255}, 1.2f);
  }
  p.squash = 0.3f;
}

void Game::befriendGoose(Actor& a) {
  if (a.state == 1 || a.state == 3 || a.state == 9 || a.hp <= 0) return;
  a.state = 1; a.t = 0; a.life = std::max(a.life, 14.f);
  sfx(Sfx::GooseHonk, a.pos, 1.3f, 0.9f); pop("NEW FRIEND!", a.pos + v3(0, 2.8f, 0), Color{255, 160, 255, 255}, 1.3f); fx(FxKind::Note, a.pos + v3(0, 1.6f, 0), 6);
}

void Game::honkTruck(int by) {
  Truck& T = tr;
  if (T.hornCd > 0) return;
  T.hornCd = 0.35f;
  T.hornT = 0.5f; T.bulge = 1.f; T.squash = std::min(1.f, T.squash + 0.2f);
  static const Sfx horns[HORN_COUNT] = {Sfx::HornClassic, Sfx::HornGoose, Sfx::HornClown, Sfx::HornTuba, Sfx::HornMoo, Sfx::HornTrombone, Sfx::HornBoing};
  sfx(horns[T.style.horn % HORN_COUNT], T.pos, 0.9f + rng.f() * 0.3f, 1.f);
  st.honks++;
  if (by >= 0) pl[by].honks++;
  placeHonk(by);
  for (size_t i = 0; i < res.size(); i++) {
    Resident& r = res[i];
    if (distXZ(r.pos, T.pos) < 22.f && r.st != ResState::Sleep && r.st != ResState::Attack && !rageBusy(r.st)) { r.st = ResState::Startled; r.t = 1.6f; }
    if (r.kind == ResKind::PoolSleeper && distXZ(r.pos, T.pos) < 20.f) { if (r.st == ResState::Sleep && r.rage < 1.f) { r.st = ResState::Startled; r.t = 1.6f; sfx(Sfx::Yip, r.pos, 0.6f); } }
  }
  spHonked(T.pos);
  clearHonk(by);
  for (Actor& a : actors) if (a.alive && a.k == ActorKind::Goose && distXZ(a.pos, T.pos) < 15.f) befriendGoose(a);
  if (rng.chance(0.4f)) gary(Line::Honk, 3.f);
  beat(0);
}

void Game::whackEngine(Player& p) {
  Truck& T = tr;
  if (p.whackCd > 0) return;
  if (sp.k == SpKind::Burp && sp.phase == 0 && sp.t > 0.4f) sp.aux = 2.f;   // a whack on the engine talks the truck out of a big burp
  p.whackCd = 0.45f;
  p.swing = 1.f;
  float mult = charDef(p.ch).wrench;
  sfx(Sfx::Clang, hoodPos(), 0.9f + rng.f() * 0.3f, 1.f);
  fx(FxKind::Spark, hoodPos() + v3(0, 2, 0), 8, v3(0, 3, 0), Color{255, 230, 120, 255});
  T.whackFlash = 1.f; T.bounce = 0.4f;
  if (T.panic) {
    T.whacks += (mult > 1.5f ? 2 : 1);
    pop(std::to_string(std::min(3, T.whacks)) + "/3 BONK!", hoodPos() + v3(0, 3, 0), Color{255, 230, 60, 255}, 1.3f);
  } else {
    if (T.stab < 96.f) { T.stab = std::min(tune::STAB_MAX, T.stab + tune::ENGINE_WHACK_HEAL * mult); pop("CLANG! +", hoodPos() + v3(0, 3, 0), Color{140, 255, 160, 255}); }
    else pop("clang", hoodPos() + v3(0, 3, 0), Color{220, 220, 220, 255}, 0.8f);
    T.heat = std::max(0.f, T.heat - 0.1f);
  }
  if (T.radioWhack <= 0 && T.fx[(int)TFx::Polka] > 0) { T.fx[(int)TFx::Polka] = 0; polkaT = 0; pop("RADIO FIXED!", hoodPos() + v3(0, 3.6f, 0), Color{140, 255, 160, 255}); }
  if (T.fx[(int)TFx::Brakes] > 0) { T.fx[(int)TFx::Brakes] = 0; pop("BRAKES BACK!", hoodPos() + v3(0, 3.6f, 0), Color{140, 255, 160, 255}); }
  if (rng.chance(0.15f)) { sfx(Sfx::Yip, T.pos, 1.5f, 0.5f); T.eyeSpin = 1.f; }
}

int Game::resolveGrabTarget(Player& p, float reach) {
  V3 f = fwdFromYaw(p.yaw);
  int best = -1; float bs = 1e9f;
  for (int i = 0; i < (int)items.size(); i++) {
    const Item& it = items[i];
    if (!it.alive) continue;
    if (it.st == IState::Stolen) continue;
    const ItemDef& d = itemDef(it.id);
    if (it.st == IState::Held) {
      // heavy and held by someone else alone -> join
      if (!goalsHeavy(it) || it.h2 >= 0 || it.h1 == p.idx) continue;
    }
    if (std::fabs(it.pos.y - p.pos.y) > 2.8f) continue;
    V3 dl = it.pos - p.pos; dl.y = 0;
    float dist = lenXZ(dl) - d.r * 0.7f;
    if (dist > reach) continue;
    float facing = dist < 0.01f ? 1.f : (dl.x * f.x + dl.z * f.z) / std::max(0.01f, lenXZ(dl));
    float score2 = dist - facing * 1.2f + (d.flags & F_BIN ? -0.3f : 0.f);
    if (p.kid) score2 -= (d.flags & F_BIN ? 0.5f : 0.f);
    if (score2 < bs) { bs = score2; best = i; }
  }
  return best;
}

Player* Game::partnerHolding(const Player& p, int item) {
  for (Player& q : pl) if (q.joined && q.idx != p.idx && q.held == item) return &q;
  return nullptr;
}

static void throwItem(Game& g, Player& p, float charge) {
  Item& it = g.items[p.held];
  const CharDef& cd = charDef(p.ch);
  V3 f = fwdFromYaw(p.yaw);
  V3 from = p.pos + f * 0.7f + v3(0, 1.4f, 0);
  it.pos = from;
  float speed = lerpf(tune::THROW_MIN, tune::THROW_MAX, sat(charge)) * cd.throwMul;
  const ItemDef& d = itemDef(it.id);
  if (g.goalsHeavy(it)) speed *= 0.5f;
  V3 mouth = g.hopperMouth();
  V3 toM = mouth - from;
  float dist = lenXZ(toM);
  float cone = p.kid ? 1.0f : 0.62f;  // radians
  float dirAng = std::fabs(angDiff(p.yaw, yawFromDir(toM.x, toM.z)));
  bool assist = dist < (p.kid ? 17.f : 14.f) && dirAng < cone && !(d.flags & F_TOOL);
  if (assist) {
    float T = clampf(dist / 11.f, 0.55f, 1.25f);
    it.vel = V3{toM.x / T, (toM.y + 0.5f * g.gravity() * T * T) / T, toM.z / T};
    it.forceFeed = true; it.feedTarget = mouth;
  } else {
    float el = 0.55f;
    it.vel = V3{f.x * speed * std::cos(el), speed * std::sin(el), f.z * speed * std::cos(el)};
  }
  it.st = IState::Fly; it.thrownBy = p.idx; it.thrownT = 0.5f; it.airT = 0;
  it.spinP = g.rng.range(-8, 8); it.spinY = g.rng.range(-4, 4);
  it.h1 = it.h2 = -1;
  for (Player& q : g.pl) if (q.held == p.held) q.held = -1;
  p.held = -1; p.charging = false; p.charge = 0; p.throwsN++; p.swing = 1.f;
  p.squash = -0.35f;
  g.sfx(Sfx::Whoosh, p.pos, 0.9f + g.rng.f() * 0.3f, 0.8f);
}

void Game::updatePlayers(float dt) {
  for (Player& p : pl) if (p.joined) updatePlayer(p, dt);
  // soft player-player separation
  if (pl[0].joined && pl[1].joined && pl[0].st != PState::Cab && pl[1].st != PState::Cab) {
    V3 d = pl[1].pos - pl[0].pos; d.y = 0;
    float l = lenXZ(d);
    if (l < 0.9f && l > 0.001f) {
      V3 n = d * (1.f / l);
      float push = (0.9f - l) * 0.5f;
      pl[0].pos = pl[0].pos - n * push; pl[1].pos = pl[1].pos + n * push;
    }
  }
}

void Game::updatePlayer(Player& p, float dt) {
  const CharDef& cd = charDef(p.ch);
  p.diveCd = std::max(0.f, p.diveCd - dt); p.bonkCd = std::max(0.f, p.bonkCd - dt);
  p.whackCd = std::max(0.f, p.whackCd - dt); p.tauntCd = std::max(0.f, p.tauntCd - dt);
  p.hornCd = std::max(0.f, p.hornCd - dt); p.armCd = std::max(0.f, p.armCd - dt); p.grabCd = std::max(0.f, p.grabCd - dt);
  p.fartCd = std::max(0.f, p.fartCd - dt);
  p.tauntT = std::max(0.f, p.tauntT - dt); p.swing = std::max(0.f, p.swing - dt * 3.f);
  p.soak = std::max(0.f, p.soak - dt); p.sparkle = std::max(0.f, p.sparkle - dt); p.peel = std::max(0.f, p.peel - dt);
  p.squash *= std::exp(-7.f * dt);
  p.flinch = std::max(0.f, p.flinch - dt * 2.f);
  p.dizzy = std::max(0.f, p.dizzy - dt);
  p.fallGap = std::max(0.f, p.fallGap - dt); p.wobbleCd = std::max(0.f, p.wobbleCd - dt);
  if (p.st != PState::Tumble && p.st != PState::Fly) p.fallTok = std::min(1.f, p.fallTok + dt / 45.f);
  bool hasIn = p.ctl != Ctl::Away;
  PadFrame in = hasIn ? p.in : PadFrame{};

  // ---- camera ----
  // like the N64 games: C-right swings the camera round to the right (the view turns left), C-left to the left
  float camRot = (in.cl ? 1.f : 0.f) - (in.cr ? 1.f : 0.f);
  if (p.ctl == Ctl::Human && p.st != PState::Cab) {
    // C-right tap cycles the buddy order in solo mode, so camera only turns after a short hold
    if (in.cl || in.cr) p.camHold += dt; else p.camHold = 0;
    if (p.camHold > 0.14f || (!cfg.solo)) p.camYaw -= camRot * 2.2f * dt * (cfg.solo && p.camHold < 0.14f ? 0.f : 1.f);
  } else if (p.ctl == Ctl::Human) {
    p.camYaw -= camRot * 1.8f * dt;
  }
  if (p.st == PState::Cab && p.seat != Seat::None && cfg.autoCamera) {
    p.camYaw = lerpAngle(p.camYaw, tr.yaw + (tr.speed < -1.f ? PI_F : 0.f), dampT(2.2f, dt));
  }

  // ---- state machine ----
  V3 f = fwdFromYaw(p.yaw);
  switch (p.st) {
    case PState::Cab: {
      p.vel = tr.vel;
      V3 seatPos;
      if (p.seat == Seat::Driver) seatPos = truckLocal(v3(-0.45f, 1.55f, 2.3f));
      else if (p.seat == Seat::Shotgun) seatPos = truckLocal(v3(0.65f, 1.55f, 2.3f));
      else seatPos = truckLocal(v3(0.95f, 0.45f, tune::HOPPER_LOCAL_Z - 0.75f));
      p.pos = seatPos; p.yaw = tr.yaw; p.visYaw = tr.yaw;
      // exit
      if (pressed(p, Btn::CD)) { exitTruck(p, false); break; }
      if (pressed(p, Btn::CU)) { honkTruck(p.idx); }
      if (pressed(p, Btn::R)) crush(p.idx);
      if (pressed(p, Btn::L)) liftArm(p.idx);
      if (p.seat == Seat::Shotgun && pressed(p, Btn::A)) { sfx(Sfx::HornClown, tr.pos, 1.3f, 0.6f); fx(FxKind::Confetti, tr.pos + v3(1.5f, 3, 2.f), 12); pop("TOOT!", tr.pos + v3(0, 4.5f, 0), Color{255, 140, 255, 255}); beat(16); }
      if (p.seat == Seat::Step) {
        // hanging on the back: sharp turns fling you off
        float lat = std::fabs(tr.speed * tr.steer * tune::TRUCK_TURN);
        if (lat > 9.5f) { p.stepFall += dt * 2.f; } else p.stepFall = std::max(0.f, p.stepFall - dt);
        if (p.stepFall > 0.5f) { exitTruck(p, true); p.stepFall = 0; launchPlayer(p, tr.vel * 0.6f + rotY(v3(tr.steer > 0 ? 6.f : -6.f, 6, 0), tr.yaw), 0); }
      }
      break;
    }
    case PState::Walk: {
      // movement
      V3 cf = camFwd(p.camYaw), cr = rightOf(p.camYaw);
      float mag = std::min(1.f, std::sqrt(in.sx * in.sx + in.sy * in.sy));
      V3 dir = (cf * in.sy + cr * in.sx);
      if (lenXZ(dir) > 0.01f) dir = normXZ(dir);
      if (zg.on) zgSwim(*this, p, in.sx, in.sy, in.z, pressed(p, Btn::Z), dt);      // swimming through the air
      else {
      float spd = tune::WALK_SPEED * cd.speed;
      bool sprint = in.z && mag > 0.4f;
      if (sprint) spd *= tune::SPRINT_MULT;
      if (p.held >= 0) {
        if (goalsHeavy(items[p.held])) {
          bool partner = items[p.held].h2 >= 0;
          float solo = lerpf(tune::HEAVY_ALONE_SPEED, 0.62f, cd.strength);
          spd *= partner ? 0.72f : solo;
          if (p.kid) spd *= 1.15f;
          sprint = false;
        } else spd *= tune::CARRY_SLOW;
      }
      if (up.thing[p.idx] >= 0) { spd *= uprootSpeed(p); sprint = false; }
      if (const int an = farmCarry(*this, p)) { spd *= an == 2 ? 0.62f : 0.95f; if (an == 2) sprint = false; }
      if (p.sprayT > 0) spd *= 0.6f;
      if (p.pos.y < 0.3f) spd *= placeDrag(p.pos);      // sand, mud, snow
      p.sprayT = std::max(0.f, p.sprayT - dt);
      if (p.sparkle > 0 || cd.hair == HairKind::Afro) {
        // Dave: glitter footprints
        if (cd.idle == IdleKind::Dance && lenXZ(p.vel) > 2.f && rng.chance(dt * 8)) fx(FxKind::Glitter, p.pos + v3(0, 0.05f, 0), 1, v3(0, 0.5f, 0), Color{255, 180, 255, 255}, 0.6f);
      }
      // slick zones: low grip
      float accel = tune::PLAYER_ACCEL;
      // walking through a puddle only wobbles (still steerable); only a sprint really skates
      float slickAcc = steadyFeet(p) ? (sprint ? 5.f : 13.f) : 4.f;
      for (const Actor& a : actors) if (a.alive && a.k == ActorKind::Slick && distXZ(a.pos, p.pos) < a.r) accel = slickAcc;
      { float sl = p.pos.y < 0.2f ? slipAt(p.pos) : 0.f; if (sl > 0) accel = std::min(accel, lerpf(tune::PLAYER_ACCEL, steadyFeet(p) ? (sprint ? 4.f : 11.f) : 3.5f, sl)); }
      V3 want = dir * (spd * mag);
      V3 dv = want - flat(p.vel);
      float dl = lenXZ(dv);
      float maxd = accel * dt;
      if (dl > maxd) dv = dv * (maxd / dl);
      p.vel = p.vel + dv;
      p.vel.y -= gravity() * dt;
      // wind pushes players a little
      p.vel.x += windX * 0.25f * dt; p.vel.z += windZ * 0.25f * dt;
      p.pos = p.pos + p.vel * dt;
      if (p.pos.y <= 0) { p.pos.y = 0; p.vel.y = 0; }
      float sp = lenXZ(p.vel);
      p.speedVis = lerpf(p.speedVis, sp, dampT(10, dt));
      p.walkPh += sp * dt * 1.5f;
      if (sp > 0.8f) p.yaw = lerpAngle(p.yaw, yawFromDir(p.vel.x, p.vel.z), dampT(sprint ? 12.f : 15.f, dt));
      else if (lenXZ(dir) > 0.2f) p.yaw = lerpAngle(p.yaw, yawFromDir(dir.x, dir.z), dampT(15.f, dt));
      p.visYaw = lerpAngle(p.visYaw, p.yaw, dampT(18, dt));
      // auto camera follows
      if (cfg.autoCamera && p.ctl == Ctl::Human) {
        float lateral = in.sx * mag;
        if (std::fabs(lateral) > 0.55f && in.sy > -0.3f) p.camYaw -= lateral * 0.7f * dt;
        if (p.held < 0 && mag < 0.1f) p.camYaw = lerpAngle(p.camYaw, p.camYaw, 0.f);
      }
      }
      // footsteps
      // ---- actions ----
      float reach = (p.kid ? tune::GRAB_REACH_KID : tune::GRAB_REACH) * cd.grabMul;
      bool nearHopper = distXZ(p.pos, hopperPos()) < 3.5f;
      if (!zg.on && farmHands(*this, p)) break;
      if (!zg.on && uprootInput(p, in, dt)) break;
      if (!zg.on && pressed(p, Btn::Z) && mag > 0.3f && p.diveCd <= 0) {
        p.st = PState::Dive; p.stT = tune::DIVE_TIME; p.diveCd = tune::DIVE_COOLDOWN;
        V3 d2 = lenXZ(dir) > 0.01f ? dir : f;
        p.vel = d2 * tune::DIVE_SPEED * cd.speed; p.yaw = yawFromDir(d2.x, d2.z);
        p.squash = -0.6f;
        sfx(Sfx::Whoosh, p.pos, 1.2f + p.idx * 0.1f, 0.6f);
        sfx((Sfx)((int)Sfx::Voice1 + cd.voice), p.pos, cd.pitch * 1.4f, 0.6f);
        if (p.held >= 0) { dropHeld(p, false); }
        break;
      }
      if (!zg.on) secretsUse(*this, p);
      if (pressed(p, Btn::A)) {
        if (p.held >= 0) {
          Item& it = items[p.held];
          int owner = (!nearHopper && it.owned && it.lot >= 0 && isPrecious(it.id)) ? residentNear(p.pos, 3.4f) : -1;
          if (owner >= 0 && res[owner].lot == it.lot && giveBack(p, owner)) {
            // handed back with a smile
          } else if (nearHopper && !(itemDef(it.id).flags & F_TOOL && it.id != ItemId::Extinguisher && false)) {
            // feed: lob into the hopper
            V3 mouth = hopperMouth();
            V3 from = it.pos;
            float T = 0.75f; V3 dl = mouth - from;
            it.vel = V3{dl.x / T, (dl.y + 0.5f * gravity() * T * T) / T, dl.z / T};
            it.st = IState::Fly; it.forceFeed = true; it.feedTarget = mouth; it.thrownBy = p.idx; it.thrownT = 0.f; it.airT = 0;
            it.h1 = it.h2 = -1;
            for (Player& q : pl) if (q.held == p.held) q.held = -1;
            p.held = -1; p.swing = 1.f; p.squash = -0.3f;
            sfx(Sfx::Whoosh, p.pos, 1.1f, 0.6f);
          } else if (it.h2 >= 0 && it.h2 == p.idx) {
            // partner lets go of a shared heavy item
            it.h2 = -1; p.held = -1; sfx(Sfx::Drop, p.pos, 1.2f, 0.5f);
          } else dropHeld(p, false);
        } else if (nearHopper && !tr.hv.empty()) {
          // pull the most dangerous thing back out of the hopper
          size_t bi = 0;
          for (size_t i = 1; i < tr.hv.size(); i++) if (tr.hv[i].fuse < tr.hv[bi].fuse) bi = i;
          Hv h = tr.hv[bi]; tr.hv.erase(tr.hv.begin() + bi);
          V3 m = hopperMouth();
          int k = spawnItem(h.id, m, rotY(v3(rng.range(-1.f, 1.f), 7, -2.f), tr.yaw), -1);
          items[k].fuse = std::max(0.5f, h.fuse + 4.f); items[k].junk = true; items[k].owned = false; items[k].spinP = 6.f;
          sfx(Sfx::Spit, p.pos, 1.f, 0.9f);
          pop("PTOOEY! HOT POTATO!", m + v3(0, 2.2f, 0), Color{255, 160, 60, 255}, 1.1f);
          p.swing = 1.f; beat(17);
        } else {
          int t2 = resolveGrabTarget(p, reach);
          if (t2 >= 0 && p.grabCd <= 0) {
            Item& it = items[t2];
            if (it.st == IState::Held) { it.h2 = p.idx; p.held = t2; sfx(Sfx::Grab, p.pos, 1.4f, 0.8f); pop("TEAM LIFT!", it.pos + v3(0, 2, 0), Color{255, 200, 80, 255}, 1.f); }
            else {
              it.st = IState::Held; it.h1 = p.idx; it.h2 = -1; it.pinned = -1; p.held = t2; it.vel = v3();
              sfx(Sfx::Grab, p.pos, 0.9f + rng.f() * 0.4f, 0.8f);
              if (goalsHeavy(it)) pop("HEAVY! (get a buddy)", it.pos + v3(0, 2, 0), Color{255, 160, 80, 255}, 0.9f);
              if (it.id == ItemId::Gnome || it.id == ItemId::Flamingo) { sfx(Sfx::Squeak, it.pos, 1.4f, 0.6f); }
              // risky bins
              if ((it.id == ItemId::BinOverflow || it.id == ItemId::BinCompost) && rng.chance(p.kid ? 0.05f : 0.12f)) {
                p.held = -1; it.h1 = -1;
                p.st = PState::StuckBin; p.stT = p.kid ? tune::STUCK_BIN_TIME_KID : tune::STUCK_BIN_TIME; p.stuckBin = t2; it.st = IState::Stolen;
                p.stuckBins++; st.binHeads++;
                sfx(Sfx::Squelch, p.pos, 1.f); pop("HEAD FIRST!", p.pos + v3(0, 2.6f, 0), Color{255, 230, 60, 255}, 1.2f); beat(18);
              }
            }
            p.swing = 0.6f; p.grabCd = 0.2f;
          }
        }
      }
      // B: charge / throw / kick
      if (p.held >= 0) {
        if (in.b) { p.charging = true; p.charge = std::min(1.f, p.charge + dt / tune::THROW_CHARGE_TIME); }
        else if (p.charging) { throwItem(*this, p, p.charge); }
      } else {
        p.charging = false; p.charge = 0;
        if (pressed(p, Btn::B)) {
          int k = nearestItem(p.pos + f * 0.9f, 1.8f);
          p.swing = 1.f;
          if (k >= 0 && items[k].pinned < 0) {
            Item& it = items[k];
            const ItemDef& d = itemDef(it.id);
            float pw = (d.flags & F_HEAVY) ? 3.f : 10.f * (0.8f + 0.4f * cd.strength);
            it.vel = f * pw + v3(0, 3.5f, 0); it.st = IState::Fly; it.thrownBy = p.idx; it.thrownT = 0.3f; it.spinP = rng.range(-6, 6);
            sfx(Sfx::Bonk, it.pos, 1.f + rng.f() * 0.3f, 0.8f);
            fx(FxKind::Dust, it.pos, 5); p.kicks++; st.kicks++;
            if (it.lot >= 0 && it.owned && !(d.flags & F_BIN)) complain(it.lot, "kick", it.pos, &it);
          } else sfx(Sfx::Whoosh, p.pos, 1.5f, 0.4f);
        }
      }
      // R: use
      bool holdingTool = p.held >= 0 && (items[p.held].id == ItemId::Extinguisher || items[p.held].id == ItemId::Hose);
      bool nearHood = distXZ(p.pos, hoodPos()) < 3.2f;
      if (holdingTool && in.r) {
        bool foam = items[p.held].id == ItemId::Extinguisher;
        p.sprayT = 0.2f;
        V3 aim = f;
        // kid assist: swing towards the nearest fire
        if (p.kid || p.ctl != Ctl::Human) {
          float bd = 8.f; V3 bt{};
          for (const Item& it : items) if (it.alive && it.fire > 0 && distXZ(it.pos, p.pos) < bd) { bd = distXZ(it.pos, p.pos); bt = it.pos; }
          for (const Player& q : pl) if (q.joined && q.idx != p.idx && q.burn > 0 && distXZ(q.pos, p.pos) < bd) { bd = distXZ(q.pos, p.pos); bt = q.pos; }
          if (tr.fire > 0.05f && distXZ(tr.pos, p.pos) < bd + 3.f) { bd = distXZ(tr.pos, p.pos); bt = tr.pos; }
          if (bd < 8.f) { V3 dd = normXZ(bt - p.pos); aim = dd; p.yaw = lerpAngle(p.yaw, yawFromDir(dd.x, dd.z), dampT(10, dt)); }
        }
        p.sprayCd -= dt;
        if (p.sprayCd <= 0) {
          p.sprayCd = 0.05f;
          sprayAt(p.pos, aim, 5.5f, 0.45f, 1.f, foam, p.idx);
          V3 from = p.pos + f * 0.9f + v3(0, 1.1f, 0);
          fx(foam ? FxKind::Foam : FxKind::Water, from, 3, aim * 9.f + v3(0, 1.5f, 0), foam ? Color{255, 255, 255, 255} : Color{130, 200, 255, 255});
        }
        if (((int)(t * 60.f + 0.5f) % 20) == 0) sfx(Sfx::Extinguish, p.pos, 1.f + rng.f() * 0.2f, 0.35f);
      } else if (pressed(p, Btn::R)) {
        if (nearHood) whackEngine(p);
        else if (nearHopper && p.held < 0) { crush(p.idx); p.swing = 1.f; }
        else {
          // boop the nearest crewmate (harmless: a silly stumble, up again at once)
          Player& q = pl[1 - p.idx];
          p.swing = 1.f;
          if (q.joined && q.seat == Seat::None && distXZ(q.pos, p.pos) < tune::BONK_RANGE && p.bonkCd <= 0) {
            p.bonkCd = tune::BONK_COOLDOWN; p.bonks++; st.bonks++;
            V3 d = normXZ(q.pos - p.pos); if (lenXZ(d) < 0.01f) d = f;
            if (q.st == PState::Walk || q.st == PState::Dive) { if (steadyFeet(q)) wobble(q, d * 5.f); else tumble(q, tune::TUMBLE_TIME * 0.5f, d * 5.f + v3(0, 3.5f, 0)); }
            sfx(Sfx::Boing, q.pos, 1.f, 1.f); pop("BOOP!", q.pos + v3(0, 2.6f, 0), Color{255, 230, 60, 255}, 1.2f);
            beat(19);
          } else if (p.held >= 0) {
            sfx(Sfx::Whoosh, p.pos, 1.2f, 0.5f);
          } else {
            // nobody to boop: just a happy wave (players never attack neighbours or animals)
            bool hit = false;
            if (!hit) { sfx(Sfx::Whoosh, p.pos, 1.8f, 0.5f); if (rng.chance(0.3f)) pop("whiff!", p.pos + v3(0, 2.2f, 0), Color{220, 220, 220, 255}, 0.8f); }
          }
        }
      }
      // L: lift arm if near truck (useful for the driver) else nothing
      if (pressed(p, Btn::L) && nearHopper) liftArm(p.idx);
      // C-up: honk / taunt
      if (pressed(p, Btn::CU) && p.hornCd <= 0) {
        p.hornCd = 0.5f;
        if (distXZ(p.pos, tr.pos) < 6.5f) honkTruck(p.idx);
        else {
          p.tauntT = 1.0f; p.tauntCd = 0.8f; p.swing = 1.f;
          sfx((Sfx)((int)Sfx::Voice1 + cd.voice), p.pos, cd.pitch * (0.9f + rng.f() * 0.5f), 1.f);
          pop(cd.taunt, p.pos + v3(0, 2.8f, 0), Color{255, 160, 255, 255}, 0.8f);
          fx(FxKind::Note, p.pos + v3(0, 2.4f, 0), 3);
          tauntRage(p);
          for (Resident& rs : res) if (distXZ(rs.pos, p.pos) < 14.f && rs.st != ResState::Sleep && rs.st != ResState::Attack && !rageBusy(rs.st) && rs.rage < 1.f) {
            if (cd.idle == IdleKind::Dance) { rs.st = ResState::Dance; rs.t = 7.f; }
            else { rs.st = ResState::Startled; rs.t = 1.2f; }
          }
          for (Actor& a : actors) if (a.alive && a.k == ActorKind::Goose && distXZ(a.pos, p.pos) < 12.f) befriendGoose(a);
          beat(0);
        }
      }
      // C-down: enter truck, or just toot
      if (pressed(p, Btn::CD)) {
        V3 lc = toLocal(p.pos, tr.pos, tr.yaw);
        bool nearCab = std::fabs(lc.x) < 3.4f && lc.z > -0.2f && lc.z < tune::TRUCK_LEN * 0.5f + 2.6f;
        bool nearStep = distXZ(p.pos, hopperPos()) < 2.6f && lc.z < -2.f;
        if (std::fabs(tr.speed) < 7.f && (nearCab || nearStep)) {
          if (nearCab) {
            Seat s = Seat::Driver;
            if (tr.driver >= 0 && pl[tr.driver].ctl == Ctl::Human) s = Seat::Shotgun;
            if (s == Seat::Shotgun && tr.shotgun >= 0) s = Seat::Step;
            if (s == Seat::Step && tr.step >= 0) s = Seat::None;
            if (s != Seat::None) enterTruck(p, s);
          } else if (tr.step < 0) enterTruck(p, Seat::Step);
        } else if (p.fartCd <= 0) {
          p.fartCd = 0.9f;
          sfx((Sfx)((int)Sfx::FartA + rng.i(3)), p.pos, 0.8f + rng.f() * 0.6f, 0.9f);
          fx(FxKind::Gas, p.pos + v3(0, 0.6f, 0) - f * 0.4f, 8, v3(0, 0.5f, 0) - f, Color{170, 220, 90, 255}, 0.8f);
          pop(rng.chance(0.5f) ? "PFFFT!" : "BRAAAP!", p.pos + v3(0, 2.3f, 0), Color{170, 230, 90, 255}, 0.9f);
          p.squash = -0.4f; beat(0);
          // The faintest push forward (and a few giggling residents)
          for (Resident& rs : res) if (distXZ(rs.pos, p.pos) < 6.f && rs.st == ResState::Idle && rs.rage < 1.f) { rs.st = ResState::Startled; rs.t = 1.f; }
        }
      }
      break;
    }
    case PState::Tug: {
      // locked in a tug of war with a neighbour (the meter lives on the resident, see rage.cpp)
      p.stT += dt; p.vel = v3(); p.walkPh += dt * 9.f; p.squash = std::sin(t * 14.f) * 0.12f;
      p.visYaw = lerpAngle(p.visYaw, p.yaw, dampT(18, dt));
      if (p.stT > 9.f) p.st = PState::Walk;
      break;
    }
    case PState::Dive: {
      p.stT -= dt;
      p.vel.y -= gravity() * dt;
      p.pos = p.pos + p.vel * dt;
      if (p.pos.y <= 0) { p.pos.y = 0; p.vel.y = 0; }
      p.vel.x *= std::exp(-1.5f * dt); p.vel.z *= std::exp(-1.5f * dt);
      if (p.stT <= 0) {
        if (in.z) { p.st = PState::Walk; }
        else { p.st = PState::Tumble; p.stT = 0.35f; p.squash = 0.4f; }
      }
      // slamming stuff
      for (int i = 0; i < (int)items.size(); i++) {
        Item& it = items[i];
        if (!it.alive || it.st == IState::Held || it.st == IState::Stolen || it.pinned >= 0) continue;
        if (dist2XZ(it.pos, p.pos) < sqr(itemDef(it.id).r + 0.7f) && it.pos.y < 2.f) {
          const ItemDef& d = itemDef(it.id);
          if ((d.flags & F_BIN) && rng.chance(0.4f) && it.id != ItemId::BinEmpty) {
            p.st = PState::StuckBin; p.stT = p.kid ? tune::STUCK_BIN_TIME_KID : tune::STUCK_BIN_TIME; p.stuckBin = i; it.st = IState::Stolen; it.h1 = -1;
            p.vel = v3(); p.stuckBins++; st.binHeads++;
            sfx(Sfx::Clang, p.pos, 0.8f); pop("BIN HEAD!", p.pos + v3(0, 2.6f, 0), Color{255, 230, 60, 255}, 1.2f);
            beat(18);
            break;
          }
          it.vel = it.vel + normXZ(it.pos - p.pos) * 6.f + flat(p.vel) * 0.5f + v3(0, 3.f, 0);
          it.st = IState::Fly; it.spinP = rng.range(-9, 9);
          sfx(Sfx::Bonk, it.pos, 1.2f, 0.6f);
          if (it.lot >= 0 && it.owned && !(d.flags & F_BIN)) complain(it.lot, "dive", it.pos, &it);
        }
      }
      break;
    }
    case PState::Tumble: {
      p.stT -= dt;
      p.vel.y -= gravity() * dt;
      p.pos = p.pos + p.vel * dt;
      if (p.pos.y <= 0) { p.pos.y = 0; if (p.vel.y < -4.f) p.vel.y *= -0.3f; else p.vel.y = 0; }
      float fr = p.pos.y <= 0.01f ? 3.2f : 0.1f;
      p.vel.x *= std::exp(-fr * dt); p.vel.z *= std::exp(-fr * dt);
      if (p.stT <= 0) { p.st = PState::Walk; p.squash = -0.3f; p.dizzy = 0.5f; }
      break;
    }
    case PState::StuckBin: {
      p.stT -= dt;
      // flail around blindly; mash A or B to pop free
      if (pressed(p, Btn::A) || pressed(p, Btn::B) || pressed(p, Btn::Z)) p.stT -= 0.22f;
      V3 cf = camFwd(p.camYaw), cr = rightOf(p.camYaw);
      V3 dir = cf * in.sy + cr * in.sx;
      float wob = std::sin(t * 4.1f + p.idx) * 1.1f;
      dir = rotY(dir, wob);
      p.vel = dir * 2.4f;
      p.pos = p.pos + p.vel * dt;
      p.yaw += std::sin(t * 6.f) * 3.f * dt;
      p.walkPh += dt * 14.f;
      if (rng.chance(dt * 2.f)) sfx(Sfx::Squeak, p.pos, 1.5f + rng.f(), 0.4f);
      if (p.stuckBin >= 0 && items[p.stuckBin].alive) { items[p.stuckBin].pos = p.pos + v3(0, 1.0f, 0); items[p.stuckBin].yaw = p.yaw; }
      if (p.stT <= 0) {
        if (p.stuckBin >= 0 && items[p.stuckBin].alive) {
          Item& b = items[p.stuckBin];
          b.st = IState::Fly; b.vel = v3(rng.range(-3.f, 3.f), 9.f, rng.range(-3.f, 3.f)); b.spinP = 9.f; b.pos = p.pos + v3(0, 1.8f, 0);
        }
        sfx(Sfx::Pop, p.pos, 0.7f, 1.f); pop("POP!", p.pos + v3(0, 2.6f, 0), Color{255, 230, 60, 255}, 1.3f);
        p.stuckBin = -1; p.st = PState::Tumble; p.stT = 0.5f; p.squash = -0.4f;
      }
      break;
    }
    case PState::Slurp: {
      p.stT -= dt;
      V3 m = hopperMouth();
      if (p.stT > 1.1f) { p.pos = Vector3Lerp(p.pos, m, dampT(6.f, dt)); }
      else p.pos = m;
      if (p.stT < 1.1f && p.slurpRide == 0) { p.slurpRide = 1; tr.tummy = 1.f; tr.bulge = 1.f; sfx(Sfx::Rumble, tr.pos, 1.2f, 0.9f); }
      if (p.slurpRide == 1 && rng.chance(dt * 6)) { tr.tummy = 1.f; if (rng.chance(0.3f)) sfx(Sfx::Squeak, tr.pos, 1.5f + rng.f(), 0.5f); }
      if (p.stT <= 0) {
        p.slurpRide = 0;
        p.st = PState::Fly; p.vel = rotY(v3(rng.range(-3.f, 3.f), 9.f, -6.f), tr.yaw); p.peel = 4.f; p.pos = m;
        sfx(Sfx::Spit, tr.pos, 1.f, 1.f); sfx(Sfx::BurpBig, tr.pos, 1.3f, 0.8f);
        pop("PTOOOEY!", m + v3(0, 2.2f, 0), Color{255, 170, 230, 255}, 1.4f);
        fx(FxKind::Goo, m, 14);
        p.squash = -0.5f;
        beat(12);
      }
      break;
    }
    case PState::Burn: {
      p.stT -= dt;
      if (steadyFeet(p)) {
        // a steered player on fire still half steers; stop-drop-and-roll (the dive button), a puddle, foam or any splash puts it out at once
        V3 sd = camFwd(p.camYaw) * in.sy + rightOf(p.camYaw) * in.sx;
        float sdYaw = lenXZ(sd) > 0.25f ? angDiff(p.yaw, yawFromDir(sd.x, sd.z)) : 0.f;
        p.yaw += clampf(sdYaw, -2.4f * dt, 2.4f * dt) + (p.idx == 0 ? 2.5f : -2.5f) * dt;
        bool wet = p.soak > 0;
        for (const Actor& a : actors) if (a.alive && a.k == ActorKind::Slick && distXZ(a.pos, p.pos) < a.r) wet = true;
        for (const Zone& z : zones) if (z.alive && (z.k == ZoneKind::Foam || z.k == ZoneKind::Goo) && distXZ(z.pos, p.pos) < z.r) wet = true;
        if (p.burn > 0 && (wet || pressed(p, Btn::Z))) {
          p.burn = 0; p.stT = 0;
          if (!wet) { p.st = PState::Dive; p.stT = tune::DIVE_TIME; p.diveCd = tune::DIVE_COOLDOWN; p.vel = fwdFromYaw(p.yaw) * tune::DIVE_SPEED; p.squash = 0.4f; }
          else p.st = PState::Walk;
          fx(FxKind::Smoke, p.pos + v3(0, 1.2f, 0), 12); sfx(Sfx::Extinguish, p.pos, 1.f, 0.7f);
          pop(wet ? "PFFFSH!" : "STOP, DROP AND ROLL!", p.pos + v3(0, 2.4f, 0), Color{140, 210, 255, 255}, 1.1f);
          break;
        }
      } else p.yaw += (p.idx == 0 ? 6.5f : -6.5f) * dt;
      V3 fw = fwdFromYaw(p.yaw);
      p.vel = fw * 6.5f;
      p.pos = p.pos + p.vel * dt;
      p.pos.y = 0;
      p.walkPh += dt * 22.f;
      if (p.burn > 0) {
        if (rng.chance(dt * 18)) fx(FxKind::Fire, p.pos + v3(0, 0.9f, 0), 1, v3(0, 2.5f, 0), Color{255, 160, 50, 255}, 0.8f);
        if (rng.chance(dt * 8)) fx(FxKind::Smoke, p.pos + v3(0, 1.3f, 0), 1);
      } else if (rng.chance(dt * 6)) fx(FxKind::Star, p.pos + v3(rng.range(-0.5f, 0.5f), 1.8f, rng.range(-0.5f, 0.5f)), 1, v3(0, 1, 0), Color{255, 230, 80, 255}, 0.7f);
      if (rng.chance(dt * 2.5f)) sfx(rng.chance(0.5f) ? Sfx::Ow : Sfx::Buzz, p.pos, 1.2f + rng.f() * 0.4f, 0.5f);
      // spreads to flammables it touches
      for (int i = 0; i < (int)items.size(); i++) if (items[i].alive && items[i].fire <= 0 && dist2XZ(items[i].pos, p.pos) < 1.6f && (itemDef(items[i].id).flags & F_FLAM) && rng.chance(dt * 4)) ignite(i);
      if (distXZ(p.pos, tr.pos) < 2.8f && rng.chance(dt * 1.5f)) igniteTruck(0.1f);
      if (p.stT <= 0 || (p.burn <= 0 && p.stuckItemT <= 0)) {
        p.burn = 0; p.stuckItemT = 0; p.st = PState::Walk;
        fx(FxKind::Smoke, p.pos + v3(0, 1.2f, 0), 10); sfx(Sfx::Extinguish, p.pos, 1.f, 0.4f);
        pop("*smoking*", p.pos + v3(0, 2.4f, 0), Color{200, 200, 200, 255}, 0.9f);
        p.squash = -0.3f;
      }
      break;
    }
    case PState::Fly: {
      p.vel.y -= gravity() * dt;
      p.pos = p.pos + p.vel * dt;
      if (p.pos.y <= 0) {
        p.pos.y = 0; p.stT = 0;
        if (beachSink(*this, p.pos) > SWIM_IN) { beachEnterSea(*this, p, 1.f); break; }   // SPLASH instead of a bump
        if (spLandBounce(p)) break;
        { bool fl = fallForce; fallForce = true; tumble(p, steadyFeet(p) ? 0.7f : tune::TUMBLE_TIME * 0.85f, V3{p.vel.x * 0.4f, 0, p.vel.z * 0.4f}); fallForce = fl; }
        p.vel.y = 0;
      }
      break;
    }
    case PState::Nap: {
      p.stT -= dt;
      p.vel = v3();
      if (rng.chance(dt * 0.8f)) fx(FxKind::Zzz, p.pos + v3(0, 2.4f, 0), 1);
      if (p.stT <= 0) { p.st = PState::Walk; p.squash = -0.4f; sfx(Sfx::Yip, p.pos, 1.f, 0.5f); }
      break;
    }
    case PState::Catapult: {
      // driven from updateCatchup
      break;
    }
    case PState::Swatting: { p.st = PState::Walk; break; }
    case PState::Swim: { beachSwim(*this, p, in, dt); break; }
  }
  // out of their depth: wading turns into swimming
  p.splashCd = std::max(0.f, p.splashCd - dt);
  if (world.seaSide) {
    p.sink = p.seat == Seat::None && p.pos.y < 0.3f ? beachSink(*this, p.pos) : 0.f;
    if (p.sink > SWIM_IN && !zg.on && p.pos.y <= 0.01f && (p.st == PState::Walk || p.st == PState::Dive || p.st == PState::Tumble || p.st == PState::Burn)) beachEnterSea(*this, p, p.st == PState::Walk ? 0.35f : 0.8f);
  }

  if (p.st != PState::Cab && p.st != PState::Slurp && p.st != PState::Catapult) {
    // collisions with the world
    V3 n;
    if (!(p.st == PState::Fly && p.pos.y > 4.f) && !(zg.on && p.pos.y > 4.5f) && !uprootCollide(p, dt) && world.resolveCircle(p.pos, tune::PLAYER_RADIUS, &n)) {   // (a high arc, e.g. the Flush-O-Pult, flies over the houses)
      float vn = p.vel.x * n.x + p.vel.z * n.z;
      if (vn < 0) { p.vel.x -= vn * n.x; p.vel.z -= vn * n.z; }
    }
    V3 push;
    if (!carryingHouse(p) && truckSolidHit(p.pos, tune::PLAYER_RADIUS * 0.8f, &push)) {
      float tsp = lenXZ(tr.vel);
      if (tsp > 2.2f && p.st != PState::Fly && canFall(p)) {
        V3 d = normXZ(p.pos - tr.pos);
        // run over (gently): launch with a flourish
        launchPlayer(p, tr.vel * 1.1f + d * 3.f + v3(0, 8, 0), 0, true);
        pop("BOINK!", p.pos + v3(0, 2.4f, 0), Color{255, 230, 60, 255}, 1.2f);
        sfx(Sfx::Boing, p.pos, 1.f, 1.f); beat(20);
        tr.squash = std::min(1.f, tr.squash + 0.3f);
      } else { p.pos = p.pos + push; }
    }
    // push or knock items we walk into (a carried house walks over everything: gnomes, flamingos and furniture do not stop it)
    if (p.st == PState::Walk && !carryingHouse(p)) {
      for (int i = 0; i < (int)items.size(); i++) {
        Item& it = items[i];
        if (!it.alive || it.st == IState::Held || it.st == IState::Stolen || it.pinned >= 0) continue;
        const ItemDef& d = itemDef(it.id);
        float rr = tune::PLAYER_RADIUS + d.r * 0.8f;
        V3 dl = it.pos - p.pos; dl.y = 0;
        float l = lenXZ(dl);
        if (l < rr && it.pos.y < 1.6f) {
          V3 n2 = l > 0.01f ? dl * (1.f / l) : v3(1, 0, 0);
          float sp = lenXZ(p.vel);
          if (it.st == IState::Planted) {
            if (sp > 3.5f) {
              it.st = IState::Fly; it.vel = flat(p.vel) * 0.9f + v3(0, 4.5f, 0); it.spinP = rng.range(-8, 8);
              it.spinR = rng.range(-5, 5);
              sfx(Sfx::Crash, it.pos, 0.9f + rng.f() * 0.4f, 0.8f); pop("CRUNCH!", it.pos + v3(0, 1.4f, 0), Color{255, 230, 60, 255}, 1.f);
              fx(FxKind::Dust, it.pos, 8);
              if (it.lot >= 0 && it.owned) complain(it.lot, "knock", it.pos, &it);
              beat(21);
            } else { p.pos = p.pos - n2 * (rr - l) * 0.6f; }
          } else if (d.flags & F_HEAVY) {
            p.pos = p.pos - n2 * (rr - l);
          } else if (sp > 1.f || !(d.flags & F_BIN)) {
            it.vel = it.vel + n2 * (2.5f + sp * 0.5f); it.pos = it.pos + n2 * (rr - l) * 0.5f;
            if (it.st == IState::Rest) it.st = IState::Fly;
          }
        }
      }
    }
    // keep away from houses/world edges done; ground
    if (p.st != PState::Fly && p.st != PState::Tumble && p.st != PState::Dive && p.pos.y > 0) p.pos.y = std::max(0.f, p.pos.y - gravity() * dt * dt);
  }
  if (p.joined && p.seat == Seat::None && p.ctl != Ctl::Idle && p.ctl != Ctl::Away) {    // measurement
    int c = p.ctl == Ctl::Buddy ? 1 : 0; lostT[c][(int)p.st] += dt;
    if (p.st == PState::Walk && p.pos.y < 0.2f && slipAt(p.pos) > 0.2f) slipT[c] += dt;
  }
  // animation helper values
  p.idleT = (p.st == PState::Walk && lenXZ(p.vel) < 0.3f) ? p.idleT + dt : 0.f;
  float wantEyeX = 0, wantEyeY = 0;
  { // eyes look at the nearest interesting thing
    V3 tgt = tr.pos; float bd = 1e9f;
    for (const Item& it : items) if (it.alive && it.fire > 0 && distXZ(it.pos, p.pos) < 12.f) { float d = distXZ(it.pos, p.pos); if (d < bd) { bd = d; tgt = it.pos; } }
    if (bd > 1e8f) { const Player& q = pl[1 - p.idx]; tgt = q.joined ? q.pos : tr.pos; }
    V3 l = toLocal(tgt, p.pos, p.visYaw);
    wantEyeX = clampf(l.x * 0.25f, -1.f, 1.f); wantEyeY = clampf((l.y - 1.5f) * 0.1f, -1.f, 1.f);
  }
  p.eyeX = lerpf(p.eyeX, wantEyeX, dampT(8, dt)); p.eyeY = lerpf(p.eyeY, wantEyeY, dampT(8, dt));

  computePrompts(p);
}

void Game::computePrompts(Player& p) {
  p.nPrompts = 0;
  p.hintItem = -1;
  auto add = [&](Btn b, Ico i) { if (p.nPrompts < 4) p.prompts[p.nPrompts++] = PromptSlot{b, i}; };
  if (zg.on) {
    add(Btn::Z, Ico::Stroke);
    if (p.held >= 0) { add(Btn::A, distXZ(p.pos, hopperPos()) < 3.5f ? Ico::Feed : Ico::Drop); add(Btn::B, Ico::Throw); }
    else add(Btn::A, Ico::Hand);
    return;
  }
  if (zg.shown && p.st == PState::Walk && distXZ(p.pos, zg.button) < 1.9f) { add(Btn::A, Ico::Hand); return; }
  if (p.ctl == Ctl::Buddy || p.ctl == Ctl::Away) return;
  if (p.st == PState::StuckBin || p.st == PState::Tug) { add(Btn::A, Ico::Pull); return; }
  if (p.st == PState::Cab) {
    if (p.seat == Seat::Driver) { add(Btn::A, Ico::Dive); add(Btn::R, Ico::Crush); add(Btn::L, Ico::Arm); add(Btn::CD, Ico::Door); }
    else { add(Btn::R, Ico::Crush); add(Btn::L, Ico::Arm); add(Btn::CU, Ico::Horn); add(Btn::CD, Ico::Door); }
    return;
  }
  if (p.st == PState::Swim) { add(Btn::Z, Ico::Stroke); add(Btn::B, Ico::Splash); return; }
  if (p.st != PState::Walk) return;
  if (pullingBig(p)) { add(Btn::A, Ico::Pull); return; }
  if (carryingBig(p)) { add(Btn::A, distXZ(p.pos, hopperPos()) < (upHuge(p) ? 9.5f : 6.5f) ? Ico::Feed : Ico::Drop); add(Btn::B, Ico::Throw); return; }
  if (farmCarry(*this, p)) { add(Btn::A, Ico::Drop); add(Btn::B, Ico::Throw); return; }
  bool nearHopper = distXZ(p.pos, hopperPos()) < 3.5f;
  bool nearHood = distXZ(p.pos, hoodPos()) < 3.2f;
  if (p.held >= 0) {
    const Item& it = items[p.held];
    int owner = (!nearHopper && it.owned && it.lot >= 0 && isPrecious(it.id)) ? residentNear(p.pos, 3.4f) : -1;
    if (nearHopper) add(Btn::A, Ico::Feed); else if (owner >= 0 && res[owner].lot == it.lot) add(Btn::A, Ico::Give); else add(Btn::A, Ico::Drop);
    add(Btn::B, Ico::Throw);
    if (it.id == ItemId::Extinguisher || it.id == ItemId::Hose) add(Btn::R, Ico::Spray);
    p.hintItem = p.held;
  } else {
    if (nearHopper && !tr.hv.empty()) add(Btn::A, Ico::Pull);
    else {
      int g = resolveGrabTarget(p, (p.kid ? tune::GRAB_REACH_KID : tune::GRAB_REACH) * charDef(p.ch).grabMul);
      if (g >= 0) { add(Btn::A, Ico::Hand); p.hintItem = g; }
      else if (farmAnimalNear(*this, p)) add(Btn::A, Ico::Hand);
      else if (up.aim[p.idx] != -1) add(Btn::A, up.aim[p.idx] < -1 ? Ico::Hand : Ico::Uproot);
      else if (const int sb = secretsPrompt(*this, p); sb >= 0) add(sb ? Btn::R : Btn::A, Ico::Hand);
    }
    if (nearHood) add(Btn::R, Ico::Wrench);
    else if (nearHopper) add(Btn::R, Ico::Crush);
    if (p.nPrompts < 3) {
      V3 lc = toLocal(p.pos, tr.pos, tr.yaw);
      if (std::fabs(lc.x) < 3.4f && lc.z > -0.2f && lc.z < tune::TRUCK_LEN * 0.5f + 2.6f) add(Btn::CD, Ico::Door);
    }
  }
}

}  // namespace cc
