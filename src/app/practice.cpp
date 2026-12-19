// The practice yard on screen: a drawing of the player's own pad (or keys) that lights up, and a row of commands to tick off.
#include "app/app.hpp"
#include "render/phone_fx.hpp"
#include "rlgl.h"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK{20, 15, 40, 255}, NONE{0, 0, 0, 0}, GLOW{255, 225, 70, 255};
static std::string practiceKey(const Device& d) { return d.keyboard ? "keyboard" : d.key; }

bool App::practiceDue() {
  if (args.bots) return false;
  bool due = practiceWanted;
  for (const Slot& s : slot) if (s.joined && !s.buddy) if (Device* d = input.find(s.dev)) due |= !cfg.practiced.count(practiceKey(*d));
  return due;
}

void App::practiceStart() {
  practiceWanted = false; practiceOn = true;
  for (const Slot& s : slot) if (s.joined && !s.buddy) if (Device* d = input.find(s.dev)) cfg.practiced.insert(practiceKey(*d));
  if (args.outDir.empty()) saveCfg();
  GameCfg gc; gc.seed = 5; gc.style = cfg.style;
  practice.start(game, gc, crewFromSlots());
  scene->start(game); accum = 0; paused = false; snapPrev.valid = false; navPrev.clear();
  audio.setMusic((int)MusicKind::Game, 1.f);
  changeScreen(Screen::Play);
  scene->extra = [this](DrawCtx& c) {                                     // the boss in his deckchair, and an arrow over the thing to use next
    M m{gfx, Xf::T(practice.boss) * Xf::RY(PI_F - 0.5f)};
    for (float x : {-0.75f, 0.75f}) { m.box(x, 0.45f, 0.3f, 0.1f, 0.1f, 2.2f, C(190, 130, 70)); m.box(x, 1.0f, -0.75f, 0.1f, 1.5f, 0.1f, C(190, 130, 70), 0, -0.5f); m.box(x, 0.22f, 1.1f, 0.1f, 0.45f, 0.1f, C(190, 130, 70)); m.box(x, 0.22f, -0.5f, 0.1f, 0.45f, 0.1f, C(190, 130, 70)); }
    for (int i = 0; i < 5; i++) m.box(-0.56f + i * 0.28f, 0.5f, 0.4f, 0.28f, 0.06f, 1.9f, i % 2 ? C(250, 250, 245) : C(235, 80, 90));
    for (int i = 0; i < 5; i++) m.box(-0.56f + i * 0.28f, 1.05f, -0.78f, 0.28f, 1.45f, 0.06f, i % 2 ? C(250, 250, 245) : C(235, 80, 90), 0, -0.5f);
    const bool up = practice.awake > 0; Look look = lookForCaller(Caller::Boss, nullptr); const Rig& rig = rigFor(gfx, look); Pose P;
    const float hop = up ? std::max(0.f, std::sin((2.5f - practice.awake) * 7.f)) * std::max(0.f, practice.awake - 1.6f) : 0.f;
    P.root = m.base * Xf::T(0, 0.12f + hop, -0.1f); P.hat = Hat::Hard; P.hatCol = C(255, 205, 40); P.hatPop = 1;
    P.lean = up ? 0.1f : -0.42f + std::sin(timeS * 1.8f) * 0.03f; P.arms = up ? Arms::Flail : Arms::Hang; P.armPh = timeS * 10.f; P.blink = up ? 0.f : 1.f;
    P.mouth = up ? 0.9f : 0.25f + 0.25f * std::sin(timeS * 1.8f); P.hasLook = true; P.lookWorld = up ? c.cam : practice.boss + V3{0, 0, -5}; P.roll = up ? 0.f : 0.12f;
    CharAnim& a = previewAnim[7]; updateAnim(a, P, practice.boss, 1.f / 60.f, rig); drawBean(gfx, look, P, a, timeS);
    for (int i = 0; i < 2; i++) {
      if (practice.p[i].away) continue;
      const Practice::Hint h = practice.hint(game, i); if (!h.hasAt) continue;
      const float b = std::fabs(std::sin(timeS * 4.f)) * 0.4f;
      gfx.add(P_CONE, Xf::T(h.at.x, 2.6f + b, h.at.z) * Xf::RX(PI_F) * Xf::S(0.9f, 1.1f, 0.9f), GLOW, Mode::Lit, exOf(0, MAT_EMIT));
    }
  };
}

