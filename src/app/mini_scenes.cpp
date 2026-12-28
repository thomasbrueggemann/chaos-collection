// Staged pictures of the water, the phone's gadgets and the mini games: --scene swim | dolphin | gadgets | mini_<name>|mini_cup|party
#include "app/app.hpp"
#include "sim/minis/mini_ext.hpp"
#include <cstdlib>

namespace cc {

bool App::miniScene(const std::string& sc) {
  if (sc == "swim" || sc == "dolphin") {
    startShift(2); game.cfg.chaos = 0.f; game.cfg.steal = 0.f; game.plc.beach.next = 999.f; game.plc.beach.thiefNext = 999.f;
    const float s = game.tr.s + 9.f; const int sd = game.world.seaSide;
    for (int i = 0; i < 2; i++) {
      Player& p = game.pl[i]; p.ctl = Ctl::Human; p.st = PState::Walk; p.held = -1; p.vel = v3();
      p.pos = game.world.route.posAt(s + i * 3.f, (float)sd * (game.world.seaLat + (sc == "dolphin" ? 13.f : -1.f))); p.pos.y = 0;
      const V3 o = rightOf(game.world.route.yawAt(s)) * (float)sd; p.yaw = p.visYaw = yawFromDir(o.x, o.z); p.camYaw = p.yaw + (sc == "swim" ? 0.5f : 0.7f); if (sc == "dolphin") p.camYaw += PI_F;
    }
    game.introT = 10.f;
    scriptIn = [this, sc](int i) { PadFrame f; const float t = game.t - sceneT0; if (sc == "swim") { if (t < 3.6f) { f.sy = 0.9f; f.sx = -0.45f; } else if (i == 1 && t > 5.f) { const V3 d = normXZ(game.pl[0].pos - game.pl[1].pos), r = rightOf(game.pl[1].camYaw), w = fwdFromYaw(game.pl[1].camYaw); f.sx = Vector3DotProduct(d, r) * 0.6f; f.sy = Vector3DotProduct(d, w) * 0.6f; f.b = std::fmod(t, 0.8f) < 0.1f; } else if (i == 0 && t > 7.5f) f.sy = 1.f; } return f; };
    sceneT0 = game.t; return true;
  }
  if (sc == "gadgets") {   // rain and a parcel at once, then the disco
    startShift(args.shift); game.introT = 10.f; game.cfg.chaos = 0.f;
    for (int i = 0; i < 2; i++) { game.pl[i].ctl = Ctl::Human; game.pl[i].pos = toWorld(v3(i ? 3.5f : -3.5f, 0, -9.f), game.tr.pos, game.tr.yaw); game.pl[i].yaw = game.pl[i].visYaw = game.pl[i].camYaw = game.tr.yaw; }
    scriptIn = [this](int i) { const float t = game.t - sceneT0; if (i == 0 && t < 5.f) game.gadgets.energy = GADGET_MAX; if (i == 0 && t > 0.5f && game.gadgets.used == 0) gadgetUse(game, Gadget::Rain); if (i == 0 && t > 1.2f && game.gadgets.used == 1) gadgetUse(game, Gadget::Drop); if (i == 0 && t > 5.5f && game.gadgets.used == 2) { game.gadgets.energy = GADGET_MAX; gadgetUse(game, Gadget::Disco); } return PadFrame{}; };
    sceneT0 = game.t; return true;
  }
  auto bots = [this] {      // the crew plays by itself
    scriptIn = [this](int i) { PadFrame f; const MiniGame& m = game.mini;
      if (m.ph == MiniPh::Intro) f.a = m.t > (i ? 2.4f : 1.6f) && m.t < (i ? 2.5f : 1.7f);
      else if (m.playing()) { f = miniRobot(game, i); }
      return f; };
    shotByScreenT = true; screenT = 0; sceneT0 = game.t;
  };
  if (sc == "party" || sc == "mini_cup") {   // the mini games mode from its first game on; or only its end
    args.bots = false; partyStart(); for (int i = 0; i < 2; i++) game.pl[i].ctl = Ctl::Human;
    if (sc == "mini_cup") { game.mini.party.n = game.mini.party.games; static const int got[MINI_RUNNERS] = {17, 12, 14, 9}; for (int i = 0; i < MINI_RUNNERS; i++) game.mini.party.total[i] = got[i]; }
    bots(); return true;
  }
  static const char* names[(int)MiniKind::Pump] = {"race", "bumper", "rain", "potato", "sausage"};
  for (int k = 0; k < MINI_COUNT; k++) if (sc == std::string("mini_") + (k < (int)MiniKind::Pump ? names[k] : miniExt((MiniKind)k)->id)) {      // the crew plays by itself; the clock starts with the rules
    startShift(args.shift); game.introT = 10.f;
    for (int i = 0; i < 2; i++) game.pl[i].ctl = Ctl::Human;
    static const bool phone = std::getenv("CC_MINIPHONE") != nullptr;      // as if somebody held the phone
    if (phone) sceneHold = [this] { game.mini.pad.age = 0; game.mini.pad.on = true; const PadFrame f = game.mini.playing() ? miniRobot(game, 2) : PadFrame{}; game.mini.pad.x = f.sx; game.mini.pad.y = f.sy; game.mini.pad.a = f.a; };
    miniStart(game, (MiniKind)k); bots(); return true;
  }
  return false;
}

}  // namespace cc
