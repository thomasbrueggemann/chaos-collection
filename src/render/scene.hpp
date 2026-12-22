#pragma once
// Renders a Game into a target: camera, world, characters, particles, decals, sky. No game logic here.
#include "render/models.hpp"
#include "sim/game.hpp"

namespace cc {

struct Particle {
  V3 p, v; float life, max, s0, s1, grav, drag, spin, rot, alpha, flutter;
  Color c; Mode mode; int kind;
};
struct PopText { V3 p; V3 v; std::string text; Color c; float scale, life, max, rot; };
struct Decal { V3 p; float r, life; Color c; float yaw; };
// flying chunks of a destroyed truck (real meshes with a bit of physics), and the eye that bounces away
struct Debris { V3 p, v, rot, spin, size; Color c; int kind; float life, max; bool bounced = false; };
struct Shock { V3 p; float t, max, size; };
struct Mark { V3 p; float yaw, life, len; };   // tyre tracks and scorch marks

struct ViewCam { V3 pos{0, 5, -8}, target{0, 1, 0}; bool init = false, mini = false; float fov = 52.f; float shakeSeed = 0; float zoom = 0; float lift = 0, liftWant = 0; float show = 0; V3 showAt{}; int showKind = 0, showSpot = 0; bool showHelper = false; V3 binOff{}; };   // show: how far the camera has swung to a phone decision

class Scene {
 public:
  explicit Scene(Gfx& g) : g_(g) {}
  Gfx& g_;
  StaticGeo geo;
  std::vector<Particle> parts;
  std::vector<PopText> pops;
  std::vector<Decal> decals;
  std::vector<Debris> debris;
  std::vector<Shock> shocks;
  std::vector<Mark> tracks, scorch;
  float trackAcc = 0;
  void boom(const Game& game, V3 at);
  void updateEffects(const Game& game, float dt);
  void drawEffects(DrawCtx& c, const Game& game);
  float time = 0;
  float flash = 0, shakeAmt = 0;
  float screenSplat[2] = {0, 0}, splatTotal[2] = {3.5f, 3.5f};   // seconds left on the lens, and how long it lasts in all
  double buildMs = 0;
  double stage[4] = {0, 0, 0, 0}; long stageN = 0;
  ViewCam cams[2];
  CharAnim anim[2], miniAnim[MINI_RUNNERS];
  std::vector<CharAnim> resAnim, exAnim;
  int shift = 1;
  bool soloView = false;
  // lifecycle
  void start(const Game& game);
  void applyMood(int shift);
  // per-frame (render dt): turn events into particles/pops, advance effects
  void consume(const Game& game, const std::vector<Event>& events);
  void update(const Game& game, float dt);
  Camera3D camera(const Game& game, int viewPlayer, float dt, float aspect);
  Camera3D miniCamera(const Game& game, int viewPlayer, float dt, float aspect);   // mini_props.cpp
  // draws the 3D world from `cam` into `t`. Returns nothing; the target holds an HDR image.
  void render(const Game& game, const Target& t, const Camera3D& cam, int viewPlayer);
  V2 project(const Camera3D& cam, V3 p, int w, int h, bool* behind = nullptr) const;
  // extra geometry hook (menus: crew line-ups, props) called inside render() before the flush
  std::function<void(DrawCtx&)> extra;
  // a free-standing stage (no game world): menus, character select, garage
  void renderStage(const Target& t, const Camera3D& cam, const std::function<void(DrawCtx&)>& fn, Color skyTop, Color skyBot, const std::function<void(int, int)>& skyFx = {});
  // for the character select / garage previews
  void drawCrewPreview(const Look& look, float yaw, float timeS, CharAnim& a, V3 pos, Arms arms = Arms::Hang);

 private:
  void drawMini(DrawCtx& c, const Game& game);
  void drawGadgets(DrawCtx& c, const Game& game);
  void emit(FxKind k, V3 at, float count, V3 vel, Color c, float scale);
  void drawPlayer(DrawCtx& c, const Game& game, const Player& p, int idx);
  void drawResident(DrawCtx& c, const Game& game, const Resident& r, int idx);
  void drawSky(const Game& game, const Camera3D& cam, DrawCtx& c);
  void collectLights(const Game& game, DrawCtx& c, int viewPlayer);
  Rng fxRng{12345};
  const Game* lastGame_ = nullptr;
};

}  // namespace cc
