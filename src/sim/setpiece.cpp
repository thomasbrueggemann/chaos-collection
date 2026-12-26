// Set pieces: big, visible, chain-reacting moments (docs/DESIGN.md "More fun and chaos in play").
// Every one is build-up -> blow-up -> silly aftermath that stays on the street. They share a few general rules instead of scripts:
//   foam is slippery and puts fires out, bouncy things launch what lands on them, light things float in helium,
//   fire pops anything inflated, honks call big animals, a full truck burps everything it ate back out.
// They use their own random stream (spRng) so the rest of the shift plays exactly as before.
#include "sim/game.hpp"
#include <cstdlib>
#include <cstdio>

namespace cc {

static const Color kYel{255, 230, 60, 255}, kWhite{255, 255, 255, 255}, kPink{255, 140, 200, 255}, kSky{130, 210, 255, 255};

// ------------------------------------------------------------------------------------------------------------- helpers
static V3 crewCenter(const Game& g) {
  V3 c{}; int n = 0;
  for (const Player& p : g.pl) if (p.joined && p.seat == Seat::None) { c = c + p.pos; n++; }
  if (n == 0) return g.tr.pos;
  return c * (1.f / n);
}
static V3 lerp3(V3 a, V3 b, float u) { return V3{a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u}; }
// the big rolling things (duck, van) swing round and come back when they have run past the crew, so the joke lasts: returns true on a turn
static bool turnAround(Game& g, Big& b, float dt, float reach, const char* line) {
  V3 cc = crewCenter(g);
  float cs = g.world.route.project(cc, b.s);
  b.vel.x = b.vel.x + clampf((b.ds < 0 ? PI_F : 0.f) - b.vel.x, -5.f * dt, 5.f * dt);          // heading follows direction of travel
  if ((b.s - cs) * b.ds > 0 && std::fabs(b.s - cs) > reach && b.hitCd[1] <= 0 && b.t < 30.f) {
    b.ds = -b.ds; b.hitCd[1] = 3.f;
    g.pop(line, b.pos + v3(0, 5.5f, 0), Color{255, 225, 70, 255}, 1.3f);
    return true;
  }
  return false;
}
static float clampS(const Game& g, float s) { return std::clamp(s, 6.f, g.world.route.length - 6.f); }

static Big& addBig(Game& g, BigKind k) {
  Big b; b.alive = true; b.k = k;
  for (Big& e : g.bigs) if (!e.alive) { e = b; return e; }
  // the vector never reallocates (references into it are held while new ones are added): capacity is reserved in init
  if (g.bigs.size() >= g.bigs.capacity()) { static Big dummy; dummy = b; dummy.alive = false; return dummy; }
  g.bigs.push_back(b);
  return g.bigs.back();
}
static Zone& addZone(Game& g, ZoneKind k, V3 pos, float r, float life) {
  Zone z; z.alive = true; z.k = k; z.pos = pos; z.pos.y = 0; z.r = r; z.life = life; z.seed = g.spRng.i(100000);
  for (Zone& e : g.zones) if (!e.alive) { e = z; return e; }
  if (g.zones.size() >= g.zones.capacity()) { static Zone dummy; dummy = z; dummy.alive = false; return dummy; }
  g.zones.push_back(z);
  return g.zones.back();
}

float Game::slipAt(V3 p) const {
  float m = 0;
  m = std::max(m, placeSlip(p));
  if (goals.twist == (int)Twist::Butter && goals.on && distXZ(p, tr.pos) < 90.f && std::fabs(world.route.latOf(p, world.route.project(p, tr.s))) < 6.f) m = 0.55f;   // BUTTER STREET
  for (const Zone& z : zones) {
    if (!z.alive || (z.k != ZoneKind::Foam && z.k != ZoneKind::Goo)) continue;
    float rr = z.r * std::min(1.f, z.grow);
    if (distXZ(z.pos, p) < rr) m = std::max(m, (z.k == ZoneKind::Goo ? 0.7f : 0.9f) * clampf((z.life - z.age) / 2.f, 0.f, 1.f));
  }
  return m;
}

void Game::spFoamAt(V3 at, float r, float life, bool wet) {
  // overlapping foam merges: grow an existing patch instead of stacking dozens
  for (Zone& z : zones) if (z.alive && z.k == ZoneKind::Foam && distXZ(z.pos, at) < z.r * 0.6f && z.age < z.life - 3.f) { z.life = std::max(z.life, z.age + life); z.r = std::min(4.5f, z.r + 0.25f); z.wet = z.wet || wet; return; }
  int n = 0; for (const Zone& z : zones) if (z.alive) n++;
  if (n > 40) return;
  addZone(*this, ZoneKind::Foam, at, r, life).wet = wet;
}

void Game::spBlast(V3 at, float radius) {
  for (Big& b : bigs) {
    if (!b.alive || b.k != BigKind::Duck || b.state >= 4) continue;
    if (distXZ(b.pos, at) < radius + b.r) { b.hp = 0; b.state = 4; b.t = 0; b.aux = 0; }
  }
}

bool Game::spHonked(V3 at) {
  bool any = false;
  for (Big& b : bigs) {
    if (!b.alive || b.k != BigKind::Duck || b.state != 1) continue;
    if (distXZ(b.pos, at) < 34.f) { b.aux2 = 3.5f; any = true; sfx(Sfx::Squeak, b.pos, 0.55f, 1.f); pop("SQUEEEAK?", b.pos + v3(0, b.h + 1.8f, 0), kYel, 1.2f); }
  }
  return any;
}

// ------------------------------------------------------------------------------------------------------------- zones
bool Game::spLandBounce(Player& p) {
  for (Zone& z : zones) {
    if (!z.alive || z.k != ZoneKind::Trampoline || z.age < 1.0f) continue;
    if (distXZ(z.pos, p.pos) > z.r * 0.95f) continue;
    p.bounces++;
    z.bounce = 0.0001f;
    if (p.bounces <= 3) {
      float up = 13.f + p.bounces * 3.2f;
      V3 flat = V3{p.vel.x * 0.5f, 0, p.vel.z * 0.5f};
      float T = 2.f * up / gravity();
      if (p.bounces == 3) {   // the big one: aimed at the truck's back, because that is where the work is
        V3 tgt = hopperPos() + fwdFromYaw(tr.yaw) * -1.8f; tgt = tgt + tr.vel * T;
        if (distXZ(tgt, p.pos) < 20.f) flat = V3{(tgt.x - p.pos.x) / T, 0, (tgt.z - p.pos.z) / T};
        pop("WHEEEEE!", p.pos + v3(0, 3.f, 0), kYel, 1.5f);
      }
      p.vel = flat + v3(0, up, 0); p.st = PState::Fly; p.stT = 0; p.squash = -0.6f; p.pos.y = 0.05f;
      sfx(Sfx::Sproing, p.pos, 0.8f + p.bounces * 0.2f, 1.f);
      fx(FxKind::Ring, p.pos + v3(0, 0.1f, 0), 3, v3(), kWhite);
      return true;
    }
    p.bounces = 0;
    { bool fl = fallForce; fallForce = true; tumble(p, 0.7f, V3{p.vel.x * 0.3f, 0, p.vel.z * 0.3f}); fallForce = fl; }   // soft landing
    return true;
  }
  p.bounces = 0;
  return false;
}

void Game::updateZones(float dt) {
  // wind pushes foam around
  float wmag = std::sqrt(windX * windX + windZ * windZ);
  for (Zone& z : zones) {
    if (!z.alive) continue;
    z.age += dt; z.bounce = z.bounce > 0 ? z.bounce + dt : 0.f;
    if (z.bounce > 1.2f) z.bounce = 0;
    if (z.age > z.life) { z.alive = false; continue; }
    if (z.k == ZoneKind::Foam) {
      z.grow = std::min(1.f, z.age / 1.1f);
      if (wmag > 3.f) { z.pos.x += windX * 0.08f * dt; z.pos.z += windZ * 0.08f * dt; }
      float rr = z.r * z.grow;
      // foam puts fires out: things, people and the truck
      if (z.wet) for (Item& it : items) if (it.alive && it.fire > 0 && distXZ(it.pos, z.pos) < rr) { it.fire = 0; fx(FxKind::Smoke, it.pos + v3(0, 0.6f, 0), 4); sfx(Sfx::Extinguish, it.pos, 1.4f, 0.4f); st.extinguished++; }
      if (z.wet) for (Player& p : pl) if (p.joined && p.burn > 0 && distXZ(p.pos, z.pos) < rr) { p.burn = 0; if (p.st == PState::Burn) { p.st = PState::Walk; p.stT = 0; } p.soak = 3.f; fx(FxKind::Smoke, p.pos + v3(0, 1, 0), 6); pop("PFFFSH!", p.pos + v3(0, 2.4f, 0), kSky, 1.f); }
      // bubbles
      if (spRng.chance(dt * 6.f * z.grow)) fx(FxKind::Bubble, z.pos + v3(spRng.range(-rr, rr) * 0.7f, 0.5f, spRng.range(-rr, rr) * 0.7f), 1, v3(0, 1.2f, 0), kWhite, 0.8f);
      if (spRng.chance(dt * 1.2f)) sfx(Sfx::Pop, z.pos, 1.f + spRng.f(), 0.25f);
    } else if (z.k == ZoneKind::Goo) {
      z.grow = std::min(1.f, z.age / 0.25f);
    } else if (z.k == ZoneKind::Trampoline) {
      z.grow = std::min(1.f, z.age / 1.0f);
      if (z.age < 1.0f) {
        if (z.age + dt >= 1.0f) {   // it lands
          sfx(Sfx::Sproing, z.pos, 0.6f, 1.f); sfx(Sfx::Crash, z.pos, 0.7f, 0.8f); pop("BOING!", z.pos + v3(0, 3.f, 0), kYel, 1.6f); doShake(0.5f);
          fx(FxKind::Dust, z.pos, 24, v3(0, 2, 0)); z.bounce = 0.0001f;
          for (Player& p : pl) if (p.joined && p.seat == Seat::None && distXZ(p.pos, z.pos) < z.r + 0.5f && p.st == PState::Walk) { fallForce = true; launchPlayer(p, flat(p.vel) * 0.4f + normXZ(p.pos - z.pos) * 4.f + v3(0, 12, 0), 0); fallForce = false; p.bounces = 1; }
        }
        continue;
      }
      float rr = z.r * 0.93f;
      // people who walk onto it
      for (Player& p : pl) {
        p.bounceCd = std::max(0.f, p.bounceCd - dt);
        if (!p.joined || p.seat != Seat::None || p.bounceCd > 0 || p.pos.y > 0.35f) continue;
        if (distXZ(p.pos, z.pos) > rr) continue;
        if (p.st != PState::Walk && p.st != PState::Dive && p.st != PState::Tumble) continue;
        p.bounces = 0; p.bounceCd = 0.5f;
        fallForce = true; launchPlayer(p, flat(p.vel) * 0.6f + v3(0, 14.f, 0), 0); fallForce = false;
        p.bounces = 1; z.bounce = 0.0001f;
        sfx(Sfx::Sproing, p.pos, 1.f, 1.f); pop("BOING!", p.pos + v3(0, 2.6f, 0), kYel, 1.2f);
      }
      // things that land or lie on it
      for (int i = 0; i < (int)items.size(); i++) {
        Item& it = items[i];
        if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.pinned >= 0 || it.st == IState::Stolen) continue;
        if (distXZ(it.pos, z.pos) > rr || it.pos.y > 0.7f || it.vel.y > 2.f) continue;
        const ItemDef& d = itemDef(it.id);
        if (d.flags & F_HEAVY) continue;
        // aimed at the hopper when it is close: the trampoline is a catapult
        V3 tgt = hopperMouth();
        float T = 1.55f; tgt = tgt + tr.vel * T;
        V3 dl = tgt - it.pos;
        bool aim = lenXZ(dl) < 20.f && lenXZ(dl) > 3.f && !it.junk && it.id != ItemId::BinEmpty;
        if (aim) {
          it.vel = V3{dl.x / T, (dl.y + 0.5f * gravity() * T * T) / T, dl.z / T};
          it.forceFeed = true; it.feedTarget = tgt; it.thrownBy = -1; it.thrownT = 1.2f; it.airT = 0;
          pop("SPROING-SHOT!", it.pos + v3(0, 2.f, 0), kYel, 1.2f);
        } else it.vel = V3{it.vel.x * 0.5f + spRng.range(-1.5f, 1.5f), 12.f + spRng.f() * 3.f, it.vel.z * 0.5f + spRng.range(-1.5f, 1.5f)};
        it.st = IState::Fly; it.spinP = spRng.range(-7, 7); it.spinR = spRng.range(-5, 5); it.squash = 0.6f;
        z.bounce = 0.0001f;
        sfx(Sfx::Sproing, it.pos, 1.2f + spRng.f() * 0.4f, 0.9f);
      }
      if (z.age > z.life - 3.f && spRng.chance(dt * 5.f)) { fx(FxKind::Gas, z.pos + v3(spRng.range(-2.f, 2.f), 0.4f, spRng.range(-2.f, 2.f)), 1, v3(0, 1, 0), kWhite); }
    }
  }
}

