#include "render/gfx.hpp"
#include "render/shaders.hpp"
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <cstring>
#include <array>
#include <map>

namespace cc {

// ====================================================================== meshes
static V3 nrm(V3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l < 1e-6f ? V3{0, 1, 0} : V3{v.x / l, v.y / l, v.z / l}; }

static void quadFace(Mb& b, V3 p0, V3 p1, V3 p2, V3 p3, V3 n) {  // ccw seen from n
  int a = b.vert(p0, n, nrm(p0), 0, 0), c = b.vert(p1, n, nrm(p1), 1, 0), d = b.vert(p2, n, nrm(p2), 1, 1), e = b.vert(p3, n, nrm(p3), 0, 1);
  b.tri(a, c, d); b.tri(a, d, e);
}

static Mb genBox() {
  Mb b; float h = 0.5f;
  quadFace(b, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {0, 0, 1});
  quadFace(b, {h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {0, 0, -1});
  quadFace(b, {h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, {1, 0, 0});
  quadFace(b, {-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, {-1, 0, 0});
  quadFace(b, {-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, {0, 1, 0});
  quadFace(b, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0});
  return b;
}

static Mb genSphere(int seg = 28, int rings = 18, bool dome = false) {
  Mb b;
  int r1 = dome ? rings / 2 : rings;
  for (int i = 0; i <= r1; i++) {
    float v = (float)i / rings, th = v * PI_F;
    for (int j = 0; j <= seg; j++) {
      float u = (float)j / seg, ph = u * TAU_F;
      V3 n{std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)};
      b.vert({n.x * 0.5f, n.y * 0.5f, n.z * 0.5f}, n, n, u, v);
    }
  }
  for (int i = 0; i < r1; i++) for (int j = 0; j < seg; j++) {
    int a = i * (seg + 1) + j, c = a + seg + 1;
    b.tri(a, a + 1, c); b.tri(a + 1, c + 1, c);
  }
  if (dome) {  // flat bottom cap
    int center = b.vert({0, 0, 0}, {0, -1, 0}, {0, -1, 0}, 0.5f, 0.5f);
    int base = b.count();
    for (int j = 0; j <= seg; j++) { float ph = (float)j / seg * TAU_F; b.vert({std::cos(ph) * 0.5f, 0, std::sin(ph) * 0.5f}, {0, -1, 0}, nrm({std::cos(ph), -0.3f, std::sin(ph)}), 0, 0); }
    for (int j = 0; j < seg; j++) b.tri(center, base + j + 1, base + j);
  }
  return b;
}

static Mb genCyl(int seg = 28, float topR = 0.5f, float botR = 0.5f) {
  Mb b;
  float slope = (botR - topR);
  for (int j = 0; j <= seg; j++) {
    float u = (float)j / seg, ph = u * TAU_F, c = std::cos(ph), s = std::sin(ph);
    V3 n = nrm({c, slope * 0.5f + 0.0f, s});
    b.vert({c * topR, 0.5f, s * topR}, n, nrm({c, 0.35f, s}), u, 0);
    b.vert({c * botR, -0.5f, s * botR}, n, nrm({c, -0.35f, s}), u, 1);
  }
  for (int j = 0; j < seg; j++) { int a = j * 2; b.tri(a, a + 2, a + 1); b.tri(a + 1, a + 2, a + 3); }
  for (int cap = 0; cap < 2; cap++) {
    float y = cap ? -0.5f : 0.5f, r = cap ? botR : topR; V3 n{0, cap ? -1.f : 1.f, 0};
    if (r <= 0.0001f) continue;
    int center = b.vert({0, y, 0}, n, n, 0.5f, 0.5f);
    int base = b.count();
    for (int j = 0; j <= seg; j++) { float ph = (float)j / seg * TAU_F; b.vert({std::cos(ph) * r, y, std::sin(ph) * r}, n, nrm({std::cos(ph), n.y * 0.35f, std::sin(ph)}), 0, 0); }
    for (int j = 0; j < seg; j++) { if (cap) b.tri(center, base + j, base + j + 1); else b.tri(center, base + j + 1, base + j); }
  }
  return b;
}

static Mb genCone(int seg = 24) {
  Mb b;
  for (int j = 0; j <= seg; j++) {
    float u = (float)j / seg, ph = u * TAU_F, c = std::cos(ph), s = std::sin(ph);
    V3 n = nrm({c, 0.5f, s});
    b.vert({0, 0.5f, 0}, n, {0, 1, 0}, u, 0);
    b.vert({c * 0.5f, -0.5f, s * 0.5f}, n, nrm({c, -0.4f, s}), u, 1);
  }
  for (int j = 0; j < seg; j++) { int a = j * 2; b.tri(a, a + 3, a + 1); }
  int center = b.vert({0, -0.5f, 0}, {0, -1, 0}, {0, -1, 0}, 0.5f, 0.5f);
  int base = b.count();
  for (int j = 0; j <= seg; j++) { float ph = (float)j / seg * TAU_F; b.vert({std::cos(ph) * 0.5f, -0.5f, std::sin(ph) * 0.5f}, {0, -1, 0}, nrm({std::cos(ph), -0.4f, std::sin(ph)}), 0, 0); }
  for (int j = 0; j < seg; j++) b.tri(center, base + j, base + j + 1);
  return b;
}

static Mb genPrism() {  // roof wedge: triangle (-.5,-.5),(.5,-.5),(0,.5) in XY, extruded along Z
  Mb b; float h = 0.5f;
  V3 nl = nrm({-1, 1, 0}), nr = nrm({1, 1, 0});
  quadFace(b, {-h, -h, h}, {0, h, h}, {0, h, -h}, {-h, -h, -h}, nl);
  quadFace(b, {0, h, h}, {h, -h, h}, {h, -h, -h}, {0, h, -h}, nr);
  quadFace(b, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0});
  int a = b.vert({-h, -h, h}, {0, 0, 1}, nrm({-h, -h, h})), c = b.vert({h, -h, h}, {0, 0, 1}, nrm({h, -h, h})), d = b.vert({0, h, h}, {0, 0, 1}, {0, 1, 0});
  b.tri(a, c, d);
  a = b.vert({h, -h, -h}, {0, 0, -1}, nrm({h, -h, -h})); c = b.vert({-h, -h, -h}, {0, 0, -1}, nrm({-h, -h, -h})); d = b.vert({0, h, -h}, {0, 0, -1}, {0, 1, 0});
  b.tri(a, c, d);
  return b;
}

static Mb genWedge() {  // ramp: right triangle in YZ, rising toward +z; extruded in x
  Mb b; float h = 0.5f;
  V3 ns = nrm({0, 1, -1});
  quadFace(b, {-h, -h, -h}, {-h, h, h}, {h, h, h}, {h, -h, -h}, nrm({0, 1, -1}));
  quadFace(b, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {0, 0, 1});
  quadFace(b, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0});
  int a = b.vert({h, -h, -h}, {1, 0, 0}, {1, -1, -1}), c = b.vert({h, h, h}, {1, 0, 0}, {1, 1, 1}), d = b.vert({h, -h, h}, {1, 0, 0}, {1, -1, 1});
  b.tri(a, c, d);
  a = b.vert({-h, -h, -h}, {-1, 0, 0}, {-1, -1, -1}); c = b.vert({-h, -h, h}, {-1, 0, 0}, {-1, -1, 1}); d = b.vert({-h, h, h}, {-1, 0, 0}, {-1, 1, 1});
  b.tri(a, c, d);
  (void)ns;
  return b;
}

static Mb genDisc(int seg = 28) {
  Mb b;
  int center = b.vert({0, 0, 0}, {0, 1, 0}, {0, 1, 0}, 0.5f, 0.5f);
  for (int j = 0; j <= seg; j++) { float ph = (float)j / seg * TAU_F, c = std::cos(ph), s = std::sin(ph); b.vert({c * 0.5f, 0, s * 0.5f}, {0, 1, 0}, {c, 0.2f, s}, 0.5f + c * 0.5f, 0.5f + s * 0.5f); }
  for (int j = 0; j < seg; j++) b.tri(center, center + j + 2, center + j + 1);
  return b;
}

static Mb genQuad() {
  Mb b; float h = 0.5f;
  int a = b.vert({-h, -h, 0}, {0, 0, 1}, {-1, -1, 0}, 0, 1), c = b.vert({h, -h, 0}, {0, 0, 1}, {1, -1, 0}, 1, 1), d = b.vert({h, h, 0}, {0, 0, 1}, {1, 1, 0}, 1, 0), e = b.vert({-h, h, 0}, {0, 0, 1}, {-1, 1, 0}, 0, 0);
  b.tri(a, c, d); b.tri(a, d, e);
  b.tri(a, d, c); b.tri(a, e, d);   // double sided
  return b;
}

static Mb genTorus(float minor = 0.14f, int seg = 28, int ring = 12) {
  Mb b; float R = 0.5f - minor;
  for (int i = 0; i <= seg; i++) {
    float u = (float)i / seg * TAU_F, cu = std::cos(u), su = std::sin(u);
    for (int j = 0; j <= ring; j++) {
      float v = (float)j / ring * TAU_F, cv = std::cos(v), sv = std::sin(v);
      V3 n{cu * cv, sv, su * cv};
      b.vert({cu * (R + minor * cv), minor * sv, su * (R + minor * cv)}, n, n, (float)i / seg, (float)j / ring);
    }
  }
  for (int i = 0; i < seg; i++) for (int j = 0; j < ring; j++) { int a = i * (ring + 1) + j, c = a + ring + 1; b.tri(a, a + 1, c); b.tri(a + 1, c + 1, c); }
  return b;
}


// rounded box: unit cube whose edges and corners are rounded with per-axis radii (bx,by,bz in unit space), so a box
// scaled to any size can keep one physical bevel. Normals follow the ellipsoid; hull = smooth normal.
static Mb genRBox(float bx, float by, float bz, int steps = 3) {   // steps: facets from the flat side to the edge
  Mb mb; float h = 0.5f;
  float bb[3] = {bx, by, bz};
  const int N = steps * 2 + 2;
  for (int axis = 0; axis < 3; axis++) for (int sgn = -1; sgn <= 1; sgn += 2) {
    int a1 = (axis + 1) % 3, a2 = (axis + 2) % 3;
    int base = mb.count();
    auto grid = [&](int ax) { float b = bb[ax]; std::array<float, 8> g{}; for (int k = 0; k <= steps; k++) { g[(size_t)k] = -h + b * k / steps; g[(size_t)(N - 1 - k)] = h - b * k / steps; } return g; };
    auto g1 = grid(a1), g2 = grid(a2);
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
      float q[3]; q[axis] = sgn * h; q[a1] = g1[i]; q[a2] = g2[j];
      float c[3], u[3];
      float l2 = 0;
      for (int k = 0; k < 3; k++) { c[k] = std::clamp(q[k], -(h - bb[k]), h - bb[k]); u[k] = (q[k] - c[k]) / std::max(bb[k], 1e-4f); l2 += u[k] * u[k]; }
      float l = std::sqrt(l2);
      V3 n{0, 0, 0}; V3 p{0, 0, 0};
      if (l > 1e-6f) { for (int k = 0; k < 3; k++) u[k] /= l; } else { u[0] = u[1] = u[2] = 0; u[axis] = (float)sgn; }
      float pc[3], nn[3];
      for (int k = 0; k < 3; k++) { pc[k] = c[k] + u[k] * bb[k]; nn[k] = u[k] / std::max(bb[k], 1e-4f); }
      float nl = std::sqrt(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]);
      n = V3{nn[0] / nl, nn[1] / nl, nn[2] / nl}; p = V3{pc[0], pc[1], pc[2]};
      mb.vert(p, n, n, (float)i / (N - 1.f), (float)j / (N - 1.f));
    }
    float fn[3] = {0, 0, 0}; fn[axis] = (float)sgn;
    auto P = [&](int idx) { return V3{mb.v[idx * 3], mb.v[idx * 3 + 1], mb.v[idx * 3 + 2]}; };
    V3 pA = P(base), pB = P(base + N), pC = P(base + 1);
    V3 e1{pB.x - pA.x, pB.y - pA.y, pB.z - pA.z}, e2{pC.x - pA.x, pC.y - pA.y, pC.z - pA.z};
    V3 cr{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
    bool flip = cr.x * fn[0] + cr.y * fn[1] + cr.z * fn[2] < 0;
    for (int i = 0; i < N - 1; i++) for (int j = 0; j < N - 1; j++) {
      int v00 = base + i * N + j, v10 = base + (i + 1) * N + j, v01 = base + i * N + j + 1, v11 = base + (i + 1) * N + j + 1;
      if (!flip) { mb.tri(v00, v10, v11); mb.tri(v00, v11, v01); } else { mb.tri(v00, v11, v10); mb.tri(v00, v01, v11); }
    }
  }
  return mb;
}

