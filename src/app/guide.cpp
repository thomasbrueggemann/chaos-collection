// What the player can press right now: key caps and buttons, the hint bar, the mouse, the window focus, the first-shift hints.
#include "app/guide.hpp"
#include "app/app.hpp"
#include "app/window.hpp"
#include "rlgl.h"

namespace cc {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK{20, 15, 40, 255}, NONE{0, 0, 0, 0}, GLOW{255, 225, 70, 255}, CAP{70, 64, 110, 255};

ui::GlyphSet glyphsFor(const Device* d) {
  ui::GlyphSet g; g.keys = d && d->keyboard;
  if (g.keys) for (int i = 0; i < 14; i++) g.label[i] = keyLabel(d->id, i);
  return g;
}
void drawGlyph(const Device* d, Btn b, float x, float y, float r, bool on, float glow) { ui::glyph(glyphsFor(d), b, x, y, r, on, glow); }
float glyphWidth(const Device* d, Btn b, float r) { return ui::glyphWidth(glyphsFor(d), b, r); }

void drawCmdIcon(PCmd c, float x, float y, float r, Color k) {
  static const Ico ic[PCMDS] = {Ico::None, Ico::Hand, Ico::Feed, Ico::Throw, Ico::Dive, Ico::Spray, Ico::Horn, Ico::Door, Ico::None, Ico::None, Ico::Crush, Ico::Arm, Ico::Horn};
  if (c == PCmd::Move) { for (int i = 0; i < 2; i++) { DrawEllipse((int)(x + (i ? r * 0.4f : -r * 0.4f)), (int)(y + (i ? -r * 0.3f : r * 0.25f)), r * 0.28f, r * 0.48f, k); DrawCircleV(Vector2{x + (i ? r * 0.4f : -r * 0.4f), y + (i ? r * 0.35f : r * 0.9f)}, r * 0.22f, k); } }   // footprints
  else if (c == PCmd::Gas) { for (int i = 0; i < 2; i++) DrawPoly(Vector2{x - r * 0.35f + i * r * 0.75f, y}, 3, r * 0.75f, 0, C(40, 170, 80)); }
  else if (c == PCmd::Brake) { DrawPoly(Vector2{x, y}, 8, r, 22.5f, C(225, 55, 55)); DrawRectangleRounded(Rectangle{x - r * 0.6f, y - r * 0.18f, r * 1.2f, r * 0.36f}, 0.4f, 4, WHITE); }
  else ui::pictogram(ic[(int)c], x, y, r, k);
}



// ---------------------------------------------------------------- the hint bar
const Device* App::hintDevice() { Device* d = input.find(input.lastDev); return d && d->connected ? d : input.find(DEV_KB0); }

void App::hintBar(std::initializer_list<Tip> tips) {
  const float u = H / 1080.f, h = 60 * u, r = 22 * u, fs = 34 * u, pad = 30 * u; const Device* d = hintDevice();
  const bool kb = d->keyboard, both = input.splitKeys, second = d->id == DEV_KB1, arrows = !both || second;
  auto cap = [&](const Tip& t, float x, float cy, bool draw) {      // returns the width
    auto key = [&](const std::string& s, float w) { if (draw) ui::keyCap(x + w / 2, cy - 2 * u, w, 40 * u, s, CAP); return w; };
    if (!kb && (t.k == Tip::Move || t.k == Tip::Side)) {            // the stick, with the two ways that count
      const bool side = t.k == Tip::Side; const float w = r * (side ? 3.4f : 2.f), m = x + w / 2; if (!draw) return w;
      DrawCircleV(Vector2{m, cy}, r * 0.78f, C(120, 120, 140)); DrawCircleV(Vector2{m, cy}, r * 0.5f, C(225, 225, 235));
      for (int i = -1; i <= 1; i += 2) DrawPoly(Vector2{m + (side ? i * r * 1.25f : 0), cy + (side ? 0 : i * r * 1.02f)}, 3, r * 0.42f, side ? (i < 0 ? 180.f : 0.f) : i * 90.f, GLOW);
      return w;
    }
    if (!kb) { const Btn b = t.k == Tip::OK ? Btn::A : t.k == Tip::Back ? Btn::B : t.k == Tip::Btn_ ? t.b : Btn::COUNT; const float w = glyphWidth(d, b, r); if (draw) drawGlyph(d, b, x + w / 2, cy, r); return w; }
    if (t.k == Tip::OK) return arrows ? key("ENTER", 104 * u) : key(keyLabel(DEV_KB0, 4), 44 * u);
    if (t.k == Tip::Back) return !both || !second ? key("ESC", 76 * u) : key(keyLabel(DEV_KB1, 5), 44 * u);
    if (t.k == Tip::Btn_) { const float w = glyphWidth(d, t.b, r * 1.25f); if (draw) drawGlyph(d, t.b, x + w / 2, cy - 2 * u, r * 1.25f); return w; }
    const bool side = t.k == Tip::Side; const int first = side ? 2 : 0;
    for (int i = 0; i < 2 && draw; i++) ui::keyCap(x + (22 + i * 50) * u, cy - 2 * u, 42 * u, 40 * u, arrows ? std::string() : keyLabel(DEV_KB0, first + i), CAP, false, 0, arrows ? first + i : -1);
    return 94 * u;
  };
  const bool mouse = kb && !both; const float mw = mouse ? 46 * u + ui::textWidth("OR CLICK", fs) + pad : 0;
  float w = pad * 0.4f + mw; for (const Tip& t : tips) w += cap(t, 0, 0, false) + 12 * u + ui::textWidth(t.text, fs) + pad;
  float x = (W - w) / 2, y = H - h - 6 * u;
  DrawRectangleRounded(Rectangle{x - pad * 0.4f, y, w + pad * 0.4f, h}, 0.5f, 8, C(20, 15, 40, 225));
  x += pad * 0.4f;
  for (const Tip& t : tips) { x += cap(t, x, y + h / 2, true) + 12 * u; ui::text(t.text, x, y + h / 2 - fs * 0.5f, fs, WHITE, ui::Left, NONE); x += ui::textWidth(t.text, fs) + pad; }
  if (mouse) {
    DrawRectangleRounded(Rectangle{x, y + 8 * u, 32 * u, 44 * u}, 0.9f, 10, WHITE); DrawRectangleRounded(Rectangle{x + 4 * u, y + 12 * u, 11 * u, 14 * u}, 0.6f, 6, C(255, 110, 140)); DrawRectangle((int)(x + 15 * u), (int)(y + 8 * u), (int)std::max(1.f, 2 * u), (int)(20 * u), INK);
    ui::text("OR CLICK", x + 46 * u, y + h / 2 - fs * 0.5f, fs, WHITE, ui::Left, NONE);
  }
}

// ---------------------------------------------------------------- the mouse
void App::hot(Rectangle r, int id, const std::string& name, float lo, float mid) { hotsNext.push_back({r, id, name, lo, mid}); }

const App::Hot* App::hotUnder(Vector2 m) const { for (size_t i = hots.size(); i-- > 0;) if (CheckCollisionPointRec(m, hots[i].r)) return &hots[i]; return nullptr; }

// pointing selects a row, clicking presses it; on a row with a value the left arrow goes down and everything else goes up
bool App::mouseRows(Nav& n, int& sel) {
  const Input::Mouse& m = input.mouse; if (!m.moved && !m.click) return false;
  const Hot* h = hotUnder(m.pos); if (!h) return false;
  if (sel != h->id) { sel = h->id; audio.play(Sfx::UiMove); }
  if (!m.click) return false;
  if (h->mid <= 0) n.a = true; else if (m.pos.x >= h->lo && m.pos.x < h->mid) n.left = true; else n.right = true;
  return true;
}

void App::menuRow(int id, Rectangle r, const std::string& label, const std::string& value, bool sel, bool arrows, ui::Icon ic) {
  float lo = 0, mid = 0;
  if (arrows) { const float h = r.height, v = value.back() == '%' ? h * 3.4f : std::min(ui::textWidth(value, h * 0.56f), r.width * 0.5f), right = r.x + r.width - h * 1.1f; mid = right - v * 0.5f; lo = right - v - h * 1.2f; }
  hot(r, id, label, lo, mid);
  ui::comicButton(r, label, value, ic == ui::Icon::None ? ui::iconForLabel(label) : ic, sel, arrows, timeS);
}

// ---------------------------------------------------------------- who plays with which keys, window focus
// one person at the keyboard gets both sets of keys; they are only split once two people sit there
void App::shareKeys() {
  int n0 = -1, n1 = -1;
  for (int i = 0; i < 2; i++) if (slot[i].joined && !slot[i].buddy) { if (slot[i].dev == DEV_KB0) n0 = i; if (slot[i].dev == DEV_KB1) n1 = i; }
  if (n1 >= 0 && n0 < 0) { slot[n1].dev = DEV_KB0; for (Player& p : game.pl) if (p.dev == DEV_KB1 && p.ctl == Ctl::Human) p.dev = DEV_KB0; n0 = n1; n1 = -1; }
  if (const bool both = n0 >= 0 && n1 >= 0; both != input.splitKeys) { input.splitKeys = both; for (int id : {DEV_KB0, DEV_KB1}) if (Device* d = input.find(id)) { input.readKeyboard(*d); navPrev[id] = d->frame; } }   // keys that are down now belong to nobody
}

void App::focusFrame(float dt) {
  static const bool pretendAway = std::getenv("CC_NOFOCUS") != nullptr;
  const bool was = focused; focused = args.outDir.empty() ? IsWindowFocused() : !pretendAway;
  input.mouseOn = focused && was;                       // the click that brings the window forward presses nothing
  if (!args.outDir.empty()) return;
  if (focused) { everFocused = true; return; }
  if (!everFocused && timeS < 4.f && (focusTry -= dt) <= 0) { focusTry = 0.35f; bringToFront(); }   // started from a terminal, macOS likes to open us behind it
  if (was && screen == Screen::Play && !practiceOn && !paused && !desk.frozen() && !args.bots) for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human && p.dev < 0) { pauseOpen(p.dev); break; }
}

