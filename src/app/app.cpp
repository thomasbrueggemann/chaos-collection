#include <thread>
#include "ui/tips_hud.hpp"
#include "ui/mini_hud.hpp"
#include "ui/zerog_hud.hpp"
#include "app/app.hpp"
#include "app/guide.hpp"
#include "app/window.hpp"
#include "render/gfx.hpp"
#include "render/phone_fx.hpp"
#include "core/prof.hpp"
#include "rlgl.h"
#include <algorithm>
#include <chrono>
#include <vector>
#include <cstdio>
#include <filesystem>
#include <cstdlib>
#include <sys/stat.h>

namespace cc {

struct ProfAcc { double v[8] = {0}; long n = 0; };
static ProfAcc g_prof;
static double nowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }

float App::pixelScale() const {
  if (args.bench > 0) return args.hidpi == 1 ? 2.f : 1.f;
  float dpi = GetWindowScaleDPI().x;
  if (dpi < 1.f) dpi = 1.f;
  return dpi * (float)cfg.renderScale / 100.f;
}

Target& App::viewTarget(int slot, int lw, int lh) {
  float s = pixelScale();
  int tw = std::max(64, (int)std::lround(lw * s)), th = std::max(64, (int)std::lround(lh * s));
  int ms = gfx.quality.msaa;
  Target& t = tgt[slot];
  if (t.w != tw || t.h != th || t.samples != std::min(ms, 4)) { if (t.fbo) gfx.freeTarget(t); t = gfx.makeTarget(tw, th, true, ms); }
  return t;
}

// ---------------------------------------------------------------- lifecycle
void App::fitWindow(int wantW, int wantH) { fitWindowToMonitor(wantW, wantH); }

// Picks a quality the machine can actually hold. While playing, the frame time is averaged over ~4 s windows; when a window
// averages over 19 ms (60 Hz is being missed on most frames) and the player has not chosen a quality themself, drop one step.
void App::autoQuality(double ms) {
  if (!cfg.qualityAuto || cfg.quality <= 0 || screen != Screen::Play || paused || desk.frozen() || args.vsyncOff || !args.outDir.empty()) { aqN = 0; aqSum = 0; return; }
  if (game.outcome != Outcome::Running || game.introT < 2.f) { aqN = 0; aqSum = 0; return; }
  aqSum += ms; aqN++;
  if (aqN < 240) return;
  double avg = aqSum / aqN; aqN = 0; aqSum = 0;
  static const double thr = std::getenv("CC_AQ_MS") ? std::atof(std::getenv("CC_AQ_MS")) : 19.0;   // env override is for testing
  if (avg > thr) {
    cfg.quality--; gfx.setQuality(Quality::preset(cfg.quality));
    static const char* qn[] = {"LOW", "MEDIUM", "HIGH", "ULTRA"};
    say(std::string("KEEPING IT SMOOTH: GRAPHICS SET TO ") + qn[cfg.quality] + " (CHANGE IN SETTINGS)");
    std::fprintf(stderr, "auto quality: frames averaged %.1f ms, quality lowered to %s\n", avg, qn[cfg.quality]);
    cfg.save();
  }
}

void App::toggleFullscreen() {
  if (!IsWindowFullscreen()) { winBackW = GetScreenWidth(); winBackH = GetScreenHeight(); ToggleFullscreen(); }
  else { ToggleFullscreen(); fitWindow(winBackW > 0 ? winBackW : 1280, winBackH > 0 ? winBackH : 720); }
}

// No more pictures than anybody can see: the world moves 60 steps a second, so more pictures are only heat and fan (a window that
// is not on the screen, or a screen with a refresh rate of its own, does not hold the game back by itself: it drew 95 a second).
// During a call the game stands still and the phone's voice needs the graphics chip: 30 then. Sleeps; never spins.
void App::pace() {
  const double want = 1.0 / ((desk.phase == PhonePhase::Talk || paused) ? 30.0 : 60.0), t = GetTime();
  if (paceNext_ <= 0 || t > paceNext_ + want) paceNext_ = t;      // the start, or far behind: no catching up
  paceNext_ += want;
  const double rest = paceNext_ - GetTime() - 0.0005;
  if (rest > 0) std::this_thread::sleep_for(std::chrono::duration<double>(rest));
}

