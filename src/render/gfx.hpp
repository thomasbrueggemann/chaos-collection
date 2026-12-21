#pragma once
// Rendering core: affine transforms, mesh registry, instanced batcher with one toon shader,
// HDR-capable per-viewport render targets, and the post stage. All materials live here so the
// graphics passes can improve them in one place.
#include <map>
#include "core/util.hpp"
#include "raylib.h"
#include "rlgl.h"
#include <array>
#include <functional>
#include <vector>

namespace cc {

// ---------- 3x4 affine transform (column vectors: world = A * local) ----------
struct Xf {
  V3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, t{0, 0, 0};
  static Xf id() { return Xf{}; }
  static Xf T(float a, float b, float c) { Xf r; r.t = {a, b, c}; return r; }
  static Xf T(V3 p) { Xf r; r.t = p; return r; }
  static Xf S(float a, float b, float c) { Xf r; r.x = {a, 0, 0}; r.y = {0, b, 0}; r.z = {0, 0, c}; return r; }
  static Xf S(float s) { return S(s, s, s); }
  static Xf RY(float a) { Xf r; float c = std::cos(a), s = std::sin(a); r.x = {c, 0, -s}; r.z = {s, 0, c}; return r; }
  static Xf RX(float a) { Xf r; float c = std::cos(a), s = std::sin(a); r.y = {0, c, s}; r.z = {0, -s, c}; return r; }
  static Xf RZ(float a) { Xf r; float c = std::cos(a), s = std::sin(a); r.x = {c, s, 0}; r.y = {-s, c, 0}; return r; }
  V3 apply(V3 p) const { return V3{x.x * p.x + y.x * p.y + z.x * p.z + t.x, x.y * p.x + y.y * p.y + z.y * p.z + t.y, x.z * p.x + y.z * p.y + z.z * p.z + t.z}; }
  V3 dir(V3 p) const { return V3{x.x * p.x + y.x * p.y + z.x * p.z, x.y * p.x + y.y * p.y + z.y * p.z, x.z * p.x + y.z * p.y + z.z * p.z}; }
  Xf operator*(const Xf& b) const { Xf r; r.x = dir(b.x); r.y = dir(b.y); r.z = dir(b.z); r.t = apply(b.t); return r; }
};

// ---------- meshes ----------
enum Prim : int { P_BOX, P_SPHERE, P_CYL, P_CONE, P_PRISM, P_DISC, P_QUAD, P_DOME, P_TORUS, P_CAPSULE, P_WEDGE,
                  P_TUFT,
                  P_HOOP,   // a thin ring
                  P_BUILTIN_COUNT };

struct Mb {  // mesh builder
  std::vector<float> v, n, uv;
  std::vector<unsigned char> c;
  std::vector<unsigned short> idx;
  int vert(V3 p, V3 nrm, V3 hull, float u = 0, float w = 0, float ao = 1.f) {
    v.insert(v.end(), {p.x, p.y, p.z}); n.insert(n.end(), {nrm.x, nrm.y, nrm.z}); uv.insert(uv.end(), {u, w});
    c.insert(c.end(), {(unsigned char)(clampf(hull.x * 0.5f + 0.5f, 0, 1) * 255.f), (unsigned char)(clampf(hull.y * 0.5f + 0.5f, 0, 1) * 255.f),
                       (unsigned char)(clampf(hull.z * 0.5f + 0.5f, 0, 1) * 255.f), (unsigned char)(clampf(ao, 0, 1) * 255.f)});
    return (int)v.size() / 3 - 1;
  }
  void tri(int a, int b, int c2) { idx.push_back((unsigned short)a); idx.push_back((unsigned short)b); idx.push_back((unsigned short)c2); }
  int count() const { return (int)v.size() / 3; }
  struct Coarse;                       // the same shape with fewer corners, and how far (mesh units) its surface strays from the true one
  std::vector<Coarse> coarse;
};
struct Mb::Coarse { Mb mesh; float err; };

// `lods`: also make up to that many coarser versions (Gfx::addMesh(Mb&) registers them, add() picks one by its size on the screen)
Mb sdfMesh(const std::function<float(V3)>& f, V3 lo, V3 hi, float cell, float aoDist = 0.10f, int lods = 0);

// ---------- instanced batches ----------
// Toon/Soft get inverted-hull outlines. Lit = toon shading without outline (ground planes, decals).
// Sky/SkyV are unlit, fog-free backdrop objects. Foliage = wind-swayed grass tufts. Glass = translucent lit.
enum class Mode : int { Toon = 0, Soft, VColor, Shadow, Glow, Alpha, Add, Lit, Sky, SkyV, Foliage, Glass, COUNT };

// material ids ride in the instance's extra slot: extra = flash + 4 * mat (lit modes only)
enum Mat : int { MAT_NONE = 0, MAT_ROOF, MAT_SIDING, MAT_BRICK, MAT_WOOD, MAT_CONCRETE, MAT_GLOSS, MAT_GLASS, MAT_TYRE, MAT_RUST,
                 MAT_METAL, MAT_LEAF, MAT_STUCCO, MAT_ASPHALT, MAT_HEDGE, MAT_EMIT };
inline float exOf(float flash, int mat) { return flash + 4.f * (float)mat; }

// ground/road material codes live in the vertex colour alpha of VColor meshes
constexpr unsigned char GC_PLAIN = 255, GC_GRASS = 200, GC_ASPHALT = 150, GC_PAVE = 100, GC_KERB = 50, GC_PAINT = 10;
// place grounds (shaders.cpp groundAlbedo): ploughed field, beach sand, snow, sea water
constexpr unsigned char GC_FIELD = 208, GC_SAND = 215, GC_SNOW = 225, GC_WATER = 235;

struct PointLight { V3 pos; float radius; V3 col; };

struct Light {
  V3 sunDir{0.4f, 0.8f, 0.3f};      // direction TOWARD the sun
  V3 sunCol{0.78f, 0.72f, 0.62f};
  V3 ambSky{0.42f, 0.5f, 0.66f}, ambGround{0.26f, 0.22f, 0.2f};
  V3 fogCol{0.7f, 0.8f, 0.9f};
  float fogNear = 60.f, fogFar = 220.f;
  float rim = 0.35f;
  V3 rimCol{1.f, 1.f, 1.f};
  float exposure = 1.f, saturation = 1.05f, contrast = 1.05f, vignette = 0.28f;
  V3 tint{1.f, 1.f, 1.f};
  V3 lift{0.f, 0.f, 0.f}, gain{1.f, 1.f, 1.f};   // colour grade: shadows lifted toward `lift`, highlights scaled by `gain`
  float bloom = 0.35f, bloomThreshold = 0.9f;
  float glowK = 1.f;                // emissive boost for windows and lamps (night)
  float outlinePx = 2.0f;
  float flash = 0.f;               // full-screen white flash (lightning)
  float wet = 0.f;                 // night rain: wet reflective roads
  float time = 0.f;
  V2 wind{0.f, 0.f};
  std::vector<PointLight> lamps;   // up to 12 are used per view
};

// Quality presets. level 0 fast .. 3 ultra.
struct Quality {
  int level = 2;
  int shadowRes = 2048;   // 0 = off
  int msaa = 4;           // 0, 2, 4
  bool ssao = true;
  bool bloom = true;
  int tufts = 1000;
  int maxLights = 12;   // point lights per view (each costs per pixel at night)
  float shadowSoft = 1.0f;
  static Quality preset(int level);
};

struct Target {
  unsigned fbo = 0, color = 0, depth = 0;      // resolved framebuffer + textures (sampled by post)
  unsigned msFbo = 0, msColor = 0, msDepth = 0;  // multisampled render buffers (when msaa > 0)
  int w = 0, h = 0, samples = 0;
  bool hdr = false;
  RenderTexture2D rt() const;     // what to draw into: the multisample FBO if there is one
};

// GPU stage timing (CC_GPUPROF=1): glFinish between stages, accumulates ms per named stage, prints at exit
void gpuMark(const char* name);
void gpuProfReport();

class Gfx {
 public:
  bool ready = false;
  Light light;
  Quality quality;
  bool hdr = true;
  // lifecycle
  bool init();
  void shutdown();
  void setQuality(const Quality& q) { quality = q; }
  // meshes
  int addMesh(const Mb& b, bool forShift = false);   // with its coarser versions; forShift: freed again with freeMesh (the street of one shift)
  void freeMesh(int id);
  int rbox(float bx, float by, float bz);   // cached rounded-box mesh, bevels as fractions of the unit cube
  int meshCount() const { return (int)meshes_.size(); }
  // draw submission. setCull() turns on frustum + pixel-size culling for the instances added afterwards
  void setCull(const Camera3D& cam, int w, int h);
  void clearCull() { cullOn_ = false; }
  // moves everything that is submitted while it is on ("lift anything" draws the normal models somewhere else, tilted and squashed)
  struct Pre { bool on = false; bool flat = false; Xf xf; std::function<bool(V3)> keep; } pre;   // flat: leave out ground shadows and glows; keep: only pieces for which this is true (by their place before the move)
  int culled = 0;
  void add(int mesh, const Xf& where, Color c, Mode mode = Mode::Toon, float extra = 0.f);
  void add(int mesh, const Xf& xf, V3 c, Mode mode, float extra) { add(mesh, xf, Color{(unsigned char)(clampf(c.x, 0, 1) * 255), (unsigned char)(clampf(c.y, 0, 1) * 255), (unsigned char)(clampf(c.z, 0, 1) * 255), 255}, mode, extra); }
  void prim(int p, V3 pos, V3 size, Color c, float yaw = 0, Mode m = Mode::Toon, float extra = 0.f);
  // scene passes. Call order per view: shadowPass (outside any texture mode), then BeginTextureMode, BeginMode3D, flush.
  void shadowPass(V3 focus, V3 camFwd, int vw, int vh);   // depth map from the sun for everything within reach of `focus`
  void flush(Camera3D cam, int w, int h);
  void clearBatches();
  void beginFrame();
  int drawCalls = 0, instances = 0;
  // Additive effects (Mode::Add: rain, lamp halos, sparkles, hearts). They have never been on the screen: rlSetBlendMode left the old code
  // without a shader program. Everything was tuned by eye without them and lamps at night glare with them, so they stay off until somebody
  // tunes them; CC_ADDITIVE=1 shows them.
  bool additive = false;
  // hooks for later graphics passes
  std::function<void(Gfx&, Camera3D, const Target&)> shadowPassHook;
  // a stand-in for the window (benchmarks at sizes this display does not have): lw x lh units drawn into pw x ph pixels
  void setScreen(int lw, int lh, int pw, int ph);
  void toScreen();                     // what follows goes to the window, or to its stand-in
  // targets
  Target makeTarget(int w, int h, bool hdr, int samples = 0);
  void freeTarget(Target& t);
  void resolve(const Target& t);       // MSAA resolve (colour + depth) into the sampled textures
  // `slot` picks the bloom buffers (one per viewport). bloom() may be called ahead for all views: then the window is filled in one go
  // (each return to the window makes the card load and store all of it again); otherwise drawTargetToScreen does it.
  void bloom(const Target& t, int slot);
  void drawTargetToScreen(const Target& t, Rectangle dst, float flash, float damage, float desat, int slot = 0);
  Shader postShader{};
  int pDamage = -1;
  float nearClip = 0.4f, farClip = 1400.f;
  float shadowRange = 46.f;
  V3 fadeFocus{0, 0, 0}; float fadeRadius = 0.f;   // things between the camera and this point dither away
  float fadeSpheres[8][4] = {}; int nFadeSpheres = 0;   // whole objects (xyz centre, w radius) that dither away completely

