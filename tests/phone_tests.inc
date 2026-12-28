// Phone calls: director limits, every situation and every option, freezing, the wire, the whole way from ring to changed world.
// Needs no Python and no phone: FakeLink plays the phone, and a small shell script plays phone/start.sh.
#include "audio/audio.hpp"
#include "phone/desk.hpp"
#include <arpa/inet.h>
#include <chrono>
#include <fstream>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

static Game phoneGame(int shift, uint64_t seed, bool solo = false) {
  GameCfg gc; gc.seed = seed; gc.shift = shift; gc.solo = solo;
  std::array<Player, 2> ps;
  for (int i = 0; i < 2; i++) { ps[i] = Player{}; ps[i].idx = i; ps[i].joined = true; ps[i].ctl = Ctl::Bot; ps[i].ch = i * 3; ps[i].col = i * 3; ps[i].ai.skill = 0.85f; }
  if (solo) { ps[1].ctl = Ctl::Buddy; ps[1].ch = 4; ps[1].order = Order::Collect; }
  Game g; g.init(gc, ps); return g;
}
static std::string worldSig(const Game& g) {
  std::string s = std::to_string(g.t) + "/" + std::to_string(g.score) + "/" + std::to_string(g.tr.pos.x) + "/" + std::to_string(g.tr.pos.z) + "/" + std::to_string(g.tr.stab) + "/" + std::to_string(g.tr.fire);
  for (const Player& p : g.pl) s += "/" + std::to_string(p.pos.x) + "," + std::to_string(p.pos.z) + "," + std::to_string(p.yaw);
  for (const Item& i : g.items) s += "/" + std::to_string(i.pos.x + i.pos.y * 3 + i.pos.z * 7);
  for (const Resident& r : g.res) s += "/" + std::to_string(r.pos.x + r.pos.z * 3 + r.rage);
  for (const Actor& a : g.actors) s += "/" + std::to_string(a.pos.x + a.pos.z * 3 + a.life);
  return s + "/" + std::to_string(g.phone.ringT) + "/" + std::to_string(g.phone.ex.size());
}

static void testPhoneTexts() {
  std::vector<std::string> ids; bool fx[PHFX_COUNT] = {};
  CHECK(SIT_COUNT >= 10);
  for (int s = 0; s < SIT_COUNT; s++) {
    const Situation& S = situation(s);
    CHECK(S.options.size() >= 2 && S.options.size() <= 3); CHECK(S.silly >= 0 && S.silly < (int)S.options.size());
    for (const std::string& o : ids) CHECK(o != S.id);
    ids.push_back(S.id);
    CHECK(std::string(S.opening).size() > 20); CHECK(std::string(S.opening).find('?') != std::string::npos); CHECK(std::string(S.alone).size() > 8);
    for (const CallOption& o : S.options) {
      if (s != SIT_PIZZA) { CHECK(!fx[(int)o.fx]); fx[(int)o.fx] = true; }   // every decision does something of its own (the wrong number borrows)
      CHECK(o.hints.size() >= 3); CHECK(std::string(o.label).size() <= 20);
      CHECK(*o.label && *o.splash && *o.news);
    }
  }
}

