// SPLASH DASH: a race down a giant waterslide in the sky. Everybody slides by themselves; steer, take the inside of the curves (it is
// shorter), sit in somebody's wake, and dive head first at whoever is in the way.
#include "sim/minis/mini_ext.hpp"

namespace cc {

static const Color YEL{255, 230, 60, 255}, MINT{140, 255, 160, 255}, SKY{130, 215, 255, 255}, ORA{255, 170, 60, 255};
static constexpr float STEER = 17.f, FLING = 0.42f, DIVE = 0.8f, DIVE_CD = 2.4f;

SlideFrame slideAt(const MiniSlideState& s, float z) {
  const float q = clampf(z, 0.f, SLIDE_N - 1.001f); const int i = (int)q; const float u = q - i; SlideFrame f;
  f.p = s.c[i] + (s.c[i + 1] - s.c[i]) * u; f.yaw = lerpf(s.yaw[i], s.yaw[i + 1], u); f.curv = lerpf(s.curv[i], s.curv[i + 1], u); f.grade = lerpf(s.grade[i], s.grade[i + 1], u);
  const float c = 1.f / std::sqrt(1.f + f.grade * f.grade), sn = f.grade * c, b = clampf(f.curv * 6.5f, -0.5f, 0.5f), cb = std::cos(b), sb = std::sin(b);
  const V3 h = fwdFromYaw(f.yaw), r0 = v3(-h.z, 0, h.x); f.f = h * c + v3(0, -sn, 0); const V3 n0 = h * sn + v3(0, c, 0);
  f.r = r0 * cb + n0 * sb; f.n = n0 * cb - r0 * sb;                          // the outside of a curve is higher
  if (z != q) f.p = f.p + f.f * (z - q); return f;
}

static V3 at(const Game& g, V3 p, float* yaw) {
  const SlideFrame f = slideAt(g.mini.slide, p.z); if (yaw) *yaw = f.yaw;
  const float dish = p.z < SLIDE_LEN ? slideDish(p.x) : 0.f; return f.p + f.r * p.x + f.n * (dish + p.y);
}

struct Seg { float len, deg, drop; };                                         // drop: how steep, 0 for the usual
static void build(MiniSlideState& s, Rng& R, V3 mid) {
  static const Seg track[3][12] = {
    {{28, 0, 0}, {34, 75, 0}, {32, -105, 0}, {20, 0, .36f}, {90, 360, .13f}, {16, 0, 0}, {34, -80, 0}, {34, 90, 0}, {20, 0, .36f}, {28, -60, 0}, {24, 0, 0}, {0, 0, 0}},
    {{28, 0, 0}, {36, -95, 0}, {18, 0, .36f}, {38, 115, 0}, {14, 0, 0}, {90, -360, .13f}, {18, 0, .36f}, {28, 70, 0}, {28, -75, 0}, {36, 60, 0}, {26, 0, 0}, {0, 0, 0}},
    {{26, 0, 0}, {18, 0, .36f}, {40, 125, 0}, {40, -125, 0}, {38, 110, 0}, {12, 0, 0}, {90, -360, .13f}, {18, 0, .36f}, {30, 70, 0}, {24, -50, 0}, {24, 0, 0}, {0, 0, 0}}};
  const Seg* t = track[R.i(3)]; const float side = R.sign(); float raw[SLIDE_N], gr[SLIDE_N]; float z = 0; s.lips = 0;
  for (int i = 0; i < SLIDE_N; i++) { raw[i] = 0; gr[i] = i < SLIDE_LEN - 8 ? 0.085f : 0.f; }
  for (int k = 0; t[k].len > 0; k++) {
    for (int i = (int)z; i < (int)(z + t[k].len) && i < SLIDE_N; i++) { raw[i] = side * t[k].deg * PI_F / 180.f / t[k].len; if (t[k].drop > 0) gr[i] = t[k].drop; }
    if (t[k].drop > 0.3f && s.lips < 4) s.lip[s.lips++] = z + 1.f;
    if (std::fabs(t[k].deg) > 300.f) { s.loop0 = z; s.loop1 = z + t[k].len; }
    z += t[k].len;
  }
  auto soft = [](const float* a, float* b, int w) { for (int i = 0; i < SLIDE_N; i++) { float v = 0; for (int j = -w; j <= w; j++) v += a[std::clamp(i + j, 0, SLIDE_N - 1)]; b[i] = v / (2 * w + 1); } };
  float tmp[SLIDE_N]; soft(raw, tmp, 4); soft(tmp, s.curv, 3); soft(gr, tmp, 3); soft(tmp, s.grade, 2);
  for (int i = SLIDE_LEN - 2; i < SLIDE_N; i++) s.grade[i] = s.curv[i] = 0;
  V3 p{}, lo{}, hi{}; float yaw = 0;
  for (int i = 0; i < SLIDE_N; i++) {
    s.c[i] = p; s.yaw[i] = yaw; lo = Vector3Min(lo, p); hi = Vector3Max(hi, p);
    const float k = i + 1 < SLIDE_N ? 0.5f * (s.curv[i] + s.curv[i + 1]) : 0.f, gd = i + 1 < SLIDE_N ? 0.5f * (s.grade[i] + s.grade[i + 1]) : 0.f, c = 1.f / std::sqrt(1.f + gd * gd);
    p = p + fwdFromYaw(yaw + k * 0.5f) * c + v3(0, -gd * c, 0); yaw += k;
  }
  const V3 off = v3(mid.x - (lo.x + hi.x) * 0.5f, mid.y + 2.f - s.c[SLIDE_LEN].y, mid.z - (lo.z + hi.z) * 0.5f); for (V3& q : s.c) q = q + off;     // it ends where the arenas float
}

static void start(Game& g) {
  MiniGame& m = g.mini; MiniSlideState& s = m.slide; Rng& R = m.rng; m.len = SLIDE_LEN; build(s, R, m.at);
  auto put = [&](SlideK k, float z, float x) { if (s.things < SLIDE_THINGS) { SlideThing& o = s.th[s.things++]; o.k = k; o.z = z; o.x = x; o.ph = R.f() * TAU_F; } };
  int n = R.i(2); float side = R.sign();
  for (float z = 32.f; z < SLIDE_LEN - 26.f; z += R.range(14.f, 18.f), n++) {
    side = -side; const float x = side * R.range(1.4f, 3.f);
    if (n % 5 == 0) put(SlideK::Boost, z, x);
    else if (n % 5 == 1) { put(SlideK::Duck, z, -x); put(SlideK::Boost, z + 2.f, x); }
    else if (n % 5 == 2) put(SlideK::Geyser, z, x * 0.6f);
    else if (n % 5 == 3) { put(SlideK::Duck, z, -2.7f); put(SlideK::Duck, z + 1.f, 0.f); put(SlideK::Duck, z, 2.7f); }     // a family: slip through, or dive
    else { put(SlideK::Boost, z, x); put(SlideK::Boost, z + 5.f, x); }
  }
  for (int i = 0; i < MINI_RUNNERS; i++) { MiniRunner& r = m.r[i]; r.p = r.pp = v3(-3.3f + 2.2f * ((i + 2) % 4), 0, 0); r.yaw = r.pyaw = 0; r.lane = r.p.x; }
}

static void whirl(Game& g, int i, float secs, const char* word, V3 w) {
  MiniRunner& r = g.mini.r[i]; if (r.inv > 0 || r.p.z >= SLIDE_LEN) return; if (miniKid(g, i)) secs *= 0.6f;
  r.spin = secs; r.inv = secs + 1.4f; r.boost = r.dashT = 0; r.v.z *= 0.5f;
  g.pop(word, w + v3(0, 2.4f, 0), YEL, 1.3f); g.fx(FxKind::Star, w + v3(0, 1.4f, 0), 8, v3(0, 2, 0)); g.fx(FxKind::Water, w, 18, v3(0, 4, 0)); g.sfx(Sfx::Sproing, w, 1.1f, 0.8f); g.sfx((Sfx)((int)Sfx::Voice1 + (i * 2) % 6), w, 1.5f, 0.7f);
}

static float duckX(const SlideThing& o, float T) { return clampf(o.x + std::sin(T * 0.9f + o.ph) * 0.9f, -3.6f, 3.6f); }

// after the end: through the air, into the pool, and then bob about
static void pool(Game& g, int i, float dt) {
  MiniGame& m = g.mini; MiniRunner& r = m.r[i]; float& wet = m.slide.wet[i]; const float home = SLIDE_LEN + SLIDE_POOL_Z + 1.5f - 2.4f * (i & 1);
  if (r.p.y > -SLIDE_POOL && wet <= 0) { r.v.y -= 15.f * dt; r.p = r.p + r.v * dt; r.yaw = lerpAngle(r.yaw, 0.f, dampT(4.f, dt)); }
  if (wet <= 0 && r.p.y <= -SLIDE_POOL) {
    wet = 0.001f; r.p.y = -SLIDE_POOL; r.v.y = -1.8f; r.v.z *= 0.45f; r.squash = 0.5f; const V3 w = miniWorldAt(g, r.p);
    g.pop("SPLASH!", w + v3(0, 2.6f, 0), SKY, 1.8f); g.sfx(Sfx::Splash, w, 0.8f, 1.f); g.fx(FxKind::Water, w, 60, v3(0, 9, 0)); g.fx(FxKind::Ring, w + v3(0, 0.2f, 0), 1); g.doShake(0.2f);
  }
  if (wet > 0) {
    wet += dt; const V3 to = v3(-4.2f + 2.8f * i, 0, home); r.v.x = lerpf(r.v.x, (to.x - r.p.x) * 0.9f, dampT(2.f, dt)); r.v.z = lerpf(r.v.z, (to.z - r.p.z) * 0.9f, dampT(2.f, dt));
    r.v.y = (r.v.y + (-SLIDE_POOL + 0.12f * std::sin(wet * 2.4f + i) - r.p.y) * 40.f * dt) * std::exp(-2.5f * dt); r.p = r.p + r.v * dt; r.yaw += dt * 0.5f * std::exp(-wet * 0.3f);
  }
  r.p.x = clampf(r.p.x, -8.5f, 8.5f); r.p.z = std::min(r.p.z, SLIDE_LEN + SLIDE_POOL_Z + 9.f); r.spin = r.dashT = r.boost = 0;
}

static void ride(Game& g, int i, float lead, float dt) {
  MiniGame& m = g.mini; MiniSlideState& s = m.slide; MiniRunner& r = m.r[i]; const bool play = m.ph == MiniPh::Play; const MiniIn in = play ? miniHands(g, i, dt) : MiniIn{};
  const SlideFrame f = slideAt(s, r.p.z); const V3 w = at(g, r.p, nullptr); const bool air = r.p.y > 0.05f;
  r.dashCd = std::max(0.f, r.dashCd - dt); r.dashT = std::max(0.f, r.dashT - dt); r.inv = std::max(0.f, r.inv - dt); r.hitT = std::max(0.f, r.hitT - dt); s.passT[i] = std::max(0.f, s.passT[i] - dt);
  if (in.hit && r.dashCd <= 0 && r.spin <= 0) { r.dashT = DIVE; r.dashCd = DIVE_CD; r.v.z += 4.f; r.squash = -0.4f; g.sfx(Sfx::Whoosh, w, 1.3f, 0.8f); g.fx(FxKind::Water, w, 12, v3(0, 3, 0)); }
  // the water does the pushing
  bool wake = false; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on) { const float dz = m.r[j].p.z - r.p.z; wake |= dz > 1.8f && dz < 9.f && std::fabs(m.r[j].p.x - r.p.x) < 1.2f; }
  s.draft[i] = approach(s.draft[i], wake ? 1.f : 0.f, dt * 2.f);
  float top = (14.6f + 20.f * (f.grade - 0.09f) + 1.7f * s.draft[i]) * (1.f + clampf((lead - r.p.z) * 0.0045f, 0.f, 0.17f));
  if (miniKid(g, i)) top *= 1.05f;
  if (i >= 2 && !(i == 2 && m.pad.on)) top *= 0.945f + 0.055f * r.skill;
  if (r.boost > 0) { r.boost -= dt; top += 7.f; } if (r.dashT > 0) top += 4.5f;
  if (r.spin > 0) { r.spin -= dt; top *= 0.5f; if (r.spin <= 0) r.yaw = 0; }
  r.v.z = approach(r.v.z, top, (r.v.z > top ? 9.f : r.boost > 0 ? 32.f : 10.f) * dt);
  r.steer = lerpf(r.steer, r.spin > 0 ? 0.f : in.x, dampT(10.f, dt));
  float ax = r.steer * STEER * (air ? 0.45f : 1.f); if (!air) ax += f.curv * r.v.z * r.v.z * FLING - 2.4f * r.p.x;     // flung outwards, and the dish brings you back
  r.v.x += ax * dt; r.v.x *= std::exp(-(air ? 0.6f : 2.3f) * dt);
  const float z0 = r.p.z; r.p.x += r.v.x * dt; r.p.z += r.v.z * dt / std::max(0.6f, 1.f + f.curv * r.p.x);                 // the inside of a curve is shorter
  r.v.y -= 15.f * dt; r.p.y += r.v.y * dt;
  if (r.p.y <= 0) { if (r.v.y < -4.f) { r.squash = 0.5f; g.fx(FxKind::Water, w, 22, v3(0, 5, 0)); g.sfx(Sfx::Splash, w, 1.3f, 0.6f); } r.p.y = 0; r.v.y = 0; }
  for (int k = 0; k < s.lips; k++) if (z0 < s.lip[k] && r.p.z >= s.lip[k] && r.v.y <= 0.5f) { r.v.y = 5.4f; r.p.y = std::max(r.p.y, 0.06f); g.sfx(Sfx::SlideUp, w, 1.1f + 0.1f * i, 0.5f); g.pop(m.rng.chance(0.5f) ? "WHEEEE!" : "WOOHOO!", w + v3(0, 2.6f, 0), SKY, 1.1f); }
  if (std::fabs(r.p.x) > SLIDE_HW) {
    const float hit = std::fabs(r.v.x); r.p.x = clampf(r.p.x, -SLIDE_HW, SLIDE_HW); r.v.x *= -0.3f; r.v.z -= 5.f * dt;
    if (hit > 3.f && r.hitT <= 0) { r.hitT = 0.4f; r.squash = 0.3f; g.fx(FxKind::Water, w, 14, v3(0, 4, 0)); g.sfx(Sfx::Splash, w, 1.6f, 0.4f); }
  }
  r.yaw = r.spin > 0 ? r.yaw + dt * 13.f : lerpAngle(r.yaw, clampf(r.steer * 0.25f + r.v.x * 0.06f, -0.6f, 0.6f), dampT(9.f, dt)); r.walk += r.v.z * dt;
  if (!air && m.rng.chance(dt * (r.boost > 0 || r.dashT > 0 ? 24.f : 7.f))) g.fx(FxKind::Water, w, 2, v3(0, 2, 0), Color{225, 245, 255, 255}, 0.7f);

