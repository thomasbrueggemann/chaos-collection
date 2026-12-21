// Dispatch of the place hooks (see place.hpp) to the place of the current shift.
#include "sim/game.hpp"

namespace cc {

#define CC_PLACE_CALL(fn, def, ...)                                  \
  switch (world.place) {                                             \
    case Place::Beach: return beach##fn(__VA_ARGS__);                \
    case Place::Farm: return farm##fn(__VA_ARGS__);                  \
    case Place::Snow: return snow##fn(__VA_ARGS__);                  \
    case Place::City: return city##fn(__VA_ARGS__);                  \
    default: return def;                                             \
  }

void Game::placeInit() { plc = PlaceSim{}; CC_PLACE_CALL(Init, (void)0, *this) }
void Game::placeUpdate(float dt) { CC_PLACE_CALL(Update, (void)0, *this, dt) }
bool Game::placeYard(int lot) { CC_PLACE_CALL(Yard, false, *this, lot) }
void Game::placeHonk(int by) { CC_PLACE_CALL(Honk, (void)0, *this, by) }
void Game::placeFed(const Item& it, int by) { CC_PLACE_CALL(Fed, (void)0, *this, it, by) }
float Game::placeDrag(V3 p) const { CC_PLACE_CALL(Drag, 1.f, *this, p) }
float Game::placeSlip(V3 p) const { CC_PLACE_CALL(Slip, 0.f, *this, p) }
float Game::placeTruckCap(float want) const { CC_PLACE_CALL(TruckCap, want, *this, want) }
void Game::placeEventWeights(float* w) const { CC_PLACE_CALL(EventWeights, (void)0, *this, w) }
bool Game::placeYardItem(Rng& r, ItemId& out) const { CC_PLACE_CALL(YardItem, false, *this, r, out) }
float Game::placeSetPieceMul(int kind) const { CC_PLACE_CALL(SetPieceMul, 1.f, *this, kind) }

}  // namespace cc
