// Everything the app shows about the phone: the QR screen, ringing, the full-screen call, the decision splash.
#include "app/app.hpp"
#include "render/phone_fx.hpp"
#include "rlgl.h"
#include <cstdio>
#include <cstdlib>

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK{20, 15, 40, 255}, NONE{0, 0, 0, 0};
static float U(int H) { return H / 1080.f; }

// what our own lettering can show: ASCII. Everything else becomes something close, or goes.
static std::string lettering(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size();) {
    int n = 0; int cp = GetCodepointNext(s.c_str() + i, &n); if (n < 1) n = 1;
    if (cp >= 32 && cp < 127) o += (char)cp;
    else if (cp == 0x2013 || cp == 0x2014) o += '-';
    else if (cp == 0x2018 || cp == 0x2019) o += '\'';
    else if (cp >= 0x201C && cp <= 0x201E) o += '"';
    else if (cp == 0x2026) o += "...";
    else if (cp >= 0xE8 && cp <= 0xEB) o += 'e';
    else if (cp >= 0xE0 && cp <= 0xE5) o += 'a';
    i += n;
  }
  return o;
}

static std::vector<std::string> wrap(const std::string& s, float size, float width) {
  std::vector<std::string> out; std::string line, w;
  auto put = [&] { if (w.empty()) return; std::string t = line.empty() ? w : line + " " + w; if (!line.empty() && ui::textWidth(t, size) > width) { out.push_back(line); line = w; } else line = t; w.clear(); };
  for (char ch : s) { if (ch == ' ') { put(); continue; } if (!w.empty() && ui::textWidth(w + ch, size) > width) put(); w += ch; }   // a word that is too long is cut
  put(); if (!line.empty()) out.push_back(line);
  return out;
}

// text that shrinks until it fits
static void fitText(const std::string& s, float x, float y, float size, float maxW, Color c, ui::Align a, Color outline = NONE, float ow = 0) {
  float w = ui::textWidth(s, size); float k = w > maxW ? maxW / w : 1.f;
  ui::text(s, x, y + size * (1.f - k) * 0.5f, size * k, c, a, outline, ow * k);
}

// ---------------------------------------------------------------- plumbing
void App::phoneStart() {
  if (desk.stopping()) return;                   // phoneFrame tries again as soon as the old one has gone
  if (args.phoneFake) { FakeCfg fc; fc.seed = args.seed; fc.automatic = args.bots; fc.connected = args.bots; desk.startFake(fc); }
  else desk.startReal();
}

void App::phoneOpen(int next) {
  phoneNext = next; phoneAsked = true; cfg.phoneOn = true;
  changeScreen(Screen::Phone);
  if (!desk.running()) phoneStart();
}

void App::phoneTick(float dt) {
  if (FakeLink* f = desk.fake(); f && !f->cfg.automatic && args.outDir.empty()) {
    if (IsKeyPressed(KEY_P)) f->pressPhone();
    for (int i = 0; i < 3; i++) if (IsKeyPressed(KEY_ONE + i)) f->pressOption(i);
    for (int i = 0; i < GADGET_COUNT; i++) if (IsKeyPressed(KEY_FOUR + i)) f->pressGadget(gadgetDef((Gadget)i).id);
  }
  if (args.bots && args.phoneFake && !desk.running() && args.scene.rfind("phone", 0) != 0) phoneStart();
  bool live = screen == Screen::Play && gameLive && !practiceOn;
  desk.hold = paused; desk.update(live ? &game : nullptr, dt);
  audio.setHush(live && desk.lineOpen()); audio.setDuck(live && desk.phase == PhonePhase::Ringing);
  if (!live) { phonePhaseSeen = desk.phase; return; }
  if (desk.frozen() && paused && !disconnectedPause) paused = false;   // picked up while the game was paused
  if (desk.phase != phonePhaseSeen) {
    switch (desk.phase) {
      case PhonePhase::In: callAnim = CharAnim{}; break;
      case PhonePhase::Splash: audio.play(Sfx::Fanfare, 0.9f, 1.1f); audio.play(Sfx::Cheer, 0.6f); break;
      default: break;
    }
    phonePhaseSeen = desk.phase;
  }
}

// ---------------------------------------------------------------- the QR screen
struct PhoneTexts { const char *title, *scan, *accept, *acceptSub, *tap, *same, *ready, *readySub, *loading, *lost, *skip, *play, *again, *back, *wait; };
static const PhoneTexts T{"GET YOUR PHONE!", "Scan this with a phone", "Grumpy warning? That's us!", "Tap \"Details\" or \"Advanced\", then \"Visit\"", "Tap the green phone on it", "Phone and computer: same Wi-Fi",
    "THE LINE IS OPEN!", "Keep it close. Somebody will call you.", "The voices are warming up...", "Looking for your phone...", "PLAY WITHOUT PHONE", "LET'S GO!", "TRY AGAIN", "BACK", "You can start playing. It rings when it's ready."};

static std::string phoneError(const std::string& code) {
  if (code == "python") return "I need the internet once to build the telephone. (Or Python is missing.)";
  if (code == "disk" || code == "disk_full" || code == "no_space") return "The computer is too full. The voices need more room.";
  if (code == "port") return "All telephone lines are busy. Close the other game.";
  if (code == "no_network") return "No Wi-Fi here. The phone can't find us.";
  if (code == "missing") return "The telephone was left at home. The game works fine without it.";
  if (code == "slow") return "The telephone is still asleep. Try again later.";
  return "The telephone fell into the truck. The game works fine without it.";
}

static void drawQr(const std::vector<std::string>& qr, Rectangle card) {
  int n = (int)qr.size(); if (n <= 0) return;
  int cell = std::max(1, (int)(card.width / (n + 8)));        // whole pixels and the quiet zone of four modules, so every camera reads it
  int x0 = (int)(card.x + (card.width - cell * n) * 0.5f), y0 = (int)(card.y + (card.height - cell * n) * 0.5f);
  for (int y = 0; y < n; y++) for (int x = 0; x < n;) { if (qr[y][x] != '1') { x++; continue; } int e = x; while (e < n && qr[y][e] == '1') e++; DrawRectangle(x0 + x * cell, y0 + y * cell, (e - x) * cell, cell, BLACK); x = e; }
}

