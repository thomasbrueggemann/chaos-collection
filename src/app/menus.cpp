// Title, join, character select, garage, results, settings, pad wizard and pause screens.
#include "ui/tips_hud.hpp"
#include "app/app.hpp"
#include "app/guide.hpp"
#include <cstdio>
#include "rlgl.h"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK{20, 15, 40, 255};
using ui::Align;

static float U(int H) { return H / 1080.f; }

// ---------------------------------------------------------------- stage helpers
void App::drawStageBackdrop(const std::function<void(DrawCtx&)>& fn, Color top, Color bot, V3 camPos, V3 camTgt, float fov, const std::function<void(int, int)>& sky) {
  viewTarget(0, W, H);
  Camera3D cam{};
  cam.position = camPos; cam.target = camTgt; cam.up = {0, 1, 0}; cam.fovy = fov; cam.projection = CAMERA_PERSPECTIVE;
  scene->renderStage(tgt[0], cam, fn, top, bot, sky);
  gfx.drawTargetToScreen(tgt[0], Rectangle{0, 0, (float)W, (float)H}, 0, 0, 0);
}

void App::drawTruckStage(DrawCtx& c, V3 pos, float yaw, const TruckStyle& st, float scale) {
  (void)scale;
  Truck t = stage.tr;
  t.style = st; t.perk = st.perk; t.pos = pos; t.yaw = yaw; t.speed = 0; t.stab = tune::STAB_MAX; t.panic = false; t.hv.clear();
  t.driver = t.shotgun = t.step = -1; t.fire = stageFire; t.fill = 0.3f; t.rumble = 0;
  t.eyeX = std::sin(timeS * 0.8f) * 0.6f; t.eyeY = std::sin(timeS * 0.6f) * 0.3f;
  t.bounce = std::sin(timeS * 3.f) * 0.02f;
  if (sillyT > 0) { t.hornT = sillyT; t.mouth = 1.f; }
  drawTruck(c, stage, t);
}

void App::drawCrewStage(DrawCtx& c, int ch, int col, V3 pos, float yaw, int animIdx, Arms arms, float wob, int dance, float woe) {
  Look look = lookForCrew(ch, col);
  const Rig& rig = rigFor(gfx, look);
  Pose P;
  P.arms = arms; P.hasLook = true; P.lookWorld = c.cam + V3{0, 0.5f, 0};
  P.roll = std::sin(timeS * 1.4f + animIdx) * 0.04f + wob;
  P.mouth = sillyT > 0 && sillyKind == animIdx % 3 ? 0.9f : 0.f;
  if (dance >= 0) {
    // a three-move dance routine on the beat (about 126 bpm): hop-and-wave, sway-and-flail, and the robot
    float b = timeS * 2.1f + animIdx * 0.37f * (dance == 2 ? 0.f : 1.f);
    float ph = b * 3.14159f, hop = std::fabs(std::sin(ph));
    pos.y += hop * (dance == 1 ? 0.28f : 0.5f);
    bool ground = hop < 0.12f;
    P.sy = ground ? 0.86f : 1.0f + 0.1f * hop; P.sx = P.sz = ground ? 1.1f : 1.0f - 0.04f * hop;
    P.mouth = 0.5f + 0.5f * std::sin(b * 6.f + animIdx); P.smile = 1.f;
    if (dance == 0) { P.arms = ((int)std::floor(b * 2.f) % 2) ? Arms::Up : Arms::Spread; P.roll = std::sin(ph) * 0.3f; P.lean = std::sin(ph * 0.5f) * 0.1f; yaw += std::sin(b * 0.5f) * 0.5f; P.armPh = b * 6.28f; P.armAmp = 1.f; }
    else if (dance == 1) { P.arms = Arms::Flail; pos.x += std::sin(ph * 0.5f) * 0.45f; P.lean = std::sin(ph) * 0.28f; P.roll = std::sin(ph * 0.5f) * 0.25f; P.armPh = b * 12.f; yaw += std::sin(b * 0.7f) * 0.3f; }
    else { P.arms = Arms::Spread; float sn = std::sin(ph * 0.5f) > 0 ? 1.f : -1.f; P.roll = sn * 0.2f; P.lean = (std::fmod(b, 2.f) < 1.f) ? 0.2f : -0.1f; yaw += sn * 0.4f; P.armAmp = 0.5f; }
    float spinBeat = std::fmod(b, 8.f);
    if (spinBeat > 7.f) yaw += (spinBeat - 7.f) * 6.2832f;          // a full pirouette every eight beats
  }
  if (woe > 0.f) { P.dizzy = woe; P.arms = Arms::Flail; P.roll = std::sin(timeS * 1.3f + animIdx) * 0.35f; P.lean = 0.25f + std::sin(timeS * 0.9f + animIdx) * 0.1f; P.mouth = 0.f; P.armAmp = 0.4f; P.armPh = timeS * 2.f; P.sy = 0.9f; P.soot = 0.8f; }
  P.root = Xf::T(pos) * Xf::RY(yaw);
  CharAnim& a = previewAnim[animIdx % 8];
  updateAnim(a, P, pos, 1.f / 60.f, rig);
  drawBean(gfx, look, P, a, timeS);
}

static void lawnScene(DrawCtx& c, Gfx& g, const Game& stage, float t, bool houses) {
  g.prim(P_BOX, {0, -0.5f, 0}, {160, 1, 120}, C(104, 190, 84), 0, Mode::Lit);
  g.prim(P_BOX, {0, -0.45f, -9}, {160, 1, 9}, C(84, 88, 104), 0, Mode::Lit, exOf(0, MAT_ASPHALT));
  g.prim(P_BOX, {0, -0.43f, -9}, {160, 1, 0.3f}, C(255, 228, 110), 0, Mode::Lit);
  g.prim(P_BOX, {0, -0.35f, -4.2f}, {160, 1.1f, 0.8f}, C(196, 194, 190), 0, Mode::Lit, exOf(0, MAT_CONCRETE));
  if (houses) {
    const Mood& m = mood(1);
    for (int i = 0; i < 3; i++) {
      Lot l = stage.world.lots[i % stage.world.lots.size()];
      l.center = V3{-24.f + i * 22.f, 0, 10.f}; l.yaw = PI_F; l.style = (i + 1) % 5;
      drawHouse(c, l, 900 + i, m);
    }
    for (int i = 0; i < 4; i++) { Prop p; p.kind = i % 2 ? PropKind::Tree : PropKind::Bush; p.pos = V3{-30.f + i * 20.f, 0, 22.f}; p.scale = 1.3f; p.col = C(90, 190, 80); p.sway = i; drawProp(c, p, m); }
  }
  (void)t;
}

// the garage: a proper workshop with a roller door, pegboard, workbench, shelves, tyres and a hazard-ringed turntable
// warm workshop lighting: the shift-1 daylight grade is cool, which turned the garage grey; push it towards amber and open it up
static void garageLight(Gfx& g) {
  Light& L = g.light;
  L.sunCol = V3{1.0f, 0.86f, 0.66f}; L.ambSky = V3{0.74f, 0.66f, 0.58f}; L.ambGround = V3{0.55f, 0.43f, 0.34f};
  L.rimCol = V3{1.f, 0.8f, 0.55f}; L.exposure *= 1.1f; L.gain = V3{1.1f, 1.0f, 0.86f}; L.saturation = 1.12f; L.vignette = 0.2f;
}

static void garageScene(DrawCtx& c, Gfx& g, float t) {
  (void)c;
  auto B = [&](float x, float y, float z, float sx, float sy, float sz, Color col, int mat = MAT_NONE, float yaw = 0) { g.prim(P_BOX, {x, y, z}, {sx, sy, sz}, col, yaw, Mode::Lit, exOf(0, mat)); };
  auto Cy = [&](float x, float y, float z, float r, float h, Color col, int mat = MAT_NONE) { g.prim(P_CYL, {x, y, z}, {r * 2, h, r * 2}, col, 0, Mode::Lit, exOf(0, mat)); };
  auto E = [&](float x, float y, float z, float sx, float sy, float sz, Color col) { g.prim(P_BOX, {x, y, z}, {sx, sy, sz}, col, 0, Mode::Lit, exOf(0, MAT_EMIT)); };
  // floor and walls
  B(0, -0.5f, -4, 90, 1, 60, C(204, 192, 172), MAT_CONCRETE);
  B(0, -0.46f, -4, 90, 1, 60, C(204, 192, 172), MAT_CONCRETE);
  for (int i = -4; i <= 4; i++) B(i * 8.f, -0.0f, -4, 0.25f, 0.02f, 60, C(160, 148, 132), MAT_CONCRETE);                 // expansion joints
  B(-4.6f, 0.01f, 0, 17, 0.03f, 0.3f, C(255, 214, 40)); B(-4.6f, 0.01f, -9, 17, 0.03f, 0.3f, C(255, 214, 40));        // bay lines
  for (int i = 0; i < 6; i++) { Color oc = C(86 - i * 4, 90 - i * 4, 100 - i * 4); g.prim(P_DISC, {5.f - i * 2.1f, 0.02f, -2.f + std::sin(i * 2.3f) * 5.f}, {1.6f + (i % 3) * 0.5f, 1, 1.2f + (i % 2) * 0.6f}, oc, i, Mode::Lit); }
  B(0, 6, 9.5f, 90, 12, 1, C(244, 226, 196), MAT_CONCRETE);                                                           // back wall
  B(0, 0.9f, 8.9f, 90, 1.8f, 0.3f, C(92, 160, 178), MAT_CONCRETE);                                                     // wainscot
  B(0, 1.85f, 8.8f, 90, 0.18f, 0.2f, C(255, 214, 40));
  B(-31, 6, -4, 1, 12, 60, C(214, 190, 160), MAT_CONCRETE);                                                           // side walls
  B(31, 6, -4, 1, 12, 60, C(214, 190, 160), MAT_CONCRETE);
  // roller door, half rolled up, daylight outside
  float dx = -5.f;
  E(dx, 4.4f, 8.95f, 12, 7, 0.1f, C(255, 246, 214));
  E(dx, 1.2f, 8.93f, 12, 2.6f, 0.1f, C(168, 190, 150));
  B(dx - 6.6f, 3.9f, 8.7f, 1.2f, 8.4f, 0.8f, C(96, 106, 130), MAT_METAL); B(dx + 6.6f, 3.9f, 8.7f, 1.2f, 8.4f, 0.8f, C(96, 106, 130), MAT_METAL);
  B(dx, 8.3f, 8.5f, 14, 1.2f, 1.2f, C(96, 106, 130), MAT_METAL);
  for (int i = 0; i < 4; i++) B(dx, 7.6f - i * 0.44f, 8.4f, 12, 0.4f, 0.3f, C(206, 210, 220), MAT_METAL);              // the slats that are still down
  B(dx, 6.0f, 8.4f, 12, 0.5f, 0.3f, C(255, 214, 40), MAT_METAL);
  // pegboard with tools
  B(14.f, 5.2f, 8.7f, 9.4f, 5.4f, 0.3f, C(204, 160, 98), MAT_WOOD);
  for (int i = 0; i < 6; i++) { float x = 10.5f + i * 1.4f; B(x, 6.2f, 8.5f, 0.22f, 1.8f, 0.2f, C(70, 70, 82), MAT_METAL); B(x, 7.2f + (i % 2) * 0.1f, 8.5f, 0.9f, 0.45f, 0.25f, i % 2 ? C(220, 60, 60) : C(60, 150, 220), MAT_METAL); }
  for (int i = 0; i < 5; i++) { float x = 11.f + i * 1.7f; Cy(x, 4.4f, 8.5f, 0.45f, 0.3f, i % 2 ? C(255, 190, 40) : C(235, 90, 70), MAT_GLOSS); }
  g.prim(P_TORUS, {13.5f, 3.3f, 8.5f}, {1.8f, 1.8f, 1.8f}, C(40, 40, 46), 0, Mode::Lit);                                // coiled hose
  // workbench with a very suspicious gnome
  B(14.5f, 1.7f, 5.8f, 8.5f, 0.35f, 2.6f, C(170, 120, 72), MAT_WOOD);
  for (int i = -1; i <= 1; i += 2) { B(14.5f + i * 3.9f, 0.85f, 5.2f, 0.4f, 1.7f, 0.4f, C(80, 82, 96), MAT_METAL); B(14.5f + i * 3.9f, 0.85f, 6.5f, 0.4f, 1.7f, 0.4f, C(80, 82, 96), MAT_METAL); }
  B(14.5f, 0.55f, 5.8f, 7.6f, 0.2f, 2.f, C(120, 124, 140), MAT_METAL);
  B(11.5f, 2.3f, 5.8f, 1.1f, 0.9f, 0.9f, C(96, 100, 112), MAT_METAL);                                                  // vice
  Cy(16.8f, 2.2f, 5.6f, 0.4f, 0.55f, C(250, 250, 245), MAT_GLOSS);                                                      // mug
  // shelves with oil cans, tyres, a red toolbox
  for (int i = 0; i < 3; i++) B(-19.f, 1.4f + i * 2.f, 7.6f, 7.5f, 0.2f, 1.8f, C(90, 100, 130), MAT_METAL);
  B(-22.5f, 3.f, 7.6f, 0.25f, 6.2f, 1.8f, C(90, 100, 130), MAT_METAL); B(-15.5f, 3.f, 7.6f, 0.25f, 6.2f, 1.8f, C(90, 100, 130), MAT_METAL);
  for (int r = 0; r < 3; r++) for (int i = 0; i < 6; i++) Cy(-21.6f + i * 1.25f, 1.9f + r * 2.f, 7.6f, 0.42f, 0.9f, ((i + r) % 3 == 0) ? C(255, 190, 40) : (((i + r) % 3 == 1) ? C(220, 60, 60) : C(70, 160, 230)), MAT_GLOSS);
  for (int i = 0; i < 4; i++) g.add(P_TORUS, Xf::T(-12.f, 0.42f + i * 0.78f, 5.6f) * Xf::S(2.4f, 2.4f, 2.4f), C(30, 30, 36), Mode::Lit, exOf(0, MAT_TYRE));
  B(-9.5f, 0.6f, 6.4f, 2.4f, 1.2f, 1.4f, C(214, 54, 54), MAT_GLOSS); B(-9.5f, 1.25f, 6.4f, 2.5f, 0.12f, 1.5f, C(150, 36, 36), MAT_GLOSS);
  for (int i = 0; i < 3; i++) B(-9.5f, 0.3f + i * 0.4f, 5.69f, 2.0f, 0.06f, 0.05f, C(60, 20, 20));
  Cy(26.f, 1.f, 6.f, 0.8f, 2.f, C(210, 50, 50), MAT_METAL); Cy(27.8f, 1.f, 6.f, 0.8f, 2.f, C(60, 120, 210), MAT_METAL);      // oil drums
  // hydraulic turntable with a hazard ring
  g.prim(P_DISC, {-4.6f, 0.02f, 0}, {11.5f, 1, 11.5f}, C(60, 62, 76), 0, Mode::Lit);
  for (int i = 0; i < 28; i++) { float a = i * 6.2832f / 28.f; g.prim(P_BOX, {-4.6f + std::cos(a) * 5.4f, 0.06f, std::sin(a) * 5.4f}, {1.2f, 0.08f, 0.55f}, i % 2 ? C(255, 214, 40) : C(30, 28, 40), -a, Mode::Lit); }
  g.prim(P_DISC, {-4.6f, 0.07f, 0}, {9.6f, 1, 9.6f}, C(96, 100, 120), 0, Mode::Lit, exOf(0, MAT_METAL));
  // ceiling tubes and cheerful signage
  for (int i = -2; i <= 2; i++) { E(i * 9.f - 2.f, 10.6f, -3, 0.5f, 0.2f, 12, C(255, 238, 190)); B(i * 9.f - 2.f, 10.9f, -3, 0.9f, 0.2f, 12.4f, C(80, 86, 104), MAT_METAL); }
  B(-5.f, 9.6f, 8.8f, 9.f, 1.4f, 0.2f, C(255, 214, 40)); B(-5.f, 9.6f, 8.7f, 9.5f, 1.8f, 0.2f, C(30, 28, 40));
  for (int i = 0; i < 9; i++) B(-8.4f + i * 0.85f, 9.6f, 8.68f, 0.5f, 0.9f, 0.1f, i % 3 == 0 ? C(235, 70, 90) : C(40, 30, 80));
  (void)t;
}

static void dropItem(DrawCtx& c, ItemId id, V3 pos, float yaw, float sc = 1.f, int idx = 0) {
  Item it; it.alive = true; it.id = id; it.pos = pos; it.yaw = yaw; it.scale = sc; it.st = IState::Rest; it.tint = idx;
  drawItem(c, it, 5000 + idx);
}

// toy buttons always do something silly
void App::sillyPress(const Nav& n, V3 where) {
  (void)where;
  if (n.z) { audio.play((Sfx)((int)Sfx::FartA + (int)(timeS * 7) % 3), 1.f, 0.9f + 0.2f * ((int)(timeS * 13) % 3)); sillyKind = 0; sillyT = 0.5f; }
  if (n.l) { audio.play((Sfx)((int)Sfx::HornClassic + (int)(timeS * 5) % 7), 0.9f); sillyKind = 1; sillyT = 0.5f; }
  if (n.r) { audio.play(Sfx::Burp, 0.9f, 0.9f + 0.4f * ((int)(timeS * 9) % 3) / 2.f); sillyKind = 2; sillyT = 0.5f; }
  if (n.cu) audio.play(Sfx::Boing, 0.8f, 1.2f);
  if (n.cd) audio.play(Sfx::Squeak, 0.9f, 0.8f);
  if (n.cl) audio.play(Sfx::GooseHonk, 0.7f);
  if (n.cr) audio.play(Sfx::Sproing, 0.8f);
}

