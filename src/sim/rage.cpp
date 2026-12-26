// Neighbour rage: precious things (gnomes, flamingos, BBQs...) belong to a house. Taking one makes the resident cross:
//   0 calm -> 1 suspicious stare -> 2 red face, steam, shaking fist -> 3 rampage (chase, slippers, tug of war,
//   tickling the truck, hanging on the truck). Bins and kerbside junk never anger anyone.
// Everything here is bounded: every state has a timer, chasers are capped, damage to the truck is capped, and rage
// alone can never blow the truck up. Kid mode makes chasers slower and throws rarer.
#include "sim/game.hpp"
#include <cstdio>
#include <cstdlib>

namespace cc {

namespace {

constexpr float RAGE_MAX = 3.2f;
constexpr int MAX_CHASERS = 3;
constexpr float RAGE_TRUCK_CAP = 12.f;     // most stability the neighbours may take off the truck per shift
constexpr float RAGE_TRUCK_FLOOR = 40.f;   // ... and never below this

// The neighbours' bite on the truck: an absolute stability amount (not multiplied by the shift's damage factor),
// larger on the easy first shift where the crew has room to take it, small on the third night.
float neighbourBite(const Game& g, float base) {
  static const float k[3] = {1.0f, 0.6f, 0.2f};
  return base * shiftK(k, g.cfg.shift) / g.damageMul();
}

bool preciousOwned(const Item& it) { return it.alive && it.lot >= 0 && it.owned && !it.junk && isPrecious(it.id); }

int activeChasers(const Game& g) {
  int n = 0;
  for (const Resident& r : g.res) if (r.st == ResState::Chase || r.st == ResState::Tug || r.st == ResState::Tickle || r.st == ResState::Ride) n++;
  return n;
}

// walk around obstacles without a path planner: try the straight line, then fan out to either side
V3 steerAround(const Game& g, const Resident& r, V3 target, int bias) {
  V3 d = normXZ(target - r.pos);
  if (lenXZ(d) < 0.01f) return d;
  if (!g.world.segmentHitsObstacle(r.pos, r.pos + d * 2.0f, 0.5f)) return d;
  float s = (bias & 1) ? -1.f : 1.f;
  static const float angs[] = {0.45f, 0.9f, 1.4f, 2.0f, 2.6f};
  for (float a : angs) for (int k = 0; k < 2; k++) {
    V3 d2 = rotY(d, a * s * (k == 0 ? 1.f : -1.f));
    if (!g.world.segmentHitsObstacle(r.pos, r.pos + d2 * 2.0f, 0.5f)) return d2;
  }
  return d;
}

Player* thiefOf(Game& g, Resident& r) {
  if (r.thief >= 0 && r.thief < 2 && g.pl[r.thief].joined && g.pl[r.thief].ctl != Ctl::Away) return &g.pl[r.thief];
  Player* best = nullptr; float bd = 1e9f;
  for (Player& q : g.pl) if (q.joined && q.ctl != Ctl::Away) { float d = distXZ(q.pos, r.pos); if (d < bd) { bd = d; best = &q; } }
  if (best) r.thief = best->idx;
  return best;
}

void addRage(Game& g, int ri, float amt) {
  Resident& r = g.res[ri];
  float old = r.rage;
  r.rage = clampf(r.rage + amt, 0.f, RAGE_MAX);
  if (old < 1.f && r.rage >= 1.f) {
    g.st.rageStare++;
    g.say(200 + ri, rageLine(0, g.rng), 2.6f);
    g.sfx(Sfx::AngryGibber, r.pos, 0.9f + g.rng.f() * 0.3f, 0.6f);
    g.beat(43);
  }
  if (old < 2.f && r.rage >= 2.f) {
    g.st.rageSteam++;
    g.say(200 + ri, rageLine(1, g.rng), 2.6f);
    g.sfx(Sfx::KettleWhistle, r.pos, 0.9f + g.rng.f() * 0.2f, 0.7f);
    g.pop("STEAMING!", r.pos + v3(0, 3.1f, 0), Color{255, 110, 80, 255}, 1.1f);
    g.beat(44);
  }
}

float lerpRage(float a, float b, float t) { return a + (b - a) * t; }

}  // namespace

int Game::chaserOf(const Player& p, float within) const {
  int best = -1; float bd = within;
  for (int i = 0; i < (int)res.size(); i++) {
    const Resident& r = res[i];
    if ((r.st == ResState::Chase || r.st == ResState::Tug) && r.thief == p.idx && distXZ(r.pos, p.pos) < bd) { bd = distXZ(r.pos, p.pos); best = i; }
  }
  return best;
}

int Game::residentNear(V3 p, float rad) const {
  int best = -1; float bd = rad;
  for (int i = 0; i < (int)res.size(); i++) { float d = distXZ(res[i].pos, p); if (d < bd) { bd = d; best = i; } }
  return best;
}

// A precious item flies back to its yard along a ballistic arc (so the viewer sees it go home).
static void flyHome(Game& g, int itemIdx) {
  Item& it = g.items[itemIdx];
  float T = 1.5f;
  V3 d = it.homePos - it.pos;
  it.st = IState::Fly; it.h1 = it.h2 = -1; it.pinned = -1;
  it.vel = V3{d.x / T, (d.y + 0.5f * g.gravity() * T * T) / T, d.z / T};
  it.spinP = g.rng.range(-5.f, 5.f);
  it.pTaken = false; it.pGrace = 3.0f; it.thrownBy = -1; it.thrownT = 0; it.forceFeed = false;
  for (Player& q : g.pl) if (q.held == itemIdx) q.held = -1;
}

// Called by feedItem() before the item disappears into the hopper.
void Game::rageFed(const Item& it, int by) {
  if (it.lot < 0 || it.lot >= (int)res.size()) return;
  Resident& r = res[it.lot];
  const RageStyle& S = rageStyle(r.kind);
  r.fedId = (int)it.id; r.fedPts = itemDef(it.id).pts * 2; r.fedHome = it.homeSet ? it.homePos : r.home; r.fedT = 18.f;
  r.claim = -1; r.grudgeT = 45.f;
  if (by >= 0 && by < 2) r.thief = by;
  addRage(*this, it.lot, 1.7f * S.gain);
  if (r.st == ResState::Sleep) r.st = ResState::Idle;
  r.st = (r.st == ResState::Chase || r.st == ResState::Tug) ? r.st : ResState::Angry; r.t = std::max(r.t, 2.4f);
}

// An owned precious item vanished by other means (burned to a crisp, blown up...).
void Game::rageLost(int itemIdx) {
  const Item& it = items[itemIdx];
  if (!preciousOwned(it) || it.lot >= (int)res.size()) return;
  Resident& r = res[it.lot];
  addRage(*this, it.lot, 1.4f * rageStyle(r.kind).gain);
  r.claim = -1;
  if (r.thief < 0) { Player* tp = thiefOf(*this, r); (void)tp; }
  if (r.st == ResState::Sleep || r.st == ResState::Idle) { r.st = ResState::Angry; r.t = 3.f; }
}

// Hand a carried precious item back to its owner (A while standing next to them): hearts, a hug, a bonus.
bool Game::giveBack(Player& p, int ri) {
  if (p.held < 0 || ri < 0) return false;
  Item& it = items[p.held];
  if (!preciousOwned(it) || it.lot != res[ri].lot) return false;
  Resident& r = res[ri];
  int idx = p.held;
  dropHeld(p, true);
  it.pos = r.pos + fwdFromYaw(r.yaw) * 0.9f + v3(0, 1.0f, 0);
  flyHome(*this, idx);
  r.claim = -1; r.thief = -1; r.rage = std::min(r.rage, 0.5f); r.chaseT = 0;
  r.st = ResState::Hug; r.stunT = 2.4f; r.t = 2.4f; r.fallen = 0; r.cd2 = 12.f; r.tug = 0.5f;
  p.swing = 1.f; p.squash = -0.3f;
  st.returns++; p.givenBack++;
  score += 10; st.politeScore += 10; style += 10;
  tr.stab = std::min(tune::STAB_MAX, tr.stab + 2.f);    // the truck feels the neighbourly love
  fx(FxKind::Heart, r.pos + v3(0, 2.4f, 0), 10, v3(0, 3, 0));
  sfx(Sfx::Cheer, r.pos, 1.3f, 0.5f); sfx(Sfx::Ding, r.pos, 1.5f, 0.7f);
  say(200 + ri, rageLine(3, rng), 2.8f);
  pop("HUG! +10", r.pos + v3(0, 3.2f, 0), Color{255, 140, 190, 255}, 1.3f);
  beat(45);
  return true;
}

// C-up taunts: Dave's disco distracts chasers, Nana charms them, everyone else is just rude.
void Game::tauntRage(Player& p) {
  const CharDef& cd = charDef(p.ch);
  for (int ri = 0; ri < (int)res.size(); ri++) {
    Resident& r = res[ri];
    float d = distXZ(r.pos, p.pos);
    bool steaming = r.rage >= 1.9f && (r.st == ResState::Idle || r.st == ResState::Angry || r.st == ResState::Startled);
    bool chasing = r.st == ResState::Chase;
    if (!(chasing || steaming)) continue;
    if (cd.resLove <= 0.5f && d < 11.f) {          // Nana: "What a lovely hat, dear..."
      r.rage = std::min(r.rage, 0.6f); r.chaseT = 0; r.claim = -1;
      r.st = ResState::Hug; r.stunT = 2.6f; r.t = 2.6f; r.cd2 = 10.f;
      fx(FxKind::Heart, r.pos + v3(0, 2.4f, 0), 8, v3(0, 3, 0));
      say(200 + ri, "Aww, what a charming child!", 2.6f); pop("CHARMED!", r.pos + v3(0, 3.2f, 0), Color{255, 140, 190, 255}, 1.2f);
      sfx(Sfx::Cheer, r.pos, 1.4f, 0.4f);
      st.charmed++; beat(46);
    } else if (cd.idle == IdleKind::Dance && d < 14.f && chasing) {   // Dave: an irresistible boogie
      r.stunT = 3.5f; r.rage = std::max(0.f, r.rage - 0.4f);
      say(200 + ri, "Is that... a DISCO?!", 2.4f); pop("BOOGIE-FIED!", r.pos + v3(0, 3.2f, 0), Color{255, 150, 255, 255}, 1.2f);
      fx(FxKind::Note, r.pos + v3(0, 2.4f, 0), 6);
      st.charmed++; beat(46);
    }
  }
}

void Game::updateRage(float dt) {
  if (res.empty()) return;
  const int N = (int)res.size();
  static thread_local std::vector<int> claims;
  claims.assign(N, 0);

  // ---------------- precious items: stolen? carried away? home again?
  for (int i = 0; i < (int)items.size(); i++) {
    Item& it = items[i];
    if (!preciousOwned(it) || it.lot >= N) continue;
    Resident& r = res[it.lot];
    const RageStyle& S = rageStyle(r.kind);
    if (!it.homeSet) { it.homeSet = true; it.homePos = it.pos; }
    it.pGrace = std::max(0.f, it.pGrace - dt);
    bool held = it.st == IState::Held;
    bool away = held || it.st == IState::Fly || it.st == IState::Stolen || dist2XZ(it.pos, it.homePos) > 2.2f * 2.2f;
    if (!it.pTaken) {
      if (away && it.life > 1.f && it.pGrace <= 0) {
        int by = held ? it.h1 : (it.thrownT > 0 ? it.thrownBy : -1);
        if (by < 0 || by > 1 || !pl[by].joined) {
          float bd = 3.2f; by = -1;      // a player right next to it (bumped, dived into it)
          for (const Player& q : pl) if (q.joined && q.ctl != Ctl::Away && q.seat == Seat::None && distXZ(q.pos, it.pos) < bd) { bd = distXZ(q.pos, it.pos); by = q.idx; }
        }
        if (by < 0) continue;            // chaos knocked it about: nobody to blame yet
        it.pTaken = true; it.pAway = 0;
        r.thief = by; st.wantedScore += 1.f; pl[by].stolenN++;
        r.claim = i; r.grudgeT = 45.f;
        st.thefts++;
        if (r.st == ResState::Sleep) r.st = ResState::Idle;
        if (!rageBusy(r.st) && r.st != ResState::Attack) { r.st = ResState::Angry; r.t = 2.4f; }
        addRage(*this, it.lot, S.gain * 1.05f);
        say(200 + it.lot, S.grabLine, 2.4f);
        sfx(Sfx::AngryGibber, r.pos, 1.f + rng.f() * 0.3f, 0.7f);
        pop("!", r.pos + v3(0, 3.2f, 0), Color{255, 90, 70, 255}, 1.6f);
        beat(43);
      }
    } else {
      claims[it.lot]++;
      if (held && it.h1 >= 0) r.thief = it.h1;
      if (!away && it.st == IState::Rest) {   // somebody put it back
        it.pTaken = false;
        r.rage = std::max(0.f, r.rage - 1.0f); r.claim = -1; st.returns++;
        fx(FxKind::Heart, r.pos + v3(0, 2.4f, 0), 4, v3(0, 3, 0)); pop("Phew! Home again.", it.pos + v3(0, 1.8f, 0), Color{255, 160, 200, 255}, 0.9f);
      } else {
        if (held || it.st == IState::Fly) {
          it.pAway = 0;
          if (distXZ(it.pos, r.home) > 4.5f && r.st != ResState::Chase) addRage(*this, it.lot, 0.45f * S.gain * dt);
        } else {
          // left lying about: the owner collects it after a while
          it.pAway += dt;
          if (it.pAway > 11.f && it.st != IState::Planted) {
            flyHome(*this, i);
            sfx(Sfx::Whoosh, it.pos, 1.f, 0.5f);
            pop("(owner collects it)", it.pos + v3(0, 1.8f, 0), Color{220, 220, 255, 255}, 0.8f);
            claims[it.lot]--;
          }
        }
      }
    }
  }

  // ---------------- residents
  int chasers = activeChasers(*this);
  int robbed = 0;
  for (int ri = 0; ri < N; ri++) {
    Resident& r = res[ri];
    const RageStyle& S = rageStyle(r.kind);
    r.cd2 = std::max(0.f, r.cd2 - dt);
    r.fedT = std::max(0.f, r.fedT - dt);
    r.armT = std::max(0.f, r.armT - dt);
    r.stunT = std::max(0.f, r.stunT - dt);
    r.grudgeT = std::max(0.f, r.grudgeT - dt);
    if (r.grudgeT > 0 && r.rage >= 0.9f) robbed++;
    if (rageBusy(r.st)) { r.busyT += dt; maxRageBusy = std::max(maxRageBusy, r.busyT); } else r.busyT = 0;
    if (r.st == ResState::Attack) continue;       // Grandma's event handles herself
    float dn = std::min(distXZ(r.pos, tr.pos), nearestPlayerDist(r.pos));
    bool busy = rageBusy(r.st);
    if (!busy && dn > 90.f && claims[ri] == 0) { r.rage = std::max(0.f, r.rage - 0.3f * dt); continue; }

    switch (r.st) {
      case ResState::Chase: {
        Player* tp = thiefOf(*this, r);
        if (!tp) { r.st = ResState::Grumble; r.chaseT = 6.f; break; }
        float km = tp->kid ? 0.8f : 1.f;
        r.mob = mobActive;
        if (r.stunT <= 0) r.chaseT -= dt;
        // distracted by somebody else's gnome (a decoy) lying or flying nearby
        if (r.stunT <= 0) {
          for (int j = 0; j < (int)items.size(); j++) {
            const Item& o = items[j];
            if (!o.alive || !isPrecious(o.id) || j == r.claim || o.lot == r.lot || o.st == IState::Held) continue;
            if (o.id != ItemId::Gnome && o.id != ItemId::Flamingo && (r.fedId < 0 || (int)o.id != r.fedId)) continue;
            if (distXZ(o.pos, r.pos) < 3.2f && o.pos.y < 2.5f) {
              r.st = ResState::Hug; r.stunT = 3.2f; r.t = 3.2f; r.chaseT = 0; r.rage = std::max(0.f, r.rage - 1.4f); r.cd2 = 10.f;
              say(200 + ri, "Ooh! ANOTHER one! Close enough...", 2.8f); pop("DISTRACTED!", r.pos + v3(0, 3.2f, 0), Color{140, 255, 200, 255}, 1.2f);
              fx(FxKind::Heart, r.pos + v3(0, 2.4f, 0), 6, v3(0, 3, 0)); st.distracted++; beat(46);
              break;
            }
          }
          if (r.st != ResState::Chase) break;
        }
        bool inTruck = tp->seat != Seat::None;
        bool fetch = S.tickler && r.fedT > 0 && r.fedId >= 0;
        V3 target = (inTruck || fetch) ? hopperPos() : tp->pos;
        float d = distXZ(r.pos, target);
        float dTruck = distXZ(r.pos, tr.pos);
        if (r.chaseT <= 0 || distXZ(r.pos, r.home) > 58.f) {
          r.st = ResState::Grumble; r.chaseT = distXZ(r.pos, r.home) / 2.6f + 3.f; r.rage = std::min(r.rage, 1.4f); r.claim = -1;
          r.cd2 = 14.f; r.mob = false; r.thief = -1;
          say(200 + ri, rageLine(5, rng), 2.8f); st.giveUps++;
          break;
        }
        if (r.fallen > 0) { r.fallen = std::max(0.f, r.fallen - dt); break; }
        if (r.stunT > 0) { r.yaw = lerpAngle(r.yaw, r.yaw + 1.f, 0.1f); break; }
        // ---- throwing (telegraphed with a wind-up)
        if (S.proj != ProjKind::None && !inTruck && !fetch) {
          r.throwT -= dt;
          if (r.throwT <= 0 && r.armT <= 0 && d > 3.2f && d < 12.5f && !world.segmentHitsObstacle(r.pos, tp->pos, 0.2f)) {
            r.armT = 0.55f; r.throwT = S.throwCd * (tp->kid ? 1.7f : 1.f) * (r.mob ? 0.85f : 1.f) * rng.range(0.9f, 1.25f);
            sfx(Sfx::AngryGibber, r.pos, 1.2f + rng.f() * 0.3f, 0.45f);
          }
          if (r.armT > 0 && r.armT - dt <= 0) {   // release
            Proj pj; pj.alive = true; pj.owner = ri; pj.life = 2.5f;
            switch (S.proj) {
              case ProjKind::Sponge: pj.k = PKind::Sponge; break;
              case ProjKind::Pancake: pj.k = PKind::Pancake; break;
              case ProjKind::Laundry: pj.k = PKind::Laundry; break;
              case ProjKind::Balloon: pj.k = PKind::Balloon; break;
              case ProjKind::Hose: pj.k = PKind::Water; break;
              default: pj.k = PKind::Slipper; break;
            }
            V3 from = r.pos + v3(0, 1.5f, 0) + fwdFromYaw(r.yaw) * 0.4f;
            bool wet = pj.k == PKind::Water || pj.k == PKind::Balloon;
            float spd = pj.k == PKind::Water ? 17.f : 13.f;
            V3 lead = tp->pos + flat(tp->vel) * (distXZ(from, tp->pos) / spd) * 0.85f + v3(0, 1.0f, 0);
            float T = std::max(0.25f, distXZ(from, lead) / spd);
            float g = pj.k == PKind::Water ? 6.f : 14.f;
            pj.pos = from; pj.vel = V3{(lead.x - from.x) / T, (lead.y - from.y + 0.5f * g * T * T) / T, (lead.z - from.z) / T};
            pj.spin = rng.range(8.f, 14.f);
            projs.push_back(pj);
            sfx(pj.k == PKind::Water ? Sfx::Splash : Sfx::SlipperWhoosh, r.pos, 1.f + rng.f() * 0.2f, 0.8f); (void)wet;
            if (pj.k == PKind::Water) fx(FxKind::Water, from, 6, normXZ(lead - from) * 10.f + v3(0, 2, 0), Color{140, 200, 255, 255});
          }
        }
        // ---- running
        float sp = S.speed * km * (r.mob ? 1.06f : 1.f) * (r.armT > 0 ? 0.35f : 1.f);
        float stop = fetch ? 2.0f : (inTruck ? 3.0f : 1.25f);
        if (d > stop) {
          V3 dir = steerAround(*this, r, target, ri + r.stuckN);
          r.pos = r.pos + dir * (sp * dt);
          r.yaw = lerpAngle(r.yaw, yawFromDir(dir.x, dir.z), dampT(12.f, dt));
        } else {
          V3 dd = normXZ(target - r.pos); if (lenXZ(dd) > 0.01f) r.yaw = lerpAngle(r.yaw, yawFromDir(dd.x, dd.z), dampT(10.f, dt));
        }
        V3 nrm; world.resolveCircle(r.pos, 0.5f, &nrm);
        // never stuck: a quick progress check, sidestep once, then give up
        r.chkT += dt;
        if (r.chkT > 1.4f) {
          if (d > stop + 2.5f && distXZ(r.pos, r.chkPos) < 0.8f) {
            r.stuckN++;
            if (r.stuckN >= 3) { r.chaseT = 0; }
            else r.pos = r.pos + rightOf(r.yaw) * ((r.stuckN & 1) ? 1.4f : -1.4f);
          } else r.stuckN = std::max(0, r.stuckN - 1);
          r.chkT = 0; r.chkPos = r.pos;
        }
        // ---- tug of war
        if (S.tugPull > 0 && d < 1.8f && !inTruck && tp->st == PState::Walk && tp->held >= 0 && tp->held < (int)items.size() && preciousOwned(items[tp->held]) && items[tp->held].lot == r.lot) {
          r.st = ResState::Tug; r.tug = tp->kid ? 0.62f : 0.5f; r.tugT = 0;
          tp->st = PState::Tug; tp->stT = 0; tp->vel = v3();
          V3 dd = normXZ(r.pos - tp->pos); if (lenXZ(dd) < 0.01f) dd = fwdFromYaw(tp->yaw);
          tp->yaw = tp->visYaw = yawFromDir(dd.x, dd.z); r.yaw = yawFromDir(-dd.x, -dd.z);
          r.pos = tp->pos + dd * 1.35f;
          st.tugs++;
          sfx(Sfx::TugCreak, tp->pos, 1.f, 0.9f);
          pop("TUG OF WAR! MASH!", tp->pos + v3(0, 3.2f, 0), Color{255, 230, 60, 255}, 1.3f);
          beat(47);
          break;
        }
        // ---- the tickle raid: they stay on the ground, the truck has to sneeze their thing out
        if (fetch && d < 2.6f) {
          r.st = ResState::Tickle; r.rideT = 2.6f;
          sfx(Sfx::Whoosh, r.pos, 0.8f, 0.8f);
          pop("MY " + std::string(itemDef(r.fedId).name).substr(0, 14) + "!", hopperMouth() + v3(0, 2.4f, 0), Color{255, 120, 90, 255}, 1.2f);
          st.hopperRaids++;
          break;
        }
        // ---- hanging on the truck
        if (S.rider && dTruck < 5.8f && std::fabs(tr.speed) < 7.f && !tr.exploded && (inTruck || dist2XZ(tp->pos, tr.pos) < 100.f)) {
          r.st = ResState::Ride; r.rideT = tp->kid ? 4.5f : 7.f; r.bangT = 0.6f;
          st.rides++;
          sfx(Sfx::Pop, r.pos, 0.8f, 0.8f); pop("HOPS ON THE TRUCK!", r.pos + v3(0, 3.2f, 0), Color{255, 120, 90, 255}, 1.1f);
          break;
        }
        // mild stomping at the truck for everyone else
        if (inTruck && d <= stop && rng.chance(dt * 0.5f)) { sfx(Sfx::SlipperSlap, hopperPos(), 1.2f, 0.4f); pop("*boop*", hopperPos() + v3(0, 2.6f, 0), Color{220, 220, 220, 255}, 0.8f); }
        break;
      }
      case ResState::Tug: {
        Player* tp = thiefOf(*this, r);
        if (!tp || tp->st != PState::Tug) {   // something else happened to the player (tumbled by a goose...)
          r.st = ResState::Chase; r.stunT = 0.8f; break;
        }
        float km = tp->kid ? 0.6f : 1.f;
        r.tugT += dt;
        float wob = 1.f + 0.35f * std::sin(r.tugT * 9.f);
        r.tug -= S.tugPull * wob * km * dt;
        if (pressed(*tp, Btn::A)) r.tug += tp->kid ? 0.115f : 0.08f;
        r.tug = clampf(r.tug, 0.f, 1.f);
        tp->vel = v3(); tp->pos.y = 0;
        if (std::fmod(r.tugT, 0.55f) < dt) { sfx(Sfx::TugCreak, tp->pos, 0.9f + r.tug * 0.5f, 0.6f); fx(FxKind::Sweat, tp->pos + v3(0, 2.1f, 0), 2); }
        r.rage = std::max(r.rage, 2.6f);
        bool playerWins = r.tug >= 1.f || (r.tugT > 8.f && r.tug > 0.5f);
        bool residentWins = r.tug <= 0.f || r.tugT > 8.f;
        if (playerWins) {
          V3 away = normXZ(r.pos - tp->pos); if (lenXZ(away) < 0.01f) away = fwdFromYaw(r.yaw);
          tp->st = PState::Walk; tp->squash = -0.4f;
          r.st = ResState::Chase; r.fallen = 2.0f; r.pos = r.pos + away * 2.2f; r.chaseT = std::max(2.f, r.chaseT - 2.5f);
          st.tugsWon++;
          sfx(Sfx::Pop, r.pos, 0.8f, 1.f); sfx(Sfx::Bonk, r.pos, 1.2f, 0.7f);
          pop("YANK!", tp->pos + v3(0, 3.f, 0), Color{140, 255, 160, 255}, 1.4f);
          fx(FxKind::Star, r.pos + v3(0, 2.0f, 0), 6, v3(0, 1, 0));
          beat(48);
        } else if (residentWins) {
          int idx = tp->held;
          tp->st = PState::Walk; tp->squash = 0.5f;
          if (idx >= 0 && idx < (int)items.size() && items[idx].alive) { dropHeld(*tp, true); items[idx].pos = r.pos + v3(0, 1.4f, 0); flyHome(*this, idx); }
          tp->vel = normXZ(tp->pos - r.pos) * 3.f; tp->dizzy = 1.2f;
          r.st = ResState::Hug; r.stunT = 2.2f; r.t = 2.2f; r.rage = 0.7f; r.claim = -1; r.chaseT = 0; r.cd2 = 12.f;
          sfx(Sfx::Cheer, r.pos, 1.f, 0.5f);
          say(200 + ri, "HA! MINE! MINE AGAIN!", 2.6f); pop("TUG LOST!", tp->pos + v3(0, 3.f, 0), Color{255, 140, 100, 255}, 1.3f);
          fx(FxKind::Heart, r.pos + v3(0, 2.4f, 0), 5, v3(0, 3, 0));
          st.returns++;
          beat(48);
        }
        break;
      }
      case ResState::Tickle: {
        const float side = ri % 2 ? 1.f : -1.f, was = r.rideT;
        r.rideT -= dt;
        r.pos = toWorld(V3{side * 0.35f, 0, tune::HOPPER_LOCAL_Z - 2.0f}, tr.pos, tr.yaw); r.pos.y = 0;
        r.yaw = tr.yaw;
        tr.rumble = std::min(1.2f, tr.rumble + 0.35f * dt); tr.tummy = 1.f;
        tr.squash = 0.09f * std::sin(r.rideT * 26.f);      // the truck giggles
        if (rng.chance(dt * 4)) sfx(Sfx::Squeak, tr.pos, 1.3f + rng.f() * 0.5f, 0.45f);
        auto passed = [&](float at) { return was > at && r.rideT <= at; };
        if (passed(2.0f) || passed(1.3f)) { pop("TICKLE TICKLE!", r.pos + v3(0, 2.1f, 0), Color{255, 160, 220, 255}, 1.1f); fx(FxKind::Feather, hopperMouth(), 5); }
        if (passed(0.65f)) pop("AAAH... AAAH...", hopperMouth() + v3(0, 0.2f, 0), Color{255, 230, 60, 255}, 1.3f);
        if (r.rideT <= 0) {
          // the sneeze: their thing flies home to the yard and the draught sits them down
          V3 m = hopperMouth();
          int k = spawnItem((ItemId)r.fedId, m, v3(0, 0, 0), r.lot);
          Item& b = items[k];
          b.homePos = r.fedHome; b.homeSet = true; b.owned = true; b.life = 5.f; b.pTaken = true;
          flyHome(*this, k);
          score = std::max(0, score - r.fedPts);
          r.fedId = -1; r.fedT = 0; r.fedPts = 0;
          r.pos = toWorld(V3{side * 0.9f, 0, tune::HOPPER_LOCAL_Z - 3.1f}, tr.pos, tr.yaw); r.pos.y = 0;
          world.resolveCircle(r.pos, 0.5f);
          r.fallen = 1.4f; r.st = ResState::Hug; r.stunT = 2.0f; r.t = 2.0f; r.rage = 0.6f; r.claim = -1; r.cd2 = 12.f;
          if (tr.stab > RAGE_TRUCK_FLOOR && dmgBy["neighbour"] < RAGE_TRUCK_CAP) hurtTruck(neighbourBite(*this, 2.2f), "neighbour", m, true);
          tr.squash = -0.5f; tr.bounce = 1.f; tr.eyeSpin = 1.f; tr.mouth = 1.f; tr.chew = 1.f;
          sfx(Sfx::Sneeze, tr.pos, 0.8f, 1.f); sfx(Sfx::Spit, m, 1.f, 1.f);
          pop("CHOOO! GIVEN BACK!", m + v3(0, 1.6f, 0), Color{255, 170, 230, 255}, 1.4f);
          fx(FxKind::Goo, m, 10); fx(FxKind::Feather, m, 14); fx(FxKind::Heart, r.pos + v3(0, 2.4f, 0), 5, v3(0, 3, 0));
          st.returns++;
          beat(12);
        }
        break;
      }
      case ResState::Ride: {
        r.rideT -= dt; r.bangT -= dt;
        r.pos = toWorld(V3{(ri % 2 ? 0.9f : -0.9f), 0.55f, tune::HOPPER_LOCAL_Z - 0.85f}, tr.pos, tr.yaw);
        r.yaw = tr.yaw;
        if (r.bangT <= 0) {
          r.bangT = 1.25f;
          sfx(Sfx::SlipperSlap, r.pos, 0.7f + rng.f() * 0.3f, 0.8f);
          pop("BOP BOP! (pool noodle)", r.pos + v3(0, 3.f, 0), Color{255, 160, 80, 255}, 1.0f);
          fx(FxKind::Feather, r.pos + v3(0, 1.4f, 0), 4);
          if (tr.stab > RAGE_TRUCK_FLOOR && dmgBy["neighbour"] < RAGE_TRUCK_CAP) hurtTruck(neighbourBite(*this, 1.4f), "neighbour", r.pos, true);
          st.rageBangs++;
          tr.bounce = std::max(tr.bounce, 0.3f);
        }
        if (r.rideT <= 0 || std::fabs(tr.speed) > 8.f || tr.exploded) {
          r.st = ResState::Chase; r.fallen = 1.6f; r.chaseT = std::min(r.chaseT, 3.f);
          r.pos = toWorld(V3{(ri % 2 ? 2.4f : -2.4f), 0, tune::HOPPER_LOCAL_Z - 1.6f}, tr.pos, tr.yaw);
          sfx(Sfx::SlideDown, r.pos, 1.2f, 0.7f); pop("WHEEE... flop", r.pos + v3(0, 2.6f, 0), Color{200, 220, 255, 255}, 0.9f);
        }
        break;
      }
      case ResState::Hug: {
        r.rage = std::max(0.f, r.rage - 0.3f * dt);
        if (r.stunT <= 0) { bool far = distXZ(r.pos, r.home) > 2.5f; r.st = far ? ResState::Grumble : ResState::Idle; r.chaseT = distXZ(r.pos, r.home) / 2.6f + 3.f; }
        break;
      }
      case ResState::Grumble: {
        r.chaseT -= dt;
        V3 d = r.home - r.pos; d.y = 0; float l = lenXZ(d);
        if (l > 0.6f) { V3 dir = steerAround(*this, r, r.home, ri); r.pos = r.pos + dir * (2.6f * dt); r.yaw = lerpAngle(r.yaw, yawFromDir(dir.x, dir.z), dampT(8.f, dt)); world.resolveCircle(r.pos, 0.5f); }
        r.rage = std::max(0.f, r.rage - 0.22f * dt);
        if (l <= 0.8f || r.chaseT <= 0) { if (l > 3.f) r.pos = r.home; r.st = ResState::Idle; r.chaseT = 0; }
        break;
      }
      case ResState::Sleep: {
        if (r.rage >= 1.f) r.st = ResState::Idle;
        break;
      }
      default: {
        // calm-down and the build-up towards a rampage
        if (r.st == ResState::Flee || r.st == ResState::Cheer || r.st == ResState::Dance || r.st == ResState::Idle || r.st == ResState::Startled || r.st == ResState::Angry) {
          bool holding = claims[ri] > 0 || r.fedT > 0;
          if (!holding) r.rage = std::max(0.f, r.rage - S.cool * dt);
          else {
            // distance cools the temper (but never below suspicion while their thing is still away)
            Player* tp = (r.thief >= 0 && r.thief < 2 && pl[r.thief].joined) ? &pl[r.thief] : nullptr;
            float far = tp ? distXZ(tp->pos, r.pos) : 0.f;
            if (far > 40.f) r.rage = std::max(1.f, r.rage - 0.10f * dt);
            else if (r.rage > 2.0f && r.rage < 3.f && far > 20.f) r.rage = std::max(1.5f, r.rage - 0.04f * dt);
          }
          if (r.rage >= 1.9f && r.rage < 2.98f) {
            r.steamT -= dt;
            if (r.steamT <= 0 && dn < 30.f) { r.steamT = 3.2f + rng.f(); sfx(Sfx::KettleWhistle, r.pos, 0.9f + rng.f() * 0.25f, std::min(1.f, 0.9f - dn * 0.02f)); }
          }
          if (r.rage >= 2.98f) {
            Player* tp = thiefOf(*this, r);
            bool can = tp && r.cd2 <= 0 && chasers < MAX_CHASERS && distXZ(tp->pos, r.home) < 62.f;
            if (can) {
              r.st = ResState::Chase; r.chaseT = S.chase * (tp->kid ? 0.8f : 1.f) * (r.kind == ResKind::Grandma ? 1.f : 1.f);
              r.throwT = 1.2f; r.armT = 0; r.stunT = 0; r.fallen = 0; r.chkPos = r.pos; r.chkT = 0; r.stuckN = 0; r.waitT = 0; r.mob = mobActive;
              chasers++;
              st.rampages++;
              say(200 + ri, S.rampageLine, 3.f);
              sfx(Sfx::AngryGibber, r.pos, 0.85f + rng.f() * 0.2f, 1.f); sfx(Sfx::KettleWhistle, r.pos, 1.3f, 0.9f);
              pop("RAMPAGE!", r.pos + v3(0, 3.4f, 0), Color{255, 70, 50, 255}, 1.6f);
              doShake(0.25f);
              beat(49);
            } else {
              r.waitT += dt;
              if (r.waitT > 10.f) { r.waitT = 0; r.rage = 2.3f; }
            }
          }
        }
        break;
      }
    }
  }

  // ---------------- the mob: several robbed houses at once
  {
    if (!mobActive && robbed >= 2) { mobActive = true; mobT = 0; st.mobs++; pop("ANGRY MOB!", tr.pos + v3(0, 6.f, 0), Color{255, 90, 70, 255}, 1.8f); sfx(Sfx::AngryGibber, tr.pos, 0.7f, 0.9f); say(200 + 0, rageLine(4, rng), 2.8f); beat(50); }
    else if (mobActive && robbed < 1) { mobT += dt; if (mobT > 4.f) mobActive = false; }
    else mobT = 0;
    if (!mobActive) for (Resident& r : res) r.mob = false;
    else for (Resident& r : res) if (r.rage >= 1.2f || r.st == ResState::Chase) r.mob = true;
  }

  // ---------------- projectiles
  for (Proj& pj : projs) {
    if (!pj.alive) continue;
    float g = pj.k == PKind::Water ? 6.f : 14.f;
    pj.vel.y -= g * dt;
    pj.pos = pj.pos + pj.vel * dt;
    pj.ang += pj.spin * dt;
    pj.life -= dt;
    bool hit = false;
    for (Player& q : pl) {
      if (!q.joined || q.seat != Seat::None || q.st == PState::Cab) continue;
      if (distXZ(q.pos, pj.pos) < 0.85f && pj.pos.y > q.pos.y - 0.1f && pj.pos.y < q.pos.y + 2.1f) {
        if (q.st == PState::Dive) { if (rng.chance(0.15f)) pop("dodged!", q.pos + v3(0, 2.4f, 0), Color{140, 255, 200, 255}, 0.9f); continue; }
        if (q.st != PState::Walk) continue;
        hit = true;
        if (pj.k == PKind::Water || pj.k == PKind::Balloon) {
          q.soak = 3.f; q.vel = q.vel * 0.25f; q.squash = 0.4f;
          sfx(Sfx::Splash, q.pos, 1.3f, 0.9f); pop(pj.k == PKind::Balloon ? "SPLOOSH! (water balloon)" : "SPLOOSH!", q.pos + v3(0, 2.6f, 0), Color{140, 210, 255, 255}, 1.2f);
          fx(FxKind::Water, q.pos + v3(0, 1.4f, 0), 14, v3(0, 4, 0), Color{140, 200, 255, 255});
        } else {
          V3 imp = normXZ(pj.vel) * 2.5f + v3(0, 3.f, 0);
          sfx(pj.k == PKind::Slipper ? Sfx::SlipperSlap : Sfx::Splat, q.pos, 0.9f + rng.f() * 0.3f, 1.f);
          tumble(q, tune::TUMBLE_TIME * 0.35f, imp);       // a funny little flop, up again straight away
          const char* w = pj.k == PKind::Slipper ? "THWAP! (slipper)" : pj.k == PKind::Sponge ? "SPLORP! (wet sponge)" : pj.k == PKind::Pancake ? "SPLAT! (pancake)" : "FLOP! (wet laundry)";
          pop(w, q.pos + v3(0, 2.9f, 0), Color{255, 230, 60, 255}, 1.2f);
          if (pj.k == PKind::Pancake) fx(FxKind::Goo, q.pos + v3(0, 1.6f, 0), 8, v3(0, 2, 0), Color{235, 190, 110, 255});
          if (pj.k == PKind::Laundry) fx(FxKind::Sock, q.pos + v3(0, 1.8f, 0), 4, v3(0, 3, 0));
        }
        st.slipperHits++;
        beat(51);
        break;
      }
    }
    if (!hit && pj.pos.y <= 0.05f) { hit = true; fx(FxKind::Dust, pj.pos, 3); if (pj.k != PKind::Water) sfx(Sfx::Drop, pj.pos, 1.6f, 0.4f); }
    if (!hit && distXZ(pj.pos, tr.pos) < 3.0f && pj.pos.y < 3.f && truckSolidHit(pj.pos, 0.2f)) { hit = true; sfx(Sfx::Clang, pj.pos, 1.5f, 0.4f); }
    if (hit || pj.life <= 0) pj.alive = false;
  }
  while (!projs.empty() && !projs.back().alive) projs.pop_back();
  (void)lerpRage;
}

}  // namespace cc