void App::endDrawing() {
  if (!focused && !args.bots && hintDevice()->keyboard) {
    const float u = H / 1080.f, k = 1.f + std::sin(timeS * 5.f) * 0.03f, w = 900 * u * k, h = 230 * u * k;
    DrawRectangle(0, 0, W, H, C(20, 15, 40, 150));
    DrawRectangleRounded(Rectangle{(W - w) / 2 - 8 * u, (H - h) / 2 - 8 * u, w + 16 * u, h + 16 * u}, 0.4f, 10, INK); DrawRectangleRounded(Rectangle{(W - w) / 2, (H - h) / 2, w, h}, 0.4f, 10, C(60, 200, 110));
    ui::text("CLICK HERE TO PLAY", W / 2.f, H / 2.f - 44 * u * k, 88 * u * k, WHITE, ui::Center, INK, 6 * u);
  }
  EndDrawing();
}

// ---------------------------------------------------------------- in the game
void App::shareGlyphs() {
  const Device* d[2] = {nullptr, nullptr}; int n = 0;
  for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) d[n++] = input.find(p.dev);
  const ui::GlyphSet a = glyphsFor(d[0]), b = glyphsFor(d[1]); ui::setGlyphs(a, n == 2 ? &b : nullptr);
}

int App::lostPlayer() const { for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) { const Device* d = const_cast<Input&>(input).find(p.dev); if (!d || !d->connected) return p.idx; } return -1; }