// ------------------------------------------------------------------------------------------------------------- bigs
static void bumpThings(Game& g, Big& b, float power, bool soft) {
  Player* hurt = nullptr; (void)hurt;
  for (Player& p : g.pl) {
    if (!p.joined || p.seat != Seat::None || p.st == PState::Slurp || p.st == PState::Cab) continue;
    float d = distXZ(p.pos, b.pos);
    if (d < b.r + 0.6f && p.pos.y < b.h && b.hitCd[p.idx] <= 0 && p.st != PState::Fly) {
      V3 n = d > 0.01f ? normXZ(p.pos - b.pos) : v3(1, 0, 0);
      b.hitCd[p.idx] = 1.1f;
      g.launchPlayer(p, n * (4.f + power * 0.6f) + v3(0, 9.f + power * 0.5f, 0), 0, true);
      g.pop(soft ? "BOING!" : "BONK!", p.pos + v3(0, 2.6f, 0), kYel, 1.3f);
      g.sfx(Sfx::Boing, p.pos, 0.9f, 1.f); b.squash = 0.5f; g.beat(20);
    }
  }
  for (Item& it : g.items) {
    if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.pinned >= 0 || it.st == IState::Stolen) continue;
    if (distXZ(it.pos, b.pos) < b.r + itemDef(it.id).r && it.pos.y < b.h && it.grabbedCd <= 0) {
      const ItemDef& d = itemDef(it.id);
      V3 n = normXZ(it.pos - b.pos);
      float k = (d.flags & F_HEAVY) ? 0.5f : 1.f;
      it.vel = n * (4.f + power * 0.7f) * k + v3(0, (8.f + power * 0.8f) * k, 0);
      it.st = IState::Fly; it.spinP = g.spRng.range(-8, 8); it.spinR = g.spRng.range(-5, 5); it.grabbedCd = 0.5f;
      g.sfx(Sfx::Boing, it.pos, 1.1f + g.spRng.f() * 0.4f, 0.8f);
      b.squash = std::max(b.squash, 0.3f);
    }
  }
  for (Resident& r : g.res) {
    if (distXZ(r.pos, b.pos) < b.r + 5.f && (r.st == ResState::Idle || r.st == ResState::Startled || r.st == ResState::Sleep) && r.cd <= 0) {
      r.st = ResState::Cheer; r.t = 3.f; r.cd = 4.f;
      if (g.spRng.chance(0.4f)) g.say(200 + (int)(&r - g.res.data()), b.k == BigKind::Duck ? "DUCK!!" : "WHAT IS THAT?!", 2.2f);
    }
  }
}

