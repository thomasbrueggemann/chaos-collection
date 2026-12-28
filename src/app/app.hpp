#pragma once
#include <set>
// The windowed application: screens, input routing, the fixed-step loop, rendering of viewports.
#include "app/args.hpp"
#include "app/bench.hpp"
#include "app/config.hpp"
#include "audio/audio.hpp"
#include "input/input.hpp"
#include "phone/desk.hpp"
#include "render/scene.hpp"
#include "sim/practice.hpp"
#include "ui/draw.hpp"
#include "ui/hud.hpp"
#include "ui/secrets_hud.hpp"
#include "ui/goals_hud.hpp"
#include <functional>
#include <map>
#include <memory>

namespace cc {

enum class Screen { Title, Join, Select, Garage, Play, Results, Wizard, Settings, Phone, Secrets, Levels };

struct Slot {
  bool joined = false, buddy = false, ready = false;
  int dev = 0;
  int ch = 0, col = 0;
  bool kid = false;
};

// one-frame menu edges for a device
struct Nav {
  bool up = false, down = false, left = false, right = false;
  bool a = false, b = false, start = false, z = false, l = false, r = false, cu = false, cd = false, cl = false, cr = false;
  bool any() const { return up || down || left || right || a || b || start || z || l || r || cu || cd || cl || cr; }
};

struct WizardState {
  bool pick = false, pickArmed = false; std::set<int> finished;   // several pads: press a button on the one to set up
  int dups = 0;
  int devId = 0;
  int step = 0;            // index into Logical
  Capture cap;
  bool waitingRelease = false, waitingRest = true;
  float timer = 0;
  PadProfile prof;
  float peak = 0;
  int returnTo = 0;
  bool done = false;
  float doneT = 0;
  std::string msg;
};

class App {
 public:
  explicit App(const Args& a) : args(a) {}
  int run();

  Args args;
  Config cfg;
  Input input;
  void pace();                 // at most 60 pictures a second (30 during a call)
  double paceNext_ = 0;
  float earShown = 0;          // the level shown for the caller's voice
  Audio audio;
  rlRenderBatch hudBatch{};
  Gfx gfx;
  std::unique_ptr<Scene> scene;
  Screen screen = Screen::Title;
  float screenT = 0;
  Slot slot[2];
  bool swapPads = false;   // two gamepads: who is player 1
  bool buddyMode = false;
  int buddyOrderPick = 0;
  int shiftPick = 1;
  int sessShifts = 0, lastTwist = -1, nextNight = 0;   // goals: shifts played this session, the last twist, and the night shift to start next (0: a normal one)
  bool lastZeroG = false;                              // the last shift hid the zero gravity button: not twice running
  Game game;                   // the shift in progress
  Game stage;                  // scratch game used only to draw the garage/title truck
  bool gameLive = false;
  float accum = 0;
  std::function<void()> sceneHold;   // screenshot scenes: re-assert a situation every sim step
  bool paused = false;
  int pauseSel = 0;
  int pauseDev = 0;
  float pauseT = 0;
  float timeS = 0;             // wall time since start
  Target tgt[2];
  Target& viewTarget(int slot, int logicalW, int logicalH);   // (re)creates the HDR target at dpi x render-scale x quality MSAA
  float pixelScale() const;
  int W = 1280, H = 720;
  bool quit = false;
  Bench bench;
  int winBackW = 0, winBackH = 0;
  double aqSum = 0; int aqN = 0;
  void autoQuality(double ms);
  void fitWindow(int wantW, int wantH);
  void toggleFullscreen();
  std::map<int, PadFrame> navPrev;
  std::map<int, float> navRep;
  WizardState wiz;
  int menuSel = 0, menuSel2 = 0;
  float silly[3] = {0, 0, 0};
  int sillyKind = 0; float sillyT = 0;
  CharAnim previewAnim[8];
  std::string toast; float toastT = 0;
  int resultsSel = 0;
  float botClock = 0;
  bool disconnectedPause = false;
  std::string disconnectMsg;
  int shotIdx = 0;
  float gameShotClock = 0;
  bool wantShot = false;
  std::string shotName;
  float titleTruckYaw = 0;
  float sceneT0 = 0;                          // game time at the end of scripted scene setup
  std::function<PadFrame(int)> scriptIn;      // scripted input for screenshot scenes

