#include "phone/link.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

extern char** environ;

namespace cc {

using Clock = std::chrono::steady_clock;
static double secs(Clock::time_point a) { return std::chrono::duration<double>(Clock::now() - a).count(); }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

std::string findPhoneScript() {
  std::vector<std::string> dirs;
  if (const char* e = std::getenv("CC_PHONE_DIR")) dirs.push_back(e);
  else {
#ifdef __APPLE__
    char buf[2048]; uint32_t n = sizeof buf;
    if (_NSGetExecutablePath(buf, &n) == 0) {
      std::string d = buf; d = d.substr(0, d.find_last_of('/'));
      dirs.push_back(d + "/phone"); dirs.push_back(d + "/../phone"); dirs.push_back(d + "/../Resources/phone");
    }
#endif
#ifdef CC_SOURCE_DIR
    dirs.push_back(std::string(CC_SOURCE_DIR) + "/phone");
#endif
  }
  for (const std::string& d : dirs) { struct stat s; std::string f = d + "/start.sh"; if (stat(f.c_str(), &s) == 0 && S_ISREG(s.st_mode)) return f; }
  return "";
}

// ---------------------------------------------------------------- the real thing
RealLink::RealLink(RealLinkCfg c) : cfg(std::move(c)) { th = std::thread([this] { run(); done = true; }); }
RealLink::~RealLink() { stop = true; if (th.joinable()) th.join(); }

void RealLink::send(const std::string& line) { std::lock_guard<std::mutex> l(mu); if (outbox.size() < 200) outbox.push_back(line + "\n"); }
bool RealLink::poll(JsonV& m) { std::lock_guard<std::mutex> l(mu); if (inbox.empty()) return false; m = std::move(inbox.front()); inbox.pop_front(); return true; }
void RealLink::push(const std::string& line) {
  JsonV v;
  if (!parseJson(line, v) || v.k != JsonV::K::Obj) return;
  std::lock_guard<std::mutex> l(mu);
  if (inbox.size() < 2000) inbox.push_back(std::move(v));
}
void RealLink::down(const char* code) { push(std::string("{\"t\":\"down\",\"code\":\"") + code + "\"}"); }

void RealLink::run() {
  int out[2];
  if (pipe(out) != 0) { down("start"); return; }
  fcntl(out[0], F_SETFD, FD_CLOEXEC); fcntl(out[1], F_SETFD, FD_CLOEXEC);
  posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
  posix_spawn_file_actions_adddup2(&fa, out[1], 1);
  if (std::getenv("CC_PHONE_DEBUG")) posix_spawn_file_actions_adddup2(&fa, 2, 2);
  else posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
  posix_spawnattr_t at; posix_spawnattr_init(&at);
  short fl = POSIX_SPAWN_SETPGROUP;        // a group of its own: stopping it never touches anything else
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
  fl |= POSIX_SPAWN_CLOEXEC_DEFAULT;
#endif
  posix_spawnattr_setflags(&at, fl); posix_spawnattr_setpgroup(&at, 0);
  std::vector<char*> av; std::string sh = "/bin/bash", script = cfg.script;
  av.push_back(sh.data()); av.push_back(script.data());
  for (std::string& a : cfg.args) av.push_back(a.data());
  av.push_back(nullptr);
  pid_t child = -1;
  int rc = posix_spawn(&child, "/bin/bash", &fa, &at, av.data(), environ);
  posix_spawn_file_actions_destroy(&fa); posix_spawnattr_destroy(&at);
  close(out[1]);
  if (rc != 0) { close(out[0]); down("start"); return; }
  pid = child;
  bool reaped = false; int status = 0;
  auto exited = [&] { if (!reaped && waitpid(child, &status, WNOHANG) == child) reaped = true; return reaped; };
  auto whyExit = [&]() -> const char* {
    int c = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    return c == 3 ? "python" : (c == 4 ? "port" : (c == 5 ? "disk" : "gone"));
  };

  // ---- first line: where to connect
  std::string buf; int port = 0; std::string secret; bool told = false;
  fcntl(out[0], F_SETFL, O_NONBLOCK);
  auto t0 = Clock::now();
  while (!stop && port == 0) {
    pollfd pf{out[0], POLLIN, 0}; ::poll(&pf, 1, 100);
    char tmp[512]; ssize_t n = read(out[0], tmp, sizeof tmp);
    if (n > 0) buf.append(tmp, (size_t)n);
    size_t nl = buf.find('\n');
    if (nl != std::string::npos) {
      char sec[200] = {0}; int p = 0;
      if (std::sscanf(buf.substr(0, nl).c_str(), "CONTROL %d %199s", &p, sec) == 2 && p > 0 && p < 65536) { port = p; secret = sec; }
      else { down("start"); told = true; break; }
    } else if (n == 0 || buf.size() > 4096) {        // closed without a word, or noise
      for (int i = 0; i < 20 && !exited(); i++) nap(50);
      down(reaped ? whyExit() : "start"); told = true; break;
    } else if (secs(t0) > cfg.controlTimeout) { down("slow"); told = true; break; }
  }

  // ---- talk
  int fd = -1; bool clean = false;
  if (port && !stop) {
    fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int one = 1;
    if (fd >= 0) {
      fcntl(fd, F_SETFD, FD_CLOEXEC);
      setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
#ifdef SO_NOSIGPIPE
      setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    }
    if (fd < 0 || connect(fd, (sockaddr*)&a, sizeof a) != 0) { down("gone"); told = true; }
    else {
      fcntl(fd, F_SETFL, O_NONBLOCK);
      std::string tx = "{\"t\":\"hello\",\"secret\":" + jsonQuote(secret) + "}\n", rx;
      bool alive = true; auto quitAt = Clock::now(); bool quitting = false;
      while (alive) {
        if (stop && !quitting) { quitting = true; quitAt = Clock::now(); tx += "{\"t\":\"quit\"}\n"; }
        if (quitting && (tx.empty() || secs(quitAt) > 0.5)) { clean = true; break; }
        { std::lock_guard<std::mutex> l(mu); while (!outbox.empty() && !quitting) { tx += outbox.front(); outbox.pop_front(); } }
        pollfd pf{fd, (short)(POLLIN | (tx.empty() ? 0 : POLLOUT)), 0};
        ::poll(&pf, 1, 15);
        if (!tx.empty()) {
          ssize_t n = ::send(fd, tx.data(), tx.size(), 0);
          if (n > 0) tx.erase(0, (size_t)n);
          else if (n < 0 && errno != EAGAIN && errno != EINTR) alive = false;
        }
        if (pf.revents & (POLLIN | POLLHUP | POLLERR)) {
          char tmp[8192]; ssize_t n;
          while ((n = recv(fd, tmp, sizeof tmp, 0)) > 0) rx.append(tmp, (size_t)n);
          if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) alive = false;
          size_t nl;
          while ((nl = rx.find('\n')) != std::string::npos) { push(rx.substr(0, nl)); rx.erase(0, nl + 1); }
          if (rx.size() > 256 * 1024) alive = false;       // nothing we know is that long
        }
        char junk[512]; while (read(out[0], junk, sizeof junk) > 0) {}   // the child's later output is not for us
      }
    }
  }
  if (!told && !clean && !stop) { for (int i = 0; i < 10 && !exited(); i++) nap(50); down(reaped ? whyExit() : "gone"); }
  if (fd >= 0) shutdown(fd, SHUT_WR);