bool App::init() {
  bool shots = !args.outDir.empty() || args.bench > 0;
  std::string dir = args.configDir.empty() ? defaultConfigDir() : args.configDir;
  if (!shots || !args.configDir.empty()) mkdir(dir.c_str(), 0755);
  // hidden runs and bots never touch the player's own settings: without a folder of their own they start fresh and save nothing
  const bool own = !args.configDir.empty();
  if (!shots || own) { cfg.path = dir + "/config.txt"; cfg.load(cfg.path); }
  if (args.bots && !own) cfg.path.clear();
  if (args.difficulty != 1) cfg.difficulty = args.difficulty;
  SetTraceLogLevel(LOG_WARNING);
  if (args.quality >= 0) cfg.quality = std::clamp(args.quality, 0, 3);
  if (args.renderScale > 0) cfg.renderScale = std::clamp(args.renderScale, 50, 200);
  unsigned flags = FLAG_WINDOW_RESIZABLE;
  if (args.bench > 0) { args.vsyncOff = true; cfg.qualityAuto = false; }
  bool hidpi = args.bench > 0 ? false : args.hidpi < 0 ? !shots : args.hidpi == 1;
  if (hidpi) flags |= FLAG_WINDOW_HIGHDPI;
  if (!args.vsyncOff && !shots) flags |= FLAG_VSYNC_HINT;
  if (shots) flags |= FLAG_WINDOW_HIDDEN;
  SetConfigFlags(flags);
  openWindow(args.bench > 0 ? 1280 : args.width, args.bench > 0 ? 720 : args.height, "CHAOS COLLECTION", !shots, flags);   // never asks the OS for a window it cannot place (see window.hpp)
  if (!IsWindowReady()) return false;
  SetExitKey(0);
  // Lettering and panels go through raylib's batch, which refills the same buffer several times a picture: the driver then waits until the
  // card is done with it (5-10 ms, now and then). A ring of buffers, each long finished when its turn comes again.
  hudBatch = rlLoadRenderBatch(24, 4096); rlSetRenderBatchActive(&hudBatch);
  W = GetScreenWidth(); H = GetScreenHeight();
  if (args.bench > 0) { W = args.width; H = args.height; }
  if (args.vsyncOff || shots) SetTargetFPS(0);
  if (args.fullscreen) toggleFullscreen();
  ui::initFont();
  if (!gfx.init()) { std::fprintf(stderr, "graphics init failed\n"); return false; }
  { Quality q = Quality::preset(cfg.quality);   // developer overrides for profiling single features
    if (const char* e = std::getenv("CC_Q_SHADOW")) q.shadowRes = std::atoi(e);
    if (const char* e = std::getenv("CC_Q_MSAA")) q.msaa = std::atoi(e);
    if (const char* e = std::getenv("CC_Q_SSAO")) q.ssao = std::atoi(e) != 0;
    if (const char* e = std::getenv("CC_Q_BLOOM")) q.bloom = std::atoi(e) != 0;
    if (const char* e = std::getenv("CC_Q_TUFTS")) q.tufts = std::atoi(e);
    if (const char* e = std::getenv("CC_Q_LIGHTS")) q.maxLights = std::atoi(e);
    gfx.setQuality(q); }
  if (args.bench > 0) gfx.setScreen(W, H, (int)(W * pixelScale()), (int)(H * pixelScale()));   // a picture of any size, also one larger than this display
  prepareCast(gfx);
  scene = std::make_unique<Scene>(gfx);
  input.useKeyboard = true;
  input.init(&cfg);
  if (!shots || own) audio.logPath = dir + "/sound.log";
  bool audioOk = audio.init(!args.noAudio && (!shots || args.benchPaced));
  (void)audioOk;
  audio.master = args.bench > 0 ? 0.f : cfg.master; audio.musicVol = cfg.music; audio.sfxVol = cfg.sfx; audio.musicOn = cfg.musicOn;
  audio.applyVolumes();
  // stage game for title/garage truck drawing
  GameCfg gc; gc.seed = 3; gc.shift = 1; gc.style = cfg.style;
  std::array<Player, 2> ps; ps[0].joined = true; ps[1].joined = true; ps[0].ctl = ps[1].ctl = Ctl::Idle;
  stage.init(gc, ps);
  slot[0].ch = cfg.lastChar[0]; slot[0].col = cfg.lastCol[0]; slot[1].ch = cfg.lastChar[1]; slot[1].col = cfg.lastCol[1];
  slot[0].kid = cfg.kid[0]; slot[1].kid = cfg.kid[1];
  return true;
}

void App::shutdown() {
  saveCfg();
  desk.requestStop();
  input.shutdown();
  audio.shutdown();
  for (Target& t : tgt) if (t.fbo) gfx.freeTarget(t);
  gfx.shutdown();
  ui::shutdownFont();
  rlSetRenderBatchActive(nullptr); rlUnloadRenderBatch(hudBatch);
  CloseWindow();
  desk.stop();   // the window is gone already, so nobody waits for the phone server to pack up
}

void App::saveCfg() {
  cfg.lastChar[0] = slot[0].ch; cfg.lastChar[1] = slot[1].ch;
  cfg.lastCol[0] = slot[0].col; cfg.lastCol[1] = slot[1].col;
  cfg.kid[0] = slot[0].kid; cfg.kid[1] = slot[1].kid;
  cfg.save();
}

void App::changeScreen(Screen s) { screen = s; screenT = 0; menuSel = s == Screen::Garage ? 8 : 0; menuSel2 = 0; quitAsk = false; hots.clear(); hotsNext.clear(); }   // the garage starts on GO!

void App::takeScreenshot(const std::string& name) {
  Image img = LoadImageFromScreen();
  std::error_code ec;
  std::filesystem::create_directories(args.outDir, ec);
  ExportImage(img, (args.outDir + "/" + name + ".png").c_str());
  UnloadImage(img);
}

