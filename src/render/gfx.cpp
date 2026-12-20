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
Mesh Mb::upload() {
  Mesh m{};
  m.vertexCount = count();
  m.triangleCount = (int)idx.size() / 3;
  m.vertices = (float*)MemAlloc(v.size() * sizeof(float));
  m.normals = (float*)MemAlloc(n.size() * sizeof(float));
  m.texcoords = (float*)MemAlloc(uv.size() * sizeof(float));
  m.colors = (unsigned char*)MemAlloc(c.size());
  m.indices = (unsigned short*)MemAlloc(idx.size() * sizeof(unsigned short));
  std::memcpy(m.vertices, v.data(), v.size() * sizeof(float));
  std::memcpy(m.normals, n.data(), n.size() * sizeof(float));
  std::memcpy(m.texcoords, uv.data(), uv.size() * sizeof(float));
  std::memcpy(m.colors, c.data(), c.size());
  std::memcpy(m.indices, idx.data(), idx.size() * sizeof(unsigned short));
  UploadMesh(&m, false);
  return m;
}

static V3 nrm(V3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l < 1e-6f ? V3{0, 1, 0} : V3{v.x / l, v.y / l, v.z / l}; }

static void quadFace(Mb& b, V3 p0, V3 p1, V3 p2, V3 p3, V3 n) {  // ccw seen from n
  int a = b.vert(p0, n, nrm(p0), 0, 0), c = b.vert(p1, n, nrm(p1), 1, 0), d = b.vert(p2, n, nrm(p2), 1, 1), e = b.vert(p3, n, nrm(p3), 0, 1);
  b.tri(a, c, d); b.tri(a, d, e);
}