// grass tuft: five tapered blades fanned out, y in 0..1 (wind bends by height), unit footprint ~0.5
static Mb genTuft() {
  Mb mb;
  for (int bl = 0; bl < 5; bl++) {
    float a = bl * 1.2566f + 0.3f, lean = 0.18f + 0.1f * (bl % 3);
    float len = 0.7f + 0.3f * ((bl * 7) % 5) / 4.f;
    V3 dir{std::cos(a), 0, std::sin(a)};
    V3 side{-dir.z, 0, dir.x};
    int base = mb.count();
    for (int sgm = 0; sgm <= 3; sgm++) {
      float t = sgm / 3.f;
      float wdt = 0.07f * (1.f - t * 0.92f);
      V3 c{dir.x * (0.06f + lean * t * t), t * len, dir.z * (0.06f + lean * t * t)};
      V3 n{dir.x, 0.35f, dir.z};
      mb.vert({c.x - side.x * wdt, c.y, c.z - side.z * wdt}, n, n, 0, t, t);
      mb.vert({c.x + side.x * wdt, c.y, c.z + side.z * wdt}, n, n, 1, t, t);
    }
    for (int sgm = 0; sgm < 3; sgm++) { int v0 = base + sgm * 2; mb.tri(v0, v0 + 1, v0 + 3); mb.tri(v0, v0 + 3, v0 + 2); }
  }
  return mb;
}

