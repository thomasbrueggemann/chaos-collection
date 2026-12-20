// Developer scene for the secrets: --scene secrets-P (idle) or secrets-P-act (somebody close, it was just set off) lines up six scenes
// of page P (ids 6P..6P+5, the surprises come after the 27 hole scenes) and writes DIR/secrets-P.png. Used to look at every one.
#include "app/args.hpp"
#include "app/window.hpp"
#include "render/secrets_props.hpp"
#include "sim/secrets.hpp"
#include <sys/stat.h>

namespace cc {

static Color PC(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

int runSecretsPreview(const Args& a) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN); SetTraceLogLevel(LOG_WARNING);
  openWindow(a.width, a.height, "secrets", false, FLAG_WINDOW_HIDDEN);
  Gfx g; if (!g.init()) return 1;
  g.setQuality(Quality::preset(a.quality >= 0 ? a.quality : 2));
  Target t = g.makeTarget(a.width, a.height, true, 4);
  mkdir(a.outDir.c_str(), 0755);
  g.light.sunDir = {-0.45f, 0.75f, -0.5f}; g.light.sunCol = {0.95f, 0.88f, 0.74f}; g.light.ambSky = {0.5f, 0.58f, 0.74f}; g.light.ambGround = {0.36f, 0.3f, 0.26f};
  g.light.fogCol = {0.72f, 0.82f, 0.92f}; g.light.rim = 0.45f; g.light.bloom = 0.25f; g.light.outlinePx = 2.0f;
  const bool all = a.scene.find("all") != std::string::npos;      // secrets-all: every page, idle and set off, in one run
  int page0 = 0; { const size_t d = a.scene.find('-'); if (d != std::string::npos && !all) page0 = std::atoi(a.scene.c_str() + d + 1); }
  const float t0 = a.shots.empty() ? 2.3f : a.shots[0];
  const int perPage = 6, pages = (SEC_COUNT + perPage - 1) / perPage;
  for (int job = all ? 0 : -1; job < (all ? pages * 2 : 0); job++) for (int frame = 0; frame < 30; frame++) {
    const int page = all ? job / 2 : page0; const bool act = all ? job % 2 == 1 : a.scene.find("-act") != std::string::npos;
    const std::string name = all ? "secrets-" + std::to_string(page) + (act ? "-act" : "") : a.scene;
    const float time = t0 + frame / 60.f; g.light.time = time;
    Camera3D cam{}; cam.position = {0.f, 6.4f, -10.6f}; cam.target = {0, 0.85f, 0}; cam.up = {0, 1, 0}; cam.fovy = 38; cam.projection = CAMERA_PERSPECTIVE;
    g.clearBatches(); g.setCull(cam, a.width, a.height);
    g.prim(P_BOX, {0, -0.5f, 0}, {40, 1, 30}, Color{92, 168, 72, 255}, 0, Mode::Lit);
    DrawCtx dc{g, time, 0, 0, false, cam.position, {}, {}, {}, nullptr};
    dc.camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position)); dc.camRight = Vector3Normalize(Vector3CrossProduct(dc.camFwd, cam.up)); dc.camUp = Vector3CrossProduct(dc.camRight, dc.camFwd);
    for (int k = 0; k < perPage; k++) {
      const int id = page * perPage + k; if (id >= SEC_COUNT) break;
      const int col = k % 3, row = k / 3; const V3 at{(col - 1) * 4.2f, 0, row * 4.f - 2.f};
      const V3 look{at.x + 1.5f, 1.2f, at.z - 6.f};
      if (secIsHole(id)) {
        g.add(P_DISC, Xf::T(at.x, 0.05f, at.z) * Xf::S(3.f, 1, 3.f), PC(128, 88, 56), Mode::Lit); g.add(P_DISC, Xf::T(at.x, 0.075f, at.z) * Xf::S(1.7f, 1, 1.7f), PC(44, 30, 24), Mode::Lit);
        drawSecretScene(dc, nullptr, id, at, PI_F, 1.1f, act ? 1.f : 0.f, act ? 0.6f : -1.f, 0, look);
      } else {
        if (id == 28) g.add(P_DISC, Xf::T(at.x, 0.045f, at.z) * Xf::S(2.6f, 1, 1.8f), PC(110, 150, 190), Mode::Lit);
        if (id == 27) g.add(P_CYL, Xf::T(at.x, 0.5f, at.z) * Xf::S(0.1f, 1.f, 0.1f), PC(110, 80, 55), Mode::Toon);
        if (id == 29) g.add(P_SPHERE, Xf::T(at.x, 0.3f, at.z) * Xf::S(1.0f, 0.7f, 0.8f), PC(150, 150, 160), Mode::Toon);
        if (id == 30) { g.add(P_CYL, Xf::T(at.x, 0.42f, at.z) * Xf::S(0.38f, 0.84f, 0.38f), PC(220, 50, 50), Mode::Toon); g.add(P_DOME, Xf::T(at.x, 0.82f, at.z) * Xf::S(0.42f, 0.34f, 0.42f), PC(220, 50, 50), Mode::Toon); }
        if (id == 35) g.add(P_BOX, Xf::T(at.x, 0.9f, at.z - 0.2f) * Xf::S(1.6f, 1.5f, 0.2f), PC(150, 205, 245), Mode::Toon);
        if (id == 36) g.add(P_BOX, Xf::T(at.x, 0.0f, at.z) * Xf::S(3.2f, 0.04f, 3.f), PC(80, 80, 90), Mode::Lit);
        const V3 pos = id == 32 ? V3{at.x, 2.4f, at.z} : (id == 33 ? V3{at.x, 1.6f, at.z} : (id == 35 ? V3{at.x, 1.3f, at.z - 0.1f} : at));
        drawSecretSurprise(dc, id, pos, PI_F, act ? 1.f : 0.f, act ? 0.6f : -1.f, 2.f, id == 32 ? 0.12f : (id == 33 ? 0.3f : 1.f), look);
      }
    }
    V3 fwd = {-cam.position.x, -cam.position.y + 0.85f, -cam.position.z}; const float fl = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z); fwd = {fwd.x / fl, fwd.y / fl, fwd.z / fl};
    g.shadowPass(cam.target, fwd, t.w, t.h);
    BeginTextureMode(t.rt()); ClearBackground(Color{150, 200, 245, 255});
    DrawRectangleGradientV(0, 0, t.w, t.h, Color{110, 170, 235, 255}, Color{200, 225, 245, 255});
    BeginMode3D(cam); g.flush(cam, t.w, t.h); EndMode3D(); EndTextureMode();
    g.resolve(t); BeginDrawing(); ClearBackground(BLACK);
    g.drawTargetToScreen(t, Rectangle{0, 0, (float)a.width, (float)a.height}, 0, 0, 0);
    if (frame == 29) { Image img = LoadImageFromScreen(); ExportImage(img, (a.outDir + "/" + name + ".png").c_str()); UnloadImage(img); }
    EndDrawing();
  }
  CloseWindow();
  return 0;
}

}  // namespace cc
