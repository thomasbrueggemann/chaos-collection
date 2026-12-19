#pragma once
// A small, strict and bounded JSON reader for the phone's control connection, plus string escaping for what we send.
#include <string>
#include <utility>
#include <vector>

namespace cc {

struct JsonV {
  enum class K { Null, Bool, Num, Str, Arr, Obj } k = K::Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<JsonV> a;
  std::vector<std::pair<std::string, JsonV>> o;
  const JsonV& operator[](const char* key) const;      // a Null value when missing
  std::string str(const char* key, size_t maxLen = 400) const;   // "" when missing or not a string
  double num(const char* key, double def = 0) const;   // finite, or def
  bool boolean(const char* key, bool def = false) const;
};
bool parseJson(const std::string& text, JsonV& out);   // false for anything malformed, too deep or with trailing junk
std::string jsonQuote(const std::string& s);           // with the surrounding quotes
std::string utf8Cut(std::string s, size_t maxBytes);   // never cuts through a character

}  // namespace cc
