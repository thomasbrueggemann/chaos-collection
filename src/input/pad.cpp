#include "input/pad.hpp"
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>

namespace cc {

const char* logicalName(Logical l) {
  static const char* n[] = {"stick_up", "stick_down", "stick_left", "stick_right", "a", "b", "z", "l", "r", "c_up", "c_down", "c_left", "c_right", "start"};
  return n[(int)l];
}
const char* logicalPrompt(Logical l) {
  static const char* n[] = {"Push the stick UP", "Push the stick DOWN", "Push the stick LEFT", "Push the stick RIGHT", "Press A", "Press B",
    "Press Z", "Press L", "Press R", "Press C-UP", "Press C-DOWN", "Press C-LEFT", "Press C-RIGHT", "Press START"};
  return n[(int)l];
}

float evalBinding(const Binding& b, const RawPad& raw) {
  switch (b.kind) {
    case BindKind::Button: return (b.index >= 0 && b.index < (int)raw.buttons.size() && raw.buttons[b.index]) ? 1.f : 0.f;
    case BindKind::Hat: return (b.index >= 0 && b.index < (int)raw.hats.size() && (raw.hats[b.index] & b.dir)) ? 1.f : 0.f;
    case BindKind::Axis: {
      if (b.index < 0 || b.index >= (int)raw.axes.size()) return 0.f;
      float v = (raw.axes[b.index] - b.rest) * (float)b.dir;
      float full = std::max(0.3f, b.range) * 0.92f;
      return clampf(v / full, 0.f, 1.f);
    }
    default: return 0.f;
  }
}

PadFrame evalProfile(const PadProfile& p, const RawPad& raw, float dz) {
  PadFrame f;
  auto d = [&](Logical l) { return evalBinding(p.b[(int)l], raw); };
  float sx = d(Logical::StickRight) - d(Logical::StickLeft);
  float sy = d(Logical::StickUp) - d(Logical::StickDown);
  float m = std::sqrt(sx * sx + sy * sy);
  if (m < dz) { sx = sy = 0; }
  else { float k = (std::min(m, 1.f) - dz) / (1.f - dz) / m; sx *= k; sy *= k; }
  f.sx = clampf(sx, -1.f, 1.f); f.sy = clampf(sy, -1.f, 1.f);
  f.a = d(Logical::A) > 0.5f; f.b = d(Logical::B) > 0.5f; f.z = d(Logical::Z) > 0.5f;
  f.l = d(Logical::L) > 0.5f; f.r = d(Logical::R) > 0.5f;
  f.cu = d(Logical::CUp) > 0.5f; f.cd = d(Logical::CDown) > 0.5f; f.cl = d(Logical::CLeft) > 0.5f; f.cr = d(Logical::CRight) > 0.5f;
  f.start = d(Logical::Start) > 0.5f;
  return f;
}

void Capture::arm(const RawPad& rest) { baseline = rest; armed = true; found = false; peak = 0; result = Binding{}; }

bool Capture::feed(const RawPad& now, bool allowAxis) {
  if (!armed || found) return found;
  // buttons: rising edge from the baseline state
  for (size_t i = 0; i < now.buttons.size(); i++) {
    bool was = i < baseline.buttons.size() && baseline.buttons[i];
    if (now.buttons[i] && !was) { result = Binding{BindKind::Button, (int)i, 1, 0, 1}; found = true; return true; }
  }
  for (size_t i = 0; i < now.hats.size(); i++) {
    unsigned char was = i < baseline.hats.size() ? baseline.hats[i] : 0;
    unsigned char diff = now.hats[i] & ~was;
    if (diff) {
      int m = 1; while (!(diff & m)) m <<= 1;
      result = Binding{BindKind::Hat, (int)i, m, 0, 1}; found = true; return true;
    }
  }
  if (allowAxis) {
    int best = -1; float bd = 0;
    for (size_t i = 0; i < now.axes.size(); i++) {
      float base = i < baseline.axes.size() ? baseline.axes[i] : 0.f;
      float dev = now.axes[i] - base;
      if (std::fabs(dev) > 0.55f && std::fabs(dev) > std::fabs(bd)) { bd = dev; best = (int)i; }
    }
    if (best >= 0) {
      float base = best < (int)baseline.axes.size() ? baseline.axes[best] : 0.f;
      result = Binding{BindKind::Axis, best, bd > 0 ? 1 : -1, base, std::fabs(bd)};
      peak = std::fabs(bd);
      found = true; return true;
    }
  }
  return false;
}

void Capture::trackPeak(const RawPad& now) {
  if (!found || result.kind != BindKind::Axis) return;
  float dev = (now.axes[result.index] - result.rest) * (float)result.dir;
  if (dev > peak) { peak = dev; result.range = dev; }
}

bool Capture::released(const RawPad& now) const {
  if (!found) return false;
  switch (result.kind) {
    case BindKind::Button: return !(result.index < (int)now.buttons.size() && now.buttons[result.index]);
    case BindKind::Hat: return !(result.index < (int)now.hats.size() && (now.hats[result.index] & result.dir));
    case BindKind::Axis: return std::fabs((now.axes[result.index] - result.rest)) < 0.25f;
    default: return true;
  }
}

// ---------------------------------------------------------------- seeding
static bool parseSource(const std::string& v, Binding& b, int dirHint) {
  if (v.empty()) return false;
  std::string s = v;
  bool inv = false;
  if (s[0] == '+' || s[0] == '-') { if (s[0] == '-') inv = true; s = s.substr(1); }
  if (s[0] == 'b') { b = Binding{BindKind::Button, std::atoi(s.c_str() + 1), 1, 0, 1}; return true; }
  if (s[0] == 'a') { b = Binding{BindKind::Axis, std::atoi(s.c_str() + 1), dirHint * (inv ? -1 : 1), 0, 1}; return true; }
  if (s[0] == 'h') {
    int hat = std::atoi(s.c_str() + 1); size_t dot = s.find('.');
    int mask = dot == std::string::npos ? 1 : std::atoi(s.c_str() + dot + 1);
    b = Binding{BindKind::Hat, hat, mask, 0, 1}; return true;
  }
  return false;
}

PadProfile defaultGuess(const std::string& guid, const std::string& name, int naxes, int nbuttons, int nhats) {
  PadProfile p; p.guid = guid; p.name = name; p.seeded = true;
  auto ax = [&](Logical l, int idx, int dir) { if (idx < naxes) p.b[(int)l] = Binding{BindKind::Axis, idx, dir, 0, 1}; };
  auto bt = [&](Logical l, int idx) { if (idx < nbuttons) p.b[(int)l] = Binding{BindKind::Button, idx, 1, 0, 1}; };
  ax(Logical::StickLeft, 0, -1); ax(Logical::StickRight, 0, 1); ax(Logical::StickUp, 1, -1); ax(Logical::StickDown, 1, 1);
  if (nhats == 0 && naxes < 2) { /* nothing to seed */ }
  bt(Logical::A, 0); bt(Logical::B, 1); bt(Logical::Z, 2); bt(Logical::L, 4); bt(Logical::R, 5); bt(Logical::Start, 7 < nbuttons ? 7 : nbuttons - 1);
  ax(Logical::CLeft, 2, -1); ax(Logical::CRight, 2, 1); ax(Logical::CUp, 3, -1); ax(Logical::CDown, 3, 1);
  return p;
}

PadProfile seedFromMapping(const std::string& guid, const std::string& name, const std::string& mapping, int naxes, int nbuttons, int nhats) {
  PadProfile p = defaultGuess(guid, name, naxes, nbuttons, nhats);
  if (mapping.empty()) return p;
  std::map<std::string, std::string> kv;
  std::stringstream ss(mapping);
  std::string tok; int i = 0;
  while (std::getline(ss, tok, ',')) {
    if (i++ < 2) continue;  // guid, name
    size_t c = tok.find(':');
    if (c == std::string::npos) continue;
    kv[tok.substr(0, c)] = tok.substr(c + 1);
  }
  Binding b;
  auto set = [&](Logical l, const char* key, int dirHint) { auto it = kv.find(key); if (it != kv.end() && parseSource(it->second, b, dirHint)) p.b[(int)l] = b; };
  set(Logical::StickLeft, "leftx", -1); set(Logical::StickRight, "leftx", 1); set(Logical::StickUp, "lefty", -1); set(Logical::StickDown, "lefty", 1);
  if (kv.count("leftx") == 0 && kv.count("dpleft")) {
    set(Logical::StickLeft, "dpleft", -1); set(Logical::StickRight, "dpright", 1); set(Logical::StickUp, "dpup", 1); set(Logical::StickDown, "dpdown", 1);
  }
  set(Logical::A, "a", 1); set(Logical::B, "b", 1); set(Logical::Start, "start", 1);
  set(Logical::L, "leftshoulder", 1); set(Logical::R, "rightshoulder", 1);
  if (kv.count("righttrigger")) set(Logical::Z, "righttrigger", 1); else if (kv.count("lefttrigger")) set(Logical::Z, "lefttrigger", 1);
  if (kv.count("rightx")) { set(Logical::CLeft, "rightx", -1); set(Logical::CRight, "rightx", 1); }
  if (kv.count("righty")) { set(Logical::CUp, "righty", -1); set(Logical::CDown, "righty", 1); }
  // triggers rest at -1 on many pads
  for (Logical l : {Logical::Z, Logical::L, Logical::R}) if (p.b[(int)l].kind == BindKind::Axis) { p.b[(int)l].rest = -1.f; p.b[(int)l].range = 2.f; }
  return p;
}

std::string bindingToString(const Binding& b) {
  char buf[96];
  const char* k = b.kind == BindKind::Button ? "button" : (b.kind == BindKind::Axis ? "axis" : (b.kind == BindKind::Hat ? "hat" : "none"));
  std::snprintf(buf, sizeof buf, "%s %d %d %.4f %.4f", k, b.index, b.dir, b.rest, b.range);
  return buf;
}
bool bindingFromString(const std::string& s, Binding& b) {
  std::stringstream ss(s); std::string k; ss >> k >> b.index >> b.dir >> b.rest >> b.range;
  if (ss.fail() && k != "none") return false;
  b.kind = k == "button" ? BindKind::Button : (k == "axis" ? BindKind::Axis : (k == "hat" ? BindKind::Hat : BindKind::None));
  return true;
}

}  // namespace cc
