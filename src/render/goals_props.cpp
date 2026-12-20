// Drawing for the hungry dump gate (src/sim/goals.cpp): its face, the belly meter, the lamps, the giant spring boot, and the golden glow
// round the truck. One entry point, drawGoalsProps(), called once per view.
#include "render/goals_props.hpp"

namespace cc {

static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

static void drawBoot(DrawCtx& c, V3 at, float yaw, float ang, float sc) {
  M m{c.g, Xf::T(at) * Xf::RY(yaw) * Xf::RX(-ang * 0.9f) * Xf::S(sc), 0.f, Mode::Toon};
  const Color leather = C(205, 78, 52), dark = C(70, 40, 36), cream = C(255, 240, 200);
  m.rbox(0, 0.4f, 0.55f, 2.0f, 0.55f, 4.4f, 0.22f, dark);                       // sole
  m.rbox(0, 1.15f, 0.25f, 1.9f, 1.25f, 3.3f, 0.35f, leather);                   // foot
  m.sph(0, 1.0f, 2.05f, 1.05f, 0.95f, 1.0f, mulc(leather, 1.08f));              // toe cap
  m.cyl(0, 2.9f, -0.75f, 1.0f, 2.2f, 1.0f, mulc(leather, 0.92f));               // shaft
  m.cyl(0, 4.05f, -0.75f, 1.12f, 0.32f, 1.12f, cream);                          // cuff
  for (int i = 0; i < 4; i++) m.rbox(0, 1.85f, 0.9f - i * 0.5f, 1.55f, 0.1f, 0.12f, 0.04f, cream, 0, 0.5f);   // laces
  m.eyes(0, 3.1f, 0.3f, 0.34f, 0.12f, 0.f, 0.f);                                // (a tiny sign of life)
}

void drawGoalsProps(DrawCtx& c, const Game& g) {
  const Goals& G = g.goals;
  if (!G.on) return;
  const float time = c.time;
  const V3 gp = G.gatePos;
  if (distXZ(gp, c.cam) > 230.f) return;
  Xf base = Xf::T(gp.x, 0, gp.z) * Xf::RY(G.gateYaw);
  M m{c.g, base, 0.f, Mode::Toon};
  const float mood = G.gateMood;
  const bool happy = G.open || mood > 0.3f;
  const float wow = std::min(1.f, G.gateWow);
  const float pulse = G.kp == Kick::Windup ? std::sin(time * 40.f) * 0.06f : 0.f;
  // ---- the face, on a sign above the beam (it looks down the road: -z is the side the truck comes from)
  const Color skin = mixcol(C(255, 205, 60), C(255, 120, 70), sat(-mood) * 0.5f);
  const float fy = 9.4f + pulse;
  m.rbox(0, 6.9f, 0.1f, 0.6f, 2.4f, 0.5f, 0.1f, C(60, 60, 70));                 // neck post
  m.sph(0, fy, 0.5f, 6.7f, 6.4f, 2.4f, C(60, 40, 50));                         // dark rim
  m.sph(0, fy, 0.2f, 6.4f, 6.1f, 2.4f, skin);
  m.sph(-1.9f, fy - 1.0f, -0.9f, 1.1f, 0.7f, 0.6f, mixcol(skin, C(255, 120, 130), 0.5f));   // cheeks
  m.sph(1.9f, fy - 1.0f, -0.9f, 1.1f, 0.7f, 0.6f, mixcol(skin, C(255, 120, 130), 0.5f));
  // eyes follow the truck
  V3 tl = toLocal(G.kp == Kick::Fly ? g.tr.pos : g.tr.pos, V3{gp.x, 0, gp.z}, G.gateYaw);
  float tz = std::max(1.f, std::fabs(tl.z)); V3 look{clampf(tl.x / tz, -1.f, 1.f), clampf((tl.y + 6.f) / tz - 0.2f, -0.5f, 0.5f), 0};
  const float blink = std::fmod(time * 0.37f, 4.f) < 0.12f ? 0.12f : 1.f;
  for (int s = -1; s <= 1; s += 2) {
    m.sph(s * 1.15f, fy + 0.55f, -0.85f, 1.9f, 2.1f * blink, 0.9f, C(255, 255, 255));
    m.sph(s * 1.15f + look.x * 0.4f, fy + 0.55f + look.y * 0.4f, -1.45f, 0.9f, 1.0f * blink, 0.4f, C(25, 20, 40));
    // brows: slanted down towards the nose when furious, lifted and curved when delighted
    const float tilt = (-mood) * 0.55f;
    m.rbox(s * 1.25f, fy + 1.9f - mood * 0.2f, -1.2f, 2.5f, 0.5f, 0.45f, 0.18f, C(60, 40, 50), 0, 0, s * tilt);
  }
  // mouth: a frown of teeth, a smile, or a big round O after the kick
  if (wow > 0.1f) {
    m.sph(0, fy - 1.3f, -1.1f, 2.0f * wow + 0.6f, 1.7f * wow + 0.4f, 0.8f, C(60, 15, 30));
    m.sph(0, fy - 1.7f, -1.35f, 1.1f * wow, 0.6f * wow, 0.5f, C(235, 90, 110));
  } else {
    for (int i = 0; i < 9; i++) {
      float u = (i - 4) / 4.f, x = u * 2.2f;
      float y = fy - 1.4f - mood * 0.7f * (1.f - u * u);
      m.sph(x, y, -1.15f, 0.55f, C(60, 25, 40));
      if (mood < -0.2f && i > 0 && i < 8 && i % 2) m.rbox(x, y - 0.35f, -1.3f, 0.6f, 0.55f, 0.2f, 0.08f, C(255, 255, 255));   // grumpy teeth
    }
  }
  // lamps on the pillars: red until the gate is full enough
  const Color lamp = happy ? C(90, 255, 130) : C(255, 70, 60);
  for (int s = -1; s <= 1; s += 2) m.rboxm(MAT_EMIT, s * 7.5f, 5.1f, -0.2f, 0.6f, 0.5f, 0.6f, 0.2f, lamp);
  // ---- the belly meter: a glass tank beside the road with a bin on top
  {
    const float x = -10.5f; const float R = 0.95f, H = 5.6f;
    m.cyl(x, 0.25f, -1.f, R + 0.45f, 0.5f, R + 0.45f, C(60, 60, 75));
    m.cyl(x, 0.5f + H * 0.5f, -1.f, R, H, R, C(40, 50, 70));
    const float f = std::max(0.04f, G.fedFrac);
    const Color fc = G.open || G.fedFrac >= 1.f ? C(90, 235, 120) : mixcol(C(255, 90, 70), C(255, 210, 70), G.fedFrac);
    m.cyl(x, 0.5f + H * f * 0.5f, -1.f, R * 0.82f, H * f, R * 0.82f, fc);
    m.sph(x, 0.5f + H * f, -1.f, R * 0.82f, 0.25f, R * 0.82f, mulc(fc, 1.15f));
    for (int i = 1; i < 6; i++) m.rbox(x, 0.5f + H * i / 6.f, -1.9f, 0.55f, 0.1f, 0.12f, 0.04f, C(240, 240, 250));   // tick marks
    // a wheelie bin on top
    m.cyl(x, 0.5f + H + 0.8f, -1.f, 0.85f, 1.6f, 0.75f, C(70, 120, 90));
    m.rbox(x, 0.5f + H + 1.7f, -1.f, 1.9f, 0.3f, 1.7f, 0.1f, C(50, 95, 70));
    m.eyes(x, 0.5f + H + 0.95f, -1.75f, 0.28f, 0.1f, look.x * 0.3f, 0.f);
  }
  // ---- the boot on its spring
  if (G.bootExt > 0.01f && G.kp != Kick::Land) {
    V3 A = toWorld(V3{0, 4.2f, -1.6f}, V3{gp.x, 0, gp.z}, G.gateYaw);
    V3 B = (G.kp == Kick::None ? g.tr.pos : G.kFrom) + V3{0, 1.2f, 0};
    V3 d = B - A; float L = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (L > 4.f) {
      d = d * (1.f / L);
      const float reach = std::max(0.5f, L - 3.2f) * G.bootExt;
      V3 P = A + d * reach;
      const int n = 22;
      for (int i = 0; i <= n; i++) {
        float u = (float)i / n;
        V3 q = A + d * (reach * u);
        float wob = std::sin(time * 30.f + i * 1.7f) * 0.12f * (1.f - u);
        q.y += wob + 0.1f * std::sin(u * 9.f);
        c.g.add(P_SPHERE, Xf::T(q) * Xf::S(0.62f, 0.62f, 0.62f), (i % 2) ? C(200, 205, 215) : C(120, 125, 140), Mode::Toon);
      }
      c.g.add(P_CYL, between(A, P, 0.22f), C(90, 95, 110), Mode::Toon);
      drawBoot(c, P + V3{0, 0.4f, 0}, yawFromDir(d.x, d.z), G.bootAng * 1.2f, 1.15f);
    }
  }
  // ---- golden truck: a warm glow and sparkles
  if (G.golden > 0.f) {
    const float a = sat(G.golden / 1.5f) * (0.22f + 0.08f * std::sin(time * 9.f));
    c.g.add(P_SPHERE, Xf::T(g.tr.pos.x, g.tr.pos.y + 1.9f, g.tr.pos.z) * Xf::RY(g.tr.yaw) * Xf::S(2.6f, 2.5f, 4.9f), C(255, 215, 70), Mode::Soft, a);
  }
}

}  // namespace cc
