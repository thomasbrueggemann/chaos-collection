#include "app/config.hpp"
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

namespace cc {

std::string defaultConfigDir() {
  const char* home = std::getenv("HOME");
  std::string d = std::string(home ? home : ".") + "/Library/Application Support/ChaosCollection";
  return d;
}

static void mkdirs(const std::string& p) {
  for (size_t i = 1; i <= p.size(); i++)
    if (i == p.size() || p[i] == '/') mkdir(p.substr(0, i).c_str(), 0755);
}

std::string Config::serialize() const {
  std::ostringstream o;
  o << "master " << master << "\nmusic " << music << "\nsfx " << sfx << "\ndifficulty " << difficulty << "\n";
  o << "kid0 " << kid[0] << "\nkid1 " << kid[1] << "\nsplit_vertical " << splitVertical << "\n";
  for (int i = 0; i < 2; i++) o << "char" << i << " " << lastChar[i] << "\ncol" << i << " " << lastCol[i] << "\n";
  o << "style " << style.body << " " << style.paint << " " << style.paint2 << " " << style.stripe << " " << style.horn << " " << style.ornament << " " << style.wheels << " " << style.perk << "\n";
  o << "medals " << medals << "\nbest_level " << bestShift << "\nscore6";
  for (int v : bestScore) o << " " << v;
  o << "\nbmedal6";
  for (int v : bestMedal) o << " " << v;
  o << "\n";
  o << "shake " << screenShake << "\nmusic_on " << musicOn << "\nquality " << quality << "\nquality_auto " << qualityAuto << "\nrender_scale " << renderScale << "\n";
  o << "minis_on " << miniOn << "\n";
  o << "phone_on " << phoneOn << "\nhinted " << hinted << "\n";
  for (const std::string& k : practiced) o << "practiced " << k << "\n";
  for (int id : secrets) o << "secret " << id << "\n";
  for (auto& [k, p] : pads) {
    if (!p.known) continue;   // unconfirmed guesses must never be saved as if the wizard had run
    o << "pad " << k << " | " << p.name << "\n";
    for (int i = 0; i < LOGICAL_COUNT; i++) o << "  bind " << logicalName((Logical)i) << " " << bindingToString(p.b[i]) << "\n";
    o << "endpad\n";
  }
  return o.str();
}

void Config::parse(const std::string& text) {
  std::istringstream in(text);
  std::string line;
  PadProfile* cur = nullptr;
  std::string curKey;
  while (std::getline(in, line)) {
    std::istringstream ls(line);
    std::string k; ls >> k;
    if (k.empty()) continue;
    if (cur) {
      if (k == "endpad") { cur->known = true; cur = nullptr; continue; }
      if (k == "bind") {
        std::string name; ls >> name;
        std::string rest; std::getline(ls, rest);
        for (int i = 0; i < LOGICAL_COUNT; i++) if (name == logicalName((Logical)i)) { Binding b; if (bindingFromString(rest, b)) cur->b[i] = b; }
      }
      continue;
    }
    if (k == "master") ls >> master; else if (k == "music") ls >> music; else if (k == "sfx") ls >> sfx;
    else if (k == "difficulty") ls >> difficulty;
    else if (k == "kid0") ls >> kid[0]; else if (k == "kid1") ls >> kid[1];
    else if (k == "split_vertical") ls >> splitVertical;
    else if (k == "char0") ls >> lastChar[0]; else if (k == "char1") ls >> lastChar[1];
    else if (k == "col0") ls >> lastCol[0]; else if (k == "col1") ls >> lastCol[1];
    else if (k == "style") ls >> style.body >> style.paint >> style.paint2 >> style.stripe >> style.horn >> style.ornament >> style.wheels >> style.perk;
    // the old three shifts (sunny, autumn, storm) are places 1, 3 and 6 of the six: keep what was won there
    else if (k == "medals") ls >> medals;
    else if (k == "best_shift") { int b = 0; ls >> b; static const int kOld[4] = {0, 1, 3, 6}; bestShift = std::max(bestShift, kOld[std::clamp(b, 0, 3)]); }
    else if (k == "best_level") { int b = 0; ls >> b; bestShift = std::clamp(b, 0, SHIFT_COUNT); }
    else if (k == "score") { int v[3] = {}; ls >> v[0] >> v[1] >> v[2]; bestScore[0] = std::max(bestScore[0], v[0]); bestScore[2] = std::max(bestScore[2], v[1]); bestScore[5] = std::max(bestScore[5], v[2]); }
    else if (k == "bmedal") { int v[3] = {}; ls >> v[0] >> v[1] >> v[2]; bestMedal[0] = std::max(bestMedal[0], std::clamp(v[0], 0, 3)); bestMedal[2] = std::max(bestMedal[2], std::clamp(v[1], 0, 3)); bestMedal[5] = std::max(bestMedal[5], std::clamp(v[2], 0, 3)); recount(); }
    else if (k == "score6") { for (int& v : bestScore) { int x = 0; if (ls >> x) v = std::max(v, x); } }
    else if (k == "bmedal6") { for (int& m : bestMedal) { int x = 0; if (ls >> x) m = std::max(m, std::clamp(x, 0, 3)); } recount(); }
    else if (k == "shake") ls >> screenShake; else if (k == "music_on") ls >> musicOn;
    else if (k == "minis_on") ls >> miniOn;
    else if (k == "phone_on") ls >> phoneOn; else if (k == "hinted") ls >> hinted;
    else if (k == "secret") { int id = -1; if (ls >> id && id >= 0 && id < 64) secrets.insert(id); }
    else if (k == "practiced") { std::string d; if (ls >> d) practiced.insert(d); }
    else if (k == "quality_auto") ls >> qualityAuto;
    else if (k == "quality") { ls >> quality; quality = std::clamp(quality, 0, 3); }
    else if (k == "render_scale") { ls >> renderScale; renderScale = std::clamp(renderScale, 50, 200); }
    else if (k == "pad") {
      std::string rest; std::getline(ls, rest);
      size_t bar = rest.find('|');
      std::string key = rest.substr(0, bar == std::string::npos ? rest.size() : bar);
      while (!key.empty() && key.back() == ' ') key.pop_back();
      while (!key.empty() && key.front() == ' ') key.erase(key.begin());
      PadProfile& p = pads[key];
      p.guid = key.substr(0, key.find('#'));
      p.name = bar == std::string::npos ? "" : rest.substr(bar + 2);
      cur = &p;
    }
  }
  difficulty = std::clamp(difficulty, 0, 2);
  master = clampf(master, 0, 1); music = clampf(music, 0, 1); sfx = clampf(sfx, 0, 1);
  for (int i = 0; i < 2; i++) { lastChar[i] = std::clamp(lastChar[i], 0, CHAR_COUNT - 1); lastCol[i] = std::clamp(lastCol[i], 0, PAINT_COUNT - 1); }
  style.body = std::clamp(style.body, 0, BODY_COUNT - 1); style.paint = std::clamp(style.paint, 0, PAINT_COUNT - 1);
  style.paint2 = std::clamp(style.paint2, 0, PAINT_COUNT - 1); style.stripe = std::clamp(style.stripe, 0, STRIPE_COUNT - 1);
  style.horn = std::clamp(style.horn, 0, HORN_COUNT - 1); style.ornament = std::clamp(style.ornament, 0, ORN_COUNT - 1);
  style.wheels = std::clamp(style.wheels, 0, WHEEL_COUNT - 1); style.perk = std::clamp(style.perk, 0, PERK_COUNT - 1);
}

bool Config::load(const std::string& file) {
  path = file;
  std::ifstream f(file);
  if (!f) return false;
  std::stringstream ss; ss << f.rdbuf();
  parse(ss.str());
  return true;
}

bool Config::save() const {
  if (path.empty()) return false;
  size_t slash = path.find_last_of('/');
  if (slash != std::string::npos) mkdirs(path.substr(0, slash));
  std::ofstream f(path);
  if (!f) return false;
  f << serialize();
  return (bool)f;
}

}  // namespace cc