// ====================================================================== surface nets
Mb sdfMesh(const std::function<float(V3)>& f, V3 lo, V3 hi, float cell, float aoDist, int lods) {
  int nx = (int)std::ceil((hi.x - lo.x) / cell) + 1, ny = (int)std::ceil((hi.y - lo.y) / cell) + 1, nz = (int)std::ceil((hi.z - lo.z) / cell) + 1;
  std::vector<float> s((size_t)nx * ny * nz);
  auto at = [&](int i, int j, int k) -> float& { return s[((size_t)k * ny + j) * nx + i]; };
  auto pos = [&](int i, int j, int k) { return V3{lo.x + i * cell, lo.y + j * cell, lo.z + k * cell}; };
  for (int k = 0; k < nz; k++) for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) at(i, j, k) = f(pos(i, j, k));
  int cx = nx - 1, cy = ny - 1, cz = nz - 1;
  std::vector<int> vid((size_t)cx * cy * cz, -1);
  auto cid = [&](int i, int j, int k) -> int& { return vid[((size_t)k * cy + j) * cx + i]; };
  Mb b;
  static const int corner[8][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}};
  static const int edges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
  std::vector<V3> cellPos; std::vector<std::array<int, 3>> cellIdx;
  for (int k = 0; k < cz; k++) for (int j = 0; j < cy; j++) for (int i = 0; i < cx; i++) {
    float v[8]; int mask = 0;
    for (int c = 0; c < 8; c++) { v[c] = at(i + corner[c][0], j + corner[c][1], k + corner[c][2]); if (v[c] < 0) mask |= 1 << c; }
    if (mask == 0 || mask == 255) continue;
    V3 sum{0, 0, 0}; int cnt = 0;
    for (int e = 0; e < 12; e++) {
      int a = edges[e][0], c = edges[e][1];
      if (((mask >> a) & 1) == ((mask >> c) & 1)) continue;
      float t = v[a] / (v[a] - v[c]);
      V3 pa = pos(i + corner[a][0], j + corner[a][1], k + corner[a][2]), pc = pos(i + corner[c][0], j + corner[c][1], k + corner[c][2]);
      sum.x += pa.x + (pc.x - pa.x) * t; sum.y += pa.y + (pc.y - pa.y) * t; sum.z += pa.z + (pc.z - pa.z) * t; cnt++;
    }
    V3 p{sum.x / cnt, sum.y / cnt, sum.z / cnt};
    float e = cell * 0.5f;
    V3 g{f({p.x + e, p.y, p.z}) - f({p.x - e, p.y, p.z}), f({p.x, p.y + e, p.z}) - f({p.x, p.y - e, p.z}), f({p.x, p.y, p.z + e}) - f({p.x, p.y, p.z - e})};
    V3 n = nrm(g);
    float ao = aoDist > 0 ? clampf(f({p.x + n.x * aoDist, p.y + n.y * aoDist, p.z + n.z * aoDist}) / aoDist, 0.f, 1.f) : 1.f;
    cid(i, j, k) = b.vert(p, n, n, 0, 0, ao);
  }
  auto quad = [&](int a, int c, int d, int e, bool flip) {
    if (a < 0 || c < 0 || d < 0 || e < 0) return;
    if (!flip) { b.tri(a, d, c); b.tri(a, e, d); } else { b.tri(a, c, d); b.tri(a, d, e); }
  };
  for (int k = 1; k < nz - 1; k++) for (int j = 1; j < ny - 1; j++) for (int i = 0; i < nx - 1; i++) {   // x edges
    float a = at(i, j, k), c = at(i + 1, j, k);
    if ((a < 0) == (c < 0)) continue;
    quad(cid(i, j - 1, k - 1), cid(i, j, k - 1), cid(i, j, k), cid(i, j - 1, k), a < 0);
  }
  for (int k = 1; k < nz - 1; k++) for (int j = 0; j < ny - 1; j++) for (int i = 1; i < nx - 1; i++) {   // y edges
    float a = at(i, j, k), c = at(i, j + 1, k);
    if ((a < 0) == (c < 0)) continue;
    quad(cid(i - 1, j, k - 1), cid(i - 1, j, k), cid(i, j, k), cid(i, j, k - 1), a < 0);
  }
  for (int k = 0; k < nz - 1; k++) for (int j = 1; j < ny - 1; j++) for (int i = 1; i < nx - 1; i++) {   // z edges
    float a = at(i, j, k), c = at(i, j, k + 1);
    if ((a < 0) == (c < 0)) continue;
    quad(cid(i - 1, j - 1, k), cid(i, j - 1, k), cid(i, j, k), cid(i - 1, j, k), a < 0);
  }
  if (b.count() > 65000) { std::fprintf(stderr, "sdfMesh too big: %d verts\n", b.count()); }
  auto stray = [&](const Mb& m) {                 // measured at every corner and in the middle of every triangle
    auto P = [&](unsigned short i) { return V3{m.v[i * 3u], m.v[i * 3u + 1], m.v[i * 3u + 2]}; };
    float err = 0.f;
    for (int i = 0; i < m.count(); i++) err = std::max(err, std::fabs(f(P((unsigned short)i))));
    for (size_t t = 0; t + 2 < m.idx.size(); t += 3) err = std::max(err, std::fabs(f((P(m.idx[t]) + P(m.idx[t + 1]) + P(m.idx[t + 2])) * (1.f / 3.f))));
    return err;
  };
  const float own = lods > 0 ? stray(b) : 0.f;     // sharp rims are a little round in every version: only what is added to that shows
  for (int k = 0; k < std::min(lods, 3); k++) {
    static const float grow[3] = {1.5f, 2.4f, 4.f}; const float c2 = cell * grow[k]; Mb m = sdfMesh(f, lo, {hi.x + c2, hi.y + c2, hi.z + c2}, c2, aoDist); if (m.idx.size() < 60 ) break;
    const float err = std::max(stray(m) - own, 0.02f * c2);
    b.coarse.push_back({std::move(m), err});
  }
  return b;
}

// ====================================================================== Gfx
Quality Quality::preset(int level) {
  Quality q; q.level = std::clamp(level, 0, 3);
  switch (q.level) {
    case 0: q.shadowRes = 0; q.msaa = 0; q.ssao = false; q.bloom = false; q.tufts = 250; q.maxLights = 4; q.shadowSoft = 1.f; break;
    case 1: q.shadowRes = 1024; q.msaa = 2; q.ssao = false; q.bloom = true; q.tufts = 550; q.maxLights = 6; q.shadowSoft = 1.4f; break;
    case 2: q.shadowRes = 2048; q.msaa = 2; q.ssao = true; q.bloom = true; q.tufts = 1000; q.maxLights = 8; q.shadowSoft = 1.0f; break;
    default: q.shadowRes = 4096; q.msaa = 4; q.ssao = true; q.bloom = true; q.tufts = 2600; q.shadowSoft = 0.8f; break;
  }
  return q;
}

static int shaderMode(Mode m) {
  switch (m) {
    case Mode::Toon: return 0; case Mode::Soft: return 1; case Mode::VColor: return 2; case Mode::Shadow: return 3; case Mode::Glow: return 4;
    case Mode::Alpha: return 5; case Mode::Add: return 6; case Mode::Lit: return 7; case Mode::Sky: return 8; case Mode::SkyV: return 9;
    case Mode::Foliage: return 12; case Mode::Glass: return 13; default: return 0;
  }
}

static bool gProf = std::getenv("CC_GPUPROF") != nullptr;
static std::vector<std::pair<std::string, double>> gProfAcc;
static double gProfLast = 0; static int gProfFrames = 0;
void gpuMark(const char* name) {
  if (!gProf) return;
  glFinish();
  double now = GetTime() * 1000.0;
  if (gProfLast > 0) {
    bool found = false;
    for (auto& e : gProfAcc) if (e.first == name) { e.second += now - gProfLast; found = true; break; }
    if (!found) gProfAcc.push_back({name, now - gProfLast});
  }
  gProfLast = GetTime() * 1000.0;
  if (std::string(name) == "frame") gProfFrames++;
}
void gpuProfReport() {
  if (!gProf || !gProfFrames) return;
  for (auto& e : gProfAcc) std::fprintf(stderr, "gpu %-10s %.2f ms/frame\n", e.first.c_str(), e.second / gProfFrames);
}

bool Gfx::loadProg(int mode, bool fade) {
  const std::string head = "#version 330\n#define uMode " + std::to_string(mode) + (fade ? "\n#define FADE\n" : "\n") + kSceneHead;
  Prog& p = prog_[mode][fade];
  p.sh = LoadShaderFromMemory((head + kSceneVs).c_str(), (head + kSceneFs).c_str());
  if (!IsShaderValid(p.sh) || p.sh.id == rlGetShaderIdDefault()) { std::fprintf(stderr, "shader compile failed (mode %d)\n", mode); return false; }
  p.base = GetShaderLocation(p.sh, "uBase"); p.rb = GetShaderLocation(p.sh, "uRB");
  glUniformBlockBinding(p.sh.id, glGetUniformBlockIndex(p.sh.id, "Frame"), 0);
  const int inst = 1, shadow = 2; rlEnableShader(p.sh.id);
  if (int l = GetShaderLocation(p.sh, "uInst"); l >= 0) rlSetUniform(l, &inst, SHADER_UNIFORM_INT, 1);
  if (int l = GetShaderLocation(p.sh, "uShadow"); l >= 0) rlSetUniform(l, &shadow, SHADER_UNIFORM_INT, 1);
  rlDisableShader();
  return true;
}

