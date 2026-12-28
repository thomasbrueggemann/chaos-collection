// The mini games: see minigame.hpp. Everything here runs instead of Game::step while a mini game is on.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, MINT{140, 255, 160, 255}, SKY{130, 215, 255, 255}, ORA{255, 170, 60, 255};

const MiniExt* miniExt(MiniKind k) {
  switch (k) {
    case MiniKind::Pump: return &miniPump; case MiniKind::Waffle: return &miniWaffle; case MiniKind::Colour: return &miniColour; case MiniKind::Chicken: return &miniChicken;
    case MiniKind::Paint: return &miniPaint; case MiniKind::Toilet: return &miniToilet; case MiniKind::Gnome: return &miniGnome; case MiniKind::Slide: return &miniSlide; default: return nullptr;
  }
}
bool miniTrack(MiniKind k) { if (const MiniExt* e = miniExt(k)) return e->track; return k == MiniKind::Race; }
bool miniPoints(MiniKind k) { if (const MiniExt* e = miniExt(k)) return e->points && !e->knockout && !e->track; return k == MiniKind::Bumper || k == MiniKind::Rain || k == MiniKind::Potato; }
bool miniClock(MiniKind k) { if (const MiniExt* e = miniExt(k)) return e->clock; return k == MiniKind::Bumper || k == MiniKind::Rain; }
bool miniKnockout(MiniKind k) { if (const MiniExt* e = miniExt(k)) return e->knockout; return k == MiniKind::Sausage; }

const MiniDef& miniDef(MiniKind k) {
  if (const MiniExt* e = miniExt(k)) return e->def;
  static const MiniDef d[(int)MiniKind::Pump] = {
    {"TRASH DASH", "First kart to the finish line wins!", "Yellow arrows make you fast. Watch out for the tyres!", "USE SURPRISE", 60.f},
    {"BUMPER BINS", "Bump the others off the bouncy castle!", "One point for every plop. Eat the pill: GIANT!", "BUMP!", 34.f},
    {"IT'S RAINING TRASH", "Catch it! Trophies count triple.", "Five in a row: double points! Green bags stink.", "DASH", 30.f},
    {"STINKY POTATO", "Don't be the one holding the bag!", "Touch somebody. Every round has its own rule!", "DASH", 60.f},
    {"SAUSAGE SPIN", "Jump over the giant sausage!", "Dodge the mustard! Last one standing wins.", "JUMP", 40.f}};
  return d[std::clamp((int)k, 0, (int)MiniKind::Pump - 1)];
}

const char* miniName(const Game& g, int i) {
  if (i < 2) return charDef(g.pl[i].ch).name;
  if (i == 2) return g.mini.pad.on ? "THE PHONE" : "GARY";
  return "GRANNY";
}

V3 miniWorldAt(const Game& g, V3 p, float* yaw) {
  const MiniGame& m = g.mini;
  if (const MiniExt* e = miniExt(m.k); e && e->at) return e->at(g, p, yaw);
  if (m.k != MiniKind::Race) { if (yaw) *yaw = 0; return m.at + p; }
  const float s = m.s0 + p.z; if (yaw) *yaw = g.world.route.yawAt(s);
  V3 q = g.world.route.posAt(s, p.x); q.y = p.y; return q;
}
V3 miniWorld(const Game& g, const MiniRunner& r, float a, float* yaw) {
  float base; const V3 q = miniWorldAt(g, V3{lerpf(r.pp.x, r.p.x, a), lerpf(r.pp.y, r.p.y, a), lerpf(r.pp.z, r.p.z, a)}, &base);
  if (yaw) *yaw = base + lerpAngle(r.pyaw, r.yaw, a) * (miniTrack(g.mini.k) ? -1.f : 1.f);     // on the road + is right
  return q;
}

bool miniHides(const Game& g, V3 at) {
  if (!g.mini.race()) return false;
  const Route& R = g.world.route; const float s = R.project(at);
  return s > g.mini.s0 - 12.f && s < g.mini.s0 + g.mini.len + 25.f && std::fabs(R.latOf(at, s)) < 5.6f;
}

float miniStepY(int place) { static const float y[4] = {2.6f, 1.8f, 1.1f, 0.f}; return y[std::clamp(place - 1, 0, 3)]; }

// ---------------------------------------------------------------- when
static constexpr float FIRST = 70.f, GAP = 115.f;
static constexpr int PER_SHIFT = 3;

void miniInit(Game& g) {
  MiniGame& m = g.mini; const uint32_t used = m.used;
  const bool near = m.phoneNear; m = MiniGame{}; m.used = used; m.phoneNear = near; m.rng.reseed(g.cfg.seed * 9176u + (uint64_t)g.cfg.shift * 77u + 5u);
  m.due = m.rng.range(FIRST, FIRST + 25.f);
}

bool miniFits(const Game& g) {
  if (g.outcome != Outcome::Running || g.cfg.practice || g.phone.st != PhSt::Idle || g.phoneDramatic() || g.upBusy() || g.tr.fire > 0.3f) return false;
  if (g.tr.ap == Ap::Dump || g.tr.ap == Ap::Done || g.tr.s > g.world.dumpS - 45.f || g.handoverT > 0) return false;
  if (g.sp.k != SpKind::None || g.goals.kp != Kick::None) return false;
  for (const Player& p : g.pl) if (p.joined && p.ctl == Ctl::Human && p.st == PState::Swim && g.plc.beach.dolphin[p.idx & 1].state) return false;
  return true;
}

void miniDirector(Game& g, float dt) {
  MiniGame& m = g.mini;
  if (!g.cfg.minis || m.played >= PER_SHIFT) return;
  m.due -= dt;
  if (m.due > 0 || !miniFits(g)) return;
  // one that has not been played for a while; the race comes first
  if ((m.used & ((1u << MINI_COUNT) - 1)) == (1u << MINI_COUNT) - 1) m.used = 0;
  int k = 0;
  if (m.used) do k = m.rng.i(MINI_COUNT); while (m.used >> k & 1);
  miniStart(g, (MiniKind)k);
}

// ---------------------------------------------------------------- the start of one
static void raceTrack(Game& g) {
  MiniGame& m = g.mini;
  auto put = [&](MObj k, float z, float x) { MiniObj o; o.k = k; o.p = v3(x, 0, z); m.obj.push_back(o); };
  float side = m.rng.sign(); int n = 0;
  for (float z = 34.f; z < m.len - 22.f; z += m.rng.range(17.f, 22.f), n++) {
    const int what = n % 4 == 1 ? 1 : (n % 4 == 3 ? m.rng.irange(0, 1) * 2 : m.rng.irange(2, 6));
    side = -side;
    if (what == 1) for (float x : {-3.f, 0.f, 3.f}) put(MObj::Box, z, x);                                        // a row of surprise bins
    else if (what == 0) { put(MObj::Pad, z, side * m.rng.range(1.2f, 3.2f)); }
    else if (what == 2) { put(MObj::Ramp, z, side * 1.8f); put(MObj::Cone, z + 7.f, side * 1.2f); put(MObj::Cone, z + 7.f, side * 2.4f); put(MObj::Pad, z + 1.f, -side * 3.2f); }
    else if (what == 3) { for (int i = 0; i < 4; i++) put(MObj::Cone, z + i * 0.7f, side * (4.f - i * 1.15f)); put(MObj::Pad, z + 6.f, -side * 2.4f); }   // a fence of cones across half the road
    else if (what == 4) { put(MObj::Puddle, z, side * 2.f); put(MObj::Puddle, z + 4.f, -side * 1.4f); }
    else if (what == 6) { put(MObj::Tyre, z, side * 3.9f); put(MObj::Tyre, z + 5.f, -side * 3.9f); }      // two tyres roll to and fro across the road
    else { put(MObj::Pad, z, 0.f); put(MObj::Cone, z + 9.f, side * 0.6f); }
  }
}