// ---------------------------------------------------------------- navigation edges
Nav App::nav(Device& d, float dt) {
  Nav n;
  PadFrame& pv = navPrev[d.id];
  const PadFrame& f = d.frame;
  auto edge = [&](bool now, bool before) { return now && !before; };
  n.a = edge(f.a, pv.a); n.b = edge(f.b, pv.b); n.start = edge(f.start, pv.start); n.z = edge(f.z, pv.z);
  n.l = edge(f.l, pv.l); n.r = edge(f.r, pv.r); n.cu = edge(f.cu, pv.cu); n.cd = edge(f.cd, pv.cd); n.cl = edge(f.cl, pv.cl); n.cr = edge(f.cr, pv.cr);
  // stick with auto-repeat
  float& rep = navRep[d.id];
  int sx = f.sx > 0.55f ? 1 : (f.sx < -0.55f ? -1 : 0), sy = f.sy > 0.55f ? 1 : (f.sy < -0.55f ? -1 : 0);
  int px = pv.sx > 0.55f ? 1 : (pv.sx < -0.55f ? -1 : 0), py = pv.sy > 0.55f ? 1 : (pv.sy < -0.55f ? -1 : 0);
  bool fire = false;
  if ((sx != px) || (sy != py)) { if (sx || sy) { fire = true; rep = 0.38f; } }
  else if (sx || sy) { rep -= dt; if (rep <= 0) { fire = true; rep = 0.12f; } }
  if (fire) { if (sx > 0) n.right = true; if (sx < 0) n.left = true; if (sy > 0) n.up = true; if (sy < 0) n.down = true; }
  pv = f;
  // keys everybody knows: Enter and Space confirm, Esc goes back (in the game Esc pauses)
  if (d.keyboard && navAt[d.id] != frameNo) {
    const bool second = d.id == DEV_KB1, menu = screen != Screen::Play || paused, alt = input.down(KEY_LEFT_ALT) || input.down(KEY_RIGHT_ALT);
    if (menu) {
      n.start = !second && input.pressed(KEY_TAB);
      if (second == input.splitKeys && !alt && (input.pressed(KEY_ENTER) || input.pressed(KEY_KP_ENTER))) n.a = true;
      if (!second) { n.a |= input.pressed(KEY_SPACE); n.b |= input.pressed(KEY_ESCAPE) || input.pressed(KEY_BACKSPACE); }
    } else if (!second) n.start |= input.pressed(KEY_ESCAPE);
  } else if (d.keyboard && (screen != Screen::Play || paused)) n.start = false;
  navAt[d.id] = frameNo;
  return n;
}

// ---------------------------------------------------------------- main loop
int App::run() {
  if (!init()) return 1;
  sceneSetup();
  if (!args.keys.empty()) scriptLoad();
  auto t0 = std::chrono::steady_clock::now();
  double sumMs = 0, maxMs = 0; long frames = 0; std::vector<float> frameMs;
  std::vector<float> shots = args.shots;
  bool scripted = !args.outDir.empty() || args.bench > 0;
  float scriptClock = 0;
  size_t nextShot = 0;
  float botExit = args.botSeconds;
  while (!quit && !WindowShouldClose()) {
    auto f0 = std::chrono::steady_clock::now();
    float dt = scripted ? 1.f / 60.f : std::min(GetFrameTime(), 0.1f);
    if (args.bench > 0) bench.begin(); else { W = GetScreenWidth(); H = GetScreenHeight(); }
    if (!scripted && (IsKeyPressed(KEY_F11) || ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER)))) { toggleFullscreen(); W = GetScreenWidth(); H = GetScreenHeight(); }
    timeS += dt;
    if (!args.keys.empty()) scriptFrame(dt);
    focusFrame(dt);
    input.poll();
    frame(dt);
    if (!scripted) pace();
    if (static const bool fpsLog = std::getenv("CC_FPSLOG") != nullptr; fpsLog) {      // pictures per second, every 5 s
      static double since = GetTime(); static int count = 0; count++;
      if (GetTime() - since >= 5.0) { std::fprintf(stderr, "fps %.1f\n", count / (GetTime() - since)); since = GetTime(); count = 0; }
    }
    if (args.bench > 0) { bench.end(game.t, gfx.drawCalls, gfx.instances, args.benchPaced); if ((scriptClock += dt) >= args.bench) quit = true; }
    // screenshots at scene times
    else if (scripted) {
      scriptClock += dt;
      float tnow = (screen == Screen::Play && !shotByScreenT) ? game.t - sceneT0 : screenT;
      if (nextShot < shots.size() && tnow >= shots[nextShot]) {
        char nm[64]; std::snprintf(nm, sizeof nm, "%s_%d", args.scene.c_str(), (int)std::lround(shots[nextShot] * 100));
        takeScreenshot(nm);
        nextShot++;
        if (nextShot >= shots.size()) quit = true;
      }
      if (scriptClock > 3000.f) { quit = true; script.failed = !args.keys.empty(); }
    }
    if (botExit > 0 && screen == Screen::Play) { botClock += dt; if (botClock >= botExit) quit = true; }
    auto f1 = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(f1 - f0).count();
    if (frames > 20) { sumMs += ms; maxMs = std::max(maxMs, ms); }
    if (frames > 60) frameMs.push_back((float)ms);
    autoQuality(ms);
    frames++;
    if (frames == 45) if (const char* lp = std::getenv("CC_LIVESHOT")) { Image img = LoadImageFromScreen(); ExportImage(img, lp); UnloadImage(img); }   // dev: grab the live window (checks window fitting)
  }
  double total = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  if (args.bench > 0) bench.report(args.scene + " shift " + std::to_string(args.shift), (int)(W * pixelScale()), (int)(H * pixelScale()));
  else if ((args.botSeconds > 0 || scripted) && frames > 21)
  {
    std::sort(frameMs.begin(), frameMs.end());
    double p99 = frameMs.empty() ? 0 : frameMs[(size_t)(frameMs.size() * 0.99)];
    long over = 0; for (float f : frameMs) if (f > 16.7f) over++;
    std::printf("{\"frames\":%ld,\"wall_s\":%.1f,\"avg_frame_ms\":%.2f,\"max_frame_ms\":%.2f,\"p99_ms\":%.2f,\"over16_pct\":%.2f,\"draw_calls_last_frame\":%d,\"instances_last_frame\":%d,\"sim_t\":%.1f,\"outcome\":%d}\n",
                frames, total, sumMs / (frames - 21), maxMs, p99, frameMs.empty() ? 0.0 : 100.0 * over / frameMs.size(), gfx.drawCalls, gfx.instances, game.t, (int)game.outcome);
  }
  if (std::getenv("CC_PROF") && g_prof.n) std::fprintf(stderr, "prof ms/frame: sim+events %.2f  draw(cpu) %.2f  EndDrawing %.2f  scene.render %.2f  hud %.2f  (batch build %.2f)\n", g_prof.v[0] / g_prof.n, g_prof.v[1] / g_prof.n, g_prof.v[2] / g_prof.n, g_prof.v[3] / g_prof.n, g_prof.v[4] / g_prof.n, g_prof.v[5] / g_prof.n);
  if (std::getenv("CC_PROF") && scene->stageN) std::fprintf(stderr, "render stages ms/view: BeginTex %.2f  clear+gradients %.2f  flush %.2f  EndTex %.2f\n", scene->stage[0] / scene->stageN, scene->stage[1] / scene->stageN, scene->stage[2] / scene->stageN, scene->stage[3] / scene->stageN);
  gpuProfReport();
  shutdown();
  return script.failed ? 1 : 0;
}

