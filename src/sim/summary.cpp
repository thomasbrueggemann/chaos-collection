#include "sim/game.hpp"

namespace cc {

std::string summaryJson(const Game& g, const char* mode, float wall) {
  Json j;
  j.begin('{');
  j.val("mode", std::string(mode));
  j.val("seed", (int)g.cfg.seed);
  j.val("shift", g.cfg.shift);
  j.val("difficulty", g.cfg.difficulty);
  j.val("outcome", std::string(g.outcome == Outcome::Win ? "win" : (g.outcome == Outcome::Lose ? "lose" : "timeout")));
  j.val("sim_seconds", g.t);
  j.val("wall_seconds", wall);
  j.val("houses_served", g.housesServed);
  j.val("houses_total", g.nHouses);
  j.val("items_fed", g.st.itemsFed);
  j.val("bins_fed", g.st.binsFed);
  j.val("npc_fed", g.st.npcFed);
  j.val("player_fed", g.st.playerFed);
  j.val("npc_share", g.st.itemsFed > 0 ? (double)g.st.npcFed / g.st.itemsFed : 0.0);
  j.val("score", g.score);
  j.val("quota", g.quota);
  j.val("medal", g.medal);
  j.val("truck_progress", g.world.dumpS > 0 ? g.tr.s / g.world.dumpS : 0.f);
  j.val("final_stability", g.tr.stab);
  j.val("reached_dump", g.tr.reachedDump);
  j.val("truck_stuck_max_s", g.maxStuck);
  j.val("nan_found", g.nanFound);
  j.val("player_out_of_world", g.outOfWorld);
  j.val("events_fired", g.st.eventsFired);
  j.obj("events");
  for (int i = 0; i < EVENT_TYPES; i++) if (g.eventCount[i]) j.val(eventName(i), g.eventCount[i]);
  j.closeObj();
  j.obj("stats");
  j.val("fires", g.st.fires); j.val("tumbles", g.st.tumbles); j.val("bin_heads", g.st.binHeads); j.val("slurps", g.st.slurps);
  j.val("complaints", g.st.complaints); j.val("explosions_averted", g.st.explosionsAverted); j.val("perfect_crushes", g.st.perfectCrushes);
  j.val("catapults", g.st.catapults); j.val("extinguished", g.st.extinguished); j.val("honks", g.st.honks); j.val("farts", g.st.farts);
  j.val("truck_bumps", g.st.truckBumps); j.val("bonks", g.st.bonks);
  j.closeObj();
  j.obj("rage");
  j.val("thefts", g.st.thefts); j.val("stare", g.st.rageStare); j.val("steaming", g.st.rageSteam); j.val("rampages", g.st.rampages);
  j.val("tugs", g.st.tugs); j.val("tugs_won", g.st.tugsWon); j.val("returns", g.st.returns); j.val("mobs", g.st.mobs);
  j.val("hopper_raids", g.st.hopperRaids); j.val("rides", g.st.rides); j.val("slipper_hits", g.st.slipperHits);
  j.val("charmed", g.st.charmed); j.val("distracted", g.st.distracted); j.val("give_ups", g.st.giveUps); j.val("bangs", g.st.rageBangs);
  j.val("max_busy_s", g.maxRageBusy);
  j.closeObj();
  if (g.phone.on || g.phone.any || g.phone.calls) {
    j.obj("phone");
    j.val("calls", g.phone.calls);
    int missed = 0, alone = 0; for (const CallLog& l : g.phone.log) { missed += l.missed; alone += l.alone; }
    j.val("missed", missed); j.val("decided_alone", alone);
    j.arr("log");
    for (const CallLog& l : g.phone.log) {
      const Situation& S = situation(l.sit);
      j.obj(); j.val("t", l.t); j.val("left", l.left); j.val("situation", std::string(S.id)); j.val("option", std::string(l.opt >= 0 ? S.options[l.opt].id : "cancelled")); j.val("missed", l.missed); j.closeObj();
    }
    j.closeArr(); j.closeObj();
  }
  // comedy density
  double dur = std::max(1.0, (double)g.t);
  double gapMax = 0, prev = 0;
  for (const Beat& b : g.beats) { gapMax = std::max(gapMax, (double)b.t - prev); prev = b.t; }
  gapMax = std::max(gapMax, dur - prev);
  j.obj("comedy");
  j.val("beats", (int)g.beats.size());
  j.val("beats_per_minute", g.beats.size() * 60.0 / dur);
  j.val("longest_quiet_gap_s", gapMax);
  j.closeObj();
  j.obj("damage_by_cause");
  for (const auto& kv : g.dmgBy) j.val(kv.first.c_str(), kv.second);
  j.closeObj();
  j.val("stability_min", g.stabMin);
  j.arr("stability_every_10s");
  for (int i = 0; i < g.stabHistN; i++) j.item(g.stabHist[i]);
  j.closeArr();
  j.closeObj();
  return j.out;
}

}  // namespace cc
