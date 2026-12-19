#pragma once
// Devices: SDL2 joysticks (no SDL video) plus two keyboard clusters. Produces PadFrames.
#include "app/config.hpp"
#include "input/pad.hpp"
#include <functional>
#include <string>
#include <vector>

struct _SDL_Joystick;

namespace cc {

constexpr int DEV_KB0 = -1;   // WASD cluster
constexpr int DEV_KB1 = -2;   // arrow cluster

struct Device {
  int id = 0;                 // SDL instance id (>=0) or DEV_KB*
  bool keyboard = false;
  bool connected = true;
  std::string guid, name, key; // key = config key (guid, or guid#2 for a second identical pad)
  int naxes = 0, nbuttons = 0, nhats = 0;
  _SDL_Joystick* js = nullptr;
  RawPad raw, rest;
  PadFrame frame, prev;
  bool needsSetup = false;    // no saved profile yet
};

// keyboard players: the frame for a set of pressed keys, and what is printed on the keys (0-3 up down left right, 4.. as Btn)
PadFrame keyboardFrame(int dev, const std::function<bool(int)>& down);
const char* keyLabel(int dev, int i);

struct InputEvent { enum K { Added, Removed } k; int id; };

class Input {
 public:
  Config* cfg = nullptr;
  bool useKeyboard = false;      // enabled by the windowed app
  bool init(Config* c);          // SDL joystick + game controller subsystems only
  void shutdown();
  void poll();                   // pump SDL, evaluate frames (call once per rendered frame)
  std::vector<Device>& devices() { return devs_; }
  Device* find(int id);
  const std::vector<InputEvent>& events() const { return events_; }
  std::string describe() const;

  // pad setup: used by the wizard scene and tests
  PadProfile* profileFor(Device& d);
  void applyProfile(Device& d);
  void saveProfile(Device& d, const PadProfile& p);
  void captureRest(Device& d);   // stores the resting reading for later calibration

  // testing helpers
  int attachVirtual(int axes, int buttons, int hats);   // returns SDL instance id or -1
  void detachVirtual(int id);
  void setVirtualAxis(int id, int axis, float v);
  void setVirtualButton(int id, int button, bool down);
  void setVirtualHat(int id, int hat, int mask);

 private:
  std::vector<Device> devs_;
  std::vector<InputEvent> events_;
  bool sdlOk_ = false;
  void addJoystick(int deviceIndex);
  void removeJoystick(int instanceId);
  void readRaw(Device& d);
  void readKeyboard(Device& d);
  std::string uniqueKey(const std::string& guid, int instanceId) const;
};

}  // namespace cc