  if (r.p.z >= m.len) {
    r.v.y = 4.5f; r.v.z = std::max(r.v.z, 13.f); r.p.y = std::max(r.p.y, 0.f); if (!play) return;
    r.done = true; r.doneT = m.T; int pl = 1; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && m.r[j].done && m.r[j].place > 0) pl++;
    r.place = pl; if (pl == 1) m.firstT = m.T; const V3 e = at(g, v3(r.p.x, 3.f, m.len), nullptr);
    g.pop(pl == 1 ? "FIRST!!" : pl == 2 ? "SECOND!" : pl == 3 ? "THIRD!" : "ALSO HERE!", e, pl == 1 ? YEL : SKY, pl == 1 ? 2.f : 1.3f);
    g.fx(FxKind::Confetti, e, pl == 1 ? 50 : 20, v3(0, 6, 0)); g.sfx(pl == 1 ? Sfx::Cheer : Sfx::Ding, e, 1.f, 0.9f); return;
  }
  for (int k = 0; k < s.things; k++) {
    SlideThing& o = s.th[k]; const bool duck = o.k == SlideK::Duck; const float ox = duck ? duckX(o, m.clock) : o.x;
    if (o.off > 0 || std::fabs(o.z - r.p.z) > 1.4f || std::fabs(ox - r.p.x) > (duck ? 1.35f : 1.6f)) continue;
    if (o.k == SlideK::Boost && r.p.y < 0.6f && r.boost < 0.6f) { r.boost = 1.0f; g.sfx(Sfx::Whoosh, w, 1.5f, 0.8f); g.pop("ZOOM!", w + v3(0, 2.4f, 0), YEL, 1.f); }
    else if (duck && r.p.y < 1.1f) {
      o.off = 1.6f; o.by = i; g.sfx(Sfx::HornGoose, w, 1.7f, 0.7f); g.fx(FxKind::Feather, w + v3(0, 1, 0), 6, v3(0, 3, 0)); g.pop("QUACK!", w + v3(0, 2.4f, 0), YEL, 1.1f);
      if (r.dashT <= 0 && r.inv <= 0) { r.v.z *= miniKid(g, i) ? 0.8f : 0.66f; r.squash = 0.4f; r.inv = 0.4f; }
    } else if (o.k == SlideK::Geyser && r.p.y < 0.3f && r.v.y <= 0.1f) { r.v.y = 8.6f; r.p.y = 0.3f; r.v.z += 2.5f; g.sfx(Sfx::SlideUp, w, 1.3f, 0.7f); g.sfx(Sfx::Splash, w, 1.1f, 0.6f); g.fx(FxKind::Water, w, 30, v3(0, 9, 0)); g.pop("BLUBB!", w + v3(0, 2.6f, 0), SKY, 1.2f); }
  }
}