void miniStart(Game& g, MiniKind k) {
  MiniGame& m = g.mini; const MiniPad pad = m.pad;
  m.k = k; m.ph = MiniPh::Intro; m.t = m.T = m.clock = 0; m.obj.clear(); m.pad = pad; m.pad.age = 99; m.pad.on = m.pad.tap = false; m.winner = -1; m.tie = false; m.gained = 0; m.firstT = 0;
  m.used |= 1u << (int)k; m.played++; m.R = MINI_R; m.holder = -1; m.round = 0; m.passCd = 0; m.next = 0.6f; m.beats = 0; m.flip = 9.f;
  m.ang = m.rng.f() * PI_F; m.omega = 0;
  m.at = g.world.route.posAt(g.tr.s, 0) + v3(0, 46.f, 0);
  m.s0 = 8.f; m.len = std::min(410.f, g.world.dumpS - 45.f - m.s0);
  if (k == MiniKind::Race) raceTrack(g);
  const int slot = k == MiniKind::Race ? m.rng.i(4) : 0;      // who starts where: the dice decide
  for (int i = 0; i < MINI_RUNNERS; i++) {
    MiniRunner& r = m.r[i]; r = MiniRunner{};
    r.on = i >= 2 || g.pl[i].joined;
    r.skill = i == 2 ? 0.72f : i == 3 ? 0.6f : 0.66f; r.skill += (g.cfg.difficulty - 1) * 0.12f;
    if (k == MiniKind::Race) { r.p = v3(-3.f + 2.f * ((i + slot) % 4), 0, 0.f); r.lane = r.p.x; r.yaw = 0; }
    else { const float a = PI_F * 0.25f + i * PI_F * 0.5f; r.p = v3(-std::sin(a), 0, -std::cos(a)) * 5.f; r.yaw = a; }
    r.pp = r.p; r.pyaw = r.yaw;
  }
  m.lonely = 0; m.pump = {}; m.waffle = {}; m.colour = {}; m.chicken = {}; m.paint = {}; m.toilet = {}; m.gnome = {}; m.slide = {}; m.twist = {}; m.twist.iceFirst = m.rng.chance(0.5f);
  if (const MiniExt* e = miniExt(k)) if (e->start) e->start(g);
  for (Player& p : g.pl) p.prev = p.in;
  g.sfx(Sfx::RecordScratch, m.at, 1.f, 1.f); g.sfx(Sfx::Fanfare, m.at, 1.15f, 0.8f); g.beat(42);
}

// ---------------------------------------------------------------- the hands on the wheel
static float edge(const MiniGame& m, V3 p) { return m.R - lenXZ(p); }

static MiniIn robot(Game& g, int i, float dt) {
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; MiniIn in; Rng& R = m.rng;
  r.think -= dt;
  if (const MiniExt* e = miniExt(m.k)) return e->robot ? e->robot(g, i, dt) : in;
  auto go = [&](V3 to, float slack = 0.3f) { V3 d = to - r.p; d.y = 0; if (lenXZ(d) > slack) { d = normXZ(d); in.x = d.x; in.y = d.z; } };
  switch (m.k) {
    case MiniKind::Race: {
      // look ahead: steer to the arrows and bins, round the rest
      if (r.think <= 0) {
        r.think = 0.22f + (1.f - r.skill) * 0.5f; float best = -1e9f, lane = r.lane;
        for (float x : {-3.4f, -1.8f, 0.f, 1.8f, 3.4f}) {
          float w = -0.25f * std::fabs(x - r.p.x) + R.range(-1.f, 1.f) * (1.3f - r.skill);
          for (const MiniObj& o : m.obj) { const float dz = o.p.z - r.p.z; if (!o.alive || o.off > 0 || dz < 1.f || dz > 24.f || std::fabs((o.k == MObj::Tyre ? 3.9f * std::sin((m.clock + dz / 17.f) * 1.35f + o.p.z * 0.63f) : o.p.x) - x) > 1.3f) continue;
            w += o.k == MObj::Pad ? 3.f : o.k == MObj::Box ? (r.item == MiniItem::None ? 2.f : 0.f) : o.k == MObj::Ramp ? 1.f : -4.f; }
          for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && m.r[j].p.z > r.p.z && m.r[j].p.z < r.p.z + 7.f && std::fabs(m.r[j].p.x - x) < 1.4f) w -= 1.f;
          if (w > best) { best = w; lane = x; }
        }
        r.lane = lane;
      }
      in.x = clampf((r.lane - r.p.x) * 0.9f, -1.f, 1.f);
      if (r.item != MiniItem::None && r.itemT > 1.2f && R.chance(dt * 0.9f)) in.hit = true;
      break; }
    case MiniKind::Bumper: {
      if (r.think <= 0) {
        r.think = 0.25f; int bj = -1; float bd = 1e9f;
        for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && m.r[j].fall <= 0) { const float d = distXZ(m.r[j].p, r.p) + edge(m, m.r[j].p) * 0.7f; if (d < bd) { bd = d; bj = j; } }
        r.want = bj >= 0 ? m.r[bj].p + m.r[bj].v * 0.2f : v3(); r.lane = bj >= 0 ? distXZ(r.want, r.p) : 99.f;
        if (m.twist.pillOn && distXZ(m.twist.pill, r.p) < 12.f * r.skill) { r.want = m.twist.pill; r.lane = 99.f; }
        else if (bj >= 0 && r.lane < 2.3f && r.dashT <= 0 && m.twist.big[i] <= 0) { const V3 back = normXZ(r.p - m.r[bj].p + v3(0.02f, 0, 0.01f)); r.want = r.p * 0.35f + rotY(back, R.range(-0.7f, 0.7f)) * 3.5f; r.lane = 99.f; r.think = R.range(0.45f, 0.8f); }      // too close to do any harm: fall back for a run-up
      }
      if (edge(m, r.p + r.v * 0.55f) < 1.1f) go(v3(), 0.f); else go(r.want, 0.2f);
      if (r.dashCd <= 0 && r.lane < 3.6f && edge(m, r.p) > 2.4f && R.chance(dt * 2.4f * r.skill)) in.hit = true;
      break; }
    case MiniKind::Rain: {
      if (r.think <= 0) {
        r.think = 0.2f + (1.f - r.skill) * 0.6f; float best = 0.f; r.want = r.p * 0.6f;
        for (const MiniObj& o : m.obj) { if (!o.alive || o.k == MObj::Stink || o.k < MObj::Good) continue;
          const float land = o.p.y / 6.5f, d = distXZ(o.p, r.p); if (d > land * 6.4f + 1.f) continue;
          float w = (o.k == MObj::Gold ? 2.6f : 1.f) / (0.8f + d * 0.3f); for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && distXZ(o.p, m.r[j].p) < d) w *= 0.45f;
          if (w > best) { best = w; r.want = o.p; } }
      }
      go(r.want, 0.25f);
      for (const MiniObj& o : m.obj) if (o.alive && o.k == MObj::Stink && o.p.y < 5.f && distXZ(o.p, r.p) < 1.7f) { const V3 d = normXZ(r.p - o.p + v3(0.05f, 0, 0)); in.x = d.x; in.y = d.z; }
      if (r.dashCd <= 0 && distXZ(r.want, r.p) > 3.5f && R.chance(dt * 1.5f)) in.hit = true;
      break; }
    case MiniKind::Potato: {
      if (m.holder < 0) { go(v3(), 3.f); break; }
      if (m.holder == i) {
        int bj = -1; float bd = 1e9f; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && distXZ(m.r[j].p, r.p) < bd) { bd = distXZ(m.r[j].p, r.p); bj = j; }
        if (bj >= 0) go(m.r[bj].p + m.r[bj].v * 0.15f, 0.f);
        if (r.dashCd <= 0 && bd < 4.5f && R.chance(dt * 3.f * r.skill)) in.hit = true;
      } else {
        if (r.think <= 0) { r.think = 0.3f; r.lane = R.sign() * 0.8f; }
        const V3 a = r.p - m.r[m.holder].p; const float d = lenXZ(a); V3 dir = rotY(normXZ(a), r.lane * 0.6f);
        if (edge(m, r.p) < 2.2f) dir = normXZ(rotY(normXZ(r.p * -1.f), r.lane) + dir * 0.5f);     // along the edge, not into it
        const float k = d < 6.f ? 1.f : 0.35f; in.x = dir.x * k * (0.75f + 0.3f * r.skill); in.y = dir.z * k * (0.75f + 0.3f * r.skill);
        if (d < 2.6f && r.dashCd <= 0 && R.chance(dt * 2.f)) in.hit = true;
      }
      break; }
    case MiniKind::Sausage: {
      const float a = std::atan2(r.p.x, r.p.z), w = std::fabs(m.omega); float d = std::fmod((a - m.ang) * (m.omega < 0 ? -1.f : 1.f), PI_F); if (d < 0) d += PI_F;
      const float in_ = w > 0.05f ? d / w : 9.f;                         // seconds until an arm comes by
      if (r.think <= 0 && in_ < 0.6f) { r.think = 0.5f; const float err = 0.03f + 0.02f * m.T * (1.15f - r.skill); r.lane = 0.27f + R.range(-err, err); r.jump = true; }
      if (r.jump && in_ < r.lane) { in.hit = true; r.jump = false; }
      if (lenXZ(r.p) < 4.5f || lenXZ(r.p) > 7.5f) go(normXZ(r.p + v3(0.01f, 0, 0)) * 6.f, 0.4f);
      for (const auto& b : m.twist.blob) if (b.t > 0 && b.t < 0.85f && distXZ(b.p, r.p) < 2.f && (b.id * 7 + i * 3) % 10 < (int)(r.skill * 11.f)) { const V3 d = normXZ(r.p - b.p + v3(0.02f, 0, 0.01f)); in.x = d.x; in.y = d.z; }
      break; }
    default: break;
  }
  return in;
}

