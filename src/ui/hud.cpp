#include "ui/hud.hpp"
#include "ui/draw.hpp"
#include "render/phone_fx.hpp"
#include <algorithm>
#include <cstdio>

namespace cc::ui {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }

void drawFace(float cx, float cy, float r, Color body, float stab, bool panic, float time, float ex, float ey) {
  Color dk{20, 15, 40, 255};
  float sh = panic ? std::sin(time * 40.f) * r * 0.06f : 0.f;
  cx += sh;
  DrawCircle((int)cx, (int)cy + 3, r + 4, dk);
  Color bc = stab < 35 ? mixcol(body, C(255, 80, 70), 0.4f + 0.2f * std::sin(time * 10.f)) : body;
  DrawCircle((int)cx, (int)cy, r, bc);
  DrawCircle((int)(cx - r * 0.3f), (int)(cy - r * 0.45f), r * 0.28f, withAlpha(WHITE, 0.25f));
  float er = r * 0.36f;
  for (int s = -1; s <= 1; s += 2) {
    float ex0 = cx + s * r * 0.38f, ey0 = cy - r * 0.18f;
    DrawCircle((int)ex0, (int)ey0 + 2, er + 3, dk);
    DrawCircle((int)ex0, (int)ey0, er, WHITE);
    float pr = er * (panic ? 0.28f : 0.42f);
    DrawCircle((int)(ex0 + ex * er * 0.5f), (int)(ey0 + ey * er * 0.5f), pr, dk);
  }
  float my = cy + r * 0.5f;
  if (panic || stab < 25) { DrawEllipse((int)cx, (int)my, r * 0.3f, r * 0.2f, C(90, 20, 40)); }
  else if (stab < 55) DrawLineEx(Vector2{cx - r * 0.3f, my}, Vector2{cx + r * 0.3f, my + r * 0.05f}, r * 0.1f, dk);
  else DrawCircleSectorLines(Vector2{cx, my - r * 0.2f}, r * 0.4f, 120.f, 240.f, 10, dk);
  if (stab < 55) { float sw = std::fmod(time * 1.2f, 1.f); DrawCircle((int)(cx + r * 0.85f), (int)(cy - r * 0.4f + sw * r), r * 0.12f, C(120, 200, 255, (int)(255 * (1 - sw)))); }
}

static V3 anchorPos(const Game& g, const Bubble& b, bool& ok) {
  ok = true;
  if (b.anchor == -1) return b.pos;
  if (b.anchor >= 0 && b.anchor < 2) return g.pl[b.anchor].pos + V3{0, 2.9f, 0};
  if (b.anchor == 100) return g.tr.pos + V3{0, 5.2f, 1.f};
  if (b.anchor >= 200 && b.anchor < 300) { int i = b.anchor - 200; if (i < (int)g.res.size()) return g.res[i].pos + V3{0, 2.6f, 0}; }
  if (b.anchor >= 300) { int i = b.anchor - 300; if (i < (int)g.actors.size()) return g.actors[i].pos + V3{0, 2.2f, 0}; }
  ok = false;
  return V3{0, 0, 0};
}

// ---------------------------------------------------------------- layout
// Everything shared by the crew (stability, score, route, tummy gauges, GARY) is drawn ONCE for the whole
// screen, centred across the split. Each view only draws what is personal: prompts, name tag, speech.
HudLayout computeLayout(const Game& g, Rectangle full, int nViews, bool vertical) {
  HudLayout L;
  L.S = clampf(std::min(full.width / 1920.f, full.height / 1080.f), 0.55f, 1.5f);
  float S = L.S;
  L.nViews = nViews; L.vertical = vertical;
  float dw = std::min(full.width * (nViews == 2 && !vertical ? 0.60f : 0.50f), 1040.f * S), dh = 104.f * S;
  float cx = full.x + full.width * 0.5f;
  float dy = vertical && nViews == 2 ? full.y + full.height * 0.5f - dh * 0.5f : full.y + 14.f * S;
  L.dash = Rectangle{cx - dw / 2, dy, dw, dh};
  bool showGary = g.autoMode() && !g.tr.panic;
  L.gary = showGary ? Rectangle{cx - 190.f * S, dy + dh + 8.f * S, 380.f * S, 72.f * S} : Rectangle{cx, dy + dh, 0, 0};
  float gw = 330.f * S, gh = (g.tr.rumble > 0.05f ? 92.f : 56.f) * S;
  bool centre = nViews == 2 && !vertical;
  float gx = centre ? cx - gw / 2 : full.x + full.width - gw - 22.f * S;
  L.gauges = Rectangle{gx, full.y + full.height - gh - 20.f * S, gw, gh};
  bool dialOn = !g.tr.hv.empty() || g.tr.needle > 0.01f;
  float r = 66.f * S;
  L.dial = dialOn ? Rectangle{gx + gw / 2 - r, L.gauges.y - 2 * r - 56.f * S, 2 * r, 2 * r + 30.f * S} : Rectangle{0, 0, 0, 0};
  return L;
}

