#pragma once
// Everything a phone decision makes visible: helpers and parades, what the truck wears, what falls from the sky, and the
// close-up of whoever is calling.
#include "render/models.hpp"

namespace cc {

void prepareCast(Gfx& g);   // the bodies of everybody who can turn up: crew, residents, callers, medics
Look lookForCaller(Caller c, const Game* g);          // the same look the character has in the world
PhoneKind phoneKindFor(Caller c);
Color callerColor(Caller c);
void drawPhoneExtras(DrawCtx& c, const Game& g, std::vector<CharAnim>& anims);
void drawPhoneWorld(DrawCtx& c, const Game& g);       // truck costume, trails, rain, the bin with a neighbour in it
// a phone decision is just taking effect: where to look (kind 1: at the bin, 2: the truck, 3: the truck and the parade behind it), 0 otherwise
int consequenceShow(const Game& g, V3& at);
float truckLift(const Game& g, float time);           // balloons: how far the truck floats
void drawStuckInBin(DrawCtx& c, const Game& g, const Look& look, const Resident& r, CharAnim& a);

struct CallShot { Caller caller = Caller::Bob; int sit = -1; float t = 0, mouth = 0, look = 0, time = 0, hang = 0; const Game* game = nullptr; };
Camera3D callCamera(const CallShot& s, float aspect);
void drawCallCloseup(DrawCtx& c, const CallShot& s, CharAnim& a);

}  // namespace cc
