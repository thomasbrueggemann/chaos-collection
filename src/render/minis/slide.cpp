// SPLASH DASH: a waterslide high above the town, held up by balloons, with a pool on a cloud at its end.
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK = C(20, 15, 40), WATER = C(70, 190, 245), LIGHT = C(120, 215, 250), FOAM = C(235, 250, 255), DUCK = C(255, 220, 50);
static const Color BAND[5] = {{255, 120, 160, 255}, {255, 205, 70, 255}, {150, 225, 120, 255}, {185, 145, 245, 255}, {255, 160, 90, 255}};
static constexpr float EDGE = 5.3f;

static V3 on(const SlideFrame& f, float x, float y = 0) { return f.p + f.r * x + f.n * (slideDish(x) + y); }
// a frame that sits on the slide at x: model x is left, y away from the slide, z down it
static Xf seat(const SlideFrame& f, float x, float y) {
  const float a = std::atan(0.14f * x); Xf q; q.x = f.r * -1.f; q.y = f.n; q.z = f.f; q.t = on(f, x, y); return q * Xf::RZ(-a);
}
static float dist3(V3 a, V3 b) { return Vector3Distance(a, b); }

// one flat piece between four corners
static void plank(Gfx& G, V3 a0, V3 a1, V3 b0, V3 b1, float thick, Color c) {
  Xf f; f.x = (a0 - a1 + b0 - b1) * 0.5f; f.z = (b0 + b1 - a0 - a1) * 0.5f; const V3 n = Vector3Normalize(Vector3CrossProduct(f.z, f.x)); f.y = n * thick; f.t = (a0 + a1 + b0 + b1) * 0.25f - n * (thick * 0.5f); f.x = f.x * 1.03f; f.z = f.z * 1.03f; G.add(P_BOX, f, c, Mode::Toon);
}

static void hoop(Gfx& G, const SlideFrame& f, float size, Color c, int prim = P_HOOP) {
  Xf q; q.x = f.r * -size; q.y = f.f * size; q.z = f.n * -size; q.t = f.p + f.n * 0.9f; G.add(prim, q, c, Mode::Toon);
}

static void duck(M m, float k, bool hat) {      // faces +z
  m.sph(0, 0.42f * k, 0, 1.15f * k, 0.85f * k, 1.4f * k, DUCK); m.sph(0, 0.72f * k, -0.62f * k, 0.5f * k, 0.45f * k, 0.5f * k, C(255, 235, 110)); m.sph(0, 1.05f * k, 0.38f * k, 0.8f * k, DUCK);
  m.rbox(0, 0.98f * k, 0.86f * k, 0.42f * k, 0.12f * k, 0.36f * k, 0.05f * k, C(255, 130, 40)); m.eyes(0, 1.18f * k, 0.68f * k, 0.12f * k, 0.2f * k, 0, 0);
  for (int e = -1; e <= 1; e += 2) m.sph(e * 0.56f * k, 0.5f * k, -0.05f * k, 0.22f * k, 0.45f * k, 0.8f * k, C(255, 205, 40));
  if (hat) { m.cyl(0, 1.45f * k, 0.36f * k, 0.8f * k, 0.06f * k, 0.8f * k, C(255, 255, 255)); m.cyl(0, 1.6f * k, 0.36f * k, 0.5f * k, 0.3f * k, 0.5f * k, C(240, 80, 100)); }
}