bool Gfx::init() {
  for (int m : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 20}) if (!loadProg(m, false)) return false;
  for (int m : {0, 1, 7, 10, 11, 12, 13}) if (!loadProg(m, true)) return false;
  glGenBuffers(INST_RING, ubo_); glGenVertexArrays(1, &fullVao_);
  postShader = LoadShaderFromMemory(kPostVs, kPostFs);
  brightShader_ = LoadShaderFromMemory(kPostVs, kBrightFs);
  blurShader_ = LoadShaderFromMemory(kPostVs, kBlurFs);
  if (!IsShaderValid(postShader) || !IsShaderValid(brightShader_) || !IsShaderValid(blurShader_)) { std::fprintf(stderr, "shader compile failed\n"); return false; }
  auto P = [&](const char* n) { return GetShaderLocation(postShader, n); };
  pExposure = P("uExposure"); pSat = P("uSat"); pCon = P("uCon"); pVig = P("uVig"); pTint = P("uTint"); pFlash = P("uFlash");
  { const int one = 1, two = 2, three = 3; SetShaderValue(postShader, P("texture1"), &one, SHADER_UNIFORM_INT); SetShaderValue(postShader, P("texture2"), &two, SHADER_UNIFORM_INT); SetShaderValue(postShader, P("texture3"), &three, SHADER_UNIFORM_INT); }
  pRes = P("uRes"); pDamage = P("uDamage"); pDesat = P("uDesat"); pLift = P("uLift"); pGain = P("uGain"); pBloom = P("uBloom");
  pSsao = P("uSsao"); pNearFar = P("uNearFar"); pTime = P("uTime");
  bThresh = GetShaderLocation(brightShader_, "uThreshold"); bTexel = GetShaderLocation(brightShader_, "uTexel");
  blDir = GetShaderLocation(blurShader_, "uDir");
  // primitives in enum order
  addMesh(genBox());               // P_BOX
  addMesh(genSphere());            // P_SPHERE
  addMesh(genCyl());               // P_CYL
  addMesh(genCone());              // P_CONE
  addMesh(genPrism());             // P_PRISM
  addMesh(genDisc());              // P_DISC
  addMesh(genQuad());              // P_QUAD
  addMesh(genSphere(24, 18, true));// P_DOME
  addMesh(genTorus());             // P_TORUS
  addMesh(genCyl(20, 0.28f, 0.5f));// P_CAPSULE (tapered stump, used for stems and cups)
  addMesh(genWedge());             // P_WEDGE
  addMesh(genTuft());              // P_TUFT
  addMesh(genTorus(0.055f, 36, 10)); // P_HOOP
  setLods(P_SPHERE, {{addMesh(genSphere(6, 4)), 1.8f}, {addMesh(genSphere(10, 6)), 5.f}, {addMesh(genSphere(16, 10)), 13.f}, {addMesh(genSphere(22, 14)), 25.f}});
  setLods(P_CYL, {{addMesh(genCyl(6)), 1.8f}, {addMesh(genCyl(10)), 5.f}, {addMesh(genCyl(16)), 13.f}});
  setLods(P_CONE, {{addMesh(genCone(8)), 5.f}, {addMesh(genCone(14)), 13.f}});
  setLods(P_DISC, {{addMesh(genDisc(10)), 5.f}, {addMesh(genDisc(16)), 13.f}});
  setLods(P_DOME, {{addMesh(genSphere(10, 8, true)), 5.f}, {addMesh(genSphere(16, 12, true)), 13.f}});
  setLods(P_TORUS, {{addMesh(genTorus(0.14f, 12, 5)), 5.f}, {addMesh(genTorus(0.14f, 18, 8)), 13.f}});
  setLods(P_CAPSULE, {{addMesh(genCyl(8, 0.28f, 0.5f)), 5.f}, {addMesh(genCyl(14, 0.28f, 0.5f)), 13.f}});
  setLods(P_HOOP, {{addMesh(genTorus(0.055f, 16, 4)), 5.f}, {addMesh(genTorus(0.055f, 24, 6)), 13.f}});
  additive = std::getenv("CC_ADDITIVE") != nullptr;
  warm_ = 1; ready = true;
  return true;
}

void Gfx::shutdown() {
  if (fullVao_) { glDeleteVertexArrays(1, &fullVao_); fullVao_ = 0; }
  if (ubo_[0]) { glDeleteBuffers(INST_RING, ubo_); ubo_[0] = 0; }
  if (instTex_[0]) { glDeleteTextures(INST_RING, instTex_); glDeleteBuffers(INST_RING, instBuf_); instTex_[0] = 0; }
  if (shFbo_) { glDeleteFramebuffers(1, &shFbo_); shFbo_ = 0; }
  if (shTex_) { glDeleteTextures(1, &shTex_); shTex_ = 0; }
  for (Bloom& b : bloom_) { freeTarget(b.half); freeTarget(b.quarter); freeTarget(b.quarterB); freeTarget(b.eighth); freeTarget(b.eighthB); }
  for (Pool& p : pool_) { if (p.vao) { glDeleteVertexArrays(1, &p.vao); glDeleteBuffers(1, &p.vbo); glDeleteBuffers(1, &p.ebo); } p = Pool{}; }
  meshes_.clear();
  for (auto& pr : prog_) for (Prog& p : pr) if (p.sh.id) { UnloadShader(p.sh); p = Prog{}; }
  if (ready) { UnloadShader(postShader); UnloadShader(brightShader_); UnloadShader(blurShader_); }
  ready = false;
}

int Gfx::addMesh(const Mb& b, bool forShift) {
  Pool& p = pool_[forShift]; Geo g; g.pool = forShift; g.first = (int)(p.in + p.i.size()); g.count = (int)b.idx.size(); g.base = (int)(p.vn + p.v.size());
  V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f}; const int n = b.count();
  for (int i = 0; i < n; i++) {
    const float *q = &b.v[(size_t)i * 3], *m = &b.n[(size_t)i * 3]; const unsigned char* c = &b.c[(size_t)i * 4];
    lo = {std::min(lo.x, q[0]), std::min(lo.y, q[1]), std::min(lo.z, q[2])}; hi = {std::max(hi.x, q[0]), std::max(hi.y, q[1]), std::max(hi.z, q[2])};
    auto s = [](float f) { return (short)std::lround(clampf(f, -1.f, 1.f) * 32767.f); };
    p.v.push_back(Vtx{{q[0], q[1], q[2]}, {s(m[0]), s(m[1]), s(m[2]), 0}, {b.uv[(size_t)i * 2], b.uv[(size_t)i * 2 + 1]}, {c[0], c[1], c[2], c[3]}});
  }
  if (!n) { lo = {-1, -1, -1}; hi = {1, 1, 1}; }
  g.c = (lo + hi) * 0.5f; g.r = Vector3Length(hi - g.c) * 1.04f;
  p.i.insert(p.i.end(), b.idx.begin(), b.idx.end()); p.live++;
  if (p.v.size() > 100000) { boundPool_ = -1; bindPool(forShift); glBindVertexArray(0); boundPool_ = -1; }   // while loading: in portions, not all of it in memory at once
  int id; if (!freeIds_.empty()) { id = freeIds_.back(); freeIds_.pop_back(); meshes_[(size_t)id] = g; } else { id = (int)meshes_.size(); meshes_.push_back(g); }
  std::array<Lod, LODS> l{}; int k = LODS;
  for (const Mb::Coarse& c : b.coarse) if (k > 0) l[(size_t)--k] = Lod{addMesh(c.mesh, forShift), 0.125f / std::max(1e-5f, c.err)};   // radius in pixels = half a mesh unit: 0.25 px / (2 err)
  if (k < LODS) { if ((int)lods_.size() <= id) lods_.resize((size_t)id + 1); lods_[(size_t)id] = l; }
  return id;
}

void Gfx::freeMesh(int id) {   // only shapes of the shift, which have no coarser versions; the space comes back when the last one goes
  Pool& p = pool_[meshes_[(size_t)id].pool]; meshes_[(size_t)id] = Geo{}; freeIds_.push_back(id);
  if (--p.live == 0) { p.v.clear(); p.i.clear(); p.vn = p.in = p.vcap = p.icap = 0; }
}

void Gfx::bindPool(int k) {
  if (boundPool_ == k) return;
  boundPool_ = k; Pool& p = pool_[k];
  if (!p.vao) glGenVertexArrays(1, &p.vao);
  glBindVertexArray(p.vao);
  if (p.v.empty() && p.i.empty()) return;
  // new shapes go behind the ones that are there; a buffer that is too small moves on the card, not through the processor
  auto put = [](unsigned& buf, size_t& cap, size_t& n, const void* data, size_t add, size_t each, size_t atLeast) {
    if (!buf || n + add > cap) {
      const size_t want = std::max(n ? (n + add) * 5 / 4 : n + add, atLeast); unsigned nb = 0; glGenBuffers(1, &nb);
      glBindBuffer(GL_COPY_WRITE_BUFFER, nb); glBufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)(want * each), nullptr, GL_STATIC_DRAW);
      if (buf && n) { glBindBuffer(GL_COPY_READ_BUFFER, buf); glCopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, 0, 0, (GLsizeiptr)(n * each)); glBindBuffer(GL_COPY_READ_BUFFER, 0); }
      if (buf) glDeleteBuffers(1, &buf);
      buf = nb; cap = want;
    } else glBindBuffer(GL_COPY_WRITE_BUFFER, buf);
    glBufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)(n * each), (GLsizeiptr)(add * each), data); glBindBuffer(GL_COPY_WRITE_BUFFER, 0); n += add;
  };
  put(p.vbo, p.vcap, p.vn, p.v.data(), p.v.size(), sizeof(Vtx), k ? 0 : 1300000); put(p.ebo, p.icap, p.in, p.i.data(), p.i.size(), 2, k ? 0 : 7800000);   // room for every body at once
  std::vector<Vtx>().swap(p.v); std::vector<unsigned short>().swap(p.i);
  glBindBuffer(GL_ARRAY_BUFFER, p.vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.ebo);
  auto at = [](unsigned loc, int n, GLenum type, bool norm, size_t off) { glEnableVertexAttribArray(loc); glVertexAttribPointer(loc, n, type, norm, sizeof(Vtx), (const void*)off); };
  at(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, GL_FLOAT, false, offsetof(Vtx, p)); at(RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 3, GL_SHORT, true, offsetof(Vtx, n));
  at(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, 2, GL_FLOAT, false, offsetof(Vtx, uv)); at(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, GL_UNSIGNED_BYTE, true, offsetof(Vtx, c));
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Gfx::setLods(int mesh, std::initializer_list<Lod> l) {
  if ((int)lods_.size() <= mesh) lods_.resize((size_t)mesh + 1);
  size_t k = 0; for (const Lod& q : l) lods_[(size_t)mesh][k++] = q;
}

