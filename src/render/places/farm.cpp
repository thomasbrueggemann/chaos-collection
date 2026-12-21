// Farm place: the moving things (cows, hens, rolling bales, mud) and the farm's items. Buildings and fixed scenery: farm_art.cpp.
#include "render/place_props.hpp"
#include "render/places/farm_art.hpp"

namespace cc {

bool drawFarmItem(DrawCtx& c, M& m, const Item& it, int idx) { (void)c; (void)m; (void)it; (void)idx; return false; }
bool drawFarmBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) { return farmArtBuilding(c, l, idx, md); }
bool drawFarmProp(DrawCtx& c, const Prop& p, const Mood& md) { return farmArtProp(c, p, md); }
void drawFarmWorld(DrawCtx& c, const Game& g, const Mood& md) { farmArtWorld(c, g, md); }
void FarmLights(const Game& g, V3 focus, float time, const LightAdd& add) { (void)g; (void)focus; (void)time; (void)add; }

}  // namespace cc