static void world(DrawCtx& c, const Game& g, float t) {
  const MiniGame& mg = g.mini; const MiniSlideState& s = mg.slide; Gfx& G = c.g; const float now = mg.clock;
  // the channel: planks of plastic, blue where the water runs; far away fewer and longer ones do
  static const float X[8] = {-EDGE, -4.1f, -2.6f, -0.95f, 0.95f, 2.6f, 4.1f, EDGE}, Y[4] = {-EDGE, -2.9f, 2.9f, EDGE};
  for (int z = -8; z < SLIDE_LEN;) {
    const SlideFrame a = slideAt(s, (float)z); const float d = dist3(a.p, c.cam); const bool far = d > 60.f && (z & 3) == 0; const int step = far ? 4 : 2, n = far ? 3 : 7; const float* x = far ? Y : X; const SlideFrame b = slideAt(s, (float)std::min(z + step, SLIDE_LEN));
    const Color side = BAND[(z + 8) / 24 % 5], alt = mulc(side, (z + 8) / 4 % 2 ? 0.9f : 1.f); const int row = (z + 8) / 2;
    for (int i = 0; i < n; i++) { const bool wet = i > 0 && i < n - 1; const Color col = !wet ? alt : far ? WATER : (i + row / 2) & 1 ? WATER : mixcol(WATER, LIGHT, 0.45f); plank(G, on(a, x[i]), on(a, x[i + 1]), on(b, x[i]), on(b, x[i + 1]), 0.25f, col); }
    for (int e = -1; e <= 1; e += 2) { const V3 p = on(a, e * EDGE, 0.1f), q = on(b, e * EDGE, 0.1f); G.add(far ? P_BOX : P_CYL, between(p, q + (q - p) * 0.04f, 0.62f), (z + 8) / 4 % 2 ? C(255, 255, 255) : side, Mode::Toon); }
    z += step;
  }
  const float camZ = [&] { float best = 1e9f, at = 0; for (int i = 0; i < MINI_RUNNERS; i++) if (mg.r[i].on) { const float d = dist3(miniWorld(g, mg.r[i], mg.alpha), c.cam); if (d < best) { best = d; at = mg.r[i].p.z; } } return at; }();
  // running water: streaks that overtake everybody
  for (int k = (int)std::floor((camZ - 14.f) / 3.f); k < (int)((camZ + 66.f) / 3.f); k++) {
    const float z = k * 3.f + std::fmod(now * 21.f, 3.f); const int id = k - (int)std::floor(now * 21.f / 3.f); const float x = std::sin(id * 12.9898f) * 3.1f, l = 1.3f + 0.7f * std::sin(id * 4.1f); if (z < 0.f || z + l > SLIDE_LEN) continue;
    G.add(P_BOX, seat(slideAt(s, z + l * 0.5f), x, 0.05f) * Xf::S(0.13f, 0.03f, l), FOAM, Mode::Toon, exOf(0, MAT_EMIT));
  }
  // hoops to dive through, a rainbow tunnel in the corkscrew
  for (int i = 0; i < 8; i++) { const float z = 14.f + i * 46.f; if (z < SLIDE_LEN - 12.f && (z < s.loop0 || z > s.loop0 + 34.f)) hoop(G, slideAt(s, z), 13.f, BAND[(i + 2) % 5]); }
  for (int i = 0; i < 12; i++) { const float z = s.loop0 + 6.f + i * 2.4f; static const Color rb[6] = {C(240, 80, 90), C(255, 160, 60), C(255, 220, 70), C(110, 210, 110), C(80, 170, 250), C(180, 120, 240)}; hoop(G, slideAt(s, z), 13.f + 0.3f * std::sin(t * 6.f + i * 0.8f), rb[(i + (int)(t * 5.f)) % 6]); }
  // big balloons hold it all up
  for (int i = 0; i < 9; i++) {
    const float z = 6.f + i * 43.f; if (z > SLIDE_LEN) continue; const SlideFrame f = slideAt(s, z); const int e = i & 1 ? 1 : -1; const V3 b = f.p + f.r * (e * 10.5f) + v3(0, 5.5f + 0.4f * std::sin(t * 0.9f + i), 0), q = on(f, e * EDGE); bool free = true;
    for (int j = 0; j < SLIDE_N; j += 4) free &= std::fabs(j - z) < 12.f || dist3(s.c[j], b) > 10.f; if (!free) continue;
    M m{G, Xf::T(b), 0, Mode::Toon}; m.sph(0, 0, 0, 4.2f, 4.9f, 4.2f, BAND[(i * 2) % 5]); m.sph(-0.9f, 1.2f, -1.2f, 0.9f, 1.1f, 0.9f, mixcol(BAND[(i * 2) % 5], WHITE, 0.55f)); m.cone(0, -2.6f, 0, 0.6f, 0.6f, 0.6f, BAND[(i * 2) % 5]); G.add(P_CYL, between(b + v3(0, -2.8f, 0), q, 0.08f), C(250, 250, 250), Mode::Toon);
  }
  // clouds round about, never in the way
  for (int i = 0; i < 26; i++) {
    const float z = i * 14.5f, a = i * 2.39996f; const V3 p = slideAt(s, z).p + v3(std::sin(a) * (17.f + i % 5 * 4.f), -7.f - i % 4 * 2.5f, std::cos(a) * (17.f + i % 5 * 4.f)); bool free = true; for (int j = 0; j < SLIDE_N; j += 5) free &= distXZ(s.c[j], p) > 13.f || s.c[j].y > p.y + 6.f || s.c[j].y < p.y - 14.f; if (!free) continue;
    M m{G, Xf::T(p), 0, Mode::Toon, MAT_EMIT}; const float k = 1.f + 0.35f * (i % 3); m.sph(0, 0, 0, 7.f * k, 3.2f * k, 5.5f * k, C(226, 238, 252)); m.sph(3.f * k, -0.4f, 0.5f, 5.f * k, 2.3f * k, 4.2f * k, C(212, 228, 248)); m.sph(-3.1f * k, -0.5f, -0.3f, 4.6f * k, 2.2f * k, 4.f * k, C(218, 232, 250));
  }
  if (s.wave > 0 && mg.playing()) {      // the big wave: it curls over, white on top
    const SlideFrame f = slideAt(s, s.wave); for (int i = -4; i <= 4; i++) { const float x = i * 1.12f, h = 2.3f - 0.05f * x * x + 0.25f * std::sin(t * 9.f + i); M m{G, seat(f, x, 0.f), 0, Mode::Toon}; m.sph(0, h * 0.32f, -0.9f, 1.75f, h * 1.1f, 3.2f, WATER); m.sph(0, h * 0.62f, -0.1f, 1.6f, h * 0.75f, 1.5f, LIGHT); m.sph(0, h * 0.95f + 0.1f * std::sin(t * 17.f + i * 2.f), 0.5f, 1.35f, 0.75f, 1.0f, FOAM); m.sph(0.3f, 0.25f, 1.1f, 1.1f, 0.6f, 0.9f, FOAM); }
  }
  // what floats about on it
  for (int k = 0; k < s.things; k++) {
    const SlideThing& o = s.th[k]; const SlideFrame f = slideAt(s, o.z); if (dist3(f.p, c.cam) > 85.f) continue;
    if (o.k == SlideK::Boost) {
      M m{G, seat(f, o.x, 0.05f), 0, Mode::Toon}; m.rbox(0, 0.02f, 0, 2.7f, 0.1f, 3.f, 0.05f, C(255, 130, 40)); m.m_(MAT_EMIT); for (int i = 0; i < 3; i++) { const float q = std::fmod(t * 3.2f + i * 0.9f, 2.7f) - 1.25f; for (int e = -1; e <= 1; e += 2) m.box(e * 0.48f, 0.1f, q, 1.2f, 0.04f, 0.3f, C(255, 236, 90), e * 0.7f); }
    } else if (o.k == SlideK::Geyser) {
      M m{G, seat(f, o.x, 0.04f), 0, Mode::Toon}; const float b = 0.5f + 0.5f * std::sin(t * 7.f + o.ph); m.cyl(0, 0.03f, 0, 2.9f, 0.08f, 2.9f, C(40, 120, 215)); m.tor(0, 0.06f, 0, 3.1f, 1.6f, 3.1f, C(255, 255, 255)); m.cone(0, 0.7f + 0.3f * b, 0, 0.9f, 1.4f + 0.7f * b, 0.9f, LIGHT); for (int i = 0; i < 6; i++) { const float u = std::fmod(t * 1.5f + i / 6.f, 1.f), a = i * 2.4f; m.sph(std::sin(a) * u * 1.1f, 1.1f + 6.f * u * (1.f - u) * 0.9f, std::cos(a) * u * 1.1f, 0.42f * (1.2f - u), FOAM); }
    } else {
      const float x = clampf(o.x + std::sin(now * 0.9f + o.ph) * 0.9f, -3.6f, 3.6f), u = o.off > 0 ? 1.f - o.off / 1.6f : 0.f; Xf q = seat(f, x, 0.f);
      if (o.off > 0) { q.t = q.t + v3(0, 14.f * u * (1.f - u) + 1.f * u, 0) + f.r * ((o.x < 0 ? -1.f : 1.f) * u * 5.f * (1.f - u)); q = q * Xf::RX(u * 12.f) * Xf::RZ(u * 7.f); } else q = q * Xf::T(0, 0.08f * std::sin(t * 4.f + o.ph), 0) * Xf::RY(PI_F + 0.4f * std::cos(now * 0.9f + o.ph)) * Xf::RZ(0.12f * std::sin(t * 3.f + o.ph));
      duck(M{G, q, 0, Mode::Toon}, 1.05f, k % 3 == 0);
    }
  }
  // start gate and finish gate
  for (int e = 0; e < 2; e++) {
    const SlideFrame f = slideAt(s, e ? SLIDE_LEN - 0.6f : 2.2f); Xf q; q.x = f.r * -1.f; q.y = v3(0, 1, 0); q.z = fwdFromYaw(f.yaw); q.t = f.p; M m{G, q, 0, Mode::Toon};
    for (int i = -4; i < 4; i++) for (int j = 0; j < 2; j++) { const SlideFrame a = slideAt(s, (e ? SLIDE_LEN - 2.4f : 1.6f) + j * 0.9f), b = slideAt(s, (e ? SLIDE_LEN - 2.4f : 1.6f) + (j + 1) * 0.9f); plank(G, on(a, i * 1.02f, 0.05f), on(a, (i + 1) * 1.02f, 0.05f), on(b, i * 1.02f, 0.05f), on(b, (i + 1) * 1.02f, 0.05f), 0.06f, (i + j) & 1 ? INK : C(250, 250, 250)); }
    if (!e) continue;
    for (int h = -1; h <= 1; h += 2) { m.cyl(h * 6.f, 3.f, 0, 1.0f, 7.f, 1.0f, C(255, 120, 160)); m.sph(h * 6.f, 6.9f, 0, 1.6f, C(255, 214, 70)); }
    m.rbox(0, 5.9f, 0, 11.6f, 1.5f, 0.4f, 0.15f, C(255, 250, 235)); for (int i = 0; i < 14; i++) for (int j = 0; j < 2; j++) if ((i + j) & 1) m.box(-5.2f + i * 0.8f, 5.55f + j * 0.7f, -0.22f, 0.8f, 0.7f, 0.04f, INK);
  }
  // the pool: a paddling pool as big as a garden, on a cloud
  const SlideFrame e = slideAt(s, SLIDE_LEN + SLIDE_POOL_Z); const float R = SLIDE_POOL_R; Xf base = Xf::T(e.p.x, e.p.y - SLIDE_POOL, e.p.z) * Xf::RY(e.yaw); M m{G, base, 0, Mode::Toon};
  if (dist3(e.p, c.cam) < 200.f) {
    m.cyl(0, -0.55f, 0, R * 2.f, 1.f, R * 2.f, WATER); for (int i = 0; i < 3; i++) { const float u = std::fmod(t * 0.35f + i / 3.f, 1.f); G.add(P_HOOP, base * Xf::T(0, 0.f, 0) * Xf::S(R * 1.9f * u, 0.4f, R * 1.9f * u), FOAM, Mode::Alpha, 0.55f * (1.f - u)); }
    for (int i = 0; i < 40; i++) { const float a = i * TAU_F / 40.f; if (std::cos(a) < -0.93f) continue; G.add(G.rbox(0.45f, 0.2f, 0.45f), base * Xf::T(std::sin(a) * R, 0.35f, std::cos(a) * R) * Xf::RY(a) * Xf::RZ(PI_F * 0.5f) * Xf::S(1.5f, TAU_F * R / 40.f * 0.98f, 1.5f), i & 1 ? C(255, 255, 255) : BAND[(i / 2) % 5], Mode::Toon); }
    for (int i = 0; i < 12; i++) { const float a = i * TAU_F / 12.f + 0.2f; m.sph(std::sin(a) * R * 0.9f, -2.9f, std::cos(a) * R * 0.9f, R * 0.62f, R * 0.36f, R * 0.62f, C(255, 255, 255)); } m.sph(0, -5.6f, 0, R * 2.f, R * 0.6f, R * 2.f, C(244, 248, 255));
    if (const V3 d = base.apply(V3{0, 2.f, 9.2f}); dist3(d, c.cam) > 9.f) duck(M{G, base * Xf::T(0, -0.2f + 0.15f * std::sin(t * 1.3f), 9.2f) * Xf::RY(PI_F + 0.25f * std::sin(t * 0.6f)) * Xf::RZ(0.05f * std::sin(t * 1.7f)), 0, Mode::Toon}, 3.4f, true);      // the lifeguard
    for (int h = -1; h <= 1; h += 2) { M u{G, base * Xf::T(h * 9.6f, 0.f, 6.6f) * Xf::RZ(h * -0.14f), 0, Mode::Toon}; u.cyl(0, 2.4f, 0, 0.18f, 5.f, 0.18f, C(250, 250, 250)); u.cone(0, 5.1f, 0, 5.f, 1.5f, 5.f, h < 0 ? C(240, 84, 100) : C(90, 180, 250)); u.sph(0, 5.95f, 0, 0.4f, C(255, 214, 70)); }
  }
}

