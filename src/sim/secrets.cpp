// Secrets: what hides under liftable things and what stands around the street. See secrets.hpp.
#include "sim/game.hpp"
#include "sim/secrets.hpp"

namespace cc {

// id, title (2-4 words), hint (the place), hosts, what it does, which button
static const SecDef kDefs[SEC_COUNT] = {
  {"GNOME CARD CLUB",   "SHED",    H_SHED, SecAct::Helper, false},
  {"CAT UNDER CAR",     "CAR",     H_CAR, SecAct::None, false},
  {"MOLE IN A HAT",     "TREE",    H_TREE | H_BUSH, SecAct::None, false},
  {"GNOME DISCO",       "SHED",    H_SHED | H_TREE, SecAct::Dance, true},
  {"GNOME GYM",         "SHED",    H_SHED | H_CAR, SecAct::Item, false},
  {"MOLE BATH TIME",    "BUSH",    H_BUSH | H_TREE, SecAct::Item, false},
  {"MOUSE METRO",       "LAMP",    H_LAMP | H_SIGN | H_BUSH, SecAct::None, false},
  {"PERISCOPE",         "SIGN",    H_SIGN | H_LAMP | H_BUSH, SecAct::None, false},
  {"FROG ORCHESTRA",    "BUSH",    H_BUSH | H_TREE, SecAct::Confetti, true},
  {"DUCK TEA PARTY",    "BUSH",    H_BUSH | H_TREE | H_SHED, SecAct::None, false},
  {"RACCOON OFFICE",    "SHED",    H_SHED | H_CAR, SecAct::Confetti, true},
  {"CAT BOSS",          "CAR",     H_CAR | H_SHED, SecAct::None, false},
  {"WORM DINER",        "TREE",    H_TREE | H_BUSH | H_SIGN, SecAct::None, false},
  {"BABY DRAGON",       "TREE",    H_TREE | H_SHED, SecAct::Launch, true},
  {"PENGUIN FREEZER",   "CAR",     H_CAR | H_SHED, SecAct::Heal, false},
  {"LOST ALIEN",        "LAMP",    H_LAMP | H_SIGN | H_BUSH | H_TREE, SecAct::Point, false},
  {"GNOME DENTIST",     "SHED",    H_SHED | H_CAR, SecAct::Heal, false},
  {"SOCK MUSEUM",       "CAR",     H_CAR | H_SHED, SecAct::None, false},
  {"SNACK MACHINE",     "CAR",     H_CAR | H_SHED, SecAct::Item, false},
  {"HOLIDAY BONES",     "TREE",    H_TREE | H_CAR, SecAct::None, false},
  {"MINI GOLF",         "SHED",    H_SHED | H_CAR | H_TREE, SecAct::None, false},
  {"SNAIL RACE",        "BUSH",    H_BUSH | H_TREE | H_LAMP | H_SIGN, SecAct::None, false},
  {"CHEST IN CHEST",    "ANYTHING", H_TREE | H_BUSH | H_LAMP | H_SIGN | H_SHED | H_CAR, SecAct::Chest, false},
  {"YETI KNITTING",     "TREE",    H_TREE | H_SHED | H_CAR, SecAct::None, false},
  {"HAMSTER POWER",     "LAMP",    H_LAMP, SecAct::Heal, false},
  {"SECOND GARY",       "CAR",     H_CAR | H_SHED | H_TREE, SecAct::None, false},
  {"HOPPER PORTAL",     "TREE",    H_TREE | H_CAR | H_SHED, SecAct::Portal, false},
  // surprises: nothing is lifted for these
  {"SNEEZY MAILBOX",    "MAILBOX", 0, SecAct::None, false},
  {"SHARK PUDDLE",      "PUDDLE",  0, SecAct::None, false},
  {"SHY ROCK",          "ROCK",    0, SecAct::None, false},
  {"HICCUP HYDRANT",    "HYDRANT", 0, SecAct::None, false},
  {"SNEAKY BUSH",       "YARD",    0, SecAct::None, false},
  {"DUCK CLOUD",        "SKY",     0, SecAct::None, false},
  {"UFO VISIT",         "SKY",     0, SecAct::None, false},
  {"WATCHING GNOME",    "YARD",    0, SecAct::None, false},
  {"FISH WAVE",         "WINDOW",  0, SecAct::None, false},
  {"BANANA MANHOLE",    "ROAD",    0, SecAct::Banana, false},
};

static const char* kJokes[SEC_COUNT] = {
  "THE GNOMES BET THEIR HATS. NOBODY IS WINNING.", "THIS IS THE CAT'S SPOT. THE CAR IS JUST VISITING.", "SAFETY FIRST. EVEN FOR MOLES.",
  "DISCO WAS NOT CANCELLED. IT WENT UNDERGROUND.", "THE BARBELL IS A SAUSAGE. HEAVY ON FLAVOUR.", "THE MOLE WANTS NO SOAP IN ITS EYES.",
  "MIND THE GAP. AND THE CHEESE.", "I SPY WITH MY LITTLE EYE... YOU.", "THEY ONLY KNOW ONE SONG. IT GOES RIBBIT.",
  "TEA AND QUACKERS. HOW POSH.", "ALL MEETINGS COULD HAVE BEEN A SNACK.", "THE CAT IS THE BOSS. THE SOCKS ARE THE CHAIR.",
  "ONE VERY LONG SPAGHETTI. IT TAKES ALL DAY.", "PLEASE DO NOT SNEEZE ON THE MARSHMALLOWS.", "PENGUINS LIVE IN THE FREEZER. NO RENT.",
  "HE ASKS FOR DIRECTIONS. THE MAP IS UPSIDE DOWN.", "OPEN WIDE! THE TOOTH IS VERY BRAVE.", "THE MOST VALUABLE SOCK OF 1987.",
  "PUSH A BUTTON. GET A SNACK. SIMPLE.", "ON HOLIDAY WITH NO BODY TO WORRY ABOUT.", "FORE! THE WINDMILL ALWAYS WINS.",
  "THE PHOTO FINISH SHOWS A WINNER. BY A SLIME.", "A BOX IN A BOX IN A BOX.", "THE SCARF IS NOT DONE. IT NEVER WILL BE.",
  "ONE HAMSTER. ZERO ELECTRICITY BILLS.", "GARY HAS A SECRET TWIN. HE IS ON A COFFEE BREAK.", "THE INSIDE OF THE HOPPER. STEP IN? WELL, MAYBE.",
  "ACHOO! SOMEBODY SENT A LOT OF LETTERS.", "DUN DUN. DUN DUN. QUACK?", "THE ROCK IS SHY. IT IS A TURTLE.", "HIC! EXCUSE ME.",
  "THIS BUSH IS GOING SOMEWHERE.", "THAT CLOUD LOOKS LIKE A DUCK. IT IS A DUCK.", "THEY CAME SO FAR TO WATCH YOU TAKE OUT THE TRASH.",
  "THE GNOME TURNED ITS HEAD. YOU DID NOT SEE THAT.", "SOMEBODY IS WAVING A FISH AT YOU.", "FEED IT A BANANA. IT GIVES BACK A TROPHY.",
};
const char* secJoke(int id) { return kJokes[std::clamp(id, 0, SEC_COUNT - 1)]; }
const SecDef& secDef(int id) { return kDefs[std::clamp(id, 0, SEC_COUNT - 1)]; }

static uint32_t hostBit(PropKind k) {
  switch (k) {
    case PropKind::Tree: case PropKind::Pine: return H_TREE; case PropKind::Bush: return H_BUSH; case PropKind::Lamp: return H_LAMP;
    case PropKind::Sign: return H_SIGN; case PropKind::Car: return H_CAR; case PropKind::Shed: return H_SHED; default: return 0;
  }
}

static int pickScene(Secrets& S, uint32_t bit) {
  int cand[SEC_HOLES], n = 0, lo = 1 << 20;
  for (int id = 0; id < SEC_HOLES; id++) if (kDefs[id].hosts & bit) { cand[n++] = id; lo = std::min(lo, S.use[id]); }
  if (!n) return -1;
  int pool[SEC_HOLES], m = 0, fresh[SEC_HOLES], f = 0;
  for (int i = 0; i < n; i++) if (S.use[cand[i]] == lo) { pool[m++] = cand[i]; if (!S.has(cand[i])) fresh[f++] = cand[i]; }
  const bool wantNew = S.rng.chance(0.85f);
  const int id = (f > 0 && wantNew) ? fresh[S.rng.i(f)] : pool[S.rng.i(m)];
  S.use[id]++;
  return id;
}

void secretsInit(Game& g) {
  Secrets& S = g.sec; const uint64_t keep = g.cfg.secretsFound;
  S = Secrets{}; S.found = keep; S.rng.reseed(g.cfg.seed * 6151u + (uint64_t)g.cfg.shift * 37u + 5u);
  if (g.cfg.practice) return;
  const World& w = g.world; S.byProp.assign(w.props.size(), -1);
  for (int i = 0; i < (int)w.props.size(); i++) {
    UpSpot q; if (!upSpot(w, i, q)) continue;
    const Prop& p = w.props[i]; const uint32_t bit = hostBit(p.kind); if (!bit) continue;
    const bool always = p.kind == PropKind::Car || p.kind == PropKind::Shed;
    const bool roll = S.rng.chance(0.6f); S.rolls++;
    if (!always && !roll) continue;
    const int id = pickScene(S, bit); if (id < 0) continue;
    SecHole h; h.prop = i; h.scene = id; h.hintKind = S.rng.i(4); h.hintCd = 1.f + S.rng.f() * 3.f;
    S.byProp[i] = (int)S.holes.size(); S.holes.push_back(h);
  }
  // surprises: each one is there with a chance, at a place of its own
  auto propsOf = [&](PropKind k) { std::vector<int> v; for (int i = 0; i < (int)w.props.size(); i++) if (w.props[i].kind == k && !w.props[i].gone) v.push_back(i); return v; };
  auto add = [&](int id, V3 pos, float yaw, int lot = -1) { SecSurp s; s.id = id; s.pos = pos; s.yaw = yaw; s.lot = lot; s.aux = S.rng.f() * 10.f; s.hintCd = 2.f + S.rng.f() * 4.f; S.surp.push_back(s); S.use[id]++; };
  auto onProp = [&](int id, PropKind k) { auto v = propsOf(k); const bool roll = S.rng.chance(0.8f); if (!v.empty() && roll) { const Prop& p = w.props[v[S.rng.i((int)v.size())]]; add(id, p.pos, p.yaw); } };
  onProp(27, PropKind::Mailpost); onProp(28, PropKind::Puddle); onProp(29, PropKind::Rock); onProp(30, PropKind::Hydrant);
  auto yard = [&](int id, float p) {
    const bool roll = S.rng.chance(p); if (w.lots.empty() || !roll) return;
    for (int tries = 0; tries < 10; tries++) {
      const int li = S.rng.i((int)w.lots.size()); const Lot& L = w.lots[li];
      const V3 at = toWorld(V3{S.rng.range(-L.hw * 0.9f, L.hw * 0.9f), 0, L.hd + S.rng.range(2.0f, 3.6f)}, V3{L.center.x, 0, L.center.z}, L.yaw);
      bool ok = true; for (const Prop& q : w.props) if (!q.gone && distXZ(q.pos, at) < 3.2f) { ok = false; break; }
      if (ok) { add(id, at, L.yaw + PI_F + S.rng.range(-0.5f, 0.5f), li); return; }
    }
  };
  yard(31, 0.75f); yard(34, 0.75f);
  if (!w.lots.empty() && S.rng.chance(0.75f)) {          // the fish: a hand out of a front window
    const int li = S.rng.i((int)w.lots.size()); const Lot& L = w.lots[li]; const float sx = S.rng.chance(0.5f) ? -1.f : 1.f;
    const float winY = std::min(L.hh * 0.58f, 2.5f);
    add(35, toWorld(V3{sx * L.hw * 0.62f, winY - 0.2f, L.hd + 0.05f}, V3{L.center.x, 0, L.center.z}, L.yaw), L.yaw, li);
  }
  const float len = std::max(60.f, w.route.length);
  if (S.rng.chance(0.7f)) { const float s = len * S.rng.range(0.15f, 0.8f); const V3 a = w.route.posAt(s, S.rng.sign() * S.rng.range(20.f, 36.f)); add(32, V3{a.x, 24.f + S.rng.f() * 6.f, a.z}, 0); }
  if (S.rng.chance(0.7f)) { const float s = len * S.rng.range(0.1f, 0.85f); const V3 a = w.route.posAt(s, S.rng.sign() * S.rng.range(48.f, 62.f)); add(33, V3{a.x, 30.f + S.rng.f() * 6.f, a.z}, 0); }
  if (S.rng.chance(0.8f)) { const float s = len * S.rng.range(0.12f, 0.85f); const V3 a = w.route.posAt(s, S.rng.sign() * 4.6f); add(36, V3{a.x, 0.02f, a.z}, w.route.yawAt(s)); }
}

// ---------------------------------------------------------------------------------------------------------------------------------
static bool human(const Player& p) { return p.joined && p.ctl == Ctl::Human; }
static float nearestHuman(const Game& g, V3 at, V3* who = nullptr) {
  float bd = 1e9f;
  for (const Player& p : g.pl) if (human(p) && p.seat == Seat::None) { const float d = distXZ(p.pos, at); if (d < bd) { bd = d; if (who) *who = p.pos; } }
  return bd;
}
bool secretsNear(const Game& g, int prop, float within) { return prop >= 0 && prop < (int)g.world.props.size() && nearestHuman(g, g.world.props[prop].pos) < within; }

// the game's own random numbers must not move: items spawned here borrow them and give them back
static int spawnKeep(Game& g, ItemId id, V3 pos, V3 vel) { const Rng keep = g.rng; const int k = g.spawnItem(id, pos, vel, -1); g.rng = keep; g.items[k].owned = false; return k; }

void secretsFind(Game& g, int id) {
  Secrets& S = g.sec; if (id < 0 || id >= SEC_COUNT) return;
  const bool isNew = !S.has(id);
  if (isNew) { S.found |= 1ull << id; S.fresh.push_back(id); }
  S.card.id = id; S.card.fresh = isNew; S.card.n = S.count(); S.card.t = isNew ? 5.f : 2.2f;
  if (isNew) { g.sfx(Sfx::Fanfare, g.pl[0].pos, 1.f, 0.7f); g.beat(9); } else g.sfx(Sfx::Ding, g.pl[0].pos, 1.4f, 0.4f);
}

float secStage(const Prop& p) {
  switch (p.kind) { case PropKind::Sign: return 0.45f; case PropKind::Lamp: return 0.7f; case PropKind::Bush: return 0.8f; case PropKind::Car: return 1.3f; case PropKind::Shed: return 1.5f; default: return 1.05f * clampf(p.scale, 0.8f, 1.3f); }
}

void secretsUpdate(Game& g, float dt) {
  Secrets& S = g.sec; if (g.cfg.practice) return;
  if (S.card.t > 0) S.card.t -= dt;
  for (int i = 0; i < 2; i++) if (S.helper[i].on) {          // the helper gnome walks over with a bin
    SecHelper& h = S.helper[i]; h.t += dt;
    if (h.t >= 2.4f) { h.on = false; const int k = spawnKeep(g, ItemId::BinBag, h.to + v3(0, 0.5f, 0), v3(0, 3.f, 0)); g.items[k].content = S.rng.i(kBinContentCount); g.sfx(Sfx::Pop, h.to, 1.2f, 0.7f); g.pop("HERE'S A BIN!", h.to + v3(0, 2.4f, 0), Color{255, 230, 60, 255}, 1.1f); }
  }
  for (SecHole& h : S.holes) {
    const Prop& p = g.world.props[h.prop]; h.cd = std::max(0.f, h.cd - dt); if (h.act >= 0) { h.act += dt; if (h.act > 12.f) h.act = -1; }
    const float d = nearestHuman(g, p.pos);
    if (p.gone == 2) {
      h.near = approach(h.near, d < 4.5f ? 1.f : 0.f, dt * 2.5f);
      h.hintT = 0;
      if (d < 5.5f) h.seen += dt; else h.seen = std::max(0.f, h.seen - dt);
      if (h.seen > 0.5f && !h.greeted) { h.greeted = true; secretsFind(g, h.scene); }
    } else if (p.gone == 0) {
      h.hintT = std::max(0.f, h.hintT - dt);
      if (d > 2.2f && d < 7.5f) {
        h.hintCd -= dt;
        if (h.hintCd <= 0) {
          h.hintCd = 7.f + S.rng.f() * 6.f; h.hintT = 1.6f;
          if (h.hintKind == 3) g.sfx(Sfx::Squeak, p.pos, 1.9f + S.rng.f() * 0.4f, 0.28f);
          else if (h.hintKind == 0) g.sfx(Sfx::Rattle, p.pos, 1.6f, 0.2f);
          else g.sfx(Sfx::Tick, p.pos, 0.7f, 0.2f);
        }
      }
    }
  }
  for (SecSurp& s : S.surp) {
    if (s.act >= 0) { s.act += dt; if (s.act > 8.f) s.act = -1; }
    const float d = nearestHuman(g, s.pos); const bool sky = s.id == 32 || s.id == 33;
    s.near = approach(s.near, d < (sky ? 70.f : 9.f) ? 1.f : 0.f, dt * 2.f);
    if (d < (sky ? 70.f : 6.f)) s.seen += dt; else s.seen = std::max(0.f, s.seen - dt);
    if (s.seen > 0.7f && !s.greeted) { s.greeted = true; secretsFind(g, s.id); }
    if (s.id == 27 || s.id == 30) {                      // sneezes and hiccups now and then, when somebody is about
      if (d < 14.f) s.hintCd -= dt;
      if (s.hintCd <= 0) {
        s.hintCd = 8.f + S.rng.f() * 6.f; s.act = 0;
        if (s.id == 27) g.sfx(Sfx::Sneeze, s.pos, 1.5f, 0.6f); else { g.sfx(Sfx::Hiccup, s.pos, 1.2f, 0.6f); g.fx(FxKind::Water, s.pos + v3(0, 1.f, 0), 8, v3(0, 5, 0), Color{130, 200, 255, 255}); }
      }
    }
    if (s.id == 31) {                                    // walks while nobody looks, freezes (and holds its breath) when somebody does
      bool looked = false;
      for (const Player& p : g.pl) if (human(p)) { const V3 to = s.pos - p.pos; const float dd = lenXZ(to); if (dd < 24.f && dd > 0.1f && std::fabs(angDiff(p.visYaw, yawFromDir(to.x, to.z))) < 0.9f) looked = true; }
      if (!looked) s.aux += dt; else if (s.act < 0 && s.near > 0.5f && s.hintCd <= 0) { s.act = 0; s.hintCd = 6.f; }
      s.hintCd -= dt;
    }
    if (s.id == 36) {                                    // the manhole: throw a banana in, get a trophy out
      if (s.used == 0) for (int i = 0; i < (int)g.items.size(); i++) {
        Item& it = g.items[i]; if (!it.alive || it.id != ItemId::Banana || it.st == IState::Held || it.st == IState::Stolen) continue;
        if (distXZ(it.pos, s.pos) < 1.1f && it.pos.y < 2.f) { g.killItem(i); s.used = 1; s.act = 0; g.sfx(Sfx::Slurp, s.pos, 1.f, 0.8f); break; }
      }
      if (s.used == 1 && s.act >= 1.8f) {
        s.used = 2; const int k = spawnKeep(g, ItemId::Trophy, s.pos + v3(0, 1.f, 0), v3(0, 9.f, 1.f)); (void)k;
        g.fx(FxKind::Confetti, s.pos + v3(0, 1.f, 0), 40, v3(0, 7, 0)); g.sfx(Sfx::Fanfare, s.pos, 1.1f, 0.8f); g.pop("A TROPHY!", s.pos + v3(0, 2.6f, 0), Color{255, 220, 60, 255}, 1.3f);
      }
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// who could be used right now: the hole in reach that answers to this button, or -1
static int usable(Game& g, Player& p, bool useR) {
  if (!human(p) || g.cfg.practice || g.outcome != Outcome::Running || p.st != PState::Walk || p.seat != Seat::None || p.held >= 0) return -1;
  if (distXZ(p.pos, g.hopperPos()) < 3.5f) return -1;
  if (useR && distXZ(p.pos, g.hoodPos()) < 3.2f) return -1;
  if (g.up.thing[p.idx] >= 0 || g.up.aim[p.idx] != -1) return -1;
  if (!useR && g.resolveGrabTarget(p, (p.kid ? tune::GRAB_REACH_KID : tune::GRAB_REACH) * charDef(p.ch).grabMul) >= 0) return -1;
  if (useR) { const Player& q = g.pl[1 - p.idx]; if (q.joined && q.seat == Seat::None && distXZ(q.pos, p.pos) < tune::BONK_RANGE) return -1; }
  int best = -1; float bd = 1e9f;
  for (int i = 0; i < (int)g.sec.holes.size(); i++) {
    const SecHole& h = g.sec.holes[i]; const Prop& pr = g.world.props[h.prop]; const SecDef& d = kDefs[h.scene];
    if (pr.gone != 2 || d.act == SecAct::None || d.useR != useR) continue;
    const float dd = distXZ(pr.pos, p.pos); if (dd > secStage(pr) + (p.kid ? 1.9f : 1.4f) || dd >= bd) continue;
    bd = dd; best = i;
  }
  return best;
}
int secretsPrompt(Game& g, Player& p) { if (g.cfg.practice) return -1; if (usable(g, p, false) >= 0) return 0; if (usable(g, p, true) >= 0) return 1; return -1; }

static const ItemId kSnacks[] = {ItemId::Pizza, ItemId::Banana, ItemId::Chilli, ItemId::Pumpkin, ItemId::FlowerPot, ItemId::Duck};

void secretsUse(Game& g, Player& p) {
  const bool a = g.pressed(p, Btn::A), r = g.pressed(p, Btn::R); if (!a && !r) return;
  const int hi = usable(g, p, !a); if (hi < 0) return;
  SecHole& h = g.sec.holes[hi]; const Prop& pr = g.world.props[h.prop]; const SecDef& d = kDefs[h.scene]; const V3 at = pr.pos;
  if (h.cd > 0) return;
  h.cd = 2.5f; h.act = 0; const V3 toP = normXZ(p.pos - at);
  auto spent = [&](int maxUse) { if (h.used >= maxUse) { g.sfx(Sfx::Squeak, at, 0.7f, 0.5f); g.pop("EMPTY!", at + v3(0, 2.f, 0), Color{200, 200, 200, 255}, 0.9f); return true; } h.used++; return false; };
  switch (d.act) {
    case SecAct::Dance: {
      g.fx(FxKind::Confetti, at + v3(0, 1.5f, 0), 40, v3(0, 7, 0)); g.fx(FxKind::Note, at + v3(0, 2.f, 0), 8); g.sfx(Sfx::Polka, at, 1.f, 0.8f); g.pop("DISCO!", at + v3(0, 3.f, 0), Color{255, 140, 255, 255}, 1.3f);
      for (Resident& rs : g.res) if (distXZ(rs.pos, at) < 16.f && rs.st != ResState::Sleep && rs.st != ResState::Attack && !rageBusy(rs.st) && rs.rage < 1.f) { rs.st = ResState::Dance; rs.t = 7.f; }
      for (Player& q : g.pl) if (human(q) && distXZ(q.pos, at) < 9.f) { q.tauntT = 2.5f; q.swing = 1.f; }
      break;
    }
    case SecAct::Item: {
      if (spent(2)) break;
      ItemId id = ItemId::Beans; if (h.scene == 5) id = ItemId::Soap; else if (h.scene == 18) id = kSnacks[g.sec.rng.i((int)(sizeof kSnacks / sizeof kSnacks[0]))];
      spawnKeep(g, id, at + v3(0, 1.4f, 0) + toP * 0.8f, toP * 3.f + v3(0, 6.f, 0));
      g.sfx(h.scene == 18 ? Sfx::Kaching : Sfx::Pop, at, 1.f, 0.9f); g.fx(FxKind::Coin, at + v3(0, 1.5f, 0), 6);
      g.pop(h.scene == 18 ? "THUNK!" : (h.scene == 5 ? "SQUEAKY CLEAN!" : "PROTEIN!"), at + v3(0, 3.f, 0), Color{255, 230, 60, 255}, 1.1f);
      break;
    }
    case SecAct::Heal: {
      if (spent(2)) break;
      const float amt = h.scene == 16 ? 10.f : (h.scene == 24 ? 7.f : 4.f);
      g.tr.stab = std::min(tune::STAB_MAX, g.tr.stab + amt);
      g.fx(FxKind::Heart, at + v3(0, 1.5f, 0), 6); g.fx(FxKind::Spark, at + v3(0, 1.f, 0), 8); g.sfx(h.scene == 24 ? Sfx::Zap : Sfx::Ding, at, 1.f, 0.8f);
      g.pop(h.scene == 16 ? "OPEN WIDE! TRUCK +" : (h.scene == 24 ? "POWER UP! TRUCK +" : "COOL! TRUCK +"), at + v3(0, 3.f, 0), Color{140, 255, 160, 255}, 1.1f);
      break;
    }
    case SecAct::Launch: {
      g.fallForce = true; g.launchPlayer(p, toP * 3.f + v3(0, 11.5f, 0), 0.f, true); g.fallForce = false;
      g.fx(FxKind::Smoke, at + v3(0, 1.f, 0), 8, v3(0, 3, 0)); g.sfx(Sfx::Sneeze, at, 0.8f, 0.8f); g.sfx(Sfx::Boing, at, 1.1f, 0.8f); g.pop("ACHOO! WHEEE!", at + v3(0, 3.f, 0), Color{255, 160, 80, 255}, 1.2f);
      break;
    }
    case SecAct::Portal: {
      const V3 tp = g.hopperPos(); const float dist = distXZ(tp, p.pos); const V3 dir = normXZ(tp - p.pos);
      g.fallForce = true; g.launchPlayer(p, dir * std::min(6.5f, dist * 0.9f) + v3(0, 12.f, 0), 0.f, true); g.fallForce = false;
      g.fx(FxKind::Ring, at + v3(0, 0.5f, 0), 1, v3(0, 0, 0), Color{140, 220, 255, 255}); g.sfx(Sfx::Whoosh, at, 0.7f, 1.f); g.pop("ZOOOOP!", at + v3(0, 3.f, 0), Color{140, 220, 255, 255}, 1.2f);
      break;
    }
    case SecAct::Confetti: {
      g.fx(FxKind::Confetti, at + v3(0, 1.f, 0), 50, v3(0, 8, 0)); g.fx(FxKind::Note, at + v3(0, 1.6f, 0), 8);
      g.sfx(h.scene == 8 ? Sfx::HornTuba : Sfx::Kaching, at, 1.f, 0.8f); g.sfx(Sfx::Cheer, at, 1.1f, 0.5f);
      g.pop(h.scene == 8 ? "BRAVO!" : "PROMOTED!", at + v3(0, 3.f, 0), Color{255, 140, 255, 255}, 1.2f);
      break;
    }
    case SecAct::Helper: {
      if (spent(2)) break;
      SecHelper& hp = g.sec.helper[p.idx]; if (hp.on) break;
      hp.on = true; hp.t = 0; hp.from = at; hp.pl = p.idx; hp.to = p.pos + fwdFromYaw(p.yaw) * 1.8f; hp.to.y = 0;
      g.sfx(Sfx::Squeak, at, 1.5f, 0.8f); g.pop("GNOME TO THE RESCUE!", at + v3(0, 2.8f, 0), Color{255, 200, 80, 255}, 1.f);
      break;
    }
    case SecAct::Point: {
      g.sfx(Sfx::Chitter, at, 1.6f, 0.7f); g.pop("THE TRUCK IS THAT WAY!", at + v3(0, 3.f, 0), Color{140, 255, 200, 255}, 1.f);
      break;
    }
    case SecAct::Chest: {
      if (h.used >= 3) { g.sfx(Sfx::Squeak, at, 0.7f, 0.5f); break; }
      h.used++; g.fx(FxKind::Coin, at + v3(0, 1.f, 0), 10 * h.used); g.fx(FxKind::Glitter, at + v3(0, 1.f, 0), 10); g.sfx(Sfx::Kaching, at, 0.9f + h.used * 0.2f, 0.9f);
      if (h.used == 3) { spawnKeep(g, ItemId::Trophy, at + v3(0, 1.4f, 0), toP * 3.f + v3(0, 7.f, 0)); g.fx(FxKind::Confetti, at + v3(0, 1.f, 0), 40, v3(0, 7, 0)); g.pop("A TROPHY!", at + v3(0, 3.f, 0), Color{255, 220, 60, 255}, 1.3f); }
      else g.pop(h.used == 1 ? "A BOX IN THE BOX!" : "AND ANOTHER ONE!", at + v3(0, 3.f, 0), Color{255, 220, 60, 255}, 1.f);
      break;
    }
    default: break;
  }
  g.beat(9);
}

}  // namespace cc