static void backdropTint(App& a, float alpha) { DrawRectangle(0, 0, a.W, a.H, C(20, 15, 40, (int)(alpha * 255))); }

// ---------------------------------------------------------------- title
void App::titleFrame(float dt) {
  sillyT = std::max(0.f, sillyT - dt);
  static const char* items[] = {"PLAY", "MINI GAMES", "PRACTICE", "PHONE", "PAD SETUP", "SETTINGS", "SECRETS", "QUIT"};
  int count = 8;
  int pickedDev = -999; bool ok = false;
  for (Device& d : input.devices()) {
    if (!d.connected) continue;
    Nav n = nav(d, dt);
    sillyPress(n, V3{});
    if (d.id == DEV_KB0) mouseRows(n, quitAsk ? quitSel : menuSel);
    if (quitAsk) {
      if (n.up || n.down || n.left || n.right) { quitSel ^= 1; audio.play(Sfx::UiMove); }
      if (n.b || ((n.a || n.start) && quitSel == 0)) { quitAsk = false; audio.play(Sfx::UiSelect); break; }
      if (n.a || n.start) { quit = true; break; }
      continue;
    }
    if (n.up && menuSel > 0) { menuSel--; audio.play(Sfx::UiMove); }                 // no way around the end: up on PLAY stays on PLAY
    if (n.down && menuSel < count - 1) { menuSel++; audio.play(Sfx::UiMove); }
    if (n.b) { menuSel = count - 1; ok = true; break; }
    if (n.a || n.start) { ok = true; pickedDev = d.id; }
  }
  audio.setMusic((int)MusicKind::Menu, 1.f);
  if (ok) {
    audio.play(Sfx::UiSelect);
    if (menuSel <= 2) {
      partyMode = menuSel == 1; practiceWanted = menuSel == 2;
      slot[0] = Slot{}; slot[1] = Slot{};
      slot[0].ch = cfg.lastChar[0]; slot[0].col = cfg.lastCol[0]; slot[1].ch = cfg.lastChar[1]; slot[1].col = cfg.lastCol[1];
      slot[0].kid = cfg.kid[0]; slot[1].kid = cfg.kid[1];
      slot[0].joined = true; slot[0].dev = pickedDev; buddyMode = false;
      Device* d = input.find(pickedDev);
      changeScreen(Screen::Join);
      if (d && !d->keyboard && d->needsSetup) wizardBegin(pickedDev, (int)Screen::Join);
    } else if (menuSel == 3) phoneOpen(0);
    else if (menuSel == 4) {
      // set up the first real pad found, otherwise explain
      Device* pad = nullptr;
      for (Device& d : input.devices()) if (!d.keyboard && d.connected) { pad = &d; if (d.id == pickedDev) break; }   // the pad that asked, else the last one
      if (pad) { wizardBegin(pad->id, (int)Screen::Title); wiz.pick = input.pads().size() > 1; }
      else say("No pad found. Plug it in. It will be delighted.");
    } else if (menuSel == 5) changeScreen(Screen::Settings);
    else if (menuSel == 6) changeScreen(Screen::Secrets);
    else { quitAsk = true; quitSel = 0; hotsNext.clear(); }
  }
  float u = U(H);
  float bounce = std::sin(timeS * 2.2f) * 0.25f;
  titleTruckYaw = 0.5f + std::sin(timeS * 0.5f) * 0.25f;
  BeginDrawing();
  ClearBackground(BLACK);
  scene->applyMood(1);
  drawStageBackdrop([&](DrawCtx& c) {
    lawnScene(c, gfx, stage, timeS, true);
    drawTruckStage(c, V3{-10.5f, 0.0f + bounce * 0.02f, -5.5f}, PI_F + 0.6f + std::sin(timeS * 0.5f) * 0.12f, cfg.style, 1.f);
    for (int i = 0; i < 6; i++) drawCrewStage(c, i, (i * 2) % PAINT_COUNT, V3{-(4.8f + i * 1.2f) - (i % 2) * 0.1f, 0, -10.6f + (i % 2) * 0.9f}, PI_F + 0.12f * (i - 2.5f), i, (i % 2) ? Arms::Up : Arms::Hang, std::sin(timeS * (2.f + i * 0.4f) + i) * 0.05f);
    dropItem(c, ItemId::BinWheelie, V3{2.5f, 0, -4.f}, 0.5f, 1.f, 0);
    dropItem(c, ItemId::Gnome, V3{0.5f, 0, -3.f}, 3.f, 1.4f, 1);
    dropItem(c, ItemId::Flamingo, V3{-5.5f, 0, -2.5f}, 0.2f, 1.f, 2);
    dropItem(c, ItemId::BinRecycle, V3{-15.f, 0, -3.5f}, 0.1f, 1.f, 3);
  }, C(90, 160, 235), C(205, 232, 250), V3{-3.f, 2.6f, -18.f}, V3{-4.4f, 1.9f, -4.f}, 36.f,
     [&](int tw, int th) { ui::sunburst(tw * 0.5f, th * 0.24f, std::max(tw, th) * 2.2f, 24, timeS * 0.06f, C(255, 255, 255, 46), C(255, 255, 255, 0)); });   // rays live in the sky, behind everything
  // logo
  float lx = W / 2.f, ly = 28 * u;
  float bob = std::sin(timeS * 2.5f) * 6 * u;
  (void)bob;
  ui::halftone(Rectangle{0, 0, 520 * u, 420 * u}, C(255, 255, 255, 60), 22 * u, timeS, 0);
  ui::halftone(Rectangle{W - 520 * u, H - 380 * u, 520 * u, 380 * u}, C(20, 15, 40, 60), 22 * u, timeS, 3);
  ui::logoText("CHAOS", lx, ly, 230 * u, C(255, 220, 50), INK, timeS, screenT * 1.3f);
  ui::logoText("COLLECTION", lx, ly + 205 * u, 120 * u, C(255, 110, 140), INK, timeS, screenT * 1.3f - 0.5f, 1.7f);
  {
    const char* sub = "A GARBAGE CREW SIMULATOR THAT HAS REGRETS";
    float sw = ui::textWidth(sub, 34 * u) + 70 * u, sy = ly + 330 * u;
    ui::hazardStripe(Rectangle{lx - sw / 2 - 26 * u, sy + 4 * u, 26 * u, 52 * u}, timeS, 26 * u);
    ui::hazardStripe(Rectangle{lx + sw / 2, sy + 4 * u, 26 * u, 52 * u}, timeS, 26 * u);
    DrawRectangleRounded(Rectangle{lx - sw / 2 - 4, sy, sw + 8, 60 * u}, 0.3f, 8, INK);
    DrawRectangleRounded(Rectangle{lx - sw / 2, sy + 4, sw, 60 * u - 8}, 0.3f, 8, C(40, 30, 80));
    ui::text(sub, lx, sy + 9 * u, 34 * u, C(255, 220, 50), Align::Center, C(0, 0, 0, 0));
  }
  // menu
  float mw = 520 * u, mh = 58 * u, mx = W / 2.f - mw / 2.f - 360 * u, my = H * 0.45f;
  if (mx < 20) mx = 20;
  for (int i = 0; i < count; i++) {
    menuRow(i, Rectangle{mx, my + i * (mh + 9 * u), mw, mh}, items[i], i == 3 && desk.ready ? "Ready!" : "", i == menuSel, false, i == 1 ? ui::Icon::Trophy : i == 2 ? ui::Icon::Fist : ui::Icon::None);
  }
  if (toastT > 0) ui::text(toast, W / 2.f, H - 110 * u, 30 * u, C(255, 240, 120), Align::Center, INK, 3 * u);
  int padCount = 0; for (Device& d : input.devices()) if (!d.keyboard && d.connected) padCount++;
  char b[96]; std::snprintf(b, sizeof b, "%d controller%s + keyboard", padCount, padCount == 1 ? "" : "s");
  if (padCount) ui::text(b, W - 20 * u, 20 * u, 26 * u, WHITE, Align::Right, INK, 3 * u);
  else for (int i = 0; i < 2; i++) {   // no pads: who plays with which keys
    const Device* d = input.find(i ? DEV_KB1 : DEV_KB0); const float x = W - 400 * u, y = (24 + i * 124) * u;
    DrawRectangleRounded(Rectangle{x - 4 * u, y - 4 * u, 388 * u, 116 * u}, 0.25f, 8, INK); DrawRectangleRounded(Rectangle{x, y, 380 * u, 108 * u}, 0.23f, 8, i ? C(140, 90, 220) : C(232, 70, 70));
    ui::text(i ? "PLAYER 2" : "PLAYER 1", x + 16 * u, y + 36 * u, 36 * u, WHITE, Align::Left, INK, 3 * u);
    drawGlyph(d, Btn::COUNT, x + 236 * u, y + 54 * u, 46 * u); drawGlyph(d, Btn::A, x + 334 * u, y + 54 * u, 32 * u);
  }
  if (quitAsk) {
    hotsNext.clear(); DrawRectangle(0, 0, W, H, C(20, 15, 40, 170));
    const float qw = 760 * u, qx = (W - qw) / 2, qy = H * 0.28f;
    ui::ticket(Rectangle{qx, qy, qw, 420 * u}, C(255, 248, 225), -0.008f);
    ui::logoText("REALLY QUIT?", W / 2.f, qy + 26 * u, 92 * u, C(255, 220, 50), INK, timeS, 3.f);
    menuRow(0, Rectangle{qx + 90 * u, qy + 160 * u, qw - 180 * u, 92 * u}, "NO, KEEP PLAYING", "", quitSel == 0, false, ui::Icon::Play);
    menuRow(1, Rectangle{qx + 90 * u, qy + 276 * u, qw - 180 * u, 92 * u}, "YES, QUIT", "", quitSel == 1, false, ui::Icon::Quit);
  }
  hintBar({{Tip::Move, "CHOOSE"}, {Tip::OK, "OK"}});
  endDrawing();
}

// ---------------------------------------------------------------- join
std::vector<int> App::devicesPressing(float dt, bool* anyOut) {
  std::vector<int> out; bool any = false;
  for (Device& d : input.devices()) { if (!d.connected) continue; Nav n = nav(d, dt); if (n.a || n.start) { out.push_back(d.id); any = true; } }
  if (anyOut) *anyOut = any;
  return out;
}

static bool rawTouched(const Device& d) {
  if (d.keyboard) return false;
  for (size_t i = 0; i < d.raw.buttons.size(); i++) if (d.raw.buttons[i]) return true;
  for (size_t i = 0; i < d.raw.hats.size(); i++) if (d.raw.hats[i]) return true;
  for (size_t i = 0; i < d.raw.axes.size(); i++) { float base = i < d.rest.axes.size() ? d.rest.axes[i] : 0; if (std::fabs(d.raw.axes[i] - base) > 0.7f) return true; }
  return false;
}

void App::joinFrame(float dt) {
  sillyT = std::max(0.f, sillyT - dt);
  audio.setMusic((int)MusicKind::Menu, 1.f);
  bool go = false;
  auto empty = [&]() { slot[1] = Slot{}; slot[1].ch = cfg.lastChar[1]; slot[1].col = cfg.lastCol[1]; };
  auto join = [&](int i, int dev) { slot[i].joined = true; slot[i].buddy = false; slot[i].dev = dev; buddyMode = false; menuSel = 0; audio.play(Sfx::Ding, 1.f, i ? 1.3f : 1.f); };
  auto act = [&]() {                                                 // player 1 confirms: the robot, a friend at the keyboard, or on we go
    if (slot[1].joined) go = true;
    else if (menuSel == 1) { join(1, slot[0].dev == DEV_KB0 ? DEV_KB1 : DEV_KB0); shareKeys(); }
    else { slot[1].joined = slot[1].buddy = true; buddyMode = go = true; }
  };
  // two gamepads: say plainly who plays with what, anybody may choose
  const std::vector<int> padIds = input.pads(); bool unknownPad = false;
  for (size_t i = 0; i < padIds.size() && i < 2; i++) if (const Device* d = input.find(padIds[i])) unknownPad |= d->needsSetup;
  const bool duo = padIds.size() >= 2 && !unknownPad;
  if (duo) {
    menuSel = std::clamp(menuSel, 0, 3); bool back = false, ok = false;
    for (Device& d : input.devices()) {
      if (!d.connected) continue;
      Nav n = nav(d, dt); sillyPress(n, V3{});
      if (d.id == DEV_KB0 && mouseRows(n, menuSel)) { ok = true; break; }
      if (n.up) { menuSel = (menuSel + 3) % 4; audio.play(Sfx::UiMove); }
      if (n.down) { menuSel = (menuSel + 1) % 4; audio.play(Sfx::UiMove); }
      if (screenT > 0.3f && (n.a || n.start)) { ok = true; break; }
      if (n.b) { back = true; break; }
    }
    if (back) { slot[0] = Slot{}; empty(); buddyMode = false; menuSel = 0; audio.play(Sfx::UiMove, 1.f, 0.8f); changeScreen(Screen::Title); return; }
    if (ok && menuSel == 1) { swapPads = !swapPads; menuSel = 0; ok = false; audio.play(Sfx::Boing); }
    const int a = padIds[swapPads ? 1 : 0], b = padIds[swapPads ? 0 : 1];
    slot[0].joined = true; slot[0].buddy = false; slot[0].dev = a;
    slot[1].joined = true; slot[1].buddy = buddyMode = menuSel == 2; slot[1].dev = menuSel == 2 ? -99 : menuSel == 3 ? DEV_KB0 : b;
    input.splitKeys = false;
    if (ok) go = true;
  } else {
  // somebody else at the same keyboard presses their own key
  const bool friendKey = !input.splitKeys && slot[0].joined && slot[0].dev == DEV_KB0 && !slot[1].joined && (input.pressed(KEY_PERIOD) || input.pressed(KEY_KP_0));
  if (friendKey) { join(1, DEV_KB1); shareKeys(); }
  for (Device& d : input.devices()) {
    if (!d.connected) continue;
    // unknown pads: any touch starts the setup wizard
    if (d.needsSetup && !d.keyboard && rawTouched(d) && screenT > 0.5f) { wizardBegin(d.id, (int)Screen::Join); return; }
    Nav n = nav(d, dt);
    sillyPress(n, V3{});
    if (d.id == DEV_KB0 && mouseRows(n, menuSel) && slot[0].joined) { act(); break; }      // the mouse speaks for player 1
    int mine = slot[0].joined && slot[0].dev == d.id ? 0 : (slot[1].joined && !slot[1].buddy && slot[1].dev == d.id ? 1 : -1);
    if ((n.a || n.start) && mine < 0 && !d.needsSetup) {
      if (!slot[0].joined) join(0, d.id);
      else if (!slot[1].joined) join(1, d.id);
    } else if (mine >= 0) {
      if (mine == 0 && !slot[1].joined && (n.up || n.down || n.left || n.right)) { menuSel ^= 1; audio.play(Sfx::UiMove); }
      if (n.start || n.a) { if (mine == 0) act(); else go = true; break; }
      if (n.b) {
        if (mine == 1) empty();
        else if (slot[1].joined) { slot[0] = slot[1]; slot[0].ready = false; empty(); }
        else { slot[0] = Slot{}; empty(); changeScreen(Screen::Title); return; }
        audio.play(Sfx::UiMove, 1.f, 0.8f); break;
      }
    }
  }
  }
  if (go) {
    audio.play(Sfx::UiSelect);
    if (slot[1].buddy) { slot[1].dev = -99; if (slot[1].ch == slot[0].ch) slot[1].ch = (slot[0].ch + 3) % CHAR_COUNT; }
    slot[0].ready = slot[1].ready = false;
    changeScreen(Screen::Select);
    return;
  }
  float u = U(H);
  BeginDrawing();
  ClearBackground(BLACK);
  scene->applyMood(1);
  drawStageBackdrop([&](DrawCtx& c) {
    lawnScene(c, gfx, stage, timeS, false);
    drawTruckStage(c, V3{0, 0, 2.5f}, 0.3f + std::sin(timeS * 0.4f) * 0.15f, cfg.style, 1.f);
  }, C(120, 180, 240), C(210, 235, 250), V3{0, 3.4f, -14.5f}, V3{0, 4.4f, 0}, 40.f,
     [&](int tw, int th) { ui::sunburst(tw * 0.5f, th * 0.3f, std::max(tw, th) * 2.2f, 26, timeS * 0.05f, C(255, 255, 255, 46), C(255, 255, 255, 0)); });
  backdropTint(*this, 0.12f);
  ui::halftone(Rectangle{0, H - 380 * u, 520 * u, 380 * u}, C(255, 255, 255, 60), 22 * u, timeS, 2);
  ui::halftone(Rectangle{W - 520 * u, 0, 520 * u, 380 * u}, C(20, 15, 40, 50), 22 * u, timeS, 1);
  ui::logoText("WHO'S ON THE CREW?", W / 2.f, 20 * u, 100 * u, C(255, 220, 50), INK, timeS, screenT * 1.5f);
  for (int i = 0; i < 2; i++) {
    float cw = 560 * u, ch = (duo ? 380 : 520) * u;
    float cx = W / 2.f + (i == 0 ? -1 : 1) * (cw / 2 + 30 * u), cy = 200 * u;
    Slot& s = slot[i];
    float enter = ui::easeOutBack(std::min(1.f, std::max(0.f, screenT * 2.f - i * 0.25f)));
    cy += (1.f - enter) * 700 * u;
    ui::ticket(Rectangle{cx - cw / 2, cy, cw, ch}, s.joined ? C(255, 248, 225) : C(58, 50, 112), i == 0 ? -0.012f : 0.012f);
    {
      Color pc = i == 0 ? C(232, 70, 70) : C(140, 90, 220);
      float rw2 = 330 * u, rh2 = 70 * u;
      DrawRectangleRounded(Rectangle{cx - rw2 / 2 - 5, cy - 30 * u - 5, rw2 + 10, rh2 + 10}, 0.4f, 8, INK);
      DrawRectangleRounded(Rectangle{cx - rw2 / 2, cy - 30 * u, rw2, rh2}, 0.4f, 8, pc);
      DrawRectangleRounded(Rectangle{cx - rw2 / 2 + 10, cy - 30 * u + 5, rw2 - 20, rh2 * 0.3f}, 0.8f, 6, ui::withAlpha(WHITE, 0.3f));
      ui::text(i == 0 ? "PLAYER 1" : "PLAYER 2", cx, cy - 22 * u, 54 * u, WHITE, Align::Center, INK, 4 * u);
    }
    if (s.joined) {
      const Device* d = input.find(s.dev);
      std::string nm = d ? (d->keyboard ? (input.splitKeys ? "KEYBOARD" : "WHOLE KEYBOARD") : d->name) : "?";
      if (nm.size() > 30) nm = nm.substr(0, 30);
      if (duo) {   // press anything: your card answers
        const bool touch = d && (d->keyboard ? (d->frame.a || std::hypot(d->frame.sx, d->frame.sy) > 0.5f) : (rawTouched(*d) || std::hypot(d->frame.sx, d->frame.sy) > 0.5f));
        nm = s.buddy ? "THE ROBOT" : !d ? "?" : d->keyboard ? "KEYBOARD" : d->id == padIds[0] ? "GAMEPAD 1" : "GAMEPAD 2";
        ui::logoText(s.buddy ? "BEEP!" : touch ? "THAT'S ME!" : "READY!", cx, cy + 90 * u, (touch ? 96 : 120) * u, touch ? C(255, 150, 40) : C(70, 205, 100), INK, timeS, screenT * 2.f - 0.4f, (float)i);
      } else
      ui::logoText("READY!", cx, cy + 90 * u, 120 * u, C(70, 205, 100), INK, timeS, screenT * 2.f - 0.4f, (float)i);
      ui::text(nm, cx, cy + 240 * u, 34 * u, C(80, 60, 120), Align::Center, C(0, 0, 0, 0));
      if (duo) ui::text(s.buddy ? "plays along by itself" : "press any button to see who you are", cx, cy + 300 * u, 28 * u, C(80, 60, 120), Align::Center, C(0, 0, 0, 0));
      else drawGlyph(d, Btn::COUNT, cx - 120 * u, cy + 370 * u, 72 * u); if (!duo) drawGlyph(d, Btn::A, cx + 40 * u, cy + 370 * u, 44 * u); if (!duo) drawGlyph(d, Btn::B, cx + 150 * u, cy + 370 * u, 44 * u);
    } else {
      const float pulse = 1.f + std::sin(timeS * 5.f) * 0.05f; const bool keys = i == 1 && slot[0].joined && slot[0].dev == DEV_KB0;
      const Device* kb = input.find(keys ? DEV_KB1 : DEV_KB0), *pad = nullptr; for (const Device& d : input.devices()) if (!d.keyboard) pad = &d;
      static const Device anyPad;
      ui::text(i ? "2ND PLAYER? PRESS" : "PRESS", cx, cy + 80 * u, 50 * u, WHITE, Align::Center, INK, 4 * u);
      drawGlyph(kb, Btn::A, cx - 130 * u, cy + 220 * u, 62 * u * pulse); ui::text("KEYBOARD", cx - 130 * u, cy + 290 * u, 34 * u, WHITE, Align::Center, INK, 3 * u);
      ui::text("OR", cx, cy + 200 * u, 40 * u, C(255, 240, 150), Align::Center, INK, 3 * u);
      drawGlyph(pad ? pad : &anyPad, Btn::A, cx + 130 * u, cy + 220 * u, 52 * u * pulse); ui::text("GAMEPAD", cx + 130 * u, cy + 290 * u, 34 * u, WHITE, Align::Center, INK, 3 * u);
      if (keys) { drawGlyph(kb, Btn::COUNT, cx - 60 * u, cy + 410 * u, 60 * u); drawGlyph(kb, Btn::A, cx + 60 * u, cy + 410 * u, 38 * u); drawGlyph(kb, Btn::B, cx + 150 * u, cy + 410 * u, 38 * u); }
    }
  }
  if (duo) {
    static const char* rows[4] = {"2 PLAYERS: 2 GAMEPADS", "SWAP PLAYERS", "1 PLAYER + THE ROBOT", "GAMEPAD + KEYBOARD"};
    static const ui::Icon ic[4] = {ui::Icon::Flag, ui::Icon::Kid, ui::Icon::Robot, ui::Icon::Kid};
    for (int i = 0; i < 4; i++) menuRow(i, Rectangle{W / 2.f - 430 * u, H - (452 - i * 94) * u, 860 * u, 84 * u}, rows[i], "", menuSel == i, false, ic[i]);
  } else if (slot[0].joined) {
    const float bh = 104 * u, by = H - 196 * u;
    if (slot[1].joined) menuRow(0, Rectangle{W / 2.f - 260 * u, by, 520 * u, bh}, "LET'S GO!", "", true, false, ui::Icon::Flag);
    else {
      menuRow(0, Rectangle{W / 2.f - 850 * u, by, 900 * u, bh}, "PLAY ALONE WITH THE ROBOT", "", menuSel == 0, false, ui::Icon::Robot);
      menuRow(1, Rectangle{W / 2.f + 90 * u, by, 760 * u, bh}, slot[0].dev >= 0 ? "FRIEND AT THE KEYBOARD" : "TWO AT THE KEYBOARD", "", menuSel == 1, false, ui::Icon::Kid);
    }
  }
  hintBar({{duo ? Tip::Move : Tip::Side, "CHOOSE"}, {Tip::OK, "OK"}, {Tip::Back, "BACK"}});
  endDrawing();
}

