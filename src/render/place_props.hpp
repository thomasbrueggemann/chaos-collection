#pragma once
// Drawing for the places (see sim/place.hpp). Each place draws its own buildings, props, items and moving things in
// render/places/<place>.cpp; place_props.cpp hands every call to the right one.
#include "render/models.hpp"
#include <functional>

namespace cc {

bool drawPlaceItem(DrawCtx& c, M& m, const Item& it, int idx);        // place items (ItemId::BeachBall ...): true = drawn
void drawPlaceBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md);   // lots whose kind is not LotKind::House
bool drawPlaceProp(DrawCtx& c, const Prop& p, const Mood& md);       // place props (PropKind::Palm ...): true = drawn
void drawPlaceWorld(DrawCtx& c, const Game& g, const Mood& md);      // moving things, ground patches, weather of the place
// Point lights of the place near `focus` (the viewing player): add(pos, radius, colour (1 = normal, up to ~2 for hot), priority).
// Twelve lights per view in all, nearest first after priority: give big important ones (the tram) a priority of 100 or more.
using LightAdd = std::function<void(V3, float, V3, float)>;
void placeLights(const Game& g, V3 focus, float time, const LightAdd& add);

// Somebody was at a stall, café or tram stop that has been carried off: they stay behind on the spot (city.cpp).
void cityStaysBehind(DrawCtx& c, const Prop& p);

// The same four per place. A place returns false for things that are not its own.
#define CC_PLACE_DRAW(P)                                                    \
  bool draw##P##Item(DrawCtx& c, M& m, const Item& it, int idx);           \
  bool draw##P##Building(DrawCtx& c, const Lot& l, int idx, const Mood& md); \
  bool draw##P##Prop(DrawCtx& c, const Prop& p, const Mood& md);           \
  void draw##P##World(DrawCtx& c, const Game& g, const Mood& md);          \
  void P##Lights(const Game& g, V3 focus, float time, const LightAdd& add);
CC_PLACE_DRAW(Beach)
CC_PLACE_DRAW(Farm)
CC_PLACE_DRAW(Snow)
CC_PLACE_DRAW(City)

}  // namespace cc
