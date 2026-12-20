// CLEAR: the one most urgent thing to do, for each person, and why the truck is losing health.
// Priority: truck panic, me burning, a hot thing in the hopper, fire, low truck health, then the chaos event nearby.
#include "sim/game.hpp"

namespace cc {

// ---------------------------------------------------------------- causes
Cause causeOf(const char* why) {
  std::string w = why ? why : "";
  if (w == "fire") return Cause::Fire;
  if (w == "hunger") return Cause::Hungry;
  if (w == "bump" || w == "mower" || w == "neighbour" || w == "cactus") return Cause::Bump;
  if (w == "overfill" || w == "burp") return Cause::Full;
  if (w == "boom" || w == "battery" || w == "zap" || w == "lightning") return Cause::Boom;
  if (w == "heat") return Cause::Hot;
  return Cause::Other;
}
const char* causeName(Cause c) {
  switch (c) {
    case Cause::Fire: return "FIRE"; case Cause::Hungry: return "HUNGRY"; case Cause::Bump: return "BUMP";
    case Cause::Full: return "TOO FULL"; case Cause::Boom: return "BOOM"; case Cause::Hot: return "TOO HOT"; case Cause::Other: return "OUCH";
    default: return "";
  }
}
const char* causeTip(Cause c) {
  switch (c) {
    case Cause::Fire: return "Grab the red bottle on the truck and hold R";
    case Cause::Hungry: return "Feed the truck: pick up stuff and throw it in";
    case Cause::Bump: return "Keep big things and animals away from the truck";
    case Cause::Full: return "Press R at the back when the needle is green";
    case Cause::Boom: return "Pull hot things out of the hopper with A";
    case Cause::Hot: return "Slow down and whack the engine with R";
    case Cause::Other: return "Whack the engine with R to fix it";
    default: return "";
  }
}
const char* causeGary(Cause c) {
  switch (c) {
    case Cause::Fire: return "I'M ON FIRE! SPRAY ME!";
    case Cause::Hungry: return "I'M STARVING! FEED ME!";
    case Cause::Bump: return "OUCH! STOP BUMPING ME!";
    case Cause::Full: return "I'M TOO FULL! CRUNCH ME!";
    case Cause::Boom: return "THAT WAS A BOOM! OUCH!";
    case Cause::Hot: return "I'M TOO HOT! SLOW DOWN!";
    default: return "I FEEL TERRIBLE! WHACK MY ENGINE!";
  }
}
const char* causeExplain(Cause c) {
  switch (c) {
    case Cause::Fire: return "FIRE hurts me! Grab the red bottle on my side and hold R.";
    case Cause::Hungry: return "I get sick when I'm hungry. Throw stuff in my mouth!";
    case Cause::Bump: return "Bumps hurt. Keep big things away from me.";
    case Cause::Full: return "If I eat too much I burp. Press R at the back to crunch.";
    case Cause::Boom: return "Hot things go BOOM. Pull them out with A!";
    case Cause::Hot: return "Fast driving makes me hot. Whack my engine with R.";
    default: return "Ouch! My engine can be whacked better with R.";
  }
}

void Game::clearHurt(const char* why, float amt) {
  if (cfg.practice) return;
  clr.recent[(int)causeOf(why)] += amt;
}

V3 Game::nearestExtinguisher(V3 from, bool* racked) const {
  V3 best{0, -1e6f, 0}; float bd = 1e9f;
  for (const Item& it : items) {
    if (!it.alive || it.id != ItemId::Extinguisher || it.st == IState::Held || it.st == IState::Stolen) continue;
    float d = distXZ(it.pos, from);
    if (d < bd) { bd = d; best = it.pos; if (racked) *racked = it.pinned >= 0; }
  }
  return best;
}

// ---------------------------------------------------------------- tips
namespace {
struct Cand { float prio; Tip t; };

Tip mk(TipKind k, V3 where, int btn, Ico ico, const char* text) {
  Tip t; t.kind = k; t.where = where; t.btn = btn; t.ico = (int)ico; t.text = text; return t;
}
}  // namespace

void Game::clearTips(float dt) {
  const bool live = outcome == Outcome::Running && !tr.exploded && phone.st != PhSt::Call;
  // ---- fires anywhere near the crew (the truck, things, burning crewmates) ----
  for (int pi = 0; pi < 2; pi++) {
    Player& p = pl[pi];
    Tip& T = clr.tip[pi];
    std::vector<Cand> cs;
    if (live && p.joined && p.ctl == Ctl::Human) {
      const V3 hood = hoodPos(), hopper = hopperMouth();
      const bool inCab = p.seat != Seat::None || p.st == PState::Cab;
      const bool heldExt = p.held >= 0 && p.held < (int)items.size() && (items[p.held].id == ItemId::Extinguisher || items[p.held].id == ItemId::Hose);
      const bool nearTruck = inCab || distXZ(p.pos, tr.pos) < 6.5f;
      // 1. the truck is about to blow
      if (tr.panic) {
        Tip t = inCab ? mk(TipKind::Panic, hood, (int)Btn::CD, Ico::Door, "OUT! TO THE ENGINE") : mk(TipKind::Panic, hood, (int)Btn::R, Ico::Wrench, "WHACK THE ENGINE");
        t.have = std::min(3, tr.whacks); t.need = 3; t.count = std::max(0.f, tr.panicT);
        cs.push_back({100.f, t});
      }
      // 2. I am burning
      if (p.st == PState::Burn && p.burn > 0.f) {
        Tip t = mk(TipKind::Burning, p.pos, (int)Btn::Z, Ico::Dive, "STOP, DROP, ROLL!"); t.marker = false;
        cs.push_back({90.f, t});
      }
      // 3. something hot in the hopper
      if (!inCab && !tr.hv.empty()) {
        float fuse = 1e9f; for (const Hv& h : tr.hv) fuse = std::min(fuse, h.fuse);
        if (fuse < 9.f) {
          Tip t = p.held >= 0 ? mk(TipKind::HotItem, hopper, (int)Btn::A, Ico::Drop, "DROP IT FIRST") : mk(TipKind::HotItem, hopper, (int)Btn::A, Ico::Pull, "PULL THE HOT THING");
          t.count = std::max(0.f, fuse);
          cs.push_back({80.f, t});
        }
      }
      // 4. fire
      if (!inCab) {
        V3 fireAt{}; float fd = 1e9f; bool any = false;
        auto see = [&](V3 at) { float d = distXZ(at, p.pos); if (d < fd) { fd = d; fireAt = at; any = true; } };
        if (tr.fire > 0.08f) see(tr.pos);
        for (const Item& it : items) if (it.alive && it.fire > 0.f && it.st != IState::Stolen && (distXZ(it.pos, tr.pos) < 20.f || distXZ(it.pos, p.pos) < 12.f)) see(it.pos);
        for (const Player& q : pl) if (q.joined && q.idx != p.idx && q.burn > 0.f && q.seat == Seat::None) see(q.pos);
        if (any) {
          if (heldExt) {
            Tip t = mk(TipKind::SprayFire, fireAt, (int)Btn::R, Ico::Spray, "HOLD TO SPRAY"); t.where.y = 0.5f;
            cs.push_back({70.f, t});
          } else {
            V3 e = nearestExtinguisher(p.pos);
            if (e.y > -1e5f) {
              Tip t = p.held >= 0 ? mk(TipKind::GrabExt, e, (int)Btn::A, Ico::Drop, "DROP, THEN GRAB IT") : mk(TipKind::GrabExt, e, (int)Btn::A, Ico::Hand, "FIRE! GRAB THE BOTTLE");
              cs.push_back({70.f, t});
            }
          }
        }
      }
      // 5. the truck is hurting: what is the cause, and the button for it
      if (!tr.panic) {
        if (tr.stab < 40.f) clr.lowHealth = true; else if (tr.stab >= 55.f) clr.lowHealth = false;
        if (clr.lowHealth) {
          Cause lc = clr.lastCause;
          Tip t;
          if (lc == Cause::Hungry && !inCab) t = mk(TipKind::Feed, hopper, (int)Btn::A, Ico::Feed, p.held >= 0 ? "THROW IT IN!" : "GRAB, THEN FEED IT");
          else if (lc == Cause::Full && !inCab) t = mk(TipKind::Crunch, hopper, (int)Btn::R, Ico::Crush, "CRUNCH IT!");
          else t = mk(TipKind::FixEngine, hood, (int)Btn::R, Ico::Wrench, "FIX THE ENGINE");
          cs.push_back({60.f, t});
        }
      }
      // 6. the chaos event next to me
      auto near = [&](V3 at) { return distXZ(at, p.pos); };
      for (const Actor& a : actors) {
        if (!a.alive) continue;
        float d = near(a.pos);
        if (d > 30.f) continue;
        float pr = 52.f - d * 0.4f;
        Tip t; bool ok = true;
        int have = 0, need = 0; clearProgress(a, have, need);
        V3 at = a.pos; at.y = 2.4f;
        switch (a.k) {
          case ActorKind::Dino: t = mk(TipKind::Dino, at, (int)Btn::R, Ico::Slap, "BOOP THE DINO"); at.y = 3.4f; t.where = at; break;
          case ActorKind::Raccoon: if (a.state > 1) ok = false; t = mk(TipKind::Thief, at, (int)Btn::R, Ico::Slap, "TICKLE THE THIEF"); break;
          case ActorKind::Dog: t = mk(TipKind::Thief, at, (int)Btn::R, Ico::Slap, "TICKLE THE THIEF"); break;
          case ActorKind::Bees:
            at.y = 2.2f;
            if (heldExt) t = mk(TipKind::Bees, at, (int)Btn::R, Ico::Spray, "SPRAY THE BEES");
            else if (nearTruck) t = mk(TipKind::Bees, at, (int)Btn::CU, Ico::Horn, "HONK AT THE BEES");
            else t = mk(TipKind::Bees, tr.pos + v3(0, 3.f, 0), (int)Btn::CU, Ico::Horn, "RUN TO THE TRUCK");
            break;
          case ActorKind::Mower: t = mk(TipKind::Mower, at, (int)Btn::R, Ico::Slap, "BOOP THE MOWER"); break;
          case ActorKind::Gulls:
            if (a.life <= 0.f) ok = false;
            t = nearTruck ? mk(TipKind::Gulls, tr.pos + v3(0, 5.f, 0), (int)Btn::CU, Ico::Horn, "HONK AT THE GULLS") : mk(TipKind::Gulls, tr.pos + v3(0, 3.f, 0), (int)Btn::CU, Ico::Horn, "RUN TO THE TRUCK");
            pr -= 6.f; break;
          case ActorKind::Geyser: t = a.state == 0 ? mk(TipKind::Hydrant, at, (int)Btn::R, Ico::Slap, "BOOP THE HYDRANT") : mk(TipKind::Hose, at, (int)Btn::R, Ico::Slap, "BOOP THE HOSE"); pr -= 4.f; break;
          case ActorKind::Sinkhole: at.y = 1.6f; t = mk(TipKind::Sinkhole, at, (int)Btn::B, Ico::Throw, "THROW THINGS IN"); pr -= 4.f; break;
          case ActorKind::Slick: at.y = 1.2f; t = mk(TipKind::Slick, at, -1, Ico::None, "SLIPPERY! GO AROUND"); pr = 28.f - d * 0.3f; if (a.t > 9.f || d > 14.f) ok = false; break;
          default: ok = false; break;
        }
        if (!ok) continue;
        t.have = have; t.need = need;
        cs.push_back({pr, t});
      }
      if (windT > 0.5f) { Tip t = mk(TipKind::Wind, p.pos, -1, Ico::None, "WINDY! HOLD ON"); t.marker = false; cs.push_back({26.f, t}); }
      for (size_t ri = 0; ri < res.size(); ri++) {
        const Resident& r = res[ri];
        if (r.st != ResState::Attack) continue;
        float d = distXZ(r.pos, p.pos); if (d > 30.f) continue;
        V3 at = r.pos; at.y = 2.9f;
        cs.push_back({52.f - d * 0.4f, mk(TipKind::Hug, at, (int)Btn::CU, Ico::Taunt, "WAVE AT HIM!")});
      }
      if (tr.jamT > 0.f) { Tip t = mk(TipKind::Jam, hopper, (int)Btn::R, Ico::Crush, "WHACK THE JAM"); t.have = clr.jamHits; t.need = 3; cs.push_back({56.f, t}); }
      if (tr.fx[(int)TFx::Brakes] > 0.f) cs.push_back({54.f, mk(TipKind::Brakes, hood, (int)Btn::R, Ico::Wrench, "FIX THE BRAKES")});
      if (tr.fx[(int)TFx::Polka] > 0.f) cs.push_back({44.f, mk(TipKind::Polka, hood, (int)Btn::R, Ico::Wrench, "FIX THE RADIO")});
    }
    // ---- pick one, with some stickiness so the card never flickers ----
    int bi = -1; float bp = -1.f; int ci = -1;
    for (int i = 0; i < (int)cs.size(); i++) {
      if (cs[i].t.kind == T.kind) ci = i;
      float v = cs[i].prio + (cs[i].t.kind == T.kind ? 1.5f : 0.f);
      if (v > bp) { bp = v; bi = i; }
    }
    if (ci >= 0 && bi != ci && T.age < 2.0f && cs[bi].prio < 85.f) bi = ci;   // keep what is shown for two seconds, unless it is an emergency
    if (bi < 0) {
      if (T.kind != TipKind::None) T.last = T.kind;
      T.kind = TipKind::None; T.age = 0; T.gone += dt;
    } else {
      Tip n = cs[bi].t;
      n.age = (n.kind == T.kind) ? T.age + dt : 0.f; n.gone = 0; n.last = T.last;
      n.dist = distXZ(n.where, p.pos);
      T = n;
    }
  }
}

// ---------------------------------------------------------------- everything together
void Game::updateClear(float dt) {
  if (cfg.practice) return;
  ClearState& c = clr;
  // causes
  const float k = std::exp(-dt * 0.5f);
  for (float& r : c.recent) r *= k;
  Cause top = Cause::None; float tv = 0.9f;
  for (int i = 1; i < (int)Cause::COUNT; i++) if (c.recent[i] > tv) { tv = c.recent[i]; top = (Cause)i; }
  if (top != Cause::None) { c.shown = top; c.shownT = 2.8f; if (top != Cause::Other) c.lastCause = top; }
  else c.shownT = std::max(0.f, c.shownT - dt);
  if (top != Cause::None && !(c.explained & (1u << (int)top)) && !tr.panic && !tr.exploded) {
    c.explained |= 1u << (int)top;
    say(100, causeExplain(top), 5.0f, true); garyCd = std::max(garyCd, 4.f);
  }
  // first fire of the shift: where the extinguishers are
  if (!(c.explained & (1u << (int)Cause::Fire)) && !tr.exploded) {
    bool fire = tr.fire > 0.1f;
    for (const Item& it : items) if (it.alive && it.fire > 0.f && distXZ(it.pos, tr.pos) < 20.f) fire = true;
    if (fire) { c.explained |= 1u << (int)Cause::Fire; c.fireSeenT = t; say(100, causeExplain(Cause::Fire), 5.0f, true); garyCd = std::max(garyCd, 4.f); }
  }
  // below about 35 the hood smokes and Gary complains about the real cause
  if (tr.stab < 35.f && !tr.exploded && outcome == Outcome::Running) {
    c.smokeT -= dt;
    if (c.smokeT <= 0.f) {
      c.smokeT = tr.stab < 20.f ? 0.1f : 0.2f;
      fx(FxKind::Smoke, hoodPos() + v3(0, 1.8f, 0), 2, v3(0, 3.f, 0), Color{70, 70, 80, 255}, 1.3f);
      if (tr.stab < 20.f) fx(FxKind::Spark, hoodPos() + v3(0, 1.4f, 0), 1, v3(0, 3.f, 0), Color{255, 230, 120, 255});
    }
    c.moanT -= dt;
    if (c.moanT <= 0.f && !tr.panic) { c.moanT = 10.f; say(100, causeGary(c.lastCause), 3.4f, true); garyCd = std::max(garyCd, 3.f); }
  } else c.moanT = std::min(c.moanT, 4.f);
  clearCounters(dt);
  clearTips(dt);
}

}  // namespace cc