void Game::updateBigs(float dt) {
  for (Big& b : bigs) {
    if (!b.alive) continue;
    b.t += dt; b.squash = std::max(0.f, b.squash - dt * 3.f);
    for (float& c : b.hitCd) c = std::max(0.f, c - dt);
    b.aux2 = std::max(0.f, b.aux2 - dt);
    const Route& R = world.route;
    switch (b.k) {
      case BigKind::Duck: {
        b.r = b.state == 5 ? 3.2f : 2.9f; b.h = 4.6f;
        if (b.state == 1) {            // rolling down the street: hop, squeak, weave
          float spd = b.ds * (b.aux2 > 0 ? 1.4f : 1.f);
          b.s += spd * dt;
          float hop = std::fabs(std::sin(b.t * 3.3f));
          float prevHop = std::fabs(std::sin((b.t - dt) * 3.3f));
          b.lat = clampf(b.aux + std::sin(b.t * 0.8f) * 2.4f, -3.4f, 3.4f);
          b.pos = R.posAt(clampS(*this, b.s), b.lat);
          b.pos.y = hop * (b.aux2 > 0 ? 1.9f : 1.1f);
          b.yaw = R.yawAt(b.s) + b.vel.x;
          if (turnAround(*this, b, dt, 30.f, "U-TURN!")) sfx(Sfx::Squeak, b.pos, 0.7f, 0.9f);
          if (hop < 0.12f && prevHop > hop && b.t > 0.4f && std::fmod(b.t, 0.95f) < dt * 1.5f) {
            sfx(Sfx::Squeak, b.pos, 0.45f + spRng.f() * 0.15f, 0.9f); b.squash = 0.7f;
            fx(FxKind::Dust, b.pos, 10, v3(0, 1.5f, 0)); if (nearestPlayerDist(b.pos) < 22.f) doShake(0.18f);
          }
          bumpThings(*this, b, 3.f, true);
          // the truck: a big squishy bounce for both
          if (distXZ(b.pos, tr.pos) < b.r + 3.0f && b.hitCd[0] <= 0 && b.hitCd[1] <= 0 && b.aux > -50.f) {
            b.hitCd[0] = b.hitCd[1] = 1.0f;
            b.ds = -b.ds * 0.8f; if (std::fabs(b.ds) < 2.6f) b.ds = b.ds < 0 ? -2.6f : 2.6f;
            b.squash = 1.f; tr.squash = std::min(1.f, tr.squash + 0.5f); tr.bounce = 1.f; tr.bulge = 1.f; tr.hornT = 0.4f;
            sfx(Sfx::Squeak, b.pos, 0.9f, 1.f); sfx(Sfx::Boing, tr.pos, 0.7f, 1.f); doShake(0.5f);
            pop("SQUEEEEK!", tr.pos + v3(0, 4.2f, 0), kYel, 1.5f); beat(20);
            if (garyCd <= 0) gary(Line::Honk, 3.f);
          }
          // fire pops it
          for (const Item& it : items) if (it.alive && it.fire > 0.1f && distXZ(it.pos, b.pos) < b.r + 1.4f && it.pos.y < b.h) { b.hp = 0; b.state = 4; b.t = 0; b.aux = 0; break; }
          if (tr.fire > 0.5f && distXZ(tr.pos, b.pos) < b.r + 3.4f) { b.hp = 0; b.state = 4; b.t = 0; b.aux = 0; }
          // foam: slides faster
          if (slipAt(b.pos) > 0.3f) { b.ds *= 1.0f + dt * 0.5f; b.ds = clampf(b.ds, -8.f, 8.f); }
          // a trampoline sends it into orbit
          for (Zone& z : zones) if (z.alive && z.k == ZoneKind::Trampoline && z.age > 1.f && distXZ(z.pos, b.pos) < z.r) {
            b.state = 2; b.t = 0; b.vel = V3{b.ds < 0 ? -2.f : 2.f, 20.f, 0} ; b.vel = rotY(b.vel, b.yaw);
            z.bounce = 0.0001f; sfx(Sfx::Sproing, b.pos, 0.4f, 1.f); pop("DUCK-OFF!", b.pos + v3(0, 6.f, 0), kYel, 1.6f); beat(20);
          }
          if (b.t > 34.f || b.s < tr.s - 55.f || b.s > R.length - 8.f) b.state = 3;   // wanders off
        } else if (b.state == 2) {      // airborne after a trampoline
          b.vel.y -= gravity() * 0.5f * dt; b.pos = b.pos + b.vel * dt; b.yaw += dt * 3.f;
          if (b.pos.y <= 0) { b.pos.y = 0; b.state = 1; b.t = 0.5f; b.vel = v3(b.ds < 0 ? PI_F : 0.f, 0, 0); doShake(0.8f); sfx(Sfx::Crash, b.pos, 0.6f, 1.f); fx(FxKind::Dust, b.pos, 24, v3(0, 3, 0)); b.squash = 1.f; b.s = R.project(b.pos, b.s); b.aux = b.lat = R.latOf(b.pos, b.s); }
        } else if (b.state == 3) {      // leaving: shrinks away round the corner of the world
          b.s += (b.ds < 0 ? -1.f : 1.f) * 5.f * dt; b.pos = R.posAt(clampS(*this, b.s), b.lat); b.pos.y = std::fabs(std::sin(b.t * 3.3f)) * 0.8f;
          if (b.t > 40.f || nearestPlayerDist(b.pos) > 60.f) b.alive = false;
        } else if (b.state == 4) {      // popped: a deflating rocket, loops and raspberries
          b.aux += dt;
          if (b.aux < dt * 1.5f) { b.vel = v3(); sfx(Sfx::FartC, b.pos, 0.55f, 1.f); sfx(Sfx::Whoosh, b.pos, 0.6f, 1.f); pop("PFFFFFFFT!", b.pos + v3(0, 6.f, 0), kPink, 1.8f); fx(FxKind::Confetti, b.pos + v3(0, 3, 0), 40, v3(0, 5, 0), kYel); doShake(0.7f); beat(8); b.vel = rotY(v3(spRng.range(-4.f, 4.f), 6.f, 9.f), b.yaw + spRng.range(-1.f, 1.f)); }
          b.vel = b.vel + v3(std::sin(b.aux * 7.f) * 14.f * dt, 0, std::cos(b.aux * 6.f) * 14.f * dt);
          b.vel.y += (4.5f - b.pos.y) * 3.f * dt; b.vel.y = clampf(b.vel.y, -6.f, 8.f);
          b.pos = b.pos + b.vel * dt; b.yaw += dt * 7.f;
          b.r = lerpf(2.9f, 1.4f, clampf(b.aux / 3.f, 0.f, 1.f)); b.squash = 0.4f;
          if (spRng.chance(dt * 14.f)) fx(FxKind::Gas, b.pos + v3(0, 1.f, 0), 1, v3(spRng.range(-2.f, 2.f), 1, spRng.range(-2.f, 2.f)), Color{255, 235, 120, 255}, 1.4f);
          if (spRng.chance(dt * 3.f)) sfx(Sfx::FartA, b.pos, 0.6f + spRng.f() * 0.5f, 0.8f);
          bumpThings(*this, b, 5.f, true);
          if (b.aux > 3.2f) { b.state = 5; b.t = 0; b.vel = v3(); b.pos.y = 0; b.pos.x += 0; sfx(Sfx::Splat, b.pos, 0.6f, 1.f); pop("*sad squeak*", b.pos + v3(0, 2.f, 0), kWhite, 1.1f); fx(FxKind::Dust, b.pos, 20); }
          world.resolveCircle(b.pos, 0.5f);
        } else if (b.state == 5) {      // flat as a pancake; squeaks when stepped on
          b.pos.y = 0; b.r = 2.2f; b.h = 0.5f;
          for (Player& p : pl) if (p.joined && p.seat == Seat::None && p.st == PState::Walk && b.hitCd[p.idx] <= 0 && distXZ(p.pos, b.pos) < 2.0f && lenXZ(p.vel) > 1.5f) {
            b.hitCd[p.idx] = 1.2f; sfx(Sfx::Squeak, b.pos, 1.5f + spRng.f(), 1.f); pop("squk!", p.pos + v3(0, 2.3f, 0), kYel, 1.f); p.squash = -0.5f; b.squash = 0.5f;
          }
          if (b.t > 14.f) b.alive = false;
        }
        break; }
      case BigKind::Washer: {
        b.r = 1.0f; b.h = 1.9f;
        if (b.state == 0) {          // rattling in its yard, leaking foam, about to go
          b.pos = b.vel + v3(std::sin(b.t * 41.f) * 0.07f, std::fabs(std::sin(b.t * 23.f)) * 0.06f, std::cos(b.t * 37.f) * 0.07f);
          b.yaw = b.aux + std::sin(b.t * 30.f) * 0.08f;
          if (spRng.chance(dt * 12.f)) fx(FxKind::Foam, b.pos + v3(0, 1.6f, 0.4f), 2, v3(spRng.range(-1.f, 1.f), 2.5f, spRng.range(-1.f, 1.f)));
          if (std::fmod(b.t, 0.55f) < dt) sfx(Sfx::Rumble, b.pos, 0.8f + b.t * 0.15f, 0.9f);
          if (b.t > 3.4f) { b.state = 1; b.t = 0; b.vel = v3(); sfx(Sfx::Crash, b.pos, 0.9f, 1.f); pop("KA-CHUNK!", b.pos + v3(0, 3.f, 0), kYel, 1.5f); fx(FxKind::Foam, b.pos + v3(0, 1.4f, 0), 40, v3(0, 6, 0)); doShake(0.4f); beat(22); }
        } else if (b.state == 1) {   // off down the street, towards the truck, spinning and shedding foam
          V3 tgt = hopperPos();
          if (b.t < 7.f) { float bd = 1e9f; for (const Player& q : pl) if (q.joined && q.seat == Seat::None && q.ctl != Ctl::Buddy) { float dd = distXZ(q.pos, b.pos); if (dd < bd) { bd = dd; tgt = q.pos; } } }   // first it comes for the crew, then for the hopper
          V3 d = tgt - b.pos; d.y = 0; float l = lenXZ(d);
          float sp2 = 4.4f + std::min(2.f, b.t * 0.15f);
          if (l > 0.1f) { V3 dir = d * (1.f / l); dir = rotY(dir, std::sin(b.t * 2.3f) * 0.5f); b.pos = b.pos + dir * (sp2 * dt); b.yaw += dt * 5.f; }
          b.pos.y = std::fabs(std::sin(b.t * 6.f)) * 1.3f;
          world.resolveCircle(b.pos, 1.0f);
          b.aux2 -= dt;
          if (b.aux2 <= 0) { b.aux2 = 0.7f; spFoamAt(V3{b.pos.x, 0, b.pos.z}, 2.1f, 15.f, true); sfx(Sfx::Squelch, b.pos, 0.8f + spRng.f() * 0.4f, 0.6f); }
          if (spRng.chance(dt * 10.f)) fx(FxKind::Foam, b.pos + v3(0, 1.6f, 0), 1, v3(spRng.range(-2.f, 2.f), 3.f, spRng.range(-2.f, 2.f)));
          if (std::fmod(b.t, 0.6f) < dt) sfx(Sfx::Rumble, b.pos, 1.f, 0.6f);
          bumpThings(*this, b, 3.f, true);
          if ((b.t >= 7.f && l < 2.6f) || b.t > 38.f) { b.state = 2; b.t = 0; b.vel = b.pos; b.aux = 0; }
        } else if (b.state == 2) {   // the jump into the hopper
          V3 m = hopperMouth();
          float u = clampf(b.t / 0.7f, 0.f, 1.f);
          b.pos = lerp3(b.vel, m, u); b.pos.y += std::sin(u * PI_F) * 3.f; b.yaw += dt * 12.f;
          if (u >= 1.f) {
            b.alive = false;
            tr.fx[(int)TFx::Bubbles] = 8.f; tr.fx[(int)TFx::Foam] = 4.f; tr.chew = 1.f; tr.mouth = 1.f; tr.squash = 1.f; tr.tummy = 1.f; tr.bulge = 1.f;
            sfx(Sfx::Gulp, tr.pos, 0.7f, 1.f); sfx(Sfx::Rumble, tr.pos, 0.6f, 1.f); pop("WASH CYCLE!", tr.pos + v3(0, 4.6f, 0), kSky, 1.8f); doShake(0.5f);
            score += 40; style += 20;
            sp.phase = 2; sp.aux = 0;
          }
        }
        break; }
      case BigKind::Van: {
        b.r = 3.0f; b.h = 4.2f;
        const float ROAD = 3.6f;
        if (b.state == 0 || b.state == 1) {       // driving at the crew, swerving, jingling; scoops fly
          b.s += b.ds * dt;
          { float bd = 1e9f; for (const Player& q : pl) if (q.joined && q.seat == Seat::None && q.ctl != Ctl::Buddy) { float dd = distXZ(q.pos, b.pos); if (dd < bd) { bd = dd; b.aux = clampf(R.latOf(q.pos, R.project(q.pos, b.s)), -ROAD, ROAD); } } }   // it aims at whoever is nearest
          float want = b.aux + std::sin(b.t * 1.1f) * 1.2f;
          b.lat = lerpf(b.lat, clampf(want, -ROAD, ROAD), dampT(2.2f, dt));
          float slip = slipAt(b.pos);
          if (slip > 0.3f && b.state == 0) { b.state = 1; b.t = 0; b.aux2 = 0; sfx(Sfx::SlideUp, b.pos, 0.8f, 1.f); pop("WHEEEEEEE!", b.pos + v3(0, 5.f, 0), kYel, 1.8f); beat(20); }
          if (b.state == 1) {                       // spinning out on foam or ice cream
            b.spin += dt * 9.f;
            if (b.spin > 12.6f) { b.state = 0; b.spin = 0; }
          }
          b.pos = R.posAt(clampS(*this, b.s), b.lat); b.pos.y = b.state == 1 ? 0.3f * std::fabs(std::sin(b.t * 6.f)) : 0.1f * std::fabs(std::sin(b.t * 9.f));
          b.yaw = R.yawAt(b.s) + b.vel.x + b.spin + std::sin(b.t * 2.2f) * 0.08f;
          if (b.state == 0 && turnAround(*this, b, dt, 34.f, "WRONG WAY!")) sfx(Sfx::HornClown, b.pos, 1.1f, 0.8f);
          if (std::fmod(b.t, 0.45f) < dt) { fx(FxKind::Note, b.pos + v3(0, 4.2f, 0), 1, v3(spRng.range(-1.f, 1.f), 2.f, spRng.range(-1.f, 1.f)), Color{255, 130, 200, 255}, 1.3f); }
          if (std::fmod(b.t, 0.9f) < dt) sfx(Sfx::Polka, b.pos, 1.4f + 0.3f * std::sin(b.t), 0.8f);
          // scoops at whoever is close
          b.hp -= dt;
          if (b.hp <= 0) {
            b.hp = 0.55f + spRng.f() * 0.4f;
            V3 tgt{}; float bd = 22.f; bool got = false;
            for (const Player& p : pl) if (p.joined && p.seat == Seat::None) { float d = distXZ(p.pos, b.pos); if (d < bd && d > 4.f) { bd = d; tgt = p.pos; got = true; } }
            if (!got && distXZ(tr.pos, b.pos) < 16.f && distXZ(tr.pos, b.pos) > 4.f) { tgt = tr.pos; got = true; }
            for (int vol = 0; got && vol < (spRng.chance(0.5f) ? 2 : 1); vol++) {
              Big& sc = addBig(*this, BigKind::Scoop);
              sc.pos = b.pos + v3(0, 3.6f, 0); float T2 = 0.9f + bd / 22.f;
              V3 aim = tgt + v3(spRng.range(-1.5f, 1.5f), 0, spRng.range(-1.5f, 1.5f));
              sc.vel = V3{(aim.x - sc.pos.x) / T2, (aim.y + 0.5f - sc.pos.y + 0.5f * gravity() * T2 * T2) / T2, (aim.z - sc.pos.z) / T2};
              sc.state = spRng.i(3); sc.r = 0.6f; sc.lot = -1;
              sfx(Sfx::Pop, b.pos, 1.3f, 0.9f); sfx(Sfx::Whoosh, b.pos, 1.2f, 0.5f);
            }
          }
          bumpThings(*this, b, 4.f, false);
          // a trail of melted ice cream: slippery, pink, and a lot of it
          b.vel.y += std::fabs(b.ds) * dt;
          if (b.vel.y > 3.2f) { b.vel.y = 0; int n = 0; for (const Zone& z : zones) if (z.alive && z.k == ZoneKind::Goo) n++; if (n < 30) { Zone& z = addZone(*this, ZoneKind::Goo, b.pos + v3(spRng.range(-1.f, 1.f), 0, spRng.range(-1.f, 1.f)), spRng.range(1.2f, 1.9f), 16.f); z.seed = spRng.i(3); } }
          // the whole neighbourhood runs after it, in a long ragged line
          { int k = 0;
            for (Resident& r : res) {
              float d = distXZ(r.pos, b.pos);
              if (d < 55.f && r.st != ResState::Sleep && !rageBusy(r.st) && r.st != ResState::Attack) {
                r.st = ResState::Cheer; r.t = 1.0f; r.cd = 1.f;
                V3 back = fwdFromYaw(b.yaw) * -1.f, side = rightOf(b.yaw);
                V3 tgt = b.pos + back * (3.5f + (k % 6) * 1.5f) + side * (((k * 7) % 5 - 2) * 1.1f);
                V3 dd = tgt - r.pos; dd.y = 0; float l = lenXZ(dd);
                if (l > 0.8f) { r.pos = r.pos + dd * (std::min(7.2f, 3.f + l * 0.5f) * dt / l); r.yaw = yawFromDir(dd.x, dd.z); world.resolveCircle(r.pos, 0.5f); }
                k++;
              }
            } }
          // a duck in the way gets sent skywards
          for (Big& o : bigs) if (o.alive && o.k == BigKind::Duck && o.state == 1 && distXZ(o.pos, b.pos) < o.r + b.r) {
            o.state = 2; o.t = 0; o.vel = V3{(b.ds < 0 ? -1.f : 1.f) * 6.f, 18.f, 0}; o.vel = rotY(o.vel, b.yaw); sfx(Sfx::Squeak, o.pos, 0.5f, 1.f); pop("DUCK-OFF!", o.pos + v3(0, 6.f, 0), kYel, 1.6f); beat(20);
            b.ds *= 0.6f; b.squash = 1.f;
          }
          if (distXZ(b.pos, tr.pos) < b.r + 3.2f && b.hitCd[0] <= 0) {   // near thing with the truck: both honk
            b.hitCd[0] = 2.f; honkTruck(-1); sfx(Sfx::HornClown, b.pos, 1.f, 1.f); pop("HONK HONK!", b.pos + v3(0, 5.5f, 0), kYel, 1.4f);
            tr.squash = std::min(1.f, tr.squash + 0.5f); doShake(0.4f);
          }
          if (sp.k != SpKind::IceVan || sp.t > 34.f || (b.s < tr.s - 60.f && sp.t > 20.f)) b.alive = false;
        }
        break; }
      case BigKind::Scoop: {
        b.vel.y -= gravity() * dt; b.pos = b.pos + b.vel * dt; b.yaw += dt * 6.f; b.t += 0;
        bool hit = false; V3 at = b.pos;
        for (Player& p : pl) if (p.joined && p.seat == Seat::None && p.st != PState::Slurp && distXZ(p.pos, b.pos) < 1.0f && b.pos.y < 2.6f) {
          hit = true; Event e; e.k = EvKind::Splat; e.a = p.idx; e.f = 1.3f; events.push_back(e);
          pop("SPLAT! (ice cream)", p.pos + v3(0, 2.8f, 0), Color{255, 180, 220, 255}, 1.2f); sfx(Sfx::Splat, p.pos, 1.f, 1.f); fx(FxKind::Goo, p.pos + v3(0, 1.3f, 0), 40, v3(0, 4, 0), Color{255, 170, 215, 255}, 1.5f); p.squash = 0.5f; p.flinch = 0.6f;
          if (p.st == PState::Walk) { p.vel = p.vel * 0.3f; tumble(p, 0.55f, normXZ(p.pos - b.pos) * 2.f); }
          break;
        }
        if (!hit && distXZ(tr.pos, b.pos) < 2.4f && b.pos.y < 3.4f) {
          hit = true; tr.fx[(int)TFx::Frost] = 3.f; fx(FxKind::Goo, tr.pos + v3(0, 2.2f, 0), 60, v3(0, 3, 0), Color{255, 170, 215, 255}, 1.8f); tr.squash = 0.8f; tr.bulge = 1.f; sfx(Sfx::Splat, tr.pos, 0.8f, 1.f); pop("BRAIN FREEZE!", tr.pos + v3(0, 4.5f, 0), Color{170, 230, 255, 255}, 1.5f); gary(Line::Hurt, 3.f);
        }
        if (!hit && b.pos.y <= 0.1f) hit = true;
        if (hit) {
          b.alive = false; at.y = 0;
          fx(FxKind::Goo, at + v3(0, 0.3f, 0), 12, v3(0, 3, 0), Color{255, 170, 215, 255}, 1.2f);
          int n = 0; for (const Zone& z : zones) if (z.alive && z.k == ZoneKind::Goo) n++;
          if (n < 14) { Zone& z = addZone(*this, ZoneKind::Goo, at, 1.5f, 14.f); z.seed = b.state; }
        }
        break; }
      case BigKind::Magnet: {
        // a giant horseshoe magnet on a cable: it lowers, vacuums up loose junk, carries it to the hopper and lets go
        b.r = 1.6f; b.h = 3.f;
        V3 cc = crewCenter(*this);
        auto slot = [&](int k) { float a = k * 0.9f + b.t * 0.7f; return b.pos + v3(std::cos(a) * 1.5f, -2.3f - (k % 3) * 0.6f, std::sin(a) * 1.5f); };
        auto move = [&](V3 goal, float spd) { V3 d = goal - b.pos; float l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z); if (l > 0.05f) b.pos = b.pos + d * (std::min(l, spd * dt) / l); };
        if (b.state == 0) {   // lowering from above the picture
          move(v3(b.vel.x, 7.5f, b.vel.z), 20.f);
          if (b.pos.y < 7.7f) { b.state = 1; b.t = 0; sfx(Sfx::Buzz, b.pos, 1.2f, 1.f); pop("ZZZZZZZZT!", b.pos + v3(0, 2.f, 0), kSky, 1.6f); doShake(0.3f); }
        } else if (b.state == 1) {   // sucking things up
          V3 aim = (cc * 0.55f + tr.pos * 0.45f); aim.y = 7.5f; move(aim, 6.5f);
          b.aux -= dt;
          if (b.aux <= 0 && b.nAtt < 7) {
            b.aux = 0.55f; int bi = -1; float bd = 21.f;
            for (int i = 0; i < (int)items.size(); i++) {
              const Item& it = items[i]; const ItemDef& d = itemDef(it.id);
              if (!it.alive || it.st == IState::Held || it.st == IState::Planted || it.st == IState::Stolen || it.pinned >= 0 || it.fire > 0) continue;
              if ((d.flags & F_FIXED) || isPrecious(it.id) || d.vol > 0.16f) continue;
              if (it.owned && !(d.flags & F_BIN)) continue;
              float dd = distXZ(it.pos, b.pos); if (dd < bd) { bd = dd; bi = i; }
            }
            if (bi >= 0) { Item& it = items[bi]; it.st = IState::Stolen; it.vel = v3(); b.att[b.nAtt++] = bi; sfx(Sfx::Clang, it.pos, 1.f + spRng.f() * 0.4f, 0.9f); pop("CLANG!", it.pos + v3(0, 1.4f, 0), kYel, 1.1f); fx(FxKind::Star, it.pos + v3(0, 1, 0), 6, v3(0, 2, 0), kYel); }
          }
          if (b.t > 14.f || (b.nAtt >= 7 && b.t > 6.f) || (b.nAtt > 0 && b.t > 9.f)) { b.state = 2; b.t = 0; pop("GOT THE LOT!", b.pos + v3(0, 2.4f, 0), kYel, 1.5f); sfx(Sfx::Ding, b.pos, 0.9f, 1.f); }
          else if (b.t > 12.f && b.nAtt == 0) { b.state = 4; b.t = 0; pop("...nothing to grab.", b.pos + v3(0, 2.4f, 0), Color{220, 220, 220, 255}, 1.f); }
        } else if (b.state == 2) {   // carrying it to the hopper
          V3 mouth = hopperMouth(); move(v3(mouth.x, 6.4f, mouth.z), 9.f);
          if (distXZ(b.pos, mouth) < 1.3f || b.t > 9.f) { b.state = 3; b.t = 0; b.aux = 0.2f; pop("ZZZT... OFF!", b.pos + v3(0, 2.4f, 0), kSky, 1.5f); sfx(Sfx::Buzz, b.pos, 0.6f, 1.f); }
        } else if (b.state == 3) {   // letting go: one thing at a time into the hopper
          V3 mouth = hopperMouth(); move(v3(mouth.x, 6.4f, mouth.z), 9.f);
          b.aux -= dt;
          if (b.aux <= 0) {
            b.aux = 0.3f; int k = -1;
            for (int i = 0; i < 8; i++) if (b.att[i] >= 0) { k = b.att[i]; b.att[i] = -1; b.nAtt--; break; }
            if (k < 0) { b.state = 4; b.t = 0; }
            else if (items[k].alive) { Item& it = items[k]; it.st = IState::Fly; it.pos = mouth + v3(spRng.range(-0.3f, 0.3f), 1.6f, spRng.range(-0.3f, 0.3f)); it.vel = v3(0, -3.f, 0); feedItem(k, -1); sfx(Sfx::Ding, mouth, 1.f + spRng.f() * 0.3f, 0.8f); }
          }
        } else {   // up and away on the cable
          for (int i = 0; i < 8; i++) if (b.att[i] >= 0 && b.att[i] < (int)items.size() && items[b.att[i]].alive) { items[b.att[i]].st = IState::Fly; b.att[i] = -1; }
          b.nAtt = 0; move(v3(b.pos.x, 45.f, b.pos.z), 14.f);
          if (b.t > 2.2f) b.alive = false;
        }
        b.yaw = std::sin(b.t * 0.8f) * 0.5f;
        // the stuck things hang off it and sway (and fly to their place)
        int n = 0;
        for (int i = 0; i < 8; i++) {
          int k = b.att[i]; if (k < 0) continue;
          if (k >= (int)items.size() || !items[k].alive || items[k].st != IState::Stolen) { b.att[i] = -1; b.nAtt--; continue; }
          Item& it = items[k]; V3 sp2 = slot(n++); it.pos = it.pos + (sp2 - it.pos) * (1.f - std::exp(-7.f * dt)); it.vel = v3(); it.yaw += dt * 0.7f;
        }
        if (b.state == 1 && b.nAtt > 0 && spRng.chance(dt * 6.f)) fx(FxKind::Star, b.pos + v3(spRng.range(-1.f, 1.f), -1.5f, spRng.range(-1.f, 1.f)), 1, v3(0, 1, 0), kYel, 0.6f);
        break; }
      default: break;
    }
  }
}