static void testPhoneRules() {
  int total = 0; uint32_t seen = 0;
  for (int seed = 11; seed < 41; seed++) {
    int shift = 1 + seed % 3; bool solo = seed % 2; Game g = phoneGame(shift, seed, solo);
    PhoneDesk d; FakeCfg fc; fc.automatic = fc.instant = fc.connected = true; fc.seed = seed; d.startFake(fc);
    for (int i = 0; i < 60 * 1200 && g.outcome == Outcome::Running; i++) {
      if (solo) g.setInput(0, g.botFrame(g.pl[0], tune::SIM_DT));
      bool was = g.phone.st == PhSt::Ringing; g.step(tune::SIM_DT);
      if (!was && g.phone.st == PhSt::Ringing) { CHECK(!g.phoneDramatic()); CHECK(!g.tr.panic && !g.tr.exploded); }
      d.update(&g, tune::SIM_DT); g.events.clear();
    }
    const auto& L = g.phone.log; total += (int)L.size(); CHECK((int)L.size() <= phone_rules::maxCalls(shift)); uint32_t used = 0;
    for (size_t i = 0; i < L.size(); i++) {
      CHECK(L[i].t >= phone_rules::FIRST - 0.05f); CHECK(L[i].left >= phone_rules::LAST - 0.05f);
      if (i) CHECK(L[i].t - L[i - 1].end >= phone_rules::GAP - 0.05f);
      CHECK(!(used & (1u << L[i].sit))); used |= 1u << L[i].sit;         // nobody calls twice about the same thing
    }
    seen |= used; CHECK(!g.nanFound); CHECK(!g.outOfWorld); CHECK(g.maxStuck < 30.f);
  }
  CHECK(total >= 30);                                                      // it does ring
  int kinds = 0; for (int s = 0; s < SIT_COUNT; s++) kinds += (seen >> s) & 1;
  CHECK(kinds >= 8);
}

// The next call is announced before it rings, with true short facts, and taken back if it falls through.
static void checkContext(const JsonV& m, const std::string& line) {
  const auto& F = m["context"]["facts"].a; CHECK(F.size() >= 3 && F.size() <= 12);
  for (const JsonV& f : F) { CHECK(f.s.size() >= 10 && f.s.size() <= 110); CHECK(f.s.back() == '.'); }
  CHECK(line.size() < 12000); CHECK(line.find('\n') == std::string::npos);
}

static void testPhonePlans() {
  const char* path = std::getenv("CC_CONTEXTS"); std::ofstream out; if (path) out.open(path);
  int rings = 0, announced = 0, early = 0, back = 0; std::vector<int> leads;
  for (int n = 0; n < 20; n++) {
    const int shift = 1 + n % SHIFT_COUNT; const bool solo = n % 2; Game g = phoneGame(shift, 500 + n, solo);
    g.pl[0].name = "Zebulon"; g.pl[1].name = "Zebulon";            // typed-in names must not travel
    PhoneDesk d; FakeCfg fc; fc.automatic = fc.instant = fc.connected = true; fc.seed = 500 + n; fc.missed = 0.2f; d.startFake(fc);
    FakeLink* L = d.fake();
    if (path) out << "\n=== shift " << shift << (solo ? ", one player with the robot" : ", two players") << " (seed " << 500 + n << ")\n";
    size_t read = 0; int open = -1; float openAt = 0; std::string openWho, openSit;
    auto look = [&] {
      for (; read < L->sent.size(); read++) {
        const std::string line = L->sent[read]; JsonV m; CHECK(parseJson(line, m)); const std::string k = m.str("t"); const int id = (int)m.num("id");
        CHECK(line.find("Zebulon") == std::string::npos);
        if (k == "prepare" || k == "ring") {
          checkContext(m, line);
          if (path) {
            out << "\n" << (int)g.t / 60 << ":" << (g.t - (int)g.t / 60 * 60 < 10 ? "0" : "") << (int)g.t % 60 << "  " << k << " " << id << "  " << m.str("name") << " / " << m.str("situation") << "\n";
            for (const JsonV& f : m["context"]["facts"].a) out << "    - " << f.s << "\n";
          }
        }
        if (k == "prepare") { CHECK(open < 0); open = id; openAt = g.t; openWho = m.str("character"); openSit = m.str("situation"); }
        else if (k == "unprepare") { CHECK(id == open); open = -1; back++; if (path) out << "\n" << (int)g.t << " s  unprepare " << id << "\n"; }
        else if (k == "ring") {
          rings++;
          if (id == open) { announced++; early += g.t - openAt >= 25.f; leads.push_back((int)(g.t - openAt)); CHECK(m.str("character") == openWho); CHECK(m.str("situation") == openSit); open = -1; }
        }
      }
    };
    for (int i = 0; i < 60 * 1200 && g.outcome == Outcome::Running; i++) {
      if (solo) g.setInput(0, g.botFrame(g.pl[0], tune::SIM_DT));
      g.step(tune::SIM_DT); d.update(&g, tune::SIM_DT); g.events.clear(); look();
    }
    d.leaveShift(g); look(); CHECK(open < 0);                        // nothing stays announced
  }
  std::printf("phone plans: %d rings, %d announced, %d of them 25 s or more ahead, %d taken back\n", rings, announced, early, back); for (int v : leads) std::printf("%d ", v); std::printf("s ahead\n");
  CHECK(rings >= 20); CHECK(announced * 10 >= rings * 7); CHECK(early * 10 >= announced * 8);
}

