#pragma once
// The "NEW SECRET!" card during a shift and the tiles of the secrets book.
#include "sim/game.hpp"

namespace cc::ui {
void drawSecretCard(const Game& g, Rectangle full, float time);
void drawSecretTile(int id, bool found, bool sel, Rectangle r, float time);   // one cell of the book: picture and name, or "?" and the place to look
}  // namespace cc::ui
