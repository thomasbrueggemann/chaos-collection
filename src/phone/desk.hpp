#pragma once
// The switchboard between the game and the phone: turns a ringing character into messages, freezes the world while
// somebody talks, and applies the decision afterwards. Used by the app and by headless runs.
#include "phone/link.hpp"
#include "sim/game.hpp"

namespace cc {

enum class PhonePhase { None, Ringing, In, Talk, Out, Splash };

class PhoneDesk {
 public:
  // connection
  void startReal();
  void startFake(const FakeCfg& c);
  void stop();                                  // waits for the child to go away
  void requestStop();                           // the same without waiting; update() tidies up once it is done
  bool stopping() const { return stop_; }
  bool running() const { return (bool)link; }
  FakeLink* fake() const { return fakeLink; }

  std::vector<std::string> qr; std::string url;
  bool connected = false, ready = false;
  std::string stage; float fraction = 0, overall = 0;   // overall: the whole way, for the one progress bar
  std::string error;                            // a code: python disk port slow gone start missing no_network, or the server's
  // call
  PhonePhase phase = PhonePhase::None;
  float phaseT = 0;
  float mouth = 0, mouthTarget = 0;
  std::string said;                             // the last words, cleaned and shortened for the speech bubble
  std::string ear;                              // listen hear think talk bye: whether the caller's voice arrives (empty: not known)
  float earLevel = 0;
  int option = -1; bool decided = false, missed = false;
  int callId = 0, sit = -1;
  Caller caller = Caller::Bob;
  float lookT = 0;                              // time on the close-up
  float noteT = 0; int noteSit = -1;            // small "nobody picked up" banner
  bool instant = false;
  bool hold = false;                            // the game is paused: the phone's buttons wait
  static constexpr float IN = 0.55f, OUT_ = 0.4f, SPLASH = 2.0f;

  void update(Game* g, float dt);               // every frame (dt real time); g may be null outside a shift
  void leaveShift(Game& g);                     // shift abandoned or over: stop ringing, hang up, forget the planned call
  void hangUp();                                // the player ends the call from the game side
  bool frozen() const { return phase == PhonePhase::In || phase == PhonePhase::Talk || phase == PhonePhase::Out || phase == PhonePhase::Splash; }
  bool lineOpen() const { return closeup(); }     // answered and not hung up yet: the game must not make a sound
  bool closeup() const { return phase == PhonePhase::In || phase == PhonePhase::Talk || phase == PhonePhase::Out; }

  ~PhoneDesk() { stop(); }
  void receive(const std::string& line, Game* g) { JsonV m; if (parseJson(line, m)) handle(m, g); }   // for tests
 private:
  void handle(const JsonV& m, Game* g);
  void setPhase(PhonePhase p) { phase = p; phaseT = 0; }
  void sendRing(const Game& g);
  void syncPlay(Game* g, float dt);             // tells the page what its buttons are for right now
  std::string playSent; float playT = 0;
  void syncPlan(const Game* g);                 // tells the voice what will ring next, or that it won't
  int wire(int id) const { return id + base; }  // the numbers start again in every shift, the messages must not
  void finish(Game* g, int opt, bool wasMissed);
  void linkDown(const std::string& code, Game* g);
  std::unique_ptr<PhoneLink> link;
  FakeLink* fakeLink = nullptr;
  float hangT = 0;
  int base = 0, prepared = -1;                  // prepared: announced and not rung yet (as sent)
  std::vector<std::string> earlier;             // calls of this session, one sentence each, in memory only
  bool stop_ = false;
};

// `ring` for the current call, `prepare` for the planned one (empty if there is none)
std::string ringMessage(const Game& g, int wireId, const std::vector<std::string>& earlier = {});
std::string prepareMessage(const Game& g, int wireId, const std::vector<std::string>& earlier = {});

}  // namespace cc