void App::practiceFrame(float dt) {
  for (int i = 0; i < 2; i++) {
    const Player& p = game.pl[i]; if (!p.joined || practice.p[i].away) continue;
    Device* d = input.find(p.dev); const bool gone = !d || !d->connected;
    const bool skip = !gone && !scriptIn && nav(*d, dt).start && screenT > 0.4f;        // not the START that led here
    if (gone || skip || IsKeyPressed(KEY_ESCAPE)) { practice.leave(i); audio.play(Sfx::UiSelect); }   // START skips; a pad that is gone doesn't hold anybody up
  }
  stepSim(dt);
  scene->consume(game, game.events); presentEvents(dt); scene->update(game, dt); game.events.clear();
  audioFrame(dt);
  BeginDrawing(); ClearBackground(INK); drawPlay(dt); EndDrawing();
  if (!practice.over) return;
  practiceOn = false; scene->extra = nullptr; audio.setEngine(false, 0, 0); gameLive = false;
  bool gone = false; for (const Slot& s : slot) if (s.joined && !s.buddy) { Device* d = input.find(s.dev); gone |= !d || !d->connected; }
  if (gone) { slot[0] = slot[1] = Slot{}; for (int i = 0; i < 2; i++) { slot[i].ch = cfg.lastChar[i]; slot[i].col = cfg.lastCol[i]; slot[i].kid = cfg.kid[i]; } buddyMode = false; }   // join again with another pad
  changeScreen(gone ? Screen::Join : Screen::Garage);
}

// ---------------------------------------------------------------- drawing
static void keyCap(float cx, float cy, float w, float h, const std::string& s, Color c, bool on, float glow, int arrow = -1) {
  if (glow > 0) DrawRectangleRounded(Rectangle{cx - w / 2 - 7 * glow, cy - h / 2 - 7 * glow, w + 14 * glow, h + 14 * glow}, 0.35f, 6, GLOW);
  DrawRectangleRounded(Rectangle{cx - w / 2 - 3, cy - h / 2 - 3, w + 6, h + 9}, 0.3f, 6, INK);
  const float y = cy + (on ? 4.f : 0.f); const Color f = on ? WHITE : c, ink = on ? INK : (c.r + c.g > 400 ? C(60, 40, 0) : WHITE);
  DrawRectangleRounded(Rectangle{cx - w / 2, y - h / 2, w, h}, 0.3f, 6, f);
  if (arrow >= 0) { const float a = arrow == 0 ? -1.5708f : arrow == 1 ? 1.5708f : arrow == 2 ? 3.1416f : 0.f, r = h * 0.3f; DrawPoly(Vector2{cx, y}, 3, r, a * 57.2958f, ink); }
  else { float fs = std::min(h * 0.72f, (w - 6) / std::max(1.f, ui::textWidth(s, 1.f))); ui::text(s, cx, y - fs * 0.5f, fs, ink, ui::Center, NONE); }
}

static Color btnColor(Btn b) { return b == Btn::A ? C(50, 110, 235) : b == Btn::B ? C(40, 170, 80) : b == Btn::START ? C(225, 55, 55) : b == Btn::Z || b == Btn::L || b == Btn::R ? C(110, 110, 128) : C(250, 205, 40); }

// the button as this player knows it: an N64 button, or the key
static void glyph(const Device* d, Btn b, float x, float y, float r, bool on, float glow) {
  if (d && d->keyboard) {
    if (b == Btn::COUNT) { for (int k = 0; k < 4; k++) keyCap(x + (k == 2 ? -1 : k == 3 ? 1 : 0) * r * 0.78f, y + (k == 0 ? -0.4f : 0.4f) * r, r * 0.68f, r * 0.66f, keyLabel(d->id, k), C(70, 64, 110), on, k ? 0 : glow * 0.4f, d->id == DEV_KB1 ? k : -1); return; }
    const std::string s = keyLabel(d->id, 4 + (int)b); keyCap(x, y, s.size() > 1 ? r * 2.3f : r * 1.6f, r * 1.4f, s, btnColor(b), on, glow); return;
  }
  if (glow > 0) DrawCircleV(Vector2{x, y}, r + 10 * glow, GLOW);
  if (b == Btn::COUNT) {
    DrawCircleV(Vector2{x, y}, r, INK); DrawCircleV(Vector2{x, y}, r * 0.9f, C(70, 70, 85)); DrawCircleV(Vector2{x, y}, r * 0.5f, on ? WHITE : C(205, 205, 220));
    for (int k = 0; k < 4; k++) { float a = k * 1.5708f; DrawPoly(Vector2{x + std::cos(a) * r * 0.72f, y + std::sin(a) * r * 0.72f}, 3, r * 0.18f, a * 57.2958f, GLOW); }
    return;
  }
  ui::buttonIcon(b, x, y, r);
  if (on) DrawCircleV(Vector2{x, y}, r, C(255, 255, 255, 190));
}