// ---------------------------------------------------------------- character select
static void statBar(float x, float y, float w, float h, const char* label, float v, Color c, ui::Icon ic = ui::Icon::None) {
  if (ic != ui::Icon::None) { DrawCircle((int)(x + h * 0.8f), (int)(y + h * 0.65f), h * 0.95f, INK); DrawCircle((int)(x + h * 0.8f), (int)(y + h * 0.65f), h * 0.82f, c); ui::icon(ic, x + h * 0.8f, y + h * 0.65f, h * 0.55f, WHITE); }
  ui::text(label, x + h * 2.1f, y - 2, h * 1.1f, C(80, 60, 120), Align::Left, C(0, 0, 0, 0));
  ui::bar(Rectangle{x + 150 * (h / 22.f) + h, y + 2, w - h, h}, clampf(v, 0.05f, 1.f), c, C(210, 200, 230));
}

void App::selectFrame(float dt) {
  sillyT = std::max(0.f, sillyT - dt);
  audio.setMusic((int)MusicKind::Menu, 1.f);
  bool allReady = true; const bool p1Ready = slot[0].ready;
  const Hot* clicked = input.mouse.click ? hotUnder(input.mouse.pos) : nullptr;
  // who controls which card: humans control their own, the buddy card is controlled by P1 after P1 is ready
  for (int i = 0; i < 2; i++) {
    Slot& s = slot[i];
    if (!s.joined) continue;
    int ctlDev = s.buddy ? slot[0].dev : s.dev;
    Device* d = input.find(ctlDev);
    if (!d || !d->connected) { allReady = false; continue; }
    // one device, two cards: player 1 first, then the robot. Only the card whose turn it is reads the buttons (a press counts once)
    const bool turn = !slot[1].buddy || (i == 1) == p1Ready;
    if (!turn) { if (!s.ready) allReady = false; continue; }
    Nav n = nav(*d, dt);
    if (clicked && clicked->id / 100 == i) {
      const int k = clicked->id % 100;
      if (k == 0) n.left = true; else if (k == 1) n.right = true; else if (k == 2) (s.ready ? n.b : n.a) = true; else if (k == 3) n.l = true;
      else if (!s.ready) { s.col = std::min(k - 10, PAINT_COUNT - 1); audio.play(Sfx::Pop, 0.7f, 1.2f); }
    }
    if (n.b && !s.ready) {                                       // back: from the robot to player 1, from player 1 to the crew
      audio.play(Sfx::UiMove, 1.f, 0.8f);
      if (s.buddy) { slot[0].ready = false; allReady = false; continue; }
      for (Slot& o : slot) o.ready = false;
      if (slot[1].buddy) { slot[1] = Slot{}; slot[1].ch = cfg.lastChar[1]; slot[1].col = cfg.lastCol[1]; buddyMode = false; }
      changeScreen(Screen::Join); return;
    }

    sillyPress(n, V3{});
    if (!s.ready) {
      if (n.left) { s.ch = (s.ch + CHAR_COUNT - 1) % CHAR_COUNT; audio.play(Sfx::UiMove); sillyT = 0.3f; sillyKind = i; audio.play((Sfx)((int)Sfx::Voice1 + charDef(s.ch).voice), 0.6f, charDef(s.ch).pitch); }
      if (n.right) { s.ch = (s.ch + 1) % CHAR_COUNT; audio.play(Sfx::UiMove); audio.play((Sfx)((int)Sfx::Voice1 + charDef(s.ch).voice), 0.6f, charDef(s.ch).pitch); sillyT = 0.3f; sillyKind = i; }
      if (n.up) { s.col = (s.col + 1) % PAINT_COUNT; audio.play(Sfx::Pop, 0.7f, 1.2f); }
      if (n.down) { s.col = (s.col + PAINT_COUNT - 1) % PAINT_COUNT; audio.play(Sfx::Pop, 0.7f, 0.9f); }
      if (n.z && s.buddy) { s.ch = (int)(timeS * 1000) % CHAR_COUNT; audio.play(Sfx::Sproing); }
      if (n.cl) s.kid = !s.kid;      // kid mode lives on C-left here too
      if (n.a || n.start) { s.ready = true; audio.play(Sfx::Fanfare, 0.5f, 1.f + 0.3f * i); audio.play((Sfx)((int)Sfx::Voice1 + charDef(s.ch).voice), 0.9f, charDef(s.ch).pitch * 1.3f); }
    } else if (n.b) { s.ready = false; audio.play(Sfx::UiMove, 1.f, 0.8f); if (s.buddy == false && i == 0) slot[1].ready = slot[1].buddy ? false : slot[1].ready; }
    if (!s.ready) allReady = false;
    // kid mode via L button (clearly labelled on screen)
    if (n.l && !s.ready) { s.kid = !s.kid; audio.play(s.kid ? Sfx::Ding : Sfx::Tick); }
  }
  if (allReady) {
    for (int i = 0; i < 2; i++) if (slot[i].joined) { cfg.lastChar[i] = slot[i].ch; cfg.lastCol[i] = slot[i].col; cfg.kid[i] = slot[i].kid; }
    if (partyMode) partyStart();                                 // every mini game explains itself, and the truck stays in the garage
    else if (practiceDue()) practiceStart(); else changeScreen(Screen::Garage);
    return;
  }
  float u = U(H);
  BeginDrawing();
  ClearBackground(BLACK);
  scene->applyMood(1);
  int n2 = (slot[1].joined ? 2 : 1);
  drawStageBackdrop([&](DrawCtx& c) {
    gfx.prim(P_BOX, {0, -0.55f, 0}, {80, 1, 60}, C(120, 96, 190), 0, Mode::Lit);
    for (int i = 0; i < 2; i++) {
      if (!slot[i].joined) continue;
      float x = n2 == 1 ? 0.f : (i == 0 ? 2.6f : -2.6f);   // the camera looks along +z, so +x is on the left, above player 1's card
      gfx.prim(P_CYL, {x, 0.12f, 0}, {5.4f, 0.24f, 5.4f}, C(48, 40, 84), 0, Mode::Lit, exOf(0, MAT_METAL));
      gfx.prim(P_DISC, {x, 0.26f, 0}, {5.0f, 1, 5.0f}, kPaints[slot[i].col % PAINT_COUNT].c, 0, Mode::Lit, exOf(0, MAT_EMIT));
      gfx.prim(P_DISC, {x, 0.27f, 0}, {4.2f, 1, 4.2f}, C(246, 242, 255), 0, Mode::Lit, exOf(0, MAT_GLOSS));
      gfx.prim(P_CONE, {x, 7.f, 0}, {6.5f, 14.f, 6.5f}, C(255, 244, 200), 0, Mode::Add, 0.0f);
      float spin = std::sin(timeS * 0.9f + i) * 0.35f;
      drawCrewStage(c, slot[i].ch, slot[i].col, V3{x, 0.28f, 0}, PI_F + spin + (i == 0 ? -0.2f : 0.2f), i, slot[i].ready ? Arms::Up : Arms::Hang, 0.f, slot[i].ready ? i % 3 : -1);
    }
  }, C(95, 60, 170), C(235, 140, 190), V3{0, 0.9f, -9.f}, V3{0, -0.3f, 0}, 34.f,
     [&](int tw, int th) { ui::sunburst(tw * 0.5f, th * 0.4f, std::max(tw, th) * 2.2f, 30, timeS * 0.05f, C(255, 255, 255, 44), C(255, 255, 255, 0)); });
  ui::halftone(Rectangle{0, 0, 520 * u, 380 * u}, C(255, 255, 255, 60), 22 * u, timeS, 0);
  ui::halftone(Rectangle{W - 520 * u, 0, 520 * u, 380 * u}, C(255, 255, 255, 60), 22 * u, timeS, 1);
  ui::logoText("PICK YOUR FIGHTER", W / 2.f, 14 * u, 96 * u, C(255, 220, 50), INK, timeS, screenT * 1.5f);
  for (int i = 0; i < 2; i++) {
    if (!slot[i].joined) continue;
    Slot& s = slot[i];
    const CharDef& cd = charDef(s.ch);
    float pw = 560 * u, px = n2 == 1 ? W / 2.f - pw / 2 : (i == 0 ? W * 0.25f - pw / 2 : W * 0.75f - pw / 2);
    float py = H - 440 * u;
    bool waiting = s.buddy && !slot[0].ready;
    ui::ticket(Rectangle{px, py, pw, 345 * u}, s.ready ? C(205, 255, 214) : C(255, 248, 225), i == 0 ? -0.008f : 0.008f);
    std::string who = s.buddy ? "ROBOT BUDDY" : (i == 0 ? "PLAYER 1" : "PLAYER 2");
    ui::text(who, px + pw / 2, py + 10 * u, 34 * u, kPaints[s.col % PAINT_COUNT].c, Align::Center, INK, 2.5f * u);
    ui::text(cd.name, px + pw / 2, py + 46 * u, 62 * u, C(70, 40, 110), Align::Center, C(0, 0, 0, 0));
    ui::text(cd.tag, px + pw / 2, py + 108 * u, 25 * u, C(110, 90, 140), Align::Center, C(0, 0, 0, 0));
    float bx = px + 28 * u, by = py + 146 * u, bw = pw - 230 * u, bh = 18 * u, gap = 30 * u;
    statBar(bx, by, bw, bh, "SPEED", cd.speed / 1.3f, C(90, 200, 255), ui::Icon::Wheel);
    statBar(bx, by + gap, bw, bh, "MUSCLE", cd.strength / 1.3f, C(255, 130, 90), ui::Icon::Fist);
    statBar(bx, by + gap * 2, bw, bh, "THROW", cd.throwMul / 1.3f, C(255, 190, 40), ui::Icon::Star);
    statBar(bx, by + gap * 3, bw, bh, "FIREPROOF", cd.fireResist / 1.0f, C(235, 90, 150), ui::Icon::Flame);
    std::string kid = s.kid ? "KID MODE ON (gentle)" : "kid mode off";
    const Device* own = input.find(s.buddy ? slot[0].dev : s.dev); const bool mayClick = s.buddy ? slot[0].ready : !(slot[1].buddy && s.ready);
    drawGlyph(own, Btn::L, px + 44 * u, py + 314 * u, 20 * u);
    if (mayClick) {
      const float yy = H * 0.36f, r2 = 52 * u; hot(Rectangle{px + 20 * u, py + 292 * u, 300 * u, 46 * u}, i * 100 + 3, "KID");
      if (!s.ready) for (int k = 0; k < 2; k++) {                  // big arrows left and right of the fighter
        const float ax = px + (k ? pw - 70 * u : 70 * u), hop = std::sin(timeS * 5.f) * 5 * u; DrawCircleV(Vector2{ax, yy}, r2 + 6 * u, INK); DrawCircleV(Vector2{ax, yy}, r2, C(255, 226, 80));
        DrawPoly(Vector2{ax + (k ? hop : -hop), yy}, 3, r2 * 0.6f, k ? 0.f : 180.f, C(80, 30, 90)); hot(Rectangle{ax - r2, yy - r2, 2 * r2, 2 * r2}, i * 100 + k, k ? "NEXT FIGHTER" : "PREVIOUS FIGHTER");
      }
    }
    ui::text(kid, px + 76 * u, py + 301 * u, 26 * u, s.kid ? C(40, 150, 80) : C(120, 100, 150), Align::Left, C(0, 0, 0, 0));
    if (s.ready) ui::text("READY!", px + pw - 30 * u, py + 292 * u, 52 * u, C(40, 170, 80), Align::Right, INK, 3 * u);
    else if (waiting) ui::text("waiting for P1...", px + pw - 30 * u, py + 300 * u, 28 * u, C(120, 100, 150), Align::Right, C(0, 0, 0, 0));
    else {
      menuRow(i * 100 + 2, Rectangle{px + pw - 204 * u, py + 276 * u, 190 * u, 62 * u}, "READY", "", true, false, ui::Icon::Play);
    }
    if (s.ready && mayClick) hot(Rectangle{px, py, pw, 280 * u}, i * 100 + 2, "NOT READY");
    // colour swatch row
    for (int k = 0; k < PAINT_COUNT; k++) {
      float sx = px + 28 * u + k * 30 * u, sy = py + 268 * u;
      DrawCircle((int)(sx + 12 * u), (int)(sy + 12 * u), 13 * u + (k == s.col ? 6 * u : 0), k == s.col ? INK : C(20, 15, 40, 90));
      if (k == s.col) DrawCircle((int)(sx + 12 * u), (int)(sy + 12 * u), 16 * u, WHITE);
      DrawCircle((int)(sx + 12 * u), (int)(sy + 12 * u), (k == s.col ? 13.f : 11.f) * u, kPaints[k].c);
      if (mayClick) hot(Rectangle{sx - 3 * u, sy - 6 * u, 30 * u, 36 * u}, i * 100 + 10 + k, "COLOUR");
    }
  }
  hintBar({{Tip::Side, "FIGHTER"}, {Tip::Move, "COLOUR"}, {Tip::OK, "READY"}, {Tip::Back, "BACK"}});
  endDrawing();
}