// Rounded boxes share ONE mesh: the vertex shader re-derives the corner arcs from the instance's size and a physical radius
// packed into `extra` (radius_cm * 64). That turns ~170 distinct bevel meshes (170 draw calls x3 passes x2 views) into one batch.
// rbox() therefore returns a virtual id that add() resolves.
int Gfx::rbox(float bx, float by, float bz) {
  auto q = [](float b) { return std::clamp((int)std::lround(b * 200.f), 1, 100); };
  if (rboxUnit_ < 0) { rboxUnit_ = addMesh(genRBox(0.25f, 0.25f, 0.25f)); rboxMid_ = addMesh(genRBox(0.25f, 0.25f, 0.25f, 2)); rboxLow_ = addMesh(genRBox(0.25f, 0.25f, 0.25f, 1)); rboxSharp_ = addMesh(genBox()); }
  return kRBoxVirt + (q(bx) * 128 + q(by)) * 128 + q(bz);
}

void Gfx::setCull(const Camera3D& cam, int w, int h) {
  cullOn_ = true; culled = 0;
  cullCam_ = cam.position;
  float th = std::tan(cam.fovy * DEG2RAD * 0.5f);
  cullK_ = h / (2.f * th);
  V3 f = nrm(cam.target - cam.position);
  V3 r = nrm(Vector3CrossProduct(f, cam.up));
  V3 u = Vector3CrossProduct(r, f);
  float asp = (float)w / (float)h;
  shadowFrame(cam.target, f);
  // side planes (inward normals): left, right, bottom, top, near
  V3 left = nrm(r + f * (th * asp)), right = nrm(r * -1.f + f * (th * asp));
  V3 bottom = nrm(u + f * th), top = nrm(u * -1.f + f * th);
  V3 nn[5] = {left, right, bottom, top, f};
  for (int i = 0; i < 5; i++) { cullPl_[i][0] = nn[i].x; cullPl_[i][1] = nn[i].y; cullPl_[i][2] = nn[i].z; cullPl_[i][3] = -Vector3DotProduct(nn[i], cam.position); }
  cullPl_[5][0] = 0; cullPl_[5][1] = 0; cullPl_[5][2] = 0; cullPl_[5][3] = 1e9f;
}

// the square of ground the sun's depth map covers: its centre and its two axes
void Gfx::shadowFrame(V3 focus, V3 camFwd) {
  V3 L = nrm(light.sunDir), up = std::fabs(L.y) > 0.95f ? V3{0, 0, 1} : V3{0, 1, 0};
  shL_ = L;
  shCtr_ = focus + V3{camFwd.x, 0, camFwd.z} * (shadowRange * 0.28f);
  shR_ = nrm(Vector3CrossProduct(V3{-L.x, -L.y, -L.z}, up)); shU_ = Vector3CrossProduct(shR_, V3{-L.x, -L.y, -L.z});
}

// how far a point is from everything that dissolves (see fadeVis in the shader)
float Gfx::fadeDist(V3 w) const {
  float best = 1e9f;
  for (int i = 0; i < nFadeSpheres; i++) best = std::min(best, Vector3Length(w - V3{fadeSpheres[i][0], fadeSpheres[i][1], fadeSpheres[i][2]}) - fadeSpheres[i][3]);
  if (fadeRadius > 0.f) {
    const V3 ab = fadeFocus - cullCam_, q = w - cullCam_; const float t = clampf(Vector3DotProduct(q, ab) / std::max(1e-4f, Vector3DotProduct(ab, ab)), 0.f, 1.f);
    best = std::min(best, Vector3Length(q - ab * t) - fadeRadius);
  }
  return best;
}

void Gfx::add(int mesh, const Xf& where, Color c, Mode mode, float extra) {
  if (mode == Mode::Add && !additive) return;
  if (pre.on && (mode == Mode::Shadow || mode == Mode::Add) && pre.flat) return;
  if (pre.on && pre.keep && !pre.keep(where.t)) return;
  const Xf xf = pre.on ? pre.xf * where : where;
  float bevel = 0.f;
  if (mesh >= kRBoxVirt) {
    int key = mesh - kRBoxVirt;
    float fx = (key / 16384) / 200.f, fy = ((key / 128) % 128) / 200.f, fz = (key % 128) / 200.f;
    float sx = Vector3Length(xf.x), sy = Vector3Length(xf.y), sz = Vector3Length(xf.z);
    float r = std::min({fx * sx, fy * sy, fz * sz, 0.5f * std::min({sx, sy, sz})});
    int qr = std::clamp((int)std::lround(r * 100.f), 1, 99);
    extra += 64.f * qr; bevel = qr * 0.01f;
    mesh = rboxUnit_;
  }
  const bool casts = mode == Mode::Toon || mode == Mode::Soft || mode == Mode::Lit, melts = casts || mode == Mode::Foliage || mode == Mode::Glass;
  int share = casts ? S_BOTHF : (melts ? S_VIEWF : S_VIEW), shMesh = mesh;      // shMesh: what the sun's map draws
  if (fadeRadius <= 0.f && !nFadeSpheres) share = casts ? S_BOTH : S_VIEW;
  if (cullOn_) {
    const Geo& bd = meshes_[(size_t)mesh];
    const float sc = std::sqrt(std::max({Vector3DotProduct(xf.x, xf.x), Vector3DotProduct(xf.y, xf.y), Vector3DotProduct(xf.z, xf.z)}));
    const float rad = bd.r * sc;
    const V3 w = xf.t + xf.x * bd.c.x + xf.y * bd.c.y + xf.z * bd.c.z;
    if (mode == Mode::Sky || mode == Mode::SkyV) {                                 // clouds behind the camera
      for (int i = 0; i < 5; i++) if (cullPl_[i][0] * w.x + cullPl_[i][1] * w.y + cullPl_[i][2] * w.z + cullPl_[i][3] < -rad) { culled++; return; }
    } else if (rad < 60.f) {
      const V3 d = w - cullCam_;
      const float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
      if (rad * cullK_ < 1.1f * dist) { culled++; return; }                          // under about a pixel: invisible
      const float grow = 0.1f + 0.01f * dist + (mode == Mode::Foliage ? 0.6f : 0.f);   // the outline, and grass in the wind, reach beyond the mesh
      bool shaded = casts && quality.shadowRes > 0;                                  // can it throw a shadow into the sun's map?
      if (shaded) { const V3 q = w - shCtr_; const float R = shadowRange + rad + 0.5f; shaded = std::fabs(Vector3DotProduct(q, shR_)) < R && std::fabs(Vector3DotProduct(q, shU_)) < R; }
      // out of the picture? A shadow still counts if the way from the thing down to (well below) the ground crosses the picture.
      bool seen = true;
      const float drop = shaded ? std::max(0.f, w.y + rad + 4.f) / std::max(0.1f, shL_.y) : 0.f;
      for (int i = 0; i < 5; i++) {
        const float* pl = cullPl_[i]; const float dd = pl[0] * w.x + pl[1] * w.y + pl[2] * w.z + pl[3];
        if (dd >= -(rad + grow)) continue;
        seen = false;
        if (!shaded || dd - (pl[0] * shL_.x + pl[1] * shL_.y + pl[2] * shL_.z) * drop < -(rad + 0.5f)) { culled++; return; }
      }
      const bool melt = melts && seen && share >= S_BOTHF && fadeDist(w) < rad + grow;
      share = !seen ? S_SHADOW : (melt ? (shaded ? S_BOTHF : S_VIEWF) : (shaded ? S_BOTH : S_VIEW));
      const float px = 0.5f * sc * cullK_ / std::max(0.1f, dist), tx = 0.25f * sc * (float)quality.shadowRes / (2.f * shadowRange);   // half its size in pixels, and (halved, see Lod) in the map's texels
      if (mesh == rboxUnit_) {   // bevels under a third of a pixel are sharp edges
        const float b = bevel * cullK_ / std::max(0.1f, dist);
        mesh = b < 0.3f ? rboxSharp_ : b < 3.f ? rboxLow_ : b < 13.f ? rboxMid_ : rboxUnit_;
        shMesh = bevel * (float)quality.shadowRes < 2.f * shadowRange ? rboxSharp_ : rboxLow_;
      } else { mesh = lodOf(mesh, px); shMesh = lodOf(shMesh, tx); }
    }
  }
  constexpr float k8 = 1.f / 255.f;
  const Inst m{{xf.x.x, xf.x.y, xf.x.z, c.r * k8, xf.y.x, xf.y.y, xf.y.z, c.g * k8, xf.z.x, xf.z.y, xf.z.z, c.b * k8, xf.t.x, xf.t.y, xf.t.z, extra}};
  // picture and sun's map want different meshes: two entries (all depth is one mode, which also saves draw calls)
  if (share == S_SHADOW) { push(shMesh, Mode::Toon, S_SHADOW, m); return; }
  if (shMesh != mesh && (share == S_BOTH || share == S_BOTHF)) { push(shMesh, Mode::Toon, S_SHADOW, m); share = share == S_BOTH ? S_VIEW : S_VIEWF; }
  push(mesh, mode, share, m);
}