static void cmdIcon(PCmd c, float x, float y, float r, Color k) {
  static const Ico ic[PCMDS] = {Ico::None, Ico::Hand, Ico::Feed, Ico::Throw, Ico::Dive, Ico::Spray, Ico::Horn, Ico::Door, Ico::None, Ico::None, Ico::Crush, Ico::Arm, Ico::Horn};
  if (c == PCmd::Move) { for (int i = 0; i < 2; i++) { DrawEllipse((int)(x + (i ? r * 0.4f : -r * 0.4f)), (int)(y + (i ? -r * 0.3f : r * 0.25f)), r * 0.28f, r * 0.48f, k); DrawCircleV(Vector2{x + (i ? r * 0.4f : -r * 0.4f), y + (i ? r * 0.35f : r * 0.9f)}, r * 0.22f, k); } }   // footprints
  else if (c == PCmd::Gas) { for (int i = 0; i < 2; i++) DrawPoly(Vector2{x - r * 0.35f + i * r * 0.75f, y}, 3, r * 0.75f, 0, C(40, 170, 80)); }
  else if (c == PCmd::Brake) { DrawPoly(Vector2{x, y}, 8, r, 22.5f, C(225, 55, 55)); DrawRectangleRounded(Rectangle{x - r * 0.6f, y - r * 0.18f, r * 1.2f, r * 0.36f}, 0.4f, 4, WHITE); }
  else ui::pictogram(ic[(int)c], x, y, r, k);
}

// the whole pad: whatever is pressed lights up, read through the player's saved mapping
static void padDrawing(const Device* d, const PadFrame& f, const Practice::Hint& h, float pulse, float x, float y, float u) {
  auto on = [&](Btn b) { return b == Btn::COUNT ? std::hypot(f.sx, f.sy) > 0.3f : btnOf(f, b); };
  auto gl = [&](Btn b) { return (b == Btn::COUNT ? h.stick : h.press && h.btn == b) ? pulse : 0.f; };
  auto put = [&](Btn b, float bx, float by, float r) { glyph(d, b, x + bx * u, y + by * u, r * u, on(b), gl(b)); };
  if (d && d->keyboard) {
    DrawRectangleRounded(Rectangle{x - 250 * u, y - 112 * u, 500 * u, 236 * u}, 0.15f, 8, C(20, 15, 40, 190));
    const bool wasd = d->id == DEV_KB0; const float sx = wasd ? -150.f : 150.f;
    const bool dir[4] = {f.sy > 0.3f, f.sy < -0.3f, f.sx < -0.3f, f.sx > 0.3f};
    for (int k = 0; k < 4; k++) keyCap(x + (sx + (k == 2 ? -56 : k == 3 ? 56 : 0)) * u, y + (k == 0 ? -22 : 32) * u, 48 * u, 46 * u, keyLabel(d->id, k), C(70, 64, 110), dir[k], h.stick ? pulse * 0.7f : 0, wasd ? -1 : k);
    const float o = wasd ? 70.f : -140.f;
    put(Btn::L, o - 72, -74, 28); put(Btn::CU, o, -74, 28); put(Btn::R, o + 72, -74, 28);
    put(Btn::CL, o - 72, -14, 28); put(Btn::A, o, -14, 32); put(Btn::CR, o + 72, -14, 28);
    put(Btn::Z, o - 72, 52, 28); put(Btn::B, o + 8, 52, 32); put(Btn::CD, o + 80, 52, 28);
    return;
  }
  const Color body = C(168, 168, 182), edge = INK;
  for (int p = 0; p < 2; p++) {
    const float g = p ? 0 : 5 * u; const Color c = p ? body : edge;
    for (float gx : {-200.f, -40.f, 120.f}) DrawRectangleRounded(Rectangle{x + gx * u - g, y - 70 * u - g, 80 * u + 2 * g, 200 * u + 2 * g}, 0.6f, 8, c);
    DrawRectangleRounded(Rectangle{x - 205 * u - g, y - 90 * u - g, 410 * u + 2 * g, 130 * u + 2 * g}, 0.6f, 8, c);
  }
  put(Btn::L, -150, -98, 24); put(Btn::R, 150, -98, 24); put(Btn::START, 0, -52, 17);
  put(Btn::B, 62, -26, 22); put(Btn::A, 96, 8, 24);
  put(Btn::CU, 158, -56, 15); put(Btn::CD, 158, -4, 15); put(Btn::CL, 132, -30, 15); put(Btn::CR, 184, -30, 15);
  put(Btn::Z, 0, 132, 24);
  if (gl(Btn::COUNT) > 0) DrawCircleV(Vector2{x, y + 52 * u}, (44 + 12 * pulse) * u, GLOW);
  DrawCircleV(Vector2{x, y + 52 * u}, 44 * u, INK); DrawCircleV(Vector2{x, y + 52 * u}, 39 * u, C(70, 70, 85));
  DrawCircleV(Vector2{x + f.sx * 20 * u, y + (52 - f.sy * 20) * u}, 25 * u, on(Btn::COUNT) ? WHITE : C(205, 205, 220));
}

