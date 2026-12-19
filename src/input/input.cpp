#include "input/input.hpp"
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace cc {

static std::string guidString(SDL_JoystickGUID g) {
  char buf[64]; SDL_JoystickGetGUIDString(g, buf, sizeof buf); return buf;
}

bool Input::init(Config* c) {
  cfg = c;
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
  // joystick + gamecontroller only: SDL video must never start (raylib/GLFW owns the window)
  if (SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
    std::fprintf(stderr, "SDL joystick init failed: %s (keyboard only)\n", SDL_GetError());
    sdlOk_ = false;
  } else sdlOk_ = true;
  devs_.clear();
  for (int i = 0; i < 2; i++) {
    Device d; d.id = i == 0 ? DEV_KB0 : DEV_KB1; d.keyboard = true;
    d.name = i == 0 ? "Keyboard (WASD)" : "Keyboard (Arrows)";
    d.guid = d.key = i == 0 ? "keyboard0" : "keyboard1";
    devs_.push_back(d);
  }
  if (sdlOk_) {
    SDL_JoystickUpdate();
    for (int i = 0; i < SDL_NumJoysticks(); i++) addJoystick(i);
  }
  lastDev = devs_.size() > 2 ? devs_[2].id : DEV_KB0;
  return sdlOk_;
}

void Input::shutdown() {
  for (Device& d : devs_) if (d.js) { SDL_JoystickClose(d.js); d.js = nullptr; }
  devs_.clear();
  if (sdlOk_) SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS);
  sdlOk_ = false;
}

std::string Input::uniqueKey(const std::string& guid, int instanceId) const {
  // two identical pads share a GUID: the second connected one gets "#2"
  int n = 1;
  for (const Device& d : devs_) if (!d.keyboard && d.connected && d.id != instanceId && d.guid == guid) n++;
  return n == 1 ? guid : guid + "#" + std::to_string(n);
}

void Input::addJoystick(int deviceIndex) {
  SDL_Joystick* js = SDL_JoystickOpen(deviceIndex);
  if (!js) return;
  int id = SDL_JoystickInstanceID(js);
  if (find(id)) { SDL_JoystickClose(js); return; }
  Device d; d.id = id; d.js = js; d.born = SDL_GetTicks() / 1000.0;
  const char* nm = SDL_JoystickName(js);
  d.name = nm ? nm : "Controller";
  d.guid = guidString(SDL_JoystickGetGUID(js));
  d.naxes = SDL_JoystickNumAxes(js); d.nbuttons = SDL_JoystickNumButtons(js); d.nhats = SDL_JoystickNumHats(js);
  const char* serial = SDL_JoystickGetSerial(js);
  // the serial number tells two identical pads apart for good: the order they turn up in changes from start to start
  d.key = serial && *serial ? d.guid + "@" + serial : uniqueKey(d.guid, id);
  for (const Device& o : devs_) if (!o.keyboard && o.connected && o.key == d.key) { d.key = uniqueKey(d.guid, id); break; }
  d.isSwitch = SDL_JoystickGetVendor(js) == 0x057e && SDL_JoystickGetProduct(js) == 0x2009;
  devs_.push_back(d);
  Device& ref = devs_.back();
  if (!touched_) lastDev = id;                            // a pad is there and nobody has pressed anything: show the pad
  readRaw(ref);
  ref.rest = ref.raw;
  applyProfile(ref);
  events_.push_back({InputEvent::Added, id});
}

void Input::removeJoystick(int instanceId) {
  for (Device& d : devs_) if (d.id == instanceId && !d.keyboard) {
    if (d.js) { SDL_JoystickClose(d.js); d.js = nullptr; }
    d.connected = false;
    d.frame = PadFrame{};
    events_.push_back({InputEvent::Removed, instanceId});
  }
}

Device* Input::find(int id) {
  for (Device& d : devs_) if (d.id == id) return &d;
  return nullptr;
}

PadProfile* Input::profileFor(Device& d) {
  if (!cfg) return nullptr;
  auto it = cfg->pads.find(d.key);
  if (it == cfg->pads.end() && d.key != d.guid) it = cfg->pads.find(d.guid);   // 2nd identical pad falls back to the shared profile
  return it == cfg->pads.end() ? nullptr : &it->second;
}

std::vector<int> Input::pads() const {
  std::vector<const Device*> v; for (const Device& d : devs_) if (!d.keyboard && d.connected && !(scripted && d.key.find('@') != std::string::npos)) v.push_back(&d);   // scripted tests: not the real ones
  std::stable_sort(v.begin(), v.end(), [](const Device* a, const Device* b) { return a->key < b->key; });
  std::vector<int> ids; for (const Device* d : v) ids.push_back(d->id);
  return ids;
}

