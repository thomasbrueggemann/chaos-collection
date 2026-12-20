#include "sim/world.hpp"
#include "core/tuning.hpp"

namespace cc {

V3 Route::posAt(float s, float lat) const {
  if (pts.empty()) return V3{0, 0, 0};
  float f = clampf(s / step, 0.f, (float)(pts.size() - 1));
  int i = (int)f;
  if (i >= (int)pts.size() - 1) i = (int)pts.size() - 2;
  float t = f - i;
  V3 p = Vector3Lerp(pts[i].p, pts[i + 1].p, t);
  if (s > length) {  // extrapolate straight beyond the end
    float yaw = pts.back().yaw;
    p = pts.back().p + fwdFromYaw(yaw) * (s - length);
  }
  if (s < 0) {
    p = pts.front().p + fwdFromYaw(pts.front().yaw) * s;
  }
  float yaw = yawAt(s);
  return p + rightOf(yaw) * lat;
}
float Route::yawAt(float s) const {
  if (pts.empty()) return 0;
  float f = clampf(s / step, 0.f, (float)(pts.size() - 1));
  int i = (int)f;
  if (i >= (int)pts.size() - 1) return pts.back().yaw;
  float t = f - i;
  return pts[i].yaw + (pts[i + 1].yaw - pts[i].yaw) * t;
}
float Route::project(V3 p, float hint) const {
  int lo = 0, hi = (int)pts.size() - 1;
  if (hint >= 0) {
    lo = std::max(0, (int)(hint / step) - 30);
    hi = std::min((int)pts.size() - 1, (int)(hint / step) + 30);
  }
  int best = lo; float bd = 1e30f;
  for (int i = lo; i <= hi; i++) {
    float d = dist2XZ(pts[i].p, p);
    if (d < bd) { bd = d; best = i; }
  }
  // refine along tangent
  const PathPt& q = pts[best];
  V3 f = fwdFromYaw(q.yaw);
  float along = (p.x - q.p.x) * f.x + (p.z - q.p.z) * f.z;
  return clampf(q.s + along, -20.f, length + 40.f);
}
float Route::latOf(V3 p, float s) const {
  V3 c = posAt(s);
  V3 r = rightOf(yawAt(s));
  return (p.x - c.x) * r.x + (p.z - c.z) * r.z;
}

static Color jitter(Rng& rng, Color c, int a) {
  auto j = [&](int v) { return (unsigned char)std::clamp(v + rng.irange(-a, a), 0, 255); };
  return Color{j(c.r), j(c.g), j(c.b), 255};
}

void World::generate(uint64_t seed, int sh, bool) {
  shift = sh;
  Rng rng(seed * 2654435761ull + (uint64_t)sh * 977ull + 13);
  const Mood& m = mood(sh);
  int H = m.houses;
  float L = 50 + H * tune::STOP_LENGTH + 75;
  route = Route{};
  route.step = 3.f;
  // ---- centre line ----
  float yaw = 0, curv = 0, target = 0, segLeft = 0;
  V3 p{0, 0, 0};
  for (float s = 0; s <= L + 0.01f; s += route.step) {
    route.pts.push_back({p, yaw, s});
    if (segLeft <= 0) {
      segLeft = rng.range(50, 110);
      float k = rng.f();
      if (s < 50 || s > L - 90 || k < 0.3f) target = 0;
      else {
        target = rng.sign() * rng.range(1.f / 150.f, 1.f / 85.f);
        if (yaw > 0.75f) target = -std::fabs(target);
        if (yaw < -0.75f) target = std::fabs(target);
      }
    }
    curv += (target - curv) * 0.2f;
    yaw += curv * route.step;
    p = p + fwdFromYaw(yaw) * route.step;
    segLeft -= route.step;
  }
  route.length = L;
  dumpS = L - 38;
  street = streetName((int)(seed % 7) + sh);

  lots.clear(); stops.clear(); props.clear(); obstacles.clear();
  int sideStart = rng.chance(0.5f) ? 1 : -1;
  const Color walls[] = {{250, 220, 160, 255}, {160, 215, 245, 255}, {245, 170, 170, 255}, {190, 235, 170, 255},
                         {235, 200, 245, 255}, {255, 235, 140, 255}, {170, 230, 220, 255}, {255, 200, 140, 255}};
  const Color roofs[] = {{200, 70, 60, 255}, {90, 90, 170, 255}, {120, 80, 60, 255}, {70, 130, 90, 255}, {230, 130, 50, 255}};
  const Color doors[] = {{60, 120, 220, 255}, {230, 60, 80, 255}, {250, 200, 40, 255}, {90, 190, 90, 255}, {170, 80, 200, 255}};
  const ResKind kinds[] = {ResKind::Bathrobe, ResKind::GnomeFan, ResKind::PoolSleeper, ResKind::Yoga, ResKind::Griller,
                           ResKind::Kite, ResKind::Binocular};
  int grandmaAt = rng.irange(1, std::max(1, H - 2));

  auto makeLot = [&](float s, int side, int stop) {
    Lot l;
    l.stop = stop; l.side = side; l.s = s;
    float lateral = 18.5f + rng.range(-0.5f, 1.2f);
    l.hw = rng.range(5.0f, 6.0f); l.hd = rng.range(3.6f, 4.4f); l.hh = rng.range(3.4f, 5.2f);
    V3 c = route.posAt(s + rng.range(-1.5f, 1.5f), side * lateral);
    l.center = c;
    float ry = route.yawAt(s);
    V3 toRoad = rightOf(ry) * (float)(-side);
    l.yaw = yawFromDir(toRoad.x, toRoad.z);
    l.style = rng.i(5);
    l.wall = jitter(rng, walls[rng.i(8)], 8);
    l.roof = jitter(rng, roofs[rng.i(5)], 10);
    l.door = doors[rng.i(5)];
    l.trim = Color{250, 248, 240, 255};
    l.kerb = route.posAt(s, side * 7.6f);
    l.res = kinds[rng.i(7)];
    l.sign = rng.i(kSignCount);
    l.yardFront = 7.f;
    l.treeStyle = rng.i(3);
    int idx = (int)lots.size();
    lots.push_back(l);
    obstacles.push_back({c, lots.back().hw, lots.back().hd, l.yaw, false, 0, idx});
    return idx;
  };

  for (int k = 0; k < H; k++) {
    float s = 55 + k * tune::STOP_LENGTH;
    int side = (k % 2 == 0) ? sideStart : -sideStart;
    int li = makeLot(s, side, k);
    if (k == grandmaAt) { lots[li].res = ResKind::Grandma; lots[li].grandma = true; }
    Stop st;
    st.s = s - 1.0f; st.lot = li; st.side = side;
    st.pos = route.posAt(st.s, side * 2.9f);
    st.yaw = route.yawAt(st.s);
    stops.push_back(st);
    // the opposite lot and in-between lots are decor (a bonus bin or two, no stop)
    makeLot(s + 2, -side, -1);
    if (k < H - 1 || true) { makeLot(s + tune::STOP_LENGTH * 0.5f, side, -1); makeLot(s + tune::STOP_LENGTH * 0.5f + 1, -side, -1); }
  }
  // lots before the first stop and near the dump look lived-in too
  makeLot(30, sideStart, -1); makeLot(30, -sideStart, -1);

  // ---- scenery ----
  auto addProp = [&](PropKind k, V3 pos, float r = 0, float sc = 1, Color col = Color{255, 255, 255, 255}, int var = 0, float yw = 0) {
    Prop pr; pr.kind = k; pr.pos = pos; pr.r = r; pr.scale = sc; pr.col = col; pr.variant = var; pr.yaw = yw; pr.sway = rng.f() * TAU_F;
    props.push_back(pr);
    if (r > 0) obstacles.push_back({pos, 0, 0, 0, true, r, -1});
    return (int)props.size() - 1;
  };
  for (float s = 8; s < L - 12; s += 14.f) {
    for (int sd = -1; sd <= 1; sd += 2) {
      // keep the clearance where the truck parks (kerb) and lots overlap in front
      if (rng.chance(0.55f)) {
        float lat = sd * rng.range(8.2f, 9.6f);
        V3 pp = route.posAt(s + rng.range(-3.f, 3.f), lat);
        bool tooClose = false;
        for (const Stop& st : stops) if (distXZ(pp, st.pos) < 6.f) tooClose = true;
        if (!tooClose) {
          if (rng.chance(0.28f)) addProp(PropKind::Pine, pp, 0.6f, rng.range(0.9f, 1.3f), Color{50, 150, 80, 255});
          else addProp(PropKind::Tree, pp, 0.7f, rng.range(0.9f, 1.35f), jitter(rng, m.autumn ? Color{235, 130, 40, 255} : Color{90, 190, 70, 255}, 20), rng.i(3));
        }
      }
    }
  }
  for (float s = 12; s < L - 10; s += 26.f) {
    for (int sd = -1; sd <= 1; sd += 2) {
      V3 pp = route.posAt(s, sd * 5.6f);
      addProp(PropKind::Lamp, pp, 0.25f, 1, Color{70, 70, 80, 255}, 0, route.yawAt(s));
    }
  }
  for (const Stop& st : stops) {
    // a hydrant on the kerb near each stop so geysers always have somewhere to burst
    addProp(PropKind::Hydrant, route.posAt(st.s + 8.5f, st.side * 6.0f), 0.4f, 1, Color{235, 60, 50, 255});
  }
  for (float s = 20; s < L - 20; s += 31.f) {
    V3 pp = route.posAt(s, rng.sign() * rng.range(6.3f, 7.0f));
    bool tooClose = false;
    for (const Stop& st : stops) if (distXZ(pp, st.pos) < 7.f) tooClose = true;
    if (!tooClose) addProp(PropKind::Bush, pp, 0.8f, rng.range(0.8f, 1.2f), jitter(rng, Color{70, 170, 70, 255}, 15));
  }
  for (int i = 0; i < 50; i++) {  // flower patches and rocks, no collision
    float s = rng.range(6, L);
    float lat = rng.sign() * rng.range(7.5f, 14.f);
    PropKind k = rng.chance(0.7f) ? PropKind::Flowers : PropKind::Rock;
    V3 pp = route.posAt(s, lat);
    if (!pointInObstacle(pp, 1.5f)) addProp(k, pp, 0, rng.range(0.7f, 1.3f), Color{(unsigned char)rng.irange(200, 255), (unsigned char)rng.irange(80, 220), (unsigned char)rng.irange(80, 230), 255}, rng.i(4));
  }
  if (m.rain || m.autumn || true) {
    int n = m.rain ? 30 : (m.autumn ? 40 : 8);
    for (int i = 0; i < n; i++) {
      float s = rng.range(10, L);
      V3 pp = route.posAt(s, rng.range(-4.3f, 4.3f));
      Color col = m.rain ? Color{110, 130, 190, 255} : (m.autumn ? Color{220, 120, 30, 255} : Color{135, 190, 232, 255});
      addProp(m.rain ? PropKind::Puddle : (m.autumn ? PropKind::Leaf : PropKind::Puddle), pp, 0, rng.range(0.8f, 1.8f), col, rng.i(3), rng.f() * TAU_F);
    }
  }
  // dump gate and mounds
  addProp(PropKind::Gate, route.posAt(dumpS + 14, 0), 0, 1, Color{250, 200, 40, 255}, 0, route.yawAt(dumpS + 14));
  for (int sd = -1; sd <= 1; sd += 2) {
    V3 pp = route.posAt(dumpS + 14, sd * 7.5f);
    obstacles.push_back({pp, 0, 0, 0, true, 1.2f, -1});
  }
  for (int i = 0; i < 6; i++) {
    float lat = rng.sign() * rng.range(16.f, 34.f);
    addProp(PropKind::DumpHill, route.posAt(dumpS + rng.range(18.f, 50.f), lat), 0, rng.range(0.9f, 1.8f),
            jitter(rng, Color{150, 130, 110, 255}, 20), rng.i(3));
  }
  addProp(PropKind::Sign, route.posAt(2, 6.5f), 0, 1, Color{60, 120, 220, 255}, 0, route.yawAt(2));
  // junction stubs (side-road look) via barriers/cones near a couple of places
  for (int i = 0; i < 6; i++) {
    float s = rng.range(25, L - 60);
    V3 pp = route.posAt(s, rng.sign() * rng.range(3.5f, 4.2f));
    bool tooClose = false;
    for (const Stop& st : stops) if (distXZ(pp, st.pos) < 8.f) tooClose = true;
    if (!tooClose) addProp(PropKind::Cone, pp, 0.0f, 1, Color{255, 120, 30, 255});
  }
}

bool World::resolveCircle(V3& pos, float r, V3* normal) const {
  bool hit = false;
  for (const Obstacle& o : obstacles) {
    if (o.off) continue;
    if (o.circle) {
      float dx = pos.x - o.c.x, dz = pos.z - o.c.z;
      float rr = r + o.r;
      if (std::fabs(dx) > rr || std::fabs(dz) > rr) continue;
      float d2 = dx * dx + dz * dz;
      if (d2 < rr * rr) {
        float d = std::sqrt(d2);
        V3 n = d > 1e-4f ? V3{dx / d, 0, dz / d} : V3{1, 0, 0};
        pos.x = o.c.x + n.x * rr; pos.z = o.c.z + n.z * rr;
        if (normal) *normal = n;
        hit = true;
      }
    } else {
      float ext = std::max(o.hx, o.hz) * 1.5f + r;
      if (std::fabs(pos.x - o.c.x) > ext || std::fabs(pos.z - o.c.z) > ext) continue;
      V3 l = toLocal(pos, o.c, o.yaw);
      float cx = clampf(l.x, -o.hx, o.hx), cz = clampf(l.z, -o.hz, o.hz);
      float dx = l.x - cx, dz = l.z - cz;
      float d2 = dx * dx + dz * dz;
      if (d2 < r * r) {
        V3 nl;
        if (d2 > 1e-6f) { float d = std::sqrt(d2); nl = V3{dx / d, 0, dz / d}; l.x = cx + nl.x * r; l.z = cz + nl.z * r; }
        else {  // centre inside: push through nearest face
          float px = o.hx - std::fabs(l.x), pz = o.hz - std::fabs(l.z);
          if (px < pz) { nl = V3{l.x < 0 ? -1.f : 1.f, 0, 0}; l.x = (l.x < 0 ? -1 : 1) * (o.hx + r); }
          else { nl = V3{0, 0, l.z < 0 ? -1.f : 1.f}; l.z = (l.z < 0 ? -1 : 1) * (o.hz + r); }
        }
        V3 w = toWorld(l, o.c, o.yaw);
        pos.x = w.x; pos.z = w.z;
        if (normal) *normal = rotY(nl, o.yaw);
        hit = true;
      }
    }
  }
  return hit;
}

bool World::pointInObstacle(V3 p, float margin) const {
  V3 q = p;
  V3 q2 = p;
  bool h = resolveCircle(q2, margin);
  (void)q;
  return h;
}

bool World::segmentHitsObstacle(V3 a, V3 b, float margin) const {
  float d = distXZ(a, b);
  int n = std::max(1, (int)(d / 1.0f));
  for (int i = 0; i <= n; i++) {
    V3 p = Vector3Lerp(a, b, (float)i / n);
    if (pointInObstacle(p, margin)) return true;
  }
  return false;
}

}  // namespace cc