PadFrame miniRobot(Game& g, int i) { const MiniIn in = robot(g, i, tune::SIM_DT); PadFrame f; f.sx = miniTrack(g.mini.k) ? in.x : -in.x; f.sy = in.y; f.a = in.hit; return f; }

static MiniIn hands(Game& g, int i, float dt) {
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; const float side = miniTrack(m.k) ? 1.f : -1.f;   // the arena is seen along +z: right is -x
  if (i < 2 && g.pl[i].ctl == Ctl::Human) { const PadFrame& f = g.pl[i].in; const bool a = f.a || f.z || f.b; MiniIn in{f.sx * side, f.sy, a, a && !r.aPrev}; r.aPrev = a; const float l = std::hypot(in.x, in.y); if (l > 1.f) { in.x /= l; in.y /= l; } return in; }
  if (i < 2 && (g.pl[i].ctl == Ctl::Idle || g.pl[i].ctl == Ctl::Away)) return {};
  if (i == 2 && m.pad.on) { MiniIn in{m.pad.x * side, m.pad.y, m.pad.a, m.pad.tap || (m.pad.a && !r.aPrev)}; r.aPrev = m.pad.a; m.pad.tap = false; return in; }
  return robot(g, i, dt);
}

MiniIn miniHands(Game& g, int i, float dt) { return hands(g, i, dt); }

static int voiceOf(const Game& g, int i) { return i < 2 ? charDef(g.pl[i].ch).voice : i == 2 ? 4 : 2; }
static void yelp(Game& g, int i, V3 at, float pitch = 1.3f) { g.sfx((Sfx)((int)Sfx::Voice1 + voiceOf(g, i)), at, pitch, 0.7f); }

// ---------------------------------------------------------------- the race
static void spinOut(Game& g, int i, float secs, const char* word, V3 at) {
  MiniRunner& r = g.mini.r[i]; if (r.inv > 0 || r.done) return;
  if (float& b = g.mini.twist.bubble[i]; b > 0) { b = 0; r.inv = 0.8f; g.pop("POP! SAVED!", at + v3(0, 2.4f, 0), SKY, 1.2f); g.sfx(Sfx::Pop, at, 1.4f, 1.f); g.fx(FxKind::Bubble, at + v3(0, 1, 0), 24, v3(0, 3, 0)); return; }      // the bubble takes it
  if (i < 2 && g.pl[i].kid) secs *= 0.6f;
  r.spin = secs; r.inv = secs + 1.2f; r.boost = 0; r.v.z *= 0.35f;
  g.pop(word, at + v3(0, 2.2f, 0), YEL, 1.1f); g.fx(FxKind::Star, at + v3(0, 1.4f, 0), 7, v3(0, 2, 0)); g.sfx(Sfx::Sproing, at, 1.f, 0.8f); yelp(g, i, at);
}

static void useItem(Game& g, int i, V3 at) {
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; const MiniItem it = r.item; r.item = MiniItem::None;
  if (it == MiniItem::Turbo) { r.boost = 1.9f; g.sfx(Sfx::BurpBig, at, 1.2f, 0.9f); g.pop("TURBO BEANS!", at + v3(0, 2.4f, 0), MINT, 1.2f); g.fx(FxKind::Gas, at, 14, v3(0, 1, 0), Color{170, 220, 90, 255}); }
  else if (it == MiniItem::Banana) { MiniObj o; o.k = MObj::Banana; o.p = v3(r.p.x, 0, r.p.z - 2.4f); o.by = i; m.obj.push_back(o); g.sfx(Sfx::Squelch, at, 1.4f, 0.8f); g.pop("PLOP!", at + v3(0, 2.2f, 0), YEL, 1.f); }
  else if (it == MiniItem::Bubble) { m.twist.bubble[i] = 9.f; g.pop("BUBBLE!", at + v3(0, 2.4f, 0), SKY, 1.2f); g.sfx(Sfx::Slurp, at, 1.5f, 0.9f); g.fx(FxKind::Bubble, at + v3(0, 1, 0), 16, v3(0, 2, 0)); }
  else if (it == MiniItem::Horn) {
    g.sfx(Sfx::HornTuba, at, 1.f, 1.f); g.pop("HOOOONK!", at + v3(0, 2.6f, 0), ORA, 1.5f); g.fx(FxKind::Ring, at + v3(0, 1, 0), 1); r.honk = 0.6f; g.doShake(0.25f);
    for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && !m.r[j].done && std::fabs(m.r[j].p.z - r.p.z) < 15.f) spinOut(g, j, 0.7f, "YIKES!", miniWorldAt(g, m.r[j].p));
  }
}

