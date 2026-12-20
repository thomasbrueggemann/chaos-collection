// CLEAR: staged pictures for review (--scene clear_fire | clear_fire2 | clear_dino | clear_bees | clear_low | clear_panic | clear_lose | clear_hug | clear_jam | clear_hose)
#include "app/app.hpp"
#include "app/args.hpp"
#include <cstdio>
#include <cstdlib>

namespace cc {

bool App::clearScene(const std::string& sc) {
  if (sc.rfind("clear_", 0) != 0) return false;
  startShift(args.shift);
  game.cfg.chaos = 0.f; game.cfg.steal = 0.f;
  for (float t = 0; t < 8.f; t += tune::SIM_DT) { game.step(tune::SIM_DT); game.events.clear(); }
  if (const char* j = std::getenv("CC_JOB")) { game.goalsStartJob(std::atoi(j)); game.goals.golden = 9.f; }   // with the crew job on screen: do the cards fit together?
  for (Player& p : game.pl) { p.ctl = Ctl::Human; p.camYaw = game.tr.yaw; p.camZoom = 0; }
  scriptIn = [](int) { return PadFrame{}; };
  const std::string k = sc.substr(6);
  auto place = [this](int i, V3 local, float faceYawOff = 0.f) {
    Player& p = game.pl[i]; p.pos = game.truckLocal(local); p.pos.y = 0; p.vel = v3(); p.st = PState::Walk; p.burn = 0;
    p.yaw = p.visYaw = game.tr.yaw + faceYawOff; p.camYaw = game.tr.yaw;
  };
  place(0, v3(5.5f, 0, -6.f), -1.2f); place(1, v3(-5.5f, 0, -6.f), 1.2f);
  auto face = [this](int i, V3 at) { Player& p = game.pl[i]; V3 d = at - p.pos; p.yaw = p.visYaw = yawFromDir(d.x, d.z); p.camYaw = p.yaw; };
  if (k == "fire" || k == "fire2") {
    game.igniteTruck(0.8f);
    game.hurtTruck(10.f, "fire", game.tr.pos, true);
    if (k == "fire2") {
      int e = game.spawnItem(ItemId::Extinguisher, game.pl[0].pos + v3(0.2f, 0, 0.2f), v3(), -1); game.items[e].owned = false;
      game.items[e].st = IState::Held; game.items[e].h1 = 0; game.pl[0].held = e;
    }
    face(0, game.tr.pos); face(1, game.tr.pos);
    sceneHold = [this]() { game.tr.fire = std::max(game.tr.fire, 0.7f); game.pl[0].in = PadFrame{}; };
  } else if (k == "dino") {
    game.startEvent(9);
    for (Actor& a : game.actors) if (a.alive && a.k == ActorKind::Dino) { a.hits = 1; a.pos = game.truckLocal(v3(9.f, 0, -4.f)); a.aux = a.pos; }
    face(0, game.truckLocal(v3(9.f, 0, -4.f))); face(1, game.truckLocal(v3(9.f, 0, -4.f)));
    sceneHold = [this]() { for (Actor& a : game.actors) if (a.alive && a.k == ActorKind::Dino) { a.life = 30.f; a.t2 = 3.f; a.aux = a.pos; } };
  } else if (k == "bees") {
    game.startEvent(10);
    face(0, game.tr.pos); face(1, game.tr.pos);
    sceneHold = [this]() { for (Actor& a : game.actors) if (a.alive && a.k == ActorKind::Bees) { a.life = 15.f; a.pos = game.pl[0].pos + v3(0, 2.f, 5.f); } };
  } else if (k == "low") {
    game.hurtTruck(20.f, "hunger", game.tr.pos, true); game.clr.lastCause = Cause::Hungry; game.tr.stab = 24.f;
    sceneHold = [this]() { game.hurtTruck(0.6f, "hunger", game.tr.pos, true); game.tr.stab = 24.f; };
  } else if (k == "panic") {
    place(0, v3(11.f, 0, -9.f), -0.4f); place(1, v3(-12.f, 0, -3.f), 0.4f);
    game.hurtTruck(120.f, "bump", game.tr.pos, true);
    game.tr.whacks = 1;
    sceneHold = [this]() { game.tr.panicT = std::max(game.tr.panicT, 7.3f); };
  } else if (k == "lose") {
    game.hurtTruck(40.f, "fire", game.tr.pos, true); game.hurtTruck(25.f, "hunger", game.tr.pos, true); game.hurtTruck(8.f, "bump", game.tr.pos, true);
    game.tr.stab = 0.f; game.hurtTruck(1.f, "fire", game.tr.pos, true);
    game.tr.panicT = 0.2f;
  } else if (k == "results") {   // the results screen after an explosion
    game.hurtTruck(40.f, "fire", game.tr.pos, true); game.hurtTruck(25.f, "hunger", game.tr.pos, true); game.hurtTruck(8.f, "bump", game.tr.pos, true);
    game.tr.stab = 0.f; game.hurtTruck(1.f, "fire", game.tr.pos, true); game.tr.panicT = 0.1f;
    for (int i = 0; i < 60 * 20 && game.outcome == Outcome::Running; i++) { game.step(tune::SIM_DT); game.events.clear(); }
    for (int i = 0; i < 120; i++) { game.step(tune::SIM_DT); game.events.clear(); }
    endShiftToResults();
    return true;
  } else if (k == "hug") {
    game.startEvent(2);
    face(0, game.tr.pos); face(1, game.tr.pos);
    sceneHold = [this]() { for (Resident& r : game.res) if (r.st == ResState::Attack) r.t = 20.f; };
  } else if (k == "jam") {
    game.startEvent(8); game.clr.jamHits = 1;
    place(0, v3(2.5f, 0, -8.f), 3.0f); place(1, v3(-2.5f, 0, -8.f), 3.0f);
    sceneHold = [this]() { game.tr.jamT = 3.f; };
  } else if (k == "hose") {
    game.startEvent(18);
    for (Actor& a : game.actors) if (a.alive && a.k == ActorKind::Geyser) { a.hits = 1; a.pos = game.truckLocal(v3(9.f, 0, -4.f)); a.aux = a.pos; }
    face(0, game.truckLocal(v3(9.f, 0, -4.f))); face(1, game.truckLocal(v3(9.f, 0, -4.f)));
    sceneHold = [this]() { for (Actor& a : game.actors) if (a.alive && a.k == ActorKind::Geyser) { a.life = 9.f; a.t2 = 3.f; a.aux = a.pos; } };
  }
  { auto old = sceneHold; sceneHold = [this, old]() { static int n = 0; if (std::getenv("CC_CLEARDBG") && (++n % 30) == 0) std::fprintf(stderr, "clear t=%.2f since=%.2f screen=%d\n", game.t, game.t - sceneT0, (int)screen); if (old) old(); }; }
  sceneT0 = game.t;
  return true;
}

}  // namespace cc