static void bumps(Game& g) {
  MiniGame& m = g.mini;
  for (int i = 0; i < MINI_RUNNERS; i++) for (int j = i + 1; j < MINI_RUNNERS; j++) {
    MiniRunner &a = m.r[i], &b = m.r[j]; if (!a.on || !b.on || (a.p.z >= m.len) != (b.p.z >= m.len)) continue;
    const float dx = b.p.x - a.p.x, dz = b.p.z - a.p.z; if (std::fabs(dx) > 1.7f || std::fabs(dz) > 1.9f || std::fabs(a.p.y - b.p.y) > 1.3f) continue;
    const float s = dx < 0 ? -1.f : 1.f, push = (1.7f - std::fabs(dx)) * 0.25f; a.p.x = clampf(a.p.x - s * push, -8.5f, 8.5f); b.p.x = clampf(b.p.x + s * push, -8.5f, 8.5f); const V3 w = at(g, (a.p + b.p) * 0.5f, nullptr);
    if (a.p.z >= m.len) continue;
    a.p.x = clampf(a.p.x, -SLIDE_HW, SLIDE_HW); b.p.x = clampf(b.p.x, -SLIDE_HW, SLIDE_HW);
    if ((a.dashT > 0) != (b.dashT > 0)) { whirl(g, a.dashT > 0 ? j : i, 0.9f, "WIPEOUT!", w); (a.dashT > 0 ? a : b).inv = std::max((a.dashT > 0 ? a : b).inv, 0.8f); g.doShake(0.2f); continue; }
    MiniRunner &back = dz >= 0 ? a : b, &front = dz >= 0 ? b : a; if (std::fabs(dx) < 1.1f) { back.v.z -= 9.f * tune::SIM_DT; front.v.z += 5.f * tune::SIM_DT; }
    if (a.stun <= 0) { a.stun = 0.35f; a.v.x -= s * 3.4f; b.v.x += s * 3.4f; a.squash = b.squash = 0.35f; g.sfx(Sfx::Boing, w, 1.4f, 0.5f); g.fx(FxKind::Water, w, 8, v3(0, 3, 0)); }     // rubber on rubber
  }
}