  // lifecycle
  bool init();
  void shutdown();
  void frame(float dt);
  void changeScreen(Screen s);

  // input
  Nav nav(Device& d, float dt);
  void feedPlayers(float dt);

  // play
  void startShift(int shift);
  void playFrame(float dt);
  void stepSim(float dt);
  void presentEvents(float dt);
  void drawPlay(float dt);
  void drawPlayInner(float dt);
  // render-side interpolation between the last two 60 Hz sim states (smooth on 120 Hz screens)
  struct Snap { V3 pos{}; float yaw = 0, a = 0, b = 0; };
  struct SimSnap { Snap pl[2], tr; std::vector<Snap> items, actors, res, projs; bool valid = false; };
  SimSnap snapPrev, snapSave;
  void takeSnap(SimSnap& s);
  void applyInterp(float alpha);
  void restoreInterp();
  void layoutViews(Rectangle out[2], int& n) const;
  void drawPause();
  void drawDivider(Rectangle a, Rectangle b);
  void audioFrame(float dt);
  bool human(int i) const { return game.pl[i].joined && game.pl[i].ctl == Ctl::Human; }
  void endShiftToResults();
  void pauseOpen(int dev);
  void pauseUpdate(float dt);

  // practice yard (practice.cpp)
  Practice practice; bool practiceOn = false, practiceWanted = false;   // wanted: picked in the title menu
  bool practiceDue();
  std::array<Player, 2> crewFromSlots() const;
  void practiceStart();
  void practiceFrame(float dt);
  void drawPractice(const Rectangle* rv, int n, const int* who);

  // phone calls (phone_ui.cpp)
  PhoneDesk desk;
  bool phoneAsked = false;                    // the step before the first shift is shown once per session
  int phoneNext = 0;                          // after the phone screen: 0 title, 1 start the shift
  uint32_t phoneUsed = 0;                     // situations already played this session
  bool shotByScreenT = false;
  CharAnim callAnim;
  PhonePhase phonePhaseSeen = PhonePhase::None;
  struct LastView { Camera3D cam{}; Rectangle r{}; } lastView[2]; int lastViews = 0;
  std::string bubbleSaid; float bubbleT = 0; int bubbleWords = 0;   // the call's speech bubble: when the last word came
  std::function<Camera3D()> camOverride;      // scripted scenes
  bool hudOff = false;
  uint32_t miniUsed = 0;                      // mini games this session has seen: the next shift starts with new ones
  // the mini games mode (party.cpp): title > MINI GAMES, crew, fighters, and then only mini games, six to a cup
  bool partyMode = false;                     // picked in the title menu
  uint32_t partyUsed = 0;                     // seen in the cups before: the next one brings the others first
  void partyStart();
  void partyFrame();
  void drawMiniGame(float dt, Rectangle rv[2], int n, const int viewPl[2]);
  int justOpened = 0;                          // results: this shift's score just opened this place (0 none)                        // scripted scenes: the picture only (the level select thumbnails)
  void phoneTick(float dt);
  void phoneStart();
  void phoneOpen(int next);
  void phoneFrame(float dt);
  void drawCallScene(float dt);
  void drawPhoneOverlay(float dt);            // ringing bubble, "pull" meter, missed banner, splash
  bool phoneScene(const std::string& sc);
  bool clearScene(const std::string& sc);
  bool miniScene(const std::string& sc);          // mini_scenes.cpp: swimming and the mini games, staged
  bool wonderScene(const std::string& sc);        // wonders_scenes.cpp: --scene wonder_<id> in the real street        // clear_scenes.cpp: staged pictures of the tips