// ------------------------------------------------------------------------------------------------------------- director
void Game::endSetPiece() {
  sp.k = SpKind::None; sp.t = 0; sp.phase = 0; spQuiet = 0;
  spNext = 68.f + spRng.f() * 36.f;
}

void Game::startSetPiece(SpKind k) {
  spHold = false; spHoldT = 0; sp = SetPiece{}; sp.k = k; sp.t = 0; spCount++; spDone |= 1u << (int)k; spStats[(int)k]++; spLog.push_back({t, (int)k});
  st.eventsFired++; beat(24);
  V3 c = crewCenter(*this);
  float sc = world.route.project(c, tr.s);
  sp.at = world.route.posAt(clampS(*this, sc + 14.f), 0.f);
  lookT = 2.8f; lookAt = sp.at;
  const Route& R = world.route;
  switch (k) {
    case SpKind::Duck: {
      Big& b = addBig(*this, BigKind::Duck);
      b.state = 1; b.s = clampS(*this, std::max(sc, tr.s) + 34.f); b.ds = -3.4f; b.aux = spRng.range(-1.2f, 1.2f); b.lat = b.aux;
      b.pos = R.posAt(b.s, b.lat); b.r = 2.9f; b.h = 4.6f; b.yaw = R.yawAt(b.s) + PI_F; b.vel = v3(PI_F, 0, 0);
      sfx(Sfx::Squeak, b.pos, 0.4f, 1.f); say(100, "Is that... a duck? A big duck?", 3.4f, true); garyCd = 4.f;
      pop("SQUEAK... SQUEAK...", b.pos + v3(0, 7.f, 0), kYel, 1.5f);
      sp.len = 30; break; }
    case SpKind::Trampoline: {
      float side = spRng.chance(0.5f) ? 1.f : -1.f; (void)side;
      // it comes down just in front of whoever is walking (the shadow gives a second of warning): a launch is the joke
      V3 drop = R.posAt(clampS(*this, std::max(sc, tr.s - 2.f) + 11.f), -3.2f);
      { float bd = 1e9f; for (const Player& p : pl) if (p.joined && p.seat == Seat::None && p.ctl != Ctl::Buddy) { float d = distXZ(p.pos, tr.pos); if (d < bd) { bd = d; V3 fw = lenXZ(p.vel) > 0.5f ? normXZ(p.vel) : fwdFromYaw(p.yaw); drop = p.pos + fw * 3.4f; } }
        float ps = R.project(drop, sc); drop = R.posAt(clampS(*this, ps), clampf(R.latOf(drop, ps), -4.6f, 4.6f)); }
      Zone& z = addZone(*this, ZoneKind::Trampoline, drop, 3.3f, 34.f);
      sfx(Sfx::FireworkWhistle, z.pos, 0.6f, 1.f); say(100, "Something is falling out of the sky. It is round.", 3.4f, true); garyCd = 4.f;
      pop("WHEEEEEE...", z.pos + v3(0, 9.f, 0), kSky, 1.5f);
      sp.at = z.pos; lookAt = z.pos; sp.len = 34; break; }
    case SpKind::Washer: {
      int best = -1; float bd = 1e9f;
      for (int i = 0; i < (int)world.lots.size(); i++) {
        const Lot& L = world.lots[i];
        if (L.stop < 0) continue;
        float ahead = L.s - sc;
        if (ahead < 9.f || ahead > 64.f) continue;
        float sc2 = std::fabs(ahead - 20.f);
        if (sc2 < bd) { bd = sc2; best = i; }
      }
      if (best < 0) { spDone &= ~(1u << (int)SpKind::Washer); spStats[(int)SpKind::Washer]--; spLog.pop_back(); spCount--; startSetPiece(SpKind::Duck); return; }
      Big& b = addBig(*this, BigKind::Washer);
      b.lot = best; b.state = 0; b.vel = lotYardPoint(best, 6.4f, 0); b.pos = b.vel; b.aux = world.lots[best].yaw; b.aux2 = 0;
      sfx(Sfx::Rumble, b.pos, 0.8f, 1.f); say(100, "That washing machine is not behaving.", 3.4f, true); garyCd = 4.f;
      pop("WRRRRR-RR-RRR!", b.pos + v3(0, 4.f, 0), kSky, 1.5f);
      for (size_t ri = 0; ri < res.size(); ri++) if (res[ri].lot == best) { res[ri].st = ResState::Startled; res[ri].t = 3.f; say(200 + (int)ri, "NOT AGAIN!", 2.6f); }
      sp.at = b.pos; lookAt = b.pos; sp.len = 40; break; }
    case SpKind::Magnet: {
      Big& b = addBig(*this, BigKind::Magnet);
      V3 cc = crewCenter(*this); b.vel = cc * 0.55f + tr.pos * 0.45f; b.pos = b.vel + v3(0, 40.f, 0); b.state = 0; b.t = 0; b.nAtt = 0;
      sfx(Sfx::Whistle, tr.pos, 1.6f, 0.8f); say(100, "Is that a magnet. Why is there a magnet.", 3.4f, true); garyCd = 4.f;
      sp.at = b.vel; lookAt = b.vel; sp.len = 30; sp.aux = 0; break; }
    case SpKind::IceVan: {
      Big& b = addBig(*this, BigKind::Van);
      b.vel = v3(PI_F, 0, 0); b.state = 0; b.s = clampS(*this, std::max(sc, tr.s) + 50.f); b.ds = -7.0f; b.aux = -2.3f; b.lat = b.aux; b.pos = R.posAt(b.s, b.lat); b.hp = 1.2f;
      sfx(Sfx::Polka, b.pos, 1.5f, 1.f); say(100, "I hear music. It's the wrong kind of music.", 3.4f, true); garyCd = 4.f;
      pop("♪ DING-DING-DING ♪", b.pos + v3(0, 6.f, 0), Color{255, 150, 210, 255}, 1.6f);
      sp.at = b.pos; lookAt = b.pos; sp.len = 36; break; }
    case SpKind::Avalanche: { sp.len = 16; sp.phase = 0; sp.aux = 0; sp.at = R.posAt(world.dumpS + 12.f, 0.f); lookAt = sp.at;
      say(100, "The dump is right there. And it is... moving.", 3.6f, true); garyCd = 4.f; break; }
    case SpKind::Burp: {
      sp.len = 9; sp.phase = 0; sp.aux = 0;
      say(100, "Oh no. Oh no no no. I am going to-", 3.2f, true); garyCd = 4.f;
      sfx(Sfx::Rumble, tr.pos, 0.6f, 1.f);
      lookAt = tr.pos; break; }
    default: break;
  }
}

