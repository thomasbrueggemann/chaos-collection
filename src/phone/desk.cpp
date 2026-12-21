#include "phone/desk.hpp"
#include <cstdlib>
#include <cstring>

namespace cc {

void PhoneDesk::startFake(const FakeCfg& c) {
  stop();
  auto l = std::make_unique<FakeLink>(c); fakeLink = l.get(); link = std::move(l);
  instant = c.instant; error.clear();
  link->send("{\"t\":\"lang\",\"lang\":\"en\"}");   // the game and everybody in it speak English
}

void PhoneDesk::startReal() {
  stop();
  error.clear();
  std::string script = findPhoneScript();
  if (script.empty()) { error = "missing"; return; }
  RealLinkCfg c; c.script = script;
  if (std::getenv("CC_PHONE_SERVER_FAKE")) c.args.push_back("--fake");
  if (const char* p = std::getenv("CC_PHONE_PORT")) { c.args.push_back("--port"); c.args.push_back(p); }
  link = std::make_unique<RealLink>(c);
  link->send("{\"t\":\"lang\",\"lang\":\"en\"}");   // the game and everybody in it speak English
}

void PhoneDesk::requestStop() { if (link) { link->requestStop(); stop_ = true; connected = ready = false; } }

void PhoneDesk::stop() {
  link.reset(); stop_ = false; fakeLink = nullptr;
  connected = ready = false; qr.clear(); url.clear(); stage.clear(); fraction = overall = 0; prepared = -1;
}

static std::string english(const std::string& en) { return "{\"en\":" + jsonQuote(en) + "}"; }

static std::string callMessage(const char* type, const Game& g, int id, int sit, Caller who, bool early, const std::vector<std::string>& earlier) {
  const Situation& S = situation(sit); const CallerDef& C = callerDef(who);
  auto list = [](const auto& v) { std::string s = "["; for (size_t k = 0; k < v.size(); k++) s += (k ? "," : "") + jsonQuote(v[k]); return s + "]"; };
  std::string j = std::string("{\"t\":\"") + type + "\",\"id\":" + std::to_string(id) + ",\"character\":" + jsonQuote(C.id) + ",\"name\":" + jsonQuote(C.name) +
    (sit == SIT_NEWS ? ",\"photo\":true" : "") + ",\"color\":" + jsonQuote(C.color) + ",\"situation\":" + jsonQuote(S.id) + ",\"opening\":" + english(callOpening(sit, who)) + ",\"options\":[";
  for (size_t i = 0; i < S.options.size(); i++) {
    const CallOption& o = S.options[i];
    j += (i ? "," : "") + std::string("{\"id\":") + jsonQuote(o.id) + ",\"icon\":" + jsonQuote(o.emoji) + ",\"label\":" + english(o.label) +
      ",\"consequence\":" + english(o.news) + ",\"hints\":{\"en\":" + list(o.hints) + "}}";
  }
  char b[48]; std::snprintf(b, sizeof b, ",\"ring_seconds\":%d}", (int)phone_rules::RING_SECONDS);
  return j + "],\"facts\":" + jsonQuote(callFacts(g, sit, early)) + ",\"context\":{\"facts\":" + list(callContext(g, sit, who, early, earlier)) + "}" + b;
}

std::string ringMessage(const Game& g, int id, const std::vector<std::string>& earlier) { return callMessage("ring", g, id, g.phone.sit, g.phone.caller, false, earlier); }
std::string prepareMessage(const Game& g, int id, const std::vector<std::string>& earlier) {
  return g.phone.plan.id < 0 ? "" : callMessage("prepare", g, id, g.phone.plan.sit, g.phone.plan.who, true, earlier);
}

void PhoneDesk::syncPlan(const Game* g) {
  const int want = g && g->phone.on && g->phone.plan.id >= 0 ? wire(g->phone.plan.id) : -1;
  if (want == prepared) return;
  if (prepared >= 0 && link) link->send("{\"t\":\"unprepare\",\"id\":" + std::to_string(prepared) + "}");
  prepared = -1;
  if (want >= 0 && link) { link->send(prepareMessage(*g, want, earlier)); prepared = want; }
}

void PhoneDesk::sendRing(const Game& g) {
  callId = wire(g.phone.id); if (prepared == callId) prepared = -1; sit = g.phone.sit; caller = g.phone.caller;
  said.clear(); ear.clear(); earLevel = 0; mouth = mouthTarget = 0; option = -1; decided = missed = false; lookT = 0; hangT = 0;
  if (link) link->send(ringMessage(g, callId, earlier));
  setPhase(PhonePhase::Ringing);
}

void PhoneDesk::finish(Game* g, int opt, bool wasMissed) {
  const Situation& S = situation(sit);
  option = opt; decided = opt >= 0; missed = wasMissed;
  int shown = opt >= 0 ? opt : S.silly;
  const std::string who = callerDef(caller).name; std::string label = S.options[shown].label; while (!label.empty() && std::strchr("!?.", label.back())) label.pop_back();
  earlier.push_back(wasMissed ? who + " called before, but nobody picked up." : opt < 0 ? who + " called before, but the crew could not decide." : who + " called before. The crew chose: " + label + ".");
  if (earlier.size() > 6) earlier.erase(earlier.begin());
  if (link) link->send("{\"t\":\"outcome\",\"id\":" + std::to_string(callId) + ",\"text\":" +
    (opt >= 0 ? english(S.options[shown].news)
              : english(std::string(S.alone) + " " + S.options[shown].news)) + "}");
  if (wasMissed) {                         // nobody picked up: the world carries on and the character just does something
    noteT = 4.f; noteSit = sit;
    setPhase(PhonePhase::None);
    if (g) g->phoneResolve(-1, true);
  } else if (instant) { setPhase(PhonePhase::None); if (g) g->phoneResolve(option); }
  else setPhase(PhonePhase::Out);
}

void PhoneDesk::linkDown(const std::string& code, Game* g) {
  error = code; connected = ready = false;
  if (phase == PhonePhase::Ringing) finish(g, -1, true);
  else if (phase == PhonePhase::In || phase == PhonePhase::Talk) finish(g, -1, false);
}

void PhoneDesk::handle(const JsonV& m, Game* g) {
  std::string k = m.str("t");
  if (k == "qr") {
    std::vector<std::string> rows;
    for (const JsonV& r : m["rows"].a) if (r.k == JsonV::K::Str) rows.push_back(r.s);
    bool ok = rows.size() >= 11 && rows.size() <= 177;
    for (const std::string& r : rows) if (r.size() != rows.size()) ok = false;
    if (ok) { qr = rows; url = m.str("url", 300); if (error == "no_network") error.clear(); }
  } else if (k == "phone") {
    connected = m.boolean("connected");
    if (!connected) { ready = false; if (phase == PhonePhase::Ringing) finish(g, -1, true); }
  } else if (k == "setup") { stage = m.str("stage", 40); fraction = sat((float)m.num("fraction")); overall = std::max(overall, sat((float)m.num("overall"))); if (error != "missing") error.clear(); }
  else if (k == "ready") { ready = true; connected = true; error.clear(); }
  else if (k == "error") error = m.str("code", 40);
  else if (k == "down") linkDown(m.str("code", 40), g);
  else if ((int)m.num("id", -1) == callId || k == "mouth" || k == "say" || k == "ear") {
    if (k == "answered" && phase == PhonePhase::Ringing && g && g->phone.st == PhSt::Ringing) { g->phoneAnswer(); setPhase(PhonePhase::In); lookT = 0; }
    else if (k == "missed" && phase == PhonePhase::Ringing) finish(g, -1, true);
    else if (k == "mouth") mouthTarget = sat((float)m.num("v"));
    else if (k == "ear" && closeup()) { ear = m.str("s", 10); earLevel = std::max(earLevel, sat((float)m.num("v"))); }
    else if (k == "say" && closeup()) {
      std::string t = m.str("text", 500);
      for (char& c : t) if ((unsigned char)c < 0x20) c = ' ';
      if (!said.empty() && !t.empty() && std::strchr(".!?", said.back()) && std::isalnum((unsigned char)t[0])) said += ' ';   // sentences may arrive one by one
      said += t;
      while (said.size() > 1 && said[0] == ' ') said.erase(0, 1);
      if (said.size() > 600) { size_t cut = said.find(' ', said.size() - 400); if (cut != std::string::npos) said.erase(0, cut + 1); }
    } else if (k == "result" && (phase == PhonePhase::In || phase == PhonePhase::Talk)) {
      const Situation& S = situation(sit); std::string o = m.str("option", 80); int pick = -1;
      for (int i = 0; i < (int)S.options.size(); i++) if (o == S.options[i].id) pick = i;
      finish(g, pick, false);
    }
  }
}

void PhoneDesk::hangUp() {
  if ((phase == PhonePhase::In || phase == PhonePhase::Talk) && hangT <= 0 && link) { hangT = 3.f; link->send("{\"t\":\"cancel\",\"id\":" + std::to_string(callId) + "}"); }
}

void PhoneDesk::leaveShift(Game& g) {
  if (phase != PhonePhase::None && link) link->send("{\"t\":\"cancel\",\"id\":" + std::to_string(callId) + "}");
  if (g.phone.st != PhSt::Idle) g.phoneCancel();
  g.phone.plan.id = -1; syncPlan(nullptr); base += 1000;
  setPhase(PhonePhase::None); callId = -1; noteT = 0;
}

void PhoneDesk::update(Game* g, float dt) {
  phaseT += dt; if (closeup()) lookT += dt;
  if (noteT > 0) noteT -= dt;
  mouth = lerpf(mouth, mouthTarget, dampT(mouthTarget > mouth ? 28.f : 16.f, dt));
  if (stop_ && link && link->finished()) stop();
  if ((stop_ || !link) && (phase == PhonePhase::Ringing || phase == PhonePhase::In || phase == PhonePhase::Talk)) finish(g, -1, phase == PhonePhase::Ringing);
  if (link && !stop_) {
    link->tick(dt);
    if (g && phase == PhonePhase::None && g->phone.st == PhSt::Ringing) sendRing(*g);
    syncPlan(g);
    JsonV m; while (link && link->poll(m)) handle(m, g);
  }
  if (!g) return;
  if (phase == PhonePhase::Ringing) {
    if (g->phone.st == PhSt::Idle) { if (link) link->send("{\"t\":\"cancel\",\"id\":" + std::to_string(callId) + "}"); setPhase(PhonePhase::None); }   // something exciting came up
    else if (phaseT > phone_rules::RING_SECONDS + 5.f) { if (link) link->send("{\"t\":\"cancel\",\"id\":" + std::to_string(callId) + "}"); finish(g, -1, true); }
  } else if (phase == PhonePhase::In && phaseT > IN) setPhase(PhonePhase::Talk);
  else if (phase == PhonePhase::Out && phaseT > OUT_) setPhase(PhonePhase::Splash);
  else if (phase == PhonePhase::Splash && phaseT > SPLASH) { setPhase(PhonePhase::None); g->phoneResolve(option); }
  if (phase == PhonePhase::Talk || phase == PhonePhase::In) {
    if (hangT > 0) { hangT -= dt; if (hangT <= 0) finish(g, -1, false); }
    else if (lookT > 120.f) finish(g, -1, false);             // whatever went wrong: the game always comes back
  }
  bool want = link && ready && connected;
  if (want && !g->phone.on) g->phoneEnable(g->phone.used);
  else if (!want && g->phone.on && phase == PhonePhase::None) g->phoneDisable();
}

}  // namespace cc
