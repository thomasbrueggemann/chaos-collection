// Pumpkin Farm Lane: farmhouses, barns and the fixed scenery of the farm. See farm_art.hpp.
#include "render/places/farm_art.hpp"

namespace cc {

bool farmArtBuilding(DrawCtx& c, const Lot& l, int idx, const Mood& md) {
  if (l.kind != LotKind::Farmhouse && l.kind != LotKind::Barn) return false;
  M m{c.g, Xf::T(l.center.x, 0, l.center.z) * Xf::RY(l.yaw), 0, Mode::Toon};
  m.rbox(0, l.hh * 0.5f, 0, l.hw * 2.f, l.hh, l.hd * 2.f, 0.1f, l.wall);
  (void)idx; (void)md;
  return true;
}
bool farmArtProp(DrawCtx& c, const Prop& p, const Mood& md) {
  M m{c.g, Xf::T(p.pos) * Xf::RY(p.yaw), 0, Mode::Toon};
  (void)md;
  switch (p.kind) {
    case PropKind::HayStack: m.sph(0, 1.0f, 0, 2.f, 1.6f, 2.f, p.col); return true;
    case PropKind::Windmill: m.cyl(0, 6.f, 0, 3.f, 12.f, 3.f, p.col); return true;
    case PropKind::Rail: m.box(0, 0.8f, 0, 4.f, 0.15f, 0.12f, p.col); return true;
    case PropKind::Silo: m.cyl(0, 5.f, 0, 4.f, 10.f, 4.f, p.col); return true;
    case PropKind::Tractor: m.box(0, 1.f, 0, 1.6f, 1.6f, 3.f, p.col); return true;
    case PropKind::Corn: m.box(0, 1.f, 0, 6.f, 2.f, 4.f, p.col); return true;
    case PropKind::PumpkinPatch: m.box(0, 0.2f, 0, 4.f, 0.4f, 3.f, p.col); return true;
    case PropKind::FarmStand: m.box(0, 1.f, 0, 2.4f, 2.f, 1.2f, p.col); return true;
    case PropKind::FarmPole: m.cyl(0, 3.5f, 0, 0.25f, 7.f, 0.25f, p.col); return true;
    default: return false;
  }
}
void farmArtWorld(DrawCtx& c, const Game& g, const Mood& md) { (void)c; (void)g; (void)md; }

}  // namespace cc