void Game::updateSetPieces(float dt) {
  if (cfg.practice || cfg.chaos <= 0.001f) return;
  heliumT = std::max(0.f, heliumT - dt);
  updateZones(dt);
  updateBigs(dt);
  lookT = std::max(0.f, lookT - dt);
  if (sp.k != SpKind::None) {
  {   // bookkeeping: how long was it actually near a human player?
    int k = (int)sp.k; spLen[k] += dt; bool seen = false;
    auto nearH = [&](V3 q) { for (const Player& p : pl) if (p.joined && p.ctl != Ctl::Buddy && distXZ(p.pos, q) < 24.f) return true; return false; };
    for (const Big& b : bigs) if (b.alive && nearH(b.pos)) seen = true;
    for (const Zone& z : zones) if (z.alive && z.k == ZoneKind::Trampoline && nearH(z.pos)) seen = true;
    if ((sp.k == SpKind::Burp || sp.k == SpKind::Washer) && nearH(tr.pos)) seen = true;
    if (seen) spSeen[k] += dt;
  }
    sp.t += dt;
    switch (sp.k) {
      case SpKind::Duck: spDuck(dt); break;
      case SpKind::Trampoline: spTramp(dt); break;
      case SpKind::Washer: spWasher(dt); break;
      case SpKind::Magnet: spMagnet(dt); break;
      case SpKind::Burp: spBurp(dt); break;
      case SpKind::IceVan: spVan(dt); break;
      case SpKind::Avalanche: spAvalanche(dt); break;
      default: sp.t = 1e9f; break;
    }
    if (sp.t > sp.len + 4.f) endSetPiece();
    return;
  }
  {   // developer: CC_SP=<kind> starts that set piece once at CC_SPAT seconds (default 3), for screenshots and tuning
    static const char* e = std::getenv("CC_SP");
    static const float at = std::getenv("CC_SPAT") ? (float)std::atof(std::getenv("CC_SPAT")) : 3.f;
    if (e && std::string(e) == "off") return;          // CC_SP=off: no set pieces at all (the old game, for comparisons)
    if (e && spCount == 0 && t > at) { startSetPiece((SpKind)std::atoi(e)); return; }
    if (e) return;
  }
  spQuiet += dt; spNext -= dt;
  // the truck overate (player-made): it warns, then gives everything back. At most twice a shift.
  if (sp.k != SpKind::Burp && spStats[(int)SpKind::Burp] < 2 && tr.rumble > 0.85f && t > 55.f && outcome == Outcome::Running && !tr.panic && tr.hv.empty() && tr.jamT <= 0 && tr.ap != Ap::Dump && !phoneDramatic() && !upBusy() && phone.st == PhSt::Idle && t - phone.lastRingEnd > 12.f && !setPieceActive()) { startSetPiece(SpKind::Burp); return; }
  // the finale: the dump lets go as the truck rolls up to it (once per shift, whatever else is going on)
  if (!(spDone >> (int)SpKind::Avalanche & 1) && tr.nextStop >= (int)world.stops.size() && tr.s > world.dumpS - 46.f && tr.ap == Ap::Drive && outcome == Outcome::Running) { startSetPiece(SpKind::Avalanche); return; }
  spHold = spNext <= 6.f && t >= 44.f && spHoldT < 26.f;       // keep the stage clear for a few seconds before a set piece (never for long)
  if (spHold) spHoldT += dt;
  if (spNext > 0 || t < 50.f) return;
  if (outcome != Outcome::Running || tr.panic || tr.exploded || tr.stab < 22.f || mobActive || tr.ap == Ap::Dump || tr.ap == Ap::Done) return;
  if (phone.st != PhSt::Idle || (phone.plan.id >= 0 && phone.plan.due - t < 50.f) || t - phone.lastRingEnd < 12.f) return;
  if (phoneDramatic() || upBusy() || activeEvents > 1) { spNext = 1.0f; return; }
  if (t - lastEventT < 4.f) return;
  // pick one that has not been seen yet
  static const SpKind order[] = {SpKind::Duck, SpKind::Trampoline, SpKind::Washer, SpKind::Magnet, SpKind::IceVan};
  int n = (int)(sizeof order / sizeof order[0]);
  SpKind pick = SpKind::None; int off = spRng.i(n);
  static const int mask = std::getenv("CC_SPMASK") ? std::atoi(std::getenv("CC_SPMASK")) : 0x6f;          // developer: which kinds may be picked (bit per SpKind)
  {   // the place may like some more than others (weight 0: never here)
    float wsum = 0, wk[16]{};
    for (int i = 0; i < n; i++) { SpKind k = order[i]; if (!(spDone >> (int)k & 1) && (mask >> (int)k & 1) && !(k == SpKind::Washer && distXZ(crewCenter(*this), tr.pos) > 28.f)) { wk[i] = std::max(0.f, placeSetPieceMul((int)k)); wsum += wk[i]; } }
    if (wsum > 0) { float r = spRng.f() * wsum; for (int i = 0; i < n; i++) { r -= wk[(i + off) % n]; if (wk[(i + off) % n] > 0 && r <= 0) { pick = order[(i + off) % n]; break; } } }
  }
  if (pick == SpKind::None) { spDone = 0; for (int i = 0; i < n && pick == SpKind::None; i++) { SpKind k = order[(i + off) % n]; if (mask >> (int)k & 1) pick = k; } if (pick == SpKind::None) return; }
  startSetPiece(pick);
}