void App::frame(float dt) {
  frameNo++; hots.swap(hotsNext); hotsNext.clear();
  shareKeys();
  gfx.beginFrame();
  gfx.drawCalls = 0; gfx.instances = 0;
  screenT += dt;
  phoneTick(dt);
  toastT = std::max(0.f, toastT - dt);
  switch (screen) {
    case Screen::Title: titleFrame(dt); break;
    case Screen::Join: joinFrame(dt); break;
    case Screen::Select: selectFrame(dt); break;
    case Screen::Garage: garageFrame(dt); break;
    case Screen::Levels: levelsFrame(dt); break;
    case Screen::Play: playFrame(dt); break;
    case Screen::Results: resultsFrame(dt); break;
    case Screen::Settings: settingsFrame(dt); break;
    case Screen::Secrets: secretsFrame(dt); break;
    case Screen::Wizard: wizardFrame(dt); break;
    case Screen::Phone: phoneFrame(dt); break;
  }
  { prof::Scope p(prof::Sound); audio.update(dt); }
}

// ---------------------------------------------------------------- play
void App::startShift(int shift) {
  GameCfg gc;
  gc.night = nextNight; nextNight = 0;                       // goals: a night shift (endless extra shifts after the third)
  gc.seed = args.seed != 1 ? args.seed : (uint64_t)(GetTime() * 1000.0) % 100000 + 7;
  if (!args.outDir.empty() || args.bench > 0) gc.seed = args.seed;
  gc.shift = shift; gc.difficulty = cfg.difficulty; gc.chaos = args.chaos; gc.style = cfg.style;
  gc.minis = (cfg.miniOn || args.minis) && args.outDir.empty() && args.bench <= 0;   // sudden mini games: staged pictures and benchmarks go without
  gc.solo = buddyMode; gc.secretsFound = cfg.secretMask();
  // shift twists: every shift has one. A session opens with BOING DAY, after that a surprise, never the same as last time; --twist N forces one
  gc.startLevel = std::min(5, 1 + gc.night);
  const bool staged = !args.outDir.empty() || args.bench > 0;      // pictures and benchmarks: no surprises on a first shift
  if (args.twist >= 0) gc.twist = args.twist % TWIST_COUNT;
  else if (!staged && sessShifts == 0 && gc.night == 0) gc.twist = (int)Twist::Boing;
  else if (sessShifts >= 1 || gc.night > 0) { do gc.twist = (int)(GetRandomValue(0, TWIST_COUNT - 1)); while (gc.twist == lastTwist); }
  lastTwist = gc.twist; sessShifts++;
  // the secret: one shift in four or so hides the DO NOT PRESS button, never two shifts running; --zerog makes sure of it
  gc.zeroG = args.zerog || (!staged && !lastZeroG && GetRandomValue(0, 3) == 0);
  lastZeroG = gc.zeroG;
  std::array<Player, 2> ps = crewFromSlots();
  game = Game{};
  game.init(gc, ps);
  game.phone.used = phoneUsed; game.mini.used = miniUsed;
  if (args.mini >= 0) { game.mini.due = 1.5f; game.mini.used = ((1u << MINI_COUNT) - 1) & ~(1u << (args.mini % MINI_COUNT)); }
  gameLive = true;
  scene->start(game);
  accum = 0; paused = false; botClock = 0; snapPrev.valid = false;
  for (Device& d : input.devices()) navPrev[d.id] = d.frame;   // the press that started the shift doesn't pause it
  newHere = buddyMode && shift == 1 && cfg.bestShift == 0 && !cfg.hinted && !args.bots; firstDone = 0; firstT = 0; for (float& g : firstGone) g = 0;
  changeScreen(Screen::Play);
  audio.setMusic((int)MusicKind::Game, 1.f);
}

std::array<Player, 2> App::crewFromSlots() const {
  std::array<Player, 2> ps;
  for (int i = 0; i < 2; i++) {
    ps[i] = Player{}; ps[i].idx = i;
    ps[i].joined = slot[i].joined || (buddyMode && i == 1);
    ps[i].ch = slot[i].ch; ps[i].col = slot[i].col; ps[i].kid = slot[i].kid;
    ps[i].dev = slot[i].dev;
    ps[i].ctl = slot[i].buddy ? Ctl::Buddy : (slot[i].joined ? Ctl::Human : Ctl::Away);
    if (args.bots && !buddyMode) ps[i].ctl = Ctl::Bot;
    if (slot[i].buddy) ps[i].order = Order::Collect;
  }
  return ps;
}