// a wave from behind: it picks up the last one first, and carries whoever is far behind the longest
static void wave(Game& g, float lead, float dt) {
  MiniGame& m = g.mini; MiniSlideState& s = m.slide;
  if (s.wave < 0) { if (m.ph != MiniPh::Play || s.waves || lead < s.waveAt) return; float last = lead; for (const MiniRunner& r : m.r) if (r.on) last = std::min(last, r.p.z); s.waves++; s.wave = std::max(1.f, last - 32.f); for (bool& b : s.surf) b = false;
    for (int i = 0; i < 2; i++) if (m.r[i].on) g.pop("BIG WAVE!", at(g, v3(m.r[i].p.x, 3.4f, m.r[i].p.z + 5.f), nullptr), ORA, 2.f); g.sfx(Sfx::Wave, at(g, v3(0, 0, last), nullptr), 1.f, 1.f); g.sfx(Sfx::Rumble, at(g, v3(0, 0, last), nullptr), 1.1f, 0.7f); return; }
  s.wave += 26.f * dt; if (s.wave > SLIDE_LEN - 2.f || s.wave > lead + 45.f) { s.wave = -1; return; }
  for (int i = 0; i < MINI_RUNNERS; i++) if (MiniRunner& r = m.r[i]; r.on && !s.surf[i] && r.p.z < SLIDE_LEN && s.wave > r.p.z - 1.f) {
    s.surf[i] = true; r.spin = 0; r.inv = std::max(r.inv, 1.f); r.boost = std::max(r.boost, 0.8f + clampf((lead - r.p.z) * 0.035f, 0.f, 0.9f)); r.v.y = 5.2f; r.p.y = std::max(r.p.y, 0.1f); r.v.z += 3.f; r.squash = -0.4f;
    const V3 w = at(g, r.p, nullptr); g.pop("SURF'S UP!", w + v3(0, 2.6f, 0), SKY, 1.4f); g.sfx(Sfx::Splash, w, 0.9f, 1.f); g.fx(FxKind::Water, w, 34, v3(0, 7, 0));
  }
}

