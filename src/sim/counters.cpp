// CLEAR: every chaos event has a simple, funny counter that works through the normal buttons.
// Nobody is hurt: things are tickled, booped, honked at and fed. Each counter shows its progress ("1/3") and pays a reward.
//   dino              3 boops (R), kicks (B) or thrown things: the air goes out
//   raccoon, dog      one tickle (R or B, or a thrown thing): giggle, drop the loot
//   bees              spray, any water, or 3 honks of the truck horn (they like the note)
//   gulls             2 honks
//   mower             a boop switches it off
//   hug attack        a wave (C-up) by anyone turns it into a dance
//   hydrant           a boop closes it; the wild hose needs 2
//   sinkhole          anything that falls in makes it burp shut
//   crusher jam       3 whacks (R) at the hopper
//   polka, brakes     a whack on the engine (existing); wind, slick, lightning only get a tip
#include "sim/game.hpp"

namespace cc {

namespace {
const Color kYel{255, 230, 60, 255}, kGrn{140, 255, 160, 255};

void reward(Game& g, V3 at, int pts, const char* word, const char* garyText) {
  g.score += pts; g.clr.beaten++;
  g.fx(FxKind::Confetti, at + v3(0, 2.f, 0), 26, v3(0, 6, 0));
  g.fx(FxKind::Star, at + v3(0, 1.5f, 0), 8);
  g.sfx(Sfx::Cheer, at, 1.f, 0.7f);
  g.pop(word, at + v3(0, 3.4f, 0), kGrn, 1.5f);
  g.say(100, garyText, 3.4f, true);
  g.garyCd = std::max(g.garyCd, 3.f);
  g.clr.celebrateT = 1.2f;
  g.beat(21);
}

float reachOf(const Actor& a) {
  switch (a.k) {
    case ActorKind::Dino: return 3.4f;
    case ActorKind::Raccoon: return (a.state == 0 || a.state == 1) ? 2.6f : 0.f;
    case ActorKind::Dog: return 2.6f;
    case ActorKind::Mower: return 2.8f;
    case ActorKind::Geyser: return a.state == 0 ? a.r + 1.3f : 2.8f;
    default: return 0.f;
  }
}

bool inReach(const Player& p, const Actor& a, float reach) {
  if (reach <= 0.f) return false;
  V3 d = a.pos - p.pos; d.y = 0;
  float l = lenXZ(d);
  if (l > reach) return false;
  if (l < 1.7f) return true;
  V3 f = fwdFromYaw(p.yaw);
  return (d.x * f.x + d.z * f.z) / l > 0.1f;
}

// one tickle, boop, kick or thrown thing on an actor
void hitActor(Game& g, Actor& a, V3 from) {
  if (a.hitCd > 0.f || a.hp <= 0.f) return;
  a.hitCd = 0.12f;
  V3 at = a.pos;
  switch (a.k) {
    case ActorKind::Dino: {
      a.hits++;
      if (a.hits >= 3) { a.hp = 0; reward(g, at, 12, "PFFFT! DEFLATED!", "Three boops. The dino is a sad balloon now."); }
      else {
        g.pop(std::to_string(a.hits) + "/3 BOOP!", at + v3(0, 3.6f, 0), kYel, 1.3f);
        g.sfx(Sfx::Squeak, at, 1.f + a.hits * 0.25f, 0.9f); g.fx(FxKind::Gas, at + v3(0, 2.2f, 0), 4, v3(0, 1, 0), Color{220, 220, 255, 255});
        a.vel = v3(); (void)from;
      }
      break; }
    case ActorKind::Raccoon: case ActorKind::Dog: {
      a.hits++;
      g.sfx(Sfx::Chitter, at, 1.8f, 0.9f); g.fx(FxKind::Heart, at + v3(0, 1.6f, 0), 3);
      if (a.state == 1) a.hp = 0;                          // the loot drops (the actor's own code does it)
      else if (a.k == ActorKind::Raccoon) { a.state = 3; a.t = 0; }
      else a.life = 0.f;
      reward(g, at, 8, "HEHEHE! TICKLED!", a.k == ActorKind::Dog ? "The dog giggles. Nobody is stealing today." : "A giggling raccoon drops everything.");
      break; }
    case ActorKind::Mower: {
      a.hits++; a.life = 0.f;
      g.sfx(Sfx::Squelch, at, 0.6f, 0.9f);
      reward(g, at, 6, "BOOP! SWITCHED OFF!", "One boop on the big red button. Done.");
      break; }
    case ActorKind::Geyser: {
      a.hits++;
      int need = a.state == 0 ? 1 : 2;
      if (a.hits >= need) {
        a.life = 0.f; g.fx(FxKind::Smoke, at + v3(0, 0.5f, 0), 6); g.sfx(Sfx::Squeak, at, 0.7f, 0.9f);
        reward(g, at, 6, a.state == 0 ? "WATER OFF!" : "HOSE OFF!", a.state == 0 ? "Hydrant closed. Plumbers hate this trick." : "The hose is off duty. Good boop.");
      } else {
        g.pop(std::to_string(a.hits) + "/" + std::to_string(need) + " BOOP!", at + v3(0, 2.4f, 0), kYel, 1.2f); g.sfx(Sfx::Squeak, at, 1.3f, 0.8f);
      }
      break; }
    default: break;
  }
}

}  // namespace

bool Game::clearProgress(const Actor& a, int& have, int& need) const {
  have = a.hits;
  switch (a.k) {
    case ActorKind::Dino: need = 3; return true;
    case ActorKind::Raccoon: case ActorKind::Dog: case ActorKind::Mower: need = 1; return true;
    case ActorKind::Geyser: need = a.state == 0 ? 1 : 2; return true;
    case ActorKind::Bees: need = 3; return true;
    case ActorKind::Gulls: need = 2; return true;
    default: return false;
  }
}

// the horn: bees and gulls like the note and follow it away
void Game::clearHonk(int by) {
  (void)by;
  if (cfg.practice) return;
  for (Actor& a : actors) {
    if (!a.alive || distXZ(a.pos, tr.pos) > 45.f) continue;
    if (a.k == ActorKind::Bees && a.hp > 0.f) {
      a.hits++;
      if (a.hits >= 3) a.hp = 0.f;     // counted as beaten when the swarm is gone (below)
      else { a.hp -= 0.1f; pop(std::to_string(a.hits) + "/3 HONK!", a.pos + v3(0, 1.8f, 0), kYel, 1.3f); sfx(Sfx::Buzz, a.pos, 1.6f, 0.7f); }
    } else if (a.k == ActorKind::Gulls && a.life > 0.f) {
      a.hits++;
      if (a.hits >= 2) { a.life = 0.f; reward(*this, a.pos - v3(0, 5.f, 0), 4, "SHOO! GULLS GONE!", "Gulls hate the horn. Noted."); }
      else { pop("1/2 HONK!", a.pos + v3(0, 1.8f, 0), kYel, 1.3f); sfx(Sfx::Screech, a.pos, 1.5f, 0.6f); }
    }
  }
}

bool Game::clearJamWhack(int by) {
  if (cfg.practice) return false;
  Truck& T = tr;
  if (clr.jamCd > 0.f) return true;
  clr.jamCd = 0.12f; clr.jamHits++;
  if (by >= 0 && by < 2) pl[by].swing = 1.f;
  sfx(Sfx::Clang, T.pos, 0.8f + clr.jamHits * 0.15f, 1.f);
  fx(FxKind::Spark, hopperMouth(), 8, v3(0, 3, 0), Color{255, 230, 120, 255});
  T.squash = 0.6f; doShake(0.2f);
  if (clr.jamHits >= 3) {
    T.jamT = 0.f; T.fx[(int)TFx::Jam] = 0.f; T.crushCd = 0.4f; clr.jamHits = 0;
    reward(*this, hopperMouth(), 4, "UNJAMMED!", "Whack, whack, whack. The crusher is free.");
  } else pop(std::to_string(clr.jamHits) + "/3 WHACK!", hopperMouth() + v3(0, 2.2f, 0), kYel, 1.3f);
  return true;
}

float Game::clearPanicTime() const {
  float d = 1e9f;
  for (const Player& p : pl) {
    if (!p.joined || p.ctl == Ctl::Away) continue;
    d = std::min(d, p.seat != Seat::None ? 0.f : distXZ(p.pos, hoodPos()));
  }
  if (d > 1e8f) d = 0.f;
  float t = std::min(15.f, 8.f + d / 5.f);
  return cfg.difficulty == 0 ? std::min(t * 1.25f, 18.f) : t;
}

void Game::clearCounters(float dt) {
  ClearState& c = clr;
  c.jamCd = std::max(0.f, c.jamCd - dt);
  c.celebrateT = std::max(0.f, c.celebrateT - dt);
  if (tr.jamT <= 0.f) c.jamHits = 0;
  for (Actor& a : actors) a.hitCd = std::max(0.f, a.hitCd - dt);

  // ---- buttons: boop (R) and kick (B) on whatever is in reach ----
  for (Player& p : pl) {
    if (!p.joined || p.seat != Seat::None || p.st != PState::Walk) continue;
    const bool nearHood = distXZ(p.pos, hoodPos()) < 3.2f, nearHopper = distXZ(p.pos, hopperPos()) < 3.5f;
    const bool boop = pressed(p, Btn::R) && p.held < 0 && !nearHood && !nearHopper;
    const bool kick = pressed(p, Btn::B) && p.held < 0;
    if (boop || kick) {
      Actor* best = nullptr; float bd = 1e9f;
      for (Actor& a : actors) {
        if (!a.alive) continue;
        float rc = reachOf(a);
        if (!inReach(p, a, rc)) continue;
        float d = distXZ(p.pos, a.pos);
        if (d < bd) { bd = d; best = &a; }
      }
      if (best) hitActor(*this, *best, p.pos);
    }
    // a wave (C-up) turns a hug attack into a dance
    if (pressed(p, Btn::CU)) {
      for (size_t ri = 0; ri < res.size(); ri++) {
        Resident& r = res[ri];
        if (r.st != ResState::Attack || distXZ(r.pos, p.pos) > 16.f) continue;
        r.st = ResState::Dance; r.t = 7.f;
        say(200 + (int)ri, "Oh, a boogie!", 2.2f);
        fx(FxKind::Note, r.pos + v3(0, 2.2f, 0), 6);
        reward(*this, r.pos, 6, "DANCE PARTY!", "He wanted a hug. Now he wants a dance.");
        break;
      }
    }
  }

  // ---- thrown things: dino, raccoon, dog, mower ----
  for (Actor& a : actors) {
    if (!a.alive || a.hitCd > 0.f) continue;
    if (!(a.k == ActorKind::Dino || a.k == ActorKind::Raccoon || a.k == ActorKind::Dog || a.k == ActorKind::Mower)) continue;
    if (a.k == ActorKind::Raccoon && a.state > 1) continue;
    float rr = a.k == ActorKind::Dino ? 2.5f : 1.9f;
    for (Item& it : items) {
      if (!it.alive || it.st != IState::Fly || it.thrownBy < 0 || it.forceFeed) continue;
      if (distXZ(it.pos, a.pos) < rr && it.pos.y < 3.2f) {
        it.thrownBy = -1;                 // counts once
        hitActor(*this, a, it.pos);
        break;
      }
    }
  }

  // ---- bees: water drives them off; the swarm leaving counts as beaten (spray, water or honks) ----
  bool bees = false; V3 beeAt{}; float beeLife = 0;
  for (Actor& a : actors) {
    if (!a.alive || a.k != ActorKind::Bees) continue;
    for (const Actor& g : actors) if (g.alive && g.k == ActorKind::Geyser && distXZ(g.pos, a.pos) < 7.f) a.hp -= dt * 0.7f;
    bees = true; beeAt = a.pos; beeLife = a.life;
  }
  if (!bees && c.beesWas && c.beesLife > 0.4f) reward(*this, c.beesAt, 6, "BEES GONE!", "The bees found a new hobby.");
  c.beesWas = bees; if (bees) { c.beesAt = beeAt; c.beesLife = beeLife; }

  // ---- sinkhole: whatever falls in makes it burp shut ----
  for (Actor& a : actors) {
    if (!a.alive || a.k != ActorKind::Sinkhole || a.t < 1.5f || a.life < 1.3f) continue;
    for (Item& it : items) {
      if (!it.alive || it.st != IState::Fly || it.vel.y < 13.5f || it.pos.y > 1.2f) continue;
      if (distXZ(it.pos, a.pos) < a.r * 0.85f) {
        a.life = 1.0f; sfx(Sfx::BurpBig, a.pos, 1.2f, 0.9f);
        reward(*this, a.pos, 5, "BUUURP! HOLE CLOSED!", "Something fell in. The hole burped shut.");
        break;
      }
    }
  }
}

}  // namespace cc
