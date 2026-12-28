// Scripted keyboard, mouse and pads for hidden test runs: --keys FILE --out DIR. One command per line:
//   tap ENTER | hold W 1.5 | click PLAY | point QUIT | wait 0.5 | shot name | until garage 20 | repeat ENTER garage 40 | expect solo
//   follow hints 90 : do only what the first-shift arrow and its button say, until everything is done
//   pad 1 on | pad 1 off | pad 1 tap A | pad 1 hold UP 1.5 : a virtual pad
// click and point go to the middle of a place on screen by its name; they go through the same code as a real mouse.
#include "app/app.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace cc {

static int keyNamed(const std::string& s) {
  static const std::map<std::string, int> m = {{"ENTER", KEY_ENTER}, {"SPACE", KEY_SPACE}, {"ESC", KEY_ESCAPE}, {"TAB", KEY_TAB}, {"UP", KEY_UP}, {"DOWN", KEY_DOWN}, {"LEFT", KEY_LEFT}, {"RIGHT", KEY_RIGHT}, {"SHIFT", KEY_LEFT_SHIFT}, {".", KEY_PERIOD}, {"/", KEY_SLASH}};
  auto it = m.find(s); return it != m.end() ? it->second : (s.size() == 1 ? (int)s[0] : 0);
}

std::string App::screenName() const {
  if (screen == Screen::Play) return practiceOn ? "practice" : paused ? "pause" : game.mini.party.on ? "party" : "shift";
  static const char* n[] = {"title", "join", "select", "garage", "", "results", "wizard", "settings", "phone", "secrets", "levels"};
  static_assert(sizeof n / sizeof n[0] == (size_t)Screen::Levels + 1, "a name for every screen");
  return n[(int)screen];
}

void App::scriptLoad() {
  std::ifstream f(args.keys); std::string l; input.scripted = true;
  while (std::getline(f, l)) { std::istringstream in(l); std::vector<std::string> w; std::string x; while (in >> x) { if (x[0] == '#') break; w.push_back(x); } if (!w.empty()) script.lines.push_back(w); }
  if (script.lines.empty()) { std::fprintf(stderr, "no commands in %s\n", args.keys.c_str()); script.failed = quit = true; }
}

// phase 0 again when finished, -1 when the command makes no sense
void App::scriptPad(const std::vector<std::string>& c, int& phase, float& wait) {
  static std::map<std::string, int> pads;
  const std::string no = c.size() > 1 ? c[1] : "", what = c.size() > 2 ? c[2] : "", which = c.size() > 3 ? c[3] : "";
  if (what == "switch") {          // one that talks like the real Tribute64
    const int id = pads[no] = input.attachVirtual(6, 20, 0); Device* d = input.find(id); if (!d) { phase = -1; return; }
    cfg.pads.erase(d->key); d->isSwitch = true; input.applyProfile(*d); return;
  }
  if (what == "btn" || what == "axis") {   // raw: pad 1 btn 9, pad 1 axis 1 -1
    if (!pads.count(no)) { phase = -1; return; }
    const int i = std::atoi(which.c_str()); const bool on = phase == 0;
    if (what == "btn") input.setVirtualButton(pads[no], i, on); else input.setVirtualAxis(pads[no], i, on ? std::stof(c[4]) : i >= 4 ? -1.f : 0.f);
    phase = on ? 1 : 0; wait = 0.15f; return;
  }
  if (what == "on") {
    const int id = pads[no] = input.attachVirtual(2, LOGICAL_COUNT, 0); Device* d = input.find(id); if (!d) { phase = -1; return; }
    PadProfile p; for (int l = 0; l < LOGICAL_COUNT; l++) p.b[(size_t)l] = Binding{BindKind::Button, l, 1, 0.f, 1.f};
    input.saveProfile(*d, p); return;
  }
  if (!pads.count(no)) { phase = -1; return; }
  if (what == "off") { input.detachVirtual(pads[no]); return; }
  static const char* n[LOGICAL_COUNT] = {"UP", "DOWN", "LEFT", "RIGHT", "A", "B", "Z", "L", "R", "CU", "CD", "CL", "CR", "START"};
  int l = 0; while (l < LOGICAL_COUNT && which != n[l]) l++;
  if (l == LOGICAL_COUNT || (what != "tap" && what != "hold")) { phase = -1; return; }
  if (phase == 0) { input.setVirtualButton(pads[no], l, true); phase = 1; wait = what == "tap" ? 0.08f : c.size() > 4 ? std::stof(c[4]) : 1.f; }
  else { input.setVirtualButton(pads[no], l, false); phase = 0; }
}

