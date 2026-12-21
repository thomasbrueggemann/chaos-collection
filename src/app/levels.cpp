// "PICK A PLACE": the six places as picture cards (3 x 2), one of them picked with the stick, the difficulty below them.
// The pictures are made by the game itself (`--scene thumb`, tools/make_thumbs.sh into assets/thumbs) and built into the program.
#include "app/app.hpp"
#include "ui/draw.hpp"

namespace cc {

namespace {
#include "place_thumbs.inc"   // build/gen, from assets/thumbs (CMakeLists.txt)

Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
const Color INK{20, 15, 40, 255};
float U(int H) { return H / 1080.f; }

Texture2D gThumb[SHIFT_COUNT];
bool gThumbTried = false;

void loadThumbs() {
  if (gThumbTried) return;
  gThumbTried = true;
  for (int i = 0; i < SHIFT_COUNT && i < kThumbCount; i++) {
    if (kThumbs[i].n <= 0) continue;
    Image img = LoadImageFromMemory(".png", kThumbs[i].d, kThumbs[i].n);
    if (!img.data) continue;
    gThumb[i] = LoadTextureFromImage(img);
    SetTextureFilter(gThumb[i], TEXTURE_FILTER_BILINEAR);
    UnloadImage(img);
  }
}

// no picture (yet): the place's sky over its ground, with its colours
void paintedCard(Rectangle r, const Mood& m) {
  DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, (int)(r.height * 0.62f), m.skyTop, m.skyHorizon);
  DrawRectangleGradientV((int)r.x, (int)(r.y + r.height * 0.62f), (int)r.width, (int)(r.height * 0.38f) + 1, m.ground, ui::shade(m.ground, 0.7f));
  DrawTriangle(Vector2{r.x + r.width * 0.42f, r.y + r.height}, Vector2{r.x + r.width * 0.58f, r.y + r.height}, Vector2{r.x + r.width * 0.5f, r.y + r.height * 0.62f}, m.road);
}

void lockIcon(float cx, float cy, float s) {
  DrawRing(Vector2{cx, cy - s * 0.35f}, s * 0.28f, s * 0.42f, 180, 360, 24, C(240, 240, 250));
  DrawRectangleRounded(Rectangle{cx - s * 0.55f, cy - s * 0.4f, s * 1.1f, s * 0.9f}, 0.25f, 6, C(255, 210, 60));
  DrawRectangleRoundedLinesEx(Rectangle{cx - s * 0.55f, cy - s * 0.4f, s * 1.1f, s * 0.9f}, 0.25f, 6, s * 0.08f, INK);
  DrawCircle((int)cx, (int)(cy + s * 0.0f), s * 0.12f, INK);
  DrawRectangle((int)(cx - s * 0.05f), (int)cy, (int)(s * 0.1f), (int)(s * 0.25f), INK);
}

Color lerpC(Color a, Color b, float t) {
  t = std::clamp(t, 0.f, 1.f);
  return C((int)(a.r + (b.r - a.r) * t), (int)(a.g + (b.g - a.g) * t), (int)(a.b + (b.b - a.b) * t));
}
}  // namespace

