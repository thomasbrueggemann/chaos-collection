// Farm place: world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
#include "sim/game.hpp"

namespace cc {

void dressFarm(World& w, Rng& rng) { (void)w; (void)rng; }

void farmInit(Game& g) { (void)g; }
void farmUpdate(Game& g, float dt) { g.plc.farm.t += dt; }
float farmDrag(const Game& g, V3 p) { (void)g; (void)p; return 1.f; }
float farmSlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }
float farmTruckCap(const Game& g, float want) { (void)g; return want; }
void farmHonk(Game& g, int by) { (void)g; (void)by; }
void farmEventWeights(const Game& g, float* w) { (void)g; (void)w; }
bool farmYardItem(const Game& g, Rng& r, ItemId& out) { (void)g; (void)r; (void)out; return false; }
float farmSetPieceMul(const Game& g, int kind) { (void)g; (void)kind; return 1.f; }
void farmFed(Game& g, const Item& it, int by) { (void)g; (void)it; (void)by; }
bool farmYard(Game& g, int lot) { (void)g; (void)lot; return false; }

}  // namespace cc