static bool hit(Rectangle a, Rectangle b) { return a.width > 0 && b.width > 0 && CheckCollisionRecs(a, b); }

void drawShared(const Game& g, Rectangle full, const HudLayout& L, float time) {
  float S = L.S;
  if (g.tr.exploded) return;      // the blast is the whole show: no dials, no countdown, nothing in the way of KABLAMMO
  Color truckCol = kPaints[g.tr.style.paint % PAINT_COUNT].c;
  // ---- dashboard plate: score | stability + route
  {
    Rectangle d = L.dash;
    DrawRectangleRounded(Rectangle{d.x - 4 * S, d.y - 4 * S, d.width + 8 * S, d.height + 8 * S}, 0.28f, 10, C(20, 15, 40, 235));
    DrawRectangleRounded(d, 0.26f, 10, C(52, 58, 96, 245));
    // score block
    float pad = 12.f * S;
    Rectangle sb{d.x + pad, d.y + pad, 236.f * S, d.height - 2 * pad};
    panel(sb, C(255, 248, 225), 0.3f, C(20, 15, 40), 3.f);
    drawStar(sb.x + 32 * S, sb.y + 32 * S, 22 * S, C(255, 200, 40));
    text(std::to_string(g.score), sb.x + 62 * S, sb.y + 2 * S, 48 * S, C(60, 40, 90), Left, C(0, 0, 0, 0));
    float q = g.quota > 0 ? clampf((float)g.score / g.quota, 0.f, 1.f) : 0.f;
    bar(Rectangle{sb.x + 14 * S, sb.y + sb.height - 18 * S, sb.width - 28 * S, 9 * S}, q, q >= 1.f ? C(255, 210, 60) : C(120, 200, 255));
    if (g.combo > 1) text("x" + std::to_string(g.combo), sb.x + sb.width - 14 * S, sb.y + 4 * S, 34 * S, C(255, 110, 60), Right);
    // stability
    float x0 = sb.x + sb.width + 58 * S, x1 = d.x + d.width - pad;
    float by = d.y + pad + 4 * S, bh = 28 * S;
    float stab = g.tr.stab / tune::STAB_MAX;
    Color fill = stab > 0.55f ? C(90, 220, 90) : (stab > 0.28f ? C(255, 200, 50) : C(255, 70, 60));
    if (stab < 0.28f && std::fmod(time, 0.4f) < 0.2f) fill = C(255, 140, 120);
    bar(Rectangle{x0, by, x1 - x0, bh}, stab, fill);
    drawFace(x0 - 6 * S, by + bh / 2, 30 * S, truckCol, g.tr.stab, g.tr.panic, time, g.tr.eyeX, g.tr.eyeY);
    text("TRUCK HEALTH", x0 + 34 * S, by + 1 * S, 24 * S, WHITE, Left, C(20, 15, 40), 2.5f * S);
    // route
    float ry = d.y + d.height - pad - 20 * S, rh = 14 * S;
    float rw = x1 - x0 - 170 * S;
    float prog = clampf(g.tr.s / (g.world.dumpS + 20.f), 0.f, 1.f);
    DrawRectangleRounded(Rectangle{x0 - 2, ry - 2, rw + 4, rh + 4}, 0.5f, 6, C(20, 15, 40));
    DrawRectangleRounded(Rectangle{x0, ry, rw, rh}, 0.5f, 6, C(70, 90, 120));
    DrawRectangleRounded(Rectangle{x0, ry, std::max(rh, rw * prog), rh}, 0.5f, 6, C(255, 170, 60));
    for (const Stop& st : g.world.stops) {
      float f = clampf(st.s / (g.world.dumpS + 20.f), 0.f, 1.f);
      bool done = g.world.lots[st.lot].served;
      DrawCircle((int)(x0 + rw * f), (int)(ry + rh / 2), 5.5f * S, done ? C(110, 230, 110) : C(255, 255, 255));
      DrawCircleLines((int)(x0 + rw * f), (int)(ry + rh / 2), 5.5f * S, C(20, 15, 40));
    }
    DrawRectangle((int)(x0 + rw - 3), (int)(ry - 8 * S), 4, (int)(30 * S), C(255, 255, 255));
    DrawTriangle(Vector2{x0 + rw - 3, ry - 8 * S}, Vector2{x0 + rw + 14 * S, ry - 2 * S}, Vector2{x0 + rw - 3, ry + 4 * S}, C(235, 60, 70));
    drawFace(x0 + rw * prog, ry + rh / 2, 12 * S, truckCol, 100, false, time, 0, 0);
    text(std::to_string(g.housesServed) + "/" + std::to_string(g.nHouses) + " HOUSES", x1, ry - 5 * S, 22 * S, WHITE, Right);
  }
  // ---- GARY: countdown ring or "is driving"
  if (L.gary.width > 0) {
    Rectangle gr = L.gary;
    float cx = gr.x + gr.width / 2;
    if (g.tr.ap == Ap::Park && g.tr.countdown > 0 && !g.zg.on) {
      float f = g.tr.waitTotal > 0 ? clampf(g.tr.countdown / g.tr.waitTotal, 0.f, 1.f) : 0.f;
      float r = 30 * S, x = gr.x + r + 8 * S, y = gr.y + gr.height / 2;
      panel(gr, C(40, 55, 85, 235), 0.5f, C(20, 15, 40), 3.f);
      DrawCircle((int)x, (int)y, r + 3, C(20, 15, 40));
      DrawCircle((int)x, (int)y, r, C(24, 34, 60));
      DrawCircleSector(Vector2{x, y}, r * 0.94f, -90.f, -90.f + 360.f * f, 32, f < 0.25f ? C(255, 90, 70) : C(120, 255, 210));
      DrawCircle((int)x, (int)y, r * 0.64f, C(40, 55, 85));
      text(std::to_string((int)std::ceil(g.tr.countdown)), x, y - 16 * S, 32 * S, WHITE, Center);
      text("GARY LEAVES IN", gr.x + 2 * r + 24 * S, y - 14 * S, 24 * S, C(140, 255, 220), Left, C(0, 0, 0, 0));
    } else if (g.tr.ap == Ap::Drive) {
      Rectangle p{cx - 175 * S, gr.y + 12 * S, 350 * S, 44 * S};
      panel(p, C(40, 55, 85, 235), 0.5f, C(90, 255, 200), 3.f);
      text("GARY-9000 IS DRIVING", cx, p.y + 8 * S, 26 * S, C(140, 255, 220), Center, C(0, 0, 0, 0));
    }
  }
  // ---- tummy + rumble gauges
  {
    Rectangle gr = L.gauges;
    DrawRectangleRounded(Rectangle{gr.x - 4 * S, gr.y - 4 * S, gr.width + 8 * S, gr.height + 8 * S}, 0.3f, 10, C(20, 15, 40, 235));
    DrawRectangleRounded(gr, 0.28f, 10, C(52, 58, 96, 245));
    float lw = 92.f * S, bx = gr.x + lw + 12 * S, bw = gr.width - lw - 26 * S, bh = 22 * S;
    float f = clampf(g.tr.fill, 0.f, 1.2f);
    Color fc = f > 0.85f ? C(255, 90, 70) : (f > 0.6f ? C(255, 200, 60) : C(130, 220, 120));
    float y1 = gr.y + 17 * S;
    text("FULL", gr.x + 16 * S, y1 - 2 * S, 22 * S, WHITE, Left);
    bar(Rectangle{bx, y1, bw, bh}, std::min(1.f, f), fc, C(30, 34, 60));
    float rr = clampf(g.tr.rumble, 0.f, 1.f);
    if (rr > 0.05f) {
      float y2 = y1 + 36 * S, shake = std::sin(time * 40.f) * rr * 3 * S;
      text("RUMBLE", gr.x + 16 * S + shake, y2 - 2 * S, 22 * S, C(255, 210, 120), Left);
      bar(Rectangle{bx + shake, y2, bw, bh}, rr, rr > 0.7f ? C(255, 80, 60) : C(255, 160, 60), C(60, 42, 50));
    }
  }
  // ---- crusher dial
  if (L.dial.width > 0) {
    float r = L.dial.width / 2, x = L.dial.x + r, y = L.dial.y + r;
    DrawCircle((int)x, (int)y, r + 5, C(20, 15, 40));
    DrawCircle((int)x, (int)y, r, C(45, 50, 80));
    DrawCircleSector(Vector2{x, y}, r * 0.92f, -90 + 0.38f * 360.f - 180.f, -90 + 0.62f * 360.f - 180.f, 14, C(110, 230, 120));
    float na = (g.tr.needle - 0.5f) * 3.1416f;
    DrawLineEx(Vector2{x, y}, Vector2{x + std::sin(na * 2.f) * r * 0.9f, y - std::cos(na * 2.f) * r * 0.9f}, 6 * S, C(255, 235, 90));
    DrawCircle((int)x, (int)y, 9 * S, C(255, 235, 90));
    text("CRUNCH!", x, y + r + 4 * S, 24 * S, WHITE, Center);
    buttonIcon(Btn::R, x + r - 4 * S, y - r * 0.85f, 20 * S);
  }
  // ---- panic: the big shout across the whole screen
  if (g.tr.panic && !g.tr.exploded) {
    float pp = std::fabs(std::sin(time * 8.f));
    float cx = full.x + full.width / 2, y = full.y + full.height * 0.3f;
    text(std::to_string((int)std::ceil(std::max(0.f, g.tr.panicT))), cx, y, 150 * S * (1.f + pp * 0.15f), C(255, 80, 70), Center, C(255, 255, 255), 6.f * S);
    text("WHACK THE ENGINE!", cx, y + 168 * S, 48 * S, C(255, 240, 90), Center);
    buttonIcon(Btn::R, cx, y + 252 * S, 30 * S);
  }
}

