#include "render/place_props.hpp"

namespace cc {

bool drawPlaceItem(DrawCtx& c, M& m, const Item& it, int idx) {
  return drawBeachItem(c, m, it, idx) || drawFarmItem(c, m, it, idx) || drawSnowItem(c, m, it, idx) || drawCityItem(c, m, it, idx);
}
void drawPlaceBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) {
  (void)(drawBeachBuilding(c, l, idx, md) || drawFarmBuilding(c, l, idx, md) || drawSnowBuilding(c, l, idx, md) || drawCityBuilding(c, l, idx, md));
}
bool drawPlaceProp(DrawCtx& c, const Prop& p, const Mood& md) {
  return drawBeachProp(c, p, md) || drawFarmProp(c, p, md) || drawSnowProp(c, p, md) || drawCityProp(c, p, md);
}
void drawPlaceWorld(DrawCtx& c, const Game& g, const Mood& md) {
  switch (g.world.place) {
    case Place::Beach: drawBeachWorld(c, g, md); break;
    case Place::Farm: drawFarmWorld(c, g, md); break;
    case Place::Snow: drawSnowWorld(c, g, md); break;
    case Place::City: drawCityWorld(c, g, md); break;
    default: break;
  }
}
void placeLights(const Game& g, V3 focus, float time, const LightAdd& add) {
  switch (g.world.place) {
    case Place::Beach: BeachLights(g, focus, time, add); break;
    case Place::Farm: FarmLights(g, focus, time, add); break;
    case Place::Snow: SnowLights(g, focus, time, add); break;
    case Place::City: CityLights(g, focus, time, add); break;
    default: break;
  }
}

}  // namespace cc