PadProfile Input::guess(Device& d) const {
  SDL_JoystickGUID g = SDL_JoystickGetGUIDFromString(d.guid.c_str());
  char* m = SDL_GameControllerMappingForGUID(g);
  std::string mapping = m ? m : "";
  if (m) SDL_free(m);
  PadProfile p = seedFromMapping(d.guid, d.name, mapping, d.naxes, d.nbuttons, d.nhats);
  if (d.isSwitch) {   // SDL names buttons by place; here the letters printed on them count: A is A
    p.b[(int)Logical::A] = Binding{BindKind::Button, 1, 1, 0, 1}; p.b[(int)Logical::B] = Binding{BindKind::Button, 0, 1, 0, 1};
    p.b[(int)Logical::L] = Binding{BindKind::Axis, 4, 1, 0.f, 1.f};          // as measured on a real Tribute64
    const std::pair<Logical, int> real[] = {{Logical::Z, 9}, {Logical::R, 10}, {Logical::CUp, 8}, {Logical::CDown, 2}, {Logical::CLeft, 3}, {Logical::CRight, 7}, {Logical::Start, 6}};
    for (auto [l, i] : real) p.b[(int)l] = Binding{BindKind::Button, i, 1, 0, 1};
  }
  return p;
}

void Input::applyProfile(Device& d) {
  if (d.keyboard || !cfg) return;
  PadProfile* p = profileFor(d);
  if (p && d.isSwitch) {   // an older version saved a wrong guess for these pads when the setup was skipped: forget it
    const PadProfile bad = defaultGuess(d.guid, d.name, d.naxes, d.nbuttons, d.nhats); bool same = true, broken = false;
    for (int i = 0; i < LOGICAL_COUNT; i++) same &= p->b[i] == bad.b[i];
    auto pair = [&](Logical a, Logical b) { const Binding &x = p->b[(int)a], &y = p->b[(int)b]; return x.kind == y.kind && x.index == y.index && x.dir == -y.dir; };
    broken = !pair(Logical::StickUp, Logical::StickDown) || !pair(Logical::StickLeft, Logical::StickRight) || p->b[0].index == p->b[2].index || p->b[(int)Logical::A] == p->b[(int)Logical::B];   // no pad can be like that
    if (same || broken) { cfg->pads.erase(d.key); cfg->pads.erase(d.guid); cfg->pads.erase(d.guid + "#2"); p = nullptr; }
  }
  if (!p) {
    PadProfile g = guess(d);
    g.known = false;
    if (d.isSwitch) { cfg->pads[d.key] = g; d.needsSetup = false; return; }   // ready to play, no setup needed
    cfg->pads[d.key] = g;
    d.needsSetup = true;
  } else d.needsSetup = !p->known;
}

void Input::saveProfile(Device& d, const PadProfile& p) {
  if (!cfg) return;
  PadProfile q = p; q.guid = d.guid; q.name = d.name; q.known = true; q.seeded = false;
  // identical pads without a confirmed profile of their own inherit this one instead of forcing a second wizard
  std::vector<Device*> inherit;
  for (Device& o : devs_) {
    if (o.keyboard || !o.connected || o.id == d.id || o.guid != d.guid || !o.needsSetup) continue;
    auto own = cfg->pads.find(o.key);
    if (own == cfg->pads.end() || !own->second.known) inherit.push_back(&o);
  }
  cfg->pads[d.key] = q;
  // the shared (plain GUID) profile is what later pads of this model fall back to
  auto sh = cfg->pads.find(d.guid);
  if (d.key != d.guid && (sh == cfg->pads.end() || !sh->second.known)) cfg->pads[d.guid] = q;
  d.needsSetup = false;
  for (Device* o : inherit) {
    if (o->key != d.guid) cfg->pads.erase(o->key);    // drop its provisional guess so the shared profile is used
    o->needsSetup = false;
  }
  cfg->save();
}

void Input::captureRest(Device& d) { d.rest = d.raw; }

void Input::readRaw(Device& d) {
  if (!d.js) return;
  d.raw.axes.resize(d.naxes); d.raw.buttons.resize(d.nbuttons); d.raw.hats.resize(d.nhats);
  for (int i = 0; i < d.naxes; i++) d.raw.axes[i] = std::max(-1.f, SDL_JoystickGetAxis(d.js, i) / 32767.f);
  if (d.isSwitch) for (int i = 4; i < std::min(6, d.naxes); i++) d.raw.axes[i] = std::max(0.f, d.raw.axes[i]);   // triggers read 0 until first touched, then rest at -1: only the pressed half counts
  for (int i = 0; i < d.nbuttons; i++) d.raw.buttons[i] = SDL_JoystickGetButton(d.js, i);
  for (int i = 0; i < d.nhats; i++) d.raw.hats[i] = SDL_JoystickGetHat(d.js, i);
}

