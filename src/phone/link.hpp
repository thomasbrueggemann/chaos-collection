#pragma once
// The wire to the phone. RealLink runs phone/start.sh as a child and talks to it on 127.0.0.1 from its own thread, so
// nothing here ever holds up a frame. FakeLink pretends to be a phone inside the process (--phone-fake and tests).
// Neither writes secrets, addresses or anything said on the phone to a log.
#include "core/util.hpp"
#include "phone/jsonv.hpp"
#include <atomic>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace cc {

struct PhoneLink {
  virtual ~PhoneLink() = default;
  virtual void send(const std::string& jsonLine) = 0;
  virtual bool poll(JsonV& msg) = 0;      // next message from the phone side, false if none. {"t":"down","code":..} once when the link is gone
  virtual void tick(float dt) { (void)dt; }
  virtual void requestStop() {}           // ask the other side to finish, without waiting
  virtual bool finished() const { return true; }   // after requestStop(): nothing left to wait for
};

struct RealLinkCfg {
  std::string script;                     // phone/start.sh
  std::vector<std::string> args;
  float controlTimeout = 900.f;           // the first start may have to install packages
};

class RealLink : public PhoneLink {
 public:
  explicit RealLink(RealLinkCfg c);
  ~RealLink() override;                   // stops the child and waits for it (a few seconds at the very most)
  void send(const std::string& jsonLine) override;
  bool poll(JsonV& msg) override;
  void requestStop() override { stop = true; }
  bool finished() const override { return done; }
  int childPid() const { return pid; }
 private:
  void run();
  void push(const std::string& line);
  void down(const char* code);
  RealLinkCfg cfg;
  std::atomic<bool> stop{false}, done{false};
  std::atomic<int> pid{-1};
  std::mutex mu;
  std::deque<JsonV> inbox;
  std::deque<std::string> outbox;
  std::thread th;
};

struct FakeCfg {
  bool automatic = false;                 // answers by itself (bots, tests), else the keyboard does
  bool instant = false;                   // no waiting at all (headless)
  bool connected = false;                 // skip the QR step
  uint64_t seed = 1;
  float missed = 0.15f, silent = 0.10f;   // automatic: how often nobody picks up / nobody decides
  int forceOption = -2;                   // tests: -1 no decision, 0.. option, -3 missed
  std::string text;                       // says this instead of the opening (pictures)
};

class FakeLink : public PhoneLink {
 public:
  explicit FakeLink(FakeCfg c);
  void send(const std::string& jsonLine) override;
  bool poll(JsonV& msg) override;
  void tick(float dt) override;
  // keyboard
  void pressPhone();                      // P: connect / pick up / hang up
  void pressOption(int i);                // 1..3
  void pressGadget(const std::string& id) { if (conn && ready && st == 0) emit("{\"t\":\"gadget\",\"id\":\"" + id + "\"}"); }   // 4..7
  void pad(float x, float y, bool a) { char b[96]; std::snprintf(b, sizeof b, "{\"t\":\"pad\",\"x\":%.3f,\"y\":%.3f,\"a\":%s}", x, y, a ? "true" : "false"); if (conn && ready) emit(b); }
  FakeCfg cfg;
  std::vector<std::string> sent;          // everything the game said, for tests
 private:
  void emit(const std::string& json);
  void answer();
  void finish(int option, const char* by);
  std::deque<JsonV> inbox;
  Rng rng;
  bool conn = false, ready = false;
  float setupT = 0, t = 0, mouthT = 0;
  int callId = -1, st = 0;                // 0 nothing, 1 ringing, 2 talking, 3 saying goodbye
  std::vector<std::string> opts, labels, words;
  size_t said = 0;
  int chosen = -1;
  int autoOption = -1; bool autoMiss = false;
};

std::string findPhoneScript();            // "" if this build has no phone folder

}  // namespace cc