  // what can be pressed: hint bar, mouse, focus, first-shift hints (guide.cpp)
  struct Tip { enum K { Move, Side, OK, Back, Btn_ } k; const char* text; Btn b = Btn::A; };
  const Device* hintDevice();
  void hintBar(std::initializer_list<Tip> tips);
  struct Hot { Rectangle r; int id; std::string name; float lo, mid; };
  std::vector<Hot> hots, hotsNext;            // clickable places: drawn last frame / being drawn
  void hot(Rectangle r, int id, const std::string& name, float lo = 0, float mid = 0);
  const Hot* hotUnder(Vector2 m) const;
  bool mouseRows(Nav& n, int& sel);           // true: clicked
  void menuRow(int id, Rectangle r, const std::string& label, const std::string& value, bool sel, bool arrows, ui::Icon ic = ui::Icon::None);
  void shareKeys();
  bool focused = true, everFocused = false; float focusTry = 0.3f;
  void focusFrame(float dt);
  void endDrawing();                          // EndDrawing plus "click here to play"
  void shareGlyphs();                         // displays for the whole crew show everybody's button
  void giveDevice(int player, int dev);       // mid-shift: this player goes on with another device
  void drawControls(const Device* d, float x, float y, float u);
  bool newHere = false; int firstDone = 0; float firstT = 0, firstGone[3] = {0, 0, 0};
  void firstHints(float dt);
  bool firstGoal(V3& at, Btn& b) const;       // where a beginner goes next and what to press there
  void drawFirstHints();
  V3 markA{}, markB{};
  void scriptPad(const std::vector<std::string>& c, int& phase, float& wait);
  bool quitAsk = false; int quitSel = 0;
  long frameNo = 0; std::map<int, long> navAt;
  // scripted keyboard and mouse (keyscript.cpp)
  struct KeyScript { std::vector<std::vector<std::string>> lines; size_t at = 0; float wait = 0, waited = 0; int phase = 0; bool failed = false; } script;
  void scriptLoad();
  void scriptFrame(float dt);
  std::string screenName() const;
  int lostPlayer() const;                     // whose pad is gone, or -1
  struct PauseE { std::string name, val; int id; };
  std::vector<PauseE> pauseEntries() const;

  // menus
  void titleFrame(float dt);
  void joinFrame(float dt);
  void selectFrame(float dt);
  void garageFrame(float dt);
  void levelsFrame(float dt);              // levels.cpp: pick a place (picture cards) and the difficulty
  void resultsFrame(float dt);
  void settingsFrame(float dt);
  void secretsFrame(float dt);                // the secrets book (secrets_page.cpp)
  void secretsSync();                         // newly found secrets go into the saved profile
  void wizardFrame(float dt);
  void wizardPick(float dt);
  void wizardBegin(int devId, int returnTo);
  void sillyPress(const Nav& n, V3 where);
  void drawStageBackdrop(const std::function<void(DrawCtx&)>& fn, Color top, Color bot, V3 camPos, V3 camTgt, float fov, const std::function<void(int, int)>& sky = {});
  void drawTruckStage(DrawCtx& c, V3 pos, float yaw, const TruckStyle& st, float scale);
  void drawCrewStage(DrawCtx& c, int ch, int col, V3 pos, float yaw, int animIdx, Arms arms, float wob, int dance = -1, float woe = 0.f);   // dance: 0..2 = choreography, woe: 1 = dizzy and defeated
  float stageFire = 0.f;
  std::vector<int> devicesPressing(float dt, bool* anyOut = nullptr);
  void saveCfg();
  void say(const std::string& s) { toast = s; toastT = 2.5f; }
  void takeScreenshot(const std::string& name);
  std::string describeMedals() const;
  // helpers for scripted scenes
  void sceneSetup();
};

}  // namespace cc