  // ---- put the child to bed: it quits by itself, then politely, then firmly. Only ever our own process group.
  t0 = Clock::now();
  bool graceful = clean;
  while (!exited()) {
    double w = secs(t0);
    if (!graceful || w > 3.0) { kill(-child, SIGTERM); graceful = true; t0 = Clock::now(); for (int i = 0; i < 50 && !exited(); i++) nap(50); if (!reaped) { kill(-child, SIGKILL); waitpid(child, &status, 0); reaped = true; } break; }
    nap(30);
  }
  kill(-child, SIGKILL);                    // stragglers in the same group, if any (a no-op once the group is empty)
  if (fd >= 0) close(fd);
  close(out[0]);
  pid = -1;
}

// ---------------------------------------------------------------- the pretend phone
FakeLink::FakeLink(FakeCfg c) : cfg(c), rng(c.seed * 7919u + 5u) {
  if (cfg.connected) { conn = ready = true; emit("{\"t\":\"phone\",\"connected\":true,\"lang\":\"en\"}"); emit("{\"t\":\"ready\"}"); }
}

void FakeLink::emit(const std::string& j) { JsonV v; if (parseJson(j, v)) inbox.push_back(std::move(v)); }
bool FakeLink::poll(JsonV& m) { if (inbox.empty()) return false; m = std::move(inbox.front()); inbox.pop_front(); return true; }

