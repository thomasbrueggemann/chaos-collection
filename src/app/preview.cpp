#include "app/args.hpp"
#include "app/window.hpp"
#include "render/chars.hpp"
#include "render/gfx.hpp"
#include "render/models.hpp"
#include <sys/stat.h>

namespace cc {

// Character line-ups used for art review.
//   --scene chars       the six crew, front three-quarter view, standing idle
//   --scene chars-act   the same six in action poses (scream, panic, dizzy, carrying, flailing run, limp)
//   --scene chars-cast  residents and the robot buddy
int runCharsPreview(const Args& a) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  SetTraceLogLevel(LOG_WARNING);
  openWindow(a.width, a.height, "chars", false, FLAG_WINDOW_HIDDEN);
  Gfx g;
  if (!g.init()) return 1;
  g.setQuality(Quality::preset(a.quality >= 0 ? a.quality : 2));
  Target t = g.makeTarget(a.width, a.height, true, 4);
  mkdir(a.outDir.c_str(), 0755);
  g.light.sunDir = {-0.45f, 0.75f, -0.5f};
  g.light.sunCol = {0.95f, 0.88f, 0.74f};
  g.light.ambSky = {0.5f, 0.58f, 0.74f}; g.light.ambGround = {0.36f, 0.3f, 0.26f};
  g.light.fogCol = {0.72f, 0.82f, 0.92f};
  g.light.rim = 0.45f; g.light.bloom = 0.25f; g.light.outlinePx = 2.0f;
  bool act = a.scene == "chars-act", cast = a.scene == "chars-cast", rage = a.scene == "chars-rage";
  CharAnim anim[16];
  for (int frame = 0; frame < 100; frame++) {
    float time = frame / 60.f;
    g.light.time = time;
    Camera3D cam{};
    cam.position = {1.2f, 1.9f, -8.6f}; cam.target = {0, 0.85f, 0}; cam.up = {0, 1, 0}; cam.fovy = act ? 30 : 26; cam.projection = CAMERA_PERSPECTIVE;
    g.clearBatches();
    g.setCull(cam, a.width, a.height);
    g.prim(P_BOX, {0, -0.5f, 0}, {40, 1, 30}, Color{92, 168, 72, 255}, 0, Mode::Lit);
    g.prim(P_BOX, {0, -0.49f, 1.6f}, {40, 1, 3.2f}, Color{178, 172, 162, 255}, 0, Mode::Lit);
    int n = cast ? 8 : (rage ? 7 : 6);
    for (int i = 0; i < n; i++) {
      Look l = rage ? lookForResident(ResKind::Bathrobe, 2) : cast ? (i < 7 ? lookForResident((ResKind)(i % 8), i + 1) : lookForCrew(2, 3)) : lookForCrew(i, (i * 2) % PAINT_COUNT);
      Pose p;
      p.root = Xf::T(-3.3f + i * (cast ? 0.95f : 1.32f), 0, 0) * Xf::RY(PI_F - 0.35f + 0.1f * i);
      p.hasLook = true; p.lookWorld = {1.2f + std::sin(time) * 2.f, 1.9f, -8.6f};
      p.legAmp = 0; p.legPh = 0; p.arms = Arms::Hang;
      if (act) {
        switch (i) {
          case 0: p.mouth = 1.f; p.arms = Arms::Up; p.panic = 1.f; break;
          case 1: p.dizzy = 1.f; p.arms = Arms::Spread; p.roll = 0.15f * std::sin(time * 6.f); break;
          case 2: p.arms = Arms::Carry; p.sy = 1.12f; p.sx = 0.92f; p.sz = 0.92f; break;
          case 3: p.arms = Arms::Flail; p.legAmp = 1.f; p.legPh = time * 14.f; p.lean = 0.35f; break;
          case 4: p.panic = 0.8f; p.mouth = 0.7f; p.arms = Arms::Flail; break;
          case 5: p.root = p.root * Xf::T(0, 0.3f, 0) * Xf::RX(-1.4f); p.arms = Arms::Hang; p.blink = 0.f; break;
        }
      }
      if (cast && i == 7) p.mouth = 0.f;
      if (rage) {   // anger 0,1,2,3 then the three rampage poses at full anger
        static const float lv[7] = {0, 1, 2, 3, 3, 3, 3};
        static const Arms ar[7] = {Arms::Hang, Arms::Hang, Arms::Fist, Arms::Fist, Arms::Throw, Arms::Tug, Arms::Flail};
        p.anger = lv[i]; p.arms = ar[i]; p.armPh = time * 3.f;
        if (i == 5) p.lean = -0.3f * std::sin(time * 14.f);
        if (i == 6) { p.legAmp = 1.f; p.legPh = time * 16.f; p.lean = 0.4f; }
      }
      const Rig& rig = rigFor(g, l);
      updateAnim(anim[i], p, p.root.t, 1.f / 60.f, rig);
      drawBean(g, l, p, anim[i], time);
    }
    V3 fwd = {-cam.position.x, -cam.position.y + 0.85f, -cam.position.z};
    if (rage) {
      DrawCtx dc{g, time, 0, 0, false, cam.position, {}, {}, {}, nullptr};
      dc.camFwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
      dc.camRight = Vector3Normalize(Vector3CrossProduct(dc.camFwd, cam.up));
      dc.camUp = Vector3CrossProduct(dc.camRight, dc.camFwd);
      Item it; it.alive = true; it.id = ItemId::Gnome; it.pos = V3{-4.6f, 0, 0}; it.scale = 1.2f; it.st = IState::Rest;
      drawItem(dc, it, 7000);
      drawPreciousMarker(dc, it.pos, 0.9f, 1.f);
    }
    float fl = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z); fwd = {fwd.x / fl, fwd.y / fl, fwd.z / fl};
    g.shadowPass(cam.target, fwd, t.w, t.h);
    BeginTextureMode(t.rt());
    ClearBackground(Color{150, 200, 245, 255});
    DrawRectangleGradientV(0, 0, t.w, t.h, Color{110, 170, 235, 255}, Color{200, 225, 245, 255});
    BeginMode3D(cam);
    g.flush(cam, t.w, t.h);
    EndMode3D();
    EndTextureMode();
    g.resolve(t);
    BeginDrawing();
    ClearBackground(BLACK);
    g.drawTargetToScreen(t, Rectangle{0, 0, (float)a.width, (float)a.height}, 0, 0, 0);
    if (frame == 99) {
      Image img = LoadImageFromScreen();
      ExportImage(img, (a.outDir + "/" + a.scene + ".png").c_str());
      UnloadImage(img);
    }
    EndDrawing();
  }
  CloseWindow();
  return 0;
}

}  // namespace cc