// ------------------------------------------------------------------------------------------------------------- pieces
void Game::spDuck(float dt) {
  bool alive = false;
  for (const Big& b : bigs) if (b.alive && b.k == BigKind::Duck) alive = true;
  if (!alive) sp.t = std::max(sp.t, sp.len);   // gone
  (void)dt;
}

void Game::spTramp(float dt) {
  (void)dt;
  bool alive = false;
  for (const Zone& z : zones) if (z.alive && z.k == ZoneKind::Trampoline) alive = true;
  if (!alive) sp.t = std::max(sp.t, sp.len);
}
void Game::spWasher(float dt) {
  (void)dt;
  bool alive = false;
  for (const Big& b : bigs) if (b.alive && b.k == BigKind::Washer) alive = true;
  if (!alive && sp.phase == 0) sp.phase = 2;
  if (sp.phase == 2) {        // the washing machine is inside the truck: the truck is full of soap and shows it
    sp.aux += dt;
    if (sp.aux < 0.9f) return;
    if (sp.aux < 4.2f) {      // soapy burps: foam erupts round the hopper, a few at a time
      static const float at[] = {1.0f, 1.5f, 2.0f, 2.4f, 2.8f, 3.2f};
      for (float x : at) if (sp.aux - dt < x && sp.aux >= x) {
        V3 hp = hopperPos();
        float a = spRng.range(0.f, 6.28f), d = spRng.range(2.f, 6.5f);
        spFoamAt(hp + v3(std::cos(a) * d, 0, std::sin(a) * d), 2.4f, 16.f, true);
        fx(FxKind::Foam, hp + v3(std::cos(a) * d, 1.f, std::sin(a) * d), 30, v3(0, 5, 0)); sfx(Sfx::Splash, hp, 1.2f, 0.9f); sfx(Sfx::Pop, hp, 0.8f, 0.9f);
        tr.squash = 1.f; tr.bulge = 1.f; doShake(0.3f);
      }
    } else if (sp.aux > 4.5f) { sp.t = std::max(sp.t, sp.len); }
  } else {
    // keep the crew's eyes on it: shout a hint once the machine is on its way
    if (sp.t > 7.f && sp.aux < 0.5f) { sp.aux = 1.f; say(100, "Honk if you can stop it. You can't.", 3.2f, true); }
  }
}

