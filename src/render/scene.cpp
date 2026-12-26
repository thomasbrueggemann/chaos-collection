#include "render/place_props.hpp"
#include "render/scene.hpp"
#include "render/chaos_props.hpp"
#include "render/goals_props.hpp"
#include "render/uproot_props.hpp"
#include "render/secrets_props.hpp"
#include "render/wonders_props.hpp"
#include "render/zerog_props.hpp"
#include "render/phone_fx.hpp"
#include "core/prof.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cc {

static V3 col3(Color c, float k = 1.f) { return V3{c.r / 255.f * k, c.g / 255.f * k, c.b / 255.f * k}; }
static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

void Scene::applyMood(int sh) {
  const Mood& m = mood(sh);
  Light& L = g_.light;
  bool night = m.night;
  L.sunDir = V3{-m.sunDir.x, std::max(0.35f, m.sunDir.y), -m.sunDir.z};
  L.sunCol = col3(m.sun, night ? 0.5f : 0.78f);
  L.ambSky = col3(m.ambient, night ? 0.62f : 0.78f);
  L.ambGround = V3{L.ambSky.x * 0.62f + 0.05f, L.ambSky.y * 0.55f + 0.04f, L.ambSky.z * 0.5f + 0.02f};
  L.fogCol = col3(m.fog);
  L.fogNear = night ? 40.f : 90.f; L.fogFar = night ? 190.f : 340.f;
  L.exposure = m.exposure;
  L.rimCol = night ? V3{0.45f, 0.6f, 1.f} : V3{1.f, 0.93f, 0.8f};
  L.rim = night ? 0.7f : 0.4f;
  L.saturation = night ? 1.12f : (m.autumn ? 1.14f : 1.04f);
  L.contrast = night ? 1.1f : 1.06f;
  L.tint = V3{1.f, 1.f, 1.f};
  // colour grade per shift: warm lifted golden day, amber-red autumn dusk, teal-blue night
  if (night) { L.lift = V3{0.015f, 0.03f, 0.07f}; L.gain = V3{0.92f, 0.98f, 1.12f}; L.bloom = 0.55f; L.bloomThreshold = 0.85f; L.glowK = 1.6f; }
  else if (m.autumn) { L.lift = V3{0.04f, 0.015f, 0.f}; L.gain = V3{1.1f, 0.98f, 0.84f}; L.bloom = 0.38f; L.bloomThreshold = 0.9f; L.glowK = 0.5f; }
  else { L.lift = V3{0.012f, 0.012f, 0.02f}; L.gain = V3{1.04f, 1.0f, 0.95f}; L.bloom = 0.3f; L.bloomThreshold = 0.95f; L.glowK = 0.3f; }
  if (m.place == Place::Snow) { L.lift = V3{0.02f, 0.02f, 0.06f}; L.gain = V3{1.0f, 0.98f, 1.04f}; L.bloom = 0.45f; L.bloomThreshold = 0.88f; L.glowK = 1.1f; L.saturation = 1.1f; L.contrast = 1.1f; }   // pink-blue dusk, glowing windows
  L.wet = m.rain ? 1.f : 0.f;
  L.vignette = night ? 0.42f : 0.28f;
  L.wind = V2{m.wind * 0.6f, m.wind * 0.3f};
  L.outlinePx = 2.1f;
}

void Scene::start(const Game& game) {
  shift = game.cfg.shift;
  applyMood(shift);
  for (const std::vector<int>* old : {&geo.ground, &geo.marks, &geo.hills}) for (int id : *old) g_.freeMesh(id);   // the street before this one
  geo = StaticGeo{};
  buildStatic(g_, game.world, mood(shift), geo);
  parts.clear(); pops.clear(); decals.clear(); debris.clear(); shocks.clear(); tracks.clear(); scorch.clear(); trackAcc = 0;
  resAnim.assign(game.res.size(), CharAnim{}); exAnim.clear();
  anim[0] = anim[1] = CharAnim{};
  cams[0].init = cams[1].init = false;
  time = 0; flash = 0;
}

// ---------------------------------------------------------------- events -> effects
void Scene::emit(FxKind k, V3 at, float count, V3 vel, Color c, float scale) {
  int n = std::max(1, (int)std::round(count));
  n = std::min(n, 40);
  for (int i = 0; i < n; i++) {
    Particle p{};
    p.p = at; p.c = c; p.alpha = 1.f; p.kind = (int)k; p.rot = fxRng.f() * 6.28f; p.spin = fxRng.range(-3.f, 3.f);
    V3 rnd{fxRng.range(-1.f, 1.f), fxRng.range(-1.f, 1.f), fxRng.range(-1.f, 1.f)};
    p.v = vel + rnd * 1.2f;
    p.grav = 0; p.drag = 1.2f; p.flutter = 0; p.mode = Mode::Alpha;
    float s = scale;
    switch (k) {
      case FxKind::Smoke: p.max = fxRng.range(1.2f, 2.2f); p.s0 = 0.5f * s; p.s1 = 1.8f * s; p.v.y += 1.5f; p.c = mixcol(C(120, 120, 130), c, 0.2f); p.alpha = 0.55f; p.mode = Mode::Alpha; break;
      case FxKind::Fire: p.max = fxRng.range(0.45f, 0.9f); p.s0 = 0.8f * s; p.s1 = 0.15f * s; p.v.y += 2.f; p.mode = Mode::Add; p.alpha = 0.9f; if (c.r > 250 && c.g > 250) p.c = C(255, 150, 30); break;
      case FxKind::Spark: p.max = fxRng.range(0.3f, 0.7f); p.s0 = 0.18f * s; p.s1 = 0.02f; p.v = p.v * 3.f; p.grav = 12.f; p.mode = Mode::Add; if (c.g > 240 && c.b > 240) p.c = C(255, 220, 90); break;
      case FxKind::Goo: p.max = fxRng.range(0.8f, 1.4f); p.s0 = 0.28f * s; p.s1 = 0.2f * s; p.v = p.v * 2.f; p.v.y += 3.f; p.grav = 14.f; p.drag = 0.2f; p.alpha = 1.f; p.mode = Mode::Glow; if (c.r > 250 && c.g > 250) p.c = C(150, 230, 70); break;
      case FxKind::Confetti: p.max = fxRng.range(1.6f, 2.6f); p.s0 = 0.14f * s; p.s1 = 0.12f * s; p.v = p.v * 2.5f; p.v.y += 4.f; p.grav = 7.f; p.drag = 1.5f; p.flutter = 6.f; p.mode = Mode::Glow;
        { static const Color pal[] = {{255, 80, 120, 255}, {80, 200, 255, 255}, {255, 220, 60, 255}, {120, 230, 110, 255}, {200, 120, 255, 255}}; p.c = pal[fxRng.i(5)]; } break;
      case FxKind::Water: p.max = fxRng.range(0.6f, 1.1f); p.s0 = 0.22f * s; p.s1 = 0.1f * s; p.v = p.v * 2.f; p.v.y += 3.f; p.grav = 12.f; p.drag = 0.1f; p.alpha = 0.75f; p.c = mixcol(C(130, 200, 255), c, 0.3f); break;
      case FxKind::Foam: p.max = fxRng.range(0.9f, 1.6f); p.s0 = 0.3f * s; p.s1 = 1.0f * s; p.v = p.v * 1.5f; p.v.y += 1.f; p.grav = 1.5f; p.alpha = 0.85f; p.c = C(250, 250, 255); break;
      case FxKind::Dust: p.max = fxRng.range(0.5f, 0.9f); p.s0 = 0.3f * s; p.s1 = 1.0f * s; p.v.y = std::fabs(p.v.y) * 0.5f; p.alpha = 0.5f; p.c = C(200, 185, 150); break;
      case FxKind::Star: p.max = fxRng.range(0.8f, 1.3f); p.s0 = 0.28f * s; p.s1 = 0.1f * s; p.v = p.v * 0.8f; p.v.y = fxRng.range(0.5f, 2.f); p.mode = Mode::Add; p.c = C(255, 235, 80); p.alpha = 1.f; break;
      case FxKind::Feather: p.max = fxRng.range(2.f, 3.2f); p.s0 = 0.2f * s; p.s1 = 0.18f * s; p.v = p.v * 2.f; p.v.y += 3.f; p.grav = 1.2f; p.drag = 2.0f; p.flutter = 3.f; p.mode = Mode::Glow; break;
      case FxKind::Bubble: p.max = fxRng.range(2.f, 3.5f); p.s0 = 0.25f * s; p.s1 = 0.45f * s; p.v.y = 1.f + fxRng.f(); p.grav = -0.3f; p.alpha = 0.4f; p.c = C(210, 240, 255); p.flutter = 1.5f; break;
      case FxKind::Glitter: p.max = fxRng.range(0.8f, 1.5f); p.s0 = 0.14f * s; p.s1 = 0.02f; p.v = p.v * 0.7f; p.mode = Mode::Add; { static const Color pal[] = {{255, 120, 220, 255}, {130, 240, 255, 255}, {255, 245, 130, 255}}; p.c = pal[fxRng.i(3)]; } break;
      case FxKind::Heart: p.max = fxRng.range(1.3f, 2.0f); p.s0 = 0.34f * s; p.s1 = 0.2f * s; p.v.y = 1.5f + fxRng.f(); p.v.x *= 0.5f; p.v.z *= 0.5f; p.mode = Mode::Add; p.c = C(255, 90, 150); break;
      case FxKind::Sweat: p.max = 0.8f; p.s0 = 0.14f * s; p.s1 = 0.1f; p.v.y = 2.5f; p.grav = 9.f; p.c = C(140, 210, 255); p.mode = Mode::Glow; break;
      case FxKind::Fly: p.max = 2.5f; p.s0 = 0.07f * s; p.s1 = 0.07f * s; p.v = V3{0, 0, 0}; p.flutter = 10.f; p.c = C(30, 30, 30); p.mode = Mode::Glow; break;
      case FxKind::Leaf: p.max = fxRng.range(2.f, 3.f); p.s0 = 0.18f * s; p.s1 = 0.15f * s; p.v.y = 2.f; p.grav = 2.f; p.flutter = 4.f; p.mode = Mode::Glow; if (c.r > 250 && c.g > 250) p.c = C(230, 130, 40); break;
      case FxKind::Boom: p.max = 0.55f; p.s0 = 2.f * s; p.s1 = 8.f * s; p.v = V3{0, 0, 0}; p.mode = Mode::Add; p.c = C(255, 190, 70); p.alpha = 1.f; break;
      case FxKind::Ring: p.max = 0.7f; p.s0 = 0.5f * s; p.s1 = 6.f * s; p.v = V3{0, 0, 0}; p.mode = Mode::Add; p.alpha = 0.6f; break;
      case FxKind::Zzz: p.max = 1.8f; p.s0 = 0.3f * s; p.s1 = 0.5f * s; p.v = V3{0.4f, 1.f, 0}; p.mode = Mode::Alpha; p.c = C(200, 220, 255); p.alpha = 0.6f; break;
      case FxKind::Gas: p.max = fxRng.range(1.2f, 2.f); p.s0 = 0.5f * s; p.s1 = 2.f * s; p.v.y += 0.8f; p.alpha = 0.45f; p.c = C(170, 210, 90); break;
      case FxKind::Firework: p.max = fxRng.range(1.0f, 1.8f); p.s0 = 0.22f * s; p.s1 = 0.02f; p.v = rnd * 7.f; p.grav = 4.f; p.drag = 1.6f; p.mode = Mode::Add; { static const Color pal[] = {{255, 90, 90, 255}, {90, 255, 140, 255}, {110, 170, 255, 255}, {255, 230, 90, 255}, {255, 120, 240, 255}}; p.c = pal[fxRng.i(5)]; } break;
      case FxKind::Coin: p.max = 1.0f; p.s0 = 0.25f * s; p.s1 = 0.2f; p.v.y = 4.f; p.grav = 9.f; p.mode = Mode::Add; p.c = C(255, 215, 60); break;
      case FxKind::Stink: p.max = 1.8f; p.s0 = 0.3f * s; p.s1 = 0.8f * s; p.v.y = 1.f; p.flutter = 2.f; p.alpha = 0.4f; p.c = C(150, 200, 80); break;
      case FxKind::Ice: p.max = 1.2f; p.s0 = 0.2f * s; p.s1 = 0.05f; p.v = p.v * 2.f; p.grav = 6.f; p.mode = Mode::Add; p.c = C(190, 235, 255); break;
      case FxKind::Sock: p.max = 1.5f; p.s0 = 0.3f * s; p.s1 = 0.3f * s; p.v = p.v * 2.f; p.v.y += 4.f; p.grav = 9.f; p.mode = Mode::Glow; { static const Color pal[] = {{250, 90, 150, 255}, {250, 250, 120, 255}, {120, 200, 250, 255}}; p.c = pal[fxRng.i(3)]; } break;
      case FxKind::Note: p.max = 1.5f; p.s0 = 0.3f * s; p.s1 = 0.2f * s; p.v.y = 2.f; p.flutter = 2.f; p.mode = Mode::Add; { static const Color pal[] = {{255, 120, 220, 255}, {130, 240, 255, 255}, {255, 245, 130, 255}}; p.c = pal[fxRng.i(3)]; } break;
      default: p.max = 1.f; p.s0 = 0.3f * s; p.s1 = 0.1f; break;
    }
    if (c.a > 0 && !(c.r > 250 && c.g > 250 && c.b > 250) && k != FxKind::Confetti && k != FxKind::Glitter && k != FxKind::Firework && k != FxKind::Star && k != FxKind::Sock && k != FxKind::Note) {
      if (k == FxKind::Goo || k == FxKind::Water || k == FxKind::Feather || k == FxKind::Heart || k == FxKind::Fire || k == FxKind::Spark || k == FxKind::Leaf || k == FxKind::Dust || k == FxKind::Gas || k == FxKind::Smoke || k == FxKind::Boom || k == FxKind::Ring || k == FxKind::Ice) p.c = mixcol(p.c, c, (k == FxKind::Smoke || k == FxKind::Dust) ? 0.3f : 0.85f);
    }
    p.life = p.max;
    if (parts.size() < 2600) parts.push_back(p);
  }
}

