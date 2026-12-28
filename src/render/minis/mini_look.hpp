#pragma once
// How a mini game from src/sim/minis looks. mini_props.cpp draws the arena, the runners and the camera; this adds the game's own things.
#include "render/scene.hpp"
#include "sim/minis/mini_ext.hpp"

namespace cc {

struct MiniLook {
  Color deck[2] = {{255, 214, 92, 255}, {255, 196, 60, 255}};                                 // the arena's two colours
  bool ownFloor = false;                                                                       // no deck and no rim: the game draws what people stand on
  float nameY = 2.9f;                                                                          // how high the names float over the heads
  void (*world)(DrawCtx& c, const Game& g, float t) = nullptr;                                 // things in the arena
  void (*pose)(const Game& g, int i, Pose& P, Xf& root, float t) = nullptr;                    // change how runner i stands (while playing)
  void (*extra)(DrawCtx& c, const Game& g, int i, M m, float t, Color col) = nullptr;          // things runner i wears or holds; m: its frame, feet at 0, faces +z
  bool (*camera)(const Game& g, int runner, float aspect, V3& pos, V3& tgt, float& fov) = nullptr;   // a track's own camera behind that runner
  void (*art)(float x, float y, float r, float t) = nullptr;                                   // 2D: the round picture on the rules card (radius r, already filled with deck[0])
  void (*hud)(const Game& g, Rectangle full, float t) = nullptr;                               // 2D: signs on the whole screen (while playing)
};
const MiniLook* miniLook(MiniKind k);                                                         // null for the first five
Color miniColor(const Game& g, int i);                                                         // a runner's colour

extern const MiniLook lookPump, lookWaffle, lookColour, lookChicken, lookPaint, lookToilet, lookGnome, lookSlide;

}  // namespace cc
