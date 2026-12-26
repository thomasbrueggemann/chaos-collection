#pragma once
// Models built from primitives: every item, the truck, houses, props, animals and actors.
#include "render/chars.hpp"
#include "sim/game.hpp"

namespace cc {

Color mulc(Color c, float f);
Color mixcol(Color a, Color b, float t);

// Local-frame primitive helper: everything is positioned relative to `base`.
struct M {
  Gfx& g; Xf base; float flash = 0; Mode mode = Mode::Toon; int mat = 0;
  float ex() const { return exOf(flash, mat); }
  M& m_(int mm) { mat = mm; return *this; }
  // base * place * turn (y, x, z) * size, without the sums that change nothing (most pieces are not turned)
  Xf at(float x, float y, float z, float yaw, float rx, float rz, float sx, float sy, float sz) const {
    Xf f = base; f.t = base.apply(V3{x, y, z});
    if (yaw != 0.f) f = f * Xf::RY(yaw);
    if (rx != 0.f) f = f * Xf::RX(rx);
    if (rz != 0.f) f = f * Xf::RZ(rz);
    f.x = f.x * sx; f.y = f.y * sy; f.z = f.z * sz; return f;
  }
  // bevelled box: `r` is the physical bevel radius in metres
  void rbox(float x, float y, float z, float sx, float sy, float sz, float r, Color c, float yaw = 0, float rx = 0, float rz = 0) {
    auto f = [&](float d) { return std::min(0.5f, r / std::max(d, 0.001f)); };
    g.add(g.rbox(f(sx), f(sy), f(sz)), at(x, y, z, yaw, rx, rz, sx, sy, sz), c, mode, ex());
  }
  void rboxm(int mm, float x, float y, float z, float sx, float sy, float sz, float r, Color c, float yaw = 0, float rx = 0, float rz = 0) { int o = mat; mat = mm; rbox(x, y, z, sx, sy, sz, r, c, yaw, rx, rz); mat = o; }
  void box(float x, float y, float z, float sx, float sy, float sz, Color c, float yaw = 0, float rx = 0, float rz = 0) { g.add(P_BOX, at(x, y, z, yaw, rx, rz, sx, sy, sz), c, mode, ex()); }
  void sph(float x, float y, float z, float sx, float sy, float sz, Color c) { g.add(P_SPHERE, at(x, y, z, 0, 0, 0, sx, sy, sz), c, mode, ex()); }
  void sph(float x, float y, float z, float s, Color c) { sph(x, y, z, s, s, s, c); }
  void sphr(float x, float y, float z, float sx, float sy, float sz, Color c, float rx, float rz) { g.add(P_SPHERE, at(x, y, z, 0, rx, rz, sx, sy, sz), c, mode, ex()); }   // turned
  void cyl(float x, float y, float z, float sx, float sy, float sz, Color c, float rx = 0, float rz = 0, float yaw = 0) { g.add(P_CYL, at(x, y, z, yaw, rx, rz, sx, sy, sz), c, mode, ex()); }
  void cone(float x, float y, float z, float sx, float sy, float sz, Color c, float rx = 0, float rz = 0) { g.add(P_CONE, at(x, y, z, 0, rx, rz, sx, sy, sz), c, mode, ex()); }
  void dome(float x, float y, float z, float sx, float sy, float sz, Color c, float rx = 0, float rz = 0) { g.add(P_DOME, at(x, y, z, 0, rx, rz, sx, sy, sz), c, mode, ex()); }
  void tor(float x, float y, float z, float sx, float sy, float sz, Color c, float rx = 0, float rz = 0) { g.add(P_TORUS, at(x, y, z, 0, rx, rz, sx, sy, sz), c, mode, ex()); }
  void prism(float x, float y, float z, float sx, float sy, float sz, Color c, float yaw = 0) { g.add(P_PRISM, at(x, y, z, yaw, 0, 0, sx, sy, sz), c, mode, ex()); }
  void wedge(float x, float y, float z, float sx, float sy, float sz, Color c, float yaw = 0) { g.add(P_WEDGE, at(x, y, z, yaw, 0, 0, sx, sy, sz), c, mode, ex()); }
  void eyes(float x, float y, float z, float r, float sp, float lx, float ly) { drawEyes(g, base * Xf::T(x, y, z), r * 1.6f, sp * 1.35f, V2{lx, ly}, V2{lx * 0.8f, ly}, 0.f, 0.3f, true, true, -1.f, 0.28f, Color{74, 62, 74, 255}, x * 3.f + y * 5.f, 0.f); }
};


// frame whose y axis runs from a to b (length-scaled) with the given thickness: hydraulics, pipes, struts
inline Xf between(V3 a, V3 b, float w) {
  V3 d{b.x - a.x, b.y - a.y, b.z - a.z};
  float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  if (len < 1e-4f) len = 1e-4f;
  V3 y{d.x / len, d.y / len, d.z / len};
  V3 up = std::fabs(y.y) > 0.9f ? V3{1, 0, 0} : V3{0, 1, 0};
  V3 x{up.y * y.z - up.z * y.y, up.z * y.x - up.x * y.z, up.x * y.y - up.y * y.x};
  float xl = std::sqrt(x.x * x.x + x.y * x.y + x.z * x.z);
  x = V3{x.x / xl, x.y / xl, x.z / xl};
  V3 z{x.y * y.z - x.z * y.y, x.z * y.x - x.x * y.z, x.x * y.y - x.y * y.x};
  Xf f;
  f.x = V3{x.x * w, x.y * w, x.z * w};
  f.y = V3{y.x * len, y.y * len, y.z * len};
  f.z = V3{z.x * w, z.y * w, z.z * w};
  f.t = V3{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f};
  return f;
}


struct StaticGeo {
  std::vector<int> ground, marks;   // mesh ids (route chunks + far ground)
  std::vector<int> hills;           // backdrop rings + skyline, far to near
  std::vector<V3> centers; std::vector<float> radii;
  bool built = false;
};
void buildStatic(Gfx& g, const World& w, const Mood& m, StaticGeo& out);

struct DrawCtx {
  Gfx& g;
  float time;
  float windX, windZ;
  bool night;
  V3 cam;
  V3 camRight, camUp, camFwd;
  const Game* game = nullptr;
  bool nobody = false;   // drawing something that is being carried off: no people on it or at its windows (nobody goes into the truck)
};

void drawItem(DrawCtx& c, const Item& it, int idx);
void drawTruck(DrawCtx& c, const Game& game, const Truck& t);
void drawHouse(DrawCtx& c, const Lot& l, int idx, const Mood& m);
void drawProp(DrawCtx& c, const Prop& p, const Mood& m);
void drawActor(DrawCtx& c, const Actor& a);
void drawGround(DrawCtx& c, const StaticGeo& s, const Mood& m);
// layered cartoon flames: emissive cones (orange, yellow, white core) that lick and wobble; blooms at night
void drawFlames(DrawCtx& c, V3 pos, float radius, float height, float intensity, float seed);
// precious things (a neighbour's gnome, tuba, ...): orbiting sparkles and a little floating heart, no text
void drawPreciousMarker(DrawCtx& c, V3 pos, float height, float seed);
void drawStreetDetail(DrawCtx& c, const World& w, const Mood& m);
void drawLawnDetail(DrawCtx& c, const World& w, const Mood& m, int maxTufts);
void drawGoose(DrawCtx& c, V3 pos, float yaw, float t, float aggro);
void drawBillboard(DrawCtx& c, V3 pos, float size, Color col, Mode mode, float alpha, float rot = 0.f);
void drawBinEyes(DrawCtx& c, const Xf& frame, float r, int seed, float time);

}  // namespace cc