static void run(Game& g, float dt) {
  MiniGame& m = g.mini; MiniSlideState& s = m.slide; float lead = 0; for (const MiniRunner& r : m.r) if (r.on) lead = std::max(lead, std::min(r.p.z, m.len));
  for (int k = 0; k < s.things; k++) s.th[k].off = std::max(0.f, s.th[k].off - dt);
  for (int i = 0; i < MINI_RUNNERS; i++) if (MiniRunner& r = m.r[i]; r.on) { r.stun = std::max(0.f, r.stun - dt); if (r.p.z >= m.len) pool(g, i, dt); else ride(g, i, lead, dt); }
  bumps(g); wave(g, lead, dt);
  if (m.ph != MiniPh::Play) return;
  for (int i = 0; i < 2; i++) if (m.r[i].on && !m.r[i].done) for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && !m.r[j].done) {      // somebody of the crew gets past somebody
    const float d = m.r[i].p.z - m.r[j].p.z; bool& was = s.ahead[i][j];
    if (d < -1.f) was = false; else if (d > 1.f && !was) { was = true; if (m.T > 2.f && s.passT[i] <= 0) { s.passT[i] = 1.6f; const V3 w = at(g, m.r[i].p, nullptr); g.pop(std::string("BYE, ") + miniName(g, j) + "!", w + v3(0, 3.f, 0), MINT, 1.2f); g.sfx(Sfx::Ding, w, 1.3f, 0.6f); } }
  }
}

