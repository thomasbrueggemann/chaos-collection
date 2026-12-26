// Phone calls in the world: the director (who may ring, and when), and what each decision does. See phonecall.hpp.
#include "sim/game.hpp"

namespace cc {

namespace {

constexpr Color YEL{255, 230, 60, 255}, ROSE{255, 140, 200, 255}, MINT{140, 255, 180, 255}, SKY{140, 210, 255, 255};

bool calmRes(const Resident& r) { return r.st == ResState::Idle && r.rage < 0.9f && r.fallen <= 0; }
bool crossRes(const Resident& r) { return (r.st == ResState::Idle || r.st == ResState::Angry || r.st == ResState::Startled || r.st == ResState::Grumble || r.st == ResState::Home) && r.fallen <= 0; }

// nobody stays cross: every neighbour who is merely angry or chasing walks home with a smile
void calmEverybody(Game& g) {
  for (Resident& r : g.res) {
    if (r.st == ResState::Tug || r.st == ResState::Tickle || r.st == ResState::Ride) continue;   // in the middle of something physical
    if (r.st == ResState::Chase || r.st == ResState::Grumble || r.st == ResState::Angry) { r.st = ResState::Home; r.t = 8.f; }
    r.rage = 0; r.lastLvl = 0; r.chaseT = 0; r.claim = -1; r.thief = -1; r.grudgeT = 0; r.waitT = 0;
  }
}
void everybodyDance(Game& g, float secs, float within = 45.f) {
  for (Resident& r : g.res) if ((r.st == ResState::Idle || r.st == ResState::Cheer || r.st == ResState::Startled) && distXZ(r.pos, g.tr.pos) < within) { r.st = ResState::Dance; r.t = secs; }
}
void heal(Game& g, float amt) { g.tr.stab = std::min(tune::STAB_MAX, g.tr.stab + amt); }

float groundSpeed(ExKind k) { return k == ExKind::Duckling ? 6.f : 7.f; }

// what a helper may carry away: bins for the animals, everything that lies about for the police
bool mayFetch(const Extra& e, const Item& it) {
  if (!it.alive || it.st != IState::Rest || it.pinned >= 0 || it.fire > 0 || it.junk || it.pTaken || it.id == ItemId::BinEmpty) return false;
  const int f = itemDef(it.id).flags;
  if (e.k == ExKind::Person) return !(f & (F_FIXED | F_TOOL | F_PRECIOUS | F_HEAVY)) || (f & F_BIN);
  return f & F_BIN;
}

}  // namespace

// ---------------------------------------------------------------- director
void Game::phoneEnable(uint32_t used) {
  if (phone.on) return;
  phone.on = true; phone.used = used;
  phone.rng.reseed(cfg.seed * 977u + (uint64_t)cfg.shift * 131u + 77u);
  phone.wait = phone.rng.range(5.f, 20.f);
}

void Game::phoneDisable() {
  if (phone.st != PhSt::Idle) phoneCancel();
  phone.on = false;
}

float Game::phoneTimeLeft() const {
  float d = std::max(0.f, world.dumpS - tr.s);
  return d / (autoMode() ? tune::AUTO_SPEED : 8.f);
}

bool Game::phoneDramatic() const {
  if (outcome != Outcome::Running || tr.panic || tr.exploded || mobActive || !tr.hv.empty() || tr.jamT > 0 || lightning > 0.1f) return true;
  if (zg.on || zg.shown) return true;      // the button gets the stage to itself
  if (tr.fx[(int)TFx::Brakes] > 0 || tr.fire > 0.75f || tr.stab < 14.f || windT > 0) return true;
  for (const Player& p : pl) if (p.joined && p.st != PState::Walk && p.st != PState::Cab && p.st != PState::Dive && p.st != PState::Swim) return true;
  for (const Resident& r : res) if (r.st == ResState::Tug || r.st == ResState::Tickle || r.st == ResState::Ride || r.st == ResState::Attack) return true;
  for (const Actor& a : actors) if (a.alive && (a.k == ActorKind::Rocket || a.k == ActorKind::Bees || a.k == ActorKind::Sinkhole)) return true;
  // somebody carrying a tree can still take a call; the heave that pulls it out and the gulp that eats it are left alone
  if (phone.mashT > 0 || pullingBig(pl[0]) || pullingBig(pl[1]) || up.gape > 0.05f) return true;
  return false;
}

bool Game::phoneFits(int sit, Caller& who, AnchorK& ak, int& anchor, int only) const {
  auto nearRes = [&](auto ok, float within) {
    int best = -1; float bd = within;
    for (int i = 0; i < (int)res.size(); i++) { if (i == phone.stuckRes || (only >= 0 && (int)res[i].kind != only) || !ok(res[i])) continue; float d = distXZ(res[i].pos, tr.pos); if (d < bd) { bd = d; best = i; } }
    return best;
  };
  auto resident = [&](int i) { if (i < 0) return false; who = (Caller)(int)res[i].kind; ak = AnchorK::Resident; anchor = i; return true; };
  auto visitor = [&](Caller c) { who = c; ak = AnchorK::Extra; anchor = -1; return true; };
  auto inCrew = [&](int ch) { for (const Player& p : pl) if (p.joined && p.ch == ch) return true; return false; };
  switch (sit) {
    case SIT_BIN: return resident(nearRes([&](const Resident& r) { return calmRes(r) && r.kind != ResKind::PoolSleeper && r.kind != ResKind::Grandma && r.kind != ResKind::Kite && r.kind != ResKind::GnomeFan; }, 24.f));
    case SIT_FIRE: who = Caller::Gary; ak = AnchorK::Truck; anchor = 0; return tr.fire > 0.06f;
    case SIT_GNOME: return resident(nearRes([&](const Resident& r) {
      if (!crossRes(r)) return false;
      if (r.rage >= 0.8f || r.fedT > 0) return true;
      for (const Item& it : items) if (it.alive && it.pTaken && it.lot == r.lot) return true;
      return false; }, 40.f));
    case SIT_GOOSE: {
      int k = nearRes([&](const Resident& r) { return calmRes(r) && r.kind == ResKind::Kite; }, 30.f);
      if (k >= 0) return resident(k);
      for (const Actor& a : actors) if (a.alive && a.k == ActorKind::Goose) return visitor(Caller::KiteKid);
      return false; }
    case SIT_WOBBLY: return (tr.stab < 62.f || tr.rumble > 0.5f || tr.fill > 0.85f) && visitor(Caller::Boss);
    case SIT_GARY: who = Caller::Gary; ak = AnchorK::Truck; anchor = 0; return t > 90.f && tr.fire < 0.02f;
    case SIT_PANCAKE: {
      int k = nearRes([&](const Resident& r) { return calmRes(r) && r.kind == ResKind::Grandma; }, 34.f);
      return k >= 0 ? resident(k) : visitor(Caller::Grandma); }
    case SIT_DUCKS: return !inCrew(5) && visitor(Caller::Dave);
    case SIT_BUTTON: return !inCrew(1) && st.itemsFed > 12 && visitor(Caller::SkinnyPete);
    case SIT_RACCOON: return t > 100.f && visitor(Caller::Raccoon);
    case SIT_ROBOT:
      for (const Player& p : pl) if (p.joined && p.ctl == Ctl::Buddy && (p.st == PState::Walk || p.st == PState::Cab)) { who = Caller::Buddy; ak = AnchorK::Player; anchor = p.idx; return true; }
      return false;
    case SIT_MAYOR: return housesServed * 5 >= nHouses * 2 && visitor(Caller::Boss);
    case SIT_POLICE: return t > 50.f && visitor(Caller::Police);
    case SIT_ZOO: return t > 50.f && visitor(Caller::Zoo);
    case SIT_NEWS: return t > 50.f && !goals.open && visitor(Caller::Reporter);
    case SIT_PIZZA: return !phone.has(PhFx::PizzaRain) && visitor(Caller::Hungry);
    default: return false;
  }
}

// Some situations stay true once they are true, or a visitor can always bring them along. The others depend on whom the truck
// happens to pass, so they are guessed from where it will be, and everything is checked again before it rings.
bool Game::phonePlanFits(AnchorK& ak, int& anchor) const {
  const CallPlan& L = phone.plan; Caller c = L.who;
  const bool neighbour = (int)L.who <= (int)Caller::Grandma && L.sit != SIT_PANCAKE && L.sit != SIT_GOOSE;
  if (phoneFits(L.sit, c, ak, anchor, neighbour ? (int)L.who : -1) && c == L.who) return true;
  if (L.sit == SIT_GNOME && lostOf(L.who)) { ak = AnchorK::Extra; anchor = -1; return true; }   // came after the truck to complain
  return false;
}

bool Game::phonePlanHopeless() const {
  const CallPlan& L = phone.plan;
  if (L.sit == SIT_GNOME) return !lostOf(L.who);
  if (L.sit == SIT_ROBOT) { for (const Player& p : pl) if (p.joined && p.ctl == Ctl::Buddy) return false; return true; }
  return false;
}

void Game::phonePlan(float in, bool steady) {
  PhoneSim& P = phone; const float then = t + in;
  const float s0 = tr.s + in * tune::AUTO_SPEED * 0.8f;          // about where the truck will be
  auto ahead = [&](auto ok) {
    int best = -1; float bd = 26.f;
    for (int i = 0; i < (int)res.size(); i++) { if (!calmRes(res[i]) || !ok(res[i].kind)) continue; float d = std::fabs(world.lots[res[i].lot].s - s0 - 6.f); if (d < bd) { bd = d; best = i; } }
    return best; };
  float w[SIT_COUNT]; Caller who[SIT_COUNT]; float tot = 0; bool fresh = false;
  for (int pass = 0; pass < 2 && tot <= 0; pass++) {
    for (int i = 0; i < SIT_COUNT; i++) {
      w[i] = 0; who[i] = Caller::Boss; AnchorK ak; int an; int k = -1;
      if ((pass == 0 && (P.used >> i & 1)) || (!P.log.empty() && P.log.back().sit == i)) continue;
      switch (i) {
        case SIT_FIRE: break;                                      // nobody can know that in advance
        case SIT_BIN: if (!steady && (k = ahead([](ResKind r) { return r != ResKind::PoolSleeper && r != ResKind::Grandma && r != ResKind::Kite && r != ResKind::GnomeFan; })) >= 0) { who[i] = (Caller)(int)res[k].kind; w[i] = 2.f; } break;
        case SIT_GOOSE: if (!steady && ahead([](ResKind r) { return r == ResKind::Kite; }) >= 0) { who[i] = Caller::KiteKid; w[i] = 2.f; } break;
        case SIT_GNOME: if (!P.lost.empty()) { const LostThing* l = &P.lost[0]; for (const LostThing& q : P.lost) if (q.t > l->t) l = &q; who[i] = (Caller)(int)res[l->lot].kind; w[i] = 4.f; } break;
        case SIT_WOBBLY: if (!steady && tr.stab < 55.f) w[i] = 3.f; break;
        case SIT_GARY: if (then > 92.f && tr.fire < 0.02f) { who[i] = Caller::Gary; w[i] = 1.f; } break;
        case SIT_RACCOON: break;                                   // paused until its new voice is in (the old one can sound rude)
        default: if (phoneFits(i, who[i], ak, an)) w[i] = i == SIT_MAYOR ? 2.f : i == SIT_ROBOT || i == SIT_POLICE || i == SIT_NEWS ? 3.f : 1.f; break;
      }
      tot += w[i];
    }
    fresh = pass == 1;
  }
  if (tot <= 0) return;
  if (fresh) P.used = 0;
  float r = P.rng.f() * tot; int pick = -1;
  for (int i = 0; i < SIT_COUNT; i++) { if (w[i] <= 0) continue; pick = i; r -= w[i]; if (r <= 0) break; }
  if (pick >= 0) P.plan = CallPlan{++P.ids, pick, who[pick], t, then};
}

bool Game::phoneRing(int sit, const CallPlan* plan) {
  PhoneSim& P = phone;
  if (P.st != PhSt::Idle || outcome != Outcome::Running) return false;
  Caller who = Caller::Boss; AnchorK ak = AnchorK::Extra; int an = -1; const int id = plan ? plan->id : -1;
  if (plan) { who = plan->who; if (!phonePlanFits(ak, an)) return false; }
  else if (!phoneFits(sit, who, ak, an)) {
    // scripted scenes and tests may ring at any time: fall back to a visitor, or to whoever fits by nature
    if (sit == SIT_FIRE || sit == SIT_GARY) { who = Caller::Gary; ak = AnchorK::Truck; an = 0; }
    else {
      static const Caller def[SIT_COUNT] = {Caller::Bob, Caller::Gary, Caller::Gladys, Caller::KiteKid, Caller::Boss, Caller::Gary, Caller::Grandma, Caller::Dave, Caller::SkinnyPete, Caller::Raccoon, Caller::Buddy, Caller::Boss,
        Caller::Police, Caller::Zoo, Caller::Reporter, Caller::Hungry};
      who = def[std::clamp(sit, 0, SIT_COUNT - 1)]; ak = AnchorK::Extra; an = -1;
      if (sit == SIT_BIN || sit == SIT_GNOME) {
        int b = -1; float bd = 1e9f;
        for (int i = 0; i < (int)res.size(); i++) if (res[i].kind != ResKind::PoolSleeper && res[i].st != ResState::Tug && res[i].st != ResState::Tickle && res[i].st != ResState::Ride && i != P.stuckRes) { float d = distXZ(res[i].pos, tr.pos); if (d < bd) { bd = d; b = i; } }
        if (b < 0) return false;
        who = (Caller)(int)res[b].kind; ak = AnchorK::Resident; an = b;
      }
      if (sit == SIT_ROBOT) for (const Player& p : pl) if (p.joined && p.ctl == Ctl::Buddy) { ak = AnchorK::Player; an = p.idx; }
    }
  }
  P.sit = sit; P.caller = who; P.ak = ak; P.ringT = 0; P.id = id >= 0 ? id : ++P.ids; P.calls++; P.plan.id = -1;
  P.used |= 1u << sit;
  if (ak == AnchorK::Extra) {
    float side = tr.latBlend >= 0 ? 1.f : -1.f;
    if (tr.nextStop < (int)world.stops.size()) side = -(float)world.stops[tr.nextStop].side;   // the far side of the truck, away from the work
    an = addExtra(ExKind::Person, ExJob::Stand, world.route.posAt(tr.s + 5.f, side * 6.0f), (int)side);
    P.ex[an].who = (int)who; P.ex[an].phone = true;
  }
  P.anchor = an;
  if (sit == SIT_BIN && ak == AnchorK::Resident) {
    Resident& r = res[an];
    P.stuckRes = an; r.st = ResState::Sleep; r.rage = 0;
    r.pos = world.route.posAt(world.lots[r.lot].s + 1.5f, world.lots[r.lot].side * 6.9f); r.pos.y = 0;
    sfx(Sfx::Bonk, r.pos, 0.8f, 1.f); pop("PLOMP!", r.pos + v3(0, 2.4f, 0), YEL, 1.5f); fx(FxKind::Dust, r.pos, 10);
  }
  P.log.push_back({t, t, sit, -1, false, false, phoneTimeLeft()});
  P.st = PhSt::Ringing;
  V3 at; if (phoneAnchorPos(at)) { pop("RING RING!", at + v3(0, 2.6f, 0), YEL, 1.4f); }
  beat(50);
  return true;
}

void Game::phoneAnswer() {
  if (phone.st == PhSt::Ringing) phone.st = PhSt::Call;
}

void Game::phoneCancel() {
  PhoneSim& P = phone;
  if (P.st == PhSt::Idle) return;
  P.st = PhSt::Idle; P.lastRingEnd = t; P.wait = P.rng.range(4.f, 18.f);
  if (!P.log.empty()) P.log.back().end = t;
  if (P.sit == SIT_BIN && P.stuckRes >= 0) { res[P.stuckRes].st = ResState::Idle; P.stuckRes = -1; }
  if (P.ak == AnchorK::Extra && P.anchor >= 0 && P.anchor < (int)P.ex.size()) { P.ex[P.anchor].phone = false; P.ex[P.anchor].life = 1.f; }
}

void Game::phoneResolve(int option, bool missed) {
  PhoneSim& P = phone;
  if (P.st == PhSt::Idle || P.sit < 0) return;
  const Situation& S = situation(P.sit);
  bool alone = option < 0 || option >= (int)S.options.size();
  if (alone) option = S.silly;
  P.st = PhSt::Idle; P.lastRingEnd = t; P.wait = P.rng.range(4.f, 18.f);
  if (!P.log.empty()) { CallLog& l = P.log.back(); l.end = t; l.opt = option; l.missed = missed; l.alone = alone; }
  if (P.ak == AnchorK::Extra && P.anchor >= 0 && P.anchor < (int)P.ex.size()) { Extra& e = P.ex[P.anchor]; e.phone = false; e.job = ExJob::Dance; e.life = 14.f; e.next = ExJob::Leave; }
  if (P.ak == AnchorK::Resident && P.stuckRes != P.anchor && P.anchor >= 0) { Resident& r = res[P.anchor]; if (r.st == ResState::Idle || r.st == ResState::Angry) { r.st = ResState::Cheer; r.t = 3.f; } }
  phoneApply(S.options[option].fx);
}

bool Game::phoneAnchorPos(V3& out) const {
  const PhoneSim& P = phone;
  switch (P.ak) {
    case AnchorK::Truck: out = tr.pos + v3(0, 2.8f, 0) + fwdFromYaw(tr.yaw) * 2.4f; return true;
    case AnchorK::Player: if (P.anchor < 0 || P.anchor > 1) return false; out = pl[P.anchor].pos; if (pl[P.anchor].st == PState::Cab) out = out + v3(0, 2.5f, 0); return true;
    case AnchorK::Resident: if (P.anchor < 0 || P.anchor >= (int)res.size()) return false; out = res[P.anchor].pos; return true;
    case AnchorK::Extra: if (P.anchor < 0 || P.anchor >= (int)P.ex.size()) return false; out = P.ex[P.anchor].pos; return true;
  }
  return false;
}

// ---------------------------------------------------------------- consequences
int Game::addExtra(ExKind k, ExJob j, V3 pos, int slot) {
  Extra e; e.k = k; e.job = j; e.pos = pos; e.pos.y = 0; e.slot = slot; e.yaw = tr.yaw;
  std::vector<Extra>& v = phone.ex;
  for (int i = 0; i < (int)v.size(); i++) if (!v[i].alive) { v[i] = e; return i; }
  v.push_back(e);
  return (int)v.size() - 1;
}

void Game::phoneApply(PhFx f) {
  PhoneSim& P = phone;
  P.any = true;
  P.fx[(int)f] = 0.001f;
  V3 tp = tr.pos, up = tp + v3(0, 4.f, 0);
  V3 back = fwdFromYaw(tr.yaw) * -1.f, rt = rightOf(tr.yaw);
  auto hats = [&](Hat h) { P.hat = h; P.hatT = t; };
  auto crowd = [&](ExKind k, ExJob j, int n, float dist, float life, ExJob next) {
    for (int i = 0; i < n; i++) {
      V3 at = tp + back * (dist + (i / 2) * 1.2f) + rt * ((i % 2 ? 1.f : -1.f) * (3.5f + P.rng.f() * 2.f));
      int e = addExtra(k, j, at, i);
      P.ex[e].life = life; P.ex[e].next = next; P.ex[e].t = P.rng.f() * 3.f;
      if (k == ExKind::Person) P.ex[e].who = P.rng.i(8);
    }
  };
  sfx(Sfx::Fanfare, tp, 1.1f, 0.7f);
  fx(FxKind::Star, up, 12);
  beat(51);
  switch (f) {
    case PhFx::Bandage: {
      int a = addExtra(ExKind::Ambulance, ExJob::Drive, tp + back * 26.f + rt * -4.6f, 0); P.ex[a].life = 20.f;
      crowd(ExKind::Medic, ExJob::Circle, 10, 16.f, 17.f, ExJob::Leave);
      P.ex.back().life = 1e9f;                                    // one of them likes it here and stays
      sfx(Sfx::Alarm, tp, 1.5f, 0.8f); pop("NEE-NAW NEE-NAW!", up, Color{255, 120, 140, 255}, 1.7f);
      hats(Hat::Bandage); heal(*this, 6.f);
      break; }
    case PhFx::Straw: sfx(Sfx::Slurp, tp, 1.f, 1.f); if (P.stuckRes >= 0) pop("SLUUURP!", res[P.stuckRes].pos + v3(0, 3, 0), ROSE, 1.5f); break;
    case PhFx::TugOut: P.mash = 0.15f; P.mashT = 9.f; sfx(Sfx::TugCreak, tp, 1.f, 1.f); break;
    case PhFx::DuckBrigade: {
      int a = addExtra(ExKind::DuckEngine, ExJob::Drive, tp + back * 26.f + rt * -4.6f, 0); P.ex[a].life = 18.f;
      crowd(ExKind::Duckling, ExJob::Circle, 8, 15.f, 15.f, ExJob::Parade);
      applyReaction(Reaction::Foam, tp, -1); tr.fire = 0; tr.heat = 0;
      for (Item& it : items) if (it.alive && it.fire > 0) { it.fire = 0; st.extinguished++; fx(FxKind::Foam, it.pos + v3(0, 1, 0), 10); }
      for (int i = 0; i < 6; i++) fx(FxKind::Foam, tp + rotY(v3(0, 0.6f, 5.f), i * 1.05f), 14, v3(0, 2, 0));
      pop("QUACK! QUACK! FOAM!", up, SKY, 1.7f); sfx(Sfx::Squeak, tp, 1.4f, 1.f);
      break; }
    case PhFx::Marshmallow: tr.fire = 0; tr.heat = 0; tr.squash = 1.f; sfx(Sfx::Squelch, tp, 0.6f, 1.f); pop("FLOMP!", up, Color{255, 245, 250, 255}, 2.f); fx(FxKind::Smoke, up, 16); doShake(0.5f);
      crowd(ExKind::Person, ExJob::Parade, 5, 9.f, 40.f, ExJob::Leave); break;
    case PhFx::Cake: tr.fire = 0; applyReaction(Reaction::Party, tp, -1); hats(Hat::Party); everybodyDance(*this, 10.f); pop("HAPPY BIRTHDAY TO ME!", up, ROSE, 1.8f); break;
    case PhFx::GnomesHome:
      for (int i = 0; i < (int)items.size(); i++) {
        Item& it = items[i];
        if (!it.alive || !it.pTaken) continue;
        for (Player& q : pl) if (q.held == i) q.held = -1;
        fx(FxKind::Heart, it.pos + v3(0, 1, 0), 8);
        it.pos = it.homeSet ? it.homePos : it.pos; it.vel = v3(); it.st = IState::Rest; it.h1 = it.h2 = -1; it.pTaken = false; it.pGrace = 3.f; it.fire = 0; it.forceFeed = false;
        fx(FxKind::Confetti, it.pos + v3(0, 1, 0), 16); pop("HOME!", it.pos + v3(0, 2, 0), MINT, 1.3f);
      }
      for (Resident& r : res) r.fedT = 0;
      calmEverybody(*this); everybodyDance(*this, 6.f); score += 15;
      break;
    case PhFx::GeraldBoss: calmEverybody(*this); sfx(Sfx::Boing, tp, 0.6f, 1.f); pop("I AM THE BOSS.", up + v3(0, 2, 0), Color{255, 120, 110, 255}, 1.6f); doShake(0.4f); break;
    case PhFx::GnomeArmy: calmEverybody(*this); crowd(ExKind::Gnome, ExJob::Parade, 26, 8.f, 1e9f, ExJob::Leave); pop("HUT HUT HUT!", up, YEL, 1.8f); break;
    case PhFx::Parade: crowd(ExKind::Goose, ExJob::Parade, 12, 8.f, 1e9f, ExJob::Leave); polkaT = std::max(polkaT, 30.f); hats(Hat::Marching); everybodyDance(*this, 10.f); sfx(Sfx::GooseHonk, tp, 1.f, 1.f); pop("HONK! HONK! TA-DAAA!", up, YEL, 1.8f); break;
    case PhFx::GooseHelpers: case PhFx::RaccoonCrew: {
      bool goose = f == PhFx::GooseHelpers;
      size_t n0 = P.ex.size(); (void)n0;
      crowd(goose ? ExKind::Goose : ExKind::Raccoon, ExJob::Fetch, 5, 7.f, 70.f, ExJob::Parade);
      for (Extra& e : P.ex) if (e.alive && e.job == ExJob::Fetch) e.quota = 2;
      sfx(goose ? Sfx::GooseHonk : Sfx::Chitter, tp, 1.1f, 1.f); pop(goose ? "WILL WORK FOR BREAD!" : "CHIT CHIT! (first day!)", up, YEL, 1.6f);
      break; }
    case PhFx::GooseKing: hats(Hat::None); everybodyDance(*this, 8.f); sfx(Sfx::GooseHonk, tp, 0.7f, 1.f); pop("HONK. (you may bow)", up + v3(0, 1, 0), YEL, 1.7f); fx(FxKind::Feather, up, 24, v3(0, 3, 0)); crowd(ExKind::Person, ExJob::Circle, 5, 8.f, 14.f, ExJob::Leave); break;
    case PhFx::Tape: heal(*this, 6.f); tr.rumble = std::min(tr.rumble, 0.3f); sfx(Sfx::RecordScratch, tp, 1.3f, 0.9f); pop("SKRRRRTCH!", up, ROSE, 1.8f); crowd(ExKind::Person, ExJob::Circle, 3, 7.f, 10.f, ExJob::Leave); break;
    case PhFx::Balloons: heal(*this, 4.f); tr.rumble = std::min(tr.rumble, 0.3f); sfx(Sfx::SlideUp, tp, 0.8f, 1.f); pop("WHEEEE!", up + v3(0, 2, 0), SKY, 1.8f); break;
    case PhFx::GroupHug: heal(*this, 6.f); calmEverybody(*this); crowd(ExKind::Person, ExJob::Hug, 12, 9.f, 18.f, ExJob::Leave); tr.fx[(int)TFx::Blush] = 18.f; sfx(Sfx::Cheer, tp, 1.2f, 1.f); pop("GROUP HUG!", up, ROSE, 1.9f); fx(FxKind::Heart, up, 20); break;
    case PhFx::Holiday: heal(*this, 2.f); sfx(Sfx::Splash, tp, 1.f, 0.9f); pop("QUACK. (I drive now.)", up + v3(0, 1, 0), YEL, 1.7f); break;
    case PhFx::Karaoke: everybodyDance(*this, 20.f, 60.f); tr.fx[(int)TFx::Party] = 8.f; sfx(Sfx::Yowl, tp, 0.8f, 0.9f); pop("LA LA LAAAA!", up, ROSE, 2.f); break;
    case PhFx::Love: heal(*this, 4.f); tr.fx[(int)TFx::Blush] = 9999.f; fx(FxKind::Heart, up, 30); sfx(Sfx::Kaching, tp, 1.4f, 0.7f); pop("*BLUSH*", up, ROSE, 1.9f); break;
    case PhFx::PancakeRain: hats(Hat::Pancake); sfx(Sfx::Splat, tp, 1.f, 0.8f); pop("FLIP FLAP FLOP!", up, Color{240, 190, 100, 255}, 1.8f); break;
    case PhFx::Jumper: hats(Hat::Bobble); heal(*this, 2.f); sfx(Sfx::GrannyBlah, tp, 1.f, 0.9f); pop("SO ITCHY! SO WARM!", up, Color{255, 120, 110, 255}, 1.7f); break;
    case PhFx::Lullaby: hats(Hat::Nightcap); calmEverybody(*this); sfx(Sfx::JingleMenu, tp, 0.6f, 0.9f); pop("sleep tight...", up, Color{190, 200, 255, 255}, 1.7f); fx(FxKind::Zzz, up, 8); break;
    case PhFx::DuckHats: hats(Hat::Duck); sfx(Sfx::Squeak, tp, 1.5f, 1.f); pop("QUACK! QUACK! QUACK!", up, YEL, 1.8f); break;
    case PhFx::GiantDuck: { int e = addExtra(ExKind::GiantDuck, ExJob::Parade, tp + back * 20.f + rt * -5.f, 0); P.ex[e].life = 1e9f; sfx(Sfx::HornGoose, tp, 0.4f, 1.f); pop("MAMA?", tp + back * 14.f + v3(0, 5, 0), YEL, 2.2f); doShake(0.6f); break; }
    case PhFx::BubbleBath: heal(*this, 2.f); applyReaction(Reaction::Bubbles, tp, -1); sfx(Sfx::Splash, tp, 0.8f, 1.f); pop("BLUB BLUB BLUB!", up, SKY, 1.8f); for (int i = 0; i < 8; i++) fx(FxKind::Foam, tp + rotY(v3(0, 0.5f, 6.f), i * 0.8f), 10, v3(0, 2, 0)); break;
    case PhFx::Confetti: applyReaction(Reaction::Confetti, tp, -1); tr.fx[(int)TFx::Party] = 10.f; pop("POOF!", up, ROSE, 2.f); break;
    case PhFx::Flowers: sfx(Sfx::JingleMenu, tp, 1.2f, 0.9f); fx(FxKind::Leaf, up, 30, v3(0, 4, 0), Color{255, 150, 200, 255}); pop("ROSES! FROM THE BOTTOM!", up, ROSE, 1.7f); break;
    case PhFx::Socks: applyReaction(Reaction::Socks, tp, -1); pop("SOCKVALANCHE!", up, Color{255, 130, 130, 255}, 1.9f); break;
    case PhFx::RaccoonDisco: { for (int i = 0; i < 5; i++) { int e = addExtra(ExKind::Raccoon, ExJob::Dance, tp + rotY(v3(0, 0, 6.f), i * 1.25f), i); P.ex[e].life = 1e9f; } everybodyDance(*this, 25.f, 60.f); tr.fx[(int)TFx::Party] = 15.f; polkaT = std::max(polkaT, 25.f); pop("UNTZ UNTZ UNTZ!", up, ROSE, 1.9f); break; }
    case PhFx::PizzaRain: sfx(Sfx::Splat, tp, 0.8f, 0.9f); pop("100 x MARGHERITA!", up, Color{255, 170, 70, 255}, 1.8f); break;
    case PhFx::Wedding: { int e = addExtra(ExKind::Fridge, ExJob::Parade, tp + back * 9.f + rt * -4.f, 0); P.ex[e].life = 1e9f; P.ex[e].who = 1; crowd(ExKind::Person, ExJob::Parade, 6, 11.f, 45.f, ExJob::Leave); fx(FxKind::Heart, up, 24); fx(FxKind::Confetti, up, 40); sfx(Sfx::Cheer, tp, 1.f, 1.f); pop("I DO! (hummmm)", up, ROSE, 1.8f); break; }
    case PhFx::FridgeDance: { for (int i = 0; i < 6; i++) { int e = addExtra(ExKind::Fridge, ExJob::Dance, tp + rotY(v3(0, 0, 6.f), i * 1.05f), i); P.ex[e].life = 1e9f; } everybodyDance(*this, 15.f); polkaT = std::max(polkaT, 25.f); sfx(Sfx::Rattle, tp, 1.f, 1.f); pop("SHAKE THE SHELVES!", up, SKY, 1.8f); break; }
    case PhFx::Moustaches: hats(Hat::Moustache); sfx(Sfx::Whistle, tp, 0.8f, 0.9f); pop("HOW DISTINGUISHED.", up, Color{230, 190, 140, 255}, 1.7f); break;
    case PhFx::RedCarpet: everybodyDance(*this, 6.f); crowd(ExKind::Person, ExJob::Parade, 8, 8.f, 60.f, ExJob::Leave); sfx(Sfx::Cheer, tp, 1.f, 1.f); fx(FxKind::Glitter, up, 40); pop("BRAVO! BRAVO!", up, Color{255, 90, 90, 255}, 1.9f); P.trail.clear(); break;
    case PhFx::Sheep: crowd(ExKind::Sheep, ExJob::Parade, 8, 8.f, 1e9f, ExJob::Leave); sfx(Sfx::HornMoo, tp, 1.7f, 1.f); pop("BAAA. (I'm a truck.)", up, Color{255, 255, 250, 255}, 1.8f); break;
    case PhFx::Crowns: hats(Hat::Crown); fx(FxKind::Glitter, up, 40); fx(FxKind::Coin, up, 12); pop("YOUR MAJESTIES!", up, YEL, 1.9f); break;
    case PhFx::AllFine: sfx(Sfx::Whistle, tp, 1.1f, 0.9f); pop("NOTHING TO SEE HERE!", up, SKY, 1.6f); break;      // and nothing happens, as promised
    case PhFx::Police: {
      int a = addExtra(ExKind::PoliceCar, ExJob::Drive, tp + back * 26.f + rt * -4.6f, 0); P.ex[a].life = 58.f;
      crowd(ExKind::Person, ExJob::Fetch, 6, 15.f, 55.f, ExJob::Dance);
      for (Extra& e : P.ex) if (e.alive && e.k == ExKind::Person && e.job == ExJob::Fetch) { e.quota = 4; e.who = (int)Caller::Police; }
      calmEverybody(*this); heal(*this, 6.f); tr.fire = 0; tr.heat = 0;
      for (Item& it : items) if (it.alive && it.fire > 0 && distXZ(it.pos, tp) < 40.f) { it.fire = 0; fx(FxKind::Foam, it.pos + v3(0, 1, 0), 8); }
      sfx(Sfx::Alarm, tp, 1.3f, 0.8f); pop("WEE-OO! WEE-OO! BROOMS OUT!", up, SKY, 1.8f);
      break; }
    case PhFx::Penguins: crowd(ExKind::Penguin, ExJob::Parade, 14, 8.f, 1e9f, ExJob::Leave); everybodyDance(*this, 6.f); sfx(Sfx::Squeak, tp, 0.8f, 1.f); pop("WADDLE WADDLE!", up, SKY, 1.8f); break;
    case PhFx::PenguinCrew:
      crowd(ExKind::Penguin, ExJob::Fetch, 6, 7.f, 70.f, ExJob::Parade);
      for (Extra& e : P.ex) if (e.alive && e.k == ExKind::Penguin && e.job == ExJob::Fetch) e.quota = 2;
      sfx(Sfx::Squeak, tp, 0.8f, 1.f); pop("WILL WORK FOR FISH!", up, SKY, 1.7f); break;
    case PhFx::PenguinDisco: { for (int i = 0; i < 8; i++) { int e = addExtra(ExKind::Penguin, ExJob::Dance, tp + rotY(v3(0, 0, 6.f), i * 0.8f), i); P.ex[e].life = 1e9f; } everybodyDance(*this, 20.f, 60.f); tr.fx[(int)TFx::Party] = 12.f; polkaT = std::max(polkaT, 25.f); pop("FLIPPERS UP!", up, SKY, 1.9f); break; }
    case PhFx::SuperStar: goals.golden = std::max(goals.golden, 60.f); crowd(ExKind::Person, ExJob::Circle, 5, 8.f, 25.f, ExJob::Leave); everybodyDance(*this, 8.f); sfx(Sfx::Cheer, tp, 1.f, 1.f); fx(FxKind::Glitter, up, 40); pop("SUPERSTAR! DOUBLE POINTS!", up, YEL, 1.9f); break;
    case PhFx::GateOpen: goals.open = true; sfx(Sfx::Cheer, tp, 1.2f, 0.9f); fx(FxKind::Confetti, up, 30); pop("THE GATE IS OPEN TODAY!", up, MINT, 1.9f); break;
    case PhFx::Magnet: sfx(Sfx::SlideUp, tp, 0.6f, 1.f); fx(FxKind::Glitter, up, 24); doShake(0.3f); pop("BZZZZT! COME HERE, TRASH!", up, SKY, 1.9f); break;
    default: break;
  }
  if (P.ex.size() > 90) P.ex.resize(90);
}

void Game::phoneFed(int lot, V3 at) {
  (void)lot;
  PhoneSim& P = phone;
  V3 up = at + v3(0, 1.5f, 0);
  if (P.has(PhFx::Confetti)) { fx(FxKind::Confetti, up, 40, v3(0, 7, 0)); fx(FxKind::Glitter, up, 14); sfx(Sfx::Pop, at, 0.7f, 0.9f); pop("POOF!", up + v3(0, 1.6f, 0), ROSE, 1.3f); score += 2; }
  if (P.has(PhFx::Flowers)) { fx(FxKind::Leaf, up, 24, v3(0, 6, 0), Color{255, 130, 190, 255}); fx(FxKind::Leaf, up, 12, v3(0, 5, 0), Color{255, 225, 90, 255}); score += 2; }
  if (P.has(PhFx::Socks)) { fx(FxKind::Sock, up, 16, v3(0, 9, 0)); pop("SOCKS!", up + v3(0, 1.6f, 0), Color{255, 130, 130, 255}, 1.1f); score += 2; }
  if (P.has(PhFx::Love)) { fx(FxKind::Heart, tr.pos + v3(0, 4.5f, 0), 8); score += 1; }
  if (P.has(PhFx::GeraldBoss)) { if (P.rng.chance(0.25f)) pop(P.rng.chance(0.5f) ? "GOOD WORK." : "I SAW THAT.", tr.pos + v3(0, 7.5f, 0), Color{255, 120, 110, 255}, 1.1f); score += 1; }
  if (P.has(PhFx::Straw) && P.stuckRes >= 0) { sfx(Sfx::Slurp, res[P.stuckRes].pos, 1.3f, 0.8f); pop("SLURP! (well done!)", res[P.stuckRes].pos + v3(0, 3.f, 0), ROSE, 1.1f); score += 3; }
}

// ---------------------------------------------------------------- helpers walking about
void Game::phoneExtras(float dt) {
  PhoneSim& P = phone;
  V3 fw = fwdFromYaw(tr.yaw), rt = rightOf(tr.yaw);
  V3 lead = tr.pos + rt * -5.0f + fw * 1.5f;            // the parade walks in the other lane
  std::array<int, (int)ExKind::COUNT> last; last.fill(-1);
  auto walk = [&](Extra& e, V3 to, float maxV, float stop) {
    V3 d = to - e.pos; d.y = 0; float l = lenXZ(d);
    float v = l > stop ? std::min(maxV, (l - stop) * 3.f + 0.6f) : 0.f;
    if (l > 60.f) { e.pos = to - fw * 12.f; return; }  // left far behind: hop back into view
    if (v > 0.01f && l > 1e-3f) { e.pos = e.pos + d * (std::min(v * dt, l) / l); e.yaw = lerpAngle(e.yaw, yawFromDir(d.x, d.z), dampT(9.f, dt)); }
    e.spd = v;
  };
  auto release = [&](Extra& e) {
    if (e.item >= 0 && e.item < (int)items.size() && items[e.item].alive && items[e.item].st == IState::Stolen) { items[e.item].st = IState::Fly; items[e.item].vel = v3(0, 3, 0); }
    e.item = -1;
  };
  float queue = 0;                                      // how far back along the parade the next one walks
  for (int i = 0; i < (int)P.ex.size(); i++) {
    Extra& e = P.ex[i];
    if (!e.alive) continue;
    e.t += dt; e.life -= dt;
    if (e.life <= 0 && e.job != ExJob::Leave) {
      if (e.job == ExJob::Fetch) release(e);
      e.job = e.next; e.life = e.job == ExJob::Leave ? 5.f : 1e9f; e.next = ExJob::Leave;
    } else if (e.life <= 0) { e.alive = false; continue; }
    switch (e.job) {
      case ExJob::Parade: {
        float gap = e.k == ExKind::GiantDuck ? 5.f : (e.k == ExKind::Gnome ? 0.9f : (e.k == ExKind::Duckling ? 0.9f : 1.5f));
        V3 to = lead - fw * (queue + gap * 0.5f);
        if (e.k == ExKind::Gnome || e.k == ExKind::Person) { to = to + rt * ((e.slot % 2) ? -0.9f : 0.f); queue += (e.slot % 2) ? gap : 0.f; } else queue += gap;
        walk(e, to, 9.f, 0.1f);
        if (e.spd < 0.8f) e.yaw = lerpAngle(e.yaw, tr.yaw, dampT(4.f, dt));
        break; }
      case ExJob::Circle: {
        float a = e.slot * 2.4f + e.t * (e.slot % 2 ? 0.9f : -0.8f);
        V3 to = tr.pos + rt * (std::sin(a) * (3.1f + (e.slot % 3) * 0.5f)) + fw * (std::cos(a) * (5.4f + (e.slot % 3) * 0.6f));
        walk(e, to, groundSpeed(e.k), 0.1f);
        if (P.rng.chance(dt * 0.35f)) {
          if (e.k == ExKind::Medic) { static const char* w[] = {"WRAP IT!", "SAY AAAH!", "ONE MORE BANDAGE!", "BE BRAVE, BUMPER!", "STICKER FOR YOU!"}; pop(w[P.rng.i(5)], e.pos + v3(0, 2.4f, 0), Color{255, 255, 255, 255}, 0.9f); fx(FxKind::Heart, e.pos + v3(0, 1.6f, 0), 2); }
          else if (e.k == ExKind::Duckling) { sfx(Sfx::Squeak, e.pos, 1.5f, 0.5f); fx(FxKind::Foam, e.pos + v3(0, 0.8f, 0), 6, v3(0, 2, 0)); }
        }
        break; }
      case ExJob::Hug: {
        float side = e.slot % 2 ? 1.f : -1.f; float z = -3.2f + (e.slot / 2) * 1.2f;
        V3 to = tr.pos + rt * (side * 1.95f) + fw * z;
        walk(e, to, 8.f, 0.05f);
        if (distXZ(e.pos, to) < 1.f) { e.yaw = yawFromDir(-rt.x * side, -rt.z * side); if (P.rng.chance(dt * 0.6f)) fx(FxKind::Heart, e.pos + v3(0, 1.8f, 0), 1); }
        break; }
      case ExJob::Dance: {
        V3 to = e.k == ExKind::Person ? e.pos : tr.pos + rotY(v3(0, 0, 1.f), tr.yaw + e.slot * 1.1f) * 5.6f;
        if (e.k != ExKind::Person) { V3 l = toLocal(to, tr.pos, tr.yaw); if (std::fabs(l.x) < 3.4f) l.x = l.x < 0 ? -3.4f : 3.4f; to = toWorld(l, tr.pos, tr.yaw); walk(e, to, 7.f, 0.3f); }
        if (e.spd < 1.f || e.k == ExKind::Person) e.yaw += dt * (e.slot % 2 ? 2.2f : -1.8f);
        if (P.rng.chance(dt * 0.3f)) fx(FxKind::Note, e.pos + v3(0, 2.2f, 0), 1);
        break; }
      case ExJob::Drive: {                               // an emergency vehicle: races up, stops next to the truck, then keeps pace
        V3 to = tr.pos + rt * -5.2f + fw * -1.0f;
        walk(e, to, 15.f, 0.2f); if (e.spd < 3.f) e.yaw = lerpAngle(e.yaw, tr.yaw, dampT(4.f, dt));
        break; }
      case ExJob::Stand: {                               // the caller on the pavement: strolls along when the truck rolls on
        float s = tr.s + 5.f; V3 to = world.route.posAt(s, e.slot * 6.0f);
        if (distXZ(e.pos, to) > 7.f) walk(e, to, 6.f, 3.f); else { e.spd = 0; V3 d = nearestHumanDist(e.pos) < 40.f ? pl[0].pos - e.pos : tr.pos - e.pos; e.yaw = lerpAngle(e.yaw, yawFromDir(d.x, d.z), dampT(5.f, dt)); }
        break; }
      case ExJob::Fetch: {
        if (e.item < 0) {
          if (e.fetched >= e.quota) { e.life = std::min(e.life, 0.5f); break; }
          int best = -1; float bd = 34.f;
          for (int k = 0; k < (int)items.size(); k++) {
            const Item& it = items[k];
            if (!mayFetch(e, it)) continue;
            if (distXZ(it.pos, tr.pos) > 34.f) continue;
            float d = distXZ(it.pos, e.pos); if (d < bd) { bd = d; best = k; }
          }
          if (best < 0) { walk(e, lead - fw * (2.f + e.slot * 1.4f), 8.f, 0.3f); break; }
          walk(e, items[best].pos, 6.5f, 0.2f);
          if (distXZ(e.pos, items[best].pos) < 1.0f) { e.item = best; items[best].st = IState::Stolen; items[best].h1 = -1; sfx(e.k == ExKind::Goose ? Sfx::GooseHonk : e.k == ExKind::Raccoon ? Sfx::Chitter : Sfx::Squeak, e.pos, 1.3f, 0.6f);
            static const char* cop[] = {"SWEEP SWEEP!", "YOU ARE UNDER A BROOM!", "FREEZE, BANANA!", "GOT YOU, STINKY!"};
            pop(e.k == ExKind::Goose ? "HONK! (mine!)" : e.k == ExKind::Raccoon ? "CHIT! (got it!)" : e.k == ExKind::Penguin ? "NOOT! (fish?)" : cop[P.rng.i(4)], e.pos + v3(0, 2, 0), YEL, 0.9f); }
        } else {
          Item& it = items[e.item];
          if (!it.alive || it.st != IState::Stolen) { e.item = -1; break; }
          V3 hp = hopperPos() - fw * 0.8f;
          walk(e, hp, 5.2f, 0.2f);
          it.pos = e.pos + v3(0, 1.0f, 0); it.vel = v3(); it.yaw = e.yaw;
          if (distXZ(e.pos, hp) < 1.3f && tr.jamT <= 0 && tr.fill < 0.7f && tr.rumble < 0.55f) {
            int k = e.item; e.item = -1; e.fetched++;
            items[k].st = IState::Fly; feedItem(k, -1);
          }
        }
        break; }
      case ExJob::Leave: {
        V3 away = e.deco ? fw : (rt * (e.slot % 2 ? 1.f : -1.f) - fw * 0.6f);
        bool car = e.k == ExKind::Ambulance || e.k == ExKind::DuckEngine || e.k == ExKind::PoliceCar;
        if (car) away = fw;
        e.pos = e.pos + away * ((car ? 15.f : 6.5f) * dt); e.yaw = lerpAngle(e.yaw, yawFromDir(away.x, away.z), dampT(6.f, dt)); e.spd = 6.f;
        break; }
    }
    if (!finite3(e.pos)) e.alive = false;
  }
  while (!P.ex.empty() && !P.ex.back().alive && !(P.st == PhSt::Ringing && P.ak == AnchorK::Extra && P.anchor == (int)P.ex.size() - 1)) P.ex.pop_back();
}

// ---------------------------------------------------------------- every step
void Game::phoneUpdate(float dt) {
  PhoneSim& P = phone;
  if (P.on) storyWatch();
  for (float& a : P.fx) if (a > 0) a += dt;
  if (!P.ex.empty()) phoneExtras(dt);

  // a neighbour in a bin stays in the bin, whatever else the street is up to
  if (P.stuckRes >= 0) {
    Resident& r = res[P.stuckRes];
    r.st = ResState::Sleep; r.rage = 0; r.fallen = 0; r.claim = -1;
    float ab = P.age(PhFx::Bandage);
    if (P.st == PhSt::Idle && ab > 6.f) {               // the paramedics got them out
      r.st = ResState::Cheer; r.t = 5.f; P.stuckRes = -1; sfx(Sfx::Pop, r.pos, 0.7f, 1.f); pop("PLOP! THANK YOU!", r.pos + v3(0, 2.8f, 0), MINT, 1.4f); fx(FxKind::Star, r.pos + v3(0, 1.5f, 0), 14);
    }
  }
  // "pull them out": everybody mashes A, the meter also creeps up by itself so it always works out
  if (P.mashT > 0) {
    P.mashT -= dt; P.mash += dt * 0.07f;
    for (Player& p : pl) if (p.joined && pressed(p, Btn::A)) { P.mash += 0.07f; if (P.stuckRes >= 0) fx(FxKind::Sweat, res[P.stuckRes].pos + v3(0, 1.8f, 0), 1); }
    P.tick2 -= dt;
    if (P.tick2 <= 0 && P.stuckRes >= 0) { P.tick2 = 0.8f; sfx(Sfx::TugCreak, res[P.stuckRes].pos, 0.8f + P.mash * 0.6f, 0.8f); }
    if (P.mash >= 1.f || P.mashT <= 0) {
      bool quick = P.mash >= 1.f;
      P.mashT = 0;
      if (P.stuckRes >= 0) {
        Resident& r = res[P.stuckRes];
        r.st = ResState::Dance; r.t = 8.f; r.pos.y = 0; P.stuckRes = -1;
        sfx(Sfx::Pop, r.pos, 0.5f, 1.f); sfx(Sfx::SlideUp, r.pos, 1.2f, 0.9f);
        pop("PLOOOOP!", r.pos + v3(0, 3.4f, 0), YEL, 2.2f); fx(FxKind::Confetti, r.pos + v3(0, 1, 0), 40, v3(0, 9, 0)); fx(FxKind::Sock, r.pos + v3(0, 1, 0), 10, v3(0, 8, 0)); doShake(0.5f);
      }
      score += quick ? 30 : 15; P.fx[(int)PhFx::TugOut] = 0.001f;
    }
  }
  // the truck leaves something behind it: flowers or a carpet
  if (P.has(PhFx::Flowers) || P.has(PhFx::RedCarpet)) {
    V3 at = tr.pos - fwdFromYaw(tr.yaw) * 4.6f; at.y = tr.yaw;   // y carries the heading
    if (P.trail.empty() || dist2XZ(P.trail.back(), at) > 1.0f) { P.trail.push_back(at); if (P.trail.size() > 60) P.trail.erase(P.trail.begin()); }
  }
  // things that keep happening
  P.tick -= dt;
  if (P.tick <= 0) {
    P.tick = 1.5f;
    if (P.has(PhFx::Confetti) && !tr.exploded) fx(FxKind::Confetti, tr.pos + v3(0, 4, 0), 26, v3(0, 6, 0));   // the truck can't hold it in
    V3 up = tr.pos + v3(0, 4.2f, 0);
    if (P.has(PhFx::Karaoke)) { fx(FxKind::Note, up, 3); if (P.rng.chance(0.2f)) { static const char* w[] = {"LA LAAA!", "OOOH BABY TRASH!", "EVERYBODY NOW!", "I'M A TRUUUCK!"}; pop(w[P.rng.i(4)], up, ROSE, 1.2f); sfx(Sfx::Yowl, tr.pos, 0.7f + P.rng.f() * 0.6f, 0.5f); } }
    if (P.has(PhFx::Holiday) && P.rng.chance(0.12f)) { pop(P.rng.chance(0.5f) ? "QUACK." : "wish you were here", up, YEL, 1.f); sfx(Sfx::Squeak, tr.pos, 1.3f, 0.5f); }
    if (P.has(PhFx::PancakeRain) || P.has(PhFx::PizzaRain)) { if (P.rng.chance(0.35f)) { sfx(Sfx::Splat, tr.pos, 1.4f, 0.35f); tr.chew = 1.f; tr.mouth = 1.f; score += 1; pop("NOM!", hopperMouth() + v3(0, 1.5f, 0), Color{240, 190, 100, 255}, 0.9f); } }
    if (P.has(PhFx::GooseKing) && P.rng.chance(0.15f)) { sfx(Sfx::GooseHonk, tr.pos, 0.7f, 0.6f); pop("HONK. (splendid)", up + v3(0, 1, 0), YEL, 1.f); }
    if (P.has(PhFx::Sheep) && P.rng.chance(0.15f)) { sfx(Sfx::HornMoo, tr.pos, 1.8f, 0.5f); pop("baaa", up, Color{255, 255, 250, 255}, 1.f); }
    if (P.has(PhFx::Magnet) && P.age(PhFx::Magnet) < 45.f && tr.jamT <= 0 && tr.fill < 0.7f && tr.rumble < 0.55f && !tr.exploded) {   // two things at a time hop in
      const V3 to = hopperMouth(); int n = 0;
      for (int k = 0; k < (int)items.size() && n < 2; k++) {
        Item& it = items[k];
        if (!it.alive || it.st != IState::Rest || it.pinned >= 0 || it.junk || it.fire > 0 || it.pTaken || it.id == ItemId::BinEmpty) continue;
        if (itemDef(it.id).flags & (F_FIXED | F_TOOL | F_PRECIOUS) || distXZ(it.pos, tr.pos) > 22.f) continue;
        const float T = 1.0f; const V3 d = to - it.pos;
        it.vel = V3{d.x / T, (d.y + 0.5f * gravity() * T * T) / T, d.z / T}; it.st = IState::Fly; it.forceFeed = true; it.feedTarget = to; it.thrownBy = -1; it.thrownT = 1.2f; it.airT = 0;
        fx(FxKind::Star, it.pos + v3(0, 1, 0), 4); sfx(Sfx::SlideUp, it.pos, 1.3f, 0.5f); n++;
      }
    }
    if (P.has(PhFx::BubbleBath)) fx(FxKind::Bubble, tr.pos + v3(P.rng.range(-5.f, 5.f), 0.5f, P.rng.range(-7.f, 7.f)), 5);
    if (P.has(PhFx::Lullaby) && P.rng.chance(0.3f)) fx(FxKind::Zzz, up, 2);
    if (P.has(PhFx::Love) && P.rng.chance(0.4f)) fx(FxKind::Heart, up, 2);
    if (P.has(PhFx::Socks)) fx(FxKind::Sock, tr.pos + v3(P.rng.range(-6.f, 6.f), 7.f, P.rng.range(-6.f, 6.f)), 2, v3(0, 0, 0));
    if (P.has(PhFx::GiantDuck) && P.rng.chance(0.12f)) { pop("MAMA?", tr.pos - fwdFromYaw(tr.yaw) * 8.f + v3(0, 5, 0), YEL, 1.3f); sfx(Sfx::HornGoose, tr.pos, 0.5f, 0.6f); }
  }

  // ---- ringing ----
  if (P.st == PhSt::Ringing) {
    P.ringT += dt;
    V3 at;
    if (phoneAnchorPos(at) && std::fmod(P.ringT, 2.4f) < dt) fx(FxKind::Note, at + v3(0, 2.4f, 0), 2);   // seen, not heard: the ringtone comes from the phone
    if (P.ak == AnchorK::Resident && P.anchor != P.stuckRes) { Resident& r = res[P.anchor]; if (r.st == ResState::Idle || r.st == ResState::Startled || r.st == ResState::Angry) { r.st = ResState::Idle; r.cd = std::max(r.cd, 2.f); } }
    if (tr.panic || tr.exploded || outcome != Outcome::Running) phoneCancel();   // now is really not the moment
    return;
  }
  if (!P.on || P.st != PhSt::Idle || P.calls >= phone_rules::maxCalls(cfg.shift) || outcome != Outcome::Running) { P.plan.id = -1; return; }
  const float from = std::max(phone_rules::FIRST, P.lastRingEnd + phone_rules::GAP);   // never earlier than this
  const bool open = t >= from;
  if (open) P.wait -= dt;
  const float in = open ? std::max(0.f, P.wait) : from - t + std::max(0.f, P.wait);      // seconds until it should ring
  // leave room for the ringing itself and for the consequence to be enjoyed
  const float room = phoneTimeLeft() - (phone_rules::LAST + phone_rules::RING_SECONDS + 8.f);
  const bool burning = tr.fire > 0.06f, busy = phoneDramatic(), fire = open && burning && !(P.used >> SIT_FIRE & 1) && !busy && room >= 0;
  if (P.plan.id >= 0 && !fire) {
    if (room < 0) { P.plan.id = -1; return; }
    const bool hopeless = phonePlanHopeless(), now = in <= 0 && !busy && !burning;
    if (now && !hopeless) { const CallPlan L = P.plan; if (phoneRing(L.sit, &L)) return; }   // not true yet? Then the next step looks again
    if (hopeless || (now && t > P.plan.due + phone_rules::PATIENCE)) {   // it won't be true: think of something that surely is
      P.plan.id = -1; if (in < phone_rules::REPLAN) P.wait = std::max(0.f, P.wait) + phone_rules::REPLAN - in;
      phonePlan(std::max(in, phone_rules::REPLAN), true);
    }
    return;
  }
  if (!fire && in > 0) { if (in <= phone_rules::LEAD && t > 8.f && room > in) phonePlan(in, false); return; }
  if (room < 0 || busy) return;
  float w[SIT_COUNT]; float tot = 0; bool fresh = false;
  for (int pass = 0; pass < 2 && tot <= 0; pass++) {
    for (int i = 0; i < SIT_COUNT; i++) {
      Caller c; AnchorK ak; int an; w[i] = 0;
      if (pass == 0 && (P.used >> i & 1)) continue;
      if (!P.log.empty() && P.log.back().sit == i) continue;
      if (!phoneFits(i, c, ak, an)) continue;
      w[i] = i == SIT_FIRE ? 30.f : (i == SIT_GNOME ? 12.f : i == SIT_MAYOR ? 2.f : i == SIT_GNOME || i == SIT_WOBBLY || i == SIT_ROBOT ? 3.f : (i == SIT_BIN || i == SIT_GOOSE ? 2.f : 1.f));
      if (tr.fire > 0.06f && i != SIT_FIRE) w[i] = 0;
      tot += w[i];
    }
    fresh = pass == 1;
  }
  if (tot <= 0) { P.wait = 2.f; return; }
  if (fresh) P.used = 0;
  float r = P.rng.f() * tot; int pick = -1;
  for (int i = 0; i < SIT_COUNT; i++) { if (w[i] <= 0) continue; pick = i; r -= w[i]; if (r <= 0) break; }
  if (pick >= 0) phoneRing(pick);
}

}  // namespace cc
