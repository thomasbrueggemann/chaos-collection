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
  connected = ready = false; playSent.clear(); qr.clear(); url.clear(); stage.clear(); fraction = overall = 0; prepared = -1;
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

// {"t":"play"}: what the phone can do at this moment. Sent when it changes, a few times a second at the most.
void PhoneDesk::syncPlay(Game* g, float dt) {
  playT -= dt; if (playT > 0) return;
  if (g) g->mini.phoneNear = ready && connected;
  std::string j = "{\"t\":\"play\",\"mode\":\"off\"}";
  if (ready && connected && g && g->outcome == Outcome::Running) {
    char b[400]; const MiniGame& m = g->mini;
    if (m.on()) {
      const MiniRunner& r = m.r[2]; const char* ph = m.ph == MiniPh::Intro ? "intro" : m.ph == MiniPh::Count ? "count" : m.ph == MiniPh::Result ? "result" : "play"; int place = r.place;
      if (!place) { place = 1; for (int i = 0; i < MINI_RUNNERS; i++) if (i != 2 && m.r[i].on && (m.k == MiniKind::Race ? m.r[i].p.z > r.p.z : m.r[i].score > r.score)) place++; }
      static const char* items[] = {"", "turbo", "banana", "horn"}; const bool race = m.k == MiniKind::Race, sausage = m.k == MiniKind::Sausage;
      std::snprintf(b, sizeof b, "{\"t\":\"play\",\"mode\":\"mini\",\"game\":%d,\"name\":%s,\"rule\":%s,\"button\":%s,\"phase\":\"%s\",\"place\":%d,\"score\":%d,\"item\":\"%s\",\"hot\":%s,\"oops\":%s}", m.played, jsonQuote(miniDef(m.k).name).c_str(), jsonQuote(miniDef(m.k).rule).c_str(), jsonQuote(miniDef(m.k).btn).c_str(), ph, place, race || sausage ? -1 : (int)r.score, items[(int)r.item & 3], m.holder == 2 ? "true" : "false", r.stun > 0 || r.spin > 0 || r.fall > 0 ? "true" : "false");
    } else if (g->cfg.practice) std::snprintf(b, sizeof b, "{\"t\":\"play\",\"mode\":\"off\"}");
    else std::snprintf(b, sizeof b, "{\"t\":\"play\",\"mode\":\"street\",\"energy\":%d,\"wait\":%s}", (int)g->gadgets.energy, hold ? "true" : "false");
    j = b;
  }
  if (j == playSent || !link || (playSent.empty() && !g)) return;
  link->send(j); playSent = j; playT = 0.15f;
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
    playSent.clear(); if (!connected) { ready = false; if (phase == PhonePhase::Ringing) finish(g, -1, true); }
  } else if (k == "setup") { stage = m.str("stage", 40); fraction = sat((float)m.num("fraction")); overall = std::max(overall, sat((float)m.num("overall"))); if (error != "missing") error.clear(); }
  else if (k == "ready") { ready = true; connected = true; error.clear(); }
  else if (k == "error") error = m.str("code", 40);
  else if (k == "down") linkDown(m.str("code", 40), g);
  else if (k == "gadget") { if (g && !hold && phase != PhonePhase::Ringing && !frozen()) { const std::string id = m.str("id", 20); for (int i = 0; i < GADGET_COUNT; i++) if (id == gadgetDef((Gadget)i).id) gadgetUse(*g, (Gadget)i); } }
  else if (k == "pad") { if (g && g->mini.on()) { MiniPad& p = g->mini.pad; const float x = (float)m.num("x"), y = (float)m.num("y"); p.x = std::isfinite(x) ? clampf(x, -1.f, 1.f) : 0.f; p.y = std::isfinite(y) ? clampf(y, -1.f, 1.f) : 0.f; const float l = std::hypot(p.x, p.y); if (l > 1.f) { p.x /= l; p.y /= l; } p.tap |= m.boolean("a") && !p.a; p.a = m.boolean("a"); p.age = 0; } }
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
  if (link && !playSent.empty()) { link->send("{\"t\":\"play\",\"mode\":\"off\"}"); playSent.clear(); }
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
    syncPlay(g, dt);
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