void Scene::consume(const Game& game, const std::vector<Event>& events) {
  for (const Event& e : events) {
    switch (e.k) {
      case EvKind::Fx:
        if ((FxKind)e.a == FxKind::Boom && e.f >= 55.f) { boom(game, e.p); break; }   // the truck going up: full fireball, shockwave and debris (replaces the generic puff)
        emit((FxKind)e.a, e.p, e.f, e.v, e.c, e.g);
        if ((FxKind)e.a == FxKind::Goo && e.p.y < 1.2f && e.f >= 6) { Decal d; d.p = e.p; d.r = 0.6f + e.f * 0.04f; d.life = 20.f; d.c = (e.c.r > 250 && e.c.g > 250) ? C(130, 200, 60) : e.c; d.yaw = fxRng.f() * 6.28f; if (decals.size() > 30) decals.erase(decals.begin()); decals.push_back(d); }
        break;
      case EvKind::Pop: {
        PopText p; p.p = e.p; p.v = V3{0, 1.6f, 0}; p.text = e.text; p.c = e.c; p.scale = e.f; p.life = p.max = 1.5f + e.f * 0.25f; p.rot = (fxRng.f() - 0.5f) * 0.3f;
        // while a phone decision starts there is one big word and nothing else in the way
        { V3 at; if (consequenceShow(game, at)) {
          float age = 9.f; for (float a : game.phone.fx) if (a > 0) age = std::min(age, a);
          if (age > 0.1f || (!pops.empty() && pops.back().life == pops.back().max && pops.back().scale >= p.scale)) break;
          pops.clear();
        } }
        // helpers mutter one at a time
        if (p.scale <= 0.9f && !game.phone.ex.empty()) { bool busy = false; for (const PopText& o : pops) busy |= o.scale <= 0.9f && o.life > o.max * 0.3f && dist2XZ(o.p, p.p) < 144.f; if (busy) break; }
        if (pops.size() < 40) pops.push_back(p);
        break; }
      case EvKind::Shake: shakeAmt = std::max(shakeAmt, e.f); break;
      case EvKind::Flash: flash = std::max(flash, e.f); break;
      case EvKind::Splat: if (e.a >= 0 && e.a < 2) screenSplat[e.a] = splatTotal[e.a] = e.f <= 0.f || e.f == 1.f ? 3.5f : e.f; break;   // f = duration; 0 or the untouched default: the long one
      default: break;
    }
  }
}

void Scene::update(const Game& game, float dt) {
  lastGame_ = &game;
  time += dt;
  shakeAmt = std::max(0.f, shakeAmt - dt * 2.5f);
  flash = std::max(0.f, flash - dt * 2.2f);
  for (float& sp : screenSplat) sp = std::max(0.f, sp - dt);
  {   // wobbly stops: a soft spring on the truck's pitch, kicked by its acceleration (nose dips on braking, bows back, settles)
    const Truck& T = game.tr;
    float acc = dt > 1e-4f ? (T.speed - T.lastSpeedVis) / dt : 0.f;
    T.lastSpeedVis = T.speed;
    acc = clampf(acc, -14.f, 14.f);
    T.pitchV += ((-T.pitchVis) * 46.f - T.pitchV * 3.4f + (-acc) * 0.5f) * dt;
    T.pitchVis = clampf(T.pitchVis + T.pitchV * dt, -0.085f, 0.085f);
  }
  for (Particle& p : parts) {
    p.life -= dt;
    p.v.y -= p.grav * dt;
    float dr = std::exp(-p.drag * dt);
    p.v.x *= dr; p.v.z *= dr; if (p.grav == 0) p.v.y *= dr;
    p.p = p.p + p.v * dt;
    if (p.flutter > 0) { p.p.x += std::sin(time * p.flutter + p.rot * 5.f) * dt * 0.8f; p.p.z += std::cos(time * p.flutter * 0.8f + p.rot * 3.f) * dt * 0.8f; }
    if (p.kind == (int)FxKind::Fly) { float a = time * 6.f + p.rot * 3.f; p.p = p.p + V3{std::cos(a), std::sin(a * 1.3f) * 0.6f, std::sin(a)} * dt * 2.f; }
    if (p.p.y < 0.05f && p.grav > 0) { p.p.y = 0.05f; p.v = p.v * 0.3f; p.v.y = 0; }
    p.rot += p.spin * dt;
  }
  parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& p) { return p.life <= 0; }), parts.end());
  for (PopText& p : pops) { p.life -= dt; p.p = p.p + p.v * dt; p.v.y *= std::exp(-1.5f * dt); }
  pops.erase(std::remove_if(pops.begin(), pops.end(), [](const PopText& p) { return p.life <= 0; }), pops.end());
  for (Decal& d : decals) d.life -= dt;
  decals.erase(std::remove_if(decals.begin(), decals.end(), [](const Decal& d) { return d.life <= 0; }), decals.end());
  if (resAnim.size() != game.res.size()) resAnim.assign(game.res.size(), CharAnim{});
  updateEffects(game, dt);
}

// ---------------------------------------------------------------- camera
static bool camBlocked(const World& w, V3 q) {
  if (q.y < 0.9f) return true;
  if (w.pointInObstacle(q, 0.7f) && q.y < 7.5f) return true;
  for (const Prop& p : w.props) {
    if (p.gone) continue;
    float dx = q.x - p.pos.x, dz = q.z - p.pos.z;
    if (std::fabs(dx) > 8.f || std::fabs(dz) > 8.f) continue;
    float sc = p.scale;
    switch (p.kind) {
      case PropKind::Tree: { float dy = q.y - 3.8f * sc; if (dx * dx + dy * dy + dz * dz < std::pow(2.5f * sc + 0.5f, 2)) return true; break; }
      case PropKind::Pine: { if (q.y > 0.8f && q.y < 6.8f * sc && dx * dx + dz * dz < std::pow(1.9f * sc + 0.5f, 2)) return true; break; }
      case PropKind::Bush: { float dy = q.y - 0.7f * sc; if (dx * dx + dy * dy * 2.f + dz * dz < std::pow(1.5f * sc + 0.4f, 2)) return true; break; }
      default: break;
    }
  }
  return false;
}
// where a phone decision is filmed from: to the right, ahead, up (metres, seen from the truck)
struct ShowSpot { float r, f, y; };
static const ShowSpot kShowSpots[] = {{4.f, 11.8f, 5.6f}, {-7.f, 11.f, 5.6f}, {-2.f, 14.f, 6.f}, {-9.f, 6.f, 6.f}, {-12.f, 12.f, 7.f}, {-12.5f, 2.5f, 7.6f}, {-14.f, -6.f, 7.6f}, {-9.f, -16.f, 7.6f}, {-7.f, 15.f, 7.6f}, {-4.5f, 17.f, 8.5f}, {-6.f, 10.f, 9.5f}, {-10.f, 5.f, 10.f},
  {-8.5f, 11.f, 5.8f}, {8.5f, 11.f, 5.8f}, {-6.f, 9.5f, 5.2f}, {6.f, 9.5f, 5.2f}, {-9.f, 9.f, 8.f}, {9.f, 9.f, 8.f}, {-6.5f, 12.5f, 7.5f}, {6.5f, 12.5f, 7.5f}};
// the truck in front, or the truck with the parade in the lane beside it (kind 3), or with an ambulance next to it
static V3 showLook(int kind, bool helper) { return kind == 3 ? V3{-2.5f, 1.8f, -3.5f} : V3{helper ? -2.2f : 0.f, helper ? 2.6f : 3.2f, 0.f}; }

// how much of what it should see a spot misses: hidden by trees, houses or the truck itself, or outside the picture
static float showMissed(const Game& g, const ShowSpot& s, int kind, bool helper, float aspect) {
  const V3 f = fwdFromYaw(g.tr.yaw), r = rightOf(g.tr.yaw), at = g.tr.pos; auto wd = [&](V3 l) { return at + r * l.x + f * l.z + V3{0, l.y, 0}; };
  const V3 eye{s.r, s.y, s.f}, look = showLook(kind, helper), q = wd(eye); float bad = (camBlocked(g.world, q) ? 5.f : 0.f) + (kind == 3 ? 0.f : 0.9f * std::fabs(std::atan2(std::fabs(s.r), s.f) - 0.62f));   // costumes look best from the front corner
  if (kind != 3 && helper && s.r > -5.f) bad += 0.8f;   // the ambulance and the giant duck are on the left
  for (const Prop& p : g.world.props) if (!p.gone && p.kind == PropKind::Lamp && dist2XZ(p.pos, q) < 25.f) { bad += 0.7f; break; }
  V3 pts[8] = {{0, 4.f, 3.2f}, {0, 4.f, -3.f}}; int n = 2;
  if (kind == 3) { pts[n++] = V3{-5.f, 1.2f, 0.f}; pts[n++] = V3{-5.f, 1.2f, -5.f}; pts[n++] = V3{-5.f, 1.2f, -10.f}; pts[n++] = V3{-5.f, 3.4f, -1.5f}; }   // heads and tail of the parade, and a giant duck's face
  else { pts[n++] = V3{0, 2.3f, 5.1f}; pts[n++] = V3{0, 2.3f, 5.1f}; }   // the truck's face, counted twice: that is where most jokes are
  if (kind != 3 && helper) { pts[n++] = V3{-5.2f, 1.4f, 0.8f}; pts[n++] = V3{-5.2f, 1.4f, -3.f}; }
  const V3 cf = Vector3Normalize(look - eye), cr = Vector3Normalize(Vector3CrossProduct(cf, V3{0, 1, 0})), cu = Vector3CrossProduct(cr, cf); const float th = std::tan(25.f * DEG2RAD);
  for (int i = 0; i < n; i++) {
    const V3 d = pts[i] - eye; const float z = Vector3DotProduct(d, cf), x = std::fabs(Vector3DotProduct(d, cr)), y = std::fabs(Vector3DotProduct(d, cu));
    if (z < 1.f || x > z * th * aspect * 0.94f || y > z * th * 0.9f) bad += 1.f;
    bool hull = false; for (int k = 1; k < 24 && !hull; k++) { V3 p = eye + d * (k * 0.04f); hull = std::fabs(p.x) < 1.4f && p.y < 3.6f && p.z > -4.8f && p.z < 4.6f; }
    if (hull) bad += 1.f;
    const V3 to = wd(pts[i]), ab = to - q; const float L2 = std::max(0.01f, ab.x * ab.x + ab.y * ab.y + ab.z * ab.z);
    for (const Prop& p : g.world.props) {
      if (p.gone || (p.kind != PropKind::Tree && p.kind != PropKind::Pine)) continue;
      const V3 c{p.pos.x, 3.8f * p.scale, p.pos.z}, v = c - q; if (std::fabs(v.x) > 40.f || std::fabs(v.z) > 40.f) continue;
      const V3 e = v - ab * clampf((v.x * ab.x + v.y * ab.y + v.z * ab.z) / L2, 0.f, 1.f);
      if (std::sqrt(e.x * e.x + e.y * e.y + e.z * e.z) < 2.9f * p.scale + 0.3f) { bad += 1.f; break; }
    }
  }
  return bad;
}