void Game::spMagnet(float dt) {
  (void)dt;   // everything happens in the magnet itself (updateBigs); the set piece ends when it is gone
  bool any = false; for (const Big& b : bigs) if (b.alive && b.k == BigKind::Magnet) any = true;
  if (!any && sp.t > 2.f) sp.t = std::max(sp.t, sp.len);
  if (sp.t > sp.len + 6.f) for (Big& b : bigs) if (b.alive && b.k == BigKind::Magnet && b.state < 4) { b.state = 4; b.t = 0; }
}

void Game::spBurp(float dt) {
  Truck& T = tr;
  if (sp.phase == 0) T.rumble = std::min(T.rumble, 0.97f);   // held just under the old blast while it warns
  if (sp.phase == 0) {          // warning: it can still be talked out of it by a whack on the engine
    T.fx[(int)TFx::Green] = std::max(T.fx[(int)TFx::Green], 0.7f);
    T.bulge = std::max(T.bulge, 0.5f + 0.5f * std::sin(sp.t * 14.f)); T.tummy = 1.f; T.squash = std::max(T.squash, 0.3f + 0.3f * std::sin(sp.t * 10.f));
    if (std::fmod(sp.t, 0.5f) < dt) { sfx(Sfx::Rumble, T.pos, 0.7f + sp.t * 0.35f, 1.f); fx(FxKind::Gas, hopperPos() + v3(0, 1.2f, 0), 4, v3(0, 1, 0), Color{150, 220, 80, 255}); }
    if (sp.t > 1.2f && sp.aux == 0.f) { sp.aux = 1.f; pop("HRRRRK...", T.pos + v3(0, 5.f, 0), Color{150, 230, 90, 255}, 1.7f); }
    if (sp.aux >= 2.f) {        // somebody whacked it: a small, polite burp
      sp.phase = 3; sp.t = 0;
      sfx(Sfx::Burp, T.pos, 1.1f, 1.f); pop("*brap*", hopperMouth() + v3(0, 2.f, 0), kYel, 1.3f); ejectFromHopper(ItemId::Banana, 1.0f);
      T.rumble = 0.2f; T.fill = std::max(0.f, T.fill - 0.3f); gary(Line::Rumble, 3.f);
      return;
    }
    if (sp.t > 3.2f) { sp.phase = 1; sp.t = 0; sp.aux = 0; sfx(Sfx::BurpBig, T.pos, 0.5f, 1.f); doShake(0.9f); lookT = 3.f; lookAt = hopperPos(); T.hornT = 0.5f; }
  } else if (sp.phase == 1) {   // the fountain
    T.fx[(int)TFx::Green] = 1.f; T.mouth = 1.f; T.chew = 1.f; T.squash = 0.9f;
    sp.aux += dt;
    float every = 0.075f;
    while (sp.aux >= every && sp.t < 2.8f) {
      sp.aux -= every;
      ItemId id;
      if (!recentFed.empty()) { id = recentFed.back().id; recentFed.pop_back(); }
      else { static const ItemId junk[] = {ItemId::Banana, ItemId::Pizza, ItemId::FlowerPot, ItemId::Fence, ItemId::Pumpkin}; id = junk[spRng.i(5)]; }
      if (itemDef(id).flags & F_HEAVY) id = ItemId::Pumpkin;
      V3 mth = hopperMouth();
      V3 back = fwdFromYaw(T.yaw) * -1.f, side = rightOf(T.yaw);
      float ang = spRng.range(-0.55f, 0.55f);
      V3 dir = rotY(back, ang);
      float sp1 = spRng.range(3.5f, 9.5f);
      int i = spawnItem(id, mth + back * 0.5f, dir * sp1 + side * spRng.range(-1.f, 1.f) + v3(0, spRng.range(13.f, 18.f), 0), -1);
      Item& it = items[i]; it.junk = true; it.owned = false; it.spinP = spRng.range(-9, 9); it.spinR = spRng.range(-4, 4); it.thrownT = 0.f; it.grabbedCd = 0.8f; it.st = IState::Fly;
      if (T.fire > 0.35f && spRng.chance(0.6f)) ignite(i);
      if (spRng.chance(0.4f)) sfx(Sfx::Spit, mth, 0.8f + spRng.f() * 0.6f, 0.8f);
    }
    if (spRng.chance(dt * 30.f)) fx(FxKind::Gas, hopperMouth() + v3(0, 0.5f, 0), 1, rotY(v3(spRng.range(-2.f, 2.f), 7.f, -5.f), T.yaw), Color{160, 230, 90, 255}, 1.6f);
    if (spRng.chance(dt * 12.f)) fx(FxKind::Confetti, hopperMouth() + v3(0, 1.f, 0), 3, rotY(v3(spRng.range(-3.f, 3.f), 9.f, -3.f), T.yaw), Color{255, 230, 80, 255});
    if (std::fmod(sp.t, 0.5f) < dt) { sfx(Sfx::BurpBig, T.pos, 0.7f + spRng.f() * 0.5f, 1.f); doShake(0.45f); }
    if (sp.t < dt * 2.f) { pop("BLAAAAARGH!", hopperMouth() + v3(0, 3.5f, 0), Color{160, 255, 100, 255}, 2.2f); beat(14); }
    if (sp.t > 2.8f) {
      sp.phase = 2; sp.t = 0; T.rumble = 0.12f; T.fill = 0.f; T.hv.clear();
      hurtTruck(9.f, "burp", T.pos, true);
      gary(Line::Rumble, 0.1f);
      say(100, "Excuse me.", 3.f, true);
    }
  } else if (sp.phase == 2) {   // relief: the truck sags, everything that came down is lying about
    T.squash = std::max(T.squash, 0.2f); T.mouth = 0.4f;
    if (sp.t > 2.5f) sp.t = std::max(sp.t, sp.len);
  } else {
    if (sp.t > 1.5f) sp.t = std::max(sp.t, sp.len);
  }
}
void Game::spVan(float dt) {
  (void)dt;
  bool alive = false;
  for (const Big& b : bigs) if (b.alive && b.k == BigKind::Van) alive = true;
  if (!alive) sp.t = std::max(sp.t, sp.len);
}