static void raceStep(Game& g, float dt) {
  MiniGame& m = g.mini;
  float lead = 0; for (const MiniRunner& r : m.r) if (r.on) lead = std::max(lead, std::min(r.p.z, m.len));
  for (float& b : m.twist.bubble) b = std::max(0.f, b - dt);
  for (MiniObj& o : m.obj) if (o.k == MObj::Tyre) o.p.x = 3.9f * std::sin(m.clock * 1.35f + o.p.z * 0.63f);
  for (int i = 0; i < MINI_RUNNERS; i++) {
    MiniRunner& r = m.r[i]; if (!r.on) continue;
    MiniIn in = r.done ? MiniIn{} : hands(g, i, dt);
    const V3 at = miniWorldAt(g, r.p);
    r.itemT += dt; r.honk = std::max(0.f, r.honk - dt);
    if (in.hit) { if (r.item != MiniItem::None) useItem(g, i, at); else if (r.p.y <= 0.01f && r.spin <= 0) { r.v.y = 4.6f; r.squash = -0.4f; g.sfx(Sfx::Boing, at, 1.5f, 0.35f); } }   // nothing to use: a little hop
    // the gas pedal is stuck, all you do is steer
    float top = 14.2f * (1.f + clampf((lead - r.p.z) * 0.0045f, 0.f, 0.17f));                                                            // nobody is left behind
    if (i < 2 && g.pl[i].kid) top *= 1.06f;
    if (i >= 2 && !(i == 2 && m.pad.on)) top *= 0.93f + 0.06f * r.skill;
    if (r.boost > 0) { r.boost -= dt; top += 8.f; if (m.rng.chance(dt * 20.f)) g.fx(FxKind::Fire, at + v3(0, 0.5f, 0), 1, v3(), ORA, 0.7f); }
    if (r.spin > 0) { r.spin -= dt; top *= 0.35f; if (r.spin <= 0) r.yaw = 0; }
    if (r.done) top = 5.f;
    r.v.z = approach(r.v.z, top, (r.v.z > top ? 12.f : 11.f + (r.boost > 0 ? 25.f : 0.f)) * dt);
    r.steer = lerpf(r.steer, r.spin > 0 ? 0.f : in.x, dampT(9.f, dt));
    r.v.x = lerpf(r.v.x, r.steer * 7.6f * std::min(1.f, r.v.z / 9.f), dampT(r.p.y > 0.05f ? 1.5f : 8.f, dt));
    r.v.y -= 16.f * dt; r.p = r.p + r.v * dt;
    if (r.p.y <= 0) { if (r.v.y < -5.f) { r.squash = 0.5f; g.fx(FxKind::Dust, at, 8); g.sfx(Sfx::Boing, at, 0.8f, 0.4f); } r.p.y = 0; r.v.y = 0; }
    if (std::fabs(r.p.x) > MINI_LANE) { r.p.x = clampf(r.p.x, -MINI_LANE, MINI_LANE); r.v.x *= -0.35f; if (r.v.z > 11.f) { r.v.z -= 10.f * dt; if (m.rng.chance(dt * 9.f)) g.fx(FxKind::Spark, at + v3(0, 0.3f, 0), 2, v3(0, 2, 0)); } }
    r.yaw = r.spin > 0 ? r.yaw + dt * 13.f : lerpAngle(r.yaw, r.steer * 0.42f, dampT(10.f, dt)); r.walk += r.v.z * dt; r.inv = std::max(0.f, r.inv - dt);
    if (!r.done && r.p.z >= m.len) {
      r.done = true; r.doneT = m.T; int pl = 1; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && m.r[j].done && m.r[j].doneT <= r.doneT && m.r[j].place > 0) pl++;
      r.place = pl; if (pl == 1) m.firstT = m.T;
      g.pop(pl == 1 ? "FIRST!!" : pl == 2 ? "SECOND!" : pl == 3 ? "THIRD!" : "ALSO HERE!", at + v3(0, 3.f, 0), pl == 1 ? YEL : SKY, pl == 1 ? 2.f : 1.3f);
      g.fx(FxKind::Confetti, at + v3(0, 2, 0), pl == 1 ? 50 : 20, v3(0, 6, 0)); g.sfx(pl == 1 ? Sfx::Cheer : Sfx::Ding, at, 1.f, 0.9f);
    }
    if (r.done) continue;
    for (MiniObj& o : m.obj) {
      if (!o.alive || o.off > 0 || std::fabs(o.p.z - r.p.z) > 1.7f || std::fabs(o.p.x - r.p.x) > (o.k == MObj::Pad ? 1.5f : o.k == MObj::Ramp ? 1.6f : 1.25f)) continue;
      const bool low = r.p.y < 0.55f;
      if (o.k == MObj::Pad && low && r.boost < 0.7f) { r.boost = 1.0f; g.sfx(Sfx::Whoosh, at, 1.4f, 0.8f); g.pop("ZOOM!", at + v3(0, 2.2f, 0), YEL, 0.9f); }
      else if (o.k == MObj::Ramp && r.p.y < 0.3f && r.v.y <= 0.1f) { r.v.y = 7.8f; r.p.y = 0.3f; g.sfx(Sfx::SlideUp, at, 1.2f, 0.7f); g.pop("WHEEEE!", at + v3(0, 2.4f, 0), SKY, 1.f); }
      else if (o.k == MObj::Box && r.p.y < 1.6f) {
        o.off = 5.f; g.sfx(Sfx::Pop, at, 1.1f, 0.9f); g.fx(FxKind::Confetti, at + v3(0, 1, 0), 12, v3(0, 4, 0));
        if (r.item == MiniItem::None) { const bool last = lead - r.p.z > 14.f; r.item = m.rng.chance(last ? 0.7f : 0.4f) ? MiniItem::Turbo : m.rng.chance(0.45f) ? MiniItem::Banana : m.rng.chance(0.5f) ? MiniItem::Bubble : MiniItem::Horn; r.itemT = 0; }
      } else if (o.k == MObj::Cone && r.p.y < 0.8f) { o.alive = false; r.v.z *= 0.72f; r.squash = 0.4f; g.sfx(Sfx::Bonk, at, 1.3f, 0.7f); g.fx(FxKind::Dust, at, 5); if (m.rng.chance(0.4f)) g.pop("CONE!", at + v3(0, 2.f, 0), ORA, 0.9f); }
      else if (o.k == MObj::Tyre && r.p.y < 0.9f && r.inv <= 0) { r.v.x += (r.p.x < o.p.x ? -1.f : 1.f) * 4.f; g.sfx(Sfx::Bonk, at, 0.7f, 0.9f); spinOut(g, i, 0.7f, m.rng.chance(0.5f) ? "TYRED!" : "ROLL OVER!", at); }
      else if (o.k == MObj::Puddle && low && r.inv <= 0) { r.inv = 1.f; r.v.x += (r.p.x < o.p.x ? -1.f : 1.f) * 5.f; r.v.z *= 0.9f; g.sfx(Sfx::Splash, at, 1.2f, 0.6f); g.fx(FxKind::Water, at, 14, v3(0, 3, 0)); }
      else if (o.k == MObj::Banana && low && r.inv <= 0 && !(o.by == i && o.t < 1.f)) { o.alive = false; spinOut(g, i, 1.0f, "BANANA!", at); }
    }
  }
  // rubbing shoulders
  for (int i = 0; i < MINI_RUNNERS; i++) for (int j = i + 1; j < MINI_RUNNERS; j++) {
    MiniRunner &a = m.r[i], &b = m.r[j]; if (!a.on || !b.on) continue;
    const float dx = b.p.x - a.p.x, dz = b.p.z - a.p.z; if (std::fabs(dx) > 1.5f || std::fabs(dz) > 2.1f || std::fabs(a.p.y - b.p.y) > 1.2f) continue;
    const float s = dx < 0 ? -1.f : 1.f, push = 1.5f - std::fabs(dx); a.p.x -= s * push * 0.25f; b.p.x += s * push * 0.25f;
    MiniRunner& back = dz >= 0 ? a : b; if (!back.done) back.v.z -= 7.f * tune::SIM_DT * 2.f;                            // nobody stays glued to a neighbour: the one behind drops back a little
    if (a.dashCd <= 0) { a.dashCd = 0.5f; a.v.x -= s * 3.f; b.v.x += s * 3.f; g.sfx(Sfx::Bonk, miniWorldAt(g, a.p), 1.1f, 0.5f); g.fx(FxKind::Spark, miniWorldAt(g, (a.p + b.p) * 0.5f) + v3(0, 0.6f, 0), 4, v3(0, 2, 0)); }
  }
}

// ---------------------------------------------------------------- the arena
static void toss(Game& g, int i) {   // over the edge, with a brolly
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; const V3 at = m.at + r.p;
  r.fall = 0.001f; r.stun = 0; r.dashT = 0; g.sfx(Sfx::SlideDown, at, 1.f, 0.9f); yelp(g, i, at, 1.6f);
  if (m.k != MiniKind::Bumper) return;
  if (r.hitBy >= 0 && r.hitT > 0) {
    m.r[r.hitBy].score += 1.f; g.pop("+1", m.at + m.r[r.hitBy].p + v3(0, 2.8f, 0), YEL, 1.5f); g.sfx(Sfx::Ding, at, 1.3f, 0.9f);
    g.pop(m.rng.chance(0.5f) ? "BYE BYE!" : "PLOP!", at + v3(0, 1.8f, 0), SKY, 1.5f);
  } else g.pop("WHOOPSIE!", at + v3(0, 1.8f, 0), SKY, 1.3f);
}

