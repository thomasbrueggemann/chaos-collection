// Seagull Bay: the sea is wet. Wading, swimming, the current that sweeps you along a bit, splash fights and the dolphin taxi (see beach.hpp).
#include "sim/game.hpp"

namespace cc {

static const Color kSea{120, 220, 255, 255};
static V3 landwardAt(const Game& g, float s) { return rightOf(g.world.route.yawAt(s)) * (float)(-g.world.seaSide); }

float beachSink(const Game& g, V3 p) {
  if (g.world.place != Place::Beach || g.world.seaSide == 0) return 0.f;
  const float out = beachSeaLat(g, p) - g.world.seaLat;
  if (out <= 0.2f) return 0.f;
  return SWIM_DEEP * smooth((out - 0.2f) / 4.2f);      // up to the knees after a metre and a half, out of your depth after about two and a half
}

V3 beachCurrent(const Game& g, V3 p) {
  const BeachSim& b = g.plc.beach;
  float s; const float out = beachSeaLat(g, p, &s) - g.world.seaLat;
  const V3 land = landwardAt(g, s), along = fwdFromYaw(g.world.route.yawAt(s));
  const float depth = smooth(out / 3.5f);
  float a = 1.35f * std::sin(b.t * 0.13f + s * 0.021f);                       // the drift along the beach turns round now and then
  a += a < 0 ? -0.35f : 0.35f;
  float o = out < 9.f ? 1.05f : lerpf(1.05f, -0.6f, sat((out - 9.f) / 4.f)) - 4.2f * sat((out - 13.f) / 4.f);  // gently out to sea; far out it lets go, then turns you round
  const float set = std::max(0.f, std::sin(b.t * 0.95f - out * 0.16f));       // a set of small waves every 6-7 s gives a push home
  o -= 2.3f * set * set * set;
  V3 c = along * (a * depth) - land * (o * depth);
  if (b.phase == 2 && s > b.s0 && s < b.s1) c = c + land * 8.5f;              // the big one: surf's up
  else if (b.phase == 4 && s > b.s0 && s < b.s1) c = c - land * 0.8f;
  return c;
}

void beachEnterSea(Game& g, Player& p, float splash) {
  BeachSim& b = g.plc.beach;
  if (p.held >= 0) g.dropHeld(p, true);                                       // it floats back to the beach by itself
  if (g.up.thing[p.idx & 1] >= 0) g.uprootDrop(p);
  p.charging = false; p.sprayT = 0;
  if (p.burn > 0 || p.st == PState::Burn) { p.burn = 0; g.fx(FxKind::Smoke, p.pos + v3(0, 1, 0), 8); g.sfx(Sfx::Extinguish, p.pos, 1.f, 0.7f); g.pop("PFFSSH!", p.pos + v3(0, 2.4f, 0), kSea, 1.f); }
  p.st = PState::Swim; p.stT = 0; p.pos.y = 0; p.vel.y = 0; p.vel = p.vel * 0.5f; p.catchupT = 0;
  p.soak = 6.f; p.squash = 0.35f * splash;
  b.dolphin[p.idx & 1].idle = 0;
  if (p.splashCd <= 0) {
    p.splashCd = 2.f; b.swims++;
    g.sfx(Sfx::Splash, p.pos, 1.1f - 0.4f * splash, 0.5f + 0.5f * splash);
    g.fx(FxKind::Water, p.pos + v3(0, 0.3f, 0), 8.f + 26.f * splash, v3(0, 2.f + 3.5f * splash, 0), Color{190, 232, 255, 255}); g.fx(FxKind::Foam, p.pos + v3(0, 0.05f, 0), 6);
    if (splash > 0.7f) { g.pop("SPLASH!", p.pos + v3(0, 2.2f, 0), kSea, 1.5f); g.doShake(0.15f); }
    g.beat(24);
    if (p.ctl == Ctl::Human && b.t > b.gillsT && g.garyCd <= 0.f) {
      static const char* k[] = {"Swimming? On the clock?!", "Mind the current! It's got opinions.", "I'd join you, but I'd rust.", "Paddle, paddle! The bins are THIS way."};
      b.gillsT = b.t + 45.f; g.say(100, k[b.rng.i(4)], 3.2f, true); g.garyCd = 3.f;
    }
  }
}

static void goAshore(Game& g, Player& p, float hop) {
  p.st = PState::Walk; p.stT = 0; p.sink = 0; p.squash = -0.35f; p.soak = 5.f;
  g.sfx(Sfx::Squelch, p.pos, 1.3f, 0.4f); g.fx(FxKind::Water, p.pos + v3(0, 0.9f, 0), 8, v3(0, 1.5f, 0));
  if (hop > 0) g.pop("BACK ON DRY LAND!", p.pos + v3(0, 2.5f, 0), kSea, 1.1f);
}

void beachSwim(Game& g, Player& p, const PadFrame& in, float dt) {
  BeachSim& b = g.plc.beach;
  BeachDolphin& d = b.dolphin[p.idx & 1];
  const CharDef& cd = charDef(p.ch);
  p.stT += dt; p.pos.y = 0; p.soak = 5.f; p.burn = 0; p.dizzy = 0;
  V3 dir = fwdFromYaw(p.camYaw) * in.sy + rightOf(p.camYaw) * in.sx;
  const float mag = std::min(1.f, std::hypot(in.sx, in.sy));
  if (lenXZ(dir) > 0.01f) dir = normXZ(dir);
  const bool riding = d.state == 2;
  if (riding) p.vel = v3();
  else {
    const float spd = (in.z ? 4.1f : 3.1f) * (0.5f + 0.5f * cd.speed) * (p.kid ? 1.1f : 1.f);
    V3 dv = dir * (spd * mag) - flat(p.vel); const float l = lenXZ(dv), mx = 9.f * dt;   // water: slow to start, slow to stop
    if (l > mx) dv = dv * (mx / l);
    p.vel = flat(p.vel) + dv;
    if (g.pressed(p, Btn::Z) && p.diveCd <= 0 && mag > 0.3f) {                 // one strong stroke
      p.diveCd = 0.8f; p.vel = dir * 7.2f; p.squash = -0.4f;
      g.sfx(Sfx::Splash, p.pos, 1.5f, 0.4f); g.fx(FxKind::Water, p.pos - dir * 0.6f + v3(0, 0.2f, 0), 9, dir * -3.f + v3(0, 2.5f, 0));
    }
    const V3 cur = beachCurrent(g, p.pos);
    p.pos = p.pos + (p.vel + cur) * dt;
    if (lenXZ(cur) > 6.f && p.splashCd <= 0) { p.splashCd = 3.f; g.pop("SURF'S UP!", p.pos + v3(0, 2.4f, 0), kSea, 1.5f); g.sfx(Sfx::Cheer, p.pos, 1.2f, 0.5f); g.fx(FxKind::Foam, p.pos, 12, v3(0, 1, 0)); }
    p.walkPh += dt * (2.2f + lenXZ(p.vel) * 1.9f);
    if (mag > 0.2f) { p.yaw = lerpAngle(p.yaw, yawFromDir(dir.x, dir.z), dampT(7.f, dt)); if (b.rng.chance(dt * 5.f)) g.fx(FxKind::Water, p.pos + dir * 0.7f + v3(0, 0.15f, 0), 2, v3(0, 1.4f, 0)); }
  }
  p.speedVis = lerpf(p.speedVis, lenXZ(p.vel), dampT(8.f, dt));
  p.visYaw = lerpAngle(p.visYaw, p.yaw, dampT(12.f, dt));
  // splash fight! harmless, and it puts fires out
  if ((g.pressed(p, Btn::B) || g.pressed(p, Btn::R) || g.pressed(p, Btn::A)) && p.bonkCd <= 0) {
    p.bonkCd = 0.45f; p.swing = 0.8f;
    const V3 f = fwdFromYaw(p.yaw);
    g.sfx(Sfx::Splash, p.pos, 1.3f + b.rng.f() * 0.3f, 0.6f);
    g.fx(FxKind::Water, p.pos + f * 0.8f + v3(0, 0.4f, 0), 16, f * 5.5f + v3(0, 3.f, 0), Color{190, 232, 255, 255});
    Player& q = g.pl[1 - p.idx]; const V3 to = q.pos - p.pos;
    if (q.joined && q.seat == Seat::None && lenXZ(to) < 4.2f && (lenXZ(to) < 1.f || Vector3DotProduct(normXZ(to), f) > 0.3f)) {
      q.soak = 4.f; g.wobble(q, normXZ(to) * 6.f); q.flinch = 0.6f; g.pop("SPLASHED!", q.pos + v3(0, 2.3f, 0), kSea, 1.1f); g.beat(19);
    }
  }
  if (g.pressed(p, Btn::CU) && p.hornCd <= 0) { p.hornCd = 0.6f; p.tauntT = 0.8f; g.sfx((Sfx)((int)Sfx::Voice1 + cd.voice), p.pos, cd.pitch * 1.3f, 0.9f); g.pop("BLUB BLUB!", p.pos + v3(0, 2.2f, 0), kSea, 1.f); g.fx(FxKind::Bubble, p.pos + v3(0, 0.4f, 0), 6); }
  if (g.pressed(p, Btn::CD) && p.fartCd <= 0) { p.fartCd = 1.f; g.sfx(Sfx::FartB, p.pos, 1.6f, 0.7f); g.fx(FxKind::Bubble, p.pos + v3(0, 0.1f, 0), 14, v3(0, 1.4f, 0)); g.pop("BLOOP!", p.pos + v3(0, 2.f, 0), Color{170, 230, 90, 255}, 0.9f); }
  if (!riding && beachSink(g, p.pos) < SWIM_OUT) { goAshore(g, p, 0.f); return; }

  // ---- the dolphin: far out, or just drifting for a while ----
  d.idle = mag > 0.2f ? std::max(0.f, d.idle - dt * 2.f) : d.idle + dt;
  float s; const float out = beachSeaLat(g, p.pos, &s) - g.world.seaLat;
  const V3 land = landwardAt(g, s);
  if ((d.state == 0 || (d.state == 3 && d.t > 2.5f)) && (out > SWIM_EDGE || d.idle > 9.f)) {
    d.state = 1; d.t = 0; d.pos = p.pos - land * 9.f; d.yaw = yawFromDir(land.x, land.z);
    g.pop("EEE-EE-EEE?", p.pos + v3(0, 2.6f, 0), kSea, 1.2f); g.sfx(Sfx::Whale, p.pos, 2.4f, 0.8f); g.sfx(Sfx::Squeak, p.pos, 1.7f, 0.6f);
  }
  if (d.state == 1) {
    d.pos = Vector3Lerp(d.pos, p.pos, dampT(5.f, dt));
    if (d.t > 1.3f) { d.state = 2; d.t = 0; b.rides++; g.pop("DOLPHIN TAXI!", p.pos + v3(0, 3.f, 0), Color{255, 240, 120, 255}, 1.6f); g.sfx(Sfx::Splash, p.pos, 0.9f, 0.9f); g.sfx(Sfx::Fanfare, p.pos, 1.5f, 0.4f); g.beat(39); }
  } else if (d.state == 2) {
    p.pos = p.pos + land * (std::min(1.f, d.t * 1.5f) * 7.5f * dt);
    d.pos = p.pos; d.yaw = yawFromDir(land.x, land.z); p.yaw = d.yaw;
    if (b.rng.chance(dt * 14.f)) g.fx(FxKind::Water, p.pos - land * 1.2f + v3(0, 0.2f, 0), 4, land * -2.f + v3(0, 2.5f, 0));
    if (out < 2.2f) { d.state = 3; d.t = 0; d.idle = 0; p.pos = p.pos + land * 1.2f; p.vel = land * 3.f; goAshore(g, p, 1.f); g.sfx(Sfx::Whale, p.pos, 2.6f, 0.7f); }
  }
}

PadFrame beachSwimAI(Game& g, Player& p) {
  PadFrame f; float s; beachSeaLat(g, p.pos, &s);
  const V3 dir = landwardAt(g, s), r = rightOf(p.camYaw), fw = fwdFromYaw(p.camYaw);
  f.sx = clampf(dir.x * r.x + dir.z * r.z, -1.f, 1.f); f.sy = clampf(dir.x * fw.x + dir.z * fw.z, -1.f, 1.f);
  f.z = std::fmod(g.t, 1.f) < 0.5f;
  return f;
}

void beachSwimUpdate(Game& g, float dt) {
  BeachSim& b = g.plc.beach;
  const World& w = g.world;
  for (int i = 0; i < 2; i++) {
    BeachDolphin& d = b.dolphin[i]; const Player& p = g.pl[i];
    if (d.state == 0) continue;
    d.t += dt;
    if (d.state < 3 && p.st != PState::Swim) { d.state = 3; d.t = 0; }        // swam back alone, or was picked up by something else
    if (d.state == 3) {                                                        // off it goes, with a jump
      float s; beachSeaLat(g, d.pos, &s); const V3 out = landwardAt(g, s) * -1.f;
      d.yaw = lerpAngle(d.yaw, yawFromDir(out.x, out.z), dampT(4.f, dt)); d.pos = d.pos + out * (6.5f * dt);
      d.leap = d.t > 1.2f && d.t < 2.4f ? std::sin((d.t - 1.2f) / 1.2f * PI_F) : 0.f;
      if (d.t - dt < 2.4f && d.t >= 2.4f) { g.sfx(Sfx::Splash, d.pos, 1.2f, 0.6f); g.fx(FxKind::Water, d.pos, 14, v3(0, 3, 0)); }
      if (d.t > 5.f) d = BeachDolphin{};
    }
  }
  // wading: little splashes round the legs
  for (Player& p : g.pl) if (p.joined && p.st == PState::Walk && p.sink > 0.05f && lenXZ(p.vel) > 1.f) {
    p.soak = std::max(p.soak, 1.5f);
    if (b.rng.chance(dt * 10.f)) g.fx(FxKind::Water, p.pos + v3(0, 0.1f, 0), 2, v3(0, 1.6f, 0) + p.vel * 0.15f);
    if ((b.puffT[p.idx & 1] += dt) > 0.42f) { b.puffT[p.idx & 1] = 0; g.sfx(Sfx::Splash, p.pos, 1.7f + b.rng.f() * 0.4f, 0.16f); }
  }
  // neighbours stop at the water's edge (and shake their fists), and the truck cannot swim either
  auto keepAshore = [&](V3& at, float edge) {
    float s; const float L = beachSeaLat(g, at, &s); if (L <= w.seaLat + edge) return false;
    const float y = at.y; at = w.route.posAt(s, (float)w.seaSide * (w.seaLat + edge)); at.y = y; return true;
  };
  for (Resident& r : g.res) keepAshore(r.pos, 0.3f);
  if (keepAshore(g.tr.pos, -3.f)) {
    g.tr.speed *= std::exp(-4.f * dt);
    if (g.garyCd <= 0.f) { g.garyCd = 5.f; g.say(100, "That's the SEA! I can't swim!", 3.f, true); }
  }
}

}  // namespace cc