void Gfx::push(int mesh, Mode mode, int share, const Inst& m) {
  const size_t need = (size_t)(mesh + 1) * (int)Mode::COUNT;
  if (batches_.size() < need) batches_.resize(need);
  const int key = mesh * (int)Mode::COUNT + (int)mode;
  Batch& b = batches_[(size_t)key];
  if (!b.used) { b.used = true; used_.push_back(key); }
  b.m[share].push_back(m);
}

void Gfx::prim(int p, V3 pos, V3 size, Color c, float yaw, Mode m, float extra) {
  Xf x = Xf::T(pos) * Xf::RY(yaw) * Xf::S(size.x, size.y, size.z);
  add(p, x, c, m, extra);
}

void Gfx::clearBatches() {
  static const bool dbg = std::getenv("CC_BATCHDBG") != nullptr; static int fr = 0;   // developer: what the triangles are spent on
  if (dbg && ++fr % 120 == 0) {
    std::vector<std::array<long, 4>> per; for (int k : used_) { long n = 0, s = (long)batches_[k].m[S_SHADOW].size(); for (auto& v : batches_[k].m) n += (long)v.size(); per.push_back({n * meshes_[(size_t)(k / (int)Mode::COUNT)].count / 3, k, n, s}); }
    std::sort(per.rbegin(), per.rend()); long sum = 0; for (auto& p : per) sum += p[0];
    std::fprintf(stderr, "batches %zu, %ld k triangles:", per.size(), sum / 1000);
    for (size_t i = 0; i < 14 && i < per.size(); i++) std::fprintf(stderr, " mesh%ld/%ld %ldx(%ld shadow only)=%ldk", per[i][1] / (int)Mode::COUNT, per[i][1] % (int)Mode::COUNT, per[i][2], per[i][3], per[i][0] / 1000);
    std::fprintf(stderr, "\n");
  }
  for (int k : used_) { for (auto& v : batches_[k].m) v.clear(); batches_[k].used = false; }
  used_.clear();
  staged_ = false;
  cullOn_ = false;
}

void Gfx::beginFrame() {}

void Gfx::use(int mode, bool fade) { now_ = &prog_[mode][fade]; rbNow_ = -1; rlEnableShader(now_->sh.id); }

// everything the scene programs know about this view (the block Frame in shaders.cpp); cam is null in the shadow pass
void Gfx::uniforms(const Camera3D* cam, int vw, int vpH, const Matrix& mvp) {
  struct { float16 mvp, lvp; float fs[8][4], lp[12][4], lc[12][4], f[11][4]; } u{};
  u.mvp = MatrixToFloatV(mvp); u.f[0][3] = light.time;
  if (cam) {
    const Light& L = light;
    auto put = [&](int i, V3 v, float w) { u.f[i][0] = v.x; u.f[i][1] = v.y; u.f[i][2] = v.z; u.f[i][3] = w; };
    u.lvp = MatrixToFloatV(lightVP_);
    std::memcpy(u.fs, fadeSpheres, sizeof u.fs);
    int n = 0;   // lamps: the 12 that matter most to this camera
    for (const PointLight& pl : L.lamps) {
      if (n >= std::min(12, quality.maxLights)) break;
      const float lp[4] = {pl.pos.x, pl.pos.y, pl.pos.z, pl.radius}, lc[4] = {pl.col.x, pl.col.y, pl.col.z, 1.f};
      std::memcpy(u.lp[n], lp, sizeof lp); std::memcpy(u.lc[n], lc, sizeof lc); n++;
    }
    const float soft = quality.shadowSoft * 1.5f / std::max(1, shRes_) * (shadowRange / 46.f) * (shRes_ >= 2048 ? 2.0f : 1.0f);
    put(0, nrm(L.sunDir), L.time); put(1, L.sunCol, L.rim); put(2, L.ambSky, L.wet); put(3, L.ambGround, L.glowK); put(4, L.fogCol, shadowValid_ ? 1.f : 0.f);
    put(5, cam->position, soft); put(6, L.rimCol, fadeRadius); put(7, V3{1, 1, 1}, L.outlinePx * std::max(0.6f, vpH / 1080.f)); put(8, fadeFocus, (float)n);
    put(9, V3{L.fogNear, L.fogFar, (float)vw}, (float)vpH); put(10, V3{L.wind.x, L.wind.y, (float)nFadeSpheres}, 0.f);
  }
  uboIdx_ = (uboIdx_ + 1) % INST_RING;
  glBindBuffer(GL_UNIFORM_BUFFER, ubo_[uboIdx_]); glBufferData(GL_UNIFORM_BUFFER, sizeof u, &u, GL_STREAM_DRAW);
  glBindBufferBase(GL_UNIFORM_BUFFER, 0, ubo_[uboIdx_]);
}

void Gfx::drawBatch(int mesh, const Batch& b, int from, int to) {
  const int base = b.base[from], n = b.base[to + 1] - base;
  if (n <= 0) return;
  const Geo& ms = meshes_[(size_t)mesh];
  rlSetUniform(now_->base, &base, SHADER_UNIFORM_INT, 1);
  const int rb = mesh >= rboxUnit_ && mesh <= rboxSharp_;
  if (rb != rbNow_) { rlSetUniform(now_->rb, &rb, SHADER_UNIFORM_INT, 1); rbNow_ = rb; }
  bindPool(ms.pool);
  glDrawElementsInstancedBaseVertex(GL_TRIANGLES, ms.count, GL_UNSIGNED_SHORT, (const void*)(size_t)(ms.first * 2), n, ms.base);
  drawCalls++; instances += n;
}