void App::drawPractice(const Rectangle* rv, int n, const int* who) {
  for (int v = 0; v < n; v++) {
    const Rectangle r = rv[v]; const int i = who[v]; const Practice::P& P = practice.p[i]; const Player& pl = game.pl[i];
    const Device* d = input.find(pl.dev); const float u = std::min(r.width / 954.f, std::min(r.height, (float)H) / 1080.f) * (r.height < H * 0.7f ? 1.5f : 1.f);
    const Practice::Hint h = practice.hint(game, i); const bool wait = P.idle < Practice::PATIENCE || P.away || P.step(P.truck);
    const float pulse = wait ? 0.f : 0.55f + 0.45f * std::sin(timeS * 8.f);
    BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
    // commands of this step
    const int a = P.truck ? PFOOT : 0, e = P.truck ? PCMDS : PFOOT; const float cw = 124 * u, gap = 8 * u, ch = 222 * u, x0 = r.x + (r.width - (e - a) * (cw + gap) + gap) / 2;
    for (int k = a; k < e; k++) {
      const PCmd c = (PCmd)k; const bool done = P.away || P.has(c), next = !done && !wait && h.cmd == c; const Btn b = practiceBtn(c);
      const bool on = b == Btn::COUNT ? std::hypot(pl.in.sx, pl.in.sy) > 0.3f : btnOf(pl.in, b); const float grow = next ? pulse * 6 * u : 0, x = x0 + (k - a) * (cw + gap), y = r.y + 18 * u;
      DrawRectangleRounded(Rectangle{x - 4 - grow, y - 4 - grow, cw + 8 + 2 * grow, ch + 8 + 2 * grow}, 0.22f, 8, next ? GLOW : INK);
      DrawRectangleRounded(Rectangle{x, y, cw, ch}, 0.2f, 8, done ? C(150, 235, 165) : on ? C(255, 240, 170) : C(255, 248, 225));
      cmdIcon(c, x + cw / 2, y + 56 * u, 40 * u, C(70, 45, 115));
      glyph(d, b, x + cw / 2, y + 142 * u, 30 * u, on && !done, 0);
      static const char* word[PCMDS] = {"WALK", "GRAB", "FEED", "THROW", "DIVE", "SPRAY", "HONK", "GET IN", "GO", "STOP", "CRUNCH", "LIFT", "HONK"};
      ui::text(word[k], x + cw / 2, y + 180 * u, 30 * u, C(70, 45, 115), ui::Center, NONE);
      if (done) { const float cx = x + cw - 26 * u, cy = y + 26 * u; DrawCircleV(Vector2{cx, cy}, 27 * u, INK); DrawCircleV(Vector2{cx, cy}, 23 * u, C(40, 170, 80)); DrawLineEx(Vector2{cx - 12 * u, cy}, Vector2{cx - 3 * u, cy + 10 * u}, 7 * u, WHITE); DrawLineEx(Vector2{cx - 4 * u, cy + 10 * u}, Vector2{cx + 12 * u, cy - 10 * u}, 7 * u, WHITE); }
    }
    padDrawing(d, pl.in, h, pulse, r.x + (v == 0 ? 270 * u : r.width - 270 * u), r.y + r.height - 205 * u, u);
    // START = on to the game
    const float sx = v == 0 ? r.x + r.width - 110 * u : r.x + 110 * u, sy = r.y + r.height - 60 * u;
    if (!P.away) { glyph(d, Btn::START, sx - 20 * u, sy, 26 * u, pl.in.start, 0); for (int k = 0; k < 2; k++) DrawPoly(Vector2{sx + (48 + k * 22) * u, sy}, 3, 18 * u, 0, WHITE); }
    EndScissorMode();
  }
}

}  // namespace cc