// the bin with a neighbour in it: seen from the road if possible, else from wherever no tree, house or truck is in the way
static V3 binSpot(const Game& g, V3 at) {
  V3 v = g.tr.pos - at, f = fwdFromYaw(g.tr.yaw), best{}; const float n = std::max(0.1f, std::sqrt(v.x * v.x + v.z * v.z)); v = V3{v.x / n * 4.2f - f.x * 2.6f, 0, v.z / n * 4.2f - f.z * 2.6f};
  const float yaw0 = std::atan2(v.x, v.z); float least = 1e9f;
  for (int i = 0; i < 36; i++) {
    const int step = (i / 3 + 1) / 2; const float a = yaw0 + (i / 3 % 2 ? 1.f : -1.f) * step * 0.5f, y = i % 3 == 0 ? 2.5f : (i % 3 == 1 ? 1.7f : 4.2f);
    const V3 off{std::sin(a) * 4.9f, y, std::cos(a) * 4.9f}, q = at + off; float bad = step * 0.15f + (i % 3) * 0.05f + (camBlocked(g.world, q) ? 5.f : 0.f);
    for (int k = 0; k < 20; k++) {
      const V3 p = q + (V3{at.x, 1.5f, at.z} - q) * (k * 0.04f), l = p - g.tr.pos; if (std::fabs(Vector3DotProduct(l, rightOf(g.tr.yaw))) < 1.8f && std::fabs(Vector3DotProduct(l, f)) < 5.4f) { bad += 3.f; break; }
      bool leaf = false; for (const Prop& t : g.world.props) if (!t.gone && (t.kind == PropKind::Tree || t.kind == PropKind::Pine)) { const V3 c{t.pos.x - p.x, 3.8f * t.scale - p.y, t.pos.z - p.z}; if (c.x * c.x + c.y * c.y + c.z * c.z < std::pow(2.75f * t.scale, 2)) leaf = true; }
      if (leaf) { bad += 2.f; break; }
    }
    if (bad < least) { least = bad; best = off; }
  }
  return best;
}

// How badly the truck and the trees hide the player from this spot: sight lines to the head, both sides and the way ahead.
static float camHidden(const Game& g, V3 eye, V3 head, float yaw) {
  const V3 f = fwdFromYaw(g.tr.yaw), r = rightOf(g.tr.yaw), vf = fwdFromYaw(yaw), vr = rightOf(yaw);
  auto hull = [&](V3 q, float m) { const V3 d = q - g.tr.pos; return std::fabs(d.x * r.x + d.z * r.z) < 1.6f + m && std::fabs(d.x * f.x + d.z * f.z) < 5.2f + m && q.y < 4.5f + m; };
  float bad = camBlocked(g.world, eye) ? 1.5f : 0.f;
  if (hull(eye, 2.2f)) bad += 2.5f;                      // lens right at the truck's side
  const V3 pts[4] = {head, head - vr * 2.4f, head + vr * 2.4f, head + vf * 4.5f};
  for (int i = 0; i < 4; i++) {
    const V3 ab = pts[i] - eye; const float L2 = std::max(0.01f, ab.x * ab.x + ab.y * ab.y + ab.z * ab.z), w = i ? 0.45f : 1.2f;
    const bool inside = hull(pts[i], 0.f);               // standing at the truck: that point can't be seen anyway
    bool hit = false;
    for (int k = 1; k < 20 && !hit && !inside; k++) hit = hull(eye + ab * (k * 0.05f), 0.f);
    for (const Prop& p : g.world.props) {
      if (hit) break;
      const bool tree = p.kind == PropKind::Tree; if (!tree && p.kind != PropKind::Pine) continue;
      const V3 c = p.pos + V3{0, (tree ? 3.8f : 3.4f) * p.scale, 0}, q = c - eye; const float rr = (tree ? 2.4f : 1.9f) * p.scale;
      if (std::fabs(q.x) > 18.f || std::fabs(q.z) > 18.f) continue;
      const float t = clampf((q.x * ab.x + q.y * ab.y + q.z * ab.z) / L2, 0.f, 1.f); const V3 e = c - (eye + ab * t);
      hit = e.x * e.x + e.y * e.y + e.z * e.z < rr * rr;
    }
    if (hit) bad += w;
  }
  return bad;
}

Camera3D Scene::camera(const Game& game, int vp, float dt, float aspect) {
  ViewCam& vc = cams[vp];
  if (vc.mini) vc.init = vc.mini = false;      // back from a mini game: cut, no flight across the whole street
  const Player& p = game.pl[vp];
  bool inTruck = p.st == PState::Cab && p.seat == Seat::Driver;
  V3 focus;
  float dist, height, yaw;
  float sp = std::fabs(game.tr.speed);
  if (inTruck) { focus = game.tr.pos + V3{0, 1.8f, 0} + fwdFromYaw(game.tr.yaw) * (3.2f + sp * 0.15f); dist = 17.5f + sp * 0.32f; height = 5.4f + sp * 0.1f; yaw = p.camYaw; }
  else if (p.st == PState::Cab) { focus = game.tr.pos + V3{0, 1.8f, 0}; dist = 16.f; height = 5.8f; yaw = p.camYaw; }
  else {
    static const float kAhead = std::getenv("CC_CAMAHEAD") ? (float)std::atof(std::getenv("CC_CAMAHEAD")) : 3.4f;   // dev override (idle-gag shots centre on the player)
    focus = p.pos + V3{0, 1.45f, 0} + fwdFromYaw(p.camYaw) * kAhead;
    dist = 10.8f + p.camZoom; height = 3.7f; yaw = p.camYaw;
    if (p.held >= 0) { dist += 0.8f; }
    if (game.carryingBig(p) || game.pullingBig(p)) { const UpKind uk = game.up.things[game.up.thing[vp]].k; dist += uk == UpKind::House ? 6.5f : 2.4f; height += uk == UpKind::House ? 5.5f : (upBig(uk) ? 3.f : 1.5f); }   // room for a whole tree
  }
  if (p.st == PState::Fly || p.st == PState::Catapult) { dist += 3.f; height += 2.5f; }
  if (p.st == PState::Tumble || p.st == PState::Nap || p.st == PState::StuckBin) { dist += 1.6f; height += 1.4f; focus = p.pos + V3{0, 0.9f, 0} + fwdFromYaw(p.camYaw) * 0.8f; }   // a knocked-down player gets a wider, higher view
  if (game.tr.exploded) {   // the blast: both cameras swing round and pull far back so the fireball fills the picture
    float u = clampf(game.tr.explodeT / 2.2f, 0.f, 1.f), e = u * u * (3.f - 2.f * u);
    focus = game.tr.pos + V3{0, 2.2f + e * 1.5f, 0};
    dist = lerpf(dist, 27.f, e); height = lerpf(height, 12.f, e); yaw += e * (vp == 0 ? 0.6f : -0.6f);
    inTruck = true;     // skip the 'keep off the truck flank' nudge below
  }
  if (!inTruck && p.st != PState::Cab) {   // something in the way: rise until the player is in the open, come down again later
    float best = 1e9f, want = 0.f;
    for (float l : {0.f, 1.5f, 3.f, 4.5f, 6.5f, 8.5f}) {
      const V3 d = V3{0, height + l, 0} - fwdFromYaw(yaw) * (dist * (1.f - 0.045f * l)); float in = 1.f;
      while (in > 0.3f && camBlocked(game.world, focus + d * in)) in -= 0.1f;        // where a house or tree would push the lens
      const float c = camHidden(game, focus + d * in, p.pos + V3{0, 1.5f, 0}, yaw) + 2.f * (1.f - in) + 0.1f * l + 0.05f * std::fabs(l - vc.liftWant);
      if (c < best) { best = c; want = l; }
    }
    vc.liftWant = want;
  } else vc.liftWant = 0.f;
  vc.lift = vc.init ? lerpf(vc.lift, vc.liftWant, dampT(vc.liftWant > vc.lift ? 4.f : 1.6f, dt)) : vc.liftWant;
  dist *= 1.f - 0.045f * vc.lift; height += vc.lift;
  V3 desired = focus - fwdFromYaw(yaw) * dist + V3{0, height, 0};
  if (!inTruck && p.st != PState::Cab) {
    // never park the lens against the truck's flank: slide away from the hull and rise over it
    V3 ta = game.tr.pos - fwdFromYaw(game.tr.yaw) * 4.9f, tb = game.tr.pos + fwdFromYaw(game.tr.yaw) * 4.6f;
    V3 ab = tb - ta; float t = clampf(((desired.x - ta.x) * ab.x + (desired.z - ta.z) * ab.z) / (ab.x * ab.x + ab.z * ab.z), 0.f, 1.f);
    V3 cp = ta + ab * t; V3 away{desired.x - cp.x, 0, desired.z - cp.z};
    float dd = std::sqrt(away.x * away.x + away.z * away.z);
    float want = 6.2f;
    if (dd < want) {
      float u = (want - dd) / want;
      V3 push = dd > 0.05f ? V3{away.x / dd, 0, away.z / dd} : rightOf(game.tr.yaw);
      desired = desired + push * (u * 3.2f) + V3{0, u * 3.8f, 0};
    }
  }
  // keep the camera out of houses: pull in along the line to the focus
  const World& w = game.world;
  if (game.carryingBig(p) || game.pullingBig(p)) for (int i = 0; i < 9 && camBlocked(w, desired); i++) desired.y += 1.f;      // with something big on the shoulders: look over the roof instead, close up it would hide everything
  V3 dir = desired - focus;
  float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
  float best = 1.f;
  for (float f = 1.f; f > 0.3f; f -= 0.05f) {
    V3 q = focus + dir * f;
    best = f;
    if (!camBlocked(w, q)) break;
  }
  desired = focus + dir * std::max(0.3f, best);
  (void)len;
  if (!vc.init) { vc.pos = desired; vc.target = focus; vc.init = true; }
  float k = dampT(inTruck ? 6.f : 9.f, dt);
  vc.pos = Vector3Lerp(vc.pos, desired, k);
  vc.target = Vector3Lerp(vc.target, focus, dampT(14.f, dt));
  for (int k = 0; k < 6 && camBlocked(w, vc.pos); k++) vc.pos = Vector3Lerp(vc.pos, focus + V3{0, 1.5f, 0}, 0.2f);
  if (vc.pos.y < 1.2f) vc.pos.y = 1.2f;
  Camera3D cam{};
  cam.position = vc.pos; cam.target = vc.target; cam.up = {0, 1, 0};
  cam.fovy = (inTruck ? 54.f : 52.f) + std::min(8.f, sp * 0.4f);
  cam.projection = CAMERA_PERSPECTIVE;
  // a phone decision takes effect: swing over to it for its first seconds, then back
  V3 sAt{}; int show = consequenceShow(game, sAt);
  if (show && sAt.y >= 0) {
    if (vc.show <= 0.f || vc.showKind != show) {
      if (show == 1) vc.binOff = binSpot(game, sAt);   // pick the spot that sees most, the nearer one if it makes no difference
      const V3 f = fwdFromYaw(game.tr.yaw), r = rightOf(game.tr.yaw); float best = 1e9f; vc.showSpot = 0;
      vc.showHelper = false; for (const Extra& e : game.phone.ex) vc.showHelper |= e.alive && (e.job == ExJob::Drive || e.k == ExKind::GiantDuck);
      for (int i = 0; show > 1 && i < (int)std::size(kShowSpots); i++) {
        const V3 d = sAt + r * kShowSpots[i].r + f * kShowSpots[i].f - vc.pos;
        const float bad = showMissed(game, kShowSpots[i], show, vc.showHelper, aspect) + 0.012f * std::sqrt(d.x * d.x + d.z * d.z);
        if (bad < best) { best = bad; vc.showSpot = i; }
      }
    }
    vc.showAt = sAt; vc.showKind = show;
  }
  vc.show = clampf(vc.show + (show ? dt / 0.45f : -dt / 0.6f), 0.f, 1.f);
  if (vc.show > 0.f) {
    V3 at = vc.showAt, f = fwdFromYaw(game.tr.yaw), r = rightOf(game.tr.yaw), off, look;
    if (vc.showKind == 1) { off = vc.binOff; look = at + V3{0, 1.75f, 0}; }
    else { const ShowSpot& q = kShowSpots[vc.showSpot]; const V3 l = showLook(vc.showKind, vc.showHelper); off = r * q.r + f * q.f + V3{0, q.y, 0}; look = at + r * l.x + f * l.z + V3{0, l.y, 0}; }
    for (float k = 1.f; k > 0.4f; k -= 0.05f) { V3 q = look + (at + off - look) * k; if (!camBlocked(w, q)) { off = q - at; break; } }
    float e = vc.show * vc.show * (3.f - 2.f * vc.show);
    cam.position = Vector3Lerp(cam.position, at + off, e); cam.position.y += std::sin(e * 3.1416f) * (vc.showKind == 1 ? 3.f : 1.5f);
    cam.target = Vector3Lerp(cam.target, look, e); cam.fovy = lerpf(cam.fovy, 50.f, e);
  }
  float sh = game.cfg.autoCamera ? std::max(shakeAmt, game.shake) : 0.f;
  if (sh > 0.01f) {
    float t = time * 70.f;
    cam.position.x += std::sin(t * 1.3f + vp) * sh * 0.18f; cam.position.y += std::cos(t * 1.7f) * sh * 0.14f; cam.position.z += std::sin(t * 0.9f) * sh * 0.18f;
    cam.target.x += std::cos(t * 1.1f) * sh * 0.1f;
  }
  (void)aspect;
  return cam;
}

