// Snow place: world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
#include "sim/game.hpp"

namespace cc {

void dressSnow(World& w, Rng& rng) { (void)w; (void)rng; }

void snowInit(Game& g) { (void)g; }
void snowUpdate(Game& g, float dt) { g.plc.snow.t += dt; }
float snowDrag(const Game& g, V3 p) { (void)g; (void)p; return 1.f; }
float snowSlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }
float snowTruckCap(const Game& g, float want) { (void)g; return want; }
void snowHonk(Game& g, int by) { (void)g; (void)by; }
void snowEventWeights(const Game& g, float* w) { (void)g; (void)w; }
bool snowYardItem(const Game& g, Rng& r, ItemId& out) { (void)g; (void)r; (void)out; return false; }
float snowSetPieceMul(const Game& g, int kind) { (void)g; (void)kind; return 1.f; }
void snowFed(Game& g, const Item& it, int by) { (void)g; (void)it; (void)by; }
bool snowYard(Game& g, int lot) { (void)g; (void)lot; return false; }

}  // namespace cc