// Other words than the ready-made ones: the desk takes them in pieces and the bubble never has to be reset.
static void testPhoneFreeText() {
  Game g = phoneGame(1, 77); PhoneDesk d; FakeCfg fc; fc.connected = true; d.startFake(fc);
  for (int i = 0; i < 60; i++) d.update(&g, 1 / 60.f);
  CHECK(g.phoneRing(SIT_RACCOON)); d.update(&g, 1 / 60.f);
  d.receive("{\"t\":\"answered\",\"id\":" + std::to_string(d.callId) + "}", &g);
  for (int i = 0; i < 240 && d.phase != PhonePhase::Talk; i++) d.update(&g, 1 / 60.f);
  CHECK(d.phase == PhonePhase::Talk); d.said.clear();
  d.receive("{\"t\":\"say\",\"text\":\"Hello there!\"}", &g); d.receive("{\"t\":\"say\",\"text\":\"Something new.\"}", &g);
  CHECK(d.said == "Hello there! Something new.");
  for (int i = 0; i < 40; i++) d.receive("{\"t\":\"say\",\"text\":\" Longlonglonglonglonglonglonglonglonglonglonglong word.\"}", &g);
  CHECK(d.said.size() <= 600);
}

static void testPhoneEveryOption() {
  for (int s = 0; s < SIT_COUNT; s++) for (int o = -1; o < (int)situation(s).options.size(); o++) {
    Game g = phoneGame(1 + (s + o + 1) % 3, 100 + s, s == SIT_ROBOT);
    stepN(g, 45.f); g.phoneEnable(0); g.phone.calls = 99;
    CHECK(g.phoneRing(s)); CHECK(g.phone.st == PhSt::Ringing);
    V3 at; CHECK(g.phoneAnchorPos(at));
    stepN(g, 1.f); if (g.phone.st != PhSt::Ringing) CHECK(g.phoneRing(s));
    { std::string m = ringMessage(g, g.phone.id); CHECK(m.size() > 200 && m.size() < 12000); CHECK(m.find("\"de\"") == std::string::npos); JsonV v; CHECK(parseJson(m, v)); CHECK(v["opening"].str("en", 600).size() > 20); CHECK(v["options"].a.size() == situation(s).options.size()); CHECK(v.str("facts", 2000).size() > 10); }
    g.phoneAnswer(); CHECK(g.phone.st == PhSt::Call);
    g.phoneResolve(o); CHECK(g.phone.st == PhSt::Idle); CHECK(g.phone.any);
    int eff = o >= 0 ? o : situation(s).silly; CHECK(g.phone.has(situation(s).options[eff].fx));
    for (int i = 0; i < 60 * 60 && g.outcome == Outcome::Running; i++) { g.step(tune::SIM_DT); g.events.clear(); }
    CHECK(!g.nanFound); CHECK(!g.outOfWorld); CHECK(g.phone.ex.size() < 400); CHECK(g.phone.trail.size() < 4000);
    for (const Extra& e : g.phone.ex) CHECK(std::isfinite(e.pos.x) && std::isfinite(e.pos.y) && std::isfinite(e.pos.z));
  }
}