// ---------------------------------------------------------------- garage
static const char* kRowNames[] = {"BODY", "PAINT", "ACCENT", "STRIPES", "HORN", "ORNAMENT", "WHEELS", "PERK", "GO!"};
constexpr int GARAGE_ROWS = 9;   // the truck only: where to go (and how hard) is picked on the next screen (levels.cpp)

static bool unlocked(const PartDef* defs, int i, int medals) { return defs[i].unlockMedals <= medals; }

static int cycle(const PartDef* defs, int count, int cur, int dir, int medals) {
  for (int k = 1; k <= count; k++) { int n = (cur + dir * k + count * 4) % count; if (unlocked(defs, n, medals)) return n; }
  return cur;
}

void App::garageFrame(float dt) {
  sillyT = std::max(0.f, sillyT - dt);
  audio.setMusic((int)MusicKind::Menu, 1.f);
  TruckStyle& st = cfg.style;
  int medals = cfg.medals;
  bool go = false;
  for (int i = 0; i < 2; i++) {
    if (!slot[i].joined || slot[i].buddy) continue;
    Device* d = input.find(slot[i].dev);
    if (!d || !d->connected) continue;
    Nav n = nav(*d, dt);
    sillyPress(n, V3{});
    if (i == 0) mouseRows(n, menuSel);
    if (n.up) { menuSel = (menuSel + GARAGE_ROWS - 1) % GARAGE_ROWS; audio.play(Sfx::UiMove); }
    if (n.down) { menuSel = (menuSel + 1) % GARAGE_ROWS; audio.play(Sfx::UiMove); }
    int dir = n.right ? 1 : (n.left ? -1 : 0);
    if (dir) {
      bool changed = true;
      switch (menuSel) {
        case 0: st.body = cycle(kBodies, BODY_COUNT, st.body, dir, medals); break;
        case 1: st.paint = (st.paint + dir + PAINT_COUNT) % PAINT_COUNT; break;
        case 2: st.paint2 = (st.paint2 + dir + PAINT_COUNT) % PAINT_COUNT; break;
        case 3: st.stripe = cycle(kStripes, STRIPE_COUNT, st.stripe, dir, medals); break;
        case 4: st.horn = cycle(kHorns, HORN_COUNT, st.horn, dir, medals); audio.play((Sfx)((int)Sfx::HornClassic + st.horn), 0.9f); sillyT = 0.5f; sillyKind = 1; break;
        case 5: st.ornament = cycle(kOrnaments, ORN_COUNT, st.ornament, dir, medals); break;
        case 6: st.wheels = cycle(kWheels, WHEEL_COUNT, st.wheels, dir, medals); break;
        case 7: st.perk = cycle(kPerks, PERK_COUNT, st.perk, dir, medals); break;
        default: changed = false;
      }
      if (changed) { audio.play(Sfx::Pop, 0.7f, 1.f + 0.1f * dir); if (menuSel != 4) { sillyT = 0.2f; sillyKind = 2; } }
    }
    if (n.a || n.start) {
      if (menuSel == GARAGE_ROWS - 1 || n.start) go = true;
      else if (menuSel == 4) { audio.play((Sfx)((int)Sfx::HornClassic + st.horn), 1.f); sillyT = 0.6f; sillyKind = 1; }
      else audio.play(Sfx::UiSelect, 0.7f);
      menuSel = GARAGE_ROWS - 1;                                 // the same key twice always goes on
    }
    if (n.b) { for (Slot& s : slot) s.ready = false; changeScreen(Screen::Select); return; }
  }
  if (go) {
    saveCfg();
    audio.play(Sfx::UiSelect);
    changeScreen(Screen::Levels);
    return;
  }
  float u = U(H);
  BeginDrawing();
  ClearBackground(BLACK);
  scene->applyMood(1);
  garageLight(gfx);
  drawStageBackdrop([&](DrawCtx& c) {
    garageScene(c, gfx, timeS);
    drawTruckStage(c, V3{-4.6f, 0.2f, 0}, timeS * 0.45f + 0.9f, st, 1.f);
    for (int i = 0; i < 2; i++) if (slot[i].joined) drawCrewStage(c, slot[i].ch, slot[i].col, V3{-(3.4f + i * 2.0f), 0.06f, -9.f}, PI_F + 0.25f - 0.5f * i, i, Arms::Up, std::sin(timeS * 3.f + i) * 0.05f);
  }, C(150, 195, 240), C(220, 240, 250), V3{0.5f, 5.0f, -19.5f}, V3{-0.9f, 1.4f, 0}, 40.f);
  ui::text("THE GARAGE", W / 2.f, 16 * u, 84 * u, C(255, 220, 50), Align::Center, INK, 6 * u);
  float rx = 40 * u, rw = 640 * u, rh = 60 * u, ry = 130 * u;
  for (int i = 0; i < GARAGE_ROWS; i++) {
    std::string v; bool arrows = true;
    switch (i) {
      case 0: v = kBodies[st.body].name; break;
      case 1: v = kPaints[st.paint].name; break;
      case 2: v = kPaints[st.paint2].name; break;
      case 3: v = kStripes[st.stripe].name; break;
      case 4: v = kHorns[st.horn].name; break;
      case 5: v = kOrnaments[st.ornament].name; break;
      case 6: v = kWheels[st.wheels].name; break;
      case 7: v = kPerks[st.perk].name; break;
      default: v = "PICK A PLACE"; arrows = false;
    }
    menuRow(i, Rectangle{rx, ry + i * (rh + 8 * u), rw, rh}, kRowNames[i], v, i == menuSel, arrows);
  }
  // description + unlock hint
  std::string desc, hint;
  auto describe = [&](const PartDef* defs, int count, int cur) {
    desc = defs[cur].desc;
    for (int k = 0; k < count; k++) if (defs[k].unlockMedals > medals) { hint = std::string("Locked: ") + defs[k].name + " (" + std::to_string(defs[k].unlockMedals) + (defs[k].unlockMedals == 1 ? " medal)" : " medals)"); break; }
  };
  switch (menuSel) {
    case 0: describe(kBodies, BODY_COUNT, st.body); break;
    case 3: describe(kStripes, STRIPE_COUNT, st.stripe); break;
    case 4: describe(kHorns, HORN_COUNT, st.horn); break;
    case 5: describe(kOrnaments, ORN_COUNT, st.ornament); break;
    case 6: describe(kWheels, WHEEL_COUNT, st.wheels); break;
    case 7: describe(kPerks, PERK_COUNT, st.perk); break;
    case GARAGE_ROWS - 1: desc = "Everybody ready? Nobody is."; break;
    default: desc = "Looking good. Smells worse.";
  }
  ui::text(desc, rx, ry + GARAGE_ROWS * (rh + 8 * u) + 6 * u, 30 * u, WHITE, Align::Left, INK, 3 * u);
  if (!hint.empty()) ui::text(hint, rx, ry + GARAGE_ROWS * (rh + 8 * u) + 44 * u, 26 * u, C(255, 220, 120), Align::Left, INK, 3 * u);
  char mb[64]; std::snprintf(mb, sizeof mb, "MEDALS: %d", medals);
  ui::text(mb, W - 30 * u, 24 * u, 40 * u, C(255, 220, 60), Align::Right, INK, 4 * u);
  hintBar({{Tip::Move, "CHOOSE"}, {Tip::Side, "CHANGE"}, {Tip::OK, "OK"}, {Tip::Back, "BACK"}});
  endDrawing();
}

// ---------------------------------------------------------------- settings
static const char* diffName(int d) { return d == 0 ? "Easy" : (d == 1 ? "Normal" : "Hard"); }
static std::string pct(float v) { return std::to_string((int)std::round(v * 100)) + "%"; }

void App::settingsFrame(float dt) {
  audio.setMusic((int)MusicKind::Menu, 1.f);
  const int rows = 12;
  for (Device& d : input.devices()) {
    if (!d.connected) continue;
    Nav n = nav(d, dt);
    sillyPress(n, V3{});
    if (d.id == DEV_KB0) mouseRows(n, menuSel);
    if (n.up) { menuSel = (menuSel + rows - 1) % rows; audio.play(Sfx::UiMove); }
    if (n.down) { menuSel = (menuSel + 1) % rows; audio.play(Sfx::UiMove); }
    int dir = n.right ? 1 : (n.left ? -1 : 0);
    bool act = n.a || n.start;
    switch (menuSel) {
      case 0: if (dir) { cfg.master = clampf(cfg.master + dir * 0.1f, 0, 1); audio.master = cfg.master; audio.applyVolumes(); audio.play(Sfx::Pop); } break;
      case 1: if (dir) { cfg.music = clampf(cfg.music + dir * 0.1f, 0, 1); audio.musicVol = cfg.music; audio.applyVolumes(); } break;
      case 2: if (dir) { cfg.sfx = clampf(cfg.sfx + dir * 0.1f, 0, 1); audio.sfxVol = cfg.sfx; audio.applyVolumes(); audio.play(Sfx::HornGoose); } break;
      case 3: if (dir || act) { cfg.difficulty = std::clamp(cfg.difficulty + (dir ? dir : 1), 0, 2); if (act && cfg.difficulty == 2 && !dir) cfg.difficulty = 0; audio.play(Sfx::Pop); } break;
      case 4: if (dir || act) { cfg.screenShake = !cfg.screenShake; audio.play(Sfx::Boing, 0.8f); } break;
      case 5: if (dir || act) { cfg.splitVertical = !cfg.splitVertical; audio.play(Sfx::Pop); } break;
      case 6: if (dir || act) { cfg.musicOn = !cfg.musicOn; audio.musicOn = cfg.musicOn; audio.play(Sfx::Pop); } break;
      case 7: if (dir || act) { cfg.qualityAuto = false; cfg.quality = (cfg.quality + (dir ? dir : 1) + 4) % 4; gfx.setQuality(Quality::preset(cfg.quality)); audio.play(Sfx::Pop); } break;
      case 8: if (dir || act) { static const int steps[] = {50, 75, 100, 125, 150, 200}; int k = 2; for (int i = 0; i < 6; i++) if (steps[i] == cfg.renderScale) k = i; k = (k + (dir ? dir : 1) + 6) % 6; cfg.renderScale = steps[k]; audio.play(Sfx::Pop); } break;
      case 9: if (dir || act) { cfg.phoneOn = !cfg.phoneOn; if (!cfg.phoneOn) desk.requestStop(); audio.play(Sfx::Pop); } break;
      case 10: if (dir || act) { cfg.miniOn = !cfg.miniOn; audio.play(Sfx::Pop); } break;
      case 11: if (act || n.b) { saveCfg(); changeScreen(Screen::Title); audio.play(Sfx::UiSelect); return; } break;
      default: break;
    }
    if (n.b) { saveCfg(); changeScreen(Screen::Title); return; }
  }
  float u = U(H);
  BeginDrawing();
  ClearBackground(BLACK);
  scene->applyMood(1);
  garageLight(gfx);
  drawStageBackdrop([&](DrawCtx& c) {
    garageScene(c, gfx, timeS);
    drawTruckStage(c, V3{-6.f, 0.2f, 0}, timeS * 0.6f, cfg.style, 1.f);
  }, C(120, 180, 240), C(210, 235, 250), V3{0, 4.f, -16.f}, V3{-1.f, 2.2f, 0}, 40.f);
  backdropTint(*this, 0.12f);
  ui::halftone(Rectangle{W - 520 * u, H - 380 * u, 520 * u, 380 * u}, C(255, 255, 255, 60), 22 * u, timeS, 3);
  ui::logoText("SETTINGS", W / 2.f, 20 * u, 100 * u, C(255, 220, 50), INK, timeS, screenT * 1.5f);
  float rw = 760 * u, rh = 52 * u, rx = W / 2.f - rw / 2 - 260 * u, ry = 168 * u;
  if (rx < 20) rx = 20;
  static const char* qn[4] = {"Low", "Medium", "High", "Ultra"};
  std::string vals[12] = {pct(cfg.master), pct(cfg.music), pct(cfg.sfx), diffName(cfg.difficulty), cfg.screenShake ? "On" : "Off", cfg.splitVertical ? "Top / Bottom" : "Side by Side", cfg.musicOn ? "On" : "Off", qn[std::clamp(cfg.quality, 0, 3)], std::to_string(cfg.renderScale) + "%", cfg.phoneOn ? "On" : "Off", cfg.miniOn ? "On" : "Off", ""};
  const char* names[12] = {"MASTER VOLUME", "MUSIC VOLUME", "SFX VOLUME", "DIFFICULTY", "SCREEN SHAKE", "SPLIT SCREEN", "MUSIC", "GRAPHICS", "RENDER SCALE", "PHONE CALLS", "MINI GAMES", "BACK"};
  for (int i = 0; i < rows; i++) menuRow(i, Rectangle{rx, ry + i * (rh + 6 * u), rw, rh}, names[i], vals[i], i == menuSel, i < 11);
  hintBar({{Tip::Move, "CHOOSE"}, {Tip::Side, "CHANGE"}, {Tip::OK, "OK"}, {Tip::Back, "BACK"}});
  endDrawing();
}

// ---------------------------------------------------------------- pad wizard
void App::wizardBegin(int devId, int returnTo) {
  wiz = WizardState{};
  wiz.devId = devId; wiz.returnTo = returnTo; wiz.step = 0; wiz.waitingRest = true; wiz.timer = 0;
  Device* d = input.find(devId);
  if (d) { wiz.prof = input.guess(*d); wiz.prof.guid = d->guid; wiz.prof.name = d->name; }
  changeScreen(Screen::Wizard);
}

static void drawPadSchematic(float cx, float cy, float u, Logical hi, float t) {
  Color body{150, 150, 160, 255}, dark{70, 70, 85, 255};
  auto lit = [&](Logical l) { return hi == l && std::fmod(t, 0.6f) < 0.35f; };
  // N64-style: three grips
  DrawRectangleRounded(Rectangle{cx - 330 * u, cy - 40 * u, 150 * u, 330 * u}, 0.5f, 10, body);
  DrawRectangleRounded(Rectangle{cx + 180 * u, cy - 40 * u, 150 * u, 330 * u}, 0.5f, 10, body);
  DrawRectangleRounded(Rectangle{cx - 55 * u, cy - 10 * u, 110 * u, 330 * u}, 0.5f, 10, body);
  DrawRectangleRounded(Rectangle{cx - 330 * u, cy - 80 * u, 660 * u, 190 * u}, 0.4f, 10, body);
  DrawRectangleRoundedLines(Rectangle{cx - 330 * u, cy - 80 * u, 660 * u, 190 * u}, 0.4f, 10, INK);
  // d-pad stick area (left grip centre is the stick on N64: the middle grip)
  DrawCircle((int)cx, (int)(cy + 150 * u), 52 * u, dark);
  bool stick = hi == Logical::StickUp || hi == Logical::StickDown || hi == Logical::StickLeft || hi == Logical::StickRight;
  Vector2 off{0, 0};
  if (stick && std::fmod(t, 0.8f) < 0.5f) { if (hi == Logical::StickUp) off.y = -22 * u; if (hi == Logical::StickDown) off.y = 22 * u; if (hi == Logical::StickLeft) off.x = -22 * u; if (hi == Logical::StickRight) off.x = 22 * u; }
  DrawCircle((int)(cx + off.x), (int)(cy + 150 * u + off.y), 36 * u, stick ? C(255, 220, 60) : C(200, 200, 215));
  // A B
  auto btn = [&](float x, float y, float r, Color c, Logical l, const char* s) {
    DrawCircle((int)x, (int)y, r + 3, INK); DrawCircle((int)x, (int)y, r, lit(l) ? WHITE : c);
    if (s) ui::text(s, x, y - r * 0.6f, r * 1.2f, lit(l) ? INK : WHITE, Align::Center, C(0, 0, 0, 0));
  };
  btn(cx + 175 * u, cy + 55 * u, 30 * u, C(50, 110, 235), Logical::A, "A");
  btn(cx + 110 * u, cy + 25 * u, 28 * u, C(40, 170, 80), Logical::B, "B");
  // C buttons
  float ccx = cx + 255 * u, ccy = cy - 5 * u;
  btn(ccx, ccy - 38 * u, 15 * u, C(250, 205, 40), Logical::CUp, nullptr);
  btn(ccx, ccy + 38 * u, 15 * u, C(250, 205, 40), Logical::CDown, nullptr);
  btn(ccx - 38 * u, ccy, 15 * u, C(250, 205, 40), Logical::CLeft, nullptr);
  btn(ccx + 38 * u, ccy, 15 * u, C(250, 205, 40), Logical::CRight, nullptr);
  btn(cx, cy - 30 * u, 22 * u, C(225, 55, 55), Logical::Start, nullptr);
  ui::text("START", cx, cy - 8 * u, 16 * u, WHITE, Align::Center, C(0, 0, 0, 0));
  // shoulders
  DrawRectangleRounded(Rectangle{cx - 300 * u, cy - 105 * u, 120 * u, 28 * u}, 0.5f, 6, lit(Logical::L) ? WHITE : C(110, 110, 125));
  DrawRectangleRounded(Rectangle{cx + 180 * u, cy - 105 * u, 120 * u, 28 * u}, 0.5f, 6, lit(Logical::R) ? WHITE : C(110, 110, 125));
  ui::text("L", cx - 240 * u, cy - 134 * u, 30 * u, WHITE, Align::Center, INK, 2);
  ui::text("R", cx + 240 * u, cy - 134 * u, 30 * u, WHITE, Align::Center, INK, 2);
  DrawRectangleRounded(Rectangle{cx - 40 * u, cy + 310 * u, 80 * u, 46 * u}, 0.4f, 6, lit(Logical::Z) ? WHITE : C(110, 110, 125));
  ui::text("Z (trigger)", cx, cy + 362 * u, 28 * u, WHITE, Align::Center, INK, 2);
}