static void arenaMove(Game& g, int i, MiniIn in, float dt) {
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; const V3 at = m.at + r.p;
  r.dashCd = std::max(0.f, r.dashCd - dt); r.dashT = std::max(0.f, r.dashT - dt); r.stun = std::max(0.f, r.stun - dt); r.inv = std::max(0.f, r.inv - dt); r.hitT = std::max(0.f, r.hitT - dt);
  if (r.fall > 0) {   // falling, then floating back in under an umbrella
    r.fall += dt; r.v.y -= 14.f * dt; r.p = r.p + r.v * dt;
    if (miniKnockout(m.k)) { r.out = true; if (r.fall > 3.f) r.p.y = -60.f; return; }
    if (r.fall > 1.3f) {
      if (!r.back) { r.back = true; const float a = m.rng.f() * TAU_F; r.p = v3(std::sin(a) * 3.f, 9.f, std::cos(a) * 3.f); r.pp = r.p; }   // up there once, not again on touching down
      r.v = v3(in.x * 3.f, -5.f, in.y * 3.f);
      if (const float l = lenXZ(r.p), mx = m.R - 1.f; l > mx) { r.p.x *= mx / l; r.p.z *= mx / l; }     // however they steer, they come down on the castle
      if (r.p.y <= 0.f) { r.p.y = 0; r.v = v3(); r.fall = 0; r.back = false; r.inv = 1.2f; r.hitBy = -1; r.squash = 0.5f; g.sfx(Sfx::Boing, at, 1.2f, 0.6f); }
    }
    return;
  }
  const MiniExt* ext = miniExt(m.k); if (ext && ext->move && m.ph == MiniPh::Play) ext->move(g, i, in, dt);
  const bool bump = m.k == MiniKind::Bumper, jump = ext ? ext->a == MiniBtn::Jump : m.k == MiniKind::Sausage, own = ext && ext->a == MiniBtn::Own;
  float spd = bump ? 7.4f : jump ? 5.f : 6.8f, acc = bump ? 15.f : 42.f;
  if (ext) { spd = ext->speed; acc = ext->accel; }
  if (m.k == MiniKind::Potato && m.holder == i) spd *= 1.1f;
  if (m.k == MiniKind::Potato && m.twist.rule == PotatoRule::Ice) { acc = 8.f; spd *= 1.1f; } else if (m.k == MiniKind::Potato && m.twist.rule == PotatoRule::Turbo) { spd *= 1.4f; acc = 55.f; }
  if (i < 2 && g.pl[i].kid) spd *= 1.08f;
  if (r.stun > 0) { in = MiniIn{}; acc = 9.f; }
  V3 want = v3(in.x, 0, in.y) * spd;
  if (in.hit && jump && r.p.y <= 0.01f) { r.v.y = 7.4f; r.squash = -0.5f; g.sfx(Sfx::Boing, at, 1.3f + 0.1f * i, 0.5f); }
  if (in.hit && !jump && !own && r.dashCd <= 0) {
    const V3 d = std::hypot(in.x, in.y) > 0.2f ? normXZ(v3(in.x, 0, in.y)) : fwdFromYaw(r.yaw);
    r.dashT = 0.28f; r.dashCd = bump ? 1.3f : 1.1f; r.v = r.v + d * (bump ? 8.5f : 9.f); r.yaw = yawFromDir(d.x, d.z); r.squash = -0.5f; g.sfx(Sfx::Whoosh, at, 1.2f, 0.6f);
  }
  if (r.dashT <= 0 || !bump) { V3 dv = want - flat(r.v); const float l = lenXZ(dv), mx = (r.dashT > 0 ? acc * 0.3f : acc) * dt; if (l > mx) dv = dv * (mx / l); r.v = r.v + dv; }
  r.v.y -= 19.f * dt; r.p = r.p + r.v * dt;
  if (r.p.y <= 0) { if (r.v.y < -4.f) r.squash = 0.35f; r.p.y = 0; r.v.y = 0; }
  const float sp = lenXZ(r.v); r.walk += sp * dt * 1.5f;
  if (sp > 0.8f && r.stun <= 0) r.yaw = lerpAngle(r.yaw, yawFromDir(r.v.x, r.v.z), dampT(12.f, dt));
  if (r.stun > 0) r.yaw += dt * 9.f;
  const float l = lenXZ(r.p);
  if (bump) { if (l > m.R + 0.35f) toss(g, i); }
  else if (l > m.R - 0.5f) { const V3 n = r.p * (1.f / l); const float y = r.p.y; r.p = n * (m.R - 0.5f); r.p.y = y; const float vn = r.v.x * n.x + r.v.z * n.z; if (vn > 0) { r.v.x -= n.x * vn * 1.4f; r.v.z -= n.z * vn * 1.4f; } }   // a soft rim
  if (m.k == MiniKind::Sausage && l < 1.6f) { const V3 n = normXZ(r.p + v3(0.001f, 0, 0)); r.p.x = n.x * 1.6f; r.p.z = n.z * 1.6f; }
}

static void arenaBump(Game& g) {
  MiniGame& m = g.mini; const bool hard = m.k == MiniKind::Bumper;
  for (int i = 0; i < MINI_RUNNERS; i++) for (int j = i + 1; j < MINI_RUNNERS; j++) {
    MiniRunner &a = m.r[i], &b = m.r[j]; if (!a.on || !b.on || a.fall > 0 || b.fall > 0) continue;
    const bool ga = hard && m.twist.big[i] > 0, gb = hard && m.twist.big[j] > 0; const float rr = (hard ? 1.7f : 1.1f) + 0.5f * ga + 0.5f * gb; V3 d = b.p - a.p; if (std::fabs(d.y) > 1.f) continue; d.y = 0; const float l = lenXZ(d); if (l > rr) continue;
    const V3 n = l > 0.01f ? d * (1.f / l) : v3(1, 0, 0); a.p = a.p - n * ((rr - l) * 0.5f); b.p = b.p + n * ((rr - l) * 0.5f);
    const float vr = (a.v.x - b.v.x) * n.x + (a.v.z - b.v.z) * n.z; if (vr <= 0) continue;
    const float k = hard ? 0.95f : 0.55f, ka = (a.dashT > 0 ? 0.35f : 1.f) * (ga ? 0.2f : gb ? 1.5f : 1.f), kb = (b.dashT > 0 ? 0.35f : 1.f) * (gb ? 0.2f : ga ? 1.5f : 1.f);   // whoever dashes stands firm, whoever is a giant even more so
    a.v = a.v - n * (vr * k * ka); b.v = b.v + n * (vr * k * kb * (a.dashT > 0 ? 1.35f : 1.f)); if (b.dashT > 0) a.v = a.v - n * (vr * 0.35f);
    if (hard) { if (vr > 2.f) { a.hitBy = j; a.hitT = 3.f; b.hitBy = i; b.hitT = 3.f; } }
    if (vr > 3.f) { a.squash = b.squash = 0.45f; const V3 at = m.at + (a.p + b.p) * 0.5f; g.sfx(hard ? Sfx::Boing : Sfx::Bonk, at, 0.8f + m.rng.f() * 0.4f, std::min(1.f, vr * 0.09f)); g.fx(FxKind::Star, at + v3(0, 1, 0), 4, v3(0, 2, 0)); if (hard && vr > 8.f) { g.pop(m.rng.chance(0.5f) ? "BOINK!" : "BUMP!", at + v3(0, 2, 0), YEL, 1.1f); g.doShake(0.15f); } }
  }
}

static void rainStep(Game& g, float dt) {
  MiniGame& m = g.mini; MiniTwistState& w = m.twist; const float secs = miniDef(m.k).secs; m.next -= dt;
  for (float& h : w.hot) h = std::max(0.f, h - dt);
  if (!w.shower && m.T > secs - 7.f) { w.shower = true; g.pop("TROPHY SHOWER!", m.at + v3(0, 5.f, 1.f), YEL, 2.4f); g.sfx(Sfx::PianoGliss, m.at, 1.3f, 1.f); g.sfx(Sfx::Cheer, m.at, 1.2f, 0.6f); g.doShake(0.25f); }
  if (w.wind > 0) w.wind -= dt; else if ((w.windNext -= dt) <= 0 && !w.shower) { w.wind = 3.2f; w.windNext = 5.5f; w.windA = m.rng.sign() * PI_F * 0.5f + m.rng.range(-0.4f, 0.4f); g.pop("WHOOSH! WINDY!", m.at + v3(0, 5.f, 1.f), SKY, 2.f); g.sfx(Sfx::Whoosh, m.at, 0.6f, 1.f); g.sfx(Sfx::Whistle, m.at, 0.7f, 0.5f); }
  if (m.next <= 0 && m.T < secs - 1.6f) {
    m.next = w.shower ? 0.2f : lerpf(0.55f, 0.3f, sat(m.T / secs)); MiniObj o; const float u = m.rng.f(); o.k = u < (w.shower ? 0.4f : 0.1f) ? MObj::Gold : u < (w.shower ? 0.5f : 0.3f) ? MObj::Stink : MObj::Good; o.look = m.rng.i(8);
    const float a = m.rng.f() * TAU_F, d = std::sqrt(m.rng.f()) * (m.R - 1.5f); o.p = v3(std::sin(a) * d, 15.f, std::cos(a) * d); m.obj.push_back(o);
  }
  for (MiniObj& o : m.obj) {
    if (!o.alive) continue;
    o.p.y -= 6.5f * dt; if (w.wind > 0) { o.p = o.p + fwdFromYaw(w.windA) * (2.6f * dt); if (const float l = lenXZ(o.p); l > m.R - 1.2f) { o.p.x *= (m.R - 1.2f) / l; o.p.z *= (m.R - 1.2f) / l; } }      // whole shadows wander off
    const V3 at = m.at + o.p; if (o.p.y > 1.9f) continue;
    int by = -1; float bd = o.k == MObj::Stink ? 0.95f : 1.35f; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on && distXZ(m.r[i].p, o.p) < bd) { bd = distXZ(m.r[i].p, o.p); by = i; }
    if (by >= 0) {
      MiniRunner& r = m.r[by]; o.alive = false;
      if (o.k == MObj::Stink) { if (w.hot[by] > 0) g.sfx(Sfx::Extinguish, at, 1.f, 0.7f); w.streak[by] = 0; w.hot[by] = 0; r.score = std::max(0.f, r.score - 1.f); r.stun = by < 2 && g.pl[by].kid ? 0.6f : 1.f; g.pop("POOH!", at + v3(0, 1.4f, 0), Color{170, 230, 90, 255}, 1.2f); g.sfx(Sfx::FartC, at, 1.f, 0.9f); g.fx(FxKind::Gas, at, 14, v3(0, 1, 0), Color{170, 220, 90, 255}); }
      else { const bool gold = o.k == MObj::Gold, hot = w.hot[by] > 0; const int pts = (gold ? 3 : 1) * (hot ? 2 : 1); r.score += (float)pts; r.squash = 0.3f; if (!hot && ++w.streak[by] >= 5) { w.streak[by] = 0; w.hot[by] = 6.f; g.pop("ON FIRE! x2", at + v3(0, 3.f, 0), ORA, 1.8f); g.sfx(Sfx::FireWhoosh, at, 1.2f, 0.9f); g.fx(FxKind::Fire, at + v3(0, 1, 0), 12, v3(0, 3, 0), ORA); }
        g.pop("+" + std::to_string(pts) + (gold ? "!" : ""), at + v3(0, 1.4f, 0), gold ? YEL : MINT, gold ? 1.6f : 1.f); g.sfx(gold ? Sfx::Kaching : Sfx::Gulp, at, 1.f + m.rng.f() * 0.3f, 0.8f); g.fx(gold ? FxKind::Coin : FxKind::Star, at, gold ? 14 : 5, v3(0, 3, 0)); }
    } else if (o.p.y <= 0.1f) { o.alive = false; if (o.k == MObj::Stink) g.fx(FxKind::Gas, at, 6, v3(0, 0.6f, 0), Color{170, 220, 90, 255}); else { g.fx(FxKind::Dust, at, 4); g.sfx(Sfx::Drop, at, 1.3f, 0.3f); } }
  }
  if (m.obj.size() > 60) m.obj.erase(std::remove_if(m.obj.begin(), m.obj.end(), [](const MiniObj& o) { return !o.alive; }), m.obj.end());
}