// What the new callers promise: the police sweep or nothing happens, the magnet feeds the truck, the gate opens.
static void testPhoneNewCalls() {
  auto after = [](int sit, int opt, float secs) { Game g = phoneGame(1, 321); stepN(g, 45.f); g.phoneEnable(0); g.phone.calls = 99; CHECK(g.phoneRing(sit)); g.phoneAnswer(); g.phoneResolve(opt); stepN(g, secs); return g; };
  { Game g = after(SIT_POLICE, 0, 5.f); for (const Extra& e : g.phone.ex) CHECK(!e.alive || e.k == ExKind::Person); }
  { Game g = after(SIT_POLICE, 1, 50.f); int got = 0; bool car = false; for (const Extra& e : g.phone.ex) { got += e.fetched; car |= e.k == ExKind::PoliceCar; } CHECK(car); CHECK(got >= 4); std::printf("police swept %d things in 50 s\n", got); }
  { Game a = after(SIT_NEWS, 2, 40.f), b = after(SIT_NEWS, 0, 40.f); CHECK(a.st.itemsFed > b.st.itemsFed); std::printf("magnet: %d things fed, without: %d\n", a.st.itemsFed, b.st.itemsFed); }
  { Game g = after(SIT_NEWS, 1, 1.f); CHECK(g.goals.open && !g.goals.grudge); }
  { Game g = after(SIT_NEWS, 0, 1.f); CHECK(!g.goals.on || g.goals.golden > 50.f); CHECK(ringMessage(g, 1).find("\"photo\":true") != std::string::npos || g.phone.sit != SIT_NEWS); }
}

static void testPhoneFreeze() {
  Game g = phoneGame(2, 5); stepN(g, 50.f);
  PhoneDesk d; FakeCfg fc; fc.connected = true; d.startFake(fc);
  d.update(&g, 0.f); d.update(&g, 0.f); CHECK(d.ready && g.phone.on);
  g.phone.calls = 99; CHECK(g.phoneRing(SIT_DUCKS)); d.update(&g, 0.016f); CHECK(d.phase == PhonePhase::Ringing);
  std::string a = worldSig(g); g.step(tune::SIM_DT); CHECK(worldSig(g) != a);   // the street goes on while it rings
  d.fake()->pressPhone(); d.update(&g, 0.016f); CHECK(d.frozen() && d.closeup() && g.phone.st == PhSt::Call);
  a = worldSig(g);
  float mouth = 0; for (int i = 0; i < 60 * 12; i++) { g.step(tune::SIM_DT); d.update(&g, tune::SIM_DT); mouth = std::max(mouth, d.mouth); }
  CHECK(worldSig(g) == a); CHECK(mouth > 0.3f); CHECK(d.said.size() > 40); CHECK(d.phase == PhonePhase::Talk);
  d.fake()->pressOption(1); bool splash = false;
  for (int i = 0; i < 60 * 8 && d.frozen(); i++) { g.step(tune::SIM_DT); if (d.frozen()) CHECK(worldSig(g) == a); splash |= d.phase == PhonePhase::Splash; d.update(&g, tune::SIM_DT); }
  CHECK(splash); CHECK(!d.frozen()); CHECK(d.option == 1 && g.phone.has(PhFx::GiantDuck));
  g.step(tune::SIM_DT); CHECK(worldSig(g) != a);
  bool ring = false, outcome = false; for (const std::string& m : d.fake()->sent) { ring |= m.find("\"t\":\"ring\"") != std::string::npos; outcome |= m.find("\"t\":\"outcome\"") != std::string::npos; }
  CHECK(ring && outcome); for (const std::string& m : d.fake()->sent) CHECK(m.find("\"de\"") == std::string::npos);
  // nobody picks up: no freeze, and the duck friend helps himself
  Game h = phoneGame(2, 5); stepN(h, 50.f); d.startFake(fc); d.update(&h, 0); d.update(&h, 0); h.phone.calls = 99; CHECK(h.phoneRing(SIT_DUCKS));
  for (int i = 0; i < 60 * 30 && !h.phone.any; i++) { h.step(tune::SIM_DT); d.update(&h, tune::SIM_DT); CHECK(!d.frozen()); }
  CHECK(h.phone.any && d.missed); CHECK(h.phone.log.back().missed);
  // the player hangs up from the pad, or the phone vanishes in the middle of a call: the game always comes back
  for (int how = 0; how < 2; how++) {
    Game k = phoneGame(2, 5); stepN(k, 50.f); d.startFake(fc); d.update(&k, 0); d.update(&k, 0); k.phone.calls = 99; CHECK(k.phoneRing(SIT_GARY)); d.update(&k, 0.016f); d.fake()->pressPhone(); d.update(&k, 0.016f); CHECK(d.frozen());
    if (how == 0) d.hangUp(); else d.requestStop();
    for (int i = 0; i < 60 * 8 && d.frozen(); i++) { k.step(tune::SIM_DT); d.update(&k, tune::SIM_DT); }
    CHECK(!d.frozen()); CHECK(k.phone.st == PhSt::Idle && k.phone.any);
  }
}