// several pads: whoever presses a button gets their pad set up; a finished pad (or Esc) goes back
void App::wizardPick(float dt) {
  wiz.timer += dt;
  const std::vector<int> ids = input.pads(); int hit = -1; bool any = false;
  for (int id : ids) if (const Device* d = input.find(id); d && rawTouched(*d)) { any = true; hit = id; }
  if (!any && wiz.timer > 0.3f) wiz.pickArmed = true;
  if (input.pressed(KEY_ESCAPE) || ids.empty()) { changeScreen((Screen)wiz.returnTo); return; }
  if (wiz.pickArmed && hit >= 0) {
    audio.play(Sfx::UiSelect);
    if (wiz.finished.count(hit)) { changeScreen((Screen)wiz.returnTo); return; }
    const std::set<int> fin = wiz.finished; const int ret = wiz.returnTo;
    wizardBegin(hit, ret); wiz.finished = fin; wiz.finished.insert(-1);      // -1: we came from here and go back here
    return;
  }
  const float u = U(H);
  BeginDrawing();
  ClearBackground(C(35, 30, 85));
  ui::sunburst(W * 0.5f, H * 0.45f, W, 32, timeS * 0.04f, C(70, 58, 150, 255), C(35, 30, 85, 255));
  ui::text("CONTROLLER SETUP", W / 2.f, 24 * u, 90 * u, C(255, 220, 50), Align::Center, INK, 6 * u);
  const bool more = wiz.finished.size() > 1;
  ui::text(more ? "NEXT ONE! PRESS A BUTTON ON THE OTHER CONTROLLER" : "PRESS ANY BUTTON ON THE CONTROLLER TO SET UP", W / 2.f, 190 * u, 52 * u, WHITE, Align::Center, INK, 4 * u);
  for (size_t i = 0; i < ids.size(); i++) {
    const bool fin = wiz.finished.count(ids[i]) > 0; const float cw = 520 * u, cx = W / 2.f + ((float)i - (ids.size() - 1) / 2.f) * (cw + 50 * u), cy = 380 * u;
    ui::ticket(Rectangle{cx - cw / 2, cy, cw, 300 * u}, C(255, 248, 225), i % 2 ? 0.012f : -0.012f);
    ui::text("GAMEPAD " + std::to_string(i + 1), cx, cy + 60 * u, 64 * u, C(80, 60, 120), Align::Center, C(0, 0, 0, 0));
    ui::text(fin ? "ALL SET!" : "PRESS ME!", cx, cy + 160 * u, 56 * u, fin ? C(70, 205, 100) : C(255, 150, 40), Align::Center, INK, 4 * u);
  }
  ui::text(more ? "FINISHED? PRESS A BUTTON ON THE ONE THAT IS ALL SET, OR ESC" : "ESC = BACK", W / 2.f, H - 80 * u, 34 * u, C(200, 190, 255), Align::Center, C(0, 0, 0, 0));
  endDrawing();
}

void App::wizardFrame(float dt) {
  Device* d = input.find(wiz.devId);
  auto leave = [&]() { changeScreen((Screen)wiz.returnTo); };
  if (wiz.pick) { wizardPick(dt); return; }
  if (!d || !d->connected) { say("The controller wandered off."); leave(); return; }
  wiz.timer += dt;
  // keyboard / other devices: Esc or B on keyboard skips with a sensible guess
  if (input.pressed(KEY_ESCAPE)) { if (!d->isSwitch) input.saveProfile(*d, input.guess(*d)); else { cfg.pads.erase(d->guid); cfg.pads[d->key] = input.guess(*d); d->needsSetup = false; cfg.save(); } say("Kept the normal buttons."); leave(); return; }
  if ((input.pressed(KEY_SPACE) || input.pressed(KEY_ENTER)) && !wiz.done) {   // this pad has no such button, or it does not react: next one
    wiz.step++; wiz.msg.clear(); wiz.dups = 0; wiz.waitingRest = true; wiz.waitingRelease = false; wiz.timer = 0;
    if (wiz.step >= LOGICAL_COUNT) { wiz.done = true; wiz.doneT = 0; }
  }
  Logical L = (Logical)std::min(wiz.step, LOGICAL_COUNT - 1);
  if (wiz.waitingRest) {
    // wait for a quiet pad (nothing held) then arm
    bool quiet = !rawTouched(*d);
    if ((quiet && wiz.timer > 0.4f) || wiz.timer > 3.f) { input.captureRest(*d); wiz.cap.arm(d->raw); wiz.waitingRest = false; wiz.waitingRelease = false; }
  } else if (!wiz.waitingRelease) {
    RawPad now = d->raw; const bool stickStep = wiz.step < 4;
    if (d->isSwitch) {        // the stick is the stick and a button is a button: a bumped stick never counts as a button
      if (stickStep) { now.buttons = wiz.cap.baseline.buttons; for (size_t i = 2; i < now.axes.size(); i++) now.axes[i] = wiz.cap.baseline.axes[i]; }
      else for (size_t i = 0; i < 2 && i < now.axes.size(); i++) now.axes[i] = wiz.cap.baseline.axes[i];
    }
    if (wiz.cap.feed(now, true)) {
      wiz.waitingRelease = true; audio.play(Sfx::Ding, 0.9f, 1.f + wiz.step * 0.04f);
    }
  } else {
    wiz.cap.trackPeak(d->raw);
    if (wiz.cap.released(d->raw)) {
      Binding b = wiz.cap.result;
      // a binding already used by another control? ask again
      bool dup = false;
      for (int i = 0; i < wiz.step; i++) { const Binding& o = wiz.prof.b[i]; if (o == b || (i < 4 && b.kind == BindKind::Axis && o.kind == BindKind::Axis && o.index == b.index)) dup = true; }
      if (dup && ++wiz.dups >= 4) { dup = false; b = wiz.prof.b[(int)L]; }      // it really has no other button: keep the normal one
      if (dup) { wiz.msg = wiz.step < 4 ? "That was UP or DOWN. Push it LEFT." : "That one is taken! Press a different one."; audio.play(Sfx::Squeak); wiz.waitingRest = true; wiz.timer = 0; }
      else {
        wiz.prof.b[(int)L] = b; wiz.msg.clear(); wiz.dups = 0; wiz.step++;
        if (b.kind == BindKind::Axis && (L == Logical::StickUp || L == Logical::StickLeft)) {   // the other way is simply the other way
          Binding o = b; o.dir = -b.dir; wiz.prof.b[(int)L + 1] = o; wiz.step++;
        }
        if (wiz.step >= LOGICAL_COUNT) { wiz.done = true; wiz.doneT = 0; }
        wiz.waitingRest = true; wiz.timer = 0;
      }
    }
  }
  if (wiz.done) {
    wiz.doneT += dt;
    if (wiz.doneT > 0.1f && wiz.doneT < 0.2f) { input.saveProfile(*d, wiz.prof); cfg.practiced.erase(d->key); audio.play(Sfx::Fanfare); }   // new buttons: try them out again
    if (wiz.doneT > 1.4f) {
      wiz.finished.insert(d->id); bool open = false; for (int id : input.pads()) open |= !wiz.finished.count(id);
      if (open && wiz.finished.count(-1)) { const std::set<int> fin = wiz.finished; const int ret = wiz.returnTo; wiz = WizardState{}; wiz.finished = fin; wiz.returnTo = ret; wiz.pick = true; wiz.devId = d->id; return; }
      leave(); return;
    }
  }
  float u = U(H);
  BeginDrawing();
  ClearBackground(C(35, 30, 85));
  ui::sunburst(W * 0.5f, H * 0.45f, W, 32, timeS * 0.04f, C(70, 58, 150, 255), C(35, 30, 85, 255));
  ui::halftone(Rectangle{0, 0, 520 * u, 380 * u}, C(255, 255, 255, 40), 22 * u, timeS, 0);
  ui::halftone(Rectangle{W - 520 * u, H - 380 * u, 520 * u, 380 * u}, C(255, 255, 255, 40), 22 * u, timeS, 3);
  ui::text("CONTROLLER SETUP", W / 2.f, 24 * u, 90 * u, C(255, 220, 50), Align::Center, INK, 6 * u);
  std::string padName = d->name.empty() ? "Mystery Controller" : d->name;
  if (const std::vector<int> ids = input.pads(); ids.size() > 1) for (size_t i = 0; i < ids.size(); i++) if (ids[i] == d->id) padName = "GAMEPAD " + std::to_string(i + 1);
  ui::text(padName, W / 2.f, 120 * u, 32 * u, WHITE, Align::Center, INK, 3 * u);
  if (wiz.done) {
    ui::text("ALL SET!", W / 2.f, H * 0.42f, 160 * u, C(120, 255, 160), Align::Center, INK, 8 * u);
    ui::text("(saved. you will never see this again. probably.)", W / 2.f, H * 0.62f, 34 * u, WHITE, Align::Center, INK, 3 * u);
  } else {
    drawPadSchematic(W / 2.f, H * 0.52f, u, L, timeS);
    std::string prompt = logicalPrompt(L);
    float s = 1.f + std::sin(timeS * 7.f) * 0.03f;
    ui::text(prompt, W / 2.f, 180 * u, 76 * u * s, WHITE, Align::Center, INK, 5 * u);
    if (wiz.waitingRest && wiz.timer > 0.5f) ui::text("(let go of everything first)", W / 2.f, 275 * u, 28 * u, C(200, 190, 255), Align::Center, INK, 2);
    if (!wiz.msg.empty()) ui::text(wiz.msg, W / 2.f, 275 * u, 34 * u, C(255, 130, 120), Align::Center, INK, 3 * u);
    // progress dots
    for (int i = 0; i < LOGICAL_COUNT; i++) DrawCircle((int)(W / 2.f + (i - LOGICAL_COUNT / 2.f + 0.5f) * 34 * u), (int)(H - 70 * u), 11 * u, i < wiz.step ? C(120, 255, 160) : (i == wiz.step ? C(255, 220, 60) : C(90, 80, 150)));
    ui::text("SPACE = SKIP THIS BUTTON     ESC = USE THE NORMAL BUTTONS", W / 2.f, H - 48 * u, 34 * u, C(200, 190, 255), Align::Center, C(0, 0, 0, 0));
  }
  endDrawing();
}

// ---------------------------------------------------------------- results
std::string App::describeMedals() const {
  return medalName(game.medal);
}