static Xf ringSeat(const Game& g, const MiniRunner& r) {
  const float a = g.mini.alpha, x = lerpf(r.pp.x, r.p.x, a), y = lerpf(r.pp.y, r.p.y, a), z = lerpf(r.pp.z, r.p.z, a); const SlideFrame f = slideAt(g.mini.slide, z); const float yaw = lerpAngle(r.pyaw, r.yaw, a);
  if (z >= SLIDE_LEN) return Xf::T(miniWorldAt(g, v3(x, y, z))) * Xf::RY(f.yaw - yaw) * Xf::RX(clampf(-r.v.y * 0.04f, -0.4f, 0.4f));
  return seat(f, x, y) * Xf::RY(-yaw) * Xf::RX(clampf(-r.v.y * 0.05f, -0.4f, 0.4f)) * Xf::RZ(r.steer * 0.12f);
}

static void pose(const Game& g, int i, Pose& P, Xf& root, float t) {
  const MiniRunner& r = g.mini.r[i]; const bool gary = i == 2 && !g.mini.pad.on, wet = g.mini.slide.wet[i] > 0; const float sq = clampf(r.squash, -0.5f, 0.5f), sy = 1.f - sq * 0.4f, sx = 1.f + sq * 0.25f; root = ringSeat(g, r);
  const float dive = r.dashT > 0 ? smooth(std::min((0.8f - r.dashT) * 7.f, r.dashT * 6.f)) : 0.f; P.legAmp = 0; P.lean = 0; P.sit = 1.f - dive; P.dizzy = r.spin > 0 ? 1.f : 0.f; P.roll = -r.steer * 0.25f;
  if (gary) root = root * Xf::T(0, 0.12f, 0) * Xf::RX(0.22f * dive) * Xf::S(sx, sy, sx); else root = root * Xf::T(0, 0.18f + 0.3f * dive, -0.95f * dive) * Xf::RX(1.35f * dive) * Xf::S(1.12f * sx, 1.12f * sy, 1.12f * sx);
  const bool wild = r.p.y > 0.3f || r.boost > 0 || dive > 0.1f || (g.mini.ph == MiniPh::Play && slideAt(g.mini.slide, r.p.z).grade > 0.2f); P.arms = r.spin > 0 ? Arms::Flail : wild || wet ? Arms::Up : Arms::Spread; P.armPh = t * 3.f; P.mouth = r.spin > 0 ? 0.9f : wild ? 0.85f : 0.3f; P.smile = 1.f;
}