static void testPhoneDeterminism() {
  auto run = [](bool phone, bool step) { Game g = phoneGame(2, 17); PhoneDesk d; FakeCfg fc; fc.automatic = fc.instant = fc.connected = true; fc.seed = 3; if (phone) d.startFake(fc);
    for (int i = 0; i < 60 * 200; i++) { g.step(tune::SIM_DT); if (step) d.update(&g, tune::SIM_DT); g.events.clear(); } return worldSig(g) + "#" + std::to_string(g.phone.log.size()); };
  std::string a = run(true, true); CHECK(a == run(true, true)); CHECK(a.back() != '0');
  CHECK(run(false, true) == run(false, false));                           // a desk without a phone leaves no trace
}

static void testJson() {
  JsonV v; CHECK(parseJson("{\"a\":[1,2.5,\"x\\u00e4\\n\"],\"b\":{\"c\":true},\"d\":null}", v));
  CHECK(v["a"].a.size() == 3 && v["a"].a[2].s == "x\xc3\xa4\n"); CHECK(v["b"].boolean("c")); CHECK(v.str("missing") == "");
  for (const char* bad : {"", "{", "[1,", "{\"a\"}", "\"abc", "{\"a\":1}x", "tru", "{\"a\":\"\\u12\"}"}) CHECK(!parseJson(bad, v));
  std::string deep(100000, '['); CHECK(!parseJson(deep, v));
  JsonV w; CHECK(parseJson(jsonQuote("a\"b\\c\n\x01 \xc3\xbc"), w)); CHECK(w.s == "a\"b\\c\n\x01 \xc3\xbc");
}