void App::resultsFrame(float dt) {
  // the world keeps wobbling behind the panel
  stepSim(dt);
  scene->consume(game, game.events);
  presentEvents(dt);
  scene->update(game, dt);
  game.events.clear();
  audio.setMusic((int)MusicKind::Results, 1.f);
  bool win = game.outcome == Outcome::Win;
  const bool nightNext = win && (game.cfg.shift >= SHIFT_COUNT || game.cfg.night > 0);     // after the third shift (and after every night shift): one more night
  const bool nextShift = game.cfg.shift < SHIFT_COUNT && game.cfg.night == 0 && cfg.placeOpen(game.cfg.shift + 1);
  int opts = 3 + (nextShift ? 1 : 0) + (nightNext ? 1 : 0);
  std::vector<std::string> names;
  if (nextShift) names.push_back("NEXT PLACE");
  if (nightNext) names.push_back("NIGHT SHIFT");
  names.push_back("PLAY AGAIN"); names.push_back("GARAGE"); names.push_back("TITLE");
  int pick = -1;
  for (Device& d : input.devices()) {
    if (!d.connected) continue;
    Nav n = nav(d, dt);
    sillyPress(n, V3{});
    if (d.id == DEV_KB0) mouseRows(n, resultsSel);
    if (n.up || n.left) { resultsSel = (resultsSel + opts - 1) % opts; audio.play(Sfx::UiMove); }
    if (n.down || n.right) { resultsSel = (resultsSel + 1) % opts; audio.play(Sfx::UiMove); }
    if ((n.a || n.start) && screenT > 0.8f) pick = resultsSel;
  }
  if (pick >= 0) {
    audio.play(Sfx::UiSelect);
    const std::string& nm = names[pick];
    if (nm == "NEXT PLACE") { shiftPick = game.cfg.shift + 1; startShift(shiftPick); }
    else if (nm == "NIGHT SHIFT") { int n = game.cfg.night + 1; nextNight = n; startShift(SHIFT_COUNT - (n - 1) % SHIFT_COUNT); }   // the night shifts go round all the places, from the hill back to Maple Street
    else if (nm == "PLAY AGAIN") { nextNight = game.cfg.night; startShift(game.cfg.shift); }
    else if (nm == "GARAGE") { shiftPick = game.cfg.shift; changeScreen(Screen::Garage); }
    else changeScreen(Screen::Title);
    return;
  }
  float u = U(H);
  BeginDrawing();
  ClearBackground(BLACK);
  scene->applyMood(1);
  stageFire = win ? 0.f : 0.9f;
  drawStageBackdrop([&](DrawCtx& c) {
    lawnScene(c, gfx, stage, timeS, true);
    drawTruckStage(c, V3{-14.f, 0.0f, -4.5f}, PI_F + 0.55f + std::sin(timeS * 0.5f) * 0.1f, game.cfg.style, 1.f);
    if (win) {
      // the whole cast shows up for the party; the two crew members hog the front row
      int others[6], no = 0;
      for (int k = 0; k < 6 && no < 4; k++) if (k != game.pl[0].ch && k != game.pl[1].ch) others[no++] = k;
      for (int i = 0; i < no; i++) drawCrewStage(c, others[i], (others[i] * 2 + 1) % PAINT_COUNT, V3{-(4.4f + i * 1.8f), 0, -12.f + (i % 2) * 0.8f}, PI_F + 0.1f * (i - 1.5f), 2 + i, Arms::Up, 0.f, (i + 1) % 3);
      for (int i = 0; i < 2; i++) if (game.pl[i].joined) drawCrewStage(c, game.pl[i].ch, game.pl[i].col, V3{-(5.6f + i * 3.2f), 0, -8.6f}, PI_F + (i ? 0.15f : -0.15f), i, Arms::Up, 0.f, i == 0 ? 0 : 1);
    } else {
      for (int i = 0; i < 2; i++) if (game.pl[i].joined) drawCrewStage(c, game.pl[i].ch, game.pl[i].col, V3{-(6.8f + i * 2.6f), 0, -8.4f + i * 0.5f}, PI_F + (i ? 0.3f : -0.3f), i, Arms::Flail, 0.f, -1, 1.f);
    }
    dropItem(c, ItemId::Gnome, V3{-3.2f, 0, -7.f}, 3.f + std::sin(timeS * 8.f) * 0.2f, 1.4f, 1);
  }, win ? C(255, 190, 120) : C(110, 120, 160), win ? C(255, 236, 200) : C(190, 190, 210), V3{-1.5f, 2.9f, -20.5f}, V3{-4.4f, 2.3f, -4.f}, 36.f);
  stageFire = 0.f;
  // dressing: sunburst, halftone and confetti
  ui::sunburst(W * 0.74f, H * 0.35f, W * 0.9f, 28, timeS * 0.08f, win ? C(255, 255, 255, 40) : C(0, 0, 0, 40), C(255, 255, 255, 0));
  ui::halftone(Rectangle{W - 460 * u, 0, 460 * u, 360 * u}, win ? C(255, 255, 255, 70) : C(20, 15, 40, 70), 22 * u, timeS, 1);
  if (win) {
    static const Color cc[6] = {{255, 90, 120, 255}, {255, 220, 60, 255}, {80, 200, 255, 255}, {120, 230, 110, 255}, {190, 120, 255, 255}, {255, 150, 50, 255}};
    for (int i = 0; i < 90; i++) {
      float h1 = std::fmod(std::sin(i * 12.9898f) * 43758.5453f, 1.f), h2 = std::fmod(std::sin(i * 78.233f) * 12345.679f, 1.f), h3 = std::fmod(std::sin(i * 39.346f) * 24634.634f, 1.f);
      float sp = 90.f + std::fabs(h2) * 160.f;
      float yy = std::fmod(std::fabs(h1) * H + timeS * sp * u, H + 60 * u) - 30 * u, xx = std::fabs(h3) * W + std::sin(timeS * (1.5f + std::fabs(h2) * 2.f) + i) * 40 * u;
      float rot = timeS * (90.f + std::fabs(h1) * 300.f) + i * 40.f;
      rlPushMatrix(); rlTranslatef(xx, yy, 0); rlRotatef(rot, 1, 0.3f, 1); rlRotatef(i * 23.f, 0, 0, 1);
      DrawRectangle((int)(-7 * u), (int)(-4 * u), (int)(14 * u), (int)(8 * u), cc[i % 6]);
      rlPopMatrix();
    }
  }
  static const char* title = nullptr;
  if (screenT < dt * 1.5f) { Rng t2(game.cfg.seed * 7 + game.cfg.shift); title = resultsTitle(t2); }
  // headline
  ui::logoText(win ? "SHIFT COMPLETE!" : "KABLAMMO!", W * 0.5f, 10 * u, 120 * u, win ? C(255, 214, 50) : C(255, 100, 70), INK, timeS, screenT * 1.2f);
  if (title) ui::text(title, W * 0.5f, 138 * u, 38 * u, WHITE, Align::Center, INK, 3.5f * u);
  if (justOpened > 0) {   // the score was good enough: the next place is open
    float a = std::clamp(screenT * 2.f - 1.f, 0.f, 1.f), s = 1.f + 0.06f * std::sin(timeS * 5.f);
    ui::text(std::string("NEW PLACE OPEN: ") + mood(justOpened).name + "!", W * 0.5f, H - 300 * u, 52 * u * s, ui::withAlpha(C(120, 255, 150), a), Align::Center, ui::withAlpha(INK, a), 5 * u);
  }
  // the score card
  float cw = std::min(820.f * u, W * 0.5f), cx0 = 50 * u, cy0 = 200 * u, ch = H - cy0 - 220 * u;
  float slideIn = ui::easeOutBack(std::min(1.f, screenT * 2.2f));
  ui::ticket(Rectangle{cx0 - (1.f - slideIn) * (cw + 80 * u), cy0, cw, ch}, C(255, 248, 225), -0.012f);
  float colL = cx0 + 36 * u, colW = cw - 72 * u;
  // medals
  float my = cy0 + 36 * u;
  for (int i = 0; i < 3; i++) {
    float sx = colL + colW / 2 + (i - 1) * 130 * u;
    bool got = i < game.medal;
    float pop = got ? std::min(1.f, std::max(0.f, (screenT - 0.6f - i * 0.4f) * 3.f)) : 1.f;
    float sc = got ? ui::easeOutElastic(pop) : 1.f;
    static const Color mc[3] = {{205, 127, 50, 255}, {200, 208, 222, 255}, {255, 205, 50, 255}};
    float yb = my + 52 * u - (got ? std::sin(timeS * 3.f + i) * 3 * u : 0.f);
    if (got) {
      ui::sunburst(sx, yb, 90 * u * sc, 10, timeS * 0.7f + i, C(255, 240, 150, 120), C(255, 240, 150, 0));
      ui::drawStar(sx, yb, 66 * u * sc, INK, 0.2f + std::sin(timeS * 2.f + i) * 0.1f);
      ui::drawStar(sx, yb, 57 * u * sc, mc[i], 0.2f + std::sin(timeS * 2.f + i) * 0.1f);
      ui::drawStar(sx - 8 * u, yb - 10 * u, 20 * u * sc, C(255, 255, 255, 130), 0.2f);
    } else { ui::drawStar(sx, yb, 56 * u, C(60, 50, 90, 200), 0.2f); ui::drawStar(sx, yb, 48 * u, C(214, 204, 224), 0.2f); }
  }
  ui::text(describeMedals(), colL + colW / 2, my + 120 * u, 34 * u, C(130, 70, 160), Align::Center, C(0, 0, 0, 0));
  // score vs quota
  float sy0 = my + 172 * u;
  char sc[64]; std::snprintf(sc, sizeof sc, "%d", game.score);
  ui::text(sc, colL, sy0 - 8 * u, 80 * u, C(255, 120, 150), Align::Left, INK, 5 * u);
  ui::text("POINTS", colL + ui::textWidth(sc, 80 * u) + 16 * u, sy0 + 28 * u, 32 * u, C(120, 80, 160), Align::Left, C(0, 0, 0, 0));
  float qf = std::min(1.f, (float)game.score / std::max(1, game.quota)) * std::min(1.f, screenT * 0.6f);
  ui::bar(Rectangle{colL + colW * 0.52f, sy0 + 12 * u, colW * 0.48f, 32 * u}, qf, qf >= 1.f ? C(80, 210, 110) : C(255, 170, 60));
  ui::text("GOAL " + std::to_string(game.quota), colL + colW, sy0 + 48 * u, 24 * u, C(120, 80, 160), Align::Right, C(0, 0, 0, 0));
  struct Row { std::string k, v; ui::Icon ic; };
  std::vector<Row> rows;
  const Stats& s = game.st;
  rows.push_back({"Houses served", std::to_string(game.housesServed) + " of " + std::to_string(game.nHouses), ui::Icon::Home});
  rows.push_back({"Things fed to the truck", std::to_string(s.itemsFed), ui::Icon::Truck});
  rows.push_back({"Gnomes eaten", std::to_string(s.gnomes), ui::Icon::Kid});
  rows.push_back({"Fires started (not on purpose)", std::to_string(s.fires), ui::Icon::Flame});
  rows.push_back({"Fires put out", std::to_string(s.extinguished), ui::Icon::Paint});
  rows.push_back({"Face-plants", std::to_string(s.tumbles), ui::Icon::Fist});
  rows.push_back({"Honks", std::to_string(s.honks), ui::Icon::Horn});
  rows.push_back({"Burps / toots", std::to_string(s.burps + s.farts + s.tubaToots), ui::Icon::Sound});
  rows.push_back({"Neighbours complained", std::to_string(s.complaints), ui::Icon::Skull});
  rows.push_back({"Catapulted into the sky", std::to_string(s.catapults), ui::Icon::Star});
  {   // the neighbours' verdicts
    int wp = -1, np = -1, wv = 0, nv = 0;
    for (int i = 0; i < 2; i++) { const Player& q = game.pl[i]; if (!q.joined) continue; if (q.stolenN > wv) { wv = q.stolenN; wp = i; } if (q.givenBack > nv) { nv = q.givenBack; np = i; } }
    auto nm = [&](int i) { return std::string(charDef(game.pl[i].ch).name); };
    rows.push_back({"Most wanted", wp >= 0 ? nm(wp) + " (" + std::to_string(wv) + " gnome" + (wv == 1 ? "" : "s") + ")" : "nobody (suspicious!)", ui::Icon::Skull});
    rows.push_back({"Neighbour of the year", np >= 0 ? nm(np) + " (" + std::to_string(nv) + " returned)" : "nobody. yet.", ui::Icon::Kid});
  }
  if (buddyMode || game.solo) {
    int tot = std::max(1, s.npcFed + s.playerFed);
    rows.push_back({"Robot buddy did", std::to_string(100 * s.npcFed / tot) + "% of the work", ui::Icon::Robot});
  }
  float ry = sy0 + 78 * u, rh = std::min(46.f * u, (cy0 + ch - 24 * u - ry) / (float)rows.size());
  float fs = std::min(31.f * u, rh * 0.74f);
  for (size_t i = 0; i < rows.size(); i++, ry += rh) {
    float slide = std::min(1.f, std::max(0.f, (screenT - 1.0f - i * 0.07f) * 5.f));
    if (i % 2 == 0) DrawRectangleRounded(Rectangle{colL - 10 * u, ry, colW + 20 * u, rh}, 0.4f, 6, C(255, 226, 150, 90));
    float off = (1.f - slide) * 120 * u;
    DrawCircle((int)(colL + rh * 0.4f - off), (int)(ry + rh * 0.5f), rh * 0.46f, INK);
    DrawCircle((int)(colL + rh * 0.4f - off), (int)(ry + rh * 0.5f), rh * 0.4f, C(255, 190, 60));
    ui::icon(rows[i].ic, colL + rh * 0.4f - off, ry + rh * 0.5f, rh * 0.27f, INK, timeS);
    ui::text(rows[i].k, colL + rh * 1.1f - off, ry + rh * 0.5f - fs * 0.5f, fs, C(80, 60, 120), Align::Left, C(0, 0, 0, 0));
    ui::text(rows[i].v, colL + colW + off, ry + rh * 0.5f - fs * 0.5f, fs, C(214, 60, 90), Align::Right, C(0, 0, 0, 0));
  }
  if (!win) { float wx = cx0 + cw + 40 * u; ui::drawWhy(game, Rectangle{wx, cy0 + 8 * u, std::min(640.f * u, W - wx - 40 * u), ch}, u, timeS, (screenT - 1.0f) * 1.6f); }   // why it blew up (clear)
  // big friendly buttons along the bottom, each with a picture
  float bw = std::min(420.f * u, (W - 80 * u - (opts - 1) * 24 * u) / opts), bh = 96 * u, bx0 = W * 0.5f - (bw * opts + 24 * u * (opts - 1)) * 0.5f, by = H - 186 * u;
  for (int i = 0; i < opts; i++) {
    float e = ui::easeOutBack(std::min(1.f, std::max(0.f, (screenT - 0.9f - i * 0.1f) * 3.f)));
    menuRow(i, Rectangle{bx0 + i * (bw + 24 * u), by + (1.f - e) * 260 * u, bw, bh}, names[i], "", i == resultsSel, false);
  }
  hintBar({{Tip::Side, "CHOOSE"}, {Tip::OK, "OK"}});
  endDrawing();
}

// ---------------------------------------------------------------- pause
std::vector<App::PauseE> App::pauseEntries() const {
  std::vector<PauseE> es; int humans = 0; bool robot = false, kb = false;
  for (const Player& p : game.pl) if (p.joined) { humans += p.ctl == Ctl::Human; robot |= p.ctl == Ctl::Buddy; kb |= p.ctl == Ctl::Human && p.dev == DEV_KB0; }
  es.push_back({"RESUME", "", 0});
  const MiniGame& m = game.mini; if (m.party.on && !disconnectedPause && (m.ph == MiniPh::Intro || m.ph == MiniPh::Count || m.ph == MiniPh::Play)) es.push_back({"SKIP THIS GAME", "", 8});
  if (disconnectedPause) { es.push_back({"GO ON WITH THE KEYBOARD", "", 7}); es.push_back({"ROBOT BUDDY TAKES OVER", "", 5}); }
  else if (humans == 2) es.push_back({"HAND P2 TO A ROBOT BUDDY", "", 3});
  else if (robot && kb) es.push_back({"PLAYER 2 JOINS (ARROW KEYS)", "", 6});
  es.push_back({"MUSIC VOLUME", pct(cfg.music), 10}); es.push_back({"SFX VOLUME", pct(cfg.sfx), 11});
  es.push_back({"DIFFICULTY", diffName(cfg.difficulty), 12});
  es.push_back({"KID MODE: PLAYER 1", slot[0].kid ? "On" : "Off", 13});
  if (humans == 2) es.push_back({"KID MODE: PLAYER 2", slot[1].kid ? "On" : "Off", 14});
  es.push_back({"QUIT TO TITLE", "", 20});
  return es;
}

void App::pauseUpdate(float dt) {
  pauseT += dt;
  const std::vector<PauseE> es = pauseEntries();
  int count = (int)es.size();
  if (pauseSel >= count) pauseSel = 0;
  for (Device& d : input.devices()) {
    if (!d.connected) continue;
    Nav n = nav(d, dt);
    sillyPress(n, V3{});
    bool inGame = false; for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human && p.dev == d.id) inGame = true;
    if (d.id == DEV_KB0 && mouseRows(n, pauseSel)) inGame = true;
    if (!inGame && !d.keyboard && !disconnectedPause) continue;        // the keyboard may always help out
    if (n.up) { pauseSel = (pauseSel + count - 1) % count; audio.play(Sfx::UiMove); }
    if (n.down) { pauseSel = (pauseSel + 1) % count; audio.play(Sfx::UiMove); }
    int dir = n.right ? 1 : (n.left ? -1 : 0);
    int id = es[pauseSel].id;
    if (id == 10 && dir) { cfg.music = clampf(cfg.music + dir * 0.1f, 0, 1); audio.musicVol = cfg.music; audio.applyVolumes(); }
    if (id == 11 && dir) { cfg.sfx = clampf(cfg.sfx + dir * 0.1f, 0, 1); audio.sfxVol = cfg.sfx; audio.applyVolumes(); audio.play(Sfx::HornGoose); }
    if (id == 12 && dir) { cfg.difficulty = std::clamp(cfg.difficulty + dir, 0, 2); game.cfg.difficulty = cfg.difficulty; audio.play(Sfx::Pop); }
    if ((id == 13 || id == 14) && (dir || n.a)) {
      int who = id - 13; slot[who].kid = !slot[who].kid;
      for (Player& p : game.pl) if (p.idx == who) p.kid = slot[who].kid;
      audio.play(slot[who].kid ? Sfx::Ding : Sfx::Tick);
    }
    if (n.a || n.start || n.b) {
      if (id == 0 || n.b || (n.start && id != 20)) {
        if (!(disconnectedPause && id != 5 && id != 0)) { /* resume */ }
        if (disconnectedPause) {
          // resuming without a pad: buddy takes over anyway so nobody is stuck
          for (Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human && !(input.find(p.dev) && input.find(p.dev)->connected)) { game.handBackToBuddy(p.idx); slot[p.idx].buddy = true; buddyMode = true; }
          disconnectedPause = false;
        }
        paused = false; audio.play(Sfx::UiSelect, 0.8f); return;
      }
      if (id == 5) {
        for (Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human && !(input.find(p.dev) && input.find(p.dev)->connected)) { game.handBackToBuddy(p.idx); slot[p.idx].buddy = true; }
        disconnectedPause = false; buddyMode = true; paused = false; audio.play(Sfx::Fanfare, 0.8f); return;
      }
      if (id == 7) { if (const int who = lostPlayer(); who >= 0) giveDevice(who, slot[1 - who].joined && !slot[1 - who].buddy && slot[1 - who].dev == DEV_KB0 ? DEV_KB1 : DEV_KB0); paused = disconnectedPause = false; shareKeys(); return; }
      if (id == 8) { partySkip(game); paused = false; audio.play(Sfx::Whoosh, 0.8f); return; }
      if (id == 6) {
        for (int i = 0; i < 2; i++) if (game.pl[i].joined && game.pl[i].ctl == Ctl::Buddy) { game.takeOverBuddy(i, DEV_KB1); slot[i].buddy = false; slot[i].joined = true; slot[i].dev = DEV_KB1; game.pl[i].kid = slot[i].kid; break; }
        paused = false; audio.play(Sfx::Fanfare, 0.8f); return;
      }
      if (id == 3) {
        // the second human becomes a robot buddy
        for (int i = 1; i >= 0; i--) if (game.pl[i].joined && game.pl[i].ctl == Ctl::Human) { game.handBackToBuddy(i); slot[i].buddy = true; buddyMode = true; break; }
        paused = false; audio.play(Sfx::Fanfare, 0.8f); return;
      }
      if (id == 20) { desk.leaveShift(game); phoneUsed |= game.phone.used; saveCfg(); gameLive = false; audio.silenceMusic(); audio.setEngine(false, 0, 0); paused = false; changeScreen(Screen::Title); return; }
    }
  }
}

void App::drawPause() {
  float u = U(H);
  DrawRectangle(0, 0, W, H, C(20, 15, 40, 170));
  float pw = 880 * u, px = W / 2.f - pw / 2, py = 70 * u;
  ui::ticket(Rectangle{px, py, pw, H - 140 * u}, C(255, 248, 225), -0.006f);
  ui::logoText(disconnectedPause ? "WHERE DID IT GO?!" : "PAUSED", W / 2.f, py + 8 * u, 96 * u, C(255, 200, 50), INK, timeS, 3.f);
  if (disconnectedPause) ui::text(disconnectMsg, W / 2.f, py + 110 * u, 28 * u, C(150, 50, 80), ui::Center, C(0, 0, 0, 0));
  else ui::text("The truck is pretending to be calm.", W / 2.f, py + 110 * u, 28 * u, C(110, 80, 150), ui::Center, C(0, 0, 0, 0));
  const std::vector<PauseE> es = pauseEntries(); int nHumans = 0, at[2] = {0, 0};
  for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) at[nHumans++] = p.dev;
  float rh = 62 * u, ry = py + 170 * u;
  for (size_t i = 0; i < es.size(); i++) menuRow((int)i, Rectangle{px + 60 * u, ry + i * (rh + 10 * u), pw - 120 * u, rh}, es[i].name, es[i].val, (int)i == pauseSel, !es[i].val.empty());
  if (buddyMode && nHumans == 1) ui::text("A SECOND GAMEPAD? JOIN WITH", W / 2.f - 70 * u, py + H - 140 * u - 70 * u, 32 * u, C(60, 130, 100), ui::Center, C(0, 0, 0, 0)), drawGlyph(nullptr, Btn::START, W / 2.f + 250 * u, py + H - 140 * u - 54 * u, 24 * u);
  if (!game.mini.party.on) for (int i = 0; i < nHumans; i++) if (const Device* d = input.find(at[i])) drawControls(d, i == 0 ? 62 * u : px + pw + 62 * u, 250 * u, u);   // what the keys do, next to the menu
  hintBar({{Tip::Move, "CHOOSE"}, {Tip::Side, "CHANGE"}, {Tip::OK, "OK"}, {Tip::Back, "RESUME"}});
}