// All instance matrices of a view live in one buffer texture (4 texels each) that is filled once per view;
// every draw then only sets a base index. (raylib's DrawMeshInstanced rebuilt a VBO per call, and changing
// instance attribute pointers per draw is slow on macOS' GL-on-Metal.)
void Gfx::stageInstances() {
  if (staged_) return;
  staged_ = true;
  if (!instTex_[0]) {
    glGenTextures(INST_RING, instTex_); glGenBuffers(INST_RING, instBuf_);
    for (int k = 0; k < INST_RING; k++) {
      glBindBuffer(GL_TEXTURE_BUFFER, instBuf_[k]); glBufferData(GL_TEXTURE_BUFFER, INST_MAX * sizeof(Inst), nullptr, GL_STREAM_DRAW);
      glBindTexture(GL_TEXTURE_BUFFER, instTex_[k]); glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, instBuf_[k]);
    }
  }
  if (warm_ > 0) {                        // one speck of everything, so that the card's programs are all built while loading
    warm_--;
    for (int m = 0; m < (int)Mode::COUNT; m++) {
      const int key = P_BOX * (int)Mode::COUNT + m; if (batches_.size() <= (size_t)key) batches_.resize((size_t)key + 1);
      Batch& b = batches_[key]; if (!b.used) { b.used = true; used_.push_back(key); }
      Inst s{}; s.v[13] = -500.f; b.m[m == (int)Mode::Foliage || m == (int)Mode::Glass ? S_VIEWF : S_BOTHF].push_back(s); b.m[S_BOTH].push_back(s);
    }
  }
  stage_.clear();
  for (int key : used_) {
    Batch& b = batches_[(size_t)key];
    for (int s = 0; s < SHARES; s++) {
      b.base[s] = (int)stage_.size();
      if (stage_.size() + b.m[s].size() <= (size_t)INST_MAX) stage_.insert(stage_.end(), b.m[s].begin(), b.m[s].end());
    }
    b.base[SHARES] = (int)stage_.size();
  }
  instIdx_ = (instIdx_ + 1) % INST_RING;
  glBindBuffer(GL_TEXTURE_BUFFER, instBuf_[instIdx_]); glBufferSubData(GL_TEXTURE_BUFFER, 0, (GLsizeiptr)(stage_.size() * sizeof(Inst)), stage_.data());
}

void Gfx::bindInstances() {
  rlActiveTextureSlot(1);
  glBindTexture(GL_TEXTURE_BUFFER, instTex_[instIdx_]);
  rlActiveTextureSlot(2);
  glBindTexture(GL_TEXTURE_2D, shTex_);
  rlActiveTextureSlot(0);
  boundPool_ = -1;
}

// the picture: first what can't dissolve (no discard: the card skips whatever is hidden), then the few pieces that may
void Gfx::drawModes(std::initializer_list<Mode> modes, int as) {
  for (Mode m : modes) for (int fade = 0; fade < 2; fade++) {
    const int sm = as >= 0 ? as : shaderMode(m); if (!prog_[sm][fade].sh.id) continue;
    bool any = false;
    for (int key : used_) if (key % (int)Mode::COUNT == (int)m) {
      const Batch& b = batches_[key]; const int from = fade ? S_BOTHF : S_BOTH, to = fade ? S_VIEWF : S_VIEW;
      if (b.base[to + 1] <= b.base[from]) continue;
      if (!any) { use(sm, fade); any = true; }
      const int mesh = key / (int)Mode::COUNT; drawBatch(as >= 0 && mesh == rboxSharp_ ? rboxLow_ : mesh, b, from, to);   // the outline needs the bevel's corners: the same line at every distance
    }
  }
}

// ---------------------------------------------------------------- shadows
void Gfx::ensureShadow() {
  int want = std::max(quality.shadowRes, 16);
  if (shFbo_ && shRes_ == want) return;
  if (shFbo_) { glDeleteFramebuffers(1, &shFbo_); glDeleteTextures(1, &shTex_); }
  shRes_ = want;
  glGenTextures(1, &shTex_);
  glBindTexture(GL_TEXTURE_2D, shTex_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, want, want, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
  float border[4] = {1, 1, 1, 1};
  glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
  glGenFramebuffers(1, &shFbo_);
  glBindFramebuffer(GL_FRAMEBUFFER, shFbo_);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shTex_, 0);
  glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  float one = 1.f;
  (void)one;
}

void Gfx::shadowPass(V3 focus, V3 camFwd, int vw, int vh) {
  struct Mk { ~Mk() { gpuMark("shadow"); } } mk_;
  (void)vw; (void)vh;
  ensureShadow();
  shadowValid_ = false;
  stageInstances();
  if (quality.shadowRes <= 0) return;
  const float R = shadowRange;
  shadowFrame(focus, camFwd);
  const V3 L = nrm(light.sunDir), r = shR_, u = shU_, up = std::fabs(L.y) > 0.95f ? V3{0, 0, 1} : V3{0, 1, 0};
  V3 center = shCtr_;
  float texel = 2.f * R / (float)shRes_;
  float cx = Vector3DotProduct(center, r), cy = Vector3DotProduct(center, u);
  center = center + r * (std::floor(cx / texel) * texel - cx) + u * (std::floor(cy / texel) * texel - cy);
  V3 eye = center + L * 130.f;
  Matrix view = MatrixLookAt(eye, center, up);
  Matrix proj = MatrixOrtho(-R, R, -R, R, 1.0, 280.0);
  lightVP_ = MatrixMultiply(view, proj);
  GLint prevFbo = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
  GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
  rlDrawRenderBatchActive();
  glBindFramebuffer(GL_FRAMEBUFFER, shFbo_);
  glViewport(0, 0, shRes_, shRes_);
  glDepthMask(GL_TRUE);
  glEnable(GL_DEPTH_TEST);
  glClear(GL_DEPTH_BUFFER_BIT);
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(2.0f, 3.0f);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  uniforms(nullptr, 0, 0, lightVP_);
  bindInstances();
  use(20, false);
  for (int key : used_) {
    const Mode m = (Mode)(key % (int)Mode::COUNT); if (m != Mode::Toon && m != Mode::Soft && m != Mode::Lit) continue;
    drawBatch(key / (int)Mode::COUNT, batches_[key], S_SHADOW, S_BOTH); drawBatch(key / (int)Mode::COUNT, batches_[key], S_BOTHF, S_BOTHF);
  }
  rlDisableVertexArray();
  rlDisableShader();
  glDisable(GL_POLYGON_OFFSET_FILL);
  glEnable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  shadowValid_ = true;
}

void Gfx::flush(Camera3D cam, int vw, int vpH) {
  rlDrawRenderBatchActive();
  stageInstances();
  uniforms(&cam, vw, vpH, MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
  bindInstances();
  // 0. backdrop: hills, clouds, sun (no depth, no fog)
  rlDisableDepthTest(); rlDisableDepthMask();
  drawModes({Mode::SkyV, Mode::Sky});
  rlEnableDepthTest(); rlEnableDepthMask();
  // 1. outlines (front faces culled so only the extruded back hull shows)
  rlSetCullFace(RL_CULL_FACE_FRONT);
  drawModes({Mode::Toon}, 10); drawModes({Mode::Soft}, 11);
  rlSetCullFace(RL_CULL_FACE_BACK);
  // 2. fills
  drawModes({Mode::Toon, Mode::Soft, Mode::VColor, Mode::Lit});
  rlDisableBackfaceCulling();
  drawModes({Mode::Foliage});
  // 3. soft shadows and transparent effects (no depth writes)
  rlDisableDepthMask();
  rlSetBlendMode(RL_BLEND_ALPHA);
  drawModes({Mode::Shadow, Mode::Glow, Mode::Alpha, Mode::Glass});
  rlSetBlendMode(RL_BLEND_ADDITIVE);
  drawModes({Mode::Add});
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlEnableBackfaceCulling();
  rlEnableDepthMask();
  rlDisableVertexArray(); rlDisableShader();
  rlActiveTextureSlot(0);
}

// ====================================================================== targets / post
RenderTexture2D Target::rt() const {
  RenderTexture2D r{};
  r.id = msFbo ? msFbo : fbo;
  r.texture = Texture2D{color, w, h, 1, hdr ? RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
  r.depth = Texture2D{depth, w, h, 1, 19};
  return r;
}

Target Gfx::makeTarget(int w, int h, bool wantHdr, int samples) {
  warm_ = 2;
  Target t; t.w = w; t.h = h; t.hdr = wantHdr;
  if (samples > 0) { GLint mx = 0; glGetIntegerv(GL_MAX_SAMPLES, &mx); samples = std::min<int>(samples, mx); }
  t.samples = samples;
  glGenTextures(1, &t.color);
  glBindTexture(GL_TEXTURE_2D, t.color);
  glTexImage2D(GL_TEXTURE_2D, 0, wantHdr ? GL_RGBA16F : GL_RGBA8, w, h, 0, GL_RGBA, wantHdr ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenTextures(1, &t.depth);
  glBindTexture(GL_TEXTURE_2D, t.depth);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1, &t.fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.color, 0);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, t.depth, 0);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  if (ok && samples > 0) {
    glGenRenderbuffers(1, &t.msColor);
    glBindRenderbuffer(GL_RENDERBUFFER, t.msColor);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, wantHdr ? GL_RGBA16F : GL_RGBA8, w, h);
    glGenRenderbuffers(1, &t.msDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, t.msDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT32F, w, h);
    glGenFramebuffers(1, &t.msFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.msFbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t.msColor);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.msDepth);
    ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glBindRenderbuffer(GL_RENDERBUFFER, 0);
  if (!ok) {
    freeTarget(t);
    if (samples > 0) return makeTarget(w, h, wantHdr, 0);
    if (wantHdr) return makeTarget(w, h, false, 0);
  }
  return t;
}