static void extra(DrawCtx& c, const Game& g, int i, M m, float t, Color col) {
  const MiniRunner& r = g.mini.r[i]; const bool gary = i == 2 && !g.mini.pad.on; const float k = gary ? 2.75f : 2.05f, y = gary ? 0.32f : r.dashT > 0 ? 0.75f : 0.3f; const bool ready = r.dashCd <= 0 && g.mini.ph == MiniPh::Play && !r.done;
  m.tor(0, y, 0, k, 2.9f, k, col); for (int q = 0; q < 8; q++) { const float a = q * TAU_F / 8.f + 0.2f; m.m_(ready ? MAT_EMIT : MAT_NONE); m.sph(std::sin(a) * k * 0.43f, y + 0.17f, std::cos(a) * k * 0.43f, 0.3f, 0.12f, 0.3f, ready && std::fmod(t * 3.f, 1.f) < 0.5f ? C(255, 240, 120) : WHITE); } m.m_(MAT_NONE);
  if (i == 3) duck(M{m.g, m.base * Xf::T(0, y - 0.05f, k * 0.42f), 0, Mode::Toon}, 0.42f, false);      // Granny's has a duck in front
  if (g.mini.ph != MiniPh::Play || r.p.z >= SLIDE_LEN) return;
  const SlideFrame f = slideAt(g.mini.slide, r.p.z); const Xf q = seat(f, r.p.x, 0.f); (void)c;
  if (r.p.y < 0.2f) for (int e = -1; e <= 1; e += 2) m.g.add(P_CONE, q * Xf::T(e * (0.95f + 0.1f * std::sin(t * 30.f + e)), 0.25f, -0.9f) * Xf::RX(-1.9f) * Xf::RZ(e * 0.35f) * Xf::S(0.5f, 1.3f + 0.5f * sat(r.boost + r.dashT), 0.3f), FOAM, Mode::Toon);      // bow wave
  if (r.boost > 0 || r.dashT > 0 || g.mini.slide.draft[i] > 0.6f) for (int s = 0; s < 5; s++) { const float a = s * 1.3f - 2.6f, u = std::fmod(t * 4.f + s * 0.37f, 1.f); m.g.add(P_BOX, q * Xf::T(std::sin(a) * 1.7f, 0.5f + std::fabs(std::cos(a)) * 1.7f, 1.4f - u * 4.5f) * Xf::S(0.06f, 0.06f, 1.4f), WHITE, Mode::Alpha, 0.55f * (1.f - u)); }
}

