// Farm place: buildings, props, items and moving things. See render/place_props.hpp.
#include "render/place_props.hpp"

namespace cc {

bool drawFarmItem(DrawCtx& c, M& m, const Item& it, int idx) { (void)c; (void)m; (void)it; (void)idx; return false; }
bool drawFarmBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) { (void)c; (void)l; (void)idx; (void)md; return false; }
bool drawFarmProp(DrawCtx& c, const Prop& p, const Mood& md) { (void)c; (void)p; (void)md; return false; }
void drawFarmWorld(DrawCtx& c, const Game& g, const Mood& md) { (void)c; (void)g; (void)md; }

}  // namespace cc
