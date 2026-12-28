#pragma once
// State of COLOUR PANIC: which field has which colour, what the sign says and what has dropped (plain data only, it is copied with the game).
#include "core/util.hpp"
namespace cc {
constexpr int FIELDS = 19, FIELD_COLOURS = 5;      // hexagons: one in the middle, two rings around it; five colours, each with a sign of its own
constexpr float FIELD_A = 2.15f;                   // from the middle of a field to its side, metres
enum class ColourPh : int { Mix, Call, Drop };     // Mix: all fields there, the sign is still turning; Call: the sign shows it, the clock runs; Drop: the others are gone
enum class ColourRule : int { Find, Not, Change, Shrink, Memory };   // Find: go there; Not: anywhere but there; Change: halfway the sign says something else; Memory: the fields go grey just when the sign says where to go; Shrink: the last field gets smaller and smaller
struct MiniColourState {
  ColourPh ph = ColourPh::Mix; ColourRule rule = ColourRule::Find; float t = 1.6f, dur = 1.6f;   // t: seconds left of this phase, dur: how long it is
  int round = 0, col[FIELDS] = {}, was[FIELDS] = {};   // was: last round's colours (render)
  int want = 0, next = 0; bool changed = false;        // next: what the sign will say after changing its mind
  bool gone[FIELDS] = {}; float size = 1; float fell = 0;   // gone: dropped this round; size: of the fields that are left; fell: seconds since the drop
  bool swap = false;                                   // which of the two twists comes first
  int saved[4] = {0, 0, 0, 0};
  int goal[4] = {-1, -1, -1, -1}; float see[4] = {0, 0, 0, 0}, off[4][2] = {}; bool wrong[4] = {};   // robots: the field they run to, until they have understood, where on it; wrong: mixed something up
  bool safe(int k) const { return (col[k] == want) != (rule == ColourRule::Not); }
};
inline V3 fieldAt(int k) { int n = 0; for (int r = -2; r <= 2; r++) for (int q = -2; q <= 2; q++) if (std::abs(q + r) <= 2 && n++ == k) return V3{2.f * FIELD_A * (q + r * 0.5f), 0, 2.f * FIELD_A * 0.8660254f * r}; return V3{0, 0, 0}; }
// how far p is outside field k (scaled by size); negative: inside
inline float fieldOut(int k, V3 p, float size = 1.f) { const V3 c = fieldAt(k); const float x = p.x - c.x, z = p.z - c.z, u = x * 0.5f, w = z * 0.8660254f; return std::max({std::fabs(x), std::fabs(u + w), std::fabs(u - w)}) - FIELD_A * size; }
}  // namespace cc