static constexpr int POTATO_ROUNDS = 4;
static void potatoStep(Game& g, float dt) {
  MiniGame& m = g.mini; m.passCd = std::max(0.f, m.passCd - dt);
  if (m.holder < 0) {
    m.next -= dt; if (m.next > 0 || m.round >= POTATO_ROUNDS) return;
    std::vector<int> c; float top = -1; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) top = std::max(top, m.r[i].score);
    for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on && (m.round == 0 || m.r[i].score >= top)) c.push_back(i);    // whoever is ahead gets it first
    m.holder = m.rng.pick(c); m.round++; m.passCd = 1.f;
    { PotatoRule& q = m.twist.rule; q = m.round == 1 ? PotatoRule::Plain : m.round >= POTATO_ROUNDS ? PotatoRule::Twice : (m.round == 2) == m.twist.iceFirst ? PotatoRule::Ice : PotatoRule::Turbo;
      m.fuse = m.fuse0 = q == PotatoRule::Twice ? m.rng.range(5.5f, 8.f) : m.rng.range(7.f, 10.f); static const char* word[4] = {"", "ICE RINK!", "TURBO FEET!", "LAST BAG: DOUBLE!"};
      if (q != PotatoRule::Plain) { g.pop(word[(int)q], m.at + v3(0, 5.f, 1.5f), q == PotatoRule::Ice ? SKY : q == PotatoRule::Turbo ? ORA : YEL, 2.3f); g.sfx(q == PotatoRule::Ice ? Sfx::IceCrack : q == PotatoRule::Turbo ? Sfx::FireWhoosh : Sfx::Kaching, m.at, 1.f, 1.f); } }
    const V3 at = m.at + m.r[m.holder].p; g.pop("YOU'VE GOT IT!", at + v3(0, 3, 0), Color{170, 230, 90, 255}, 1.6f); g.sfx(Sfx::Squelch, at, 0.8f, 1.f);
    return;
  }
  MiniRunner& h = m.r[m.holder]; const float was = m.fuse; m.fuse -= dt;
  const float beep = m.fuse < 2.5f ? 0.2f : m.fuse < 5.f ? 0.4f : 0.8f; if (std::floor(was / beep) != std::floor(m.fuse / beep)) g.sfx(Sfx::Tick, m.at + h.p, 1.f + (1.f - sat(m.fuse / m.fuse0)) * 0.8f, 0.8f);
  if (m.passCd <= 0) for (int j = 0; j < MINI_RUNNERS; j++) if (j != m.holder && m.r[j].on && distXZ(m.r[j].p, h.p) < 1.55f) {
    const int old = m.holder; m.holder = j; m.passCd = 0.7f; m.r[j].stun = 0.35f; const V3 at = m.at + m.r[j].p;
    g.pop(m.rng.chance(0.5f) ? "YOURS!" : "TAKE IT!", at + v3(0, 3, 0), Color{170, 230, 90, 255}, 1.3f); g.sfx(Sfx::Slurp, at, 1.4f, 0.8f); m.r[old].v = m.r[old].v + normXZ(m.r[old].p - m.r[j].p) * 4.f; return;
  }
  if (m.fuse > 0) return;
  const V3 at = m.at + h.p; g.pop("SPLOOOSH!", at + v3(0, 2.8f, 0), Color{170, 230, 90, 255}, 2.2f); g.sfx(Sfx::Splat, at, 0.7f, 1.f); g.sfx(Sfx::FartA, at, 0.8f, 1.f); g.fx(FxKind::Goo, at + v3(0, 1.5f, 0), 40, v3(0, 6, 0)); g.fx(FxKind::Gas, at, 20, v3(0, 1.5f, 0), Color{170, 220, 90, 255}); g.doShake(0.4f);
  h.stun = 1.6f; h.honk = 6.f;   // honk: green in the face
  for (int j = 0; j < MINI_RUNNERS; j++) if (j != m.holder && m.r[j].on) { const bool two = m.twist.rule == PotatoRule::Twice; m.r[j].score += two ? 2.f : 1.f; g.pop(two ? "+2" : "+1", m.at + m.r[j].p + v3(0, 2.6f, 0), YEL, 1.1f); }
  m.holder = -1; m.next = 1.9f;
}

static void mustard(Game& g, float dt) {      // the sausage squirts at people; whoever is hit stands there rubbing their eyes
  MiniGame& m = g.mini; MiniTwistState& w = m.twist;
  if ((w.squirt -= dt) <= 0) {
    w.squirt = lerpf(3.4f, 2.f, sat(m.T / 25.f)); std::vector<int> c; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on && !m.r[i].out && m.r[i].fall <= 0) c.push_back(i);
    if (!c.empty()) for (auto& b : w.blob) if (b.t <= 0 && b.lies <= 0) { V3 p = m.r[m.rng.pick(c)].p + v3(m.rng.range(-0.8f, 0.8f), 0, m.rng.range(-0.8f, 0.8f)); p.y = 0; if (const float l = lenXZ(p); l > 7.6f) p = p * (7.6f / l); b.p = p; b.t = 1.35f; b.id = w.squirts++; g.sfx(Sfx::Squelch, m.at, 1.5f, 0.9f); g.sfx(Sfx::Whistle, m.at + p, 1.5f, 0.4f); break; }
  }
  for (auto& b : w.blob) {
    b.lies = std::max(0.f, b.lies - dt); if (b.t <= 0 || (b.t -= dt) > 0) continue; b.t = 0; b.lies = 2.2f; const V3 at = m.at + b.p; g.sfx(Sfx::Splat, at, 1.2f, 0.9f); g.fx(FxKind::Goo, at + v3(0, 0.4f, 0), 18, v3(0, 3, 0), Color{255, 205, 30, 255});
    for (int i = 0; i < MINI_RUNNERS; i++) if (MiniRunner& r = m.r[i]; r.on && r.fall <= 0 && distXZ(r.p, b.p) < 1.45f && r.p.y < 1.f) { r.stun = i < 2 && g.pl[i].kid ? 0.2f : 0.5f; r.squash = 0.4f; g.pop("MUSTARD!", at + v3(0, 2.6f, 0), YEL, 1.2f); yelp(g, i, at, 1.5f); }
  }
}

