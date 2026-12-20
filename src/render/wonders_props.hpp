#pragma once
// Wonders: drawing. Logic and timing live in sim/wonders.cpp; everything here only reads that state. Each function draws one wonder
// at one moment (inst.t seconds since it began), so the developer scene can show any of them at any time.
#include "render/models.hpp"
#include "sim/wonders.hpp"

namespace cc {
void drawWonders(DrawCtx& c, const Game& g, const Mood& m);                          // after drawSecrets(): everything that stands, flies or walks
void wonderProp(DrawCtx& c, const Game& g, const Prop& p, bool begin);               // around drawProp(): a sneezing tree leans and goes bald (ends with secWiggle(false))
void wonderHouse(DrawCtx& c, const Game& g, int lot, bool begin);                    // around drawHouse(): hopping houses
void wonderTreePre(DrawCtx& c, const WInst& i, const Prop& p);
void drawWonderEyes(DrawCtx& c, const WInst& i, const Lot& l);
void drawWonderTree(DrawCtx& c, const WInst& i, const Prop& p);
void drawWonderLamp(DrawCtx& c, const WInst& i, const Prop& p);
void drawWonderZebra(DrawCtx& c, const WInst& i);
void drawWonderWhale(DrawCtx& c, const WInst& i);
void drawWonderBird(DrawCtx& c, const WInst& i);                                     // i.tgt = the top of the head
void drawWonderShadow(DrawCtx& c, const WInst& i, V3 foot, float camYaw);
void drawWonderDucks(DrawCtx& c, const Wonders& w, const WInst& i);
void drawWonderSun(DrawCtx& c, const WInst& i);
struct Args;
int runWondersPreview(const Args& a);                                                // --scene wonders-all (app/wonders_preview.cpp)
}  // namespace cc