// order: up down left right, then the buttons as in Btn; second key 0 = none
struct KeyDef { int key, alt; const char* label; };
static const KeyDef kKeys[2][14] = {
  {{KEY_W, 0, "W"}, {KEY_S, 0, "S"}, {KEY_A, 0, "A"}, {KEY_D, 0, "D"}, {KEY_F, 0, "F"}, {KEY_G, 0, "G"}, {KEY_LEFT_SHIFT, 0, "SHIFT"}, {KEY_Q, 0, "Q"}, {KEY_E, 0, "E"},
   {KEY_R, 0, "R"}, {KEY_C, 0, "C"}, {KEY_Z, 0, "Z"}, {KEY_X, 0, "X"}, {KEY_TAB, 0, "TAB"}},
  {{KEY_UP, 0, ""}, {KEY_DOWN, 0, ""}, {KEY_LEFT, 0, ""}, {KEY_RIGHT, 0, ""}, {KEY_PERIOD, KEY_KP_0, "."}, {KEY_SLASH, KEY_KP_DECIMAL, "/"}, {KEY_RIGHT_SHIFT, 0, "SHIFT"}, {KEY_U, 0, "U"}, {KEY_O, 0, "O"},
   {KEY_I, 0, "I"}, {KEY_K, 0, "K"}, {KEY_J, 0, "J"}, {KEY_L, 0, "L"}, {KEY_ENTER, KEY_KP_ENTER, "ENTER"}}};

std::function<std::string(int)> keyNameOf = [](int key) -> std::string { const char* n = IsWindowReady() ? GetKeyName(key) : nullptr; return n ? n : ""; };

std::string keyLabel(int dev, int i) {
  const KeyDef& k = kKeys[dev == DEV_KB0 ? 0 : 1][std::clamp(i, 0, 13)]; const std::string us = k.label;
  if (us.size() != 1) return us;                          // SHIFT, TAB, arrows: the same everywhere
  const std::string n = keyNameOf(k.key);                 // key codes are places on a US keyboard: ask what is printed there (Y and Z swap in German)
  return n.size() == 1 && n[0] > ' ' && n[0] < 127 ? std::string(1, (char)std::toupper((unsigned char)n[0])) : us;
}

PadFrame keyboardFrame(int dev, const std::function<bool(int)>& down) {
  const KeyDef* K = kKeys[dev == DEV_KB0 ? 0 : 1];
  auto k = [&](int i) { return down(K[i].key) || (K[i].alt && down(K[i].alt)); };
  PadFrame f;
  f.sx = (k(3) ? 1.f : 0.f) - (k(2) ? 1.f : 0.f); f.sy = (k(0) ? 1.f : 0.f) - (k(1) ? 1.f : 0.f);
  f.a = k(4); f.b = k(5); f.z = k(6); f.l = k(7); f.r = k(8); f.cu = k(9); f.cd = k(10); f.cl = k(11); f.cr = k(12); f.start = k(13);
  float m = std::sqrt(f.sx * f.sx + f.sy * f.sy);
  if (m > 1.f) { f.sx /= m; f.sy /= m; }
  return f;
}

bool Input::down(int key) const { return scripted ? keys.count(key) > 0 : IsKeyDown(key); }
bool Input::pressed(int key) const { return scripted ? keys.count(key) && !keysPrev.count(key) : IsKeyPressed(key); }

void Input::readKeyboard(Device& d) {
  auto dn = [this](int key) { return down(key); };
  if (splitKeys) { d.frame = keyboardFrame(d.id, dn); return; }
  if (d.id == DEV_KB1) { d.frame = PadFrame{}; return; }
  PadFrame f = keyboardFrame(DEV_KB0, dn), g = keyboardFrame(DEV_KB1, dn);
  f.sx = clampf(f.sx + g.sx, -1.f, 1.f); f.sy = clampf(f.sy + g.sy, -1.f, 1.f);
  if (float m = std::sqrt(f.sx * f.sx + f.sy * f.sy); m > 1.f) { f.sx /= m; f.sy /= m; }
  f.a |= g.a || down(KEY_SPACE); f.b |= g.b; f.z |= g.z; f.l |= g.l; f.r |= g.r; f.cu |= g.cu; f.cd |= g.cd; f.cl |= g.cl; f.cr |= g.cr; f.start |= g.start;
  d.frame = f;
}

