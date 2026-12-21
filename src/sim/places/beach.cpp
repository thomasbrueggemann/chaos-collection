// Beach place: world dressing and gameplay. Hooks: see CC_PLACE_HOOKS in sim/place.hpp.
#include "sim/game.hpp"

namespace cc {

void dressBeach(World& w, Rng& rng) { (void)w; (void)rng; }

void beachInit(Game& g) { (void)g; }
void beachUpdate(Game& g, float dt) { g.plc.beach.t += dt; }
float beachDrag(const Game& g, V3 p) { (void)g; (void)p; return 1.f; }
float beachSlip(const Game& g, V3 p) { (void)g; (void)p; return 0.f; }
float beachTruckCap(const Game& g, float want) { (void)g; return want; }
void beachHonk(Game& g, int by) { (void)g; (void)by; }
void beachEventWeights(const Game& g, float* w) { (void)g; (void)w; }
bool beachYardItem(const Game& g, Rng& r, ItemId& out) { (void)g; (void)r; (void)out; return false; }
float beachSetPieceMul(const Game& g, int kind) { (void)g; (void)kind; return 1.f; }
void beachFed(Game& g, const Item& it, int by) { (void)g; (void)it; (void)by; }
bool beachYard(Game& g, int lot) { (void)g; (void)lot; return false; }

}  // namespace cc