// small helper to keep screen-space labels from landing on each other
struct Placer {
  std::vector<Rectangle> used;
  bool free(Rectangle r) const { for (const Rectangle& u : used) if (CheckCollisionRecs(u, r)) return false; return true; }
  // tries to move `r` upward (then downward) until it is free; false when it can't be placed
  bool place(Rectangle& r, float step) {
    for (int i = 0; i < 6; i++) { Rectangle t = r; t.y -= step * i; if (free(t)) { r = t; used.push_back(r); return true; } if (i > 0) { t = r; t.y += step * i; if (free(t)) { r = t; used.push_back(r); return true; } } }
    return false;
  }
};

void drawView(Scene& sc, const Game& g, Rectangle vp, int player, const Camera3D& cam, float time, const HudLayout& L) {
  BeginScissorMode((int)vp.x, (int)vp.y, (int)vp.width, (int)vp.height);
  float S = L.S;
  int W = (int)vp.width, Hh = (int)vp.height;
  auto proj = [&](V3 p, bool& behind) { V2 s = sc.project(cam, p, W, Hh, &behind); return V2{vp.x + s.x, vp.y + s.y}; };
  const Player& me = g.pl[player];
  Placer placer;
  // the shared panels are obstacles for everything below
  for (Rectangle r : {L.dash, L.gary, L.gauges, L.dial}) if (r.width > 0) { r.x -= 6 * S; r.y -= 6 * S; r.width += 12 * S; r.height += 12 * S; placer.used.push_back(r); }
  // the truck is the thing everyone looks at: keep labels off the player's own head too
  {
    bool behind; V2 s = proj(me.pos + V3{0, 1.4f, 0}, behind);
    if (!behind) placer.used.push_back(Rectangle{s.x - 40 * S, s.y - 70 * S, 80 * S, 140 * S});
  }
  // ---- house signs near the camera: nearest first, skipped when they would overlap ----
  {
    struct Sg { float d; V2 s; const char* t; };
    std::vector<Sg> signs;
    for (size_t i = 0; i < g.world.lots.size(); i++) {
      const Lot& l = g.world.lots[i];
      if (l.stop < 0 || distXZ(l.center, cam.position) > 30.f) continue;
      V3 sp = toWorld(V3{-l.hw * 0.5f, 1.6f, l.hd + 3.6f}, l.center, l.yaw);
      bool behind; V2 s = proj(sp, behind);
      if (behind || s.x < vp.x + 20 || s.x > vp.x + vp.width - 20 || s.y < vp.y + 20 || s.y > vp.y + vp.height - 20) continue;
      signs.push_back({distXZ(l.center, cam.position), s, houseSign(l.sign)});
    }
    std::sort(signs.begin(), signs.end(), [](const Sg& a, const Sg& b) { return a.d < b.d; });
    for (const Sg& sg : signs) {
      float fs = clampf(21.f * S * (28.f / std::max(14.f, sg.d)) * 1.15f, 13.f * S, 22.f * S);
      float w = textWidth(sg.t, fs) + 14 * S;
      Rectangle r{sg.s.x - w / 2, sg.s.y - fs, w, fs * 1.4f};
      if (!placer.free(r)) continue;
      placer.used.push_back(r);
      DrawRectangleRounded(r, 0.3f, 6, C(252, 246, 225));
      DrawRectangleRoundedLines(r, 0.3f, 6, C(60, 40, 30));
      text(sg.t, sg.s.x, r.y + fs * 0.12f, fs, C(70, 40, 30), Center, C(0, 0, 0, 0));
    }
  }
  // ---- hint label on the nearest grabbable ----
  if (me.hintItem >= 0 && me.hintItem < (int)g.items.size() && g.items[me.hintItem].alive && me.held < 0) {
    const Item& it = g.items[me.hintItem];
    bool behind; V2 s = proj(it.pos + V3{0, itemDef(it.id).h + 0.9f, 0}, behind);
    if (!behind) {
      float fs = 24.f * S;
      std::string nm = itemDef(it.id).name;
      float w = textWidth(nm, fs) + 16 * S;
      Rectangle r{s.x - w / 2, s.y - fs * 1.5f, w, fs * 1.5f};
      DrawTriangle(Vector2{s.x - 8 * S, s.y}, Vector2{s.x + 8 * S, s.y}, Vector2{s.x, s.y + 12 * S}, C(20, 15, 40));
      panel(r, C(255, 250, 230), 0.4f, C(20, 15, 40), 2.f);
      text(nm, s.x, r.y + fs * 0.1f, fs, C(50, 30, 60), Center, C(0, 0, 0, 0));
      placer.used.push_back(r);
    }
  }
  // ---- comic pops ----
  for (const PopText& p : sc.pops) {
    bool behind; V2 s = proj(p.p, behind);
    if (behind) continue;
    float u = 1.f - p.life / p.max;
    float pop = u < 0.15f ? 1.f + std::sin(u / 0.15f * 3.1416f) * 0.4f : 1.f;
    float fs = (34.f + p.scale * 14.f) * S * pop * (u < 0.08f ? u / 0.08f : 1.f);
    float a = u > 0.7f ? 1.f - (u - 0.7f) / 0.3f : 1.f;
    Color c = withAlpha(p.c, a);
    float w = textWidth(p.text, fs);
    float mg = 10.f * S + fs * 0.12f;
    if (w + 2 * mg < vp.width) s.x = clampf(s.x, vp.x + w / 2 + mg, vp.x + vp.width - w / 2 - mg);
    s.y = clampf(s.y, vp.y + fs * 1.2f, vp.y + vp.height - fs * 1.4f);
    Rectangle r{s.x - w / 2, s.y - fs * 0.6f, w, fs * 1.1f};
    // stagger overlapping pops vertically instead of printing them on top of each other
    bool ok = false;
    for (int i = 0; i < 6 && !ok; i++) { Rectangle t = r; t.y -= fs * 1.0f * i; bool clash = false; for (const Rectangle& u2 : placer.used) if (CheckCollisionRecs(u2, t) && !(u2.width == 80 * S && u2.height == 140 * S)) { clash = true; break; } if (!clash) { r = t; ok = true; } }
    if (!ok) continue;
    placer.used.push_back(r);
    rlPushMatrix();
    rlTranslatef(s.x, r.y + fs * 0.55f, 0); rlRotatef(p.rot * 57.3f, 0, 0, 1); rlTranslatef(-s.x, -(r.y + fs * 0.55f), 0);
    text(p.text, s.x, r.y, fs, c, Center, withAlpha(C(40, 10, 60), a), std::max(3.f, fs * 0.1f));
    rlPopMatrix();
  }
  // ---- speech bubbles ----
  V3 showAt; const bool showing = consequenceShow(g, showAt) != 0;   // a phone decision has the stage for its first seconds
  if (!g.tr.exploded && !showing) for (const Bubble& b : g.bubbles) {
    bool ok; V3 wp = anchorPos(g, b, ok);
    if (!ok) continue;
    float u = b.t / b.life;
    if (u >= 1.f) continue;
    bool behind; V2 s = proj(wp, behind);
    if (behind || s.x < vp.x - 200 || s.x > vp.x + vp.width + 200) continue;
    float sc2 = u < 0.08f ? u / 0.08f : (u > 0.9f ? 1.f - (u - 0.9f) / 0.1f : 1.f);
    float fs = (b.gary ? 27.f : 26.f) * S * (0.6f + 0.4f * sc2);
    float sy = s.y - std::sin(u * 3.f) * 4.f;
    float w = textWidth(b.text, fs) + fs * 1.2f;
    float x = clampf(s.x, vp.x + w * 0.5f + 8, vp.x + vp.width - w * 0.5f - 8);
    float topLimit = vp.y + 12 * S + fs * 1.2f;
    for (Rectangle d : {L.dash, L.gary}) if (d.width > 0 && x + w / 2 > d.x - 10 * S && x - w / 2 < d.x + d.width + 10 * S) topLimit = std::max(topLimit, d.y + d.height + fs * 1.4f + 10 * S);
    float y = clampf(sy, topLimit, vp.y + vp.height - 20);
    if (sc2 > 0.05f) speechBubble(b.text, x, y, fs, b.gary, WHITE, b.icon);
  }
  // ---- arrow to the truck when it is off screen ----
  {
    bool behind; V2 s = proj(g.tr.pos + V3{0, 2.5f, 0}, behind);
    float m = 70.f * S;
    bool off = behind || s.x < vp.x + m || s.x > vp.x + vp.width - m || s.y < vp.y + m || s.y > vp.y + vp.height - m;
    if (off && me.st != PState::Cab) {
      V2 c{vp.x + vp.width * 0.5f, vp.y + vp.height * 0.5f};
      V2 d{s.x - c.x, s.y - c.y};
      if (behind) { d.x = -d.x; d.y = -d.y; if (std::fabs(d.x) < 1 && std::fabs(d.y) < 1) d = V2{0, 1}; }
      float k = std::min((vp.width * 0.5f - m) / std::max(1.f, std::fabs(d.x)), (vp.height * 0.5f - m) / std::max(1.f, std::fabs(d.y)));
      V2 p{c.x + d.x * k, c.y + d.y * k};
      float ang = std::atan2(d.y, d.x);
      float pulse = 1.f + std::sin(time * 8.f) * 0.08f;
      float r = 30.f * S * pulse;
      // never park the arrow under the shared panels
      for (Rectangle ex : {L.dash, L.gary, L.gauges, L.dial}) {
        if (ex.width <= 0) continue;
        Rectangle q{p.x - r - 26 * S, p.y - r - 26 * S, 2 * r + 52 * S, 2 * r + 52 * S};
        if (hit(q, ex)) { if (p.y < ex.y + ex.height * 0.5f) p.y = ex.y + ex.height + r + 30 * S; else p.y = ex.y - r - 34 * S; }
      }
      p.x = clampf(p.x, vp.x + r + 30 * S, vp.x + vp.width - r - 30 * S);
      p.y = clampf(p.y, vp.y + r + 30 * S, vp.y + vp.height - r - 30 * S);
      DrawCircle((int)p.x, (int)p.y, r + 4, C(20, 15, 40));
      DrawCircle((int)p.x, (int)p.y, r, kPaints[g.tr.style.paint % PAINT_COUNT].c);
      drawFace(p.x, p.y, r * 0.8f, kPaints[g.tr.style.paint % PAINT_COUNT].c, 100, false, time, 0, 0);
      float ax = p.x + std::cos(ang) * (r + 16 * S), ay = p.y + std::sin(ang) * (r + 16 * S);
      Vector2 a{ax + std::cos(ang) * 15 * S, ay + std::sin(ang) * 15 * S};
      Vector2 b{ax + std::cos(ang + 2.4f) * 15 * S, ay + std::sin(ang + 2.4f) * 15 * S};
      Vector2 cc{ax + std::cos(ang - 2.4f) * 15 * S, ay + std::sin(ang - 2.4f) * 15 * S};
      DrawTriangle(a, cc, b, C(255, 220, 60));
      DrawTriangleLines(a, cc, b, C(20, 15, 40));
      int dm = (int)(distXZ(me.pos, g.tr.pos));
      text(std::to_string(dm) + "m", p.x, p.y + r + 6 * S, 21 * S, WHITE, Center);
    }
  }
  // ---- tug of war with an angry neighbour: mash A! ----
  if (me.st == PState::Tug) {
    const Resident* rr = nullptr;
    for (const Resident& r : g.res) if (r.st == ResState::Tug && r.thief == me.idx) rr = &r;
    if (rr) {
      float bw = std::min(vp.width * 0.7f, 420 * S), bh = 30 * S;
      float bx = vp.x + (vp.width - bw) * 0.5f, by = vp.y + vp.height * 0.2f;
      float pulse = 1.f + std::sin(time * 18.f) * 0.06f;
      DrawRectangleRounded(Rectangle{bx - 5 * S, by - 5 * S, bw + 10 * S, bh + 10 * S}, 0.5f, 8, C(20, 15, 40));
      DrawRectangleRounded(Rectangle{bx, by, bw, bh}, 0.5f, 8, C(230, 70, 60));
      float fw = bw * clampf(rr->tug, 0.04f, 0.96f);
      DrawRectangleRounded(Rectangle{bx, by, fw, bh}, 0.5f, 8, C(90, 215, 120));
      float kx = bx + fw;
      DrawCircle((int)kx, (int)(by + bh / 2), bh * 0.72f * pulse, C(20, 15, 40));
      DrawCircle((int)kx, (int)(by + bh / 2), bh * 0.56f * pulse, C(255, 225, 90));
      Color pc = kPaints[me.col % PAINT_COUNT].c;
      DrawCircle((int)(bx - 26 * S), (int)(by + bh / 2), 22 * S, C(20, 15, 40)); DrawCircle((int)(bx - 26 * S), (int)(by + bh / 2), 18 * S, pc);
      DrawCircle((int)(bx + bw + 26 * S), (int)(by + bh / 2), 22 * S, C(20, 15, 40)); DrawCircle((int)(bx + bw + 26 * S), (int)(by + bh / 2), 18 * S, C(240, 90, 70));
      text("MASH", bx + bw * 0.5f - 34 * S, by + bh + 8 * S, 34 * S * pulse, WHITE, Center);
      buttonIcon(Btn::A, bx + bw * 0.5f + 52 * S, by + bh + 28 * S, 24 * S * pulse);
    }
  }
  // ---- prompts (bottom centre of this view) ----
  if (g.outcome == Outcome::Running && me.nPrompts > 0 && me.ctl == Ctl::Human) {
    float ph = 64 * S, gap = 12 * S, total = -gap;
    auto word = [&](int i) { return me.st == PState::Cab && me.prompts[i].btn == Btn::A ? "GO" : icoLabel(me.prompts[i].ico); };
    auto width = [&](int i) { return 82 * S + buttonWidth(me.prompts[i].btn, 23 * S) + textWidth(word(i), 27 * S); };   // as wide as its button and its word
    for (int i = 0; i < me.nPrompts; i++) total += width(i) + gap;
    float x = vp.x + vp.width * 0.5f - total / 2, y = vp.y + vp.height - ph - 24 * S;
    for (int i = 0; i < me.nPrompts; i++) {
      const PromptSlot& ps = me.prompts[i];
      Rectangle r{x, y, width(i), ph};
      x += r.width + gap;
      DrawRectangleRounded(Rectangle{r.x + 3 * S, r.y + 5 * S, r.width, r.height}, 0.5f, 10, C(20, 15, 40, 120));
      panel(r, C(255, 250, 235, 245), 0.5f, C(20, 15, 40), 3.f);
      const float bw = buttonWidth(ps.btn, 23 * S), bx = r.x + 14 * S + bw;
      buttonIcon(ps.btn, bx - bw / 2, r.y + ph / 2, 23 * S);
      pictogram(ps.ico, bx + 25 * S, r.y + ph / 2, 19 * S, C(60, 40, 100));
      text(word(i), bx + 51 * S, r.y + ph / 2 - 14 * S, 27 * S, C(60, 40, 100), Left, C(0, 0, 0, 0));
    }
    if (me.held >= 0 && me.held < (int)g.items.size()) {
      std::string nm = itemDef(g.items[me.held].id).name;
      text(nm, vp.x + vp.width * 0.5f, y - 38 * S, 28 * S, WHITE, Center);
    }
  }
  if (g.outcome == Outcome::Running && me.ctl == Ctl::Human && g.pullingBig(me)) {   // how far out it is: a bar that fills, nothing to read
    const float pr = sat(g.up.things[g.up.thing[me.idx]].prog), bw = 300 * S, bh = 30 * S, bx = vp.x + (vp.width - bw) / 2, by = vp.y + vp.height - 138 * S;
    panel(Rectangle{bx, by, bw, bh}, C(20, 15, 40, 220), 0.5f, C(20, 15, 40), 3.f);
    if (pr > 0.04f) DrawRectangleRounded(Rectangle{bx + 4 * S, by + 4 * S, (bw - 8 * S) * pr, bh - 8 * S}, 0.5f, 8, pr > 0.75f ? C(150, 240, 90) : C(255, 200, 60));
  }
  // ---- who am I: name tag, bottom-left of the view ----
  {
    const CharDef& cd = charDef(me.ch);
    Color pc = kPaints[me.col % PAINT_COUNT].c;
    std::string nm = (player == 0 ? "P1 " : "P2 ") + std::string(cd.name);
    if (me.kid) nm += "  (KID MODE)";
    float fs = 25 * S;
    float w = textWidth(nm, fs) + 24 * S;
    bool rightView = L.nViews == 2 && !L.vertical && vp.x > 10;
    float tx = rightView ? vp.x + vp.width - w - 18 * S : vp.x + 18 * S;
    Rectangle r{tx, vp.y + vp.height - fs * 1.7f - 18 * S, w, fs * 1.5f};
    DrawRectangleRounded(r, 0.5f, 8, C(20, 15, 40, 200));
    DrawCircle((int)(r.x + 14 * S), (int)(r.y + r.height / 2), 6 * S, pc);
    text(nm, r.x + 26 * S, r.y + fs * 0.06f, fs, WHITE, Left, C(0, 0, 0, 0));
  }
  // ---- splat overlay (pigeon!) ----
  if (sc.screenSplat[player] > 0) {
    float left = sc.screenSplat[player], total = sc.splatTotal[player], age = total - left, size = total < 2.5f ? 0.55f : 1.f;
    float in = sat(age / 0.12f), out = sat(left / 0.5f);
    float k = S * size * in * out * (1.f + 0.18f * std::exp(-age * 7.f) * std::cos(age * 26.f));   // slaps on with a wobble, shrinks away
    // off-centre, towards the upper outer corner, so the player stays visible
    float px = vp.x + vp.width * (player == 0 ? 0.26f : 0.74f), py = vp.y + vp.height * 0.36f + age * 16.f * S;
    static const float arm[11] = {1.5f, 1.1f, 1.7f, 1.2f, 1.45f, 1.05f, 1.65f, 1.15f, 1.4f, 1.25f, 1.6f};
    auto layer = [&](float grow, Color c) {   // one silhouette: body, splash arms with round ends, rounded drips
      DrawCircleV({px, py}, 74 * k + grow, c);
      for (int n = 0; n < 11; n++) {
        float an = n * 2.f * PI / 11.f + 0.2f, d = 74 * k * arm[n];
        Vector2 tip{px + std::cos(an) * d, py + std::sin(an) * d * 0.85f};
        DrawLineEx({px, py}, tip, 26 * k + grow * 2, c);
        DrawCircleV(tip, (13 + 7 * (n % 3)) * k + grow, c);
      }
      for (int n = 0; n < 3; n++) {
        float x = px + (n - 1) * 44 * k, len = (70 + age * (26 + 14 * ((n * 2) % 3))) * k, w = (11 + 4 * (n == 1)) * k;
        DrawLineEx({x, py}, {x, py + len}, w * 2 + grow * 2, c);
        DrawCircleV({x, py + len}, w * 1.35f + grow, c);
      }
    };
    layer(5 * k, C(40, 34, 62));
    layer(0, C(250, 250, 242));
    DrawEllipse((int)(px + 6 * k), (int)(py + 8 * k), 40 * k, 31 * k, C(150, 168, 84));
    DrawEllipse((int)(px + 1 * k), (int)(py + 2 * k), 24 * k, 17 * k, C(184, 198, 116));
    DrawCircleV({px - 34 * k, py - 34 * k}, 9 * k, WHITE);
  }
  EndScissorMode();
}