static void sausageStep(Game& g, float dt) {
  MiniGame& m = g.mini; mustard(g, dt);
  const float dir = m.omega < 0 ? -1.f : 1.f, want = m.T < 0.8f ? 0.f : 1.35f + m.T * 0.085f;
  m.flip -= dt; float d2 = dir;
  if (m.flip <= 0) { m.flip = m.rng.range(7.f, 11.f); d2 = -dir; m.omega = d2 * 0.3f; g.pop("OTHER WAY!", m.at + v3(0, 4.5f, 0), ORA, 1.7f); g.sfx(Sfx::RecordScratch, m.at, 1.1f, 0.8f); }
  m.omega = approach(m.omega, d2 * want, 2.4f * dt);
  const float a0 = m.ang; m.ang += m.omega * dt;
  if (std::floor(a0 / PI_F) != std::floor(m.ang / PI_F)) { m.beats++; g.sfx(Sfx::Whoosh, m.at, 0.8f + std::fabs(m.omega) * 0.15f, 0.5f); }
  for (int i = 0; i < MINI_RUNNERS; i++) {
    MiniRunner& r = m.r[i]; if (!r.on || r.fall > 0 || r.p.y > 0.62f || r.inv > 0) continue;
    const float a = std::atan2(r.p.x, r.p.z); auto side = [&](float ang) { float x = std::fmod(a - ang, PI_F); if (x < 0) x += PI_F; return x; };
    const float x0 = side(a0), x1 = side(m.ang), wide = 0.42f / std::max(1.6f, lenXZ(r.p));
    if (std::min(x1, PI_F - x1) > wide && !(std::fabs(x1 - x0) > PI_F * 0.5f)) continue;
    const V3 out = normXZ(r.p), tan = v3(out.z, 0, -out.x) * dir; const V3 at = m.at + r.p;
    r.v = out * 9.f + tan * 5.f; r.v.y = 8.f; r.fall = 0.001f; r.score = m.T; r.out = true;
    g.pop(m.rng.chance(0.5f) ? "SAUSAGED!" : "WHAM! (BRATWURST)", at + v3(0, 2.4f, 0), ORA, 1.6f); g.sfx(Sfx::Bonk, at, 0.7f, 1.f); g.sfx(Sfx::SlideUp, at, 1.f, 0.8f); yelp(g, i, at, 1.6f); g.fx(FxKind::Star, at + v3(0, 1, 0), 10, v3(0, 3, 0)); g.doShake(0.25f);
  }
}

static void pillStep(Game& g, float dt) {      // eat it and be a giant for a while
  MiniGame& m = g.mini; MiniTwistState& w = m.twist; for (int i = 0; i < MINI_RUNNERS; i++) if (w.big[i] > 0 && (w.big[i] -= dt) <= 0) { w.big[i] = 0; g.sfx(Sfx::SlideDown, m.at + m.r[i].p, 1.4f, 0.7f); g.pop("SMALL AGAIN!", m.at + m.r[i].p + v3(0, 3.f, 0), SKY, 1.f); }
  if (!w.pillOn) {
    if ((w.pillNext -= dt) > 0 || m.T > miniDef(m.k).secs - 5.f) return;
    const float a = m.rng.f() * TAU_F, d = m.rng.range(0.f, m.R * 0.45f); w.pill = v3(std::sin(a) * d, 9.f, std::cos(a) * d); w.pillOn = true; g.sfx(Sfx::Whistle, m.at, 1.3f, 0.6f); return;
  }
  if (w.pill.y > 0) { w.pill.y = std::max(0.f, w.pill.y - 7.f * dt); if (w.pill.y <= 0) g.sfx(Sfx::Boing, m.at + w.pill, 1.4f, 0.6f); }
  int by = -1; float bd = 1.5f; if (w.pill.y < 1.5f) for (int i = 0; i < MINI_RUNNERS; i++) if (const MiniRunner& r = m.r[i]; r.on && r.fall <= 0 && distXZ(r.p, w.pill) < bd) { bd = distXZ(r.p, w.pill); by = i; }
  if (by < 0) return;
  w.pillOn = false; w.pillNext = 6.5f; w.big[by] = 5.f; const V3 at = m.at + m.r[by].p; m.r[by].squash = -0.5f; g.pop("GIANT!!", at + v3(0, 3.6f, 0), YEL, 2.2f); g.sfx(Sfx::Gulp, at, 0.7f, 1.f); g.sfx(Sfx::SlideUp, at, 0.7f, 1.f); g.fx(FxKind::Star, at + v3(0, 1, 0), 16, v3(0, 4, 0)); g.doShake(0.3f); yelp(g, by, at, 0.8f);
}

static void arenaStep(Game& g, float dt) {
  MiniGame& m = g.mini;
  if (m.k == MiniKind::Bumper) { pillStep(g, dt); const float secs = miniDef(m.k).secs; m.R = lerpf(MINI_R, 5.6f, smooth((m.T - 8.f) / (secs - 12.f))); }
  for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) arenaMove(g, i, hands(g, i, dt), dt);
  const MiniExt* ext = miniExt(m.k);
  if (!ext || ext->bump) arenaBump(g);
  if (ext && ext->step) ext->step(g, dt);
  if (m.k == MiniKind::Rain) rainStep(g, dt);
  if (m.k == MiniKind::Potato) potatoStep(g, dt);
  if (m.k == MiniKind::Sausage) sausageStep(g, dt);
}

// ---------------------------------------------------------------- the end of one
static bool over(const Game& g) {
  const MiniGame& m = g.mini; const float secs = miniDef(m.k).secs;
  if (m.T >= secs) return true;
  int left = 0, human = 0; for (int i = 0; i < MINI_RUNNERS; i++) { const MiniRunner& r = m.r[i]; if (!r.on) continue; const bool in = miniTrack(m.k) ? !r.done : !r.out; left += in; if (i < 2 && g.pl[i].ctl != Ctl::Idle) human += in; }
  if (miniTrack(m.k)) return left == 0 || (m.firstT > 0 && (m.T > m.firstT + 7.f || !human));
  if (m.k == MiniKind::Potato) return m.round >= POTATO_ROUNDS && m.holder < 0;
  if (const MiniExt* e = miniExt(m.k); e && e->over && e->over(g)) return true;
  if (miniKnockout(m.k)) return left <= 1 || m.lonely > 3.f;       // the robots needn't fight it out for ever
  return false;
}

static void tally(Game& g) {
  MiniGame& m = g.mini;
  for (MiniRunner& r : m.r) if (r.on) {
    if (miniTrack(m.k)) r.score = r.done ? 1000.f - r.doneT : r.p.z;
    if (miniKnockout(m.k) && !r.out) r.score = m.T + 1.f;
  }
  int firsts = 0;
  for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) { int pl = 1; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && m.r[j].score > m.r[i].score) pl++; m.r[i].place = pl; if (pl == 1) { firsts++; if (m.winner < 0) m.winner = i; } }
  m.tie = firsts > 1;
  if (MiniParty& P = m.party; P.on) {      // the mini games mode counts cup points, there is no shift to win anything for
    static const int pts[4] = {5, 3, 2, 1};
    for (int i = 0; i < MINI_RUNNERS; i++) { P.got[i] = m.r[i].on ? pts[std::clamp(m.r[i].place - 1, 0, 3)] * (P.last() ? 2 : 1) : 0; P.total[i] += P.got[i]; }
    for (int i = 0; i < MINI_RUNNERS; i++) { P.place[i] = 1; for (int j = 0; j < MINI_RUNNERS; j++) if (m.r[j].on && P.total[j] > P.total[i]) P.place[i]++; }
  }
  static const int prize[4] = {40, 25, 15, 10}; bool crew = false;
  if (!m.party.on) for (int i = 0; i < 2; i++) if (m.r[i].on) {
    m.gained += prize[std::clamp(m.r[i].place - 1, 0, 3)];
    if (m.r[i].place == 1) { crew = true; m.wins[i]++; g.storyNote(120 + (int)m.k, 10, std::string(charDef(g.pl[i].ch).name) + " won a game of " + miniDef(m.k).name + "."); }
  }
  g.score += m.gained;
  if (crew) g.tr.stab = std::min(tune::STAB_MAX, g.tr.stab + 8.f);     // a proud truck
  const V3 at = miniTrack(m.k) ? miniWorldAt(g, m.r[m.winner].p) : m.at;
  g.sfx(Sfx::Fanfare, at, 1.f, 1.f); g.sfx(Sfx::Cheer, at, 1.f, 0.9f); for (int k = 0; k < 4; k++) g.fx(k % 2 ? FxKind::Firework : FxKind::Confetti, at + v3((k - 1.5f) * 3.f, 5.f, 0), 40, v3(0, 5, 0));
}

// ---------------------------------------------------------------- the mini games mode: one after the other, then the cup
static void partyNext(Game& g, int first = -1) {
  MiniGame& m = g.mini; MiniParty& P = m.party; const uint32_t all = (1u << MINI_COUNT) - 1;
  if ((m.used & all) == all) m.used = P.mask;                     // all seen: from the top, but nothing twice in one cup
  if ((m.used & all) == all) m.used = P.mask = 0;
  int k = first; if (k < 0) do k = m.rng.i(MINI_COUNT); while (m.used >> k & 1);
  P.n++; P.mask |= 1u << k; miniStart(g, (MiniKind)k);
}