void App::giveDevice(int i, int dev) {
  game.pl[i].dev = slot[i].dev = dev; slot[i].joined = true; slot[i].buddy = false;
  if (Device* d = input.find(dev)) navPrev[dev] = d->frame;
  if (lostPlayer() < 0) { disconnectedPause = false; paused = false; }
  audio.play(Sfx::Ding);
}

// alone and new here: grab, feed, crush, each with its button, gone once done
static const PCmd kFirst[3] = {PCmd::Grab, PCmd::Feed, PCmd::Crush};

bool App::firstGoal(V3& at, Btn& b) const {
  const Player* me = nullptr; for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) me = &p;
  if (!newHere || !me || me->st == PState::Cab || game.outcome != Outcome::Running) return false;
  b = Btn::A;
  if (me->held >= 0) { at = game.hopperPos(); return true; }
  if ((firstDone & 3) == 3) { at = game.hopperPos(); b = Btn::R; return true; }
  float best = 1e9f;                                        // loose trash near the truck, nobody's treasures
  for (const Item& it : game.items) {
    if (!it.alive || it.st != IState::Rest || it.h1 >= 0 || isPrecious(it.id) || it.fire > 0 || it.id == ItemId::Extinguisher) continue;
    if (const float d = distXZ(it.pos, me->pos) + 1.2f * distXZ(it.pos, game.tr.pos); d < best) { best = d; at = it.pos; }
  }
  return best < 1e8f;
}