V2 Scene::project(const Camera3D& cam, V3 p, int w, int h, bool* behind) const {
  V3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  V3 d = Vector3Subtract(p, cam.position);
  float z = Vector3DotProduct(d, f);
  if (behind) *behind = z < 0.2f;
  V3 r = Vector3Normalize(Vector3CrossProduct(f, cam.up));
  V3 u = Vector3CrossProduct(r, f);
  float th = std::tan(cam.fovy * DEG2RAD * 0.5f);
  float x = Vector3DotProduct(d, r) / std::max(z, 0.01f) / th / ((float)w / h);
  float y = Vector3DotProduct(d, u) / std::max(z, 0.01f) / th;
  return V2{(x * 0.5f + 0.5f) * w, (0.5f - y * 0.5f) * h};
}

// ---------------------------------------------------------------- characters
static Arms armsFor(const Player& p) {
  if (p.held >= 0) return Arms::Carry;
  return Arms::Hang;
}

void Scene::drawPlayer(DrawCtx& c, const Game& game, const Player& p, int idx) {
  if (!p.joined) return;
  CharAnim& A = anim[idx];
  Look look = lookForCrew(p.ch, p.col);
  const Rig& rig = rigFor(g_, look);
  Pose P;
  float sqv = clampf(p.squash, -0.6f, 0.7f);
  P.sy = 1.f - sqv * 0.35f; P.sx = P.sz = 1.f + sqv * 0.22f;
  P.root = Xf::T(p.pos.x, p.pos.y, p.pos.z) * Xf::RY(p.visYaw);
  float spd = clampf(p.speedVis / tune::WALK_SPEED, 0.f, 1.5f);
  if (p.sink > 0.f && p.st != PState::Swim) P.root = Xf::T(p.pos.x, p.pos.y - p.sink, p.pos.z) * Xf::RY(p.visYaw);   // wading
  P.legAmp = spd; P.legPh = p.walkPh; P.lean = 0.34f * spd + (p.held >= 0 ? -0.12f : 0.f);
  if (p.held >= 0 && p.held < (int)game.items.size() && game.items[p.held].scale > 0.6f) { P.sy *= 1.1f; P.sx *= 0.95f; P.sz *= 0.95f; }   // heavy load: the whole body stretches
  P.arms = armsFor(p);
  P.armPh = time;
  P.dizzy = p.dizzy > 0.1f ? 1.f : 0.f;
  P.flash = p.flinch * 0.5f;
  P.soot = sat(p.burn * 0.3f);
  float idle = p.idleT;
  const CharDef& cd = charDef(p.ch);
  if (spd < 0.1f && p.st == PState::Walk) {
    float sw = std::sin(time * 1.3f + idx) * 0.05f;
    P.roll = sw; P.lean = 0.02f;
    // idle gags: after a few seconds of standing about each crew member does their own little act, ~5 s on, ~3 s off
    float gt = idle - 2.5f;
    if (gt > 0 && std::fmod(gt, 8.f) < 5.f) {
      float u = std::fmod(gt, 8.f);
      switch (cd.idle) {
        case IdleKind::Wobble:    // noodle: boneless sway from the ankles, arms trailing behind
          P.roll = std::sin(time * 4.6f) * 0.2f; P.lean = std::sin(time * 3.1f) * 0.16f; P.arms = Arms::Flail; P.armAmp = 0.25f; P.armPh = time * 1.2f; P.sy = 1.04f + std::sin(time * 4.6f) * 0.04f; P.mouth = 0.f; break;
        case IdleKind::Flex:      // Barb: biceps pose, grunting
          P.arms = Arms::Flex; P.armPh = time; P.mouth = 0.35f + 0.2f * std::sin(time * 5.f); P.sy = 1.03f + 0.03f * std::sin(time * 5.f); P.legAmp = 0; P.lean = -0.06f; break;
        case IdleKind::Dance: P.roll = std::sin(time * 8.f) * 0.15f; P.legAmp = 0.5f; P.legPh = time * 8.f; P.arms = Arms::Flail; P.smile = 1.f; break;
        case IdleKind::Whistle: {  // nonchalant whistling: rocks heel to toe, hands behind back, pursed mouth
          P.mouth = 0.22f + 0.14f * std::sin(time * 9.f); P.roll = std::sin(time * 2.4f) * 0.08f; P.lean = -0.05f + std::sin(time * 2.4f + 1.5f) * 0.05f;
          P.arms = Arms::Hang; P.armAmp = 0.1f; P.lookWorld = p.pos + V3{std::sin(time * 0.8f) * 6.f, 4.f, std::cos(time * 0.8f) * 6.f}; break; }
        case IdleKind::Scratch: P.arms = Arms::Scratch; P.armPh = time; P.roll = 0.06f; P.mouth = 0.f; break;
        default:
          if (u < 2.5f) { P.arms = Arms::Hang; P.mouth = 0.f; P.lean = 0.04f * std::sin(time * 3.f); }
          break;
      }
    }
  }
  if (p.tauntT > 0) { P.arms = Arms::Up; P.mouth = 0.8f; P.roll = std::sin(time * 14.f) * 0.2f; }
  if (p.sprayT > 0) P.arms = Arms::Spray;
  if (p.swing > 0) { P.arms = Arms::Slap; P.armPh = p.swing * 8.f; }
  P.hasLook = true;
  P.lookWorld = game.tr.pos + V3{0, 2.5f, 0};
  const Player& other = game.pl[1 - idx];
  if (other.joined && distXZ(other.pos, p.pos) < 9.f) P.lookWorld = other.pos + V3{0, 1.5f, 0};
  if (p.held >= 0 && p.held < (int)game.items.size()) P.lookWorld = game.items[p.held].pos;
  if (p.flinch > 0.4f) P.mouth = 0.9f;
  if (p.st == PState::Walk && game.pullingBig(p)) {   // heave! feet dug in, whole body stretched, red in the face
    const float pr = sat(game.up.things[game.up.thing[idx]].prog);
    P.arms = Arms::Tug; P.armPh = time * 9.f; P.lean = -0.12f - 0.22f * std::fabs(std::sin(time * 6.5f)); P.legAmp = 0; P.knee = 1.5f; P.mouth = 0.5f + 0.5f * pr; P.roll = std::sin(time * 19.f) * 0.05f * (1.f + pr);
    P.sy = 1.f + 0.12f * pr * std::fabs(std::sin(time * 6.5f)); P.flash = 0.12f * pr; P.lookWorld = game.up.things[game.up.thing[idx]].root + V3{0, 2.6f, 0};
  } else if (p.st == PState::Walk && game.carryingBig(p)) {   // waddling under it
    P.arms = Arms::Up; P.lean = 0.06f; P.roll = std::sin(p.walkPh) * 0.2f * std::min(1.f, spd * 2.f) - 0.08f + game.up.things[game.up.thing[idx]].wob * 0.3f; P.knee = 1.5f; P.legAmp = std::max(P.legAmp, spd * 1.3f); P.sy *= 0.93f; P.sx *= 1.05f; P.mouth = 0.35f;
  }
  else if (p.st == PState::Walk && farmCarry(game, p)) { P.arms = Arms::Up; P.mouth = 0.35f; if (farmCarry(game, p) == 2) { P.roll = std::sin(p.walkPh) * 0.16f * std::min(1.f, spd * 2.f); P.knee = 1.5f; P.sy *= 0.94f; P.sx *= 1.05f; } }
  switch (p.st) {
    case PState::Dive: P.lean = 1.25f; P.arms = Arms::Up; P.legAmp = 0.f; P.knee = 0.2f; P.mouth = 0.5f; P.sy = 1.15f; break;
    case PState::Tumble: {
      if (p.stT > 0.5f) {   // flat out and limp: arms flopped wide, legs slack with the odd twitch, breathing, stars circling
        float tw = std::max(0.f, std::sin(time * 5.5f + idx * 2.f) - 0.85f) * 6.f;   // a brief twitch about once a second
        P.root = Xf::T(p.pos.x, p.pos.y + 0.28f, p.pos.z) * Xf::RY(p.visYaw) * Xf::RX(-PI_F * 0.5f + std::sin(time * 2.2f) * 0.03f);
        P.arms = Arms::Limp; P.legKick = 0.04f + 0.25f * tw; P.dizzy = 1.f; P.mouth = 0.f; P.lean = 0; P.legAmp = 0; P.sy = 1.f + std::sin(time * 3.1f) * 0.015f;
      }
      else { float u = sat(p.stT / 0.5f); P.lean = -u * 1.3f; P.arms = Arms::Spread; P.dizzy = 1.f; P.legAmp = 0.3f; P.legPh = time * 14.f; }
      break; }
    case PState::StuckBin: P.headCovered = true; P.arms = Arms::Flail; P.legKick = 1.f; P.legAmp = 0; P.lean = std::sin(time * 14.f) * 0.15f; P.roll = std::sin(time * 9.f) * 0.2f; break;
    case PState::Tug: P.arms = Arms::Tug; P.lean = -0.3f; P.legAmp = 0; P.knee = 1.4f; P.mouth = 1.f; P.roll = std::sin(time * 17.f) * 0.08f; P.armPh = time * 10.f; break;
    case PState::Burn: P.arms = Arms::Flail; P.legAmp = 1.4f; P.legPh = p.walkPh; P.mouth = 1.f; P.panic = 1.f; P.lean = 0.3f; P.soot = std::max(P.soot, 0.4f); break;
    case PState::Fly: case PState::Catapult: P.arms = Arms::Flail; P.legKick = 0.5f; P.legAmp = 0; P.lean = time * 11.f; P.mouth = 0.9f; P.root = Xf::T(p.pos.x, p.pos.y + 0.6f, p.pos.z) * Xf::RY(p.visYaw); break;
    case PState::Nap: P.root = Xf::T(p.pos.x, p.pos.y + 0.3f, p.pos.z) * Xf::RY(p.visYaw) * Xf::RX(-PI_F * 0.5f); P.blink = 1.f; P.arms = Arms::Hang; P.legAmp = 0.f; P.lean = 0; P.hasLook = false; break;
    case PState::Cab:
      if (p.seat == Seat::Step) { P.arms = Arms::Up; P.legAmp = 0; P.lean = 0.1f; P.mouth = std::fabs(game.tr.speed) > 6.f ? 0.9f : 0.f; }
      else { P.sit = 1.f; P.arms = p.seat == Seat::Driver ? Arms::Carry : (p.tauntT > 0 ? Arms::Up : Arms::Hang); P.legAmp = 0; P.lookWorld = game.tr.pos + fwdFromYaw(game.tr.yaw) * 14.f + V3{0, 1, 0}; }
      break;
    case PState::Swim: {
      const bool ride = game.plc.beach.dolphin[idx & 1].state == 2;
      const float go = sat(p.speedVis / 2.2f), bob = std::sin(time * 2.1f + idx * 1.7f) * 0.07f, sh = rig.headY;
      if (ride) { P.root = Xf::T(p.pos.x, p.pos.y + 0.12f + std::fabs(std::sin(time * 3.2f)) * 0.35f, p.pos.z) * Xf::RY(p.visYaw); P.sit = 1.f; P.arms = Arms::Up; P.mouth = 0.9f; P.smile = 1.f; P.legAmp = 0; P.lean = 0.f; break; }
      // treading water with the head out when still, stretched out in a front crawl when moving
      const float tilt = 1.25f * go;
      P.root = Xf::T(p.pos.x, p.pos.y + bob, p.pos.z) * Xf::RY(p.visYaw) * Xf::T(0, lerpf(-sh * 0.86f, -0.34f, go), -sh * 0.55f * go) * Xf::RX(tilt) * Xf::RZ(std::sin(p.walkPh * 1.0f) * 0.22f * go);
      P.lean = -0.25f * go; P.legAmp = go > 0.3f ? 0.35f : 0.5f; P.legPh = time * (go > 0.3f ? 16.f : 5.f); P.knee = 0.6f;
      P.arms = p.swing > 0 ? Arms::Slap : go > 0.25f ? Arms::Swim : Arms::Spread; P.armPh = go > 0.25f && p.swing <= 0 ? p.walkPh : time * 2.f;
      P.mouth = p.tauntT > 0 ? 0.9f : 0.25f + 0.2f * std::sin(time * 3.f); P.roll = 0; P.shadowScale = 0.f;
      break; }
    default: break;
  }
  if (game.zg.on && p.st == PState::Walk) {      // swimming through the air: tipped forward, kicking, arms going round
    const float go = sat(p.speedVis / 3.f);
    P.root = Xf::T(p.pos.x, p.pos.y + std::sin(time * 2.1f + idx) * 0.08f, p.pos.z) * Xf::RY(p.visYaw) * Xf::T(0, 0.9f, 0) * Xf::RX(0.25f + 0.85f * go) * Xf::RZ(std::sin(p.walkPh) * 0.18f) * Xf::T(0, -0.9f, 0);
    P.lean = -0.2f * go; P.legAmp = 0.7f; P.legPh = p.walkPh * 3.f; P.knee = 0.5f; P.arms = p.swing > 0 ? Arms::Slap : (p.held >= 0 ? Arms::Carry : (go > 0.25f ? Arms::Swim : Arms::Spread)); P.armPh = p.walkPh;
    P.mouth = 0.6f; P.smile = 1.f; P.shadowScale = 0.5f;
  }
  if (p.st == PState::Walk && p.kid) { /* kid mode: a little halo-star pip drawn below */ }
  const PhoneSim& ps = game.phone;
  if (ps.hat != Hat::None) { P.hat = ps.hat; P.hatPop = sat((game.t - ps.hatT - 0.1f * idx) * 2.5f); P.hatCol = ps.hat == Hat::Moustache ? C(74, 44, 30) : kPaints[p.col % PAINT_COUNT].c; }
  if (ps.st != PhSt::Idle && ps.ak == AnchorK::Player && ps.anchor == idx) { P.phone = 1.f; P.phoneKind = phoneKindFor(ps.caller); P.sit = 0.f; if (p.st == PState::Walk) { P.legAmp = 0.3f; P.legPh = time * 10.f; } }
  updateAnim(A, P, p.pos, 1.f / 60.f, rig);
  if (p.flinch > 0.2f) A.jiggle = 1.f;
  drawBean(g_, look, P, A, time);
  if (p.st == PState::Burn) {
    for (int i = 0; i < 3; i++) drawBillboard(c, p.pos + V3{std::sin(time * 12.f + i * 2.f) * 0.3f, 0.7f + i * 0.35f, std::cos(time * 10.f + i) * 0.3f}, 0.8f - i * 0.15f, C(255, 150 - i * 30, 20), Mode::Add, 0.9f);
  }
  if (p.peel > 0) g_.add(P_BOX, Xf::T(p.pos.x, p.pos.y + 2.1f, p.pos.z) * Xf::RY(time * 3.f) * Xf::RZ(0.3f) * Xf::S(0.5f, 0.1f, 0.2f), C(255, 225, 60), Mode::Toon);
  if (p.sparkle > 0 && c.game) drawBillboard(c, p.pos + V3{std::sin(time * 9.f), 1.3f, std::cos(time * 9.f)}, 0.4f, C(255, 245, 140), Mode::Add, 0.9f);
  if (p.sink > 0.06f && p.seat == Seat::None) {   // rings of foam where the body meets the water
    for (int i = 0; i < 2; i++) { const float u = std::fmod(time * 0.8f + i * 0.5f, 1.f), r = 0.9f + 1.6f * u; g_.add(P_DISC, Xf::T(p.pos.x, 0.03f + 0.01f * i, p.pos.z) * Xf::S(r, 1, r), C(245, 252, 255), Mode::Alpha, 0.45f * (1.f - u) * sat(p.sink * 3.f)); }
  }
  // player marker above head (colour = who you are)
  if (p.st != PState::Cab || p.seat == Seat::Step) {
    Color mc = p.ctl == Ctl::Buddy ? C(120, 235, 200) : kPaints[p.col % PAINT_COUNT].c;
    float bob = std::sin(time * 4.f + idx) * 0.08f;
    float hy = (p.st == PState::Tumble && p.stT > 0.5f) ? 1.2f : rig.headY + rig.headRy + 0.55f;
    if (p.st == PState::Swim) hy = game.plc.beach.dolphin[idx & 1].state == 2 ? hy : 1.25f; else hy -= p.sink;
    g_.add(P_CONE, Xf::T(p.pos.x, p.pos.y + hy + bob, p.pos.z) * Xf::RX(PI_F) * Xf::S(0.28f, 0.4f, 0.28f), mc, Mode::Toon);
  }
}

