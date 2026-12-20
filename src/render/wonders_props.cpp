// Wonders, drawing. See wonders_props.hpp. Same style as the secrets: round shapes, outlines from the toon pass, big eyes.
#include "render/wonders_props.hpp"
#include "sim/game.hpp"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color kWhite = C(250, 250, 246), kInk = C(34, 32, 42), kSkin = C(255, 206, 170), kRed = C(230, 60, 60), kGold = C(255, 205, 50);

struct Wx {
  DrawCtx& c; Xf b;
  Wx at(const Xf& x) const { Wx r = *this; r.b = b * x; return r; }
  Wx at(float x, float y, float z) const { return at(Xf::T(x, y, z)); }
  void add(int mesh, const Xf& x, Color col, Mode m = Mode::Toon, float ex = 0) const { c.g.add(mesh, b * x, col, m, ex); }
  void sph(float x, float y, float z, float sx, float sy, float sz, Color col) const { add(P_SPHERE, Xf::T(x, y, z) * Xf::S(sx * 2.f, sy * 2.f, sz * 2.f), col); }   // sizes are radii
  void sph(float x, float y, float z, float s, Color col) const { sph(x, y, z, s, s, s, col); }
  void box(float x, float y, float z, float sx, float sy, float sz, Color col, float yaw = 0, float rz = 0) const { add(P_BOX, Xf::T(x, y, z) * Xf::RY(yaw) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void cyl(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0) const { add(P_CYL, Xf::T(x, y, z) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void cone(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0) const { add(P_CONE, Xf::T(x, y, z) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void cap(float x, float y, float z, float sx, float sy, float sz, Color col, float rx = 0, float rz = 0, float ry = 0) const { add(P_CAPSULE, Xf::T(x, y, z) * Xf::RY(ry) * Xf::RX(rx) * Xf::RZ(rz) * Xf::S(sx, sy, sz), col); }
  void dome(float x, float y, float z, float sx, float sy, float sz, Color col) const { add(P_DOME, Xf::T(x, y, z) * Xf::S(sx, sy, sz), col); }
  void disc(float x, float y, float z, float d, Color col, Mode m = Mode::Lit) const { add(P_DISC, Xf::T(x, y, z) * Xf::S(d, 1, d), col, m); }
  void eyes(float x, float y, float z, float r, float sp, V2 look, float blink = 0.f) const { drawEyes(c.g, b * Xf::T(x, y, z), r, sp, look, V2{look.x * 0.8f, look.y}, blink); }
  void glow(float x, float y, float z, float size, Color col, float a) const { drawBillboard(c, b.apply(V3{x, y, z}), size, col, Mode::Add, a); }
};
static Wx wxAt(DrawCtx& c, V3 at, float yaw, float sc = 1.f) { return Wx{c, Xf::T(at) * Xf::RY(yaw) * Xf::S(sc)}; }

// ---------------------------------------------------------------------------------------------------------------------------------
// the house opens its eyes
void drawWonderEyes(DrawCtx& c, const WInst& i, const Lot& L) {
  const float t = i.t; if (t < 0) return; const float dur = wonderDef(WN_EYES).dur;
  const float open = smooth(t / 0.5f) * (1.f - smooth((t - (dur - 1.2f)) / 0.9f)); if (open < 0.03f) return;
  const Wx w = wxAt(c, V3{L.center.x, 0, L.center.z}, L.yaw);
  // frog eyes that pop up over the edge of the roof: nothing hides them there, whatever the front of the house looks like
  const float R = clampf(L.hw * 0.15f, 0.65f, 0.95f), y = L.hh + R * (1.5f * open - 0.6f), z = L.hd + 0.45f;
  const bool surprised = i.aux >= 0 && t - i.aux < 1.8f; const float wide = surprised ? 1.2f : 1.f;
  for (int k = -1; k <= 1; k += 2) {
    const float x = k * L.hw * 0.34f; const V3 e = w.b.apply(V3{x, y, z});
    float ok = open; if (k < 0 && t > 3.3f && t < 3.7f) ok = 0.f;                     // a wink with the left eye
    const V3 d = i.tgt - e; const float dl = std::max(0.5f, std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
    const float lx = clampf((d.x * std::cos(L.yaw) - d.z * std::sin(L.yaw)) / dl, -1.f, 1.f), ly = clampf(d.y / dl, -1.f, 1.f);
    const float shake = surprised ? std::sin(t * 40.f) * 0.02f : 0.f;
    w.sph(x + shake, y, z, R * 1.15f * wide, R * 1.3f * wide, R * 0.5f, kWhite);
    w.sph(x + shake + lx * R * 0.5f, y + ly * R * 0.4f, z + R * 0.38f, R * 0.5f * (surprised ? 0.7f : 1.f), R * 0.5f * (surprised ? 0.7f : 1.f), R * 0.3f, kInk);
    w.sph(x + lx * R * 0.5f + R * 0.16f, y + ly * R * 0.4f + R * 0.2f, z + R * 0.62f, R * 0.14f, kWhite);
    const float top = y + R * 1.3f * wide;
    if (ok < 0.6f && t > 1.f && t < 5.f) { w.sph(x, y, z + R * 0.06f, R * 1.22f * wide, R * 1.36f * wide, R * 0.72f, L.roof); w.box(x, y - R * 0.25f, z + R * 0.76f, R * 1.7f, R * 0.12f, R * 0.1f, kInk); }   // the lid
    w.cap(x, top + R * 0.45f + (1.f - ok) * R * 0.3f + (surprised ? R * 0.3f : 0.f), z + R * 0.3f, R * 0.18f, R * 1.7f, R * 0.18f, L.trim, 0, PI_F * 0.5f + k * (surprised ? -0.3f : 0.18f));
  }
  if (surprised) w.sph(0, y - R * 1.1f, z + 0.1f, R * 0.4f, R * 0.5f, R * 0.25f, kInk);     // an "o" of a mouth
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the sneezing tree
static bool treeBald(const WInst& i) { return i.t >= 1.15f && i.t < 3.75f; }
void wonderTreePre(DrawCtx& c, const WInst& i, const Prop& p) {
  const float t = i.t; if (t < 0) return;
  float a = 0;
  if (t < 1.0f) a = -0.085f * smooth(t) + std::sin(t * 41.f) * 0.014f * t;
  else if (t < 1.35f) a = lerpf(-0.085f, 0.15f, smooth((t - 1.f) / 0.35f));
  else a = 0.15f * std::exp(-(t - 1.35f) * 3.2f) * std::cos((t - 1.35f) * 13.f);
  const float pop = t > 3.75f && t < 4.35f ? 0.07f * std::sin((t - 3.75f) / 0.6f * PI_F) : 0.f;
  c.g.pre = Gfx::Pre{}; c.g.pre.on = true;
  c.g.pre.xf = Xf::T(p.pos) * Xf::RY(i.yaw) * Xf::RX(a) * Xf::S(1.f - pop * 0.6f, 1.f + pop, 1.f - pop * 0.6f) * Xf::RY(-i.yaw) * Xf::T(V3{-p.pos.x, 0, -p.pos.z});
  if (treeBald(i)) { const float yc = 2.3f * p.scale; c.g.pre.keep = [yc](V3 q) { return q.y < yc; }; }
}
void drawWonderTree(DrawCtx& c, const WInst& i, const Prop& p) {
  const float t = i.t; if (t < 0.4f) return; const float sc = p.scale;
  if (t < 4.f) {                                                      // a face on the trunk: it tries not to look at anybody
    const float y = 1.95f * sc; const Wx f = wxAt(c, p.pos + v3(0, y, 0), i.yaw);
    const float sq = t < 1.3f ? smooth((t - 0.4f) / 0.6f) : 0.f;       // squeezed shut before the sneeze
    const V2 look = t > 1.5f ? V2{-0.7f, 0.1f} : V2{0, 0};
    const float r = 0.12f * sc;
    f.eyes(0, 0.1f * sc, 0.3f * sc, r, 0.12f * sc, look, sq);
    f.sph(-0.2f * sc, -0.05f * sc, 0.27f * sc, 0.07f * sc, 0.045f * sc, 0.03f * sc, C(255, 130, 150)); f.sph(0.2f * sc, -0.05f * sc, 0.27f * sc, 0.07f * sc, 0.045f * sc, 0.03f * sc, C(255, 130, 150));
    if (t > 1.05f && t < 1.45f) f.sph(0, -0.16f * sc, 0.3f * sc, 0.09f * sc, 0.11f * sc, 0.04f * sc, kInk);
    else f.sph(0, -0.14f * sc, 0.3f * sc, 0.06f * sc, 0.025f * sc, 0.03f * sc, kInk);
  }
  if (t < 1.1f || t > 3.9f) return;
  const V3 top = p.pos + v3(0, 3.4f * sc, 0);
  for (int k = 0; k < 16; k++) {
    const float a = k * 2.399f + i.rnd * 6.f, r = (2.0f + 0.3f * (k % 7)) * sc, st = (k % 5) * 0.05f;
    const V3 s0 = top + v3(std::cos(a) * 0.7f * sc, (k % 3) * 0.5f - 0.5f, std::sin(a) * 0.7f * sc), lp = p.pos + v3(std::cos(a) * r, 0.1f, std::sin(a) * r);
    V3 pos; float size = 1.f;
    if (t < 2.6f) { const float u = smooth((t - 1.1f - st) / 0.9f); pos = s0 + (lp - s0) * u; pos.y += 2.2f * std::sin(u * PI_F) * sc + (u >= 1.f ? std::sin(t * 3.f + k) * 0.03f : 0.f); pos.x += std::sin(t * 9.f + k) * 0.15f * (1.f - u); }
    else { const float u = smooth((t - 2.6f - st * 2.f) / 1.0f), sp = a + 3.f * u; const V3 q = lp + (s0 - lp) * u; const float rr = (1.f - u) * r;
      pos = V3{p.pos.x + (q.x - p.pos.x) * 0.4f + std::cos(sp) * rr * 0.6f, q.y + 1.3f * std::sin(u * PI_F), p.pos.z + (q.z - p.pos.z) * 0.4f + std::sin(sp) * rr * 0.6f}; size = 1.f - smooth((u - 0.8f) * 5.f); }
    if (size < 0.05f) continue;
    const Color col = k % 3 == 0 ? mixcol(p.col, C(230, 220, 90), 0.3f) : (k % 3 == 1 ? p.col : mulc(p.col, 0.82f));
    c.g.add(P_SPHERE, Xf::T(pos) * Xf::RY(k + t * 3.f) * Xf::RX(t * 4.f + k) * Xf::S(0.55f * size, 0.1f * size, 0.38f * size), col, Mode::Toon);
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// tiny people in the lamp post
static void tiny(const Wx& s, Color coat, Color hat, float arm, bool back) {      // a little person, about 0.5 m tall
  s.cone(0, 0.17f, 0, 0.26f, 0.34f, 0.26f, coat); s.sph(0, 0.4f, 0, 0.17f, kSkin); s.sph(0, 0.35f, back ? -0.05f : 0.07f, 0.16f, 0.14f, 0.1f, kWhite);
  s.cone(0, 0.6f, 0, 0.2f, 0.3f, 0.2f, hat); if (!back) s.eyes(0, 0.42f, 0.13f, 0.035f, 0.045f, V2{0, 0});
  s.sph(-0.15f, 0.2f, 0.04f, 0.07f, kSkin); s.sph(0.15f, 0.2f + arm * 0.2f, 0.04f, 0.07f, kSkin);
}
void drawWonderLamp(DrawCtx& c, const WInst& i, const Prop& p) {
  const float t = i.t; if (t < 0) return;
  const float dur = wonderDef(WN_LAMP).dur; const bool flagged = i.aux2 >= 0; const float f = flagged ? t - i.aux2 : -1.f;
  const float endAt = flagged ? i.aux2 + 4.f : dur;
  const float closeU = smooth((t - (endAt - 1.2f)) / 0.6f);
  const float big = 1.7f; const Wx w = wxAt(c, p.pos, i.yaw, big);   // big enough to be seen on half a television
  // the lamp turns its light on, flickering at first
  const float fl = t < 0.9f ? (std::sin(t * 31.f) > 0 ? 1.f : 0.2f) * smooth(t * 3.f) : 1.f;
  const Wx head = wxAt(c, p.pos + V3{std::cos(p.yaw), 0, -std::sin(p.yaw)} * 1.05f + v3(0, 4.15f, 0), 0);
  head.glow(0, 0, 0, 7.5f, C(255, 226, 150), 0.5f * fl);
  const float open = smooth((t - 0.9f) / 0.5f) * (1.f - closeU);
  w.box(0, 0.33f, 0.255f, 0.24f, 0.42f, 0.02f, C(30, 24, 34));
  if (open > 0.05f) w.glow(0, 0.33f, 0.4f, 1.1f * open, C(255, 210, 120), 0.7f);
  w.at(Xf::T(-0.12f, 0.33f, 0.27f) * Xf::RY(-open * 1.9f)).box(0.12f, 0, 0, 0.24f, 0.42f, 0.035f, C(250, 196, 70));
  w.sph(0.07f, 0.33f, 0.3f, 0.025f, C(120, 70, 30));
  if (t < 1.4f) return;
  // the person walks out with a bin, puts it down, goes back and waves
  const float binZ = 1.25f / big; float px = 0.3f, pz = 0.3f, face = 0.f; bool carry = false, back = false;
  if (t < 3.2f) { const float u = smooth((t - 1.4f) / 1.8f); pz = 0.3f + (binZ - 0.35f - 0.3f) * u; carry = true; face = 0.f; }
  else { const float u = smooth((t - 3.4f) / 1.2f); pz = lerpf(binZ - 0.35f, 0.34f, u); face = u < 1.f ? PI_F : 0.f; if (u >= 1.f) { face = 0.f; } }
  const float hop = std::fabs(std::sin(t * 9.f)) * ((t < 3.2f || (t > 3.4f && t < 4.6f)) ? 0.05f : 0.f);
  const bool inDoor = t > 4.6f;
  if (flagged && f > 0.3f) { pz = 0.5f; px = 0.3f; face = 0.f; }
  (void)back;
  const float vis = inDoor && closeU > 0.6f ? 0.f : 1.f;
  if (vis > 0) {
    const float wave = (t > 4.6f || flagged) ? std::max(0.f, std::sin(t * 9.f)) : 0.f;
    const Wx pp = w.at(Xf::T(px * 0.f, hop + (flagged ? std::fabs(std::sin(f * 10.f)) * 0.14f : 0.f), pz) * Xf::RY(face));
    tiny(pp, C(70, 130, 220), kRed, wave, face > 1.f);
    if (carry && t < 3.2f) pp.cyl(0, 0.2f, 0.28f, 0.17f, 0.2f, 0.17f, C(60, 150, 80));
  }
  // the bin on the pavement, with its flag
  if (t >= 3.2f) {
    const float pop = std::min(1.f, (t - 3.2f) / 0.25f), shrink = flagged ? 1.f : 1.f - smooth((t - (dur - 1.8f)) / 1.2f), s = (1.f + 0.2f * std::sin(pop * PI_F)) * shrink;
    const Wx b = w.at(Xf::T(0, 0, binZ) * Xf::S(s));
    b.cyl(0, 0.17f, 0, 0.19f, 0.34f, 0.19f, C(60, 150, 80)); b.cyl(0, 0.35f, 0, 0.21f, 0.04f, 0.21f, C(40, 110, 60)); b.sph(0.1f, 0.27f, 0.1f, 0.05f, C(250, 220, 90));
    if (flagged) {
      const float u = smooth(f / 0.35f) * (1.f + 0.12f * std::sin(f * 9.f) * std::exp(-f * 2.f));
      b.cyl(0.0f, 0.35f + 0.5f * u, 0, 0.018f, 1.0f * u, 0.018f, C(230, 230, 230));
      if (u > 0.3f) { const float wv = std::sin(f * 7.f) * 0.2f; b.box(0.17f, 0.92f * u + 0.15f, wv * 0.05f, 0.32f, 0.2f, 0.02f, C(255, 90, 120), wv); b.sph(0.17f, 0.92f * u + 0.15f, 0.03f + wv * 0.05f, 0.07f, C(255, 235, 240)); }
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the zebra crossing that is a sleeping zebra
void drawWonderZebra(DrawCtx& c, const WInst& i) {
  const float t = std::max(0.f, i.t); const bool lying = i.t < 0;
  const float up = smooth((t - 1.4f) / 1.2f), lift = smooth((t - 0.3f) / 0.9f), graze = smooth((t - 5.8f) / 0.6f) * (1.f - smooth((t - 10.6f) / 0.5f));
  const bool move = i.stage == 1;
  const Wx z = wxAt(c, i.tgt, lying ? yawFromDir(fwdFromYaw(i.rnd + PI_F * 0.5f).x * i.aux, fwdFromYaw(i.rnd + PI_F * 0.5f).z * i.aux) : i.yaw);
  const float hy = lerpf(0.2f, 0.62f, up), hx = lerpf(1.15f, 0.55f, up), hz = 1.8f, yb = lerpf(0.2f, 1.1f, up) + (move ? std::sin(t * 12.f) * 0.04f : 0.f);
  z.disc(0, 0.03f, 0, 5.2f * (1.f - up * 0.5f), C(0, 0, 0), Mode::Shadow);
  z.sph(0, yb, 0, hx, hy, hz, kWhite);
  for (int k = -3; k <= 3; k++) {                                   // stripes: slices of the same ellipsoid
    const float zz = k * 0.46f, s = std::sqrt(std::max(0.f, 1.f - sqr(zz / hz))); if (s < 0.2f) continue;
    z.sph(0, yb, zz, hx * s + 0.02f, hy * s + 0.02f, 0.17f, kInk);
  }
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) {   // legs: folded away while it sleeps
    const float Lh = lerpf(0.06f, 1.0f, up), sw = move ? std::sin(t * 12.f + (sx * sz > 0 ? 0.f : PI_F)) * 0.55f : 0.f;
    const Wx l = z.at(Xf::T(sx * hx * 0.55f, yb - hy * 0.4f, sz * 0.95f) * Xf::RX(sw));
    l.cap(0, -Lh * 0.5f + 0.05f, 0, 0.24f, Lh * 0.9f, 0.24f, kWhite); l.cyl(0, -Lh + 0.05f, 0, 0.28f, 0.14f, 0.28f, kInk);
    if (Lh > 0.4f) l.cyl(0, -Lh * 0.5f, 0, 0.255f, 0.1f, 0.255f, kInk);
  }
  // neck and head
  float a = lerpf(-0.12f, 1.0f, lift) * (1.f - graze) + (-0.85f) * graze; if (t > 12.f) a = 0.55f; if (up > 0.5f && !graze && t < 11.f) a = 0.75f + std::sin(t * 1.7f) * 0.08f;
  const V3 nd{0, std::sin(a), std::cos(a)}; const float nl = 1.15f;
  const Wx n = z.at(0, yb + hy * 0.5f, hz * 0.8f);
  n.cap(0, nd.y * nl * 0.5f, nd.z * nl * 0.5f, 0.45f, nl * 1.1f, 0.45f, kWhite, PI_F * 0.5f - a);
  const V3 hp{0, nd.y * nl, nd.z * nl};
  const Wx h = n.at(Xf::T(hp.x, hp.y, hp.z) * Xf::RX(-a * 0.8f));
  const bool yawn = t > 0.4f && t < 1.4f;
  h.sph(0, 0, 0.1f, 0.5f, 0.45f, 0.68f, kWhite); h.sph(0, -0.1f, 0.68f, 0.3f, 0.27f, 0.28f, C(230, 200, 190)); for (int k = -1; k <= 1; k += 2) h.sph(k * 0.11f, -0.04f, 0.93f, 0.045f, kInk);
  for (int k = 0; k < 3; k++) { const float dz = -0.42f + k * 0.24f, s = std::sqrt(1.f - sqr(dz / 0.68f)); h.sph(0, 0, 0.1f + dz, 0.5f * s + 0.015f, 0.45f * s + 0.015f, 0.055f, kInk); }
  if (yawn) h.sph(0, -0.2f, 0.52f, 0.18f, 0.12f * std::sin((t - 0.4f) / 1.f * PI_F), 0.16f, C(120, 40, 60));
  for (int k = -1; k <= 1; k += 2) { h.cone(k * 0.3f, 0.52f, -0.1f, 0.26f, 0.46f, 0.16f, kWhite, 0, -k * 0.35f); h.cone(k * 0.3f, 0.5f, -0.02f, 0.15f, 0.34f, 0.1f, kInk, 0, -k * 0.35f); h.box(k * 0.06f, 0.15f, 0.25f, 0.12f, 0.03f, 0.1f, kInk, 0, k * 0.2f); h.box(k * 0.22f, 0.0f, 0.15f, 0.04f, 0.3f, 0.3f, kInk); }
  h.eyes(0, 0.2f, 0.62f, 0.17f, 0.2f, V2{0, -0.1f}, t < 0.55f ? 1.f : (std::fmod(t, 3.f) > 2.88f ? 1.f : 0.f));
  for (int k = 0; k < 5; k++) n.box(0, nd.y * nl * (0.15f + k * 0.18f) + 0.12f, nd.z * nl * (0.15f + k * 0.18f) - 0.22f, 0.14f, 0.26f, 0.22f, kInk, 0, 0);   // mane
  // tail
  const Wx tl = z.at(Xf::T(0, yb + 0.1f, -hz + 0.05f) * Xf::RZ(std::sin(t * (move ? 9.f : 3.f)) * 0.35f) * Xf::RX(lerpf(1.35f, 0.45f, up)));
  tl.cap(0, -0.35f, 0, 0.1f, 0.75f, 0.1f, kWhite); tl.sph(0, -0.78f, 0, 0.13f, 0.2f, 0.13f, kInk);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the whale in the lawn
void drawWonderWhale(DrawCtx& c, const WInst& i) {
  const float t = i.t; if (t < 0) return; const Wx w = wxAt(c, i.pos, i.yaw);
  const float rise = smooth((t - 1.4f) / 1.2f) * (1.f - smooth((t - 5.6f) / 1.3f));
  const float mound = (t < 1.4f ? smooth(t / 1.2f) : 1.f) * (1.f - smooth((t - 6.8f) / 1.2f));
  if (mound > 0.02f) {                                                  // the lawn heaves, then settles
    const float sh = t < 1.4f ? std::sin(t * 45.f) * 0.03f : 0.f;
    w.disc(0, 0.04f, 0, 5.4f * mound, C(112, 78, 48)); w.disc(0, 0.06f, 0, 4.0f * mound, C(96, 66, 42));
    if (rise < 0.5f) w.sph(sh, 0.0f, 0, 1.5f * mound, 0.45f * mound * (1.f - rise), 2.4f * mound, C(104, 170, 80));
    for (int k = 0; k < 6; k++) w.sph(std::cos(k * 1.05f) * 2.6f * mound, 0.1f, std::sin(k * 1.05f) * 1.7f * mound, 0.3f, 0.18f, 0.3f, C(100, 70, 46));
  }
  if (rise < 0.03f) return;
  const bool dive = t > 5.6f; const float tilt = dive ? 0.5f * smooth((t - 5.6f) / 1.2f) : -0.3f * (1.f - smooth((t - 1.4f) / 1.4f));
  const float y = -2.0f + 2.95f * rise + (t > 3.f && !dive ? std::sin(t * 1.6f) * 0.06f : 0.f);
  const Wx b = w.at(Xf::T(0, y, 0) * Xf::RX(tilt));
  const Color blue = C(72, 148, 226), pale = C(232, 240, 252);
  b.sph(0, 0, 0, 1.35f, 1.2f, 2.3f, blue); b.sph(0, -0.45f, 0.2f, 1.2f, 0.85f, 2.0f, pale);
  b.sph(0, 0.05f, -2.0f, 0.6f, 0.55f, 1.0f, blue); b.sph(0, 0.35f, -2.8f, 0.4f, 0.4f, 0.7f, blue);
  const float fl = std::sin(t * 2.2f) * 0.2f;
  for (int k = -1; k <= 1; k += 2) b.sph(k * 0.7f, 0.85f + fl * 0.2f, -3.3f, 0.75f, 0.1f, 0.4f, blue);   // flukes
  for (int k = -1; k <= 1; k += 2) {
    const float wave = (t > 3.2f && t < 5.4f && k > 0) ? std::sin(t * 7.f) * 0.5f : 0.f;
    b.cap(k * 1.25f, -0.35f, 0.5f, 0.17f, 1.1f, 0.3f, blue, 0, k * (1.0f + wave));
    const Wx e = b.at(Xf::T(k * 1.12f, 0.25f, 1.2f) * Xf::RY(k * 1.3f)); const float blink = (t > 4.0f && t < 4.3f && k < 0) ? 1.f : (std::fmod(t, 3.f) > 2.88f ? 1.f : 0.f);
    e.eyes(0, 0, 0.05f, 0.17f, 0.15f, V2{0.3f * k, 0.1f}, blink);
    e.sph(0.0f, -0.4f, 0.0f, 0.2f, 0.12f, 0.1f, C(255, 150, 160));
    b.cap(k * 0.0f, -0.35f, 1.7f, 0.05f, 1.2f, 0.05f, kInk, 0, PI_F * 0.5f + k * 0.2f, 0);
  }
  b.cap(0, -0.32f, 2.05f, 0.05f, 1.5f, 0.05f, kInk, 0, PI_F * 0.5f);                                    // a happy mouth
  b.cyl(0, 1.2f, 0.9f, 0.3f, 0.12f, 0.3f, C(40, 90, 150));
  if (t > 2.7f && t < 5.0f) for (int k = 0; k < 10; k++) {              // the spout
    const float u = std::fmod((t - 2.7f) * 1.3f + k * 0.1f, 1.f), hgt = 3.4f * 4.f * u * (1.f - u) * std::min(1.f, (5.0f - t) * 1.2f);
    const float sp = std::sin(k * 2.4f) * u * 1.1f, sp2 = std::cos(k * 2.4f) * u * 1.1f;
    b.add(P_SPHERE, Xf::T(sp, 1.3f + hgt, 0.9f + sp2) * Xf::S(0.17f), C(150, 210, 255), Mode::Toon);
  }
  if (t > 1.4f && t < 3.f) w.add(P_TORUS, Xf::T(0, 0.08f, 0) * Xf::S(2.4f + (t - 1.4f) * 1.5f, 0.2f, 2.0f + (t - 1.4f) * 1.2f), C(220, 240, 255), Mode::Alpha, 0.5f * (1.f - (t - 1.4f) / 1.6f));
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the bird that nests on your head
void drawWonderBird(DrawCtx& c, const WInst& i) {
  const float t = i.t; if (t < 0) return; const V3 head = i.tgt; const bool left = i.aux2 >= 0; const float lu = left ? (t - i.aux2) / 1.3f : 0.f;
  const float S = 1.25f;
  const Color blue = C(70, 150, 235), bell = C(250, 240, 220);
  const float nestU = left ? 1.f - smooth(lu * 4.f) : smooth((t - 1.5f) / 0.6f);
  if (nestU > 0.03f) {
    const Wx n = wxAt(c, head + v3(0, 0.02f, 0), 0, S * nestU);
    n.add(P_TORUS, Xf::T(0, 0.06f, 0) * Xf::S(0.3f, 0.2f, 0.3f), C(150, 104, 60)); n.cyl(0, 0.04f, 0, 0.26f, 0.06f, 0.26f, C(120, 80, 48));
    const int tw = t < 2.4f ? 1 : (t < 3.3f ? 2 : 3);
    for (int k = 0; k < 3 + tw * 2; k++) n.cap(std::cos(k * 1.4f) * 0.28f, 0.1f + (k % 2) * 0.04f, std::sin(k * 1.4f) * 0.28f, 0.025f, 0.24f, 0.025f, C(170, 120, 70), PI_F * 0.5f, 0, k * 1.4f + 1.57f);
    if (i.stage >= 2 && i.stage < 3) { n.sph(0, 0.16f, 0, 0.11f, 0.14f, 0.11f, C(255, 246, 225)); n.sph(0.04f, 0.2f, 0.06f, 0.025f, C(150, 190, 240)); n.sph(-0.04f, 0.14f, 0.07f, 0.025f, C(150, 190, 240)); }
    if (i.stage >= 3) {                                                 // the egg hatches: two shells and a yellow chick
      const float h = smooth((t - 8.2f) / 0.4f);
      n.dome(0, 0.1f, 0, 0.12f, 0.1f, 0.12f, C(255, 246, 225)); n.add(P_DOME, Xf::T(0.1f, 0.2f + h * 0.05f, 0) * Xf::RZ(-1.2f) * Xf::S(0.1f, 0.08f, 0.1f), C(255, 246, 225));
      n.sph(0, 0.12f + h * 0.1f + std::fabs(std::sin(t * 6.f)) * 0.03f, 0, 0.1f, 0.1f, 0.1f, C(255, 220, 60)); n.cone(0, 0.12f + h * 0.1f, 0.12f, 0.04f, 0.05f, 0.05f, C(255, 140, 40), PI_F * 0.5f);
      n.eyes(0, 0.16f + h * 0.1f, 0.1f, 0.025f, 0.03f, V2{0, 0}, 0.f);
    }
  }
  // the bird itself
  V3 pos = head + v3(0, 0.3f * S, 0); float flap = 0.f, face = 0.f;
  if (t < 1.5f) { const float u = smooth(t / 1.5f), r = 3.2f * (1.f - u), a = t * 3.f + i.rnd * 6.f; pos = head + v3(std::cos(a) * r, 0.3f * S + 4.f * std::pow(1.f - u, 1.6f), std::sin(a) * r); flap = 1.f; face = a + PI_F * 0.5f; }
  else if (left) { const float u = lu; pos = head + v3(u * 2.2f, 0.3f * S + u * 4.f * (0.5f + u), u * 1.2f); flap = 1.f; face = 0.9f; if (u > 1.f) return; }
  else if (i.stage >= 3) { pos = head + v3(0.42f * S, 0.12f * S, 0.1f); face = -1.2f; }
  else if (i.stage == 2) pos = head + v3(0, 0.26f * S, 0);
  else pos = head + v3(0, 0.28f * S + std::fmod(t, 0.9f) < 0.2f ? -0.06f : 0.f, 0);
  const Wx b = wxAt(c, pos + v3(0, std::fabs(std::sin(t * 4.f)) * (flap > 0 ? 0.f : 0.02f), 0), face, S * 0.75f);
  const float sit = (i.stage == 2 && !left) ? 0.85f : 1.f;
  b.sph(0, 0.2f, 0, 0.22f, 0.2f * sit, 0.27f, blue); b.sph(0, 0.14f, 0.05f, 0.17f, 0.13f, 0.2f, bell);
  b.sph(0, 0.38f, 0.16f, 0.16f, 0.16f, 0.16f, blue); b.cone(0, 0.36f, 0.34f, 0.045f, 0.1f, 0.045f, C(255, 160, 50), PI_F * 0.5f);
  b.eyes(0, 0.42f, 0.27f, 0.03f, 0.045f, V2{0, 0}, left ? 0.f : (std::fmod(t, 3.f) > 2.85f ? 1.f : 0.f));
  b.cone(0, 0.25f, -0.32f, 0.1f, 0.3f, 0.06f, C(40, 100, 190), -PI_F * 0.5f - 0.3f);
  for (int k = -1; k <= 1; k += 2) b.sph(k * 0.2f, 0.24f + (flap > 0 ? std::sin(t * 32.f) * 0.14f * k : 0.f), 0, 0.05f, 0.18f, 0.2f, C(50, 120, 215));
  if (i.stage >= 3 && !left) b.sph(0.0f, 0.5f + std::sin(t * 3.f) * 0.02f, 0.16f, 0.07f, C(255, 110, 150));
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the shadow that does its own thing
void drawWonderShadow(DrawCtx& c, const WInst& i, V3 foot, float camYaw) {
  const float t = i.t; if (t < 0) return;
  const float out = t < 5.2f ? smooth(t / 0.8f) : 1.f - smooth((t - 5.2f) / 0.7f); if (out < 0.02f) return;
  const float al = 0.62f * std::min(1.f, out * 1.5f);
  const V3 rt{std::cos(camYaw), 0, -std::sin(camYaw)};
  const V3 at = foot + rt * (1.7f * out) + v3(0, 0.05f, 0);
  const bool wave = t > 0.8f && t < 2.6f, dance = t > 2.6f && t < 4.4f;
  const float w1 = wave ? std::sin(t * 10.f) * 0.35f : 0.f, d = dance ? std::sin(t * 8.f) : 0.f;
  const Xf F = Xf::T(at) * Xf::RY(camYaw + d * 0.35f) * Xf::S(1.f, 1.f, 1.5f) * Xf::T(0, 0, dance ? std::fabs(std::sin(t * 8.f)) * 0.12f : 0.f);
  auto blob = [&](float x, float z, float wx, float wz, float ry) { c.g.add(P_DISC, F * Xf::T(x, 0, z) * Xf::RY(ry) * Xf::S(wx * 1.75f, 1, wz * 1.4f), C(0, 0, 0), Mode::Shadow, al); };
  auto limb = [&](float x0, float z0, float ry, float len, float w) { blob(x0 + std::sin(ry) * len * 0.5f, z0 + std::cos(ry) * len * 0.5f, w, len, ry); };
  blob(0, 1.05f, 0.46f, 0.42f, 0); blob(0, 0.38f, 0.62f, 1.05f, 0);                  // head, body
  for (int k = -1; k <= 1; k += 2) {
    const float step = dance ? std::sin(t * 8.f + (k > 0 ? 0.f : PI_F)) * 0.25f : 0.f;
    limb(k * 0.14f, -0.05f + step, PI_F + k * 0.1f, 0.7f, 0.2f);                       // legs
    const float ry = (k > 0 && wave) ? 0.7f + w1 * k : (dance ? k * (0.8f + 0.7f * std::sin(t * 8.f + k)) : k * 2.85f);
    limb(k * 0.3f, 0.65f, ry, 0.75f, 0.17f);                                           // arms
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the ducklings
void drawWonderDucks(DrawCtx& c, const Wonders& W, const WInst& i) {
  if (i.t < 0) return;
  for (int k = 0; k < 4; k++) {
    const V3 p = W.duck[k]; if (distXZ(p, c.cam) > 70.f) continue;
    const float sp = W.duckSp[k], moving = sat(sp / 1.5f), ph = c.time * 10.f + k * 1.7f, air = W.duckHop[k];
    const float bob = (moving > 0.1f ? std::fabs(std::sin(ph)) * 0.05f * moving : 0.f) + air;
    c.g.add(P_DISC, Xf::T(p.x, 0.03f, p.z) * Xf::S(1.0f * (1.f - air * 0.3f), 1, 1.0f * (1.f - air * 0.3f)), C(0, 0, 0), Mode::Shadow, 0.5f);
    const Wx d = wxAt(c, V3{p.x, bob, p.z}, W.duckYaw[k], 1.4f).at(Xf::RZ(std::sin(ph) * 0.12f * moving));
    d.sph(0, 0.27f, -0.02f, 0.3f, 0.26f, 0.37f, C(255, 214, 60)); d.sph(0, 0.2f, 0.08f, 0.22f, 0.15f, 0.26f, C(255, 232, 130));
    d.sph(0, 0.55f, 0.2f, 0.19f, 0.19f, 0.19f, C(255, 220, 70)); d.sph(0, 0.5f, 0.38f, 0.1f, 0.045f, 0.1f, C(255, 140, 40));
    d.sph(0, 0.28f, -0.4f, 0.1f, 0.1f, 0.12f, C(255, 214, 60));
    d.eyes(0, 0.6f, 0.3f, 0.035f, 0.065f, V2{0, 0}, std::fmod(c.time + k, 3.7f) > 3.6f ? 1.f : 0.f);
    for (int s = -1; s <= 1; s += 2) {
      d.sph(s * 0.12f, 0.03f, 0.05f + (moving > 0.1f ? std::sin(ph + (s > 0 ? 0.f : PI_F)) * 0.1f : 0.f), 0.1f, 0.03f, 0.14f, C(255, 140, 40));
      d.sph(s * 0.3f, 0.3f + (air > 0.1f ? 0.1f : 0.f), -0.02f, 0.06f, 0.14f, 0.2f, C(250, 200, 50));
    }
    switch (W.duckKind[k]) {                                          // one piece of trash on each head
      case 0: d.sph(0, 0.76f, 0.2f, 0.12f, 0.05f, 0.2f, C(250, 220, 70)); d.cap(0.06f, 0.74f, 0.08f, 0.04f, 0.2f, 0.04f, C(150, 100, 50), 0.5f, 0.5f); break;     // a banana peel
      case 1: d.cyl(0, 0.82f, 0.2f, 0.09f, 0.14f, 0.09f, C(190, 195, 205)); d.cyl(0, 0.9f, 0.2f, 0.07f, 0.015f, 0.07f, C(120, 125, 140)); break;                   // a tin can
      case 2: d.cap(0, 0.8f, 0.2f, 0.06f, 0.22f, 0.06f, C(235, 70, 80), 0.3f, 0.7f); d.cap(0.1f, 0.74f, 0.2f, 0.07f, 0.1f, 0.07f, kWhite, 0.3f, 0.7f); break;     // an odd sock
      default: d.sph(0, 0.82f, 0.2f, 0.13f, 0.13f, 0.13f, C(240, 240, 232)); d.sph(0.06f, 0.88f, 0.22f, 0.07f, C(225, 225, 215)); break;                            // a paper ball
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the sun (or at night the moon) in the corner of the sky, drawn in front of each view
void drawWonderSun(DrawCtx& c, const WInst& i) {
  const float t = i.t; if (t < 0) return; const float dur = wonderDef(WN_SUN).dur;
  const float on = smooth(t / 0.8f) * (1.f - smooth((t - (dur - 0.9f)) / 0.9f)); if (on < 0.02f) return;
  const V3 f = c.camFwd; const V3 fl = normXZ(V3{f.x, 0, f.z});
  // close to the camera, so that no tree or house stands in front of it; it leans in from the outer side of each half of the screen
  float side = -1.f; if (c.game && c.game->pl[1].ctl == Ctl::Human && distXZ(c.cam, c.game->pl[1].pos) < distXZ(c.cam, c.game->pl[0].pos)) side = 1.f;
  if (c.game && std::fabs(distXZ(c.cam, c.game->pl[1].pos) - distXZ(c.cam, c.game->pl[0].pos)) < 1e-3f) side = 1.f;
  const float D = 4.5f; const V3 p = c.cam + c.camFwd * D + c.camRight * (D * side * (0.33f + 0.5f * (1.f - on))) + c.camUp * (D * 0.27f);
  const Xf base = Xf::T(p) * [&] { Xf x; x.x = c.camRight; x.y = c.camUp; x.z = V3{-c.camFwd.x, -c.camFwd.y, -c.camFwd.z}; return x; }() * Xf::S(D / 70.f);
  (void)fl; const float R = 7.f;
  const bool night = c.night; const Color face = night ? C(245, 238, 205) : C(255, 214, 60), ray = night ? C(200, 210, 240) : C(255, 170, 40);
  const Wx s{c, base};
  s.add(P_SPHERE, Xf::S(R * 2.f, R * 2.f, R * 0.7f), face, Mode::Toon, 0.f);
  if (!night) for (int k = 0; k < 12; k++) { const float a = k * PI_F / 6.f + t * 0.3f; s.add(P_CONE, Xf::T(std::cos(a) * R * 1.3f, std::sin(a) * R * 1.3f, 0) * Xf::RZ(a - PI_F * 0.5f) * Xf::S(1.1f, 2.2f, 0.7f), ray); }
  else { s.sph(1.8f, 1.2f, 0.9f, 0.7f, 0.7f, 0.3f, C(225, 218, 185)); s.sph(-2.0f, -1.6f, 0.9f, 0.9f, 0.9f, 0.3f, C(225, 218, 185)); s.sph(-1.5f, 2.2f, 0.9f, 0.5f, 0.5f, 0.3f, C(225, 218, 185)); }
  const float z = R * 0.35f;
  s.glow(0, 0, 0, R * 4.2f * D / 70.f, night ? C(200, 215, 255) : C(255, 230, 140), 0.35f);
  const bool shades = t > 1.2f; const float wink = (t > 3.2f && t < 3.8f) ? 1.f : 0.f;
  if (!night) {
    if (shades) { const float drop = 1.f - smooth((t - 1.2f) / 0.35f); for (int k = -1; k <= 1; k += 2) s.add(P_SPHERE, Xf::T(k * 1.7f, 0.7f + drop * 4.f, z) * Xf::S(3.f, 2.3f, 0.6f), kInk); s.box(0, 0.9f + drop * 4.f, z, 1.0f, 0.2f, 0.25f, kInk); s.box(0, 1.9f + drop * 4.f, z * 0.5f, 6.0f, 0.1f, 0.1f, kInk);
      if (drop < 0.1f) s.glow(-2.1f, 1.1f, z + 0.3f, 1.2f * D / 70.f, kWhite, 0.8f); }
    else for (int k = -1; k <= 1; k += 2) s.eyes(k * 1.7f, 0.8f, z, 1.0f, 0.001f, V2{0, 0}, 0.f);
    if (wink > 0 && shades) s.add(P_CAPSULE, Xf::T(1.7f, 0.1f, z + 0.5f) * Xf::RZ(PI_F * 0.5f) * Xf::S(0.12f, 0.6f, 0.12f), kRed);
  } else {
    const float yawn = smooth((t - 1.2f) / 0.5f) * (1.f - smooth((t - 4.5f) / 0.5f));
    for (int k = -1; k <= 1; k += 2) s.eyes(k * 1.6f, 1.0f, z, 0.8f, 0.001f, V2{0, 0}, 0.5f + 0.5f * yawn);
    s.add(P_SPHERE, Xf::T(0, -1.8f, z) * Xf::S(2.f + yawn * 1.6f, 0.6f + yawn * 2.6f, 0.6f), C(120, 50, 70));
  }
  s.sph(-2.9f, -1.0f, z * 0.8f, 0.9f, 0.5f, 0.2f, C(255, 150, 150)); s.sph(2.9f, -1.0f, z * 0.8f, 0.9f, 0.5f, 0.2f, C(255, 150, 150));
  if (!night) for (int k = -3; k <= 3; k++) s.sph(k * 0.55f, -2.5f + k * k * 0.13f, z, 0.42f, 0.2f, 0.2f, kInk);   // a smile
  if (wink > 0 && !night) s.add(P_SPHERE, Xf::T(3.6f, 3.2f + (t - 3.2f) * 2.f, z) * Xf::S(1.4f, 1.4f, 0.5f), C(255, 90, 130));
}

// ---------------------------------------------------------------------------------------------------------------------------------
// the game side: who is drawn when, and the two hooks that move a tree or a house
static bool near(const DrawCtx& c, V3 p, float r) { return distXZ(p, c.cam) < r; }
void wonderProp(DrawCtx& c, const Game& g, const Prop& p, bool begin) {
  if (!begin || g.cfg.practice || g.won.chosen == 0 || c.g.pre.on || (p.kind != PropKind::Tree && p.kind != PropKind::Pine)) return;
  const int idx = (int)(&p - g.world.props.data()); const WInst* w = g.won.find(WN_TREE, idx); if (w && w->t >= 0) wonderTreePre(c, *w, p);
}
void wonderHouse(DrawCtx& c, const Game& g, int lot, bool begin) {
  if (!begin) { if (c.g.pre.on) c.g.pre = Gfx::Pre{}; return; }
  if (g.cfg.practice || !g.won.active(WN_HOP)) return;
  float sq = 0; const float y = wonderHopY(g, lot, &sq); if (y <= 0.f && std::fabs(sq) < 0.001f) return;
  const Lot& L = g.world.lots[lot];
  c.g.pre = Gfx::Pre{}; c.g.pre.on = true; c.g.pre.xf = Xf::T(L.center.x, y, L.center.z) * Xf::S(1.f + sq * 0.6f, 1.f - sq, 1.f + sq * 0.6f) * Xf::T(-L.center.x, 0, -L.center.z);
}
void drawWonders(DrawCtx& c, const Game& g, const Mood& m) {
  (void)m; const Wonders& W = g.won; if (g.cfg.practice || W.chosen == 0) return;
  for (const WInst& i : W.w) {
    switch (i.id) {
      case WN_EYES: if (i.t >= 0 && near(c, i.pos, 70.f)) drawWonderEyes(c, i, g.world.lots[i.ref]); break;
      case WN_TREE: if (i.t >= 0 && near(c, i.pos, 60.f)) drawWonderTree(c, i, g.world.props[i.ref]); break;
      case WN_LAMP: if (i.t >= 0 && near(c, i.pos, 50.f)) drawWonderLamp(c, i, g.world.props[i.ref]); break;
      case WN_ZEBRA: if ((i.t >= 0 || i.stage != 2) && near(c, i.tgt, 70.f)) drawWonderZebra(c, i); break;
      case WN_WHALE: if (i.t >= 0 && near(c, i.pos, 60.f)) drawWonderWhale(c, i); break;
      case WN_BIRD: if (i.t >= 0 && near(c, i.tgt, 50.f)) drawWonderBird(c, i); break;
      case WN_SHADOW: if (i.t >= 0 && near(c, i.tgt, 50.f)) drawWonderShadow(c, i, g.pl[i.who].pos, g.pl[i.who].camYaw); break;
      case WN_DUCKS: drawWonderDucks(c, W, i); break;
      case WN_SUN: drawWonderSun(c, i); break;
      default: break;
    }
  }
}

}  // namespace cc
