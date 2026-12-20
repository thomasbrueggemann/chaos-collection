// The secrets book in the title menu: a grid of everything that can be found. Found ones show a picture and the name, the others a "?" and
// one word for where to look. Works with the pad, the keyboard and the mouse like the other menus.
#include "app/app.hpp"
#include "ui/secrets_hud.hpp"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static constexpr int kCols = 7, kRows = (SEC_COUNT + kCols - 1) / kCols;

void App::secretsSync() {
  if (game.sec.fresh.empty()) return;
  for (int id : game.sec.fresh) cfg.secrets.insert(id);
  game.sec.fresh.clear(); saveCfg();
}

void App::secretsFrame(float dt) {
  audio.setMusic((int)MusicKind::Menu, 1.f);
  const int back = SEC_COUNT;                                    // the BACK row is the last cell
  menuSel = std::clamp(menuSel, 0, back);
  for (Device& d : input.devices()) {
    if (!d.connected) continue;
    Nav n = nav(d, dt);
    if (d.id == DEV_KB0) mouseRows(n, menuSel);
    int s = menuSel;
    if (n.left && s < back) s = std::max(0, s - 1);
    if (n.right && s < back) s = std::min(SEC_COUNT - 1, s + 1);
    if (n.up) s = s == back ? SEC_COUNT - 1 : (s >= kCols ? s - kCols : s);
    if (n.down) s = s == back ? back : (s + kCols < SEC_COUNT ? s + kCols : back);
    if (s != menuSel) { menuSel = s; audio.play(Sfx::UiMove); }
    if (n.b || ((n.a || n.start) && menuSel == back)) { changeScreen(Screen::Title); audio.play(Sfx::UiSelect); return; }
  }
  const float u = H / 1080.f;
  BeginDrawing();
  ClearBackground(C(30, 20, 70));
  DrawRectangleGradientV(0, 0, W, H, C(60, 40, 130), C(28, 18, 66));
  ui::halftone(Rectangle{0, 0, 520 * u, 420 * u}, C(255, 255, 255, 40), 22 * u, timeS, 0);
  ui::halftone(Rectangle{W - 520 * u, H - 380 * u, 520 * u, 380 * u}, C(20, 15, 40, 60), 22 * u, timeS, 3);
  char b[64]; std::snprintf(b, sizeof b, "SECRETS BOOK  %d/%d", (int)cfg.secrets.size() > SEC_COUNT ? SEC_COUNT : (int)cfg.secrets.size(), SEC_COUNT);
  ui::logoText(b, W / 2.f, 14 * u, 84 * u, C(255, 220, 50), Color{20, 15, 40, 255}, timeS, screenT * 1.5f);
  const float gx = 70 * u, gy = 128 * u, gw = W - 140 * u, cw = gw / kCols, ch = 88 * u;
  for (int i = 0; i < SEC_COUNT; i++) {
    const int c = i % kCols, r = i / kCols; const Rectangle cell{gx + c * cw + 6 * u, gy + r * (ch + 12 * u), cw - 12 * u, ch};
    const bool found = cfg.secrets.count(i) > 0;
    hot(cell, i, found ? secDef(i).title : "?");
    ui::drawSecretTile(i, found, menuSel == i, cell, timeS);
  }
  const SecDef& d = secDef(std::clamp(menuSel, 0, SEC_COUNT - 1));
  const float py = gy + kRows * (ch + 12 * u) + 8 * u;
  if (menuSel < SEC_COUNT) {
    const bool found = cfg.secrets.count(menuSel) > 0;
    ui::text(found ? d.title : "NOT FOUND YET", W / 2.f, py, 40 * u, found ? WHITE : C(255, 220, 90), ui::Center, Color{20, 15, 40, 255}, 3 * u);
    std::string line = found ? secJoke(menuSel) : (std::string("LIFT SOMETHING AND LOOK UNDER IT. TRY A ") + d.hint + ".");
    if (!found && menuSel >= SEC_HOLES) line = std::string("KEEP YOUR EYES OPEN IN THE STREET. LOOK AT THE ") + d.hint + ".";
    ui::text(line, W / 2.f, py + 50 * u, 28 * u, C(215, 205, 250), ui::Center, Color{20, 15, 40, 255}, 2 * u);
  }
  menuRow(back, Rectangle{W / 2.f - 200 * u, H - 158 * u, 400 * u, 62 * u}, "BACK", "", menuSel == back, false);
  hintBar({{Tip::Move, "CHOOSE"}, {Tip::Back, "BACK"}});
  endDrawing();
}

}  // namespace cc