static void phoneShape(float cx, float cy, float h, Color body, Color screen) {
  float w = h * 0.54f;
  DrawRectangleRounded(Rectangle{cx - w / 2, cy - h / 2, w, h}, 0.22f, 8, INK); DrawRectangleRounded(Rectangle{cx - w / 2 + h * 0.035f, cy - h / 2 + h * 0.035f, w - h * 0.07f, h - h * 0.07f}, 0.2f, 8, body);
  DrawRectangleRounded(Rectangle{cx - w / 2 + h * 0.075f, cy - h / 2 + h * 0.12f, w - h * 0.15f, h * 0.76f}, 0.1f, 8, screen); DrawRectangleRounded(Rectangle{cx - h * 0.07f, cy - h / 2 + h * 0.065f, h * 0.14f, h * 0.025f}, 1.f, 6, INK);
}

// a key on a keyboard, for the pretend phone
static void keyCap(const char* k, float cx, float cy, float h, float press) {
  float d = h * 0.13f, y = cy + press * d * 0.8f;
  DrawRectangleRounded(Rectangle{cx - h * 0.54f, cy - h * 0.54f, h * 1.08f, h * 1.08f + d}, 0.28f, 8, INK);
  DrawRectangleRounded(Rectangle{cx - h * 0.5f, cy - h * 0.4f, h, h * 0.9f + d}, 0.26f, 8, C(225, 165, 30));
  DrawRectangleRounded(Rectangle{cx - h * 0.5f, y - h * 0.5f, h, h}, 0.26f, 8, C(255, 220, 60));
  ui::text(k, cx, y - h * 0.4f, h * 0.8f, INK, ui::Center, NONE);
}

