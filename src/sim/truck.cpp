#include "sim/game.hpp"

namespace cc {

static float perkSpeed(int perk) {
  if (perk == (int)Perk::TurboBeans) return 1.2f;
  if (perk == (int)Perk::PaddedBumper) return 0.9f;
  return 1.f;
}

void Game::updateManualDrive(Player& drv, float dt) {
  Truck& T = tr;
  const PadFrame& in = drv.in;
  float maxV = tune::TRUCK_MAX_SPEED * perkSpeed(T.perk);
  if (T.fx[(int)TFx::Boost] > 0) maxV *= 1.7f;
  bool brakesOut = T.fx[(int)TFx::Brakes] > 0;
  float accel = tune::TRUCK_ACCEL * (T.fx[(int)TFx::Boost] > 0 ? 2.2f : 1.f);
  float grip = goalsGrip();
  for (const Actor& a : actors) if (a.alive && a.k == ActorKind::Slick && distXZ(a.pos, T.pos) < a.r) grip = 0.25f;
  if (in.a) {
    float room = 1.f - std::max(0.f, T.speed) / maxV;
    T.speed += accel * std::max(0.15f, room) * dt;
  } else if (!in.b) {
    T.speed = approach(T.speed, 0.f, 2.2f * dt);
  }
  if (in.b) {
    if (T.speed > 0.4f) { if (!brakesOut) T.speed -= tune::TRUCK_BRAKE * dt * grip; }
    else T.speed -= accel * 0.6f * dt;
  }
  if (brakesOut && !in.a) T.speed += 2.f * dt;  // creeps forward
  if (in.z) T.speed = approach(T.speed, 0.f, 12.f * dt * grip);
  T.speed = clampf(T.speed, -tune::TRUCK_REVERSE_SPEED, maxV);
  float steerIn = in.sx;
  T.steer = lerpf(T.steer, steerIn, dampT(8.f, dt));
  float sf = clampf(std::fabs(T.speed) / 2.5f, 0.f, 1.f) * (1.f - 0.35f * std::fabs(T.speed) / maxV);
  float dirSign = T.speed >= 0 ? 1.f : -1.f;
  float yawRate = -T.steer * tune::TRUCK_TURN * sf * dirSign * (in.z ? 1.5f : 1.f);
  if (grip < 1.f) yawRate += std::sin(t * 7.f) * 0.4f * std::fabs(T.speed) / maxV;
  T.yaw += yawRate * dt;
  T.tilt = lerpf(T.tilt, -T.steer * std::fabs(T.speed) / maxV, dampT(5, dt));
}

void Game::updateAutopilot(float dt) {
  Truck& T = tr;
  const Route& R = world.route;
  const Mood& md = mood(cfg.shift);
  int nStops = (int)world.stops.size();
  T.s = R.project(T.pos, T.s);
  // skip stops we have driven well past (manual driving etc.)
  while (T.nextStop < nStops && world.stops[T.nextStop].s + 9.f < T.s) {
    T.nextStop++; T.warned = false;
    if (T.ap == Ap::Park) T.ap = Ap::Drive;
  }
  bool hasStop = T.nextStop < nStops;
  const Stop* stp = hasStop ? &world.stops[T.nextStop] : nullptr;
  float targetS = hasStop ? stp->s : world.dumpS;
  float side = hasStop ? (float)stp->side : 0.f;
  float distToTarget = targetS - T.s;
  float human = nearestHumanDist(T.pos);
  float cruise = tune::AUTO_SPEED * goalsCruiseMul();
  float want = cruise;
  float laneLat = 1.9f;
  if (hasStop) laneLat = lerpf(1.9f, side * 2.9f, smooth(1.f - distToTarget / 24.f));
  else laneLat = 1.9f;

  switch (T.ap) {
    case Ap::Drive: {
      want = cruise;
      if (hasStop && distToTarget < 14.f) want = std::min(want, 0.9f + distToTarget * 0.28f);
      if (!hasStop && distToTarget < 12.f) want = std::min(want, 0.9f + std::max(0.f, distToTarget) * 0.3f);
      // pace: ease off when the crew falls behind, crawl while somebody is bringing an item
      want *= lerpf(1.f, tune::AUTO_FOLLOW_MIN, clampf((human - tune::AUTO_FOLLOW_NEAR) / (tune::AUTO_FOLLOW_FAR - tune::AUTO_FOLLOW_NEAR), 0.f, 1.f));
      for (const Player& p : pl)
        if (p.joined && p.seat == Seat::None && (p.held >= 0 || up.thing[p.idx] >= 0) && distXZ(p.pos, T.pos) < tune::AUTO_LOADING_DIST) want = std::min(want, upHuge(p) ? 0.25f : tune::AUTO_LOADING_SPEED);
      // leash: never run away from the crew
      float lf = clampf((tune::LEASH_DIST + 12.f - human) / 12.f, 0.f, 1.f);
      T.waitHold = 0;
      if (human > tune::LEASH_DIST - 6.f) { want *= lf; if (lf <= 0.05f) { T.waitHold = 1; if (rng.chance(dt * 0.15f)) gary(Line::Waiting, 8.f); } }
      if (T.fx[(int)TFx::Brakes] > 0) want = 9.f;
      want = std::min(want, placeTruckCap(want));      // a cow on the road, the tram crossing
      if (T.fx[(int)TFx::Boost] > 0) want = std::max(want, 7.f);
      if (hasStop && distToTarget < 1.0f && std::fabs(T.speed) < 1.6f) {
        T.ap = Ap::Park; T.countdown = md.waitTime * (cfg.difficulty == 0 ? 1.3f : (cfg.difficulty == 2 ? 0.85f : 1.f)) * goalsParkMul(); T.waitTotal = T.countdown; T.warned = false;
        T.waitHold = 0;
        sfx(Sfx::Beeper, T.pos, 1.f, 0.7f); sfx(Sfx::Ding, T.pos, 1.f, 0.5f);
        gary(Line::Arrive, 0.1f);
        pop("STOP!", T.pos + v3(0, 5, 0), Color{255, 230, 60, 255}, 1.2f);
      }
      if (!hasStop && T.s >= world.dumpS - 1.f) { T.ap = Ap::Dump; }
      break;
    }
    case Ap::Park: {
      want = 0;
      if (!hasStop) { T.ap = Ap::Drive; break; }
      Lot& L = world.lots[stp->lot];
      // wait while the crew is busy loading
      bool loading = false, huge = false;         // huge: somebody is bringing a whole house
      for (const Player& p : pl) if (p.joined && p.seat == Seat::None && (p.held >= 0 || up.thing[p.idx] >= 0) && distXZ(p.pos, T.pos) < (upHuge(p) ? 26.f : 11.f)) { loading = true; huge |= upHuge(p); }
      float cdw = dt;
      if (loading && T.waitHold < (huge ? 35.f : 10.f)) { cdw = 0; T.waitHold += dt; }
      bool allDone = L.binsLeft == 0;
      if (allDone && !loading && T.countdown > 4.f) T.countdown = std::max(4.f, T.countdown - dt * 6.f);
      T.countdown -= cdw;
      if (T.countdown < 3.5f && !T.warned) {
        T.warned = true; honkTruck(-1); gary(Line::Leaving, 0.1f);
        pop("HONK HONK!", T.pos + v3(0, 5, 0), Color{255, 170, 60, 255}, 1.3f);
        sfx(Sfx::Beeper, T.pos, 1.3f, 0.8f);
      }
      if (T.countdown <= 0) {
        if (human > tune::LEASH_DIST) {
          T.countdown = 5.f; T.warned = false; gary(Line::Slow, 0.1f);
        } else {
          T.nextStop++; T.ap = Ap::Drive; T.warned = false;
          if (!L.served) { /* leaving bins behind is fine */ }
        }
      }
      break;
    }
    case Ap::Dump: {
      want = std::max(0.f, 3.f * (world.dumpS + 8.f - T.s) / 8.f);
      laneLat = 0;
      if (T.s > world.dumpS + 8.f || (T.s > world.dumpS && std::fabs(T.speed) < 0.3f)) {
        T.ap = Ap::Done; T.reachedDump = true;
        finish(Outcome::Win);
        gary(Line::Win, 0.1f);
        sfx(Sfx::Fanfare, T.pos, 1.f, 0.9f);
        fx(FxKind::Confetti, T.pos + v3(0, 4, 0), 100, v3(0, 8, 0));
        pop("SHIFT COMPLETE!", T.pos + v3(0, 5.5f, 0), Color{140, 255, 160, 255}, 2.f);
      }
      break;
    }
    case Ap::Done: want = 0; break;
  }

  // steering: pure pursuit
  V3 target;
  if (T.recoverT > 0) {
    T.recoverT -= dt;
    // reverse out with the wheel hard over
    want = -2.5f;
    T.steer = lerpf(T.steer, T.recoverSteer, dampT(8, dt));
  } else {
    float look = 6.5f + std::fabs(T.speed) * 0.8f;
    target = R.posAt(T.s + look, laneLat);
    float err = angDiff(T.yaw, yawFromDir(target.x - T.pos.x, target.z - T.pos.z));
    T.steer = lerpf(T.steer, clampf(-err * 2.2f, -1.f, 1.f), dampT(7.f, dt));
  }
  float accelA = want > T.speed ? 3.0f : 5.5f;
  if (T.fx[(int)TFx::Brakes] > 0 && want < T.speed) accelA = 0.4f;
  T.speed = approach(T.speed, want, accelA * dt);
  float sf = clampf(std::fabs(T.speed) / 2.5f, 0.f, 1.f);
  float dirSign = T.speed >= 0 ? 1.f : -1.f;
  T.yaw += -T.steer * tune::TRUCK_TURN * sf * dirSign * dt;
  T.tilt = lerpf(T.tilt, -T.steer * std::fabs(T.speed) / 10.f, dampT(5, dt));

  // stuck detection (moving requested, not moving)
  static const float tick = 1.0f;
  T.slideT += dt;
  if (T.slideT >= tick) {
    T.slideT = 0;
    float moved = distXZ(T.pos, T.stuckRef);
    T.stuckRef = T.pos;
    if (T.ap == Ap::Drive && want > 0.6f && moved < 0.35f && T.waitHold <= 0) {
      T.helpT += 1.f;
      if (T.helpT >= 4.f && T.recoverT <= 0) {
        T.recoverT = 1.8f; T.recoverSteer = rng.sign();
        pop("GARY WIGGLES FREE", T.pos + v3(0, 5, 0), Color{200, 200, 255, 255}, 1.f);
      }
      if (T.helpT >= 9.f) {
        // emergency tow-balloon: put the truck back on the road
        T.helpT = 0; T.recoverT = 0;
        T.pos = R.posAt(T.s + 3.f, laneLat); T.yaw = R.yawAt(T.s + 3.f); T.speed = 0;
        fx(FxKind::Ring, T.pos + v3(0, 2, 0), 4); fx(FxKind::Confetti, T.pos + v3(0, 3, 0), 30);
        sfx(Sfx::Sproing, T.pos, 1.f); pop("TOW BALLOON!", T.pos + v3(0, 5, 0), Color{255, 160, 255, 255}, 1.3f);
        gary(Line::Slow, 0.1f);
      }
    } else T.helpT = 0;
  }
}

void Game::updateTruck(float dt) {
  Truck& T = tr;
  if (T.exploded) return;
  if (zg.on) { T.speed = 0; T.vel = v3(); return; }      // GARY does not drive upside down
  if (goalsTruck(dt)) return;      // the dump gate's boot has the truck
  T.hornCd = std::max(0.f, T.hornCd - dt);
  T.squash *= std::exp(-6.f * dt);
  T.bulge = std::max(0.f, T.bulge - dt * 1.6f);
  T.bounce = std::max(0.f, T.bounce - dt);
  T.blink -= dt;
  T.nextBlink -= dt;
  if (T.nextBlink <= 0) { T.nextBlink = rng.range(2.f, 5.f); T.blink = 0.15f; }
  T.radioWhack = std::max(0.f, T.radioWhack - dt);
  // eyes follow the nearest player (or fire)
  {
    V3 tgt = T.pos; float bd = 1e9f;
    for (const Player& p : pl) if (p.joined && p.seat == Seat::None) { float d = distXZ(p.pos, T.pos); if (d < bd) { bd = d; tgt = p.pos; } }
    if (bd < 1e8f) { V3 l = toLocal(tgt, T.pos, T.yaw); T.eyeX = lerpf(T.eyeX, clampf(-l.x * 0.2f, -1.f, 1.f), dampT(6, dt)); T.eyeY = lerpf(T.eyeY, clampf(0.2f - bd * 0.01f, -1.f, 1.f), dampT(6, dt)); }
  }
  // slip gag: truck pirouettes
  if (T.fx[(int)TFx::Slip] > 0) { T.yaw += 7.f * dt * (T.fx[(int)TFx::Slip] / 1.6f); T.speed *= std::exp(-1.2f * dt); }
  // radio stuck on polka: the whole truck dances
  if (T.fx[(int)TFx::Polka] > 0) { T.bounce = std::max(T.bounce, 0.3f); }

  bool automatic = autoMode();
  // determine mode transitions when the driver changes
  if (T.lastDriver != T.driver) {
    // someone climbed in or out: re-evaluate parking
    if (T.driver < 0 || pl[T.driver].ctl == Ctl::Buddy) {
      if (T.ap == Ap::Done) T.ap = Ap::Done;
      else T.ap = Ap::Drive;
      T.helpT = 0; T.recoverT = 0;
    }
    T.lastDriver = T.driver;
  }
  if (T.driver >= 0 && pl[T.driver].ctl != Ctl::Buddy) {
    updateManualDrive(pl[T.driver], dt);
    T.s = world.route.project(T.pos, T.s);
    // passing the dump line in manual mode
    int nStops = (int)world.stops.size();
    while (T.nextStop < nStops && world.stops[T.nextStop].s + 9.f < T.s) T.nextStop++;
    if (T.s >= world.dumpS + 2.f && outcome == Outcome::Running) {
      T.ap = Ap::Done; T.reachedDump = true; finish(Outcome::Win); gary(Line::Win, 0.1f);
      sfx(Sfx::Fanfare, T.pos, 1.f, 0.9f); fx(FxKind::Confetti, T.pos + v3(0, 4, 0), 100, v3(0, 8, 0));
      pop("SHIFT COMPLETE!", T.pos + v3(0, 5.5f, 0), Color{140, 255, 160, 255}, 2.f);
    }
  } else if (cfg.practice) {
    T.speed = approach(T.speed, 0.f, 8.f * dt);
  } else if (automatic) {
    updateAutopilot(dt);
  }
  // integrate
  V3 fwd = fwdFromYaw(T.yaw);
  T.vel = fwd * T.speed;
  T.pos = T.pos + T.vel * dt;
  T.wheelSpin += T.speed * dt;
  st.distance += std::fabs(T.speed) * dt;
  // collisions with the world: three circles along the body
  T.bumpCd = std::max(0.f, T.bumpCd - dt);
  for (int pass = 0; pass < 2; pass++) {
    const float zs[3] = {2.6f, 0.f, -2.6f};
    for (float zc : zs) {
      V3 c = toWorld(v3(0, 0, zc), T.pos, T.yaw);
      V3 cc = c; V3 n;
      if (world.resolveCircle(cc, 1.5f, &n)) {
        T.pos.x += cc.x - c.x; T.pos.z += cc.z - c.z;
        float impact = std::fabs(T.speed);
        if (impact > 1.8f && T.bumpCd <= 0) {
          T.bumpCd = 0.6f;
          hurtTruck(impact * tune::COLLISION_DAMAGE * 0.55f, "bump", T.pos);
          st.truckBumps++;
          sfx(Sfx::Crash, T.pos, 0.9f + rng.f() * 0.3f, 1.f);
          pop(rng.chance(0.5f) ? "CRASH!" : "KER-BLAM!", T.pos + v3(0, 4, 0), Color{255, 200, 60, 255}, 1.4f);
          fx(FxKind::Dust, c, 10); fx(FxKind::Star, T.pos + v3(0, 3, 0), 6);
          T.speed *= -0.25f; beat(22);
          T.eyeSpin = 1.f;
        } else T.speed *= 0.9f;
      }
    }
  }
  // exhaust puffs
  if (std::fabs(T.speed) > 0.3f || T.ap != Ap::Park) {
    if (rng.chance(dt * (2.f + std::fabs(T.speed)))) fx(FxKind::Smoke, truckLocal(v3(-1.0f, 0.6f, -3.9f)), 1, v3(0, 1, 0), Color{140, 140, 150, 255}, 0.6f);
  }
  // truck sprite beeper in reverse
  if (T.speed < -0.5f) { T.beepT -= dt; if (T.beepT <= 0) { T.beepT = 0.7f; sfx(Sfx::Beeper, T.pos, 1.f, 0.35f); } }
  // heads-up for waiting players when the truck first parks handled in autopilot
  // random hiccup/sneeze/burp idle gags (truck is a character)
  T.gasCd -= dt;
}

}  // namespace cc