void App::stepSim(float dt) {
  static PadFrame latch[2];
  if (game.tr.exploded) {   // the big moment: a hit-stop at the bang, then slow motion easing back to full speed
    float e = game.tr.explodeT;
    dt *= e < 0.006f ? 0.03f : 0.18f + 0.82f * std::min(1.f, (e - 0.006f) / 1.6f);   // ~0.2 s of hit-stop, then ~3 s of slow motion
  }
  accum += dt;
  int n = 0;
  while (accum >= tune::SIM_DT && n < 5) {
    for (int i = 0; i < 2; i++) {
      Player& p = game.pl[i];
      if (!p.joined || p.ctl != Ctl::Human) continue;
      PadFrame f;
      if (scriptIn) f = scriptIn(i);
      else if (args.bots) { p.ai.skill = 0.75f; f = game.botFrame(p, tune::SIM_DT); }
      else {
        Device* d = input.find(p.dev);
        if (d) {
          f = d->frame;
          PadFrame& l = latch[i];
          f.a |= l.a; f.b |= l.b; f.z |= l.z; f.l |= l.l; f.r |= l.r; f.cu |= l.cu; f.cd |= l.cd; f.cl |= l.cl; f.cr |= l.cr; f.start |= l.start;
          l = PadFrame{};
        }
      }
      game.setInput(i, f);
    }
    if (sceneHold) sceneHold();
    takeSnap(snapPrev);
    if (practiceOn) practice.step(game, tune::SIM_DT); else game.step(tune::SIM_DT);
    accum -= tune::SIM_DT;
    n++;
  }
  if (accum > tune::SIM_DT * 3) accum = 0;
  // latch fast taps for the next sim step if this frame made no step
  if (n == 0) {
    for (int i = 0; i < 2; i++) {
      Player& p = game.pl[i];
      if (!p.joined || p.ctl != Ctl::Human) continue;
      if (Device* d = input.find(p.dev)) { PadFrame& l = latch[i]; const PadFrame& f = d->frame; l.a |= f.a; l.b |= f.b; l.z |= f.z; l.l |= f.l; l.r |= f.r; l.cu |= f.cu; l.cd |= f.cd; l.cl |= f.cl; l.cr |= f.cr; l.start |= f.start; }
    }
  }
}

void App::layoutViews(Rectangle out[2], int& n) const {
  int humans = 0;
  for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) humans++;
  int bots = 0;
  for (const Player& p : game.pl) if (p.joined) bots++;
  n = humans > 0 ? humans : std::max(1, bots);
  if (game.mini.arena()) n = 1;      // everybody on one bouncy castle: one big picture
  if (n == 1) { out[0] = Rectangle{0, 0, (float)W, (float)H}; return; }
  float div = 8.f;
  if (!cfg.splitVertical) { out[0] = Rectangle{0, 0, W / 2.f - div / 2, (float)H}; out[1] = Rectangle{W / 2.f + div / 2, 0, W / 2.f - div / 2, (float)H}; }
  else { out[0] = Rectangle{0, 0, (float)W, H / 2.f - div / 2}; out[1] = Rectangle{0, H / 2.f + div / 2, (float)W, H / 2.f - div / 2}; }
}

void App::pauseOpen(int dev) {
  paused = true; pauseSel = 0; pauseDev = dev; pauseT = 0;
  audio.play(Sfx::UiSelect, 0.8f);
}

void App::playFrame(float dt) {
  if (practiceOn) { practiceFrame(dt); return; }
  // pause / hand-over / hot-plug
  bool humansPresent = false;
  for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) humansPresent = true;
  for (const InputEvent& e : input.events()) {
    if (e.k == InputEvent::Removed && !args.bots) {
      for (Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human && p.dev == e.id) {
        disconnectedPause = true; disconnectMsg = std::string(charDef(p.ch).name) + "'s pad fell out! (Probably gnome-related.)";
        pauseOpen(-99);
      }
    }
  }
  // a pad that comes back (or any other one) belongs to whoever has lost theirs, and the game goes on
  for (const InputEvent& e : input.events()) if (e.k == InputEvent::Added) if (Device* d = input.find(e.id); d && !d->needsSetup)
    for (Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human && !(input.find(p.dev) && input.find(p.dev)->connected)) { giveDevice(p.idx, e.id); break; }
  const bool esc = input.pressed(KEY_ESCAPE); int anyHuman = -99; bool kbHuman = false;
  for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human) { anyHuman = p.dev; kbHuman |= p.dev == DEV_KB0; }
  if (!args.bots && !paused) {
    if (esc && !kbHuman && !desk.frozen()) pauseOpen(anyHuman);      // Esc always pauses, it never joins anybody
    else for (Device& d : input.devices()) {
      Nav n = nav(d, dt);
      if (!d.connected) continue;
      bool isHuman = false;
      for (const Player& p : game.pl) if (p.joined && p.ctl == Ctl::Human && p.dev == d.id) isHuman = true;
      if (desk.frozen()) { if (isHuman && n.start) desk.hangUp(); continue; }   // on the phone: START hangs up
      if (isHuman && n.start) pauseOpen(d.id);
      // a free device pressing START joins as player 2 on the buddy
      else if (!isHuman && n.start && buddyMode && game.outcome == Outcome::Running) {
        for (int i = 0; i < 2; i++) if (game.pl[i].joined && game.pl[i].ctl == Ctl::Buddy) {
          game.takeOverBuddy(i, d.id);
          slot[i].buddy = false; slot[i].joined = true; slot[i].dev = d.id;
          game.pl[i].kid = slot[i].kid;
        }
      }
    }
  } else if (paused) {
    pauseUpdate(dt);
  }
  (void)humansPresent;
  double pt0 = nowMs();
  if (desk.frozen()) {
    scene->update(game, 0.f);          // nothing moves while somebody is on the phone
  } else if (!paused) {
    { prof::Scope p(prof::Sim); stepSim(dt); }
    prof::Scope p(prof::Fx);
    secretsSync();
    scene->consume(game, game.events);
    presentEvents(dt);
    scene->update(game, dt);
    game.events.clear();
    firstHints(dt);
  } else {
    // keep the world looking alive but frozen
    scene->update(game, 0.f);
  }
  audioFrame(dt);
  double pt1 = nowMs();
  BeginDrawing();
  gfx.toScreen();
  ClearBackground(C(20, 15, 40));
  if (desk.closeup()) drawCallScene(dt); else { drawPlay(desk.frozen() ? 0.f : dt); drawPhoneOverlay(dt); }
  if (paused) drawPause();
  double pt2 = nowMs();
  { prof::Scope p(prof::Swap); endDrawing(); }
  gpuMark("frame");
  double pt3 = nowMs();
  g_prof.v[0] += pt1 - pt0; g_prof.v[1] += pt2 - pt1; g_prof.v[2] += pt3 - pt2; g_prof.n++;
  if (game.mini.party.on) { partyFrame(); return; }
  // results transition
  if (game.outcome != Outcome::Running && game.endT > (game.outcome == Outcome::Win ? 4.2f : 4.6f) && !args.bots) endShiftToResults();
  if (game.outcome != Outcome::Running && game.endT > 6.f && args.bots && args.botSeconds <= 0 && !args.outDir.empty()) {}
}