 private:
  Target out_; int outW_ = 0, outH_ = 0;
  void fullPass(const Shader& sh, unsigned tex, const Target& dst);   // one post step: the whole of `dst` from `tex`
  unsigned fullVao_ = 0;
  struct alignas(16) Inst { float v[16]; };           // what the vertex shader reads: three axes and the place, with colour and `extra` in the fourth numbers
  static constexpr int INST_MAX = 65536;              // per view
  static constexpr int INST_RING = 8;                 // four frames of two views: never write what the card still reads
  unsigned instTex_[INST_RING] = {}, instBuf_[INST_RING] = {};
  int instIdx_ = 0;
  std::vector<Inst> stage_;
  // one program per mode, with and without see-through pixels
  struct Prog { Shader sh{}; int base = -1, rb = -1; };
  static constexpr int PROGS = 21;
  Prog prog_[PROGS][2]; const Prog* now_ = nullptr; int rbNow_ = -1;
  unsigned ubo_[INST_RING] = {}; int uboIdx_ = 0;
  bool loadProg(int mode, bool fade);
  int warm_ = 0;                                      // the next views use every program once, so none is compiled in mid-game
  Shader brightShader_{}, blurShader_{};
  int pExposure = -1, pSat = -1, pCon = -1, pVig = -1, pTint = -1, pFlash = -1, pRes = -1, pDesat = -1, pLift = -1, pGain = -1, pBloom = -1,
      pSsao = -1, pNearFar = -1, pTime = -1;
  int bThresh = -1, bTexel = -1, blDir = -1;
  // All shapes live in one vertex and one index buffer (a second pair holds the street of the running shift), so that going from one shape
  // to the next changes nothing but a few numbers: switching buffers was the dearest part of a draw call.
  struct Vtx { V3 p; short n[4]; V2 uv; unsigned char c[4]; };
  struct Pool { std::vector<Vtx> v; std::vector<unsigned short> i;   // new shapes, until they are on the card
    unsigned vao = 0, vbo = 0, ebo = 0; size_t vn = 0, in = 0, vcap = 0, icap = 0; int live = 0; };   // vn, in: how many are there already
  struct Geo { int pool = 0, first = 0, count = 0, base = 0; V3 c{}; float r = 0; };   // c, r: a ball around it
  Pool pool_[2]; int boundPool_ = -1;
  std::vector<Geo> meshes_; std::vector<int> freeIds_;
  void bindPool(int k);
  bool cullOn_ = false; V3 cullCam_{}; float cullK_ = 0; float cullPl_[6][4] = {};
  V3 shCtr_{}, shR_{}, shU_{}; void shadowFrame(V3 focus, V3 camFwd); float fadeDist(V3 w) const;
  // The same shapes with fewer corners, for when they are small: `below` = the radius in pixels under which the silhouette of `mesh` strays
  // by less than about a quarter of a pixel. In the sun's map the same rule counts in texels, twice as generous: its edges are three texels soft.
  struct Lod { int mesh = -1; float below = 0; };
  static constexpr int LODS = 4;
  std::vector<std::array<Lod, LODS>> lods_;           // per mesh, coarsest first
  int lodOf(int mesh, float px) const { if (mesh < (int)lods_.size()) for (const Lod& l : lods_[(size_t)mesh]) if (l.mesh >= 0 && px < l.below) return l.mesh; return mesh; }
  void setLods(int mesh, std::initializer_list<Lod> l);
  int rboxUnit_ = -1, rboxMid_ = -1, rboxLow_ = -1, rboxSharp_ = -1;   // one after the other
  void push(int mesh, Mode mode, int share, const Inst& m);
  V3 shL_{0, 1, 0};
  static constexpr int kRBoxVirt = 1 << 24;
  // Instances of one mesh and mode, sorted by who needs them, so that every pass draws one run: the sun's map S_SHADOW..S_BOTH (and
  // S_BOTHF), the picture S_BOTH..S_VIEW, and the pieces that may dissolve in front of the player S_BOTHF..S_VIEWF.
  enum Share { S_SHADOW, S_BOTH, S_VIEW, S_BOTHF, S_VIEWF, SHARES };
  struct Batch { std::vector<Inst> m[SHARES]; int base[SHARES + 1] = {}; bool used = false; };
  std::vector<Batch> batches_;   // index = mesh * MODES + mode
  std::vector<int> used_;
  bool staged_ = false;
  // shadow map
  unsigned shFbo_ = 0, shTex_ = 0; int shRes_ = 0;
  Matrix lightVP_{};
  bool shadowValid_ = false;
  // bloom buffers per viewport slot
  struct Bloom { Target half, quarter, quarterB, eighth, eighthB; int w = 0, h = 0; };
  Bloom bloom_[2]; bool bloomDone_[2] = {};
  void ensureShadow();
  void use(int mode, bool fade);
  void uniforms(const Camera3D* cam, int w, int h, const Matrix& mvp);
  void drawBatch(int mesh, const Batch& b, int from, int to);
  void stageInstances();
  void bindInstances();
  void drawModes(std::initializer_list<Mode> modes, int as = -1);
  void blurPass(Target& src, Target& dst, V2 dir);
};

}  // namespace cc