// ---------------------------------------------------------------- scripted scenes (screenshots)
void App::sceneSetup() {
  std::string sc = args.scene;
  if (args.practice || args.party || sc == "practice" || sc == "practice1") {
    input.poll(); int n = 0;
    const bool bot = !sc.empty(); slot[0].kid = slot[1].kid = false;
    if (!bot) for (Device& d : input.devices()) if (!d.keyboard && d.connected && n < (args.solo ? 1 : 2)) { slot[n].joined = true; slot[n++].dev = d.id; }
    if (!n) { slot[0].joined = true; slot[0].dev = DEV_KB0; n = 1; }
    if (sc == "practice") { slot[1].joined = true; slot[1].dev = DEV_KB1; }
    if (slot[1].ch == slot[0].ch) slot[1].ch = (slot[0].ch + 3) % CHAR_COUNT;
    if (std::getenv("CC_PAD")) { for (Slot& s : slot) if (s.joined) s.dev = input.attachVirtual(6, 14, 1); input.poll(); }   // pictures with the pad drawing
    if (args.party) { if (args.solo) { buddyMode = slot[1].joined = slot[1].buddy = true; slot[1].dev = -99; } shareKeys(); partyStart(); return; }
    practiceStart();
    if (std::getenv("CC_UNPLUG")) input.detachVirtual(slot[0].dev);
    if (bot) { shotByScreenT = true; scriptIn = [this](int i) { return practice.bot(game, i); }; }
    return;
  }
  if (sc.empty() && args.bots) sc = args.solo ? "solo" : "shift";
  scene->applyMood(1);
  if (sc.empty() || sc == "title") { screen = Screen::Title; return; }
  slot[0].joined = true; slot[0].dev = DEV_KB0; slot[0].ch = 0; slot[0].col = 0;
  if (sc == "join") { screen = Screen::Join; return; }
  if (sc == "join2") { slot[1].joined = true; slot[1].dev = DEV_KB1; screen = Screen::Join; return; }
  if (sc == "characters" || sc == "select") { slot[1].joined = true; slot[1].dev = DEV_KB1; slot[1].ch = 3; slot[1].col = 4; screen = Screen::Select; return; }
  if (sc == "garage") { slot[1].joined = true; slot[1].dev = DEV_KB1; slot[1].ch = 3; slot[1].col = 4; cfg.style = TruckStyle{}; cfg.style.paint = 3; cfg.style.ornament = std::getenv("CC_ORN") ? std::atoi(std::getenv("CC_ORN")) : 1; cfg.style.stripe = 1; screen = Screen::Garage; menuSel = 4; return; }
  if (sc == "settings") { screen = Screen::Settings; return; }
  if (sc == "levels") { slot[1].joined = true; slot[1].dev = DEV_KB1; cfg.bestMedal[0] = 3; cfg.bestMedal[1] = 1; cfg.bestScore[0] = 1240; cfg.bestScore[1] = 1320; cfg.bestScore[2] = 700; shiftPick = 2; screen = Screen::Levels; return; }
  if (sc == "book") { screen = Screen::Secrets; for (int i : {0, 3, 4, 8, 13, 22, 27, 31}) cfg.secrets.insert(i); return; }
  if (sc == "wizard") {
    int id = input.attachVirtual(6, 12, 1);
    if (id >= 0) { input.poll(); wizardBegin(id, (int)Screen::Title); }
    return;
  }
  slot[1].joined = true; slot[1].dev = DEV_KB1; slot[1].ch = 3; slot[1].col = 4;
  if (sc == "solo") { buddyMode = true; slot[1].buddy = true; slot[1].dev = -99; slot[1].ch = 4; args.bots = true; startShift(args.shift); return; }
  args.bots = true;
  if (phoneScene(sc)) return;
  if (clearScene(sc)) return;
  if (wonderScene(sc)) return;
  if (miniScene(sc)) return;
  if (sc == "shift") { startShift(args.shift); return; }
  if (sc == "thumb") {   // the level select picture of a place: no HUD, a high three-quarter view of the first house and the street
    startShift(args.shift); hudOff = true;
    const World& w = game.world; const Stop& st = w.stops[0]; const int sd = st.side;
    const V3 eye = w.route.posAt(st.s - 30.f, -sd * 5.f) + V3{0, 10.f, 0}, at = w.route.posAt(st.s + 2.f, sd * 7.f) + V3{0, 1.2f, 0};
    camOverride = [eye, at]() { Camera3D c{}; c.position = eye; c.target = at; c.up = {0, 1, 0}; c.fovy = 52.f; c.projection = CAMERA_PERSPECTIVE; return c; };
    sceneT0 = game.t; return;
  }
  if (sc == "idle") {   // dev: the two crew members just stand about (CC_CH0 / CC_CH1 pick who) so the idle gags can be eyeballed
    if (const char* e = std::getenv("CC_CH0")) slot[0].ch = std::atoi(e);
    if (const char* e = std::getenv("CC_CH1")) slot[1].ch = std::atoi(e);
    startShift(args.shift);
    game.cfg.chaos = 0.f;
    const float tr_yaw = game.tr.yaw;
    for (Player& p : game.pl) { p.ctl = Ctl::Idle; p.camZoom = -6.2f; p.yaw = p.visYaw = tr_yaw + PI_F; p.camYaw = tr_yaw; }
    game.pl[1].pos = game.pl[0].pos + v3(3.f, 0, 0);
    return;
  }
  if (sc == "zoo") {   // dev: the animal events one after another next to the crew, plus the robot buddy as P2 and a lightning strike (CC_EV=n shows one event type only)
    buddyMode = true; slot[1].buddy = true; slot[1].dev = -99; slot[1].ch = 4;
    startShift(args.shift);
    game.cfg.chaos = 0.f;
    const int evs[] = {0, 3, 4, 9, 10, 13, 17};
    int only = std::getenv("CC_EV") ? std::atoi(std::getenv("CC_EV")) : -1;
    for (int e : evs) if (only < 0 || only == e) game.startEvent(e);
    return;
  }
  if (sc == "boom") { startShift(args.shift); game.tr.stab = 0.5f; return; }
  if (sc == "gate") {   // dev: the hungry dump gate. CC_GATE = angry | happy | boot | job | level | twist (CC_JOB=n, CC_TWIST=n); CC_CAM=1: one view from the side instead of the split screen
    const std::string mode = std::getenv("CC_GATE") ? std::getenv("CC_GATE") : "angry";
    if (std::getenv("CC_TWIST")) args.twist = std::atoi(std::getenv("CC_TWIST"));
    startShift(args.shift);
    game.cfg.chaos = mode == "job" || mode == "level" ? 1.f : 0.f;
    const Route& R = game.world.route;
    const float s = game.world.dumpS - (mode == "boot" ? 14.f : 40.f);
    game.tr.s = s; game.tr.pos = R.posAt(s, 1.9f); game.tr.yaw = R.yawAt(s); game.tr.nextStop = (int)game.world.stops.size(); game.tr.speed = 0; game.tr.ap = Ap::Drive;
    for (int i = 0; i < 2; i++) {
      Player& p = game.pl[i]; p.ctl = Ctl::Idle; p.pos = R.posAt(s - 8.f - i * 3.f, 5.5f - i * 4.f); p.yaw = p.visYaw = p.camYaw = game.tr.yaw; p.camZoom = -2.f;
    }
    if (mode == "happy") game.st.itemsFed = 99;
    if (mode == "angry") game.st.itemsFed = 3;
    if (mode == "job") { game.goals.nextJob = 0.f; game.goals.streak = 2; for (int i = 0; i < 40 * 60 && !game.goals.job.active; i++) { game.step(tune::SIM_DT); game.events.clear(); game.goals.nextJob = 0.f; } game.goals.streak = 2; if (std::getenv("CC_JOB")) game.goalsStartJob(std::atoi(std::getenv("CC_JOB"))); game.goals.golden = mode == "job" && std::getenv("CC_GOLD") ? 9.f : 0.f; }
    if (mode == "level") { game.goals.level = 3; game.goals.lvlBanner = 3.5f; }
    game.introT = std::getenv("CC_INTRO") ? 0.5f : 10.f;
    if (mode == "boot") { for (int i = 0; i < 60 * 8 && game.goals.kp != Kick::Windup; i++) { game.step(tune::SIM_DT); game.events.clear(); game.tr.speed = std::max(game.tr.speed, 6.f); } for (int i = 0; i < 20; i++) { game.step(tune::SIM_DT); game.events.clear(); } }
    else for (int i = 0; i < 60 * 3; i++) { game.step(tune::SIM_DT); game.events.clear(); if (mode == "job") game.goals.nextJob = 99.f; if (mode == "level") game.goals.lvlBanner = 3.f; }
    game.introT = std::getenv("CC_INTRO") ? 0.5f : 10.f;
    if (std::getenv("CC_CAM")) {
      const V3 gp = game.goals.gatePos; const float gy = game.goals.gateYaw;
      camOverride = [this, gp, gy, mode]() {
        Camera3D c{}; V3 f = fwdFromYaw(gy), r = rightOf(gy);
        if (mode == "boot") { c.position = gp + f * -10.f + r * 17.f + V3{0, 5.f, 0}; c.target = gp + f * -7.f + V3{0, 4.f, 0}; }
        else { c.position = gp + f * -27.f + r * 4.f + V3{0, 6.f, 0}; c.target = gp + V3{0, 7.f, 0}; }
        c.up = {0, 1, 0}; c.fovy = 52.f; c.projection = CAMERA_PERSPECTIVE; return c;
      };
    }
    sceneT0 = game.t;
    return;
  }
  // ---- composed gameplay moments for screenshots: fast-forward the bots, then freeze a situation ----
  if (sc == "hopper" || sc == "fire" || sc == "explosion" || sc == "drive" || sc == "dsolo") {
    if (sc == "dsolo") { buddyMode = true; slot[1].buddy = true; slot[1].dev = -99; slot[1].ch = 4; }
    startShift(args.shift);
    auto ff = [&](auto cond, float maxS) {
      for (float t = 0; t < maxS && !cond(); t += tune::SIM_DT) { game.step(tune::SIM_DT); game.events.clear(); }
    };
    // wait for a parked truck with somebody carrying a bin next to the hopper
    ff([&]() {
      if (game.tr.ap != Ap::Park) return false;
      for (const Player& p : game.pl) if (p.joined && p.held >= 0 && distXZ(p.pos, game.hopperPos()) < 4.5f && game.tr.countdown > 6.f) return true;
      return false;
    }, 200.f);
    if (sc == "fire" || sc == "explosion") {
      game.igniteTruck(0.9f);
      int k = 0;
      for (size_t i = 0; i < game.items.size() && k < 4; i++) if (game.items[i].alive && distXZ(game.items[i].pos, game.tr.pos) < 12.f) { game.ignite((int)i); k++; }
      for (int i = 0; i < 40; i++) { game.step(tune::SIM_DT); game.events.clear(); }
      game.tr.fire = 0.9f;
      if (sc == "fire") sceneHold = [this]() { game.tr.fire = std::max(game.tr.fire, 0.85f); };   // keep the screenshot scene burning
    }
    if (sc == "explosion") { game.tr.stab = 0; game.tr.panic = true; game.tr.panicT = 0.25f; game.tr.fire = 1.f; }
    if (sc == "drive" || sc == "dsolo") {
      Player& d = game.pl[0];
      d.ctl = Ctl::Human;
      d.pos = game.cabDoorPos(0); game.enterTruck(d, Seat::Driver);
      scriptIn = [this](int i) { PadFrame f; if (i == 0) { f.a = game.tr.speed < 9.f; f.sx = std::sin(game.t * 0.6f) * 0.25f; } return f; };
    }
    sceneT0 = game.t;
    return;
  }
  // ---- every sort of scenery of this place on player 1's and 2's shoulders in turn, a new pair every second (--shift N) ----
  if (sc == "liftshow") {
    startShift(args.shift); game.cfg.chaos = 0.f; game.cfg.steal = 0.f;
    std::vector<int> show; std::vector<int> keys;
    for (int i = 0; i < (int)game.world.props.size(); i++) { UpSpot q; if (!upSpot(game.world, i, q)) continue; const Prop& P = game.world.props[i]; const int key = (int)P.kind * 32 + P.variant % 16; if (std::find(keys.begin(), keys.end(), key) != keys.end()) continue; keys.push_back(key); show.push_back(i); }
    const float s0 = game.world.stops[0].s + 14.f; const float yaw = game.world.route.yawAt(s0);
    for (int i = 0; i < 2; i++) { Player& q = game.pl[i]; q.ctl = Ctl::Idle; q.st = PState::Walk; q.pos = game.world.route.posAt(s0, i ? 2.f : -2.f); q.pos.y = 0; q.yaw = q.visYaw = yaw + 2.4f; q.camYaw = yaw; }
    sceneT0 = game.t;
    sceneHold = [this, show]() {
      const int k = (int)(game.t - sceneT0) * 2; if ((int)game.up.things.size() < 2) game.up.things.resize(2);
      for (int i = 0; i < 2; i++) {
        if (k + i >= (int)show.size()) continue;
        const int id = show[k + i]; UpSpot q; upSpot(game.world, id, q); UpThing& u = game.up.things[i];
        if (u.idx != id) { u = UpThing{}; u.k = q.k; u.idx = id; u.root = u.from = q.pos; u.yaw0 = q.yaw; u.mul = q.mul; u.carry = q.carry; game.world.props[id].gone = 2; std::printf("liftshow %d s, player %d: kind %d variant %d\n", k / 2, i + 1, (int)game.world.props[id].kind, game.world.props[id].variant); }
        u.st = UpSt::Carry; u.t = 1.f; u.h = i; u.h2 = -1; u.yaw = game.pl[i].visYaw; game.up.thing[i] = i;
      }
    };
    return;
  }
  // ---- player 1 carries a cow, player 2 a hen (--shift 3) ----
  if (sc == "cowlift") {
    startShift(3); game.cfg.chaos = 0.f; const float s0 = game.world.stops[0].s + 14.f, yaw = game.world.route.yawAt(s0);
    for (int i = 0; i < 2; i++) { Player& q = game.pl[i]; q.ctl = Ctl::Human; q.st = PState::Walk; q.pos = game.world.route.posAt(s0, i ? 2.f : -2.f); q.pos.y = 0; q.yaw = q.visYaw = yaw + 2.4f; q.camYaw = yaw; }
    if (!game.plc.farm.cows.empty()) game.plc.farm.cows[0].by = 0;
    if (!game.plc.farm.hens.empty()) game.plc.farm.hens[0].by = 1;
    scriptIn = [this](int i) { PadFrame f; const float t = game.t - sceneT0; if (t > 1.f && t < 3.f) f.sx = i ? 0.6f : -0.6f; if (t > 4.f) f.b = true; return f; };
    sceneT0 = game.t;
    return;
  }
  // ---- lift anything: player 1 pulls out something near the truck and feeds it (CC_LIFT = PropKind number, 0 tree, 2 lamp) ----
  if (sc == "lift") {
    startShift(args.shift); game.cfg.chaos = 0.f; game.cfg.steal = 0.f;
    const int kind = std::getenv("CC_LIFT") ? std::atoi(std::getenv("CC_LIFT")) : 0;
    int want = -1;
    for (float t = 0; t < 400.f && want < 0; t += tune::SIM_DT) {
      game.step(tune::SIM_DT); game.events.clear();
      if (game.t < 10.f || (game.tr.ap == Ap::Park && game.tr.countdown < 12.f)) continue;
      for (int i = 0; i < (int)game.world.props.size(); i++) { const Prop& q = game.world.props[i]; const V3 l = toLocal(q.pos, game.tr.pos, game.tr.yaw); if ((int)q.kind == kind && std::fabs(l.x) > 4.f && std::fabs(l.x) < (kind > 6 ? 14.f : 9.f) && l.z < -5.f && l.z > -13.f) want = i; }
      if (kind == 99) for (int i = 0; i < (int)game.world.lots.size(); i++) { const V3 l = toLocal(game.world.lots[i].center, game.tr.pos, game.tr.yaw); if (game.tr.ap == Ap::Park && l.z < 4.f && l.z > -16.f) want = UP_LOT + i; }
    }
    if (want >= 0) {
      Player& p = game.pl[0]; UpSpot sp; upSpot(game.world, want, sp); const V3 at = want >= UP_LOT ? toWorld(v3(1.5f, 0, sp.hz), sp.pos, sp.yaw) : sp.pos; game.uprootDrop(p); game.dropHeld(p, true); p.st = PState::Walk; p.ctl = Ctl::Human; p.burn = 0; p.kid = std::getenv("CC_KID") != nullptr;
      p.pos = at + normXZ(game.hopperPos() - at) * (want < UP_LOT && sp.box ? 3.4f : 2.3f); p.pos.y = 0; p.vel = v3(); p.yaw = p.visYaw = yawFromDir(at.x - p.pos.x, at.z - p.pos.z); p.camYaw = game.tr.yaw;
      for (Item& it : game.items) if (it.alive && it.st != IState::Held && distXZ(it.pos, at) < 5.5f) it.alive = false;
      game.pl[1].ctl = Ctl::Idle; game.dropHeld(game.pl[1], true); game.pl[1].pos = game.hopperPos() + rightOf(game.tr.yaw) * 4.5f; game.pl[1].pos.y = 0; game.pl[1].camYaw = game.tr.yaw + 0.5f;
      game.cfg.lift = 1.f; game.up.want[0] = want; game.up.wantT[0] = 0;
      scriptIn = [this](int i) { PadFrame f; if (i == 0 && game.t > sceneT0 + 1.f) { game.up.quiet[0] = 99.f; game.botLift(game.pl[0], f, tune::SIM_DT); } return f; };
    }
    sceneT0 = game.t;
    return;
  }
  // ---- zero gravity (--shift N): CC_ZG=button shows the DO NOT PRESS button with player 1 beside it, else gravity is already off ----
  if (sc == "zerog") {
    args.zerog = true; startShift(args.shift); game.cfg.chaos = 0.f; game.cfg.steal = 0.f;
    for (float t = 0; t < 400.f && !game.zg.shown; t += tune::SIM_DT) { game.step(tune::SIM_DT); game.events.clear(); }
    Player& p = game.pl[0]; game.dropHeld(p, true); game.pl[1].ctl = Ctl::Idle; game.dropHeld(game.pl[1], true);
    p.st = PState::Walk; p.ctl = Ctl::Human; p.seat = Seat::None;
    p.pos = game.zg.button + normXZ(game.tr.pos - game.zg.button) * 3.f; p.pos.y = 0; p.vel = v3();
    p.yaw = p.visYaw = p.camYaw = yawFromDir(game.zg.button.x - p.pos.x, game.zg.button.z - p.pos.z);
    if (!(std::getenv("CC_ZG") && std::string(std::getenv("CC_ZG")) == "button")) {
      zgStart(game, 0);
      p.camYaw = yawFromDir(game.zg.back.x - p.pos.x, game.zg.back.z - p.pos.z);
      if (std::getenv("CC_ZG") && std::string(std::getenv("CC_ZG")) == "away") p.camYaw += PI_F;      // the arrow to the green button
      if (std::getenv("CC_ZG") && std::string(std::getenv("CC_ZG")) == "split") { Player& q = game.pl[1]; q.ctl = Ctl::Human; q.seat = Seat::None; q.st = PState::Walk; q.pos = game.zg.back + v3(9.f, -3.f, 4.f); q.camYaw = q.yaw = p.camYaw; }
      scriptIn = [this](int i) { PadFrame f; const float t = game.t - sceneT0; if (i == 0 && t > 0.6f && t < 2.4f) { f.z = true; f.sy = 0.5f; } return f; };
    }
    sceneT0 = game.t;
    return;
  }
  // ---- the family under a lifted house: CC_FAMILY = first scene (0..6), CC_RAIN=1 for umbrellas; houses next to each other show the next scenes ----
  if (sc == "family") {
    startShift(args.shift); game.cfg.chaos = 0.f; game.cfg.steal = 0.f;
    for (float t = 0; t < 400.f && !(game.tr.ap == Ap::Park && game.tr.countdown > 14.f); t += tune::SIM_DT) { game.step(tune::SIM_DT); game.events.clear(); }
    if (std::getenv("CC_FAMILY") && std::string(std::getenv("CC_FAMILY")) == "all") {      // seven houses, one scene each; the camera visits one every 2.5 s
      std::vector<std::pair<float, int>> order; for (int i = 0; i < (int)game.world.lots.size(); i++) order.push_back({distXZ(game.world.lots[i].center, game.tr.pos), i}); std::sort(order.begin(), order.end());
      for (int k = 0; k < FAM_SCENES && k < (int)order.size(); k++) {
        const int i = order[k].second; Lot& L = game.world.lots[i]; L.gone = 2; for (Obstacle& o : game.world.obstacles) if (!o.circle && o.lot == i) o.off = true;
        UpTent t; t.lot = i; t.pos = V3{L.center.x, 0, L.center.z}; t.yaw = L.yaw; t.hw = L.hw; t.hd = L.hd; t.scene = k; game.up.tents.push_back(t);
      }
      UpThing dummy; dummy.st = UpSt::Done; game.up.things.push_back(dummy);
      Player& p = game.pl[0]; game.uprootDrop(p); game.dropHeld(p, true); p.st = PState::Walk; p.ctl = Ctl::Human; p.burn = 0; game.dropHeld(game.pl[1], true); game.pl[1].ctl = Ctl::Idle;
      sceneT0 = game.t; const bool bell = std::getenv("CC_BELL") != nullptr, near = std::getenv("CC_NEAR") != nullptr;
      sceneHold = [this, bell, near]() {
        const int k = std::min(FAM_SCENES - 1, (int)((game.t - sceneT0) / 2.5f)); const UpTent& t = game.up.tents[std::min(k, (int)game.up.tents.size() - 1)];
        game.pl[0].pos = toWorld(v3(near ? 0.8f : 4.5f, 0, t.hd + (near ? 2.6f : 8.f)), t.pos, t.yaw); game.pl[0].vel = v3(); game.pl[0].yaw = game.pl[0].visYaw = yawFromDir(t.pos.x - game.pl[0].pos.x, t.pos.z - game.pl[0].pos.z);
        if (bell) for (UpTent& u : game.up.tents) u.bell = 1.9f;
      };
      camOverride = [this]() { const int k = std::min(FAM_SCENES - 1, (int)((game.t - sceneT0) / 2.5f)); const UpTent& t = game.up.tents[std::min(k, (int)game.up.tents.size() - 1)];
        Camera3D c{}; c.position = toWorld(v3(2.5f, 9.5f, t.hd + 10.f), t.pos, t.yaw); c.target = t.pos + V3{0, 0.5f, 0}; c.up = {0, 1, 0}; c.fovy = 46.f; c.projection = CAMERA_PERSPECTIVE; return c; };
      return;
    }
    const int first = std::getenv("CC_FAMILY") ? std::atoi(std::getenv("CC_FAMILY")) : 0; int li = 0; float bd = 1e9f;
    for (int i = 0; i < (int)game.world.lots.size(); i++) { float d = distXZ(game.world.lots[i].center, game.tr.pos); if (d < bd && game.world.lots[i].stop >= 0) { bd = d; li = i; } }
    int k = 0;
    for (int i = 0; i < (int)game.world.lots.size() && k < 3; i++) {
      Lot& L = game.world.lots[i]; if (L.side != game.world.lots[li].side || distXZ(L.center, game.world.lots[li].center) > 40.f) continue;
      L.gone = 2; for (Obstacle& o : game.world.obstacles) if (!o.circle && o.lot == i) o.off = true;
      UpTent t; t.lot = i; t.pos = V3{L.center.x, 0, L.center.z}; t.yaw = L.yaw; t.hw = L.hw; t.hd = L.hd; t.scene = (first + k) % FAM_SCENES; game.up.tents.push_back(t); k++;
      if (k == 1) li = i;
    }
    UpThing dummy; dummy.st = UpSt::Done; game.up.things.push_back(dummy);
    const Lot& L = game.world.lots[li]; Player& p = game.pl[0]; game.uprootDrop(p); game.dropHeld(p, true); p.st = PState::Walk; p.ctl = Ctl::Human; p.burn = 0;
    p.pos = toWorld(v3(std::getenv("CC_NEAR") ? 0.5f : 3.f, 0, L.hd + (std::getenv("CC_NEAR") ? 3.f : 9.f)), V3{L.center.x, 0, L.center.z}, L.yaw); p.vel = v3();
    p.yaw = p.visYaw = yawFromDir(L.center.x - p.pos.x, L.center.z - p.pos.z); p.camYaw = p.yaw; if (std::getenv("CC_CLOSE")) p.camZoom = -4.5f;
    if (std::getenv("CC_CAM")) {
      const int mode = std::atoi(std::getenv("CC_CAM")); const V3 ctr{L.center.x, 0, L.center.z}; const float ly = L.yaw, ang = std::getenv("CC_ANG") ? (float)std::atof(std::getenv("CC_ANG")) * 0.01745f : 0.f;
      camOverride = [ctr, ly, mode, ang, hd = L.hd]() { Camera3D c{}; const float d = mode == 2 ? 7.5f : 12.f, h = mode == 2 ? 9.f : 11.f; c.position = toWorld(v3(std::sin(ang) * d, h, hd + std::cos(ang) * d), ctr, ly); c.target = ctr + V3{0, 0.5f, 0}; c.up = {0, 1, 0}; c.fovy = 48.f; c.projection = CAMERA_PERSPECTIVE; return c; };
    }
    game.dropHeld(game.pl[1], true); game.pl[1].ctl = Ctl::Idle; game.pl[1].pos = game.hopperPos() + rightOf(game.tr.yaw) * 4.5f; game.pl[1].pos.y = 0;
    sceneT0 = game.t; return;
  }
  // ---- neighbour rage moments: stage a theft next to the parked truck, then let the real sim run ----
  if (sc == "rampage" || sc == "tug" || sc == "mob" || sc == "raid" || sc == "ride" || sc == "steam" || sc == "hug") {
    startShift(args.shift);
    game.cfg.steal = 0.f; game.cfg.chaos = 0.f;
    for (float t = 0; t < 400.f && !(game.tr.ap == Ap::Park && game.tr.countdown > 14.f); t += tune::SIM_DT) { game.step(tune::SIM_DT); game.events.clear(); }
    int li = 0; float bd = 1e9f;
    for (int i = 0; i < (int)game.world.lots.size(); i++) { float d = distXZ(game.world.lots[i].center, game.tr.pos); if (d < bd && game.world.lots[i].stop >= 0) { bd = d; li = i; } }
    Resident& r = game.res[li];
    if (sc == "ride" || sc == "raid" || sc == "tug") r.kind = ResKind::Grandma;
    Lot& L = game.world.lots[li];
    V3 yard = game.world.route.posAt(L.s, L.side * 11.f);
    Player& th = game.pl[0];
    // a gnome in the thief's hands
    int gi = game.spawnItem(ItemId::Gnome, th.pos, v3(), li);
    Item& g = game.items[gi]; g.homePos = yard; g.homeSet = true; g.life = 5.f; g.owned = true; g.st = IState::Held; g.h1 = 0; th.held = gi;
    V3 side = rightOf(L.yaw) * (sc == "tug" ? 1.6f : 7.f);
    if (sc == "raid") { th.held = -1; g.st = IState::Fly; g.vel = v3(); game.killItem(gi); r.fedId = (int)ItemId::Gnome; r.fedPts = 50; r.fedHome = yard; r.fedT = 20.f; r.rage = 3.2f; r.thief = 0; r.st = ResState::Chase; r.chaseT = 15.f; r.pos = game.hopperPos() + fwdFromYaw(game.tr.yaw) * -7.f; r.chkPos = r.pos; }
    else {
      th.pos = game.hopperPos() + fwdFromYaw(game.tr.yaw) * -(sc == "tug" ? 5.5f : 6.5f); th.pos.y = 0; th.vel = v3();
      g.pos = th.pos;
      r.pos = th.pos + (sc == "tug" ? rightOf(game.tr.yaw) * 1.8f : (sc == "ride" ? fwdFromYaw(game.tr.yaw) * -1.f : fwdFromYaw(game.tr.yaw) * -9.f)); r.pos.y = 0;
      r.rage = sc == "steam" ? 2.3f : 3.2f; r.thief = 0; r.claim = gi; r.st = sc == "steam" ? ResState::Angry : ResState::Chase; r.chaseT = 15.f; r.throwT = 0.2f; r.chkPos = r.pos;
      g.pTaken = true;
      if (sc == "tug") { r.yaw = yawFromDir(th.pos.x - r.pos.x, th.pos.z - r.pos.z); }
      if (sc == "ride") { r.pos = game.hopperPos() + fwdFromYaw(game.tr.yaw) * -3.f; th.pos = game.hopperPos() + fwdFromYaw(game.tr.yaw) * -9.f; g.pos = th.pos; }
    }
    (void)side;
    if (sc == "raid" && std::getenv("CC_CAM")) {   // one view of the back of the truck from the side
      const V3 at = game.tr.pos; const float yw = game.tr.yaw;
      camOverride = [at, yw]() { Camera3D c{}; c.position = toWorld(v3(6.5f, 3.6f, tune::HOPPER_LOCAL_Z - 3.f), at, yw); c.target = toWorld(v3(0, 1.6f, tune::HOPPER_LOCAL_Z - 0.6f), at, yw); c.up = {0, 1, 0}; c.fovy = 46.f; c.projection = CAMERA_PERSPECTIVE; return c; };
    }
    if (sc == "mob") {
      int k = 0;
      for (int i = 0; i < (int)game.res.size() && k < 2; i++) if (i != li) { Resident& q = game.res[i]; q.rage = 3.2f; q.thief = 0; q.st = ResState::Chase; q.chaseT = 15.f; q.pos = th.pos + rightOf(game.tr.yaw) * (k ? 11.f : -11.f) + fwdFromYaw(game.tr.yaw) * -6.f; q.chkPos = q.pos; q.mob = true; k++; }
      game.mobActive = true;
    }
    if (sc == "hug") { r.st = ResState::Chase; r.rage = 3.2f; th.pos = r.pos + fwdFromYaw(r.yaw) * 4.f; g.pos = th.pos; sceneHold = [this]() { Player& p = game.pl[0]; if (game.t - sceneT0 > 0.6f && p.held >= 0 && p.st == PState::Walk) { p.in.a = true; } }; }
    for (Player& p : game.pl) if (p.joined) { p.camYaw = yawFromDir(r.pos.x - p.pos.x, r.pos.z - p.pos.z); if (std::getenv("CC_CLOSE")) p.camZoom = -4.5f; }
    if (sc == "steam" || sc == "rampage") {   // keep the neighbour angry for the whole screenshot sequence (the camera stays on them)
      bool steam = sc == "steam";
      sceneHold = [this, li, steam]() {
        Resident& q = game.res[li]; Player& p = game.pl[0];
        if (steam) { if (q.st != ResState::Angry && q.st != ResState::Idle) q.st = ResState::Angry; q.rage = std::max(q.rage, 2.4f); q.t = 5.f; q.claim = 0; }
        else { q.rage = std::max(q.rage, 3.0f); if (q.st == ResState::Idle || q.st == ResState::Angry || q.st == ResState::Hug || q.st == ResState::Grumble) { q.st = ResState::Chase; q.chaseT = 12.f; q.thief = 0; } }
        for (Player& pp : game.pl) if (pp.joined) { pp.camYaw = yawFromDir(q.pos.x - pp.pos.x, q.pos.z - pp.pos.z); }
        (void)p;
      };
    }
    sceneT0 = game.t;
    return;
  }
  // ---- lineup of angry neighbours, frozen in their poses (debug: eyeball every rage pose side by side) ----
  if (sc == "lineup") {
    startShift(args.shift);
    game.cfg.steal = 0.f; game.cfg.chaos = 0.f;
    for (float t = 0; t < 400.f && !(game.tr.ap == Ap::Park && game.tr.countdown > 14.f); t += tune::SIM_DT) { game.step(tune::SIM_DT); game.events.clear(); }
    Player& p0 = game.pl[0];
    V3 base = p0.pos; float yaw = p0.camYaw = 0.f; p0.camZoom = -6.f; game.pl[1].camYaw = 0.f; game.pl[1].camZoom = -5.f;
    game.pl[1].pos = base + v3(40.f, 0, 40.f);
    static const float rg[6] = {1.2f, 2.2f, 2.6f, 3.2f, 3.2f, 0.f};
    sceneHold = [this, base, yaw]() {
      Player& pp = game.pl[0]; pp.pos = base; pp.camYaw = yaw; pp.in = PadFrame{};
      game.pl[1].pos = base + v3(40.f, 0, 40.f);
      static const ResState sts[6] = {ResState::Idle, ResState::Idle, ResState::Angry, ResState::Chase, ResState::Tug, ResState::Hug};
      for (int i = 0; i < 6; i++) {
        Resident& q = game.res[i];
        V3 at = base + rightOf(yaw) * ((i - 2.5f) * 1.9f) + fwdFromYaw(yaw) * 5.f + rightOf(yaw) * -1.6f;
        q.pos = at; q.yaw = yaw + PI_F; q.st = sts[i]; q.rage = rg[i]; q.t = 5.f; q.chaseT = 10.f; q.tug = 0.5f; q.tugT = 4.f; q.thief = 0; q.fallen = 0; q.throwT = 5.f; q.chkPos = at; q.chkT = 0; q.fedT = 0;
        q.kind = (ResKind)(i % 6);
      }
    };
    sceneT0 = game.t;
    return;
  }
  if (sc == "results") {
    startShift(args.shift);
    for (int i = 0; i < 60 * 900 && game.outcome == Outcome::Running; i++) {
      for (int p = 0; p < 2; p++) game.setInput(p, PadFrame{});
      game.step(tune::SIM_DT); game.events.clear();
    }
    for (int i = 0; i < 120; i++) { game.step(tune::SIM_DT); game.events.clear(); }
    endShiftToResults();
    return;
  }
  screen = Screen::Title;
}

}  // namespace cc