void App::phoneFrame(float dt) {
  audio.setMusic((int)MusicKind::Menu, 1.f);
  if (!desk.running() && desk.error.empty()) phoneStart();
  bool bad = !desk.error.empty() && !desk.ready;
  bool leave = false, back = false, retry = false;
  if (!bad) menuSel = 0;
  for (Device& d : input.devices()) {
    if (!d.connected) continue;
    Nav n = nav(d, dt); sillyPress(n, V3{}); if (d.id == DEV_KB0) mouseRows(n, menuSel);
    if (bad && (n.left || n.right || n.up || n.down)) { menuSel ^= 1; audio.play(Sfx::UiMove); }
    if ((n.a || n.start) && screenT > 0.25f) { if (bad && menuSel == 1) retry = true; else leave = true; }
    if (n.b && screenT > 0.25f) back = true;
  }
  if (retry) { audio.play(Sfx::UiSelect); desk.stop(); phoneStart(); }
  if (leave || back) {
    audio.play(Sfx::UiSelect);
    if (phoneNext == 1 && !back) { saveCfg(); startShift(shiftPick); return; }
    if (phoneNext == 1) phoneAsked = false;
    changeScreen(phoneNext == 1 ? Screen::Garage : Screen::Title);
    return;
  }
  float u = U(H), t = timeS;
  BeginDrawing(); ClearBackground(BLACK);
  scene->applyMood(1);
  Color a1 = desk.ready ? C(60, 190, 120) : C(110, 80, 200), a2 = desk.ready ? C(140, 235, 150) : C(190, 130, 235);
  drawStageBackdrop([&](DrawCtx& c) {
    // three of the gang on their own silly telephones
    static CharAnim an[3]; static const Caller who[3] = {Caller::Grandma, Caller::Raccoon, Caller::Griller};
    for (int i = 0; i < 3; i++) {
      Look l = lookForCaller(who[i], nullptr); Pose P; P.root = Xf::T(5.12f + i * 0.72f, i == 1 ? -0.1f : 0.f, (i == 1 ? 0.6f : 0.f)) * Xf::RY(-0.5f + i * 0.12f);
      P.phone = 1.f; P.phoneKind = phoneKindFor(who[i]); P.phoneCol = C(235, 70, 90); P.arms = desk.ready ? Arms::Up : Arms::Hang; P.roll = std::sin(t * 2.f + i) * 0.06f; P.mouth = std::max(0.f, std::sin(t * 9.f + i * 2.f)) * (std::sin(t * 1.3f + i * 2.1f) > 0 ? 0.6f : 0.f); P.hasLook = true; P.lookWorld = V3{2.f, 1.5f, 8.f};
      if (desk.ready) { P.legAmp = 0.8f; P.legPh = t * 10.f + i; P.mouth = 0.5f; }
      const Rig& rig = rigFor(gfx, l); updateAnim(an[i], P, P.root.t, dt, rig); drawBean(gfx, l, P, an[i], t);
    }
    gfx.add(P_CYL, Xf::T(5.6f, -0.35f, 0.2f) * Xf::S(6.f, 0.7f, 4.f), a1, Mode::Toon);
  }, a1, a2, V3{2.4f, 2.0f, 8.6f}, V3{2.75f, 1.35f, 0.f}, 30.f, [&](int tw, int th) { ui::sunburst(tw * 0.28f, th * 0.58f, std::max(tw, th) * 1.6f, 22, t * 0.08f, C(255, 255, 255, 34), C(255, 255, 255, 0)); });
  ui::halftone(Rectangle{0, 0, 520 * u, 420 * u}, C(255, 255, 255, 60), 22 * u, t, 0);
  const bool pretend = desk.fake() != nullptr;       // --phone-fake: nothing here may look like something to scan
  ui::logoText(desk.ready ? T.ready : (pretend ? "PRETEND PHONE" : T.title), W / 2.f, 22 * u, 112 * u, C(255, 220, 50), INK, t, screenT * 1.5f);
  // left: the code (or a happy phone once the line is open)
  float q = 640 * u, qx = 70 * u, qy = 190 * u;
  DrawRectangleRounded(Rectangle{qx + 12 * u, qy + 14 * u, q, q}, 0.06f, 8, C(20, 15, 40, 130));
  DrawRectangleRounded(Rectangle{qx - 8 * u, qy - 8 * u, q + 16 * u, q + 16 * u}, 0.07f, 8, INK); DrawRectangleRounded(Rectangle{qx, qy, q, q}, 0.05f, 8, WHITE);
  if (desk.ready) {
    float k = 1.f + std::sin(t * 5.f) * 0.03f; phoneShape(qx + q / 2, qy + q * 0.5f, q * 0.84f * k, C(70, 210, 120), C(235, 255, 240));
    ui::icon(ui::Icon::Phone, qx + q / 2, qy + q * 0.44f, q * 0.14f, C(60, 200, 110), t); for (int i = 0; i < 3; i++) { float a = std::fmod(t * 0.8f + i / 3.f, 1.f); DrawRing(Vector2{qx + q / 2, qy + q * 0.44f}, q * (0.17f + a * 0.13f), q * (0.18f + a * 0.13f), 0, 360, 48, C(60, 200, 110, (int)((1 - a) * 200))); }
    ui::text("OK!", qx + q / 2, qy + q * 0.64f, 90 * u, C(60, 200, 110), ui::Center, NONE);
  } else if (pretend && !bad) {
    keyCap("P", qx + q / 2, qy + q * 0.41f, q * 0.46f, std::fmod(t, 1.2f) < 0.25f ? 1.f : 0.f);
    ui::text("Pretend phone:", qx + q / 2, qy + q * 0.74f, 56 * u, C(60, 35, 90), ui::Center, NONE); ui::text(desk.connected ? "connecting..." : "press P", qx + q / 2, qy + q * 0.84f, 56 * u, C(60, 35, 90), ui::Center, NONE);
  } else if (!desk.qr.empty() && !bad) drawQr(desk.qr, Rectangle{qx, qy, q, q});
  else {
    float k = bad ? 0.12f : std::sin(t * 3.f) * 0.14f; rlPushMatrix(); rlTranslatef(qx + q / 2, qy + q / 2, 0); rlRotatef(k * 57.f, 0, 0, 1); phoneShape(0, 0, q * 0.6f, bad ? C(190, 190, 205) : C(255, 205, 60), C(235, 238, 250));
    for (int s = -1; s <= 1; s += 2) { if (bad) { DrawLineEx(Vector2{s * q * 0.07f - q * 0.03f, -q * 0.08f}, Vector2{s * q * 0.07f + q * 0.03f, -q * 0.02f}, 7 * u, INK); DrawLineEx(Vector2{s * q * 0.07f + q * 0.03f, -q * 0.08f}, Vector2{s * q * 0.07f - q * 0.03f, -q * 0.02f}, 7 * u, INK); } else DrawEllipse((int)(s * q * 0.07f), (int)(-q * 0.05f), q * 0.03f, q * 0.012f, INK); }
    DrawRing(Vector2{0, bad ? q * 0.12f : q * 0.04f}, q * 0.05f, q * 0.062f, bad ? 180.f : 0.f, bad ? 360.f : 180.f, 20, INK); rlPopMatrix();
    if (!bad) for (int i = 0; i < 3; i++) { float zz = std::fmod(t * 0.5f + i / 3.f, 1.f); ui::text("z", qx + q * (0.66f + zz * 0.14f), qy + q * (0.3f - zz * 0.2f), (40 + 40 * zz) * u, C(120, 100, 190, (int)(255 * (1 - zz))), ui::Center, NONE); }
  }
  // right: three pictures, the current one jumps
  float sx = 770 * u, sw = 660 * u, sh = 150 * u, sy = 190 * u;
  if (pretend && !bad) {
    static const char* const what[] = {"connects the phone", "picks up when it rings", "hangs up", "choose an answer"};
    for (int i = 0; i < 4; i++) {
      float h = 118 * u; Rectangle r{sx, sy + i * (h + 16 * u), sw, h}; bool on = i == (desk.connected ? 1 : 0);
      DrawRectangleRounded(Rectangle{r.x - 5 * u, r.y - 5 * u, r.width + 10 * u, r.height + 10 * u}, 0.27f, 8, INK); DrawRectangleRounded(r, 0.25f, 8, on ? C(255, 242, 170) : C(255, 248, 225));
      if (i < 3) keyCap("P", r.x + 105 * u, r.y + h * 0.46f, 66 * u, 0); else for (int k = 0; k < 3; k++) keyCap(k == 0 ? "1" : (k == 1 ? "2" : "3"), r.x + (45 + 60 * k) * u, r.y + h * 0.46f, 50 * u, 0);
      fitText(what[i], r.x + 215 * u, r.y + h * 0.5f - 22 * u, 44 * u, sw - 240 * u, C(60, 35, 90), ui::Left);
    }
  } else if (bad) {
    ui::ticket(Rectangle{sx, sy + 30 * u, sw, 330 * u}, C(255, 248, 225), 0.004f);
    float yy = sy + 80 * u; for (const std::string& l : wrap(phoneError(desk.error), 40 * u, sw - 80 * u)) { ui::text(l, sx + sw / 2, yy, 40 * u, C(110, 50, 110), ui::Center, NONE); yy += 54 * u; }
  } else if (desk.ready) {
    ui::ticket(Rectangle{sx, sy + 60 * u, sw, 220 * u}, C(255, 248, 225), 0.004f); float yy = sy + 108 * u;
    for (const std::string& l : wrap(T.readySub, 48 * u, sw - 80 * u)) { ui::text(l, sx + sw / 2, yy, 48 * u, C(60, 120, 80), ui::Center, NONE); yy += 60 * u; }
  } else for (int i = 0; i < 3; i++) {
    int cur = desk.connected ? 2 : (int)std::fmod(screenT / 2.2f, 2.f); bool on = i == cur; float pop = on ? 1.f + 0.015f * std::sin(t * 7.f) : 1.f;
    Rectangle r{sx - (pop - 1) * sw / 2, sy + i * (sh + 16 * u), sw * pop, sh};
    DrawRectangleRounded(Rectangle{r.x + 7 * u, r.y + 9 * u, r.width, r.height}, 0.25f, 8, C(20, 15, 40, 120)); DrawRectangleRounded(Rectangle{r.x - 5 * u, r.y - 5 * u, r.width + 10 * u, r.height + 10 * u}, 0.27f, 8, INK);
    DrawRectangleRounded(r, 0.25f, 8, on ? C(255, 226, 80) : C(255, 248, 225));
    float px = r.x + 90 * u, py = r.y + sh / 2; bool done = desk.connected && i < 2;
    if (i == 0) { phoneShape(px, py, 124 * u, C(90, 170, 250), WHITE); float b = 17 * u; for (int k = 0; k < 4; k++) { float x = px + ((k & 1) ? 1 : -1) * b, y = py + ((k & 2) ? 1 : -1) * b; if (k < 3) { DrawRectangle((int)(x - 11 * u), (int)(y - 11 * u), (int)(22 * u), (int)(22 * u), INK); DrawRectangle((int)(x - 6 * u), (int)(y - 6 * u), (int)(12 * u), (int)(12 * u), WHITE); DrawRectangle((int)(x - 3 * u), (int)(y - 3 * u), (int)(6 * u), (int)(6 * u), INK); } else DrawRectangle((int)(x - 8 * u), (int)(y - 8 * u), (int)(12 * u), (int)(12 * u), INK); }
      float l = py + std::sin(t * 4.f) * 32 * u; DrawRectangle((int)(px - 26 * u), (int)l, (int)(52 * u), (int)(4 * u), C(255, 60, 80)); }
    if (i == 1) { phoneShape(px, py, 124 * u, C(255, 150, 60), WHITE); DrawTriangle(Vector2{px, py - 30 * u}, Vector2{px - 24 * u, py + 10 * u}, Vector2{px + 24 * u, py + 10 * u}, C(255, 190, 40)); ui::text("!", px - 2 * u, py - 22 * u, 34 * u, INK, ui::Center, NONE); DrawRectangleRounded(Rectangle{px - 20 * u, py + 20 * u, 40 * u, 14 * u}, 0.5f, 6, C(60, 200, 110)); }
    if (i == 2) { phoneShape(px, py, 124 * u, C(70, 210, 120), WHITE); DrawCircle((int)px, (int)(py + 4 * u), (20 + 3 * std::sin(t * 8.f)) * u, C(60, 200, 110)); ui::icon(ui::Icon::Phone, px, py + 4 * u, 13 * u, WHITE, t); }
    DrawCircle((int)(r.x + 20 * u), (int)(r.y + 22 * u), 24 * u, INK); DrawCircle((int)(r.x + 20 * u), (int)(r.y + 22 * u), 20 * u, done ? C(60, 200, 110) : C(255, 110, 140)); ui::text(std::to_string(i + 1), r.x + 19 * u, r.y + 6 * u, 30 * u, WHITE, ui::Center, NONE);
    float tx = r.x + 165 * u, tw = sw - 190 * u; const char* s = i == 0 ? T.scan : (i == 1 ? T.accept : T.tap), *sub = i == 0 ? T.same : (i == 1 ? T.acceptSub : "");
    fitText(s, tx, r.y + (*sub ? 32 : 50) * u, 44 * u, tw, C(60, 35, 90), ui::Left); if (*sub) fitText(sub, tx, r.y + 88 * u, 30 * u, tw, C(130, 95, 150), ui::Left);
  }
  // progress, honest and live
  if (!bad && desk.connected && !desk.ready) {
    Rectangle b{sx, sy + (pretend ? 548 * u : 3 * (sh + 16 * u) + 22 * u), sw, 44 * u}; float f = desk.overall;
    ui::bar(b, f, C(90, 215, 120)); char p[32]; std::snprintf(p, sizeof p, "%d%%", (int)(f * 100)); ui::text(p, b.x + b.width / 2, b.y + 4 * u, 34 * u, WHITE, ui::Center, INK, 3 * u);
    fitText(T.loading, sx, b.y + 52 * u, 32 * u, sw, WHITE, ui::Left, INK, 3 * u);
  } else if (!bad && !desk.connected && !pretend) fitText(T.lost, sx, sy + 3 * (sh + 16 * u) + 22 * u, 34 * u, sw, WHITE, ui::Left, INK, 3 * u);
  // the way out is always there
  float bw = 620 * u, bh = 92 * u, by = H - 172 * u; std::string main = desk.ready ? T.play : (desk.connected ? T.play : (phoneNext == 1 ? T.skip : T.back));
  if (bad) { menuRow(0, Rectangle{W / 2.f - bw - 14 * u, by, bw, bh}, phoneNext == 1 ? T.skip : T.back, "", menuSel == 0, false, phoneNext == 1 ? ui::Icon::Flag : ui::Icon::Back); menuRow(1, Rectangle{W / 2.f + 14 * u, by, bw, bh}, T.again, "", menuSel == 1, false, ui::Icon::Again); }
  else menuRow(0, Rectangle{W / 2.f - bw / 2, by, bw, bh}, main, "", true, false, desk.ready || desk.connected || phoneNext == 1 ? ui::Icon::Flag : ui::Icon::Back);
  if (!bad && desk.connected && !desk.ready) fitText(T.wait, W / 2.f, by - 44 * u, 28 * u, W * 0.9f, WHITE, ui::Center, INK, 3 * u);
  if (bad) hintBar({{Tip::Side, "CHOOSE"}, {Tip::OK, "OK"}, {Tip::Back, "BACK"}}); else hintBar({{Tip::OK, "OK"}, {Tip::Back, "BACK"}});
  endDrawing();
}