// a listener plays the server; the child is a shell script that only prints where to find it
static void testRealLink() {
  char dir[] = "/tmp/chaosphoneXXXXXX"; CHECK(mkdtemp(dir) != nullptr); std::string script = std::string(dir) + "/start.sh";
  auto write = [&](const std::string& body) { std::ofstream f(script); f << "#!/bin/bash\n" << body; f.close(); chmod(script.c_str(), 0755); };
  auto wait = [](auto cond, float s) { for (int i = 0; i < (int)(s * 100); i++) { if (cond()) return true; usleep(10000); } return false; };
  int ls = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); socklen_t al = sizeof a;
  CHECK(bind(ls, (sockaddr*)&a, sizeof a) == 0 && listen(ls, 1) == 0); getsockname(ls, (sockaddr*)&a, &al);
  write("echo \"CONTROL " + std::to_string(ntohs(a.sin_port)) + " s3cret\"\nsleep 300 &\nwait\n");
  pid_t child = -1;
  {
    RealLinkCfg c; c.script = script; RealLink l(c); int s = -1; pollfd pf{ls, POLLIN, 0}; if (::poll(&pf, 1, 8000) > 0) s = accept(ls, nullptr, nullptr);
    CHECK(s >= 0);
    std::string rx; auto rd = [&] { char b[4096]; ssize_t n = recv(s, b, sizeof b, MSG_DONTWAIT); if (n > 0) rx.append(b, n); };
    CHECK(wait([&] { rd(); return rx.find('\n') != std::string::npos; }, 5)); JsonV h; CHECK(parseJson(rx.substr(0, rx.find('\n')), h)); CHECK(h.str("t") == "hello" && h.str("secret") == "s3cret");
    const char* half1 = "{\"t\":\"phone\",\"conn", *half2 = "ected\":true,\"lang\":\"en\"}\nrubbish\n{\"t\":\"ready\"}\n"; ::send(s, half1, strlen(half1), 0); usleep(50000); ::send(s, half2, strlen(half2), 0);
    JsonV m; CHECK(wait([&] { return l.poll(m); }, 5)); CHECK(m.str("t") == "phone" && m.boolean("connected")); CHECK(wait([&] { return l.poll(m); }, 5)); CHECK(m.str("t") == "ready");
    rx.clear(); l.send("{\"t\":\"lang\",\"lang\":\"en\"}"); CHECK(wait([&] { rd(); return rx.find("\"lang\"") != std::string::npos; }, 5));
    child = l.childPid(); CHECK(child > 0 && kill(child, 0) == 0);
    close(s);                                                              // the server dies: the game hears about it once
    CHECK(wait([&] { return l.poll(m); }, 8)); CHECK(m.str("t") == "down");
  }
  if (child > 0) { CHECK(kill(child, 0) != 0); CHECK(kill(-child, 0) != 0); }   // neither the script nor its sleep is left behind
  close(ls);
  for (auto [rc, want] : {std::pair<int, const char*>{3, "python"}, {4, "port"}, {5, "disk"}, {1, "gone"}}) {
    write("exit " + std::to_string(rc) + "\n"); RealLinkCfg c; c.script = script; RealLink l(c); JsonV m; CHECK(wait([&] { return l.poll(m); }, 8)); CHECK(m.str("t") == "down"); CHECK(m.str("code") == want);
  }
  { RealLinkCfg c; c.script = std::string(dir) + "/nothing.sh"; RealLink l(c); JsonV m; CHECK(wait([&] { return l.poll(m); }, 8)); CHECK(m.str("t") == "down"); }
  { write("sleep 300\n"); RealLinkCfg c; c.script = script; RealLink l(c); usleep(200000); l.requestStop(); CHECK(wait([&] { return l.finished(); }, 8)); }   // skipped while it is still installing
  unlink(script.c_str()); rmdir(dir);
}

// While somebody is on the phone the voice comes from the phone and the game makes no sound at all. Runs the real sound output at
// volume zero; on a machine without one only the gate is checked.
static void testPhoneSilence() {
  Audio au; au.master = 0.f; bool dev = au.init(true); if (!dev) std::printf("no sound output here: silence test checks the gate only\n");
  Game g = phoneGame(2, 5); stepN(g, 50.f); g.events.clear();
  PhoneDesk d; FakeCfg fc; fc.connected = true; d.startFake(fc); d.update(&g, 0); d.update(&g, 0); g.phone.calls = 99; CHECK(g.phoneRing(SIT_DUCKS));
  bool before = false, after = false; int talk = 0, quiet = 0; float open = 0; long n0 = 0; using Clk = std::chrono::steady_clock; auto since = Clk::now(); PhonePhase was = PhonePhase::None;
  for (int i = 0; i < 60 * 12; i++) {
    float dt = 1.f / 60.f; g.step(tune::SIM_DT); g.events.clear(); d.update(&g, dt);
    au.setHush(d.lineOpen()); au.setDuck(d.phase == PhonePhase::Ringing);
    CHECK(au.hushed() == (d.phase == PhonePhase::In || d.phase == PhonePhase::Talk || d.phase == PhonePhase::Out));
    if (d.phase != was) { if (d.phase == PhonePhase::In) { open = 0; since = Clk::now(); n0 = au.totalPlayed; } was = d.phase; }
    au.setMusic((int)MusicKind::Game); au.setEngine(true, 0.5f, 0.6f);                          // everybody keeps asking for noise
    for (Sfx s : {Sfx::Pop, Sfx::Fanfare, Sfx::Cheer, Sfx::UiSelect, Sfx::HornGoose}) au.play(s, 1.f);
    au.update(dt); open += dt;
    if (d.lineOpen()) { talk++; CHECK(au.totalPlayed == n0); if (open > 0.15f && std::chrono::duration<float>(Clk::now() - since).count() > 0.25f) { quiet++; CHECK(au.sounding() == 0); } }   // this loop runs faster than life, the sound card does not: give it real time to take the order
    else if (d.phase == PhonePhase::Ringing) before |= au.sounding() > 0;
    else if (d.phase == PhonePhase::Splash) after |= au.sounding() > 0;
    if (i == 60) d.fake()->pressPhone();
    if (i == 60 * 5) d.fake()->pressOption(0);
    if (dev) usleep(2000);
  }
  CHECK(talk > 200); if (dev) { CHECK(quiet > 50); CHECK(before); CHECK(after); }                                // loud, silent, loud again
  au.shutdown();
}