void Scene::drawResident(DrawCtx& c, const Game& game, const Resident& r, int idx) {
  if (r.st == ResState::Home) return;
  CharAnim& A = resAnim[idx];
  Look look = lookForResident(r.kind, r.outfit + idx);
  if (game.phone.stuckRes == idx) { drawStuckInBin(c, game, look, r, A); return; }
  const Rig& rig = rigFor(g_, look);
  Pose P;
  P.root = Xf::T(r.pos.x, r.pos.y, r.pos.z) * Xf::RY(r.yaw);
  P.hasLook = true;
  const Player* near = nullptr; float bd = 1e9f;
  for (const Player& pl : game.pl) if (pl.joined) { float d = distXZ(pl.pos, r.pos); if (d < bd) { bd = d; near = &pl; } }
  P.lookWorld = near ? near->pos + V3{0, 1.5f, 0} : game.tr.pos + V3{0, 2.f, 0};
  P.arms = Arms::Hang;
  float ph = time * 1.2f + idx;
  switch (r.st) {
    case ResState::Idle:
      P.roll = std::sin(ph) * 0.04f;
      if (r.kind == ResKind::Bathrobe) { P.arms = Arms::Point; }
      if (r.kind == ResKind::Yoga) { P.legAmp = 0; P.knee = 0; P.arms = Arms::Up; P.roll = std::sin(time * 1.f + idx * 2.f) * 0.18f; }
      if (r.kind == ResKind::Griller) { P.arms = Arms::Slap; P.armPh = time * 0.8f; }
      if (r.kind == ResKind::Binocular) { P.arms = Arms::Point; P.lean = -0.05f; }
      if (r.kind == ResKind::Kite) { P.arms = Arms::Up; P.legAmp = 0.8f; P.legPh = time * 6.f; }
      break;
    case ResState::Startled: P.arms = Arms::Up; P.mouth = 1.f; P.panic = 1.f; P.sy = 1.12f; break;
    case ResState::Angry: P.arms = Arms::Slap; P.armPh = time * 2.f; P.mouth = 0.8f; P.roll = std::sin(time * 12.f) * 0.1f; P.lean = 0.2f; break;
    case ResState::Cheer: P.arms = Arms::Up; P.mouth = 0.6f; P.legAmp = 0.6f; P.legPh = time * 12.f; break;
    case ResState::Flee: P.legAmp = 1.3f; P.legPh = time * 20.f; P.arms = Arms::Flail; P.mouth = 1.f; P.lean = 0.3f; break;
    case ResState::Dance: P.arms = Arms::Flail; P.legAmp = 0.9f; P.legPh = time * 9.f; P.roll = std::sin(time * 9.f) * 0.15f; break;
    case ResState::Sleep: P.root = Xf::T(r.pos.x, r.pos.y + 0.1f, r.pos.z) * Xf::RY(r.yaw) * Xf::RX(-PI_F * 0.5f); P.blink = 1.f; P.hasLook = false; P.legAmp = 0; break;
    case ResState::Attack: P.arms = Arms::Slap; P.armPh = time * 1.5f; P.mouth = 0.6f; P.legAmp = 1.2f; P.legPh = time * 14.f; P.lean = 0.25f; break;
    case ResState::Chase:
      if (r.stunT > 0) { P.arms = Arms::Flail; P.legAmp = 0.9f; P.legPh = time * 9.f; P.roll = std::sin(time * 9.f) * 0.15f; P.mouth = 0.4f; P.smile = 1.f; }
      else {
        P.legAmp = 1.35f; P.legPh = time * 17.f; P.lean = 0.32f; P.mouth = 1.f; P.knee = 1.2f;
        P.arms = r.armT > 0 ? Arms::Throw : Arms::Fist; P.armPh = time * 11.f;
        if (r.armT > 0) P.armAmp = 1.f - sat(r.armT / 0.55f);
        P.sy = 1.f + 0.04f * std::sin(time * 17.f * 2.f);
      }
      break;
    case ResState::Tug: P.arms = Arms::Tug; P.lean = -0.38f; P.legAmp = 0; P.knee = 1.4f; P.mouth = 1.f; P.roll = std::sin(time * 17.f) * 0.09f; P.armPh = time * 10.f; break;
    case ResState::Tickle: {   // both feet on the ground, poking a feather duster at the truck (jogging along if it drives off)
      const bool jog = std::fabs(game.tr.speed) > 0.5f;
      P.arms = Arms::Point; P.lean = 0.14f; P.smile = 1.f; P.mouth = 0.6f; P.hasLook = false; P.roll = std::sin(time * 13.f) * 0.06f;
      P.legAmp = jog ? 1.2f : 0.f; if (jog) P.legPh = time * 16.f; break;
    }
    case ResState::Ride: P.arms = Arms::Slap; P.armPh = time * 7.f; P.mouth = 1.f; P.lean = -0.1f; P.legAmp = 0; P.knee = 1.5f; P.roll = std::sin(time * 7.f) * 0.1f; break;
    case ResState::Hug: P.arms = Arms::Spread; P.smile = 1.f; P.mouth = 0.f; P.roll = std::sin(time * 6.f) * 0.06f; P.legAmp = 0.f; break;
    case ResState::Grumble: P.legAmp = 0.8f; P.legPh = time * 8.f; P.arms = Arms::Hang; P.lean = 0.1f; P.mouth = 0.f; break;
    default: break;
  }
  P.anger = r.st == ResState::Hug ? 0.f : std::min(3.f, r.rage);
  if (r.st == ResState::Idle || r.st == ResState::Startled || r.st == ResState::Angry) {
    if (r.rage >= 2.f) { P.arms = Arms::Fist; P.armPh = time * 9.f; P.lean = 0.12f; P.mouth = std::max(P.mouth, 0.5f); }
    else if (r.rage >= 1.f) { P.arms = Arms::Hang; P.lean = 0.06f; if (r.kind == ResKind::Yoga) { P.legAmp = 0.f; } }
  }
  if (r.fallen > 0) { P.root = Xf::T(r.pos.x, r.pos.y + 0.25f, r.pos.z) * Xf::RY(r.yaw) * Xf::RX(-PI_F * 0.5f); P.dizzy = 1.f; P.legAmp = 0; }
  const PhoneSim& ps = game.phone;
  if (ps.hat != Hat::None) { P.hat = ps.hat; P.hatPop = sat((game.t - ps.hatT - 0.07f * (idx % 7)) * 2.5f); P.hatCol = ps.hat == Hat::Moustache ? C(60 + idx * 37 % 90, 40 + idx * 23 % 50, 30) : kPaints[(idx * 3 + 1) % PAINT_COUNT].c; }
  if (ps.st != PhSt::Idle && ps.ak == AnchorK::Resident && ps.anchor == idx) { P.phone = 1.f; P.phoneKind = phoneKindFor(ps.caller); P.phoneCol = C(235, 70, 110); P.roll = -0.06f + std::sin(time * 30.f) * 0.03f; P.legAmp = 0.3f; P.legPh = time * 10.f; P.arms = Arms::Hang; }
  updateAnim(A, P, r.pos, 1.f / 60.f, rig);
  drawBean(g_, look, P, A, time);
  Xf rf = P.root;
  M m{g_, rf, 0, Mode::Soft};
  if (r.mob && r.st != ResState::Hug && r.st != ResState::Tickle && r.st != ResState::Ride && r.rage >= 1.2f) {
    // a tiny protest sign on a stick and a feather duster
    float wob = std::sin(time * 9.f + idx) * 0.12f;
    m.cyl(-0.42f, 1.5f, 0.28f, 0.035f, 0.9f, 0.035f, C(150, 110, 70), 0.f, wob);
    m.rbox(-0.42f, 2.15f, 0.28f, 0.7f, 0.5f, 0.06f, 0.03f, C(255, 250, 235), 0.f, 0.f, wob);
    m.box(-0.42f, 2.15f, 0.32f, 0.45f, 0.07f, 0.02f, C(220, 40, 40), 0.f, 0.f, wob);
    m.sph(-0.42f, 2.22f, 0.33f, 0.07f, C(220, 40, 40));
    // a feather duster (the mob's weapon of choice: it only tickles)
    m.cyl(0.45f, 1.0f, 0.3f, 0.03f, 0.8f, 0.03f, C(200, 150, 90), 0.2f, 0.f);
    m.sph(0.45f, 1.85f, 0.35f, 0.17f, 0.22f, 0.17f, C(255, 120, 190));
    m.sph(0.45f, 1.98f, 0.35f, 0.12f, 0.14f, 0.12f, C(255, 215, 90));
  }
  if (r.st == ResState::Tickle) {
    // a long feather duster reaching up to the hopper, wiggling
    const float tilt = 0.9f, wig = std::sin(time * 21.f + idx) * 0.3f, len = 1.2f;
    const float cx = 0.3f, cy = 1.52f, cz = 0.7f;
    const V3 up{-std::sin(wig), std::cos(wig) * std::cos(tilt), std::cos(wig) * std::sin(tilt)};
    const V3 tip{cx + up.x * len * 0.5f, cy + up.y * len * 0.5f, cz + up.z * len * 0.5f};
    m.cyl(cx, cy, cz, 0.05f, len, 0.05f, C(200, 150, 90), tilt, wig);
    m.sph(tip.x, tip.y, tip.z, 0.3f, C(255, 120, 190));
    m.sph(tip.x + up.x * 0.17f, tip.y + up.y * 0.17f, tip.z + up.z * 0.17f, 0.23f, C(255, 215, 90));
    m.sph(tip.x + up.x * 0.3f, tip.y + up.y * 0.3f, tip.z + up.z * 0.3f, 0.15f, C(130, 220, 255));
  }
  if (r.st == ResState::Chase || r.st == ResState::Tug || (r.rage >= 2.f && r.st == ResState::Idle)) {
    // fluffy pink slippers (for throwing, very softly)
    m.sph(-0.13f, 0.06f, 0.09f, 0.16f, 0.1f, 0.26f, C(255, 150, 190));
    m.sph(0.13f, 0.06f, 0.09f, 0.16f, 0.1f, 0.26f, C(255, 150, 190));
  }
  switch (r.kind) {
    case ResKind::Bathrobe: m.cyl(0.3f, 0.95f, 0.45f, 0.14f, 0.14f, 0.14f, C(250, 250, 250)); m.cyl(0.3f, 0.98f, 0.45f, 0.11f, 0.02f, 0.11f, C(110, 70, 40)); break;
    case ResKind::GnomeFan: { Item gi; gi.alive = true; gi.id = ItemId::Gnome; gi.pos = r.pos + fwdFromYaw(r.yaw) * 0.45f + V3{0, 0.55f, 0}; gi.yaw = r.yaw + PI_F; gi.scale = 0.9f; drawItem(c, gi, 9000 + idx); break; }
    case ResKind::Griller: m.box(0.4f, 1.1f, 0.5f, 0.06f, 0.06f, 0.5f, C(200, 200, 210)); m.box(0.4f, 1.1f, 0.78f, 0.2f, 0.03f, 0.2f, C(200, 200, 210)); break;
    case ResKind::Binocular: m.box(0, 1.3f, 0.35f, 0.3f, 0.12f, 0.12f, C(40, 40, 50)); m.cyl(-0.1f, 1.3f, 0.45f, 0.1f, 0.12f, 0.1f, C(30, 30, 35), PI_F * 0.5f, 0); m.cyl(0.1f, 1.3f, 0.45f, 0.1f, 0.12f, 0.1f, C(30, 30, 35), PI_F * 0.5f, 0); break;
    case ResKind::Grandma: m.box(0.45f, 0.55f, 0.1f, 0.4f, 0.32f, 0.2f, C(235, 70, 140)); m.tor(0.45f, 0.78f, 0.1f, 0.26f, 0.2f, 0.12f, C(200, 160, 60), PI_F * 0.5f, 0); break;
    case ResKind::Kite: {
      V3 kp = r.pos + V3{std::sin(time * 1.3f) * 2.f, (mood(shift).place == Place::Snow ? 12.f : 7.f) + std::sin(time * 2.f) * 0.6f, 3.f};   // over the tall chalet roofs in the snow
      g_.add(P_BOX, Xf::T(kp) * Xf::RY(r.yaw) * Xf::RZ(0.8f + std::sin(time * 2.f) * 0.3f) * Xf::S(1.2f, 1.6f, 0.04f), C(255, 90, 90), Mode::Toon);
      g_.add(P_BOX, Xf::T(kp) * Xf::RY(r.yaw) * Xf::RZ(0.8f + std::sin(time * 2.f) * 0.3f) * Xf::S(0.12f, 1.6f, 0.06f), C(255, 235, 80), Mode::Toon);
      V3 hand = r.pos + V3{0, 1.2f, 0};
      for (int i = 1; i < 9; i++) { V3 q = Vector3Lerp(hand, kp, i / 9.f); q.y -= std::sin(i / 9.f * PI_F) * 0.8f; g_.add(P_SPHERE, Xf::T(q) * Xf::S(0.05f), C(250, 250, 250), Mode::Toon); }
      break; }
    default: break;
  }
  if (r.kind == ResKind::Griller || r.kind == ResKind::Bathrobe || r.st == ResState::Startled) (void)0;
}