// ---------------------------------------------------------------- the call
void App::drawCallScene(float dt) {
  float u = U(H), t = timeS;
  const Situation& S = situation(desk.sit); Color cc = callerColor(desk.caller);
  Color top = ui::shade(cc, 0.62f), bot = ui::shade(cc, 1.15f);
  CallShot shot{desk.caller, desk.sit, desk.phaseT, desk.mouth, desk.lookT, t, 0.f, &game};
  viewTarget(0, W, H);
  Camera3D cam = callCamera(shot, (float)W / H);
  Mood keep = mood(1); (void)keep;
  scene->applyMood(1);
  scene->time += std::min(GetFrameTime(), 0.05f) * 0.f;
  scene->renderStage(tgt[0], cam, [&](DrawCtx& c) { c.time = t; drawCallCloseup(c, shot, callAnim); }, top, bot, [&](int tw, int th) { ui::sunburst(tw * 0.6f, th * 0.5f, std::max(tw, th) * 1.4f, 20, t * 0.12f, C(255, 255, 255, 52), C(255, 255, 255, 0)); });
  gfx.drawTargetToScreen(tgt[0], Rectangle{0, 0, (float)W, (float)H}, 0, 0, 0);
  scene->applyMood(game.cfg.shift);
  ui::halftone(Rectangle{0, H - 420 * u, 560 * u, 420 * u}, ui::withAlpha(INK, 0.25f), 24 * u, t, 2);
  float in = ui::easeOutBack(sat((desk.lookT - 0.35f) * 2.2f));
  // who is it
  const char* name = callerDef(desk.caller).name; float nw = ui::textWidth(name, 58 * u) + 150 * u; float nx = 40 * u - (1 - in) * (nw + 80 * u), ny = 36 * u;
  DrawRectangleRounded(Rectangle{nx - 6 * u, ny - 6 * u, nw + 12 * u, 96 * u}, 0.5f, 10, INK); DrawRectangleRounded(Rectangle{nx, ny, nw, 84 * u}, 0.5f, 10, cc);
  DrawCircle((int)(nx + 48 * u), (int)(ny + 42 * u), 32 * u, WHITE); ui::icon(ui::Icon::Phone, nx + 48 * u, ny + 42 * u, 24 * u, C(60, 200, 110), t); ui::text(name, nx + 98 * u, ny + 13 * u, 58 * u, WHITE, ui::Left, INK, 4 * u);
  // what they say, the latest words last
  float bw = std::min(720 * u, W * 0.44f), fs = 42 * u; std::vector<std::string> L = wrap(lettering(desk.said), fs, bw - 70 * u);
  // words appear once their line is full or their sentence is over, so nothing is ever cut off in the middle; until then dots say there is more
  if (desk.said != bubbleSaid) { if (desk.said.rfind(bubbleSaid, 0) != 0 || bubbleSaid.empty()) bubbleWords = 0; bubbleSaid = desk.said; bubbleT = 0; } else bubbleT += dt;
  auto countWords = [](const std::string& s, bool sentences) { int n = 0, ended = 0; char last = ' '; for (char ch : s + " ") { if (ch == ' ' && last != ' ') { n++; if (last == '.' || last == '!' || last == '?') ended = n; } last = ch; } return sentences ? ended : n; };
  int all = 0, lined = 0; for (size_t i = 0; i < L.size(); i++) { int n = countWords(L[i], false); all += n; if (i + 1 < L.size()) lined += n; }
  bubbleWords = std::min(all, std::max({bubbleWords, lined, countWords(desk.said, true), bubbleT > 0.9f ? all : 0}));
  const bool more = bubbleWords < all;
  if (more) {   // keep only the words that may be seen; the line breaks stay where they are
    int left = bubbleWords; std::vector<std::string> K;
    for (const std::string& l : L) { if (left <= 0) break; std::string o; int n = 0; for (char ch : l) { if (ch == ' ' && ++n >= left) break; o += ch; } left -= countWords(l, false); K.push_back(o); }
    L = K; if (L.empty()) L.push_back("");
  }
  if (!L.empty()) {
    const bool waiting = more && L[0].empty();
    if (L.size() > 7) L.erase(L.begin(), L.end() - 7);   // what they write themselves may be longer than the ready-made lines
    float bh = (L.size() + (more && !waiting ? 0.45f : 0.f)) * fs * 1.22f + 48 * u, bx = 40 * u, by = 170 * u, wob = desk.mouth * 5 * u;
    Vector2 tip{bx + bw + 62 * u, by + bh * 0.35f + 74 * u}, a{bx + bw - 30 * u, by + bh * 0.35f}, b{bx + bw - 30 * u, by + bh * 0.35f + 54 * u};
    DrawTriangle(Vector2{a.x, a.y - 8 * u}, Vector2{b.x, b.y + 8 * u}, Vector2{tip.x + 12 * u, tip.y}, INK);
    DrawRectangleRounded(Rectangle{bx - 6 * u - wob, by - 6 * u - wob, bw + 12 * u + 2 * wob, bh + 12 * u + 2 * wob}, 0.22f, 10, INK); DrawRectangleRounded(Rectangle{bx - wob, by - wob, bw + 2 * wob, bh + 2 * wob}, 0.22f, 10, WHITE);
    DrawTriangle(Vector2{a.x - 8 * u, a.y}, Vector2{b.x - 8 * u, b.y}, tip, WHITE);
    for (size_t i = 0; i < L.size(); i++) ui::text(L[i], bx + 34 * u, by + 22 * u + i * fs * 1.22f, fs, C(50, 32, 80), ui::Left, NONE);
    if (more) for (int i = 0; i < 3; i++) DrawCircleV(Vector2{bx + (46 + 26 * i) * u, by + 26 * u + (L.size() - (waiting ? 0.5f : -0.1f)) * fs * 1.22f - std::max(0.f, std::sin(t * 9.f - i * 0.9f)) * 7 * u}, 7 * u, C(150, 120, 190));
  }
  // what can be decided, as pictures
  const bool photo = desk.sit == SIT_NEWS;   // three big pictures in plain colours: the phone's camera has to tell them apart from across the room
  static const Color frame[3] = {{235, 20, 30, 255}, {0, 170, 50, 255}, {20, 70, 245, 255}};
  int n = (int)S.options.size(); float cw = 286 * u, ch = 222 * u, gap = 24 * u, x0 = 40 * u, y0 = H - ch - 46 * u;
  if (photo) { ch = 470 * u; gap = 34 * u; cw = std::min(590 * u, (W - 4 * gap) / 3.f); x0 = (W - 3 * cw - 2 * gap) * 0.5f; y0 = H - ch - 110 * u; }
  for (int i = 0; i < n; i++) {
    float p = ui::easeOutBack(sat((desk.lookT - 0.9f - i * 0.18f) * 2.6f)); float x = x0 + i * (cw + gap), y = y0 + (1 - p) * (ch + 80 * u) + std::sin(t * 2.2f + i) * 5 * u;
    DrawRectangleRounded(Rectangle{x + 8 * u, y + 11 * u, cw, ch}, 0.16f, 8, C(20, 15, 40, 120)); DrawRectangleRounded(Rectangle{x - 6 * u, y - 6 * u, cw + 12 * u, ch + 12 * u}, 0.18f, 8, INK); DrawRectangleRounded(Rectangle{x, y, cw, ch}, 0.16f, 8, C(62, 44, 110));
    DrawRectangleRounded(Rectangle{x, y + ch - 66 * u, cw, 66 * u}, 0.4f, 8, C(255, 248, 225)); DrawRectangle((int)x, (int)(y + ch - 66 * u), (int)cw, (int)(24 * u), C(255, 248, 225));
    if (photo && i < 3) DrawRectangleRec(Rectangle{x + 10 * u, y + 10 * u, cw - 20 * u, ch - 80 * u}, frame[i]);
    ui::decisionIcon(S.options[i].fx, x + cw / 2, y + (ch - 66 * u) / 2 + 2 * u, photo ? 118 * u : 74 * u, t + i);
    fitText(S.options[i].label, x + cw / 2, y + ch - 56 * u, 40 * u, cw - 24 * u, C(60, 35, 90), ui::Center);
    if (desk.fake() && !desk.fake()->cfg.automatic) keyCap(i == 0 ? "1" : (i == 1 ? "2" : "3"), x + 30 * u, y + 28 * u, 52 * u, 0);
  }
  const bool keys = desk.fake() && !desk.fake()->cfg.automatic;
  // whether the caller's voice arrives: big while it is the children's turn, a bouncing level while they are heard
  earShown = desk.ear.empty() ? 0.f : earShown + (desk.earLevel - earShown) * std::min(1.f, dt * 14.f); desk.earLevel *= std::pow(0.02f, dt);
  const bool listen = desk.ear == "listen", hear = desk.ear == "hear", think = desk.ear == "think";
  const char* tip = keys ? "1 2 3 choose   P hangs up" : hear ? "I HEAR YOU!" : listen ? (photo ? "Your turn! Talk or take a photo!" : "Your turn! Talk into the phone!")
                  : think ? "Hmm, thinking" : photo ? "Take a photo of one picture with your phone!" : "Talk into your phone!";
  const bool big = !keys && (listen || hear || think); const float efs = big ? 46 * u : 34 * u, bars = hear ? 150 * u : think ? 70 * u : 0.f;
  float tw = ui::textWidth(tip, efs) + 100 * u + bars, th = big ? 78 * u : 58 * u, hx = W - tw - 34 * u, hy = H - th - 34 * u; float pu = 0.5f + 0.5f * std::sin(t * (listen ? 6.f : 4.f));
  if (listen) { float g = 1.f + 0.05f * pu; hx -= tw * (g - 1) * 0.5f; tw *= g; }
  Color fill = hear ? C(255, 205, 50) : think ? C(150, 120, 200) : C(60 + (int)(40 * pu), 200, 110), ink = hear ? C(60, 35, 90) : WHITE;
  if (listen) for (int k = 0; k < 2; k++) { float q = std::fmod(t * 1.2f + k * 0.5f, 1.f); DrawRectangleRounded(Rectangle{hx - q * 22 * u, hy - q * 22 * u, tw + q * 44 * u, th + q * 44 * u}, 0.6f, 8, C(90, 235, 140, (int)((1 - q) * 120))); }
  DrawRectangleRounded(Rectangle{hx - 5 * u, hy - 5 * u, tw + 10 * u, th + 10 * u}, 0.6f, 8, INK); DrawRectangleRounded(Rectangle{hx, hy, tw, th}, 0.6f, 8, fill);
  ui::icon(ui::Icon::Phone, hx + 40 * u, hy + th / 2, (big ? 28 : 22) * u, ink, t); ui::text(tip, hx + 82 * u, hy + (th - efs * 1.1f) / 2, efs, ink, ui::Left, hear ? NONE : INK, 3 * u);
  if (hear) for (int i = 0; i < 5; i++) {      // the children's own voice, live
    float l = std::max(0.15f, std::min(1.f, std::sqrt(earShown) * 1.3f - std::abs(i - 2) * 0.12f + 0.08f * std::sin(t * 23.f + i * 1.7f)));
    float bh = (th - 22 * u) * l, bx = hx + tw - bars - 10 * u + i * 28 * u;
    DrawRectangleRounded(Rectangle{bx - 3 * u, hy + (th - bh) / 2 - 3 * u, 20 * u, bh + 6 * u}, 1.f, 6, INK); DrawRectangleRounded(Rectangle{bx, hy + (th - bh) / 2, 14 * u, bh}, 1.f, 6, C(60, 200, 110));
  }
  if (think) for (int i = 0; i < 3; i++) DrawCircleV(Vector2{hx + tw - 74 * u + i * 20 * u, hy + th / 2 - std::max(0.f, std::sin(t * 9.f - i * 0.9f)) * 8 * u}, 7 * u, WHITE);
  // comic iris: open on the way in, shut on the way out
  float full = std::sqrt((float)W * W + (float)H * H) * 0.62f, hole = full;
  if (desk.phase == PhonePhase::In) hole = full * smooth(sat(desk.phaseT / PhoneDesk::IN)); else if (desk.phase == PhonePhase::Out) hole = full * (1.f - smooth(sat(desk.phaseT / PhoneDesk::OUT_)));
  if (hole < full * 0.995f) { Vector2 o{W * 0.6f, H * 0.5f}; DrawRing(o, hole, full * 2.2f, 0, 360, 72, ui::shade(cc, 0.8f)); DrawRing(o, hole, hole + 16 * u, 0, 360, 72, INK); DrawRing(o, hole + 16 * u, hole + 40 * u, 0, 360, 72, C(255, 248, 225)); }
}