static bool camera(const Game& g, int vp, float aspect, V3& pos, V3& tgt, float& fov) {
  const MiniGame& m = g.mini; const MiniSlideState& s = m.slide; const MiniRunner& r = m.r[vp]; const float z = lerpf(r.pp.z, r.p.z, m.alpha), x = lerpf(r.pp.x, r.p.x, m.alpha), y = lerpf(r.pp.y, r.p.y, m.alpha); const V3 p = miniWorldAt(g, v3(x, y, z)), up = v3(0, 1, 0);
  const SlideFrame b = slideAt(s, std::min(z, (float)SLIDE_LEN) - 7.4f), a = slideAt(s, std::min(z + 6.5f, SLIDE_LEN + 6.f)); const float fast = sat(std::max(r.boost, r.dashT * 1.4f));
  pos = b.p + b.r * (x * 0.75f) + b.n * 1.4f + up * (2.7f + std::max(0.f, y) * 0.35f); tgt = a.p + a.r * (x * 0.55f) + up * (0.9f + y * 0.45f); fov = 62.f + 10.f * fast + (aspect < 1.2f ? 6.f : 0.f);
  const SlideFrame h = slideAt(s, z);
  if (m.ph == MiniPh::Intro) { const float u = smooth(m.t / 2.8f), q = h.yaw + PI_F + (1.f - u) * 2.5f; const V3 p1 = p + fwdFromYaw(q) * lerpf(15.f, 7.4f, u) + up * lerpf(6.5f, 4.2f, u); pos = Vector3Lerp(p1, pos, u * u); tgt = Vector3Lerp(p + up, tgt, u); }
  if (z >= SLIDE_LEN) {      // round to the front, with the slide behind
    const float w = s.wet[vp] + (m.ph == MiniPh::Result ? m.t : 0.f), u = smooth(w / 1.4f), q = h.yaw + PI_F - (PI_F - 0.45f) * u + 0.12f * std::max(0.f, w - 1.4f); const float d = lerpf(8.5f, 7.2f, u);
    pos = p + fwdFromYaw(q) * d + up * lerpf(4.6f, 3.2f, u); pos.y = std::max(pos.y, h.p.y - SLIDE_POOL + 1.6f); tgt = p + up * 1.2f; fov = 58.f;
  }
  return true;
}

