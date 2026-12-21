#pragma once
// Pumpkin Farm Lane: the farm's buildings and fixed scenery (farm_art.cpp). The moving things (cows, hens, rolling bales, mud)
// and the items are in farm.cpp.
#include "render/place_props.hpp"

namespace cc {

bool farmArtBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md);   // LotKind::Farmhouse and LotKind::Barn
bool farmArtProp(DrawCtx& c, const Prop& p, const Mood& md);               // HayStack, Windmill, Rail, Silo, Tractor, Corn, PumpkinPatch, FarmStand, FarmPole
void farmArtWorld(DrawCtx& c, const Game& g, const Mood& md);              // every frame: wires between the poles, far windmills, crows ...

}  // namespace cc