void App::drawPhoneOverlay(float dt) {
  (void)dt;
  float u = U(H), t = timeS;
  // ---- ringing: a jumping bubble over the caller in every view, and one line at the bottom
  if (game.phone.st == PhSt::Ringing) {
    V3 at;
    if (game.phoneAnchorPos(at)) for (int v = 0; v < lastViews; v++) {
      Rectangle r = lastView[v].r; bool behind; V2 s = scene->project(lastView[v].cam, at + V3{0, 2.9f, 0}, (int)r.width, (int)r.height, &behind); if (behind) { s.x = r.width - s.x; s.y = r.height * 0.75f; }
      float R = 46 * u * (1.f + 0.1f * std::sin(t * 22.f)), x = r.x + clampf(s.x, R * 1.7f, r.width - R * 1.7f), y = r.y + clampf(s.y, r.height * 0.24f, r.height * 0.72f);
      for (int k = 0; k < 2; k++) { float q = std::fmod(t * 1.5f + k * 0.5f, 1.f); DrawRing(Vector2{x, y}, R * (1.05f + q * 0.9f), R * (1.15f + q * 0.9f), 0, 360, 40, C(90, 235, 140, (int)((1 - q) * 220))); }
      DrawCircle((int)x, (int)y, R + 5 * u, INK); DrawCircle((int)x, (int)y, R, WHITE); ui::icon(ui::Icon::Phone, x, y, R * 0.72f, C(60, 200, 110), t * 2.f);
    }
    std::string s = "YOUR PHONE IS RINGING!"; float fs = 50 * u, w = ui::textWidth(s, fs) + 130 * u, x = (W - w) / 2, y = H - 128 * u + std::sin(t * 20.f) * 3 * u;
    DrawRectangleRounded(Rectangle{x - 7 * u, y - 7 * u, w + 14 * u, 92 * u}, 0.5f, 10, INK); DrawRectangleRounded(Rectangle{x, y, w, 78 * u}, 0.5f, 10, std::fmod(t, 0.5f) < 0.25f ? C(60, 200, 110) : C(80, 220, 130));
    ui::icon(ui::Icon::Phone, x + 50 * u, y + 39 * u, 30 * u, WHITE, t * 2.f); ui::text(s, x + 96 * u, y + 13 * u, fs, WHITE, ui::Left, INK, 4 * u);
    if (desk.fake() && !desk.fake()->cfg.automatic) { keyCap("P", x + w + 62 * u, y + 34 * u, 76 * u, std::fmod(t, 0.5f) < 0.2f ? 1.f : 0.f); ui::text("picks up", x + w + 112 * u, y + 20 * u, 34 * u, WHITE, ui::Left, INK, 4 * u); }
  }
  // ---- everybody pulls
  if (game.phone.mashT > 0) {
    float bw = 560 * u, bh = 44 * u, bx = (W - bw) / 2, by = H * 0.24f, pu = 1.f + std::sin(t * 18.f) * 0.06f;
    DrawRectangleRounded(Rectangle{bx - 7 * u, by - 7 * u, bw + 14 * u, bh + 14 * u}, 0.5f, 8, INK); DrawRectangleRounded(Rectangle{bx, by, bw, bh}, 0.5f, 8, C(90, 70, 140)); DrawRectangleRounded(Rectangle{bx, by, bw * clampf(game.phone.mash, 0.06f, 1.f), bh}, 0.5f, 8, C(255, 200, 50));
    ui::text("PULL!", W / 2.f - 40 * u, by + bh + 14 * u, 60 * u * pu, WHITE, ui::Center, INK, 5 * u); shareGlyphs(); ui::buttonIcon(Btn::A, W / 2.f + 110 * u, by + bh + 48 * u, 34 * u * pu);
  }
  // ---- nobody picked up: no harm done
  if (desk.noteT > 0 && desk.noteSit >= 0) {
    const Situation& S = situation(desk.noteSit); std::string s = lettering(S.alone); float a = sat(desk.noteT * 2.f) * sat((4.f - desk.noteT) * 4.f), fs = 36 * u, w = std::min(ui::textWidth(s, fs) + 150 * u, W - 60.f), x = (W - w) / 2, y = H - 128 * u + (1 - a) * 160 * u;
    DrawRectangleRounded(Rectangle{x - 6 * u, y - 6 * u, w + 12 * u, 92 * u}, 0.4f, 8, INK); DrawRectangleRounded(Rectangle{x, y, w, 80 * u}, 0.4f, 8, C(255, 248, 225)); ui::decisionIcon(S.options[S.silly].fx, x + 52 * u, y + 40 * u, 32 * u, t); fitText(s, x + 104 * u, y + 20 * u, fs, w - 130 * u, C(70, 40, 100), ui::Left);
  }
  // ---- the decision
  if (desk.phase == PhonePhase::Splash) {
    const Situation& S = situation(desk.sit); int k = desk.option >= 0 ? desk.option : S.silly; const CallOption& o = S.options[k]; Color cc = callerColor(desk.caller); if (cc.r + cc.g + cc.b > 640) cc = C(255, 150, 70);   // pale people get a loud splash too
    float p = desk.phaseT, out = sat((p - PhoneDesk::SPLASH + 0.25f) / 0.25f), in = ui::easeOutBack(sat(p * 3.2f)) * (1.f - out); float cy = H * 0.47f;
    DrawRectangle(0, 0, W, H, C(20, 15, 40, (int)(150 * (1 - out)))); rlDrawRenderBatchActive();
    ui::sunburst(W / 2.f, cy, W * 0.75f * std::max(0.01f, in), 18, t * 0.5f, ui::withAlpha(cc, 0.95f * (1 - out)), C(255, 248, 225, (int)(240 * (1 - out))));
    float R = 225 * u * std::max(0.01f, in) * (1.f + 0.03f * std::sin(t * 9.f)); DrawCircle((int)(W / 2.f + 8 * u), (int)(cy - 70 * u + 12 * u), R + 12 * u, C(20, 15, 40, 130)); DrawCircle((int)(W / 2.f), (int)(cy - 70 * u), R + 12 * u, INK); DrawCircle((int)(W / 2.f), (int)(cy - 70 * u), R, C(62, 44, 110));
    ui::decisionIcon(o.fx, W / 2.f, cy - 70 * u, R * 0.72f, t);
    std::string big = lettering(o.splash); float fs = 104 * u, w = ui::textWidth(big, fs); if (w > W * 0.92f) fs *= W * 0.92f / w; rlPushMatrix(); rlTranslatef(W / 2.f, cy + 245 * u, 0); rlRotatef(-2.2f, 0, 0, 1); float ss = std::max(0.01f, in); rlScalef(ss, ss, 1); ui::text(big, 0, -fs * 0.5f, fs, C(255, 224, 60), ui::Center, INK, fs * 0.1f); rlPopMatrix();
    if (desk.option < 0) fitText(lettering(S.alone), W / 2.f, cy + 330 * u, 42 * u, W * 0.9f, WHITE, ui::Center, INK, 4 * u);
  }
}