// ---------------------------------------------------------------- sky
void Scene::drawSky(const Game& game, const Camera3D& cam, DrawCtx& c) {
  const Mood& m = mood(shift);
  (void)game;
  V3 cp = cam.position;
  // hills and skyline: far to near, glued to the camera so the horizon is never a hard line
  for (int h : geo.hills) g_.add(h, Xf::T(cp.x, 0.f, cp.z), C(255, 255, 255), Mode::SkyV);
  // stylised cumulus: flat-bottomed puffs, lit from above, drifting slowly
  int n = m.night ? 10 : 14;
  for (int i = 0; i < n; i++) {
    float a = i * 2.399f + time * 0.006f * (1.f + m.wind * 3.f);
    float r = 360.f + (i % 4) * 55.f;
    float hy = 105.f + (i % 5) * 16.f;
    V3 base = cp + V3{std::cos(a) * r, hy, std::sin(a) * r};
    Color cc = m.night ? C(70, 72, 118) : (m.autumn ? C(255, 226, 196) : C(255, 255, 255));
    float sz = 1.f + 0.5f * (i % 3);
    int puffs = 5 + (i % 3);
    for (int k = 0; k < puffs; k++) {
      float f = (k - (puffs - 1) * 0.5f);
      float rad = (26.f - std::fabs(f) * 5.f) * sz;
      V3 pp = base + V3{f * 24.f * sz * std::sin(a + 1.57f), std::sin(k * 1.3f + i) * 4.f * sz + rad * 0.2f, f * 24.f * sz * -std::cos(a + 1.57f)};
      g_.add(P_SPHERE, Xf::T(pp) * Xf::S(rad * 2.f, rad * 1.5f, rad * 2.f), cc, Mode::Sky, 0.f);
    }
    g_.add(P_DISC, Xf::T(base + V3{0, -2.f * sz, 0}) * Xf::S(130.f * sz, 1.f, 70.f * sz), mulc(cc, 0.8f), Mode::Sky, 0.f);
  }
  // sun / moon with a soft halo
  V3 sd = Vector3Normalize(g_.light.sunDir);
  V3 sp = cp + sd * 700.f;
  Color sc2 = m.night ? C(235, 240, 255) : (m.autumn ? C(255, 205, 120) : C(255, 248, 205));
  g_.add(P_SPHERE, Xf::T(sp) * Xf::S(m.night ? 46.f : 60.f), mulc(sc2, 1.0f), Mode::Sky, 1.f);
  drawBillboard(c, sp, 360.f, m.night ? C(130, 150, 255) : (m.autumn ? C(255, 190, 110) : C(255, 235, 170)), Mode::Add, m.night ? 0.22f : 0.3f);
  drawBillboard(c, sp, 150.f, m.night ? C(190, 200, 255) : C(255, 245, 210), Mode::Add, 0.4f);
}


