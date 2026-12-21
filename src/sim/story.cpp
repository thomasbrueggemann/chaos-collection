// What happened in this shift, in short plain sentences: the raw material for the lines the characters say on the phone.
// Only looks at the simulation, never changes it and never draws a random number. Runs only while a phone is connected.
#include "sim/game.hpp"
#include <algorithm>
#include <cstdio>

namespace cc {

namespace {

// The crew keeps the names the callers use. Typed-in names never get here: facts are about the characters, not about people.
std::string crewName(const Player& p) {
  if (p.ctl == Ctl::Buddy) return callerDef(Caller::Buddy).name;
  return callerDef((Caller)((int)Caller::Barb + std::clamp(p.ch, 0, 5))).name;
}
std::string owner(const Game& g, int lot) { return lot >= 0 && lot < (int)g.res.size() ? callerDef((Caller)(int)g.res[lot].kind).name : "a neighbour"; }

// Things worth a sentence when the truck eats them or somebody misses them. "" = too ordinary.
const char* thing(int id) {
  switch ((ItemId)id) {
    case ItemId::Gnome: return "Gerald the garden gnome"; case ItemId::Flamingo: return "Sheila the garden flamingo"; case ItemId::Bbq: return "a barbecue";
    case ItemId::Mailbox: return "a mailbox"; case ItemId::Lawnmower: return "a lawn mower"; case ItemId::Trampoline: return "a trampoline"; case ItemId::Pool: return "a paddling pool";
    case ItemId::Dish: return "a satellite dish"; case ItemId::Tuba: return "a tuba"; case ItemId::Sofa: return "a whole sofa"; case ItemId::Fridge: return "a fridge"; case ItemId::Piano: return "a piano";
    case ItemId::Chilli: return "a pile of hot chillies"; case ItemId::Beans: return "a lot of beans"; case ItemId::Soap: return "a lot of soap"; case ItemId::Disco: return "a disco ball"; case ItemId::Duck: return "a rubber duck";
    case ItemId::Bowling: return "a bowling ball"; case ItemId::Banana: return "a banana peel"; case ItemId::Pizza: return "a pizza"; case ItemId::Toilet: return "a toilet"; case ItemId::Pumpkin: return "a pumpkin";
    case ItemId::Scarecrow: return "a scarecrow"; case ItemId::XmasTree: return "a Christmas tree"; case ItemId::Cactus: return "a cactus"; case ItemId::Bench: return "a garden bench"; case ItemId::BirdBath: return "a bird bath";
    case ItemId::Wheelbarrow: return "a wheelbarrow"; case ItemId::Umbrella: return "a garden umbrella"; case ItemId::Unicorn: return "a toy unicorn"; case ItemId::Bongos: return "bongo drums"; case ItemId::Trophy: return "a trophy";
    case ItemId::FlowerPot: return "a flower pot"; case ItemId::Lounger: return "a sun lounger"; case ItemId::Kayak: return "a kayak";
    case ItemId::BeachBall: return "a beach ball"; case ItemId::Sandcastle: return "a prize sandcastle"; case ItemId::Surfboard: return "a surfboard";
    case ItemId::HayBale: return "a hay bale"; case ItemId::MilkChurn: return "a milk churn"; case ItemId::Snowman: return "a snowman";
    case ItemId::Sled: return "a sled"; case ItemId::FruitCrate: return "a crate of fruit"; case ItemId::Lantern: return "a paper lantern";
    default: return "";
  }
}

// What the event director throws at the street, told as something that happened. nullptr: nothing to tell.
struct EventLine { int fun; const char* text; };
EventLine eventLine(int k) {
  switch (k) {
    case 0: return {7, "A raccoon jumped out of a bin."}; case 1: return {7, "A bin rolled away all by itself."};
    case 3: return {6, "A dog came running and wanted the trash for itself."}; case 4: return {8, "A goose came along and honked at everybody."};
    case 5: return {7, "A fire hydrant turned into a fountain."}; case 6: return {7, "A lawn mower drove off without anybody."};
    case 7: return {6, "The truck's brakes took a little break."}; case 8: return {5, "Something got stuck in the truck's crusher."};
    case 9: return {9, "A big inflatable dinosaur came down the street."}; case 10: return {4, "Bees buzzed around the street."};
    case 11: return {8, "A barbecue took off like a rocket."}; case 12: return {5, "A hole opened up in the road."};
    case 13: return {7, "Seagulls came to steal the trash."}; case 14: return {8, "The truck's radio would only play polka."};
    case 15: return {6, "There was slippery garbage juice on the road."}; case 16: return {5, "A strong wind blew down the street."};
    case 17: return {2, "There was a big flash of lightning."}; case 18: return {7, "A garden hose went wild and danced around."};
    default: return {0, nullptr};
  }
}

}  // namespace

void Game::storyNote(int key, int fun, const std::string& text) {
  for (StoryNote& n : phone.story) if (n.key == key) { n.n++; n.t = t; n.fun = std::max(n.fun, fun); n.text = text; return; }
  if (phone.story.size() >= 80) phone.story.erase(phone.story.begin());
  phone.story.push_back({t, fun, key, 1, text});
}

// Called every step while the phone is on: compares with the step before and writes down what is new.
void Game::storyWatch() {
  StoryEyes& E = phone.eyes;
  const bool first = !E.open; E.open = true;
  for (const Player& p : pl) {
    if (p.joined && !first && (int)p.st != E.st[p.idx]) {
      const std::string N = crewName(p); const int k = 1000 + p.idx * 20;
      switch (p.st) {
        case PState::StuckBin: storyNote(k, 10, N + " fell head first into a bin."); break;
        case PState::Slurp: storyNote(k + 1, 10, N + " got slurped up by the truck."); break;
        case PState::Catapult: storyNote(k + 2, 9, N + " flew high up into the air."); break;
        case PState::Nap: storyNote(k + 3, 9, N + " fell asleep at work."); break;
        case PState::Tumble: storyNote(k + 4, 5, N + " fell over."); break;
        default: break;
      }
    }
    E.st[p.idx] = (int)p.st;
  }
  E.items.resize(items.size());
  for (int i = 0; i < (int)items.size(); i++) {
    const Item& it = items[i]; StoryEyes::It& o = E.items[i];
    const bool fresh = !o.alive || o.id != (int)it.id; const int key = 3000 + std::max(0, it.lot) * 100 + (int)it.id;
    if (!first) {
      if (it.alive && it.pTaken && (fresh || !o.taken)) {
        const int by = it.lot >= 0 && it.lot < (int)res.size() ? res[it.lot].thief : -1; const char* w = thing((int)it.id);
        bool known = false; for (LostThing& l : phone.lost) if (l.lot == it.lot && l.id == (int)it.id) { known = true; l.eaten = false; l.t = t; }
        if (!known) phone.lost.push_back({it.lot, (int)it.id, false, t});
        if (*w) storyNote(key, 8, (by >= 0 && by < 2 && pl[by].joined ? crewName(pl[by]) : std::string("The crew")) + " took " + w + " away from " + owner(*this, it.lot) + ".");
      } else if (it.alive && !it.pTaken && it.lot >= 0 && (fresh ? isPrecious(it.id) && std::any_of(phone.lost.begin(), phone.lost.end(), [&](const LostThing& l) { return l.lot == it.lot && l.id == (int)it.id; }) : o.taken)) {   // back in its garden, or on its way there
        std::erase_if(phone.lost, [&](const LostThing& l) { return l.lot == it.lot && l.id == (int)it.id; });
        std::erase_if(phone.story, [&](const StoryNote& n) { return n.key == key; });
        if (*thing((int)it.id)) storyNote(7000 + it.lot, 5, owner(*this, it.lot) + " got " + thing((int)it.id) + " back.");
      }
      if (!it.alive && o.alive && st.itemsFed > E.fed && distXZ(it.pos, hopperPos()) < 6.f) {
        const char* w = thing(o.id);
        const bool theirs = it.lot >= 0 && it.lot < (int)res.size() && isPrecious((ItemId)o.id);
        if (theirs) {
          bool known = false; for (LostThing& l : phone.lost) if (l.lot == it.lot && l.id == o.id) { l.eaten = true; l.t = t; known = true; }
          if (!known) phone.lost.push_back({it.lot, o.id, true, t});
        }
        if (*w && theirs) storyNote(3000 + it.lot * 100 + o.id, 10, std::string("The truck ate ") + w + ". It belonged to " + owner(*this, it.lot) + ".");
        else if (*w) storyNote(2000 + o.id, 8, std::string("The truck ate ") + w + ".");
      }
    }
    o.alive = it.alive; o.id = (int)it.id; o.taken = it.alive && it.pTaken;
  }
  E.fed = st.itemsFed;
  for (int k = 0; k < 32; k++) { if (!first && eventCount[k] > E.ev[k]) { EventLine l = eventLine(k); if (l.text) storyNote(100 + k, l.fun, l.text); } E.ev[k] = eventCount[k]; }
  if (E.res.size() != res.size()) E.res.assign(res.size(), (int)ResState::Idle);
  for (int i = 0; i < (int)res.size(); i++) {
    const Resident& r = res[i];
    if (!first && (int)r.st != E.res[i]) {
      const std::string N = owner(*this, i);
      if (r.st == ResState::Tug) storyNote(5000 + i, 8, N + " and the crew had a big tug of war.");
      else if (r.st == ResState::Ride) storyNote(5100 + i, 9, N + " rode along on the truck.");
      else if (r.st == ResState::Chase) storyNote(5200 + i, 6, N + " ran after the crew.");
    }
    E.res[i] = (int)r.st;
  }
  if (!first && st.burps > E.burps) storyNote(1, 8, "The truck burped very loudly.");
  if (!first && st.farts > E.farts) storyNote(2, 8, "The truck made a rude noise at the back.");
  E.burps = st.burps; E.farts = st.farts;
}

const LostThing* Game::lostOf(Caller who) const {
  const LostThing* best = nullptr;
  for (const LostThing& l : phone.lost) if (l.lot >= 0 && l.lot < (int)res.size() && (Caller)(int)res[l.lot].kind == who && (!best || l.t > best->t)) best = &l;
  return best;
}

std::vector<std::string> callContext(const Game& g, int sit, Caller who, bool early, const std::vector<std::string>& earlier) {
  std::vector<std::string> out;
  auto add = [&](const std::string& s) { if (!s.empty() && out.size() < 12 && std::find(out.begin(), out.end(), s) == out.end()) { out.push_back(s); return true; } return false; };
  // the reason for the call
  if (sit == SIT_GNOME) if (const LostThing* l = g.lostOf(who)) if (*thing(l->id)) add(std::string("The missing thing is ") + thing(l->id) + (l->eaten ? ". The truck ate it." : "."));
  // the funniest and freshest things first
  std::vector<const StoryNote*> N; for (const StoryNote& n : g.phone.story) N.push_back(&n);
  auto worth = [&](const StoryNote* n) { return n->fun + std::min(3, n->n - 1) * 0.5f - (g.t - n->t) / 40.f; };
  std::stable_sort(N.begin(), N.end(), [&](const StoryNote* a, const StoryNote* b) { return worth(a) > worth(b); });
  int told = 0, took = 0, ate = 0;
  for (const StoryNote* n : N) {
    if (told >= 6) break;
    const bool own = n->key >= 3000 && n->key < 5000, food = n->key >= 2000 && n->key < 3000;
    if ((own && took >= 2) || (food && ate >= 2)) continue;         // not only a list of things
    std::string s = n->text;
    if (n->n > 1 && n->key >= 1000 && n->key < 2000) s.insert(s.size() - 1, n->n == 2 ? " twice" : n->n > 5 ? " again and again" : " " + std::to_string(n->n) + " times");
    if (add(s)) { told++; took += own; ate += food; }
  }
  // earlier calls in this session
  for (size_t i = earlier.size() > 2 ? earlier.size() - 2 : 0; i < earlier.size(); i++) add(earlier[i]);
  // who and where
  std::string crew; for (const Player& p : g.pl) if (p.joined) crew += (crew.empty() ? "" : " and ") + crewName(p);
  if (!crew.empty()) add("The garbage crew today: " + crew + ".");
  const Mood& m = mood(g.cfg.shift);
  add(m.when);
  if (g.housesServed > 0) add("The crew has emptied the bins of " + std::to_string(g.housesServed) + (g.housesServed == 1 ? " house" : " houses") + " so far.");
  else add("The work has only just started.");
  // only for the ring itself: in a minute these may no longer be true
  if (!early) {
    if (g.score >= g.quota) add("The crew already has enough points for today.");
    if (g.tr.fire > 0.1f) add("The truck has a small funny fire on it."); else if (g.tr.stab < 40.f) add("The truck is very wobbly.");
    for (const Resident& r : g.res) if (r.rage >= 1.f && (Caller)(int)r.kind != who) { add(std::string(callerDef((Caller)(int)r.kind).name) + " is cross with the crew."); break; }
  }
  for (const Player& p : g.pl) if (p.joined && p.ctl != Ctl::Buddy) add(crewName(p) + ": " + charDef(p.ch).tag);   // what they are like
  return out;
}

}  // namespace cc