static void testPhone() { testPhoneSilence(); testJson(); testPhoneTexts(); testPhoneFreeze(); testPhoneDeterminism(); testPhoneEveryOption(); testPhoneNewCalls(); testPhoneRules(); testPhonePlans(); testPhoneFreeText(); testRealLink(); }

// chaos_tests --phone-server URLFILE CALLS: the real phone/start.sh (CC_PHONE_SERVER_FAKE=1 for the stand-in voice) and the real
// game simulation. Whoever opens the address in URLFILE plays the phone; every call has to change the world.
static int phoneServerRun(const char* urlFile, const char* callsArg) {
  using Clk = std::chrono::steady_clock; auto t0 = Clk::now(), last = t0; auto secs = [&] { return std::chrono::duration<float>(Clk::now() - t0).count(); };
  Game g = phoneGame(2, 5); stepN(g, 45.f); PhoneDesk d; d.startReal(); int want = std::atoi(callsArg), done = 0, sit = 0; bool told = false; float worst = 0; PhonePhase was = PhonePhase::None; std::string frozenAt;
  while (done < want && secs() < 60.f + want * 60.f && d.error.empty()) {
    float dt = std::min(0.05f, std::chrono::duration<float>(Clk::now() - last).count()); last = Clk::now();
    if (!d.frozen()) g.step(tune::SIM_DT);
    g.events.clear(); g.outcome = Outcome::Running;
    auto a = Clk::now(); d.update(&g, dt); worst = std::max(worst, std::chrono::duration<float, std::milli>(Clk::now() - a).count());
    if (!told && !d.url.empty()) { told = true; std::ofstream(urlFile) << d.url; std::printf("%.1fs qr %zu rows\n", secs(), d.qr.size()); }
    if (d.phase != was) {
      std::printf("%.1fs phase %d -> %d  option %d\n", secs(), (int)was, (int)d.phase, d.option);
      if (d.phase == PhonePhase::In) frozenAt = worldSig(g);
      if (was == PhonePhase::Out) CHECK(worldSig(g) == frozenAt);
      if (d.phase == PhonePhase::None && was != PhonePhase::None) { const Situation& S = situation(d.sit); int k = d.option >= 0 ? d.option : S.silly; CHECK(g.phone.has(S.options[k].fx)); std::printf("      %s -> %s%s, said %zu characters\n", S.id, S.options[k].id, d.option < 0 ? " (alone)" : "", d.said.size()); done++; sit++; }
      was = d.phase; std::fflush(stdout);
    }
    if (d.ready && d.phase == PhonePhase::None && g.phone.st == PhSt::Idle) { g.phone.calls = 99; g.phoneRing(sit % SIT_COUNT); }
    usleep(8000);
  }
  std::printf("%d of %d calls, error '%s', slowest desk update %.2f ms\n", done, want, d.error.c_str(), worst); auto s0 = secs(); d.stop(); std::printf("server stopped in %.2f s\n", secs() - s0);
  return done == want && !g_fail ? 0 : 1;
}
