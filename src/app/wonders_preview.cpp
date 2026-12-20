// Developer scene for the wonders: --scene wonders-all writes DIR/wonders-<id>.png for every wonder at its key moment, standing on a plain
// lawn with the real house, tree or lamp where it needs one. CC_WONDER=<id> shows only that one, CC_WONDER_T=<seconds> picks the moment.
#include "app/args.hpp"
#include "app/window.hpp"
#include "render/wonders_props.hpp"
#include "sim/defs.hpp"
#include "sim/game.hpp"
#include <cstdlib>
#include <sys/stat.h>

namespace cc {

static Color PC(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

struct Shot { const char* name; float t; V3 cam, target; float fov; };
// key moment and camera for each wonder
static const Shot kShots[] = {
  {"eyes", 3.0f, {0, 6.5f, -22.f}, {0, 3.f, 0}, 38},
  {"hop", 0, {}, {}, 0},
  {"tree", 1.9f, {-3.f, 4.f, -11.f}, {0, 2.8f, 0}, 38},
  {"lamp", 7.0f, {1.2f, 1.9f, 4.4f}, {0.f, 0.8f, 0.8f}, 40},
  {"zebra", 7.0f, {-8.f, 5.f, -11.f}, {0, 1.2f, 0}, 40},
  {"whale", 3.4f, {-4.f, 4.2f, -11.f}, {0, 1.2f, 0}, 38},
  {"bird", 9.5f, {2.2f, 2.4f, -4.f}, {0, 1.7f, 0}, 38},
  {"shadow", 3.0f, {0.f, 4.2f, -6.f}, {0.8f, 0.5f, 0}, 40},
  {"ducks", 10.f, {-2.f, 3.2f, -8.f}, {0, 0.6f, 1.f}, 40},
  {"sun", 2.5f, {0.f, 3.f, -9.f}, {0, 7.f, 0}, 55},
};

int runWondersPreview(const Args& a) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN); SetTraceLogLevel(LOG_WARNING);
  openWindow(a.width, a.height, "wonders", false, FLAG_WINDOW_HIDDEN);
  Gfx g; if (!g.init()) return 1;
  g.setQuality(Quality::preset(a.quality >= 0 ? a.quality : 2));
  Target t = g.makeTarget(a.width, a.height, true, 4);
  mkdir(a.outDir.c_str(), 0755);
  g.light.sunDir = {-0.45f, 0.75f, -0.5f}; g.light.sunCol = {0.95f, 0.88f, 0.74f}; g.light.ambSky = {0.5f, 0.58f, 0.74f}; g.light.ambGround = {0.36f, 0.3f, 0.26f};
  g.light.fogCol = {0.72f, 0.82f, 0.92f}; g.light.rim = 0.45f; g.light.bloom = 0.25f; g.light.outlinePx = 2.0f;
  const char* only = std::getenv("CC_WONDER"); const char* tOver = std::getenv("CC_WONDER_T"); const bool night = std::getenv("CC_NIGHT") != nullptr;
  const Mood& mood1 = mood(1);
  Wonders W; Lot L; L.center = {0, 0, 5.f}; L.yaw = PI_F; L.hw = 5.5f; L.hd = 4.f; L.hh = 4.5f; L.wall = PC(236, 214, 170); L.roof = PC(190, 80, 70); L.door = PC(120, 70, 40); L.trim = PC(250, 244, 230); L.style = 0;
  Prop tree{}; tree.kind = PropKind::Tree; tree.pos = {0, 0, 0}; tree.scale = 1.1f; tree.col = PC(70, 160, 70);
  Prop lamp{}; lamp.kind = PropKind::Lamp; lamp.pos = {0, 0, 0}; lamp.yaw = 0; lamp.col = PC(200, 200, 210);
  for (int id = 0; id < WN_COUNT; id++) {
    if (only && std::atoi(only) != id) continue; if (id == WN_HOP) continue;
    for (int variant = 0; variant < (id == WN_ZEBRA ? 2 : 1); variant++) for (int frame = 0; frame < 20; frame++) {
      const Shot& sh = kShots[id]; float tm = tOver ? (float)std::atof(tOver) : sh.t; if (id == WN_ZEBRA && variant == 1) tm = -1.f;
      const float time = 5.f + frame / 60.f; g.light.time = time; const float tt = tm >= 0 ? tm + frame / 60.f : -1.f;
      Camera3D cam{}; cam.position = {sh.cam.x, sh.cam.y, sh.cam.z}; cam.target = {sh.target.x, sh.target.y, sh.target.z}; cam.up = {0, 1, 0}; cam.fovy = sh.fov; cam.projection = CAMERA_PERSPECTIVE;
      g.clearBatches(); g.setCull(cam, a.width, a.height);
      g.prim(P_BOX, {0, -0.5f, 0}, {80, 1, 60}, PC(92, 168, 72), 0, Mode::Lit);
      if (id == WN_ZEBRA) g.prim(P_BOX, {0, 0.01f, 0}, {80, 0.04f, 9.4f}, PC(86, 88, 96), 0, Mode::Lit);
      DrawCtx dc{g, time, 0, 0, night, cam.position, {}, {}, {}, nullptr};
      dc.camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position)); dc.camRight = Vector3Normalize(Vector3CrossProduct(dc.camFwd, cam.up)); dc.camUp = Vector3CrossProduct(dc.camRight, dc.camFwd);
      WInst i; i.id = id; i.t = tt; i.rnd = 0.3f; i.aux = -1.f; i.aux2 = -1.f; i.yaw = 0;
      switch (id) {
        case WN_EYES: drawHouse(dc, L, 0, mood1); i.tgt = {-3.f, 1.4f, -12.f}; i.aux = 3.0f > tm ? -1.f : -1.f; drawWonderEyes(dc, i, L); break;
        case WN_TREE: { i.yaw = PI_F + 0.4f; if (tt >= 0) wonderTreePre(dc, i, tree); drawProp(dc, tree, mood1); dc.g.pre = Gfx::Pre{}; drawWonderTree(dc, i, tree); break; }
        case WN_LAMP: { i.yaw = 0.f; i.aux2 = 6.0f; drawProp(dc, lamp, mood1); drawWonderLamp(dc, i, lamp); break; }
        case WN_ZEBRA: { i.pos = {0, 0, 0}; i.rnd = 0.f; i.aux = 1.f; i.aux2 = 1.f; i.yaw = PI_F * 0.5f; i.stage = tt >= 5.f ? 0 : 1; i.tgt = tt >= 0 ? V3{9.5f * 0.f, 0, 0} : V3{0, 0, 0}; if (tt >= 0) { i.tgt = {4.f, 0, 0}; } drawWonderZebra(dc, i); break; }
        case WN_WHALE: i.pos = {0, 0, 0}; i.yaw = PI_F * 0.5f; drawWonderWhale(dc, i); break;
        case WN_BIRD: case WN_SHADOW: {
          const float h = 1.7f; const float yaw = 0.2f;
          g.add(P_CAPSULE, Xf::T(0, h * 0.4f, 0) * Xf::S(0.35f, 0.9f, 0.3f), PC(80, 130, 220), Mode::Toon); g.add(P_SPHERE, Xf::T(0, h * 0.85f, 0) * Xf::S(0.3f), PC(255, 206, 170), Mode::Toon);
          g.add(P_CAPSULE, Xf::T(-0.12f, 0.25f, 0) * Xf::S(0.1f, 0.5f, 0.1f), PC(60, 60, 90), Mode::Toon); g.add(P_CAPSULE, Xf::T(0.12f, 0.25f, 0) * Xf::S(0.1f, 0.5f, 0.1f), PC(60, 60, 90), Mode::Toon);
          if (id == WN_BIRD) { i.tgt = {0, 1.58f, 0}; i.stage = tt > 8.2f ? 3 : (tt > 4.2f ? 2 : (tt > 1.5f ? 1 : 0)); drawWonderBird(dc, i); } else drawWonderShadow(dc, i, {0, 0, 0}, yaw);
          break; }
        case WN_DUCKS: { for (int k = 0; k < 4; k++) { W.duck[k] = {-0.6f - k * 1.0f + 1.5f, 0, -1.2f * k * 0.3f + 0.5f + k * 0.4f}; W.duckYaw[k] = 1.2f; W.duckSp[k] = 2.f; W.duckKind[k] = k; W.duckHop[k] = k == 1 ? 0.5f : 0.f; }
          g.add(P_CAPSULE, Xf::T(3.6f, 0.75f, 1.6f) * Xf::S(0.35f, 0.9f, 0.3f), PC(80, 130, 220), Mode::Toon); g.add(P_SPHERE, Xf::T(3.6f, 1.55f, 1.6f) * Xf::S(0.3f), PC(255, 206, 170), Mode::Toon); i.t = 10.f; drawWonderDucks(dc, W, i); break; }
        case WN_SUN: drawWonderSun(dc, i); break;
        default: break;
      }
      V3 fwd = {-cam.position.x, -cam.position.y + 0.85f, -cam.position.z}; const float fl = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z); fwd = {fwd.x / fl, fwd.y / fl, fwd.z / fl};
      g.shadowPass(cam.target, fwd, t.w, t.h);
      BeginTextureMode(t.rt()); ClearBackground(Color{150, 200, 245, 255});
      DrawRectangleGradientV(0, 0, t.w, t.h, night ? Color{20, 30, 70, 255} : Color{110, 170, 235, 255}, night ? Color{70, 80, 130, 255} : Color{200, 225, 245, 255});
      BeginMode3D(cam); g.flush(cam, t.w, t.h); EndMode3D(); EndTextureMode();
      g.resolve(t); BeginDrawing(); ClearBackground(BLACK);
      g.drawTargetToScreen(t, Rectangle{0, 0, (float)a.width, (float)a.height}, 0, 0, 0);
      if (frame == 19) { Image img = LoadImageFromScreen(); const std::string nm = a.outDir + "/wonders-" + sh.name + (variant ? "-sleep" : "") + ".png"; ExportImage(img, nm.c_str()); UnloadImage(img); }
      EndDrawing();
    }
  }
  CloseWindow();
  return 0;
}

}  // namespace cc