void App::firstHints(float dt) {
  if (!newHere) return;
  if (!buddyMode || std::none_of(game.pl.begin(), game.pl.end(), [](const Player& p) { return p.joined && p.ctl == Ctl::Buddy; })) { newHere = false; return; }   // a friend is here now
  for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) {
    const bool near = p.st == PState::Walk && p.held < 0 && distXZ(p.pos, game.hopperPos()) < 3.5f;
    if (p.held >= 0) firstDone |= 1; if (p.fed > 0) firstDone |= 2; if (p.in.r && (near || p.st == PState::Cab)) firstDone |= 4;
  }
  for (int i = 0; i < 3; i++) if (firstDone >> i & 1) firstGone[i] += dt;
  if (game.introT <= 0 || game.t > 3.f) firstT += dt;
  if (firstDone == 7 && !cfg.hinted) { cfg.hinted = true; saveCfg(); }
  if ((firstDone == 7 && std::min({firstGone[0], firstGone[1], firstGone[2]}) > 1.f)) newHere = false;
}

void App::drawFirstHints() {
  if (!newHere) return;
  const float u = H / 1080.f, w = 170 * u, h = 200 * u; const Device* d = nullptr; for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) d = input.find(p.dev);
  static const char* word[3] = {"GRAB", "FEED", "CRUNCH"}; bool next = true; float y = H * 0.3f;
  // one short line: where to, and what to press there
  V3 at; Btn b;
  if (firstGoal(at, b)) {
    bool carry = false; for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) carry = p.held >= 0;
    const bool crush = b == Btn::R; const float fs = 46 * u, bh = 84 * u, by = H - 228 * u;
    const std::string a = crush ? "AT THE TRUCK:" : carry ? "BRING IT TO THE TRUCK:" : "GO TO THE ARROW:", z = crush ? "CRUNCH" : carry ? "FEED" : "GRAB";
    bool behind = false; const LastView& lv = lastView[0]; const V2 q = scene->project(lv.cam, at + V3{0, 1.5f, 0}, (int)lv.r.width, (int)lv.r.height, &behind);
    const int side = behind ? (q.x > W * 0.5f ? -1 : 1) : q.x < 0 ? -1 : q.x > W ? 1 : 0;
    if (!side) {                                            // the arrow is drawn over everything, so no tree or truck can hide it
      const float ax = clampf(q.x, 60 * u, W - 60 * u), ay = clampf(q.y, 190 * u, by - 40 * u) - std::fabs(std::sin(timeS * 4.f)) * 26 * u;
      for (int k = 0; k < 2; k++) { const float g = k ? 0 : 7 * u; const Color c = k ? GLOW : INK; DrawRectangleRec(Rectangle{ax - 16 * u - g, ay - 92 * u - g, 32 * u + 2 * g, 46 * u + 2 * g}, c); DrawTriangle(Vector2{ax, ay + 1.6f * g}, Vector2{ax + 42 * u + 1.6f * g, ay - 50 * u - g}, Vector2{ax - 42 * u - 1.6f * g, ay - 50 * u - g}, c); }
    }
    const float gw = glyphWidth(d, b, 28 * u), ta = ui::textWidth(a, fs), bw = ta + gw + ui::textWidth(z, fs) + 110 * u, bx = (W - bw) / 2;
    DrawRectangleRounded(Rectangle{bx - 5 * u, by - 5 * u, bw + 10 * u, bh + 10 * u}, 0.4f, 8, INK); DrawRectangleRounded(Rectangle{bx, by, bw, bh}, 0.38f, 8, GLOW);
    ui::text(a, bx + 32 * u, by + bh / 2 - fs / 2, fs, C(80, 30, 90), ui::Left, NONE); drawGlyph(d, b, bx + 54 * u + ta + gw / 2, by + bh / 2 - 2 * u, 28 * u); ui::text(z, bx + 76 * u + ta + gw, by + bh / 2 - fs / 2, fs, C(80, 30, 90), ui::Left, NONE);
    if (side) for (int k = 0; k < 2; k++) DrawPoly(Vector2{side < 0 ? bx - (50 + k * 40) * u : bx + bw + (50 + k * 40) * u, by + bh / 2}, 3, (36 + 5 * std::sin(timeS * 8.f)) * u, side < 0 ? 180.f : 0.f, GLOW);   // it is over there
  }
  if (firstT > 60.f) return;                                // the pictures go after the first minute, the line stays until everything is done
  for (int i = 0; i < 3; i++) {
    const bool done = firstDone >> i & 1; const float out = ui::easeOutBack(clampf(1.f - (firstGone[i] - 0.7f) * 3.f, 0.f, 1.f)); if (out <= 0.02f) continue;
    const bool now = next && !done; if (now) next = false; const float g = now ? (4 + 4 * std::sin(timeS * 6.f)) * u : 0, x = 26 * u - (1 - out) * 260 * u;
    DrawRectangleRounded(Rectangle{x - 5 * u - g, y - 5 * u - g, w + 10 * u + 2 * g, h + 10 * u + 2 * g}, 0.2f, 8, now ? GLOW : INK); DrawRectangleRounded(Rectangle{x, y, w, h}, 0.18f, 8, done ? C(150, 235, 165) : C(255, 248, 225));
    drawCmdIcon(kFirst[i], x + w / 2, y + 52 * u, 36 * u, C(70, 45, 115)); drawGlyph(d, practiceBtn(kFirst[i]), x + w / 2, y + 124 * u, 28 * u); ui::text(word[i], x + w / 2, y + 160 * u, 32 * u, C(70, 45, 115), ui::Center, NONE);
    y += (h + 22 * u) * out;
  }
}

// the game's keys in one column, for the pause and crew screens
void App::drawControls(const Device* d, float x, float y, float u) {
  static const struct { Btn b; const char* w; } row[] = {{Btn::COUNT, "WALK"}, {Btn::A, "GRAB, FEED, DRIVE"}, {Btn::B, "THROW, BRAKE"}, {Btn::Z, "RUN, DIVE"}, {Btn::R, "CRUNCH, SPRAY"}, {Btn::L, "LIFT"}, {Btn::CU, "HONK"}, {Btn::CD, "IN / OUT OF THE TRUCK"}, {Btn::CR, "LOOK AROUND"}};
  for (const auto& r : row) { drawGlyph(d, r.b, x, y, (r.b == Btn::COUNT ? 34 : 25) * u); ui::text(r.w, x + 52 * u, y - 15 * u, 30 * u, WHITE, ui::Left, INK, 3 * u); y += (r.b == Btn::COUNT ? 74 : 64) * u; }
}

}  // namespace cc