void FakeLink::send(const std::string& line) {
  sent.push_back(line);
  JsonV m;
  if (!parseJson(line, m)) return;
  std::string k = m.str("t");
  if (k == "cancel" && st != 0 && (int)m.num("id") == callId) { if (st == 1) { st = 0; emit("{\"t\":\"missed\",\"id\":" + std::to_string(callId) + "}"); } else finish(chosen, chosen >= 0 ? "button" : "none"); }
  else if (k == "ring") {
    callId = (int)m.num("id"); t = 0; said = 0; chosen = -1; opts.clear(); labels.clear(); words.clear();
    for (const JsonV& o : m["options"].a) { opts.push_back(o.str("id")); labels.push_back(o["label"].str("en")); }
    std::string op = cfg.text.empty() ? m["opening"].str("en", 600) : cfg.text, w;
    for (char ch : op + " ") { if (ch == ' ') { if (!w.empty()) words.push_back(w); w.clear(); } else w += ch; }
    st = 1;
    autoMiss = rng.chance(cfg.missed); autoOption = rng.chance(cfg.silent) ? -1 : rng.i((int)opts.size());
    if (cfg.forceOption == -3) autoMiss = true; else if (cfg.forceOption >= -1) { autoMiss = false; autoOption = cfg.forceOption; }
    if (!conn || !ready) { st = 0; emit("{\"t\":\"missed\",\"id\":" + std::to_string(callId) + "}"); return; }
    if (cfg.automatic && cfg.instant) {
      if (autoMiss) { st = 0; emit("{\"t\":\"missed\",\"id\":" + std::to_string(callId) + "}"); }
      else { answer(); finish(autoOption, autoOption >= 0 ? "voice" : "none"); }
    }
  }
}

void FakeLink::answer() { st = 2; t = 0; emit("{\"t\":\"answered\",\"id\":" + std::to_string(callId) + "}"); }
void FakeLink::finish(int o, const char* by) {
  st = 0;
  bool ok = o >= 0 && o < (int)opts.size();
  emit("{\"t\":\"result\",\"id\":" + std::to_string(callId) + ",\"option\":" + (ok ? jsonQuote(opts[o]) : "null") + ",\"confidence\":" + (ok ? "0.9" : "0") + ",\"by\":\"" + by + "\"}");
}

void FakeLink::pressPhone() {
  if (!conn) { conn = true; setupT = 0; emit("{\"t\":\"phone\",\"connected\":true,\"lang\":\"en\"}"); }
  else if (st == 1) answer();
  else if (st == 2) finish(-1, "none");
}
void FakeLink::pressOption(int i) {
  if (st != 2 || i < 0 || i >= (int)opts.size()) return;
  chosen = i; st = 3; t = 0;
  emit("{\"t\":\"say\",\"text\":" + jsonQuote(" " + labels[i]) + "}");
}

void FakeLink::tick(float dt) {
  if (conn && !ready) {
    setupT += dt;
    static const char* st3[] = {"download", "load", "warmup"};
    int s = std::min(2, (int)(setupT / 1.4f)); float f = sat((setupT - s * 1.4f) / 1.4f);
    emit(std::string("{\"t\":\"setup\",\"stage\":\"") + st3[s] + "\",\"fraction\":" + std::to_string(f) + ",\"overall\":" + std::to_string(sat(setupT / 4.2f)) + ",\"detail\":\"\"}");
    if (setupT > 4.2f) { ready = true; emit("{\"t\":\"ready\"}"); }
  }
  if (st == 0) return;
  t += dt;
  if (st == 1) {
    if (cfg.automatic && !autoMiss && t > 3.f) answer();
    else if (t > 20.f) { st = 0; emit("{\"t\":\"missed\",\"id\":" + std::to_string(callId) + "}"); }
    return;
  }
  bool talking = said < words.size() || (st == 3 && t < 1.2f);
  if (said < words.size() && t * 4.f > (float)said && st == 2) { emit("{\"t\":\"say\",\"text\":" + jsonQuote(words[said] + " ") + "}"); said++; }
  mouthT -= dt;
  if (mouthT <= 0) { mouthT = 1.f / 15.f; emit("{\"t\":\"mouth\",\"v\":" + std::to_string(talking ? 0.5f + 0.45f * std::sin(t * 17.f) : 0.f) + "}"); 
    // like the real phone: listening once the caller has had its say, hearing the bots a moment before they answer, thinking after a choice
    const float answerAt = words.size() * 0.25f + 2.f; const bool hearing = st == 2 && !talking && cfg.automatic && t > answerAt - 1.1f;
    const char* ear = st == 3 ? "think" : talking ? "talk" : hearing ? "hear" : "listen";
    emit(std::string("{\"t\":\"ear\",\"s\":\"") + ear + "\",\"v\":" + std::to_string(hearing ? 0.55f + 0.4f * std::sin(t * 11.f) : 0.f) + "}");
  }
  if (st == 2 && cfg.automatic && t > words.size() * 0.25f + 2.f) { if (autoOption >= 0) pressOption(autoOption); else finish(-1, "none"); }
  else if (st == 2 && t > 75.f) finish(-1, "none");
  else if (st == 3 && t > 1.4f) finish(chosen, "button");
}

}  // namespace cc