// ---------------------------------------------------------------- scripted scenes (screenshots): CC_SIT, CC_OPT pick the situation and the option
bool App::phoneScene(const std::string& sc) {
  if (sc.rfind("phone", 0) != 0) return false;
  auto env = [](const char* k, int d) { const char* e = std::getenv(k); return e ? std::atoi(e) : d; };
  int sit = std::clamp(env("CC_SIT", 0), 0, SIT_COUNT - 1), opt = env("CC_OPT", 0);
  FakeCfg fc; fc.missed = 0; if (const char* e = std::getenv("CC_SAY")) fc.text = e;
  shotByScreenT = true;
  if (sc == "phoneqr" || sc == "phonesetup" || sc == "phoneready" || sc == "phoneerror") {
    phoneNext = 1; fc.connected = sc == "phoneready"; screen = Screen::Phone;
    if (env("CC_REAL", 0)) { args.phoneFake = false; phoneStart(); return true; }
    desk.startFake(fc); if (sc == "phonesetup") desk.fake()->pressPhone(); if (sc == "phoneerror") { desk.stop(); desk.error = "python"; } return true;
  }
  if (sit == SIT_ROBOT || env("CC_SOLO", 0)) { buddyMode = true; slot[1].buddy = true; slot[1].dev = -1; slot[1].ch = 4; }
  startShift(args.shift);
  auto ff = [&](float secs) { for (float k = 0; k < secs; k += tune::SIM_DT) { for (Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) { p.ai.skill = 0.75f; game.setInput(p.idx, game.botFrame(p, tune::SIM_DT)); } game.step(tune::SIM_DT); game.events.clear(); } };
  ff((float)env("CC_T", 42));
  if (sit == SIT_FIRE) game.igniteTruck(0.5f);
  fc.connected = true; fc.automatic = env("CC_AUTO", 0) != 0; desk.startFake(fc); desk.update(&game, 0.f); desk.update(&game, 0.f);
  game.phoneEnable(0); game.phone.calls = 99;                // only the call asked for
  if (!game.phoneRing(sit)) std::fprintf(stderr, "could not ring\n");
  if (int who = env("CC_CALLER", -1); who >= 0) game.phone.caller = (Caller)std::min(who, (int)Caller::COUNT - 1);   // anybody can be looked at
  if (env("CC_OVER", sc == "phonering" || sc == "phonefx") && !env("CC_PLAYCAM", 0)) {
    V3 spot{}; bool at = env("CC_AT", sc == "phonering") && game.phoneAnchorPos(spot) && distXZ(spot, game.tr.pos) > 2.f;   // look at the caller, or at the truck
    camOverride = [this, spot, at, a0 = (float)env("CC_ANG", 35)]() {
      Camera3D c{}; V3 T = at ? spot : game.tr.pos; float d = std::getenv("CC_DIST") ? (float)std::atof(std::getenv("CC_DIST")) : (at ? 7.f : 15.f);
      if (at) { V3 v = game.tr.pos - spot; v.y = 0; float n = std::max(0.1f, std::sqrt(v.x * v.x + v.z * v.z)); V3 w{v.x * 0.35f - v.z, 0, v.z * 0.35f + v.x}; if (n < 9.f) { v = w; n = std::max(0.1f, std::sqrt(v.x * v.x + v.z * v.z)); }   // a caller next to the truck: look along its side
        c.position = T + v * (d / n) + V3{0, 2.8f, 0}; c.target = T + V3{0, 1.5f, 0}; }
      else { c.position = T + fwdFromYaw(game.tr.yaw + a0 * DEG2RAD) * d + V3{0, 6.2f, 0}; c.target = T + V3{0, 3.6f, 0}; }
      c.up = {0, 1, 0}; c.fovy = 50.f; c.projection = CAMERA_PERSPECTIVE; return c;
    };
  }
  if (sc == "phonering") return true;
  if (sc == "phonefx" || sc == "phonemiss") {
    shotByScreenT = false; desk.stop();
    game.phoneAnswer(); game.events.clear(); game.phoneResolve(opt); sceneT0 = game.t; return true;
  }
  desk.update(&game, 0.01f); desk.fake()->pressPhone();
  if (sc == "phonesplash") { desk.update(&game, 0.f); if (opt >= 0) desk.fake()->pressOption(opt); else desk.fake()->pressPhone(); desk.fake()->tick(2.f); }
  return true;
}

}  // namespace cc
