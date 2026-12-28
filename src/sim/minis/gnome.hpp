#pragma once
// State of GNOME ALONE: what the gnome is up to, who has how many cookies and who is on the way back to the start.
#include "core/util.hpp"
namespace cc {
enum class GnomePh : int { Hum, Warn, Look };       // back turned / something itches / FREEZE
struct MiniGnomeState {
  V3 box{}; bool boxOn = false, boxed[4] = {false, false, false, false}, peek[4] = {false, false, false, false}; float boxNext = 6.f;      // a cardboard box: whoever is under it may move while he looks, once; peek: has just done so
  GnomePh ph = GnomePh::Hum; float t = 0, len = 2.6f; bool fake = false;      // fake: he only scratches himself
  float turn = 0, huff = 0; int looks = 0, fakes = 0;                         // turn 0: back turned .. 1: looks at you
  int cookies[4] = {0, 0, 0, 0};
  float own[4] = {0, 0, 0, 0};                      // how fast everybody is by their own doing: being pushed is no crime
  float fly[4] = {0, 0, 0, 0}; V3 from[4]{}; bool won[4] = {false, false, false, false};   // on the way back to the start; won: with a cookie
  float statue[4] = {0, 0, 0, 0}, seen[4] = {0, 0, 0, 0};                     // plays garden gnome 0..1; the eyes are on them
  float beat = 0; int note = 0;
  float react[4] = {0, 0, 0, 0}; bool brake[4] = {false, false, false, false}, daft[4] = {false, false, false, false};   // robots
};
constexpr float GNOME_START = -7.8f, GNOME_JAR = 2.9f, GNOME_Z = 6.1f, GNOME_FLY = 0.95f;     // z of the start line, the jar and the gnome; seconds back to the start
}  // namespace cc