void App::scriptFrame(float dt) {
  KeyScript& s = script; Input& in = input;
  in.keysPrev = in.keys;
  if (quit || (s.wait -= dt) > 0) return;
  auto fail = [&](const std::string& why) { std::string l; for (const std::string& w : s.lines[s.at]) l += w + " "; std::fprintf(stderr, "FAIL command %d: %s(%s, on screen %s)\n", (int)s.at + 1, l.c_str(), why.c_str(), screenName().c_str()); takeScreenshot("fail"); s.failed = quit = true; };
  auto next = [&](float pause) { s.at++; s.phase = 0; s.waited = 0; s.wait = pause; if (s.at >= s.lines.size()) { std::printf("script done on screen %s\n", screenName().c_str()); quit = true; } };
  const std::vector<std::string>& c = s.lines[s.at]; const std::string& op = c[0];
  auto arg = [&](size_t i, const char* d) { return c.size() > i ? c[i] : std::string(d); };
  if (op == "tap" || op == "hold") {
    const int k = keyNamed(arg(1, "")); if (!k) { fail("unknown key"); return; }
    if (s.phase++ == 0) { in.keys.insert(k); s.wait = op == "tap" ? 0.08f : std::stof(arg(2, "1")); } else { in.keys.erase(k); next(0.25f); }
  } else if (op == "pad") {
    scriptPad(c, s.phase, s.wait); if (s.phase < 0) fail("unknown pad command"); else if (s.phase == 0) next(0.25f);
  } else if (op == "click" || op == "point") {
    std::string name = arg(1, ""); for (size_t i = 2; i < c.size(); i++) name += " " + c[i];
    if (s.phase == 1) { if (op == "click") in.scriptClick = true; next(0.3f); return; }
    for (const Hot& h : hotsNext) if (h.name == name) { in.scriptMouse = Vector2{h.mid > 0 ? h.mid + 4 : h.r.x + h.r.width / 2, h.r.y + h.r.height / 2}; s.phase = 1; s.wait = 0.1f; return; }
    if ((s.waited += dt) > 3.f) fail("not on screen");
  } else if (op == "wait") next(std::stof(arg(1, "1")));
  else if (op == "shot") { takeScreenshot(arg(1, "shot")); next(0); }
  else if (op == "until" || op == "repeat") {            // repeat: press the key again and again until the screen comes
    const bool rep = op == "repeat"; const std::string want = arg(rep ? 2 : 1, "");
    if (screenName() == want) { if (rep) in.keys.erase(keyNamed(c[1])); next(0.3f); return; }
    if ((s.waited += dt) > std::stof(arg(rep ? 3 : 2, "20"))) { fail("never came"); return; }
    if (rep) { const int k = keyNamed(c[1]); if (s.phase ^= 1) in.keys.insert(k); else in.keys.erase(k); s.wait = s.phase ? 0.08f : 0.5f; s.waited += s.wait; }
  } else if (op == "follow") {
    const Player& p = game.pl[0]; V3 at; Btn b; in.keys.clear();
    if (!newHere || firstDone == 7) { next(0.2f); return; }
    if ((s.waited += dt) > std::stof(arg(2, "90"))) { fail("hints did not get there"); return; }
    if (!firstGoal(at, b)) return;
    if (distXZ(at, p.pos) > (b == Btn::R ? 2.8f : p.held >= 0 ? 2.6f : 1.2f)) {
      const V3 d = normXZ(at - p.pos), f = fwdFromYaw(p.camYaw), r = rightOf(p.camYaw); const float y = d.x * f.x + d.z * f.z, x = d.x * r.x + d.z * r.z;
      if (y > 0.38f) in.keys.insert(KEY_UP);
      if (y < -0.38f) in.keys.insert(KEY_DOWN);
      if (x > 0.38f) in.keys.insert(KEY_RIGHT);
      if (x < -0.38f) in.keys.insert(KEY_LEFT);
    } else if (frameNo % 30 < 5) in.keys.insert(b == Btn::R ? KEY_E : KEY_F);
  } else if (op == "expect") {
    const std::string w = arg(1, ""); const Player& a = game.pl[0], &b = game.pl[1]; bool ok = false;
    if (w == "solo") ok = screen == Screen::Play && !practiceOn && a.ctl == Ctl::Human && b.ctl == Ctl::Buddy && game.outcome == Outcome::Running;
    else if (w == "duo") ok = screen == Screen::Play && a.ctl == Ctl::Human && b.ctl == Ctl::Human && a.dev != b.dev;
    else if (w == "mark") { markA = a.pos; markB = b.pos; ok = true; }
    else if (w == "moved") { const float d0 = distXZ(a.pos, markA), d1 = distXZ(b.pos, markB); ok = arg(2, "1") == "1" ? d0 > 1.f && (b.ctl != Ctl::Human || d1 < 0.5f) : d1 > 1.f && d0 < 0.5f; }   // only this player walked since the mark
    else if (w == "layout") {   // both pads: every control where it was put, and the stick goes all four ways
      ok = true; int n = 0;
      for (int id : input.pads()) { Device* d = input.find(id); const PadProfile* p = input.profileFor(*d); const PadProfile g = input.guess(*d); n++; ok &= p && p->known; for (int i = 0; p && i < LOGICAL_COUNT; i++) ok &= p->b[i] == g.b[i]; }
      ok &= n == 2;
    }
    else if (w == "hints") ok = firstDone == 7 && cfg.hinted;
    else ok = screenName() == w;
    if (ok) next(0); else fail("is not so");
  } else fail("unknown command");
}

}  // namespace cc