void App::presentEvents(float dt) {
  (void)dt;
  Rectangle rv[2]; int n; layoutViews(rv, n);
  // listener positions: whatever each camera is looking at
  V3 listen[2]; int ln = 0;
  for (int i = 0; i < 2 && ln < n; i++) if (game.pl[i].joined && (game.pl[i].ctl == Ctl::Human || n == 2 || args.bots)) listen[ln++] = scene->cams[i].target;
  if (ln == 0) listen[ln++] = game.tr.pos;
  for (const Event& e : game.events) {
    if (e.k != EvKind::Sfx) continue;
    float d = 1e9f; int best = 0;
    for (int i = 0; i < ln; i++) { float dd = distXZ(listen[i], e.p); if (dd < d) { d = dd; best = i; } }
    float vol = e.g / (1.f + d * d / 900.f);
    if (vol < 0.03f) continue;
    V3 r = rightOf(game.pl[best].camYaw);
    float side = ((e.p.x - listen[best].x) * r.x + (e.p.z - listen[best].z) * r.z) / (8.f + d);
    audio.play((Sfx)e.a, vol, e.f, clampf(0.5f + side * 0.5f, 0.1f, 0.9f));
  }
}

void App::audioFrame(float dt) {
  (void)dt;
  if (screen != Screen::Play) return;
  float lowStab = 1.f - clampf(game.tr.stab / tune::STAB_MAX, 0.f, 1.f);
  float tempo = 1.f + std::max(0.f, lowStab - 0.4f) * 0.4f + (game.tr.panic ? 0.15f : 0.f);
  const bool mini = game.mini.on();
  int kind = (int)(game.polkaT > 0 || mini ? MusicKind::Polka : MusicKind::Game);
  if (game.outcome == Outcome::Lose) kind = -1;
  if (desk.frozen()) kind = -1;      // silence on the line, please
  audio.setMusic(paused ? (int)MusicKind::Menu : kind, tempo);
  bool eng = !desk.frozen() && !game.tr.exploded && !paused && game.outcome != Outcome::Lose;
  if (mini) { tempo = game.mini.playing() ? 1.12f : 1.f; eng = game.mini.race() && game.mini.playing() && !paused && !desk.frozen(); audio.setMusic(paused ? (int)MusicKind::Menu : kind, tempo); audio.setEngine(eng, clampf(game.mini.r[0].v.z / 15.f, 0.f, 1.2f), 0.45f); return; }
  audio.setEngine(eng, clampf(std::fabs(game.tr.speed) / 14.f, 0.f, 1.2f), 0.6f);
}

void App::takeSnap(SimSnap& s) {
  for (int i = 0; i < 2; i++) s.pl[i] = Snap{game.pl[i].pos, game.pl[i].yaw, game.pl[i].visYaw, 0};
  s.tr = Snap{game.tr.pos, game.tr.yaw, 0, 0};
  s.items.resize(game.items.size()); s.actors.resize(game.actors.size()); s.res.resize(game.res.size());
  for (size_t i = 0; i < game.items.size(); i++) { const Item& it = game.items[i]; s.items[i] = Snap{it.pos, it.yaw, it.pitch, it.roll}; }
  for (size_t i = 0; i < game.actors.size(); i++) s.actors[i] = Snap{game.actors[i].pos, game.actors[i].yaw, 0, 0};
  for (size_t i = 0; i < game.res.size(); i++) s.res[i] = Snap{game.res[i].pos, game.res[i].yaw, 0, 0};
  s.projs.resize(game.projs.size());
  for (size_t i = 0; i < game.projs.size(); i++) s.projs[i] = Snap{game.projs[i].pos, game.projs[i].ang, 0, 0};
  s.valid = true;
}

static bool interpOk(const V3& a, const V3& b) { return dist2XZ(a, b) < 9.f && std::fabs(a.y - b.y) < 3.f; }   // teleports and respawns snap

