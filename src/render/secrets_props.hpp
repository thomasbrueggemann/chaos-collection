#pragma once
// Secrets: the little scenes under lifted things and the surprises standing around the street. Logic: sim/secrets.cpp.
#include "render/models.hpp"

namespace cc {
void drawSecrets(DrawCtx& c, const Game& g, const Mood& m);                  // after drawUprooted(): scenes, hints, surprises, helper gnomes
void secWiggle(DrawCtx& c, const Game& g, const Prop& p, bool begin);         // around drawProp(): a thing with a secret shakes now and then when somebody walks by
// one scene on its own (developer scene and tests): frame = foot of the scene, `stage` = radius of its hole in metres
void drawSecretScene(DrawCtx& c, const Game* g, int id, V3 at, float yaw, float stage, float near, float act, int used, V3 look);
void drawSecretSurprise(DrawCtx& c, int id, V3 at, float yaw, float near, float act, float aux, float scaleMul, V3 look);
struct Args;
int runSecretsPreview(const Args& a);                                         // --scene secrets-N[-act]: scenes lined up, six to a page (app/secrets_preview.cpp)
}  // namespace cc
