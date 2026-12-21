// City place: world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
#include "sim/game.hpp"

namespace cc {

void dressCity(World& w, Rng& rng) { (void)w; (void)rng; }

void cityInit(Game& g) { (void)g; }
void cityUpdate(Game& g, float dt) { g.plc.city.t += dt; }
float cityDrag(const Game& g, V3 p) { (void)g; (void)p; return 1.f; }
float citySlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }
float cityTruckCap(const Game& g, float want) { (void)g; return want; }
void cityHonk(Game& g, int by) { (void)g; (void)by; }
void cityEventWeights(const Game& g, float* w) { (void)g; (void)w; }
bool cityYardItem(const Game& g, Rng& r, ItemId& out) { (void)g; (void)r; (void)out; return false; }
float citySetPieceMul(const Game& g, int kind) { (void)g; (void)kind; return 1.f; }
void cityFed(Game& g, const Item& it, int by) { (void)g; (void)it; (void)by; }
bool cityYard(Game& g, int lot) { (void)g; (void)lot; return false; }

}  // namespace cc
