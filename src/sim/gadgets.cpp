// The phone's four buttons: see gadgets.hpp.
#include "sim/game.hpp"

namespace cc {

const GadgetDef& gadgetDef(Gadget g) {
  static const GadgetDef d[GADGET_COUNT] = {{"honk", "THE PHONE SAYS: HONK!", 1}, {"rain", "THE PHONE SENDS RAIN!", 2}, {"drop", "SPECIAL DELIVERY!", 2}, {"disco", "PHONE DISCO!", 3}};
  return d[std::clamp((int)g, 0, GADGET_COUNT - 1)];
}

bool gadgetUse(Game& g, Gadget k) {
  GadgetSim& G = g.gadgets; const GadgetDef& D = gadgetDef(k);
  if (g.outcome != Outcome::Running || g.cfg.practice || g.mini.on() || g.phone.st == PhSt::Call || G.cd > 0 || G.energy < D.cost || g.tr.exploded) return false;
  const V3 tp = g.tr.pos, up = tp + v3(0, 5.2f, 0); const Color c{150, 255, 190, 255};
  switch (k) {
    case Gadget::Honk: g.honkTruck(-1); break;
    case Gadget::Rain: G.rainT = 4.5f; g.sfx(Sfx::Thunder, tp, 1.5f, 0.35f); break;
    case Gadget::Drop: {
      const float side = g.tr.s < g.world.dumpS * 0.5f ? 1.f : -1.f; const V3 at = toWorld(v3(side * 1.8f, 14.f, -8.f), tp, g.tr.yaw);
      static const ItemId gift[] = {ItemId::BinRecycle, ItemId::FruitCrate, ItemId::Pizza, ItemId::Duck, ItemId::BinBag};
      const int i = g.spawnItem(gift[G.used % 5], at, v3(0, -1, 0)); if (i < 0) return false;
      g.items[i].st = IState::Fly; G.item = i; G.itemT = 0; g.sfx(Sfx::SlideDown, tp, 0.8f, 0.8f); break; }
    case Gadget::Disco: G.discoT = 9.f; g.polkaT = std::max(g.polkaT, 9.f); for (Resident& r : g.res) if ((r.st == ResState::Idle || r.st == ResState::Cheer || r.st == ResState::Startled) && distXZ(r.pos, tp) < 45.f) { r.st = ResState::Dance; r.t = 9.f; } g.sfx(Sfx::Fanfare, tp, 1.2f, 0.7f); g.fx(FxKind::Confetti, up, 50, v3(0, 6, 0)); break;
    default: return false;
  }
  G.energy -= D.cost; G.cd = 0.4f; G.used++; G.uses[(int)k]++;
  g.pop(D.say, up, c, 1.2f);
  return true;
}

void gadgetsUpdate(Game& g, float dt) {
  GadgetSim& G = g.gadgets;
  G.cd = std::max(0.f, G.cd - dt); G.energy = std::min(GADGET_MAX, G.energy + dt / GADGET_FILL);
  if (G.rainT > 0) {   // puts out whatever burns around the truck
    G.rainT -= dt; const V3 tp = g.tr.pos;
    g.tr.fire = std::max(0.f, g.tr.fire - dt * 0.45f);
    for (Item& it : g.items) if (it.alive && it.fire > 0 && distXZ(it.pos, tp) < 7.f) it.fire = std::max(0.f, it.fire - dt * 0.8f);
    if (std::fmod(G.rainT, 0.1f) < dt) g.fx(FxKind::Water, tp + rotY(v3(std::sin(G.rainT * 31.f) * 1.4f, 4.9f, std::cos(G.rainT * 23.f) * 3.2f), g.tr.yaw), 4, v3(0, -5, 0));
  }
  if (G.discoT > 0) {  // even cross neighbours can't stay cross
    G.discoT -= dt;
    for (Resident& r : g.res) if (r.rage > 0 && r.rage < 2.f && distXZ(r.pos, g.tr.pos) < 30.f) r.rage = std::max(0.f, r.rage - dt * 0.18f);
  }
  if (G.item >= 0) {
    G.itemT += dt;
    if (G.item >= (int)g.items.size() || !g.items[G.item].alive || g.items[G.item].st != IState::Fly || G.itemT > 6.f) { G.item = -1; return; }
    Item& it = g.items[G.item]; it.vel.y = std::max(it.vel.y, -4.2f); it.vel.x *= 0.98f; it.vel.z *= 0.98f; it.pitch = it.roll = 0.12f * std::sin(G.itemT * 3.f);
  }
}

}  // namespace cc
