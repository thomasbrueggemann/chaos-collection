// Beach place: buildings, props, items and moving things. See render/place_props.hpp.
#include "render/place_props.hpp"

namespace cc {

bool drawBeachItem(DrawCtx& c, M& m, const Item& it, int idx) { (void)c; (void)m; (void)it; (void)idx; return false; }
bool drawBeachBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) { (void)c; (void)l; (void)idx; (void)md; return false; }
bool drawBeachProp(DrawCtx& c, const Prop& p, const Mood& md) { (void)c; (void)p; (void)md; return false; }
void drawBeachWorld(DrawCtx& c, const Game& g, const Mood& md) { (void)c; (void)g; (void)md; }
void BeachLights(const Game& g, V3 focus, float time, const LightAdd& add) { (void)g; (void)focus; (void)time; (void)add; }

}  // namespace cc