void partyBegin(Game& g, uint32_t used, int first) {
  MiniGame& m = g.mini; m.party = MiniParty{}; m.party.on = true; m.used = used; partyNext(g, first < 0 ? -1 : first % MINI_COUNT);
}

void partySkip(Game& g) { MiniGame& m = g.mini; if (!m.party.on || (m.ph != MiniPh::Intro && m.ph != MiniPh::Count && m.ph != MiniPh::Play)) return; m.party.n--; partyNext(g); }     // once it is counted it stays

static void partyCup(Game& g) {      // everybody on the steps, the best one highest
  MiniGame& m = g.mini; const MiniParty& P = m.party; m.k = MiniKind::Potato; m.R = MINI_R; m.holder = -1; m.obj.clear(); m.ph = MiniPh::Cup; m.t = 0; m.winner = -1; m.gained = 0;
  std::vector<int> ord; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) ord.push_back(i);
  std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return P.place[a] < P.place[b]; });
  static const float x[4] = {0.f, 2.6f, -2.6f, -5.2f};
  for (size_t k = 0; k < ord.size(); k++) { MiniRunner& r = m.r[ord[k]]; const bool on = r.on; r = MiniRunner{}; r.on = on; r.place = P.place[ord[k]]; r.p = r.pp = v3(x[k], miniStepY(r.place), 0); r.yaw = r.pyaw = PI_F; if (r.place == 1 && m.winner < 0) m.winner = ord[k]; if (r.place == 1 && ord[k] < 2) m.wins[ord[k]]++; }
  g.sfx(Sfx::Fanfare, m.at, 0.9f, 1.f); g.sfx(Sfx::Cheer, m.at, 1.f, 1.f); for (int k = 0; k < 5; k++) g.fx(k % 2 ? FxKind::Firework : FxKind::Confetti, m.at + v3((k - 2) * 3.f, 5.f, 0), 50, v3(0, 5, 0));
}

void miniStep(Game& g, float dt) {
  MiniGame& m = g.mini;
  if (g.events.size() > 4000) g.events.clear();
  m.t += dt; m.clock += dt; m.pad.age += dt; m.pad.on = m.pad.age < 2.f;
  g.shake = std::max(0.f, g.shake - dt * 2.2f);
  for (MiniRunner& r : m.r) { r.pp = r.p; r.pyaw = r.yaw; r.squash *= std::exp(-7.f * dt); if (m.k != MiniKind::Race || m.ph != MiniPh::Play) r.honk = std::max(0.f, r.honk - dt); else r.dashCd = std::max(0.f, r.dashCd - dt); }
  for (MiniObj& o : m.obj) { o.t += dt; o.off = std::max(0.f, o.off - dt); }
  auto to = [&](MiniPh p) { m.ph = p; m.t = 0; };
  auto pressed = [&](int i) { return g.pl[i].joined && g.pl[i].ctl == Ctl::Human && g.pl[i].in.a && !g.pl[i].prev.a; };
  switch (m.ph) {
    case MiniPh::Intro: {   // the card with the rules: everybody says "ready", or it goes by itself
      bool all = true, any = false; for (int i = 0; i < 2; i++) { if (m.t > 0.7f && pressed(i) && !m.r[i].ready) { m.r[i].ready = true; g.sfx(Sfx::Ding, m.at, 1.1f + 0.2f * i, 0.8f); } if (g.pl[i].joined && g.pl[i].ctl == Ctl::Human) { any = true; all &= m.r[i].ready; } }
      if ((any && all) || m.t > (any ? 12.f : 3.f)) to(MiniPh::Count);
      break; }
    case MiniPh::Count:
      if (std::floor(m.t) != std::floor(m.t - dt) || m.t <= dt) g.sfx(m.t >= 3.f ? Sfx::HornClown : Sfx::Beeper, m.at, m.t >= 3.f ? 1.2f : 1.f, 0.9f);
      for (int i = 0; i < 2; i++) { const PadFrame& f = g.pl[i].in; m.r[i].aPrev = f.a || f.z || f.b; }
      if (m.t >= 3.f) { to(MiniPh::Play); m.T = 0; }
      break;
    case MiniPh::Play:
      m.T += dt;
      if (m.k == MiniKind::Race) raceStep(g, dt); else if (const MiniExt* e = miniExt(m.k); e && e->run) e->run(g, dt); else arenaStep(g, dt);
      { bool any = false, in = false; for (int i = 0; i < 2; i++) if (m.r[i].on && g.pl[i].ctl != Ctl::Idle && g.pl[i].ctl != Ctl::Away) { any = true; in |= !m.r[i].out; } m.lonely = any && !in ? m.lonely + dt : 0.f; }
      { const float left = miniDef(m.k).secs - m.T; if (miniClock(m.k) && left < 5.f && std::floor(left) != std::floor(left + dt)) g.sfx(Sfx::Tick, m.at, 1.4f, 0.9f); }
      if (over(g)) { tally(g); to(MiniPh::Finish); }
      break;
    case MiniPh::Finish:
      if (m.k == MiniKind::Race) { for (int i = 0; i < MINI_RUNNERS; i++) m.r[i].done = true; raceStep(g, dt); }
      else if (const MiniExt* e = miniExt(m.k); e && e->run) e->run(g, dt);
      else for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) arenaMove(g, i, {}, dt);
      if (m.t > 1.4f) to(MiniPh::Result);
      break;
    case MiniPh::Result: {
      if (m.rng.chance(dt * 2.5f) && m.winner >= 0) g.fx(FxKind::Confetti, miniWorldAt(g, m.r[m.winner].p) + v3(0, 5, 0), 24, v3(0, 3, 0));
      bool go = m.t > 7.f; for (int i = 0; i < 2; i++) go |= m.t > 1.f && pressed(i);
      if (!go) break;
      if (m.party.on) { if (m.party.last()) partyCup(g); else partyNext(g); break; }
      m.ph = MiniPh::Off; m.t = 0; m.obj.clear(); m.due = GAP + m.rng.range(0.f, 35.f);
      g.sfx(Sfx::Whoosh, g.tr.pos, 0.9f, 1.f); g.pop("BACK TO WORK!", g.tr.pos + v3(0, 5.f, 0), YEL, 1.6f); if (m.gained) g.pop("+" + std::to_string(m.gained), g.tr.pos + v3(0, 3.6f, 0), MINT, 1.3f);
      break; }
    case MiniPh::Cup:                      // the app looks at again and leave
      if (m.rng.chance(dt * 2.f)) g.fx(m.rng.chance(0.4f) ? FxKind::Firework : FxKind::Confetti, m.at + v3(m.rng.range(-6.f, 6.f), 6.f, m.rng.range(0.f, 4.f)), 30, v3(0, 4, 0));
      if (m.t > 1.5f) for (int i = 0; i < 2; i++) { m.party.again |= pressed(i); m.party.leave |= g.pl[i].joined && g.pl[i].ctl == Ctl::Human && g.pl[i].in.b && !g.pl[i].prev.b; }
      break;
    default: break;
  }
}

// ---------------------------------------------------------------- helpers for the games in src/sim/minis
void miniGo(const MiniRunner& r, MiniIn& in, V3 to, float slack) { V3 d = to - r.p; d.y = 0; if (lenXZ(d) > slack) { d = normXZ(d); in.x = d.x; in.y = d.z; } }
void miniYelp(Game& g, int i, float pitch) { yelp(g, i, miniAt(g, i), pitch); }
bool miniKid(const Game& g, int i) { return i < 2 && g.pl[i].kid; }
void miniFall(Game& g, int i) { MiniRunner& r = g.mini.r[i]; if (r.fall > 0 || r.out) return; if (miniKnockout(g.mini.k)) { r.out = true; r.score = g.mini.T; } toss(g, i); }
void miniKnock(Game& g, int i, V3 v, const char* word) {
  MiniRunner& r = g.mini.r[i]; if (r.fall > 0 || r.out) return; const V3 at = miniAt(g, i);
  r.v = v; r.fall = 0.001f; r.score = g.mini.T; r.out = true;
  g.pop(word, at + v3(0, 2.4f, 0), ORA, 1.6f); g.sfx(Sfx::Bonk, at, 0.8f, 1.f); g.sfx(Sfx::SlideUp, at, 1.f, 0.8f); yelp(g, i, at, 1.6f); g.fx(FxKind::Star, at + v3(0, 1, 0), 10, v3(0, 3, 0)); g.doShake(0.25f);
}

}  // namespace cc