void Input::poll() {
  events_.swap(pending_); pending_.clear();               // what scripted pads did since the last poll
  if (sdlOk_) {
    SDL_Event e;
    SDL_PumpEvents();
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_JOYDEVICEADDED) addJoystick(e.jdevice.which);
      else if (e.type == SDL_JOYDEVICEREMOVED) removeJoystick(e.jdevice.which);
    }
    // a pad that could not be opened at first (still waking up) gets another chance every second
    if (const double now = SDL_GetTicks() / 1000.0; now >= nextScan_) {
      nextScan_ = now + 1.0;
      for (int i = 0; i < SDL_NumJoysticks(); i++) { const Device* d = find(SDL_JoystickGetDeviceInstanceID(i)); if (!d) addJoystick(i); }
    }
  }
  for (Device& d : devs_) {
    d.prev = d.frame;
    if (d.keyboard) { if (useKeyboard) readKeyboard(d); else d.frame = PadFrame{}; continue; }
    if (!d.connected || !d.js) continue;
    readRaw(d);
    if (SDL_GetTicks() / 1000.0 - d.born < 1.5) {       // just woke up: triggers settle at -1, sticks near 0
      for (size_t i = 0; i < d.raw.axes.size(); i++) if (std::fabs(d.raw.axes[i]) < 0.35f || (i >= 4 && d.raw.axes[i] < -0.9f)) { d.rest.axes.resize(d.raw.axes.size()); d.rest.axes[i] = d.raw.axes[i]; }
    }
    PadProfile* p = profileFor(d);
    if (p) d.frame = evalProfile(*p, d.raw);
    if (d.isSwitch && p && !p->known) {   // built-in layout: a second stick works as the C buttons, and the cross walks too
      if (d.raw.axes.size() > 3) { d.frame.cr |= d.raw.axes[2] > 0.6f; d.frame.cl |= d.raw.axes[2] < -0.6f; d.frame.cd |= d.raw.axes[3] > 0.6f; d.frame.cu |= d.raw.axes[3] < -0.6f; }
      auto b = [&](int i) { return i < (int)d.raw.buttons.size() && d.raw.buttons[i]; };
      if (b(11) || b(12) || b(13) || b(14)) { d.frame.sx = (float)(b(14) - b(13)); d.frame.sy = (float)(b(11) - b(12)); }
    }
  }
  // what was touched last?
  for (const Device& d : devs_) {
    const PadFrame& f = d.frame;
    if (d.connected && (f.a || f.b || f.z || f.l || f.r || f.cu || f.cd || f.cl || f.cr || f.start || std::hypot(f.sx, f.sy) > 0.5f)) { lastDev = d.id; touched_ = true; }
  }
  if (useKeyboard) {
    const Vector2 at = scripted ? scriptMouse : GetMousePosition();
    mouse.moved = mouseOn && (std::fabs(at.x - mouse.pos.x) > 0.5f || std::fabs(at.y - mouse.pos.y) > 0.5f); mouse.pos = at;
    mouse.click = mouseOn && (scripted ? scriptClick : IsMouseButtonPressed(MOUSE_BUTTON_LEFT)); scriptClick = false;
    if (mouse.click || pressed(KEY_ESCAPE)) { touched_ = true; if (!splitKeys || lastDev >= 0) lastDev = DEV_KB0; }
  }
}

std::string Input::describe() const {
  std::string s;
  for (const Device& d : devs_) {
    if (d.keyboard) continue;
    char b[256]; std::snprintf(b, sizeof b, "id=%d \"%s\" guid=%s key=%s axes=%d buttons=%d hats=%d %s\n", d.id, d.name.c_str(), d.guid.c_str(), d.key.c_str(), d.naxes, d.nbuttons, d.nhats, d.connected ? "" : "(disconnected)");
    s += b;
  }
  return s;
}

// ---- virtual joysticks (tests) ----
int Input::attachVirtual(int axes, int buttons, int hats) {
  if (!sdlOk_) return -1;
  int idx = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, axes, buttons, hats);
  if (idx < 0) return -1;
  SDL_JoystickUpdate();
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_JOYDEVICEADDED) addJoystick(e.jdevice.which);
  }
  pending_ = events_;
  // newest device
  return devs_.empty() ? -1 : devs_.back().id;
}
void Input::detachVirtual(int id) {
  // find device index by instance id
  for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_JoystickGetDeviceInstanceID(i) == id) { SDL_JoystickDetachVirtual(i); break; }
  SDL_JoystickUpdate();
  SDL_Event e;
  while (SDL_PollEvent(&e)) if (e.type == SDL_JOYDEVICEREMOVED) removeJoystick(e.jdevice.which);
  pending_ = events_;
}
void Input::setVirtualAxis(int id, int axis, float v) { Device* d = find(id); if (d && d->js) SDL_JoystickSetVirtualAxis(d->js, axis, (Sint16)(clampf(v, -1.f, 1.f) * 32767.f)); }
void Input::setVirtualButton(int id, int b, bool down) { Device* d = find(id); if (d && d->js) SDL_JoystickSetVirtualButton(d->js, b, down ? 1 : 0); }
void Input::setVirtualHat(int id, int h, int mask) { Device* d = find(id); if (d && d->js) SDL_JoystickSetVirtualHat(d->js, h, (Uint8)mask); }

}  // namespace cc
