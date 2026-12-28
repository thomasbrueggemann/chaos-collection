// Everything written on the screen during a mini game.
#include "ui/mini_hud.hpp"
#include "rlgl.h"
#include "render/minis/mini_look.hpp"
#include "ui/draw.hpp"
#include <algorithm>
#include <cstdio>

namespace cc::ui {

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color INK = C(20, 15, 40), CREAM = C(255, 248, 225), NANA = C(255, 220, 50), NOCOL = C(0, 0, 0, 0);

static void fit(const std::string& s, float x, float y, float size, float maxW, Color c, Align a = Center, Color ol = INK, float ow = 0) { const float w = textWidth(s, size), k = w > maxW ? maxW / w : 1.f; text(s, x, y + size * (1 - k) * 0.5f, size * k, c, a, ol, ow * k); }

void drawPops(Scene& sc, Rectangle vp, const Camera3D& cam, float S) {
  for (const PopText& p : sc.pops) {
    bool behind; V2 s = sc.project(cam, p.p, (int)vp.width, (int)vp.height, &behind); if (behind || s.x < -80 || s.x > vp.width + 80 || s.y < -80 || s.y > vp.height + 80) continue;
    const float d = Vector3Distance(p.p, cam.position); if (d > 60.f) continue;
    const float u = 1.f - p.life / p.max, pop = u < 0.15f ? 1.f + std::sin(u / 0.15f * 3.1416f) * 0.4f : 1.f, fs = (26.f + p.scale * 14.f) * S * pop * (u < 0.08f ? u / 0.08f : 1.f), a = u > 0.7f ? 1.f - (u - 0.7f) / 0.3f : 1.f, w = textWidth(p.text, fs) * 0.5f + 8 * S;
    const float x = vp.x + clampf(s.x, std::min(w, vp.width / 2), std::max(vp.width - w, vp.width / 2)), y = vp.y + clampf(s.y, fs * 2.6f, vp.height - fs * 1.4f);
    rlPushMatrix(); rlTranslatef(x, y, 0); rlRotatef(p.rot * 57.3f, 0, 0, 1); text(p.text, 0, -fs * 0.5f, fs, withAlpha(p.c, a), Center, withAlpha(C(40, 10, 60), a), std::max(3.f, fs * 0.1f)); rlPopMatrix();
  }
}

static void itemPicture(MiniItem it, float x, float y, float r, float t) {
  if (it == MiniItem::Turbo) { DrawRectangleRounded(Rectangle{x - r * 0.45f, y - r * 0.6f, r * 0.9f, r * 1.2f}, 0.25f, 6, C(210, 60, 50)); DrawRectangle((int)(x - r * 0.45f), (int)(y - r * 0.2f), (int)(r * 0.9f), (int)(r * 0.5f), CREAM); for (int i = -1; i <= 1; i++) DrawEllipse((int)(x + i * r * 0.22f), (int)(y + r * 0.05f), r * 0.1f, r * 0.15f, C(170, 90, 40)); }
  else if (it == MiniItem::Banana) { DrawRing(Vector2{x + r * 0.15f, y - r * 0.35f}, r * 0.48f, r * 0.86f, 30, 170, 20, NANA); DrawCircle((int)(x - r * 0.52f), (int)(y - r * 0.2f), r * 0.09f, C(110, 80, 40)); }
  else if (it == MiniItem::Bubble) { DrawCircle((int)x, (int)y, r * 0.8f, C(150, 220, 255, 170)); DrawRing(Vector2{x, y}, r * 0.72f, r * 0.84f, 0, 360, 30, WHITE); DrawCircle((int)(x - r * 0.3f), (int)(y - r * 0.32f), r * 0.17f, WHITE); DrawCircle((int)(x + r * 0.62f), (int)(y - r * 0.68f), r * 0.2f, C(150, 220, 255, 220)); }
  else if (it == MiniItem::Horn) icon(Icon::Horn, x, y, r * 0.8f, C(255, 170, 60), t);
}

static const char* kOrd[5] = {"", "1ST", "2ND", "3RD", "4TH"};
static int racePos(const Game& g, int i) { const MiniGame& m = g.mini; if (m.r[i].place) return m.r[i].place; int p = 1; for (int j = 0; j < MINI_RUNNERS; j++) if (j != i && m.r[j].on && (m.r[j].done || m.r[j].p.z > m.r[i].p.z)) p++; return std::min(p, 4); }

void drawMiniView(Scene& sc, const Game& g, Rectangle vp, int pl, const Camera3D& cam, float time, bool shared) {
  const MiniGame& m = g.mini; const float S = clampf(vp.height / 1080.f, 0.45f, 2.f) * (shared ? 1.f : 0.95f);
  const bool race = miniTrack(m.k);
  BeginScissorMode((int)vp.x, (int)vp.y, (int)vp.width, (int)vp.height);
  if (m.ph != MiniPh::Result) for (int i = 0; i < MINI_RUNNERS; i++) {   // names over the heads
    const MiniRunner& r = m.r[i]; if (!r.on || r.out || r.p.y < -3.f || (!shared && i == pl)) continue;
    bool behind; const V3 at = miniWorld(g, r, m.alpha) + V3{0, miniLook(m.k) && m.ph != MiniPh::Cup ? miniLook(m.k)->nameY : m.k == MiniKind::Rain ? 3.7f : m.k == MiniKind::Potato && m.holder == i ? 5.2f : race ? 2.5f : 2.9f, 0}; const V2 s = sc.project(cam, at, (int)vp.width, (int)vp.height, &behind); const float d = Vector3Distance(at, cam.position); if (behind || d > 45.f || (race && d < 6.f)) continue;
    const float fs = (shared ? 24.f : clampf(30.f - d * 0.35f, 15.f, 28.f)) * S; const std::string n = miniName(g, i); const float w = textWidth(n, fs) + 16 * S;
    const Color col = miniColor(g, i); DrawRectangleRounded(Rectangle{vp.x + s.x - w / 2 - 2 * S, vp.y + s.y - fs * 0.6f - 2 * S, w + 4 * S, fs * 1.3f + 4 * S}, 0.5f, 6, INK); DrawRectangleRounded(Rectangle{vp.x + s.x - w / 2, vp.y + s.y - fs * 0.6f, w, fs * 1.3f}, 0.5f, 6, col);
    text(n, vp.x + s.x, vp.y + s.y - fs * 0.5f, fs, col.r + col.g + col.b > 560 ? INK : WHITE, Center, NOCOL);
  }
  drawPops(sc, vp, cam, S);
  if (race && (m.playing() || m.ph == MiniPh::Count)) {
    const MiniRunner& r = m.r[pl]; const float x = vp.x + 34 * S, y = vp.y + vp.height - 150 * S; const int pos = racePos(g, pl);
    static const Color pc[5] = {WHITE, NANA, C(215, 225, 240), C(240, 170, 110), C(200, 180, 230)}; if (m.ph != MiniPh::Count) text(kOrd[pos], x, y, 120 * S, pc[pos], Left, INK, 9 * S);
    if (m.k == MiniKind::Race) { const float bx = vp.x + vp.width - 100 * S, by = vp.y + vp.height - 100 * S, R = 66 * S; DrawCircle((int)bx, (int)by, R + 6 * S, INK); DrawCircle((int)bx, (int)by, R, r.item != MiniItem::None ? C(120, 90, 200) : C(70, 58, 110));
    if (r.item != MiniItem::None) { if (r.itemT < 0.7f) itemPicture((MiniItem)(1 + (int)(time * 14.f) % 4), bx, by, R * 0.72f, time); else { itemPicture(r.item, bx, by, R * (0.72f + 0.05f * std::sin(time * 8.f)), time); buttonIcon(Btn::A, bx - R * 1.35f, by + R * 0.45f, 27 * S); } } else text("?", bx, by - R * 0.55f, R * 1.1f, C(120, 104, 170), Center, NOCOL); }
  }
  EndScissorMode();
}

static void miniArt(MiniKind k, float x, float y, float r, float t) {   // the picture on the rules card
  DrawCircle((int)x, (int)y, r + 7, INK); static const Color bc[5] = {C(120, 210, 130), C(255, 200, 70), C(100, 180, 245), C(180, 150, 240), C(255, 160, 130)}; if (const MiniLook* l = miniLook(k)) { DrawCircle((int)x, (int)y, r, l->deck[0]); if (l->art) l->art(x, y, r, t); return; } DrawCircle((int)x, (int)y, r, bc[(int)k % 5]);
  if (k == MiniKind::Race) { icon(Icon::Flag, x - r * 0.05f, y - r * 0.05f, r * 0.7f, WHITE, t); }
  else if (k == MiniKind::Bumper) { for (int s = -1; s <= 1; s += 2) { const float q = r * (0.42f + 0.08f * std::sin(t * 7.f)); DrawCircle((int)(x + s * q), (int)y, r * 0.38f, INK); DrawCircle((int)(x + s * q), (int)y, r * 0.3f, s < 0 ? C(90, 160, 250) : C(250, 90, 110)); DrawCircle((int)(x + s * q - s * r * 0.1f), (int)(y - r * 0.05f), r * 0.08f, WHITE); } drawStar(x, y - r * 0.5f, r * 0.26f, WHITE, t); }
  else if (k == MiniKind::Rain) { for (int i = 0; i < 3; i++) { const float yy = y - r * 0.7f + std::fmod(t * 0.6f + i * 0.33f, 1.f) * r * 1.0f; DrawRectangleRounded(Rectangle{x + (i - 1) * r * 0.45f - r * 0.12f, yy, r * 0.24f, r * 0.28f}, 0.3f, 4, i == 1 ? NANA : WHITE); } DrawRectangleRounded(Rectangle{x - r * 0.45f, y + r * 0.35f, r * 0.9f, r * 0.38f}, 0.3f, 6, INK); }
  else if (k == MiniKind::Potato) { const float w = 1.f + 0.06f * std::sin(t * 9.f); DrawEllipse((int)x, (int)(y + r * 0.12f), r * 0.55f * w, r * 0.5f / w, C(80, 140, 50)); DrawTriangle(Vector2{x - r * 0.18f, y - r * 0.55f}, Vector2{x, y - r * 0.2f}, Vector2{x + r * 0.18f, y - r * 0.55f}, C(80, 140, 50)); for (int s = -1; s <= 1; s += 2) { DrawCircle((int)(x + s * r * 0.2f), (int)y, r * 0.15f, WHITE); DrawCircle((int)(x + s * r * 0.2f), (int)y, r * 0.06f, INK); } }
  else { rlPushMatrix(); rlTranslatef(x, y, 0); rlRotatef(t * 120.f, 0, 0, 1); DrawRectangleRounded(Rectangle{-r * 0.85f, -r * 0.15f, r * 1.7f, r * 0.3f}, 1.f, 8, C(170, 70, 40)); rlPopMatrix(); DrawCircle((int)x, (int)y, r * 0.2f, NANA); }
}

void drawMiniShared(const Game& g, Rectangle F, float time, const GlyphSet own[2]) {
  const MiniGame& m = g.mini; const MiniDef& D = miniDef(m.k); const float u = F.height / 1080.f, W = F.width, H = F.height, cx = W / 2;
  if (m.ph == MiniPh::Intro) {
    const float in = easeOutBack(sat(m.t * 2.2f)); DrawRectangle(0, 0, (int)W, (int)H, C(20, 15, 40, 90));
    const float w = std::min(1060 * u, W - 40), h = 560 * u, x = cx - w / 2, y = (H - h) / 2 + (1 - in) * -H * 0.8f;
    if (m.t < 1.4f) { rlDrawRenderBatchActive(); sunburst(cx, H / 2, W * 0.7f * in, 18, time * 0.5f, C(255, 110, 140, (int)(200 * (1.4f - m.t) / 1.4f)), C(255, 248, 225, (int)(200 * (1.4f - m.t) / 1.4f))); }
    ticket(Rectangle{x, y, w, h}, CREAM, -0.01f);
    const float sf = 34 * u; const std::string sud = !m.party.on ? "SUDDEN MINI GAME!" : m.party.last() ? "LAST GAME: DOUBLE POINTS!" : "GAME " + std::to_string(m.party.n) + " OF " + std::to_string(m.party.games); const float sw = textWidth(sud, sf) + 50 * u; DrawRectangleRounded(Rectangle{cx - sw / 2, y - 30 * u, sw, 60 * u}, 0.5f, 8, INK); text(sud, cx, y - 19 * u, sf, std::fmod(time, 0.5f) < 0.25f ? NANA : WHITE, Center, NOCOL);
    miniArt(m.k, x + 150 * u, y + 190 * u, 104 * u, time);
    const float tx = x + 290 * u, tw = w - 330 * u; fit(D.name, tx + tw / 2, y + 62 * u, 92 * u, tw, C(255, 90, 120), Center, INK, 6 * u); fit(D.rule, tx + tw / 2, y + 186 * u, 42 * u, tw, INK, Center, NOCOL); fit(D.hint, tx + tw / 2, y + 240 * u, 34 * u, tw, C(110, 80, 150), Center, NOCOL);
    // the two things you need
    const float by = y + 350 * u; if (const MiniExt* e = miniExt(m.k); e && !e->stick) {
      const float r = 40 * u, fs = 46 * u, a = buttonSpan(Btn::A, r), b = textWidth(D.btn, fs), q = cx - (a + b + 16 * u) / 2; buttonIcon(Btn::A, q + a / 2, by, r); text(D.btn, q + a + 16 * u, by - 23 * u, fs, INK, Left, NOCOL);
    } else {
      const char* go = miniTrack(m.k) ? "STEER" : "RUN"; const float r = 34 * u, fs = 40 * u, gp = 16 * u, a = buttonSpan(Btn::COUNT, r), b = textWidth(go, fs), c = buttonSpan(Btn::A, r), d = textWidth(D.btn, fs); float q = cx - (a + b + c + d + gp * 2 + 70 * u) / 2;
      buttonIcon(Btn::COUNT, q + a / 2, by, r); q += a + gp; text(go, q, by - 20 * u, fs, INK, Left, NOCOL); q += b + 70 * u; buttonIcon(Btn::A, q + c / 2, by, r); q += c + gp; text(D.btn, q, by - 20 * u, fs, INK, Left, NOCOL);
    }
    int n = 0, k = 0; for (int i = 0; i < 2; i++) n += g.pl[i].joined && g.pl[i].ctl == Ctl::Human;
    for (int i = 0; i < 2; i++) if (g.pl[i].joined && g.pl[i].ctl == Ctl::Human) { const float px = cx + (n == 2 ? (k++ ? 230.f : -230.f) : 0.f) * u, py = y + 440 * u, bw = 420 * u, bh = 74 * u; const bool rd = m.r[i].ready; DrawRectangleRounded(Rectangle{px - bw / 2 - 4 * u, py - 4 * u, bw + 8 * u, bh + 8 * u}, 0.5f, 8, INK); DrawRectangleRounded(Rectangle{px - bw / 2, py, bw, bh}, 0.5f, 8, rd ? C(80, 210, 120) : C(110, 84, 170)); fit(std::string(charDef(g.pl[i].ch).name) + (rd ? " IS READY!" : ": READY?"), px + (rd ? 0 : -24 * u), py + 17 * u, 38 * u, bw - 110 * u, WHITE, Center, INK, 3 * u); if (!rd) glyph(own[i], Btn::A, px + bw / 2 - 44 * u, py + bh / 2, 24 * u); }
    if (m.pad.on || m.phoneNear) fit(m.pad.on ? "THE PHONE IS IN! Watch out, crew!" : "Grab the connected phone: it can play too!", cx, y + h + 22 * u, 40 * u, w, C(150, 255, 190), Center, INK, 4 * u);
    return;
  }
  if (m.ph == MiniPh::Count) { const int n = 3 - (int)m.t; const float f = m.t - std::floor(m.t), s = (320.f - 110.f * easeOutBack(sat(f * 3.f))) * u; text(std::to_string(std::max(1, n)), cx, H * 0.42f - s / 2, s, NANA, Center, withAlpha(INK, 1.f), s * 0.06f); }
  if (m.ph == MiniPh::Play && m.t < 0.9f) { const float s = 230 * u * (1.f + 0.2f * std::sin(m.t * 20.f) * (1 - m.t)); text("GO!", cx, H * 0.4f - s / 2, s, withAlpha(C(120, 255, 140), sat((0.9f - m.t) * 4.f)), Center, withAlpha(INK, sat((0.9f - m.t) * 4.f)), s * 0.06f); }
  if (m.ph == MiniPh::Finish) { const float s = 190 * u * easeOutBack(sat(m.t * 3.f)); text(miniTrack(m.k) ? "FINISH!" : "STOP!", cx, H * 0.38f - s / 2, s, WHITE, Center, INK, s * 0.06f); }
  if (m.playing()) {
    if (miniTrack(m.k)) {   // a road with four dots on it
      const float w = std::min(900 * u, W * 0.7f), x = cx - w / 2, y = 34 * u; DrawRectangleRounded(Rectangle{x - 26 * u, y - 10 * u, w + 52 * u, 46 * u}, 0.5f, 10, INK); DrawRectangleRounded(Rectangle{x - 18 * u, y - 3 * u, w + 36 * u, 32 * u}, 0.5f, 10, C(92, 88, 112)); for (int i = 0; i < 18; i++) DrawRectangle((int)(x + w * (i + 0.3f) / 18.f), (int)(y + 11 * u), (int)(w / 40.f), (int)std::max(2.f, 4 * u), C(200, 200, 215)); for (int i = 0; i < 6; i++) DrawRectangle((int)(x + w + (i % 2) * 8 * u), (int)(y - 3 * u + (i / 2 * 2 + i % 2) * 5.4f * u), (int)(8 * u), (int)(5.6f * u), WHITE);
      for (int i = MINI_RUNNERS - 1; i >= 0; i--) if (m.r[i].on) { const float px = x + w * sat(m.r[i].p.z / m.len), R = (i < 2 ? 24 : 17) * u; DrawCircle((int)px, (int)(y + 13 * u), R, INK); DrawCircle((int)px, (int)(y + 13 * u), R - 4 * u, miniColor(g, i)); if (i < 2) text(std::string(1, miniName(g, i)[0]), px, y - 3 * u, 32 * u, WHITE, Center, INK, 3 * u); }
    } else {                        // names and points, and the clock in the middle
      if (const MiniLook* l = miniLook(m.k); l && l->hud) l->hud(g, F, time);
      const bool points = miniPoints(m.k), clock = miniClock(m.k); const float bw = std::min(270 * u, (W - 260 * u) / 4.f), bh = 78 * u, gap = 12 * u; int n = 0; for (const MiniRunner& r : m.r) n += r.on;
      const float mid = clock ? 170 * u : gap, tot = n * (bw + gap) + mid; float x = cx - tot / 2; int k = 0;
      for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) { if (k == (n + 1) / 2) x += mid; const MiniRunner& r = m.r[i]; const bool hot = m.k == MiniKind::Potato && m.holder == i; const Color col = miniColor(g, i); DrawRectangleRounded(Rectangle{x - 5 * u, 22 * u, bw + 10 * u, bh + 10 * u}, 0.35f, 8, hot && std::fmod(time, 0.3f) < 0.15f ? WHITE : INK); DrawRectangleRounded(Rectangle{x, 27 * u, bw, bh}, 0.35f, 8, r.out ? C(110, 104, 130) : hot ? C(110, 180, 60) : col); fit(miniName(g, i), x + 16 * u, 47 * u, 34 * u, bw - (points ? (r.score >= 10.f ? 112 : 84) : 30) * u, WHITE, Left, INK, 3 * u); if (points) text(std::to_string((int)r.score), x + bw - 18 * u, 34 * u, 62 * u, NANA, Right, INK, 4 * u); else if (r.out) DrawLineEx(Vector2{x + 14 * u, 66 * u}, Vector2{x + bw - 14 * u, 66 * u}, 6 * u, INK); x += bw + gap; k++; }
      if (clock) { const int left = std::max(0, (int)std::ceil(D.secs - m.T)); const float R = 62 * u * (left <= 5 ? 1.f + 0.08f * std::sin(time * 14.f) : 1.f); DrawCircle((int)cx, (int)(70 * u), R + 7 * u, INK); DrawCircle((int)cx, (int)(70 * u), R, left <= 5 ? C(255, 90, 90) : C(110, 84, 170)); text(std::to_string(left), cx, 36 * u, 66 * u, WHITE, Center, INK, 4 * u); }
    }
  }
  if (m.ph == MiniPh::Result && m.winner >= 0) {
    const float in = easeOutBack(sat(m.t * 2.f)); int ord[MINI_RUNNERS], n = 0; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) ord[n++] = i; std::stable_sort(ord, ord + n, [&](int a, int b) { return m.r[a].place < m.r[b].place; });
    std::string head; for (int i = 0, k = 0; i < n; i++) if (m.r[ord[i]].place == 1) { head += (k++ ? " & " : "") + std::string(miniName(g, ord[i])); } head += m.tie ? " WIN!" : " WINS!"; const float hs = 118 * u * in; const float hw = textWidth(head, hs), k = hw > W * 0.9f ? W * 0.9f / hw : 1.f; text(head, cx, 40 * u, hs * k, NANA, Center, INK, 8 * u);
    const float rw = std::min((m.party.on ? 900 : 720) * u, W - 40), rh = 76 * u, x = cx - rw / 2, y0 = H - (n * (rh + 12 * u) + 120 * u) * in;
    for (int i = 0; i < n; i++) { const MiniRunner& r = m.r[ord[i]]; const float y = y0 + i * (rh + 12 * u); DrawRectangleRounded(Rectangle{x - 5 * u, y - 5 * u, rw + 10 * u, rh + 10 * u}, 0.4f, 8, INK); DrawRectangleRounded(Rectangle{x, y, rw, rh}, 0.4f, 8, CREAM); DrawRectangleRounded(Rectangle{x, y, 120 * u, rh}, 0.4f, 8, miniColor(g, ord[i])); text(kOrd[std::clamp(r.place, 1, 4)], x + 60 * u, y + 14 * u, 46 * u, WHITE, Center, INK, 4 * u); fit(miniName(g, ord[i]), x + 145 * u, y + 14 * u, 46 * u, rw - (m.party.on ? 560 : 370) * u, C(70, 40, 100), Left, NOCOL);
      char b[32]; if (miniTrack(m.k)) { if (r.doneT > 0) std::snprintf(b, sizeof b, "%.1f s", r.doneT); else std::snprintf(b, sizeof b, "NEARLY!"); } else if (miniKnockout(m.k)) std::snprintf(b, sizeof b, r.out ? "%.0f s" : "STILL UP!", r.score); else std::snprintf(b, sizeof b, "%d", (int)r.score); text(b, x + rw - (m.party.on ? 236 : 24) * u, y + 17 * u, 42 * u, C(70, 40, 100), Right, NOCOL);
      if (m.party.on) {      // cup points: these, and all of them so far
        const int k2 = ord[i]; const float tick = sat((m.t - 0.5f) * 1.6f); DrawRectangleRounded(Rectangle{x + rw - 206 * u, y + 8 * u, 196 * u, rh - 16 * u}, 0.4f, 8, C(70, 40, 100)); drawStar(x + rw - 176 * u, y + rh / 2, 20 * u, NANA, time);
        text("+" + std::to_string(m.party.got[k2]), x + rw - 150 * u, y + 20 * u, 36 * u, C(150, 255, 190), Left, NOCOL); text(std::to_string(m.party.total[k2] - (int)std::lround(m.party.got[k2] * (1.f - tick))), x + rw - 22 * u, y + 13 * u, 50 * u, NANA, Right, NOCOL); } }
    if (m.gained > 0) fit("+" + std::to_string(m.gained) + " points for the crew" + (m.winner < 2 ? ", and GARY feels better!" : "!"), cx, H - 104 * u, 40 * u, W * 0.9f, C(150, 255, 190), Center, INK, 4 * u);
    if (m.t > 1.f) { buttonIcon(Btn::A, cx - 80 * u - buttonSpan(Btn::A, 20 * u) / 2, H - 34 * u, 20 * u); text(!m.party.on ? "BACK TO WORK" : m.party.last() ? "THE CUP!" : "NEXT GAME", cx - 70 * u, H - 50 * u, 32 * u, WHITE, Left, INK, 3 * u); }
  }
  if (m.ph == MiniPh::Cup && m.winner >= 0) {      // the end of the row: who has the most cup points?
    const float in = easeOutBack(sat(m.t * 2.f)); int ord[MINI_RUNNERS], n = 0, first = 0; for (int i = 0; i < MINI_RUNNERS; i++) if (m.r[i].on) { ord[n++] = i; first += m.party.place[i] == 1; } std::stable_sort(ord, ord + n, [&](int a, int b) { return m.party.place[a] < m.party.place[b]; });
    std::string head; for (int i = 0; i < first; i++) head += (i ? " & " : "") + std::string(miniName(g, ord[i])); head += first > 1 ? " WIN THE CUP!" : " WINS THE CUP!"; const float hs = 124 * u * in, hw = textWidth(head, hs), k = hw > W * 0.92f ? W * 0.92f / hw : 1.f; text(head, cx, 40 * u, hs * k, NANA, Center, INK, 8 * u);
    const float bw = std::min(330 * u, (W - 60 * u) / 4.f), bh = 128 * u, gap = 14 * u, y = H - 250 * u * in; float x = cx - (n * (bw + gap) - gap) / 2;
    for (int i = 0; i < n; i++, x += bw + gap) { const int q = ord[i]; DrawRectangleRounded(Rectangle{x - 5 * u, y - 5 * u, bw + 10 * u, bh + 10 * u}, 0.25f, 8, INK); DrawRectangleRounded(Rectangle{x, y, bw, bh}, 0.25f, 8, miniColor(g, q)); fit(std::string(kOrd[std::clamp(m.party.place[q], 1, 4)]) + " " + miniName(g, q), x + bw / 2, y + 14 * u, 40 * u, bw - 24 * u, WHITE, Center, INK, 3 * u); const std::string p = std::to_string(m.party.total[q]); const float pw = textWidth(p, 60 * u); drawStar(x + bw / 2 - pw / 2 - 14 * u, y + 90 * u, 22 * u, NANA, time); text(p, x + bw / 2 + 16 * u, y + 60 * u, 60 * u, NANA, Center, INK, 4 * u); }
    if (m.t > 1.5f) { const float r = 24 * u, fs = 38 * u, a = buttonSpan(Btn::A, r), b = textWidth("ANOTHER CUP!", fs), c = buttonSpan(Btn::B, r), d = textWidth("ENOUGH", fs), gp = 14 * u; float q = cx - (a + b + c + d + 2 * gp + 80 * u) / 2; const float yy = H - 56 * u; buttonIcon(Btn::A, q + a / 2, yy, r); q += a + gp; text("ANOTHER CUP!", q, yy - fs / 2, fs, WHITE, Left, INK, 3 * u); q += b + 80 * u; buttonIcon(Btn::B, q + c / 2, yy, r); q += c + gp; text("ENOUGH", q, yy - fs / 2, fs, WHITE, Left, INK, 3 * u); }
  }
}

}  // namespace cc::ui