void Gfx::freeTarget(Target& t) {
  if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
  if (t.msFbo) glDeleteFramebuffers(1, &t.msFbo);
  if (t.color) glDeleteTextures(1, &t.color);
  if (t.depth) glDeleteTextures(1, &t.depth);
  if (t.msColor) glDeleteRenderbuffers(1, &t.msColor);
  if (t.msDepth) glDeleteRenderbuffers(1, &t.msDepth);
  t = Target{};
}

void Gfx::resolve(const Target& t) {
  if (!t.msFbo) return;
  rlDrawRenderBatchActive();
  glBindFramebuffer(GL_READ_FRAMEBUFFER, t.msFbo);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, t.fbo);
  glBlitFramebuffer(0, 0, t.w, t.h, 0, 0, t.w, t.h, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Gfx::setScreen(int lw, int lh, int pw, int ph) { outW_ = lw; outH_ = lh; out_ = makeTarget(pw, ph, false, 0); }

void Gfx::toScreen() {
  if (!out_.fbo) return;
  rlDrawRenderBatchActive();
  rlEnableFramebuffer(out_.fbo); rlViewport(0, 0, out_.w, out_.h);
  rlMatrixMode(RL_PROJECTION); rlLoadIdentity(); rlOrtho(0, outW_, outH_, 0, 0.0, 1.0); rlMatrixMode(RL_MODELVIEW); rlLoadIdentity();
}

// Every post step is one triangle without a vertex buffer. (Drawn through raylib's batch each of them refilled the same buffer, which
// cut the frame into some thirty pieces; the driver only lets a few of those wait, so the processor stood still until the card was done.)
void Gfx::fullPass(const Shader& sh, unsigned tex, const Target& dst) {
  glBindFramebuffer(GL_FRAMEBUFFER, dst.fbo); glViewport(0, 0, dst.w, dst.h);
  rlEnableShader(sh.id);
  rlActiveTextureSlot(0); glBindTexture(GL_TEXTURE_2D, tex);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Gfx::blurPass(Target& src, Target& dst, V2 dir) {
  float d[2] = {dir.x / (float)src.w, dir.y / (float)src.h};
  rlEnableShader(blurShader_.id); rlSetUniform(blDir, d, SHADER_UNIFORM_VEC2, 1);
  fullPass(blurShader_, src.color, dst);
}

void Gfx::bloom(const Target& t, int slot) {
  const Light& L = light;
  slot = std::clamp(slot, 0, 1); bloomDone_[slot] = true;
  rlDrawRenderBatchActive();
  GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
  glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
  glBindVertexArray(fullVao_);
  bool doBloom = quality.bloom && L.bloom > 0.f;
  Bloom& B = bloom_[slot];
  if (doBloom) {
    int hw = std::max(8, t.w / 2), hh = std::max(8, t.h / 2);
    if (B.w != t.w || B.h != t.h) {
      freeTarget(B.half); freeTarget(B.quarter); freeTarget(B.quarterB); freeTarget(B.eighth); freeTarget(B.eighthB);
      B.half = makeTarget(hw, hh, true, 0); B.quarter = makeTarget(std::max(8, t.w / 4), std::max(8, t.h / 4), true, 0);
      B.quarterB = makeTarget(std::max(8, t.w / 4), std::max(8, t.h / 4), true, 0);
      B.eighth = makeTarget(std::max(8, t.w / 8), std::max(8, t.h / 8), true, 0);
      B.eighthB = makeTarget(std::max(8, t.w / 8), std::max(8, t.h / 8), true, 0);
      B.w = t.w; B.h = t.h;
    }
    auto down = [&](unsigned srcTex, int sw, int sh, Target& d, float thr) {
      float tx[2] = {1.f / sw, 1.f / sh};
      rlEnableShader(brightShader_.id); rlSetUniform(bTexel, tx, SHADER_UNIFORM_VEC2, 1); rlSetUniform(bThresh, &thr, SHADER_UNIFORM_FLOAT, 1);
      fullPass(brightShader_, srcTex, d);
    };
    down(t.color, t.w, t.h, B.half, L.bloomThreshold);
    down(B.half.color, B.half.w, B.half.h, B.quarter, 0.f);
    blurPass(B.quarter, B.quarterB, V2{1, 0}); blurPass(B.quarterB, B.quarter, V2{0, 1});
    down(B.quarter.color, B.quarter.w, B.quarter.h, B.eighth, 0.f);
    blurPass(B.eighth, B.eighthB, V2{1.5f, 0}); blurPass(B.eighthB, B.eighth, V2{0, 1.5f});
    blurPass(B.eighth, B.eighthB, V2{2.5f, 0}); blurPass(B.eighthB, B.eighth, V2{0, 2.5f});
  }
  gpuMark("bloom");
  glBindVertexArray(0); rlDisableShader(); glBindTexture(GL_TEXTURE_2D, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(vp[0], vp[1], vp[2], vp[3]); glEnable(GL_BLEND);
}

void Gfx::drawTargetToScreen(const Target& t, Rectangle dst, float flash, float damage, float desat, int slot) {
  slot = std::clamp(slot, 0, 1);
  if (!bloomDone_[slot]) bloom(t, slot);
  bloomDone_[slot] = false;
  const Light& L = light; Bloom& B = bloom_[slot]; const bool doBloom = quality.bloom && L.bloom > 0.f;
  rlDrawRenderBatchActive();
  GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);            // the window's, set by EndTextureMode
  glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
  if (out_.fbo) { toScreen(); vp[0] = vp[1] = 0; vp[2] = out_.w; vp[3] = out_.h; }
  float vig = L.vignette;
  float bl = doBloom ? L.bloom : 0.f;
  float ss = (quality.ssao ? 1.f : 0.f) * 0.85f;
  float nf[2] = {nearClip, farClip};
  SetShaderValue(postShader, pExposure, &L.exposure, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pSat, &L.saturation, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pCon, &L.contrast, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pVig, &vig, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pTint, &L.tint, SHADER_UNIFORM_VEC3);
  SetShaderValue(postShader, pLift, &L.lift, SHADER_UNIFORM_VEC3);
  SetShaderValue(postShader, pGain, &L.gain, SHADER_UNIFORM_VEC3);
  float fl = std::max(flash, L.flash);
  SetShaderValue(postShader, pFlash, &fl, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pDamage, &damage, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pDesat, &desat, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pBloom, &bl, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pSsao, &ss, SHADER_UNIFORM_FLOAT);
  SetShaderValue(postShader, pNearFar, nf, SHADER_UNIFORM_VEC2);
  SetShaderValue(postShader, pTime, &L.time, SHADER_UNIFORM_FLOAT);
  float res[2] = {(float)t.w, (float)t.h};
  SetShaderValue(postShader, pRes, res, SHADER_UNIFORM_VEC2);
  const unsigned in[4] = {t.color, doBloom ? B.quarter.color : t.color, doBloom ? B.eighth.color : t.color, t.depth};
  for (int i = 0; i < 4; i++) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, in[i]); }
  // the part of the window this view fills, in pixels from the bottom
  const float kx = vp[2] / (float)(out_.fbo ? outW_ : GetScreenWidth()), ky = vp[3] / (float)(out_.fbo ? outH_ : GetScreenHeight());
  const int x0 = (int)std::lround(dst.x * kx), x1 = (int)std::lround((dst.x + dst.width) * kx), y0 = (int)std::lround(dst.y * ky), y1 = (int)std::lround((dst.y + dst.height) * ky);
  glViewport(vp[0] + x0, vp[1] + vp[3] - y1, x1 - x0, y1 - y0);
  rlEnableShader(postShader.id);
  glBindVertexArray(fullVao_);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindVertexArray(0); rlDisableShader();
  for (int i = 3; i >= 0; i--) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, 0); }
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  glEnable(GL_BLEND);
  gpuMark("post");
}

}  // namespace cc