// the twelve lights that matter most to this view: fire and explosions first, then headlights, then lamps and lit windows
void Scene::collectLights(const Game& game, DrawCtx& c, int viewPlayer) {
  Light& L = g_.light;
  L.lamps.clear();
  const Mood& m = mood(shift);
  V3 focus = game.pl[std::clamp(viewPlayer, 0, 1)].pos;
  if (game.mini.on()) focus = miniWorld(game, game.mini.r[std::clamp(viewPlayer, 0, 1)], 1.f);
  struct Cand { float score; PointLight pl; };
  std::vector<Cand> cs;
  auto add = [&](V3 pos, float radius, V3 col, float prio) { float d = distXZ(pos, focus); if (d < radius + 55.f) cs.push_back({d - prio, PointLight{pos, radius, col}}); };
  float fl = 0.85f + 0.15f * std::sin(time * 17.f) * std::sin(time * 9.f);
  for (const Item& it : game.items) if (it.alive && it.fire > 0.1f) add(it.pos + V3{0, 0.8f, 0}, 7.f + it.fire * 2.f, V3{1.35f, 0.62f, 0.2f} * (fl * std::min(1.f, it.fire + 0.3f)), 400.f);
  if (game.tr.fire > 0.15f) add(game.tr.pos + V3{0, 2.6f, 0}, 11.f + game.tr.fire * 5.f, V3{1.5f, 0.68f, 0.22f} * fl, 500.f);
  if (game.tr.exploded) { float u = std::max(0.f, 1.f - game.tr.explodeT * 0.8f); add(game.tr.pos + V3{0, 3.f, 0}, 24.f, V3{2.0f, 1.05f, 0.4f} * u, 900.f); }
  if (m.night) {
    Xf root = Xf::T(game.tr.pos) * Xf::RY(game.tr.yaw);
    for (int s2 = -1; s2 <= 1; s2 += 2) add(root.apply(V3{s2 * 0.9f, 1.3f, 6.5f}), 14.f, V3{0.95f, 0.88f, 0.62f}, 300.f);
    for (const UpThing& u : game.up.things) if (V3 at; uprootLampPos(game, u, at)) add(at, 13.f, V3{1.25f, 0.95f, 0.55f} * (0.85f + 0.15f * std::sin(time * 31.f)), 8.f);
    for (const Prop& p : game.world.props) if (!p.gone && p.kind == PropKind::Lamp && distXZ(p.pos, focus) < 70.f) add((Xf::T(p.pos) * Xf::RY(p.yaw)).apply(V3{1.05f, 4.0f, 0}), 15.f, V3{1.25f, 0.95f, 0.55f}, 0.f);
    for (size_t i = 0; i < game.world.lots.size(); i++) {
      const Lot& l = game.world.lots[i];
      if (l.gone == 2 || distXZ(l.center, focus) > 60.f) continue;
      Xf hb = Xf::T(l.center) * Xf::RY(l.yaw);
      add(hb.apply(V3{1.15f, 2.2f, l.hd + 0.8f}), 8.f, V3{1.3f, 0.95f, 0.5f}, 6.f);
      if ((int)i % 3 != 0) add(hb.apply(V3{-l.hw * 0.62f, 2.4f, l.hd + 2.2f}), 9.f, V3{1.1f, 0.78f, 0.38f}, 0.f);
    }
  }
  // the place's own lights (neon, lanterns, the tram's headlights, ...): pos, radius, colour, priority (higher wins a slot)
  placeLights(game, focus, time, [&](V3 pos, float radius, V3 col, float prio) { add(pos, radius, col, prio); });
  std::sort(cs.begin(), cs.end(), [](const Cand& a, const Cand& b) { return a.score < b.score; });
  for (size_t i = 0; i < cs.size() && i < 12; i++) L.lamps.push_back(cs[i].pl);
  (void)c;
}