void App::applyInterp(float alpha) {
  if (!snapPrev.valid || paused) { snapSave.valid = false; return; }
  takeSnap(snapSave);
  const SimSnap& p = snapPrev;
  auto lp = [&](V3& pos, float& yaw, const Snap& o) { if (!interpOk(o.pos, pos)) return; pos = V3{lerpf(o.pos.x, pos.x, alpha), lerpf(o.pos.y, pos.y, alpha), lerpf(o.pos.z, pos.z, alpha)}; yaw = lerpAngle(o.yaw, yaw, alpha); };
  for (int i = 0; i < 2; i++) { lp(game.pl[i].pos, game.pl[i].yaw, p.pl[i]); game.pl[i].visYaw = lerpAngle(p.pl[i].a, game.pl[i].visYaw, alpha); }
  lp(game.tr.pos, game.tr.yaw, p.tr);
  if (p.items.size() == game.items.size()) for (size_t i = 0; i < game.items.size(); i++) { Item& it = game.items[i]; if (!it.alive) continue; const Snap& o = p.items[i]; if (!interpOk(o.pos, it.pos)) continue; lp(it.pos, it.yaw, o); it.pitch = lerpAngle(o.a, it.pitch, alpha); it.roll = lerpAngle(o.b, it.roll, alpha); }
  if (p.actors.size() == game.actors.size()) for (size_t i = 0; i < game.actors.size(); i++) if (game.actors[i].alive) lp(game.actors[i].pos, game.actors[i].yaw, p.actors[i]);
  if (p.res.size() == game.res.size()) for (size_t i = 0; i < game.res.size(); i++) lp(game.res[i].pos, game.res[i].yaw, p.res[i]);
  if (p.projs.size() == game.projs.size()) for (size_t i = 0; i < game.projs.size(); i++) { float dummy = 0; if (interpOk(p.projs[i].pos, game.projs[i].pos)) lp(game.projs[i].pos, dummy, p.projs[i]); }
}

void App::restoreInterp() {
  if (!snapSave.valid) return;
  const SimSnap& s = snapSave;
  for (int i = 0; i < 2; i++) { game.pl[i].pos = s.pl[i].pos; game.pl[i].yaw = s.pl[i].yaw; game.pl[i].visYaw = s.pl[i].a; }
  game.tr.pos = s.tr.pos; game.tr.yaw = s.tr.yaw;
  for (size_t i = 0; i < game.items.size() && i < s.items.size(); i++) { Item& it = game.items[i]; it.pos = s.items[i].pos; it.yaw = s.items[i].yaw; it.pitch = s.items[i].a; it.roll = s.items[i].b; }
  for (size_t i = 0; i < game.actors.size() && i < s.actors.size(); i++) { game.actors[i].pos = s.actors[i].pos; game.actors[i].yaw = s.actors[i].yaw; }
  for (size_t i = 0; i < game.res.size() && i < s.res.size(); i++) { game.res[i].pos = s.res[i].pos; game.res[i].yaw = s.res[i].yaw; }
  for (size_t i = 0; i < game.projs.size() && i < s.projs.size(); i++) game.projs[i].pos = s.projs[i].pos;
  snapSave.valid = false;
}

void App::drawPlay(float dt) {
  applyInterp(std::clamp(accum / tune::SIM_DT, 0.f, 1.f));
  drawPlayInner(dt);
  restoreInterp();
}

void App::drawPlayInner(float dt) {
  Rectangle rv[2]; int n; layoutViews(rv, n);
  int viewPl[2] = {0, 1};
  if (n == 1) {
    int pick = 0;
    for (int i = 0; i < 2; i++) if (game.pl[i].joined && game.pl[i].ctl == Ctl::Human) { pick = i; break; }
    if (!game.pl[pick].joined) pick = game.pl[0].joined ? 0 : 1;
    viewPl[0] = pick;
  } else {
    // humans in slot order; or both bots
    int k = 0;
    for (int i = 0; i < 2; i++) if (game.pl[i].joined && (game.pl[i].ctl == Ctl::Human)) viewPl[k++] = i;
    if (k < 2) { viewPl[0] = 0; viewPl[1] = 1; }
  }
  if (game.mini.on() && !camOverride) { drawMiniGame(dt, rv, n, viewPl); return; }
  if (camOverride) n = 1;
  if (camOverride) rv[0] = Rectangle{0, 0, (float)W, (float)H};
  ui::HudLayout hudL = ui::computeLayout(game, Rectangle{0, 0, (float)W, (float)H}, n, cfg.splitVertical);
  for (int v = 0; v < n; v++) {
    Rectangle r = rv[v];
    viewTarget(v, std::max(64, (int)r.width), std::max(64, (int)r.height));
    Camera3D cam = scene->camera(game, viewPl[v], paused ? 0.f : dt, r.width / r.height);
    if (camOverride) cam = camOverride();
    lastView[v].cam = cam; lastView[v].r = r; lastViews = n;
    double q0 = nowMs();
    scene->render(game, tgt[v], cam, viewPl[v]);
    g_prof.v[3] += nowMs() - q0; g_prof.v[5] += scene->buildMs;
    prof::Scope p(prof::Post); gfx.bloom(tgt[v], v);
  }
  gfx.toScreen();
  for (int v = 0; v < n; v++) {
    const Rectangle r = rv[v]; const Camera3D& cam = lastView[v].cam; const double q1 = nowMs();
    float damage = game.tr.panic ? 0.6f : clampf(1.f - game.tr.stab / 40.f, 0.f, 0.5f);
    { prof::Scope p(prof::Post); gfx.drawTargetToScreen(tgt[v], r, scene->flash, damage, 0.f, v); }
    prof::Scope ph(prof::Hud);
    ui::setGlyphs(glyphsFor(input.find(game.pl[viewPl[v]].dev)));   // every half shows the buttons of its own player
    if (hudOff) continue;
    ui::drawView(*scene, game, r, viewPl[v], cam, timeS, hudL);
    ui::drawClearView(*scene, game, r, viewPl[v], cam, timeS, hudL);
    ui::drawZeroGView(*scene, game, r, viewPl[v], cam, timeS, hudL);
    rlDrawRenderBatchActive(); gpuMark("hud");
    g_prof.v[4] += nowMs() - q1;
  }
  prof::Scope ph(prof::Hud);
  if (hudOff) return;
  if (n == 2) drawDivider(rv[0], rv[1]);
  if (practiceOn) { drawPractice(rv, n, viewPl); return; }
  shareGlyphs();
  ui::drawShared(game, Rectangle{0, 0, (float)W, (float)H}, hudL, timeS);
  ui::drawBanner(game, Rectangle{0, 0, (float)W, (float)H}, timeS, n == 1 && buddyMode);
  ui::drawSecretCard(game, Rectangle{0, 0, (float)W, (float)H}, timeS);
  ui::drawGoalsHud(game, Rectangle{0, 0, (float)W, (float)H}, hudL, timeS);
  ui::drawZeroGShared(game, Rectangle{0, 0, (float)W, (float)H}, timeS, hudL);
  ui::drawClearShared(game, Rectangle{0, 0, (float)W, (float)H}, hudL, timeS);
  if (!paused) drawFirstHints();
  if (toastT > 0) ui::text(toast, W / 2.f, H - 90.f, 30.f, WHITE, ui::Center);
  // silly handover banner
  if (game.handoverT > 0 && game.handoverT < 2.f) {}
}

