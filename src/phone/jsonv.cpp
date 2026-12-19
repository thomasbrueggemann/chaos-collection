#include "phone/jsonv.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cc {

static const JsonV NONE;

const JsonV& JsonV::operator[](const char* key) const {
  if (k == K::Obj) for (const auto& kv : o) if (kv.first == key) return kv.second;
  return NONE;
}
std::string JsonV::str(const char* key, size_t maxLen) const { const JsonV& v = (*this)[key]; return v.k == K::Str ? utf8Cut(v.s, maxLen) : std::string(); }
double JsonV::num(const char* key, double def) const { const JsonV& v = (*this)[key]; return v.k == K::Num && std::isfinite(v.n) ? v.n : def; }
bool JsonV::boolean(const char* key, bool def) const { const JsonV& v = (*this)[key]; return v.k == K::Bool ? v.b : def; }

std::string utf8Cut(std::string s, size_t maxBytes) {
  if (s.size() <= maxBytes) return s;
  size_t n = maxBytes;
  while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
  s.resize(n);
  return s;
}

namespace {
struct P {
  const char* p; const char* e; int budget = 20000;    // values in one message
  void ws() { while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
  bool lit(const char* w) { size_t n = std::strlen(w); if ((size_t)(e - p) < n || std::strncmp(p, w, n)) return false; p += n; return true; }
  static void utf8(std::string& o, unsigned c) {
    if (c < 0x80) o += (char)c;
    else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
    else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
  }
  bool hex4(unsigned& c) {
    if (e - p < 4) return false;
    c = 0;
    for (int i = 0; i < 4; i++) { char h = *p++; c <<= 4; if (h >= '0' && h <= '9') c |= h - '0'; else if (h >= 'a' && h <= 'f') c |= h - 'a' + 10; else if (h >= 'A' && h <= 'F') c |= h - 'A' + 10; else return false; }
    return true;
  }
  bool string(std::string& o) {
    if (p >= e || *p != '"') return false;
    p++;
    while (p < e) {
      unsigned char c = (unsigned char)*p++;
      if (c == '"') return true;
      if (c < 0x20) return false;
      if (c != '\\') { o += (char)c; continue; }
      if (p >= e) return false;
      char x = *p++;
      switch (x) {
        case '"': o += '"'; break; case '\\': o += '\\'; break; case '/': o += '/'; break;
        case 'b': case 'f': o += ' '; break; case 'n': o += '\n'; break; case 'r': break; case 't': o += ' '; break;
        case 'u': {
          unsigned u; if (!hex4(u)) return false;
          if (u >= 0xD800 && u < 0xDC00) { unsigned lo; if (!lit("\\u") || !hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false; u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); }
          else if (u >= 0xDC00 && u < 0xE000) return false;
          if (u) utf8(o, u);
          break; }
        default: return false;
      }
    }
    return false;
  }
  bool value(JsonV& v, int depth) {
    if (depth > 12 || --budget < 0) return false;
    ws();
    if (p >= e) return false;
    if (*p == '"') { v.k = JsonV::K::Str; return string(v.s); }
    if (*p == '{') {
      p++; v.k = JsonV::K::Obj; ws();
      if (p < e && *p == '}') { p++; return true; }
      while (true) {
        ws(); std::pair<std::string, JsonV> kv;
        if (!string(kv.first)) return false;
        ws(); if (p >= e || *p++ != ':') return false;
        if (!value(kv.second, depth + 1)) return false;
        v.o.push_back(std::move(kv)); ws();
        if (p >= e) return false;
        if (*p == ',') { p++; continue; }
        return *p++ == '}';
      }
    }
    if (*p == '[') {
      p++; v.k = JsonV::K::Arr; ws();
      if (p < e && *p == ']') { p++; return true; }
      while (true) {
        JsonV x; if (!value(x, depth + 1)) return false;
        v.a.push_back(std::move(x)); ws();
        if (p >= e) return false;
        if (*p == ',') { p++; continue; }
        return *p++ == ']';
      }
    }
    if (lit("true")) { v.k = JsonV::K::Bool; v.b = true; return true; }
    if (lit("false")) { v.k = JsonV::K::Bool; return true; }
    if (lit("null")) return true;
    const char* q = p;
    while (q < e && (std::strchr("+-.eE", *q) ? *q != 0 : (*q >= '0' && *q <= '9'))) q++;
    if (q == p || q - p > 40 || !(*p == '-' || (*p >= '0' && *p <= '9'))) return false;
    std::string t(p, q); char* end = nullptr;
    v.n = std::strtod(t.c_str(), &end); v.k = JsonV::K::Num;
    if (!end || *end) return false;
    p = q;
    return true;
  }
};
}  // namespace

bool parseJson(const std::string& text, JsonV& out) {
  out = JsonV{};
  P q{text.data(), text.data() + text.size()};
  if (!q.value(out, 0)) return false;
  q.ws();
  return q.p == q.e;
}

std::string jsonQuote(const std::string& s) {
  std::string o = "\"";
  for (char ch : s) {
    unsigned char c = (unsigned char)ch;
    if (c == '"' || c == '\\') { o += '\\'; o += ch; }
    else if (c == '\n') o += "\\n";
    else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += ch;
  }
  return o + "\"";
}

}  // namespace cc