// ---------------------------------------------------------------- the world
void Scene::render(const Game& game, const Target& t, const Camera3D& cam, int viewPlayer) {
  double tStart = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const Mood& m = mood(shift);
  g_.light.time = time;
  g_.light.flash = std::max(game.lightning, 0.f) * 0.6f;
  g_.clearBatches();
  g_.setCull(cam, t.w, t.h);
  {
    const Player& vp = game.pl[std::clamp(viewPlayer, 0, 1)];
    bool inCab = vp.st == PState::Cab && vp.seat != Seat::None;
    g_.fadeFocus = inCab ? game.tr.pos + V3{0, 2.2f, 0} + fwdFromYaw(game.tr.yaw) * 2.4f : vp.pos + V3{0, 1.1f, 0};
    g_.fadeRadius = inCab ? 2.2f : 1.6f;
    if (game.mini.on()) { g_.fadeFocus = miniWorld(game, game.mini.r[std::clamp(viewPlayer, 0, 1)], game.mini.alpha) + V3{0, 1.1f, 0}; g_.fadeRadius = game.mini.race() && !game.mini.r[std::clamp(viewPlayer, 0, 1)].done ? 1.1f : 0.f; }
    if (const ViewCam& sc = cams[viewPlayer]; sc.show > 0.4f) { g_.fadeFocus = sc.showAt + V3{0, 1.8f, 0}; g_.fadeRadius = 0.f; }   // a phone decision is being shown: nothing dissolves
    // trees and bushes standing between the lens and the player fade out entirely (not just a patch around the sight line)
    g_.nFadeSpheres = 0;
    V3 ab = g_.fadeFocus - cam.position; float L2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z, L = std::sqrt(std::max(L2, 1e-4f));
    struct Cand { float d; V3 c; float r; };
    Cand cands[8]; int nc = 0;
    if (g_.fadeRadius > 0.f) for (const Prop& p : game.world.props) {
      if (p.gone) continue;
      V3 ctr; float r;
      switch (p.kind) {
        case PropKind::Tree: ctr = V3{p.pos.x, 3.8f * p.scale, p.pos.z}; r = 3.2f * p.scale; break;
        case PropKind::Pine: ctr = V3{p.pos.x, 3.7f * p.scale, p.pos.z}; r = 4.0f * p.scale; break;
        case PropKind::SnowPine: ctr = V3{p.pos.x, 3.7f * p.scale, p.pos.z}; r = 4.0f * p.scale; break;
        case PropKind::Bush: ctr = V3{p.pos.x, 0.7f * p.scale, p.pos.z}; r = 1.9f * p.scale; break;
        default: continue;
      }
      if (std::fabs(ctr.x - cam.position.x) > 40.f || std::fabs(ctr.z - cam.position.z) > 40.f) continue;
      V3 q = ctr - cam.position; float t = (q.x * ab.x + q.y * ab.y + q.z * ab.z) / L;
      if (t < 0.5f || t > L - 0.6f) continue;           // behind the lens, or behind/under the player
      V3 foot = cam.position + ab * (t / L); V3 dv = ctr - foot; float d = std::sqrt(dv.x * dv.x + dv.y * dv.y + dv.z * dv.z);
      if (d > r + 1.1f) continue;                        // clear of the sight line
      float dp = std::sqrt((ctr.x - g_.fadeFocus.x) * (ctr.x - g_.fadeFocus.x) + (ctr.z - g_.fadeFocus.z) * (ctr.z - g_.fadeFocus.z));
      if (dp < r * 0.5f && p.kind != PropKind::Tree && p.kind != PropKind::Pine) continue;   // standing inside a bush: leave it be; a tree crown overhead fades
      if (nc < 8) cands[nc++] = Cand{d - r, ctr, r};
    }
    for (int i = 0; i < nc; i++) { g_.fadeSpheres[i][0] = cands[i].c.x; g_.fadeSpheres[i][1] = cands[i].c.y; g_.fadeSpheres[i][2] = cands[i].c.z; g_.fadeSpheres[i][3] = cands[i].r; }
    g_.nFadeSpheres = nc;
  }
  DrawCtx c{g_, time, game.windX, game.windZ, m.night, cam.position, {}, {}, {}, &game};
  c.camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  c.camRight = Vector3Normalize(Vector3CrossProduct(c.camFwd, cam.up));
  c.camUp = Vector3CrossProduct(c.camRight, c.camFwd);
  V3 cp = cam.position;
  static const char* hide = std::getenv("CC_HIDE");
  auto hid = [&](const char* k) { return hide && std::strstr(hide, k); };
  const bool mini = game.mini.on();
  if (!hid("ground")) drawGround(c, geo, m);
  if (!hid("sky")) drawSky(game, cam, c);
  if (!hid("ground")) { drawLawnDetail(c, game.world, m, g_.quality.tufts); drawStreetDetail(c, game.world, m); }
  // houses and props
  if (!hid("houses")) for (size_t i = 0; i < game.world.lots.size(); i++) { const Lot& l = game.world.lots[i]; if (!l.gone && distXZ(l.center, cp) < 100.f) { wonderHouse(c, game, (int)i, true); { Floating up(c, game, 1000u + (uint32_t)i, l.center, 0.5f, 1.6f, 0.035f, std::max(l.hw, l.hd) * 2.f); drawHouse(c, l, (int)i, m); } wonderHouse(c, game, (int)i, false); } }
  if (!hid("props")) for (const Prop& p : game.world.props) { if (p.gone || (mini && miniHides(game, p.pos))) continue; float d = distXZ(p.pos, cp); if (d < (p.kind == PropKind::DumpHill || p.kind == PropKind::Gate ? 220.f : 85.f)) { secWiggle(c, game, p, true); wonderProp(c, game, p, true); { const bool fixed = p.kind == PropKind::DumpHill || p.kind == PropKind::Gate || p.kind == PropKind::Puddle || p.kind == PropKind::Pier;
          const bool tall = p.kind == PropKind::Tree || p.kind == PropKind::Pine || p.kind == PropKind::SnowPine || p.kind == PropKind::Palm || p.kind == PropKind::Windmill || p.kind == PropKind::Silo;      // the big ones only hop: higher and they fill the picture
          Floating up(c, game, fixed ? 0u : (uint32_t)(&p - game.world.props.data()), p.pos, fixed ? 0.f : (tall ? 0.4f : 0.7f), fixed ? 0.f : (tall ? 1.4f : 4.f), fixed ? 0.f : (tall ? 0.12f : 0.4f), fixed ? 0.f : 1.4f); drawProp(c, p, m); } secWiggle(c, game, p, false); } }
  // decals
  if (!hid("decals")) for (const Decal& d : decals) {
    float a = sat(d.life / 4.f);
    (void)a;
    g_.add(P_DISC, Xf::T(d.p.x, 0.05f, d.p.z) * Xf::RY(d.yaw) * Xf::S(d.r * 2.f, 1, d.r * 1.6f), d.c, Mode::Toon);
    g_.add(P_DISC, Xf::T(d.p.x + d.r * 0.7f, 0.055f, d.p.z + d.r * 0.2f) * Xf::S(d.r * 0.7f, 1, d.r * 0.6f), mulc(d.c, 1.1f), Mode::Toon);
    g_.add(P_DISC, Xf::T(d.p.x - d.r * 0.5f, 0.055f, d.p.z - d.r * 0.6f) * Xf::S(d.r * 0.5f, 1, d.r * 0.5f), mulc(d.c, 0.9f), Mode::Toon);
  }
  // items
  if (!hid("items")) for (size_t i = 0; i < game.items.size(); i++) {
    const Item& it = game.items[i];
    if (!it.alive || distXZ(it.pos, cp) > 85.f || (mini && (it.st == IState::Held || miniHides(game, it.pos)))) continue;
    drawItem(c, it, (int)i);
    // precious things (a house's pride and joy) sparkle and carry a little heart: take them and the neighbours get cross
    if (it.owned && it.lot >= 0 && !it.junk && isPrecious(it.id) && it.st != IState::Held && distXZ(it.pos, cp) < 40.f && !it.pTaken)
      drawPreciousMarker(c, it.pos, itemDef(it.id).h * it.scale, (float)i);
  }
  // truck
  if (!hid("truck") && !game.mini.race()) { Floating up(c, game, 5000u, game.tr.pos, 0.9f, 1.5f, 0.06f, 7.f); drawTruck(c, game, game.tr); }
  drawEffects(c, game);
  // crew, residents, actors
  drawGadgets(c, game);
  if (mini) drawMini(c, game);      // the crew is busy: nobody stands in the street
  if (!hid("players") && !mini) for (int i = 0; i < 2; i++) drawPlayer(c, game, game.pl[i], i);
  for (size_t i = 0; i < game.res.size(); i++) if (distXZ(game.res[i].pos, cp) < 75.f && !(mini && miniHides(game, game.res[i].pos))) { Floating up(c, game, 7000u + (uint32_t)i, game.res[i].pos + V3{0, 1.f, 0}, 0.8f, 3.5f, 0.55f, 1.2f); drawResident(c, game, game.res[i], (int)i); }
  for (const Proj& pj : game.projs) {
    if (!pj.alive || distXZ(pj.pos, cp) > 80.f) continue;
    if (pj.k == PKind::Slipper) {
      Xf x = Xf::T(pj.pos) * Xf::RY(pj.ang * 0.5f) * Xf::RZ(pj.ang);
      g_.add(P_SPHERE, x * Xf::S(0.34f, 0.12f, 0.2f), C(255, 140, 185), Mode::Toon);
      g_.add(P_SPHERE, x * Xf::T(0.08f, 0.07f, 0) * Xf::S(0.2f, 0.1f, 0.15f), C(255, 215, 230), Mode::Toon);
      g_.add(P_SPHERE, x * Xf::T(-0.08f, 0.06f, 0) * Xf::S(0.2f, 0.08f, 0.14f), C(120, 60, 90), Mode::Toon);
    } else if (pj.k == PKind::Sponge) {
      Xf x = Xf::T(pj.pos) * Xf::RY(0.6f) * Xf::RX(pj.ang);
      g_.add(P_BOX, x * Xf::S(0.42f, 0.2f, 0.28f), C(250, 220, 70), Mode::Toon);
      g_.add(P_BOX, x * Xf::T(0, 0.11f, 0) * Xf::S(0.42f, 0.05f, 0.28f), C(80, 170, 90), Mode::Toon);
      g_.add(P_SPHERE, x * Xf::T(0.12f, -0.12f, 0.1f) * Xf::S(0.08f), C(170, 220, 255), Mode::Soft, 0.f);
    } else if (pj.k == PKind::Pancake) {
      Xf x = Xf::T(pj.pos) * Xf::RY(pj.ang * 0.4f) * Xf::RX(pj.ang * 0.7f);
      g_.add(P_CYL, x * Xf::S(0.5f, 0.07f, 0.5f), C(236, 188, 106), Mode::Toon);
      g_.add(P_BOX, x * Xf::T(0, 0.06f, 0) * Xf::S(0.14f, 0.05f, 0.14f), C(255, 235, 120), Mode::Toon);
    } else if (pj.k == PKind::Laundry) {
      Xf x = Xf::T(pj.pos) * Xf::RY(pj.ang * 0.5f) * Xf::RZ(pj.ang * 0.8f);
      g_.add(P_SPHERE, x * Xf::S(0.46f, 0.12f, 0.34f), C(120, 175, 230), Mode::Toon);
      g_.add(P_BOX, x * Xf::T(0, 0.07f, 0) * Xf::S(0.46f, 0.05f, 0.08f), C(255, 255, 255), Mode::Toon);
      g_.add(P_SPHERE, x * Xf::T(0.18f, -0.1f, 0.05f) * Xf::S(0.07f, 0.12f, 0.07f), C(150, 205, 255), Mode::Soft, 0.f);
    } else if (pj.k == PKind::Balloon) {
      Xf x = Xf::T(pj.pos) * Xf::RX(pj.ang * 0.3f);
      g_.add(P_SPHERE, x * Xf::S(0.3f, 0.34f, 0.3f), C(110, 190, 255), Mode::Soft, 0.f);
      g_.add(P_SPHERE, x * Xf::T(-0.08f, 0.1f, 0.2f) * Xf::S(0.07f), C(240, 250, 255), Mode::Toon);
      g_.add(P_SPHERE, x * Xf::T(0, -0.34f, 0) * Xf::S(0.06f), C(255, 90, 120), Mode::Toon);
    } else {
      g_.add(P_SPHERE, Xf::T(pj.pos) * Xf::S(0.3f, 0.3f, 0.5f), C(150, 205, 255), Mode::Soft, 0.f);
    }
  }
  if (game.phone.any || game.phone.st != PhSt::Idle) { drawPhoneExtras(c, game, exAnim); drawPhoneWorld(c, game); }
  drawChaosProps(c, game);
  drawGoalsProps(c, game);
  drawUprooted(c, game, m);
  drawSecrets(c, game, m);
  drawWonders(c, game, m);
  drawPlaceWorld(c, game, m);
  drawZeroG(c, game);
  if (!hid("actors")) for (size_t i = 0; i < game.actors.size(); i++) { const Actor& a = game.actors[i]; if (!a.alive || (mini && miniHides(game, a.pos))) continue; Floating up(c, game, 9000u + (uint32_t)i, a.pos + V3{0, 0.6f, 0}, 0.8f, 3.f, 0.55f, 1.f); drawActor(c, a); }
  // particles
  if (!hid("parts")) for (const Particle& p : parts) {
    float u = 1.f - p.life / p.max;
    float s = lerpf(p.s0, p.s1, u);
    float a = p.alpha * (u < 0.1f ? u / 0.1f : 1.f) * (u > 0.55f ? 1.f - (u - 0.55f) / 0.45f : 1.f);
    if (p.kind == (int)FxKind::Boom || p.kind == (int)FxKind::Ring) a = p.alpha * (1.f - u);
    if (p.flutter < 0) {   // solid fireball blob: glossy emissive sphere that swells, cools from yellow to red and shrinks away
      float sz = s * (u < 0.65f ? 1.f : 1.f - (u - 0.65f) / 0.35f);
      Color hot = u < 0.35f ? mixcol(C(255, 245, 170), p.c, u / 0.35f) : mixcol(p.c, C(190, 40, 20), (u - 0.35f) / 0.65f);
      // three nested glowing shells (rim, flame body, white-hot core) lit from below, so the blob reads as a billowing flame
      // and not as a flat disc with a hard outline; the core sits towards the camera so the fire looks round
      V3 tc = c.cam - p.p; { float tl = std::sqrt(tc.x * tc.x + tc.y * tc.y + tc.z * tc.z); if (tl > 1e-4f) tc = tc * (1.f / tl); }
      Color mid = mixcol(hot, C(255, 205, 70), 0.55f), core = mixcol(hot, C(255, 238, 150), 0.8f);
      g_.add(P_SPHERE, Xf::T(p.p) * Xf::S(sz * 1.12f, sz * 1.04f, sz * 1.12f), mulc(hot, 0.82f), Mode::Soft, exOf(0, MAT_EMIT));
      g_.add(P_SPHERE, Xf::T(p.p + tc * (sz * 0.16f) + V3{0, sz * 0.05f, 0}) * Xf::S(sz * 0.78f), mid, Mode::Soft, exOf(0, MAT_EMIT));
      g_.add(P_SPHERE, Xf::T(p.p + tc * (sz * 0.36f) + V3{0, sz * 0.12f, 0}) * Xf::S(sz * 0.34f), core, Mode::Soft, exOf(0, MAT_EMIT));
      drawBillboard(c, p.p, sz * 2.3f, mulc(hot, 0.6f), Mode::Add, 0.28f * (1.f - u * 0.7f));
      continue;
    }
    drawBillboard(c, p.p, s, p.c, p.mode, a, p.rot);
  }
  // weather
  if (m.rain) {
    for (int i = 0; i < 260; i++) {
      float hx = std::fmod(i * 12.9898f * 43758.5453f, 1.f), hz = std::fmod(i * 78.233f * 12345.678f, 1.f);
      float fy = std::fmod(time * 22.f + i * 3.7f, 22.f);
      V3 p = cp + V3{(std::fabs(hx) - 0.5f) * 40.f, 14.f - fy, (std::fabs(hz) - 0.5f) * 40.f} + c.camFwd * 14.f;
      Xf x; x.x = c.camRight * 0.035f; x.y = V3{0.15f, 1.2f, 0}; x.z = c.camFwd; x.t = p;
      g_.add(P_QUAD, x, C(170, 190, 255), Mode::Add, 0.35f);
    }
  } else if (m.autumn) {
    for (int i = 0; i < 30; i++) {
      float hx = std::fmod(i * 12.9898f * 43758.5453f, 1.f), hz = std::fmod(i * 78.233f * 12345.678f, 1.f);
      float ph = time * (0.7f + (i % 5) * 0.15f) + i;
      V3 p = cp + c.camFwd * 8.f + V3{(std::fabs(hx) - 0.5f) * 36.f + std::fmod(time * 3.f + i, 36.f) - 18.f, 6.f - std::fmod(time * 1.2f + i * 0.7f, 8.f), (std::fabs(hz) - 0.5f) * 30.f};
      drawBillboard(c, p + V3{std::sin(ph * 2.f) * 0.5f, 0, 0}, 0.2f, i % 2 ? C(235, 130, 40) : C(200, 90, 40), Mode::Glow, 1.f, ph * 3.f);
    }
  }
  if (extra) extra(c);
  collectLights(game, c, viewPlayer);
  // 3D pass
  Gfx& gg = g_;
  double tb = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
  buildMs = tb - tStart; prof::cur[prof::Build] += buildMs;
  if (gg.shadowPassHook) gg.shadowPassHook(gg, cam, t);
  gg.shadowPass(game.pl[std::clamp(viewPlayer, 0, 1)].pos * 0.f + cam.target, c.camFwd, t.w, t.h);
  auto NOW = []() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
  double c0 = NOW(); prof::cur[prof::Shadow] += c0 - tb;
  BeginTextureMode(t.rt());
  double c1 = NOW();
  const Color sky = mixcol(m.skyHorizon, m.skyTop, 0.0f);
  ClearBackground(sky);
  // gradient sky (screen space, drawn before 3D)
  rlDisableDepthTest();
  DrawRectangleGradientV(0, 0, t.w, t.h / 2, m.skyTop, m.skyHorizon);
  DrawRectangleGradientV(0, t.h / 2, t.w, t.h / 2, m.skyHorizon, mixcol(m.skyHorizon, m.fog, 0.6f));
  rlEnableDepthTest();
  rlSetClipPlanes(gg.nearClip, gg.farClip);
  double c2 = NOW();
  BeginMode3D(cam);
  gg.flush(cam, t.w, t.h);
  EndMode3D();
  double c3 = NOW();
  EndTextureMode();
  gpuMark("scene");
  gg.resolve(t);
  gpuMark("resolve");
  double c4 = NOW();
  stage[0] += c1 - c0; stage[1] += c2 - c1; stage[2] += c3 - c2; stage[3] += c4 - c3; stageN++; prof::cur[prof::World] += c4 - c0;
}

void Scene::renderStage(const Target& t, const Camera3D& cam, const std::function<void(DrawCtx&)>& fn, Color skyTop, Color skyBot, const std::function<void(int, int)>& skyFx) {
  g_.light.time = time;
  g_.clearBatches();
  g_.fadeRadius = 0.f; g_.nFadeSpheres = 0;
  DrawCtx c{g_, time, 0, 0, false, cam.position, {}, {}, {}, nullptr};
  c.camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  c.camRight = Vector3Normalize(Vector3CrossProduct(c.camFwd, cam.up));
  c.camUp = Vector3CrossProduct(c.camRight, c.camFwd);
  fn(c);
  g_.shadowPass(cam.target, c.camFwd, t.w, t.h);
  BeginTextureMode(t.rt());
  ClearBackground(skyBot);
  rlDisableDepthTest();
  DrawRectangleGradientV(0, 0, t.w, t.h, skyTop, skyBot);
  if (skyFx) skyFx(t.w, t.h);      // 2D decoration that must sit behind the whole scene (sunburst rays)
  rlEnableDepthTest();
  rlSetClipPlanes(g_.nearClip, g_.farClip);
  BeginMode3D(cam);
  g_.flush(cam, t.w, t.h);
  EndMode3D();
  EndTextureMode();
  g_.resolve(t);
}

void Scene::drawCrewPreview(const Look& look, float yaw, float timeS, CharAnim& a, V3 pos, Arms arms) {
  Pose P;
  P.root = Xf::T(pos) * Xf::RY(yaw);
  P.arms = arms;
  P.hasLook = false;
  P.roll = std::sin(timeS * 1.5f) * 0.03f;
  const Rig& rig = rigFor(g_, look);
  updateAnim(a, P, pos, 1.f / 60.f, rig);
  drawBean(g_, look, P, a, timeS);
}

}  // namespace cc