// The finale: the dump's heaps let go and everything rolls down at the street, in waves. Cartoon bins, bounced off the truck.
void Game::spAvalanche(float dt) {
  const Route& R = world.route;
  sp.aux += dt;
  if (sp.t < 1.5f) { if (std::fmod(sp.t, 0.4f) < dt) { sfx(Sfx::Rumble, sp.at, 0.5f, 1.f); doShake(0.25f); fx(FxKind::Dust, R.posAt(world.dumpS + 20.f, spRng.sign() * 20.f), 12, v3(0, 3, 0)); } return; }
  if (sp.phase == 0) { sp.phase = 1; pop("AVALANCHE!", sp.at + v3(0, 7.f, 0), kYel, 2.2f); sfx(Sfx::Crash, sp.at, 0.6f, 1.f); beat(21); }
  float every = 0.42f;
  while (sp.aux >= every && sp.t < 11.f) {
    sp.aux -= every;
    float sd = spRng.sign();
    float s = world.dumpS + spRng.range(0.f, 22.f);
    V3 from = R.posAt(s, sd * 15.f); from.y = 2.5f;
    V3 to = R.posAt(s + spRng.range(-6.f, 4.f) , -sd * spRng.range(-1.f, 3.f));
    // some of them aim for where the truck is going to be
    if (spRng.chance(0.35f)) to = tr.pos + fwdFromYaw(tr.yaw) * spRng.range(2.f, 9.f);
    ItemId ids[] = {ItemId::BinEmpty, ItemId::BinWheelie, ItemId::BinRecycle, ItemId::BinEmpty, ItemId::Barrel};
    ItemId id = ids[spRng.i(4)];
    float T = 1.1f + spRng.f() * 0.4f;
    V3 dl = to - from;
    int i = spawnItem(id, from, V3{dl.x / T, (dl.y + 0.5f * gravity() * T * T) / T, dl.z / T}, -1);
    Item& it = items[i]; it.junk = true; it.owned = false; it.st = IState::Fly; it.spinP = spRng.range(-6, 6); it.spinR = spRng.range(-3, 3); it.grabbedCd = 0.6f;
    if (spRng.chance(0.3f)) sfx(Sfx::Clang, from, 0.8f + spRng.f() * 0.5f, 0.7f);
  }
  if (sp.t > sp.len) sp.t = 1e9f;
}

}  // namespace cc