void App::levelsFrame(float dt) {
  audio.setMusic((int)MusicKind::Menu, 1.f);
  loadThumbs();
  int maxShift = 1; while (maxShift < SHIFT_COUNT && cfg.placeOpen(maxShift + 1)) maxShift++;
  shiftPick = std::clamp(shiftPick, 1, SHIFT_COUNT);
  const int DIFF_ROW = 100;                     // menuSel: 0..5 a card, DIFF_ROW the difficulty
  if (menuSel != DIFF_ROW) menuSel = shiftPick - 1;
  bool go = false;
  for (int i = 0; i < 2; i++) {
    if (!slot[i].joined || slot[i].buddy) continue;
    Device* d = input.find(slot[i].dev);
    if (!d || !d->connected) continue;
    Nav n = nav(*d, dt);
    sillyPress(n, V3{});
    if (i == 0 && mouseRows(n, menuSel) && menuSel != DIFF_ROW) shiftPick = menuSel + 1;
    if (menuSel == DIFF_ROW) {
      if (n.up) { menuSel = shiftPick - 1; audio.play(Sfx::UiMove); }
      int dir = n.right ? 1 : (n.left ? -1 : 0);
      if (dir) { int nd = std::clamp(cfg.difficulty + dir, 0, 2); if (nd != cfg.difficulty) { cfg.difficulty = nd; audio.play(Sfx::Pop, 0.7f, 1.f + 0.1f * dir); } }
    } else {
      int col = (shiftPick - 1) % 3, row = (shiftPick - 1) / 3;
      if (n.left && col > 0) { shiftPick--; audio.play(Sfx::UiMove); }
      if (n.right && col < 2) { shiftPick++; audio.play(Sfx::UiMove); }
      if (n.up && row > 0) { shiftPick -= 3; audio.play(Sfx::UiMove); }
      if (n.down) { if (row == 0) shiftPick += 3; else menuSel = DIFF_ROW; audio.play(Sfx::UiMove); }
      if (menuSel != DIFF_ROW) menuSel = shiftPick - 1;
    }
    if (n.a || n.start) {
      if (cfg.placeOpen(shiftPick)) go = true;
      else { audio.play(Sfx::FailTrombone, 0.6f); toastT = 2.f; }
    }
    if (n.b) { changeScreen(Screen::Garage); return; }
  }
  if (go) {
    saveCfg();
    audio.play(Sfx::Fanfare);
    if (cfg.phoneOn && !phoneAsked && !desk.ready && !args.bots) { phoneOpen(1); return; }   // once per session: want characters to call you?
    startShift(shiftPick);
    return;
  }
  toastT = std::max(0.f, toastT - dt);

  float u = U(H);
  const Mood& sel = mood(shiftPick);
  // the background takes on the sky of the place you are looking at
  static Color bgTop = sel.skyTop, bgBot = sel.skyHorizon;
  float k = 1.f - std::exp(-dt * 6.f);
  bgTop = lerpC(bgTop, ui::shade(sel.skyTop, 0.8f), k); bgBot = lerpC(bgBot, ui::shade(sel.skyHorizon, 0.9f), k);
  BeginDrawing();
  ClearBackground(BLACK);
  DrawRectangleGradientV(0, 0, W, H, bgTop, bgBot);
  ui::sunburst(W * 0.5f, H * 0.42f, (float)std::max(W, H), 18, timeS * 0.05f, C(255, 255, 255, 18), C(255, 255, 255, 0));
  ui::halftone(Rectangle{0, H - 260 * u, 420 * u, 260 * u}, C(255, 255, 255, 50), 20 * u, timeS, 2);
  ui::logoText("PICK A PLACE", W / 2.f, 14 * u, 78 * u, C(255, 220, 50), INK, timeS, screenT * 1.4f);

  // cards
  const float top = 112 * u, gap = 24 * u, below = 250 * u;      // below: the place's line, the difficulty and the hint bar
  const float chMax = (H - top - below - gap) / 2.f;
  float cw = (W - 120 * u - gap * 2) / 3.f;
  cw = std::min(cw, (chMax - 66 * u) * 16.f / 9.f + 20 * u);
  const float th = (cw - 20 * u) * 9.f / 16.f, ch = th + 66 * u;
  const float side = (W - cw * 3 - gap * 2) * 0.5f;
  for (int i = 0; i < SHIFT_COUNT; i++) {
    const Mood& m = mood(i + 1);
    const int col = i % 3, row = i / 3;
    Rectangle r{side + col * (cw + gap), top + row * (ch + gap), cw, ch};
    hot(r, i, m.name, 0, 0);
    const bool on = i == shiftPick - 1, locked = !cfg.placeOpen(i + 1);
    const bool focus = on && menuSel != DIFF_ROW;
    float pop = on ? 1.f + 0.045f * (focus ? 1.f : 0.5f) + 0.01f * std::sin(timeS * 3.f) : 1.f;
    float intro = ui::easeOutBack(std::clamp(screenT * 3.f - i * 0.12f, 0.f, 1.f));
    pop *= intro;
    if (pop <= 0.01f) continue;
    Rectangle q{r.x + r.width * 0.5f * (1.f - pop), r.y + r.height * 0.5f * (1.f - pop), r.width * pop, r.height * pop};
    // shadow + card
    DrawRectangleRounded(Rectangle{q.x + 8 * u, q.y + 10 * u, q.width, q.height}, 0.06f, 8, C(20, 15, 40, 110));
    if (focus) DrawRectangleRounded(Rectangle{q.x - 9 * u, q.y - 9 * u, q.width + 18 * u, q.height + 18 * u}, 0.08f, 8, C(255, 220, 50, (int)(200 + 55 * std::sin(timeS * 6.f))));
    ui::panel(q, C(255, 248, 225), 0.06f, INK, 4.f * u);
    Rectangle pic{q.x + 10 * u * pop, q.y + 10 * u * pop, q.width - 20 * u * pop, (q.width - 20 * u * pop) * 9.f / 16.f};
    if (gThumb[i].id) DrawTexturePro(gThumb[i], Rectangle{0, 0, (float)gThumb[i].width, (float)gThumb[i].height}, pic, Vector2{0, 0}, 0, locked ? C(90, 90, 110) : WHITE);
    else { paintedCard(pic, m); if (locked) DrawRectangleRec(pic, C(20, 15, 40, 150)); }
    DrawRectangleLinesEx(pic, 3 * u, INK);
    // number badge
    DrawCircle((int)(pic.x + 26 * u), (int)(pic.y + 26 * u), 22 * u * pop, C(255, 110, 140));
    DrawCircleLines((int)(pic.x + 26 * u), (int)(pic.y + 26 * u), 22 * u * pop, INK);
    ui::text(std::to_string(i + 1), pic.x + 26 * u, pic.y + 12 * u, 30 * u * pop, WHITE, ui::Center, INK, 3 * u);
    // medal (best of this place): bronze, silver, gold
    const int md = cfg.bestMedal[i];
    if (md > 0) {
      static const Color mc[4] = {{0, 0, 0, 0}, {205, 127, 50, 255}, {200, 208, 222, 255}, {255, 205, 50, 255}};
      float mx = pic.x + pic.width - 28 * u, my = pic.y + 28 * u;
      DrawCircle((int)mx, (int)my, 22 * u * pop, mc[md]); DrawCircleLines((int)mx, (int)my, 22 * u * pop, INK);
      ui::drawStar(mx, my, 12 * u * pop, C(255, 255, 255, 220), timeS * 0.5f);
    }
    if (locked) {
      lockIcon(pic.x + pic.width * 0.5f, pic.y + pic.height * 0.45f, 54 * u * pop);
      // what opens it: a score on the place before, with how far the best try got
      const int need = unlockScore(i), best = cfg.bestScore[i - 1];
      ui::text("SCORE " + std::to_string(need) + " ON " + std::string(mood(i).name), pic.x + pic.width * 0.5f, pic.y + pic.height * 0.68f, 22 * u * pop, WHITE, ui::Center, INK, 3 * u);
      Rectangle bar{pic.x + pic.width * 0.2f, pic.y + pic.height * 0.84f, pic.width * 0.6f, 14 * u * pop};
      ui::bar(bar, std::clamp((float)best / need, 0.f, 1.f), C(255, 210, 60));
      DrawRectangleLinesEx(bar, 2 * u, INK);
    }
    ui::text(m.name, q.x + q.width * 0.5f, pic.y + pic.height + 10 * u * pop, 38 * u * pop, locked ? C(120, 110, 140) : INK, ui::Center, C(0, 0, 0, 0), 0);
    if (cfg.bestScore[i] > 0) {   // the best score, as a ribbon on the picture (long place names need the whole line below)
      Rectangle rb{pic.x + pic.width - 170 * u * pop, pic.y + pic.height - 34 * u * pop, 170 * u * pop, 34 * u * pop};
      DrawRectangleRec(rb, C(110, 70, 150, 235));
      ui::text("BEST " + std::to_string(cfg.bestScore[i]), rb.x + rb.width - 12 * u, rb.y + 5 * u * pop, 22 * u * pop, WHITE, ui::Right, INK, 2.5f * u);
    }
    if (!locked && i + 1 < SHIFT_COUNT && !cfg.placeOpen(i + 2)) {   // the score that opens the next place, as a ribbon on the picture
      Rectangle rb{pic.x, pic.y + pic.height - 34 * u * pop, 210 * u * pop, 34 * u * pop};
      DrawRectangleRec(rb, C(255, 110, 140, 235));
      ui::text("NEXT AT " + std::to_string(unlockScore(i + 1)), rb.x + 12 * u, rb.y + 5 * u * pop, 22 * u * pop, WHITE, ui::Left, INK, 2.5f * u);
    }
  }
  // the picked place's line, and the difficulty
  float by = top + 2 * ch + gap + 18 * u;
  ui::text(sel.subtitle, W / 2.f, by, 30 * u, WHITE, ui::Center, INK, 3 * u);
  Rectangle dr{W / 2.f - 330 * u, by + 50 * u, 660 * u, 58 * u};
  hot(dr, DIFF_ROW, "DIFFICULTY", dr.x + dr.width * 0.5f, dr.x + dr.width * 0.75f);
  menuRow(DIFF_ROW, dr, "DIFFICULTY", cfg.difficulty == 0 ? "Easy (forgiving)" : (cfg.difficulty == 1 ? "Normal" : "Hard (spicy)"), menuSel == DIFF_ROW, true);
  if (toastT > 0 && shiftPick > 1) ui::text("Score " + std::to_string(unlockScore(shiftPick - 1)) + " on " + std::string(mood(shiftPick - 1).name) + " first!", W / 2.f, H * 0.5f, 54 * u, C(255, 220, 60), ui::Center, INK, 5 * u);
  char mb[64]; std::snprintf(mb, sizeof mb, "MEDALS: %d", cfg.medals);
  ui::text(mb, W - 30 * u, 24 * u, 40 * u, C(255, 220, 60), ui::Right, INK, 4 * u);
  hintBar({{Tip::Move, "CHOOSE"}, {Tip::OK, "GO!"}, {Tip::Back, "GARAGE"}});
  endDrawing();
}

}  // namespace cc