static MiniIn robot(Game& g, int i, float dt) {
  MiniGame& m = g.mini; MiniSlideState& s = m.slide; MiniRunner& r = m.r[i]; Rng& R = m.rng; MiniIn in; const float curv = slideAt(s, r.p.z + 4.f).curv;
  if (r.think <= 0) {
    r.think = 0.2f + (1.f - r.skill) * 0.5f; float best = -1e9f;
    for (float x : {-3.2f, -1.6f, 0.f, 1.6f, 3.2f}) {
      float w = -0.3f * std::fabs(x - r.p.x) - curv * x * 6.f + R.range(-1.f, 1.f) * (1.35f - r.skill);
      for (int k = 0; k < s.things; k++) { const SlideThing& o = s.th[k]; const float dz = o.z - r.p.z; if (o.off > 0 || dz < 1.f || dz > 20.f) continue; const float ox = o.k == SlideK::Duck ? duckX(o, m.clock + dz / 15.f) : o.x; if (std::fabs(ox - x) < 1.35f) w += o.k == SlideK::Boost ? 3.f : o.k == SlideK::Duck ? -3.f : 0.4f; }
      for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && m.r[j].p.z > r.p.z && m.r[j].p.z < r.p.z + 6.f && std::fabs(m.r[j].p.x - x) < 1.4f) w -= 0.8f;
      if (w > best) { best = w; r.lane = x; }
    }
  }
  r.think -= dt;
  in.x = clampf((r.lane - r.p.x) * 0.8f - r.v.x * 0.12f - (slideAt(s, r.p.z).curv * r.v.z * r.v.z * FLING - 2.4f * r.p.x) / STEER, -1.f, 1.f);
  if (r.dashCd <= 0 && r.spin <= 0) {
    bool go = false; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && m.r[j].inv <= 0) { const float dz = m.r[j].p.z - r.p.z; go |= dz > 1.f && dz < 5.f && std::fabs(m.r[j].p.x - r.p.x) < 1.1f; }
    for (int k = 0; k < s.things; k++) { const SlideThing& o = s.th[k]; const float dz = o.z - r.p.z; go |= o.k == SlideK::Duck && o.off <= 0 && dz > 2.f && dz < 7.f && std::fabs(duckX(o, m.clock) - r.p.x) < 1.2f; }
    if (R.chance(dt * (go ? 2.6f : 0.12f) * r.skill)) in.hit = true;
  }
  return in;
}

const MiniExt miniSlide = {.id = "slide", .def = {"SPLASH DASH", "First one in the pool wins!", "The inside of a curve is shorter. Ride the big wave!", "TORPEDO", 60.f}, .a = MiniBtn::Own,
                           .points = false, .clock = false, .bump = false, .start = start, .robot = robot, .track = true, .run = run, .at = at};

}  // namespace cc