void drawBanner(const Game& g, Rectangle full, float time, bool solo) {
  float S = std::min(full.width / 1920.f, full.height / 1080.f) * 1.0f;
  float cx = full.x + full.width / 2;
  const Mood& m = mood(g.cfg.shift);
  if (g.outcome == Outcome::Running && g.introT < 4.2f) {
    float t = g.introT;
    float in = smooth(t / 0.5f), out = 1.f - smooth((t - 3.4f) / 0.8f);
    float a = std::min(in, out);
    float y = full.y + full.height * 0.3f - (1.f - in) * 80 * S;
    text("SHIFT " + std::to_string(g.cfg.shift), cx, y, 150 * S, withAlpha(C(255, 225, 70), a), Center, withAlpha(C(40, 10, 60), a), 9.f * S);
    text(m.name, cx, y + 160 * S, 66 * S, withAlpha(WHITE, a), Center, withAlpha(C(40, 10, 60), a), 5.f * S);
    text(m.subtitle, cx, y + 240 * S, 34 * S, withAlpha(C(255, 240, 200), a), Center, withAlpha(C(40, 10, 60), a), 3.f * S);
    text(g.world.street, cx, y + 290 * S, 38 * S, withAlpha(C(150, 255, 220), a), Center, withAlpha(C(40, 10, 60), a), 3.f * S);
    if (solo) text("YOUR ROBOT BUDDY HELPS. WAVE AT IT.", cx, y + 345 * S, 30 * S, withAlpha(C(255, 200, 255), a), Center, withAlpha(C(40, 10, 60), a), 3.f * S);
  }
  if (g.outcome == Outcome::Win) {
    float a = smooth(g.endT / 0.5f);
    float bob = std::sin(time * 6.f) * 8 * S;
    text("SHIFT COMPLETE!", cx, full.y + full.height * 0.3f + bob, 130 * S * (0.8f + 0.2f * a), withAlpha(C(255, 225, 70), a), Center, withAlpha(C(40, 10, 60), a), 8.f * S);
  } else if (g.outcome == Outcome::Lose) {
    float a = smooth((g.endT - 0.4f) / 0.5f);
    text("KABLAMMO!", cx, full.y + full.height * 0.28f, 170 * S * (0.7f + 0.3f * a), withAlpha(C(255, 90, 60), a), Center, withAlpha(C(255, 255, 255), a), 9.f * S);
    text("(the truck says it was fine)", cx, full.y + full.height * 0.28f + 190 * S, 40 * S, withAlpha(WHITE, a), Center, withAlpha(C(40, 10, 60), a), 3.f * S);
  }
}

}  // namespace cc::ui