static Mesh genBox() {
  Mb b; float h = 0.5f;
  quadFace(b, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {0, 0, 1});
  quadFace(b, {h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {0, 0, -1});
  quadFace(b, {h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, {1, 0, 0});
  quadFace(b, {-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, {-1, 0, 0});
  quadFace(b, {-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, {0, 1, 0});
  quadFace(b, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0});
  return b.upload();
}

static Mesh genSphere(int seg = 28, int rings = 18, bool dome = false) {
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
  return b.upload();
}

static Mesh genCyl(int seg = 28, float topR = 0.5f, float botR = 0.5f) {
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
  return b.upload();
}

static Mesh genCone(int seg = 24) {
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
  return b.upload();
}

static Mesh genPrism() {  // roof wedge: triangle (-.5,-.5),(.5,-.5),(0,.5) in XY, extruded along Z
  Mb b; float h = 0.5f;
  V3 nl = nrm({-1, 1, 0}), nr = nrm({1, 1, 0});
  quadFace(b, {-h, -h, h}, {0, h, h}, {0, h, -h}, {-h, -h, -h}, nl);
  quadFace(b, {0, h, h}, {h, -h, h}, {h, -h, -h}, {0, h, -h}, nr);
  quadFace(b, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0});
  int a = b.vert({-h, -h, h}, {0, 0, 1}, nrm({-h, -h, h})), c = b.vert({h, -h, h}, {0, 0, 1}, nrm({h, -h, h})), d = b.vert({0, h, h}, {0, 0, 1}, {0, 1, 0});
  b.tri(a, c, d);
  a = b.vert({h, -h, -h}, {0, 0, -1}, nrm({h, -h, -h})); c = b.vert({-h, -h, -h}, {0, 0, -1}, nrm({-h, -h, -h})); d = b.vert({0, h, -h}, {0, 0, -1}, {0, 1, 0});
  b.tri(a, c, d);
  return b.upload();
}

static Mesh genWedge() {  // ramp: right triangle in YZ, rising toward +z; extruded in x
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
  return b.upload();
}

static Mesh genDisc(int seg = 28) {
  Mb b;
  int center = b.vert({0, 0, 0}, {0, 1, 0}, {0, 1, 0}, 0.5f, 0.5f);
  for (int j = 0; j <= seg; j++) { float ph = (float)j / seg * TAU_F, c = std::cos(ph), s = std::sin(ph); b.vert({c * 0.5f, 0, s * 0.5f}, {0, 1, 0}, {c, 0.2f, s}, 0.5f + c * 0.5f, 0.5f + s * 0.5f); }
  for (int j = 0; j < seg; j++) b.tri(center, center + j + 2, center + j + 1);
  return b.upload();
}

static Mesh genQuad() {
  Mb b; float h = 0.5f;
  int a = b.vert({-h, -h, 0}, {0, 0, 1}, {-1, -1, 0}, 0, 1), c = b.vert({h, -h, 0}, {0, 0, 1}, {1, -1, 0}, 1, 1), d = b.vert({h, h, 0}, {0, 0, 1}, {1, 1, 0}, 1, 0), e = b.vert({-h, h, 0}, {0, 0, 1}, {-1, 1, 0}, 0, 0);
  b.tri(a, c, d); b.tri(a, d, e);
  b.tri(a, d, c); b.tri(a, e, d);   // double sided
  return b.upload();
}

static Mesh genTorus(float minor = 0.14f, int seg = 28, int ring = 12) {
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
  return b.upload();
}


// rounded box: unit cube whose edges and corners are rounded with per-axis radii (bx,by,bz in unit space), so a box
// scaled to any size can keep one physical bevel. Normals follow the ellipsoid; hull = smooth normal.
static Mesh genRBox(float bx, float by, float bz) {
  Mb mb; float h = 0.5f;
  float bb[3] = {bx, by, bz};
  for (int axis = 0; axis < 3; axis++) for (int sgn = -1; sgn <= 1; sgn += 2) {
    int a1 = (axis + 1) % 3, a2 = (axis + 2) % 3;
    int base = mb.count();
    auto grid = [&](int ax) { float b = bb[ax]; return std::array<float, 8>{-h, -h + b / 3, -h + 2 * b / 3, -h + b, h - b, h - 2 * b / 3, h - b / 3, h}; };
    auto g1 = grid(a1), g2 = grid(a2);
    for (int i = 0; i < 8; i++) for (int j = 0; j < 8; j++) {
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
      mb.vert(p, n, n, (float)i / 7.f, (float)j / 7.f);
    }
    float fn[3] = {0, 0, 0}; fn[axis] = (float)sgn;
    auto P = [&](int idx) { return V3{mb.v[idx * 3], mb.v[idx * 3 + 1], mb.v[idx * 3 + 2]}; };
    V3 pA = P(base), pB = P(base + 8), pC = P(base + 1);
    V3 e1{pB.x - pA.x, pB.y - pA.y, pB.z - pA.z}, e2{pC.x - pA.x, pC.y - pA.y, pC.z - pA.z};
    V3 cr{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
    bool flip = cr.x * fn[0] + cr.y * fn[1] + cr.z * fn[2] < 0;
    for (int i = 0; i < 7; i++) for (int j = 0; j < 7; j++) {
      int v00 = base + i * 8 + j, v10 = base + (i + 1) * 8 + j, v01 = base + i * 8 + j + 1, v11 = base + (i + 1) * 8 + j + 1;
      if (!flip) { mb.tri(v00, v10, v11); mb.tri(v00, v11, v01); } else { mb.tri(v00, v11, v10); mb.tri(v00, v01, v11); }
    }
  }
  return mb.upload();
}

// grass tuft: five tapered blades fanned out, y in 0..1 (wind bends by height), unit footprint ~0.5
static Mesh genTuft() {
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
  return mb.upload();
}

// ====================================================================== surface nets
Mesh sdfMesh(const std::function<float(V3)>& f, V3 lo, V3 hi, float cell, float aoDist) {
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
  return b.upload();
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

bool Gfx::init() {
  scene_ = LoadShaderFromMemory(kSceneVs, kSceneFs);
  postShader = LoadShaderFromMemory(kPostVs, kPostFs);
  brightShader_ = LoadShaderFromMemory(kPostVs, kBrightFs);
  blurShader_ = LoadShaderFromMemory(kPostVs, kBlurFs);
  if (!IsShaderValid(scene_) || !IsShaderValid(postShader) || !IsShaderValid(brightShader_) || !IsShaderValid(blurShader_)) { std::fprintf(stderr, "shader compile failed\n"); return false; }
  scene_.locs[SHADER_LOC_MATRIX_MVP] = GetShaderLocation(scene_, "mvp");
  scene_.locs[SHADER_LOC_VERTEX_POSITION] = GetShaderLocationAttrib(scene_, "vertexPosition");
  scene_.locs[SHADER_LOC_VERTEX_TEXCOORD01] = GetShaderLocationAttrib(scene_, "vertexTexCoord");
  scene_.locs[SHADER_LOC_VERTEX_NORMAL] = GetShaderLocationAttrib(scene_, "vertexNormal");
  scene_.locs[SHADER_LOC_VERTEX_COLOR] = GetShaderLocationAttrib(scene_, "vertexColor");
  mat_ = LoadMaterialDefault();
  mat_.shader = scene_;
  auto L = [&](const char* n) { return GetShaderLocation(scene_, n); };
  lMode = L("uMode"); lBase = L("uBase"); lRB = L("uRB"); lInst = L("uInst"); lSunDir = L("uSunDir"); lSunCol = L("uSunCol");
  lAmbSky = L("uAmbSky"); lAmbGround = L("uAmbGround"); lFogCol = L("uFogCol");
  lFogRange = L("uFogRange"); lCam = L("uCam"); lRim = L("uRim");
  lRimCol = L("uRimCol"); lOutline = L("uOutlinePx"); lViewport = L("uViewport");
  lTime = L("uTime"); lWet = L("uWet"); lTint = L("uTint"); lGlowK = L("uGlowK"); lWind = L("uWind");
  lShadow = L("uShadow"); lLightVP = L("uLightVP"); lShadowOn = L("uShadowOn"); lShadowSoft = L("uShadowSoft");
  lFocus = L("uFocus"); lFadeR = L("uFadeR"); lFS = L("uFS[0]"); lNFS = L("uNFS"); lLP = L("uLP[0]"); lLC = L("uLC[0]"); lNL = L("uNL");
  auto P = [&](const char* n) { return GetShaderLocation(postShader, n); };
  pExposure = P("uExposure"); pSat = P("uSat"); pCon = P("uCon"); pVig = P("uVig"); pTint = P("uTint"); pFlash = P("uFlash");
  pRes = P("uRes"); pDamage = P("uDamage"); pDesat = P("uDesat"); pLift = P("uLift"); pGain = P("uGain"); pBloom = P("uBloom");
  pSsao = P("uSsao"); pNearFar = P("uNearFar"); pTime = P("uTime"); pTex1 = P("texture1"); pTex2 = P("texture2"); pTex3 = P("texture3");
  bThresh = GetShaderLocation(brightShader_, "uThreshold"); bTexel = GetShaderLocation(brightShader_, "uTexel");
  blDir = GetShaderLocation(blurShader_, "uDir");
  // primitives in enum order
  meshes_.push_back(genBox());               // P_BOX
  meshes_.push_back(genSphere());            // P_SPHERE
  meshes_.push_back(genCyl());               // P_CYL
  meshes_.push_back(genCone());              // P_CONE
  meshes_.push_back(genPrism());             // P_PRISM
  meshes_.push_back(genDisc());              // P_DISC
  meshes_.push_back(genQuad());              // P_QUAD
  meshes_.push_back(genSphere(24, 18, true));// P_DOME
  meshes_.push_back(genTorus());             // P_TORUS
  meshes_.push_back(genCyl(20, 0.28f, 0.5f));// P_CAPSULE (tapered stump, used for stems and cups)
  meshes_.push_back(genWedge());             // P_WEDGE
  meshes_.push_back(genTuft());              // P_TUFT
  meshes_.push_back(genTorus(0.055f, 36, 10)); // P_HOOP
  ready = true;
  return true;
}

void Gfx::shutdown() {
  for (unsigned& t : instTex_) { if (t) rlUnloadTexture(t); t = 0; }
  if (shFbo_) { glDeleteFramebuffers(1, &shFbo_); shFbo_ = 0; }
  if (shTex_) { glDeleteTextures(1, &shTex_); shTex_ = 0; }
  for (Bloom& b : bloom_) { freeTarget(b.half); freeTarget(b.quarter); freeTarget(b.quarterB); freeTarget(b.eighth); freeTarget(b.eighthB); }
  for (Mesh& m : meshes_) UnloadMesh(m);
  meshes_.clear();
  if (ready) { UnloadShader(scene_); UnloadShader(postShader); UnloadShader(brightShader_); UnloadShader(blurShader_); }
  ready = false;
}

int Gfx::addMesh(Mesh m) { meshes_.push_back(m); return (int)meshes_.size() - 1; }

// Rounded boxes share ONE mesh: the vertex shader re-derives the corner arcs from the instance's size and a physical radius
// packed into `extra` (radius_cm * 64). That turns ~170 distinct bevel meshes (170 draw calls x3 passes x2 views) into one batch.
// rbox() therefore returns a virtual id that add() resolves.
int Gfx::rbox(float bx, float by, float bz) {
  auto q = [](float b) { return std::clamp((int)std::lround(b * 200.f), 1, 100); };
  if (rboxUnit_ < 0) rboxUnit_ = addMesh(genRBox(0.25f, 0.25f, 0.25f));
  return kRBoxVirt + (q(bx) * 128 + q(by)) * 128 + q(bz);
}

const Gfx::Bound& Gfx::boundOf(int mesh) {
  if ((int)bounds_.size() <= mesh) bounds_.resize(mesh + 1);
  Bound& b = bounds_[mesh];
  if (b.ready) return b;
  const Mesh& m = meshes_[mesh];
  V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
  for (int i = 0; i < m.vertexCount; i++) {
    V3 v{m.vertices[i * 3], m.vertices[i * 3 + 1], m.vertices[i * 3 + 2]};
    lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)}; hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
  }
  if (m.vertexCount == 0) { lo = {-1, -1, -1}; hi = {1, 1, 1}; }
  b.c = (lo + hi) * 0.5f;
  b.r = Vector3Length(hi - b.c) * 1.04f;
  b.ready = true;
  return b;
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
  // sun shadows from just outside the frustum still fall into view: widen by the shadow length of a tall object
  float sy = std::max(0.25f, std::fabs(nrm(light.sunDir).y));
  cullMargin_ = quality.shadowRes > 0 ? std::min(34.f, 9.f / sy) : 2.f;
  // side planes (inward normals): left, right, bottom, top, near
  V3 left = nrm(r + f * (th * asp)), right = nrm(r * -1.f + f * (th * asp));
  V3 bottom = nrm(u + f * th), top = nrm(u * -1.f + f * th);
  V3 nn[5] = {left, right, bottom, top, f};
  for (int i = 0; i < 5; i++) { cullPl_[i][0] = nn[i].x; cullPl_[i][1] = nn[i].y; cullPl_[i][2] = nn[i].z; cullPl_[i][3] = -Vector3DotProduct(nn[i], cam.position); }
  cullPl_[5][0] = 0; cullPl_[5][1] = 0; cullPl_[5][2] = 0; cullPl_[5][3] = 1e9f;
}

void Gfx::add(int mesh, const Xf& where, Color c, Mode mode, float extra) {
  if (pre.on && (mode == Mode::Shadow || mode == Mode::Add) && pre.flat) return;
  if (pre.on && pre.keep && !pre.keep(where.t)) return;
  const Xf xf = pre.on ? pre.xf * where : where;
  if (mesh >= kRBoxVirt) {
    int key = mesh - kRBoxVirt;
    float fx = (key / 16384) / 200.f, fy = ((key / 128) % 128) / 200.f, fz = (key % 128) / 200.f;
    float sx = Vector3Length(xf.x), sy = Vector3Length(xf.y), sz = Vector3Length(xf.z);
    float r = std::min({fx * sx, fy * sy, fz * sz, 0.5f * std::min({sx, sy, sz})});
    int qr = std::clamp((int)std::lround(r * 100.f), 1, 99);
    extra += 64.f * qr;
    mesh = rboxUnit_;
  }
  if (cullOn_ && mode != Mode::Sky && mode != Mode::SkyV) {
    const Bound& bd = boundOf(mesh);
    float sc = std::max({Vector3Length(xf.x), Vector3Length(xf.y), Vector3Length(xf.z)});
    float rad = bd.r * sc;
    if (rad < 60.f) {
      V3 w = xf.t + xf.x * bd.c.x + xf.y * bd.c.y + xf.z * bd.c.z;
      V3 d = w - cullCam_;
      float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
      bool keep = true;
      if (rad * cullK_ < 1.1f * dist) keep = false;                                  // under about a pixel: invisible
      else for (int i = 0; i < 5 && keep; i++) {
        float dd = cullPl_[i][0] * w.x + cullPl_[i][1] * w.y + cullPl_[i][2] * w.z + cullPl_[i][3];
        if (dd < -(rad + (i == 4 ? 0.f : cullMargin_))) keep = false;
      }
      if (!keep && (mode == Mode::Shadow || mode == Mode::Alpha || mode == Mode::Glow || mode == Mode::Add || mode == Mode::Glass)) { /* same rules */ }
      if (!keep) { culled++; return; }
    }
  }
  size_t need = (size_t)(mesh + 1) * (int)Mode::COUNT;
  if (batches_.size() < need) batches_.resize(need);
  int key = mesh * (int)Mode::COUNT + (int)mode;
  Batch& b = batches_[key];
  if (b.m.empty()) used_.push_back(key);
  Matrix m{};
  m.m0 = xf.x.x; m.m1 = xf.x.y; m.m2 = xf.x.z; m.m3 = c.r / 255.f;
  m.m4 = xf.y.x; m.m5 = xf.y.y; m.m6 = xf.y.z; m.m7 = c.g / 255.f;
  m.m8 = xf.z.x; m.m9 = xf.z.y; m.m10 = xf.z.z; m.m11 = c.b / 255.f;
  m.m12 = xf.t.x; m.m13 = xf.t.y; m.m14 = xf.t.z; m.m15 = extra;
  b.m.push_back(m);
}

void Gfx::prim(int p, V3 pos, V3 size, Color c, float yaw, Mode m, float extra) {
  Xf x = Xf::T(pos) * Xf::RY(yaw) * Xf::S(size.x, size.y, size.z);
  add(p, x, c, m, extra);
}

void Gfx::clearBatches() {
  if (std::getenv("CC_BATCHDBG")) { static int fr = 0; if (++fr % 120 == 0) { int rb = 0, other = 0, rbI = 0, otherI = 0; for (int k : used_) { int mesh = k / (int)Mode::COUNT; bool isR = mesh >= P_TUFT + 1 && false; (void)isR; if (mesh > (int)P_TUFT) { rb++; rbI += batches_[k].m.size(); } else { other++; otherI += batches_[k].m.size(); } } std::fprintf(stderr, "batches: dynamic-meshes %d (%d inst)  primitives %d (%d inst)\n", rb, rbI, other, otherI); } }
  for (int k : used_) { batches_[k].m.clear(); batches_[k].base = -1; }
  used_.clear();
  staged_ = false;
  cullOn_ = false;
}

void Gfx::beginFrame() {}

void Gfx::setMode(int m) { rlSetUniform(lMode, &m, SHADER_UNIFORM_INT, 1); }

void Gfx::uniforms(Camera3D cam, int vw, int vpH) {
  const Light& L = light;
  V3 sd = nrm(L.sunDir);
  rlSetUniform(lSunDir, &sd, SHADER_UNIFORM_VEC3, 1);
  rlSetUniform(lSunCol, &L.sunCol, SHADER_UNIFORM_VEC3, 1);
  rlSetUniform(lAmbSky, &L.ambSky, SHADER_UNIFORM_VEC3, 1);
  rlSetUniform(lAmbGround, &L.ambGround, SHADER_UNIFORM_VEC3, 1);
  rlSetUniform(lFogCol, &L.fogCol, SHADER_UNIFORM_VEC3, 1);
  float fr[2] = {L.fogNear, L.fogFar};
  rlSetUniform(lFogRange, fr, SHADER_UNIFORM_VEC2, 1);
  rlSetUniform(lCam, &cam.position, SHADER_UNIFORM_VEC3, 1);
  rlSetUniform(lRim, &L.rim, SHADER_UNIFORM_FLOAT, 1);
  rlSetUniform(lRimCol, &L.rimCol, SHADER_UNIFORM_VEC3, 1);
  rlSetUniform(lTime, &L.time, SHADER_UNIFORM_FLOAT, 1);
  rlSetUniform(lWet, &L.wet, SHADER_UNIFORM_FLOAT, 1);
  rlSetUniform(lGlowK, &L.glowK, SHADER_UNIFORM_FLOAT, 1);
  float wnd[2] = {L.wind.x, L.wind.y};
  rlSetUniform(lWind, wnd, SHADER_UNIFORM_VEC2, 1);
  V3 white{1, 1, 1};
  rlSetUniform(lTint, &white, SHADER_UNIFORM_VEC3, 1);
  float px = L.outlinePx * (vpH / 1080.f > 0.6f ? vpH / 1080.f : 0.6f);
  rlSetUniform(lOutline, &px, SHADER_UNIFORM_FLOAT, 1);
  float vp[2] = {(float)vw, (float)vpH};
  rlSetUniform(lViewport, vp, SHADER_UNIFORM_VEC2, 1);
  float on = shadowValid_ ? 1.f : 0.f;
  rlSetUniform(lShadowOn, &on, SHADER_UNIFORM_FLOAT, 1);
  float soft = quality.shadowSoft * 1.5f / std::max(1, shRes_) * (shadowRange / 46.f) * (shRes_ >= 2048 ? 2.0f : 1.0f);
  rlSetUniform(lShadowSoft, &soft, SHADER_UNIFORM_FLOAT, 1);
  rlSetUniformMatrix(lLightVP, lightVP_);
  int sh = 2;
  rlSetUniform(lShadow, &sh, SHADER_UNIFORM_INT, 1);
  // lamps: the 12 that matter most to this camera
  float lp[12 * 4] = {0}, lc[12 * 4] = {0};
  int n = 0;
  for (const PointLight& pl : L.lamps) {
    if (n >= std::min(12, quality.maxLights)) break;
    lp[n * 4] = pl.pos.x; lp[n * 4 + 1] = pl.pos.y; lp[n * 4 + 2] = pl.pos.z; lp[n * 4 + 3] = pl.radius;
    lc[n * 4] = pl.col.x; lc[n * 4 + 1] = pl.col.y; lc[n * 4 + 2] = pl.col.z; lc[n * 4 + 3] = 1.f;
    n++;
  }
  rlSetUniform(lLP, lp, SHADER_UNIFORM_VEC4, 12);
  rlSetUniform(lLC, lc, SHADER_UNIFORM_VEC4, 12);
  rlSetUniform(lNL, &n, SHADER_UNIFORM_INT, 1);
  rlSetUniform(lFocus, &fadeFocus, SHADER_UNIFORM_VEC3, 1);
  rlSetUniform(lFadeR, &fadeRadius, SHADER_UNIFORM_FLOAT, 1);
  rlSetUniform(lFS, fadeSpheres, SHADER_UNIFORM_VEC4, 8);
  rlSetUniform(lNFS, &nFadeSpheres, SHADER_UNIFORM_INT, 1);
}

void Gfx::drawBatch(int mesh, Batch& b) {
  if (b.m.empty() || b.base < 0) return;
  const Mesh& ms = meshes_[mesh];
  int n = (int)b.m.size();
  rlSetUniform(lBase, &b.base, SHADER_UNIFORM_INT, 1);
  int rb = mesh == rboxUnit_ ? 1 : 0;
  rlSetUniform(lRB, &rb, SHADER_UNIFORM_INT, 1);
  rlEnableVertexArray(ms.vaoId);
  if (ms.indices) rlDrawVertexArrayElementsInstanced(0, ms.triangleCount * 3, 0, n);
  else rlDrawVertexArrayInstanced(0, ms.vertexCount, n);
  rlDisableVertexArray();
  drawCalls++; instances += n;
}

// All instance matrices of a view live in one RGBA32F texture (4 texels each) that is uploaded once per view;
// every draw then only sets a base index. (raylib's DrawMeshInstanced rebuilt a VBO per call, and changing
// instance attribute pointers per draw is slow on macOS' GL-on-Metal.)
void Gfx::stageInstances() {
  if (staged_) return;
  staged_ = true;
  if (!instTex_[0]) {
    for (unsigned& t : instTex_) {
      t = rlLoadTexture(nullptr, INST_W, INST_H, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, 1);
      rlTextureParameters(t, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_NEAREST);
      rlTextureParameters(t, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_NEAREST);
      rlTextureParameters(t, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP);
      rlTextureParameters(t, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
    }
  }
  stage_.clear();
  const size_t cap = (size_t)INST_W / 4 * INST_H;
  for (int key : used_) {
    Batch& b = batches_[key];
    if (stage_.size() + b.m.size() > cap) { b.base = -1; continue; }
    b.base = (int)stage_.size();
    for (const Matrix& m : b.m) {   // field-name order (m0..m15), like MatrixToFloatV
      float16 f = MatrixToFloatV(m);
      std::memcpy(&stage_.emplace_back(), f.v, sizeof(Matrix));
    }
  }
  int rows = (int)((stage_.size() + 511) / 512);
  if (rows == 0) rows = 1;
  stage_.resize((size_t)rows * 512);
  instIdx_ = (instIdx_ + 1) % 4;
  rlUpdateTexture(instTex_[instIdx_], 0, 0, INST_W, rows, RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, stage_.data());
}

void Gfx::bindInstances() {
  rlActiveTextureSlot(1);
  rlEnableTexture(instTex_[instIdx_]);
  int slot = 1;
  rlSetUniform(lInst, &slot, SHADER_UNIFORM_INT, 1);
  rlActiveTextureSlot(2);
  glBindTexture(GL_TEXTURE_2D, shTex_);
  rlActiveTextureSlot(0);
}

void Gfx::drawModes(std::initializer_list<Mode> modes, int uniformMode, bool depthOnly) {
  (void)depthOnly;
  for (Mode m : modes) {
    if (uniformMode >= 0) setMode(uniformMode); else setMode(shaderMode(m));
    for (int key : used_) if (key % (int)Mode::COUNT == (int)m) drawBatch(key / (int)Mode::COUNT, batches_[key]);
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
  float R = shadowRange;
  V3 L = nrm(light.sunDir);
  V3 center = focus + V3{camFwd.x, 0, camFwd.z} * (R * 0.28f);
  V3 up = std::fabs(L.y) > 0.95f ? V3{0, 0, 1} : V3{0, 1, 0};
  V3 f = V3{-L.x, -L.y, -L.z};
  V3 r = nrm(Vector3CrossProduct(f, up));
  V3 u = Vector3CrossProduct(r, f);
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
  rlEnableShader(scene_.id);
  rlSetUniformMatrix(scene_.locs[SHADER_LOC_MATRIX_MVP], lightVP_);
  bindInstances();
  float tm = light.time;
  rlSetUniform(lTime, &tm, SHADER_UNIFORM_FLOAT, 1);
  drawModes({Mode::Toon, Mode::Soft, Mode::Lit}, 20);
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
  rlEnableShader(scene_.id);
  uniforms(cam, vw, vpH);
  rlSetUniformMatrix(scene_.locs[SHADER_LOC_MATRIX_MVP], MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
  bindInstances();
  // 0. backdrop: hills, clouds, sun (no depth, no fog)
  rlDisableDepthTest(); rlDisableDepthMask();
  drawModes({Mode::SkyV, Mode::Sky}, -1);
  rlEnableDepthTest(); rlEnableDepthMask();
  // 1. outlines (front faces culled so only the extruded back hull shows)
  rlSetCullFace(RL_CULL_FACE_FRONT);
  setMode(10);
  for (int key : used_) if (key % (int)Mode::COUNT == (int)Mode::Toon) drawBatch(key / (int)Mode::COUNT, batches_[key]);
  setMode(11);
  for (int key : used_) if (key % (int)Mode::COUNT == (int)Mode::Soft) drawBatch(key / (int)Mode::COUNT, batches_[key]);
  rlSetCullFace(RL_CULL_FACE_BACK);
  // 2. fills
  drawModes({Mode::Toon, Mode::Soft, Mode::VColor, Mode::Lit}, -1);
  rlDisableBackfaceCulling();
  drawModes({Mode::Foliage}, -1);
  // 3. soft shadows and transparent effects (no depth writes)
  rlDisableDepthMask();
  rlSetBlendMode(RL_BLEND_ALPHA);
  drawModes({Mode::Shadow, Mode::Glow, Mode::Alpha, Mode::Glass}, -1);
  rlSetBlendMode(RL_BLEND_ADDITIVE);
  drawModes({Mode::Add}, -1);
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlEnableBackfaceCulling();
  rlEnableDepthMask();
  rlDisableShader();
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

void Gfx::blurPass(Target& src, Target& dst, V2 dir) {
  BeginTextureMode(dst.rt());
  BeginShaderMode(blurShader_);
  float d[2] = {dir.x / (float)src.w, dir.y / (float)src.h};
  SetShaderValue(blurShader_, blDir, d, SHADER_UNIFORM_VEC2);
  Texture2D tex{src.color, src.w, src.h, 1, 7};
  DrawTexturePro(tex, Rectangle{0, 0, (float)src.w, -(float)src.h}, Rectangle{0, 0, (float)dst.w, (float)dst.h}, Vector2{0, 0}, 0.f, WHITE);
  EndShaderMode();
  EndTextureMode();
}

void Gfx::drawTargetToScreen(const Target& t, Rectangle dst, float flash, float damage, float desat, int slot) {
  if (postHook) { postHook(*this, t, dst); return; }
  const Light& L = light;
  slot = std::clamp(slot, 0, 1);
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
      BeginTextureMode(d.rt());
      BeginShaderMode(brightShader_);
      float tx[2] = {1.f / sw, 1.f / sh};
      SetShaderValue(brightShader_, bTexel, tx, SHADER_UNIFORM_VEC2);
      SetShaderValue(brightShader_, bThresh, &thr, SHADER_UNIFORM_FLOAT);
      Texture2D tex{srcTex, sw, sh, 1, 7};
      DrawTexturePro(tex, Rectangle{0, 0, (float)sw, -(float)sh}, Rectangle{0, 0, (float)d.w, (float)d.h}, Vector2{0, 0}, 0.f, WHITE);
      EndShaderMode();
      EndTextureMode();
    };
    down(t.color, t.w, t.h, B.half, L.bloomThreshold);
    down(B.half.color, B.half.w, B.half.h, B.quarter, 0.f);
    blurPass(B.quarter, B.quarterB, V2{1, 0}); blurPass(B.quarterB, B.quarter, V2{0, 1});
    down(B.quarter.color, B.quarter.w, B.quarter.h, B.eighth, 0.f);
    blurPass(B.eighth, B.eighthB, V2{1.5f, 0}); blurPass(B.eighthB, B.eighth, V2{0, 1.5f});
    blurPass(B.eighth, B.eighthB, V2{2.5f, 0}); blurPass(B.eighthB, B.eighth, V2{0, 2.5f});
  }
  gpuMark("bloom");
  toScreen();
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
  BeginShaderMode(postShader);
  Texture2D b1{doBloom ? B.quarter.color : t.color, 1, 1, 1, 7}, b2{doBloom ? B.eighth.color : t.color, 1, 1, 1, 7}, dp{t.depth, 1, 1, 1, 7};
  SetShaderValueTexture(postShader, pTex1, b1);
  SetShaderValueTexture(postShader, pTex2, b2);
  SetShaderValueTexture(postShader, pTex3, dp);
  Texture2D tex{t.color, t.w, t.h, 1, 7};
  DrawTexturePro(tex, Rectangle{0, 0, (float)t.w, -(float)t.h}, dst, Vector2{0, 0}, 0.f, WHITE);
  EndShaderMode();
  rlDrawRenderBatchActive();
  gpuMark("post");
}

}  // namespace cc
