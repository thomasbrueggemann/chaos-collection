// Goals: the hungry dump gate with its boot, chaos levels, crew jobs, shift twists.
// Rules: own Rng (goals.rng), never Game::rng for new things; where a helper that draws from Game::rng has to be called
// (spawnItem), the stream is saved and restored so the old behaviour stays exactly as it was.
#include "sim/game.hpp"

namespace cc {

namespace {
struct RngKeep { Game& g; Rng s; explicit RngKeep(Game& gg) : g(gg), s(gg.rng) {} ~RngKeep() { g.rng = s; } };
bool fullBin(const Item& it) { return it.alive && (itemDef(it.id).flags & F_BIN) && it.id != ItemId::BinEmpty; }
bool pinkId(ItemId id) { return id == ItemId::Flamingo || id == ItemId::Unicorn; }
const Color kGold{255, 215, 70, 255};
}  // namespace

// ---------------------------------------------------------------- names
const char* twistName(int t) {
  static const char* n[TWIST_COUNT] = {"SHY BINS", "MOON DAY", "SNEAKY GNOMES", "BUTTER STREET", "HUNGRY HOUR", "GIANT TRASH", "WINDY DAY", "BOING DAY"};
  return t >= 0 && t < TWIST_COUNT ? n[t] : "";
}
const char* twistHint(int t) {
  static const char* n[TWIST_COUNT] = {"FULL BINS HOP AWAY. DIVE, OR CORNER THEM!", "LOW GRAVITY. THROW FAR!", "WATCH THE GNOMES. THEY CREEP!", "THE ROAD IS SLIPPERY!",
    "DOUBLE POINTS. DOUBLE HUNGER!", "BIG TRASH IS WORTH TRIPLE. TWO HANDS!", "THE WIND TOSSES THINGS ABOUT!", "EVERYTHING BOUNCES. BOUNCE IT IN!"};
  return t >= 0 && t < TWIST_COUNT ? n[t] : "";
}
const char* Game::jobName(int kind) {
  static const char* n[JOB_COUNT] = {"FEED GNOMES", "EAT A TREE", "COMBO", "PERFECT CRUNCH", "THROW IN", "EAT A CAR", "LIFT TOGETHER", "GIVE A GNOME BACK",
    "DANCE TOGETHER", "HONK", "TWO HOUSES", "SOMETHING PINK", "NO FIRE", "BINS", "EMPTY A HOUSE"};
  return kind >= 0 && kind < JOB_COUNT ? n[kind] : "";
}
static const char* levelWord(int l) {
  static const char* n[5] = {"CHAOS 1: EASY BREEZY", "CHAOS 2: GETTING LIVELY", "CHAOS 3: HOLD ON TIGHT", "CHAOS 4: WOBBLY WORLD", "CHAOS 5: TOTAL MAYHEM"};
  return n[clampf((float)l, 1.f, 5.f) - 1 > 0 ? (int)clampf((float)l, 1.f, 5.f) - 1 : 0];
}
const char* goalsLevelWord(int l) { return levelWord(l); }

// ---------------------------------------------------------------- the gate
// What counts for the gate: everything the truck has eaten. Big things fill more: a car or a shed is worth 2, a house 5.
int Game::goalsFedCount() const { return st.itemsFed + up.eaten[(int)UpKind::Car] + up.eaten[(int)UpKind::Shed] + 4 * up.eaten[(int)UpKind::House]; }
int Game::goalsObtainable() const {
  int n = goalsFedCount();
  for (const Item& it : items) if (fullBin(it)) n++;
  return n;
}
int Game::goalsNeed() const { return std::min(goals.want, goalsObtainable()); }

void Game::goalsInit() {
  goals = Goals{};
  Goals& G = goals;
  G.on = !cfg.practice;
  if (!G.on) return;
  G.rng.reseed(cfg.seed * 6151u + (uint64_t)cfg.shift * 31u + (uint64_t)cfg.night * 977u + 77u);
  G.twist = cfg.twist; G.night = cfg.night;
  G.startLevel = G.level = clampf((float)cfg.startLevel, 1.f, 5.f);
  G.prevScore = score;
  // what the gate wants: about half of the bins of the houses on the route (less on easy, more on hard)
  int sum = 0;
  for (const Lot& l : world.lots) if (l.stop >= 0) sum += l.binsTotal;
  float frac = cfg.difficulty == 0 ? 0.40f : (cfg.difficulty == 2 ? 0.60f : 0.50f);
  frac = std::min(0.8f, frac + 0.04f * cfg.night);
  G.want = std::max(2, (int)std::lround(sum * frac));
  G.need = G.want;
  G.gatePos = world.route.posAt(world.dumpS + 14.f, 0.f); G.gateYaw = world.route.yawAt(world.dumpS + 14.f);
  G.nextJob = G.rng.range(26.f, 36.f);
  if (G.level > 1) G.lvlBanner = 4.f;
  // twist set-up
  if (G.twist == (int)Twist::Moon) gravScale = 0.45f;
  if (G.twist == (int)Twist::Giant) {
    for (Item& it : items) {
      if (!it.alive || it.lot < 0) continue;
      const ItemDef& d = itemDef(it.id);
      if (d.flags & (F_BIN | F_HEAVY | F_FIXED | F_PRECIOUS)) continue;
      if (it.st == IState::Planted || it.pinned >= 0) continue;
      if (G.rng.chance(0.10f)) { it.scale = 2.0f; G.giants++; }
    }
  }
}

float Game::goalsChaosMul() const {
  if (!goals.on) return 1.f;
  static const float t[3][5] = {{0.80f, 0.90f, 1.05f, 1.20f, 1.40f}, {0.90f, 1.00f, 1.20f, 1.40f, 1.65f}, {1.00f, 1.15f, 1.35f, 1.60f, 1.90f}};
  return t[std::clamp(cfg.difficulty, 0, 2)][std::clamp(goals.level, 1, 5) - 1];
}
int Game::goalsExtraAct() const {
  if (!goals.on) return 0;
  int e = goals.level >= 5 ? 2 : (goals.level >= 3 ? 1 : 0);
  return cfg.difficulty == 0 ? std::min(e, 1) : e;
}
float Game::goalsParkMul() const {
  if (!goals.on) return 1.f;
  static const float t[5] = {1.0f, 1.0f, 0.95f, 0.9f, 0.85f};
  float m = t[std::clamp(goals.level, 1, 5) - 1];
  if (cfg.difficulty == 0) m = goals.level <= 2 ? 1.1f : 1.f;
  if (goals.kicks > 0) m *= 0.3f;      // after a kick Gary hurries: the second walk down the street is quicker
  return m;
}
float Game::goalsCruiseMul() const { return goals.on && goals.kicks > 0 ? 1.35f : 1.f; }   // (and a little faster on the way back)
// after a kick, somebody who is not steering (no pad, nobody home) is flushed back sooner: Gary has already walked this street once
float Game::goalsCatchDist(const Player& p) const { return goals.on && goals.kicks > 0 && p.ctl == Ctl::Idle ? 26.f : tune::CATCHUP_DIST; }
float Game::goalsGrip() const {
  if (!goals.on || goals.twist != (int)Twist::Butter) return 1.f;
  float s = world.route.project(tr.pos, tr.s);
  return std::fabs(world.route.latOf(tr.pos, s)) < 6.5f ? 0.45f : 1.f;
}

void Game::goalsKickStart() {
  Goals& G = goals; Truck& T = tr;
  G.kp = Kick::Windup; G.kT = 0; G.kicks++;
  G.kFrom = T.pos;
  // back to the first house that still has bins (the stop in front of it)
  std::vector<int> perLot(world.lots.size(), 0);
  for (const Item& it : items) if (fullBin(it) && it.lot >= 0 && it.lot < (int)perLot.size()) perLot[it.lot]++;
  // ... but no further than needed: the nearest houses that together have enough (and a few to spare)
  int stop = -1, found = 0; const int missing = G.need - goalsFedCount() + 3;
  for (int i = (int)world.stops.size() - 1; i >= 0 && found < missing; i--) if (perLot[world.stops[i].lot] > 0) { stop = i; found += perLot[world.stops[i].lot]; }
  if (stop < 0) for (int i = 0; i < (int)world.stops.size() && stop < 0; i++) if (world.lots[world.stops[i].lot].binsLeft > 0) stop = i;
  if (stop < 0) stop = 0;
  G.kStop = stop;
  G.kSb = std::max(10.f, (world.stops.empty() ? 12.f : world.stops[stop].s) - 15.f);
  G.kSa = T.s;
  G.kTo = world.route.posAt(G.kSb, 1.9f);
  G.kYa = T.yaw;
  float yb = world.route.yawAt(G.kSb);
  G.kYb = G.kYa + angDiff(G.kYa, yb) + 4.f * PI_F;     // two full turns on the way
  T.ap = Ap::Park; T.countdown = 0; T.waitHold = 0; T.recoverT = 0;
  gary(Line::Hurt, 0.1f); garyCd = 3.f;
  say(100, "SKINNY?! I'M NOT EVEN FULL OF BINS!", 3.f, true);
  pop("TOO SKINNY!", G.gatePos + v3(0, 10.5f, 0), Color{255, 90, 70, 255}, 2.2f);
  pop("COME BACK FULL!", G.gatePos + v3(0, 8.5f, 0), Color{255, 230, 90, 255}, 1.6f);
  sfx(Sfx::AngryGibber, G.gatePos, 0.6f, 1.f); sfx(Sfx::Rumble, G.gatePos, 0.8f, 1.f);
  beat(40);
}

void Game::goalsKickLand() {
  Goals& G = goals; Truck& T = tr;
  T.pos = G.kTo; T.yaw = G.kYb; T.s = G.kSb; T.speed = 0; T.steer = 0; T.tilt = 0; T.vel = v3();
  T.nextStop = G.kStop; T.ap = Ap::Drive; T.warned = false; T.countdown = 0; T.waitTotal = 0; T.waitHold = 0; T.recoverT = 0; T.helpT = 0; T.slideT = 0;
  T.stuckRef = T.pos; T.stuckT = 0; T.lastProgressS = T.s;
  T.squash = 1.f; T.bounce = 0.6f; T.bulge = 1.f; T.eyeSpin = 1.5f;
  sinceFeed = std::min(sinceFeed, tune::HUNGER_GRACE * 0.4f);
  sfx(Sfx::Splat, T.pos, 0.8f, 1.f); sfx(Sfx::Boing, T.pos, 0.7f, 1.f);
  pop("SPLAT!", T.pos + v3(0, 4.5f, 0), Color{255, 230, 90, 255}, 1.8f);
  fx(FxKind::Dust, T.pos, 30, v3(0, 3, 0), Color{200, 190, 170, 255}, 2.f); fx(FxKind::Star, T.pos + v3(0, 3, 0), 14);
  fx(FxKind::Confetti, T.pos + v3(0, 3, 0), 60, v3(0, 8, 0));
  doShake(1.2f); beat(41);
  say(100, "I SAW MY WHOLE LIFE. IT WAS MOSTLY BINS.", 3.4f, true);
  // the crew on foot far down the street drops back in from above, behind the truck (a flush-o-pult from inside a yard can get stuck behind a house)
  for (Player& p : pl) {
    if (!p.joined || p.seat != Seat::None || p.st == PState::Cab || p.st == PState::Slurp || p.st == PState::Catapult || distXZ(p.pos, T.pos) < 30.f) continue;
    if (p.held >= 0) dropHeld(p, true);
    if (up.thing[p.idx] >= 0) uprootDrop(p);
    p.pos = toWorld(v3(p.idx == 0 ? -1.6f : 1.6f, 14.f, -7.5f), T.pos, T.yaw); p.vel = v3(0, -3.f, 0); p.st = PState::Fly; p.stT = 0; p.catchupT = 0;
    pop("WHEEEE!", p.pos + v3(0, 2.6f, 0), Color{140, 210, 255, 255}, 1.4f);
  }
}

// true: the truck belongs to the boot (or the gate has just said no) and normal driving is skipped
bool Game::goalsTruck(float dt) {
  Goals& G = goals; Truck& T = tr;
  if (!G.on || outcome != Outcome::Running) return false;
  if (G.kp == Kick::None) {
    if (G.open || T.s < world.dumpS - 3.f) return false;
    if (goalsFedCount() >= G.need) { G.open = true; return false; }      // full enough: the gate smiles
    if (G.kicks >= 1) {                                                  // once is funny, twice is annoying: the second time it lets everybody in, grumbling
      G.open = true; G.grudge = true; G.bronze = true;
      say(100, "FINE. IN YOU GO. DON'T TELL ANYONE.", 3.4f, true);
      pop("...FINE.", G.gatePos + v3(0, 9.5f, 0), Color{255, 200, 120, 255}, 1.6f);
      sfx(Sfx::Squeak, G.gatePos, 0.5f, 0.8f);
      return false;
    }
    goalsKickStart();
  }
  G.kT += dt;
  const float wind = 0.95f, fly = 2.6f, rest = 0.55f;
  if (G.kp == Kick::Windup) {
    T.speed = approach(T.speed, 0.f, 22.f * dt); T.steer = lerpf(T.steer, 0.f, dampT(8.f, dt));
    T.pos = T.pos + fwdFromYaw(T.yaw) * (T.speed * dt); T.vel = v3();
    G.bootExt = smooth(G.kT / wind); G.bootAng = 0;
    G.gateWow = 0.8f; G.gateMood = approach(G.gateMood, -1.f, 8.f * dt);
    T.eyeSpin = 0.6f; T.squash = std::min(1.f, T.squash + dt * 1.5f);
    if (G.kT >= wind) {
      G.kp = Kick::Fly; G.kT = 0; G.kFrom = T.pos; G.kSa = T.s; G.kYa = T.yaw;
      G.kYb = G.kYa + angDiff(G.kYa, world.route.yawAt(G.kSb)) + 4.f * PI_F;
      sfx(Sfx::Sproing, T.pos, 0.6f, 1.f); sfx(Sfx::Boing, T.pos, 0.5f, 1.f); sfx(Sfx::HornBoing, T.pos, 0.9f, 1.f);
      pop("BOING!!!", T.pos + v3(0, 5.f, 0), Color{255, 240, 90, 255}, 2.4f);
      fx(FxKind::Star, T.pos + v3(0, 3, 0), 20); fx(FxKind::Confetti, T.pos + v3(0, 3, 0), 80, v3(0, 10, 0)); fx(FxKind::Dust, T.pos, 24, v3(0, 3, 0));
      doShake(1.6f); T.squash = 1.f;
      sfx(Sfx::Screech, T.pos, 0.7f, 0.8f);
      say(100, "AAAAAAAAAAAH!", 2.8f, true);
      for (Player& p : pl) if (p.joined && p.seat != Seat::None) pop("WHEEEE!", p.pos + v3(0, 2.6f, 0), Color{140, 210, 255, 255}, 1.4f);
    }
    return true;
  }
  if (G.kp == Kick::Fly) {
    float u = sat(G.kT / fly);
    float h = clampf(16.f + distXZ(G.kFrom, G.kTo) * 0.05f, 16.f, 40.f);
    V3 p = G.kFrom + (G.kTo - G.kFrom) * u; p.y = 4.f * h * u * (1.f - u);
    T.vel = v3();                       // (flying: nothing on the ground may feel a 55 m/s truck)
    T.pos = p; T.yaw = lerpf(G.kYa, G.kYb, smooth(u)); T.s = lerpf(G.kSa, G.kSb, u);
    T.tilt = std::sin(u * PI_F * 6.f) * 0.35f * std::sin(u * PI_F); T.speed = 0;
    G.bootExt = std::max(0.f, 1.f - G.kT * 2.5f); G.bootAng = std::min(1.f, G.kT * 6.f) * (1.f - u);
    G.gateWow = 1.f; G.gateMood = approach(G.gateMood, -0.4f, 4.f * dt);
    if (G.kT < 1.4f && G.rng.chance(dt * 12.f)) fx(FxKind::Star, T.pos + v3(0, 2, 0), 2);
    if (G.kT >= fly) { goalsKickLand(); G.kp = Kick::Land; G.kT = 0; G.bootExt = 0; }
    return true;
  }
  // landed: a short moment of squash before Gary gets going again
  T.squash = std::max(T.squash * std::exp(-4.f * dt), 0.f); T.speed = 0;
  if (G.kT >= rest) { G.kp = Kick::None; G.kT = 0; }
  return true;
}

// ---------------------------------------------------------------- feeding hook: throws, gnomes, pink, giant trash
void Game::goalsFed(const Item& it, int by) {
  Goals& G = goals;
  if (!G.on) return;
  if (it.id == ItemId::Gnome) G.cnt[C_GNOME]++;
  if (pinkId(it.id)) G.cnt[C_PINK]++;
  if (it.thrownBy >= 0 || it.thrownT > 0.f) G.cnt[C_THROW]++;
  if (it.scale > 1.5f && !it.junk) { score += itemDef(it.id).pts * 2; pop("GIANT x3!", hopperMouth() + v3(0, 4.2f, 0), Color{255, 160, 60, 255}, 1.3f); }
}

// ---------------------------------------------------------------- chaos levels
void Game::goalsLevelUpdate(float dt) {
  Goals& G = goals;
  G.lvlBanner = std::max(0.f, G.lvlBanner - dt);
  G.lvlCheck -= dt;
  if (G.lvlCheck > 0) return;
  G.lvlCheck = 1.f;
  float prog = nHouses > 0 ? (float)housesServed / nHouses : 0.f;
  int byH = prog >= 0.85f ? 5 : (prog >= 0.65f ? 4 : (prog >= 0.45f ? 3 : (prog >= 0.22f ? 2 : 1)));
  int byT = t >= 430.f ? 5 : (t >= 320.f ? 4 : (t >= 210.f ? 3 : (t >= 100.f ? 2 : 1)));
  int want = std::max({G.level, G.startLevel, byH, byT});
  if (want > G.level) {
    G.level = want; G.lvlBanner = 4.f;
    sfx(Sfx::Alarm, tr.pos, 1.3f, 0.35f); sfx(Sfx::Ding, tr.pos, 0.7f, 0.7f);
    beat(42);
  }
}

// ---------------------------------------------------------------- counters from real game events
void Game::goalsCount(float dt) {
  Goals& G = goals;
  G.cnt[C_HOUSE] += housesServed - G.prevHouses; G.prevHouses = housesServed;
  G.cnt[C_CRUNCH] += st.perfectCrushes - G.prevPerfect; G.prevPerfect = st.perfectCrushes;
  G.cnt[C_HONK] += st.honks - G.prevHonks; G.prevHonks = st.honks;
  G.cnt[C_BIN] += st.binsFed - G.prevBins; G.prevBins = st.binsFed;
  const int eatT = up.eaten[(int)UpKind::Tree] + up.eaten[(int)UpKind::Pine], eatC = up.eaten[(int)UpKind::Car];
  G.cnt[C_TREE] += eatT - G.prevEatTree; G.prevEatTree = eatT;
  G.cnt[C_CAR] += eatC - G.prevEatCar; G.prevEatCar = eatC;
  // something gave you the fire: a fire starting anywhere
  int burns = pl[0].burns + pl[1].burns;
  G.cnt[C_FIRE] += (st.fires - G.prevFires) + (burns - G.prevBurns); G.prevFires = st.fires; G.prevBurns = burns;
  const bool tf = tr.fire > 0.05f; if (tf && !G.prevTruckFire) G.cnt[C_FIRE]++; G.prevTruckFire = tf;
  // a gnome handed back
  if (st.returns > G.prevReturns) {
    bool gn = false; for (int i = 0; i < 2; i++) if (G.prevHeld[i] >= 0 && G.prevHeld[i] < (int)items.size() && items[G.prevHeld[i]].id == ItemId::Gnome) gn = true;
    if (gn) G.cnt[C_GIVE] += st.returns - G.prevReturns;
  }
  G.prevReturns = st.returns;
  for (int i = 0; i < 2; i++) G.prevHeld[i] = pl[i].joined ? pl[i].held : -1;
  // two hands on one thing
  if (G.pairPrev.size() != items.size()) G.pairPrev.assign(items.size(), 0);
  for (size_t i = 0; i < items.size(); i++) {
    const Item& it = items[i];
    char now = it.alive && it.st == IState::Held && it.h1 >= 0 && it.h2 >= 0;
    if (now && !G.pairPrev[i]) G.cnt[C_LIFT]++;
    G.pairPrev[i] = now;
  }
  if (G.pairPrevUp.size() != up.things.size()) G.pairPrevUp.assign(up.things.size(), 0);
  for (size_t i = 0; i < up.things.size(); i++) {
    const UpThing& u = up.things[i];
    char now = (u.st == UpSt::Strain || u.st == UpSt::Carry) && u.h >= 0 && u.h2 >= 0;
    if (now && !G.pairPrevUp[i]) G.cnt[C_LIFT]++;
    G.pairPrevUp[i] = now;
  }
  // both taunt within two seconds
  for (int i = 0; i < 2; i++) {
    const Player& p = pl[i];
    if (p.tauntT > 0.9f && p.tauntT > G.prevTaunt[i]) G.lastTaunt[i] = t;
    G.prevTaunt[i] = p.tauntT;
  }
  if (pl[0].joined && pl[1].joined && std::fabs(G.lastTaunt[0] - G.lastTaunt[1]) <= 2.0f && G.lastTaunt[0] > 0 && G.lastTaunt[1] > 0 && t - std::max(G.lastTaunt[0], G.lastTaunt[1]) < 0.3f) {
    G.cnt[C_DANCE]++; G.lastTaunt[0] = G.lastTaunt[1] = -99.f;
    pop("DANCE PARTY!", tr.pos + v3(0, 5.2f, 0), Color{255, 140, 255, 255}, 1.2f);
    fx(FxKind::Note, tr.pos + v3(0, 3, 0), 10);
  }
  (void)dt;
}

// ---------------------------------------------------------------- crew jobs
namespace {
int jobK(const Goals& G) { return std::min(3, G.offered / 3); }
int jobTarget(int kind, int k) {
  switch ((JobKind)kind) {
    case JobKind::Gnomes: return 2 + std::min(2, k);
    case JobKind::Tree: return 1 + (k >= 3 ? 1 : 0);
    case JobKind::Combo: return 3 + k;
    case JobKind::Crunch: return 1 + (k >= 1) + (k >= 3);
    case JobKind::Throw: return 2 + k;
    case JobKind::Car: return 1;
    case JobKind::Lift: return 1;
    case JobKind::GiveBack: return 1;
    case JobKind::Dance: return 1 + (k >= 3);
    case JobKind::Honk: return 5 + 2 * k;
    case JobKind::TwoHouses: return 2;
    case JobKind::Pink: return 1;
    case JobKind::NoFire: return 40 + 5 * k;
    case JobKind::Bins: return 3 + k;
    case JobKind::House: return 1;
    default: return 1;
  }
}
float jobLimit(int kind, int k) {
  const float base = kind == (int)JobKind::NoFire ? 40.f + 5.f * k : (kind == (int)JobKind::TwoHouses ? 60.f : (kind == (int)JobKind::Bins ? 45.f - 3.f * k : 60.f - 5.f * k));
  return std::max(30.f, base);
}
}  // namespace

bool Game::goalsJobPossible(int kind) const {
  const Goals& G = goals; const int k = jobK(G); const int n = jobTarget(kind, k);
  auto near = [&](V3 p, float r) { return distXZ(p, tr.pos) < r; };
  switch ((JobKind)kind) {
    case JobKind::Gnomes: { int c = 0; for (const Item& it : items) if (it.alive && it.id == ItemId::Gnome && it.st != IState::Stolen && near(it.pos, 60.f)) c++; return c >= n; }
    case JobKind::Tree: { for (const Prop& p : world.props) if ((p.kind == PropKind::Tree || p.kind == PropKind::Pine) && !p.gone && near(p.pos, 55.f)) return true; return false; }
    case JobKind::Car: { for (const Prop& p : world.props) if (p.kind == PropKind::Car && !p.gone && near(p.pos, 55.f)) return true; return false; }
    case JobKind::Combo: case JobKind::Throw: case JobKind::Bins: {
      int c = 0;
      for (const Item& it : items) {
        if (!it.alive || it.st == IState::Stolen || it.st == IState::Planted || !near(it.pos, 45.f)) continue;
        const uint32_t fl = itemDef(it.id).flags;
        if (kind == (int)JobKind::Bins) { if (fullBin(it)) c++; }
        else if (!(fl & (F_HEAVY | F_FIXED)) && it.id != ItemId::BinEmpty) c++;
      }
      return c >= n + 2;
    }
    case JobKind::Crunch: return st.itemsFed > 0;
    case JobKind::Lift: {
      if (!(pl[0].joined && pl[1].joined) || cfg.solo || pl[0].ctl == Ctl::Buddy || pl[1].ctl == Ctl::Buddy) return false;
      for (const Item& it : items) if (it.alive && (itemDef(it.id).flags & F_HEAVY) && it.st != IState::Stolen && near(it.pos, 50.f)) return true;
      return false;
    }
    case JobKind::GiveBack: { for (const Item& it : items) if (it.alive && it.id == ItemId::Gnome && it.owned && it.lot >= 0 && !it.junk && near(it.pos, 50.f)) return true; return false; }
    case JobKind::Dance: return pl[0].joined && pl[1].joined && pl[0].ctl != Ctl::Buddy && pl[1].ctl != Ctl::Buddy && pl[0].st == PState::Walk && pl[1].st == PState::Walk;
    case JobKind::Honk: return true;
    case JobKind::TwoHouses: { int left = 0; for (const Stop& s : world.stops) if (world.lots[s.lot].binsLeft > 0 && s.s > tr.s - 10.f) left++; return left >= 3 && tr.s < world.dumpS - 100.f; }
    case JobKind::Pink: { for (const Item& it : items) if (it.alive && pinkId(it.id) && it.st != IState::Stolen && near(it.pos, 60.f)) return true; return false; }
    case JobKind::NoFire: return tr.fire < 0.05f && st.fires >= 0 && pl[0].burn <= 0 && pl[1].burn <= 0;
    case JobKind::House: { for (const Stop& s : world.stops) { const Lot& l = world.lots[s.lot]; if (!l.served && l.binsLeft > 0 && l.binsLeft <= 3 && s.s > tr.s - 25.f && s.s < tr.s + 90.f) return true; } return false; }
    default: return false;
  }
}

void Game::goalsStartJob(int kind) {
  Goals& G = goals; Job& J = G.job;
  const int k = jobK(G);
  J = Job{}; J.active = true; J.kind = kind; J.target = jobTarget(kind, k); J.limit = jobLimit(kind, k);
  G.offered++; G.usedMask |= 1u << kind; G.lastKind = kind;
  const std::string n = std::to_string(J.target);
  switch ((JobKind)kind) {
    case JobKind::Gnomes: J.title = "FEED " + n + " GNOMES"; J.base = G.cnt[C_GNOME]; break;
    case JobKind::Tree: J.title = J.target > 1 ? "EAT " + n + " TREES" : "EAT A TREE"; J.base = G.cnt[C_TREE]; break;
    case JobKind::Combo: J.title = "COMBO x" + n; break;
    case JobKind::Crunch: J.title = "PERFECT CRUNCH " + n + "x"; J.base = G.cnt[C_CRUNCH]; break;
    case JobKind::Throw: J.title = "THROW " + n + " IN"; J.base = G.cnt[C_THROW]; break;
    case JobKind::Car: J.title = "EAT A CAR"; J.base = G.cnt[C_CAR]; break;
    case JobKind::Lift: J.title = "BOTH LIFT ONE THING"; J.base = G.cnt[C_LIFT]; break;
    case JobKind::GiveBack: J.title = "GIVE A GNOME BACK"; J.base = G.cnt[C_GIVE]; break;
    case JobKind::Dance: J.title = "DANCE TOGETHER"; J.base = G.cnt[C_DANCE]; break;
    case JobKind::Honk: J.title = "HONK " + n + "x"; J.base = G.cnt[C_HONK]; break;
    case JobKind::TwoHouses: J.title = "2 HOUSES IN " + std::to_string((int)J.limit) + " S"; J.base = G.cnt[C_HOUSE]; break;
    case JobKind::Pink: J.title = "FEED SOMETHING PINK"; J.base = G.cnt[C_PINK]; break;
    case JobKind::NoFire: J.title = "NO FIRE FOR " + n + " S"; J.base = G.cnt[C_FIRE]; J.limit = (float)J.target; break;
    case JobKind::Bins: J.title = n + " BINS IN " + std::to_string((int)J.limit) + " S"; J.base = G.cnt[C_BIN]; break;
    case JobKind::House: J.title = "EMPTY A WHOLE HOUSE"; J.base = G.cnt[C_HOUSE]; break;
    default: break;
  }
  sfx(Sfx::Ding, tr.pos, 1.4f, 0.6f); sfx(Sfx::Pop, tr.pos, 1.2f, 0.5f);
}

void Game::goalsEndJob(bool ok) {
  Goals& G = goals; Job& J = G.job;
  G.job.active = false; G.nextJob = G.rng.range(30.f, 45.f);
  G.resultT = 2.6f; G.result = ok ? 1 : -1;
  const int k = jobK(G);
  if (ok) {
    G.done++; G.streak++;
    G.resultText = "JOB DONE!";
    score += 10 + 5 * k;
    if (!tr.exploded && !tr.panic) tr.stab = std::min(tune::STAB_MAX, tr.stab + 6.f);
    sfx(Sfx::Fanfare, tr.pos, 1.3f, 0.6f); sfx(Sfx::Kaching, tr.pos, 1.f, 0.7f);
    fx(FxKind::Confetti, tr.pos + v3(0, 4, 0), 50, v3(0, 8, 0)); fx(FxKind::Star, tr.pos + v3(0, 3, 0), 10);
    pop("JOB DONE!", tr.pos + v3(0, 6.f, 0), Color{140, 255, 160, 255}, 1.6f);
    if (G.streak >= 3) {
      G.streak = 0; G.golden = 15.f;
      G.resultText = "GOLDEN TRUCK! 2x";
      pop("GOLDEN TRUCK! DOUBLE POINTS!", tr.pos + v3(0, 7.5f, 0), kGold, 1.8f);
      say(100, "I FEEL SHINY. AND RICH.", 3.2f, true);
      sfx(Sfx::Cheer, tr.pos, 1.f, 0.8f);
      fx(FxKind::Glitter, tr.pos + v3(0, 3, 0), 80, v3(0, 6, 0), kGold, 1.4f);
    }
  } else {
    G.failed++; G.streak = 0;
    G.resultText = "TOO SLOW!";
    sfx(Sfx::FailTrombone, tr.pos, 1.f, 0.5f);
    const int which = G.rng.i(3);
    if (which == 0) {
      G.sulkT = 10.f; pop("GARY SULKS", tr.pos + v3(0, 6.f, 0), Color{170, 190, 255, 255}, 1.3f);
      say(100, "FINE. I'LL JUST DRIVE SLOWLY. SADLY.", 3.2f, true);
    } else if (which == 1) {
      pop("BANANA RAIN!", tr.pos + v3(0, 6.f, 0), Color{255, 230, 80, 255}, 1.5f);
      RngKeep keep(*this);
      for (int i = 0; i < 6; i++) {
        const Player& p = pl[i % 2]; if (!p.joined) continue;
        V3 at = p.pos + v3(G.rng.range(-4.f, 4.f), 14.f + G.rng.range(0.f, 4.f), G.rng.range(-4.f, 4.f));
        int b = spawnItem(ItemId::Banana, at, v3(0, -3.f, 0), -1); items[b].owned = false;
      }
    } else {
      pop("BLUB BLUB!", tr.pos + v3(0, 6.f, 0), Color{150, 220, 255, 255}, 1.4f);
      tr.fx[(int)TFx::Bubbles] = 4.f; fx(FxKind::Bubble, tr.pos + v3(0, 3, 0), 40, v3(0, 3, 0));
      say(100, "*BLUB* MY TUMMY IS FULL OF SOAP.", 3.f, true);
    }
  }
  (void)J;
}

void Game::goalsJobsUpdate(float dt) {
  Goals& G = goals; Job& J = G.job;
  G.resultT = std::max(0.f, G.resultT - dt);
  G.golden = std::max(0.f, G.golden - dt);
  G.sulkT = std::max(0.f, G.sulkT - dt);
  if (G.sulkT > 0 && autoMode() && tr.ap == Ap::Drive) tr.speed = std::min(tr.speed, 1.5f);
  if (cfg.chaos < 0.01f || G.kp != Kick::None) return;
  if (J.active) {
    J.t += dt;
    const int k = J.kind;
    long v = 0;
    switch ((JobKind)k) {
      case JobKind::Gnomes: v = G.cnt[C_GNOME] - J.base; break;
      case JobKind::Tree: v = G.cnt[C_TREE] - J.base; break;
      case JobKind::Combo: v = combo; break;
      case JobKind::Crunch: v = G.cnt[C_CRUNCH] - J.base; break;
      case JobKind::Throw: v = G.cnt[C_THROW] - J.base; break;
      case JobKind::Car: v = G.cnt[C_CAR] - J.base; break;
      case JobKind::Lift: v = G.cnt[C_LIFT] - J.base; break;
      case JobKind::GiveBack: v = G.cnt[C_GIVE] - J.base; break;
      case JobKind::Dance: v = G.cnt[C_DANCE] - J.base; break;
      case JobKind::Honk: v = G.cnt[C_HONK] - J.base; break;
      case JobKind::TwoHouses: v = G.cnt[C_HOUSE] - J.base; break;
      case JobKind::Pink: v = G.cnt[C_PINK] - J.base; break;
      case JobKind::NoFire: v = (long)J.t; break;
      case JobKind::Bins: v = G.cnt[C_BIN] - J.base; break;
      case JobKind::House: v = G.cnt[C_HOUSE] - J.base; break;
      default: break;
    }
    J.shown = (int)v;
    if (k == (int)JobKind::NoFire) {
      if (G.cnt[C_FIRE] > J.base) { goalsEndJob(false); return; }
      if (J.t >= J.limit) { goalsEndJob(true); return; }
    } else {
      if (v >= J.target) { goalsEndJob(true); return; }
      if (J.t >= J.limit) { goalsEndJob(false); return; }
    }
    return;
  }
  // between jobs: not while the world is busy with something big or the truck is in trouble
  if (tr.panic || phone.st != PhSt::Idle || phone.mashT > 0) return;
  G.nextJob -= dt;
  if (G.nextJob > 0 || setPieceActive() || t < 20.f) return;
  int opts[JOB_COUNT], n = 0;
  for (int pass = 0; pass < 2 && n == 0; pass++) {
    if (pass == 1) G.usedMask = 0;                                  // all of them seen (a long night shift): start over, but never the same twice in a row
    for (int i = 0; i < JOB_COUNT; i++) {
      if ((G.usedMask >> i) & 1u) continue;
      if (i == G.lastKind) continue;
      if (goalsJobPossible(i)) opts[n++] = i;
    }
  }
  if (n == 0) { G.nextJob = 5.f; return; }
  goalsStartJob(opts[G.rng.i(n)]);
}

void Game::goalsGoldenFx(float dt) {
  if (goals.golden <= 0) return;
  if (goals.rng.chance(dt * 14.f)) fx(FxKind::Glitter, tr.pos + v3(goals.rng.range(-1.5f, 1.5f), goals.rng.range(0.5f, 3.5f), goals.rng.range(-3.f, 3.f)), 2, v3(0, 2, 0), kGold, 0.8f);
}

// ---------------------------------------------------------------- shift twists
void Game::goalsTwistUpdate(float dt) {
  Goals& G = goals;
  if (G.twist < 0) return;
  G.twistT += dt; G.popCd = std::max(0.f, G.popCd - dt);
  if (G.cd.size() < items.size()) G.cd.resize(items.size(), 0.f);
  switch ((Twist)G.twist) {
    case Twist::ShyBins: {
      for (size_t i = 0; i < items.size(); i++) {
        Item& it = items[i];
        G.cd[i] = std::max(0.f, G.cd[i] - dt);
        if (!fullBin(it) || it.st != IState::Rest || it.pinned >= 0 || G.cd[i] > 0) continue;
        if (distXZ(it.pos, tr.pos) > 70.f) continue;
        int close = 0; V3 away = v3(); float bd = 1e9f; int tooClose = 0;
        for (const Player& p : pl) {
          if (!p.joined || p.st == PState::Cab || p.seat != Seat::None) continue;
          float d = distXZ(p.pos, it.pos);
          if (d < 5.5f) { close++; if (d < bd) { bd = d; away = normXZ(it.pos - p.pos); } }
          if (d < 3.3f) tooClose++;
        }
        if (!tooClose) continue;
        if (close >= 2) { G.cd[i] = 1.8f; if (G.popCd <= 0) { pop("EEP! CORNERED!", it.pos + v3(0, 2.2f, 0), Color{255, 180, 255, 255}, 1.0f); G.popCd = 1.5f; } continue; }   // two of you: it freezes
        if (lenXZ(away) < 0.1f) away = v3(1, 0, 0);
        it.vel = away * 5.2f + v3(0, 6.5f, 0); it.st = IState::Fly; it.spinP = G.rng.range(-5.f, 5.f);
        G.cd[i] = 1.25f;
        sfx(Sfx::Boing, it.pos, 1.3f + G.rng.f() * 0.4f, 0.5f);
        if (G.popCd <= 0) { pop("BOING!", it.pos + v3(0, 2.2f, 0), Color{255, 240, 120, 255}, 0.9f); G.popCd = 1.2f; }
      }
      break;
    }
    case Twist::Sneaky: {
      auto seen = [&](const Item& it) {
        for (const Player& p : pl) {
          if (!p.joined || p.ctl == Ctl::Away) continue;
          V3 d = it.pos - p.pos; float l = lenXZ(d);
          if (l < 2.2f) return true;
          if (l < 28.f && std::fabs(angDiff(p.yaw, yawFromDir(d.x, d.z))) < 1.1f) return true;
        }
        return false;
      };
      static const V3 slot[4] = {{-0.75f, 1.2f, 4.45f}, {0.75f, 1.2f, 4.45f}, {-0.85f, 1.0f, -4.2f}, {0.85f, 1.0f, -4.2f}};
      // riders: stay on, or get taken off by somebody
      for (size_t r = 0; r < G.riders.size();) {
        int ii = G.riders[r];
        if (ii < 0 || ii >= (int)items.size() || !items[ii].alive || items[ii].st != IState::Rest) { G.riders.erase(G.riders.begin() + r); continue; }
        Item& it = items[ii];
        int s = (int)(r % 4);
        it.pos = truckLocal(slot[s]); it.pos.y += std::fabs(std::sin(t * 3.f + (float)r)) * 0.12f; it.vel = v3(); it.yaw = tr.yaw + std::sin(t * 2.f + (float)r) * 0.3f;
        if (G.popCd <= 0 && G.rng.chance(dt * 0.08f)) { pop("HEE HEE!", it.pos + v3(0, 1.6f, 0), Color{255, 120, 120, 255}, 0.9f); sfx(Sfx::Squeak, it.pos, 1.5f, 0.4f); G.popCd = 2.5f; }
        r++;
      }
      for (size_t i = 0; i < items.size(); i++) {
        Item& it = items[i];
        if (!it.alive || it.id != ItemId::Gnome || it.st != IState::Rest || it.pinned >= 0) continue;
        bool rider = std::find(G.riders.begin(), G.riders.end(), (int)i) != G.riders.end();
        if (rider) continue;
        float dTr = distXZ(it.pos, tr.pos);
        if (dTr > 48.f || G.riders.size() >= 4) continue;
        if (seen(it)) continue;
        // creep towards the truck, hopping, while nobody looks
        V3 dir = normXZ(tr.pos - it.pos);
        it.owned = false; it.pTaken = false;
        it.pos = it.pos + dir * (1.7f * dt); it.pos.y = std::fabs(std::sin(t * 9.f + (float)i)) * 0.22f; it.yaw = yawFromDir(dir.x, dir.z);
        world.resolveCircle(it.pos, 0.35f);
        if (dTr < 5.2f) {
          G.riders.push_back((int)i); it.vel = v3();
          pop("PSST! A GNOME HOPPED ON!", it.pos + v3(0, 2.2f, 0), Color{255, 150, 150, 255}, 1.0f); sfx(Sfx::Squeak, it.pos, 1.2f, 0.6f);
        }
      }
      break;
    }
    case Twist::Hungry: {
      sinceFeed += dt;                                              // the tummy clock runs faster
      sinceFeed -= dt * 0.35f;                                      // ... well, 1.65 times as fast: the crew must stay fair
      break;
    }
    case Twist::Windy: {
      G.twistT2 -= dt;
      if (G.twistT2 <= 0 && windT <= 0) {
        float ang = G.rng.f() * TAU_F; windX = std::sin(ang) * 10.f; windZ = std::cos(ang) * 10.f; windT = 4.5f; G.twistT2 = G.rng.range(5.f, 8.f);
        sfx(Sfx::Whoosh, tr.pos, 0.5f, 0.6f);
        fx(FxKind::Leaf, tr.pos + v3(0, 2, 0), 40, v3(windX, 2, windZ), Color{230, 170, 60, 255});
      }
      break;
    }
    case Twist::Boing: {
      // now and then something near the crew cannot sit still (straight up, so it stays where it belongs)
      G.twistT2 -= dt;
      if (G.twistT2 > 0) break;
      G.twistT2 = G.rng.range(1.4f, 3.0f);
      std::vector<int> near;
      for (size_t i = 0; i < items.size(); i++) {
        const Item& it = items[i];
        if (!it.alive || it.st != IState::Rest || it.pinned >= 0 || (itemDef(it.id).flags & F_FIXED)) continue;
        for (const Player& p : pl) { if (!p.joined) continue; const float d = distXZ(p.pos, it.pos); if (d > 2.f && d < 18.f) { near.push_back((int)i); break; } }
      }
      if (near.empty()) break;
      Item& it = items[near[G.rng.i((int)near.size())]];
      it.vel = v3(0, G.rng.range(7.f, 10.f), 0); it.st = IState::Fly; it.spinY = G.rng.range(-5.f, 5.f);
      sfx(Sfx::Boing, it.pos, 0.8f + G.rng.f() * 0.6f, 0.6f);
      if (G.popCd <= 0) { pop("BOING!", it.pos + v3(0, 2.2f, 0), Color{255, 160, 255, 255}, 0.9f); G.popCd = 4.f; }
      break;
    }
    default: break;
  }
}

// ---------------------------------------------------------------- the one update
void Game::goalsUpdate(float dt) {
  Goals& G = goals;
  if (!G.on) return;
  // the gate and its mood
  G.need = goalsNeed();
  G.fedFrac = G.need > 0 ? sat((float)goalsFedCount() / G.need) : 1.f;
  const bool full = goalsFedCount() >= G.need;
  // say it before it happens, and again after the kick, big and in the middle: how many are missing
  const bool soon = outcome == Outcome::Running && !full && !G.open && (G.kp != Kick::None || (G.kicks == 0 && world.dumpS - tr.s < 130.f));
  if (soon && G.hungryT <= 0 && G.kp == Kick::None) { say(100, "STOP! THE GATE IS STILL HUNGRY!", 3.4f, true); sfx(Sfx::Rumble, G.gatePos, 0.8f, 0.7f); }
  G.hungryT = soon ? 7.f : (full || G.open ? 0.f : std::max(0.f, G.hungryT - dt));
  if (G.kp == Kick::None) {
    float near = sat(1.f - (distXZ(tr.pos, G.gatePos) - 40.f) / 80.f);
    float want = full || (G.open && !G.grudge) ? 1.f : -0.9f * near;
    G.gateMood = approach(G.gateMood, want, 2.f * dt);
    G.gateWow = std::max(0.f, G.gateWow - dt);
    G.bootExt = std::max(0.f, G.bootExt - dt * 2.f);
  }
  if (full && G.satT <= 0 && G.need > 0) {
    G.satT = 0.001f;
    if (!G.grudge) { pop("GATE IS HAPPY!", G.gatePos + v3(0, 10.f, 0), Color{140, 255, 160, 255}, 1.6f); sfx(Sfx::Cheer, tr.pos, 1.2f, 0.5f); sfx(Sfx::Ding, tr.pos, 1.4f, 0.7f); fx(FxKind::Heart, G.gatePos + v3(0, 8, 0), 10, v3(0, 3, 0)); }
  }
  if (G.satT > 0) G.satT += dt;
  if (G.kicks > 0) catchupCd = std::min(catchupCd, 4.f);       // after a kick the flush-o-pult is quicker with stragglers
  goalsCount(dt);
  goalsLevelUpdate(dt);
  goalsJobsUpdate(dt);
  goalsTwistUpdate(dt);
  goalsGoldenFx(dt);
  // levels: a hungrier truck from level 3 on (normal and hard), and the two score bonuses
  if (cfg.difficulty >= 1 && G.level >= 3 && cfg.chaos > 0.01f && sinceFeed > tune::HUNGER_GRACE && !tr.panic)
    hurtTruck(tune::HUNGER_DRAIN * cfg.chaos * dt * 0.2f * (G.level - 2) * (cfg.difficulty == 2 ? 1.3f : 1.f), "hunger", tr.pos, true);
  const int mult = (G.twist == (int)Twist::Hungry ? 2 : 1) * (G.golden > 0 ? 2 : 1);
  int ds = score - G.prevScore;
  if (ds > 0 && mult > 1) score += ds * (mult - 1);
  G.prevScore = score;
}

}  // namespace cc