// ---------------------------------------------------------------- a mini game has the screen
void App::drawMiniGame(float dt, Rectangle rv[2], int n, const int viewPl[2]) {
  game.mini.alpha = paused || desk.frozen() ? 1.f : std::clamp(accum / tune::SIM_DT, 0.f, 1.f);
  for (int v = 0; v < n; v++) {
    const Rectangle r = rv[v]; viewTarget(v, std::max(64, (int)r.width), std::max(64, (int)r.height));
    lastView[v].cam = scene->miniCamera(game, viewPl[v], paused ? 0.f : dt, r.width / r.height); lastView[v].r = r; lastViews = n;
    scene->render(game, tgt[v], lastView[v].cam, viewPl[v]); gfx.bloom(tgt[v], v);
  }
  gfx.toScreen();
  for (int v = 0; v < n; v++) {
    gfx.drawTargetToScreen(tgt[v], rv[v], scene->flash, 0.f, 0.f, v);
    if (hudOff) continue;
    if (n == 2) ui::setGlyphs(glyphsFor(input.find(game.pl[viewPl[v]].dev))); else shareGlyphs();
    ui::drawMiniView(*scene, game, rv[v], viewPl[v], lastView[v].cam, timeS, game.mini.arena());
  }
  if (n == 2) drawDivider(rv[0], rv[1]);
  if (hudOff) return;
  shareGlyphs();
  const ui::GlyphSet own[2] = {glyphsFor(input.find(game.pl[0].dev)), glyphsFor(input.find(game.pl[1].dev))};
  ui::drawMiniShared(game, Rectangle{0, 0, (float)W, (float)H}, timeS, own);
}

void App::drawDivider(Rectangle a, Rectangle b) {
  if (!cfg.splitVertical) {
    float x = a.x + a.width, w = b.x - x;
    DrawRectangle((int)x - 2, 0, (int)w + 4, H, C(20, 15, 40));
    // zigzag stripe of colour down the middle
    for (int y = 0; y < H; y += 28) {
      Color c = (y / 28) % 2 ? C(255, 210, 60) : C(255, 90, 120);
      DrawRectangle((int)x, y, (int)w, 14, c);
    }
  } else {
    float y = a.y + a.height, h = b.y - y;
    DrawRectangle(0, (int)y - 2, W, (int)h + 4, C(20, 15, 40));
    for (int x = 0; x < W; x += 28) { Color c = (x / 28) % 2 ? C(255, 210, 60) : C(255, 90, 120); DrawRectangle(x, (int)y, 14, (int)h, c); }
  }
}

void App::endShiftToResults() {
  desk.leaveShift(game); phoneUsed |= game.phone.used; miniUsed = game.mini.used;
  const int si = std::clamp(game.cfg.shift - 1, 0, SHIFT_COUNT - 1);
  const bool wasOpen = cfg.placeOpen(si + 2);
  if (game.outcome == Outcome::Win) {
    cfg.bestShift = std::max(cfg.bestShift, game.cfg.shift);
    cfg.bestMedal[si] = std::max(cfg.bestMedal[si], game.medal);
    cfg.recount();
  }
  cfg.bestScore[si] = std::max(cfg.bestScore[si], game.score);           // a good try counts too: the score opens the next place
  justOpened = (!wasOpen && si + 2 <= SHIFT_COUNT && cfg.placeOpen(si + 2)) ? si + 2 : 0;
  saveCfg();
  audio.silenceMusic();
  audio.setEngine(false, 0, 0);
  changeScreen(Screen::Results);
  resultsSel = 0;
}

}  // namespace cc

namespace cc {
int runGame(const Args& a) {
  App app(a);
  return app.run();
}
}  // namespace cc