static void art(float x, float y, float r, float t) {      // down a blue curve in a ring, arms up
  const Color pink = BAND[0]; const float b = std::sin(t * 9.f) * r * 0.03f;
  for (int k = 0; k < 3; k++) { static const float w[3] = {0.52f, 0.44f, 0.3f}; const Color col = k == 0 ? INK : k == 1 ? pink : WATER; for (int i = 0; i <= 26; i++) { const float u = i / 26.f, px = x + r * (-0.78f + 1.5f * u), py = y + r * (-0.42f + 0.85f * u + 0.16f * std::sin(u * TAU_F)); if (std::hypot(px - x, py - y) < r * 0.98f - w[k] * r * 0.5f) DrawCircle((int)px, (int)py, w[k] * r * 0.5f, col); } }
  for (int i = 0; i < 4; i++) { const float u = std::fmod(t * 0.9f + i * 0.25f, 1.f), px = x + r * (-0.6f + 1.15f * u), py = y + r * (-0.33f + 0.66f * u + 0.16f * std::sin((u * 0.77f + 0.12f) * TAU_F)); DrawCircle((int)px, (int)(py + (i % 2 ? 0.07f : -0.07f) * r), r * 0.035f, FOAM); }
  const float cx = x + r * 0.02f, cy = y - r * 0.04f + b; for (int e = -1; e <= 1; e += 2) { const Vector2 h{cx + e * r * 0.36f, cy - r * (0.52f + 0.05f * std::sin(t * 12.f + e))}; DrawLineEx(Vector2{cx + e * r * 0.14f, cy - r * 0.12f}, h, r * 0.15f, INK); DrawLineEx(Vector2{cx + e * r * 0.14f, cy - r * 0.12f}, h, r * 0.09f, C(255, 214, 70)); DrawCircle((int)h.x, (int)h.y, r * 0.085f, INK); DrawCircle((int)h.x, (int)h.y, r * 0.06f, C(255, 214, 70)); }
  DrawCircle((int)cx, (int)(cy - r * 0.2f), r * 0.27f, INK); DrawCircle((int)cx, (int)(cy - r * 0.2f), r * 0.235f, C(255, 214, 70)); for (int e = -1; e <= 1; e += 2) { DrawCircle((int)(cx + e * r * 0.09f), (int)(cy - r * 0.25f), r * 0.075f, WHITE); DrawCircle((int)(cx + e * r * 0.09f), (int)(cy - r * 0.24f), r * 0.038f, INK); } DrawEllipse((int)cx, (int)(cy - r * 0.1f), r * 0.09f, r * 0.065f, C(150, 40, 60));
  DrawEllipse((int)cx, (int)(cy + r * 0.13f), r * 0.44f, r * 0.2f, INK); DrawEllipse((int)cx, (int)(cy + r * 0.13f), r * 0.405f, r * 0.165f, C(240, 70, 90)); for (int i = 0; i < 4; i++) DrawEllipse((int)(cx + (i - 1.5f) * r * 0.2f), (int)(cy + r * (0.17f - 0.02f * std::fabs(i - 1.5f))), r * 0.05f, r * 0.07f, WHITE);
}

const MiniLook lookSlide = {.deck = {{150, 224, 255, 255}, {70, 190, 245, 255}}, .ownFloor = true, .nameY = 2.7f, .world = world, .pose = pose, .extra = extra, .camera = camera, .art = art};

}  // namespace cc
