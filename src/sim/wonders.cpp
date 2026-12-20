// Wonders: what happens around the players. See wonders.hpp. Everything here is show only: no player, item, truck or job is touched,
// nothing starts in the practice yard, the own Rng never borrows from Game::rng, and what depends on being looked at uses sim yaw.
#include "sim/game.hpp"
#include "sim/wonders.hpp"

namespace cc {

static const WonderDef kDefs[WN_COUNT] = {
  {"HOUSE EYES",   "LOOK AT A HOUSE. IT LOOKS BACK.",           7.f, 0},
  {"HOPPING HOUSES", "BOTH DIVE AT THE SAME TIME.",              2.4f, 0},
  {"SNEEZY TREE",  "WALK PAST A TREE.",                          4.6f, 0},
  {"TINY FOLK",    "STAND NEAR A LAMP POST.",                    13.f, 0},
  {"ZEBRA CROSSING", "WALK UP TO THE CROSSING.",                 18.f, 0},
  {"LAWN WHALE",   "WALK UP TO A FRONT LAWN.",                   8.f, 0},
  {"NEST BIRD",    "STAND VERY STILL.",                          14.f, 1},
  {"SHADOW PLAY",  "STAND STILL. WATCH YOUR SHADOW.",            6.f, 1},
  {"DUCKLINGS",    "KEEP WALKING. SOMEBODY FOLLOWS.",            40.f, 0},
  {"COOL SUN",     "STAND TOGETHER WITH YOUR BUDDY.",            8.f, 0},
};
const WonderDef& wonderDef(int id) { return kDefs[std::clamp(id, 0, WN_COUNT - 1)]; }

static bool human(const Player& p) { return p.joined && p.ctl == Ctl::Human; }
static bool onFoot(const Player& p) { return human(p) && p.seat == Seat::None && p.st == PState::Walk; }
float wonderHeadY(const Player& p) { return 1.62f * charDef(p.ch).height * (p.kid ? 0.82f : 1.f); }

static const Player* nearestFoot(const Game& g, V3 at, float* dist = nullptr) {
  const Player* best = nullptr; float bd = 1e9f;
  for (const Player& p : g.pl) if (human(p) && p.seat == Seat::None) { const float d = distXZ(p.pos, at); if (d < bd) { bd = d; best = &p; } }
  if (dist) *dist = bd; return best;
}
static bool lookingAt(const Player& p, V3 at) {
  const V3 d = at - p.pos; const float dd = lenXZ(d); if (dd < 0.1f) return false;
  return std::fabs(angDiff(p.visYaw, yawFromDir(d.x, d.z))) < 0.55f;
}

void wondersBuild(Game& g, uint32_t mask) {
  Wonders& W = g.won; const World& w = g.world; W.chosen = mask; W.w.clear();
  auto mk = [&](int id, int ref, V3 pos, float yaw) { WInst i; i.id = id; i.ref = ref; i.pos = pos; i.tgt = pos; i.yaw = yaw; i.cd = 12.f + W.rng.f() * 45.f; i.rnd = W.rng.f(); W.w.push_back(i); };
  auto has = [&](int id) { return (mask >> id) & 1u; };
  auto propsOf = [&](PropKind a, PropKind b) { std::vector<int> v; for (int k = 0; k < (int)w.props.size(); k++) if ((w.props[k].kind == a || w.props[k].kind == b) && !w.props[k].gone) v.push_back(k); return v; };
  auto some = [&](std::vector<int> v, int n, auto&& f) { for (int k = 0; k < n && !v.empty(); k++) { const int j = W.rng.i((int)v.size()); f(v[j]); v.erase(v.begin() + j); } };
  if (has(WN_EYES)) { std::vector<int> v; for (int k = 0; k < (int)w.lots.size(); k++) if (!w.lots[k].gone) v.push_back(k); some(v, 3, [&](int k) { mk(WN_EYES, k, w.lots[k].center, w.lots[k].yaw); }); }
  if (has(WN_TREE)) some(propsOf(PropKind::Tree, PropKind::Pine), 3, [&](int k) { mk(WN_TREE, k, w.props[k].pos, 0); });
  if (has(WN_LAMP)) some(propsOf(PropKind::Lamp, PropKind::Lamp), 2, [&](int k) { mk(WN_LAMP, k, w.props[k].pos, w.props[k].yaw); });
  const float len = std::max(60.f, w.route.length);
  if (has(WN_ZEBRA)) { const float s = len * W.rng.range(0.15f, 0.85f); mk(WN_ZEBRA, -1, w.route.posAt(s, 0), w.route.yawAt(s)); WInst& z = W.w.back(); z.pos.y = 0; z.tgt = z.pos; z.aux = W.rng.sign(); z.rnd = w.route.yawAt(s); z.aux2 = W.rng.sign(); }
  if (has(WN_WHALE) && !w.lots.empty()) {
    for (int tries = 0; tries < 12; tries++) {
      const int li = W.rng.i((int)w.lots.size()); const Lot& L = w.lots[li]; if (L.gone) continue;
      const V3 at = toWorld(V3{W.rng.range(-L.hw * 0.4f, L.hw * 0.4f), 0, L.hd + W.rng.range(3.6f, 4.6f)}, V3{L.center.x, 0, L.center.z}, L.yaw);
      bool ok = true; for (const Prop& q : w.props) if (!q.gone && distXZ(q.pos, at) < 3.4f) { ok = false; break; }
      if (ok) { mk(WN_WHALE, li, at, L.yaw + PI_F * 0.5f); break; }
    }
  }
  for (int id : {WN_HOP, WN_BIRD, WN_SHADOW, WN_DUCKS, WN_SUN}) if (has(id)) mk(id, -1, V3{}, 0);
  for (WInst& i : W.w) if (i.id == WN_DUCKS || i.id == WN_SUN) i.cd += 15.f;
}

void wondersInit(Game& g) {
  Wonders& W = g.won; W = Wonders{}; W.rng.reseed(g.cfg.seed * 7919u + (uint64_t)g.cfg.shift * 131u + 17u);
  if (g.cfg.practice) return;
  int ids[WN_COUNT]; for (int k = 0; k < WN_COUNT; k++) ids[k] = k;
  for (int k = WN_COUNT - 1; k > 0; k--) std::swap(ids[k], ids[W.rng.i(k + 1)]);
  const int n = 5 + W.rng.i(3); uint32_t mask = 0, groups = 0; int got = 0;
  for (int k = 0; k < WN_COUNT && got < n; k++) {
    const int id = ids[k]; const int gr = kDefs[id].group; if (gr && (groups >> gr & 1u)) continue;
    mask |= 1u << id; if (gr) groups |= 1u << gr; got++;
  }
  wondersBuild(g, mask);
}

float wonderHopY(const Game& g, int lot, float* squash) {
  const Wonders& W = g.won; if (squash) *squash = 0; if (lot < 0 || lot >= (int)g.world.lots.size() || g.world.lots[lot].gone) return 0.f;
  const WInst* h = W.find(WN_HOP); if (!h || h->t < 0) return 0.f;
  for (int k = 0; k < W.hopN; k++) if (W.hopLot[k] == lot) {
    const float u = h->t - W.hopDel[k]; float y = 0, sq = 0;
    if (u < 0) {} else if (u < 0.2f) sq = 0.09f * smooth(u / 0.2f);
    else if (u < 0.9f) { const float v = (u - 0.2f) / 0.7f; y = 1.5f * 4.f * v * (1.f - v); sq = u < 0.3f ? 0.09f * (1.f - (u - 0.2f) / 0.1f) : -0.05f * std::sin(v * PI_F); }
    else if (u < 1.2f) sq = 0.1f * std::sin((u - 0.9f) / 0.3f * PI_F);
    if (squash) *squash = sq; return y;
  }
  return 0.f;
}

// ---------------------------------------------------------------------------------------------------------------------------------
static void finish(Wonders& W, WInst& i) {
  i.t = -1.f; i.near = 0; i.cd = 40.f + W.rng.f() * 30.f; W.idCd[i.id] = 70.f + W.rng.f() * 50.f;
  if (i.id == WN_ZEBRA) { i.stage = 2; i.cd = 1e9f; return; }   // it has gone for good (side and heading stay for the picture)
  i.aux = 0; i.aux2 = -1.f; i.stage = 0;
}

void wondersUpdate(Game& g, float dt) {
  Wonders& W = g.won; if (g.cfg.practice || W.chosen == 0) return;
  const World& wd = g.world;
  W.clock += dt; W.gap = std::max(0.f, W.gap - dt); for (float& c : W.idCd) c = std::max(0.f, c - dt);
  const bool running = g.outcome == Outcome::Running && !g.tr.exploded;
  int nFoot = 0; for (const Player& p : g.pl) nFoot += onFoot(p);
  for (int k = 0; k < 2; k++) {
    const Player& p = g.pl[k]; const PadFrame& f = p.in;
    const bool quiet = onFoot(p) && p.pos.y < 0.15f && lenXZ(p.vel) < 0.35f && !f.a && !f.b && !f.z && !f.l && !f.r && !f.cu && !f.cd && !f.cl && !f.cr && std::fabs(f.sx) + std::fabs(f.sy) < 0.1f;
    W.still[k] = quiet ? W.still[k] + dt : 0.f;
    const bool dv = human(p) && p.st == PState::Dive; if (dv && !W.wasDive[k]) W.diveT[k] = W.clock; W.wasDive[k] = dv;
  }
  auto canStart = [&](const WInst& i) { return running && i.t < 0 && ((i.cd <= 0 && W.idCd[i.id] <= 0 && W.gap <= 0) || W.forceId == i.id); };
  auto begin = [&](WInst& i) { i.t = 0; i.aux = 0; i.aux2 = -1.f; i.stage = 0; W.gap = 9.f; W.started[i.id]++; W.forceId = (W.forceId == i.id) ? -1 : W.forceId; };
  const bool fc = false; (void)fc;
  for (WInst& i : W.w) {
    i.cd = std::max(0.f, i.cd - dt); const bool F = W.forceId == i.id; const float dur = kDefs[i.id].dur;
    if (i.t >= 0) i.t += dt;
    switch (i.id) {
      case WN_EYES: {
        const Lot& L = wd.lots[i.ref];
        if (L.gone) { if (i.t >= 0) finish(W, i); i.aux = 0; break; }
        if (i.t < 0) {
          bool looked = F; for (const Player& p : g.pl) if (human(p)) { const float d = distXZ(p.pos, L.center); if (d > 4.f && d < 22.f && lookingAt(p, L.center)) looked = true; }
          i.aux = looked ? i.aux + dt : std::max(0.f, i.aux - dt);
          if ((i.aux > 1.3f || F) && canStart(i)) { begin(i); i.aux = -1.f; g.sfx(Sfx::Pop, L.center + v3(0, L.hh * 0.7f, L.hd), 0.7f, 0.8f); }
        } else {
          float d; const Player* p = nearestFoot(g, L.center, &d); i.tgt = p ? p->pos + v3(0, 1.3f, 0) : L.center + fwdFromYaw(L.yaw) * 8.f;
          for (const Item& it : g.items) if (it.alive && it.st == IState::Fly && distXZ(it.pos, L.center) < 12.f) {
            i.tgt = it.pos; if (i.aux < 0) { i.aux = i.t; g.sfx(Sfx::Gulp, L.center + v3(0, L.hh * 0.6f, L.hd), 1.3f, 0.7f); } break;
          }
          i.near = approach(i.near, i.t < dur - 0.8f ? 1.f : 0.f, dt * 5.f);
          if (i.t >= dur) { g.sfx(Sfx::Squeak, L.center + v3(0, L.hh * 0.6f, L.hd), 0.55f, 0.3f); finish(W, i); }
        }
        break;
      }
      case WN_HOP: {
        if (i.t < 0) {
          if (!canStart(i) || nFoot < 2 || std::fabs(W.diveT[0] - W.diveT[1]) > 0.6f || W.clock - std::min(W.diveT[0], W.diveT[1]) > 0.7f) {
            if (!F) break;
          }
          const V3 mid = (g.pl[0].pos + g.pl[1].pos) * 0.5f; int idx[24]; float dd[24]; int n = 0;
          for (int k = 0; k < (int)wd.lots.size() && n < 24; k++) { const float d = distXZ(wd.lots[k].center, mid); if (!wd.lots[k].gone && d < 34.f) { idx[n] = k; dd[n++] = d; } }
          for (int a = 1; a < n; a++) for (int b = a; b > 0 && dd[b] < dd[b - 1]; b--) { std::swap(dd[b], dd[b - 1]); std::swap(idx[b], idx[b - 1]); }
          W.hopN = std::min(n, 5); if (W.hopN == 0) break;
          for (int k = 0; k < W.hopN; k++) { W.hopLot[k] = idx[k]; W.hopDel[k] = k * 0.13f; }
          W.diveT[0] = W.diveT[1] = -99.f; begin(i); i.aux = 0; break;
        }
        const float t0 = i.t - dt;
        for (int k = 0; k < W.hopN; k++) {
          const Lot& L = wd.lots[W.hopLot[k]]; if (L.gone) continue; const float a = t0 - W.hopDel[k], b = i.t - W.hopDel[k];
          if (a < 0.2f && b >= 0.2f) g.sfx(Sfx::Boing, L.center, 0.8f + 0.14f * k, 0.7f);
          if (a < 0.9f && b >= 0.9f) { g.sfx(Sfx::Drop, L.center, 0.6f, 0.8f); g.fx(FxKind::Dust, L.center + fwdFromYaw(L.yaw) * (L.hd + 0.5f), 8, v3(0, 2, 0)); }
        }
        if (i.t >= dur) finish(W, i);
        break;
      }
      case WN_TREE: {
        const Prop& P = wd.props[i.ref];
        if (P.gone) { if (i.t >= 0) finish(W, i); break; }
        float d; const Player* p = nearestFoot(g, P.pos, &d);
        if (i.t < 0) { if (p && d < 4.5f && (lenXZ(p->vel) > 0.6f || F) && canStart(i)) begin(i); else break; i.yaw = yawFromDir(p->pos.x - P.pos.x, p->pos.z - P.pos.z); g.sfx(Sfx::Whoosh, P.pos + v3(0, 2, 0), 0.6f, 0.3f); }
        const float t0 = i.t - dt, sc = P.scale; const V3 top = P.pos + v3(0, 3.6f * sc, 0);
        auto at = [&](float x) { return t0 < x && i.t >= x; };
        if (at(1.1f)) { g.sfx(Sfx::Sneeze, top, 0.9f, 0.9f); g.fx(FxKind::Leaf, top, 14, v3(0, 3, 0)); }
        if (at(2.6f)) g.sfx(Sfx::Slurp, top, 1.1f, 0.8f);
        if (at(3.8f)) g.sfx(Sfx::Squeak, top, 1.7f, 0.4f);
        if (i.t >= dur) finish(W, i);
        break;
      }
      case WN_LAMP: {
        const Prop& P = wd.props[i.ref];
        if (P.gone) { if (i.t >= 0) finish(W, i); i.aux = 0; break; }
        float d; const Player* p = nearestFoot(g, P.pos, &d);
        if (i.t < 0) {
          i.aux = (p && d < 3.6f && lenXZ(p->vel) < 1.f) || F ? i.aux + dt : std::max(0.f, i.aux - dt);
          if ((i.aux > 0.9f || F) && canStart(i)) {
            begin(i); const V3 dir = p ? p->pos - P.pos : v3(0, 0, 1); const float q = PI_F * 0.5f; i.yaw = std::round((yawFromDir(dir.x, dir.z) - P.yaw) / q) * q + P.yaw;
            g.sfx(Sfx::Tick, P.pos + v3(0, 4.2f, 0), 1.f, 0.4f);
          } else break;
        }
        const V3 bin = P.pos + fwdFromYaw(i.yaw) * 1.25f; i.tgt = bin; const float t0 = i.t - dt; auto at = [&](float x) { return t0 < x && i.t >= x; };
        if (at(0.9f)) g.sfx(Sfx::Squeak, P.pos + v3(0, 0.3f, 0), 2.3f, 0.4f);
        if (at(3.2f)) g.sfx(Sfx::Pop, bin, 1.7f, 0.45f);
        if (i.aux2 < 0 && i.t > 3.4f && i.t < 10.5f && p && distXZ(p->pos, bin) < 1.9f) {
          i.aux2 = i.t; g.sfx(Sfx::Ding, bin, 1.9f, 0.6f); g.sfx(Sfx::Cheer, bin, 2.2f, 0.3f); g.fx(FxKind::Heart, bin + v3(0, 1.0f, 0), 3, v3(0, 2, 0));
        }
        if (i.aux2 >= 0 ? i.t >= i.aux2 + 4.f : i.t >= dur) finish(W, i);
        break;
      }
      case WN_ZEBRA: {
        if (i.stage == 2) break;
        const V3 cross = fwdFromYaw(i.rnd + PI_F * 0.5f) * i.aux, along = fwdFromYaw(i.rnd) * i.aux2;
        if (i.t < 0) {
          float d; const Player* p = nearestFoot(g, i.pos, &d);
          if (p && (d < 5.5f || F) && canStart(i)) { begin(i); g.sfx(Sfx::HornMoo, i.pos, 1.7f, 0.5f); } else break;
        }
        const float t0 = i.t - dt; auto at = [&](float x) { return t0 < x && i.t >= x; };
        V3 pos = i.pos; float head = yawFromDir(cross.x, cross.z);
        if (i.t >= 2.8f) { const float u = smooth((i.t - 2.8f) / 3.f); pos = i.pos + cross * (9.5f * u); }
        if (i.t >= 5.8f) pos = i.pos + cross * 9.5f;
        if (i.t >= 11.f) { const float u = smooth(i.t - 11.f); head = lerpAngle(head, yawFromDir(along.x, along.z), u); const float run = i.t - 11.5f; if (run > 0) pos = pos + along * (4.2f * run * std::min(1.f, run * 0.8f)); }
        i.tgt = pos; i.yaw = head; i.stage = (i.t > 2.8f && i.t < 5.8f) || i.t > 11.5f ? 1 : 0;
        if (i.stage && std::fmod(i.t, 0.3f) < dt) g.sfx(Sfx::Tick, pos, 0.7f, 0.3f);
        if (at(7.2f) || at(8.3f)) g.sfx(Sfx::Chomp, pos, 1.6f, 0.3f);
        if (at(11.f)) g.sfx(Sfx::Boing, pos, 1.8f, 0.4f);
        if (i.t >= dur) finish(W, i);
        break;
      }
      case WN_WHALE: {
        const Lot& L = wd.lots[i.ref];
        if (L.gone) { if (i.t >= 0) finish(W, i); break; }
        if (i.t < 0) {
          float d; const Player* p = nearestFoot(g, i.pos, &d);
          if (p && (d < 6.5f || F) && canStart(i)) { begin(i); g.sfx(Sfx::Rumble, i.pos, 1.f, 0.7f); } else break;
        }
        const float t0 = i.t - dt; auto at = [&](float x) { return t0 < x && i.t >= x; }; const V3 top = i.pos + v3(0, 2.4f, 0);
        if (at(1.4f)) { g.sfx(Sfx::Splash, i.pos, 0.6f, 0.9f); g.fx(FxKind::Dust, i.pos + v3(0, 0.2f, 0), 14, v3(0, 3, 0)); }
        if (at(2.7f)) { g.fx(FxKind::Water, top, 12, v3(0, 9, 0), Color{150, 215, 255, 255}); g.fx(FxKind::Confetti, top + v3(0, 0.5f, 0), 40, v3(0, 8, 0)); g.sfx(Sfx::Whistle, top, 1.3f, 0.5f); g.sfx(Sfx::Cheer, top, 1.1f, 0.35f); }
        if (at(5.6f)) { g.sfx(Sfx::Splash, i.pos, 0.55f, 0.9f); g.fx(FxKind::Water, i.pos + v3(0, 0.5f, 0), 10, v3(0, 5, 0), Color{150, 215, 255, 255}); }
        if (at(7.0f)) g.fx(FxKind::Dust, i.pos + v3(0, 0.2f, 0), 8, v3(0, 2, 0));
        if (i.t >= dur) finish(W, i);
        break;
      }
      case WN_BIRD: {
        if (i.t < 0) {
          int w = -1; for (int k = 0; k < 2; k++) if (W.still[k] >= 8.f || (F && k == 0)) { w = k; break; }
          if (w >= 0 && canStart(i)) { begin(i); i.who = w; } else break;
        }
        const Player& p = g.pl[i.who]; i.tgt = p.pos + v3(0, wonderHeadY(p), 0); const float t0 = i.t - dt; auto at = [&](float x) { return t0 < x && i.t >= x; };
        if (i.aux2 < 0 && !F && ((W.still[i.who] <= 0.f && i.t > 0.3f) || !onFoot(p))) { i.aux2 = i.t; g.sfx(Sfx::Chitter, i.tgt, 1.5f, 0.5f); g.sfx(Sfx::Whoosh, i.tgt, 1.6f, 0.2f); }
        if (i.aux2 < 0) {
          if (at(1.5f)) g.sfx(Sfx::Pop, i.tgt, 1.8f, 0.3f);
          if (at(4.2f)) g.sfx(Sfx::Pop, i.tgt, 2.2f, 0.35f);
          if (at(8.2f)) { g.sfx(Sfx::Chitter, i.tgt, 1.9f, 0.6f); g.sfx(Sfx::Ding, i.tgt, 1.6f, 0.4f); g.fx(FxKind::Heart, i.tgt + v3(0, 0.5f, 0), 4, v3(0, 2, 0)); }
          if (at(11.5f)) { i.aux2 = i.t; g.sfx(Sfx::Whoosh, i.tgt, 1.6f, 0.3f); }
        }
        i.stage = i.t > 8.2f ? 3 : (i.t > 4.2f ? 2 : (i.t > 1.5f ? 1 : 0));
        if (i.aux2 >= 0 ? i.t >= i.aux2 + 1.3f : i.t >= dur) finish(W, i);
        break;
      }
      case WN_SHADOW: {
        if (i.t < 0) {
          int w = -1; for (int k = 0; k < 2; k++) if (W.still[k] >= 3.5f || (F && k == 0)) { w = k; break; }
          if (w >= 0 && canStart(i)) { begin(i); i.who = w; g.sfx(Sfx::Whoosh, g.pl[w].pos, 1.9f, 0.25f); } else break;
        }
        const Player& p = g.pl[i.who]; i.tgt = p.pos; const float t0 = i.t - dt; auto at = [&](float x) { return t0 < x && i.t >= x; };
        if (!F && W.still[i.who] <= 0.f && i.t > 0.9f && i.t < 4.4f) i.t = 4.4f;
        if (at(1.0f)) g.sfx(Sfx::Squeak, p.pos, 2.0f, 0.35f);
        for (float x : {2.6f, 3.0f, 3.4f, 3.8f}) if (at(x)) g.sfx(Sfx::Bongo, p.pos, 1.1f + x * 0.05f, 0.45f);
        if (at(5.2f)) g.sfx(Sfx::Pop, p.pos, 1.5f, 0.3f);
        if (i.t >= dur) finish(W, i);
        break;
      }
      case WN_DUCKS: {
        if (i.t < 0) {
          int w = -1; for (int k = 0; k < 2; k++) if (onFoot(g.pl[k]) && lenXZ(g.pl[k].vel) > 1.f) w = k;
          i.aux = w >= 0 || F ? i.aux + dt : 0.f;
          if ((i.aux > 2.f || F) && canStart(i)) {
            if (w < 0) w = 0; begin(i); i.who = w; const Player& p = g.pl[w]; V3 dir = lenXZ(p.vel) > 0.5f ? normXZ(p.vel) : fwdFromYaw(p.visYaw);
            const float a = (W.rng.chance(0.5f) ? 0.55f : -0.55f); dir = fwdFromYaw(yawFromDir(dir.x, dir.z) + a);
            for (int k = 0; k < 4; k++) { W.duck[k] = p.pos + dir * (13.f + k * 0.9f); W.duck[k].y = 0; W.duckYaw[k] = yawFromDir(-dir.x, -dir.z); W.duckKind[k] = (k + (int)(i.rnd * 4.f)) % 4; W.duckHop[k] = 0; W.duckSp[k] = 0; }
            for (int k = 0; k < WN_TRAIL; k++) W.trail[k] = p.pos; W.trailHead = 0; W.trailAcc = 0; i.stage = 0; i.aux = 0; i.aux2 = -1.f;
          } else break;
        }
        const Player& p = g.pl[i.who]; const bool foot = onFoot(p); const V3 hp = p.pos;
        if (i.stage == 0) {                                   // they waddle over to the player
          for (int k = 0; k < 4; k++) {
            const V3 goal = k == 0 ? hp : W.duck[k - 1]; V3 d = goal - W.duck[k]; const float len = lenXZ(d); const float keep = k == 0 ? 1.2f : 0.9f;
            float sp = len > keep ? (k == 0 ? 2.6f : 3.f) : 0.f; if (len > 0.01f) { d = d * (1.f / len); W.duck[k] = W.duck[k] + d * (sp * dt); W.duckYaw[k] = lerpAngle(W.duckYaw[k], yawFromDir(d.x, d.z), dampT(10, dt)); }
            W.duckSp[k] = sp; W.duckHop[k] = 0;
          }
          if (distXZ(W.duck[0], hp) < 2.4f) {
            i.stage = 1; i.aux = 0; for (int k = 0; k < 4; k++) g.sfx(Sfx::Squeak, W.duck[k], 2.1f + k * 0.15f, 0.5f);
            g.fx(FxKind::Heart, W.duck[0] + v3(0, 0.8f, 0), 4, v3(0, 2, 0)); g.sfx(Sfx::Ding, W.duck[0], 1.6f, 0.4f);
          } else if (i.t > 16.f) { i.stage = 2; i.aux2 = i.t; }
        } else if (i.stage == 1) {                            // they follow in a line, copying every hop
          i.aux += dt; W.trailAcc += dt;
          while (W.trailAcc >= 0.05f) { W.trailAcc -= 0.05f; if (foot) { W.trailHead = (W.trailHead + 1) % WN_TRAIL; V3 s = hp; s.y = hp.y + (p.st == PState::Dive ? 0.6f : 0.f); W.trail[W.trailHead] = s; } }
          for (int k = 0; k < 4; k++) {
            const int lag = 14 + k * 10; const V3 tg = W.trail[((W.trailHead - lag) % WN_TRAIL + WN_TRAIL) % WN_TRAIL]; const V3 old = W.duck[k];
            const float r = dampT(9, dt); W.duck[k].x += (tg.x - old.x) * r; W.duck[k].z += (tg.z - old.z) * r;
            const float mv = std::sqrt(sqr(W.duck[k].x - old.x) + sqr(W.duck[k].z - old.z)); W.duckSp[k] = dt > 0 ? mv / dt : 0.f;
            if (mv > 0.004f) W.duckYaw[k] = lerpAngle(W.duckYaw[k], yawFromDir(W.duck[k].x - old.x, W.duck[k].z - old.z), dampT(12, dt));
            W.duckHop[k] += (clampf(tg.y * 0.55f, 0.f, 1.1f) - W.duckHop[k]) * dampT(18, dt);
          }
          if (i.aux >= 24.f) { i.stage = 2; i.aux2 = i.t; g.sfx(Sfx::Squeak, W.duck[0], 2.4f, 0.4f); }
        } else {                                              // bye: they march off together
          const V3 away = normXZ(W.duck[0] - hp); const float yw = yawFromDir(away.x, away.z);
          for (int k = 0; k < 4; k++) { W.duck[k] = W.duck[k] + away * (3.4f * dt); W.duckYaw[k] = lerpAngle(W.duckYaw[k], yw, dampT(8, dt)); W.duckSp[k] = 3.4f; W.duckHop[k] += (0.f - W.duckHop[k]) * dampT(10, dt); }
          if (i.t >= i.aux2 + 5.5f) { g.fx(FxKind::Feather, W.duck[0] + v3(0, 0.5f, 0), 10, v3(0, 3, 0)); g.sfx(Sfx::Pop, W.duck[0], 1.8f, 0.4f); finish(W, i); }
        }
        break;
      }
      case WN_SUN: {
        if (i.t < 0) {
          bool together = nFoot == 2 && distXZ(g.pl[0].pos, g.pl[1].pos) < 5.5f && W.still[0] > 0.f && W.still[1] > 0.f;
          i.aux = together || (F) ? i.aux + dt : std::max(0.f, i.aux - dt);
          if ((i.aux > 2.2f || F) && canStart(i)) begin(i); else break;
        }
        const V3 mid = (g.pl[0].pos + g.pl[1].pos) * 0.5f; const float t0 = i.t - dt; auto at = [&](float x) { return t0 < x && i.t >= x; };
        if (at(0.2f)) g.sfx(Sfx::Whoosh, mid, 1.4f, 0.2f);
        if (at(1.2f)) g.sfx(Sfx::Ding, mid, 1.5f, 0.45f);
        if (at(3.2f)) { g.sfx(Sfx::Pop, mid, 2.0f, 0.4f); g.fx(FxKind::Heart, mid + v3(0, 2.4f, 0), 3, v3(0, 2, 0)); }
        if (i.t >= dur) finish(W, i);
        break;
      }
      default: break;
    }
  }
  W.forceId = -1;
}

bool wonderForce(Game& g, int id) {
  Wonders& W = g.won; if (g.cfg.practice || id < 0 || id >= WN_COUNT) return false;
  if (!((W.chosen >> id) & 1u)) wondersBuild(g, W.chosen | (1u << id));
  WInst* pick = nullptr; float bd = 1e9f; for (WInst& i : W.w) if (i.id == id) { const float d = distXZ(i.pos, g.pl[0].pos); if (!pick || d < bd) { pick = &i; bd = d; } }
  if (!pick) return false;
  for (WInst& i : W.w) if (i.id == id) { if (&i != pick) { std::swap(i, *pick); pick = &i; } break; }   // the first one of its kind is the one that starts
  Player& a = g.pl[0]; Player& b = g.pl[1]; const World& wd = g.world;
  auto stand = [&](V3 at, V3 face, float side) { const V3 d = normXZ(face - at); const float yw = yawFromDir(d.x, d.z);
    for (int k = 0; k < 2; k++) { Player& p = g.pl[k]; p.pos = at + v3(std::cos(yw), 0, -std::sin(yw)) * ((k ? -1.f : 1.f) * side); p.pos.y = 0; p.vel = v3(); p.st = PState::Walk; p.seat = Seat::None; p.held = -1; p.yaw = p.visYaw = yw; p.camYaw = yw; } };
  switch (id) {
    case WN_EYES: { const Lot& L = wd.lots[pick->ref]; stand(L.center + fwdFromYaw(L.yaw) * (L.hd + 13.f), L.center, 1.2f); break; }
    case WN_TREE: { const Prop& P = wd.props[pick->ref]; stand(P.pos + v3(0, 0, -3.6f), P.pos, 0.8f); break; }
    case WN_LAMP: { const Prop& P = wd.props[pick->ref]; stand(P.pos + v3(0, 0, -3.2f), P.pos, 0.8f); break; }
    case WN_ZEBRA: { const V3 al = fwdFromYaw(pick->rnd); stand(pick->pos - al * 5.f + fwdFromYaw(pick->rnd + PI_F * 0.5f) * -3.f, pick->pos, 1.2f); break; }
    case WN_WHALE: { const Lot& L = wd.lots[pick->ref]; stand(pick->pos + fwdFromYaw(L.yaw) * 6.f, pick->pos, 1.2f); break; }
    case WN_HOP: { for (int k = 0; k < (int)wd.lots.size(); k++) if (!wd.lots[k].gone) { const Lot& L = wd.lots[k]; stand(L.center + fwdFromYaw(L.yaw) * (L.hd + 12.f), L.center, 1.2f); break; } W.diveT[0] = W.diveT[1] = W.clock; break; }
    case WN_BIRD: case WN_SHADOW: W.still[0] = W.still[1] = 9.f; break;
    case WN_DUCKS: pick->aux = 3.f; a.vel = v3(0, 0, 2.f); break;
    case WN_SUN: stand(a.pos, a.pos + v3(0, 0, 5.f), 1.f); pick->aux = 3.f; break;
    default: break;
  }
  (void)b; pick->cd = 0; W.idCd[id] = 0; W.gap = 0; W.forceId = id; wondersUpdate(g, 1e-4f); W.forceId = -1;
  return pick->t >= 0;
}

}  // namespace cc
